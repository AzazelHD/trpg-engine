#include "engine/core/Log.h"
#include "engine/renderer/Camera.h"
#include "engine/math/MathUtils.h"

#include <cmath>
#include <algorithm>
#include <cstdint>
#include <limits>

// =============================================================================
// Internal safety utilities
// =============================================================================

static inline float safeInv(float v)
{
    return (std::fabs(v) < 1e-6f) ? 1e6f : 1.f / v;
}

static inline float clamp01(float v)
{
    return std::clamp(v, 0.0f, 1.0f);
}

static float applyEasing(Camera::FollowEasing e, float t)
{
    t = clamp01(t);

    switch (e)
    {
    case Camera::FollowEasing::Linear:
        return linear(t);
    case Camera::FollowEasing::EaseIn:
        return easeIn(t);
    case Camera::FollowEasing::EaseOut:
        return easeOut(t);
    case Camera::FollowEasing::EaseInOut:
        return easeInOut(t);
    case Camera::FollowEasing::EaseInCubic:
        return easeInCubic(t);
    case Camera::FollowEasing::EaseOutCubic:
        return easeOutCubic(t);
    case Camera::FollowEasing::EaseInOutCubic:
        return easeInOutCubic(t);
    case Camera::FollowEasing::Bounce:
        return bounce(t);
    default:
        return t;
    }
}

// =============================================================================
// Rotation
// =============================================================================

Vec2i Camera::rotateTile(Vec2i p) const
{
    const int w = (int)m_mapBounds.w;
    const int h = (int)m_mapBounds.h;

    if (w <= 0 || h <= 0)
        return p;

    switch (m_rotation)
    {
    case Rotation::R0:
        return p;
    case Rotation::R90:
        return {h - 1 - p.y, p.x};
    case Rotation::R180:
        return {w - 1 - p.x, h - 1 - p.y};
    case Rotation::R270:
        return {p.y, w - 1 - p.x};
    }
    return p;
}

Vec2i Camera::unrotateTile(Vec2i r) const
{
    const int w = (int)m_mapBounds.w;
    const int h = (int)m_mapBounds.h;

    if (w <= 0 || h <= 0)
        return r;

    switch (m_rotation)
    {
    case Rotation::R0:
        return r;
    case Rotation::R90:
        return {r.y, h - 1 - r.x};
    case Rotation::R180:
        return {w - 1 - r.x, h - 1 - r.y};
    case Rotation::R270:
        return {w - 1 - r.y, r.x};
    }
    return r;
}

Vec2i Camera::getDrawOrder() const
{
    switch (m_rotation)
    {
    case Rotation::R0:
        return {1, 1};
    case Rotation::R90:
        return {1, -1};
    case Rotation::R180:
        return {-1, -1};
    case Rotation::R270:
        return {-1, 1};
    }
    return {1, 1};
}

// =============================================================================
// Projection
// =============================================================================

Vec2f Camera::tileToScreen(Vec2i tilePos) const
{
    Vec2f iso = tileToIso(rotateTile(tilePos), m_tileW, m_tileH);

    const float z = m_zoom * m_renderScale;
    return {
        (iso.x - m_offset.x) * z,
        (iso.y - m_offset.y) * z};
}

Vec2f Camera::tileToScreen(Vec2f tilePos) const
{
    Vec2f rotated = tilePos;
    const int w = static_cast<int>(m_mapBounds.w);
    const int h = static_cast<int>(m_mapBounds.h);
    if (w > 0 && h > 0)
    {
        switch (m_rotation)
        {
        case Rotation::R0:
            break;
        case Rotation::R90:
            rotated = {h - 1.f - tilePos.y, tilePos.x};
            break;
        case Rotation::R180:
            rotated = {w - 1.f - tilePos.x, h - 1.f - tilePos.y};
            break;
        case Rotation::R270:
            rotated = {tilePos.y, w - 1.f - tilePos.x};
            break;
        }
    }

    Vec2f iso = tileToIso(rotated, m_tileW, m_tileH);

    const float z = m_zoom * m_renderScale;
    return {
        (iso.x - m_offset.x) * z,
        (iso.y - m_offset.y) * z};
}

