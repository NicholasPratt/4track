#pragma once

#include <juce_audio_devices/juce_audio_devices.h>

namespace LinuxAudioDevices
{
    /** An "ALSA" device type for newcomers: each sound card connection once, opened directly
        with all of its channels, with the obvious choices first and named plainly: a USB
        interface by its own name ("Scarlett 18i8 USB"), then "Built-in audio", then "Monitor
        speakers" (only when a monitor is plugged into that HDMI/DisplayPort output), then
        anything else. JUCE's own ALSA list shows every alias ALSA defines for a card (front,
        surround21 to surround71, iec958, dmix, dsnoop, usbstream...), many entries per
        interface. Returns nullptr on systems without ALSA. */
    std::unique_ptr<juce::AudioIODeviceType> createAlsaType();

    /** Replaces the ALSA device type of an AudioDeviceManager that hasn't been initialised
        with the one above. */
    void useSimpleAlsaList(juce::AudioDeviceManager&);
}
