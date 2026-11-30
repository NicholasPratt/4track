#include "AutomationMenus.h"

namespace
{
    juce::String titleOf(const AudioEngine::AutomationTarget& t)
    {
        return t.group == "Mixer" ? t.name : t.group + juce::String::fromUTF8(" \xc2\xb7 ") + t.name;   // "Filter · Cutoff"
    }

    juce::String keyOf(AudioEngine& engine, int track, const te::AutomatableParameter& param)
    {
        for (auto& t : engine.getAutomationTargets(track))
            if (t.param == &param)
                return t.key;
        return {};
    }
}

juce::String AutomationMenus::laneTitle(AudioEngine& engine, int track, int lane)
{
    const auto key = engine.getLaneKey(track, lane);
    if (key.isEmpty())
        return {};
    for (auto& t : engine.getAutomationTargets(track))
        if (t.key == key)
            return titleOf(t);
    return {};
}

int AutomationMenus::trackOf(AudioEngine& engine, const te::AutomatableParameter& param)
{
    for (int t = 0; t < kNumTracks; ++t)
        if (keyOf(engine, t, param).isNotEmpty())
            return t;
    return -1;
}

void AutomationMenus::assign(AudioEngine& engine, Project& project, int track, int lane, const juce::String& key)
{
    auto apply = [&engine, &project, track, lane, key]
    {
        engine.setLane(track, lane, key);
        if (key.isNotEmpty())
        {
            engine.setLanesOpen(track, true);
            engine.setShownLane(track, lane);
        }
        project.markDirty();
    };

    auto* current = engine.getLaneTarget(track, lane);
    if (current == nullptr || engine.getLaneKey(track, lane) == key || !current->hasAutomationPoints())
        return apply();

    const auto message = "Lane " + juce::String(lane + 1) + " has " + laneTitle(engine, track, lane) + " automation. "
                         + (key.isEmpty() ? "Empty the lane? Its automation will be deleted."
                                          : "Replace it? Its automation will be deleted.")
                         + " (Undo brings it back.)";
    juce::AlertWindow::showAsync(juce::MessageBoxOptions()
                                     .withIconType(juce::MessageBoxIconType::QuestionIcon)
                                     .withTitle(key.isEmpty() ? "Empty Lane" : "Replace Automation")
                                     .withMessage(message)
                                     .withButton(key.isEmpty() ? "Empty" : "Replace", 1)
                                     .withButton("Cancel", 0),
                                 [apply](int result) { if (result == 1) apply(); });
}

void AutomationMenus::chooseLaneTarget(AudioEngine& engine, Project& project, int track, int lane, juce::Component* anchor)
{
    const auto targets = engine.getAutomationTargets(track);
    const auto current = engine.getLaneKey(track, lane);

    juce::PopupMenu menu;
    menu.addSectionHeader("Lane " + juce::String(lane + 1));
    std::map<juce::String, juce::PopupMenu> pluginMenus;
    juce::StringArray pluginOrder;
    for (size_t i = 0; i < targets.size(); ++i)
    {
        auto& target = targets[i];
        const int onLane = engine.findLane(track, target.key);
        juce::String text = target.name;
        if (onLane >= 0 && onLane != lane)
            text << "  (lane " << (onLane + 1) << ")";
        juce::PopupMenu::Item item(text);
        item.itemID = (int) i + 10;
        item.isTicked = target.key == current;
        if (target.group == "Mixer")
        {
            menu.addItem(item);
        }
        else
        {
            if (!pluginOrder.contains(target.group))
                pluginOrder.add(target.group);
            pluginMenus[target.group].addItem(item);
        }
    }
    if (!pluginOrder.isEmpty())
        menu.addSeparator();
    for (auto& group : pluginOrder)
        menu.addSubMenu(group, pluginMenus[group]);
    menu.addSeparator();
    menu.addItem(1, "Empty This Lane", current.isNotEmpty());

    auto options = juce::PopupMenu::Options();
    if (anchor != nullptr)
        options = options.withTargetComponent(anchor);
    menu.showMenuAsync(options, [&engine, &project, track, lane, targets](int result)
    {
        if (result == 1)
            assign(engine, project, track, lane, {});
        else if (juce::isPositiveAndBelow(result - 10, (int) targets.size()))
            assign(engine, project, track, lane, targets[(size_t) (result - 10)].key);
    });
}

void AutomationMenus::showForControl(AudioEngine& engine, Project& project, te::AutomatableParameter& param)
{
    const int track = trackOf(engine, param);
    juce::PopupMenu lanes;
    if (track >= 0)
    {
        const auto key = keyOf(engine, track, param);
        for (int lane = 0; lane < AudioEngine::kAutomationLanes; ++lane)
        {
            const auto title = laneTitle(engine, track, lane);
            const bool here = engine.getLaneKey(track, lane) == key;
            lanes.addItem(lane + 1, "Lane " + juce::String(lane + 1) + (title.isEmpty() ? juce::String(" (empty)") : ": " + title),
                          !here, here);
        }
    }

    juce::PopupMenu menu;
    menu.addSectionHeader(param.getParameterName());
    if (track >= 0)
        menu.addSubMenu("Add to Track Automation", lanes);
    else
        menu.addItem(-1, "Automation lanes are on the 8 tracks only", false);

    menu.showMenuAsync(juce::PopupMenu::Options(), [&engine, &project, track, ref = te::AutomatableParameter::Ptr(&param)](int result)
    {
        if (result <= 0 || track < 0)
            return;
        const auto key = keyOf(engine, track, *ref);
        if (key.isNotEmpty())
            assign(engine, project, track, result - 1, key);
    });
}
