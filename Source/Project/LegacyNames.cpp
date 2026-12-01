#include "LegacyNames.h"
#include "../Audio/Presets.h"

namespace
{
    constexpr const char* kOldPrefix = "eightTrack";
    constexpr const char* kNewPrefix = "hachi";
    constexpr int kTrackInputs = 8;

    juce::String oldInputName(int t) { return "8track Track " + juce::String(t + 1); }
    juce::String newInputName(int t) { return "Hachi Studio Track " + juce::String(t + 1); }
    juce::String inputId(const juce::String& name) { return "vmidiin_" + juce::String::toHexString(name.hashCode()); }   // as Tracktion does

    /** An identifier or plugin type in its new form. */
    juce::String renamed(const juce::String& name)
    {
        if (name.startsWith(kOldPrefix))
            return kNewPrefix + name.substring(juce::String(kOldPrefix).length());
        if (name == "8trackMainOutput")
            return "hachiMainOutput";
        if (name == "8trackInputLayoutDevices")
            return "hachiInputLayoutDevices";
        if (name.startsWith("EIGHTTRACK_"))
            return "HACHI_" + name.fromFirstOccurrenceOf("_", false, false);
        return name;
    }
}

juce::File LegacyNames::songFileIn(const juce::File& folder)
{
    for (auto* name : songFiles)
        if (const auto file = folder.getChildFile(name); file.existsAsFile())
            return file;
    return {};
}

void LegacyNames::upgrade(juce::XmlElement& xml)
{
    xml.setTagName(renamed(xml.getTagName()));

    // Attributes are rebuilt in order when one changes its name.
    juce::StringArray names, values;
    bool anyRenamed = false;
    for (int i = 0; i < xml.getNumAttributes(); ++i)
    {
        const auto name = xml.getAttributeName(i);
        auto value = xml.getAttributeValue(i);
        if (name == "type")
            value = renamed(value);
        for (int t = 0; t < kTrackInputs; ++t)
            if (value == inputId(oldInputName(t)))
                value = inputId(newInputName(t));
            else if (xml.hasTagName("INPUTDEVICE") && name == "name" && value == oldInputName(t))
                value = newInputName(t);
        names.add(renamed(name));
        values.add(value);
        anyRenamed = anyRenamed || names[i] != name;
    }
    if (anyRenamed)
        xml.removeAllAttributes();
    for (int i = 0; i < names.size(); ++i)
        if (anyRenamed || xml.getStringAttribute(names[i]) != values[i])
            xml.setAttribute(names[i], values[i]);

    for (auto* child : xml.getChildIterator())
        if (!child->isTextElement())
            upgrade(*child);
}

LegacyNames::Folders LegacyNames::Folders::standard()
{
    using File = juce::File;
    const auto settings = File::getSpecialLocation(File::userApplicationDataDirectory);
    const auto music = File::getSpecialLocation(File::userMusicDirectory);
    const auto documents = File::getSpecialLocation(File::userDocumentsDirectory);
    return { settings.getChildFile("8track"), settings.getChildFile("Hachi Studio"),
             music.getChildFile("8track/Presets"), music.getChildFile("Hachi Studio/Presets"),
             documents.getChildFile("8track-projects"), documents.getChildFile("Hachi Studio Projects") };
}

bool LegacyNames::needsMigration(const Folders& f)
{
    return (f.oldSettings.getChildFile("Settings.xml").existsAsFile() && !f.newSettings.getChildFile("Settings.xml").existsAsFile())
        || (f.oldPresets.isDirectory() && !f.newPresets.exists())
        || (f.oldSongs.isDirectory() && !f.newSongs.exists());
}

juce::Result LegacyNames::migrate(const Folders& f)
{
    // The songs first: if they can't move, nothing has changed.
    if (f.oldSongs.isDirectory() && !f.newSongs.exists() && !f.oldSongs.moveFileTo(f.newSongs))
        return juce::Result::fail("Couldn't rename " + f.oldSongs.getFullPathName() + " to " + f.newSongs.getFileName() + ".");

    if (f.oldPresets.isDirectory() && !f.newPresets.exists())
    {
        // Copied under another name, so a copy that stops halfway isn't taken for a finished one.
        const auto partial = f.newPresets.getSiblingFile("Presets (copying)");
        partial.deleteRecursively();
        partial.getParentDirectory().createDirectory();
        if (!f.oldPresets.copyDirectoryTo(partial))
            return juce::Result::fail("Couldn't copy the presets to " + f.newPresets.getFullPathName() + ".");
        for (auto& file : partial.findChildFiles(juce::File::findFiles, true, "*.8trackpreset"))
        {
            const auto target = file.withFileExtension(Presets::fileExtension);
            if (auto xml = juce::XmlDocument::parse(file))
            {
                upgrade(*xml);
                if (!xml->writeTo(target))
                    return juce::Result::fail("Couldn't write " + target.getFullPathName() + ".");
                file.deleteFile();   // the copy
            }
        }
        if (!partial.moveFileTo(f.newPresets))
            return juce::Result::fail("Couldn't create " + f.newPresets.getFullPathName() + ".");
    }

    const auto oldFile = f.oldSettings.getChildFile("Settings.xml"), newFile = f.newSettings.getChildFile("Settings.xml");
    if (oldFile.existsAsFile() && !newFile.existsAsFile())
    {
        if (f.newSettings.createDirectory().failed())
            return juce::Result::fail("Couldn't create " + f.newSettings.getFullPathName() + ".");
        for (auto& file : f.oldSettings.findChildFiles(juce::File::findFiles, false, "*"))
            if (file != oldFile && !file.isHidden())
                file.copyFileTo(f.newSettings.getChildFile(file.getFileName()));

        auto text = oldFile.loadFileAsString();
        for (int t = 0; t < kTrackInputs; ++t)
            text = text.replace(inputId(oldInputName(t)), inputId(newInputName(t)))
                       .replace(oldInputName(t), newInputName(t));
        text = text.replace(kOldPrefix, kNewPrefix).replace("8trackInputLayoutDevices", "hachiInputLayoutDevices")
                   .replace(f.oldSongs.getFullPathName(), f.newSongs.getFullPathName())
                   .replace(f.oldPresets.getFullPathName(), f.newPresets.getFullPathName());
        if (!newFile.replaceWithText(text, false, false, "\n"))
            return juce::Result::fail("Couldn't write " + newFile.getFullPathName() + ".");
    }
    return juce::Result::ok();
}

bool LegacyNames::isOldAppRunning()
{
   #if JUCE_MAC || JUCE_LINUX
    juce::ChildProcess pgrep;
    return pgrep.start("/usr/bin/pgrep -x 8track") && pgrep.readAllProcessOutput().trim().isNotEmpty();
   #else
    return false;
   #endif
}
