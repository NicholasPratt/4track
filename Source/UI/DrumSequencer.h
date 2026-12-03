#pragma once

#include "../Project/Project.h"
#include "../Model/DrumPresets.h"

class DrumSampler;

/** A bank of 16-pad step patterns. Dragging a slot places a copy on a MIDI lane. */
class DrumSequencer : public juce::Component, public juce::DragAndDropContainer, private juce::Timer
{
public:
    DrumSequencer(AudioEngine&, Project&, DrumSampler&);
    ~DrumSequencer() override;

    static constexpr int kHeight = 380;
    static std::optional<int> draggedSlot(const juce::DragAndDropTarget::SourceDetails&);

    void refresh();
    void stopPreview();
    bool isPreviewing() const { return previewing; }
    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent&) override;

    using StepEdit = std::function<DrumPattern::Step(DrumPattern::Step)>;
    /** Adds the hit types, roll and roll ramp for a step; choosing one calls edit. */
    static void addStepItems(juce::PopupMenu&, DrumPattern::Step current, std::function<void(StepEdit)> edit);
    /** Makes a slider a swing value box. */
    static void setUpSwing(juce::Slider&);
    static void paintStep(juce::Graphics&, juce::Rectangle<float>, const DrumPattern::Step&);

private:
    class SlotButton;

    static constexpr int kPageSteps = 16;
    int firstStep() const { return page * kPageSteps; }
    int stepsPerBeat() const { return juce::jmax(1, pattern.stepsPerBar / 4); }
    int visibleSteps() const { return juce::jmin(kPageSteps, pattern.steps - firstStep()); }
    juce::Rectangle<int> gridArea() const;
    juce::Rectangle<int> cell(int pad, int column) const;
    void timerCallback() override;
    void editStep(int pad, int step, std::function<DrumPattern::Step(DrumPattern::Step)>);
    void commitSwing();
    void showStepMenu(int pad, int step);
    void showStylesMenu();
    /** Loads one part of a style into the selected slot, or all five into slots 1 to 5,
        first offering to change the time signature if the style's differs. */
    void loadStyle(const DrumPresets::Style&, std::optional<DrumPresets::Part>);
    void applyStyle(const DrumPresets::Style&, std::optional<DrumPresets::Part>);

    AudioEngine& engine;
    Project& project;
    DrumSampler& sampler;
    int selectedSlot = 0;
    int page = 0;
    int playingStep = -1;
    bool previewing = false;
    DrumPattern pattern;
    std::array<std::unique_ptr<SlotButton>, DrumPattern::kSlots> slots;
    juce::Slider length { juce::Slider::IncDecButtons, juce::Slider::TextBoxLeft };
    juce::Slider swing;
    bool draggingSwing = false;   // heard in the preview, but not kept until the mouse is let go
    juce::ComboBox pages, division;
    juce::TextButton clear { "Clear" }, preview { "Preview" }, styles { "Styles" };
};
