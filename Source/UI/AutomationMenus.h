#pragma once

#include "../Project/Project.h"
#include <juce_gui_basics/juce_gui_basics.h>

/**
    The menus that put controls on a track's automation lanes: the lane's own name (choose
    what it shows), and a control's right-click in an effect window (Add to Track
    Automation > Lane 1-4). Putting a control on a lane that already has drawn automation
    asks first, since the old curve goes (Undo brings it back).
*/
namespace AutomationMenus
{
    inline constexpr int kLaneHeight = 40;   // one lane row under a track's clips

    /** "Filter · Cutoff", "Volume"; empty for an empty lane. */
    juce::String laneTitle(AudioEngine&, int track, int lane);
    /** The track (0-7) a control belongs to, or -1 (a bus, Main, or not in the song). */
    int trackOf(AudioEngine&, const te::AutomatableParameter&);

    /** Puts a target on a lane, asking first if that replaces drawn automation. */
    void assign(AudioEngine&, Project&, int track, int lane, const juce::String& key);
    /** The lane's menu of targets: the mixer controls, then a submenu per plugin. */
    void chooseLaneTarget(AudioEngine&, Project&, int track, int lane, juce::Component* anchor);
    /** Right-click on a control: Add to Track Automation > Lane 1-4. Does nothing for a
        control that isn't on one of the 8 tracks. */
    void showForControl(AudioEngine&, Project&, te::AutomatableParameter&);
}
