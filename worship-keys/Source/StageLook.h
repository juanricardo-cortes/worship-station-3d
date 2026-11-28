#pragma once
#include "HardwareLook.h"
#include "StageArt.h"

// The STAGE view shared by Worship Keys, Anthem Synth and Praise Orchestra: a rendered instrument on a stage,
// and under it a pedalboard. Each pedal carries its main knobs; tapping it opens all of that section's controls.
namespace stage
{
struct Param
{
    juce::String id, label;
};

struct Group
{
    juce::String title;
    std::vector<Param> params;
};

struct PedalSpec
{
    juce::String title;
    int colour = stageart::black;
    std::vector<Param> knobs;             // 1 to 3, on the pedal itself
    std::vector<Group> groups;            // everything, shown when the pedal is opened
    std::function<bool()> active;         // lights the LED
};

struct Hooks
{
    std::function<void (juce::Slider&, const juce::String& paramId)> setupSlider;   // value text, double-click default
    std::function<void (const juce::String& paramId)> rightClick;                   // MIDI learn menu
    juce::Colour accent { 0xffff4d4d };
};

enum class Hero { piano, synth, orchestra };

inline bool isLightColour (int c)
{
    return c == stageart::cream || c == stageart::silver || c == stageart::gold || c == stageart::white;
}

inline juce::Image blobImage (const stageart::Blob& b) { return juce::ImageCache::getFromMemory (b.data, (int) b.size); }

// A pedal render at w x h physical pixels (high-quality downscale, cached).
inline const juce::Image& pedalImage (int colour, int w, int h)
{
    static std::map<std::tuple<int, int, int>, juce::Image> cache;
    w = juce::jmax (8, (w + 1) / 2 * 2);
    h = juce::jmax (8, (h + 1) / 2 * 2);
    auto key = std::make_tuple (colour, w, h);
    if (auto it = cache.find (key); it != cache.end())
        return it->second;
    if (cache.size() > 96)
        cache.clear();
    return cache[key] = blobImage (stageart::pedal (colour)).convertedToFormat (juce::Image::ARGB).rescaled (w, h, juce::Graphics::highResamplingQuality);
}

inline void drawPedalImage (juce::Graphics& g, int colour, juce::Rectangle<float> r)
{
    auto scale = g.getInternalContext().getPhysicalPixelScaleFactor();
    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    g.drawImage (pedalImage (colour, juce::roundToInt (r.getWidth() * scale), juce::roundToInt (r.getHeight() * scale)), r,
                 juce::RectanglePlacement::stretchToFit);
}

// Text printed on the pedal's top face, foreshortened like the render.
inline void drawPrinted (juce::Graphics& g, const juce::String& text, juce::Point<float> centre, float width, juce::Font font, juce::Colour colour)
{
    juce::Graphics::ScopedSaveState s (g);
    g.addTransform (juce::AffineTransform::scale (1.0f, art::squash, centre.x, centre.y));
    auto textW = juce::GlyphArrangement::getStringWidth (font, text);
    if (textW > width)
        font = font.withHeight (font.getHeight() * width / textW);
    g.setFont (font);
    g.setColour (colour);
    g.drawText (text, juce::Rectangle<float> (width, font.getHeight() * 1.4f).withCentre (centre), juce::Justification::centred, false);
}

//==============================================================================
struct Knob : public juce::Slider
{
    Knob() : juce::Slider (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::NoTextBox) {}
    std::function<void()> onRightClick;
    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu() && onRightClick) { onRightClick(); return; }
        juce::Slider::mouseDown (e);
    }
};

inline void attachKnob (Knob& k, juce::AudioProcessorValueTreeState& apvts, const juce::String& id, const Hooks& hooks,
                        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>& attachment)
{
    k.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, id, k);
    if (hooks.setupSlider) hooks.setupSlider (k, id);
    k.onRightClick = [hooks, id] { if (hooks.rightClick) hooks.rightClick (id); };
    k.setPopupDisplayEnabled (true, true, nullptr);
    if (auto* p = apvts.getParameter (id))
        k.setTooltip (p->getName (40));
}

