#pragma once
#include "PluginProcessor.h"
#include "../../worship-keys/Source/HardwareLook.h"
#include "../../worship-keys/Source/StageLook.h"
#include "../../worship-keys/Source/EasyPage.h"

class AnthemLookAndFeel : public hw::PremiumLookAndFeel
{
public:
    AnthemLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int, int, int, int, juce::ComboBox&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool highlighted, bool down) override;
    juce::Font getComboBoxFont (juce::ComboBox& b) override { return juce::Font (juce::FontOptions (b.getHeight() > 32 ? 15.0f : 12.0f, juce::Font::bold)); }
    juce::Font getTextButtonFont (juce::TextButton&, int h) override { return juce::Font (juce::FontOptions (juce::jmin (14.0f, h * 0.5f), juce::Font::bold)); }
    juce::Label* createSliderTextBox (juce::Slider&) override;
};

class AnthemSynthEditor : public juce::AudioProcessorEditor, public hw::HostedViews, private juce::Timer
{
public:
    explicit AnthemSynthEditor (AnthemSynthProcessor&);
    ~AnthemSynthEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void parentHierarchyChanged() override { resized(); }   // hosted in Worship Station or not
    int getView() const override { return proc.mixerView ? 2 : proc.easyView ? 1 : 0; }
    void setView (int view) override;

private:
    struct Control
    {
        juce::String paramId, label;
        std::unique_ptr<midilearn::Slider> slider;
        std::unique_ptr<juce::ComboBox> combo;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> sliderAttachment;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> comboAttachment;
        juce::Rectangle<int> bounds;
    };

    struct Section
    {
        juce::String title;
        juce::Colour accent;
        std::vector<Control*> controls;
        juce::Rectangle<int> bounds;
    };

    void timerCallback() override;
    std::unique_ptr<Control> makeKnob (const juce::String& id, const juce::String& label, juce::Component& parent, bool big);
    Control* addKnob (const juce::String& id, const juce::String& label);
    Control* addChoice (const juce::String& id, const juce::String& label);
    void showKnobMenu (const juce::String& paramId);   // MIDI learn + "Put in Easy mode"
    Section* addSection (const juce::String& title, juce::Colour accent, std::vector<Control*> items);
    void layoutRow (std::vector<Section*> row, juce::Rectangle<int> area);
    void paintFullPage (juce::Graphics&);
    void buildStage();
    void stepPreset (int delta);
    void toggleLearn (const juce::String& paramId);

    AnthemSynthProcessor& proc;
    AnthemLookAndFeel lnf;
    std::vector<std::unique_ptr<Control>> controls;
    std::vector<std::unique_ptr<Section>> sections;
    std::vector<std::vector<Section*>> wideRows, compactRows;
    hw::Page fullPage;
    std::vector<stage::PedalSpec> catalogue;   // every knob, by pedal (the Easy slider chooser)
    std::unique_ptr<easyslots::Page> easyPage; // 9 sliders, any knob on any slider
    juce::Viewport viewport;   // scrolls the full page on small screens
    bool compact = false, hosted = false;

    juce::ComboBox presetBox;
    juce::TextButton prevButton { "<" }, nextButton { ">" }, easyButton { "EASY" }, fullButton { "STAGE" }, mixerButton { "MIXER" };
    stage::StageView stageView;   // the main view: the synth on stage and the pedalboard
    juce::Label tempoLabel;
    hw::Keyboard keyboard;
    hw::CachedBackground background, fullBackground;
    juce::Rectangle<int> titleArea, scopeArea;
    std::array<float, AnthemSynthProcessor::scopeSize> scopeData {};
    float meterLevel = -60;
    int shownProgram = -1, blink = 0;
    juce::String shownMidi;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AnthemSynthEditor)
};
