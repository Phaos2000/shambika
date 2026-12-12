// Modified 2026 by Phaos: new file, part of Shambika (based on eureka).

#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <array>
#include <functional>
#include <map>
#include <memory>
#include <vector>

#include "CharLcd.h"
#include "InfoOverlay.h"
#include "KnobFeel.h"
#include "PageModel.h"
#include "PluginProcessor.h"
#include "PresetManager.h"
#include "PresetEditPopup.h"
#include "Skin.h"
#include "ThemeView.h"

namespace ambika_plugin
{
    // The hardware theme: the Shambika front panel as indexed-colour sprites,
    // 1008 x 648 at 1x: 16 columns of 60 px from x 24 and 5 rows of 120 px
    // from y 24, every module a framed box on those lines with a 4 px gutter.
    // It is drawn at 1x or 1.5x from the same rules; 2x is the 1x drawing
    // with every pixel doubled, 0.75x the 1.5x drawing averaged 2:1. Row 0
    // holds the PART keys, the display and DATA; row 4 PART SETUP and the
    // page keys; rows 1-3 show the page. Discrete values are tables with one
    // cursor (the white plate): click a cell, then drag, wheel or DATA;
    // arrow keys move the cursor.
    class HardwarePanelView final : public ThemeView
    {
    public:
        // The sections of the page drawn last (where they are drawn, before
        // a skin layout moves them): what a layout places (tools, tests).
        struct Mapped { juce::String id; juce::Rectangle<int> src, dest; };
        std::vector<Mapped> sections() const;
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
        void mouseMove (const juce::MouseEvent&) override;  // an open list's hover: a category opens, an entry highlights

        // Tests (M90 / M81): what is drawn, the transient state, the grid.
        void collectLayout (std::vector<LayoutItem>&) const override;
        juce::String debugState() const override;
        juce::Point<int> gridOrigin() const override;
        juce::Point<int> gridStep() const override;
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
        bool keyPressed (const juce::KeyPress&) override;
        // A held arrow stops when the panel loses the keyboard or is hidden (A06-1).
        void focusLost (FocusChangeType) override { stopHold(); }
        void visibilityChanged() override { if (! isVisible()) stopHold(); }

        // Pages: page_model::Page, plus kOptionsPage.
        static constexpr int kOptionsPage = 6;
        static constexpr int kWidth = 1008, kHeight = 648;  // at 1x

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
        int sizeQuarters() const { return logicalQuarters; }
        juce::Point<int> rasterSize() const override { return windowAt (quarters); }
        // The window at this size: Panel's, or a skin layout's (Skin.h).
        juce::Point<int> windowAt (int quarters) const
        {
            if (! remap) return sizeAt (quarters);
            return { skinData->width * quarters / 4, skinData->height * quarters / 4 };
        }
        // Why the skin's layout was refused (empty: not refused); Panel is shown instead.
        juce::String layoutRefusal() const { return layoutRefused; }
        // Tests: where a point of the unplaced page (canvas pixels) shows in the window.
        juce::Point<int> toWindow (juce::Point<int> source) const
        {
            for (const auto& m : mapped)
                if (m.src.contains (source))
                    return m.dest.getPosition() + juce::Point<int> ((source.x - m.src.getX()) * m.dest.getWidth() / m.src.getWidth(),
                                                                    (source.y - m.src.getY()) * m.dest.getHeight() / m.src.getHeight());
            return source;
        }
        void setHostPixelScale (float) override;
        void fitToScreen() override;
        void showOptions() override { showPage (kOptionsPage, 0); }
        void showAmbikaLink() { showPage (kOptionsPage, 0); optionsShowsLink = true; repaint(); }
        void showInfo (bool about) override;
        void hideInfo() override;
        bool infoShown() const override { return info != nullptr; }
        InfoOverlay* infoOverlay() const { return info.get(); }
        void resized() override;
        void setView (bool on);           // the VIEW key's latch
        void openListFor (const juce::String& engineId);  // the source or destination pop-up list
        void openPartCardList (int setting);  // the part's CARD (its FILTER head cell)
        bool listOpen() const { return listId.isNotEmpty(); }
        void closeList();
        void openSave();                  // the SAVE key: the name, tags and file in the panel
        bool isSaving() const { return saving; }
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
            int E (int k) const { return q (24 + 60 * k); }    // column line k
            int RT (int r) const { return q (24 + 120 * r); }  // row line r
            int CX (int c) const { return q (54 + 60 * c); }   // knob and key centres
            int CY (int r) const { return q (76 + 120 * r); }
        };

