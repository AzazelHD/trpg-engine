#include "engine/data/TiledJsonLoader.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <fstream>
#include <limits>
#include <stdexcept>
#include <nlohmann/json.hpp>
#include <tinyxml2.h>
#include <zlib.h>

namespace
{
    using json = nlohmann::json;
    namespace fs = std::filesystem;
    constexpr std::size_t maxTiles = 16u * 1024u * 1024u;

    void require(bool condition, const std::string &message)
    {
        if (!condition) throw std::runtime_error(message);
    }

    int integer(const json &j, const char *key, int fallback = 0)
    {
        if (!j.contains(key)) return fallback;
        const auto &v = j.at(key);
        require(v.is_number_integer(), std::string("Expected integer: ") + key);
        if (v.is_number_unsigned())
        {
            const auto n = v.get<std::uint64_t>();
            require(n <= static_cast<std::uint64_t>(std::numeric_limits<int>::max()), std::string("Integer out of range: ") + key);
            return static_cast<int>(n);
        }
        const auto n = v.get<std::int64_t>();
        require(n >= std::numeric_limits<int>::min() && n <= std::numeric_limits<int>::max(), std::string("Integer out of range: ") + key);
        return static_cast<int>(n);
    }

    std::string className(const json &j)
    {
        return j.value("class", j.value("type", std::string{}));
    }

    std::string resolve(const fs::path &directory, const std::string &path)
    {
        return path.empty() ? std::string{} : (directory / fs::path(path)).lexically_normal().string();
    }

    std::vector<TileProperty> properties(const json &j)
    {
        std::vector<TileProperty> result;
        if (!j.contains("properties")) return result;
        const auto &list = j.at("properties");
        require(list.is_array(), "Properties must be an array");
        for (const auto &p : list)
        {
            require(p.is_object() && p.contains("name") && p.contains("value"), "Malformed property");
            TileProperty property{PropertyId::Unknown, std::string{}, p.at("name").get<std::string>(), p.value("type", std::string("string")), p.value("propertytype", std::string{})};
            const auto &value = p.at("value");
            if (value.is_boolean()) property.value = value.get<bool>();
            else if (value.is_number_integer())
                property.value = integer(p, "value");
            else if (value.is_number_float()) property.value = value.get<float>();
            else if (value.is_string()) property.value = value.get<std::string>();
            else if (value.is_object() || value.is_array()) property.value = value.dump();
            else throw std::runtime_error("Unsupported property value");
            result.push_back(std::move(property));
        }
        return result;
    }

    std::vector<unsigned char> base64(const std::string &text)
    {
        std::string clean;
        for (unsigned char c : text)
            if (!std::isspace(c)) clean.push_back(static_cast<char>(c));
        require(clean.size() % 4 == 0, "Invalid base64 length");
        std::vector<unsigned char> result;
        auto value = [](char c) -> int {
            if (c >= 'A' && c <= 'Z') return c - 'A';
            if (c >= 'a' && c <= 'z') return c - 'a' + 26;
            if (c >= '0' && c <= '9') return c - '0' + 52;
            if (c == '+') return 62;
            if (c == '/') return 63;
            return -1;
        };
        for (std::size_t i = 0; i < clean.size(); i += 4)
        {
            const int a = value(clean[i]), b = value(clean[i + 1]);
            const int c = clean[i + 2] == '=' ? 0 : value(clean[i + 2]);
            const int d = clean[i + 3] == '=' ? 0 : value(clean[i + 3]);
            const bool p2 = clean[i + 2] == '=', p3 = clean[i + 3] == '=';
            require(a >= 0 && b >= 0 && c >= 0 && d >= 0 && (!p2 || p3) && (!(p2 || p3) || i + 4 == clean.size()) && (!p2 || (b & 15) == 0) && (!p3 || p2 || (c & 3) == 0), "Invalid base64 data");
            result.push_back(static_cast<unsigned char>((a << 2) | (b >> 4)));
            if (!p2) result.push_back(static_cast<unsigned char>((b << 4) | (c >> 2)));
            if (!p3) result.push_back(static_cast<unsigned char>((c << 6) | d));
        }
        return result;
    }

    std::vector<unsigned char> decompress(const std::vector<unsigned char> &input, std::size_t expected, const std::string &compression)
    {
        require(input.size() <= std::numeric_limits<uInt>::max() && expected < std::numeric_limits<uInt>::max(), "Compressed layer too large");
        std::vector<unsigned char> output(expected + 1);
        z_stream stream{};
        stream.next_in = const_cast<Bytef *>(input.data());
        stream.avail_in = static_cast<uInt>(input.size());
        stream.next_out = output.data();
        stream.avail_out = static_cast<uInt>(output.size());
        const int window = compression == "gzip" ? 15 + 16 : 15;
        require(inflateInit2(&stream, window) == Z_OK, "Cannot initialize decompressor");
        const int status = inflate(&stream, Z_FINISH);
        const bool ok = status == Z_STREAM_END && stream.total_out == expected && stream.avail_in == 0;
        inflateEnd(&stream);
        require(ok, "Invalid compressed tile data or size");
        output.resize(expected);
        return output;
    }

