#include "Presets.h"

/*
    8track's built-in presets. Each one names only the controls it changes; the rest are at
    their defaults. Values are in the control's own units (dB, Hz, ms, 0..1 for percentages),
    and a control with states takes the state's name ("Notch", "1/8 D", "On").
    Every effect also gets "Default", which puts the controls back (and keeps your sounds).
*/
namespace
{
    struct Definition
    {
        const char* type;
        const char* name;
        std::vector<std::pair<const char*, juce::var>> values;
        std::vector<std::pair<const char*, const char*>> properties {};
        bool keepSounds = false;   // for presets that shape your sound rather than replace it
    };

    const std::vector<Definition>& definitions()
    {
        static const std::vector<Definition> all {
            // Noise Gate
            { "eightTrackGate", "Gentle Cleanup", { { "threshold", -50.0 }, { "hysteresis", 6.0 }, { "attack", 2.0 }, { "hold", 80.0 }, { "release", 250.0 }, { "floor", -18.0 } } },
            { "eightTrackGate", "Tight Drums", { { "threshold", -30.0 }, { "hysteresis", 3.0 }, { "attack", 0.2 }, { "hold", 15.0 }, { "release", 60.0 }, { "floor", -80.0 } } },
            { "eightTrackGate", "Kick Only", { { "threshold", -24.0 }, { "keyFilter", 20.0 }, { "attack", 0.1 }, { "hold", 40.0 }, { "release", 90.0 } } },
            { "eightTrackGate", "Hum Killer", { { "threshold", -55.0 }, { "keyFilter", 300.0 }, { "attack", 5.0 }, { "hold", 120.0 }, { "release", 400.0 }, { "floor", -30.0 } } },

            // Compressor
            { "eightTrackCompressor", "Vocal Leveller", { { "threshold", -20.0 }, { "ratio", 3.0 }, { "knee", 8.0 }, { "attack", 8.0 }, { "release", 120.0 }, { "makeup", 4.0 }, { "detect", "RMS" } } },
            { "eightTrackCompressor", "Drum Punch", { { "threshold", -16.0 }, { "ratio", 4.0 }, { "knee", 3.0 }, { "attack", 25.0 }, { "release", 80.0 }, { "makeup", 3.0 } } },
            { "eightTrackCompressor", "Bass Glue", { { "threshold", -22.0 }, { "ratio", 4.0 }, { "knee", 6.0 }, { "attack", 15.0 }, { "release", 200.0 }, { "makeup", 4.0 }, { "detect", "RMS" } } },
            { "eightTrackCompressor", "Bus Glue", { { "threshold", -14.0 }, { "ratio", 2.0 }, { "knee", 10.0 }, { "attack", 30.0 }, { "release", 300.0 }, { "makeup", 2.0 }, { "detect", "RMS" } } },
            { "eightTrackCompressor", "Parallel Smash", { { "threshold", -40.0 }, { "ratio", 20.0 }, { "knee", 0.0 }, { "attack", 1.0 }, { "release", 60.0 }, { "makeup", 14.0 }, { "mix", 0.35 } } },
            { "eightTrackCompressor", "Sidechain Pump", { { "threshold", -30.0 }, { "ratio", 8.0 }, { "knee", 2.0 }, { "attack", 1.0 }, { "release", 180.0 }, { "keyFilter", 120.0 } } },

            // Limiter
            { "eightTrackLimiter", "Safe Master", { { "gain", 0.0 }, { "ceiling", -1.0 }, { "release", 100.0 }, { "truePeak", "On" } } },
            { "eightTrackLimiter", "Loud Master", { { "gain", 6.0 }, { "ceiling", -1.0 }, { "release", 60.0 }, { "truePeak", "On" } } },
            { "eightTrackLimiter", "Transparent", { { "gain", 2.0 }, { "ceiling", -0.5 }, { "release", 250.0 }, { "truePeak", "On" } } },

            // Drive
            { "eightTrackDrive", "Edge of Breakup", { { "model", "Tube" }, { "drive", 10.0 }, { "tone", 0.55 }, { "cab", "2x12" }, { "level", -6.0 } } },
            { "eightTrackDrive", "Classic Overdrive", { { "model", "Overdrive" }, { "drive", 24.0 }, { "tone", 0.6 }, { "cab", "4x12" }, { "level", -14.0 } } },
            { "eightTrackDrive", "High Gain Stack", { { "model", "Distortion" }, { "drive", 38.0 }, { "tone", 0.5 }, { "cab", "4x12" }, { "level", -22.0 } } },
            { "eightTrackDrive", "Fuzz Box", { { "model", "Fuzz" }, { "drive", 34.0 }, { "bias", 0.5 }, { "tone", 0.45 }, { "cab", "1x12 Open" }, { "level", -20.0 } } },
            { "eightTrackDrive", "Bass Grit", { { "model", "Tube" }, { "drive", 16.0 }, { "tone", 0.4 }, { "cab", "1x15 Bass" }, { "level", -10.0 }, { "mix", 0.6 } } },
            { "eightTrackDrive", "Lo-Fi Vocal", { { "model", "Overdrive" }, { "drive", 14.0 }, { "tone", 0.35 }, { "cab", "1x12 Open" }, { "level", -8.0 }, { "mix", 0.7 } } },

            // Delay
            { "eightTrackDelay", "Slapback", { { "sync", "Off" }, { "time", 110.0 }, { "feedback", 0.1 }, { "lowCut", 150.0 }, { "highCut", 5000.0 }, { "mix", 0.25 } } },
            { "eightTrackDelay", "Quarter Echo", { { "sync", "On" }, { "division", "1/4" }, { "feedback", 0.35 }, { "mix", 0.25 } } },
            { "eightTrackDelay", "Dotted Eighth", { { "sync", "On" }, { "division", "1/8 D" }, { "feedback", 0.45 }, { "highCut", 6000.0 }, { "mix", 0.3 } } },
            { "eightTrackDelay", "Ping-Pong Eighths", { { "sync", "On" }, { "division", "1/8" }, { "feedback", 0.4 }, { "pingPong", "On" }, { "mix", 0.3 } } },
            { "eightTrackDelay", "Tape Space", { { "sync", "On" }, { "division", "1/4 T" }, { "feedback", 0.6 }, { "lowCut", 250.0 }, { "highCut", 2500.0 }, { "mix", 0.3 } } },
            { "eightTrackDelay", "Dub Throw", { { "sync", "On" }, { "division", "1/4 D" }, { "feedback", 0.8 }, { "lowCut", 300.0 }, { "highCut", 3000.0 }, { "pingPong", "On" }, { "mix", 0.45 } } },

            // Chorus
            { "eightTrackChorus", "Juno I", { { "mode", "Juno I" } } },
            { "eightTrackChorus", "Juno II", { { "mode", "Juno II" } } },
            { "eightTrackChorus", "Juno I+II Warble", { { "mode", "Juno I+II" } } },
            { "eightTrackChorus", "CE-2 Guitar", { { "mode", "CE-2" }, { "rate", 0.9 }, { "depth", 0.55 }, { "mix", 0.5 } } },
            { "eightTrackChorus", "CE-2 Slow Shimmer", { { "mode", "CE-2" }, { "rate", 0.3 }, { "depth", 0.8 }, { "mix", 0.5 } } },
            { "eightTrackChorus", "Dimension Subtle", { { "mode", "Dimension 1" } } },
            { "eightTrackChorus", "Dimension Wide", { { "mode", "Dimension 4" } } },

            // Reverb
            { "eightTrackReverb", "Small Room", { { "space", "Room" }, { "preDelay", 5.0 }, { "size", 40.0 }, { "decay", 0.6 }, { "early", 0.5 }, { "mix", 0.2 } } },
            { "eightTrackReverb", "Vocal Plate", { { "space", "Plate" }, { "preDelay", 30.0 }, { "size", 90.0 }, { "decay", 1.8 }, { "lowCut", 200.0 }, { "highCut", 8000.0 }, { "mix", 0.25 } } },
            { "eightTrackReverb", "Drum Chamber", { { "space", "Chamber" }, { "preDelay", 10.0 }, { "size", 70.0 }, { "decay", 1.2 }, { "lowCut", 250.0 }, { "mix", 0.18 } } },
            { "eightTrackReverb", "Big Hall", { { "space", "Hall" }, { "preDelay", 40.0 }, { "size", 200.0 }, { "decay", 3.5 }, { "mix", 0.3 } } },
            { "eightTrackReverb", "Cathedral", { { "space", "Cathedral" }, { "preDelay", 60.0 }, { "size", 450.0 }, { "decay", 8.0 }, { "damping", 0.5 }, { "mix", 0.35 } } },
            { "eightTrackReverb", "Shimmer Pad", { { "space", "Hall" }, { "preDelay", 50.0 }, { "size", 300.0 }, { "decay", 9.0 }, { "shimmer", 0.5 }, { "interval", "+12 Octave" }, { "mix", 0.4 } } },
            { "eightTrackReverb", "Fifths Shimmer", { { "space", "Cathedral" }, { "size", 400.0 }, { "decay", 12.0 }, { "shimmer", 0.4 }, { "interval", "+7 Fifth" }, { "mix", 0.45 } } },
            { "eightTrackReverb", "Ambience", { { "space", "Ambience" }, { "preDelay", 0.0 }, { "size", 30.0 }, { "decay", 0.4 }, { "early", 0.7 }, { "mix", 0.15 } } },

            // Auto Pan
            { "eightTrackAutoPan", "Gentle Sway", { { "sync", "On" }, { "division", "1/1" }, { "wave", "Sine" }, { "depth", 0.4 } } },
            { "eightTrackAutoPan", "Eighth Note Bounce", { { "sync", "On" }, { "division", "1/8" }, { "wave", "Square" }, { "depth", 0.8 } } },
            { "eightTrackAutoPan", "Tremolo-ish Swirl", { { "sync", "On" }, { "division", "1/16" }, { "wave", "Triangle" }, { "depth", 1.0 } } },
            { "eightTrackAutoPan", "Random Drift", { { "sync", "On" }, { "division", "1/4" }, { "wave", "Random" }, { "depth", 0.6 } } },

            // Filter
            { "eightTrackFilter", "Warm Low Pass", { { "mode", "Low Pass" }, { "slope", "24 dB" }, { "cutoff", 2500.0 }, { "resonance", 0.15 } } },
            { "eightTrackFilter", "Telephone", { { "mode", "Band Pass" }, { "slope", "24 dB" }, { "cutoff", 1500.0 }, { "resonance", 0.3 }, { "drive", 6.0 } } },
            { "eightTrackFilter", "Thin It Out", { { "mode", "High Pass" }, { "slope", "12 dB" }, { "cutoff", 400.0 }, { "resonance", 0.1 } } },
            { "eightTrackFilter", "Quarter Wah", { { "mode", "Band Pass" }, { "cutoff", 800.0 }, { "resonance", 0.6 }, { "lfoDepth", 2.0 }, { "lfoSync", "On" }, { "lfoDivision", "1/4" }, { "lfoWave", "Triangle" } } },
            { "eightTrackFilter", "Bar Sweep", { { "mode", "Low Pass" }, { "slope", "24 dB" }, { "cutoff", 600.0 }, { "resonance", 0.45 }, { "lfoDepth", 3.0 }, { "lfoSync", "On" }, { "lfoDivision", "1/1" }, { "lfoWave", "Saw Up" } } },
            { "eightTrackFilter", "Stereo Swirl", { { "mode", "Notch" }, { "cutoff", 1200.0 }, { "resonance", 0.3 }, { "lfoDepth", 1.5 }, { "lfoSync", "On" }, { "lfoDivision", "1/2" }, { "lfoSpread", 90.0 } } },

            // Pitch Shifter
            { "eightTrackPitch", "Octave Up", { { "pitch", 12.0 }, { "mix", 0.5 } } },
            { "eightTrackPitch", "Octave Down", { { "pitch", -12.0 }, { "mix", 0.5 } } },
            { "eightTrackPitch", "Fifth Harmony", { { "pitch", 7.0 }, { "mix", 0.4 } } },
            { "eightTrackPitch", "Wide Detune", { { "pitch", 0.0 }, { "fine", 12.0 }, { "mix", 0.4 } } },
            { "eightTrackPitch", "Chipmunk", { { "pitch", 7.0 }, { "keepFormants", "Off" }, { "formant", 6.0 } } },
            { "eightTrackPitch", "Deep Voice", { { "pitch", -5.0 }, { "keepFormants", "On" }, { "formant", -4.0 } } },

            // Doubler
            { "eightTrackDoubler", "Tight Double", { { "voices", "1 (Centre)" }, { "delay", 15.0 }, { "detune", 5.0 }, { "mix", 0.4 } } },
            { "eightTrackDoubler", "Stereo Double", { { "voices", "2 (Left & Right)" }, { "delay", 22.0 }, { "detune", 9.0 }, { "width", 0.9 }, { "mix", 0.5 } } },
            { "eightTrackDoubler", "Gang Vocals", { { "voices", "4 (Wide)" }, { "delay", 35.0 }, { "detune", 16.0 }, { "variation", 0.8 }, { "width", 1.0 }, { "mix", 0.55 } } },
            { "eightTrackDoubler", "Guitar Wall", { { "voices", "2 (Left & Right)" }, { "delay", 28.0 }, { "detune", 7.0 }, { "variation", 0.6 }, { "width", 1.0 }, { "lowCut", 100.0 }, { "highCut", 12000.0 }, { "mix", 0.6 } } },

            // EQ
            { "eightTrackEq", "Vocal Presence", { { "band1On", "On" }, { "band1Freq", 100.0 }, { "band2Gain", -2.0 }, { "band2Freq", 250.0 },
                                                  { "band3Gain", -2.0 }, { "band3Freq", 500.0 }, { "band4Gain", 3.0 }, { "band4Freq", 3500.0 }, { "band5Gain", 2.5 } } },
            { "eightTrackEq", "Kick Weight", { { "band2Gain", 4.0 }, { "band2Freq", 60.0 }, { "band3Gain", -5.0 }, { "band3Freq", 350.0 }, { "band3Q", 1.5 },
                                               { "band4Gain", 3.0 }, { "band4Freq", 3000.0 } } },
            { "eightTrackEq", "Bright Acoustic", { { "band1On", "On" }, { "band1Freq", 90.0 }, { "band3Gain", -3.0 }, { "band3Freq", 300.0 }, { "band5Gain", 3.0 }, { "band5Freq", 8000.0 } } },
            { "eightTrackEq", "Bass Clarity", { { "band2Gain", 2.0 }, { "band2Freq", 80.0 }, { "band3Gain", -3.0 }, { "band3Freq", 250.0 }, { "band4Gain", 3.0 }, { "band4Freq", 1500.0 } } },
            { "eightTrackEq", "Low Cut Only", { { "band1On", "On" }, { "band1Freq", 100.0 } } },

            // De-Esser
            { "eightTrackDeEsser", "Gentle", { { "frequency", 6500.0 }, { "threshold", -28.0 }, { "range", 6.0 } } },
            { "eightTrackDeEsser", "Strong", { { "frequency", 6000.0 }, { "threshold", -36.0 }, { "range", 14.0 } } },
            { "eightTrackDeEsser", "Deep Voice", { { "frequency", 4500.0 }, { "threshold", -30.0 }, { "range", 8.0 } } },
            { "eightTrackDeEsser", "Bright Voice", { { "frequency", 8000.0 }, { "threshold", -30.0 }, { "range", 10.0 }, { "detect", "Band Pass" } } },

            // Analog Synth
            { "eightTrackAnalogSynth", "Juno Strings", { { "voiceMode", "Poly I" }, { "saw", "On" }, { "pulse", "Off" }, { "sub", 0.15 }, { "cutoff", 0.62 }, { "resonance", 0.1 },
                                                         { "envAmount", 0.12 }, { "attack", 0.4 }, { "decay", 0.6 }, { "sustain", 0.85 }, { "release", 0.55 }, { "chorus", "I+II" } } },
            { "eightTrackAnalogSynth", "Warm Pad", { { "voiceMode", "Poly II" }, { "saw", "On" }, { "pulse", "On" }, { "pwmSource", "LFO" }, { "pwm", 0.5 }, { "sub", 0.3 },
                                                     { "cutoff", 0.45 }, { "resonance", 0.15 }, { "envAmount", 0.2 }, { "attack", 0.55 }, { "decay", 0.7 }, { "sustain", 0.8 },
                                                     { "release", 0.7 }, { "lfoRate", 0.25 }, { "chorus", "II" } } },
            { "eightTrackAnalogSynth", "Poly Brass", { { "voiceMode", "Poly I" }, { "saw", "On" }, { "sub", 0.2 }, { "cutoff", 0.35 }, { "resonance", 0.1 }, { "envAmount", 0.55 },
                                                       { "attack", 0.15 }, { "decay", 0.45 }, { "sustain", 0.65 }, { "release", 0.3 }, { "chorus", "I" } } },
            { "eightTrackAnalogSynth", "Pluck", { { "voiceMode", "Poly I" }, { "saw", "On" }, { "pulse", "On" }, { "pwmSource", "Manual" }, { "pwm", 0.3 }, { "cutoff", 0.3 },
                                                  { "resonance", 0.25 }, { "envAmount", 0.6 }, { "attack", 0.0 }, { "decay", 0.35 }, { "sustain", 0.0 }, { "release", 0.3 },
                                                  { "chorus", "I" } } },
            { "eightTrackAnalogSynth", "Mono Bass", { { "voiceMode", "Mono" }, { "saw", "Off" }, { "pulse", "On" }, { "pwmSource", "Manual" }, { "pwm", 0.0 }, { "sub", 0.8 },
                                                      { "range", "16'" }, { "cutoff", 0.25 }, { "resonance", 0.35 }, { "envAmount", 0.45 }, { "attack", 0.0 }, { "decay", 0.35 },
                                                      { "sustain", 0.3 }, { "release", 0.12 }, { "chorus", "Off" }, { "glide", 0.05 } } },
            { "eightTrackAnalogSynth", "Acid Lead", { { "voiceMode", "Mono" }, { "saw", "On" }, { "sub", 0.0 }, { "cutoff", 0.28 }, { "resonance", 0.8 }, { "envAmount", 0.7 },
                                                      { "attack", 0.0 }, { "decay", 0.3 }, { "sustain", 0.1 }, { "release", 0.1 }, { "envModel", "Analog" }, { "chorus", "Off" },
                                                      { "glide", 0.15 } } },
            { "eightTrackAnalogSynth", "Vibrato Lead", { { "voiceMode", "Mono" }, { "saw", "On" }, { "pulse", "On" }, { "pwmSource", "Manual" }, { "pwm", 0.5 }, { "cutoff", 0.55 },
                                                         { "resonance", 0.2 }, { "envAmount", 0.25 }, { "attack", 0.05 }, { "sustain", 0.8 }, { "release", 0.25 },
                                                         { "lfoRate", 0.5 }, { "lfoDelay", 0.4 }, { "lfoPitch", 0.2 }, { "chorus", "I" }, { "glide", 0.1 } } },

            // Arpeggiator
            { "eightTrackArpeggiator", "Sixteenths Up", { { "mode", "Up" }, { "rate", "1/16" }, { "octaves", 1.0 }, { "gate", 0.5 } } },
            { "eightTrackArpeggiator", "Two Octave Climb", { { "mode", "Up" }, { "rate", "1/16" }, { "octaves", 2.0 }, { "gate", 0.6 } } },
            { "eightTrackArpeggiator", "Up and Down Eighths", { { "mode", "Up/Down" }, { "rate", "1/8" }, { "octaves", 2.0 }, { "gate", 0.7 } } },
            { "eightTrackArpeggiator", "Swung Groove", { { "mode", "Up" }, { "rate", "1/16" }, { "octaves", 1.0 }, { "gate", 0.4 }, { "swing", 0.3 } } },
            { "eightTrackArpeggiator", "Random Sparkle", { { "mode", "Random" }, { "rate", "1/16" }, { "octaves", 3.0 }, { "gate", 0.3 } } },
            { "eightTrackArpeggiator", "Chord Stabs", { { "mode", "Chord" }, { "rate", "1/8" }, { "gate", 0.25 }, { "latch", "On" } } },
            { "eightTrackArpeggiator", "Triplet Run", { { "mode", "Up & Down" }, { "rate", "1/8 T" }, { "octaves", 2.0 }, { "gate", 0.5 } } },

            // Sampler: these shape the sound you've loaded, and keep it
            { "eightTrackSampler", "Pad (Slow and Looped)", { { "loop", "On" }, { "loopStart", 0.3 }, { "attack", 0.6 }, { "decay", 1.0 }, { "sustain", 1.0 }, { "release", 1.5 },
                                                              { "tone", -0.2 } }, {}, true },
            { "eightTrackSampler", "Pluck", { { "loop", "Off" }, { "attack", 0.001 }, { "decay", 0.4 }, { "sustain", 0.0 }, { "release", 0.2 } }, {}, true },
            { "eightTrackSampler", "One Shot", { { "loop", "Off" }, { "attack", 0.001 }, { "decay", 10.0 }, { "sustain", 1.0 }, { "release", 10.0 } }, {}, true },
            { "eightTrackSampler", "Soft Keys", { { "attack", 0.01 }, { "decay", 1.5 }, { "sustain", 0.5 }, { "release", 0.6 }, { "velocity", 0.9 }, { "tone", -0.3 } }, {}, true },

            // Drum Sampler: the factory kits
            { "eightTrackDrumSampler", "Acoustic Kit", {}, { { "factoryKit", "acoustic" } } },
            { "eightTrackDrumSampler", "Electronic Kit", {}, { { "factoryKit", "electronic" } } },
        };
        return all;
    }