        struct Sprites
        {
            juce::Image knob, knobData, key, keyDown, ledOff, ledOn, ledActivity, ledRed, screw, logo;
        };

        enum class Led { None, Off, On, Activity, Red };

        // What a control does under the mouse (docs/review/20-control-types-review.md):
        // a knob, number cell or bar drags and wheels; a chip picks on a click;
        // a drop-down opens its list on a click and steps on the wheel; plain
        // text and keys only click.
        enum class Kind { Plain, Knob, Chip, DropDown, Number, Bar };

        struct Control
        {
            Kind kind = Kind::Plain;
            juce::Rectangle<int> area;  // base pixels
            juce::RangedAudioParameter* param = nullptr;  // a knob
            juce::String label, section;
            std::function<void()> onClick;  // a key
            bool fixedText = false;  // shows `fixedValue` instead of the value (and does not edit)
            juce::String fixedValue, note;
            juce::String description;  // for screen readers, when longer than the LCD note

            std::function<void (int)> onStep;  // a cell with its own steps (drag, wheel, DATA, + and -)
            std::function<juce::String()> valueOf;  // its value on the display
            bool nav = false;   // the arrow keys can put the cursor here
            int keyStrip = -1;  // a key-range bar: the part whose range a drag moves
            int arrowStep = 0;  // a number cell's arrow face: +1 the upper half, -1 the lower
            bool keyFace = false;  // a key: a click leaves no cursor outline
            int listGroup = -1;    // an open cascading list's category line: the group it opens
            int listEntry = -1;    // an open list's entry line: the value it picks
            int presetRow = -1;  // only a real stored-preset row
        };
        struct Box { int x, y, w, h, top; };       // a module frame; top: below the title band
        struct Col { int x, w; bool centred; };     // a table column

