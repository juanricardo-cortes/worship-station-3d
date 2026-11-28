#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <map>
#include "RenderedArt.h"
#include "StageArt.h"
#include "UiFonts.h"

// Shared "modern premium hardware" look: ray-traced machined knobs and fader caps (art/render_art.py),
// soft light rings, anodized graphite panels, glass OLED displays and backlit keys. Used by Worship Keys,
// Anthem Synth and Worship Station; each passes its own accent colour.
namespace hw
{
enum class KnobStyle { black, aluminium, brass };

inline juce::Colour mix (juce::Colour a, juce::Colour b, float t) { return a.interpolatedWith (b, t); }

namespace tone
{
const juce::Colour graphite { 0xff1a1c20 };
const juce::Colour panel { 0xff212429 };
const juce::Colour glass { 0xff050607 };
const juce::Colour label { 0xffd9dce2 };
const juce::Colour faint { 0xff7c818c };
}

//==============================================================================
// Typography: Inter, embedded (UiFonts.h). Bold requests get SemiBold, the rest Medium.
inline juce::Typeface::Ptr uiTypeface (bool bold)
{
    static auto medium = juce::Typeface::createSystemTypefaceFor (uifonts::interMedium, uifonts::interMediumSize);
    static auto semi = juce::Typeface::createSystemTypefaceFor (uifonts::interSemiBold, uifonts::interSemiBoldSize);
    return bold ? semi : medium;
}

inline juce::Font uiFont (float size, bool bold = false, float tracking = 0.0f)
{
    return juce::Font (juce::FontOptions (uiTypeface (bold)).withHeight (size)).withExtraKerningFactor (tracking);
}

//==============================================================================
// Fine grain to break up flat colour fills (bead-blasted anodizing).
inline const juce::Image& noiseTile()
{
    static juce::Image img = []
    {
        juce::Image im (juce::Image::ARGB, 128, 128, true);
        juce::Random rng (1234);
        for (int y = 0; y < 128; ++y)
            for (int x = 0; x < 128; ++x)
            {
                auto v = (juce::uint8) rng.nextInt (256);
                im.setPixelAt (x, y, juce::Colour (v, v, v, (juce::uint8) 9));
            }
        return im;
    }();
    return img;
}

inline void addGrain (juce::Graphics& g, juce::Rectangle<float> r, float opacity = 1.0f)
{
    juce::Graphics::ScopedSaveState s (g);
    g.reduceClipRegion (r.toNearestInt());
    g.setTiledImageFill (noiseTile(), 0, 0, opacity);
    g.fillRect (r);
}

// Very fine horizontal brushing.
inline void addBrushing (juce::Graphics& g, juce::Rectangle<float> r, float strength = 0.05f)
{
    juce::Random rng (99);
    for (float y = r.getY(); y < r.getBottom(); y += 1.0f)
    {
        auto a = rng.nextFloat() * strength;
        g.setColour ((rng.nextBool() ? juce::Colours::white : juce::Colours::black).withAlpha (a));
        g.fillRect (r.getX(), y, r.getWidth(), 1.0f);
    }
}

// Anodized chassis: soft studio light from above, falling off to the edges, with bead-blast grain.
inline void drawChassis (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour base, bool brushed = false)
{
    g.setGradientFill (juce::ColourGradient (base.brighter (0.10f), r.getX(), r.getY(), base.darker (0.35f), r.getX(), r.getBottom(), false));
    g.fillRect (r);
    g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.045f), r.getCentreX(), r.getY(),
                                             juce::Colours::transparentWhite, r.getCentreX(), r.getY() + juce::jmax (r.getWidth(), r.getHeight()) * 0.7f, true));
    g.fillRect (r);
    if (brushed) addBrushing (g, r, 0.02f);
    addGrain (g, r);
}

// Side extrusions (used where the classic look had wood cheeks): a rounded anodized profile.
inline void drawWood (juce::Graphics& g, juce::Rectangle<float> r, bool vertical = false)
{
    juce::ColourGradient grad (juce::Colour (0xff0b0c0e), r.getX(), r.getY(), juce::Colour (0xff0b0c0e),
                               vertical ? r.getRight() : r.getX(), vertical ? r.getY() : r.getBottom(), false);
    grad.addColour (0.18, juce::Colour (0xff2c2f35));
    grad.addColour (0.32, juce::Colour (0xff3a3e45));
    grad.addColour (0.55, juce::Colour (0xff1d1f23));
    g.setGradientFill (grad);
    g.fillRect (r);
    addGrain (g, r, 0.8f);
}

