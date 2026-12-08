
#pragma once

#include <array>
#include <cstddef>
#include <memory>
#include <string>
#include <vector>

class Font;
class Renderer;

enum class FontRole
{
    Body,        // Buttons, menu items, unit portrait stats and descriptions
    Heading,     // Settings rows and menu subsections
    Title,       // Main menu title and victory/defeat banners
    Placeholder, // Large single-glyph placeholder art
    Count
};

struct FontRoleConfig
{
    std::string filePath;
    float pointSize = 0.0f;
};

using FontConfiguration =
    std::array<FontRoleConfig, static_cast<std::size_t>(FontRole::Count)>;

// Owns fonts configured by the consuming application.
//
// Role-based fonts are loaded once at boot.
// Dynamically sized fonts can be requested by path and size.
// FontManager owns all returned Font objects; callers must not delete them.
class FontManager
{
public:
    static FontManager &instance();

    // Loads all configured roles transactionally. A failure leaves the
    // current role set unchanged and returns false.
    bool loadAll(Renderer *renderer, const FontConfiguration &configuration);
    bool reload(Renderer *renderer, const FontConfiguration &configuration);

    // Returns the font for a predefined role, or nullptr if unavailable.
    Font *get(FontRole role) const;

    // Returns a shared font for the requested file and point size.
    // The returned pointer is owned by FontManager.
    Font *getSized(Renderer *renderer, const std::string &filePath, float size);

    // Releases every font owned by this manager.
    void clear();

    FontManager(const FontManager &) = delete;
    FontManager &operator=(const FontManager &) = delete;
    FontManager(FontManager &&) = delete;
    FontManager &operator=(FontManager &&) = delete;

private:
    FontManager() = default;
    ~FontManager();
    bool loadRoles(Renderer *renderer, const FontConfiguration &configuration);

    std::array<Font *, static_cast<std::size_t>(FontRole::Count)> m_fonts{};
    std::vector<std::unique_ptr<Font>> m_ownedFonts;

    // Dynamic fonts are cached by path and size in the implementation.
    // Using an opaque implementation keeps container details out of this header.
    struct DynamicFontCache;
    std::unique_ptr<DynamicFontCache> m_dynamicCache;

    bool m_loaded = false;
};