        // Drawing.
        void render();
        void syncAccessibility();  // one invisible child per control, for screen readers
        void drawStatic (juce::Graphics&);
        void drawText (juce::Graphics&, const juce::String&, int x, int y, juce::Colour, bool centred) const;
        // Sharp text at a fractional device scale (125%, 175%, ...). Stretching
        // the canvas pixel by pixel gives each label 1 or 2 device pixels per
        // stroke by where it lands, so some labels look bold and others thin.
        // Then the canvas is rendered without text, and every label is drawn
        // on the device grid with one stroke width. At whole-number scales
        // none of this runs and the canvas is shown exactly as before.
        struct TextRun { juce::String s; int x, y; juce::Colour colour; };
        mutable std::vector<TextRun> textRuns;
        mutable bool deferText = false;     // drawText records instead of drawing
        float sharpTextScale = 0.0f;        // device px per canvas px the text was laid out for; 0 = off
        juce::Image textProbe;              // the canvas with text, to find which text pixels stay visible
        juce::Image deviceFrame;            // the panel at device size: canvas stretched, then the text
        static float sharpTextScaleFor (float devicePerCanvas);
        void drawDeviceText (juce::Graphics& device, float devicePerCanvas);
        void buildDeviceFrame (float devicePerCanvas);
        int textWidth (const juce::String& s) const { return s.length() * g.FA - 1; }
        // Layout in 1x numbers: an ink rectangle, a scaled area, text at a 1x point.
        void fill (juce::Graphics&, int inkIndex, int x, int y, int w, int h) const;
        void frame (juce::Graphics&, int inkIndex, int x, int y, int w, int h) const;
        juce::Rectangle<int> sc (int x, int y, int w, int h) const
        {
            return { g.q (x), g.q (y), g.q (x + w) - g.q (x), g.q (y + h) - g.q (y) };
        }
        void text (juce::Graphics& gr, const juce::String& s, int x, int y, int inkIndex, bool centred = false) const
        {
            drawText (gr, s, g.q (x), g.q (y), ink[inkIndex], centred);
        }
        // The 1x number of a scaled base coordinate (to go back from E, CX and the like).
        int un (int v) const { return g.big ? juce::roundToInt (v / 1.5) : v; }
        void head (juce::Graphics&, const juce::String& title, int x0, int x1, int y) const;
        void plateLabel (juce::Graphics&, const juce::String&, int cx, int y, bool active = true, int width = 0) const;
        mutable juce::Colour plateFace;  // a part's colour on its number plate (PART COLOURS); transparent: the usual
        juce::Colour partColour (int part) const;  // width: canvas px, 0 = the text's
        void knob (juce::Graphics&, int col, int row, juce::RangedAudioParameter*, const juce::String& label,
                   const juce::String& section, const juce::String& fixedValue = {}, const juce::String& note = {},
                   int shift = 0);  // shift: base pixels right of the column centre
        void key (juce::Graphics&, int cx, int y, const juce::String& label, bool down, Led, std::function<void()>,
                  const juce::String& section = {}, const juce::String& note = {}, bool active = true);
        // A module frame over columns c0..c0+n-1 and rows r0..r0+m-1; titles: name and the column it starts on.
        Box box (juce::Graphics&, std::initializer_list<std::pair<juce::String, int>> titles, int c0, int n, int r0, int m = 1);
        // A box at a free height (1x units, outer frame from y to y + h).
        Box boxSpan (juce::Graphics&, std::initializer_list<std::pair<juce::String, int>> titles, int c0, int n, int y, int h);
        // Tables: a ruled field of 24 px lines, one white-plate cursor.
        int line() const { return g.q (24); }
        void field (juce::Graphics&, const Box&, const std::vector<Col>&, int y, int lines, int selectedLine = -1, bool head = true);
        void cellText (juce::Graphics&, const Col&, int ty, const juce::String&, bool atCursor, int inkIndex = 8,
                       bool selected = false);  // selected: the library's chosen line, inverted
        // Control marks, in 1x numbers: a drop-down's 7 x 4 arrow, a number's 7 x 9 up/down mark.
        void arrow (juce::Graphics&, int x, int y, int inkIndex) const;
        void upDown (juce::Graphics&, int x, int w, int split, int inkIndex) const;
        void strike (juce::Graphics&, int x, int y, int w, int inkIndex) const;  // a 1 px line struck through
        // A 1x chip with its text; lit = inverted; inert = struck through.
        void chip (juce::Graphics&, int x, int y, int w, const juce::String&, bool lit, bool inert = false, bool dim = false) const;
        // Chips and drop-downs in a knob's place (outside tables).
        void chipStack (juce::Graphics&, int col, int row, juce::RangedAudioParameter*, const juce::String& label,
                        const juce::String& section, const std::vector<juce::String>& names, int shift = 0,
                        const std::vector<bool>& inert = {});
        void dropKnob (juce::Graphics&, int col, int row, juce::RangedAudioParameter*, const juce::String& label,
                       const juce::String& section, int shift = 0, const juce::String& note = {});
        // A table cell of chips (one per value, or half chips for a pair) and a drop-down cell.
        void chipCell (juce::Graphics&, const Col&, int ty, juce::RangedAudioParameter*, const juce::String& label,
                       const juce::String& section, const std::vector<juce::String>& names, const juce::String& note = {},
                       bool active = true, int only = -1);
        void dropCell (juce::Graphics&, const Col&, int ty, juce::RangedAudioParameter*, const juce::String& label,
                       const juce::String& section, const juce::String& note = {}, int inkIndex = 8,
                       bool active = true);
        bool isCursor (const juce::Rectangle<int>& area) const { return area == cursorArea; }
        void paramCell (juce::Graphics&, const Col&, int ty, juce::RangedAudioParameter*, const juce::String& label,
                        const juce::String& section, const juce::String& note = {}, int inkIndex = 8,
                        const juce::String& shown = {}, Kind kind = Kind::Number);
        void stepCell (juce::Graphics&, const Col&, int ty, std::function<juce::String()> valueOf, int inkIndex,
                       std::function<void (int)> onStep, const juce::String& label, const juce::String& section,
                       const juce::String& note = {});
        // OPTIONS and EXTRAS: a list of name | choices | explanation lines.
        struct ListLine
        {
            juce::String name, note, description, group;  // group: a heading line
            std::vector<std::pair<juce::String, bool>> choices;  // text, chosen
            std::vector<std::function<void()>> actions;
            std::vector<juce::String> choiceNotes;  // on the display when a choice is touched
            bool dim = false;
            bool toggle = false;  // one switch with an LED, its choice the current state (M97)
            bool packed = false;  // a toggle packed two to a row: its key under the 2nd or 4th key of the row above
            std::vector<bool> inert;  // a choice that does nothing here (a size too large)
            std::vector<bool> greyed;  // a key with nothing to do now (DEFAULT while it is the default)
        };
        void listPage (juce::Graphics&, const juce::String& title, const std::vector<ListLine>&, const juce::String& section,
                       int anchorColumn);
        void savePage (juce::Graphics&);
        void ambikaLinkPage (juce::Graphics&);
        bool optionsShowsLink = false;
        void moveCursor (int dx, int dy);
        juce::Rectangle<int> saveCell (int i) const;  // a letter cell of the name, base pixels
        void seqBarCells (std::array<std::array<uint8_t, 8>, char_lcd::kColumns>& cells,
                          std::array<bool, char_lcd::kColumns>& inverted);
        void drawLcd (juce::Graphics&);
        void drawList (juce::Graphics&);  // the open drop-down's list, over the page
        void tick (juce::Graphics&, int x, int y, juce::Colour) const;
        void drawPage (juce::Graphics&);
        void synthPage (juce::Graphics&);
        void modPage (juce::Graphics&);
        void seqPage (juce::Graphics&);
        void multiPage (juce::Graphics&);
        void extrasPage (juce::Graphics&);
        void optionsPage (juce::Graphics&);
        void libraryPage (juce::Graphics&);
        void programStatus (juce::Graphics&, const Box&);
        void stepPreset (int direction);
        void openPresetLibrary();
        preset_edit::Draft presetEdit;
        bool presetEditing = false;
        void openPresetEdit();
        void drawPresetEdit (juce::Graphics&);
        void applyPresetEdit();
        void selectLibraryRow (int index);
        void loadLibrarySelection();
        void syncLibrarySelection();
        void scrollLibraryTo (int thumbY);
        juce::Image& sprite (Led);
        const juce::Image& partLed (bool solid);  // PART LEDs: white, solid or dim
        std::array<juce::Image, 2> partLeds;
        int partLedFor = -1;