// Hex socket cap screw, black oxide.
inline void drawScrew (juce::Graphics& g, juce::Point<float> c, float rad, float angle = 0.6f)
{
    g.setColour (juce::Colours::black.withAlpha (0.5f));
    g.fillEllipse (juce::Rectangle<float> (rad * 2.4f, rad * 2.4f).withCentre (c.translated (0.3f, rad * 0.3f)));
    auto head = juce::Rectangle<float> (rad * 2, rad * 2).withCentre (c);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff4a4d54), head.getX(), head.getY(), juce::Colour (0xff121316), head.getRight(), head.getBottom(), false));
    g.fillEllipse (head);
    juce::Path hex;
    for (int i = 0; i < 6; ++i)
    {
        auto p = c.getPointOnCircumference (rad * 0.48f, angle + juce::MathConstants<float>::twoPi * (float) i / 6.0f);
        if (i == 0) hex.startNewSubPath (p); else hex.lineTo (p);
    }
    hex.closeSubPath();
    g.setColour (juce::Colour (0xff050506));
    g.fillPath (hex);
}

// Section panel: a slightly raised anodized plate with a diamond-cut top edge and a small lit title.
inline void drawPlate (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour base, juce::Colour titleColour,
                       const juce::String& title = {}, float corner = 6.0f, bool /*screws*/ = true)
{
    corner = juce::jmin (corner + 2.0f, 10.0f);
    for (int i = 6; i >= 1; --i)
    {
        g.setColour (juce::Colours::black.withAlpha (0.05f));
        g.fillRoundedRectangle (r.translated (0, (float) i * 0.9f).expanded ((float) i * 0.7f), corner + (float) i);
    }
    g.setGradientFill (juce::ColourGradient (base.brighter (0.07f), r.getX(), r.getY(), base.darker (0.18f), r.getX(), r.getBottom(), false));
    g.fillRoundedRectangle (r, corner);
    addGrain (g, r.reduced (corner * 0.5f), 0.7f);

    // diamond-cut chamfer: bright along the top, fading down the sides
    juce::Path edge;
    edge.addRoundedRectangle (r.reduced (0.75f), corner);
    g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.20f), r.getX(), r.getY(),
                                             juce::Colours::white.withAlpha (0.0f), r.getX(), r.getY() + juce::jmin (40.0f, r.getHeight() * 0.5f), false));
    g.strokePath (edge, juce::PathStrokeType (1.0f));
    g.setColour (juce::Colours::black.withAlpha (0.65f));
    g.drawRoundedRectangle (r.expanded (0.5f), corner + 0.5f, 1.0f);

    if (title.isNotEmpty())
    {
        auto font = uiFont (10.5f, true, 0.16f);
        g.setFont (font);
        auto tx = r.getX() + 22.0f, ty = r.getY() + 5.0f;
        auto tw = juce::GlyphArrangement::getStringWidth (font, title);
        // a small status light in the section colour
        auto dot = juce::Point<float> (r.getX() + 13.0f, ty + 8.5f);
        g.setGradientFill (juce::ColourGradient (titleColour.withAlpha (0.55f), dot.x, dot.y, titleColour.withAlpha (0.0f), dot.x + 7.0f, dot.y, true));
        g.fillEllipse (juce::Rectangle<float> (14.0f, 14.0f).withCentre (dot));
        g.setColour (titleColour.brighter (0.4f));
        g.fillEllipse (juce::Rectangle<float> (4.0f, 4.0f).withCentre (dot));
        g.setColour (tone::label.withAlpha (0.92f));
        g.drawText (title, juce::Rectangle<float> (tx, ty, tw + 6, 17), juce::Justification::centredLeft);
        auto lineX = tx + tw + 12, lineEnd = r.getRight() - 12.0f;
        if (lineEnd > lineX)
        {
            g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.10f), lineX, 0, juce::Colours::white.withAlpha (0.0f), lineEnd, 0, false));
            g.fillRect (lineX, ty + 8.5f, lineEnd - lineX, 1.0f);
        }
    }
}

// A recessed, machined window (scope / meter / keyboard bed).
inline void drawInset (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour fill, float corner = 4.0f)
{
    g.setColour (juce::Colours::white.withAlpha (0.07f));
    g.fillRoundedRectangle (r.translated (0, 1.0f).expanded (0.5f), corner + 0.5f);
    g.setColour (fill);
    g.fillRoundedRectangle (r, corner);
    g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.7f), r.getX(), r.getY(), juce::Colours::transparentBlack,
                                             r.getX(), r.getY() + juce::jmin (12.0f, r.getHeight() * 0.45f), false));
    g.fillRoundedRectangle (r, corner);
    g.setColour (juce::Colours::black.withAlpha (0.8f));
    g.drawRoundedRectangle (r.reduced (0.5f), corner, 1.0f);
}

