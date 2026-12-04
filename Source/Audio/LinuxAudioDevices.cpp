#include "LinuxAudioDevices.h"

#if JUCE_LINUX && JUCE_ALSA

#include <alsa/asoundlib.h>

namespace
{
    juce::String hint(const void* h, const char* key)
    {
        char* s = snd_device_name_get_hint(h, key);
        auto result = juce::String::fromUTF8(s);
        ::free(s);
        return result;
    }

    struct CardInfo
    {
        bool usb = false;
        std::map<int, bool> hdmiConnected;   // PCM device -> its HDMI/DP jack has a monitor
    };

    /** The card's driver, and which of its HDMI/DisplayPort PCM devices have a monitor plugged
        in (from the "HDMI/DP,pcm=N Jack" controls). */
    CardInfo readCard(const juce::String& cardId)
    {
        CardInfo info;
        snd_ctl_t* ctl = nullptr;

        if (snd_ctl_open(&ctl, ("hw:CARD=" + cardId).toRawUTF8(), SND_CTL_NONBLOCK) < 0)
            return info;

        snd_ctl_card_info_t* cardInfo = nullptr;
        snd_ctl_card_info_alloca(&cardInfo);

        if (snd_ctl_card_info(ctl, cardInfo) >= 0)
            info.usb = juce::String(snd_ctl_card_info_get_driver(cardInfo)) == "USB-Audio";

        snd_ctl_elem_list_t* list = nullptr;
        snd_ctl_elem_list_alloca(&list);

        if (snd_ctl_elem_list(ctl, list) >= 0)
        {
            const auto count = snd_ctl_elem_list_get_count(list);

            if (count > 0 && snd_ctl_elem_list_alloc_space(list, count) >= 0)
            {
                if (snd_ctl_elem_list(ctl, list) >= 0)
                {
                    for (unsigned int i = 0; i < snd_ctl_elem_list_get_used(list); ++i)
                    {
                        const juce::String name(snd_ctl_elem_list_get_name(list, i));

                        if (!name.startsWith("HDMI/DP,pcm=") || !name.endsWith(" Jack"))
                            continue;

                        snd_ctl_elem_value_t* value = nullptr;
                        snd_ctl_elem_value_alloca(&value);
                        snd_ctl_elem_id_t* id = nullptr;
                        snd_ctl_elem_id_alloca(&id);
                        snd_ctl_elem_list_get_id(list, i, id);
                        snd_ctl_elem_value_set_id(value, id);

                        const int device = name.fromFirstOccurrenceOf("pcm=", false, false).getIntValue();
                        info.hdmiConnected[device] = snd_ctl_elem_read(ctl, value) >= 0
                                                  && snd_ctl_elem_value_get_boolean(value, 0) != 0;
                    }
                }

                snd_ctl_elem_list_free_space(list);
            }
        }

        snd_ctl_close(ctl);
        return info;
    }

    class SimpleAlsaType : public juce::AudioIODeviceType
    {
    public:
        explicit SimpleAlsaType(std::unique_ptr<juce::AudioIODeviceType> alsa)
            : juce::AudioIODeviceType(alsa->getTypeName()), inner(std::move(alsa))
        {
        }

        void scanForDevices() override
        {
            inner->scanForDevices();
            inputs.clear();
            outputs.clear();

            const auto innerInputs = inner->getDeviceNames(true);
            const auto innerOutputs = inner->getDeviceNames(false);
            std::map<juce::String, CardInfo> cards;
            struct Found { bool input; juce::String name, innerName; Kind kind; };
            std::vector<Found> found;
            void** hints = nullptr;

            if (snd_device_name_hint(-1, "pcm", &hints) == 0)
            {
                for (auto** h = hints; *h != nullptr; ++h)
                {
                    // "hw:CARD=USB,DEV=0": the card's PCM device itself, every channel, no conversions.
                    const auto id = hint(*h, "NAME");

                    if (!id.startsWith("hw:CARD="))
                        continue;

                    const auto card = id.fromFirstOccurrenceOf("CARD=", false, false).upToFirstOccurrenceOf(",", false, false);
                    const int device = id.fromFirstOccurrenceOf("DEV=", false, false).getIntValue();
                    const auto description = hint(*h, "DESC");

                    if (cards.count(card) == 0)
                        cards[card] = readCard(card);

                    const auto& info = cards[card];

                    if (auto jack = info.hdmiConnected.find(device); jack != info.hdmiConnected.end() && !jack->second)
                        continue;   // an HDMI/DisplayPort output with nothing plugged in

                    // JUCE's ALSA type names each device after its description, lines joined by "; ".
                    const auto innerName = description.isNotEmpty() ? description.replace("\n", "; ") : id;
                    const auto [name, kind] = describe(description.upToFirstOccurrenceOf("\n", false, false).trim(), id, info.usb);

                    if (innerInputs.contains(innerName))
                        found.push_back({ true, name, innerName, kind });

                    if (innerOutputs.contains(innerName))
                        found.push_back({ false, name, innerName, kind });
                }

                snd_device_name_free_hint(hints);
            }

            // The obvious choices first: an interface plugged in to record, then the computer's
            // own sound, then monitor speakers, then anything else.
            std::stable_sort(found.begin(), found.end(), [](auto& a, auto& b) { return a.kind < b.kind; });

            for (auto& f : found)
                add(f.input ? inputs : outputs, f.name, f.innerName, f.kind == Kind::usb);

            // If ALSA gave no hardware devices at all, fall back to everything it listed.
            if (inputs.empty() && outputs.empty())
            {
                for (auto& n : innerInputs)  inputs.push_back({ n, n, false });
                for (auto& n : innerOutputs) outputs.push_back({ n, n, false });
            }
        }