//==============================================================================
class Pedal : public juce::Component, public juce::SettableTooltipClient
{
public:
    Pedal (juce::AudioProcessorValueTreeState& apvts, const PedalSpec& s, const Hooks& hooks) : spec (s)
    {
        for (auto& p : spec.knobs)
        {
            auto k = std::make_unique<Knob>();
            attachKnob (*k, apvts, p.id, hooks, attachments.emplace_back());
            addAndMakeVisible (*k);
            knobs.push_back (std::move (k));
        }
        setTooltip ("Open " + spec.title);
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }

    std::function<void()> onOpen;

    bool refreshLed()
    {
        auto on = spec.active ? spec.active() : true;
        if (on == ledOn) return false;
        ledOn = on;
        repaint();
        return true;
    }

    juce::Rectangle<float> pedalArea() const
    {
        auto r = getLocalBounds().toFloat();
        auto aspect = 480.0f / 336.0f;
        auto w = juce::jmin (r.getWidth(), r.getHeight() / aspect);
        return juce::Rectangle<float> (w, w * aspect).withCentre (r.getCentre()).translated (0, hover ? -2.0f : 0.0f);
    }

    void paint (juce::Graphics& g) override
    {
        auto r = pedalArea();
        drawPedalImage (g, spec.colour, r);
        auto at = [&] (float fx, float fy) { return juce::Point<float> (r.getX() + fx * r.getWidth(), r.getY() + fy * r.getHeight()); };

        auto light = isLightColour (spec.colour);
        auto ink = light ? juce::Colour (0xff141414) : juce::Colour (0xfff2f2f0);
        drawPrinted (g, spec.title, at (stageart::pedal_labelX, stageart::pedal_labelY), r.getWidth() * 0.66f,
                     hw::uiFont (juce::jmax (8.0f, r.getWidth() * 0.095f), true, 0.10f), ink);

        auto n = (int) knobs.size();
        for (int i = 0; i < n; ++i)
        {
            auto c = knobCentre (i, r);
            auto size = knobSize (r);
            drawPrinted (g, spec.knobs[(size_t) i].label.toUpperCase(), { c.x, c.y + size * 0.56f }, n == 1 ? size * 1.6f : r.getWidth() * 0.9f / (float) n,
                         hw::uiFont (juce::jmax (6.5f, r.getWidth() * 0.055f), true, 0.06f), ink.withAlpha (0.8f));
        }
        hw::drawLed (g, at (stageart::pedal_ledX, stageart::pedal_ledY), juce::jmax (1.8f, r.getWidth() * 0.022f), juce::Colour (0xffff3b30), ledOn ? 1.0f : 0.0f);
    }

    void resized() override
    {
        auto r = pedalArea();
        for (int i = 0; i < (int) knobs.size(); ++i)
        {
            auto size = knobSize (r);
            knobs[(size_t) i]->setBounds (juce::Rectangle<float> (size, size).withCentre (knobCentre (i, r)).toNearestInt());
        }
    }

    void mouseEnter (const juce::MouseEvent&) override { hover = true; resized(); repaint(); }
    void mouseExit (const juce::MouseEvent&) override { hover = false; resized(); repaint(); }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (! e.mouseWasDraggedSinceMouseDown() && onOpen) onOpen();
    }

    const PedalSpec spec;

private:
    float knobSize (juce::Rectangle<float> r) const
    {
        auto n = knobs.size();
        auto frac = n == 1 ? stageart::pedal_knob1Size : n == 2 ? stageart::pedal_knob2Size : stageart::pedal_knob3Size;
        return frac * r.getWidth() * 1.28f;   // the slider box includes the light ring around the knob
    }

    juce::Point<float> knobCentre (int i, juce::Rectangle<float> r) const
    {
        static const float xs1[] = { stageart::pedal_k1_0X }, xs2[] = { stageart::pedal_k2_0X, stageart::pedal_k2_1X },
                           xs3[] = { stageart::pedal_k3_0X, stageart::pedal_k3_1X, stageart::pedal_k3_2X };
        auto n = knobs.size();
        auto fx = n == 1 ? xs1[0] : n == 2 ? xs2[i] : xs3[i];
        return { r.getX() + fx * r.getWidth(), r.getY() + stageart::pedal_k2_0Y * r.getHeight() };
    }

    std::vector<std::unique_ptr<Knob>> knobs;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>> attachments;
    bool ledOn = false, hover = false;
};

