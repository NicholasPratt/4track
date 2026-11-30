#include "AutomationLanes.h"
#include "AudioEngine.h"

//==============================================================================
// Shapes

Automation::Shape Automation::shapeOf(const te::AutomatableParameter& param)
{
    Shape shape;
    shape.range = param.valueRange;

    if (auto* effect = dynamic_cast<EffectPlugin*>(param.getPlugin()))
    {
        for (auto& c : effect->getControls())
            if (c.param == &param && c.kind != EffectPlugin::Control::Kind::Knob)
            {
                shape.states = true;
                shape.toggle = c.kind == EffectPlugin::Control::Kind::Toggle;
                shape.stateNames = c.choices;
                for (int i = 0; i < c.choices.size(); ++i)
                    shape.stateValues.push_back((float) i);
            }
        return shape;
    }

    // Plugins that say their parameter has a few states (most VST3 switches and menus do).
    const int n = param.isDiscrete() ? param.getNumberOfStates() : 0;
    if (n >= 2 && n <= 64)
    {
        shape.states = true;
        auto& p = const_cast<te::AutomatableParameter&>(param);
        for (int i = 0; i < n; ++i)
        {
            const float v = param.getValueForState(i);
            shape.stateValues.push_back(v);
            auto name = param.hasLabels() ? param.getLabelForValue(v) : p.valueToString(v);
            shape.stateNames.add(name.isNotEmpty() ? name : juce::String(i + 1));
        }
        shape.toggle = n == 2 && shape.stateNames[0].equalsIgnoreCase("Off") && shape.stateNames[1].equalsIgnoreCase("On");
    }
    return shape;
}

float Automation::Shape::proportionOf(float value) const
{
    if (states)
        return stateValues.size() > 1 ? (float) stateOf(value) / (float) (stateValues.size() - 1) : 0.0f;
    if (range.getRange().getLength() <= 0.0f)
        return 0.5f;
    return juce::jlimit(0.0f, 1.0f, range.convertTo0to1(range.getRange().clipValue(value)));
}

float Automation::Shape::valueAt(float proportion) const
{
    proportion = juce::jlimit(0.0f, 1.0f, proportion);
    if (states)
        return stateValues.empty() ? 0.0f : stateValues[(size_t) juce::roundToInt(proportion * (float) (stateValues.size() - 1))];
    return range.convertFrom0to1(proportion);
}

float Automation::Shape::snap(float value) const
{
    if (states)
        return stateValues.empty() ? value : stateValues[(size_t) stateOf(value)];
    return range.snapToLegalValue(range.getRange().clipValue(value));
}

int Automation::Shape::stateOf(float value) const
{
    int best = 0;
    for (size_t i = 1; i < stateValues.size(); ++i)
        if (std::abs(stateValues[i] - value) < std::abs(stateValues[(size_t) best] - value))
            best = (int) i;
    return best;
}

//==============================================================================
// State blocks

std::vector<Automation::Block> Automation::blocks(const te::AutomatableParameter& param)
{
    auto& curve = param.getCurve();
    if (curve.getNumPoints() == 0)
        return { { 0.0, param.getCurrentBaseValue() } };

    std::vector<Block> out { { 0.0, curve.getPointValue(0) } };
    for (int i = 1; i < curve.getNumPoints(); ++i)
    {
        const float v = curve.getPointValue(i);
        if (std::abs(v - out.back().value) > 1.0e-6f)
            out.push_back({ curve.getPointTime(i).inSeconds(), v });
    }
    return out;
}

void Automation::writeBlocks(te::AutomatableParameter& param, std::vector<Block> in, juce::UndoManager* um)
{
    std::sort(in.begin(), in.end(), [](const Block& a, const Block& b) { return a.start < b.start; });
    std::vector<Block> merged;
    for (auto& b : in)
    {
        if (!merged.empty() && std::abs(merged.back().value - b.value) <= 1.0e-6f)
            continue;
        if (!merged.empty() && b.start - merged.back().start < 1.0e-6)
        {
            merged.back().value = b.value;   // two changes at one moment: the later wins
            if (merged.size() > 1 && std::abs(merged[merged.size() - 2].value - b.value) <= 1.0e-6f)
                merged.pop_back();
            continue;
        }
        merged.push_back(b);
    }
    if (merged.empty())
        return;
    merged.front().start = 0.0;

    auto& curve = param.getCurve();
    curve.clear(um);
    curve.addPoint(te::TimePosition(), merged.front().value, 0.0f, um);
    for (size_t i = 1; i < merged.size(); ++i)
    {
        const auto at = te::TimePosition::fromSeconds(merged[i].start);
        curve.addPoint(at, merged[i - 1].value, 0.0f, um);   // holds until here...
        curve.addPoint(at, merged[i].value, 0.0f, um);       // ...then jumps
    }
}

void Automation::setStateFrom(te::AutomatableParameter& param, double time, float value, juce::UndoManager* um)
{
    auto list = blocks(param);
    size_t k = 0;
    for (size_t i = 0; i < list.size(); ++i)
        if (list[i].start <= time + 1.0e-9)
            k = i;
    if (std::abs(list[k].start - time) < 1.0e-6 || time <= 0.0)
        list[k].value = value;
    else
        list.insert(list.begin() + (long) k + 1, { time, value });
    writeBlocks(param, std::move(list), um);
}

