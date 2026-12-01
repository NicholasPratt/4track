#pragma once

#include "Widgets.h"
#include "Shortcuts.h"
#include "../Project/DrumClip.h"

class DrumSampler;

/**
    The step editor for a MIDI clip on a Drum Sampler track, shown in the bottom panel where
    other MIDI clips get the piano roll. It edits the clip's own notes.

    Mouse:
      click a step        none, hit, accent, flam, ghost, none
      right-click a step  choose its hit type, roll and roll ramp
      click a pad's name  hear it
      wheel / scroll bar  move through a long clip
*/
class DrumClipEditor : public juce::Component, private juce::ScrollBar::Listener
{
public:
    DrumClipEditor(AudioEngine&, Project&);
    ~DrumClipEditor() override;

    /** The Drum Sampler that plays this clip (an Arrangement clip id), or nullptr. */
    static DrumSampler* samplerFor(const AudioEngine&, const Project&, juce::int64 clipId);

    void setClip(juce::int64 clipId);
    juce::int64 getClipId() const { return clipId; }
    /** Call after the project changes: closes if the clip has gone, and hands over to the
        piano roll if its track no longer has a Drum Sampler. */
    void refresh();

    std::function<void()> onClose;
    std::function<void(juce::int64)> onShowPianoRoll;

    void performShortcut(Shortcuts::Command);

    /** Where a step is drawn (steps count from the start of the clip's content). */
    juce::Rectangle<int> cellBounds(int pad, int step) const;

    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    static constexpr int kMinHeight = 200;

private:
    te::MidiClip* clip() const { return project.getMidiClip(clipId); }
    bool canEdit() const { return engine.getState() != AudioEngine::State::Recording; }
    juce::Rectangle<int> gridArea() const;
    juce::Range<int> clipSteps() const;   // the steps the clip plays any of
    bool isEditable(int step) const;      // false for one the clip's start cuts into
    void updateScroll();
    void scrollBarMoved(juce::ScrollBar*, double) override;
    void editStep(int pad, int step, const std::function<DrumPattern::Step(DrumPattern::Step)>&);
    void showStepMenu(int pad, int step);

    AudioEngine& engine;
    Project& project;
    juce::int64 clipId = 0;
    int stepsPerBar = DrumPattern::kDefaultStepsPerBar;
    int firstStep = 0, visibleSteps = 16;
    juce::ComboBox division;
    juce::Slider swing;
    juce::TextButton clearButton { "Clear" }, notesButton { "Piano Roll" }, closeButton { "Close" };
    juce::ScrollBar scroll { false };
};
