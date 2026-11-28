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
// A live knob on the rendered pedalboard: the knob itself is in the render, this paints only its pointer.
struct PointerKnob : public Knob
{
    float topRadius = 6.0f;

    void paint (juce::Graphics& g) override
    {
        auto c = getLocalBounds().toFloat().getCentre();
        auto rp = getRotaryParameters();
        auto pos = (float) valueToProportionOfLength (getValue());
        auto a = rp.startAngleRadians + pos * (rp.endAngleRadians - rp.startAngleRadians);
        auto p0 = hw::detail::onEllipse (c, topRadius * 0.18f, a), p1 = hw::detail::onEllipse (c, topRadius * 0.92f, a);
        auto w = juce::jmax (1.3f, topRadius * 0.17f);
        g.setColour (juce::Colours::black.withAlpha (0.55f));
        g.drawLine ({ p0, p1 }, w + 1.4f);
        g.setColour (juce::Colour (0xfff2f2ee));
        g.drawLine ({ p0, p1 }, w);
        if (isMouseOverOrDragging())
        {
            g.setColour (juce::Colours::white.withAlpha (0.18f));
            g.drawEllipse (juce::Rectangle<float> (topRadius * 2.6f, topRadius * 2.6f * art::squash).withCentre (c), 1.2f);
        }
    }
};

// One pedal of the rendered board: its knobs, its LED and the area that opens it.
class Pedal : public juce::Component, public juce::SettableTooltipClient
{
public:
    Pedal (juce::AudioProcessorValueTreeState& apvts, const PedalSpec& s, const Hooks& hooks, const stageart::BoardPedal& g)
        : spec (s), geom (g)
    {
        auto n = juce::jmin ((int) spec.knobs.size(), geom.knobs);
        for (int i = 0; i < n; ++i)
        {
            auto k = std::make_unique<PointerKnob>();
            attachKnob (*k, apvts, spec.knobs[(size_t) i].id, hooks, attachments.emplace_back());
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

    // Places the pedal over the board image drawn at `board` (in the parent's coordinates).
    void place (juce::Rectangle<float> board)
    {
        auto at = [&] (float fx, float fy) { return juce::Point<float> (board.getX() + fx * board.getWidth(), board.getY() + fy * board.getHeight()); };
        auto area = juce::Rectangle<float> (at (geom.l, geom.t), at (geom.r, geom.b));
        setBounds (area.expanded (3.0f).toNearestInt());
        auto origin = getPosition().toFloat();
        pedalRect = area - origin;
        led = at (geom.ledX, geom.ledY) - origin;
        ledR = juce::jmax (1.6f, board.getWidth() * 0.0022f);
        for (size_t i = 0; i < knobs.size(); ++i)
        {
            auto r = geom.kr[i] * board.getWidth();
            knobs[i]->topRadius = r;
            knobs[i]->setBounds (juce::Rectangle<float> (r * 3.0f, r * 3.0f).withCentre (at (geom.kx[i], geom.ky[i]) - origin).toNearestInt());
        }
    }

    void paint (juce::Graphics& g) override
    {
        if (hover)
        {
            g.setColour (juce::Colours::white.withAlpha (0.06f));
            g.fillRoundedRectangle (pedalRect, pedalRect.getWidth() * 0.08f);
            g.setColour (juce::Colours::white.withAlpha (0.22f));
            g.drawRoundedRectangle (pedalRect.expanded (1.5f), pedalRect.getWidth() * 0.09f, 1.2f);
        }
        if (ledOn)
        {
            auto red = juce::Colour (0xffff2a1f);
            g.setGradientFill (juce::ColourGradient (red.withAlpha (0.55f), led.x, led.y, red.withAlpha (0.0f), led.x + ledR * 5.0f, led.y, true));
            g.fillEllipse (juce::Rectangle<float> (ledR * 10.0f, ledR * 10.0f).withCentre (led));
            g.setColour (red.brighter (0.3f));
            g.fillEllipse (juce::Rectangle<float> (ledR * 2.0f, ledR * 2.0f * art::squash).withCentre (led));
            g.setColour (juce::Colours::white.withAlpha (0.8f));
            g.fillEllipse (juce::Rectangle<float> (ledR * 0.8f, ledR * 0.6f).withCentre (led.translated (-ledR * 0.25f, -ledR * 0.25f)));
        }
    }

    void mouseEnter (const juce::MouseEvent&) override { hover = true; repaint(); }
    void mouseExit (const juce::MouseEvent&) override { hover = false; repaint(); }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (! e.mouseWasDraggedSinceMouseDown() && onOpen) onOpen();
    }

    const PedalSpec spec;

private:
    const stageart::BoardPedal geom;
    std::vector<std::unique_ptr<PointerKnob>> knobs;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>> attachments;
    juce::Rectangle<float> pedalRect;
    juce::Point<float> led;
    float ledR = 2.0f;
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
        panel.onClose = [this] { repaint(); };
        addChildComponent (panel);
    }