// Reflection across a glass surface: a soft diagonal sheen plus a bright top edge.
inline void drawGlass (juce::Graphics& g, juce::Rectangle<float> r, float corner = 4.0f)
{
    juce::Graphics::ScopedSaveState s (g);
    juce::Path clip;
    clip.addRoundedRectangle (r, corner);
    g.reduceClipRegion (clip);
    g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.06f), r.getX(), r.getY(), juce::Colours::white.withAlpha (0.0f),
                                             r.getX(), r.getY() + r.getHeight() * 0.55f, false));
    g.fillRect (r.withHeight (r.getHeight() * 0.55f));
    g.setColour (juce::Colours::white.withAlpha (0.10f));
    g.fillRect (r.getX() + corner, r.getY() + 0.5f, r.getWidth() - 2 * corner, 0.8f);
}

// Glass OLED display (preset boxes / dropdowns): a thin metal bezel around deep black glass.
inline void drawLCD (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour tint, bool enabled = true)
{
    auto corner = juce::jmin (6.0f, r.getHeight() * 0.25f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff4a4e55), r.getX(), r.getY(), juce::Colour (0xff101114), r.getX(), r.getBottom(), false));
    g.fillRoundedRectangle (r, corner);
    auto screen = r.reduced (1.5f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff020303), screen.getX(), screen.getY(), juce::Colour (0xff0a0c0e), screen.getX(), screen.getBottom(), false));
    g.fillRoundedRectangle (screen, corner - 1.0f);
    // the faint glow of the lit pixels behind the glass
    g.setGradientFill (juce::ColourGradient (tint.withAlpha (0.0f), screen.getX(), screen.getY(), tint.withAlpha (0.07f),
                                             screen.getX(), screen.getBottom(), false));
    g.fillRoundedRectangle (screen, corner - 1.0f);
    drawGlass (g, screen, corner - 1.0f);
    if (! enabled)
    {
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.fillRoundedRectangle (r, corner);
    }
}