    std::uint32_t gid(const json &v)
    {
        require(v.is_number_integer(), "Tile GID must be an integer");
        const auto n = v.get<std::int64_t>();
        require(n >= 0 && static_cast<std::uint64_t>(n) <= UINT32_MAX, "Tile GID out of range");
        return static_cast<std::uint32_t>(n);
    }

    TileLayerData layer(const json &j, const fs::path &dir, unsigned depth)
    {
        require(depth < 128, "Group nesting too deep");
        require(j.is_object(), "Layer entry must be an object");
        TileLayerData l;
        l.name = j.value("name", std::string{});
        l.className = j.value("class", std::string{});
        l.visible = j.value("visible", true);
        l.opacity = j.value("opacity", 1.0f);
        l.offsetX = j.value("offsetx", 0.0f);
        l.offsetY = j.value("offsety", 0.0f);
        l.properties = properties(j);
        const auto type = j.value("type", std::string("tilelayer"));
        if (type == "group")
        {
            l.type = LayerType::Group;
            require(j.contains("layers") && j.at("layers").is_array(), "Group layers must be an array");
            for (const auto &child : j.at("layers")) l.children.push_back(layer(child, dir, depth + 1));
        }
        else if (type == "imagelayer")
        {
            l.type = LayerType::Image;
            l.imagePath = j.value("image", std::string{});
            l.resolvedImagePath = resolve(dir, l.imagePath);
        }
        else if (type == "objectgroup")
        {
            l.type = LayerType::Object;
            const auto &objects = j.value("objects", json::array());
            require(objects.is_array(), "Objects must be an array");
            for (const auto &o : objects)
            {
                require(o.is_object(), "Object entry must be a JSON object");
                require(!o.contains("template"), "Object templates are unsupported");
                require(!o.contains("polygon") && !o.contains("polyline") && !o.contains("ellipse") && !o.contains("text"), "Unsupported object shape");
                MapObject obj;
                obj.id = o.value("id", 0); obj.name = o.value("name", std::string{});
                obj.className = className(o); obj.x = o.value("x", 0.f); obj.y = o.value("y", 0.f);
                obj.isPoint = o.value("point", false); obj.properties = properties(o);
                obj.width = o.value("width", 0.f); obj.height = o.value("height", 0.f);
                obj.rotation = o.value("rotation", 0.f); obj.visible = o.value("visible", true);
                if (o.contains("gid")) obj.gid = gid(o.at("gid"));
                l.objects.push_back(std::move(obj));
            }
        }
        else if (type == "tilelayer")
        {
            l.type = LayerType::Tile;
            require(!j.contains("chunks"), "Chunked layers are unsupported");
            l.width = integer(j, "width"); l.height = integer(j, "height");
            require(l.width >= 0 && l.height >= 0 && static_cast<std::uint64_t>(l.width) * static_cast<std::uint64_t>(l.height) <= maxTiles, "Invalid layer dimensions");
            const auto count = static_cast<std::size_t>(l.width) * static_cast<std::size_t>(l.height);
            require(j.contains("data"), "Tile layer data is required");
            const auto &data = j.at("data");
            const auto encoding = j.value("encoding", std::string{});
            const auto compression = j.value("compression", std::string{});
            if (data.is_array())
            {
                require((encoding.empty() || encoding == "csv") && compression.empty(), "Invalid array encoding or compression");
                require(data.size() == count, "Tile data size does not match layer dimensions");
                for (const auto &v : data) l.tiles.push_back(gid(v));
            }
            else
            {
                require(data.is_string() && encoding == "base64", "Layer tile data must be an array or base64 string");
                require(data.get_ref<const std::string &>().size() <= count * 16 + 1024 * 1024, "Encoded layer is too large");
                auto bytes = base64(data.get<std::string>());
                if (!compression.empty())
                {
                    require(compression == "zlib" || compression == "gzip", "Unsupported tile compression: " + compression);
                    bytes = decompress(bytes, count * 4, compression);
                }
                require(bytes.size() == count * 4, "Tile data size does not match layer dimensions");
                for (std::size_t i = 0; i < bytes.size(); i += 4)
                    l.tiles.push_back(static_cast<std::uint32_t>(bytes[i]) | (static_cast<std::uint32_t>(bytes[i + 1]) << 8) | (static_cast<std::uint32_t>(bytes[i + 2]) << 16) | (static_cast<std::uint32_t>(bytes[i + 3]) << 24));
            }
        }
        else throw std::runtime_error("Unsupported layer type: " + type);
        return l;
    }

