#pragma once
// The Easy page's 9 sliders: which parameter each one moves. Any knob can be put on any slider. The layout is saved on
// this device (one file per instrument, next to its MIDI map), not in the song, and can be stored as named profiles.
#include <juce_core/juce_core.h>
#include <map>
#include <utility>
#include <vector>

namespace easyslots
{
constexpr int numSlots = 9;

class Layout
{
public:
    // folder: the instrument's folder in %APPDATA% (or ~/Library/Application Support, etc).
    // defaultSlots: the 9 factory sliders as { parameter ID, short label }.
    Layout (const juce::String& folder, std::vector<std::pair<juce::String, juce::String>> defaultSlots)
        : file (juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile (folder).getChildFile ("easy-sliders.xml"))
    {
        for (auto& [id, label] : defaultSlots)
        {
            defaults.add (id);
            niceLabels[id] = label;
        }
        jassert (defaults.size() == numSlots);
        slots = defaults;
        load();
    }

    static inline bool persist = true; // the test tools turn this off so they never touch your setup

    juce::String getSlot (int i) const { return slots[i]; }
    juce::String getDefault (int i) const { return defaults[i]; }
    juce::String getNiceLabel (const juce::String& id) const { auto it = niceLabels.find (id); return it != niceLabels.end() ? it->second : juce::String(); }
    bool isDefault() const { return slots == defaults; }

    void assign (int slot, const juce::String& id)
    {
        if (! juce::isPositiveAndBelow (slot, numSlots) || slots[slot] == id)
            return;
        slots.set (slot, id);
        changed();
    }

    void restoreDefaults()
    {
        slots = defaults;
        current.clear();
        changed();
    }

    // Profiles: named copies of the 9 sliders. The working layout is always saved; a profile changes only when saved.
    juce::StringArray getProfileNames() const
    {
        juce::StringArray names;
        for (auto& p : profiles) names.add (p.first);
        return names;
    }
    juce::String getCurrentProfile() const { return current; }
    bool isModified() const { auto it = profiles.find (current); return it != profiles.end() && it->second != slots; }

    void saveProfile (const juce::String& name)
    {
        auto n = name.trim();
        if (n.isEmpty())
            return;
        profiles[n] = slots;
        current = n;
        changed();
    }

    bool loadProfile (const juce::String& name)
    {
        auto it = profiles.find (name);
        if (it == profiles.end())
            return false;
        slots = it->second;
        current = name;
        changed();
        return true;
    }

    void deleteProfile (const juce::String& name)
    {
        profiles.erase (name);
        if (current == name)
            current.clear();
        changed();
    }

    int getVersion() const { return version; } // bumps on every change, so pages know to rebuild

private:
    void changed()
    {
        ++version;
        save();
    }

    static void writeSlots (juce::XmlElement& e, const juce::StringArray& s)
    {
        for (int i = 0; i < s.size(); ++i)
        {
            auto* c = e.createNewChildElement ("Slot");
            c->setAttribute ("index", i);
            c->setAttribute ("param", s[i]);
        }
    }

    juce::StringArray readSlots (const juce::XmlElement& e) const
    {
        auto s = defaults;
        for (auto* c : e.getChildWithTagNameIterator ("Slot"))
        {
            auto i = c->getIntAttribute ("index", -1);
            auto id = c->getStringAttribute ("param");
            if (juce::isPositiveAndBelow (i, numSlots) && id.isNotEmpty())
                s.set (i, id);
        }
        return s;
    }

    void save() const
    {
        if (! persist)
            return;
        juce::XmlElement xml ("EasySliders");
        xml.setAttribute ("profile", current);
        writeSlots (*xml.createNewChildElement ("Current"), slots);
        for (auto& [name, s] : profiles)
        {
            auto* e = xml.createNewChildElement ("Profile");
            e->setAttribute ("name", name);
            writeSlots (*e, s);
        }
        file.getParentDirectory().createDirectory();
        xml.writeTo (file);
    }

    void load()
    {
        if (! persist)
            return;
        auto xml = juce::XmlDocument::parse (file);
        if (xml == nullptr)
            return;
        if (auto* c = xml->getChildByName ("Current"))
            slots = readSlots (*c);
        for (auto* p : xml->getChildWithTagNameIterator ("Profile"))
            if (auto name = p->getStringAttribute ("name").trim(); name.isNotEmpty())
                profiles[name] = readSlots (*p);
        current = xml->getStringAttribute ("profile");
        if (profiles.count (current) == 0)
            current.clear();
    }

    juce::File file;
    juce::StringArray defaults, slots;
    std::map<juce::String, juce::String> niceLabels;
    std::map<juce::String, juce::StringArray> profiles;
    juce::String current;
    int version = 0;
};
} // namespace easyslots
