#include "SongDialog.h"
#include "../Project/SongLibrary.h"

namespace
{
   #if JUCE_WINDOWS
    constexpr const char* kNotInNames = "/\\:*?\"<>|";
   #else
    constexpr const char* kNotInNames = "/\\:";
   #endif
    enum { kNoArtistItem = 1, kAddArtistItem, kFirstArtistItem };
}

SongDialog::SongDialog(Mode m, const juce::String& songName, const juce::String& artistName, const juce::StringArray& names,
                       const juce::File& where, const juce::File& current)
    : mode(m), artists(names), location(where), currentFolder(current)
{
    name.setFont(Theme::font(14.0f));
    name.setIndents(8, 6);
    name.setSelectAllWhenFocused(true);
    name.onTextChange = [this] { update(); };
    name.onReturnKey = [this] { if (save.isEnabled() && !replacesAnotherSong()) accept(); };
    name.onEscapeKey = [this] { close(); };
    name.setText(songName, false);
    addChildComponent(name);

    artistBox.onChange = [this] { artistChosen(); };
    addAndMakeVisible(artistBox);
    setArtist(artistName);

    locationLabel.setFont(Theme::font(12.0f));
    locationLabel.setBorderSize({});
    locationLabel.setMinimumHorizontalScale(0.7f);
    addChildComponent(locationLabel);
    choose.onClick = [this] { chooseLocation(); };
    addChildComponent(choose);

    note.setFont(Theme::font(12.0f));
    note.setJustificationType(juce::Justification::topLeft);
    note.setBorderSize({});
    addAndMakeVisible(note);

    cancel.onClick = [this] { close(); };
    save.setColour(juce::TextButton::buttonColourId, Theme::accent);
    save.setColour(juce::TextButton::textColourOffId, juce::Colours::black);
    save.onClick = [this] { accept(); };
    addAndMakeVisible(cancel);
    addAndMakeVisible(save);

    const bool full = mode == Mode::save, named = mode != Mode::artistOnly;
    name.setVisible(named);
    locationLabel.setVisible(full);
    choose.setVisible(full);
    setSize(420, 12 + (named ? 60 : 0) + (full ? 60 : 0) + 60 + 40 + 8 + 30 + 12);
    update();
}

void SongDialog::parentHierarchyChanged()
{
    if (getTopLevelComponent() == this)
        return;
    juce::MessageManager::callAsync([safe = juce::Component::SafePointer<SongDialog>(this)]
    {
        if (safe != nullptr && safe->isShowing())
        {
            if (safe->mode != Mode::artistOnly)
                safe->name.grabKeyboardFocus();
            else
                safe->artistBox.grabKeyboardFocus();
        }
    });
}

bool SongDialog::replacesAnotherSong() const
{
    return mode == Mode::save && folder() != currentFolder && SongLibrary::projectFileIn(folder()).existsAsFile();
}

void SongDialog::update()
{
    locationLabel.setText(location.getFullPathName(), juce::dontSendNotification);
    locationLabel.setTooltip(location.getFullPathName());

    juce::String text;
    bool warn = false, ok = true;
    if (mode == Mode::artistOnly)
    {
        text = "The song moves to this artist in File > Artists when you save it.";
    }
    else
    {
        const auto title = name.getText().trim();
        ok = title.isNotEmpty();
        if (title.isEmpty())
            text = "Give the song a name.";
        else if (title.startsWithChar('.') || title.containsAnyOf(kNotInNames))
        {
            text = "The name is also a folder's, so it can't start with a dot or have any of these in it: " + juce::String(kNotInNames);
            ok = false;
        }
        else if (folder().existsAsFile())
        {
            text = "There's a file with that name there.";
            ok = false;
        }
        else if (mode == Mode::details && folder() != currentFolder && folder().exists())
        {
            text = "There's already a song or folder called " + title + " there.";
            ok = false;
        }
        else if (mode == Mode::details)
            text = "A new name renames the song's folder straight away. The artist is saved with the song.";
        else if (replacesAnotherSong())
        {
            text = "There's already a song called " + title + " there. Saving replaces it.";
            warn = true;
        }
        else
            text = "The song is saved as a folder with this name.";
    }
    save.setEnabled(ok);
    save.setButtonText(mode != Mode::save ? "OK" : warn ? "Replace" : "Save");
    note.setText(text, juce::dontSendNotification);
    note.setColour(juce::Label::textColourId, warn || !ok ? Theme::mute : Theme::textDim);
}

