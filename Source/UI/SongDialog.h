#pragma once

#include "Theme.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>
#include <memory>

/** Where to save a song, under what name and for which artist; or the name and artist of one
    that's been saved; or only its artist. */
class SongDialog : public juce::Component
{
public:
    enum class Mode { save, details, artistOnly };

    /** currentFolder: the open song's folder, which saving to isn't replacing another song
        (or no file, if it hasn't been saved). */
    SongDialog(Mode, const juce::String& name, const juce::String& artist, const juce::StringArray& artists,
               const juce::File& location, const juce::File& currentFolder);

    /** The folder to save the song in (details: to rename its folder to; not used for artistOnly), and its artist. */
    std::function<void(juce::File folder, juce::String artist)> onSave;

    void paint(juce::Graphics&) override;
    void resized() override;
    void parentHierarchyChanged() override;

private:
    juce::File folder() const { return location.getChildFile(name.getText().trim()); }
    bool replacesAnotherSong() const;
    void update();
    void accept();
    void close();
    void chooseLocation();
    void fillArtists();
    void artistChosen();
    void addArtist();
    void setArtist(const juce::String&);

    const Mode mode;
    juce::StringArray artists;
    juce::String artist;   // empty: none
    juce::File location;
    const juce::File currentFolder;
    juce::TextEditor name;
    juce::ComboBox artistBox;
    juce::TextButton choose { "Choose..." }, cancel { "Cancel" }, save { "Save" };
    juce::Label locationLabel, note;
    juce::Rectangle<int> nameHeading, artistHeading, locationHeading;
    std::unique_ptr<juce::FileChooser> chooser;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SongDialog)
};
