#include "DrumSequencer.h"
#include "../Audio/DrumSampler.h"
#include "Theme.h"

namespace
{
    constexpr int margin = 12, labelWidth = 124, headerHeight = 43, stepLabelHeight = 18;
}

class DrumSequencer::SlotButton : public juce::TextButton
{
public:
    SlotButton(DrumSequencer& panel, int index)
        : juce::TextButton(juce::String(index + 1)), owner(panel), slot(index)
    {
        setTitle(Project::drumPatternName(slot));
        setTooltip("Select this slot, or drag it onto a MIDI track to place a copy.");
        onClick = [this]
        {
            const bool changed = owner.selectedSlot != slot;
            owner.selectedSlot = slot;
            if (changed)
                owner.page = 0;
            owner.refresh();
            if (changed && owner.previewing)
                owner.sampler.previewPattern(owner.pattern, true);
        };
    }

    void mouseDrag(const juce::MouseEvent& e) override
    {
        juce::TextButton::mouseDrag(e);
        if (e.getDistanceFromDragStart() >= 5 && !owner.isDragAndDropActive()
            && owner.engine.getState() != AudioEngine::State::Recording && owner.project.getDrumPattern(slot).hasHits())
        {
            owner.stopPreview();
            owner.startDragging(juce::var(slot), this, juce::ScaledImage(createComponentSnapshot(getLocalBounds())),
                                true, nullptr, &e.source);
        }
    }

    DrumSequencer& owner;
    const int slot;
};

DrumSequencer::DrumSequencer(AudioEngine& e, Project& p, DrumSampler& drums)
    : engine(e), project(p), sampler(drums)
{
    for (int i = 0; i < DrumPattern::kSlots; ++i)
    {
        auto& slot = slots[static_cast<size_t>(i)];
        slot = std::make_unique<SlotButton>(*this, i);
        slot->setColour(juce::TextButton::buttonOnColourId, Theme::accent);
        slot->setColour(juce::TextButton::textColourOnId, Theme::bg);
        addAndMakeVisible(*slot);
    }

    length.setComponentID("pattern-length");
    length.setRange(DrumPattern::kMinSteps, DrumPattern::kMaxSteps, 1);
    length.setTextBoxStyle(juce::Slider::TextBoxLeft, false, 68, 26);
    length.setTextValueSuffix(" steps");
    length.setTooltip("Pattern length in steps, 16 to 64. Click the value to type one.");
    length.textFromValueFunction = [](double steps) { return juce::String(juce::roundToInt(steps)); };
    length.onValueChange = [this]
    {
        auto next = project.getDrumPattern(selectedSlot);
        next.steps = juce::roundToInt(length.getValue());
        project.setDrumPattern(selectedSlot, next);
        refresh();
    };
    pages.setComponentID("pattern-page");
    pages.setTooltip("Choose which 16-step page to edit.");
    pages.onChange = [this]
    {
        if (const int selected = pages.getSelectedItemIndex(); selected >= 0)
            page = selected;
        repaint();
    };
    clear.setTooltip("Clear all hits in the selected pattern.");
    clear.onClick = [this]
    {
        auto next = project.getDrumPattern(selectedSlot);
        next.clear();
        project.setDrumPattern(selectedSlot, next);
        refresh();
    };
    addAndMakeVisible(length);
    addAndMakeVisible(pages);
    division.setComponentID("pattern-division");
    division.setTooltip("Steps per bar: eighth, sixteenth or thirty-second notes.");
    for (int perBar : DrumPattern::kStepsPerBarChoices)
        division.addItem(juce::String(perBar) + " / bar", perBar);
    division.onChange = [this]
    {
        auto next = project.getDrumPattern(selectedSlot);
        if (const int perBar = division.getSelectedId(); DrumPattern::isStepsPerBar(perBar) && perBar != next.stepsPerBar)
        {
            next.stepsPerBar = perBar;
            project.setDrumPattern(selectedSlot, next);
            refresh();
        }
    };
    addAndMakeVisible(division);
    swing.setComponentID("pattern-swing");
    setUpSwing(swing);
    swing.onDragStart = [this] { draggingSwing = true; };
    swing.onDragEnd = [this] { draggingSwing = false; commitSwing(); };
    swing.onValueChange = [this]
    {
        if (!draggingSwing)
            commitSwing();
        else if (previewing)
        {
            pattern.swing = juce::roundToInt(swing.getValue());
            sampler.previewPattern(pattern, false);
        }
    };
    addAndMakeVisible(swing);
    addAndMakeVisible(clear);
    addAndMakeVisible(preview);
    styles.setComponentID("pattern-styles");
    styles.setTooltip("Ready-made drum styles by genre: load one part into this slot, or a whole style's intro, "
                      "main A and B, fill and ending into slots 1 to 5.");
    styles.onClick = [this] { showStylesMenu(); };
    addAndMakeVisible(styles);
    preview.setTooltip("Loop the selected pattern through this kit at the project tempo.");
    preview.onClick = [this]
    {
        if (previewing)
            stopPreview();
        else if (engine.getState() == AudioEngine::State::Stopped && pattern.hasHits())
        {
            previewing = true;
            preview.setButtonText("Stop");
            sampler.previewPattern(pattern, true);
        }
    };
    startTimerHz(25);
    refresh();
}