        juce::StringArray getDeviceNames(bool wantInputNames) const override
        {
            juce::StringArray names;

            for (auto& d : list(wantInputNames))
                names.add(d.name);

            return names;
        }

        /** A USB interface if there is one, as that is what is plugged in to record; otherwise
            the first card (the computer's own sound). */
        int getDefaultDeviceIndex(bool forInput) const override
        {
            const auto& devices = list(forInput);

            for (size_t i = 0; i < devices.size(); ++i)
                if (devices[i].usb)
                    return (int) i;

            return 0;
        }

        int getIndexOfDevice(juce::AudioIODevice* device, bool asInput) const override
        {
            const auto innerIndex = inner->getIndexOfDevice(device, asInput);
            const auto innerName = inner->getDeviceNames(asInput)[innerIndex];
            const auto& devices = list(asInput);

            for (size_t i = 0; i < devices.size(); ++i)
                if (devices[i].innerName == innerName)
                    return (int) i;

            return -1;
        }

        bool hasSeparateInputsAndOutputs() const override { return inner->hasSeparateInputsAndOutputs(); }

        juce::AudioIODevice* createDevice(const juce::String& outputName, const juce::String& inputName) override
        {
            return inner->createDevice(innerNameOf(outputs, outputName), innerNameOf(inputs, inputName));
        }

    private:
        enum class Kind { usb, builtIn, monitor, other };

        /** A name a newcomer recognises, from ALSA's "Card name, PCM name" line. */
        static std::pair<juce::String, Kind> describe(const juce::String& line, const juce::String& id, bool usb)
        {
            const auto card = line.upToFirstOccurrenceOf(", ", false, false).trim();
            const auto pcm = line.fromFirstOccurrenceOf(", ", false, false).trim();

            if (usb)   // "Scarlett 18i8 USB, USB Audio" -> "Scarlett 18i8 USB"
                return { pcm.isEmpty() || pcm == "USB Audio" ? card : line, Kind::usb };

            if (pcm.containsIgnoreCase("HDMI") || pcm.containsIgnoreCase("DisplayPort"))
                return { "Monitor speakers (HDMI/DisplayPort)", Kind::monitor };

            if (pcm.containsIgnoreCase("Analog"))
                return { "Built-in audio (computer jacks)", Kind::builtIn };

            if (pcm.containsIgnoreCase("Digital"))
                return { "Digital out (S/PDIF)", Kind::other };

            return { line.isNotEmpty() ? line : id, Kind::other };
        }

        struct Device
        {
            juce::String name, innerName;
            bool usb;
        };

        static void add(std::vector<Device>& devices, juce::String name, const juce::String& innerName, bool usb)
        {
            const auto base = name;

            for (int n = 2; std::any_of(devices.begin(), devices.end(), [&](auto& d) { return d.name == name; }); ++n)
                name = base + " (" + juce::String(n) + ")";

            devices.push_back({ name, innerName, usb });
        }

        static juce::String innerNameOf(const std::vector<Device>& devices, const juce::String& name)
        {
            for (auto& d : devices)
                if (d.name == name)
                    return d.innerName;

            return {};
        }

        const std::vector<Device>& list(bool forInputs) const { return forInputs ? inputs : outputs; }

        std::unique_ptr<juce::AudioIODeviceType> inner;
        std::vector<Device> inputs, outputs;
    };
}

std::unique_ptr<juce::AudioIODeviceType> LinuxAudioDevices::createAlsaType()
{
    if (auto alsa = std::unique_ptr<juce::AudioIODeviceType>(juce::AudioIODeviceType::createAudioIODeviceType_ALSA()))
        return std::make_unique<SimpleAlsaType>(std::move(alsa));

    return nullptr;
}

void LinuxAudioDevices::useSimpleAlsaList(juce::AudioDeviceManager& manager)
{
    // Listing the types creates and scans JUCE's own (ALSA) and makes it the current type.
    juce::AudioIODeviceType* alsa = nullptr;

    for (auto* type : manager.getAvailableDeviceTypes())
        if (type->getTypeName() == "ALSA")
            alsa = type;

    if (alsa == nullptr)
        return;

    if (auto simple = createAlsaType())
    {
        manager.removeAudioDeviceType(alsa);
        simple->scanForDevices();
        manager.addAudioDeviceType(std::move(simple));
    }
}

#else

std::unique_ptr<juce::AudioIODeviceType> LinuxAudioDevices::createAlsaType() { return nullptr; }
void LinuxAudioDevices::useSimpleAlsaList(juce::AudioDeviceManager&) {}

#endif
