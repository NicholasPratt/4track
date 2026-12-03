#pragma once

#include <juce_events/juce_events.h>

/** Appliance mode: Hachi Studio is the whole computer (the bootable USB drive starts it with
    --appliance). The window fills the screen and quitting powers the machine off. */
namespace Appliance
{
    inline bool isOn()
    {
        static const bool on = juce::JUCEApplicationBase::getCommandLineParameterArray().contains("--appliance");
        return on;
    }
}
