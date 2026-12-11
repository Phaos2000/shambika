// Modified 2026 by Phaos: new file, part of Shambika (based on eureka).

#include "PixelGfx.h"
#include "ThemePalette.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <string>

namespace ambika_plugin::pixel
{
    namespace
    {
        constexpr juce::uint32 kDefaultPalette[kNumInks] = {
            0xff000000, 0xff101418, 0xff2a2a2e, 0xff4a4a50, 0xff808084, 0xffc0c0c0, 0xffffffff,
            0xff0f2e28, 0xff2f8f78, 0xff5ff0c8,
            0xff5a1008, 0xffff3a2a,
            0xff4e2810, 0xff8c4c22,
            0xffd8b04a, 0xff000080,
            palette::kPixel.accentDim, palette::kPixel.tintWarm, palette::kPixel.tintCool, palette::kPixel.tintSlate,
            palette::kPixelTintSeq, palette::kPixelTintMulti, 0xff303034, 0xff37373c,
            0xfff0a33a, 0xff3cc8b4, 0xfff0647a, 0xffa6d84a, 0xff6cb8ff, 0xffc4a2ff,
        };

        constexpr int kBayer[4][4] = { { 0, 8, 2, 10 }, { 12, 4, 14, 6 }, { 3, 11, 1, 9 }, { 15, 7, 13, 5 } };

        // JavaScript's Math.round (halves go up), as in the mock.
        int jsRound (double v) { return (int) std::floor (v + 0.5); }

        double hash (double n)
        {
            const double s = std::sin (n * 12.9898) * 43758.5453;
            return s - std::floor (s);
        }

        // 5x7 display font: 7 rows of 5 bits, as hex pairs. HD44780-style
        // lower case; '~' is the right arrow, 0x07 the dotted delimiter.
        struct Glyph5Def { char c; const char* rows; };
        constexpr Glyph5Def kFont5[] = {
            { 'A', "0E11111F111111" }, { 'B', "1E11111E11111E" }, { 'C', "0E11101010110E" }, { 'D', "1E11111111111E" },
            { 'E', "1F10101E10101F" }, { 'F', "1F10101E101010" }, { 'G', "0E11101711110F" }, { 'H', "1111111F111111" },
            { 'I', "0E04040404040E" }, { 'J', "0702020202120C" }, { 'K', "11121418141211" }, { 'L', "1010101010101F" },
            { 'M', "111B1515111111" }, { 'N', "11111915131111" }, { 'O', "0E11111111110E" }, { 'P', "1E11111E101010" },
            { 'Q', "0E11111115120D" }, { 'R', "1E11111E141211" }, { 'S', "0F10100E01011E" }, { 'T', "1F040404040404" },
            { 'U', "1111111111110E" }, { 'V', "11111111110A04" }, { 'W', "1111111515150A" }, { 'X', "11110A040A1111" },
            { 'Y', "11110A04040404" }, { 'Z', "1F01020408101F" },
            { 'a', "00000E010F110F" }, { 'b', "1010161911111E" }, { 'c', "00000E1010110E" }, { 'd', "01010D1311110F" },
            { 'e', "00000E111F100E" }, { 'f', "0609081C080808" }, { 'g', "000F11110F010E" }, { 'h', "10101619111111" },
            { 'i', "04000C0404040E" }, { 'j', "0200060202120C" }, { 'k', "10101214181412" }, { 'l', "0C04040404040E" },
            { 'm', "00001A15151111" }, { 'n', "00001619111111" }, { 'o', "00000E1111110E" }, { 'p', "00001E111E1010" },
            { 'q', "00000D130F0101" }, { 'r', "00001619101010" }, { 's', "00000E100E011E" }, { 't', "08081C08080906" },
            { 'u', "0000111111130D" }, { 'v', "00001111110A04" }, { 'w', "0000111115150A" }, { 'x', "0000110A040A11" },
            { 'y', "000011110F010E" }, { 'z', "00001F0204081F" },
            { '0', "0E11131519110E" }, { '1', "040C040404040E" }, { '2', "0E11010204081F" }, { '3', "1F02040201110E" },
            { '4', "02060A121F0202" }, { '5', "1F101E0101110E" }, { '6', "0608101E11110E" }, { '7', "1F010204080808" },
            { '8', "0E11110E11110E" }, { '9', "0E11110F01020C" },
            { '-', "0000001F000000" }, { '.', "00000000000C0C" }, { ':', "000C0C000C0C00" }, { '/', "00010204081000" },
            { '!', "04040404040004" }, { '+', "0004041F040400" }, { '>', "08040201020408" }, { '|', "04040404040404" },
            { '=', "00001F001F0000" }, { '&', "0C12140815120D" }, { '#', "0A0A1F0A1F0A0A" }, { '<', "02040810080402" },
            { '*', "0004150E150400" }, { '(', "02040808080402" }, { ')', "08040202020408" }, { ',', "000000000C0408" },
            { '\'', "0C040800000000" }, { '"', "0A0A0A00000000" }, { '%', "18190204081303" }, { '?', "0E110102040004" },
            { '_', "0000000000001F" }, { '[', "0E08080808080E" }, { ']', "0E02020202020E" }, { ';', "000C0C000C0408" },
            { '@', "0E11010D15150E" }, { '$', "040F140E051E04" }, { '^', "040A1100000000" },
            { kArrow, "0004021F020400" }, { kDelimiter, "04000400040004" },
        };