DrumSequencer::~DrumSequencer()
{
    stopTimer();
    stopPreview();
}

std::optional<int> DrumSequencer::draggedSlot(const juce::DragAndDropTarget::SourceDetails& source)
{
    if (const auto* button = dynamic_cast<const SlotButton*>(source.sourceComponent.get()))
        return button->slot;
    return {};
}

void DrumSequencer::refresh()
{
    auto next = project.getDrumPattern(selectedSlot);
    if (draggingSwing)
        next.swing = juce::roundToInt(swing.getValue());
    if (previewing && next != pattern)
        sampler.previewPattern(next, false);
    if (next.steps != pattern.steps || pages.getNumItems() == 0)
    {
        pages.clear(juce::dontSendNotification);
        for (int start = 0; start < next.steps; start += kPageSteps)
            pages.addItem("Steps " + juce::String(start + 1) + "-" + juce::String(juce::jmin(start + kPageSteps, next.steps)),
                          start / kPageSteps + 1);
        page = juce::jmin(page, pages.getNumItems() - 1);
        pages.setEnabled(pages.getNumItems() > 1);
    }
    pages.setSelectedItemIndex(page, juce::dontSendNotification);
    pattern = next;
    const bool editing = engine.getState() != AudioEngine::State::Recording;
    length.setValue(pattern.steps, juce::dontSendNotification);
    division.setSelectedId(pattern.stepsPerBar, juce::dontSendNotification);
    division.setEnabled(editing);
    swing.setValue(pattern.swing, juce::dontSendNotification);
    swing.setEnabled(editing);
    length.setEnabled(editing);
    styles.setEnabled(editing);
    clear.setEnabled(editing && std::any_of(pattern.rows.begin(), pattern.rows.end(), [](const auto& row) { return row.any(); }));
    preview.setEnabled(previewing || (pattern.hasHits() && engine.getState() == AudioEngine::State::Stopped));
    for (int i = 0; i < DrumPattern::kSlots; ++i)
    {
        auto& slot = *slots[static_cast<size_t>(i)];
        const bool filled = project.getDrumPattern(i).hasHits();
        slot.setToggleState(i == selectedSlot, juce::dontSendNotification);
        slot.setColour(juce::TextButton::buttonColourId, filled ? Theme::accent.withMultipliedBrightness(0.36f) : Theme::control);
        slot.setColour(juce::TextButton::textColourOffId, filled ? Theme::text : Theme::textDim);
    }
    repaint();
}

