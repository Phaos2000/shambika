// Modified 2026 by Phaos: new file, part of Shambika (based on eureka).

#include "InfoOverlay.h"

#include "CharLcd.h"
#include "Credits.h"
#include "Extras.h"
#include "PageModel.h"
#include "ShambikaHelp.h"

namespace ambika_plugin
{
    namespace
    {
        enum Role { Ground, Face, Rule, Text, Dim, Heading, Accent, SelBg, SelText, Thumb };

        // Sizes in base pixels per theme.
        struct Metrics
        {
            int margin, band, key, topicW, topicRow, line, bar, gap;
        };
        constexpr Metrics kPixelMetrics { 6, 12, 18, 124, 13, 10, 6, 8 };
        constexpr Metrics kPanelMetrics { 26, 16, 16, 200, 18, 12, 8, 12 };

        juce::StringArray wrapText (const juce::String& text, int columns)
        {
            juce::StringArray out;
            columns = juce::jmax (8, columns);
            auto words = juce::StringArray::fromTokens (text, " ", "");
            words.removeEmptyStrings();
            juce::String line;
            for (auto word : words)
            {
                while (word.length() > columns)
                {
                    if (line.isNotEmpty()) { out.add (line); line = {}; }
                    out.add (word.substring (0, columns));
                    word = word.substring (columns);
                }
                if (line.isEmpty())
                    line = word;
                else if (line.length() + 1 + word.length() <= columns)
                    line << " " << word;
                else
                {
                    out.add (line);
                    line = word;
                }
            }
            if (line.isNotEmpty())
                out.add (line);
            return out;
        }

        // The two fonts have no accented letters: an acute accent is two dots
        // over the plain letter, above the cell for a capital (the rows above
        // a text line are free). Returns the plain letter and where the dots go.
        juce::juce_wchar plainLetter (juce::juce_wchar c, int& accentTop)
        {
            accentTop = 0;
            if (c == 0xC9) { accentTop = -3; return 'E'; }
            if (c == 0xE9) { accentTop = 0; return 'e'; }
            accentTop = -100;
            return c;
        }

        const void* helpResource (const juce::String& filename, int& size)
        {
            for (int i = 0; i < ShambikaHelp::namedResourceListSize; ++i)
                if (filename == ShambikaHelp::originalFilenames[i])
                    return ShambikaHelp::getNamedResource (ShambikaHelp::namedResourceList[i], size);
            size = 0;
            return nullptr;
        }
    }

    //==========================================================================
    // Painters: the same few parts drawn in each theme's own way, at 1x.

    struct InfoOverlay::Painter
    {
        virtual ~Painter() = default;
        virtual void fill (int role, int x, int y, int w, int h) = 0;
        virtual void frame (int role, int x, int y, int w, int h) = 0;
        virtual void text (const juce::String& s, int x, int y, int role) = 0;  // 5x7 cells, 6 px apart
        virtual void band (int x, int y, int w, const juce::String& title) = 0;
        virtual void key (int x, int y, int w, const juce::String& label, bool lit) = 0;
        virtual juce::Point<int> logo (int x, int y, bool measureOnly) = 0;  // its size
        // Text with every font pixel k x k (headings, ABOUT).
        virtual void textK (const juce::String& s, int x, int y, int role, int k) = 0;
        // The logo blown up k times; its size.
        virtual juce::Point<int> logoK (int x, int y, int k, bool measureOnly) = 0;
        virtual juce::Image finish() = 0;
        Metrics m;
    };

    struct InfoOverlay::PixelPainter final : Painter
    {
        PixelPainter (const Style& s) : style (s), canvas (s.baseWidth, s.baseHeight) { m = kPixelMetrics; }

