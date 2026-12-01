#include "DrumClipEditor.h"
#include "DrumSequencer.h"
#include "../Audio/DrumSampler.h"

namespace
{
    constexpr int kHeader = 30, kStepLabels = 16, kLabelWidth = 136, kMargin = 8, kScrollHeight = 12, kMinCell = 22;

    int swingOf(const te::MidiClip* mc) { return mc != nullptr ? DrumClip::getSwing(*mc) : 0; }
}

DrumClipEditor::DrumClipEditor(AudioEngine& e, Project& p) : engine(e), project(p)
{
    division.setComponentID("drum-clip-division");
    division.setTooltip("Steps per bar: eighth, sixteenth or thirty-second notes. The notes stay where they are.");
    for (int perBar : DrumPattern::kStepsPerBarChoices)
        division.addItem(juce::String(perBar) + " / bar", perBar);
    division.onChange = [this]
    {
        auto* mc = clip();
        if (mc == nullptr || !canEdit() || division.getSelectedId() == stepsPerBar)
            return;
        auto& undo = project.getEdit().getUndoManager();
        undo.beginNewTransaction("Change drum steps");
        DrumClip::setStepsPerBar(*mc, division.getSelectedId(), &undo);
        undo.beginNewTransaction();
        project.markDirty();
        refresh();
    };
    swing.setComponentID("drum-clip-swing");
    DrumSequencer::setUpSwing(swing);
    swing.setChangeNotificationOnlyOnRelease(true);   // one undo step
    swing.onValueChange = [this]
    {
        auto* mc = clip();
        const int wanted = juce::roundToInt(swing.getValue());
        if (mc != nullptr && canEdit() && wanted != DrumClip::getSwing(*mc))
        {
            // The steps that are swung are the ones on this grid (see editStep).
            DrumClip::setStepsPerBar(*mc, stepsPerBar, nullptr);
            DrumClip::setSwing(project, *mc, stepsPerBar, wanted);
        }
        refresh();
    };
    clearButton.setTooltip("Remove every drum hit in this clip");
    clearButton.onClick = [this]
    {
        if (auto* mc = clip(); mc != nullptr && canEdit())
            DrumClip::clear(project, *mc);
        repaint();
    };
    notesButton.setTooltip("Edit this clip's notes, velocities and controllers in the piano roll");
    notesButton.onClick = [this] { if (onShowPianoRoll) onShowPianoRoll(clipId); };
    closeButton.onClick = [this] { if (onClose) onClose(); };
    for (auto* c : std::initializer_list<juce::Component*> { &division, &swing, &clearButton, &notesButton, &closeButton })
        addAndMakeVisible(c);
    scroll.setAutoHide(false);
    scroll.addListener(this);
    addChildComponent(scroll);
    setWantsKeyboardFocus(true);
}

DrumClipEditor::~DrumClipEditor()
{
    scroll.removeListener(this);
}

DrumSampler* DrumClipEditor::samplerFor(const AudioEngine& engine, const Project& project, juce::int64 clipId)
{
    int track = -1;
    if (project.getArrangement().findClip(clipId, &track) == nullptr || !engine.isTrackMidi(track))
        return nullptr;
    return dynamic_cast<DrumSampler*>(engine.getInstrument(track));
}

void DrumClipEditor::setClip(juce::int64 id)
{
    clipId = id;
    firstStep = 0;
    if (auto* mc = clip())
        stepsPerBar = DrumClip::getStepsPerBar(*mc);
    division.setSelectedId(stepsPerBar, juce::dontSendNotification);
    swing.setValue(swingOf(clip()), juce::dontSendNotification);
    firstStep = clipSteps().getStart();
    updateScroll();
    repaint();
}

