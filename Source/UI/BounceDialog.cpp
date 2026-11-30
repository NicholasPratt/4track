#include "BounceDialog.h"

BounceDialog::BounceDialog(AudioEngine& e, Project& p) : engine(e), project(p)
{
    bool anySolo = false;
    for (int t = 0; t < kNumTracks; ++t)
        anySolo = anySolo || engine.getTrack(t).solo.load();

    // To start with: what's heard now, going to the first empty track.
    int firstEmpty = -1, firstSource = -1;
    for (int t = 0; t < kNumTracks; ++t)
    {
        auto& params = engine.getTrack(t);
        auto& box = sources[(size_t) t];
        const bool heard = anySolo ? params.solo.load() : !params.mute.load();
        box.setButtonText(params.name + (params.midi.load() ? " (MIDI)" : "") + (hasClips(t) ? "" : " - empty")
                          + (params.mute.load() ? " - muted" : ""));
        box.setEnabled(hasClips(t));
        box.setToggleState(hasClips(t) && heard, juce::dontSendNotification);
        box.setColour(juce::ToggleButton::textColourId, Theme::text);
        box.setColour(juce::ToggleButton::tickColourId, Theme::accent);
        box.onClick = [this] { update(); };
        addAndMakeVisible(box);
        if (box.getToggleState() && firstSource < 0)
            firstSource = t;
        if (!hasClips(t) && firstEmpty < 0)
            firstEmpty = t;
    }

    for (int t = 0; t < kNumTracks; ++t)
        destination.addItem(engine.getTrack(t).name + (hasClips(t) ? "" : " - empty"), t + 1);
    destination.setSelectedId((firstEmpty >= 0 ? firstEmpty : juce::jmax(0, firstSource)) + 1, juce::dontSendNotification);
    destination.onChange = [this] { update(); };
    addAndMakeVisible(destination);

    after.addItem("Mute the source tracks", 1);
    after.addItem("Clear the source tracks' clips", 2);
    after.setSelectedId(1, juce::dontSendNotification);
    after.onChange = [this] { update(); };
    addAndMakeVisible(after);

    note.setFont(Theme::font(12.0f));
    note.setColour(juce::Label::textColourId, Theme::textDim);
    note.setJustificationType(juce::Justification::topLeft);
    note.setBorderSize({});
    addAndMakeVisible(note);

    cancel.onClick = [this] { close(); };
    bounce.setColour(juce::TextButton::buttonColourId, Theme::accent);
    bounce.setColour(juce::TextButton::textColourOffId, juce::Colours::black);
    bounce.addShortcut(juce::KeyPress(juce::KeyPress::returnKey));
    bounce.onClick = [this]
    {
        if (onBounce)
            onBounce(settings());
        close();
    };
    addAndMakeVisible(cancel);
    addAndMakeVisible(bounce);

    setSize(kWidth, 12 + 22 + kNumTracks * kRow + 10 + 22 + 28 + 10 + 22 + 28 + 12 + 70 + 8 + 30 + 12);
    update();
}

void BounceDialog::close()
{
    if (auto* window = findParentComponentOfClass<juce::DialogWindow>())
        window->exitModalState(0);
}

Project::BounceSettings BounceDialog::settings() const
{
    Project::BounceSettings s;
    for (int t = 0; t < kNumTracks; ++t)
        if (sources[(size_t) t].getToggleState())
            s.sources.insert(t);
    s.destination = destination.getSelectedId() - 1;
    s.after = after.getSelectedId() == 2 ? Project::BounceSettings::After::clear : Project::BounceSettings::After::mute;
    return s;
}

void BounceDialog::update()
{
    const auto s = settings();
    const auto problem = project.whyCannotBounce(s);
    bounce.setEnabled(problem.isEmpty());

    const auto& params = engine.getTrack(s.destination);
    const auto name = params.name;
    juce::String text = problem;
    if (problem.isEmpty())
    {
        if (s.sources.count(s.destination) != 0)
            text = "The bounce replaces what's on " + name + ".";
        else if (hasClips(s.destination))
            text = name + " isn't being bounced, so its clips will be lost from the song.";
        else
            text = "The bounce goes on " + name + ".";
        text << " " << name << (params.midi.load() ? " becomes an audio track. Its instrument, effects," : "'s effects,")
             << " EQ, sends and automation are removed and its fader and pan reset. Undo brings everything back.";
    }
    note.setText(text, juce::dontSendNotification);
    const bool losesClips = problem.isEmpty() && s.sources.count(s.destination) == 0 && hasClips(s.destination);
    note.setColour(juce::Label::textColourId, losesClips || problem.isNotEmpty() ? Theme::mute : Theme::textDim);
}

void BounceDialog::paint(juce::Graphics& g)
{
    g.fillAll(Theme::panel);
    g.setFont(Theme::font(11.0f, true));
    g.setColour(Theme::textDim);
    g.drawText("BOUNCE", sourcesHeading, juce::Justification::centredLeft, false);
    g.drawText("TO", destinationHeading, juce::Justification::centredLeft, false);
    g.drawText("THEN", afterHeading, juce::Justification::centredLeft, false);
    for (int t = 0; t < kNumTracks; ++t)
    {
        const auto row = sources[(size_t) t].getBounds();
        g.setColour(juce::Colour(engine.getTrack(t).colour));
        g.fillRect(row.getX() - 10, row.getY() + 4, 4, row.getHeight() - 8);
    }
}

void BounceDialog::resized()
{
    auto r = getLocalBounds().reduced(16, 12);
    sourcesHeading = r.removeFromTop(22);
    for (auto& box : sources)
        box.setBounds(r.removeFromTop(kRow).withTrimmedLeft(10));
    r.removeFromTop(10);
    destinationHeading = r.removeFromTop(22);
    destination.setBounds(r.removeFromTop(28));
    r.removeFromTop(10);
    afterHeading = r.removeFromTop(22);
    after.setBounds(r.removeFromTop(28));
    r.removeFromTop(12);
    note.setBounds(r.removeFromTop(70));
    r.removeFromTop(8);
    auto buttons = r.removeFromTop(30);
    bounce.setBounds(buttons.removeFromRight(100));
    buttons.removeFromRight(8);
    cancel.setBounds(buttons.removeFromRight(90));
}