        // State.
        juce::RangedAudioParameter* parameter (const juce::String& hostId) const;
        juce::RangedAudioParameter* partParameter (const juce::String& engineId) const;
        juce::uint64 stateHash() const;
        juce::String valueText (const juce::RangedAudioParameter*) const;
        static bool isVoicePart (const juce::RangedAudioParameter*);
        const Control* controlAt (juce::Point<int> base) const;
        juce::Point<int> toBase (juce::Point<int> p) const;
        juce::Point<int> fromBase (juce::Point<int> p) const;
        void touch (const Control&);
        void setNormalised (juce::RangedAudioParameter*, float);
        void stepParameter (juce::RangedAudioParameter*, int delta);
        static int steppedValues (const juce::RangedAudioParameter*);  // 0 = a continuous knob
        // Discrete positions of a parameter as the hardware allows them (a
        // continuous one: 128), its position, and setting it in a gesture.
        std::vector<juce::String> chipNamesOf (const juce::RangedAudioParameter*) const;
        int valueCount (const juce::RangedAudioParameter*) const;
        int indexOf (const juce::RangedAudioParameter*) const;
        void setIndex (juce::RangedAudioParameter*, int index, bool gesture = true);  // gesture false: inside a drag or wheel burst
        juce::String engineIdOf (const juce::RangedAudioParameter*) const;
        // M91, the LFO rate's SYNC key: whether a parameter is a synced/free
        // rate, the index range of its current mode (the whole range for any
        // other), an index held inside it, a mode's remembered (or first) value,
        // and switching the mode.
        bool isSyncRate (const juce::RangedAudioParameter*) const;
        std::pair<int, int> modeRange (const juce::RangedAudioParameter*) const;
        int inMode (const juce::RangedAudioParameter*, int index) const;
        int syncDefault (const juce::RangedAudioParameter*, bool sync) const;
        void setSync (juce::RangedAudioParameter*, bool sync);
        static constexpr int kSyncQuarter = 6;  // 1/4 among the synced note lengths
        std::map<juce::String, std::array<int, 2>> rateMemory;  // host id: last synced, last free index (-1: none)
        int dragOffset = 0;  // a drag inside a mode: the mode's first index
        juce::RangedAudioParameter* listParameter() const;
        std::vector<page_model::ListGroup> listGroups (const juce::RangedAudioParameter*) const;
        void moveListHighlight (int delta);
        void pickList (int index);
        // Filter cards: the stored choice, a card set with the jumper kept, the jumper.
        int storedCardOf (int voice) const;
        juce::String cardText (int voice) const;
        void setCard (int voice, int card);
        void stepCard (int voice, int delta);
        void setJumper (int voice, bool on);
        void saveNow();
        void loadGeometry();
        void rescan();

