// Modified 2026 by Phaos: new file, part of Shambika (based on eureka).

#pragma once

// Hand-pixelled faceplate drawing: a 16-colour indexed canvas, ordered-dither
// ramps, the 5x7 display font, the 3x5 panel print, the logo and the panel
// parts (bands, wells, buttons, knobs, the character display). Everything is
// drawn at 1x into palette indices, so nothing outside the palette can
// appear, and blown up with nearest-neighbour at whole-number zoom.
// Port of mockups/combined.html (black faceplate).

#include <juce_graphics/juce_graphics.h>

#include <array>
#include <cstdint>
#include <initializer_list>
#include <memory>
#include <vector>

namespace ambika_plugin::pixel
{
    enum Ink : uint8_t
    {
        BLK, D1, D2, D3, MID, LT, WH,  // grey ramp
        VOFF, VHALO, VON,              // display
        LED_OFF, LED_ON,               // LED
        WOOD_DK, WOOD_LT,              // wood (metal face only, unused)
        GOLD, NAVY,
        GOLD_DIM, TINT_WARM, TINT_COOL, TINT_SLATE, TINT_SEQ, TINT_MULTI, KEY_FACE, KEY_EDGE,  // theme roles (ThemePalette.h)
        PART1, PART2, PART3, PART4, PART5, PART6,  // OPTIONS > PART COLOURS
        kNumInks
    };
    static_assert (kNumInks <= 32, "inks are masked with 31");
    juce::uint32 defaultArgb (int ink);  // 0xffrrggbb, untinted

    // The built-in 5x7 lettering, row r of character c, bit n = column n
    // from the left (for a skin's font sheet).
    int glyph5Row (juce::juce_wchar c, int r);
    // A skin's 5x7 lettering (128 characters, rows as glyph5Row), or null for
    // the built-in one. Per-user like the skin, so one for all views.
    using Font5Rows = std::array<std::array<uint8_t, 7>, 128>;
    void setLettering (std::shared_ptr<const Font5Rows>);

    // The inks as one view shows them. Each view owns its own, so two
    // plug-in instances with different colours never repaint each other.
    class Palette
    {
    public:
        Palette();
        juce::uint32 argb (int ink) const { return inks[(size_t) (ink & 31)]; }  // 0xffrrggbb, as tinted
        // Re-tints the display ramp (VOFF, VHALO from VON) and the LED pair
        // (LED_OFF from LED_ON); 0 keeps the default for that one. The canvas
        // stays indices, so only toImage changes; every other ink, GOLD (the
        // additions mark) included, never changes.
        void setTint (juce::uint32 displayOn, juce::uint32 ledOn);
        // A skin's inks (pixel::Ink order) under the tint; the tint, when set,
        // still replaces the display and LED inks on top.
        void setBase (const std::array<juce::uint32, kNumInks>& skinInks);
        // A skin's background art (canvas size, 1x) seen wherever the canvas
        // holds one of the see-through inks (bit i of mask = ink i).
        void setBackdrop (const juce::Image& art, juce::uint32 seeThroughMask);
        const juce::Image& backdrop() const { return backdropArt; }
        juce::uint32 seeThrough() const { return seeThroughInks; }
        juce::uint32 displayTint() const { return tintedDisplay; }  // 0 = default
        juce::uint32 ledTint() const { return tintedLed; }
        int version() const { return changes; }  // changes whenever the inks do
        static const Palette& standard();        // the untinted inks

    private:
        std::array<juce::uint32, kNumInks> inks {};
        std::array<juce::uint32, kNumInks> base {};
        juce::Image backdropArt;
        juce::uint32 seeThroughInks = 0;
        juce::uint32 tintedDisplay = 0, tintedLed = 0;
        int changes = 0;
    };

    // Copies the opaque pixels of `source`, a 1x image whose top left sits at
    // canvasOrigin on the canvas, into `dest` (zoomed, with its top left at
    // output pixel destOrigin), nearest-neighbour exactly as Canvas::toImage.
    // For the few things drawn in colours outside the palette.
    void drawOverlay (juce::Image& dest, juce::Point<int> destOrigin, const juce::Image& source,
                      juce::Point<int> canvasOrigin, int zoomHalves);

    constexpr char kDelimiter = 0x07;  // dotted column separator on the display
    constexpr char kArrow = '~';       // right arrow on the display

    class Canvas
    {
    public:
        Canvas (int width, int height);
        int width() const { return w; }
        int height() const { return h; }
        int at (int x, int y) const { return px[(size_t) (y * w + x)]; }
        const std::vector<uint8_t>& pixels() const { return px; }
        void copyFrom (const Canvas& other) { px = other.px; }

        // Drawing is limited to the clip rectangle.
        void clip (int x, int y, int cw, int ch) { cx0 = std::max (0, x); cy0 = std::max (0, y); cx1 = std::min (w, x + cw); cy1 = std::min (h, y + ch); }
        void unclip() { cx0 = 0; cy0 = 0; cx1 = w; cy1 = h; }

        void put (int x, int y, int ink)
        {
            if (x >= cx0 && y >= cy0 && x < cx1 && y < cy1)
                px[(size_t) (y * w + x)] = (uint8_t) ink;
        }
        void fill (int x, int y, int width, int height, int ink);

