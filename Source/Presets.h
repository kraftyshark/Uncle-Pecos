// Uncle Pecos factory presets + user preset manager
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "dsp/ParamTable.h"

namespace unclepecos
{

struct FactoryPreset
{
    const char* name;
    std::vector<std::pair<int, float>> values;   // anything not listed = default
};

// Body: 0 Dreadnought, 1 Grand Auditorium, 2 Jumbo, 3 OM, 4 Parlor
// Pickup: 0 Single Coil, 1 Humbucker, 2 P-90, 3 Active/Clean
inline const std::vector<FactoryPreset>& factoryPresets()
{
    static const std::vector<FactoryPreset> presets = {
        { "Howdy (Default)",          {} },
        { "Dreadnought Strummer",     { { Body, 0.f }, { BodyAmt, 0.8f }, { MicPos, 0.4f }, { Strings, 0.55f }, { Comp, 0.35f }, { Room, 0.15f } } },
        { "Grand Auditorium Sparkle", { { Body, 1.f }, { BodyAmt, 0.75f }, { MicPos, 0.55f }, { Strings, 0.65f }, { Treble, 2.f }, { Comp, 0.3f } } },
        { "Jumbo Campfire",           { { Body, 2.f }, { BodyAmt, 0.9f }, { MicPos, 0.3f }, { Room, 0.3f }, { Bass, 1.f }, { Comp, 0.35f } } },
        { "Fingerstyle OM",           { { Body, 3.f }, { BodyAmt, 0.7f }, { MicPos, 0.6f }, { Strings, 0.45f }, { Comp, 0.2f }, { Room, 0.2f } } },
        { "Delta Blues Parlor",       { { Body, 4.f }, { BodyAmt, 0.8f }, { MicPos, 0.5f }, { Strings, 0.35f }, { Room, 0.2f } } },
        { "Stage Piezo",              { { Body, 1.f }, { Piezo, 1.0f }, { Comp, 0.5f }, { Room, 0.05f }, { Width, 0.3f } } },
        { "Piezo + Mic Blend",        { { Body, 0.f }, { Piezo, 0.4f }, { Comp, 0.4f }, { MicPos, 0.45f } } },
        { "Humbucker to Dreadnought", { { Pickup, 1.f }, { Body, 0.f }, { Strings, 0.6f }, { Comp, 0.35f } } },
        { "P-90 to OM",               { { Pickup, 2.f }, { Body, 3.f }, { Strings, 0.55f }, { Comp, 0.3f } } },
        { "Bright Pop Strumming",     { { Body, 1.f }, { Strings, 0.8f }, { Treble, 3.f }, { Bass, -2.f }, { Comp, 0.5f } } },
        { "Unplugged Ballad",         { { Body, 3.f }, { Room, 0.35f }, { Comp, 0.3f }, { Width, 0.7f }, { MicPos, 0.5f } } },
        { "Wide Stereo Acoustic",     { { Body, 0.f }, { Width, 1.0f }, { MicPos, 0.5f }, { Room, 0.25f } } },
        { "Country Rhythm",           { { Body, 0.f }, { Strings, 0.7f }, { Mid, -2.f }, { Comp, 0.45f }, { MicPos, 0.5f } } },
        { "Old West Saloon",          { { Body, 4.f }, { Room, 0.5f }, { Bass, -3.f }, { Mid, 2.f }, { Width, 0.4f } } },
        { "Desert Sunset",            { { Body, 2.f }, { BodyAmt, 0.85f }, { Room, 0.45f }, { Width, 0.8f }, { Strings, 0.5f }, { Treble, -1.f } } },
    };
    return presets;
}

//==============================================================================
// Factory presets + user presets saved as XML files in Documents/Uncle Pecos/Presets.
// Saving over a factory preset stores an edited copy; deleting that copy restores the original.
class PresetManager
{
public:
    explicit PresetManager (juce::AudioProcessorValueTreeState& s) : state (s) { refresh(); }