void SongDialog::accept()
{
    if (onSave)
        onSave(folder(), artist);
    close();
}

void SongDialog::close()
{
    if (auto* window = findParentComponentOfClass<juce::DialogWindow>())
        window->exitModalState(0);
}

void SongDialog::chooseLocation()
{
    location.createDirectory();
    chooser = std::make_unique<juce::FileChooser>("Choose the folder to save the song in", location);
    chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                         [safe = juce::Component::SafePointer<SongDialog>(this)](const juce::FileChooser& fc)
    {
        if (safe == nullptr || !fc.getResult().isDirectory())
            return;
        safe->location = fc.getResult();
        safe->update();
    });
}

void SongDialog::setArtist(const juce::String& newName)
{
    artist = newName.trim();
    if (artist.isNotEmpty())
    {
        // Keep this spelling: opening the dialog shouldn't change the song.
        for (int i = artists.size(); --i >= 0;)
            if (artists[i].equalsIgnoreCase(artist))
                artists.remove(i);
        artists.add(artist);
        artists.sortNatural();
    }
    fillArtists();
}

void SongDialog::fillArtists()
{
    artistBox.clear(juce::dontSendNotification);
    artistBox.addItem("No Artist", kNoArtistItem);
    if (!artists.isEmpty())
        artistBox.addSeparator();
    for (int i = 0; i < artists.size(); ++i)
        artistBox.addItem(artists[i], kFirstArtistItem + i);
    artistBox.addSeparator();
    artistBox.addItem("Add New Artist...", kAddArtistItem);
    artistBox.setSelectedId(artist.isEmpty() ? (int) kNoArtistItem : kFirstArtistItem + artists.indexOf(artist),
                            juce::dontSendNotification);
}

void SongDialog::artistChosen()
{
    const int id = artistBox.getSelectedId();
    if (id == kAddArtistItem)
    {
        fillArtists();   // still the same artist unless one is added
        addArtist();
    }
    else if (id >= kFirstArtistItem)
        artist = artists[id - kFirstArtistItem];
    else if (id == kNoArtistItem)
        artist.clear();
}

void SongDialog::addArtist()
{
    auto* dialog = new juce::AlertWindow("Add New Artist", {}, juce::MessageBoxIconType::NoIcon, this);
    dialog->addTextEditor("name", {}, "Artist name");
    dialog->addButton("Add", 1, juce::KeyPress(juce::KeyPress::returnKey));
    dialog->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    dialog->enterModalState(true, juce::ModalCallbackFunction::create(
        [safe = juce::Component::SafePointer<SongDialog>(this), dialog](int result)
    {
        auto added = dialog->getTextEditorContents("name").trim();
        if (safe == nullptr || result != 1 || added.isEmpty())
            return;
        // One that's already there, typed differently, is the same artist.
        for (const auto& existing : safe->artists)
            if (existing.equalsIgnoreCase(added))
                added = existing;
        safe->setArtist(added);
    }), true);
}

void SongDialog::paint(juce::Graphics& g)
{
    g.fillAll(Theme::panel);
    g.setFont(Theme::font(11.0f, true));
    g.setColour(Theme::textDim);
    g.drawText("ARTIST", artistHeading, juce::Justification::centredLeft, false);
    if (mode != Mode::artistOnly)
        g.drawText("SONG", nameHeading, juce::Justification::centredLeft, false);
    if (mode == Mode::save)
        g.drawText("WHERE", locationHeading, juce::Justification::centredLeft, false);
}

void SongDialog::resized()
{
    auto r = getLocalBounds().reduced(16, 12);
    if (mode != Mode::artistOnly)
    {
        nameHeading = r.removeFromTop(22);
        name.setBounds(r.removeFromTop(30));
        r.removeFromTop(8);
    }
    artistHeading = r.removeFromTop(22);
    artistBox.setBounds(r.removeFromTop(30));
    r.removeFromTop(8);
    if (mode == Mode::save)
    {
        locationHeading = r.removeFromTop(22);
        auto row = r.removeFromTop(30);
        choose.setBounds(row.removeFromRight(90));
        row.removeFromRight(8);
        locationLabel.setBounds(row);
        r.removeFromTop(8);
    }
    note.setBounds(r.removeFromTop(40));
    r.removeFromTop(8);
    auto buttons = r.removeFromTop(30);
    save.setBounds(buttons.removeFromRight(100));
    buttons.removeFromRight(8);
    cancel.setBounds(buttons.removeFromRight(90));
}
