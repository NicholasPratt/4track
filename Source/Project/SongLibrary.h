#pragma once

#include <juce_data_structures/juce_data_structures.h>
#include <map>
#include <vector>

/**
    The songs Hachi Studio knows about, for the File menu: the ones opened or saved lately, and all
    of them by artist. Those are the projects in the projects folder, plus any elsewhere that
    have been opened or saved. The lists of folders are kept in the settings; the artists are
    read from the projects themselves, so they're right for songs copied from another Mac.
*/
class SongLibrary
{
public:
    struct Song
    {
        juce::File folder;
        juce::String name, artist;   // artist may be empty
    };
    struct Artist
    {
        juce::String name;           // empty: the songs without one
        std::vector<Song> songs;
    };

    SongLibrary(const juce::File& projectsRoot, juce::PropertiesFile&);

    /** Call after a song is opened or saved: puts it at the top of the recent songs. */
    void songUsed(const juce::File& folder);
    /** Call after a song's folder is renamed: it keeps its place in the lists. */
    void songMoved(const juce::File& from, const juce::File& to);
    void clearRecent();

    /** Looks at the disk again. Cheap: only projects that changed since last time are read. */
    void refresh();

    /** Most recent first. Songs that can't be found now (e.g. on an unplugged drive) are left out. */
    std::vector<Song> recent() const;
    /** In alphabetical order; songs without an artist come last. */
    std::vector<Artist> artists() const;
    juce::StringArray artistNames() const;

    /** What to call a song in a menu under its artist: "Artist - Song" is just "Song" there. */
    static juce::String nameUnderArtist(const Song&);
    /** What to call a song in a menu with all artists. */
    static juce::String nameWithArtist(const Song&);

    /** The artist saved in a project, without opening the project. */
    static juce::String readArtist(const juce::File& projectFile);
    /** The project file in a folder, or a file that doesn't exist. */
    static juce::File projectFileIn(const juce::File& folder);

    static constexpr int kMaxRecent = 10;

private:
    struct Read { juce::Time modified; juce::int64 size = 0; juce::String artist; };

    juce::StringArray stored(const char* key) const;
    void store(const char* key, const juce::StringArray&);
    void add(const juce::File& folder);

    juce::File root;
    juce::PropertiesFile& settings;
    std::vector<Song> songs;
    std::map<juce::String, Read> cache;   // by project file path
};