Vec2i Camera::screenToTile(Vec2f screenPos) const
{
    const float scale = m_zoom * m_renderScale;
    if (!std::isfinite(screenPos.x) || !std::isfinite(screenPos.y) ||
        !std::isfinite(scale) || scale <= 0.f)
    {
        LOG_WARN("Camera", "Ignoring invalid screen-to-tile transform input");
        return {};
    }

    Vec2f iso{
        screenPos.x / scale + m_offset.x,
        screenPos.y / scale + m_offset.y};
    if (!std::isfinite(iso.x) || !std::isfinite(iso.y))
    {
        LOG_WARN("Camera", "Ignoring overflowing screen-to-tile transform");
        return {};
    }

    const float halfW = m_tileW * 0.5f;
    const float halfH = m_tileH * 0.5f;
    const float tileX = (iso.x / halfW + iso.y / halfH) * 0.5f;
    const float tileY = (iso.y / halfH - iso.x / halfW) * 0.5f;
    const double roundedX = std::round(static_cast<double>(tileX));
    const double roundedY = std::round(static_cast<double>(tileY));
    if (!std::isfinite(roundedX) || !std::isfinite(roundedY) ||
        roundedX < std::numeric_limits<int>::lowest() ||
        roundedX > std::numeric_limits<int>::max() ||
        roundedY < std::numeric_limits<int>::lowest() ||
        roundedY > std::numeric_limits<int>::max())
    {
        LOG_WARN("Camera", "Ignoring out-of-range screen-to-tile result");
        return {};
    }

    std::int64_t tileXInt = static_cast<int>(roundedX);
    std::int64_t tileYInt = static_cast<int>(roundedY);
    const std::int64_t width = static_cast<std::int64_t>(m_mapBounds.w);
    const std::int64_t height = static_cast<std::int64_t>(m_mapBounds.h);
    if (width > 0 && height > 0)
    {
        const std::int64_t rotatedX = tileXInt;
        const std::int64_t rotatedY = tileYInt;
        switch (m_rotation)
        {
        case Rotation::R0:
            break;
        case Rotation::R90:
            tileXInt = rotatedY;
            tileYInt = height - 1 - rotatedX;
            break;
        case Rotation::R180:
            tileXInt = width - 1 - rotatedX;
            tileYInt = height - 1 - rotatedY;
            break;
        case Rotation::R270:
            tileXInt = width - 1 - rotatedY;
            tileYInt = rotatedX;
            break;
        }
    }

    if (tileXInt < std::numeric_limits<int>::lowest() ||
        tileXInt > std::numeric_limits<int>::max() ||
        tileYInt < std::numeric_limits<int>::lowest() ||
        tileYInt > std::numeric_limits<int>::max())
    {
        LOG_WARN("Camera", "Ignoring out-of-range unrotated tile coordinate");
        return {};
    }
    return {static_cast<int>(tileXInt), static_cast<int>(tileYInt)};
}

Recti Camera::isoSpaceRectToScreen(Rectf r) const
{
    const float z = m_zoom * m_renderScale;
    return {
        (int)std::round((r.x - m_offset.x) * z),
        (int)std::round((r.y - m_offset.y) * z),
        (int)std::round(r.w * z),
        (int)std::round(r.h * z)};
}

// =============================================================================
// Control
// =============================================================================

void Camera::pan(Vec2f d)
{
    if (!std::isfinite(d.x) || !std::isfinite(d.y))
    {
        LOG_WARN("Camera", "Ignoring non-finite pan delta");
        return;
    }
    m_offset += d;
    clampToBounds();
}

void Camera::setOffset(Vec2f offset)
{
    if (!std::isfinite(offset.x) || !std::isfinite(offset.y))
    {
        LOG_WARN("Camera", "Ignoring non-finite offset");
        return;
    }
    m_offset = offset;
}

void Camera::follow(Vec2f cursor, float threshold, Vec2f size, float dt)
{
    if (!std::isfinite(cursor.x) || !std::isfinite(cursor.y) ||
        !std::isfinite(threshold) || !std::isfinite(size.x) ||
        !std::isfinite(size.y) || !std::isfinite(dt) ||
        threshold <= 0.f || dt <= 0.f || size.x <= 0.f || size.y <= 0.f)
        return;

    Vec2f dir{0.f, 0.f};
    float inv = 1.f / std::max(threshold, 0.0001f);

    if (cursor.x < threshold)
        dir.x = -(threshold - cursor.x) * inv;
    else if (cursor.x > size.x - threshold)
        dir.x = (cursor.x - (size.x - threshold)) * inv;

    if (cursor.y < threshold)
        dir.y = -(threshold - cursor.y) * inv;
    else if (cursor.y > size.y - threshold)
        dir.y = (cursor.y - (size.y - threshold)) * inv;

    float len2 = dir.x * dir.x + dir.y * dir.y;
    if (len2 > 1e-6f)
    {
        float invLen = 1.f / std::sqrt(len2);
        dir.x *= invLen;
        dir.y *= invLen;
    }

    m_offset += dir * m_edgePanSpeed * dt;
}