void Automation::moveBoundary(te::AutomatableParameter& param, int block, double time, juce::UndoManager* um)
{
    auto list = blocks(param);
    if (block <= 0 || block >= (int) list.size())
        return;
    const double low = list[(size_t) block - 1].start + 1.0e-3;
    const double high = block + 1 < (int) list.size() ? list[(size_t) block + 1].start - 1.0e-3 : 1.0e9;
    list[(size_t) block].start = juce::jlimit(low, juce::jmax(low, high), time);
    writeBlocks(param, std::move(list), um);
}

//==============================================================================
// The lanes on each track

namespace
{
    const juce::Identifier& laneProperty(int lane)
    {
        static const std::array<juce::Identifier, AudioEngine::kAutomationLanes> ids { "eightTrackLane1", "eightTrackLane2",
                                                                                       "eightTrackLane3", "eightTrackLane4" };
        return ids[(size_t) lane];
    }
    const juce::Identifier lanesOpenProperty { "eightTrackLanesOpen" };
    const juce::Identifier shownLaneProperty { "eightTrackShownLane" };
}

juce::String AudioEngine::getLaneKey(int track, int lane) const
{
    auto* t = juce::isPositiveAndBelow(lane, kAutomationLanes) ? getAudioTrack(track) : nullptr;
    return t != nullptr ? t->state[laneProperty(lane)].toString() : juce::String();
}

te::AutomatableParameter* AudioEngine::getLaneTarget(int track, int lane) const
{
    return findAutomationTarget(track, getLaneKey(track, lane));
}

int AudioEngine::findLane(int track, const juce::String& key) const
{
    if (key.isEmpty())
        return -1;
    for (int lane = 0; lane < kAutomationLanes; ++lane)
        if (getLaneKey(track, lane) == key)
            return lane;
    return -1;
}

void AudioEngine::setLane(int track, int lane, const juce::String& key)
{
    auto* t = juce::isPositiveAndBelow(lane, kAutomationLanes) ? getAudioTrack(track) : nullptr;
    if (t == nullptr || edit == nullptr)
        return;
    const auto old = getLaneKey(track, lane);
    if (old == key)
        return;

    auto& um = edit->getUndoManager();
    um.beginNewTransaction(key.isEmpty() ? "Empty automation lane" : "Automation lane");
    if (const int other = findLane(track, key); other >= 0)
        t->state.setProperty(laneProperty(other), juce::String(), &um);   // it moves here
    if (auto* replaced = findAutomationTarget(track, old))
        if (replaced->hasAutomationPoints())
            replaced->getCurve().clear(&um);
    t->state.setProperty(laneProperty(lane), key, &um);
    um.beginNewTransaction();
}

void AudioEngine::clearLanes(int track, juce::UndoManager& um)
{
    for (auto& target : getAutomationTargets(track))
        if (target.param->hasAutomationPoints())
            target.param->getCurve().clear(&um);
    if (auto* t = getAudioTrack(track))
        for (int lane = 0; lane < kAutomationLanes; ++lane)
            if (getLaneKey(track, lane).isNotEmpty())
                t->state.setProperty(laneProperty(lane), juce::String(), &um);
}

bool AudioEngine::areLanesOpen(int track) const
{
    auto* t = getAudioTrack(track);
    return t != nullptr && (bool) t->state[lanesOpenProperty];
}

void AudioEngine::setLanesOpen(int track, bool open)
{
    if (auto* t = getAudioTrack(track))
        t->state.setProperty(lanesOpenProperty, open, nullptr);
}

int AudioEngine::getShownLane(int track) const
{
    auto* t = getAudioTrack(track);
    return t != nullptr ? juce::jlimit(0, kAutomationLanes - 1, (int) t->state[shownLaneProperty]) : 0;
}

void AudioEngine::setShownLane(int track, int lane)
{
    auto* t = juce::isPositiveAndBelow(lane, kAutomationLanes) ? getAudioTrack(track) : nullptr;
    if (t != nullptr)
        t->state.setProperty(shownLaneProperty, lane, nullptr);
}

void AudioEngine::adoptAutomation(int track)
{
    auto* t = getAudioTrack(track);
    if (t == nullptr)
        return;
    int firstAdopted = -1;
    for (auto& target : getAutomationTargets(track))
    {
        if (!target.param->hasAutomationPoints() || findLane(track, target.key) >= 0)
            continue;
        for (int lane = 0; lane < kAutomationLanes; ++lane)
            if (getLaneTarget(track, lane) == nullptr)
            {
                t->state.setProperty(laneProperty(lane), target.key, nullptr);
                if (firstAdopted < 0)
                    firstAdopted = lane;
                break;
            }
    }
    if (firstAdopted >= 0)
    {
        setLanesOpen(track, true);
        if (getLaneTarget(track, getShownLane(track)) == nullptr)
            setShownLane(track, firstAdopted);
    }
}
