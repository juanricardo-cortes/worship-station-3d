#pragma once
// The Easy page shared by Worship Keys, Anthem Synth and Praise Orchestra: 9 big faders, each showing whatever knob you
// put there (tap a fader's name, or right-click any knob anywhere -> "Put in Easy mode"), with LEARN for a MIDI slider,
// and a profile bar: save the layout under a name, switch between saved layouts, delete one, or restore the default.
#include "EasyLayout.h"
#include "HardwareLook.h"
#include "StageLook.h"
#include "MidiLearn.h"

namespace easyslots
{
// What a parameter is called on a fader: the factory short name if it has one, else "<PEDAL GROUP> <KNOB>" from the
// pedalboard (e.g. "BELLS TONE"), else the parameter's own name.
inline juce::String labelFor (const Layout& layout, const std::vector<stage::PedalSpec>& catalogue,
                              juce::AudioProcessorValueTreeState& apvts, const juce::String& id)
{
    auto nice = layout.getNiceLabel (id);
    if (nice.isNotEmpty())
        return nice;
    for (auto& pedal : catalogue)
        for (auto& g : pedal.groups)
            for (auto& p : g.params)
                if (p.id == id)
                {
                    auto group = g.title.toUpperCase(), knob = p.label.toUpperCase();
                    return group.contains (knob) ? group : group + " " + knob;
                }
    if (auto* p = apvts.getParameter (id))
        return p->getName (24).toUpperCase();
    return id.toUpperCase();
}

// The "Put in Easy mode" submenu for a knob's right-click menu.
inline void addAssignMenu (juce::PopupMenu& m, Layout& layout, const std::vector<stage::PedalSpec>& catalogue,
                           juce::AudioProcessorValueTreeState& apvts, const juce::String& id)
{
    juce::PopupMenu sub;
    for (int i = 0; i < numSlots; ++i)
    {
        auto now = layout.getSlot (i);
        sub.addItem ("Slider " + juce::String (i + 1) + "   (now " + labelFor (layout, catalogue, apvts, now) + ")", now != id, now == id,
                     [&layout, i, id] { layout.assign (i, id); });
    }
    m.addSeparator();
    m.addSubMenu ("Put in Easy mode", sub);
}

struct Hooks
{
    std::function<void (juce::Slider&, const juce::String& paramId)> setupSlider;   // value text, double-click default
    std::function<void (const juce::String& paramId)> rightClick;                   // the knob menu (MIDI learn + Easy)
    std::function<bool (const juce::String& paramId)> isLearning;
    std::function<int (const juce::String& paramId)> mappedCC;                      // -1 = none
    std::function<void (const juce::String& paramId)> toggleLearn;
    juce::Colour accent { 0xffff4d4d };
};

class Page : public juce::Component, private juce::Timer
{
public:
    Page (juce::AudioProcessorValueTreeState& state, Layout& l, std::vector<stage::PedalSpec> cat, Hooks h)
        : apvts (state), layout (l), catalogue (std::move (cat)), hooks (std::move (h)), look (hooks.accent)
    {
        for (int i = 0; i < numSlots; ++i)
        {
            auto& c = cells[(size_t) i];
            c.name.setTooltip ("Choose what this slider controls");
            c.name.onClick = [this, i] { chooseFor (i); };
            addAndMakeVisible (c.name);
            c.learn.setTooltip ("Click, then move a slider or knob on your MIDI controller");
            c.learn.onClick = [this, i] { if (hooks.toggleLearn) hooks.toggleLearn (cells[(size_t) i].id); };
            addAndMakeVisible (c.learn);
        }

        profileBox.setTooltip ("Saved Easy layouts on this device");
        profileBox.onChange = [this] { profileChosen(); };
        addAndMakeVisible (profileBox);
        saveButton.setTooltip ("Save these sliders into the selected profile");
        saveButton.onClick = [this] { if (layout.getCurrentProfile().isNotEmpty()) layout.saveProfile (layout.getCurrentProfile()); else saveAs(); };
        saveAsButton.setTooltip ("Save these sliders as a new profile");
        saveAsButton.onClick = [this] { saveAs(); };
        deleteButton.setTooltip ("Delete the selected profile");
        deleteButton.onClick = [this] { confirmDelete(); };
        resetButton.setTooltip ("Put the factory sliders back");
        resetButton.onClick = [this] { layout.restoreDefaults(); };
        for (auto* b : { &saveButton, &saveAsButton, &deleteButton, &resetButton })
            addAndMakeVisible (*b);

        rebuild();
        startTimerHz (15);
    }