void DrumSequencer::stopPreview()
{
    if (!previewing)
        return;
    sampler.stopPatternPreview();
    previewing = false;
    playingStep = -1;
    preview.setButtonText("Preview");
    repaint();
}

void DrumSequencer::timerCallback()
{
    // The sampler window can stay open while its Patterns tab is hidden.
    const auto* editor = getParentComponent();
    if (editor == nullptr || !editor->isShowing())
    {
        stopPreview();
        return;
    }
    const bool stopped = engine.getState() == AudioEngine::State::Stopped;
    if (!stopped)
        stopPreview();
    if (project.getDrumPattern(selectedSlot) != pattern)
        refresh();
    preview.setEnabled(previewing || (stopped && pattern.hasHits()));
    const int step = previewing ? sampler.getPreviewStep() : -1;
    if (step != playingStep)
    {
        playingStep = step;
        repaint();
    }
}

juce::Rectangle<int> DrumSequencer::gridArea() const
{
    return getLocalBounds().withTrimmedLeft(margin + labelWidth).withTrimmedRight(margin)
                           .withTrimmedTop(headerHeight + stepLabelHeight).withTrimmedBottom(margin);
}

juce::Rectangle<int> DrumSequencer::cell(int pad, int column) const
{
    const auto grid = gridArea();
    const auto x = [&grid](int n) { return grid.getX() + n * grid.getWidth() / kPageSteps; };
    const auto y = [&grid](int n) { return grid.getY() + n * grid.getHeight() / DrumPattern::kPads; };
    return { x(column), y(pad), x(column + 1) - x(column), y(pad + 1) - y(pad) };
}

void DrumSequencer::paint(juce::Graphics& g)
{
    g.fillAll(Theme::panel);
    g.setColour(Theme::outline);
    g.drawHorizontalLine(0, 0.0f, static_cast<float>(getWidth()));
    g.setFont(Theme::font(14.0f, true));
    g.setColour(Theme::text);
    g.drawText("Drum Patterns", juce::Rectangle<int>(margin, 0, labelWidth, headerHeight), juce::Justification::centredLeft);

    g.setFont(Theme::font(12.0f));
    g.setColour(Theme::textDim);
    const int hintLeft = styles.getRight() + 16;
    const int hintWidth = juce::jmax(0, getWidth() - margin - hintLeft);
    const auto hint = playingStep >= 0 ? "Playing step " + juce::String(playingStep + 1)
                                      : juce::String("Right-click a step: rolls");
    g.drawFittedText(hint, { hintLeft, 0, hintWidth, headerHeight },
                     juce::Justification::centredLeft, 1);

    for (int column = 0; column < visibleSteps(); ++column)
    {
        const int step = firstStep() + column;
        const auto top = cell(0, column).withY(headerHeight).withHeight(stepLabelHeight);
        g.setColour(step == playingStep ? Theme::monitor : step % stepsPerBeat() == 0 ? Theme::text : Theme::textDim);
        g.drawText(juce::String(step + 1), top, juce::Justification::centred);
    }

    for (int pad = 0; pad < DrumPattern::kPads; ++pad)
    {
        const auto first = cell(pad, 0);
        g.setColour(Theme::textDim);
        auto label = juce::Rectangle<int>(margin, first.getY(), labelWidth - 4, first.getHeight());
        g.drawText(DrumSampler::noteNameForPad(pad), label.removeFromRight(32), juce::Justification::centredRight);
        const auto sample = sampler.getPadSample(pad);
        g.drawFittedText(sample != nullptr ? sample->name : DrumSampler::rowFor(pad), label, juce::Justification::centredLeft, 1);
        for (int column = 0; column < visibleSteps(); ++column)
        {
            const int step = firstStep() + column;
            const auto bounds = cell(pad, column).reduced(2, 2).toFloat();
            g.setColour(step / stepsPerBeat() % 2 == 0 ? Theme::control : Theme::panelLight);   // alternate beats
            g.fillRoundedRectangle(bounds, 3.0f);
            paintStep(g, bounds, pattern.getStep(pad, step));
            if (step == playingStep)
            {
                g.setColour(Theme::monitor);
                g.drawRoundedRectangle(bounds, 3.0f, 1.0f);
            }
        }
    }
}