        // 3x5 panel print: 15 bits, row by row.
        struct Glyph3Def { char c; const char* bits; };
        constexpr Glyph3Def kFont3[] = {
            { 'A', "010101111101101" }, { 'B', "110101110101110" }, { 'C', "011100100100011" }, { 'D', "110101101101110" },
            { 'E', "111100110100111" }, { 'F', "111100110100100" }, { 'G', "011100101101011" }, { 'H', "101101111101101" },
            { 'I', "111010010010111" }, { 'J', "001001001101010" }, { 'K', "101101110101101" }, { 'L', "100100100100111" },
            { 'M', "101111111101101" }, { 'N', "110101101101101" }, { 'O', "010101101101010" }, { 'P', "110101110100100" },
            { 'Q', "010101101110011" }, { 'R', "110101110101101" }, { 'S', "011100010001110" }, { 'T', "111010010010010" },
            { 'U', "101101101101111" }, { 'V', "101101101101010" }, { 'W', "101101111111101" }, { 'X', "101101010101101" },
            { 'Y', "101101010010010" }, { 'Z', "111001010100111" },
            { '0', "111101101101111" }, { '1', "010110010010111" }, { '2', "110001010100111" }, { '3', "110001010001110" },
            { '4', "101101111001001" }, { '5', "111100110001110" }, { '6', "011100111101111" }, { '7', "111001010010010" },
            { '8', "111101111101111" }, { '9', "111101111001110" },
            { '-', "000000111000000" }, { '/', "001001010100100" }, { '+', "000010111010000" }, { '.', "000000000000010" },
            { ':', "000010000010000" }, { '<', "001010100010001" }, { '>', "100010001010100" }, { '!', "010010010000010" },
            { '?', "110001010000010" }, { '=', "000111000111000" }, { '#', "101111101111101" }, { ',', "000000000010100" },
            { '\'', "010010000000000" }, { '(', "001010010010001" }, { ')', "100010010010100" }, { '_', "000000000000111" },
            { '%', "101001010100101" }, { '*', "000101010101000" }, { '&', "010101010101011" }, { kArrow, "000001111001000" },
        };

        // Panel print, 7 rows high, proportional: rows separated by spaces,
        // '#' inked. Upper case only.
        struct Glyph7Def { char c; const char* rows; };
        constexpr Glyph7Def kFont7[] = {
            { 'A', ".##. #..# #..# #### #..# #..# #..#" }, { 'B', "###. #..# #..# ###. #..# #..# ###." },
            { 'C', ".##. #..# #... #... #... #..# .##." }, { 'D', "###. #..# #..# #..# #..# #..# ###." },
            { 'E', "#### #... #... ###. #... #... ####" }, { 'F', "#### #... #... ###. #... #... #..." },
            { 'G', ".##. #..# #... #.## #..# #..# .###" }, { 'H', "#..# #..# #..# #### #..# #..# #..#" },
            { 'I', "### .#. .#. .#. .#. .#. ###" },        { 'J', "..## ...# ...# ...# ...# #..# .##." },
            { 'K', "#..# #..# #.#. ##.. #.#. #..# #..#" }, { 'L', "#... #... #... #... #... #... ####" },
            { 'M', "#...# ##.## #.#.# #.#.# #...# #...# #...#" }, { 'N', "#..# ##.# ##.# #.## #.## #..# #..#" },
            { 'O', ".##. #..# #..# #..# #..# #..# .##." }, { 'P', "###. #..# #..# ###. #... #... #..." },
            { 'Q', ".##. #..# #..# #..# #..# #.#. .#.#" }, { 'R', "###. #..# #..# ###. #.#. #..# #..#" },
            { 'S', ".### #... #... .##. ...# ...# ###." }, { 'T', "##### ..#.. ..#.. ..#.. ..#.. ..#.. ..#.." },
            { 'U', "#..# #..# #..# #..# #..# #..# .##." }, { 'V', "#...# #...# #...# #...# .#.#. .#.#. ..#.." },
            { 'W', "#...# #...# #...# #.#.# #.#.# ##.## #...#" }, { 'X', "#...# #...# .#.#. ..#.. .#.#. #...# #...#" },
            { 'Y', "#...# #...# .#.#. ..#.. ..#.. ..#.. ..#.." }, { 'Z', "#### ...# ..#. ..#. .#.. #... ####" },
            { '0', ".##. #..# #.## #..# ##.# #..# .##." }, { '1', ".#. ##. .#. .#. .#. .#. ###" },
            { '2', ".##. #..# ...# ..#. .#.. #... ####" }, { '3', "###. ...# ...# .##. ...# ...# ###." },
            { '4', "..#. .##. #.#. #.#. #### ..#. ..#." }, { '5', "#### #... ###. ...# ...# #..# .##." },
            { '6', ".##. #... #... ###. #..# #..# .##." }, { '7', "#### ...# ..#. ..#. .#.. .#.. .#.." },
            { '8', ".##. #..# #..# .##. #..# #..# .##." }, { '9', ".##. #..# #..# .### ...# ...# .##." },
            { ' ', "... ... ... ... ... ... ..." },        { '-', "... ... ... ### ... ... ..." },
            { '/', "..# ..# .#. .#. .#. #.. #.." },        { '+', "... ... .#. ### .#. ... ..." },
            { '.', ". . . . . . #" },                      { ',', ".. .. .. .. .. .# #." },
            { ':', ". . # . . # ." },                      { '!', "# # # # # . #" },
            { '?', ".##. #..# ...# ..#. .#.. .... .#.." }, { '\'', "# # . . . . ." },
            { '(', ".# #. #. #. #. #. .#" },               { ')', "#. .# .# .# .# .# #." },
            { '<', "... ..# .#. #.. .#. ..# ..." },        { '>', "... #.. .#. ..# .#. #.. ..." },
            { '=', "... ... ### ... ### ... ..." },        { '#', ".#.#. .#.#. ##### .#.#. ##### .#.#. .#.#." },
            { '%', "##..# ##.#. ...#. ..#.. .#... .#.## #..##" }, { '*', "... #.# .#. ### .#. #.# ..." },
            { '&', ".##.. #..#. #.#.. .#... #.#.# #..#. .##.#" }, { '_', ".... .... .... .... .... .... ####" },
            { kArrow, "..... ..#.. ...#. ##### ...#. ..#.. ....." },
        };