void Camera::trackTarget(Vec2f target, Vec2f screenSize, float dt)
{
    if (!std::isfinite(target.x) || !std::isfinite(target.y) ||
        !std::isfinite(screenSize.x) || !std::isfinite(screenSize.y) ||
        !std::isfinite(dt) || screenSize.x < 0.f || screenSize.y < 0.f || dt <= 0.f)
        return;

    float z = std::max(m_zoom, 0.0001f) * m_renderScale;

    Vec2f desired{
        target.x - (screenSize.x * 0.5f) / z,
        target.y - (screenSize.y * 0.5f) / z};

    float tau = std::max(m_followDuration, 0.0001f);
    float a = clamp01(applyEasing(m_followEasing, 1.f - std::exp(-dt / tau)));

    m_offset.x = lerp(m_offset.x, desired.x, a);
    m_offset.y = lerp(m_offset.y, desired.y, a);
}

// =============================================================================
// Bounds (ONLY mapW/mapH system)
// =============================================================================

void Camera::rebuildBoundsCache()
{
    if (!hasMapBounds())
        return;

    const int w = (int)m_mapBounds.w;
    const int h = (int)m_mapBounds.h;

    if (w <= 0 || h <= 0)
        return;

    Vec2f c00 = tileToIso(rotateTile({0, 0}), m_tileW, m_tileH);
    Vec2f c10 = tileToIso(rotateTile({w - 1, 0}), m_tileW, m_tileH);
    Vec2f c01 = tileToIso(rotateTile({0, h - 1}), m_tileW, m_tileH);
    Vec2f c11 = tileToIso(rotateTile({w - 1, h - 1}), m_tileW, m_tileH);

    m_boundsMin.x = std::min({c00.x, c10.x, c01.x, c11.x});
    m_boundsMin.y = std::min({c00.y, c10.y, c01.y, c11.y});
    m_boundsMax.x = std::max({c00.x, c10.x, c01.x, c11.x});
    m_boundsMax.y = std::max({c00.y, c10.y, c01.y, c11.y});

    // Expand to the tiles' true diamond extents. The corners above are tile
    // origins; each diamond spans half a tile width around its origin
    // horizontally and reaches a full tile height below it. Without this the
    // clamp pins the camera before edge/corner tiles (and the units standing
    // on them) are fully on screen.
    m_boundsMin.x -= m_tileW * 0.5f;
    m_boundsMax.x += m_tileW * 0.5f;
    m_boundsMax.y += m_tileH;

    // Art the caller reports above the top anchors (raised/stacked tiles, plus
    // however far a tile's own surface reaches above its anchor). It only ever
    // extends upward, so only the top bound moves.
    m_boundsMin.y -= m_boundsTopExtra;
}

void Camera::setMapBoundsTopExtra(float worldUnits)
{
    if (!std::isfinite(worldUnits))
    {
        LOG_WARN("Camera", "Ignoring non-finite map bounds extension");
        return;
    }
    const float clamped = std::max(worldUnits, 0.f);
    if (clamped == m_boundsTopExtra)
        return;

    m_boundsTopExtra = clamped;
    rebuildBoundsCache();
}

Vec2f Camera::visibleWorldSize() const
{
    const float z = std::max(m_zoom, 0.0001f) * m_renderScale;
    return {m_viewportSize.x / z, m_viewportSize.y / z};
}

// Bounding rectangle of the projected map, padded so unit sprites (drawn above
// their tiles) stay on screen at the edges. The margin is configured in screen
// pixels (see setMapBoundsMargin) so it stays constant on screen at any zoom.
// Symmetric padding never moves small-map centering. X and Y are independent:
// sprites overhang a tile vertically far more than horizontally.
Rectf Camera::paddedBounds() const
{
    const float z = std::max(m_zoom, 0.0001f) * m_renderScale;
    const Vec2f pad = m_boundsMarginPixels / z;
    return {m_boundsMin.x - pad.x, m_boundsMin.y - pad.y,
            m_boundsMax.x - m_boundsMin.x + 2.f * pad.x,
            m_boundsMax.y - m_boundsMin.y + 2.f * pad.y};
}

Camera::PanAxes Camera::getPanAxes() const
{
    if (!hasMapBounds())
        return {};

    const Rectf map = paddedBounds();
    const Vec2f view = visibleWorldSize();
    return {map.w > view.x, map.h > view.y};
}

void Camera::clampToBounds(SmallMapFit fit)
{
    if (!hasMapBounds())
        return;

    const Rectf map = paddedBounds();
    const Vec2f view = visibleWorldSize();

    // Frame mode decides on the unpadded extent (see SmallMapFit): a map that
    // fits the viewport on its own is framed, margin or not. The centring term
    // below is padding-symmetric, so it centres the art either way.
    const bool framing = fit == SmallMapFit::Frame;
    const bool centredX = framing ? m_boundsMax.x - m_boundsMin.x <= view.x : map.w <= view.x;
    const bool centredY = framing ? m_boundsMax.y - m_boundsMin.y <= view.y : map.h <= view.y;

    // Centre a fitting axis; otherwise keep the map AABB covering the viewport.
    m_offset.x = centredX ? map.x + (map.w - view.x) * 0.5f
                          : std::clamp(m_offset.x, map.x, map.x + map.w - view.x);
    m_offset.y = centredY ? map.y + (map.h - view.y) * 0.5f
                          : std::clamp(m_offset.y, map.y, map.y + map.h - view.y);
}