        static int ink (int role)
        {
            using namespace pixel;
            static const int inks[] = { BLK, D1, D3, LT, MID, VON, GOLD, D3, WH, MID };
            return inks[role];
        }
        void fill (int role, int x, int y, int w, int h) override { canvas.fill (x, y, w, h, ink (role)); }
        void frame (int role, int x, int y, int w, int h) override { canvas.frame (x, y, w, h, ink (role)); }
        void text (const juce::String& s, int x, int y, int role) override
        {
            for (int k = 0; k < s.length(); ++k, x += 6)
            {
                int accent = 0;
                const auto c = plainLetter (s[k], accent);
                canvas.text5 (juce::String::charToString (c), x, y, ink (role));
                if (accent > -100)
                {
                    canvas.put (x + 3, y + accent, ink (role));
                    canvas.put (x + 2, y + accent + 1, ink (role));
                }
            }
        }
        void band (int x, int y, int w, const juce::String& title) override
        {
            using namespace pixel;
            static const int titleInks[] = { LT, WH, WH, GOLD, VON, WH, BLK, LED_OFF, WH, WH };
            const int styleIndex = juce::jlimit (0, 9, style.headerStyle);
            canvas.headerBand (x, y, w, Canvas::width7 (title) + 4, styleIndex);
            canvas.text7 (title, x + 4, y + 2, titleInks[styleIndex]);
        }
        void key (int x, int y, int w, const juce::String& label, bool lit) override
        {
            canvas.button (x, y, w, label, lit, false);
        }
        // Draws into a scratch canvas, then copies every pixel k x k.
        void blit (const pixel::Canvas& scratch, int x, int y, int k, int skipInk)
        {
            for (int yy = 0; yy < scratch.height(); ++yy)
                for (int xx = 0; xx < scratch.width(); ++xx)
                    if (const int v = scratch.at (xx, yy); v != skipInk)
                        canvas.fill (x + xx * k, y + yy * k, k, k, v);
        }
        void textK (const juce::String& s, int x, int y, int role, int k) override
        {
            if (k <= 1) { text (s, x, y, role); return; }
            pixel::Canvas scratch (juce::jmax (1, s.length() * 6), 10);
            scratch.fill (0, 0, scratch.width(), 10, pixel::NAVY);
            PixelPainter inner (style);
            for (int i = 0; i < s.length(); ++i)
            {
                int accent = 0;
                const auto c = plainLetter (s[i], accent);
                scratch.text5 (juce::String::charToString (c), i * 6, 3, ink (role));
                if (accent > -100)
                {
                    scratch.put (i * 6 + 3, 3 + accent, ink (role));
                    scratch.put (i * 6 + 2, 4 + accent, ink (role));
                }
            }
            blit (scratch, x, y - 3 * k, k, pixel::NAVY);
        }
        juce::Point<int> logoK (int x, int y, int k, bool measureOnly) override
        {
            using pixel::Canvas;
            const juce::String name ("SHAMBIKA");
            const int markH = Canvas::logoHeight(), wordW = Canvas::logoWordWidth (name, 2), gap = 3;
            const int w = juce::jmax (markH, wordW), h = markH + gap + 14;
            if (! measureOnly)
            {
                Canvas scratch (w, h);
                scratch.fill (0, 0, w, h, pixel::NAVY);
                scratch.logoMark ((w - markH) / 2, 0, style.logoLook);
                scratch.logoWord (name, (w - wordW) / 2, markH + gap, 2, style.logoLook);
                blit (scratch, x, y, k, pixel::NAVY);
            }
            return { w * k, h * k };
        }
        juce::Point<int> logo (int x, int y, bool measureOnly) override
        {
            using pixel::Canvas;
            const juce::String name ("SHAMBIKA");
            const int markH = Canvas::logoHeight(), wordW = Canvas::logoWordWidth (name, 2), gap = 3;
            const int w = juce::jmax (markH, wordW), h = markH + gap + 14;
            if (! measureOnly)
            {
                canvas.logoMark (x + (w - markH) / 2, y, style.logoLook);
                canvas.logoWord (name, x + (w - wordW) / 2, y + markH + gap, 2, style.logoLook);
            }
            return { w, h };
        }
        juce::Image finish() override
        {
            return canvas.toImage (2, style.palette != nullptr ? *style.palette : pixel::Palette::standard());
        }

        const Style& style;
        pixel::Canvas canvas;
    };

    struct InfoOverlay::PanelPainter final : Painter
    {
        PanelPainter (const Style& s)
            : style (s), image (juce::Image::ARGB, s.baseWidth, s.baseHeight, true), g (image)
        {
            m = kPanelMetrics;
            g.setImageResamplingQuality (juce::Graphics::lowResamplingQuality);
        }

