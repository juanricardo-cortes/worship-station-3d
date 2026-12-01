#pragma once
#include "OrchProcessor.h"

namespace orch
{
class OrchLookAndFeel : public hw::PremiumLookAndFeel
{
public:
    OrchLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&) override;
    void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float pos, float min, float max, juce::Slider::SliderStyle, juce::Slider&) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int, int, int, int, juce::ComboBox&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    juce::Font getComboBoxFont (juce::ComboBox& b) override { return juce::Font (juce::FontOptions (b.getWidth() < 90 ? 11.0f : 13.0f, juce::Font::bold)); }
    void positionComboBoxText (juce::ComboBox& b, juce::Label& l) override
    {
        l.setBounds (3, 1, b.getWidth() - 19, b.getHeight() - 2);
        l.setFont (getComboBoxFont (b));
        l.setMinimumHorizontalScale (0.7f);
    }
    juce::Font getTextButtonFont (juce::TextButton&, int h) override { return juce::Font (juce::FontOptions (juce::jmin (14.0f, h * 0.5f), juce::Font::bold)); }
    juce::Label* createSliderTextBox (juce::Slider&) override;
};

class OrchestraEditor : public juce::AudioProcessorEditor, public hw::HostedViews, private juce::Timer
{
public:
    explicit OrchestraEditor (OrchestraProcessor&);
    ~OrchestraEditor() override;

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
    };

    void timerCallback() override;
    Control& addSlider (const juce::String& id, const juce::String& label, bool fader, juce::Component& parent);
    Control& addChoice (const juce::String& id, const juce::String& label);
    void stepPreset (int delta);
    void setArtic (int index);
    void buildStage();
    void toggleLearn (const juce::String& paramId);
    void showKnobMenu (const juce::String& paramId);   // MIDI learn + "Put in Easy mode"
    void placeRow (std::vector<Control*>& row, juce::Rectangle<int> area, int labelH);
    void layoutFullPage (juce::Rectangle<int> area);
    void layoutEasyPage();
    void paintFullPage (juce::Graphics&);
    void paintEasyPage (juce::Graphics&);

    OrchestraProcessor& proc;
    OrchLookAndFeel lnf;
    std::vector<std::unique_ptr<Control>> controls;
    std::vector<Control*> faders, playKnobs, mixKnobs;
    juce::Rectangle<int> faderArea, playArea, mixArea, hintArea, easyArticArea, titleArea;
    hw::Page fullPage, easyPage;               // easyPage: playing styles on top, the 9 sliders below
    std::vector<stage::PedalSpec> catalogue;   // every knob, by pedal (the Easy slider chooser)
    std::unique_ptr<easyslots::Page> easySliders;
    juce::Viewport viewport;   // scrolls the full page on small screens
    bool hosted = false;
    bool compact = false;

    juce::ComboBox presetBox;
    juce::TextButton prevButton { "<" }, nextButton { ">" }, easyButton { "EASY" }, fullButton { "STAGE" }, mixerButton { "MIXER" };
    std::array<juce::TextButton, 4> articButtons, easyArticButtons, stageArticButtons;
    hw::Page articStrip;          // the playing-style buttons above the pedalboard
    stage::StageView stageView;   // the main view: the orchestra stage and the pedalboard
    juce::Label statusLabel;
    hw::Keyboard keyboard;
    hw::CachedBackground background, fullBackground, easyBackground;
    int shownProgram = -1, shownArtic = -1, blink = 0;
    juce::String shownMidi;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (OrchestraEditor)
};
} // namespace orch