        struct Glyph7 { uint8_t width = 0; std::array<uint8_t, 7> rows {}; };

        struct Fonts
        {
            std::array<std::array<uint8_t, 7>, 128> g5 {};
            std::array<uint16_t, 128> g3 {};
            std::array<Glyph7, 128> g7 {};
            Fonts()
            {
                for (const auto& d : kFont7)
                {
                    auto& g = g7[(size_t) d.c];
                    int row = 0, col = 0;
                    for (const char* p = d.rows; *p != 0; ++p)
                    {
                        if (*p == ' ')
                        {
                            g.width = (uint8_t) col;
                            ++row;
                            col = 0;
                            continue;
                        }
                        if (*p == '#')
                            g.rows[(size_t) row] |= (uint8_t) (1u << col);
                        ++col;
                    }
                    g.width = (uint8_t) col;
                }
                for (const auto& d : kFont5)
                    for (int i = 0; i < 7; ++i)
                        g5[(size_t) d.c][(size_t) i] = (uint8_t) std::stoi (std::string (d.rows + i * 2, 2), nullptr, 16);
                for (const auto& d : kFont3)
                {
                    uint16_t bits = 0;
                    for (int i = 0; i < 15; ++i)
                        if (d.bits[i] == '1')
                            bits |= (uint16_t) (1u << i);
                    g3[(size_t) d.c] = bits;
                }
            }
        };
        const Fonts& fonts()
        {
            static const Fonts f;
            return f;
        }

        std::shared_ptr<const Font5Rows>& lettering()
        {
            static std::shared_ptr<const Font5Rows> font;
            return font;
        }

        const uint8_t* glyph5 (juce::juce_wchar c)
        {
            // A skin's lettering is stored left = bit 0; the built-in rows
            // left = bit 4. Converted once per character into this table.
            static std::array<std::array<uint8_t, 8>, 128> converted {};
            static const Font5Rows* convertedFrom = nullptr;
            const auto& custom = lettering();
            if (custom != nullptr)
            {
                if (convertedFrom != custom.get())
                {
                    for (size_t ch = 0; ch < 128; ++ch)
                        for (size_t r = 0; r < 7; ++r)
                        {
                            uint8_t bits = 0;
                            for (int n = 0; n < 5; ++n)
                                if (((*custom)[ch][r] >> n) & 1)
                                    bits |= (uint8_t) (1u << (4 - n));
                            converted[ch][r] = bits;
                        }
                    convertedFrom = custom.get();
                }
                return converted[(size_t) (c > 0 && c < 128 ? c : ' ')].data();
            }
            return fonts().g5[(size_t) (c > 0 && c < 128 ? c : ' ')].data();
        }
        bool dot5 (const uint8_t* g, int row, int col)
        {
            return row >= 0 && row < 7 && col >= 0 && col < 5 && ((g[row] >> (4 - col)) & 1) != 0;
        }

        // The Shambika logo at one canvas pixel per pen stroke: the same
        // construction as the hardware panel's sprite (mockups/themes/sprites/
        // make_sprites.js), on a 12-pixel letter grid. Mark: a light box with a
        // dark eight-petalled lotus (one quadrant, mirrored both ways); wordmark:
        // whole-pixel bars and circle rings, cap height = mark height, x-height
        // half of it. 1 = ink.
        constexpr int kLogoH = 16, kLogoMaxW = 128;
        struct LogoMask { int w = 0; uint8_t px[kLogoH][kLogoMaxW] {}; };
        LogoMask makeLogo()
        {
            LogoMask l;
            constexpr int H = kLogoH, MK = H, xh = H / 2, W = xh, Wm = xh, P = 2, G = 1, top = H - xh;
            auto set = [&l] (int x, int y, uint8_t v) { if (x >= 0 && x < kLogoMaxW && y >= 0 && y < H) l.px[y][x] = v; };
            // Direct monochrome resampling of the approved panel emblem.
            const char* mark[MK] = {
                "1111111111111111",
                "1111111001111111",
                "1100110000110011",
                "1100110000110011",
                "1111010000101111",
                "1111111001111111",
                "1100011111100011",
                "1000001111000001",
                "1000001111000001",
                "1100011111100011",
                "1111111001111111",
                "1111010000101111",
                "1100110000110011",
                "1100110000110011",
                "1111111001111111",
                "1111111111111111",
            };
            for (int y = 0; y < MK; ++y)
                for (int x = 0; x < MK; ++x)
                    set (x, y, mark[y][x] == '1' ? 1 : 0);
            auto inRR = [] (int px, int py, int x, int y, int w, int h, double rr)
            {
                if (px < x || py < y || px >= x + w || py >= y + h)
                    return false;
                if (rr <= 0)
                    return true;
                const double cx = std::max (x + rr, std::min (x + w - rr, px + 0.5));
                const double cy = std::max (y + rr, std::min (y + h - rr, py + 0.5));
                return std::hypot (px + 0.5 - cx, py + 0.5 - cy) <= rr;
            };
            auto ring = [&] (int x, int y, int w, int h, auto keep)
            {
                const double rr = std::min (w, h) / 2.0;
                for (int py = std::max (y, 0); py < std::min (y + h, H); ++py)
                    for (int px = x; px < x + w; ++px)
                        if (inRR (px, py, x, y, w, h, rr) && ! inRR (px, py, x + P, y + P, w - 2 * P, h - 2 * P, rr - P) && keep (px, py))
                            set (px, py, 1);
            };
            auto all = [] (int, int) { return true; };
            auto bar = [&] (int x, int y, int w, int h) { for (int yy = y; yy < y + h; ++yy) for (int xx = x; xx < x + w; ++xx) set (xx, yy, 1); };
            auto arch = [&] (int ax, int w) { ring (ax, top, w, xh + w, all); };
            int x = MK + xh;
            {   // s: two equal rings, the lower one the upper turned half round
                const int a = (H + P) >> 1, hk = (W + 1) / 2;
                const double m2 = x + W / 2.0;
                ring (x, 0, W, a, [&] (int px, int py) { return px < m2 || py < hk; });
                ring (x, H - a, W, a, [&] (int px, int py) { return px >= m2 || py >= H - hk; });
                x += W + G;
            }
            bar (x, 0, P, H); arch (x, W); x += W + G;                                   // h
            auto letterA = [&] { ring (x, top, W, xh, all); bar (x + W - P, top, P, xh); x += W + G; };
            letterA();
            bar (x, top, P, xh); arch (x, Wm); arch (x + Wm - P, Wm); x += 2 * Wm - P + G;   // m
            bar (x, 0, P, H); ring (x, top, W, xh, all); x += W + G;                     // b
            bar (x, top, P, xh); bar (x, top - 2 * P, P, P); x += P + G;                 // i
            {   // k: stem and two 45 degree arms meeting at half x-height
                bar (x, 0, P, H);
                const int ym = H - xh / 2, n = ym - top;
                for (int i = 0; i < n; ++i)
                {
                    bar (x + P + i, ym - 1 - i, P + 1, 1);
                    if (ym + i < H)
                        bar (x + P + i, ym + i, P + 1, 1);
                }
                x += 2 * P + n + G;
            }
            letterA();
            l.w = x - G;
            return l;
        }
        const LogoMask& logoMask() { static const LogoMask mask = makeLogo(); return mask; }
    }