    static juce::File userFolder()
    {
        return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
                   .getChildFile ("Uncle Pecos").getChildFile ("Presets");
    }

    void refresh()
    {
        names.clear();
        for (auto& f : factoryPresets()) names.add (f.name);
        auto files = userFolder().findChildFiles (juce::File::findFiles, false, "*.xml");
        files.sort();
        for (auto& f : files)
            if (! names.contains (f.getFileNameWithoutExtension()))
                names.add (f.getFileNameWithoutExtension());
    }

    const juce::StringArray& getNames() const { return names; }
    juce::String getCurrentName() const { return currentName; }
    int getCurrentIndex() const { return names.indexOf (currentName); }

    bool isFactory (const juce::String& name) const
    {
        for (auto& f : factoryPresets()) if (name == f.name) return true;
        return false;
    }
    bool hasUserFile (const juce::String& name) const { return fileFor (name).existsAsFile(); }

    void load (int index)
    {
        if (! juce::isPositiveAndBelow (index, names.size())) return;
        const auto name = names[index];

        if (hasUserFile (name))
        {
            if (auto xml = juce::XmlDocument::parse (fileFor (name)))
                applyTree (juce::ValueTree::fromXml (*xml));
        }
        else
        {
            for (auto& f : factoryPresets())
                if (name == f.name)
                {
                    for (int i = 0; i < NumParams; ++i)
                        if (i != Power) setParam (i, spec (i).def);
                    for (auto& [id, v] : f.values)
                        setParam (id, v);
                }
        }
        currentName = name;
        takeSnapshot();
    }

    bool save (const juce::String& rawName)
    {
        const auto name = juce::File::createLegalFileName (rawName.trim());
        if (name.isEmpty()) return false;
        userFolder().createDirectory();
        auto tree = state.copyState();
        tree.removeProperty ("presetName", nullptr);
        if (auto xml = tree.createXml())
            if (xml->writeTo (fileFor (name)))
            {
                refresh();
                currentName = name;
                takeSnapshot();
                return true;
            }
        return false;
    }

    // Deletes a user preset, or reverts an edited factory preset. Returns true if something changed.
    bool remove (const juce::String& name)
    {
        if (! hasUserFile (name)) return false;
        fileFor (name).deleteFile();
        refresh();
        if (isFactory (name)) load (names.indexOf (name));
        else if (name == currentName) currentName = {};
        return true;
    }

    bool isDirty() const
    {
        for (int i = 0; i < NumParams; ++i)
            if (i != Power && std::abs (value (i) - snapshot[(size_t) i]) > 1e-4f) return true;
        return false;
    }

    void setCurrentName (const juce::String& n) { currentName = n; takeSnapshot(); }

private:
    juce::File fileFor (const juce::String& name) const { return userFolder().getChildFile (juce::File::createLegalFileName (name) + ".xml"); }

    float value (int i) const { return state.getRawParameterValue (spec (i).id)->load(); }

    void setParam (int i, float v)
    {
        if (auto* p = state.getParameter (spec (i).id))
            p->setValueNotifyingHost (p->convertTo0to1 (v));
    }

    void applyTree (const juce::ValueTree& tree)
    {
        const bool power = value (Power) > 0.5f;
        for (int i = 0; i < NumParams; ++i)
        {
            if (i == Power) continue;
            auto child = tree.getChildWithProperty ("id", spec (i).id);
            setParam (i, child.isValid() ? (float) child.getProperty ("value") : spec (i).def);
        }
        setParam (Power, power ? 1.0f : 0.0f);
    }

    void takeSnapshot()
    {
        snapshot.resize ((size_t) NumParams);
        for (int i = 0; i < NumParams; ++i) snapshot[(size_t) i] = value (i);
    }

    juce::AudioProcessorValueTreeState& state;
    juce::StringArray names;
    juce::String currentName { "Howdy (Default)" };
    std::vector<float> snapshot = std::vector<float> ((size_t) NumParams, 0.0f);
};

} // namespace unclepecos