void DrumSequencer::paintStep(juce::Graphics& g, juce::Rectangle<float> bounds, const DrumPattern::Step& s)
{
    if (!s.on)
        return;
    using Hit = DrumPattern::Hit;
    const auto colour = s.hit == Hit::Accent ? Theme::text : s.hit == Hit::Ghost ? Theme::accent.withAlpha(0.55f) : Theme::accent;
    auto area = bounds;
    if (s.hit == Hit::Ghost)
        area = area.withSizeKeepingCentre(area.getWidth() * 0.5f, area.getHeight() * 0.5f);
    if (s.hit == Hit::Flam)   // the grace note: a thin bar ahead of the hit
    {
        g.setColour(colour.withAlpha(0.6f));
        g.fillRoundedRectangle(area.removeFromLeft(juce::jmax(2.0f, area.getWidth() * 0.18f)), 1.5f);
        area.removeFromLeft(1.5f);
    }
    const int n = s.hits();
    if (n == 1)
    {
        g.setColour(colour);
        g.fillRoundedRectangle(area, 3.0f);
        return;
    }
    // A roll: one bar per hit, as tall as it plays
    const float gap = 1.0f, w = (area.getWidth() - gap * (float) (n - 1)) / (float) n;
    for (int i = 0; i < n; ++i)
    {
        float scale = 1.0f;
        const float t = (float) i / (float) (n - 1);
        if (s.ramp == DrumPattern::Ramp::Fade)  scale = 1.0f - (1.0f - DrumPattern::kRampFloor) * t;
        if (s.ramp == DrumPattern::Ramp::Swell) scale = DrumPattern::kRampFloor + (1.0f - DrumPattern::kRampFloor) * t;
        auto bar = juce::Rectangle<float>(area.getX() + (float) i * (w + gap), area.getY(), w, area.getHeight());
        g.setColour(colour);
        g.fillRoundedRectangle(bar.withTrimmedTop(bar.getHeight() * (1.0f - scale)), 1.0f);
    }
}

void DrumSequencer::editStep(int pad, int step, std::function<DrumPattern::Step(DrumPattern::Step)> change)
{
    auto next = project.getDrumPattern(selectedSlot);
    next.setStep(pad, step, change(next.getStep(pad, step)));
    project.setDrumPattern(selectedSlot, next);
    refresh();
}

void DrumSequencer::commitSwing()
{
    auto next = project.getDrumPattern(selectedSlot);
    next.swing = juce::roundToInt(swing.getValue());
    project.setDrumPattern(selectedSlot, next);
    refresh();
}

void DrumSequencer::setUpSwing(juce::Slider& s)
{
    s.setSliderStyle(juce::Slider::LinearBar);
    s.setRange(0.0, DrumPattern::kMaxSwing, 1.0);
    s.setSliderSnapsToMousePosition(false);   // a click to type doesn't change it
    s.setScrollWheelEnabled(false);
    s.textFromValueFunction = [](double v) { return "Swing " + juce::String(juce::roundToInt(v)) + "%"; };
    s.valueFromTextFunction = [](const juce::String& t) { return t.retainCharacters("0123456789.").getDoubleValue(); };
    s.updateText();
    s.setColour(juce::Slider::trackColourId, Theme::control);
    s.setColour(juce::Slider::textBoxTextColourId, Theme::text);
    s.setTooltip("Swing: makes every second step late. 67% is a triplet feel. Drag, or double-click to type.");
}