        juce::Colour colour (int role) const
        {
            switch (role)
            {
                case Ground:  return style.ground;
                case Face:    return style.face;
                case Rule:    return style.rule;
                case Text:    return style.text;
                case Dim:     return style.dim;
                case Heading: return style.heading;
                case Accent:  return style.accent;
                case SelBg:   return style.keyLit;
                case SelText: return style.keyLitText;
                default:      return style.dim;
            }
        }
        void fill (int role, int x, int y, int w, int h) override { g.setColour (colour (role)); g.fillRect (x, y, w, h); }
        void frame (int role, int x, int y, int w, int h) override { g.setColour (colour (role)); g.drawRect (x, y, w, h, 1); }
        void text (const juce::String& s, int x, int y, int role) override
        {
            g.setColour (colour (role));
            for (int k = 0; k < s.length(); ++k)
            {
                int accent = 0;
                const auto c = plainLetter (s[k], accent);
                if (accent > -100)
                {
                    g.fillRect (x + k * 6 + 3, y + accent, 1, 1);
                    g.fillRect (x + k * 6 + 2, y + accent + 1, 1, 1);
                }
                const auto rows = char_lcd::glyph (c == '\\' ? (uint8_t) 6 : (uint8_t) juce::jlimit (0, 255, (int) c));
                for (int r = 0; r < 7; ++r)
                    for (int n = 0; n < 5; ++n)
                        if ((rows[(size_t) r] >> n) & 1)
                            g.fillRect (x + k * 6 + n, y + r, 1, 1);
            }
        }
        void band (int x, int y, int w, const juce::String& title) override
        {
            g.setColour (style.strip);
            g.fillRect (x, y, w, m.band - 1);
            text (title, x + 6, y + 4, Text);
        }
        void key (int x, int y, int w, const juce::String& label, bool lit) override
        {
            g.setColour (lit ? style.keyLit : style.key);
            g.fillRect (x, y, w, m.key);
            if (! lit)
            {
                g.setColour (style.rule);
                g.drawRect (x, y, w, m.key, 1);
            }
            text (label, x + (w - (label.length() * 6 - 1)) / 2, y + (m.key - 7) / 2, lit ? SelText : Text);
        }
        void textK (const juce::String& s, int x, int y, int role, int k) override
        {
            g.setColour (colour (role));
            for (int i = 0; i < s.length(); ++i)
            {
                int accent = 0;
                const auto c = plainLetter (s[i], accent);
                const int cx = x + i * 6 * k;
                if (accent > -100)
                {
                    g.fillRect (cx + 3 * k, y + accent * k, k, k);
                    g.fillRect (cx + 2 * k, y + (accent + 1) * k, k, k);
                }
                const auto rows = char_lcd::glyph ((uint8_t) juce::jlimit (0, 255, (int) c));
                for (int rr = 0; rr < 7; ++rr)
                    for (int n = 0; n < 5; ++n)
                        if ((rows[(size_t) rr] >> n) & 1)
                            g.fillRect (cx + n * k, y + rr * k, k, k);
            }
        }
        juce::Point<int> logoK (int x, int y, int k, bool measureOnly) override
        {
            if (! style.logo.isValid())
                return { 0, 0 };
            const int w = style.logo.getWidth() * k, h = style.logo.getHeight() * k;
            if (! measureOnly)
                g.drawImage (style.logo, x, y, w, h, 0, 0, style.logo.getWidth(), style.logo.getHeight());
            return { w, h };
        }
        juce::Point<int> logo (int x, int y, bool measureOnly) override
        {
            if (! style.logo.isValid())
                return { 0, 0 };
            if (! measureOnly)
                g.drawImageAt (style.logo, x, y);
            return { style.logo.getWidth(), style.logo.getHeight() };
        }
        juce::Image finish() override { return image; }

        const Style& style;
        juce::Image image;
        juce::Graphics g;
    };

    //==========================================================================
    // The help text.

    juce::String InfoOverlay::helpText()
    {
        int size = 0;
        const auto* data = helpResource ("help.txt", size);
        return data != nullptr ? juce::String::fromUTF8 (static_cast<const char*> (data), size) : juce::String();
    }

    juce::Image InfoOverlay::picture (const juce::String& name, bool pixelTheme)
    {
        int size = 0;
        const auto file = juce::String (pixelTheme ? "pixel-" : "panel-") + name + ".png";
        const auto* data = helpResource (file, size);
        return data != nullptr ? juce::ImageCache::getFromMemory (data, size) : juce::Image();
    }

