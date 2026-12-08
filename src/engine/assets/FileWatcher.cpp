#include "engine/assets/FileWatcher.h"
#include "engine/core/Log.h"

#include <algorithm>
#include <string>
#include <system_error>

namespace
{
    std::filesystem::path normalisePath(const std::filesystem::path &path)
    {
        std::error_code ec;
        const auto canonical = std::filesystem::canonical(path, ec);
        if (!ec)
            return canonical;

        const auto weaklyCanonical = std::filesystem::weakly_canonical(path, ec);
        if (!ec)
            return weaklyCanonical;

        const std::string message = ec.message();
        const std::string pathText = path.string();
        LOG_ERROR("FileWatcher", "Could not normalize '%s': %s", pathText.c_str(), message.c_str());

        const auto absolute = std::filesystem::absolute(path, ec);
        if (!ec)
            return absolute.lexically_normal();
        return path.lexically_normal();
    }

    std::chrono::milliseconds clampDebounce(std::chrono::milliseconds debounce)
    {
        return debounce < std::chrono::milliseconds{0}
                   ? std::chrono::milliseconds{0}
                   : debounce;
    }

    void logFilesystemError(
        const char *operation,
        const std::filesystem::path &path,
        const std::error_code &error)
    {
        const std::string pathText = path.string();
        const std::string message = error.message();
        LOG_ERROR("FileWatcher", "%s failed for '%s': %s", operation, pathText.c_str(), message.c_str());
    }

    bool collectDirectory(
        const std::filesystem::path &directory,
        bool recursive,
        std::unordered_map<std::filesystem::path, std::filesystem::file_time_type> &snapshot)
    {
        std::error_code ec;
        if (!std::filesystem::exists(directory, ec))
        {
            if (ec)
                logFilesystemError("Checking directory", directory, ec);
            return !ec;
        }

        if (recursive)
        {
            std::filesystem::recursive_directory_iterator iter(directory, ec);
            if (ec)
            {
                logFilesystemError("Opening directory", directory, ec);
                return false;
            }

            const std::filesystem::recursive_directory_iterator end;
            while (iter != end)
            {
                const auto entryPath = iter->path();
                const bool regular = iter->is_regular_file(ec);
                if (ec)
                {
                    logFilesystemError("Inspecting entry", entryPath, ec);
                    return false;
                }
                if (regular)
                {
                    const auto time = iter->last_write_time(ec);
                    if (ec)
                    {
                        logFilesystemError("Reading modification time", entryPath, ec);
                        return false;
                    }
                    snapshot.emplace(entryPath, time);
                }

                iter.increment(ec);
                if (ec)
                {
                    logFilesystemError("Iterating directory", directory, ec);
                    return false;
                }
            }
        }
        else
        {
            std::filesystem::directory_iterator iter(directory, ec);
            if (ec)
            {
                logFilesystemError("Opening directory", directory, ec);
                return false;
            }

            const std::filesystem::directory_iterator end;
            while (iter != end)
            {
                const auto entryPath = iter->path();
                const bool regular = iter->is_regular_file(ec);
                if (ec)
                {
                    logFilesystemError("Inspecting entry", entryPath, ec);
                    return false;
                }
                if (regular)
                {
                    const auto time = iter->last_write_time(ec);
                    if (ec)
                    {
                        logFilesystemError("Reading modification time", entryPath, ec);
                        return false;
                    }
                    snapshot.emplace(entryPath, time);
                }

                iter.increment(ec);
                if (ec)
                {
                    logFilesystemError("Iterating directory", directory, ec);
                    return false;
                }
            }
        }

        return true;
    }
}

FileWatcher::FileWatcher() = default;

FileWatcher::FileWatcher(std::chrono::milliseconds debounce)
    : m_debounce(clampDebounce(debounce))
{
}

void FileWatcher::watchFile(const std::filesystem::path &filePath)
{
    const auto normalised = normalisePath(filePath);
    for (const auto &entry : m_entries)
        if (entry.path == normalised)
            return;

    WatchEntry entry;
    entry.path = normalised;
    (void)snapshotFile(entry);
    m_entries.push_back(std::move(entry));
}

void FileWatcher::watchDirectory(const std::filesystem::path &directoryPath, bool recursive)
{
    const auto normalised = normalisePath(directoryPath);
    for (const auto &entry : m_entries)
        if (entry.path == normalised)
            return;

    WatchEntry entry;
    entry.path = normalised;
    entry.isDirectory = true;
    entry.recursive = recursive;
    (void)snapshotDirectory(entry);
    m_entries.push_back(std::move(entry));
}

void FileWatcher::unwatch(const std::filesystem::path &path)
{
    const auto normalised = normalisePath(path);
    m_entries.erase(
        std::remove_if(m_entries.begin(), m_entries.end(),
                       [&normalised](const WatchEntry &entry)
                       { return entry.path == normalised; }),
        m_entries.end());
}

void FileWatcher::setChangeCallback(ChangeCallback callback)
{
    m_changeCallback = std::move(callback);
}

void FileWatcher::setDebounce(std::chrono::milliseconds debounce)
{
    m_debounce = clampDebounce(debounce);
}

