#include "SongLibrary.h"
#include "Project.h"
#include "LegacyNames.h"
#include <algorithm>

namespace
{
    constexpr const char* kRecentKey = "recentSongs";
    constexpr const char* kKnownKey = "knownSongs";
}

SongLibrary::SongLibrary(const juce::File& projectsRoot, juce::PropertiesFile& props)
    : root(projectsRoot), settings(props)
{
    refresh();
}

juce::StringArray SongLibrary::stored(const char* key) const
{
    auto lines = juce::StringArray::fromLines(settings.getValue(key));
    lines.removeEmptyStrings();
    return lines;
}

void SongLibrary::store(const char* key, const juce::StringArray& paths)
{
    settings.setValue(key, paths.joinIntoString("\n"));
    settings.saveIfNeeded();
}

void SongLibrary::songUsed(const juce::File& folder)
{
    const auto path = folder.getFullPathName();
    auto recentPaths = stored(kRecentKey);
    for (int i = recentPaths.size(); --i >= 0;)
        if (juce::File(recentPaths[i]) == folder)
            recentPaths.remove(i);
    recentPaths.insert(0, path);
    // More than are shown, so songs on an unplugged drive don't push the others out.
    recentPaths.removeRange(kMaxRecent * 3, recentPaths.size());
    store(kRecentKey, recentPaths);

    auto known = stored(kKnownKey);
    if (!known.contains(path))
    {
        known.add(path);
        store(kKnownKey, known);
    }
    refresh();
}

void SongLibrary::songMoved(const juce::File& from, const juce::File& to)
{
    for (const auto* key : { kRecentKey, kKnownKey })
    {
        auto paths = stored(key);
        for (auto& path : paths)
            if (juce::File(path) == from)
                path = to.getFullPathName();
        paths.removeDuplicates(false);
        store(key, paths);
    }
    refresh();
}

void SongLibrary::clearRecent()
{
    store(kRecentKey, {});
}

juce::File SongLibrary::projectFileIn(const juce::File& folder)
{
    const auto file = folder.getChildFile(Project::kProjectFileName);
    return file.existsAsFile() ? file : LegacyNames::songFileIn(folder);
}

juce::String SongLibrary::readArtist(const juce::File& projectFile)
{
    // A song's project file can be big (plugin states); the artist is in its first tag.
    juce::FileInputStream in(projectFile);
    if (!in.openedOk())
        return {};
    juce::MemoryBlock head;
    in.readIntoMemoryBlock(head, 64 * 1024);
    const auto text = juce::String::fromUTF8(static_cast<const char*>(head.getData()), static_cast<int>(head.getSize()));
    const auto tag = text.fromFirstOccurrenceOf("<EDIT ", true, false).upToFirstOccurrenceOf(">", false, false);
    if (tag.isEmpty())
        return {};
    const auto xml = juce::XmlDocument::parse(tag.trimCharactersAtEnd("/") + "/>");
    return xml != nullptr ? xml->getStringAttribute(Project::artistID, xml->getStringAttribute(LegacyNames::artistAttribute)).trim()
                          : juce::String();
}

void SongLibrary::add(const juce::File& folder)
{
    const auto file = projectFileIn(folder);
    if (!file.existsAsFile())
        return;
    for (const auto& song : songs)
        if (song.folder == folder)
            return;

    const auto modified = file.getLastModificationTime();
    const auto size = file.getSize();
    auto [it, isNew] = cache.try_emplace(file.getFullPathName());
    if (isNew || it->second.modified != modified || it->second.size != size)
        it->second = { modified, size, readArtist(file) };
    songs.push_back({ folder, folder.getFileName(), it->second.artist });
}

void SongLibrary::refresh()
{
    songs.clear();
    const auto folders = [](const juce::File& f)
    {
        return f.findChildFiles(juce::File::findDirectories | juce::File::ignoreHiddenFiles, false);
    };
    for (const auto& folder : folders(root))
    {
        if (projectFileIn(folder).existsAsFile())
            add(folder);
        else
            for (const auto& inner : folders(folder))   // e.g. songs kept in a folder per artist
                add(inner);
    }
    for (const auto& path : stored(kKnownKey))
        add(juce::File(path));
}

std::vector<SongLibrary::Song> SongLibrary::recent() const
{
    std::vector<Song> result;
    for (const auto& path : stored(kRecentKey))
        for (const auto& song : songs)
            if (song.folder == juce::File(path) && static_cast<int>(result.size()) < kMaxRecent)
                result.push_back(song);
    return result;
}

std::vector<SongLibrary::Artist> SongLibrary::artists() const
{
    std::vector<Artist> result;
    for (const auto& song : songs)
    {
        auto it = std::find_if(result.begin(), result.end(),
                               [&](const Artist& a) { return a.name.equalsIgnoreCase(song.artist); });
        if (it == result.end())
            it = result.insert(result.end(), { song.artist, {} });
        it->songs.push_back(song);
    }
    for (auto& artist : result)
        std::sort(artist.songs.begin(), artist.songs.end(), [](const Song& a, const Song& b)
        {
            const int order = nameUnderArtist(a).compareNatural(nameUnderArtist(b));
            return order != 0 ? order < 0 : a.folder.getFullPathName() < b.folder.getFullPathName();
        });
    std::sort(result.begin(), result.end(), [](const Artist& a, const Artist& b)
    {
        if (a.name.isEmpty() != b.name.isEmpty())
            return b.name.isEmpty();
        return a.name.compareNatural(b.name) < 0;
    });
    return result;
}

juce::StringArray SongLibrary::artistNames() const
{
    juce::StringArray names;
    for (const auto& artist : artists())
        if (artist.name.isNotEmpty())
            names.add(artist.name);
    return names;
}

juce::String SongLibrary::nameUnderArtist(const Song& song)
{
    const auto prefix = song.artist + " - ";
    if (song.artist.isNotEmpty() && song.name.startsWithIgnoreCase(prefix) && song.name.length() > prefix.length())
        return song.name.substring(prefix.length());
    return song.name;
}

juce::String SongLibrary::nameWithArtist(const Song& song)
{
    return song.artist.isEmpty() ? song.name : nameUnderArtist(song) + " - " + song.artist;
}
