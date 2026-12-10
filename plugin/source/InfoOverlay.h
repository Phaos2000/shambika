// Modified 2026 by Phaos: new file, part of Shambika (based on eureka).

#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>
#include <vector>

#include "PixelGfx.h"

namespace ambika_plugin
{
    // HELP and ABOUT: one layer over the whole editor, drawn in the look of
    // the theme that opened it. Its text is the Ambika manual adapted to the
    // plug-in (resources/help/help.txt, CC BY-SA 3.0), its pictures annotated
    // screenshots of the same theme (resources/help/<theme>-<name>.png), and
    // ABOUT shows the credits from Credits.h.
    //
    // Everything is drawn at 1x on the theme's own canvas size and blown up
    // nearest-neighbour as the theme is; only the screenshots are drawn at
    // the window's resolution.
    class InfoOverlay final : public juce::Component
    {
    public:
        enum class Mode { Help, About };

        // How the opening theme looks. Pixel: its palette and header style,
        // drawn with the faceplate's own parts. Panel: its inks and logo.
        struct Style
        {
            bool pixel = false;
            bool pixelHelp = false;
            int baseWidth = 640, baseHeight = 400;
            const pixel::Palette* palette = nullptr;  // pixel
            int headerStyle = 5;                      // pixel
            int logoLook = 0;                         // pixel
            // Panel inks: ground, raised face, rule, body text, dim text,
            // heading (the display green), accent, title strip, key face,
            // lit key face, lit key text.
            juce::Colour ground, face, rule, text, dim, heading, accent, strip, key, keyLit, keyLitText;
            juce::Image logo;  // panel: the logo sprite at 1x
        };

        InfoOverlay (Style, Mode);
        ~InfoOverlay() override;

        void setMode (Mode);
        Mode mode() const { return shownMode; }
        void showTopic (int index);
        int topic() const { return topicIndex; }
        int topicCount() const;
        bool scrollable() const { return maxScroll > 0; }  // as last drawn
        juce::String topicTitle (int index) const;
        // The view sets this: called when the layer closes (it removes it then).
        std::function<void()> onClose;

        // The overlay drawn at 1x, screenshots included (tests and tools).
        // Drawn at base size. ABOUT is a dialog: pass the page under it to
        // see it in place, dimmed.
        juce::Image renderBase (const juce::Image& under = {});
        juce::Rectangle<int> dialogArea() const { return dialog; }  // ABOUT, base pixels, as last drawn

        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
        bool keyPressed (const juce::KeyPress&) override;

        // The help text, parsed (shared by every overlay; tests read it).
        struct Block
        {
            enum Kind { Heading, Paragraph, Bullet, Picture } kind = Paragraph;
            juce::String text;  // a picture: its name without theme and extension
        };
        struct Topic
        {
            juce::String title;
            std::vector<Block> blocks;
        };
        static std::vector<Topic> parseHelp (const juce::String& text, bool pixelTheme);
        static juce::String helpText();
        static juce::Image picture (const juce::String& name, bool pixelTheme);  // invalid if missing
        // Tests: when not empty, ABOUT lists these (name, role) instead of Credits.h.
        static inline std::vector<std::pair<juce::String, juce::String>> testCredits;

    private:
        struct Painter;
        struct PixelPainter;
        struct PanelPainter;
        struct Row
        {
            enum Kind { Text, Picture, Gap } kind = Text;
            juce::String text;
            int role = 0;   // Painter role
            int indent = 0; // base pixels
            juce::Image image;
            int height = 0; // base pixels
        };
        struct Hit
        {
            juce::Rectangle<int> area;  // base pixels
            std::function<void()> action;
        };

        void draw (Painter&);
        void drawHelp (Painter&, juce::Rectangle<int> body);
        void drawAbout (Painter&);
        void layoutRows (int width);
        void scrollBy (int delta);
        void close();
        juce::Point<int> toBase (juce::Point<float>) const;
        float scale() const;
        juce::Rectangle<int> scaled (juce::Rectangle<int> base) const;

        Style style;
        Mode shownMode;
        std::vector<Topic> topics;
        int topicIndex = 0;
        int scroll = 0, maxScroll = 0;
        std::vector<Row> rows;
        int rowsWidth = -1, rowsTopic = -1;
        std::vector<Hit> hits;
        juce::Rectangle<int> textArea, barArea, thumbArea;  // base pixels, this frame
        juce::Rectangle<int> dialog;                        // ABOUT only
        static constexpr float kDim = 0.6f;                 // the shade over the plug-in behind ABOUT
        bool draggingThumb = false;
        int grabOffset = 0;
        struct Placed { juce::Image image; juce::Rectangle<int> area; juce::Rectangle<int> clip; };
        std::vector<Placed> placed;  // this frame's screenshots, base pixels
        juce::Image base;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (InfoOverlay)
    };
}