        AmbikaAudioProcessor& audioProcessor;
        int quarters = 4;
        int logicalQuarters = 4;
        float hostPixelScale = 1.0f;
        bool hostCompensated = false;
        juce::Point<int> logicalSizeAt (int requestedQuarters) const;
        int nextFittingSize() const;  // the SIZE key: the next larger size that fits, else the smallest
        Geometry g;
        Sprites sprites;
        juce::Image canvas, scaledCanvas;
        static constexpr int kNumInks = 25;  // ink 0 (transparent) + skin::kPanelInkRoles
        juce::Colour ink[kNumInks];
        std::shared_ptr<const skin::Skin> skinData;  // the skin drawn with (colours, pictures)
        std::map<juce::String, juce::Image> backgrounds;  // the skin's background art, by page and scale
        // A skin layout (Skin.h): the page is drawn as always into
        // sourceCanvas, open panels and lists into overlayCanvas; compose()
        // then places each section where the skin says, into canvas. Mouse
        // points come back through fromWindow().
        bool remap = false;
        juce::String layoutRefused;
        juce::Image sourceCanvas, overlayCanvas;
        std::vector<Mapped> mapped;          // this drawing's sections, canvas pixels
        juce::Point<int> overlayOffset;      // where the overlay layer sits
        mutable int grabbedSection = -1;     // under the pointer at the last move / press (-2: overlay)
        juce::String pageKeyName() const;    // "synth", "mod"... of the page under any panel
        int pageHalf() const;                // 1 or 2
        juce::String validateLayout();       // empty: every section placed, inside, apart
        void compose();
        juce::Point<int> fromWindow (juce::Point<int>) const;
        juce::Image skinBackground (int page, int subPage);
        std::vector<Control> controls;
        std::vector<std::unique_ptr<juce::Component>> proxies;
        int page = 0, subPage = 0;
        int pageBeforeExtras = 0;  // where a second press of EXTRAS or OPTIONS returns to
        int subPageBeforeExtras = 0;  // and which half of it
        bool viewOn = false;
        juce::uint32 viewPressTime = 0;  // when VIEW went down (0: not held)
        juce::Rectangle<int> pressedKey;  // the key under the mouse while it is held (its plate sinks)
        static constexpr int kPeekMs = 400;
        bool dirty = true;
        juce::uint64 shownHash = 0;