    std::vector<InfoOverlay::Topic> InfoOverlay::parseHelp (const juce::String& text, bool pixelTheme)
    {
        std::vector<Topic> out;
        juce::String paragraph;
        auto flush = [&]
        {
            if (paragraph.isNotEmpty() && ! out.empty())
                out.back().blocks.push_back ({ Block::Paragraph, paragraph });
            paragraph = {};
        };
        auto addBlock = [&] (Block::Kind kind, const juce::String& s)
        {
            flush();
            if (! out.empty())
                out.back().blocks.push_back ({ kind, s });
        };
        for (auto line : juce::StringArray::fromLines (text))
        {
            line = line.trimEnd();
            // Lines for one theme, or only while the 4P card is offered.
            if (line.startsWith ("pixel| ") || line.startsWith ("panel| "))
            {
                if (line.startsWith ("pixel| ") != pixelTheme)
                    continue;
                line = line.substring (7);
            }
            else if (line.startsWith ("4p| "))
            {
                if (page_model::k4PHidden)
                    continue;
                line = line.substring (4);
            }
            if (line.startsWith ("@ "))
            {
                flush();
                out.push_back ({ line.substring (2).trim(), {} });
            }
            else if (out.empty())
                continue;  // the file's own header
            else if (line.startsWith ("# "))
                addBlock (Block::Heading, line.substring (2).trim());
            else if (line.startsWith ("- "))
                addBlock (Block::Bullet, line.substring (2).trim());
            else if (line.startsWith ("! "))
                addBlock (Block::Picture, line.substring (2).trim());
            else if (line.trim() == "%EXTRAS%")
            {
                flush();
                for (int i = 0; i < kNumAdditions; ++i)
                {
                    const auto& info = additionInfo (additionAt (i));
                    if (page_model::k4PHidden && info.id == AdditionId::FourPoleModes)
                        continue;
                    addBlock (Block::Bullet, juce::String (info.label) + ": " + info.description + ".");
                }
            }
            else if (line.trim().isEmpty())
                flush();
            else
                paragraph << (paragraph.isEmpty() ? "" : " ") << line.trim();
        }
        flush();
        return out;
    }

    //==========================================================================

    InfoOverlay::InfoOverlay (Style s, Mode m) : style (std::move (s)), shownMode (m)
    {
        topics = parseHelp (helpText(), style.pixel);
        setWantsKeyboardFocus (true);
        setOpaque (true);
    }

    InfoOverlay::~InfoOverlay() = default;

    int InfoOverlay::topicCount() const { return (int) topics.size(); }
    juce::String InfoOverlay::topicTitle (int index) const
    {
        return juce::isPositiveAndBelow (index, (int) topics.size()) ? topics[(size_t) index].title : juce::String();
    }

    void InfoOverlay::setMode (Mode m)
    {
        shownMode = m;
        scroll = 0;
        repaint();
    }

    void InfoOverlay::showTopic (int index)
    {
        if (topics.empty())
            return;
        topicIndex = juce::jlimit (0, (int) topics.size() - 1, index);
        shownMode = Mode::Help;
        scroll = 0;
        rowsTopic = -1;
        repaint();
    }

    float InfoOverlay::scale() const
    {
        return getWidth() > 0 ? (float) getWidth() / (float) style.baseWidth : 1.0f;
    }

    juce::Rectangle<int> InfoOverlay::scaled (juce::Rectangle<int> r) const
    {
        const float k = scale();
        return juce::Rectangle<float> ((float) r.getX() * k, (float) r.getY() * k,
                                       (float) r.getWidth() * k, (float) r.getHeight() * k).getSmallestIntegerContainer();
    }

    juce::Point<int> InfoOverlay::toBase (juce::Point<float> p) const
    {
        const float k = scale();
        return { (int) std::floor (p.x / k), (int) std::floor (p.y / k) };
    }