    std::string attr(const tinyxml2::XMLElement *element, const char *name, const char *fallback = "")
    {
        const char *v = element->Attribute(name);
        return v ? v : fallback;
    }

    json xmlProperties(const tinyxml2::XMLElement *parent, unsigned depth = 0)
    {
        require(depth < 128, "XML property nesting too deep");
        json list = json::array();
        const auto *container = parent->FirstChildElement("properties");
        if (!container) return list;
        for (auto *p = container->FirstChildElement("property"); p; p = p->NextSiblingElement("property"))
        {
            require(p->Attribute("name") != nullptr, "XML property missing name");
            const auto type = attr(p, "type", "string");
            const auto raw = attr(p, "value", p->GetText() ? p->GetText() : "");
            json value = raw;
            try
            {
                if (type == "int" || type == "object")
                {
                    std::size_t end = 0;
                    const auto n = std::stoll(raw, &end);
                    require(end == raw.size(), "Invalid XML integer property");
                    value = n;
                }
                else if (type == "float")
                {
                    std::size_t end = 0;
                    const auto n = std::stod(raw, &end);
                    require(end == raw.size(), "Invalid XML float property");
                    value = n;
                }
                else if (type == "bool") { require(raw == "true" || raw == "false" || raw == "1" || raw == "0", "Invalid XML boolean property"); value = raw == "true" || raw == "1"; }
                else if (type == "class") value = json{{"properties", xmlProperties(p, depth + 1)}};
            }
            catch (const std::invalid_argument &) { throw std::runtime_error("Invalid XML property value: " + raw); }
            list.push_back({{"name", attr(p, "name")}, {"type", type}, {"propertytype", attr(p, "propertytype")}, {"value", value}});
        }
        return list;
    }

