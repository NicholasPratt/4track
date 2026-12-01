#pragma once

#include "Widgets.h"
#include "Shortcuts.h"
#include "../Project/Project.h"

/**
    Note editor for one MIDI clip, shown in the bottom panel.

    Mouse:
      click empty space        add a note (then drag to set its length)
      drag a note              move it in time and pitch
      drag a note's right end  change its length
      double-click a note      delete it (or select it and press Delete)
      right-click a note       select it and open its edit menu
      right-drag               select notes in a rectangle (Shift adds to the selection)
      click a key              play that note on the track (drag to play others)
      wheel                    scroll the keyboard; hold Cmd while dragging for free placement

    The grid selector controls snapping and quantize. Each gesture is one undo step in the Edit's undo history.
*/
class PianoRoll : public juce::Component,
                  private juce::Timer
{
public:
    PianoRoll(AudioEngine&, Project&);
    ~PianoRoll() override;

    /** Shows this clip (an Arrangement clip id). */
    void setClip(juce::int64 clipId);
    juce::int64 getClipId() const { return clipId; }

    /** Call after the project changes: closes if the clip has gone. */
    void refresh();

    std::function<void()> onClose;
    /** Opens the drum editor instead. The button for it shows while canShowDrums says so. */
    std::function<void(juce::int64)> onShowDrums;
    std::function<bool(juce::int64)> canShowDrums;

    bool hasSelectedNotes() const { return !selected.empty(); }
    bool canPasteNotesAtCursor() const { return canPasteAt(pasteBeat()); }
    void selectAllNotes();
    void copyNotes();
    void pasteNotesAtCursor() { pasteNotes(pasteBeat()); }
    void deleteNotes();
    void cutNotes() { copyNotes(); deleteNotes(); }
    void performShortcut(Shortcuts::Command);
    bool canDuplicateNotes() const;

    void paint(juce::Graphics&) override;
    void resized() override;
    void visibilityChanged() override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseDoubleClick(const juce::MouseEvent&) override;
    void mouseMove(const juce::MouseEvent&) override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool keyPressed(const juce::KeyPress&) override;

    static constexpr int kKeyboardWidth = 44, kHeaderHeight = 26, kRowHeight = 9, kExpressionHeight = 76;
    static constexpr int kMinHeight = 200, kMaxHeight = kHeaderHeight + kExpressionHeight + 128 * kRowHeight;   // every note

private:
    te::MidiClip* clip() const { return project.getMidiClip(clipId); }
    juce::UndoManager& undo() { return project.getEdit().getUndoManager(); }

    juce::Rectangle<int> gridArea() const;
    juce::Rectangle<int> expressionArea() const;
    juce::Rectangle<int> keyboardArea() const;
    void pressKey(float y);   // plays the key at this height, releasing any other
    void releaseKey();
    int controllerNumber() const { return expression.getSelectedId() - 2; }
    float yForValue(int value) const;
    int valueAtY(float y) const;
    void paintExpression(juce::Graphics&, te::MidiClip&);
    void expressionMouseDown(const juce::MouseEvent&);
    void editExpression(const juce::MouseEvent&);
    te::MidiControllerEvent* controllerAt(juce::Point<float>) const;
    juce::Range<double> visibleBeats() const;   // content beats from the clip's start to its end
    float xForBeat(double beat) const;
    double beatAtX(float x) const;
    int noteAtY(float y) const;
    float yForNote(int note) const;
    double snap(double beat, const juce::ModifierKeys&) const;
    juce::Rectangle<float> noteBounds(const te::MidiNote&) const;
    te::MidiNote* noteAt(juce::Point<float>, bool& onRightEdge) const;
    double gridStep() const;
    double editBeat(float x, const juce::ModifierKeys&) const;
    double pasteBeat() const;
    double latestPasteBeat() const;
    bool canPasteAt(double beat) const;
    juce::Range<double> selectedBeatRange() const;
    std::vector<juce::ValueTree> copySelectedNotes(double origin) const;
    void insertNotes(const std::vector<juce::ValueTree>&, double beat, const juce::String& undoName);
    void nudgeNotes(double beats, int semitones);
    bool isSelected(const juce::ValueTree&) const;
    void updateSelectionControls();
    void updateMarquee(const juce::MouseEvent&);
    void showNoteMenu(const juce::MouseEvent&);
    void pasteNotes(double beat);
    void quantizeNotes();
    void centreOnNotes();

    AudioEngine& engine;
    Project& project;
    juce::int64 clipId = 0;
    int topNote = 84;   // highest visible note

    void updateDrumsButton();
    juce::TextButton closeButton { "Close" }, drums { "Drum Editor" }, quantize { "Quantize" };
    juce::ComboBox subdivision, expression;

    // Drag state
    enum class Drag { None, Move, Resize, Select, Velocity, Controller };
    Drag drag = Drag::None;
    juce::ValueTree dragController;
    juce::ValueTree dragNote;   // the note's state: survives the MidiList rebuilding its objects
    double dragStartBeat = 0, dragLength = 1, dragDownBeat = 0;
    int dragDownNote = 60;
    struct DraggedNote { juce::ValueTree state; double start, length; int pitch; };
    std::vector<DraggedNote> movingNotes;
    std::vector<juce::ValueTree> selected, selectionBeforeDrag, clipboard;
    std::optional<juce::Rectangle<float>> marquee;
    std::optional<double> insertionBeat;
    float velocityDragStartY = 0;
    std::vector<std::pair<juce::ValueTree, int>> velocityBeforeDrag;
    double lastLength = 1.0;

    // Keys played on the keyboard. A key sounds for at least kMinKeyMs: live notes are all
    // stamped at the start of an audio block, where note-offs are sorted before note-ons, so
    // a key pressed and released within one block would never stop.
    struct Key { int note, track, channel; juce::uint32 pressedAt; bool held; };
    std::vector<Key> keys;
    static constexpr juce::uint32 kMinKeyMs = 100;
    int heldKey = -1;   // the one under the mouse, or -1
    void timerCallback() override { releaseKeys(false); }
    void releaseKeys(bool now);   // sends the note-offs that are due, or all of them
    void sendKey(const Key&, bool on);
};
