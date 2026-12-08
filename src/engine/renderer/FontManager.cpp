
#include "engine/renderer/FontManager.h"

#include "engine/renderer/Font.h"
#include "engine/renderer/Renderer.h"
#include "engine/core/Log.h"

#include <cmath>
#include <memory>
#include <unordered_map>
#include <utility>
#include <vector>

// Dynamic font cache implementation.
// Each font is owned by FontManager.
struct FontManager::DynamicFontCache
{
    std::unordered_map<std::string, std::vector<std::pair<float, Font *>>> fonts;
};

FontManager &FontManager::instance()
{
    static FontManager manager;
    return manager;
}

bool FontManager::loadAll(Renderer *renderer, const FontConfiguration &configuration)
{
    return m_loaded || loadRoles(renderer, configuration);
}

bool FontManager::reload(Renderer *renderer, const FontConfiguration &configuration)
{
    return loadRoles(renderer, configuration);
}

bool FontManager::loadRoles(Renderer *renderer, const FontConfiguration &configuration)
{
    if (renderer == nullptr)
    {
        LOG_ERROR("FontManager", "Cannot load role fonts without a renderer");
        return false;
    }

    std::array<std::unique_ptr<Font>, static_cast<std::size_t>(FontRole::Count)> loaded;
    for (std::size_t index = 0; index < configuration.size(); ++index)
    {
        const FontRoleConfig &spec = configuration[index];
        if (spec.filePath.empty() || !std::isfinite(spec.pointSize) || spec.pointSize <= 0.0f)
        {
            LOG_ERROR("FontManager", "Invalid configuration for font role %zu", index);
            return false;
        }

        loaded[index].reset(renderer->loadFont(spec.filePath.c_str(), spec.pointSize));

        if (!loaded[index])
        {
            LOG_ERROR(
                "FontManager",
                "Failed to load font for role %zu: %s (size %.2f)",
                index,
                spec.filePath.c_str(),
                spec.pointSize);
            return false;
        }
    }

    m_ownedFonts.reserve(m_ownedFonts.size() + loaded.size());
    for (std::size_t index = 0; index < loaded.size(); ++index)
    {
        m_fonts[index] = loaded[index].get();
        m_ownedFonts.push_back(std::move(loaded[index]));
    }

    m_loaded = true;
    return true;
}

Font *FontManager::get(FontRole role) const
{
    const std::size_t index = static_cast<std::size_t>(role);

    if (index >= m_fonts.size())
        return nullptr;

    return m_fonts[index];
}

Font *FontManager::getSized(
    Renderer *renderer,
    const std::string &filePath,
    float size)
{
    if (renderer == nullptr || filePath.empty() || !std::isfinite(size) || size <= 0.0f)
    {
        LOG_ERROR("FontManager", "Invalid dynamic font request for '%s' (size %.2f)", filePath.c_str(), size);
        return nullptr;
    }

    // Reuse a font if this exact path and size have already been requested.
    if (m_dynamicCache)
    {
        const auto pathIt = m_dynamicCache->fonts.find(filePath);

        if (pathIt != m_dynamicCache->fonts.end())
        {
            for (const auto &entry : pathIt->second)
            {
                if (std::abs(entry.first - size) < 0.01f)
                    return entry.second;
            }
        }
    }

    // Load only when no matching cached font exists.
    std::unique_ptr<Font> font(renderer->loadFont(filePath.c_str(), size));

    if (!font)
    {
        LOG_ERROR(
            "FontManager",
            "Failed to load dynamic font: %s (size %.2f)",
            filePath.c_str(),
            size);

        return nullptr;
    }

    if (!m_dynamicCache)
        m_dynamicCache = std::make_unique<DynamicFontCache>();

    m_ownedFonts.reserve(m_ownedFonts.size() + 1);
    Font *result = font.get();
    m_dynamicCache->fonts[filePath].emplace_back(size, result);
    m_ownedFonts.push_back(std::move(font));

    return result;
}

FontManager::~FontManager()
{
    clear();
}

void FontManager::clear()
{
    m_fonts.fill(nullptr);
    m_dynamicCache.reset();
    m_ownedFonts.clear();
    m_loaded = false;
}
