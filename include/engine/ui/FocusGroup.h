#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

#include "engine/ui/IFocusable.h"

class FocusGroup
{
public:
    template <typename Container>
    void reset(Container &items)
    {
        const int previous = m_selectedIndex;
        m_items.clear();
        m_selectedIndex = -1;

        for (auto &item : items)
            m_items.push_back(makeEntry(&item));

        if (previous >= 0 && previous < static_cast<int>(m_items.size()))
            m_selectedIndex = previous;

        refresh();
    }

    void clear()
    {
        m_items.clear();
        m_selectedIndex = -1;
    }

    void refresh() const
    {
        pruneExpired();
        if (m_items.empty())
        {
            m_selectedIndex = -1;
            return;
        }

        if (m_selectedIndex < 0 || m_selectedIndex >= static_cast<int>(m_items.size()))
            m_selectedIndex = findFirstEnabledIndex();
        else if (!m_items[m_selectedIndex].item->isEnabled())
            m_selectedIndex = findNextEnabledIndex(1, true);

        applySelection();
    }

    void focusPrevious()
    {
        refresh();
        if (m_items.empty())
            return;

        m_selectedIndex = findNextEnabledIndex(-1, m_wrap);
        applySelection();
    }

    void focusNext()
    {
        refresh();
        if (m_items.empty())
            return;

        m_selectedIndex = findNextEnabledIndex(1, m_wrap);
        applySelection();
    }

    // When wrap is disabled, focusPrevious/focusNext stop at the nearest
    // enabled item at the ends instead of cycling through the whole group.
    // Enabled by default; menus that should not wrap (e.g. a fixed action
    // list) can turn it off per group.
    void setWrap(bool enabled) { m_wrap = enabled; }
    [[nodiscard]] bool wrap() const { return m_wrap; }

    [[nodiscard]] bool activateSelected() const
    {
        refresh();
        if (m_selectedIndex < 0)
            return false;

        return m_items[m_selectedIndex].item->activate();
    }

    // For polymorphic/pointer-owned items (e.g. std::vector<std::unique_ptr<IFocusable>>)
    // that reset()'s address-of-value template can't handle directly.
    void resetFromPointers(std::vector<IFocusable *> items)
    {
        const int previous = m_selectedIndex;
        m_items.clear();
        m_selectedIndex = -1;

        for (IFocusable *item : items)
            m_items.push_back(makeEntry(item));

        if (previous >= 0 && previous < static_cast<int>(m_items.size()))
            m_selectedIndex = previous;

        refresh();
    }

    [[nodiscard]] bool handleSelectedLeft() const
    {
        refresh();
        return m_selectedIndex >= 0 && m_items[m_selectedIndex].item->handleLeft();
    }

    [[nodiscard]] bool handleSelectedRight() const
    {
        refresh();
        return m_selectedIndex >= 0 && m_items[m_selectedIndex].item->handleRight();
    }

    [[nodiscard]] int getSelectedIndex() const
    {
        refresh();
        return m_selectedIndex;
    }

    [[nodiscard]] bool empty() const
    {
        pruneExpired();
        return m_items.empty();
    }

    [[nodiscard]] std::size_t size() const
    {
        pruneExpired();
        return m_items.size();
    }

private:
    struct Entry
    {
        IFocusable *item;
        std::weak_ptr<const std::uint8_t> lifetimeToken;
    };

    static Entry makeEntry(IFocusable *item)
    {
        return {item, item ? item->m_lifetimeToken : std::weak_ptr<const std::uint8_t>{}};
    }

    static bool isAlive(const Entry &entry)
    {
        return entry.item != nullptr && !entry.lifetimeToken.expired();
    }

    void pruneExpired() const
    {
        for (std::size_t i = 0; i < m_items.size();)
        {
            if (isAlive(m_items[i]))
            {
                ++i;
                continue;
            }

            if (m_selectedIndex > static_cast<int>(i))
                --m_selectedIndex;
            m_items.erase(m_items.begin() + static_cast<std::ptrdiff_t>(i));
        }
    }

    [[nodiscard]] int findFirstEnabledIndex() const
    {
        for (int index = 0; index < static_cast<int>(m_items.size()); ++index)
        {
            const Entry &entry = m_items[static_cast<std::size_t>(index)];
            if (isAlive(entry) && entry.item->isEnabled())
                return index;
        }

        return -1;
    }

    [[nodiscard]] int findNextEnabledIndex(int direction, bool wrap) const
    {
        if (m_items.empty())
            return -1;

        const int count = static_cast<int>(m_items.size());
        const int currentIndex = m_selectedIndex;

        if (currentIndex < 0 || currentIndex >= count)
            return findFirstEnabledIndex();

        if (!wrap)
        {
            const int step = direction < 0 ? -1 : 1;
            for (int candidate = currentIndex + step; candidate >= 0 && candidate < count; candidate += step)
            {
                const Entry &entry = m_items[static_cast<std::size_t>(candidate)];
                if (isAlive(entry) && entry.item->isEnabled())
                    return candidate;
            }
            return currentIndex;
        }

        const int stepDirection = direction < 0 ? -1 : 1;
        int cursor = currentIndex + stepDirection;
        for (int step = 0; step < count; ++step)
        {
            if (cursor < 0)
                cursor = count - 1;
            else if (cursor >= count)
                cursor = 0;

            const Entry &entry = m_items[static_cast<std::size_t>(cursor)];
            if (isAlive(entry) && entry.item->isEnabled())
                return cursor;
            cursor += stepDirection;
        }

        return -1;
    }

    void applySelection() const
    {
        for (int i = 0; i < static_cast<int>(m_items.size()); ++i)
        {
            Entry &entry = m_items[static_cast<std::size_t>(i)];
            if (isAlive(entry))
                entry.item->setSelected(i == m_selectedIndex);
        }
    }

    mutable std::vector<Entry> m_items;
    mutable int m_selectedIndex = -1;
    bool m_wrap = true;
};