        // Editing.
        juce::RangedAudioParameter* dragging = nullptr;
        juce::RangedAudioParameter* focused = nullptr;  // the DATA knob edits it
        juce::String focusLabel, focusSection, focusNote;
        juce::String focusFixed;
        bool focusLocked = false;  // the touched control shows a value but does not edit
        // A voice LED lights above level 8 and goes out below 4, so a voice ringing
        // around one level does not flicker the LED and redraw the panel each tick.
        mutable std::array<bool, kNumVoices> ledLit {};
        std::array<juce::uint8, kNumVoices> seenTriggers {};    // last voice trigger counts read
        std::array<juce::uint32, kNumParts> partFlashTime {};  // when each part last started a note
        int dataTurns = 0;                                       // DATA knob detents turned, for its mark
        bool partFlashing (int part, juce::uint32 now) const
        {
            const auto t = partFlashTime[(size_t) part];
            return t != 0 && now - t < 90u;
        }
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
        // The knob feel (KnobFeel.h): one drag, one wheel gesture.
        knob_feel::Drag drag;
        knob_feel::WheelBurst<juce::RangedAudioParameter> wheelBurst;
        double lastNotchMs = 0.0;
        const void* lastNotchParam = nullptr;
        juce::Point<float> lastDragPoint;
        juce::Point<int> dragKnobCentre;
        bool dragMoved = false;
        float dragAccum = 0.0f;  // DATA and key-range drags: movement not yet a step
        Kind dragKind = Kind::Plain;
        juce::uint32 touchTime = 0;

        // The library.
        std::vector<PresetInfo> library;
        juce::String libraryTag;
        int libraryOrigin = 0;
        int libraryType = 0;
        int libraryTop = 0;
        int librarySelected = -1;
        juce::File librarySelectionFile;
        int librarySelectionPart = -1;
        juce::Rectangle<int> libraryScrollArea, libraryScrollTrack, libraryScrollThumb;
        bool libraryScrollBarDrag = false;
        int libraryScrollGrab = 0;
        // Search by name (UA-034): typed while active, Return or Escape ends it.
        juce::String librarySearch;
        bool searchActive = false;
        // DELETE asks for a second press on the same preset (UA-035).
        int deleteArmed = -1;
        // Native preset context overlay; no separate preset-operation path.
        juce::File presetContextFile;
        juce::Rectangle<int> presetContextArea;
        int presetContextPart = -1, presetContextHighlight = 0;
        bool presetContextConfirm = false, presetContextPress = false;
        bool presetContextValid() const;
        bool presetContextEnabled (int action) const;
        int presetContextAt (juce::Point<int>) const;
        bool presetContextOffersParts() const;               // the LOAD row's part keys
        juce::Rectangle<int> presetContextPartKey (int part) const;
        int presetContextPartAt (juce::Point<int>) const;
        void choosePresetContextPart (int part);             // load the row onto that part
        void openPresetContext (int row, juce::Point<int>);
        void closePresetContext();
        void choosePresetContext (int action);
        void drawPresetContext (juce::Graphics&);
        juce::String libraryMessage;  // the result of the last library action
        std::unique_ptr<juce::FileChooser> chooser;
        void importFiles();
        void choosePresetFolder();  // OPTIONS > PRESET FOLDER > CHOOSE
        void deleteSelected();

