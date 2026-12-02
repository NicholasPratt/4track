#include "StartupSplash.h"
#include "Theme.h"
#include "../Model/TrackPalette.h"

namespace
{
    double now() { return juce::Time::getMillisecondCounterHiRes() / 1000.0; }

    float progress(double t, double start, double length) { return (float) juce::jlimit(0.0, 1.0, (t - start) / length); }
    float easeOut(float p) { const float q = 1.0f - p; return 1.0f - q * q * q * q; }
    float easeInOut(float p) { return p * p * (3.0f - 2.0f * p); }

    /** "v0.8" for 0.8.0: the patch number only when there is one. */
    juce::String versionText()
    {
       #ifdef JUCE_APPLICATION_VERSION_STRING
        auto parts = juce::StringArray::fromTokens(JUCE_APPLICATION_VERSION_STRING, ".", {});
        while (parts.size() > 2 && parts[parts.size() - 1] == "0")
            parts.remove(parts.size() - 1);
        return "v" + parts.joinIntoString(".");
       #else
        return {};
       #endif
    }

    /** The name, filling this box's width. */
    juce::Path lettering(juce::Rectangle<float> box)
    {
        juce::GlyphArrangement glyphs;
        glyphs.addLineOfText(juce::Font(juce::FontOptions("Avenir Next", 120.0f, juce::Font::bold)).withExtraKerningFactor(0.02f),
                             "Hachi Studio", 0.0f, 0.0f);
        juce::Path path;
        glyphs.createPath(path);
        const auto bounds = path.getBounds();
        const float scale = box.getWidth() / juce::jmax(1.0f, bounds.getWidth());
        path.applyTransform(juce::AffineTransform::translation(-bounds.getCentreX(), -bounds.getCentreY())
                                .scaled(scale).translated(box.getCentreX(), box.getCentreY()));
        return path;
    }
}

StartupSplash::StartupSplash() : vblank(this, [this] { tick(); })
{
    setOpaque(true);
    setWantsKeyboardFocus(true);
    setTitle("Hachi Studio");
    setSize(kWidth, kHeight);
}

void StartupSplash::show()
{
    if (auto* display = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
        setCentrePosition(display->userBounds.getCentre().roundToInt());
    addToDesktop(juce::ComponentPeer::windowHasDropShadow);
    setAlwaysOnTop(true);
    setVisible(true);
    toFront(true);
    startedAt = now();
}

void StartupSplash::skip()
{
    if (stage == Stage::Playing && seconds < kFadeStart)
        startedAt = now() - kFadeStart;
}

void StartupSplash::tick()
{
    if (startedAt <= 0)
        return;
    if (stage == Stage::Playing)
    {
        seconds = now() - startedAt;
        repaint();
        if (seconds >= kPlaySeconds)
        {
            stage = Stage::White;
            if (onWhite)
                juce::MessageManager::callAsync([safe = SafePointer<StartupSplash>(this)] { if (safe != nullptr) safe->onWhite(); });
        }
    }
    else if (stage == Stage::Dissolving)
    {
        const float p = progress(now(), startedAt, kDissolveSeconds);
        setAlpha(1.0f - easeInOut(p));
        if (p >= 1.0f)
        {
            stage = Stage::Finished;
            if (onFinished)
                juce::MessageManager::callAsync([safe = SafePointer<StartupSplash>(this)] { if (safe != nullptr) safe->onFinished(); });
        }
    }
}

void StartupSplash::dissolve()
{
    stage = Stage::Dissolving;
    startedAt = now();
}

void StartupSplash::paint(juce::Graphics& g)
{
    paintFrame(g, getLocalBounds().toFloat(), seconds);
}

void StartupSplash::paintFrame(juce::Graphics& g, juce::Rectangle<float> area, double t)
{
    constexpr int kStripes = (int) kTrackPalette.size();
    constexpr double kStagger = 0.035, kSlide = 0.45, kCloseStart = 0.7, kCloseSweep = 0.2, kClose = 0.3;

    g.fillAll(juce::Colours::black);
    const float white = easeInOut(progress(t, kFadeStart, kWhiteAt - kFadeStart));

    const auto letters = lettering(area.reduced(area.getWidth() * 0.09f, 0.0f));
    const auto text = letters.getBounds();
    const float row = text.getHeight() / (float) kStripes;
    const float gap = juce::jmax(1.0f, row * 0.12f);
    const float margin = area.getWidth() * 0.03f;
    const float left = text.getX() - margin, width = text.getWidth() + 2.0f * margin;

    for (int i = 0; i < kStripes; ++i)
    {
        const float in = easeOut(progress(t, i * kStagger, kSlide));
        if (in <= 0.0f)
            continue;
        const bool fromLeft = i % 2 == 0;
        const float away = fromLeft ? area.getX() - (left + width) : area.getRight() - left;
        const auto stripe = juce::Rectangle<float>(left + away * (1.0f - in), text.getY() + (float) i * row + gap * 0.5f, width, row - gap);
        g.setColour(juce::Colour(kTrackPalette[(size_t) i]).interpolatedWith(juce::Colours::white, white));

        if (t < kCloseStart)
        {
            g.fillRect(stripe);
            continue;
        }

        // In place: the stripe closes up from left to right, leaving the letters cut from it.
        juce::Path closing;
        const auto halfHeight = [&](float x)
        {
            return stripe.getHeight() * 0.5f * (1.0f - easeInOut(progress(t, kCloseStart + kCloseSweep * (double) (x / width), kClose)));
        };
        constexpr int kPoints = 80;
        for (int n = 0; n <= 2 * kPoints + 1; ++n)   // along the top, and back along the bottom
        {
            const bool top = n <= kPoints;
            const float x = width * (float) (top ? n : 2 * kPoints + 1 - n) / (float) kPoints;
            const juce::Point<float> p(stripe.getX() + x, stripe.getCentreY() + (top ? -1.0f : 1.0f) * halfHeight(x));
            if (n == 0)
                closing.startNewSubPath(p);
            else
                closing.lineTo(p);
        }
        closing.closeSubPath();
        g.fillPath(closing);

        juce::Graphics::ScopedSaveState state(g);
        g.reduceClipRegion(stripe.toNearestInt());
        g.fillPath(letters);
    }

    // The version, under the end of the name, once the stripes are in.
    if (const auto version = versionText(); version.isNotEmpty())
    {
        const float scale = area.getHeight() / (float) kHeight;
        g.setColour(juce::Colours::white.withAlpha(0.6f * easeOut(progress(t, 0.45, 0.4))));
        g.setFont(juce::Font(juce::FontOptions("Avenir Next", 15.0f * scale, juce::Font::bold)));
        g.drawText(version, juce::Rectangle<float>(text.getX(), text.getBottom() + 6.0f * scale, text.getWidth(), 20.0f * scale),
                   juce::Justification::centredRight, false);
    }
}