        // Ordered (Bayer 4x4) dither between neighbouring ramp entries; f 0..1.
        static int ramp (std::initializer_list<int> inks, double f, int x, int y);
        void line (int x0, int y0, int x1, int y1, int ink);
        // Calls inkAt (dx, dy, dx*dx + dy*dy) for each pixel of the disc; a
        // negative result leaves the pixel alone.
        template <typename Fn>
        void circle (int cx, int cy, int r, Fn&& inkAt)
        {
            for (int dy = -r; dy <= r; ++dy)
                for (int dx = -r; dx <= r; ++dx)
                {
                    const int d = dx * dx + dy * dy;
                    if (d <= r * r + r * 0.3)
                    {
                        const int ink = inkAt (dx, dy, d);
                        if (ink >= 0)
                            put (cx + dx, cy + dy, ink);
                    }
                }
        }

        // 5x7 dot font, 6-pixel advance.
        void text5 (const juce::String& s, int x, int y, int ink);
        static int width5 (const juce::String& s) { return std::max (0, s.length() * 6 - 1); }
        // 3x5 panel print, 4-pixel advance. Lower case prints as upper case.
        void text3 (const juce::String& s, int x, int y, int ink);
        void text3c (const juce::String& s, int centreX, int y, int ink) { text3 (s, centreX - (width3 (s) >> 1), y, ink); }
        static int width3 (const juce::String& s) { return std::max (0, s.length() * 4 - 1); }
        // Panel print, 7 pixels high and proportional (mostly 4 wide), 1-pixel gaps. Upper case.
        void text7 (const juce::String& s, int x, int y, int ink, int gap = 2);
        void text7c (const juce::String& s, int centreX, int y, int ink) { text7 (s, centreX - (width7 (s) >> 1), y, ink); }
        static int width7 (const juce::String& s, int gap = 2);
        void text7Box (const juce::String& s, int x, int y, int w, int h, int ink, int gap = 2);

        // Heights of the panel parts: a band (fill plus a black line under it)
        // and a button (without its black border).
        static constexpr int bandHeight = 12;
        static constexpr int buttonHeight = 18;

        // Character display: two lines of 5x7 cells (pitch 6, line pitch 9),
        // unlit dots shown, no halo (it blurred the text); k blows each dot up to k x k.
        void vfd (int x, int y, const juce::String& line0, const juce::String& line1, int columns = 40, int k = 1);
        void vfd (int x, int y, const juce::StringArray& lines, int columns, int k = 1);
        void vfdBox (int x, int y, int width, int height, const juce::StringArray& lines, int columns, int rows);

        // The faceplate.
        void plate();
        // Letter looks: 0 silver ramp, 1 black, 2 white, 3 red ramp.
        void logo (int x, int y, int k, int look = 0);
        static int logoWidth (int k = 1);
        static int logoHeight (int k = 1);
        // The logo's square mark alone (logoHeight() square), and the name in
        // the panel print (text7) blown up k times, both in a letter look.
        void logoMark (int x, int y, int look = 0);
        void logoWord (const juce::String& s, int x, int y, int k, int look = 0);
        static int logoWordWidth (const juce::String& s, int k) { return width7 (s) * k; }
        void well (int x, int y, int width, int height);
        void selectorWell (int x, int y, int width, int height);
        void band (int x, int y, int width);
        // Section header: style 0 grey, 1 solid navy, 2 navy under the title dithering into black.
        // Styles: 0 grey, 1 solid navy, 2 navy fade, 3 brown fade, 4 teal fade, 5 red fade,
        // 6 and 7 silver fade, 8 plain band with a red rule (silkscreen), 9 bright red fade.
        void headerBand (int x, int y, int width, int textWidth, int style, int tint = -1);
        // One pixel outline.
        void frame (int x, int y, int width, int height, int ink);
        void led (int x, int y, bool on);
        void button (int x, int y, int width, const juce::String& label, bool on, bool withLed = true);
        // r = 15 (large), 13 or 11 (small); value 0..1.
        void knob (int cx, int cy, int r, float value, bool enabled = true);
        // Panel print centred on cx in a band; reverse video when focused.
        void bandLabel (const juce::String& s, int cx, int bandY, bool reversed, bool enabled = true, int gap = 2);

        // zoomHalves is the zoom in half steps: 2 = 1x, 3 = 1.5x, 4 = 2x, 6 = 3x.
        juce::Image toImage (int zoomHalves, const Palette& palette = Palette::standard()) const;
        void toImage (juce::Image& image, int zoomHalves, const Palette& palette = Palette::standard()) const;
        // Converts only the output pixels showing canvas area `area`; the image must
        // already have the zoomed size.
        void toImage (juce::Image& image, int zoomHalves, juce::Rectangle<int> area, const Palette& palette = Palette::standard()) const;
        // The output pixels that show canvas area `area` at this zoom.
        static juce::Rectangle<int> outputArea (juce::Rectangle<int> area, int zoomHalves);

    private:
        int w, h;
        int cx0 = 0, cy0 = 0, cx1, cy1;
        std::vector<uint8_t> px;
    };
}