    void InfoOverlay::layoutRows (int width)
    {
        if (rowsWidth == width && rowsTopic == topicIndex)
            return;
        rowsWidth = width;
        rowsTopic = topicIndex;
        rows.clear();
        if (topics.empty())
            return;
        const auto& mt = style.pixel ? kPixelMetrics : kPanelMetrics;
        const int columns = (width + 1) / 6;
        bool first = true;
        for (const auto& b : topics[(size_t) topicIndex].blocks)
        {
            switch (b.kind)
            {
                case Block::Heading:
                    if (! first)
                        rows.push_back ({ Row::Gap, {}, 0, 0, {}, mt.line / 2 });
                    rows.push_back ({ Row::Text, b.text.toUpperCase(), Heading, 0, {}, mt.line + 2 });
                    break;
                case Block::Paragraph:
                    for (const auto& l : wrapText (b.text, columns))
                        rows.push_back ({ Row::Text, l, Text, 0, {}, mt.line });
                    rows.push_back ({ Row::Gap, {}, 0, 0, {}, mt.line / 2 });
                    break;
                case Block::Bullet:
                {
                    // A leading "(n)" is a callout number: it stays with its text.
                    const auto lines = wrapText (b.text, columns - 2);
                    for (int i = 0; i < lines.size(); ++i)
                        rows.push_back ({ Row::Text, (i == 0 ? "- " : "  ") + lines[i], Text, 0, {}, mt.line });
                    break;
                }
                case Block::Picture:
                {
                    auto image = picture (b.text, style.pixel);
                    if (! image.isValid())
                        break;
                    const int h = juce::roundToInt ((double) image.getHeight() * juce::jmin (1.0, (double) width / image.getWidth()));
                    rows.push_back ({ Row::Picture, b.text, 0, 0, image, h + mt.line / 2 });
                    break;
                }
            }
            first = false;
        }
    }

    void InfoOverlay::draw (Painter& p)
    {
        const auto& mt = p.m;
        hits.clear();
        placed.clear();
        const int W = style.baseWidth, H = style.baseHeight, M = mt.margin;
        p.fill (Ground, 0, 0, W, H);
        // The frame and its title strip.
        p.fill (Face, M, M, W - 2 * M, H - 2 * M);
        p.frame (Rule, M - 1, M - 1, W - 2 * M + 2, H - 2 * M + 2);
        p.band (M, M, W - 2 * M, shownMode == Mode::Help ? "HELP" : "ABOUT");
        // HELP, ABOUT and CLOSE at the right of the strip's row.
        const int keyW = style.pixel ? 54 : 64, keyY = M + mt.band + 4;
        int kx = W - M - mt.gap / 2 - 3 * keyW - 2 * 4;
        const std::pair<const char*, int> keys[] { { "HELP", 0 }, { "ABOUT", 1 }, { "CLOSE", 2 } };
        for (const auto& [label, id] : keys)
        {
            const bool lit = (id == 0 && shownMode == Mode::Help) || (id == 1 && shownMode == Mode::About);
            p.key (kx, keyY, keyW, label, lit);
            hits.push_back ({ { kx - 1, keyY - 1, keyW + 2, mt.key + 2 }, [this, id]
            {
                if (id == 2) close();
                else setMode (id == 0 ? Mode::Help : Mode::About);
            } });
            kx += keyW + 4;
        }
        const int top = keyY + mt.key + mt.gap / 2;
        const juce::Rectangle<int> body (M + mt.gap / 2, top, W - 2 * M - mt.gap, H - M - mt.gap / 2 - top);
        if (shownMode == Mode::Help)
            drawHelp (p, body);
        else
            drawAbout (p, body);
        // Hint line, left of the keys.
        const juce::String hint = shownMode == Mode::Help ? "WHEEL / ARROWS SCROLL  ESC CLOSES" : "ESC CLOSES";
        p.text (hint, M + mt.gap / 2, keyY + (mt.key - 7) / 2, Dim);
    }