void DrumClipEditor::refresh()
{
    if (clipId == 0)
        return;
    auto* mc = clip();
    if (mc == nullptr)
    {
        clipId = 0;
        if (onClose)
            onClose();
        return;
    }
    if (samplerFor(engine, project, clipId) == nullptr)
    {
        if (onShowPianoRoll)
            onShowPianoRoll(clipId);
        return;
    }
    stepsPerBar = DrumClip::getStepsPerBar(*mc);
    division.setSelectedId(stepsPerBar, juce::dontSendNotification);
    division.setEnabled(canEdit());
    if (!swing.isMouseButtonDown(true))   // not while it's dragged
        swing.setValue(swingOf(mc), juce::dontSendNotification);
    swing.setEnabled(canEdit());
    clearButton.setEnabled(canEdit());
    updateScroll();
    repaint();
}

//==============================================================================
juce::Rectangle<int> DrumClipEditor::gridArea() const
{
    return getLocalBounds().withTrimmedTop(kHeader + kStepLabels).withTrimmedLeft(kMargin + kLabelWidth)
                           .withTrimmedRight(kMargin).withTrimmedBottom(kScrollHeight + 2);
}

juce::Range<int> DrumClipEditor::clipSteps() const
{
    auto* mc = clip();
    if (mc == nullptr)
        return { 0, 16 };
    const auto beats = DrumClip::contentBeats(*mc);
    const double step = 4.0 / stepsPerBar;
    const int first = (int) std::floor(beats.getStart() / step + 0.01);
    return { first, juce::jmax(first + 1, (int) std::ceil(beats.getEnd() / step - 0.01)) };
}

bool DrumClipEditor::isEditable(int step) const
{
    auto* mc = clip();
    if (mc == nullptr || !clipSteps().contains(step))
        return false;
    const double stepBeats = 4.0 / stepsPerBar;
    return step * stepBeats >= DrumClip::contentBeats(*mc).getStart() - 0.01 * stepBeats;
}

void DrumClipEditor::updateScroll()
{
    const auto steps = clipSteps();
    visibleSteps = juce::jlimit(1, steps.getLength(), gridArea().getWidth() / kMinCell);
    firstStep = juce::jlimit(steps.getStart(), steps.getEnd() - visibleSteps, firstStep);
    scroll.setRangeLimits(steps.getStart(), steps.getEnd(), juce::dontSendNotification);
    scroll.setCurrentRange(firstStep, visibleSteps, juce::dontSendNotification);
    scroll.setVisible(visibleSteps < steps.getLength());
}

void DrumClipEditor::scrollBarMoved(juce::ScrollBar*, double start)
{
    firstStep = juce::roundToInt(start);
    repaint();
}

juce::Rectangle<int> DrumClipEditor::cellBounds(int pad, int step) const
{
    const auto grid = gridArea();
    const int column = step - firstStep;
    const auto x = [&](int n) { return grid.getX() + n * grid.getWidth() / visibleSteps; };
    const auto y = [&](int n) { return grid.getY() + n * grid.getHeight() / DrumPattern::kPads; };
    return { x(column), y(pad), x(column + 1) - x(column), y(pad + 1) - y(pad) };
}

