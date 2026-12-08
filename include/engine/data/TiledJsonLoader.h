// engine/include/engine/data/TiledJsonLoader.h
#pragma once
//
// TiledJsonLoader — reads a Tiled JSON map file (.tmj / .json) and converts
// it into engine TileMapData.
//
// Does not throw; all failures are reported via outError.
// Returned TileMapData is a value copy — no caching or shared ownership.
//
// Finite orthogonal/isometric JSON maps; tile, object, image and group layers.
// Tile GIDs retain all four Tiled transform bits. Images retain their source
// and a resolved path relative to the map or external tileset.
// JSON arrays (CSV) and base64 layers are supported, optionally zlib/gzip
// compressed. Infinite maps, object templates, polygon/polyline/ellipse/text
// objects, tile animation/collision objects and image collection tilesets are
// rejected. Tile/layer dimensions are limited to 16 million entries.

#include "engine/data/TileMapData.h"
#include <filesystem>
#include <optional>
#include <string>
#include <nlohmann/json_fwd.hpp>

class TiledJsonLoader
{
public:
    // Convenience wrapper — returns std::nullopt on failure.
    // outError is populated on failure, unchanged on success.
    [[nodiscard]] std::optional<TileMapData> loadFromFile(
        const std::filesystem::path &filePath,
        std::string &outError) const noexcept;

    // Primary load path — returns true on success.
    // outError is populated on failure, unchanged on success.
    [[nodiscard]] bool tryLoadFromFile(
        const std::filesystem::path &filePath,
        TileMapData &outTileMap,
        std::string &outError) const noexcept;

};