    namespace
    {
        std::array<juce::uint32, kNumInks> makeDefaultPalette()
        {
            std::array<juce::uint32, kNumInks> p {};
            std::copy (std::begin (kDefaultPalette), std::end (kDefaultPalette), p.begin());
            return p;
        }

        // A darker shade of c: brightness times v, saturation times s.
        juce::uint32 shade (juce::uint32 c, float s, float v)
        {
            const auto colour = juce::Colour (c);
            return juce::Colour (colour.getHue(), juce::jlimit (0.0f, 1.0f, colour.getSaturation() * s),
                                 colour.getBrightness() * v, 1.0f).getARGB() | 0xff000000;
        }
    }

    juce::uint32 defaultArgb (int ink) { return kDefaultPalette[ink & 31]; }

    int glyph5Row (juce::juce_wchar c, int r)
    {
        const auto& g = fonts().g5[(size_t) (c > 0 && c < 128 ? c : ' ')];
        int bits = 0;
        for (int n = 0; n < 5; ++n)
            if ((g[(size_t) r] >> (4 - n)) & 1)
                bits |= 1 << n;
        return bits;
    }

    void setLettering (std::shared_ptr<const Font5Rows> font) { lettering() = std::move (font); }

    Palette::Palette() : inks (makeDefaultPalette()), base (makeDefaultPalette()) {}

    void Palette::setBackdrop (const juce::Image& art, juce::uint32 seeThroughMask)
    {
        if (art.isValid() && seeThroughMask != 0)
        {
            // Flattened onto black once, so toImage copies opaque pixels.
            backdropArt = juce::Image (juce::Image::ARGB, art.getWidth(), art.getHeight(), false, juce::SoftwareImageType());
            juce::Graphics g (backdropArt);
            g.fillAll (juce::Colours::black);
            g.drawImageAt (art, 0, 0);
            seeThroughInks = seeThroughMask;
        }
        else
        {
            backdropArt = {};
            seeThroughInks = 0;
        }
        ++changes;
    }

    void Palette::setBase (const std::array<juce::uint32, kNumInks>& skinInks)
    {
        if (skinInks == base)
            return;
        base = skinInks;
        const auto display = tintedDisplay, led = tintedLed;
        tintedDisplay = tintedLed = 1;  // forces setTint to rebuild from the new base
        setTint (display, led);
    }

    const Palette& Palette::standard()
    {
        static const Palette p;
        return p;
    }

    void Palette::setTint (juce::uint32 displayOn, juce::uint32 ledOn)
    {
        displayOn = displayOn == 0 ? 0 : (displayOn | 0xff000000);
        ledOn = ledOn == 0 ? 0 : (ledOn | 0xff000000);
        if (displayOn == tintedDisplay && ledOn == tintedLed)
            return;
        tintedDisplay = displayOn;
        tintedLed = ledOn;
        inks = base;
        // The default ramps: halo about 0.6 and unlit about 0.19 of the lit
        // brightness, a little more saturated; the unlit LED about 0.35.
        if (displayOn != 0)
        {
            inks[VON] = displayOn;
            inks[VHALO] = shade (displayOn, 1.12f, 0.6f);
            inks[VOFF] = shade (displayOn, 1.12f, 0.19f);
        }
        if (ledOn != 0)
        {
            inks[LED_ON] = ledOn;
            inks[LED_OFF] = shade (ledOn, 1.09f, 0.35f);
        }
        ++changes;
    }

