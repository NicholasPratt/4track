#pragma once

#include "Effects.h"

/**
    Presets for Hachi Studio's own effects and instruments.

    Factory presets are built in. Your presets are saved on this Mac, so every song sees
    them: one file each, in ~/Music/Hachi Studio/Presets/<effect name>/<preset name>.hachipreset.
    A preset that uses sounds (a sampler's samples, Drive's impulse response) keeps copies
    of them beside it, in a "<preset name> Sounds" folder, so it works in any song and
    survives the original files moving.
*/
namespace Presets
{
    inline constexpr const char* fileExtension = ".hachipreset";

    struct Info
    {
        juce::String name;
        bool factory = false;
        juce::File file;        // yours: the preset file
        juce::ValueTree tree;   // factory: the preset itself
        bool operator==(const Info& o) const { return name == o.name && factory == o.factory && file == o.file; }
    };

    /** Where your presets are kept. Tests point it somewhere else. */
    juce::File getRootFolder();
    void setRootFolder(const juce::File&);
    juce::File folderFor(const EffectPlugin&);

    /** Factory presets first (in their order), then yours (alphabetical). */
    std::vector<Info> list(EffectPlugin&);
    std::optional<Info> find(EffectPlugin&, const juce::String& name, bool factory);
    /** The preset the effect last loaded or saved, if it still exists. */
    std::optional<Info> current(EffectPlugin&);

    /** The preset's tree: read from its file, or the factory one. Invalid if unreadable. */
    juce::ValueTree load(const Info&);
    /** Where the preset's sounds are. */
    juce::File soundsFolder(const Info&, const juce::ValueTree&);

    bool apply(EffectPlugin&, const Info&, juce::String& error);
    /** Saves the effect's settings as one of your presets, replacing one of that name. */
    std::optional<Info> save(EffectPlugin&, const juce::String& name, juce::String& error);
    std::optional<Info> rename(EffectPlugin&, const Info&, const juce::String& newName, juce::String& error);
    /** Moves one of your presets (and its sounds) to the Trash. */
    bool remove(EffectPlugin&, const Info&);

    /** The name with characters a file name can't have taken out; empty if nothing is left. */
    juce::String cleanName(const juce::String&);

    /** The built-in presets of the effect's type (FactoryPresets.cpp). */
    std::vector<juce::ValueTree> factoryPresets(EffectPlugin&);
    /** Factory presets naming controls or states the effect doesn't have (for the tests). */
    juce::StringArray factoryPresetProblems(EffectPlugin&);
}