//==============================================================================
// The opened pedal: every control of its sections, on plates, over the dimmed stage.
class PedalPanel : public juce::Component
{
public:
    PedalPanel()
    {
        done.onClick = [this] { close(); };
        addAndMakeVisible (done);
        setWantsKeyboardFocus (true);
    }

    std::function<void()> onClose;

    void open (juce::AudioProcessorValueTreeState& apvts, const PedalSpec& s, const Hooks& hooks)
    {
        spec = s;
        items.clear();
        for (auto& group : spec.groups)
            for (auto& p : group.params)
            {
                auto item = std::make_unique<Item>();
                item->param = p;
                auto* param = apvts.getParameter (p.id);
                if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (param))
                {
                    item->combo = std::make_unique<juce::ComboBox>();
                    item->combo->addItemList (choice->choices, 1);
                    item->comboAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (apvts, p.id, *item->combo);
                    addAndMakeVisible (*item->combo);
                }
                else
                {
                    item->knob = std::make_unique<Knob>();
                    item->knob->setTextBoxStyle (juce::Slider::TextBoxBelow, false, 80, 16);
                    item->knob->setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
                    attachKnob (*item->knob, apvts, p.id, hooks, item->sliderAttachment);
                    addAndMakeVisible (*item->knob);
                }
                items.push_back (std::move (item));
            }
        accent = hooks.accent;
        resized();
        toFront (true);
        juce::Desktop::getInstance().getAnimator().fadeIn (this, 140);
        if (isShowing()) grabKeyboardFocus();
    }

    void close()
    {
        juce::Desktop::getInstance().getAnimator().cancelAnimation (this, false);
        setVisible (false);
        items.clear();
        if (onClose) onClose();
    }

    bool keyPressed (const juce::KeyPress& k) override
    {
        if (k == juce::KeyPress::escapeKey) { close(); return true; }
        return false;
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        if (! card.contains (e.position)) close();
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (juce::Colours::black.withAlpha (0.62f));
        auto c = card;
        hw::drawPlate (g, c, juce::Colour (0xff1f2226), accent, {}, 10.0f, false);
        // header: the pedal itself, its name and a colour bar
        auto head = c.removeFromTop (headH);
        auto icon = head.reduced (14.0f, 8.0f).removeFromLeft ((head.getHeight() - 16.0f) / 1.43f);
        drawPedalImage (g, spec.colour, icon);
        g.setColour (hw::tone::label);
        g.setFont (hw::uiFont (compact ? 18.0f : 24.0f, true, 0.12f));
        g.drawText (spec.title, head.withTrimmedLeft (icon.getRight() - head.getX() + 16.0f).withTrimmedRight (130), juce::Justification::centredLeft);
        g.setColour (juce::Colours::white.withAlpha (0.08f));
        g.fillRect (head.getX() + 12.0f, head.getBottom() - 1.0f, head.getWidth() - 24.0f, 1.0f);

        for (auto& gr : groupAreas)
            hw::drawPlate (g, gr.area, juce::Colour (0xff272a2f), accent, gr.title, 7.0f, false);
        g.setFont (hw::uiFont (11.0f, true, 0.06f));
        g.setColour (hw::tone::label.withAlpha (0.85f));
        for (auto& item : items)
            g.drawText (item->param.label.toUpperCase(), item->labelArea, juce::Justification::centred);
    }

    void resized() override
    {
        auto bounds = getLocalBounds().toFloat();
        compact = bounds.getWidth() < 760.0f;
        card = bounds.reduced (compact ? 8.0f : bounds.getWidth() * 0.06f, compact ? 6.0f : bounds.getHeight() * 0.07f);
        headH = compact ? 56.0f : 76.0f;
        done.setBounds (card.withHeight (headH).removeFromRight (120.0f).reduced (14.0f, headH * 0.25f).toNearestInt());

        // one plate per group; groups share rows, each row as tall as the space allows
        groupAreas.clear();
        auto perRow = compact ? 6 : 8;
        std::vector<std::vector<int>> rows { {} };
        int inRow = 0;
        for (int i = 0; i < (int) spec.groups.size(); ++i)
        {
            auto n = (int) spec.groups[(size_t) i].params.size();
            if (inRow > 0 && inRow + n > perRow) { rows.push_back ({}); inRow = 0; }
            rows.back().push_back (i);
            inRow += n;
        }
        // the card shrinks to fit its rows
        auto maxArea = card.withTrimmedTop (headH).reduced (12.0f, 10.0f);
        auto rowH = juce::jmin (190.0f, (maxArea.getHeight() - 10.0f * (float) (rows.size() - 1)) / (float) rows.size());
        auto needed = headH + 20.0f + rowH * (float) rows.size() + 10.0f * (float) (rows.size() - 1);
        card = card.withSizeKeepingCentre (card.getWidth(), juce::jmin (card.getHeight(), needed));
        done.setBounds (card.withHeight (headH).removeFromRight (120.0f).reduced (14.0f, headH * 0.25f).toNearestInt());
        auto area = card.withTrimmedTop (headH).reduced (12.0f, 10.0f);
        size_t itemIndex = 0;
        std::vector<size_t> firstItem;
        for (auto& gr : spec.groups) { firstItem.push_back (itemIndex); itemIndex += gr.params.size(); }
        auto y = area.getY();
        for (auto& row : rows)
        {
            int count = 0;
            for (auto gi : row) count += (int) spec.groups[(size_t) gi].params.size();
            auto unit = juce::jmin (120.0f, (area.getWidth() - 10.0f * (float) (row.size() - 1) - 20.0f * (float) row.size()) / (float) juce::jmax (1, count));
            auto rowW = unit * (float) count + 20.0f * (float) row.size() + 10.0f * (float) (row.size() - 1);
            auto x = area.getCentreX() - rowW * 0.5f;
            for (auto gi : row)
            {
                auto& gr = spec.groups[(size_t) gi];
                auto w = unit * (float) gr.params.size() + 20.0f;
                auto plate = juce::Rectangle<float> (x, y, w, rowH);
                groupAreas.push_back ({ gr.title, plate });
                auto inner = plate.reduced (10.0f, 8.0f).withTrimmedTop (22.0f);
                for (size_t k = 0; k < gr.params.size(); ++k)
                {
                    auto& item = *items[firstItem[(size_t) gi] + k];
                    auto cell = inner.removeFromLeft (unit);
                    item.labelArea = cell.removeFromTop (16.0f);
                    if (item.knob != nullptr)
                    {
                        auto size = juce::jmin (cell.getWidth(), cell.getHeight() - 18.0f);
                        item.knob->setBounds (cell.withSizeKeepingCentre (cell.getWidth(), size + 18.0f).toNearestInt());
                    }
                    else
                        item.combo->setBounds (cell.withSizeKeepingCentre (juce::jmin (cell.getWidth() - 6.0f, 140.0f), 28.0f).toNearestInt());
                }
                x += w + 10.0f;
            }
            y += rowH + 10.0f;
        }
    }