inline void drawArrow (juce::Graphics& g, float cx, float cy, juce::Colour c)
{
    juce::Path chevron;
    chevron.startNewSubPath (cx - 4.0f, cy - 2.0f);
    chevron.lineTo (cx, cy + 2.0f);
    chevron.lineTo (cx + 4.0f, cy - 2.0f);
    g.setColour (c.withAlpha (0.3f));
    g.strokePath (chevron, juce::PathStrokeType (3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (c);
    g.strokePath (chevron, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

inline void drawLed (juce::Graphics& g, juce::Point<float> c, float rad, juce::Colour colour, float level)
{
    if (level > 0.01f)
    {
        g.setGradientFill (juce::ColourGradient (colour.withAlpha (0.5f * level), c.x, c.y, colour.withAlpha (0.0f), c.x + rad * 3.5f, c.y, true));
        g.fillEllipse (juce::Rectangle<float> (rad * 7.0f, rad * 7.0f).withCentre (c));
    }
    auto body = juce::Rectangle<float> (rad * 2, rad * 2).withCentre (c);
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.fillEllipse (body.expanded (0.8f));
    auto lit = mix (juce::Colour (0xff16181b), colour.brighter (0.4f), level);
    g.setGradientFill (juce::ColourGradient (lit.brighter (0.4f * level + 0.05f), body.getX(), body.getY(), lit.darker (0.2f), body.getRight(), body.getBottom(), false));
    g.fillEllipse (body);
}

//==============================================================================
// Rendered parts. The PNGs are big; each on-screen size gets its own high-quality downscale (cached).
namespace detail
{
inline juce::Image loadPng (const unsigned char* data, std::size_t size)
{
    return juce::ImageFileFormat::loadFrom (data, size).convertedToFormat (juce::Image::ARGB);
}

inline juce::Image tinted (juce::Image src, float r, float g, float b)
{
    src = src.createCopy();
    juce::Image::BitmapData px (src, juce::Image::BitmapData::readWrite);
    for (int y = 0; y < px.height; ++y)
        for (int x = 0; x < px.width; ++x)
        {
            auto c = px.getPixelColour (x, y);
            px.setPixelColour (x, y, juce::Colour::fromFloatRGBA (c.getFloatRed() * r, c.getFloatGreen() * g, c.getFloatBlue() * b, c.getFloatAlpha()));
        }
    return src;
}

inline const juce::Image& source (int which)
{
    static juce::Image silver = loadPng (art::knobSilver, art::knobSilverSize);
    static juce::Image black = loadPng (art::knobBlack, art::knobBlackSize);
    static juce::Image champagne = tinted (silver, 1.0f, 0.88f, 0.68f);
    static juce::Image cap = loadPng (stageart::fader_cap.data, stageart::fader_cap.size);
    switch (which)
    {
        case 0: return black;
        case 1: return silver;
        case 2: return champagne;
        default: return cap;
    }
}

// The source image at (about) w x h physical pixels.
inline const juce::Image& scaled (int which, int w, int h)
{
    static std::map<std::tuple<int, int, int>, juce::Image> cache;
    w = juce::jmax (4, (w + 3) / 4 * 4);
    h = juce::jmax (4, (h + 3) / 4 * 4);
    auto key = std::make_tuple (which, w, h);
    auto it = cache.find (key);
    if (it != cache.end())
        return it->second;
    if (cache.size() > 64)
        cache.clear();
    return cache[key] = source (which).rescaled (w, h, juce::Graphics::highResamplingQuality);
}

inline void drawScaled (juce::Graphics& g, int which, juce::Rectangle<float> dest)
{
    auto scale = g.getInternalContext().getPhysicalPixelScaleFactor();
    auto& img = scaled (which, juce::roundToInt (dest.getWidth() * scale), juce::roundToInt (dest.getHeight() * scale));
    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    g.drawImage (img, dest, juce::RectanglePlacement::stretchToFit);
}

// A point on a horizontal circle (the panel or the knob top) seen in the renders' perspective.
inline juce::Point<float> onEllipse (juce::Point<float> c, float radius, float angle)
{
    return { c.x + radius * std::sin (angle), c.y - radius * std::cos (angle) * art::squash };
}

inline juce::Path ellipseArc (juce::Point<float> c, float radius, float a0, float a1)
{
    juce::Path p;
    auto steps = juce::jmax (2, (int) (std::abs (a1 - a0) * 24.0f));
    for (int i = 0; i <= steps; ++i)
    {
        auto pt = onEllipse (c, radius, a0 + (a1 - a0) * (float) i / (float) steps);
        if (i == 0) p.startNewSubPath (pt); else p.lineTo (pt);
    }
    return p;
}
} // namespace detail

// Machined knob with a light ring on the panel around it. `fromPos` is where the lit arc starts
// (for bipolar controls).
inline void drawKnob (juce::Graphics& g, juce::Rectangle<float> area, float pos, float start, float end,
                      KnobStyle style, juce::Colour accent, float fromPos = 0.0f)
{
    auto size = juce::jmin (area.getWidth(), area.getHeight());
    auto c = area.getCentre();
    auto ringR = size * 0.455f;
    auto bodyR = ringR / 1.25f;
    auto S = bodyR / art::knobBodyR;                         // rendered image side
    auto box = juce::Rectangle<float> (S, S).withCentre (c);
    auto base = juce::Point<float> (box.getX() + art::knobCx * S, box.getY() + art::knobBaseCy * S);
    auto angle = start + pos * (end - start);

    // light ring: a dark groove, the lit arc in the accent colour with a soft glow, and a bright tip
    auto groove = detail::ellipseArc (base, ringR, start, end);
    auto stroke = juce::jmax (1.6f, size * 0.035f);
    g.setColour (juce::Colours::black.withAlpha (0.75f));
    g.strokePath (groove, juce::PathStrokeType (stroke + 1.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (juce::Colours::white.withAlpha (0.05f));
    g.strokePath (groove, juce::PathStrokeType (stroke, juce::PathStrokeType::curved, juce::PathStrokeType::rounded),
                  juce::AffineTransform::translation (0, 0.8f));

    auto a0 = start + juce::jmin (fromPos, pos) * (end - start), a1 = start + juce::jmax (fromPos, pos) * (end - start);
    if (a1 - a0 > 0.01f)
    {
        auto lit = detail::ellipseArc (base, ringR, a0, a1);
        g.setColour (accent.withAlpha (0.12f));
        g.strokePath (lit, juce::PathStrokeType (stroke * 4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (accent.withAlpha (0.30f));
        g.strokePath (lit, juce::PathStrokeType (stroke * 2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (accent);
        g.strokePath (lit, juce::PathStrokeType (stroke, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (accent.brighter (0.8f).withAlpha (0.8f));
        g.strokePath (lit, juce::PathStrokeType (stroke * 0.35f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    auto tip = detail::onEllipse (base, ringR, angle);
    g.setGradientFill (juce::ColourGradient (accent.brighter (0.6f).withAlpha (0.7f), tip.x, tip.y, accent.withAlpha (0.0f), tip.x + stroke * 3.0f, tip.y, true));
    g.fillEllipse (juce::Rectangle<float> (stroke * 6.0f, stroke * 6.0f).withCentre (tip));

    // the knob itself (shadow included in the render)
    detail::drawScaled (g, style == KnobStyle::black ? 0 : style == KnobStyle::aluminium ? 1 : 2, box);

    // engraved, paint-filled pointer on the top face
    auto top = juce::Point<float> (box.getX() + art::knobCx * S, box.getY() + art::knobTopCy * S);
    auto topR = art::knobTopR * S;
    auto p0 = detail::onEllipse (top, topR, angle) + (top - detail::onEllipse (top, topR, angle)) * 0.58f;
    auto p1 = detail::onEllipse (top, topR * 0.86f, angle);
    auto lw = juce::jmax (1.5f, topR * 0.085f);
    juce::Line<float> line (p0, p1);
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.drawLine (line, lw + 1.2f);
    g.setColour (style == KnobStyle::black ? juce::Colour (0xfff2f3f5) : juce::Colour (0xff17181b));
    g.drawLine (line, lw);
    g.setColour (juce::Colours::white.withAlpha (style == KnobStyle::black ? 0.0f : 0.35f));
    g.drawLine (juce::Line<float> (p0.translated (0, lw * 0.6f), p1.translated (0, lw * 0.6f)), 0.7f);
}

// Keeps an expensive static background as an image; redrawn only on resize or zoom.
struct CachedBackground
{
    template <typename PaintFn>
    void draw (juce::Graphics& g, juce::Rectangle<int> area, PaintFn&& paintFn)
    {
        auto scale = g.getInternalContext().getPhysicalPixelScaleFactor();
        if (img.isNull() || area != lastArea || std::abs (scale - lastScale) > 0.01f)
        {
            lastArea = area;
            lastScale = scale;
            img = juce::Image (juce::Image::ARGB, juce::jmax (1, juce::roundToInt ((float) area.getWidth() * scale)),
                               juce::jmax (1, juce::roundToInt ((float) area.getHeight() * scale)), true);
            juce::Graphics ig (img);
            ig.addTransform (juce::AffineTransform::scale (scale));
            paintFn (ig, area.withZeroOrigin().toFloat());
        }
        g.drawImage (img, area.toFloat());
    }
    void invalidate() { img = {}; }

private:
    juce::Image img;
    juce::Rectangle<int> lastArea;
    float lastScale = 0;
};

// Long-throw fader: a machined slot with a soft-lit level strip, a fine scale and a brushed aluminium cap.
inline void drawFader (juce::Graphics& g, juce::Rectangle<float> r, float capY, juce::Colour accent, juce::Colour scale,
                       float capH = 30.0f, float maxCapW = 56.0f)
{
    auto cx = r.getCentreX();
    auto slot = juce::Rectangle<float> (cx - 4.0f, r.getY() + capH * 0.5f, 8.0f, r.getHeight() - capH);

    for (int i = 0; i <= 20; ++i)
    {
        auto ty = slot.getY() + slot.getHeight() * (float) i / 20.0f;
        auto major = i % 5 == 0;
        auto len = major ? 10.0f : 5.0f;
        g.setColour (scale.withAlpha (major ? 0.45f : 0.22f));
        g.fillRect (cx - 13.0f - len, ty - 0.5f, len, 1.0f);
        g.fillRect (cx + 13.0f, ty - 0.5f, len, 1.0f);
    }

    drawInset (g, slot, juce::Colour (0xff020203), 4.0f);
    auto fill = slot.reduced (2.5f, 2.0f).withTop (juce::jmin (capY, slot.getBottom() - 2.0f));
    if (fill.getHeight() > 0)
    {
        g.setColour (accent.withAlpha (0.18f));
        g.fillRoundedRectangle (fill.expanded (3.5f, 1.0f), 3.0f);
        g.setGradientFill (juce::ColourGradient (accent.brighter (0.5f), fill.getX(), fill.getY(), accent.darker (0.5f), fill.getX(), fill.getBottom(), false));
        g.fillRoundedRectangle (fill, 1.5f);
    }

    // the cap render (art/blender/cap.py): its visible height is ~0.8 of its width
    auto capW = juce::jmin (r.getWidth() - 4.0f, maxCapW, capH * 1.3f);
    auto imgW = capW / stageart::cap_capWidth;
    auto imgH = imgW * stageart::cap_capAspect;
    auto dest = juce::Rectangle<float> (imgW, imgH).withCentre ({ cx, capY + imgH * (0.5f - stageart::cap_capCentreY) });
    detail::drawScaled (g, 3, dest);
}

// Backlit key: graphite with a diamond-cut edge; when on, an LED bar and a soft glow in the accent colour.
inline void drawButton (juce::Graphics& g, juce::Rectangle<float> r, bool on, bool over, bool down, juce::Colour accent, float corner = 5.0f)
{
    r = r.reduced (1.5f, 2.0f);
    corner = juce::jmin (corner + 1.0f, r.getHeight() * 0.32f);
    for (int i = 3; i >= 1; --i)
    {
        g.setColour (juce::Colours::black.withAlpha (down ? 0.06f : 0.14f));
        g.fillRoundedRectangle (r.translated (0, (float) i * (down ? 0.4f : 1.0f)).expanded ((float) i * 0.5f), corner + (float) i);
    }
    if (on)
    {
        g.setColour (accent.withAlpha (0.22f));
        g.fillRoundedRectangle (r.expanded (2.5f), corner + 2.5f);
    }
    auto face = down ? r.translated (0, 1.0f) : r;
    auto topC = juce::Colour (0xff33363c), botC = juce::Colour (0xff1c1e22);
    if (on) { topC = mix (topC, accent, 0.30f); botC = mix (botC, accent, 0.16f); }
    if (over && ! down) { topC = topC.brighter (0.08f); botC = botC.brighter (0.05f); }
    if (down) topC = topC.darker (0.12f);
    g.setGradientFill (juce::ColourGradient (topC, face.getX(), face.getY(), botC, face.getX(), face.getBottom(), false));
    g.fillRoundedRectangle (face, corner);
    // satin sheen on the upper half
    g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.06f), face.getX(), face.getY(), juce::Colours::white.withAlpha (0.0f),
                                             face.getX(), face.getCentreY(), false));
    g.fillRoundedRectangle (face, corner);
    if (on)
    {
        auto led = juce::Rectangle<float> (juce::jmin (face.getWidth() * 0.34f, 34.0f), 2.0f).withCentre ({ face.getCentreX(), face.getY() + 4.0f });
        g.setColour (accent.withAlpha (0.45f));
        g.fillRoundedRectangle (led.expanded (2.5f, 1.5f), 2.5f);
        g.setColour (accent.brighter (0.7f));
        g.fillRoundedRectangle (led, 1.0f);
    }
    juce::Path edge;
    edge.addRoundedRectangle (face.reduced (0.75f), corner);
    g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (on ? 0.32f : 0.20f), face.getX(), face.getY(),
                                             juce::Colours::white.withAlpha (0.02f), face.getX(), face.getBottom(), false));
    g.strokePath (edge, juce::PathStrokeType (1.0f));
    g.setColour (juce::Colours::black.withAlpha (0.85f));
    g.drawRoundedRectangle (face.expanded (0.5f), corner + 0.5f, 1.0f);
}

//==============================================================================
// Keyboard: satin white keys with real gaps and depth, glossy black keys, an accent light along the felt.
class Keyboard : public juce::MidiKeyboardComponent
{
public:
    Keyboard (juce::MidiKeyboardState& s, Orientation o, juce::Colour pressedColour = juce::Colour (0xffe03b3b))
        : MidiKeyboardComponent (s, o), pressed (pressedColour)
    {
        setColour (keySeparatorLineColourId, juce::Colours::transparentBlack);
        setColour (shadowColourId, juce::Colours::transparentBlack);
        setColour (upDownButtonBackgroundColourId, juce::Colour (0xff17191c));
        setColour (upDownButtonArrowColourId, juce::Colour (0xffbbbbbb));
        setColour (textLabelColourId, juce::Colour (0xff8a8a8a));
        setBlackNoteLengthProportion (0.62f);
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (juce::Colour (0xff060708));
        MidiKeyboardComponent::paint (g);
        auto felt = getLocalBounds().toFloat().removeFromTop (5.0f);
        g.setColour (juce::Colour (0xff0c0d0f));
        g.fillRect (felt);
        g.setColour (pressed.withAlpha (0.55f));
        g.fillRect (felt.removeFromBottom (1.0f));
        g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.55f), 0, 5.0f, juce::Colours::transparentBlack, 0, 16.0f, false));
        g.fillRect (getLocalBounds().toFloat().withTop (5.0f).withHeight (11.0f));
    }

protected:
    void drawWhiteNote (int note, juce::Graphics& g, juce::Rectangle<float> area, bool isDown, bool isOver, juce::Colour, juce::Colour) override
    {
        auto k = area.reduced (0.7f, 0).withTrimmedBottom (isDown ? 0.5f : 2.5f);
        g.setGradientFill (juce::ColourGradient (isDown ? juce::Colour (0xffdcdcd8) : juce::Colour (0xfff7f7f5), k.getX(), k.getY(),
                                                 isDown ? juce::Colour (0xffc8c8c4) : juce::Colour (0xffe3e3df), k.getX(), k.getBottom(), false));
        g.fillRoundedRectangle (k.withTrimmedTop (-4.0f), 3.0f);
        if (isDown)
        {
            g.setGradientFill (juce::ColourGradient (pressed.withAlpha (0.0f), k.getX(), k.getY(), pressed.withAlpha (0.45f), k.getX(), k.getBottom(), false));
            g.fillRoundedRectangle (k.withTrimmedTop (-4.0f), 3.0f);
        }
        else if (isOver)
        {
            g.setColour (juce::Colours::black.withAlpha (0.04f));
            g.fillRect (k);
        }
        // front lip and a soft side shade
        g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.0f), 0, k.getBottom() - 6.0f, juce::Colours::black.withAlpha (isDown ? 0.10f : 0.22f), 0, k.getBottom(), false));
        g.fillRect (k.withTop (k.getBottom() - 6.0f));
        g.setColour (juce::Colours::black.withAlpha (0.06f));
        g.fillRect (k.withLeft (k.getRight() - 2.0f));

        if (note % 12 == 0)
        {
            g.setColour (juce::Colour (0xff9a9a96));
            g.setFont (uiFont (juce::jmin (10.0f, area.getWidth() * 0.5f)));
            g.drawText (getWhiteNoteText (note), k.withTrimmedBottom (8.0f), juce::Justification::centredBottom);
        }
    }

    void drawBlackNote (int, juce::Graphics& g, juce::Rectangle<float> area, bool isDown, bool isOver, juce::Colour) override
    {
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.fillRoundedRectangle (area.translated (1.8f, 1.5f).expanded (0.8f, 0), 2.5f);
        auto k = area.reduced (0.5f, 0);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff26282c), k.getX(), k.getY(), juce::Colour (0xff060607), k.getX(), k.getBottom(), false));
        g.fillRoundedRectangle (k.withTrimmedTop (-4.0f), 2.5f);
        auto front = k.withTop (k.getBottom() - k.getHeight() * (isDown ? 0.07f : 0.13f));
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3c3f45), front.getX(), front.getY(), juce::Colour (0xff121315), front.getX(), front.getBottom(), false));
        g.fillRoundedRectangle (front, 2.0f);
        // glossy top bevels
        g.setColour (juce::Colours::white.withAlpha (isOver ? 0.20f : 0.13f));
        g.fillRoundedRectangle (k.reduced (k.getWidth() * 0.2f, 0).withTop (k.getY() + 2).withHeight (k.getHeight() * 0.62f), 1.5f);
        g.setColour (juce::Colours::white.withAlpha (0.08f));
        g.fillRect (k.withWidth (1.0f).withTrimmedBottom (front.getHeight()));
        if (isDown)
        {
            g.setColour (pressed.withAlpha (0.6f));
            g.fillRoundedRectangle (k.reduced (1.5f).withTop (k.getY() + k.getHeight() * 0.5f), 1.5f);
        }
    }

