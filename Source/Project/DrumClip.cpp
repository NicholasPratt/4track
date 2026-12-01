#include "DrumClip.h"
#include "../Audio/DrumSampler.h"

namespace
{
    constexpr double kToleranceBeats = 0.002;   // 1 ms at 120 BPM
    constexpr double epsilon = 1.0e-6;
    const juce::Identifier stepsPerBarID { "hachiDrumStepsPerBar" };

    double stepBeatsOf(int stepsPerBar) { return 4.0 / stepsPerBar; }

    const juce::Identifier swingID { "hachiDrumSwing" };

    /** Where steps start and end, in beats. */
    struct Steps
    {
        double stepBeats;
        int swing;
        double start(int step) const { return (step + DrumPattern::swingDelay(step, swing)) * stepBeats; }
        double length(int step) const { return DrumPattern::swingSpan(step, swing) * stepBeats; }
        /** The step a beat falls in. A note a hair early belongs to the step it was meant for. */
        int at(double beat) const
        {
            const int step = (int) std::floor((beat + kToleranceBeats) / stepBeats);
            return beat + kToleranceBeats < start(step) ? step - 1 : step;
        }
    };

    Steps stepsOf(const te::MidiClip& clip, int stepsPerBar) { return { stepBeatsOf(stepsPerBar), DrumClip::getSwing(clip) }; }

    int padOf(const te::MidiNote& n)
    {
        const int pad = n.getNoteNumber() - DrumSampler::kFirstNote;
        return juce::isPositiveAndBelow(pad, DrumSampler::kPads) ? pad : -1;
    }

    std::map<std::pair<int, int>, std::vector<DrumClip::Note>> notesByCell(te::MidiClip& clip, const Steps& steps)
    {
        std::map<std::pair<int, int>, std::vector<DrumClip::Note>> cells;
        const auto beats = DrumClip::contentBeats(clip);
        for (auto* n : clip.getSequence().getNotes())
        {
            const int pad = padOf(*n);
            const double at = n->getStartBeat().inBeats();
            if (pad < 0 || at < beats.getStart() - epsilon || at >= beats.getEnd() - epsilon)
                continue;
            const int step = steps.at(at);
            cells[{ pad, step }].push_back({ (at - steps.start(step)) / steps.length(step), n->getVelocity() });
        }
        for (auto& cell : cells)
            std::stable_sort(cell.second.begin(), cell.second.end(),
                             [](const DrumClip::Note& a, const DrumClip::Note& b) { return a.offset < b.offset; });
        return cells;
    }
}

DrumClip::Cell DrumClip::decode(std::vector<Note> notes, double stepBeats)
{
    Cell cell;
    cell.notes = std::move(notes);
    if (cell.notes.empty())
        return cell;

    const double tolerance = kToleranceBeats / stepBeats;
    for (int hit = 0; hit < 4; ++hit)
        for (int roll = 0; roll < (int) DrumPattern::kRollHits.size(); ++roll)
            for (int ramp = 0; ramp < (roll == 0 ? 1 : 3); ++ramp)
            {
                const DrumPattern::Step candidate { true, (DrumPattern::Hit) hit, roll, (DrumPattern::Ramp) ramp };
                size_t i = 0;
                bool same = true;
                DrumPattern::forEachNote(candidate, stepBeats, [&](double offset, double, int velocity)
                {
                    same = same && i < cell.notes.size() && cell.notes[i].velocity == velocity
                           && std::abs(cell.notes[i].offset - offset) <= tolerance;
                    ++i;
                });
                if (same && i == cell.notes.size())
                {
                    cell.step = candidate;
                    return cell;
                }
            }

    cell.exact = false;
    int loudest = 0;
    for (auto& n : cell.notes)
        loudest = juce::jmax(loudest, n.velocity);
    cell.step.on = true;
    cell.step.hit = loudest > (DrumPattern::kVelocity + DrumPattern::kAccentVelocity) / 2 ? DrumPattern::Hit::Accent
                  : loudest < (DrumPattern::kVelocity + DrumPattern::kGhostVelocity) / 2  ? DrumPattern::Hit::Ghost
                                                                                           : DrumPattern::Hit::Hit;
    return cell;
}

DrumClip::Cells DrumClip::read(te::MidiClip& clip, int stepsPerBar)
{
    const auto steps = stepsOf(clip, stepsPerBar);
    Cells cells;
    for (auto& [where, notes] : notesByCell(clip, steps))
        cells[where] = decode(std::move(notes), steps.length(where.second));
    return cells;
}

DrumClip::Cell DrumClip::readCell(te::MidiClip& clip, int stepsPerBar, int pad, int step)
{
    const auto cells = read(clip, stepsPerBar);
    const auto found = cells.find({ pad, step });
    return found != cells.end() ? found->second : Cell {};
}

juce::Range<double> DrumClip::contentBeats(const te::MidiClip& clip)
{
    const auto pos = clip.getPosition();
    const double a = clip.getContentBeatAtTime(pos.getStart()).inBeats();
    return { a, juce::jmax(a, clip.getContentBeatAtTime(pos.getEnd()).inBeats()) };
}