private:
    struct Item
    {
        Param param;
        std::unique_ptr<Knob> knob;
        std::unique_ptr<juce::ComboBox> combo;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> sliderAttachment;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> comboAttachment;
        juce::Rectangle<float> labelArea;
    };
    struct GroupArea { juce::String title; juce::Rectangle<float> area; };

    PedalSpec spec;
    std::vector<std::unique_ptr<Item>> items;
    std::vector<GroupArea> groupAreas;
    juce::TextButton done { "DONE" };
    juce::Rectangle<float> card;
    juce::Colour accent;
    float headH = 76.0f;
    bool compact = false;
};

//==============================================================================
class StageView : public juce::Component
{
public:
    StageView()
    {
        viewport.setViewedComponent (&board, false);
        viewport.setScrollBarsShown (false, false, false, true);
        addAndMakeVisible (viewport);
        panel.onClose = [this] { repaint(); };
        addChildComponent (panel);
    }

    void setup (juce::AudioProcessorValueTreeState& state, std::vector<PedalSpec> specs, Hooks h, Hero hero, juce::Component* accessoryComponent = nullptr)
    {
        apvts = &state;
        hooks = std::move (h);
        heroImage = blobImage (hero == Hero::piano ? stageart::hero_piano : hero == Hero::synth ? stageart::hero_synth : stageart::hero_orchestra);
        pedals.clear();
        for (auto& s : specs)
        {
            auto p = std::make_unique<Pedal> (state, s, hooks);
            auto* raw = p.get();
            p->onOpen = [this, raw] { panel.setBounds (getLocalBounds()); panel.open (*apvts, raw->spec, hooks); };
            board.addAndMakeVisible (*p);
            pedals.push_back (std::move (p));
        }
        accessory = accessoryComponent;
        if (accessory != nullptr)
            addAndMakeVisible (accessory);
        refresh();
        resized();
    }