void DrumSequencer::showStepMenu(int pad, int step)
{
    juce::PopupMenu menu;
    menu.addSectionHeader(DrumSampler::rowFor(pad) + ", step " + juce::String(step + 1));
    addStepItems(menu, pattern.getStep(pad, step), [safe = SafePointer<DrumSequencer>(this), pad, step](StepEdit change)
    {
        if (safe != nullptr)   // the window may close while the menu is open
            safe->editStep(pad, step, std::move(change));
    });
    menu.showMenuAsync(juce::PopupMenu::Options().withMousePosition());
}

void DrumSequencer::showStylesMenu()
{
    using namespace DrumPresets;
    const auto slotName = juce::String(selectedSlot + 1);
    const SafePointer<DrumSequencer> safe(this);   // the window may close while the menu is open
    juce::PopupMenu menu;
    menu.addSectionHeader("Load into slot " + slotName + ", or a whole style into slots 1-5");
    for (const auto& category : categories())
    {
        juce::PopupMenu genre;
        for (const auto& style : all())
        {
            if (style.category != category)
                continue;
            juce::PopupMenu parts;
            const auto* chosen = &style;   // all() lives for the whole run
            parts.addItem("All Parts into Slots 1-5", [safe, chosen] { if (safe != nullptr) safe->loadStyle(*chosen, std::nullopt); });
            parts.addSeparator();
            for (int part = 0; part < kParts; ++part)
                parts.addItem(juce::String(kPartNames[(size_t) part]) + " into Slot " + slotName,
                              [safe, chosen, part] { if (safe != nullptr) safe->loadStyle(*chosen, static_cast<Part>(part)); });
            auto name = juce::String(style.name);
            if (style.meter != "4/4" && !name.contains(style.meter))
                name << "  (" << style.meter << ")";
            genre.addSubMenu(name, parts);
        }
        menu.addSubMenu(category, genre);
    }
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&styles));
}

void DrumSequencer::loadStyle(const DrumPresets::Style& style, std::optional<DrumPresets::Part> part)
{
    const int current = engine.beatsPerBar.load();
    if (style.beatsPerBar == current || engine.getState() != AudioEngine::State::Stopped)
    {
        applyStyle(style, part);
        return;
    }

    const auto wanted = juce::String(style.beatsPerBar) + "/4";
    const auto now = juce::String(current) + "/4";
    auto message = "\"" + juce::String(style.name) + "\" is in " + juce::String(style.meter);
    if (style.meter != wanted)
        message << ", which plays in " << wanted << " bars here";
    message << ". The project is in " << now << ": change it to " << wanted << "?";
    auto options = juce::MessageBoxOptions()
                       .withIconType(juce::MessageBoxIconType::QuestionIcon)
                       .withTitle("Change the time signature to " + wanted + "?")
                       .withMessage(message)
                       .withButton("Change to " + wanted, 1)
                       .withButton("Keep " + now, 2)
                       .withButton("Cancel", 0)
                       .withAssociatedComponent(this);
    const auto* chosen = &style;
    juce::AlertWindow::showAsync(options, [safe = SafePointer<DrumSequencer>(this), chosen, part](int result)
    {
        if (safe == nullptr || result == 0)
            return;
        if (result == 1)
            safe->project.setBeatsPerBar(chosen->beatsPerBar);
        safe->applyStyle(*chosen, part);
    });
}

void DrumSequencer::applyStyle(const DrumPresets::Style& style, std::optional<DrumPresets::Part> part)
{
    if (part)
    {
        project.setDrumPatterns({ { selectedSlot, style.parts[(size_t) *part] } },
                                "Load " + juce::String(style.name) + " " + DrumPresets::kPartNames[(size_t) *part]);
    }
    else
    {
        std::vector<std::pair<int, DrumPattern>> slotsToSet;
        for (int i = 0; i < DrumPresets::kParts; ++i)
            slotsToSet.emplace_back(i, style.parts[(size_t) i]);
        project.setDrumPatterns(slotsToSet, "Load " + juce::String(style.name) + " Style");
        selectedSlot = DrumPresets::MainA;   // ready to preview the main groove
        page = 0;
    }
    refresh();
}

