#pragma once

#include "../Audio/Presets.h"
#include <juce_gui_basics/juce_gui_basics.h>

/**
    The preset strip at the top of Hachi Studio's own effect and instrument windows:

        [<] [>]  [ Vocal Plate *          v ]  [Save]

    Click the name for the list (Factory, then Yours) and to save, rename or delete. The
    arrows step through the list. A * means the settings have changed since the preset
    was loaded or saved; Save keeps the change (or asks for a name for a factory preset).
*/
class PresetBar : public juce::Component, private juce::Timer
{
public:
    static constexpr int kHeight = 30;

    explicit PresetBar(EffectPlugin&);
    ~PresetBar() override;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void refresh();
    void showMenu();
    void step(int delta);
    void apply(const Presets::Info&);
    void save();
    void askForName(const juce::String& title, const juce::String& message, const juce::String& initial,
                    std::function<void(juce::String)> done);
    void saveAs();
    void renameCurrent();
    void removeCurrent();
    void showError(const juce::String& title, const juce::String& message);

    EffectPlugin& effect;
    juce::TextButton previous { "<" }, next { ">" }, name, saveButton { "Save" };

    // What the * is measured against: the current preset's tree, reloaded when it changes.
    juce::String loadedName;
    bool loadedFactory = false;
    juce::Time loadedTime;
    juce::ValueTree loadedTree;
    juce::File loadedSounds;
    std::unique_ptr<juce::AlertWindow> dialog;
};