    void InfoOverlay::drawHelp (Painter& p, juce::Rectangle<int> body)
    {
        const auto& mt = p.m;
        // Topics, a column of keys-like lines.
        p.fill (Ground, body.getX(), body.getY(), mt.topicW, body.getHeight());
        for (int i = 0; i < (int) topics.size(); ++i)
        {
            const int y = body.getY() + 2 + i * mt.topicRow;
            if (y + mt.topicRow > body.getBottom())
                break;
            const bool on = i == topicIndex;
            if (on)
                p.fill (SelBg, body.getX() + 1, y, mt.topicW - 2, mt.topicRow - 1);
            const auto title = topics[(size_t) i].title.substring (0, (mt.topicW - 8) / 6);
            p.text (title, body.getX() + 4, y + (mt.topicRow - 7) / 2, on ? SelText : Text);
            hits.push_back ({ { body.getX(), y, mt.topicW, mt.topicRow }, [this, i] { showTopic (i); } });
        }

        // The text, scrolled, with its bar.
        const int tx = body.getX() + mt.topicW + mt.gap, tw = body.getRight() - tx - mt.bar - mt.gap / 2;
        textArea = { tx, body.getY(), tw, body.getHeight() };
        layoutRows (tw);
        int total = 0;
        for (const auto& r : rows)
            total += r.height;
        maxScroll = juce::jmax (0, total - textArea.getHeight() + mt.line);
        scroll = juce::jlimit (0, maxScroll, scroll);
        int y = textArea.getY() + 2 - scroll;
        for (const auto& r : rows)
        {
            if (y + r.height > textArea.getY() && y < textArea.getBottom())
            {
                if (r.kind == Row::Text && y >= textArea.getY() && y + 7 <= textArea.getBottom())
                {
                    // "(n)" callout numbers stand out in the accent colour.
                    auto s = r.text;
                    int x = tx + r.indent;
                    if (s.startsWith ("- (") && s.indexOfChar (')') > 3 && s.indexOfChar (')') < 7)
                    {
                        const int close = s.indexOfChar (')');
                        p.text ("- ", x, y, r.role);
                        p.text (s.substring (2, close + 1), x + 12, y, Accent);
                        p.text (s.substring (close + 1), x + 12 + (close - 1) * 6, y, r.role);
                    }
                    else
                        p.text (s, x, y, r.role);
                }
                else if (r.kind == Row::Picture)
                {
                    const int h = r.height - mt.line / 2;
                    const int w = juce::jmin (tw, r.image.getWidth());
                    const juce::Rectangle<int> area (tx, y, w, h);
                    if (area.getY() > textArea.getY() && area.getBottom() < textArea.getBottom())
                        p.frame (Rule, area.getX() - 1, area.getY() - 1, area.getWidth() + 2, area.getHeight() + 2);
                    placed.push_back ({ r.image, area, textArea });
                }
            }
            y += r.height;
        }
        // Scroll bar.
        barArea = { body.getRight() - mt.bar, body.getY(), mt.bar, body.getHeight() };
        p.fill (Ground, barArea.getX(), barArea.getY(), barArea.getWidth(), barArea.getHeight());
        p.frame (Rule, barArea.getX(), barArea.getY(), barArea.getWidth(), barArea.getHeight());
        if (maxScroll > 0)
        {
            const int track = barArea.getHeight() - 2;
            const int thumbH = juce::jmax (12, track * textArea.getHeight() / juce::jmax (1, total));
            const int thumbY = barArea.getY() + 1 + (track - thumbH) * scroll / maxScroll;
            thumbArea = { barArea.getX() + 1, thumbY, barArea.getWidth() - 2, thumbH };
            p.fill (Thumb, thumbArea.getX(), thumbArea.getY(), thumbArea.getWidth(), thumbArea.getHeight());
        }
        else
            thumbArea = {};
    }