// =============================================================================
// Zoom
// =============================================================================

void Camera::setZoom(float zoom)
{
    if (!std::isfinite(zoom))
    {
        LOG_WARN("Camera", "Ignoring non-finite zoom");
        return;
    }
    m_zoom = std::clamp(zoom, 0.25f, 4.0f);
}

void Camera::setZoom(float zoom, Vec2f focalScreenPos)
{
    if (!std::isfinite(zoom) || !std::isfinite(focalScreenPos.x) ||
        !std::isfinite(focalScreenPos.y))
    {
        LOG_WARN("Camera", "Ignoring non-finite focal zoom input");
        return;
    }
    zoom = std::clamp(zoom, 0.25f, 4.0f);

    const float oldZoom = std::max(m_zoom, 0.001f);
    const float zOld = oldZoom * m_renderScale;
    const float zNew = zoom * m_renderScale;

    Vec2f focalIso{
        focalScreenPos.x / zOld + m_offset.x,
        focalScreenPos.y / zOld + m_offset.y};

    m_zoom = zoom;

    m_offset = {
        focalIso.x - focalScreenPos.x / zNew,
        focalIso.y - focalScreenPos.y / zNew};
}

void Camera::zoomIn(float amount, Vec2f focalScreenPos)
{
    if (amount <= 0.f)
        return;
    setZoom(m_zoom + amount, focalScreenPos);
}

void Camera::zoomOut(float amount, Vec2f focalScreenPos)
{
    if (amount <= 0.f)
        return;
    setZoom(m_zoom - amount, focalScreenPos);
}

// =============================================================================
// Configuration
// =============================================================================

void Camera::setTileSize(int w, int h)
{
    m_tileW = std::max(1, w);
    m_tileH = std::max(1, h);
    rebuildBoundsCache();
}

void Camera::setMapSize(int mapWidth, int mapHeight)
{
    m_mapBounds = {0.f, 0.f, (float)mapWidth, (float)mapHeight};

    if (m_mapBounds.w <= 0.f || m_mapBounds.h <= 0.f)
    {
        m_boundsMin = {0.f, 0.f};
        m_boundsMax = {0.f, 0.f};
        return;
    }

    rebuildBoundsCache();
}

void Camera::setRotation(Rotation r)
{
    if (r == m_rotation)
        return;
    m_rotation = r;
    rebuildBoundsCache();
}

void Camera::rotateCW()
{
    m_rotation = static_cast<Rotation>((int(m_rotation) + 1) % 4);
    rebuildBoundsCache();
}

void Camera::rotateCCW()
{
    m_rotation = static_cast<Rotation>((int(m_rotation) + 3) % 4);
    rebuildBoundsCache();
}

void Camera::setFollowDuration(float s)
{
    if (!std::isfinite(s))
    {
        LOG_WARN("Camera", "Ignoring non-finite follow duration");
        return;
    }
    m_followDuration = std::max(s, 0.01f);
}

void Camera::setFollowEasing(FollowEasing e)
{
    m_followEasing = e;
}

void Camera::setEdgePanSpeed(float s)
{
    if (!std::isfinite(s))
    {
        LOG_WARN("Camera", "Ignoring non-finite edge pan speed");
        return;
    }
    m_edgePanSpeed = std::max(0.f, s);
}

void Camera::setMapBoundsMargin(Vec2f p)
{
    if (!std::isfinite(p.x) || !std::isfinite(p.y))
    {
        LOG_WARN("Camera", "Ignoring non-finite map bounds margin");
        return;
    }
    m_boundsMarginPixels = Vec2f{std::max(0.f, p.x), std::max(0.f, p.y)};
}

void Camera::setViewportSize(Vec2f screenSize)
{
    if (!std::isfinite(screenSize.x) || !std::isfinite(screenSize.y) ||
        screenSize.x < 0.f || screenSize.y < 0.f)
    {
        LOG_WARN("Camera", "Ignoring invalid viewport dimensions");
        return;
    }
    m_viewportSize = screenSize;
}

void Camera::setRenderScale(float scale)
{
    if (!std::isfinite(scale))
    {
        LOG_WARN("Camera", "Ignoring non-finite render scale");
        return;
    }
    m_renderScale = std::max(scale, 0.0001f);
}

bool Camera::isTileInsideMap(Vec2i tile) const
{
    const int w = (int)m_mapBounds.w;
    const int h = (int)m_mapBounds.h;

    return tile.x >= 0 &&
           tile.y >= 0 &&
           tile.x < w &&
           tile.y < h;
}