    ~Page() override
    {
        for (auto& c : cells)
            if (c.slider != nullptr) c.slider->setLookAndFeel (nullptr);
    }

    juce::String labelOf (const juce::String& id) const { return labelFor (layout, catalogue, apvts, id); }

    void paint (juce::Graphics& g) override
    {
        auto compact = isCompactPage();
        hw::drawPlate (g, bar.toFloat(), juce::Colour (0xff222327), hooks.accent, {}, 6.0f, false);
        g.setColour (juce::Colour (0xff9a9aa0));
        g.setFont (hw::uiFont (compact ? 9.5f : 10.5f, true, 0.14f));
        g.drawText ("EASY PROFILE", barLabel, juce::Justification::centredLeft);

        auto learnOn = (blink / 4) % 2 == 0;
        for (auto& c : cells)
        {
            hw::drawPlate (g, c.bounds.toFloat(), juce::Colour (0xff25282d), hooks.accent, {}, 8.0f, false);
            auto learning = hooks.isLearning && hooks.isLearning (c.id);
            auto cc = hooks.mappedCC ? hooks.mappedCC (c.id) : -1;
            g.setFont (hw::uiFont (11.0f, true));
            g.setColour (learning ? (learnOn ? hooks.accent : juce::Colour (0xff9a9aa0)) : cc >= 0 ? hooks.accent.brighter (0.4f) : juce::Colour (0xff9a9aa0));
            auto text = learning ? juce::String ("waiting for MIDI...") : cc >= 0 ? "CC " + juce::String (cc) : juce::String ("not mapped");
            g.drawText (text, c.bounds.getX(), c.learn.getY() - 17, c.bounds.getWidth(), 14, juce::Justification::centred);
        }
    }

    void resized() override
    {
        auto compact = isCompactPage();
        auto area = getLocalBounds();
        bar = area.removeFromTop (compact ? 34 : 42);
        area.removeFromTop (compact ? 6 : 10);

        auto b = bar.reduced (compact ? 6 : 10, compact ? 4 : 6);
        barLabel = b.removeFromLeft (compact ? 84 : 104);
        resetButton.setButtonText (compact ? "DEFAULT" : "RESTORE DEFAULT");
        resetButton.setBounds (b.removeFromRight (compact ? 80 : 150));
        b.removeFromRight (compact ? 8 : 16);
        profileBox.setBounds (b.removeFromLeft (juce::jmin (compact ? 170 : 260, b.getWidth() / 2)));
        b.removeFromLeft (compact ? 4 : 8);
        auto bw = juce::jmin (compact ? 70 : 100, b.getWidth() / 3 - 4);
        saveAsButton.setButtonText (compact ? "SAVE AS" : "SAVE AS...");
        for (auto* btn : { &saveButton, &saveAsButton, &deleteButton })
        {
            btn->setBounds (b.removeFromLeft (bw));
            b.removeFromLeft (4);
        }

        const int gap = compact ? 4 : 8;
        auto w = (area.getWidth() - gap * (numSlots - 1)) / numSlots;
        for (auto& c : cells)
        {
            c.bounds = area.removeFromLeft (w);
            area.removeFromLeft (gap);
            auto r = c.bounds.reduced (compact ? 3 : 6, compact ? 4 : 6);
            c.name.setBounds (r.removeFromTop (compact ? 34 : 40));
            r.removeFromTop (4);
            auto buttonRow = r.removeFromBottom (compact ? 22 : 26);
            c.learn.setBounds (buttonRow.withSizeKeepingCentre (juce::jmin (buttonRow.getWidth(), 110), buttonRow.getHeight()));
            r.removeFromBottom (18); // CC readout
            if (c.slider != nullptr)
            {
                c.slider->setTextBoxStyle (juce::Slider::TextBoxBelow, false, juce::jmin (84, r.getWidth()), compact ? 16 : 20);
                c.slider->setBounds (r);
            }
        }
    }

private:
    // Faders drawn the station's way whatever look-and-feel the instrument uses.
    struct FaderLook : public hw::PremiumLookAndFeel
    {
        explicit FaderLook (juce::Colour a) : accent (a)
        {
            setColour (juce::Slider::textBoxTextColourId, juce::Colour (0xffd8d8dc));
            setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
            setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
        }
        void drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float,
                               juce::Slider::SliderStyle, juce::Slider&) override
        {
            hw::drawFader (g, juce::Rectangle<int> (x, y, w, h).toFloat(), pos, accent, juce::Colour (0xfff2f2f2), 30.0f, 58.0f);
        }
        juce::Colour accent;
    };