    void InfoOverlay::drawAbout (Painter& p, juce::Rectangle<int> body)
    {
        // The logo and tagline at the top, the credits as a grid of cards
        // (two columns) filling the middle, the licences at the foot.
        const auto& mt = p.m;
        textArea = {};
        barArea = {};
        thumbArea = {};
        p.fill (Ground, body.getX(), body.getY(), body.getWidth(), body.getHeight());
        const bool px = style.pixel;
        const int nameK = 2;                 // names: font pixels 2 x 2
        const int roleK = px ? 1 : 2;        // roles: the panel has room for 2 x 2
        const int pad = px ? 6 : 10, colGap = px ? 8 : 16, rowGap = px ? 6 : 10;
        const int inner = body.reduced (px ? 8 : 20, px ? 6 : 14).getWidth();
        const auto in = body.reduced (px ? 8 : 20, px ? 6 : 14);
        const int cx = in.getCentreX();
        auto lineH = [] (int k) { return 7 * k + (k == 1 ? 3 : 5); };
        auto centredK = [&] (const juce::String& s, int y, int role, int k)
        {
            p.textK (s, cx - (s.length() * 6 * k - k) / 2, y, role, k);
        };

        // Top: the logo, then the tagline.
        int y = in.getY();
        const auto logo = p.logoK (0, 0, 2, true);
        if (logo.x > 0)
        {
            p.logoK (cx - logo.x / 2, y, 2, false);
            y += logo.y + (px ? 6 : 12);
        }
        const int tagK = px ? 1 : 2;
        // Wrapped into lines of about equal length, not a long line and an orphan.
        auto balanced = [] (const juce::String& text, int columns)
        {
            const int lines = wrapText (text, columns).size();
            return lines <= 1 ? wrapText (text, columns)
                              : wrapText (text, juce::jmin (columns, text.length() / lines + 8));
        };
        for (const auto& l : balanced (juce::String::fromUTF8 (credits::kTagline), inner / (6 * tagK)))
        {
            centredK (l, y, Text, tagK);
            y += lineH (tagK);
        }
#ifdef JucePlugin_VersionString
        centredK (juce::String ("version ") + JucePlugin_VersionString, y, Dim, 1);
        y += lineH (1);
#endif
        const int top = y + (px ? 6 : 12);

        // Foot: the licences, anchored to the bottom.
        juce::StringArray foot;
        for (const auto* l : credits::kLicences)
            foot.add (juce::String::fromUTF8 (l));
        const int footK = px ? 1 : 2;
        const int footLine = lineH (footK);
        const int footTop = in.getBottom() - foot.size() * footLine;
        for (int i = 0; i < foot.size(); ++i)
            centredK (foot[i], footTop + i * footLine, Dim, footK);

        // Middle: the cards.
        const int n = (int) std::size (credits::kCredits);
        const int cols = 2, rowsN = (n + cols - 1) / cols;
        const int cardW = (in.getWidth() - colGap * (cols - 1)) / cols;
        const int textW = cardW - 2 * pad;
        struct Card { juce::StringArray name, role; bool special; };
        std::vector<Card> cards;
        for (const auto& c : credits::kCredits)
            cards.push_back ({ wrapText (juce::String::fromUTF8 (c.name), textW / (6 * nameK)),
                               wrapText (juce::String::fromUTF8 (c.role), textW / (6 * roleK)), c.special });
        auto cardHeight = [&] (const Card& c)
        {
            return 2 * pad + c.name.size() * lineH (nameK) + 2 + c.role.size() * lineH (roleK);
        };
        std::vector<int> rowH ((size_t) rowsN, 0);
        for (int i = 0; i < n; ++i)
            rowH[(size_t) (i / cols)] = juce::jmax (rowH[(size_t) (i / cols)], cardHeight (cards[(size_t) i]));
        int total = rowGap * (rowsN - 1);
        for (const int h : rowH) total += h;
        // Spread the spare height: taller cards, then the gaps around the grid.
        const int space = footTop - (px ? 8 : 16) - top;
        const int extra = juce::jmax (0, space - total);
        const int grow = juce::jmin (extra / juce::jmax (1, rowsN + 1), px ? 10 : 24);
        for (auto& h : rowH) h += grow;
        total += grow * rowsN;
        int cy = top + juce::jmax (0, (space - total) / 2);
        for (int r = 0; r < rowsN; ++r)
        {
            for (int c = 0; c < cols; ++c)
            {
                const int i = r * cols + c;
                if (i >= n) break;
                // A lone last card sits centred.
                const int x = (i == n - 1 && n % cols == 1) ? cx - cardW / 2 : in.getX() + c * (cardW + colGap);
                const auto& card = cards[(size_t) i];
                p.fill (Face, x, cy, cardW, rowH[(size_t) r]);
                p.frame (Rule, x, cy, cardW, rowH[(size_t) r]);
                const int content = cardHeight (card) - 2 * pad;
                int ty = cy + (rowH[(size_t) r] - content) / 2;
                for (const auto& l : card.name)
                {
                    p.textK (l, x + pad, ty, Heading, nameK);
                    ty += lineH (nameK);
                }
                ty += 2;
                for (const auto& l : card.role)
                {
                    p.textK (l, x + pad, ty, Text, roleK);
                    ty += lineH (roleK);
                }
            }
            cy += rowH[(size_t) r] + rowGap;
        }
        juce::ignoreUnused (mt);
    }

    juce::Image InfoOverlay::renderBase()
    {
        std::unique_ptr<Painter> p;
        if (style.pixel)
            p = std::make_unique<PixelPainter> (style);
        else
            p = std::make_unique<PanelPainter> (style);
        draw (*p);
        auto image = p->finish();
        // Screenshots at 1x too, for tools and tests.
        juce::Graphics g (image);
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        for (const auto& pl : placed)
        {
            g.saveState();
            g.reduceClipRegion (pl.clip);
            g.drawImage (pl.image, pl.area.toFloat(), juce::RectanglePlacement::stretchToFit);
            g.restoreState();
        }
        return image;
    }