    void setup (juce::AudioProcessorValueTreeState& state, std::vector<PedalSpec> specs, Hooks h, Hero hero, juce::Component* accessoryComponent = nullptr)
    {
        apvts = &state;
        hooks = std::move (h);
        heroImage = blobImage (hero == Hero::piano ? stageart::hero_piano : hero == Hero::synth ? stageart::hero_synth : stageart::hero_orchestra);
        board = hero == Hero::piano ? &stageart::boardKeys : hero == Hero::synth ? &stageart::boardSynth : &stageart::boardOrchestra;
        boardImage = blobImage (*board->image);
        pedals.clear();
        for (size_t i = 0; i < specs.size() && (int) i < board->count; ++i)
        {
            auto p = std::make_unique<Pedal> (state, specs[i], hooks, board->pedals[i]);
            auto* raw = p.get();
            p->onOpen = [this, raw] { panel.setBounds (getLocalBounds()); panel.open (*apvts, raw->spec, hooks); };
            addAndMakeVisible (*p);
            pedals.push_back (std::move (p));
        }
        accessory = accessoryComponent;
        if (accessory != nullptr)
            addAndMakeVisible (accessory);
        panel.toFront (false);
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
            auto stageColour = board != nullptr ? juce::Colour (board->background) : juce::Colour (0xff121315);
            bg.setColour (stageColour);
            bg.fillRect (r);

            // the stage: the render fills the hero area (cropped to cover) and fades into the floor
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
                auto p0 = toStart ? band.getTopLeft() : (horizontal ? band.getTopRight() : band.getBottomLeft());
                auto p1 = toStart ? (horizontal ? band.getTopRight() : band.getBottomLeft()) : band.getTopLeft();
                bg.setGradientFill (juce::ColourGradient (stageColour, p0, stageColour.withAlpha (0.0f), p1, false));
                bg.fillRect (band);
            };
            auto fw = juce::jmin (140.0f, h.getWidth() * 0.12f);
            fade (h.withWidth (fw), true, true);
            fade (h.withLeft (h.getRight() - fw), true, false);
            fade (h.withTop (h.getBottom() - h.getHeight() * 0.30f), false, false);
            fade (h.withHeight (20.0f), false, true);

            // the pedalboard render, fading into the floor at its edges
            if (boardImage.isValid() && ! boardRect.isEmpty())
            {
                bg.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
                bg.drawImage (boardImage, boardRect, juce::RectanglePlacement::stretchToFit);
                auto bw = juce::jmin (40.0f, boardRect.getWidth() * 0.03f);
                fade (boardRect.withWidth (bw), true, true);
                fade (boardRect.withLeft (boardRect.getRight() - bw), true, false);
                fade (boardRect.withHeight (juce::jmin (16.0f, boardRect.getHeight() * 0.1f)), false, true);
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
        auto aspect = board != nullptr ? board->aspect : 0.24f;
        auto boardW = juce::jmin (r.getWidth(), r.getHeight() * (compact ? 0.58f : 0.50f) / aspect);
        auto boardH = boardW * aspect;
        auto bottom = r.removeFromBottom (boardH);
        boardRect = bottom.withSizeKeepingCentre (boardW, boardH);
        if (accessory != nullptr)
        {
            auto acc = r.removeFromBottom (compact ? 44.0f : 54.0f);
            accessory->setBounds (acc.reduced (compact ? 6.0f : 12.0f, 6.0f).toNearestInt());
        }
        heroArea = r;
        for (auto& p : pedals)
            p->place (boardRect);
        if (panel.isVisible()) panel.setBounds (getLocalBounds());
        cached.invalidate();
    }

private:
    juce::AudioProcessorValueTreeState* apvts = nullptr;
    Hooks hooks;
    const stageart::Board* board = nullptr;
    juce::Image heroImage, boardImage;
    std::vector<std::unique_ptr<Pedal>> pedals;
    juce::Component* accessory = nullptr;
    PedalPanel panel;
    hw::CachedBackground cached;
    juce::Rectangle<float> heroArea, boardRect;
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