//==============================================================================
void DrumClipEditor::paint(juce::Graphics& g)
{
    g.fillAll(Theme::panel);
    auto* mc = clip();
    auto* sampler = samplerFor(engine, project, clipId);
    if (mc == nullptr || sampler == nullptr)
        return;

    int track = -1;
    project.getArrangement().findClip(clipId, &track);
    g.setColour(Theme::text);
    g.setFont(Theme::font(12.0f, true));
    g.drawText("Drums  -  " + engine.getTrack(track).name, juce::Rectangle<int>(10, 0, 210, kHeader), juce::Justification::centredLeft, true);
    int otherNotes = 0;
    for (auto* n : mc->getSequence().getNotes())
        otherNotes += juce::isPositiveAndBelow(n->getNoteNumber() - DrumSampler::kFirstNote, DrumSampler::kPads) ? 0 : 1;
    juce::String hint = "Click a step: hit, accent, flam, ghost  |  Right-click: hit types and rolls";
    if (otherNotes > 0)
        hint << "  |  " << otherNotes << (otherNotes == 1 ? " note" : " notes") << " outside the pads";
    g.setColour(Theme::textDim);
    g.setFont(Theme::font(11.0f));
    g.drawText(hint, juce::Rectangle<int>::leftTopRightBottom(226, 0, swing.getX() - 8, kHeader), juce::Justification::centredLeft, true);

    // Which step is playing
    int playing = std::numeric_limits<int>::min();
    const double stepBeats = 4.0 / stepsPerBar;
    if (engine.getState() != AudioEngine::State::Stopped)
        if (const auto now = engine.toTime(engine.getPosition()); mc->getPosition().time.contains(now))
        {
            const double at = mc->getContentBeatAtTime(now).inBeats() / stepBeats;
            playing = (int) std::floor(at);
            if (at < playing + DrumPattern::swingDelay(playing, DrumClip::getSwing(*mc)))
                --playing;
        }

    const int perBeat = juce::jmax(1, stepsPerBar / 4);
    const int perBar = perBeat * juce::jmax(1, engine.beatsPerBar.load());
    const int end = firstStep + visibleSteps;
    g.setFont(Theme::font(10.0f));
    for (int step = firstStep; step < end; ++step)
    {
        // The bar and beat, and the steps between as numbers while there's room.
        const auto top = cellBounds(0, step).withY(kHeader).withHeight(kStepLabels);
        const bool onBeat = step % perBeat == 0;
        g.setColour(step == playing ? Theme::monitor : onBeat ? Theme::text : Theme::textDim.withAlpha(0.6f));
        g.drawText(onBeat ? juce::String(step / perBar + 1) + "." + juce::String(step % perBar / perBeat + 1)
                          : juce::String(step % perBeat + 1), top, juce::Justification::centred, false);
    }

    const auto cells = DrumClip::read(*mc, stepsPerBar);
    for (int pad = 0; pad < DrumPattern::kPads; ++pad)
    {
        const auto row = cellBounds(pad, firstStep);
        auto label = juce::Rectangle<int>(kMargin, row.getY(), kLabelWidth - 4, row.getHeight());
        g.setColour(Theme::textDim);
        g.setFont(Theme::font(juce::jmin(12.0f, (float) row.getHeight())));
        g.drawText(DrumSampler::noteNameForPad(pad), label.removeFromRight(30), juce::Justification::centredRight, false);
        const auto sample = sampler->getPadSample(pad);
        g.drawText(sample != nullptr ? sample->name : DrumSampler::rowFor(pad), label, juce::Justification::centredLeft, true);

        for (int step = firstStep; step < end; ++step)
        {
            const auto bounds = cellBounds(pad, step).reduced(step % perBar == 0 ? 2 : 1, 1).toFloat();
            const bool editable = isEditable(step);
            g.setColour((step / perBeat % 2 == 0 ? Theme::control : Theme::panelLight).withMultipliedAlpha(editable ? 1.0f : 0.4f));
            g.fillRoundedRectangle(bounds, 3.0f);
            if (const auto found = cells.find({ pad, step }); found != cells.end())
            {
                if (found->second.exact)
                    DrumSequencer::paintStep(g, bounds, found->second.step);
                else
                    for (auto& n : found->second.notes)   // as played: where it falls, as tall as it's loud
                    {
                        const float x = bounds.getX() + (float) juce::jlimit(0.0, 1.0, n.offset) * (bounds.getWidth() - 3.0f);
                        const float h = juce::jmax(2.0f, bounds.getHeight() * (float) n.velocity / 127.0f);
                        g.setColour(Theme::solo);
                        g.fillRoundedRectangle(x, bounds.getBottom() - h, juce::jmax(3.0f, bounds.getWidth() * 0.14f), h, 1.0f);
                    }
            }
            if (step == playing)
            {
                g.setColour(Theme::monitor);
                g.drawRoundedRectangle(bounds, 3.0f, 1.0f);
            }
        }
    }
    g.setColour(Theme::outline);
    g.drawHorizontalLine(0, 0.0f, (float) getWidth());
}