    void setTitle (const juce::String& t, const juce::String& caption)
    {
        if (t == title && caption == subtitle) return;
        title = t;
        subtitle = caption;
        repaint (heroArea.toNearestInt());
    }

    void refresh()
    {
        for (auto& p : pedals) p->refreshLed();
    }

    void closePanel() { if (panel.isVisible()) panel.close(); }

    void paint (juce::Graphics& g) override
    {
        cached.draw (g, getLocalBounds(), [this] (juce::Graphics& bg, juce::Rectangle<float> r)
        {
            // the stage: the render fills the hero area (cropped to cover) and fades into the chassis
            auto h = heroArea;
            if (heroImage.isValid())
            {
                juce::Graphics::ScopedSaveState s (bg);
                bg.reduceClipRegion (h.toNearestInt());
                bg.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
                bg.drawImage (heroImage, h, juce::RectanglePlacement::centred | juce::RectanglePlacement::fillDestination);
            }
            auto fade = [&] (juce::Rectangle<float> band, bool horizontal, bool toStart)
            {
                auto c = juce::Colour (0xff121315);
                auto p0 = toStart ? band.getTopLeft() : (horizontal ? band.getTopRight() : band.getBottomLeft());
                auto p1 = toStart ? (horizontal ? band.getTopRight() : band.getBottomLeft()) : band.getTopLeft();
                bg.setGradientFill (juce::ColourGradient (c, p0, c.withAlpha (0.0f), p1, false));
                bg.fillRect (band);
            };
            auto fw = juce::jmin (140.0f, h.getWidth() * 0.12f);
            fade (h.withWidth (fw), true, true);
            fade (h.withLeft (h.getRight() - fw), true, false);
            fade (h.withTop (h.getBottom() - h.getHeight() * 0.28f), false, false);
            fade (h.withHeight (24.0f), false, true);

            // the pedalboard: black textured board with two aluminium rails
            auto b = boardArea;
            if (! b.isEmpty())
            {
                for (int i = 6; i >= 1; --i)
                {
                    bg.setColour (juce::Colours::black.withAlpha (0.06f));
                    bg.fillRoundedRectangle (b.translated (0, (float) i).expanded ((float) i * 0.8f), 10.0f + (float) i);
                }
                bg.setGradientFill (juce::ColourGradient (juce::Colour (0xff17181b), b.getX(), b.getY(), juce::Colour (0xff0b0b0d), b.getX(), b.getBottom(), false));
                bg.fillRoundedRectangle (b, 10.0f);
                hw::addGrain (bg, b.reduced (4.0f), 2.2f);
                for (auto fy : { 0.30f, 0.72f })
                {
                    auto rail = juce::Rectangle<float> (b.getX() + 10.0f, b.getY() + b.getHeight() * fy, b.getWidth() - 20.0f, 3.0f);
                    bg.setGradientFill (juce::ColourGradient (juce::Colour (0xff4a4d53), 0, rail.getY(), juce::Colour (0xff1c1d20), 0, rail.getBottom(), false));
                    bg.fillRect (rail);
                }
                bg.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.16f), b.getX(), b.getY(), juce::Colours::white.withAlpha (0.0f), b.getX(), b.getY() + 18.0f, false));
                bg.drawRoundedRectangle (b.reduced (0.5f), 10.0f, 1.0f);
            }
            juce::ignoreUnused (r);
        });

        // the patch name over the stage
        if (title.isNotEmpty())
        {
            auto t = heroArea.reduced (compact ? 14.0f : 28.0f, compact ? 8.0f : 16.0f);
            auto big = compact ? 20.0f : 30.0f;
            auto line = t.removeFromBottom (big * 1.3f);
            auto cap = t.removeFromBottom (16.0f);
            g.setFont (hw::uiFont (11.0f, true, 0.22f));
            g.setColour (hooks.accent.withAlpha (0.9f));
            g.drawText (subtitle.toUpperCase(), cap, juce::Justification::bottomLeft);
            g.setFont (hw::uiFont (big, true, 0.01f));
            g.setColour (juce::Colours::black.withAlpha (0.6f));
            g.drawText (title, line.translated (0, 2.0f), juce::Justification::centredLeft);
            g.setColour (juce::Colours::white.withAlpha (0.95f));
            g.drawText (title, line, juce::Justification::centredLeft);
        }
    }

    void resized() override
    {
        auto r = getLocalBounds().toFloat();
        compact = r.getWidth() < 900.0f || r.getHeight() < 420.0f;
        auto n = (float) juce::jmax (1, (int) pedals.size());
        auto gap = compact ? 6.0f : 10.0f;
        auto pedalW = (r.getWidth() - 32.0f - gap * (n - 1.0f)) / n;
        auto maxH = r.getHeight() * (compact ? 0.56f : 0.46f);
        pedalW = juce::jmin (pedalW, (maxH - 24.0f) / 1.4286f);
        auto minW = compact ? 74.0f : 92.0f;
        auto scroll = pedalW < minW;
        if (scroll) pedalW = minW;
        auto pedalH = pedalW * 1.4286f;

        auto boardH = pedalH + (compact ? 16.0f : 24.0f);
        boardArea = r.removeFromBottom (boardH).reduced (compact ? 4.0f : 8.0f, 0.0f);
        if (accessory != nullptr)
        {
            auto acc = r.removeFromBottom (compact ? 44.0f : 54.0f);
            accessory->setBounds (acc.reduced (compact ? 6.0f : 12.0f, 6.0f).toNearestInt());
        }
        heroArea = r;

        viewport.setBounds (boardArea.reduced (4.0f, 0.0f).toNearestInt());
        auto contentW = scroll ? 16.0f + n * pedalW + (n - 1.0f) * gap : (float) viewport.getWidth();
        board.setSize ((int) contentW, viewport.getHeight());
        auto x = scroll ? 8.0f : ((float) viewport.getWidth() - (n * pedalW + (n - 1.0f) * gap)) * 0.5f;
        for (auto& p : pedals)
        {
            p->setBounds (juce::Rectangle<float> (x, 0.0f, pedalW, (float) viewport.getHeight()).toNearestInt());
            x += pedalW + gap;
        }
        if (panel.isVisible()) panel.setBounds (getLocalBounds());
        cached.invalidate();
    }

private:
    juce::AudioProcessorValueTreeState* apvts = nullptr;
    Hooks hooks;
    juce::Image heroImage;
    std::vector<std::unique_ptr<Pedal>> pedals;
    juce::Component board;
    juce::Viewport viewport;
    juce::Component* accessory = nullptr;
    PedalPanel panel;
    hw::CachedBackground cached;
    juce::Rectangle<float> heroArea, boardArea;
    juce::String title, subtitle;
    bool compact = false;
};

// LED helpers for the pedal specs.
inline std::function<bool()> above (juce::AudioProcessorValueTreeState& apvts, const juce::String& id, float threshold)
{
    auto* v = apvts.getRawParameterValue (id);
    return [v, threshold] { return v != nullptr && v->load() > threshold; };
}
} // namespace stage
