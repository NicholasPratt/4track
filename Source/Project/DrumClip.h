#pragma once

#include "Project.h"

/**
    A MIDI clip's notes seen as drum steps: one row per Drum Sampler pad, and a grid of 8, 16
    or 32 steps a bar counted from the start of the clip's content. The notes are the only
    copy of the hits. A step whose notes are exactly what a hit type, roll and ramp play reads
    back as that; anything else (a played-in hit, a velocity changed in the piano roll) is
    still shown, where it is, and is only replaced when that step is edited.

    A clip can have swing (see DrumPattern), kept with it: its steps start and end where the
    swing puts them.
*/
namespace DrumClip
{
    struct Note { double offset; int velocity; };   // offset from the step's start, as a share of its length
    struct Cell
    {
        DrumPattern::Step step;   // the nearest hit type, when not exact
        bool exact = true;
        std::vector<Note> notes;  // in order
    };

    /** The step that plays these notes (in order), or the nearest one with exact = false. */
    Cell decode(std::vector<Note> notes, double stepBeats);

    /** Every cell that has notes, by pad and step (counted from content beat 0). */
    using Cells = std::map<std::pair<int, int>, Cell>;
    Cells read(te::MidiClip&, int stepsPerBar);
    Cell readCell(te::MidiClip&, int stepsPerBar, int pad, int step);

    /** The part of the content the clip plays, in content beats. */
    juce::Range<double> contentBeats(const te::MidiClip&);

    /** Replaces one pad's notes in a step. One undo step. False if the step is outside the clip. */
    bool writeCell(Project&, te::MidiClip&, int stepsPerBar, int pad, int step, DrumPattern::Step);
    /** Removes every pad's notes that the clip plays. One undo step. */
    void clear(Project&, te::MidiClip&);

    /** Steps per bar: kept with the clip once chosen, else whichever reads the notes best. */
    int getStepsPerBar(te::MidiClip&);
    void setStepsPerBar(te::MidiClip&, int stepsPerBar, juce::UndoManager*);

    int getSwing(const te::MidiClip&);
    /** Says how the clip's notes are swung, without moving them. */
    void storeSwing(te::MidiClip&, int swing, juce::UndoManager*);
    /** Changes the swing: every pad note moves with its step. One undo step. */
    void setSwing(Project&, te::MidiClip&, int stepsPerBar, int swing);
}