void DrumSequencer::addStepItems(juce::PopupMenu& menu, DrumPattern::Step current, std::function<void(StepEdit)> edit)
{
    using Step = DrumPattern::Step;
    using Hit = DrumPattern::Hit;
    using Ramp = DrumPattern::Ramp;
    const std::pair<Hit, const char*> hits[] { { Hit::Hit, "Hit" }, { Hit::Accent, "Accent" }, { Hit::Flam, "Flam" }, { Hit::Ghost, "Ghost" } };
    for (const auto& [type, name] : hits)
        menu.addItem(name, true, current.on && current.hit == type, [edit, hit = type] { edit([hit](Step s) { s.on = true; s.hit = hit; return s; }); });
    menu.addItem("None", current.on, !current.on, [edit] { edit([](Step) { return Step {}; }); });

    menu.addSeparator();
    juce::PopupMenu roll;
    for (int i = 0; i < (int) DrumPattern::kRollHits.size(); ++i)
        roll.addItem(i == 0 ? juce::String("Off") : juce::String(DrumPattern::kRollHits[(size_t) i]) + " hits", true,
                     current.on && current.roll == i, [edit, i] { edit([i](Step s) { s.on = true; s.roll = i; return s; }); });
    menu.addSubMenu("Roll", roll);
    juce::PopupMenu ramp;
    const std::pair<Ramp, const char*> ramps[] { { Ramp::Even, "Even" }, { Ramp::Fade, "Fade (down)" }, { Ramp::Swell, "Swell (up)" } };
    for (const auto& [shape, name] : ramps)
        ramp.addItem(name, current.on && current.roll > 0, current.on && current.ramp == shape, [edit, r = shape] { edit([r](Step s) { s.ramp = r; return s; }); });
    menu.addSubMenu("Roll Ramp", ramp, current.on && current.roll > 0);
}

void DrumSequencer::resized()
{
    auto toolbar = getLocalBounds().removeFromTop(headerHeight).reduced(margin, 7);
    toolbar.removeFromLeft(labelWidth);
    for (auto& slot : slots)
        slot->setBounds(toolbar.removeFromLeft(32).withTrimmedRight(4));
    toolbar.removeFromLeft(12);
    length.setBounds(toolbar.removeFromLeft(112));
    toolbar.removeFromLeft(8);
    division.setBounds(toolbar.removeFromLeft(86));
    toolbar.removeFromLeft(8);
    swing.setBounds(toolbar.removeFromLeft(90));
    toolbar.removeFromLeft(8);
    pages.setBounds(toolbar.removeFromLeft(106));
    toolbar.removeFromLeft(8);
    preview.setBounds(toolbar.removeFromLeft(74));
    toolbar.removeFromLeft(8);
    clear.setBounds(toolbar.removeFromLeft(58));
    toolbar.removeFromLeft(8);
    styles.setBounds(toolbar.removeFromLeft(64));
}

void DrumSequencer::mouseDown(const juce::MouseEvent& e)
{
    if (engine.getState() == AudioEngine::State::Recording)
        return;
    const bool menu = e.mods.isPopupMenu();
    if (!menu && !e.mods.isLeftButtonDown())
        return;

    for (int pad = 0; pad < DrumPattern::kPads; ++pad)
    {
        const auto row = cell(pad, 0);
        if (e.y < row.getY() || e.y >= row.getBottom())
            continue;
        if (e.x < row.getX() && !menu)
            sampler.audition(pad);
        for (int column = 0; column < visibleSteps(); ++column)
            if (cell(pad, column).contains(e.getPosition()))
            {
                const int step = firstStep() + column;
                if (menu)
                    showStepMenu(pad, step);
                else
                    editStep(pad, step, DrumPattern::nextHit);
                break;
            }
        break;
    }
}