    void drawOverlay (juce::Image& dest, juce::Point<int> destOrigin, const juce::Image& source,
                      juce::Point<int> canvasOrigin, int zoomHalves)
    {
        zoomHalves = std::max (2, zoomHalves);
        const auto out = Canvas::outputArea ({ canvasOrigin.x, canvasOrigin.y, source.getWidth(), source.getHeight() },
                                             zoomHalves);
        const juce::Image::BitmapData src (source, juce::Image::BitmapData::readOnly);
        juce::Image::BitmapData data (dest, juce::Image::BitmapData::readWrite);
        for (int y = out.getY(); y < out.getBottom(); ++y)
        {
            const int dy = y - destOrigin.y;
            const int sy = y * 2 / zoomHalves - canvasOrigin.y;
            if (dy < 0 || dy >= dest.getHeight() || sy < 0 || sy >= source.getHeight())
                continue;
            for (int x = out.getX(); x < out.getRight(); ++x)
            {
                const int dx = x - destOrigin.x;
                const int sx = x * 2 / zoomHalves - canvasOrigin.x;
                if (dx < 0 || dx >= dest.getWidth() || sx < 0 || sx >= source.getWidth())
                    continue;
                const auto c = src.getPixelColour (sx, sy);
                if (c.getAlpha() != 0)
                    data.setPixelColour (dx, dy, c);
            }
        }
    }

    Canvas::Canvas (int width, int height) : w (width), h (height), cx1 (width), cy1 (height), px ((size_t) (width * height), BLK) {}

    void Canvas::fill (int x, int y, int width, int height, int ink)
    {
        const int x0 = std::max (0, x), y0 = std::max (0, y);
        const int x1 = std::min (w, x + width), y1 = std::min (h, y + height);
        for (int yy = y0; yy < y1; ++yy)
            std::fill (px.begin() + yy * w + x0, px.begin() + yy * w + std::max (x0, x1), (uint8_t) ink);
    }

    int Canvas::ramp (std::initializer_list<int> inks, double f, int x, int y)
    {
        const int n = (int) inks.size();
        f = std::clamp (f, 0.0, 1.0);
        const double v = f * (n - 1);
        const int i = (int) std::floor (v);
        const int step = (v - i) * 16.0 > kBayer[y & 3][x & 3] ? 1 : 0;
        return *(inks.begin() + std::min (n - 1, i + step));
    }

    void Canvas::text5 (const juce::String& s, int x, int y, int ink)
    {
        for (auto c : s)
        {
            const auto* g = glyph5 (c);
            for (int i = 0; i < 7; ++i)
                for (int b = 0; b < 5; ++b)
                    if (dot5 (g, i, b))
                        put (x + b, y + i, ink);
            x += 6;
        }
    }

    void Canvas::text3 (const juce::String& s, int x, int y, int ink)
    {
        for (auto c : s.toUpperCase())
        {
            const auto bits = fonts().g3[(size_t) (c > 0 && c < 128 ? c : ' ')];
            for (int i = 0; i < 15; ++i)
                if ((bits >> i) & 1)
                    put (x + i % 3, y + i / 3, ink);
            x += 4;
        }
    }

    namespace
    {
        const Glyph7& glyph7 (juce::juce_wchar c)
        {
            if (c >= 'a' && c <= 'z')
                c -= 'a' - 'A';
            const auto& g = fonts().g7[(size_t) (c > 0 && c < 128 ? c : ' ')];
            return g.width > 0 ? g : fonts().g7[(size_t) ' '];
        }
    }

    void Canvas::logoMark (int x, int y, int look)
    {
        // The mark is the first kLogoH columns of the logo mask.
        const auto& mask = logoMask();
        for (int i = 0; i < kLogoH; ++i)
            for (int j = 0; j < kLogoH; ++j)
                if (mask.px[i][j] != 0)
                {
                    const int ink = look == 1 ? (int) BLK
                                  : look == 3 ? (int) LED_ON
                                              : (int) WH;
                    fill (x + j, y + i, 1, 1, ink);
                }
    }

    void Canvas::logoWord (const juce::String& s, int x, int y, int k, int look)
    {
        // The panel print, each dot a k x k block, shaded top to bottom like the mark.
        k = std::max (1, k);
        const int wordH = 7 * k;
        for (auto c : s)
        {
            const auto& g = glyph7 (c);
            for (int i = 0; i < 7; ++i)
                for (int b = 0; b < g.width; ++b)
                    if ((g.rows[(size_t) i] >> b) & 1)
                        for (int dy = 0; dy < k; ++dy)
                            for (int dx = 0; dx < k; ++dx)
                            {
                                const int oy = i * k + dy, ox = x + b * k + dx;
                                const double f = oy / (double) (wordH - 1);
                                const int ink = look == 1 ? (int) BLK
                                              : look == 2 ? ramp ({ WH, WH, WH, LT }, f, ox, oy)
                                              : look == 3 ? ramp ({ LED_ON, LED_ON, LED_OFF }, f, ox, oy)
                                                          : ramp ({ WH, LT, LT, MID, D3 }, f, ox, oy);
                                fill (ox, y + oy, 1, 1, ink);
                            }
            x += (g.width + 2) * k;
        }
    }

    void Canvas::text7 (const juce::String& s, int x, int y, int ink, int gap)
    {
        for (auto c : s)
        {
            const auto& g = glyph7 (c);
            for (int i = 0; i < 7; ++i)
                for (int b = 0; b < g.width; ++b)
                    if ((g.rows[(size_t) i] >> b) & 1)
                        put (x + b, y + i, ink);
            x += g.width + gap;
        }
    }

    void Canvas::text7Box (const juce::String& s, int x, int y,
                           int boxWidth, int boxHeight, int ink, int gap)
    {
        int minX = width7 (s, gap), maxX = -1;
        int minY = 7, maxY = -1, advance = 0;

        for (auto c : s)
        {
            const auto& g = glyph7 (c);
            for (int i = 0; i < 7; ++i)
                for (int b = 0; b < g.width; ++b)
                    if ((g.rows[(size_t) i] >> b) & 1)
                    {
                        minX = std::min (minX, advance + b);
                        maxX = std::max (maxX, advance + b);
                        minY = std::min (minY, i);
                        maxY = std::max (maxY, i);
                    }
            advance += g.width + gap;
        }

        if (maxX < minX || maxY < minY)
            return;

        text7 (s,
               x + (boxWidth - (maxX - minX + 1)) / 2 - minX,
               y + (boxHeight - (maxY - minY + 1)) / 2 - minY,
               ink, gap);
    }