void DrumClipEditor::resized()
{
    auto row = getLocalBounds().removeFromTop(kHeader).reduced(4, 4);
    closeButton.setBounds(row.removeFromRight(68));
    row.removeFromRight(6);
    notesButton.setBounds(row.removeFromRight(82));
    row.removeFromRight(6);
    clearButton.setBounds(row.removeFromRight(58));
    row.removeFromRight(6);
    division.setBounds(row.removeFromRight(90));
    row.removeFromRight(6);
    swing.setBounds(row.removeFromRight(90));
    scroll.setBounds(gridArea().withY(getHeight() - kScrollHeight).withHeight(kScrollHeight - 2));
    updateScroll();
}

//==============================================================================
void DrumClipEditor::mouseDown(const juce::MouseEvent& e)
{
    if (isShowing())
        grabKeyboardFocus();
    const bool menu = e.mods.isPopupMenu();
    for (int pad = 0; pad < DrumPattern::kPads; ++pad)
    {
        const auto row = cellBounds(pad, firstStep);
        if (e.y < row.getY() || e.y >= row.getBottom())
            continue;
        if (e.x < gridArea().getX())
        {
            if (auto* sampler = menu ? nullptr : samplerFor(engine, project, clipId))
                sampler->audition(pad);
            return;
        }
        for (int step = firstStep; step < firstStep + visibleSteps; ++step)
            if (cellBounds(pad, step).contains(e.getPosition()) && isEditable(step) && canEdit())
            {
                if (menu)
                    showStepMenu(pad, step);
                else
                    editStep(pad, step, DrumPattern::nextHit);
                return;
            }
        return;
    }
}

void DrumClipEditor::mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails& wheel)
{
    const float delta = std::abs(wheel.deltaX) > std::abs(wheel.deltaY) ? wheel.deltaX : wheel.deltaY;
    const int steps = juce::roundToInt(-delta * 24.0f);
    firstStep += steps != 0 ? steps : delta < 0 ? 1 : delta > 0 ? -1 : 0;
    updateScroll();
    repaint();
}

void DrumClipEditor::editStep(int pad, int step, const std::function<DrumPattern::Step(DrumPattern::Step)>& change)
{
    auto* mc = clip();
    if (mc == nullptr || !canEdit())
        return;
    // Keeps the grid this was drawn on: the notes alone can't always tell (two hits at 32
    // steps a bar are a roll at 16).
    const auto next = change(DrumClip::readCell(*mc, stepsPerBar, pad, step).step);
    DrumClip::setStepsPerBar(*mc, stepsPerBar, nullptr);
    DrumClip::writeCell(project, *mc, stepsPerBar, pad, step, next);
    repaint();
}

void DrumClipEditor::showStepMenu(int pad, int step)
{
    auto* mc = clip();
    if (mc == nullptr)
        return;
    juce::PopupMenu menu;
    menu.addSectionHeader(DrumSampler::rowFor(pad) + ", step " + juce::String(step - clipSteps().getStart() + 1));
    // The menu acts on the clip it was opened on, even if another is showing by then.
    DrumSequencer::addStepItems(menu, DrumClip::readCell(*mc, stepsPerBar, pad, step).step,
        [safe = SafePointer<DrumClipEditor>(this), pad, step, id = clipId, grid = stepsPerBar](std::function<DrumPattern::Step(DrumPattern::Step)> change)
        {
            if (safe != nullptr && safe->clipId == id && safe->stepsPerBar == grid)
                safe->editStep(pad, step, change);
        });
    menu.showMenuAsync(juce::PopupMenu::Options().withMousePosition());
}

void DrumClipEditor::performShortcut(Shortcuts::Command command)
{
    if (command == Shortcuts::cmdCloseEditor && onClose)
        onClose();
}
