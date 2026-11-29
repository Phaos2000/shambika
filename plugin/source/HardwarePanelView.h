// Modified 2026 by Phaos: new file, part of Shambika (based on eureka).

#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <array>
#include <functional>
#include <memory>
#include <vector>

#include "CharLcd.h"
#include "PluginProcessor.h"
#include "PresetManager.h"
#include "ThemeView.h"

namespace ambika_plugin
{
    // The hardware theme: the Shambika front panel as indexed-colour sprites
    // on a 16-pixel grid (68 x 42 units). It is drawn at 1x or 1.5x from the
    // same rules; 2x is the 1x drawing with every pixel doubled. The PART
    // keys, the character display, the DATA knob, the PART SETUP row and the
    // PAGE and PROGRAM keys stay put; knob rows 0-2 show the page.
    class HardwarePanelView final : public ThemeView
    {
    public:
        explicit HardwarePanelView (AmbikaAudioProcessor&);
        ~HardwarePanelView() override;

        juce::String themeId() const override { return themes::hardware; }
        juce::Point<int> preferredSize() const override;
        void tick() override;

        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseDoubleClick (const juce::MouseEvent&) override;
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
        bool keyPressed (const juce::KeyPress&) override;

        // Pages: page_model::Page, plus kOptionsPage.
        static constexpr int kOptionsPage = 6;
        static constexpr int kWidth = 1088, kHeight = 672;  // at 1x

        // For tools and tests.
        void showPage (int page, int subPage = 0);
        void selectPage (int newPage);  // a page key: second press turns the page, or leaves EXTRAS/OPTIONS
        int currentPage() const { return page; }
        int currentSubPage() const { return subPage; }
        // Sizes in quarters: 3 = 0.75x, 4 = 1x, 6 = 1.5x, 8 = 2x. 0.75x is the
        // 1.5x drawing averaged down 2:1. remember = false: not saved (a size
        // chosen to fit the screen).
        static constexpr int kNumSizes = 4;
        static constexpr int kSizes[kNumSizes] = { 3, 4, 6, 8 };
        static int nearestSize (int quarters);
        static juce::Point<int> sizeAt (int quarters) { return { kWidth * quarters / 4, kHeight * quarters / 4 }; }
        void setSizeQuarters (int quarters, bool remember = true);
        int sizeQuarters() const { return quarters; }
        void fitToScreen() override;
        void setView (bool on);           // the VIEW key's latch
        void openListFor (const juce::String& engineId);  // the source or destination pop-up list
        // The panel as painted at the current size.
        juce::Image renderImage();
        // How many of the screen-reader children have this role.
        int countAccessible (juce::AccessibilityRole) const;
        // Sets a control by its screen-reader title, as a screen reader would;
        // false if there is none or it is read-only.
        bool setAccessibleValue (const juce::String& title, double normalised);

    private:
        struct Geometry
        {
            bool big = false;  // 1.5x
            int U, T, FW, FH, FA, KN, HK, KW, KH, KS, LD, PAD, DOT, CHX, CHY, LCDW, LCDH, W, H;
            int q (double v) const { return juce::roundToInt (v * (big ? 1.5 : 1.0)); }
            int colX (int c) const { return (4 + 4 * c) * U; }
            int rowY (int r) const { return (14 + 8 * r) * U; }
            int lcdCY() const { return 6 * U; }
        };

        struct Sprites
        {
            juce::Image knob, knobData, key, keyDown, ledOff, ledGreen, ledOrange, ledRed, screw, logo;
        };

        enum class Led { None, Off, Green, Orange, Red };

        struct Control
        {
            juce::Rectangle<int> area;  // base pixels
            juce::RangedAudioParameter* param = nullptr;  // a knob
            juce::String label, section;
            std::function<void()> onClick;  // a key
            bool fixedText = false;  // shows `fixedValue` instead of the value (and does not edit)
            juce::String fixedValue, note;
            juce::String description;  // for screen readers, when longer than the LCD note
            int cardVoice = -1;  // a filter-card knob: turns over the three cards and keeps the jumper
        };