    struct Cell
    {
        juce::String id;
        std::unique_ptr<midilearn::Slider> slider;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
        juce::TextButton name, learn { "LEARN" };
        juce::Rectangle<int> bounds;
    };

    bool isCompactPage() const { return getWidth() < 900 || getHeight() < 380; }

    void rebuild()
    {
        shownVersion = layout.getVersion();
        for (int i = 0; i < numSlots; ++i)
        {
            auto& c = cells[(size_t) i];
            auto id = layout.getSlot (i);
            if (apvts.getParameter (id) == nullptr) // a parameter that no longer exists: back to the factory slider
                id = layout.getDefault (i);
            if (c.slider != nullptr && c.id == id)
                continue;

            c.id = id;
            c.attachment.reset();
            if (c.slider != nullptr) c.slider->setLookAndFeel (nullptr);
            c.slider = std::make_unique<midilearn::Slider> (juce::Slider::LinearVertical, juce::Slider::TextBoxBelow);
            c.slider->setLookAndFeel (&look);
            c.slider->setViewportIgnoreDragFlag (true);
            addAndMakeVisible (*c.slider);
            c.attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, id, *c.slider);
            if (hooks.setupSlider) hooks.setupSlider (*c.slider, id);
            c.slider->onRightClick = [this, id] { if (hooks.rightClick) hooks.rightClick (id); };
            c.name.setButtonText (labelOf (id) + juce::String::fromUTF8 ("  \xe2\x96\xbe"));
        }
        refreshProfiles();
        resized();
        repaint();
    }

    void refreshProfiles()
    {
        profileBox.clear (juce::dontSendNotification);
        profileBox.addItem ("Factory sliders", 1);
        auto names = layout.getProfileNames();
        for (int i = 0; i < names.size(); ++i)
            profileBox.addItem (names[i], i + 2);

        auto current = layout.getCurrentProfile();
        if (current.isNotEmpty())
        {
            profileBox.setSelectedId (names.indexOf (current) + 2, juce::dontSendNotification);
            if (layout.isModified())
                profileBox.setText (current + "  (changed)", juce::dontSendNotification);
        }
        else if (layout.isDefault())
            profileBox.setSelectedId (1, juce::dontSendNotification);
        else
            profileBox.setText ("Not saved yet", juce::dontSendNotification);
        deleteButton.setEnabled (current.isNotEmpty());
    }

    void profileChosen()
    {
        auto id = profileBox.getSelectedId();
        if (id == 1)
            layout.restoreDefaults();
        else if (id >= 2)
            layout.loadProfile (layout.getProfileNames()[id - 2]);
    }

    void chooseFor (int slot)
    {
        auto current = cells[(size_t) slot].id;
        juce::PopupMenu m;
        m.addSectionHeader ("Slider " + juce::String (slot + 1) + ": choose what it controls");
        auto def = layout.getDefault (slot);
        m.addItem ("Factory: " + labelOf (def), def != current, false, [this, slot, def] { layout.assign (slot, def); });
        m.addSeparator();
        for (auto& pedal : catalogue)
        {
            juce::PopupMenu sub;
            auto ticked = false;
            for (auto& g : pedal.groups)
            {
                if (pedal.groups.size() > 1)
                    sub.addSectionHeader (g.title);
                for (auto& p : g.params)
                {
                    auto id = p.id;
                    sub.addItem (p.label, true, id == current, [this, slot, id] { layout.assign (slot, id); });
                    ticked = ticked || id == current;
                }
            }
            m.addSubMenu (pedal.title, sub, true, nullptr, ticked);
        }
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&cells[(size_t) slot].name));
    }

    void saveAs()
    {
        auto* w = new juce::AlertWindow ("Save Easy profile", "Name these 9 sliders (e.g. \"Sunday keys\").",
                                         juce::MessageBoxIconType::NoIcon, this);
        w->addTextEditor ("name", layout.getCurrentProfile(), "Name");
        w->addButton ("SAVE", 1, juce::KeyPress (juce::KeyPress::returnKey));
        w->addButton ("CANCEL", 0, juce::KeyPress (juce::KeyPress::escapeKey));
        juce::Component::SafePointer<Page> safe (this);
        w->enterModalState (true, juce::ModalCallbackFunction::create ([safe, w] (int result)
        {
            if (result == 1 && safe != nullptr)
                safe->layout.saveProfile (w->getTextEditorContents ("name"));
        }), true);
    }

    void confirmDelete()
    {
        auto name = layout.getCurrentProfile();
        if (name.isEmpty())
            return;
        juce::Component::SafePointer<Page> safe (this);
        juce::AlertWindow::showAsync (juce::MessageBoxOptions()
                                          .withIconType (juce::MessageBoxIconType::NoIcon)
                                          .withTitle ("Delete profile")
                                          .withMessage ("Delete the Easy profile \"" + name + "\"?")
                                          .withButton ("DELETE")
                                          .withButton ("CANCEL")
                                          .withAssociatedComponent (this),
                                      [safe, name] (int result) { if (result == 1 && safe != nullptr) safe->layout.deleteProfile (name); });
    }

    void timerCallback() override
    {
        if (layout.getVersion() != shownVersion)
            rebuild();

        juce::String sig;
        auto anyLearning = false;
        for (auto& c : cells)
        {
            auto learning = hooks.isLearning && hooks.isLearning (c.id);
            anyLearning = anyLearning || learning;
            c.learn.setToggleState (learning, juce::dontSendNotification);
            c.learn.setButtonText (learning ? "MOVE IT" : "LEARN");
            sig << c.id << (hooks.mappedCC ? hooks.mappedCC (c.id) : -1) << (learning ? "L" : "") << ";";
        }
        if (sig != shownSig || anyLearning)
        {
            shownSig = sig;
            ++blink;
            repaint();
        }
    }

    juce::AudioProcessorValueTreeState& apvts;
    Layout& layout;
    std::vector<stage::PedalSpec> catalogue;
    Hooks hooks;
    FaderLook look;
    std::array<Cell, numSlots> cells;
    juce::ComboBox profileBox;
    juce::TextButton saveButton { "SAVE" }, saveAsButton { "SAVE AS..." }, deleteButton { "DELETE" }, resetButton { "RESTORE DEFAULT" };
    juce::Rectangle<int> bar, barLabel;
    int shownVersion = -1, blink = 0;
    juce::String shownSig;
};
} // namespace easyslots
