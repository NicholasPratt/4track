#pragma once

#include <juce_core/juce_core.h>
#include <juce_data_structures/juce_data_structures.h>

/**
    Hachi Studio was called 8track (and 4track before that), and the old name is in what it
    saved: effect types and properties in songs and presets, its settings, and its folders.
    This is the one place that still knows the old names.
*/
namespace LegacyNames
{
    /** Song files from before the rename, newest first. */
    inline constexpr const char* songFiles[] { "project.8track", "project.4track" };
    inline constexpr const char* songPatterns = "*.8track;*.4track";
    inline constexpr const char* artistAttribute = "eightTrackArtist";

    /** The song file in a folder from before the rename, or an empty File. */
    juce::File songFileIn(const juce::File& folder);

    /** Renames everything 8track put in a Tracktion Edit or a preset. Leaves text the user
        wrote (names, lyrics) alone. Already renamed XML isn't changed. */
    void upgrade(juce::XmlElement&);

    /** Where things were and where they go. */
    struct Folders
    {
        juce::File oldSettings, newSettings, oldPresets, newPresets, oldSongs, newSongs;
        static Folders standard();
    };

    /** Brings 8track's settings, presets and songs to Hachi Studio, where it has none yet.
        Settings and presets are copied; the songs folder is renamed. */
    juce::Result migrate(const Folders&);
    bool needsMigration(const Folders&);
    /** True while the old app is open (its songs folder mustn't move under it). */
    bool isOldAppRunning();
}