    void InfoOverlay::paint (juce::Graphics& g)
    {
        std::unique_ptr<Painter> p;
        if (style.pixel)
            p = std::make_unique<PixelPainter> (style);
        else
            p = std::make_unique<PanelPainter> (style);
        draw (*p);
        base = p->finish();
        g.setImageResamplingQuality (juce::Graphics::lowResamplingQuality);
        g.drawImage (base, getLocalBounds().toFloat(), juce::RectanglePlacement::stretchToFit);
        // The screenshots at the window's resolution.
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        for (const auto& pl : placed)
        {
            g.saveState();
            g.reduceClipRegion (scaled (pl.clip));
            g.drawImage (pl.image, scaled (pl.area).toFloat(), juce::RectanglePlacement::stretchToFit);
            g.restoreState();
        }
    }

    void InfoOverlay::scrollBy (int delta)
    {
        scroll = juce::jlimit (0, maxScroll, scroll + delta);
        repaint();
    }

    void InfoOverlay::close()
    {
        if (onClose)
        {
            auto callback = onClose;  // the view deletes this overlay
            juce::MessageManager::callAsync ([callback] { callback(); });
        }
    }

    void InfoOverlay::mouseDown (const juce::MouseEvent& e)
    {
        const auto p = toBase (e.position);
        draggingThumb = false;
        if (! thumbArea.isEmpty() && thumbArea.contains (p))
        {
            draggingThumb = true;
            grabOffset = p.y - thumbArea.getY();
            return;
        }
        if (! barArea.isEmpty() && barArea.contains (p))
        {
            // A click on the track pages towards it.
            scrollBy (p.y < thumbArea.getY() ? -textArea.getHeight() * 3 / 4 : textArea.getHeight() * 3 / 4);
            return;
        }
        for (const auto& h : hits)
            if (h.area.contains (p))
            {
                auto action = h.action;
                action();
                repaint();
                return;
            }
    }

    void InfoOverlay::mouseDrag (const juce::MouseEvent& e)
    {
        if (! draggingThumb || barArea.isEmpty() || maxScroll <= 0)
            return;
        const auto p = toBase (e.position);
        const int travel = barArea.getHeight() - 2 - thumbArea.getHeight();
        if (travel <= 0)
            return;
        const int at = juce::jlimit (0, travel, p.y - grabOffset - barArea.getY() - 1);
        scroll = juce::roundToInt ((double) at * maxScroll / travel);
        repaint();
    }

    void InfoOverlay::mouseUp (const juce::MouseEvent&) { draggingThumb = false; }

    void InfoOverlay::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& wheel)
    {
        if (shownMode != Mode::Help)
            return;
        const auto& mt = style.pixel ? kPixelMetrics : kPanelMetrics;
        const float delta = wheel.isReversed ? -wheel.deltaY : wheel.deltaY;
        const int lines = juce::jmax (1, juce::roundToInt (std::abs (delta) / page_model::kWheelNotch)) * 3;
        scrollBy ((delta > 0 ? -1 : 1) * lines * mt.line);
    }

    bool InfoOverlay::keyPressed (const juce::KeyPress& k)
    {
        const auto& mt = style.pixel ? kPixelMetrics : kPanelMetrics;
        const int page = juce::jmax (mt.line, textArea.getHeight() - 2 * mt.line);
        if (k == juce::KeyPress::escapeKey || k.getKeyCode() == juce::KeyPress::F1Key)
            close();
        else if (shownMode != Mode::Help)
            return k.getKeyCode() != juce::KeyPress::tabKey;
        else if (k == juce::KeyPress::upKey) scrollBy (-mt.line);
        else if (k == juce::KeyPress::downKey) scrollBy (mt.line);
        else if (k == juce::KeyPress::pageUpKey) scrollBy (-page);
        else if (k == juce::KeyPress::pageDownKey || k == juce::KeyPress::spaceKey) scrollBy (page);
        else if (k == juce::KeyPress::homeKey) scrollBy (-maxScroll);
        else if (k == juce::KeyPress::endKey) scrollBy (maxScroll);
        else if (k == juce::KeyPress::leftKey || (k.getKeyCode() == juce::KeyPress::tabKey && k.getModifiers().isShiftDown()))
            showTopic (topicIndex - 1);
        else if (k == juce::KeyPress::rightKey || k.getKeyCode() == juce::KeyPress::tabKey)
            showTopic (topicIndex + 1);
        return true;  // the panel under this layer never sees keys while it is open
    }
}