private:
    juce::Colour pressed;
};

//==============================================================================
// Base look: Inter everywhere, glass popup menus, slim scrollbars and tooltips.
class PremiumLookAndFeel : public juce::LookAndFeel_V4
{
public:
    PremiumLookAndFeel()
    {
        // Text is drawn with the default look's typeface lookup, so the first premium look becomes the default.
        if (dynamic_cast<PremiumLookAndFeel*> (&juce::LookAndFeel::getDefaultLookAndFeel()) == nullptr)
            juce::LookAndFeel::setDefaultLookAndFeel (this);
        setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff16181b));
        setColour (juce::PopupMenu::highlightedBackgroundColourId, juce::Colour (0xff2c3036));
        setColour (juce::TooltipWindow::backgroundColourId, juce::Colour (0xf0121315));
        setColour (juce::TooltipWindow::textColourId, tone::label);
        setColour (juce::TooltipWindow::outlineColourId, juce::Colour (0xff34373d));
        setColour (juce::ScrollBar::thumbColourId, juce::Colour (0xff4a4e56));
    }

    ~PremiumLookAndFeel() override
    {
        if (&juce::LookAndFeel::getDefaultLookAndFeel() == this)
            juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
    }

    juce::Typeface::Ptr getTypefaceForFont (const juce::Font& f) override
    {
        if (f.getTypefaceName() == juce::Font::getDefaultSansSerifFontName())
            return uiTypeface (f.isBold());
        return LookAndFeel_V4::getTypefaceForFont (f);
    }

    juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override
    {
        return uiFont (juce::jmin (13.0f, (float) buttonHeight * 0.42f), true, 0.06f);
    }

    juce::Font getComboBoxFont (juce::ComboBox& box) override
    {
        return uiFont (juce::jmin (15.0f, (float) box.getHeight() * 0.5f), true);
    }

    juce::Font getPopupMenuFont() override { return uiFont (14.5f); }

    void drawPopupMenuBackground (juce::Graphics& g, int w, int h) override
    {
        auto r = juce::Rectangle<int> (w, h).toFloat();
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff1c1e22), 0, 0, juce::Colour (0xff121316), 0, (float) h, false));
        g.fillRect (r);
        g.setColour (juce::Colours::white.withAlpha (0.08f));
        g.drawRect (r, 1.0f);
    }

    void drawScrollbar (juce::Graphics& g, juce::ScrollBar&, int x, int y, int w, int h, bool vertical, int thumbStart, int thumbSize, bool over, bool down) override
    {
        auto thumb = vertical ? juce::Rectangle<int> (x, thumbStart, w, thumbSize) : juce::Rectangle<int> (thumbStart, y, thumbSize, h);
        auto t = thumb.toFloat().reduced (vertical ? (float) w * 0.3f : 1.0f, vertical ? 1.0f : (float) h * 0.3f);
        g.setColour (findColour (juce::ScrollBar::thumbColourId).withAlpha (over || down ? 0.9f : 0.6f));
        g.fillRoundedRectangle (t, juce::jmin (t.getWidth(), t.getHeight()) * 0.5f);
    }

    void drawTooltip (juce::Graphics& g, const juce::String& text, int w, int h) override
    {
        auto r = juce::Rectangle<int> (w, h).toFloat();
        g.setColour (findColour (juce::TooltipWindow::backgroundColourId));
        g.fillRoundedRectangle (r, 5.0f);
        g.setColour (findColour (juce::TooltipWindow::outlineColourId));
        g.drawRoundedRectangle (r.reduced (0.5f), 5.0f, 1.0f);
        g.setColour (findColour (juce::TooltipWindow::textColourId));
        g.setFont (uiFont (13.0f));
        g.drawFittedText (text, r.reduced (8, 4).toNearestInt(), juce::Justification::centredLeft, 4);
    }
};