    const EffectPlugin::Control* findControl(EffectPlugin& effect, const juce::String& id)
    {
        for (auto& c : effect.getControls())
            if (c.param->paramID == id)
                return &c;
        return nullptr;
    }
}

std::vector<juce::ValueTree> Presets::factoryPresets(EffectPlugin& effect)
{
    std::vector<juce::ValueTree> out;
    auto make = [&](const char* name)
    {
        juce::ValueTree tree("PRESET");
        tree.setProperty("type", effect.getPluginType(), nullptr);
        tree.setProperty("name", name, nullptr);
        tree.setProperty("factory", true, nullptr);
        tree.setProperty("version", 1, nullptr);
        return tree;
    };

    auto defaults = make("Default");   // resets the controls, keeps your sounds and kit
    defaults.setProperty("keepSounds", true, nullptr);
    out.push_back(defaults);
    const auto type = effect.getPluginType();
    for (auto& d : definitions())
    {
        if (type != d.type)
            continue;
        auto tree = make(d.name);
        if (d.keepSounds)
            tree.setProperty("keepSounds", true, nullptr);
        for (auto& [id, value] : d.values)
        {
            const auto* c = findControl(effect, id);
            if (c == nullptr)
            {
                jassertfalse;   // a control that doesn't exist (the tests catch this)
                continue;
            }
            float v = 0;
            if (value.isString())
            {
                const int index = c->choices.indexOf(value.toString());
                jassert(index >= 0);   // a state name that doesn't exist (the tests catch this)
                if (index < 0)
                    continue;
                v = (float) index;
            }
            else
            {
                v = (float) (double) value;
            }
            juce::ValueTree entry("VALUE");
            entry.setProperty("id", juce::String(id), nullptr);
            entry.setProperty("value", v, nullptr);
            tree.appendChild(entry, nullptr);
        }
        for (auto& [id, value] : d.properties)
        {
            juce::ValueTree entry("PROPERTY");
            entry.setProperty("id", juce::String(id), nullptr);
            entry.setProperty("value", juce::String(value), nullptr);
            tree.appendChild(entry, nullptr);
        }
        out.push_back(tree);
    }
    return out;
}

juce::StringArray Presets::factoryPresetProblems(EffectPlugin& effect)
{
    juce::StringArray problems;
    const auto type = effect.getPluginType();
    for (auto& d : definitions())
    {
        if (type != d.type)
            continue;
        for (auto& [id, value] : d.values)
        {
            const auto* c = findControl(effect, id);
            if (c == nullptr)
                problems.add(juce::String(d.name) + ": no control " + id);
            else if (value.isString() && !c->choices.contains(value.toString()))
                problems.add(juce::String(d.name) + ": " + id + " has no state " + value.toString());
            else if (const auto range = c->param->getValueRange(); !value.isString()
                     && ((float) (double) value < range.getStart() - 1.0e-6f || (float) (double) value > range.getEnd() + 1.0e-6f))
                problems.add(juce::String(d.name) + ": " + id + " = " + value.toString() + " is out of range");
        }
    }
    return problems;
}
