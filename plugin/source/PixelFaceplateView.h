// Modified 2026 by Phaos: the pixel faceplate theme, moved here from eureka's PluginEditor.h and changed for Shambika.

#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <array>
#include <atomic>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <vector>

#include "Extras.h"
#include "InfoOverlay.h"
#include "KnobFeel.h"
#include "PageModel.h"
#include "PixelGfx.h"
#include "PluginProcessor.h"
#include "PresetManager.h"
#include "PresetEditPopup.h"
#include "Skin.h"
#include "ThemeView.h"

namespace ambika_plugin
{
    // The hardware faceplate: everything is drawn pixel by pixel into a
    // 640x400 canvas of 16 colours (PixelGfx) and shown at 1x, 2x or 3x with
    // nearest-neighbour scaling. Knobs drag vertically and modulation matrix rows
    // sideways (along their amount bar); the character display
    // shows the section being edited, as the firmware's editor does.
    class PixelFaceplateView final : public ThemeView,
                                     private juce::AsyncUpdater
    {
    public:
        // The sections of the page drawn last (where they are drawn, before
        // a skin layout moves them): what a layout places (tools, tests).
        struct Mapped { juce::String id; juce::Rectangle<int> src, dest; };
        std::vector<Mapped> sections() const;
        explicit PixelFaceplateView (AmbikaAudioProcessor&);
        ~PixelFaceplateView() override;

        juce::String themeId() const override { return themes::pixel; }
        juce::Point<int> preferredSize() const override { return logicalSizeAt (zoomHalves); }
        juce::Point<int> rasterSize() const override { return { scaled (windowW), scaled (windowH) }; }
        void setHostPixelScale (float) override;
        void tick() override;
        const pixel::Palette& currentPalette() const { return palette; }

        static constexpr int canvasWidth = 640;
        static constexpr int canvasHeight = 400;

        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseDoubleClick (const juce::MouseEvent&) override;
        void mouseMove (const juce::MouseEvent&) override;
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
        bool keyPressed (const juce::KeyPress&) override;

        // For tools and tests.
        void showPage (int index);       // 0 synth, 1 mod, 2 multi, 3 presets, 4 seq, 5 extras (page_model::Page)
        int currentPage() const { return page; }
        void toggleExtras();             // EXTRAS key: in, or back to the page it was pressed on
        void editPart (int part);
        void showSaveDialog();
        void showSaveMultiDialog();  // all six parts and the voice setup
        void showOptions() override { dialog = Dialog::Options; refresh(); }
        void showInfo (bool about) override;
        void hideInfo() override;
        bool infoShown() const override { return info != nullptr; }
        InfoOverlay* infoOverlay() const { return info.get(); }
        void resized() override;
        void showList (const juce::String& engineId) { openList (engineId); refresh(); }  // a part parameter's list
        // A cascading list's category opened (its entries beside it), as a click on its row.
        void showListCategory (int category) { render(); openListCategory (category); refresh(); }
        // Tests (ThemeView): see ThemeView.h.
        void collectLayout (std::vector<LayoutItem>&) const override;
        juce::String debugState() const override;
        juce::Point<int> gridOrigin() const override;
        juce::Point<int> gridStep() const override;
        void showCardSettings (int voice)
        {
            wheelBurst.end();
            listKnob = {};
            listHighlight = -1;
            listAnchor = clickedArea;
            resetListScroll();
            cardSettingsVoice = voice;
            partCardList = -1;
            dialog = Dialog::List;
            refresh();
        }
        // The part's CARD list (page_model::PartCardSetting), from its FILTER key.
        void showPartCards (int setting);
        void hideOptions() { if (dialog == Dialog::Options) dialog = Dialog::None; refresh(); }
        // AMBIKA LINK popup (tests and screenshots): ports 1/2 opens a port list.
        void showAmbikaLink (int ports = 0) { dialog = Dialog::Link; linkPortList = ports; refresh(); }
        bool ambikaLinkShown() const { return dialog == Dialog::Link; }
        // The colours popup; a non-zero seed deals the random palettes from it.
        void showColours (juce::int64 seed = 0);
        // The editor as it paints at this zoom: the canvas plus the few things
        // drawn outside the palette (the colours popup's wheel and swatches).
        juce::Image paintedImage (int zoomHalves);
        void setColours (juce::uint32 display, juce::uint32 led, bool save = true);  // 0 = default
        // Zoom in half steps: 2 = 1x, 3 = 1.5x, 4 = 2x, 6 = 3x.
        void setZoom (int halves, bool remember = true);  // remember = false: not saved (fitted to the screen)
        void fitToScreen() override;
        int largestFittingZoom (int halves) const;  // halves, or the largest smaller zoom that fits the screen
        int zoom() const { return zoomHalves; }
        int scaled (int canvasPixels) const { return canvasPixels * rasterHalves / 2; }
        int rasterZoomHalves() const { return rasterHalves; }
        // Section header look: see Canvas::headerBand for the styles.
        void setHeaderStyle (int style);
        // Logo treatment: 0 letters on a panel in the header colour (red and silver
        // styles), 1 letters in the header colour on black, 2 white letters on
        // black, 3 silver letters on black (the default).
        void setLogoVariant (int variant);
        // Touches a control as if it had been clicked (the display follows it);
        // engine id for part parameters, host id otherwise.
        void focusParameter (const juce::String& id, bool asEdit = false);  // asEdit: show the detailed line
        void selectSlot (int slot);  // modulation slot 0..13
        // Draws the current state at 1x and returns it (as shown: a skin's
        // layout applied).
        const pixel::Canvas& renderCanvas();
        // A skin layout refused on load (empty: none, or accepted).
        juce::String layoutRefusal() const { return layoutRefused; }
        // Where a point of the page as drawn (canvas pixels) is shown, in canvas
        // pixels of the window (tests).
        juce::Point<int> toWindow (juce::Point<int> source) const
        {
            for (const auto& m : mapped)
                if (m.src.contains (source))
                    return m.dest.getPosition() + juce::Point<int> ((source.x - m.src.getX()) * m.dest.getWidth() / m.src.getWidth(),
                                                                    (source.y - m.src.getY()) * m.dest.getHeight() / m.src.getHeight());
            return source;
        }

    private:
        // How a value is drawn and answers the mouse (docs/review/20-control-types-review.md).
        enum class Control
        {
            Dial,      // a knob, or a bar (horizontal): drag and wheel
            Buttons,   // 2-3 named choices in a well: a click picks
            DropDown,  // 4 or more: a click opens the list, the wheel steps
            Toggle     // off/on: a click flips
        };

        // A knob drawn this frame.
        struct Knob
        {
            Control control = Control::Dial;
            juce::RangedAudioParameter* param = nullptr;
            juce::String label, shortName, longName, section;
            int maxIndex = -1;  // limits the range (filter variants)
            int minIndex = 0;   // the first value it reaches: an LFO rate with SYNC off starts at the free rates (M91)
            bool enabled = true;
            bool horizontal = false;  // drags sideways (modulation matrix rows)
            int card = -1;  // a voice's filter card: three positions, the SMR4 jumper kept
            juce::String fixedValue;  // shown instead of the value (a setting with no effect here)
        };

        // A clickable area: a knob, or anything with a click handler.
        struct Hit
        {
            juce::Rectangle<int> area;
            int knob = -1;  // index into knobs
            std::function<void()> onClick;
            std::function<void()> onDoubleClick;
            std::function<void (int)> onWheel;
            std::function<void()> onRelease;  // an open list's line: picks on mouse-up
            std::function<void()> onHover;    // an open list's line: a drag over it highlights it
            // An overlay's ground (list, OPTIONS, COLOURS, INIT, EXTRAS): a press on it
            // closes the overlay and then acts on what lies under it (M81, M94).
            bool backdrop = false;
            bool hoverAlways = false;  // onHover runs on a plain mouse move too (a cascading list's rows)
            int presetRow = -1;  // only a real stored-preset row
        };

        using Dialog = page_model::Dialog;

        void handleAsyncUpdate() override;
        // Hash of everything outside the editor that the panel shows, plus the
        // timed messages; the timer redraws only when it changes.
        struct TimerParameter { juce::AudioProcessorParameter* parameter; std::atomic<float>* raw; juce::uint32 bits; };
        std::vector<TimerParameter> timerParameters;
        static juce::uint32 timerParameterBits (const TimerParameter&);
        bool timerParametersMatch() const;
        juce::uint64 shownStateHash() const;
        void refresh();
        void render();
        void renderOnce();
        void buildPlate();
        const Hit* hitAt (juce::Point<int> p) const;
        juce::Point<int> toCanvas (juce::Point<int> p) const
        {
            const juce::Point<int> c { p.x * 2 / rasterHalves, p.y * 2 / rasterHalves };
            return remap ? fromWindow (c) : c;
        }
        // A skin's layout (Skin::place): every section of the page drawn on
        // `canvas` as always, then copied where the skin puts it on `composed`,
        // the canvas shown. Overlays (lists, OPTIONS, dialogs) follow the
        // section they opened from, or are centred.
        juce::String pageKeyName() const;
        void compose();
        juce::Point<int> fromWindow (juce::Point<int> p) const;
        juce::String validateLayout();
        const pixel::Canvas& shown() const { return remap ? composed : canvas; }
        void addHit (juce::Rectangle<int> area, std::function<void()> onClick);
        void addBackdrop (std::function<void()> close);
        // The key or cell the open overlay was opened from: a press on it only closes it.
        juce::Rectangle<int> overlayTrigger() const;
        bool overlayOpen() const { return dialog != Dialog::None || page == page_model::kExtras; }
        juce::Rectangle<int> initKeyArea, optionsKeyArea, extrasKeyArea, saveKeyArea;  // this frame's INIT and SETUP keys
        void button (int x, int y, int w, const juce::String& label, bool on, std::function<void()> onClick, bool withLed = true);

        // Parameters.
        juce::RangedAudioParameter* parameter (const juce::String& id) const;
        juce::RangedAudioParameter* partParameter (const juce::String& engineId) const;
        int engineValue (const juce::String& engineId) const;
        int rawInt (const juce::String& id) const;
        static int stepCount (const Knob& k);
        static bool isStepped (const Knob& k);
        static int indexOf (const Knob& k);
        void setIndex (const Knob& k, int index);
        void setJumper (int voice, bool on);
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
        std::array<bool, kNumVoices> jumperMemory {};  // the SMR4 jumper stays on the card while another card is chosen
        // M91: the last LFO rate used with SYNC lit and with it off, by parameter id;
        // the first switch goes to 1/4 or to a mid speed.
        std::map<juce::String, int> lfoSyncMemory, lfoUnsyncedMemory;
        void toggleLfoSync (juce::RangedAudioParameter* rate);
        static bool isLfoRate (const juce::RangedAudioParameter* p);
        static knob_feel::Kind feelOf (const Knob& k, int values);
        juce::String valueText (const juce::RangedAudioParameter* p) const;
        static juce::String engineIdOf (const juce::String& parameterId);
        void edited();

        // Drawing.
        void drawHeader();
        void drawDisplay();
        void drawSynthPage();
        void drawModPage();
        // The list panel of a drop-down, over the first two rows.
        void drawModList();
        void openList (const juce::String& engineId);  // a part parameter (the MOD matrix)
        void openList (const Knob& k);
        void pickListValue (int index);
        int listCount() const;  // values the open list offers
        Knob listKnob;          // the drop-down the list sets
        int listHighlight = -1; // the line Up and Down move to
        int cardSettingsVoice = -1;  // the list shows this voice's card settings instead
        // The list sets this FILTER setting (page_model::PartCardSetting) on every
        // voice of the edited part; -1: not open.
        int partCardList = -1;
        void drawPartCards();
        void drawCardSettings();
        // One line of an open drop-down: a group head, or a value to pick.
        struct ListLine
        {
            juce::String text;
            bool head = false, on = false;
            int index = -1;  // the value (keyboard highlight), -1 for none
            std::function<void()> pick;
        };
        // Draws an open drop-down at its cell: one column, up to 12 lines,
        // under the cell (or over it when there is no room), scrolling.
        void drawDropDown (const std::vector<ListLine>& lines, juce::Rectangle<int> anchor, std::function<void()> close);
        void resetListScroll() { listScrollSet = false; listKeptHighlight = -2; listBarDragging = false; }
        void dragListBar (int y);
        std::map<const juce::RangedAudioParameter*, juce::Rectangle<int>> listAnchors;  // this frame's list cells
        std::array<juce::Rectangle<int>, kNumVoices> cardAnchors {};  // this frame's card settings keys
        juce::Rectangle<int> clickedArea;  // the area of the click being handled
        juce::Rectangle<int> listAnchor;   // the cell the open list was opened from
        int listScroll = 0, listLineCount = 0, listVisible = 0, listKeptHighlight = -2;
        bool listScrollSet = false, listBarDragging = false;
        // A release that picks a list line ends there: the second press of a
        // double-click at that point must not reach the control underneath (UA-011).
        double swallowUntilMs = 0.0;
        juce::Point<int> swallowPoint;
        bool pressSwallowed = false;
        // The area of the last press that opened or closed an overlay: the second
        // press of a double-click there does nothing more (M80).
        juce::Rectangle<int> lastOverlayPress;
        juce::Rectangle<int> listBarArea;  // the scroll bar's track
        int listThumbH = 0;
        int listGrabOffset = -1;  // where the thumb was grabbed (A17-5); -1 centres it
        // The open list's offered values in line order, with their picks: the
        // keys walk these (A12-1, A17-1), and a release picks the line under it.
        std::vector<std::pair<int, std::function<void()>>> listOffered;
        bool listPressArmed = false;  // a press inside the open list picks on release (UA-040)
        void stepListHighlight (int direction);
        void pickListHighlight();
        // Cascading lists (M82, M83): a list with two or more groups opens on
        // its categories (level 0); a category opens its entries beside its
        // row (level 1). listGroups are the open list's groups this frame.
        std::vector<page_model::ListGroup> listGroups;
        int listLevel = 0, listCategory = -1, listCatHighlight = -1;
        bool listCascades() const { return listGroups.size() >= 2 && cardSettingsVoice < 0 && partCardList < 0; }
        void openListCategory (int category);
        void drawCascade (const std::vector<std::vector<ListLine>>& entries, juce::Rectangle<int> anchor);
        // The floating layer of an open list (M79): its own face, a light rim and a drop shadow.
        void listLayer (int x, int y, int w, int h);
        void listEntry (const ListLine& l, int x, int y, int w, bool highlighted);
        // What this frame drew, for collectLayout (canvas pixels).
        int layoutLayer = 0;
        mutable std::vector<LayoutItem> layoutItems;
        void layoutItem (LayoutItem::Kind kind, juce::Rectangle<int> box, const juce::String& id = {},
                         const juce::String& group = {}, juce::Rectangle<int> content = {});
        // The PRESET library's scroll bar (A17-4).
        juce::Rectangle<int> libraryBarArea;
        int libraryThumbH = 0, libraryThumbY = 0, libraryGrabOffset = -1;
        bool libraryBarDragging = false;
        void dragLibraryBar (int y);
        // The EXTRAS limit on a value's range (YAM shapes, pan target); -1 none.
        int hardwareMaxOf (const juce::RangedAudioParameter* p) const;
        static Control controlOf (const Knob& k);
        static juce::String shortValue (const juce::String& text);  // 5 characters for a well
        // Draws a non-dial control in its 36 x 36 well and adds its click areas.
        void drawWell (const Knob& k, int knobIndex, int cx, int cy);
        void stepDropDown (const Knob& k, int direction);
        double lastNotchMs = 0.0;  // the wheel's previous notch (the LFO RATE border stop)
        juce::RangedAudioParameter* lastNotchParam = nullptr;
        knob_feel::WheelBurst<juce::RangedAudioParameter> wheelBurst;
        knob_feel::Drag drag;
        juce::Point<float> lastDragPoint;
        juce::Point<int> dragKnobCentre;  // canvas point the pointer returns to after a drag
        void drawMultiPage();
        void drawSeqPage();
        void drawExtrasPage();
        void setEngineValue (const juce::String& engineId, int value);  // one host gesture
        void drawPresetsPage();
        void drawDialog();
        void drawInitPopup();
        void drawLinkPopup();
        int linkPortList = 0;  // AMBIKA LINK port drop-down: 0 closed, 1 out, 2 in
        std::array<juce::Rectangle<int>, 2> linkPortAnchors {};
        void drawOptionsPopup();
        void drawColoursPopup();
        void shufflePalettes();
        void pickWheel (juce::Point<int> canvasPoint);
        // Applies the chosen display and LED colours to the shared palette.
        void applyTint();
        // Rebuilds the zoomed overlay from overlay1x; returns the output area it covers.
        juce::Rectangle<int> buildOverlay();
        // The EXTRA a control or its current value belongs to: the whole
        // control (voice mode, unison, pan, output gain, own output) or only the value shown (a YAM shape, the pan target).
        std::optional<AdditionId> isAddition (const juce::RangedAudioParameter* p) const;
        bool isAdditionControl (const juce::RangedAudioParameter* p) const;
        // True when the value shown is one the hardware lacks and its EXTRA is
        // off: it is kept, and shown with " (off)".
        bool valueIsOff (const juce::RangedAudioParameter* p) const;
        juce::String plainValueText (const juce::RangedAudioParameter* p) const;
        void drawScope (int x, int y, int w, int h, juce::String& caption);
        void sectionBand (int x, int y, int w, const juce::String& title, const juce::String& right = {});
        // A popup's ground: a black rim, a well one step darker than a key face, its title band.
        void popupPanel (int x, int y, int w, int h, const juce::String& title, const juce::String& right = {});
        // Faint outline in the header colour around a section occupying rows y to y + h - 1.
        // It runs one pixel outside the section at the top and sides and replaces the
        // section's last row (the black line under its bottom band), so call it after the bands.
        void sectionFrame (int x, int y, int w, int h, const juce::String& title = {});
        void knob (int cx, int cy, int r, int labelBandY, juce::RangedAudioParameter* p, const juce::String& label,
                   const juce::String& shortName, const juce::String& section, bool enabled = true, int maxIndex = -1,
                   const juce::String& fixedValue = {});
        void textField (int x, int y, int w, const juce::String& label, int field);
        void displayLines (juce::String& line0, juce::String& line1) const;
        bool focusVisible() const;
        void notify (const juce::String& message, bool isError = false);
        static juce::StringArray wrap (const juce::String& text, int columns);

        // Presets.
        void refreshLibrary();
        void applyFilter();
        juce::StringArray libraryTags() const;
        const PresetInfo* selectedPreset() const;
        void selectRow (int row);
        void loadSelected();
        void syncLibrarySelection();
        void stepPreset (int direction);
        void quickSave();
        void openRename();
        preset_edit::Draft presetEdit;
        void drawPresetEdit();
        void applyPresetEdit();
        void deleteSelected();
        void loadAmbikaFile();
        void importToLibrary();
        void confirmDialog();
        void closeDialog();
        bool dialogClash() const;
        static bool editText (juce::String& text, const juce::KeyPress& key, int maxLength);

        AmbikaAudioProcessor& audioProcessor;
        juce::AudioProcessorValueTreeState& state;
        PresetManager& presets;

        pixel::Palette palette;
        std::shared_ptr<const skin::Skin> skinData;  // the skin drawn with (its inks)
        pixel::Canvas canvas { canvasWidth, canvasHeight };
        pixel::Canvas plateCache { canvasWidth, canvasHeight };
        bool remap = false;
        int windowW = canvasWidth, windowH = canvasHeight;  // the window in canvas pixels
        juce::String layoutRefused;
        pixel::Canvas pageCanvas { canvasWidth, canvasHeight };  // the page before overlays
        pixel::Canvas composed { canvasWidth, canvasHeight };
        pixel::Canvas composedPlate { canvasWidth, canvasHeight };
        std::vector<Mapped> mapped;
        juce::Rectangle<int> overlayBox;  // overlays drawn over the page (source pixels)
        juce::Point<int> overlayOffset;
        mutable int grabbedSection = -1;
        std::vector<uint8_t> shownPixels;
        juce::Image image;
        int zoomHalves = 4;
        int rasterHalves = 4;
        float hostPixelScale = 1.0f;
        juce::Point<int> logicalSizeAt (int halves) const
        {
            const int physical = dpi::pixelRasterHalves (halves, hostPixelScale);
            return { dpi::logicalPixels (windowW * physical / 2, hostPixelScale),
                     dpi::logicalPixels (windowH * physical / 2, hostPixelScale) };
        }
        int headerStyle = 5;
        int logoVariant = 3;
        int page = 0;
        int pageBeforeExtras = 0;  // where a second press of EXTRAS returns to
        int selectedSlot = 0;
        std::vector<Hit> hits;
        std::vector<Knob> knobs;
        size_t firstPageKnob = 0;

        // Last touched control remains in the display.
        Knob focus;
        // Only a currently pressed control has a reversed label.
        Knob mouseFocus;
        juce::uint32 lastEditTime = 0;

        // Dragging.
        juce::RangedAudioParameter* dragParam = nullptr;
        Knob dragKnob;
        int dragStartIndex = 0;

        // Message in the program window for a moment.
        juce::String toast;
        bool toastIsError = false;
        juce::uint32 toastTime = 0;

        // What the timer last drew from (see shownStateHash).
        juce::uint64 timerStateHash = 0;
        juce::uint32 timerRefreshTime = 0;

        // Preset library.
        std::vector<PresetInfo> library, filtered;
        juce::String search;
        juce::StringArray activeTags;
        int libraryOrigin = 0;
        int libraryType = 0;
        int selectedRow = -1;
        juce::File selectedLibraryFile;
        int scrollRow = 0;
        bool deleteArmed = false, armedAtClick = false;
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
        void drawPresetContext ();
        juce::Rectangle<int> presetContextScrollArea;
        std::unique_ptr<juce::FileChooser> chooser;
        void choosePresetFolder();  // OPTIONS > PRESETS > CHOOSE

        // Save / rename dialog, INIT popup.
        Dialog dialog = Dialog::None;
        StorageObjectType saveType = StorageObjectType::Program;
        int savePart = 0;
        void openStorageSave (StorageObjectType type, int part);
        void saveCurrentObject();
        bool saveCanOverwrite = false;
        juce::File saveReplaceFile;
        juce::File renaming;
        juce::String fieldText[4];  // name, extra tags, author, comment
        juce::StringArray dialogTags;
        int focusedField = 0;
        juce::String dialogError;

        // Colours popup. The wheel and the palette swatches are the only
        // colours outside the 16 inks: drawn at 1x into overlay1x (transparent
        // elsewhere, top left at overlayOrigin on the canvas) and painted,
        // zoomed, over the canvas image.
        int colourTarget = 0;  // 0 display, 1 LED
        std::array<std::pair<juce::uint32, juce::uint32>, 4> palettes {};  // display, LED per scheme
        juce::Random random;
        bool wheelDragging = false;
        float wheelRest = 0.0f;  // part of a notch from a smooth wheel
        juce::Point<int> clickPoint;  // canvas point of the last mouse down
        juce::Image overlay1x, overlayZoomed;
        juce::Point<int> overlayOrigin, overlayZoomedOrigin;
        juce::Rectangle<int> overlayShownArea;  // output pixels the overlay covered when last painted
        juce::uint32 appliedDisplay = 0, appliedLed = 0;
        bool tintApplied = false;
        int shownPaletteVersion = -1;

        // HELP / ABOUT, while open.
        std::unique_ptr<InfoOverlay> info;
        int logoLook() const;

        JUCE_DECLARE_WEAK_REFERENCEABLE (PixelFaceplateView)
        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PixelFaceplateView)
    };
}
