#pragma once
#include "HardwareLook.h"
#include "StageArt.h"
#include <bitset>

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
// A live knob on the rendered pedalboard: the knob itself is in the render, this paints only the line printed on
// its top, foreshortened like the render (squash) and dark on light knob tops.
struct PointerKnob : public Knob
{
    float topRadius = 6.0f, squash = 0.8f;
    bool dark = false;

    void paint (juce::Graphics& g) override
    {
        auto c = getLocalBounds().toFloat().getCentre();
        auto rp = getRotaryParameters();
        auto pos = (float) valueToProportionOfLength (getValue());
        auto a = rp.startAngleRadians + pos * (rp.endAngleRadians - rp.startAngleRadians);
        auto on = [&] (float r) { return juce::Point<float> (c.x + r * std::sin (a), c.y - r * std::cos (a) * squash); };
        juce::Path line;
        line.startNewSubPath (on (topRadius * 0.15f));
        line.lineTo (on (topRadius * 0.9f));
        juce::PathStrokeType stroke (juce::jmax (1.1f, topRadius * 0.14f), juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
        g.setColour (dark ? juce::Colours::white.withAlpha (0.12f) : juce::Colours::black.withAlpha (0.35f));
        g.strokePath (line, stroke, juce::AffineTransform::translation (0.0f, 0.6f));
        g.setColour (dark ? juce::Colour (0xe8141414) : juce::Colour (0xf0ecebe4));
        g.strokePath (line, stroke);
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
        ledR = juce::jmax (1.4f, board.getWidth() * 0.0017f);
        for (size_t i = 0; i < knobs.size(); ++i)
        {
            auto r = geom.kr[i] * board.getWidth();
            knobs[i]->topRadius = r;
            knobs[i]->squash = geom.squash;
            knobs[i]->dark = geom.kdark[i];
            knobs[i]->setBounds (juce::Rectangle<float> (r * 3.0f, r * 3.0f).withCentre (at (geom.kx[i], geom.ky[i]) - origin).toNearestInt());
        }
    }

    void paint (juce::Graphics& g) override
    {
        if (hover)
        {
            // like a torch pointed at it: a soft warm pool of light, no outline
            auto c = pedalRect.getCentre();
            auto warm = juce::Colour (0xffffe6c4);
            g.setGradientFill (juce::ColourGradient (warm.withAlpha (0.10f), c.x, c.y, warm.withAlpha (0.0f), c.x + pedalRect.getWidth() * 0.75f, c.y, true));
            g.fillEllipse (pedalRect.expanded (pedalRect.getWidth() * 0.15f, 0.0f));
        }
        if (ledOn)
        {
            auto red = juce::Colour (0xffff2a1f);
            g.setGradientFill (juce::ColourGradient (red.withAlpha (0.55f), led.x, led.y, red.withAlpha (0.0f), led.x + ledR * 5.0f, led.y, true));
            g.fillEllipse (juce::Rectangle<float> (ledR * 10.0f, ledR * 10.0f).withCentre (led));
            g.setColour (red.brighter (0.3f));
            g.fillEllipse (juce::Rectangle<float> (ledR * 2.0f, ledR * 2.0f * geom.squash).withCentre (led));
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

    void open (juce::AudioProcessorValueTreeState& apvts, const PedalSpec& s, const Hooks& hooks, juce::Image pedalPicture)
    {
        spec = s;
        picture = pedalPicture;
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
        auto aspect = picture.isValid() ? (float) picture.getWidth() / (float) picture.getHeight() : 0.7f;
        auto icon = head.reduced (14.0f, 6.0f).removeFromLeft ((head.getHeight() - 12.0f) * aspect);
        if (picture.isValid())
        {
            juce::Graphics::ScopedSaveState ss (g);
            juce::Path clip;
            clip.addRoundedRectangle (icon, 4.0f);
            g.reduceClipRegion (clip);
            g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
            g.drawImage (picture, icon, juce::RectanglePlacement::centred);
        }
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
    juce::Image picture;   // the pedal, cut out of the board render
    std::vector<std::unique_ptr<Item>> items;
    std::vector<GroupArea> groupAreas;
    juce::TextButton done { "DONE" };
    juce::Rectangle<float> card;
    juce::Colour accent;
    float headH = 76.0f;
    bool compact = false;
};

//==============================================================================
// Something alive on the stage render: the piano's keys, the synth's waveform, the orchestra's sections.
// The StageView ticks it 30 times a second and repaints the stage when tick() says so.
struct LiveLayer
{
    virtual ~LiveLayer() = default;
    virtual bool tick() = 0;
    // imageToScreen maps hero-image pixels onto the screen; fades() re-applies the stage's edge fades inside the
    // current clip, so whatever is drawn melts into the stage like the render underneath.
    virtual void paint (juce::Graphics&, const juce::AffineTransform& imageToScreen, juce::Rectangle<float> hero,
                        const std::function<void (juce::Graphics&)>& fades) = 0;
};

// The grand piano plays: a held key shows its pressed render (front dipped ~15 mm) and its damper lifted.
class PianoLayer : public LiveLayer
{
public:
    explicit PianoLayer (juce::MidiKeyboardState& s) : state (s)
    {
        base = blobImage (stageart::hero_piano);
        whiteDown = blobImage (stageart::hero_piano_wdown);
        blackDown = blobImage (stageart::hero_piano_bdown);
    }

    bool tick() override
    {
        std::bitset<88> now;
        for (int k = 0; k < 88; ++k)
            now[(size_t) k] = state.isNoteOnForChannels (0xffff, 21 + k);
        if (now == shown) return false;
        shown = now;
        return true;
    }

    void paint (juce::Graphics& g, const juce::AffineTransform& t, juce::Rectangle<float>, const std::function<void (juce::Graphics&)>& fades) override
    {
        if (shown.none() || ! base.isValid()) return;
        auto W = (float) base.getWidth(), H = (float) base.getHeight();
        auto outline = [&] (const float* pts, int n)
        {
            juce::Path p;
            for (int i = 0; i < n; ++i)
            {
                auto pt = juce::Point<float> (pts[2 * i] * W, pts[2 * i + 1] * H).transformedBy (t);
                if (i == 0) p.startNewSubPath (pt); else p.lineTo (pt);
            }
            p.closeSubPath();
            return p;
        };
        auto crop = juce::Rectangle<float> (stageart::pianoDown[0] * W, stageart::pianoDown[1] * H,
                                            (stageart::pianoDown[2] - stageart::pianoDown[0]) * W, (stageart::pianoDown[3] - stageart::pianoDown[1]) * H);
        auto drawPressed = [&] (const juce::Image& img, const juce::Path& clip)
        {
            juce::Graphics::ScopedSaveState s (g);
            g.reduceClipRegion (clip);
            g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
            g.drawImageTransformed (img, juce::AffineTransform::scale (crop.getWidth() / (float) img.getWidth(), crop.getHeight() / (float) img.getHeight())
                                             .translated (crop.getX(), crop.getY()).followedBy (t));
            fades (g);
        };
        // white keys first, black keys over them (they sit on top)
        for (int pass = 0; pass < 2; ++pass)
            for (int k = 0; k < 88; ++k)
            {
                auto& key = stageart::pianoKeys[k];
                if (! shown[(size_t) k] || key.black != (pass == 1)) continue;
                auto& img = key.black ? blackDown : whiteDown;
                drawPressed (img, outline (key.pts, key.n));
                if (key.dn > 0)
                    drawPressed (img, outline (key.dpts, key.dn));
            }
    }

private:
    juce::MidiKeyboardState& state;
    juce::Image base, whiteDown, blackDown;
    std::bitset<88> shown;
};

// The synth's live waveform as a ribbon of light across the empty stage, lighting the haze and the floor.
class ScopeLayer : public LiveLayer
{
public:
    ScopeLayer (std::function<void (float*)> copyScope, int scopeSize, juce::Colour a, juce::Colour b)
        : copy (std::move (copyScope)), raw ((size_t) scopeSize), colourA (a), colourB (b) {}

    bool tick() override
    {
        copy (raw.data());
        auto n = (int) raw.size();
        // a rising zero crossing in the first half keeps the trace standing still
        int start = 0;
        for (int i = 1; i < n / 2; ++i)
            if (raw[(size_t) i - 1] < 0.0f && raw[(size_t) i] >= 0.0f) { start = i; break; }
        float sum = 0.0f;
        for (int i = 0; i < points; ++i)
        {
            auto v = raw[(size_t) juce::jmin (n - 1, start + i * (n / 2) / points)];
            sum += v * v;
            trace[(size_t) i] += (v - trace[(size_t) i]) * 0.6f;
        }
        auto rms = std::sqrt (sum / (float) points);
        level = juce::jmax (rms, level * 0.9f);
        float top = 0.0f;
        for (auto v : trace) top = juce::jmax (top, std::abs (v));
        peakHold = juce::jmax (top, peakHold * 0.97f);
        ++frame;
        return true;
    }

    void paint (juce::Graphics& g, const juce::AffineTransform&, juce::Rectangle<float> hero, const std::function<void (juce::Graphics&)>&) override
    {
        auto band = hero.withSizeKeepingCentre (hero.getWidth() * 0.74f, hero.getHeight() * 0.62f).translated (0.0f, hero.getHeight() * 0.02f);
        auto mid = band.getCentreY();
        auto amp = band.getHeight() * 0.42f;
        auto glow = juce::jlimit (0.0f, 1.0f, level * 5.0f);
        auto breathe = 0.5f + 0.5f * std::sin ((float) frame * 0.07f);

        // the light it throws: a soft pool on the stage behind and below the ribbon
        auto pool = band.withSizeKeepingCentre (band.getWidth() * 1.1f, band.getHeight() * 1.4f);
        g.setGradientFill (juce::ColourGradient (colourA.interpolatedWith (colourB, 0.5f).withAlpha (0.06f + 0.22f * glow), pool.getCentreX(), mid,
                                                 juce::Colours::transparentBlack, pool.getCentreX(), pool.getY(), true));
        g.fillEllipse (pool);

        auto path = [&] (float yScale, float yOffset)
        {
            juce::Path p;
            for (int i = 0; i < points; ++i)
            {
                auto u = (float) i / (float) (points - 1);
                auto window = std::pow (juce::jmax (0.0f, std::sin (u * juce::MathConstants<float>::pi)), 1.5f);   // pinned flat at both ends (sin(pi) dips below 0)
                auto gain = 0.85f / juce::jmax (0.08f, peakHold);   // soft or loud, the wave fills the ribbon
                auto y = mid + yOffset - juce::jlimit (-1.0f, 1.0f, trace[(size_t) i] * gain) * amp * window * yScale;
                auto x = band.getX() + u * band.getWidth();
                if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
            }
            return p;
        };
        auto colours = [&] (float alpha)
        {
            juce::ColourGradient cg (colourA.withAlpha (0.0f), band.getX(), mid, colourA.withAlpha (0.0f), band.getRight(), mid, false);
            cg.addColour (0.12, colourA.withAlpha (alpha));
            cg.addColour (0.5, colourB.withAlpha (alpha));
            cg.addColour (0.88, colourA.withAlpha (alpha));
            return cg;
        };
        auto stroke = [&] (const juce::Path& p, float width, float alpha)
        {
            g.setGradientFill (colours (alpha));
            g.strokePath (p, juce::PathStrokeType (width, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        };

        // reflection in the floor, then the ribbon: wide soft glow, a tighter glow, the bright core
        auto reflection = path (-0.55f, band.getHeight() * 0.62f);
        stroke (reflection, 6.0f, 0.05f + 0.05f * glow);
        stroke (reflection, 1.5f, 0.10f + 0.12f * glow);
        auto ribbon = path (1.0f, 0.0f);
        stroke (ribbon, 22.0f, 0.035f + 0.05f * glow + 0.01f * breathe);
        stroke (ribbon, 9.0f, 0.08f + 0.14f * glow);
        stroke (ribbon, 3.2f, 0.45f + 0.35f * glow);
        g.setGradientFill (colours (0.55f + 0.45f * glow));
        juce::ColourGradient core (juce::Colours::white.withAlpha (0.0f), band.getX(), mid, juce::Colours::white.withAlpha (0.0f), band.getRight(), mid, false);
        core.addColour (0.15, juce::Colours::white.withAlpha (0.35f + 0.5f * glow));
        core.addColour (0.85, juce::Colours::white.withAlpha (0.35f + 0.5f * glow));
        g.setGradientFill (core);
        g.strokePath (ribbon, juce::PathStrokeType (1.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

private:
    static constexpr int points = 220;
    std::function<void (float*)> copy;
    std::vector<float> raw;
    std::array<float, points> trace {};
    juce::Colour colourA, colourB;
    float level = 0.0f, peakHold = 0.0f;
    int frame = 0;
};

// The orchestra plays itself: a section that's sounding comes up under its own spot and moves (bows, slides,
// mallets, the cymbal), fading back to the resting stage as it stops.
class OrchestraLayer : public LiveLayer
{
public:
    explicit OrchestraLayer (std::function<float (int section)> takePeak) : peak (std::move (takePeak)) {}

    bool tick() override
    {
        bool any = false;
        for (int i = 0; i < 5; ++i)
        {
            auto& s = secs[(size_t) i];
            auto& spec = stageart::orchSections[i];
            auto pk = peak (i);
            auto target = juce::jlimit (0.0f, 1.0f, pk * 6.0f);
            auto before = s.env;
            s.env = target > s.env ? s.env + (target - s.env) * 0.5f : s.env * 0.93f;
            if (s.env < 0.004f) s.env = 0.0f;
            auto changed = std::abs (s.env - before) > 0.002f;
            if (spec.strike)
            {
                // a new hit restarts the stroke; it plays through once and holds the last frame
                if (pk > s.last * 1.6f + 0.02f) { s.frame = 0; s.ticks = 0; changed = true; }
                if (s.frame < spec.frames - 1 && ++s.ticks % 2 == 0) { ++s.frame; changed = true; }
            }
            else if (s.env > 0.0f && ++s.ticks % 3 == 0)
            {
                s.frame = (s.frame + 1) % spec.frames;
                changed = true;
            }
            s.last = juce::jmax (pk, s.last * 0.8f);
            any = any || changed;
        }
        return any;
    }

    void paint (juce::Graphics& g, const juce::AffineTransform& t, juce::Rectangle<float> hero, const std::function<void (juce::Graphics&)>& fades) override
    {
        auto base = blobImage (stageart::hero_orchestra);
        auto W = (float) base.getWidth(), H = (float) base.getHeight();
        auto scale = g.getInternalContext().getPhysicalPixelScaleFactor();
        for (int i = 0; i < 5; ++i)
        {
            auto& s = secs[(size_t) i];
            if (s.env <= 0.0f) continue;
            auto& spec = stageart::orchSections[i];
            auto& img = frameImage (i, s.frame);
            auto dest = juce::Rectangle<float> (spec.l * W, spec.t * H, (spec.r - spec.l) * W, (spec.b - spec.t) * H);
            auto screen = dest.transformedBy (t);
            auto box = screen.getSmallestIntegerContainer().getIntersection (hero.getSmallestIntegerContainer());
            if (box.isEmpty()) continue;

            // On its own layer: the lit frame, faded into the stage exactly like the render under it, then feathered
            // at the edges and faded in by how loud the section is. (Fading after blending would darken the stage twice.)
            juce::Image layer (juce::Image::ARGB, juce::jmax (1, juce::roundToInt ((float) box.getWidth() * scale)),
                               juce::jmax (1, juce::roundToInt ((float) box.getHeight() * scale)), true, juce::SoftwareImageType());
            {
                juce::Graphics lg (layer);
                lg.addTransform (juce::AffineTransform::translation ((float) -box.getX(), (float) -box.getY()).scaled (scale));
                lg.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
                lg.drawImageTransformed (img, juce::AffineTransform::scale (dest.getWidth() / (float) img.getWidth(), dest.getHeight() / (float) img.getHeight())
                                                  .translated (dest.getX(), dest.getY()).followedBy (t));
                fades (lg);
            }
            {
                juce::Image::BitmapData bd (layer, juce::Image::BitmapData::readWrite);   // written back as it goes out of scope
                auto fx = juce::jmax (1.0f, screen.getWidth() * 0.2f), fy = juce::jmax (1.0f, screen.getHeight() * 0.2f);
                auto smooth = [] (float a) { a = juce::jlimit (0.0f, 1.0f, a); return a * a * (3.0f - 2.0f * a); };
                for (int y = 0; y < bd.height; ++y)
                {
                    auto py = (float) box.getY() + ((float) y + 0.5f) / scale - screen.getY();
                    auto ay = smooth (juce::jmin (py, screen.getHeight() - py) / fy) * s.env;
                    for (int x = 0; x < bd.width; ++x)
                    {
                        auto px = (float) box.getX() + ((float) x + 0.5f) / scale - screen.getX();
                        auto a = ay * smooth (juce::jmin (px, screen.getWidth() - px) / fx);
                        if (a < 0.999f)
                            reinterpret_cast<juce::PixelARGB*> (bd.getPixelPointer (x, y))->multiplyAlpha (a);
                    }
                }
            }
            g.drawImage (layer, box.toFloat());
        }
    }

private:
    struct Section { float env = 0.0f, last = 0.0f; int frame = 0, ticks = 0; };

    const juce::Image& frameImage (int section, int frame)
    {
        auto& slot = frames[(size_t) section][(size_t) frame];
        if (slot.isNull())
            slot = blobImage (*stageart::orchSections[section].images[frame]);
        return slot;
    }

    std::function<float (int)> peak;
    std::array<Section, 5> secs;
    std::array<std::array<juce::Image, 8>, 5> frames;
};

//==============================================================================
class StageView : public juce::Component, private juce::Timer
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
        // the synth leaves the stage: its STAGE view is the empty stage with the live waveform in the middle
        heroImage = blobImage (hero == Hero::piano ? stageart::hero_piano : hero == Hero::synth ? stageart::hero_synth_stage : stageart::hero_orchestra);
        board = hero == Hero::piano ? &stageart::boardKeys : hero == Hero::synth ? &stageart::boardSynth : &stageart::boardOrchestra;
        boardImage = blobImage (*board->image);
        pedals.clear();
        for (size_t i = 0; i < specs.size() && (int) i < board->count; ++i)
        {
            auto p = std::make_unique<Pedal> (state, specs[i], hooks, board->pedals[i]);
            auto* raw = p.get();
            auto* geom = &board->pedals[i];
            p->onOpen = [this, raw, geom]
            {
                auto iw = (float) boardImage.getWidth(), ih = (float) boardImage.getHeight();
                auto crop = juce::Rectangle<float> (geom->l * iw, geom->t * ih, (geom->r - geom->l) * iw, (geom->b - geom->t) * ih)
                                .expanded (iw * 0.004f).toNearestInt().getIntersection (boardImage.getBounds());
                panel.setBounds (getLocalBounds());
                panel.open (*apvts, raw->spec, hooks, boardImage.getClippedImage (crop));
            };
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

    // Opens the pedal with this title, as if it was tapped (used by WSRender --promo).
    bool openPedal (const juce::String& pedalTitle)
    {
        for (auto& p : pedals)
            if (p->spec.title == pedalTitle && p->onOpen) { p->onOpen(); return true; }
        return false;
    }

    // Makes the stage render come alive (see LiveLayer).
    void setLive (std::unique_ptr<LiveLayer> layer)
    {
        live = std::move (layer);
        if (live != nullptr) startTimerHz (30); else stopTimer();
    }

    void paint (juce::Graphics& g) override
    {
        cached.draw (g, getLocalBounds(), [this] (juce::Graphics& bg, juce::Rectangle<float> r)
        {
            bg.setColour (stageColour());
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
            drawHeroFades (bg);
            auto fade = [&] (juce::Rectangle<float> band, bool horizontal, bool toStart) { fadeBand (bg, band, horizontal, toStart); };

            // the pedalboard render, fading into the floor at its edges
            if (boardImage.isValid() && ! boardRect.isEmpty())
            {
                bg.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
                bg.drawImage (boardImage, boardRect, juce::RectanglePlacement::stretchToFit);
                // the floor in the render melts into the stage: a deep fade at the top, softer at the sides
                auto bw = juce::jmin (70.0f, boardRect.getWidth() * 0.05f);
                fade (boardRect.withWidth (bw), true, true);
                fade (boardRect.withLeft (boardRect.getRight() - bw), true, false);
                fade (boardRect.withHeight (boardRect.getHeight() * 0.2f), false, true);
                fade (boardRect.withHeight (boardRect.getHeight() * 0.1f), false, true);
            }
            juce::ignoreUnused (r);
        });

        // whatever is alive on the stage, inside the stage area
        if (live != nullptr && heroImage.isValid())
        {
            juce::Graphics::ScopedSaveState s (g);
            g.reduceClipRegion (heroArea.toNearestInt());
            auto toScreen = juce::RectanglePlacement (juce::RectanglePlacement::centred | juce::RectanglePlacement::fillDestination)
                                .getTransformToFit (heroImage.getBounds().toFloat(), heroArea);
            live->paint (g, toScreen, heroArea, [this] (juce::Graphics& gg) { drawHeroFades (gg); });
        }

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
    juce::Colour stageColour() const { return board != nullptr ? juce::Colour (board->background) : juce::Colour (0xff121315); }

    void fadeBand (juce::Graphics& g, juce::Rectangle<float> band, bool horizontal, bool toStart) const
    {
        auto c = stageColour();
        auto p0 = toStart ? band.getTopLeft() : (horizontal ? band.getTopRight() : band.getBottomLeft());
        auto p1 = toStart ? (horizontal ? band.getTopRight() : band.getBottomLeft()) : band.getTopLeft();
        g.setGradientFill (juce::ColourGradient (c, p0, c.withAlpha (0.0f), p1, false));
        g.fillRect (band);
    }

    // The stage render melts into the stage colour at its edges.
    void drawHeroFades (juce::Graphics& g) const
    {
        auto h = heroArea;
        auto fw = juce::jmin (140.0f, h.getWidth() * 0.12f);
        fadeBand (g, h.withWidth (fw), true, true);
        fadeBand (g, h.withLeft (h.getRight() - fw), true, false);
        fadeBand (g, h.withTop (h.getBottom() - h.getHeight() * 0.30f), false, false);
        fadeBand (g, h.withHeight (20.0f), false, true);
        g.setColour (stageColour());   // no hairline where the stage render ends
        g.fillRect (h.withTop (h.getBottom() - 2.0f).withHeight (4.0f));
    }

    void timerCallback() override
    {
        if (live != nullptr && isVisible() && live->tick())   // not isShowing(): offscreen snapshots tick too
            repaint (heroArea.toNearestInt());
    }

    juce::AudioProcessorValueTreeState* apvts = nullptr;
    std::unique_ptr<LiveLayer> live;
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