std::chrono::milliseconds FileWatcher::getDebounce() const
{
    return m_debounce;
}

void FileWatcher::poll()
{
    const auto now = std::chrono::steady_clock::now();
    std::vector<PendingEvent> pendingEvents;

    for (auto &entry : m_entries)
    {
        if (entry.isDirectory)
            pollDirectoryEntry(entry, now, pendingEvents);
        else
            pollFileEntry(entry, now, pendingEvents);
    }

    for (auto &entry : m_entries)
    {
        for (auto pending = entry.pendingChanges.begin(); pending != entry.pendingChanges.end();)
        {
            if (now - pending->second.lastObservedChange >= m_debounce)
            {
                pendingEvents.push_back({pending->first, pending->second.type});
                pending = entry.pendingChanges.erase(pending);
            }
            else
                ++pending;
        }
    }

    if (m_changeCallback)
    {
        for (const auto &event : pendingEvents)
            m_changeCallback(event.path, event.type);
    }
}

void FileWatcher::clear()
{
    m_entries.clear();
}

bool FileWatcher::snapshotFile(WatchEntry &entry) const
{
    std::error_code ec;
    const bool exists = std::filesystem::exists(entry.path, ec);
    if (ec)
    {
        logFilesystemError("Checking file", entry.path, ec);
        return false;
    }
    if (!exists)
        return true;

    const auto time = std::filesystem::last_write_time(entry.path, ec);
    if (ec)
    {
        logFilesystemError("Reading modification time", entry.path, ec);
        return false;
    }

    entry.fileTimestamps.emplace(entry.path, time);
    return true;
}

bool FileWatcher::snapshotDirectory(WatchEntry &entry) const
{
    std::unordered_map<std::filesystem::path, std::filesystem::file_time_type> snapshot;
    if (!collectDirectory(entry.path, entry.recursive, snapshot))
        return false;

    entry.fileTimestamps = std::move(snapshot);
    return true;
}

void FileWatcher::recordChange(
    WatchEntry &entry,
    const std::filesystem::path &path,
    ChangeType type,
    std::chrono::steady_clock::time_point now)
{
    const auto pending = entry.pendingChanges.find(path);
    if (pending == entry.pendingChanges.end())
    {
        entry.pendingChanges.emplace(path, WatchEntry::PendingChange{type, now});
        return;
    }

    auto &change = pending->second;
    if (change.type == ChangeType::Added && type == ChangeType::Removed)
    {
        entry.pendingChanges.erase(pending);
        return;
    }
    if (change.type == ChangeType::Added)
        change.type = ChangeType::Added;
    else if (change.type == ChangeType::Removed && type == ChangeType::Added)
        change.type = ChangeType::Modified;
    else
        change.type = type;

    change.lastObservedChange = now;
}

void FileWatcher::pollFileEntry(
    WatchEntry &entry,
    std::chrono::steady_clock::time_point now,
    std::vector<PendingEvent> &)
{
    std::error_code ec;
    const bool exists = std::filesystem::exists(entry.path, ec);
    if (ec)
    {
        logFilesystemError("Checking file", entry.path, ec);
        return;
    }

    const auto tracked = entry.fileTimestamps.find(entry.path);
    const bool wasTracked = tracked != entry.fileTimestamps.end();
    if (!exists)
    {
        if (wasTracked)
        {
            entry.fileTimestamps.erase(tracked);
            recordChange(entry, entry.path, ChangeType::Removed, now);
        }
        return;
    }

    const auto currentTime = std::filesystem::last_write_time(entry.path, ec);
    if (ec)
    {
        logFilesystemError("Reading modification time", entry.path, ec);
        return;
    }

    if (!wasTracked)
    {
        entry.fileTimestamps.emplace(entry.path, currentTime);
        recordChange(entry, entry.path, ChangeType::Added, now);
    }
    else if (tracked->second != currentTime)
    {
        tracked->second = currentTime;
        recordChange(entry, entry.path, ChangeType::Modified, now);
    }
}

void FileWatcher::pollDirectoryEntry(
    WatchEntry &entry,
    std::chrono::steady_clock::time_point now,
    std::vector<PendingEvent> &)
{
    std::unordered_map<std::filesystem::path, std::filesystem::file_time_type> current;
    if (!collectDirectory(entry.path, entry.recursive, current))
        return;

    for (const auto &[path, currentTime] : current)
    {
        const auto tracked = entry.fileTimestamps.find(path);
        if (tracked == entry.fileTimestamps.end())
        {
            entry.fileTimestamps.emplace(path, currentTime);
            recordChange(entry, path, ChangeType::Added, now);
        }
        else if (tracked->second != currentTime)
        {
            tracked->second = currentTime;
            recordChange(entry, path, ChangeType::Modified, now);
        }
    }

    for (auto tracked = entry.fileTimestamps.begin(); tracked != entry.fileTimestamps.end();)
    {
        if (current.find(tracked->first) == current.end())
        {
            const auto path = tracked->first;
            tracked = entry.fileTimestamps.erase(tracked);
            recordChange(entry, path, ChangeType::Removed, now);
        }
        else
            ++tracked;
    }
}
