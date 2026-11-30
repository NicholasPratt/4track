#pragma once

#include "Theme.h"
#include "../Project/Project.h"

/** Chooses the tracks to bounce, the track they go to and what happens to them afterwards. */
class BounceDialog : public juce::Component
{
public:
    BounceDialog(AudioEngine&, Project&);

    std::function<void(Project::BounceSettings)> onBounce;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    Project::BounceSettings settings() const;
    void update();
    void close();
    bool hasClips(int track) const { return !project.getArrangement().tracks[(size_t) track].empty(); }

    AudioEngine& engine;
    Project& project;
    std::array<juce::ToggleButton, kNumTracks> sources;
    juce::ComboBox destination, after;
    juce::Label note;
    juce::TextButton cancel { "Cancel" }, bounce { "Bounce" };

    static constexpr int kRow = 26, kWidth = 400;
    juce::Rectangle<int> sourcesHeading, destinationHeading, afterHeading;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(BounceDialog)
};