    json xmlTileset(const fs::path &path)
    {
        tinyxml2::XMLDocument doc;
        std::ifstream file(path, std::ios::binary);
        require(file.is_open(), "Failed to open external tileset: " + path.string());
        const std::string contents{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
        const auto status = doc.Parse(contents.data(), contents.size());
        if (status != tinyxml2::XML_SUCCESS)
            throw std::runtime_error("Failed to parse external tileset " + path.string() + ": " + doc.ErrorStr());
        const auto *root = doc.FirstChildElement("tileset");
        require(root != nullptr, "External tileset missing tileset root: " + path.string());
        json j;
        j["name"] = attr(root, "name"); j["class"] = attr(root, "class");
        for (const char *key : {"tilewidth", "tileheight", "tilecount", "columns", "spacing", "margin"})
        {
            int v = 0;
            if (root->Attribute(key)) require(root->QueryIntAttribute(key, &v) == tinyxml2::XML_SUCCESS, std::string("Invalid tileset attribute: ") + key);
            j[key] = v;
        }
        j["properties"] = xmlProperties(root);
        if (const auto *image = root->FirstChildElement("image")) j["image"] = attr(image, "source");
        j["tiles"] = json::array();
        for (auto *tile = root->FirstChildElement("tile"); tile; tile = tile->NextSiblingElement("tile"))
        {
            int id = -1;
            require(tile->QueryIntAttribute("id", &id) == tinyxml2::XML_SUCCESS && id >= 0, "Invalid XML tile id");
            json t = {{"id", id}, {"class", attr(tile, "class", attr(tile, "type").c_str())}, {"properties", xmlProperties(tile)}};
            require(!tile->FirstChildElement("image"), "Image collection tilesets are unsupported");
            require(!tile->FirstChildElement("animation") && !tile->FirstChildElement("objectgroup"), "Tile animation and collision objects are unsupported");
            j["tiles"].push_back(std::move(t));
        }
        return j;
    }

    TileSetData tileset(const json &reference, TileMapData &map, const fs::path &dir)
    {
        require(reference.is_object(), "Tileset entry must be an object");
        TileSetData ts;
        ts.firstGlobalTileId = integer(reference, "firstgid");
        require(ts.firstGlobalTileId > 0, "Invalid tileset firstgid");
        json j = reference;
        fs::path imageDir = dir;
        if (reference.contains("source"))
        {
            const auto path = (dir / reference.at("source").get<std::string>()).lexically_normal();
            require(path.extension() == ".tsx", "Unsupported external tileset format: " + path.string());
            j = xmlTileset(path); imageDir = path.parent_path();
        }
        ts.name = j.value("name", std::string{}); ts.className = j.value("class", std::string{});
        ts.imagePath = j.value("image", std::string{}); ts.resolvedImagePath = resolve(imageDir, ts.imagePath);
        ts.tileWidth = integer(j, "tilewidth"); ts.tileHeight = integer(j, "tileheight");
        ts.tileCount = integer(j, "tilecount"); ts.columns = integer(j, "columns");
        ts.spacing = integer(j, "spacing"); ts.margin = integer(j, "margin");
        constexpr std::size_t maxTilesetTiles = 1024u * 1024u;
        require(ts.tileCount >= 0 && static_cast<std::size_t>(ts.tileCount) <= maxTilesetTiles, "Invalid tileset tile count");
        ts.tileTypes.resize(static_cast<std::size_t>(ts.tileCount));
        ts.tileProperties.resize(static_cast<std::size_t>(ts.tileCount));
        ts.properties = properties(j);
        const auto &tiles = j.value("tiles", json::array());
        require(tiles.is_array(), "Tileset tiles must be an array");
        for (const auto &tile : tiles)
        {
            require(tile.is_object(), "Tileset tile entry must be an object");
            const int id = integer(tile, "id", -1);
            require(id >= 0 && static_cast<std::size_t>(id) < maxTilesetTiles, "Invalid tileset tile id");
            require(!tile.contains("image"), "Image collection tilesets are unsupported");
            require(!tile.contains("animation") && !tile.contains("objectgroup"), "Tile animation and collision objects are unsupported");
            const auto idx = static_cast<std::size_t>(id);
            if (idx >= ts.tileTypes.size()) { ts.tileTypes.resize(idx + 1); ts.tileProperties.resize(idx + 1); }
            const auto name = className(tile);
            auto typeId = map.tileTypeId(name);
            if (!name.empty() && typeId == kNoTileType)
            {
                require(map.tileTypeNames.size() <= std::numeric_limits<TileTypeId>::max(), "Too many tile types");
                map.tileTypeNames.push_back(name);
                typeId = static_cast<TileTypeId>(map.tileTypeNames.size() - 1);
            }
            ts.tileTypes[idx] = typeId;
            ts.tileProperties[idx] = properties(tile);
        }
        return ts;
    }
}

std::optional<TileMapData> TiledJsonLoader::loadFromFile(const std::filesystem::path &filePath, std::string &outError) const noexcept
{
    TileMapData map;
    if (!tryLoadFromFile(filePath, map, outError)) return std::nullopt;
    return map;
}

bool TiledJsonLoader::tryLoadFromFile(const std::filesystem::path &filePath, TileMapData &outTileMap, std::string &outError) const noexcept
{
    try
    {
        std::ifstream file(filePath);
        if (!file) { outError = "Failed to open file: " + filePath.string(); return false; }
        json j; file >> j;
        require(j.is_object() && j.contains("width") && j.contains("height"), "Missing required map fields (width/height)");
        require(!j.value("infinite", false), "Infinite maps are unsupported");
        TileMapData map;
        map.width = integer(j, "width"); map.height = integer(j, "height");
        map.tileWidth = integer(j, "tilewidth"); map.tileHeight = integer(j, "tileheight");
        require(map.width > 0 && map.height > 0 && map.tileWidth > 0 && map.tileHeight > 0 && static_cast<std::uint64_t>(map.width) * static_cast<std::uint64_t>(map.height) <= maxTiles, "Invalid map dimensions");
        map.orientation = j.value("orientation", std::string("orthogonal"));
        require(map.orientation == "orthogonal" || map.orientation == "isometric", "Unsupported map orientation: " + map.orientation);
        map.className = j.value("class", std::string{}); map.properties = properties(j);
        map.tileTypeNames.emplace_back();
        const auto &layers = j.value("layers", json::array());
        const auto &sets = j.value("tilesets", json::array());
        require(layers.is_array() && sets.is_array(), "Map layers and tilesets must be arrays");
        for (const auto &l : layers) map.layers.push_back(layer(l, filePath.parent_path(), 0));
        for (const auto &s : sets)
        {
            auto set = tileset(s, map, filePath.parent_path());
            require(map.tilesets.empty() || map.tilesets.back().firstGlobalTileId < set.firstGlobalTileId, "Tileset firstgid values must be strictly increasing");
            map.tilesets.push_back(std::move(set));
        }
        outTileMap = std::move(map);
        return true;
    }
    catch (const std::exception &ex) { outError = std::string("Parse error: ") + ex.what(); return false; }
    catch (...) { outError = "Unknown parse error"; return false; }
}