    int Canvas::width7 (const juce::String& s, int gap)
    {
        int width = 0;
        for (auto c : s)
            width += glyph7 (c).width + gap;
        return std::max (0, width - gap);
    }

    void Canvas::vfd (int x, int y, const juce::String& line0, const juce::String& line1, int columns, int k)
    {
        vfd (x, y, juce::StringArray { line0, line1 }, columns, k);
    }

    void Canvas::vfd (int x, int y, const juce::StringArray& lines, int columns, int k)
    {
        // Match the pixel phase of the main display.
        if (k == 1)
        {
            if ((x & 1) == 0) ++x;
            if ((y & 1) == 0) ++y;
        }

        for (int li = 0; li < lines.size(); ++li)
        {
            const auto s = lines[li].paddedRight (' ', columns).substring (0, columns);
            for (int ci = 0; ci < columns; ++ci)
            {
                const auto* g = glyph5 (s[ci]);
                for (int i = 0; i < 7; ++i)
                    for (int b = 0; b < 5; ++b)
                    {
                        const int ink = dot5 (g, i, b) ? VON : VOFF;
                        for (int dy = 0; dy < k; ++dy)
                            for (int dx = 0; dx < k; ++dx)
                                put (x + (ci * 6 + b) * k + dx, y + (li * 9 + i) * k + dy, ink);
                    }
            }
        }
    }

    void Canvas::vfdBox (int x, int y, int width, int height,
                         const juce::StringArray& lines,
                         int columns, int rows)
    {
        fill (x, y, width, height, BLK);

        juce::StringArray cells;
        for (int i = 0; i < rows; ++i)
            cells.add (i < lines.size() ? lines[i] : juce::String());

        const int gridW = columns * 6 - 1;
        const int gridH = rows * 9 - 2;

        vfd (x + (width - gridW) / 2,
             y + (height - gridH) / 2,
             cells, columns);
    }

    int Canvas::logoWidth (int k) { return logoMask().w * k; }
    int Canvas::logoHeight (int k) { return kLogoH * k; }

    void Canvas::logo (int x, int y, int k, int look)
    {
        const auto& mask = logoMask();
        for (int i = 0; i < kLogoH; ++i)
            for (int j = 0; j < mask.w; ++j)
                if (mask.px[i][j] != 0)
                {
                    const double f = i / (double) (kLogoH - 1);
                    const int ink = look == 1 ? (int) BLK
                                  : look == 2 ? ramp ({ WH, WH, WH, LT }, f, j, i)
                                  : look == 3 ? ramp ({ LED_ON, LED_ON, LED_OFF }, f, j, i)
                                              : ramp ({ WH, LT, LT, MID, D3 }, f, j, i);
                    const int markInk = look == 1 ? (int) BLK
                                      : look == 3 ? (int) LED_ON
                                                  : (int) WH;
                    fill (x + j * k, y + i * k, k, k,
                          j < kLogoH ? markInk : ink);
                }
    }