//==============================================================================
// A page of controls that paints itself through a callback (used inside a Viewport on small screens).
struct Page : public juce::Component
{
    std::function<void (juce::Graphics&)> onPaint;
    void paint (juce::Graphics& g) override { if (onPaint) onPaint (g); }
};

// Phones: insets that keep controls clear of the Dynamic Island, rounded corners and home bar.
// The snapshot tests set this to fake an iPhone screen on the desktop.
inline juce::BorderSize<int>& safeAreaOverride() { static juce::BorderSize<int> b; return b; }

inline juce::BorderSize<int> safeAreaInsets()
{
    auto insets = safeAreaOverride();
   #if JUCE_IOS || JUCE_ANDROID
    if (insets.isEmpty())
        if (auto* d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
            insets = d->safeAreaInsets;
   #endif
    return insets;
}

// The part of an editor that's safe to put controls in. An editor hosted inside another editor
// (a pack inside Worship Station) uses all of its bounds: the host already keeps clear of the edges.
inline juce::Rectangle<int> safeArea (juce::Component& editor)
{
    if (editor.findParentComponentOfClass<juce::AudioProcessorEditor>() != nullptr)
        return editor.getLocalBounds();
    return safeAreaInsets().subtractedFrom (editor.getLocalBounds());
}

// Small screens (phones in landscape) get compact, scrolling layouts.
inline bool isCompact (juce::Rectangle<int> area) { return area.getWidth() < 1000 || area.getHeight() < 560; }

// A pack editor shown inside Worship Station drops its own title bar and frame: the station's header and patch bar
// carry the name, the patch and the STAGE / EASY / MIXER tabs, and the pack fills the body edge to edge.
struct HostedViews
{
    virtual ~HostedViews() = default;
    virtual int getView() const = 0;
    virtual void setView (int view) = 0;   // 0 = STAGE, 1 = EASY, 2 = MIXER
};

inline bool isHosted (juce::Component& editor) { return editor.findParentComponentOfClass<juce::AudioProcessorEditor>() != nullptr; }
} // namespace hw