        // The source or destination list: the engine id of the slot's parameter, or empty.
        juce::String listId;
        int listHighlight = -1;  // the line Up and Down move to; Enter picks it
        // The list sets the part's CARD (page_model::PartCardSetting)
        // on every voice of the edited part; -1: an ordinary list.
        int listPartCard = -1;
        page_model::PartCards partCards() const;
        void setPartCard (int setting, int index);  // every voice on the edited part
        // The open list's scrolling: the first line shown (-1: not placed yet,
        // the current value is centred when it opens), how far it can go, the
        // highlight it last kept in view, and its window and bar (base pixels).
        int listScroll = -1, listScrollMax = 0, listKeptHighlight = -1;
        juce::Rectangle<int> listArea, listBar;
        juce::Rectangle<int> listOpener;  // the cell that opened the list: a click on it closes the list (M116)
        int listThumbH = 0;   // the bar's thumb, 1x
        bool listBarDrag = false;
        // A list with headed groups cascades (M82/M83): level 1 shows the
        // categories, level 2 the opened category's entries beside its line.
        // 0: a flat list. listCatHighlight: level 1's highlighted category.
        int listLevel = 0, listCategory = -1, listCatHighlight = -1;
        juce::String hoverNote, hoverSection;  // the OPTIONS / EXTRAS line under the mouse (M89)
        bool listCascades (const std::vector<page_model::ListGroup>&) const;
        void openListCategory (int group);
        int groupOfIndex (const std::vector<page_model::ListGroup>&, int index) const;
        // M90: what the last render drew, in canvas pixels (collectLayout
        // scales them to the window).
        int layoutLayer = 0;
        mutable std::vector<LayoutItem> drawn;
        void record (LayoutItem::Kind, const juce::String& group, const juce::String& id, juce::Rectangle<int> box,
                     juce::Rectangle<int> content = {}, juce::Rectangle<int> anchor = {}, bool onGrid = true) const;
        // One click acts once (M81): a press that opens or closes a list or
        // panel acts there, and only the second press of that same double-click
        // is dropped, so it never reaches the control underneath (UA-011) and a
        // double-click never resets what the first press opened or closed.
        // A separate click, however soon, always acts.
        bool pressOpenedOverlay = false;   // the last press opened a list or panel
        bool pressClosedInside = false;    // the last press closed one from inside it (an entry, its key)
        bool pressClosedOverlay = false;   // the last press closed one in any way
        bool doubleBlocked = false;        // the coming mouseDoubleClick does nothing
        // The controls are rebuilt only when drawn: bring them up to date before
        // a press, a wheel notch or a key reads them (a click before the repaint
        // must not hit what was there before).
        void refresh();
        float devicePerCanvas = 1.0f;  // device pixels per canvas pixel at the last paint
        float deviceScale = 1.0f;      // device pixels per view pixel at the last paint
        void scrollListTo (int baseY);

        // A number cell's arrow held down: one step at once, then repeats after
        // 350 ms, from 120 ms apart down to 30 (SRN-8 hold rule).
        juce::RangedAudioParameter* holdParam = nullptr;
        int holdStep = 0, holdRepeats = 0;
        double holdNextMs = 0.0;
        juce::Point<float> holdFrom;
        juce::Rectangle<int> holdArea;  // the pressed half (base pixels)
        void stopHold();

        // The cursor: the cell clicked or moved to last (base pixels), and how
        // DATA, a drag and the wheel step it when it is not a plain parameter.
        juce::Rectangle<int> cursorArea;
        std::function<void (int)> focusStep;
        std::function<juce::String()> focusValueOf;
        bool stepDrag = false;
        int stepDragDone = 0;
        int rangePart = -1, rangeEnd = 0;  // a key-range bar being dragged: the part, 0 = low end, 1 = high
        int modSlot = 1;  // the MOD page's slot: the SLOT box and the selected table line

        // SAVE: the name as 16 letter cells, the tags, in the panel.
        bool saving = false;
        // What SAVE writes: the edited part's patch, the whole multi, or a new
        // name for the library's selected preset (UA-035).
        enum class SaveMode { Part, Multi, Rename, Patch, Sequence };
        SaveMode saveMode = SaveMode::Part;
        juce::File renameFile;
        void openSaveAs (SaveMode);
        StorageObjectType saveObjectType() const;
        void saveCurrentObject();
        void loadAmbikaFile();
        juce::File saveReplaceFile;
        juce::String saveError;
        bool saveCanOverwrite = false;
        int saveMetaField = 0; // 0 name, 1 extra tags, 2 author
        juce::String saveExtraTags, saveAuthor;
        juce::String saveName;
        int saveCursor = 0;
        int savePart = 0;  // the part the open save page writes
        int focusPart = 0;  // the part `focused` belongs to
        juce::StringArray saveTags;

        // HELP / ABOUT, while open.
        std::unique_ptr<InfoOverlay> info;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HardwarePanelView)
    };
}
