#pragma once
#include "StationProcessor.h"
#include "../../worship-keys/Source/HardwareLook.h"
#include "../../worship-keys/Source/StageLook.h"

class StationLookAndFeel : public hw::PremiumLookAndFeel
{
public:
    StationLookAndFeel();
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int, int, int, int, juce::ComboBox&) override;
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&) override;
    juce::Font getTextButtonFont (juce::TextButton&, int h) override { return juce::Font (juce::FontOptions (juce::jmin (15.0f, h * 0.42f), juce::Font::bold)); }
    juce::Font getComboBoxFont (juce::ComboBox& b) override { return juce::Font (juce::FontOptions (b.getHeight() > 34 ? 16.0f : 13.0f, juce::Font::bold)); }
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool over, bool down) override;
};

// Controller setup: audio / MIDI devices (app only), learn the pack selector wheel / buttons, choose switch or split routing.
class SetupPanel : public juce::Component,
                   private juce::ChangeListener,
                   private juce::ComponentListener,
                   private juce::AsyncUpdater
{
public:
    explicit SetupPanel (StationProcessor&);
    ~SetupPanel() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void refresh (int blink);
    void paintContent (juce::Graphics&);
    std::function<void()> onClose;

private:
    struct Row
    {
        StationProcessor::Control control;
        juce::String label;
        juce::Label value;
        juce::TextButton learn { "LEARN" }, clear { "CLEAR" };
    };

    struct PadRow
    {
        juce::Label value;
        juce::ComboBox semis;
        juce::TextButton learn { "LEARN" }, clear { "CLEAR" };
    };

    StationProcessor& proc;
    std::vector<std::unique_ptr<Row>> rows;
    std::array<PadRow, StationProcessor::numPads> padRows;
    juce::TextButton learnAllPads { "LEARN ALL 8 PADS" };
    juce::ComboBox wheelType;
    juce::TextButton switchButton { "ONE KEYBOARD - SWITCH PACKS" }, splitButton { "EACH PACK ON ITS OWN MIDI" }, doneButton { "DONE" }, arturiaButton { "ARTURIA DEFAULTS" };
    std::array<juce::ComboBox, StationProcessor::numPacks> channelBoxes, deviceBoxes;
    juce::Label monitor, deviceNote;
    juce::StringArray shownDevices;
    juce::Rectangle<int> controlsArea, padsArea, routingArea, plateArea;
    hw::Page content;          // everything below the title; scrolls on a phone
    juce::Viewport viewport;

    // AUDIO / MIDI DEVICES: only in the app (a DAW owns the devices).
    juce::AudioDeviceManager* deviceManager = nullptr;
    std::unique_ptr<juce::AudioDeviceSelectorComponent> audioSelector;
    juce::TextButton bluetoothButton { "BLUETOOTH MIDI..." };
    juce::Label audioNote;
    juce::Rectangle<int> audioArea;
    bool inLayout = false;

    void rebuildDeviceBoxes();
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void componentMovedOrResized (juce::Component&, bool wasMoved, bool wasResized) override;
    void handleAsyncUpdate() override { resized(); }
};

// Strip under the header: the current pack's patch (with favorites) and the transpose pads.
class PatchBar : public juce::Component
{
public:
    explicit PatchBar (StationProcessor&);
    void refresh();
    std::function<hw::HostedViews*()> currentViews;   // the shown pack's STAGE / EASY / MIXER switch
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void rebuildList (int pack);

    StationProcessor& proc;
    juce::TextButton prev { "<" }, next { ">" }, star, down { "-" }, up { "+" };
    std::array<juce::TextButton, 3> viewTabs { juce::TextButton { "STAGE" }, juce::TextButton { "EASY" }, juce::TextButton { "MIXER" } };
    juce::ToggleButton favOnly { "Favorites only" };
    juce::ComboBox patches;
    juce::Rectangle<int> transposeArea;
    juce::String status;
    int shownPack = -1, shownProgram = -1, shownVersion = -1, statusTicks = 0;
    bool compact = false;
};

class StationEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit StationEditor (StationProcessor&);
    ~StationEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void showPack (int index);
    void layoutPackEditor();

    StationProcessor& proc;
    StationLookAndFeel lnf;
    std::array<juce::TextButton, StationProcessor::numPacks> packButtons;
    std::array<juce::Slider, StationProcessor::numPacks> volumeKnobs;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>, StationProcessor::numPacks> volumeAttachments;
    std::array<float, StationProcessor::numPacks> meters {};
    juce::TextButton setupButton { "CONTROLLER SETUP" };

    juce::Label hint;
    PatchBar patchBar;
    SetupPanel setup;
    std::unique_ptr<juce::AudioProcessorEditor> packEditor;
    int shownPack = -1, blink = 0;
    juce::Rectangle<int> header, headerControls, body;
    bool compact = false;
    hw::CachedBackground background;
    static constexpr int cheekW = 14;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StationEditor)
};
