#pragma once

#include <memory>
#include <cstdint>

class FocusGroup;

class IFocusable
{
public:
    virtual ~IFocusable() = default;

    IFocusable() = default;
    IFocusable(const IFocusable &)
        : m_lifetimeToken(std::make_shared<const std::uint8_t>(0))
    {
    }
    IFocusable(IFocusable &&)
        : m_lifetimeToken(std::make_shared<const std::uint8_t>(0))
    {
    }
    IFocusable &operator=(const IFocusable &) { return *this; }
    IFocusable &operator=(IFocusable &&) { return *this; }

    virtual bool activate() const = 0;
    virtual void setSelected(bool selected) = 0;
    virtual bool isEnabled() const = 0;

    // Optional: controls that support left/right adjustment (sliders,
    // cycled values). Buttons and other simple focusables ignore this —
    // the default reports "not handled".
    virtual bool handleLeft() { return false; }
    virtual bool handleRight() { return false; }

private:
    friend class FocusGroup;

    std::shared_ptr<const std::uint8_t> m_lifetimeToken =
        std::make_shared<const std::uint8_t>(0);
};