bool DrumClip::writeCell(Project& project, te::MidiClip& clip, int stepsPerBar, int pad, int step, DrumPattern::Step s)
{
    const auto steps = stepsOf(clip, stepsPerBar);
    const auto beats = contentBeats(clip);
    const double start = steps.start(step), stepBeats = steps.length(step);
    if (!juce::isPositiveAndBelow(pad, DrumSampler::kPads)
        || start < beats.getStart() - kToleranceBeats || start >= beats.getEnd() - kToleranceBeats)
        return false;

    auto& undo = project.getEdit().getUndoManager();
    auto& sequence = clip.getSequence();
    undo.beginNewTransaction("Edit drums");
    std::vector<juce::ValueTree> old;
    for (auto* n : sequence.getNotes())
        if (padOf(*n) == pad && steps.at(n->getStartBeat().inBeats()) == step)
            old.push_back(n->state);
    for (auto& state : old)
        if (auto* n = sequence.getNoteFor(state))
            sequence.removeNote(*n, &undo);
    DrumPattern::forEachNote(s, stepBeats, [&](double offset, double length, int velocity)
    {
        const double at = start + offset * stepBeats;
        sequence.addNote(DrumSampler::kFirstNote + pad, te::BeatPosition::fromBeats(at),
                         te::BeatDuration::fromBeats(length * stepBeats), velocity, 0, &undo);
    });
    undo.beginNewTransaction();
    project.markDirty();
    return true;
}

void DrumClip::clear(Project& project, te::MidiClip& clip)
{
    auto& undo = project.getEdit().getUndoManager();
    auto& sequence = clip.getSequence();
    const auto beats = contentBeats(clip);
    std::vector<juce::ValueTree> old;
    for (auto* n : sequence.getNotes())
        if (const double at = n->getStartBeat().inBeats();
            padOf(*n) >= 0 && at >= beats.getStart() - epsilon && at < beats.getEnd() - epsilon)
            old.push_back(n->state);
    if (old.empty())
        return;
    undo.beginNewTransaction("Clear drums");
    for (auto& state : old)
        if (auto* n = sequence.getNoteFor(state))
            sequence.removeNote(*n, &undo);
    undo.beginNewTransaction();
    project.markDirty();
}

int DrumClip::getStepsPerBar(te::MidiClip& clip)
{
    if (const int chosen = clip.state[stepsPerBarID]; DrumPattern::isStepsPerBar(chosen))
        return chosen;
    int best = DrumPattern::kDefaultStepsPerBar, fewest = std::numeric_limits<int>::max();
    for (int perBar : { 16, 32, 8 })   // the first wins a tie
    {
        int inexact = 0;
        for (auto& cell : read(clip, perBar))
            inexact += cell.second.exact ? 0 : 1;
        if (inexact < fewest)
        {
            best = perBar;
            fewest = inexact;
        }
    }
    return best;
}

void DrumClip::setStepsPerBar(te::MidiClip& clip, int stepsPerBar, juce::UndoManager* undo)
{
    if (DrumPattern::isStepsPerBar(stepsPerBar))
        clip.state.setProperty(stepsPerBarID, stepsPerBar, undo);
}

int DrumClip::getSwing(const te::MidiClip& clip)
{
    return juce::jlimit(0, DrumPattern::kMaxSwing, (int) clip.state[swingID]);
}

void DrumClip::storeSwing(te::MidiClip& clip, int swing, juce::UndoManager* undo)
{
    swing = juce::jlimit(0, DrumPattern::kMaxSwing, swing);
    if (swing == 0)
        clip.state.removeProperty(swingID, undo);
    else
        clip.state.setProperty(swingID, swing, undo);
}

void DrumClip::setSwing(Project& project, te::MidiClip& clip, int stepsPerBar, int swing)
{
    swing = juce::jlimit(0, DrumPattern::kMaxSwing, swing);
    const auto from = stepsOf(clip, stepsPerBar);
    const Steps to { from.stepBeats, swing };
    if (to.swing == from.swing)
        return;

    // Every pad note, trimmed off or not, so extending the clip shows the same groove.
    std::map<std::pair<int, int>, std::vector<te::MidiNote*>> cells;
    for (auto* n : clip.getSequence().getNotes())
        if (const int pad = padOf(*n); pad >= 0)
            cells[{ pad, from.at(n->getStartBeat().inBeats()) }].push_back(n);

    struct Move { te::MidiNote* note; double start; };
    std::vector<Move> moves;
    for (auto& [where, notes] : cells)
    {
        const int step = where.second;
        std::stable_sort(notes.begin(), notes.end(), [](auto* a, auto* b) { return a->getStartBeat() < b->getStartBeat(); });
        std::vector<Note> offsets;
        for (auto* n : notes)
            offsets.push_back({ (n->getStartBeat().inBeats() - from.start(step)) / from.length(step), n->getVelocity() });
        if (const auto cell = decode(offsets, from.length(step)); cell.exact)
        {
            size_t i = 0;   // a flam keeps its gap
            DrumPattern::forEachNote(cell.step, to.length(step), [&](double offset, double, int) { offsets[i++].offset = offset; });
        }
        for (size_t i = 0; i < notes.size(); ++i)
            moves.push_back({ notes[i], to.start(step) + offsets[i].offset * to.length(step) });
    }

    auto& undo = project.getEdit().getUndoManager();
    undo.beginNewTransaction("Change drum swing");
    storeSwing(clip, swing, &undo);
    for (auto& move : moves)
        if (const auto start = te::BeatPosition::fromBeats(juce::jmax(0.0, move.start)); start != move.note->getStartBeat())
            move.note->setStartAndLength(start, move.note->getLengthBeats(), &undo);
    undo.beginNewTransaction();
    project.markDirty();
}
