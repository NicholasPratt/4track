#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

/**
    The opening animation: the eight tracks' colour stripes slide in from both sides, what
    isn't lettering closes up to spell Hachi Studio, and the lettering fades to white on
    black. It stays there while the app loads (onWhite), until dissolve() reveals it: two
    seconds in all, plus loading. Click or press a key to skip ahead to the white.
*/
class StartupSplash : public juce::Component
{
public:
    StartupSplash();

    void show();       // on the desktop, and starts
    void dissolve();   // fades the window away, then calls onFinished

    std::function<void()> onWhite, onFinished;

    static constexpr int kWidth = 900, kHeight = 190;
    static constexpr double kFadeStart = 1.25, kWhiteAt = 1.6, kPlaySeconds = 1.7, kDissolveSeconds = 0.3;
    /** Draws the animation at a time in seconds. */
    static void paintFrame(juce::Graphics&, juce::Rectangle<float>, double seconds);

    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override { skip(); }
    bool keyPressed(const juce::KeyPress&) override { skip(); return true; }

private:
    enum class Stage { Playing, White, Dissolving, Finished };
    void tick();
    void skip();

    Stage stage = Stage::Playing;
    double startedAt = 0, seconds = 0;
    juce::VBlankAttachment vblank;
};