    void Canvas::plate()
    {
        // Spun metal: restrained grain in rings around the centre (squashed a
        // little vertically to suit the wide panel), catching the light in a
        // soft cross, over the top-to-bottom shading.
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x)
            {
                const double dx = x - w * 0.5, dy = (y - h * 0.5) * 1.2;
                const double ring = hash (std::floor (std::sqrt (dx * dx + dy * dy)));
                const double sheen = 0.05 * std::cos (2.0 * std::atan2 (dy, dx));
                const double f = 0.55 - 0.45 * y / h + 0.03 * (ring - 0.5) + sheen;
                put (x, y, ramp ({ BLK, D1, D2, D3 }, f, x, y));
            }
        fill (0, 0, w, 1, MID);
        fill (0, h - 1, w, 1, BLK);
    }

    void Canvas::band (int x, int y, int width)
    {
        fill (x, y, width, bandHeight - 1, D1);
        fill (x, y + bandHeight - 1, width, 1, BLK);
    }

    void Canvas::headerBand (int x, int y, int width, int textWidth, int style, int tint)
    {
        if (style <= 0 || style == 8)
        {
            band (x, y, width);
            if (style == 8)
                fill (x, y + bandHeight - 2, width, 1, LED_ON);
            return;
        }
        static const int fills[] = { NAVY, NAVY, NAVY, WOOD_DK, VOFF, LED_OFF, LT, LT, D1, LED_ON };
        const int ink = tint >= 0 ? tint : fills[std::clamp (style, 0, 9)];
        const int solid = style == 1 ? width : std::min (width, textWidth + 10);
        fill (x, y, solid, bandHeight - 1, ink);
        const int fade = std::min (width - solid, 40);
        for (int dx = 0; dx < width - solid; ++dx)
            for (int row = 0; row < bandHeight - 1; ++row)
            {
                const int cx = x + solid + dx, cy = y + row;
                const double f = (dx + 0.5) / std::max (1, fade);
                put (cx, cy, dx >= fade ? (int) BLK
                                 : ink == LT ? ramp ({ LT, MID, D3, D2, BLK }, f, cx, cy)
                                 : ink == LED_ON ? ramp ({ LED_ON, LED_OFF, BLK }, f, cx, cy)
                                                 : ramp ({ ink, (int) BLK }, f, cx, cy));
            }
        fill (x, y + bandHeight - 1, width, 1, BLK);
    }

    void Canvas::frame (int x, int y, int width, int height, int ink)
    {
        fill (x, y, width, 1, ink);
        fill (x, y + height - 1, width, 1, ink);
        fill (x, y, 1, height, ink);
        fill (x + width - 1, y, 1, height, ink);
    }

    void Canvas::well (int x, int y, int width, int height)
    {
        fill (x, y, width, height, D2);
        fill (x, y, width, 1, D3);
        fill (x, y, 1, height, D3);
        fill (x, y + height - 1, width, 1, BLK);
        fill (x + width - 1, y, 1, height, BLK);
    }

    void Canvas::selectorWell (int x, int y, int width, int height)
    {
        // Broad mechanical face, one thin bevel.
        fill (x, y, width, height, KEY_FACE);
        fill (x, y, width, 1, D3);
        fill (x, y, 1, height, D3);
        fill (x, y + height - 1, width, 1, BLK);
        fill (x + width - 1, y, 1, height, BLK);

        // Low-contrast edge texture only.
        if (width > 4 && height > 4)
            for (int dx = 1; dx < width - 1; ++dx)
                put (x + dx, y + 1,
                     ramp ({ KEY_FACE, KEY_EDGE },
                           0.5, x + dx, y + 1));
    }

    void Canvas::led (int x, int y, bool on)
    {
        fill (x, y, 4, 3, on ? LED_ON : LED_OFF);
        if (on)
            put (x + 1, y, WH);
    }

    void Canvas::button (int x, int y, int width, const juce::String& label, bool on, bool withLed)
    {
        if (withLed)
            led (x + (width >> 1) - 2, y - 8, on);

        const bool lit = on && ! withLed;
        const int bh = buttonHeight;

        fill (x - 1, y - 1, width + 2, bh + 2, BLK);

        if (lit)
        {
            fill (x, y, width, bh, GOLD);
            fill (x, y + bh - 1, width, 1, GOLD_DIM);
            fill (x + width - 1, y, 1, bh, GOLD_DIM);
        }
        else
            selectorWell (x, y, width, bh);

        text7Box (label, x + 1, y + 1,
                  width - 2, bh - 2,
                  lit ? D1 : (on ? WH : LT));
    }

    void Canvas::line (int x0, int y0, int x1, int y1, int ink)
    {
        const int n = std::max (std::abs (x1 - x0), std::abs (y1 - y0));
        if (n == 0)
        {
            put (x0, y0, ink);
            return;
        }
        for (int i = 0; i <= n; ++i)
            put (jsRound (x0 + (double) (x1 - x0) * i / n), jsRound (y0 + (double) (y1 - y0) * i / n), ink);
    }

    static void drawKnobBody (Canvas& canvas, int cx, int cy, int r, int capR, bool enabled)
    {
        const bool large = r >= 15;
        const int tickR = r + (large ? 4 : 3);
        const double pi = juce::MathConstants<double>::pi;
        for (int k = 0; k <= 10; ++k)
        {
            const double a = (-135.0 + 27.0 * k) * pi / 180.0;
            canvas.put (cx + jsRound (std::sin (a) * tickR), cy - jsRound (std::cos (a) * tickR), enabled ? MID : D3);
        }
        canvas.circle (cx + 1, cy + 1, r, [] (int, int, int) { return (int) BLK; });
        canvas.circle (cx, cy, r, [&] (int dx, int dy, int d)
        {
            return d > (r - 1) * (r - 1) ? (int) BLK : Canvas::ramp ({ BLK, D1, D2, D3, MID }, 0.42 - (dx + dy) / (2.6 * r), cx + dx, cy + dy);
        });
        const double capScale = 15.0 * capR / 7.0;
        // Cap: a symmetric pixel disc (radius capR + 0.5) with a 1px dark rim, so it
        // reads as a round circle in the middle of the knob.
        const double capIn = (capR - 0.5) * (capR - 0.5), capOut = (capR + 0.5) * (capR + 0.5);
        canvas.circle (cx, cy, capR + 1, [&] (int dx, int dy, int d)
        {
            if (d > capOut)
                return -1;
            if (d > capIn)
                return (int) BLK;
            return enabled ? Canvas::ramp ({ D3, MID, LT, WH }, 0.5 - (dx + dy) / capScale, cx + dx, cy + dy)
                           : Canvas::ramp ({ D2, D3, MID }, 0.5 - (dx + dy) / capScale, cx + dx, cy + dy);
        });
    }

    void Canvas::knob (int cx, int cy, int r, float value, bool enabled)
    {
        const int capR = r >= 15 ? 7 : r >= 13 ? 6 : 5;
        constexpr int cachedRadius = 13;
        constexpr int padding = cachedRadius + 3;
        constexpr int side = 2 * padding + 1;
        if (r == cachedRadius)
        {
            // The face is independent of the pointer. Each 4x4 dither phase
            // and enabled state has its own indexed sprite.
            struct Sprite
            {
                struct Span { uint8_t x, y, length; };
                std::array<uint8_t, side * side> pixels;
                std::vector<Span> spans;
            };
            static const auto sprites = []
            {
                constexpr int transparent = 255;
                std::array<Sprite, 32> result;
                Canvas art (side + 3, side + 3);
                for (int i = 0; i < (int) result.size(); ++i)
                {
                    const int phaseX = i & 3, phaseY = (i >> 2) & 3;
                    art.fill (0, 0, art.width(), art.height(), transparent);
                    drawKnobBody (art, padding + phaseX, padding + phaseY, cachedRadius, 6, i >= 16);
                    auto& sprite = result[(size_t) i];
                    for (int y = 0; y < side; ++y)
                    {
                        const auto* row = art.pixels().data() + (y + phaseY) * art.width() + phaseX;
                        std::copy_n (row, side, sprite.pixels.data() + y * side);
                        int x = 0;
                        while (x < side)
                        {
                            if (row[x] == transparent)
                            {
                                ++x;
                                continue;
                            }
                            const int start = x;
                            while (x < side && row[x] != transparent)
                                ++x;
                            sprite.spans.push_back ({ (uint8_t) start, (uint8_t) y, (uint8_t) (x - start) });
                        }
                    }
                }
                return result;
            }();
            const auto& sprite = sprites[(size_t) ((enabled ? 16 : 0) + (cy & 3) * 4 + (cx & 3))];
            const int left = cx - padding, top = cy - padding;
            for (const auto span : sprite.spans)
            {
                const int y = top + span.y;
                if (y >= cy0 && y < cy1)
                {
                    const int x = left + span.x;
                    const int start = std::max (x, cx0), end = std::min (x + span.length, cx1);
                    if (start < end)
                        std::memcpy (px.data() + y * w + start,
                                     sprite.pixels.data() + span.y * side + start - left,
                                     (size_t) (end - start));
                }
            }
        }
        else
        {
            drawKnobBody (*this, cx, cy, r, capR, enabled);
        }

        const double pi = juce::MathConstants<double>::pi;
        const double a = (-135.0 + 270.0 * juce::jlimit (0.0f, 1.0f, value)) * pi / 180.0;
        line (cx + jsRound (std::sin (a) * (capR + 1)), cy - jsRound (std::cos (a) * (capR + 1)),
              cx + jsRound (std::sin (a) * (r - 2)), cy - jsRound (std::cos (a) * (r - 2)), enabled ? WH : MID);
    }

    void Canvas::bandLabel (const juce::String& s, int cx, int bandY, bool reversed, bool enabled, int gap)
    {
        const int tw = width7 (s, gap);
        if (reversed)
        {
            fill (cx - (tw >> 1) - 1, bandY, tw + 2, bandHeight - 1, LT);  // 1 px pad: clear of every section frame
            text7 (s, cx - (tw >> 1), bandY + 2, D1, gap);
        }
        else
        {
            text7 (s, cx - (tw >> 1), bandY + 2, enabled ? LT : D3, gap);
        }
    }

    juce::Image Canvas::toImage (int zoomHalves, const Palette& palette) const
    {
        juce::Image image;
        toImage (image, zoomHalves, palette);
        return image;
    }

    void Canvas::toImage (juce::Image& image, int zoomHalves, const Palette& palette) const
    {
        zoomHalves = std::max (2, zoomHalves);
        const int outW = w * zoomHalves / 2;
        const int outH = h * zoomHalves / 2;
        if (! image.isValid() || image.getWidth() != outW || image.getHeight() != outH
            || image.getFormat() != juce::Image::ARGB)
            image = juce::Image (juce::Image::ARGB, outW, outH, false, juce::SoftwareImageType());
        toImage (image, zoomHalves, { 0, 0, w, h }, palette);
    }

    juce::Rectangle<int> Canvas::outputArea (juce::Rectangle<int> area, int zoomHalves)
    {
        zoomHalves = std::max (2, zoomHalves);
        // Output pixel x shows source pixel x * 2 / zoomHalves.
        const int x0 = area.getX() * zoomHalves / 2, y0 = area.getY() * zoomHalves / 2;
        const int x1 = (area.getRight() * zoomHalves + 1) / 2, y1 = (area.getBottom() * zoomHalves + 1) / 2;
        return { x0, y0, x1 - x0, y1 - y0 };
    }

    void Canvas::toImage (juce::Image& image, int zoomHalves, juce::Rectangle<int> area, const Palette& palette) const
    {
        zoomHalves = std::max (2, zoomHalves);
        const auto out = outputArea (area, zoomHalves).getIntersection ({ 0, 0, image.getWidth(), image.getHeight() });
        if (out.isEmpty())
            return;

        std::array<juce::PixelARGB, kNumInks> colours;
        for (int i = 0; i < kNumInks; ++i)
        {
            const auto c = palette.argb (i);
            colours[(size_t) i].setARGB (0xff, (juce::uint8) (c >> 16), (juce::uint8) (c >> 8), (juce::uint8) c);
        }
        // Nearest neighbour; at 1.5x every other source pixel is two output pixels wide.
        std::vector<int> sourceX ((size_t) out.getWidth());
        for (int x = 0; x < out.getWidth(); ++x)
            sourceX[(size_t) x] = (out.getX() + x) * 2 / zoomHalves;
        juce::Image::BitmapData data (image, out.getX(), out.getY(), out.getWidth(), out.getHeight(),
                                      juce::Image::BitmapData::writeOnly);
        const auto& art = palette.backdrop();
        const juce::uint32 clear = art.getWidth() == w && art.getHeight() == h ? palette.seeThrough() : 0u;
        std::unique_ptr<juce::Image::BitmapData> artData;
        if (clear != 0)
            artData = std::make_unique<juce::Image::BitmapData> (art, juce::Image::BitmapData::readOnly);
        for (int y = 0; y < out.getHeight(); ++y)
        {
            auto* dest = data.getLinePointer (y);
            const int sy = (out.getY() + y) * 2 / zoomHalves;
            const auto* row = &px[(size_t) (sy * w)];
            const auto* artRow = clear != 0 ? reinterpret_cast<const juce::PixelARGB*> (artData->getLinePointer (sy)) : nullptr;
            for (int x = 0; x < out.getWidth(); ++x)
            {
                const int sx = sourceX[(size_t) x];
                const auto ink = row[sx];
                *reinterpret_cast<juce::PixelARGB*> (dest) = clear != 0 && ((clear >> ink) & 1u) != 0
                                                                  ? artRow[sx] : colours[ink];
                dest += data.pixelStride;
            }
        }
    }
}