        // Drawing.
        void render();
        void syncAccessibility();  // one invisible child per control, for screen readers
        void drawStatic (juce::Graphics&);
        void drawText (juce::Graphics&, const juce::String&, int x, int y, juce::Colour, bool centred) const;
        int textWidth (const juce::String& s) const { return s.length() * g.FA - 1; }
        void head (juce::Graphics&, const juce::String& title, int x0, int x1, int y) const;
        void plateLabel (juce::Graphics&, const juce::String&, int cx, int y, bool active = true) const;
        void knob (juce::Graphics&, int col, int row, juce::RangedAudioParameter*, const juce::String& label,
                   const juce::String& section, const juce::String& fixedValue = {}, const juce::String& note = {});
        void cardKnob (juce::Graphics&, int col, int row, int voice, const juce::String& label, const juce::String& section);
        void key (juce::Graphics&, int cx, int y, const juce::String& label, bool down, Led, std::function<void()>,
                  const juce::String& section = {}, const juce::String& note = {}, bool active = true);
        void section (juce::Graphics&, const juce::String& title, int col, int span, int row) const;
        void seqBarCells (std::array<std::array<uint8_t, 8>, char_lcd::kColumns>& cells,
                          std::array<bool, char_lcd::kColumns>& inverted);
        void drawLcd (juce::Graphics&);
        void drawList (juce::Graphics&);
        void drawModList (juce::Graphics&);  // the MOD page's source or destination list
        void tick (juce::Graphics&, int x, int y, juce::Colour) const;
        void drawPage (juce::Graphics&);
        void synthPage (juce::Graphics&);
        void modPage (juce::Graphics&);
        void seqPage (juce::Graphics&);
        void multiPage (juce::Graphics&);
        void extrasPage (juce::Graphics&);
        void optionsPage (juce::Graphics&);
        void libraryPage (juce::Graphics&);
        juce::Image& sprite (Led);

        // State.
        juce::RangedAudioParameter* parameter (const juce::String& hostId) const;
        juce::RangedAudioParameter* partParameter (const juce::String& engineId) const;
        juce::uint64 stateHash() const;
        juce::String valueText (const juce::RangedAudioParameter*) const;
        const Control* controlAt (juce::Point<int> base) const;
        juce::Point<int> toBase (juce::Point<int> p) const;
        void touch (const Control&);
        void setNormalised (juce::RangedAudioParameter*, float);
        void stepParameter (juce::RangedAudioParameter*, int delta);
        static int steppedValues (const juce::RangedAudioParameter*);  // 0 = a continuous knob
        // Filter cards: the stored choice, a card set with the jumper kept, the jumper.
        int storedCardOf (int voice) const;
        juce::String cardText (int voice) const;
        void setCard (int voice, int card);
        void stepCard (int voice, int delta);
        void setJumper (int voice, bool on);
        void savePreset();
        void loadGeometry();
        void rescan();

        AmbikaAudioProcessor& audioProcessor;
        int quarters = 4;
        int nextFittingSize() const;  // the SIZE key: the next larger size that fits, else the smallest
        Geometry g;
        Sprites sprites;
        juce::Image canvas, scaledCanvas;
        juce::Colour ink[16];
        std::vector<Control> controls;
        std::vector<std::unique_ptr<juce::Component>> proxies;
        int page = 0, subPage = 0;
        int pageBeforeExtras = 0;  // where a second press of EXTRAS or OPTIONS returns to
        int subPageBeforeExtras = 0;  // and which half of it
        bool viewOn = false;
        juce::uint32 viewPressTime = 0;  // when VIEW went down (0: not held)
        static constexpr int kPeekMs = 400;
        bool dirty = true;
        juce::uint64 shownHash = 0;

        // Editing.
        juce::RangedAudioParameter* dragging = nullptr;
        juce::RangedAudioParameter* focused = nullptr;  // the DATA knob edits it
        juce::String focusLabel, focusSection, focusNote;
        juce::String focusFixed;
        int focusCard = -1, cardDrag = -1, cardDragStart = 0;  // a filter-card knob touched or dragged
        // A voice LED lights above level 8 and goes out below 4, so a voice ringing
        // around one level does not flicker the LED and redraw the panel each tick.
        mutable std::array<bool, kNumVoices> ledLit {};
        bool voiceLit (int v) const
        {
            const int level = audioProcessor.voiceLevel (v);
            if (level > 8) ledLit[(size_t) v] = true;
            else if (level < 4) ledLit[(size_t) v] = false;
            return ledLit[(size_t) v];
        }
        std::array<bool, kNumVoices> jumperMemory {};  // the jumper stays on the card while another card is chosen
        bool dataDrag = false;
        float dragStart = 0.0f;
        int dragStartY = 0, dataSteps = 0;
        float wheelRest = 0.0f;  // part of a notch from a smooth wheel
        juce::uint32 touchTime = 0;

        // The library.
        std::vector<PresetInfo> library;
        juce::String libraryTag;
        int libraryTop = 0;
        int librarySelected = -1;

        // The source or destination list: the engine id of the slot's parameter, or empty.
        juce::String listId;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HardwarePanelView)
    };
}
