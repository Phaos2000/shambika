// Modified 2026 by Phaos: new file, part of Shambika (based on eureka).

#include "HardwarePanelView.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <optional>

#include "AmbikaImport.h"
#include "ThemePalette.h"
#include "CharLcd.h"
#include "controller_tables.h"
#include "parameters.h"
#include "PageModel.h"
#include "PluginParameters.h"
#include "PresetSort.h"
#include "PresetEditPopup.h"
#include "MidiSlotMenu.h"
#include "Scope.h"
#include "ShambikaHardware.h"

namespace ambika_plugin
{
    namespace
    {
        // The theme's inks (index 0 is transparent) come from the skin; the
        // built-in values are skin::panelRoles().
        enum Ink { kOutline = 1, kPlate = 2, kHeld = 3, kField = 4, kBody = 5, kLit = 6, kGrey = 7, kLegend = 8,
                   kLcdBack = 10, kLcdOff = 11, kLcdOn = 12, kAccent = 14, kAccentDim = 16, kActivity = 17,
                   kTintWarm = 18, kTintCool = 19, kTintSlate = 20, kTintSeq = 21, kTintMulti = 22, kTintConfig = 23,
                   kLibrarySecondary = 24 };

        int stripInk (const juce::String& title)
        {
            // In Panel, the NOTES section is the pattern lane.
            switch (palette::sectionOf (
                title, palette::NotesContext::pattern))
            {
                case palette::Section::warm:     return kTintWarm;
                case palette::Section::cool:     return kTintCool;
                case palette::Section::slate:    return kTintSlate;
                case palette::Section::sequence: return kTintSeq;
                case palette::Section::multi:    return kTintMulti;
                default:                         return kTintConfig;
            }
        }

        // The LED sprite recoloured: its brightness kept, its hue that of
        // `to`; near-white highlights stay white.
        juce::Image recolouredLed (const juce::Image& source, juce::Colour to)
        {
            auto out = source.createCopy().convertedToFormat (juce::Image::ARGB);
            for (int y = 0; y < out.getHeight(); ++y)
                for (int x = 0; x < out.getWidth(); ++x)
                {
                    const auto c = out.getPixelAt (x, y);
                    if (c.getAlpha() == 0)
                        continue;
                    const float v = juce::jlimit (0.0f, 1.0f, c.getFloatRed() / (240.0f / 255.0f));
                    const float white = juce::jlimit (0.0f, 1.0f, (c.getFloatBlue() - 0.12f * v) / 0.88f);
                    const auto tinted = juce::Colour::fromFloatRGBA (to.getFloatRed() * v, to.getFloatGreen() * v,
                                                                     to.getFloatBlue() * v, 1.0f);
                    out.setPixelAt (x, y, tinted.interpolatedWith (juce::Colours::white, white).withAlpha (c.getAlpha()));
                }
            return out;
        }

        constexpr int kFrames = 31;
        constexpr int kTouchMs = 2500;
        constexpr int kLine = 24;
        // A chip in a 60 px table cell: 4 px each side; a pair halves it, 4 px apart.
        constexpr int kTableChip = 48;  // halves of 22 with a 4 px gap (A08-2)
        constexpr int e1 (int k) { return 24 + 60 * k; }
        constexpr int rt1 (int r) { return 24 + 120 * r; }
        constexpr int kKeyPlate = 48;  // every key's label plate, 1x pixels: the chip width (M85)
        constexpr int cx1 (int c) { return 54 + 60 * c; }
        constexpr int cy1 (int r) { return 84 + 120 * r; }
        inline int width1 (const juce::String& s) { return s.length() * 6 - 1; }
        // 1.5x legends: the 5 x 7 glyph widened to 8 x 10 by doubling these columns and rows.
        constexpr int kWideCols[5] = { 2, 1, 2, 1, 2 };
        constexpr int kWideRows[7] = { 2, 1, 1, 2, 1, 1, 2 };

        juce::Image load (const char* name)
        {
            int size = 0;
            const char* data = ShambikaHardware::getNamedResource (name, size);
            if (data == nullptr)
                return {};
            auto image = juce::ImageFileFormat::loadFrom (data, (size_t) size);
            return juce::SoftwareImageType().convert (image.convertedToFormat (juce::Image::ARGB));
        }

        // Doubles every pixel of source into out, reusing out when it is already the right size.
        void doubleInto (const juce::Image& source, juce::Image& out)
        {
            if (out.isNull() || out.getWidth() != source.getWidth() * 2 || out.getHeight() != source.getHeight() * 2)
                out = juce::Image (juce::Image::ARGB, source.getWidth() * 2, source.getHeight() * 2, false,
                                   juce::SoftwareImageType());
            const juce::Image::BitmapData src (source, juce::Image::BitmapData::readOnly);
            juce::Image::BitmapData dst (out, juce::Image::BitmapData::writeOnly);
            for (int y = 0; y < source.getHeight(); ++y)
            {
                const auto* in = reinterpret_cast<const juce::uint32*> (src.getLinePointer (y));
                auto* a = reinterpret_cast<juce::uint32*> (dst.getLinePointer (2 * y));
                auto* b = reinterpret_cast<juce::uint32*> (dst.getLinePointer (2 * y + 1));
                for (int x = 0; x < source.getWidth(); ++x)
                    a[2 * x] = a[2 * x + 1] = b[2 * x] = b[2 * x + 1] = in[x];
            }
        }

        // Averages every 2 x 2 block of source into one pixel of out (the
        // 0.75x panel from the 1.5x drawing), reusing out when it fits.
        void halveInto (const juce::Image& source, juce::Image& out)
        {
            const int w = source.getWidth() / 2, h = source.getHeight() / 2;
            if (out.isNull() || out.getWidth() != w || out.getHeight() != h)
                out = juce::Image (juce::Image::ARGB, w, h, false, juce::SoftwareImageType());
            const juce::Image::BitmapData src (source, juce::Image::BitmapData::readOnly);
            juce::Image::BitmapData dst (out, juce::Image::BitmapData::writeOnly);
            for (int y = 0; y < h; ++y)
            {
                const auto* a = reinterpret_cast<const juce::uint32*> (src.getLinePointer (2 * y));
                const auto* b = reinterpret_cast<const juce::uint32*> (src.getLinePointer (2 * y + 1));
                auto* o = reinterpret_cast<juce::uint32*> (dst.getLinePointer (y));
                for (int x = 0; x < w; ++x)
                {
                    const juce::uint32 p[4] = { a[2 * x], a[2 * x + 1], b[2 * x], b[2 * x + 1] };
                    juce::uint32 result = 0;
                    for (int shift = 0; shift < 32; shift += 8)
                    {
                        juce::uint32 sum = 2;  // rounds to nearest
                        for (auto v : p)
                            sum += (v >> shift) & 0xffu;
                        result |= (sum / 4) << shift;
                    }
                    o[x] = result;
                }
            }
        }

        juce::String upper (const juce::String& s) { return s.toUpperCase(); }

        // The EXTRAS greying, as the pixel theme does it
        // (PixelFaceplateView::isAddition / isAdditionControl / knob).
        // A whole control the hardware lacks: its EXTRA, else none.
        std::optional<AdditionId> controlAddition (const juce::RangedAudioParameter* p)
        {
            if (p == nullptr)
                return std::nullopt;
            const auto id = p->paramID;
            if (id == kVoiceModeId)
                return AdditionId::VoiceModes;
            if (id == kUnisonId)
                return AdditionId::Unison;
            if (id == kOutputGainId)
                return AdditionId::OutputGain;
            if (engineParameterId (id) == "part_pan")
                return AdditionId::Pan;
            if (engineParameterId (id).startsWith ("yam_filter_"))
                return AdditionId::Yam;
            for (int v = 0; v < kNumVoices; ++v)
            {
                if (id == voiceOutputId (v))
                    return AdditionId::OwnOutputs;
            }
            return std::nullopt;
        }

        // With the YAM or PAN MOD extra off, the last index the hardware
        // offers (the added values sit at the end of the list); -1 if the
        // control has no such limit.
        int hardwareMaxIndex (AmbikaAudioProcessor& processor, const juce::RangedAudioParameter* p)
        {
            if (p == nullptr)
                return -1;
            const auto engineId = engineParameterId (p->paramID);
            if ((engineId == "osc1_shape" || engineId == "osc2_shape") && ! processor.extraOn (AdditionId::Yam))
                return ambika::WAVEFORM_LAST - 1;
            if (engineId.startsWith ("mod") && engineId.endsWith ("_destination") && ! processor.extraOn (AdditionId::PanMod))
                return ambika::MOD_DST_LAST - 1;
            return -1;
        }
    }

    // An invisible child over one control, for screen readers: the panel
    // itself is one painted image. Mouse clicks pass through to the panel.
    class HardwareControlProxy final : public juce::Component
    {
    public:
        struct Info
        {
            juce::String title, description;
            bool slider = false, button = false, readOnly = true;
            std::function<double()> value;
            std::function<juce::String()> valueText;
            std::function<void (double)> setValue;
            std::function<void (const juce::String&)> setText;
            std::function<void()> press;
        };

        HardwareControlProxy()
        {
            setInterceptsMouseClicks (false, false);
            setWantsKeyboardFocus (false);
        }

        void setInfo (Info newInfo)
        {
            const bool roleChanged = newInfo.slider != info.slider || newInfo.button != info.button;
            info = std::move (newInfo);
            if (getTitle() != info.title)
                setTitle (info.title);
            if (getDescription() != info.description)
                setDescription (info.description);
            if (roleChanged)
                invalidateAccessibilityHandler();
        }

        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
        {
            if (info.slider)
                return std::make_unique<juce::AccessibilityHandler> (
                    *this, juce::AccessibilityRole::slider, juce::AccessibilityActions(),
                    juce::AccessibilityHandler::Interfaces { std::make_unique<Value> (*this) });
            if (info.button)
                return std::make_unique<juce::AccessibilityHandler> (
                    *this, juce::AccessibilityRole::button,
                    juce::AccessibilityActions().addAction (juce::AccessibilityActionType::press,
                                                            [this] { if (info.press) info.press(); }));
            return std::make_unique<juce::AccessibilityHandler> (*this, juce::AccessibilityRole::staticText);
        }

    private:
        struct Value final : public juce::AccessibilityValueInterface
        {
            explicit Value (HardwareControlProxy& o) : owner (o) {}
            bool isReadOnly() const override { return owner.info.readOnly; }
            double getCurrentValue() const override { return owner.info.value ? owner.info.value() : 0.0; }
            juce::String getCurrentValueAsString() const override { return owner.info.valueText ? owner.info.valueText() : juce::String(); }
            void setValue (double v) override { if (! isReadOnly() && owner.info.setValue) owner.info.setValue (v); }
            void setValueAsString (const juce::String& t) override { if (! isReadOnly() && owner.info.setText) owner.info.setText (t); }
            AccessibleValueRange getRange() const override { return { { 0.0, 1.0 }, 0.01 }; }
            HardwareControlProxy& owner;
        };

        Info info;
    };

    HardwarePanelView::HardwarePanelView (AmbikaAudioProcessor& p)
        : audioProcessor (p)
    {
        static_assert (kNumInks == skin::kPanelInkRoles + 1, "Palette size mismatch");
        skinData = skin::load (p.skin());
        if (skinData->base != themes::hardware)
            skinData = skin::load (skin::kPanelId);
        ink[0] = juce::Colour (0x00000000);
        const auto& roles = skin::panelRoles();
        for (int i = 1; i < kNumInks; ++i)
            ink[i] = juce::Colour (skinData->colour (roles[(size_t) i - 1].name, roles[(size_t) i - 1].argb));
        setOpaque (true);
        setWantsKeyboardFocus (true);
        setTitle ("Shambika hardware panel");
        quarters = logicalQuarters = nearestSize (p.hardwareZoomQuarters());
        remap = skinData->hasLayout;
        loadGeometry();
        rescan();
        if (remap)
        {
            // A layout that would hide anything is refused: Panel instead.
            layoutRefused = validateLayout();
            if (layoutRefused.isNotEmpty())
            {
                remap = false;
                skinData = skin::load (skin::kPanelId);
                const auto& panelRoles = skin::panelRoles();
                for (int i = 1; i < kNumInks; ++i)
                    ink[i] = juce::Colour (panelRoles[(size_t) i - 1].argb);
                backgrounds.clear();
                loadGeometry();
                focusNote = "skin refused: " + layoutRefused;
                touchTime = juce::Time::getMillisecondCounter();
            }
            dirty = true;
        }
    }

    HardwarePanelView::~HardwarePanelView()
    {
        stopHold();  // a held arrow never leaves a gesture open (A06-1)
        wheelBurst.end();
        if (dragging != nullptr)
            dragging->endChangeGesture();
        dragging = nullptr;
        if (dataDrag && focused != nullptr)
            focused->endChangeGesture();
    }

    void HardwarePanelView::syncAccessibility()
    {
        while (proxies.size() > controls.size())
        {
            removeChildComponent (proxies.back().get());
            proxies.pop_back();
        }
        while (proxies.size() < controls.size())
        {
            proxies.push_back (std::make_unique<HardwareControlProxy>());
            addAndMakeVisible (*proxies.back());
        }
        if (info != nullptr)
            info->toFront (false);  // HELP / ABOUT stays over the screen-reader children
        for (size_t i = 0; i < controls.size(); ++i)
        {
            const auto& c = controls[i];
            auto& proxy = static_cast<HardwareControlProxy&> (*proxies[i]);
            const auto bounds = quarters == 8 ? c.area * 2
                              : quarters == 3 ? juce::Rectangle<int> (c.area.getX() / 2, c.area.getY() / 2,
                                                                      (c.area.getWidth() + 1) / 2, (c.area.getHeight() + 1) / 2)
                                              : c.area;
            if (proxy.getBounds() != bounds)
                proxy.setBounds (bounds);

            HardwareControlProxy::Info info;
            const auto label = c.label.toLowerCase(), sectionName = c.section.toLowerCase();
            info.title = sectionName.isNotEmpty() && ! label.contains (sectionName) ? sectionName + " " + label : label;
            info.description = c.description.isNotEmpty() ? c.description : c.note;
            auto* param = c.param;
            if (c.arrowStep != 0 && param != nullptr)
            {
                // A number cell's arrow half: a button for one step.
                info.title << (c.arrowStep > 0 ? " up" : " down");
                info.button = true;
                info.press = [this, param, step = c.arrowStep]
                {
                    setIndex (param, indexOf (param) + step);
                    dirty = true;
                    repaint();
                };
            }
            else if (c.kind == Kind::Chip && c.onClick)
            {
                // A chip is a button for its one value ("filter mode lp").
                if (c.fixedValue.isNotEmpty())
                    info.title << " " << c.fixedValue.toLowerCase();
                info.button = true;
                info.press = [this, action = c.onClick]
                {
                    action();
                    dirty = true;
                    repaint();
                };
            }
            else if (param != nullptr || c.fixedText)
            {
                info.slider = true;
                const bool editable = param != nullptr && ! c.fixedText;
                info.readOnly = ! editable;
                info.value = [param] { return param != nullptr ? (double) param->getValue() : 0.0; };
                if (c.fixedText)
                    info.valueText = [fixedValue = c.fixedValue] { return fixedValue; };
                else
                    info.valueText = [this, param] { return valueText (param); };
                if (editable)
                {
                    info.setValue = [this, param] (double v)
                    {
                        param->beginChangeGesture();
                        setNormalised (param, (float) v);
                        param->endChangeGesture();
                        dirty = true;
                        repaint();
                    };
                    info.setText = [this, param] (const juce::String& t)
                    {
                        param->beginChangeGesture();
                        setNormalised (param, param->getValueForText (t));
                        param->endChangeGesture();
                        dirty = true;
                        repaint();
                    };
                }
            }
            else if (c.onStep)
            {
                info.slider = true;
                info.readOnly = false;
                info.value = [] { return 0.5; };
                info.valueText = c.valueOf ? c.valueOf : std::function<juce::String()> ([] { return juce::String(); });
                info.setValue = [this, step = c.onStep] (double v)
                {
                    step (v > 0.5 ? 1 : v < 0.5 ? -1 : 0);
                    dirty = true;
                    repaint();
                };
            }
            else if (c.onClick)
            {
                info.button = true;
                info.press = [this, action = c.onClick]
                {
                    action();
                    dirty = true;
                    repaint();
                };
            }
            proxy.setInfo (std::move (info));
        }
    }

    juce::Point<int> HardwarePanelView::preferredSize() const
    {
        return logicalSizeAt (logicalQuarters);
    }

    void HardwarePanelView::loadGeometry()
    {
        partLedFor = -1;  // the PART LEDs are remade from this size's LED picture
        g.big = quarters == 6 || quarters == 3;
        const bool big = g.big;
        g.U = g.q (16);
        g.T = big ? 2 : 1;
        g.FW = big ? 8 : 5;
        g.FH = big ? 10 : 7;
        g.FA = g.FW + 1;
        g.KN = g.q (48);
        g.HK = g.KN / 2;
        g.KW = g.q (32);
        g.KH = g.q (16);
        g.KS = g.q (2);
        g.LD = g.q (8);
        g.PAD = g.q (2);
        g.DOT = big ? 3 : 2;
        g.CHX = 7 * g.DOT;
        g.CHY = big ? 32 : 22;
        g.LCDW = 39 * g.U;
        g.LCDH = 5 * g.U;
        g.W = g.q (kWidth);
        g.H = g.q (kHeight);

        const juce::String s = big ? "_1h5x_png" : "_1x_png";
        // A skin's picture replaces the built-in one only at exactly the same
        // size: the layout is fixed, a skin changes looks only.
        const auto get = [this, &s, big] (const char* base)
        {
            auto builtIn = load ((juce::String (base) + s).toRawUTF8());
            const auto own = skinData->image (juce::String (base) + (big ? "_1h5x.png" : "_1x.png"));
            if (own.isValid() && own.getBounds() == builtIn.getBounds())
                return own;
            return builtIn;
        };
        sprites.knob = get ("knob");
        sprites.knobData = get ("knobdata");
        sprites.key = get ("key");
        {
            // The key face (M84): a moulded cap, not a lit top line. It fades from
            // a little lighter at the top to a little darker at the bottom, with
            // a faint top edge and a dark bottom edge; the outline and the drop
            // shadow stay as drawn. At 1.5x each step is 2 px tall, so 0.75x (the
            // 1.5x drawing halved) keeps one colour per row: no banding.
            sprites.key = sprites.key.convertedToFormat (juce::Image::ARGB);
            juce::Graphics kg (sprites.key);
            const int t = g.T, w = sprites.key.getWidth(), steps = (g.KH - 2 * t) / t;
            const auto role = [this] (const char* name)
            {
                for (const auto& r : skin::panelRoles())
                    if (juce::String (r.name) == name)
                        return juce::Colour (skinData->colour (name, r.argb));
                return juce::Colour();
            };
            const auto top = role ("keyFaceTop"), bottom = role ("keyFaceBottom");
            for (int step = 0; step < steps; ++step)
            {
                const float f = steps > 1 ? (float) step / (float) (steps - 1) : 0.0f;
                auto c = top.interpolatedWith (bottom, f);
                if (step == 0)
                    c = role ("keyEdgeTop");
                else if (step == steps - 1)
                    c = role ("keyEdgeBottom");
                kg.setColour (c);
                kg.fillRect (t, t + step * t, w - 2 * t, t);
            }
        }
        sprites.keyDown = get ("keydown");
        sprites.ledOff = get ("ledoff");
        // On (selected part, current page, a key's state) in the accent; note
        // activity and second states in blue, distinct for red-green colour
        // blindness (M101).
        sprites.ledOn = get ("ledorange");
        {
            // The activity LED: the skin's own ledactivity picture if it has one
            // (same size as the LEDs), else the built-in orange LED in the
            // activity colour (recolouredLed reads an orange picture).
            const auto own = skinData->image (juce::String ("ledactivity") + (big ? "_1h5x.png" : "_1x.png"));
            sprites.ledActivity = own.isValid() && own.getBounds() == sprites.ledOn.getBounds()
                                      ? own
                                      : recolouredLed (load ((juce::String ("ledorange") + s).toRawUTF8()), ink[kActivity]);
        }
        sprites.ledRed = get ("ledred");
        sprites.screw = get ("screw");
        sprites.logo = get ("logo");
        if (remap)
        {
            const auto window = windowAt (big ? 6 : 4);
            sourceCanvas = juce::Image (juce::Image::ARGB, g.W, g.H, true, juce::SoftwareImageType());
            overlayCanvas = juce::Image (juce::Image::ARGB, g.W, g.H, true, juce::SoftwareImageType());
            canvas = juce::Image (juce::Image::ARGB, window.x, window.y, false, juce::SoftwareImageType());
        }
        else
            canvas = juce::Image (juce::Image::ARGB, g.W, g.H, false, juce::SoftwareImageType());
        dirty = true;
    }

    int HardwarePanelView::nearestSize (int q)
    {
        int best = kSizes[0];
        for (int s : kSizes)
            if (s <= q)
                best = s;
        return best;
    }

    int HardwarePanelView::nextFittingSize() const
    {
        for (int s : kSizes)
            if (s > logicalQuarters && fits (logicalSizeAt (s)))
                return s;
        return kSizes[0];
    }

    void HardwarePanelView::fitToScreen()
    {
        int q = nearestSize (audioProcessor.hardwareZoomQuarters());
        while (q > kSizes[0] && ! fits (logicalSizeAt (q)))
            q = nearestSize (q - 1);
        setSizeQuarters (q, false);
    }

    juce::Point<int> HardwarePanelView::logicalSizeAt (int requestedQuarters) const
    {
        const int rasterQuarters = dpi::panelRasterQuarters (requestedQuarters, hostPixelScale);
        if (rasterQuarters <= 0) return windowAt (requestedQuarters);
        const auto raster = windowAt (rasterQuarters);
        return { dpi::logicalPixels (raster.x, hostPixelScale), dpi::logicalPixels (raster.y, hostPixelScale) };
    }
    void HardwarePanelView::setHostPixelScale (float scale)
    {
        scale = dpi::validScale (scale);
        if (dpi::near (scale, hostPixelScale)) return;
        hostPixelScale = scale;
        fitToScreen();
    }

    void HardwarePanelView::setSizeQuarters (int newQuarters, bool remember)
    {
        closePresetContext();
        newQuarters = nearestSize (newQuarters);
        if (remember)
            audioProcessor.setHardwareZoomQuarters (newQuarters);
        // Prefer a supported integer physical raster when the resulting
        // logical size stays within the approved 12% jump tolerance.
        const int preferredRaster = dpi::panelRasterQuarters (newQuarters, hostPixelScale);
        const bool compensate = preferredRaster > 0;
        const int rasterQuarters = compensate ? preferredRaster : newQuarters;
        const auto transform = compensate ? juce::AffineTransform::scale (1.0f / hostPixelScale) : juce::AffineTransform();
        if (newQuarters == logicalQuarters && rasterQuarters == quarters
            && compensate == hostCompensated && getTransform() == transform)
            return;
        logicalQuarters = newQuarters;
        hostCompensated = compensate;
        setTransform (transform);
        const bool rasterChanged = quarters != rasterQuarters;
        quarters = rasterQuarters;
        if (rasterChanged) loadGeometry();
        repaint();
        if (onPreferredSizeChanged)
            onPreferredSizeChanged();
    }

    void HardwarePanelView::setView (bool on)
    {
        viewOn = on;
        dirty = true;
        repaint();
    }

    void HardwarePanelView::showPage (int newPage, int newSubPage)
    {
        closePresetContext();
        const int previous = page;
        page = juce::jlimit (0, kOptionsPage, newPage);
        optionsShowsLink = false;
        const auto aside = [] (int p) { return p == page_model::kExtras || p == kOptionsPage; };
        if (aside (page) && ! aside (previous))
        {
            pageBeforeExtras = previous;
            subPageBeforeExtras = subPage;
        }
        subPage = newSubPage;
        cursorArea = {};
        saving = false;
        listId = {};  // a drop-down's list belongs to the page it opened on
        listHighlight = -1;
        stopHold();  // a held arrow stops when the page changes
        if (page == page_model::kPresets)
            syncLibrarySelection();
        dirty = true;
        repaint();
    }

    void HardwarePanelView::selectPage (int newPage)
    {
        // Pressing the shown page's key again turns to its second page, as on the hardware.
        listId = {};
        saving = false;
        const bool twoPages = newPage == page_model::kSeq;
        if (newPage == page && twoPages)
            showPage (page, 1 - subPage);
        else if (newPage == page && (page == page_model::kExtras || page == kOptionsPage))
            showPage (pageBeforeExtras, subPageBeforeExtras);  // pressed again: back
        else
            showPage (newPage, 0);
    }

    void HardwarePanelView::rescan()
    {
        closePresetContext();
        const int part = audioProcessor.editedPart();
        const bool partChanged = librarySelectionPart != part;
        if (partChanged)
        {
            libraryTop = 0;
            librarySelectionPart = part;
            librarySelectionFile = audioProcessor.presets().presetFile (part);
        }
        library.clear();
        for (auto info : audioProcessor.presets().scan())
            if (preset_sort::originMatches (info, libraryOrigin) && preset_sort::typeMatches (info, libraryType))
            {
                info.tags = preset_sort::soundTags (info);
                library.push_back (std::move (info));
            }
        if (libraryTag.isNotEmpty())
            library.erase (std::remove_if (library.begin(), library.end(),
                                           [this] (const PresetInfo& i) { return ! i.tags.contains (libraryTag, true); }),
                           library.end());
        if (librarySearch.isNotEmpty())
            library.erase (std::remove_if (library.begin(), library.end(),
                                           [this] (const PresetInfo& i) {
                                               return ! preset_sort::presetMatches (i, librarySearch)
                                                   && ! audioProcessor.presets().midiSlotLabelForFile (i.file).removeCharacters (" ")
                                                       .containsIgnoreCase (librarySearch.removeCharacters (" "));
                                           }),
                           library.end());
        preset_sort::sortPresets (library, preset_sort::orderFromInt (audioProcessor.presetSortOrder()));
        librarySelected = -1;
        libraryTop = juce::jlimit (0, juce::jmax (0, (int) library.size() - 14), libraryTop);
        for (int i = 0; i < (int) library.size(); ++i)
            if (library[(size_t) i].file == librarySelectionFile)
            {
                librarySelected = i;
                if (partChanged)
                    libraryTop = juce::jlimit (0, juce::jmax (0, (int) library.size() - 14), i - 7);
                break;
            }
        deleteArmed = -1;
    }

    void HardwarePanelView::selectLibraryRow (int index)
    {
        if (index < 0 || index >= (int) library.size())
            return;
        if (librarySelected != index)
        {
            deleteArmed = -1;
            libraryMessage = {};
        }
        searchActive = false;
        librarySelected = index;
        librarySelectionFile = library[(size_t) index].file;
        if (index < libraryTop)
            libraryTop = index;
        else if (index >= libraryTop + 14)
            libraryTop = index - 13;
        dirty = true;
        repaint();
    }

    void HardwarePanelView::loadLibrarySelection()
    {
        if (librarySelected < 0 || librarySelected >= (int) library.size())
            return;
        {
            // As the hardware: a load with unsaved changes stores a version first (<< returns to it).
            const auto type = library[(size_t) librarySelected].objectType;
            const int part = audioProcessor.editedPart();
            audioProcessor.clipboard().snapshotBeforeLoad (type, part, audioProcessor.presets());
        }
        const auto result = audioProcessor.presets().load (
            audioProcessor.editedPart(), library[(size_t) librarySelected].file);
        const auto& info = library[(size_t) librarySelected];
        const int part = audioProcessor.editedPart();
        const bool multi = info.objectType == StorageObjectType::Multi;
        libraryMessage = result.failed() ? upper (result.getErrorMessage())
                       : ! multi && ! audioProcessor.partHasVoices (part)
                           ? "PART " + juce::String (part + 1) + " HAS NO VOICES: OPTIONS > VOICES ON"
                           : juce::String ("LOADED ") + preset_sort::fullTypeLabel (info.objectType) + " / " + preset_sort::provenanceLabel (info)
                             + (multi ? juce::String (" / ALL PARTS") : " / PART " + juce::String (part + 1));
        dirty = true;
        repaint();
    }

    void HardwarePanelView::syncLibrarySelection()
    {
        librarySelectionPart = audioProcessor.editedPart();
        librarySelectionFile = audioProcessor.presets().presetFile (librarySelectionPart);
        rescan();
        libraryTop = librarySelected >= 0
            ? juce::jlimit (0, juce::jmax (0, (int) library.size() - 14), librarySelected - 7)
            : 0;
    }

    void HardwarePanelView::deleteSelected()
    {
        if (librarySelected < 0 || librarySelected >= (int) library.size())
            return;
        const auto info = library[(size_t) librarySelected];
        if (info.factory)
        {
            libraryMessage = "ROM PRESETS ARE READ ONLY";
            return;
        }
        if (deleteArmed != librarySelected)
        {
            deleteArmed = librarySelected;  // the first press only asks
            libraryMessage = "DELETE AGAIN TO CONFIRM";
            return;
        }
        const auto result = audioProcessor.presets().remove (info.file);
        if (result.wasOk())
            librarySelectionFile = juce::File();
        libraryMessage = result.wasOk() ? "MOVED TO THE TRASH: " + upper (info.name) : upper (result.getErrorMessage());
        rescan();
    }

    void HardwarePanelView::choosePresetFolder()
    {
        juce::Component::SafePointer<HardwarePanelView> safe (this);
        const ChooserCompletion complete = [safe] (const juce::Array<juce::File>& files)
        {
            if (safe == nullptr || files.isEmpty() || files[0] == juce::File()) return;
            safe->audioProcessor.setPresetFolder (files[0]);
            safe->rescan();
            safe->dirty = true;
            safe->repaint();
        };
        if (testChooserResult) { testChooserResult (TestChooserKind::folder, complete); return; }
        if (testNoFileChooser) { ++testFolderChooserRequests; return; }
        chooser = std::make_unique<juce::FileChooser> ("Choose the Shambika preset folder", audioProcessor.presetFolder());
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                              [complete] (const juce::FileChooser& fc) { complete (fc.getResults()); });
    }

    void HardwarePanelView::loadAmbikaFile()
    {
        const int part = audioProcessor.editedPart();
        const bool yamHardware = audioProcessor.importsYam();
        juce::Component::SafePointer<HardwarePanelView> safe (this);
        const ChooserCompletion complete = [safe, part, yamHardware] (const juce::Array<juce::File>& files)
        {
            if (safe == nullptr || files.isEmpty() || files[0] == juce::File()) return;
            // As a library load: a version first, so << returns to it.
            safe->audioProcessor.clipboard().snapshotBeforeLoad (StorageClipboard::typeOfAmbikaFile (files[0]), part,
                                                                 safe->audioProcessor.presets());
            const auto result = safe->audioProcessor.presets().load (part, files[0], yamHardware);
            safe->libraryMessage = result.wasOk() ? "LOADED " + upper (files[0].getFileName()) : upper (result.getErrorMessage());
            safe->rescan(); safe->dirty = true; safe->repaint();
        };
        if (testChooserResult) { testChooserResult (TestChooserKind::load, complete); return; }
        if (testNoFileChooser) return;
        chooser = std::make_unique<juce::FileChooser> (juce::String ("Load ") + (yamHardware ? "YAM" : "stock Ambika") + " file into part " + juce::String (part + 1), juce::File(), ambika_format::kFilePatterns);
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [complete] (const juce::FileChooser& fc) { complete (fc.getResults()); });
    }

    void HardwarePanelView::importFiles()
    {
        const bool yamHardware = audioProcessor.importsYam();
        juce::Component::SafePointer<HardwarePanelView> safe (this);
        const ChooserCompletion complete = [safe, yamHardware] (const juce::Array<juce::File>& files)
        {
            if (safe == nullptr || files.isEmpty()) return;
            juce::StringArray errors;
            const int added = safe->audioProcessor.presets().importToLibrary (files, errors, yamHardware);
            safe->libraryMessage = "ADDED " + juce::String (added) + " TO IMPORTED"
                                   + (errors.isEmpty() ? juce::String() : ", " + juce::String (errors.size()) + " SKIPPED");
            safe->rescan(); safe->dirty = true; safe->repaint();
        };
        if (testChooserResult) { testChooserResult (TestChooserKind::import, complete); return; }
        if (testNoFileChooser) return;
        chooser = std::make_unique<juce::FileChooser> (juce::String ("Add ") + (yamHardware ? "YAM" : "stock Ambika") + " files to the Shambika library", juce::File(), ambika_format::kFilePatterns);
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles
                                  | juce::FileBrowserComponent::canSelectMultipleItems,
                              [complete] (const juce::FileChooser& fc) { complete (fc.getResults()); });
    }

    //==========================================================================
    // State

    juce::RangedAudioParameter* HardwarePanelView::parameter (const juce::String& hostId) const
    {
        return audioProcessor.parameters().getParameter (hostId);
    }

    juce::RangedAudioParameter* HardwarePanelView::partParameter (const juce::String& engineId) const
    {
        return parameter (partParameterId (audioProcessor.editedPart(), engineId));
    }

    juce::String HardwarePanelView::valueText (const juce::RangedAudioParameter* p) const
    {
        if (p == nullptr)
            return {};
        if (dynamic_cast<const juce::AudioParameterFloat*> (p) != nullptr)
            return juce::String::formatted ("%+.1f dB", p->convertFrom0to1 (p->getValue()));
        // A voice on no part: a dash, as the hardware shows it.
        if (isVoicePart (p) && juce::roundToInt (p->convertFrom0to1 (p->getValue())) == 0)
            return "-";
        // A sequencer note: its name, or a dash on a step with the gate off,
        // as the pixel theme shows it.
        const auto id = p->getParameterID();
        if (const int at = id.lastIndexOf ("pattern_note"); at >= 0)
        {
            auto* gate = parameter (id.substring (0, at) + "pattern_gate" + id.substring (at + 12));
            if (gate != nullptr && gate->getValue() < 0.5f)
                return "-";
            return noteName (juce::roundToInt (p->convertFrom0to1 (p->getValue())));
        }
        const int raw = juce::roundToInt (p->convertFrom0to1 (p->getValue()));
        const int effective = page_model::effectiveOscillatorValue (engineIdOf (p), raw, audioProcessor.extraOn (AdditionId::Yam));
        return effective == raw ? p->getCurrentValueAsText() : p->getText (p->convertTo0to1 ((float) effective), 32);
    }

    bool HardwarePanelView::isVoicePart (const juce::RangedAudioParameter* p)
    {
        if (p == nullptr)
            return false;
        const auto id = p->getParameterID();
        return id.startsWith ("multi_voice") && id.endsWith ("_part");
    }

    juce::uint64 HardwarePanelView::stateHash() const
    {
        juce::uint64 hash = 14695981039346656037ull;
        const auto mix = [&hash] (juce::uint32 value) { hash = (hash ^ value) * 1099511628211ull; };
        for (auto* parameter : audioProcessor.getParameters())
        {
            const float value = parameter->getValue();
            juce::uint32 bits;
            std::memcpy (&bits, &value, sizeof (bits));
            mix (bits);
        }
        mix ((juce::uint32) audioProcessor.editedPart());
        for (int v = 0; v < kNumVoices; ++v)
            mix ((juce::uint32) (voiceLit (v) ? 1 + audioProcessor.voiceOwner (v) : 0));
        if (page == page_model::kSeq)
            for (int s = 0; s < 3; ++s)
                mix ((juce::uint32) (audioProcessor.currentStep (audioProcessor.editedPart(), s) + 1));
        const auto now = juce::Time::getMillisecondCounter();
        mix (saving ? 1u : 0u);
        mix ((juce::uint32) saveCursor);
        mix (touchTime != 0 && now - touchTime < (juce::uint32) kTouchMs ? 1u : 0u);
        for (int n = 0; n < kNumParts; ++n)
            mix (partFlashing (n, now) ? 1u : 0u);
        mix ((juce::uint32) dataTurns);
        return hash;
    }

    void HardwarePanelView::tick()
    {
        wheelBurst.expire (juce::Time::getMillisecondCounterHiRes());  // a wheel gesture ends after a pause
        if (holdParam != nullptr && juce::Time::getMillisecondCounterHiRes() >= holdNextMs)
        {
            // A held arrow: one step a tick at most, each from the value as it is now.
            setIndex (holdParam, indexOf (holdParam) + holdStep, false);
            ++holdRepeats;
            holdNextMs = juce::Time::getMillisecondCounterHiRes() + juce::jmax (30.0, 120.0 * std::pow (0.85, (double) (holdRepeats - 1)));
            dirty = true;
            repaint();
        }
        // A note started on a card (keys, arpeggiator or sequencer) flashes its part's LED.
        for (int v = 0; v < kNumVoices; ++v)
        {
            const auto count = audioProcessor.voiceTriggers (v);
            if (count != seenTriggers[(size_t) v])
            {
                seenTriggers[(size_t) v] = count;
                const int owner = audioProcessor.voiceOwner (v);
                if (owner >= 0 && owner < kNumParts)
                    partFlashTime[(size_t) owner] = juce::jmax (1u, juce::Time::getMillisecondCounter());
            }
        }
        const auto hash = stateHash();
        if (hash != shownHash)
        {
            shownHash = hash;
            dirty = true;
            repaint();
        }
    }

    //==========================================================================
    // Drawing

    const juce::Image& HardwarePanelView::partLed (bool solid)
    {
        // The skin's lit LED with its colour taken out: solid white for the
        // edited part, the same at half brightness for activity. Remade when
        // the LED picture changes size (1x / 1.5x).
        const auto& from = sprites.ledOn;
        if (partLedFor != from.getWidth())
        {
            partLedFor = from.getWidth();
            // Scaled so the brightest pixel is white, whatever the skin's LED colour.
            float top = 0.01f;
            for (int yy = 0; yy < from.getHeight(); ++yy)
                for (int xx = 0; xx < from.getWidth(); ++xx)
                    if (const auto c = from.getPixelAt (xx, yy); c.getAlpha() > 0)
                        top = juce::jmax (top, c.getBrightness());
            for (int k = 0; k < 2; ++k)
            {
                auto& out = partLeds[(size_t) k];
                out = juce::Image (juce::Image::ARGB, from.getWidth(), from.getHeight(), true, juce::SoftwareImageType());
                for (int yy = 0; yy < from.getHeight(); ++yy)
                    for (int xx = 0; xx < from.getWidth(); ++xx)
                    {
                        const auto c = from.getPixelAt (xx, yy);
                        if (c.getAlpha() == 0)
                            continue;
                        const float b = juce::jmin (1.0f, c.getBrightness() / top) * (k == 0 ? 1.0f : 0.5f);
                        out.setPixelAt (xx, yy, juce::Colour (0.0f, 0.0f, b, c.getAlpha()));
                    }
            }
        }
        return partLeds[solid ? 0 : 1];
    }

    juce::Image& HardwarePanelView::sprite (Led led)
    {
        switch (led)
        {
            case Led::On:  return sprites.ledOn;
            case Led::Activity: return sprites.ledActivity;
            case Led::Red:    return sprites.ledRed;
            default:          return sprites.ledOff;
        }
    }

    void HardwarePanelView::drawText (juce::Graphics& gr, const juce::String& s, int x, int y, juce::Colour colour,
                                      bool centred) const
    {
        if (centred)
            x -= textWidth (s) >> 1;
        if (deferText)
        {
            textRuns.push_back ({ s, x, y, colour });
            return;
        }
        gr.setColour (colour);
        for (int k = 0; k < s.length(); ++k)
        {
            const auto c = s[k];
            auto rows = char_lcd::glyph (c == '\\' ? (uint8_t) 6 : (uint8_t) juce::jlimit (0, 255, (int) c));
            if (skinData->font != nullptr && c >= 0 && c < 128)  // a skin's lettering
                for (size_t r = 0; r < 7; ++r)
                    rows[r] = skinData->font->rows[(size_t) c][r];
            const int gx = x + k * g.FA;
            if (! g.big)
            {
                for (int r = 0; r < 7; ++r)
                    for (int n = 0; n < 5; ++n)
                        if ((rows[(size_t) r] >> n) & 1)
                            gr.fillRect (gx + n, y + r, 1, 1);
                continue;
            }
            int py = y;
            for (int r = 0; r < 7; ++r)
            {
                int px = gx;
                for (int n = 0; n < 5; ++n)
                {
                    if ((rows[(size_t) r] >> n) & 1)
                        gr.fillRect (px, py, kWideCols[n], kWideRows[r]);
                    px += kWideCols[n];
                }
                py += kWideRows[r];
            }
        }
    }

    void HardwarePanelView::head (juce::Graphics& gr, const juce::String& title, int x0, int x1, int y) const
    {
        gr.setColour (ink[kLegend]);
        gr.fillRect (x0, y, x1 - x0, g.T);
        drawText (gr, title, x0, y - g.q (3) - g.FH, ink[kLegend], false);
    }

    juce::Colour HardwarePanelView::partColour (int part) const
    {
        static const char* const names[] = { "part1", "part2", "part3", "part4", "part5", "part6" };
        const auto& roles = skin::panelRoles();
        const juce::String name (names[juce::jlimit (0, 5, part)]);
        const auto role = std::find_if (roles.begin(), roles.end(), [&] (const skin::Role& r) { return name == r.name; });
        return juce::Colour (skinData->colour (name, role != roles.end() ? role->argb : 0xffffffff));
    }

    void HardwarePanelView::plateLabel (juce::Graphics& gr, const juce::String& s, int cx, int y, bool active, int width) const
    {
        // One width for every plate of a group (M85), the text centred on it.
        const bool twoLines = s.containsChar ('\n');
        const auto first = twoLines ? s.upToFirstOccurrenceOf ("\n", false, false) : s;
        const auto second = twoLines ? s.fromFirstOccurrenceOf ("\n", false, false) : juce::String();
        const int lineStep = g.FH + g.q (2);
        const int tw = twoLines ? juce::jmax (textWidth (first), textWidth (second))
                                : textWidth (first);
        const int pw = juce::jmax (width, tw + 2 * g.PAD), x0 = cx - pw / 2;
        const juce::Rectangle<int> r { x0, y - g.PAD, pw,
                                      g.FH + 2 * g.PAD + (twoLines ? lineStep : 0) };
        auto face = plateFace.isTransparent() ? ink[active ? kLegend : kGrey] : plateFace;

        if (page == page_model::kSeq && ! saving)
        {
            if (s == "SEQ" && subPage == 0)
                face = face.interpolatedWith (ink[kAccent], 0.22f);
            else if (s == "PATT" && subPage == 1)
                face = face.interpolatedWith (ink[kActivity], 0.22f);
        }
        gr.setColour (face);
        gr.fillRect (r);
        {
            // A moulded keycap: a fine fixed grain a few percent either side of
            // the face, like the rest of the panel, never a flat fill.
            const int cell = juce::jmax (1, g.T);
            const auto dark = face.darker (0.1f), light = face.brighter (0.08f);
            for (int yy = r.getY(); yy < r.getBottom(); yy += cell)
                for (int xx = r.getX(); xx < r.getRight(); xx += cell)
                {
                    const auto h = ((juce::uint32) (xx / cell) * 73856093u) ^ ((juce::uint32) (yy / cell) * 19349663u);
                    const auto k = (h >> 9) % 7u;
                    if (k > 1)
                        continue;
                    gr.setColour (k == 0 ? dark : light);
                    gr.fillRect (xx, yy, cell, cell);
                }
        }
        // Very slightly raised: lit along the top and left, shaded along the
        // bottom and right. Held down it sinks: the edges swap and the legend
        // drops one line, like a mechanical key.
        const bool held = ! pressedKey.isEmpty() && pressedKey.intersects (r);
        const auto lit = face.brighter (0.3f), shade = face.darker (0.35f);
        gr.setColour (held ? shade : lit);
        gr.fillRect (r.getX(), r.getY(), r.getWidth(), g.T);
        gr.fillRect (r.getX(), r.getY(), g.T, r.getHeight());
        gr.setColour (held ? lit : shade);
        gr.fillRect (r.getX(), r.getBottom() - g.T, r.getWidth(), g.T);
        gr.fillRect (r.getRight() - g.T, r.getY(), g.T, r.getHeight());
        const int shift = held ? g.T : 0;

        if (twoLines)
        {
            drawText (gr, first, cx, y + shift, ink[kPlate], true);
            drawText (gr, second, cx, y + lineStep + shift, ink[kPlate], true);
        }
        else
            drawText (gr, first, cx - (tw >> 1), y + shift, ink[kPlate], false);

        record (LayoutItem::plate, "plates", s, r,
                { cx - (tw >> 1), y, tw,
                  g.FH + (twoLines ? lineStep : 0) }, {}, false);
    }
    void HardwarePanelView::fill (juce::Graphics& gr, int inkIndex, int x, int y, int w, int h) const
    {
        gr.setColour (ink[inkIndex]);
        gr.fillRect (sc (x, y, w, h));
    }

    void HardwarePanelView::frame (juce::Graphics& gr, int inkIndex, int x, int y, int w, int h) const
    {
        gr.setColour (ink[inkIndex]);
        gr.drawRect (sc (x, y, w, h), g.T);
    }

    void HardwarePanelView::knob (juce::Graphics& gr, int col, int row, juce::RangedAudioParameter* p,
                                  const juce::String& label, const juce::String& sectionName,
                                  const juce::String& fixedValue, const juce::String& note, int shift)
    {
        // A fixed value: the knob has no effect here, so it rests at its first
        // position with a grey legend and shows what applies instead.
        // A control the hardware lacks, with its EXTRA off: greyed and locked
        // where it stands, as the pixel theme does.
        const auto addition = controlAddition (p);
        const bool extraOff = addition.has_value() && ! audioProcessor.extraOn (*addition);
        const bool fixed = fixedValue.isNotEmpty() || extraOff;
        const int cx = g.CX (col) + g.q (shift), cy = g.CY (row);
        float v = p != nullptr && (! fixed || extraOff) ? p->getValue() : 0.0f;
        if (! fixed && isSyncRate (p))
        {
            // A SYNC rate knob turns over its mode's range only (M91).
            const auto range = modeRange (p);
            v = range.second > range.first ? (float) (indexOf (p) - range.first) / (float) (range.second - range.first) : 0.0f;
        }
        const int frameIndex = juce::jlimit (0, kFrames - 1, juce::roundToInt (v * (kFrames - 1)));
        gr.drawImage (sprites.knob, cx - g.HK, cy - g.HK, g.KN, g.KN, 0, frameIndex * g.KN, g.KN, g.KN);
        record (LayoutItem::knob, "knobs-" + sectionName, p != nullptr ? engineIdOf (p) : label, { cx - g.HK, cy - g.HK, g.KN, g.KN });
        Control c;
        const int readoutSpace = audioProcessor.showKnobValues() && p != nullptr ? g.FH + g.q (8) : 0;
        c.area = { cx - g.HK, cy - g.HK, g.KN, g.KN + 2 * g.U + g.FH - g.HK + g.PAD + readoutSpace };
        if (isCursor (c.area))
        {
            plateLabel (gr, label, cx, cy + 2 * g.U);
            drawn.back().group = "knob-cursor-plate";
        }
        else
            drawText (gr, label, cx, cy + 2 * g.U, ink[p != nullptr && ! fixed ? kLegend : kGrey], true);
        if (audioProcessor.showKnobValues() && p != nullptr)
        {
            const auto shown = fixedValue.isNotEmpty() ? fixedValue : extraOff ? juce::String ("EXTRA OFF") : valueText (p);
            const int characters = juce::jmax (1, (g.q (60) - 4) / g.FA);
            const int valueY = cy + 2 * g.U + g.FH + g.q (8);
            drawText (gr, page_model::fitValue (upper (shown), characters), cx, valueY,
                     ink[fixed ? kGrey : kLegend], true);
        }
        c.param = p;
        c.label = label;
        c.section = sectionName;
        c.fixedText = fixed;
        c.fixedValue = fixedValue.isEmpty() && extraOff ? juce::String ("EXTRA off") : fixedValue;
        c.note = note;
        c.nav = true;
        c.kind = Kind::Knob;
        controls.push_back (c);
    }

    int HardwarePanelView::storedCardOf (int voice) const
    {
        auto* p = parameter (voiceCardId (voice));
        return p != nullptr ? juce::roundToInt (p->convertFrom0to1 (p->getValue())) : 0;
    }

    juce::String HardwarePanelView::cardText (int voice) const
    {
        const int stored = storedCardOf (voice), card = page_model::cardOf (stored);
        auto text = page_model::k4PHidden && card == page_model::k4PCard
                  ? juce::String ("legacy")
                  : voiceCardNames()[card].toLowerCase();
        if (card == page_model::kSmr4Card)
            text << (page_model::jumperOf (stored) ? " 2-pole" : " 4-pole");
        return text;
    }

    void HardwarePanelView::setCard (int voice, int card)
    {
        auto* p = parameter (voiceCardId (voice));
        if (p == nullptr)
            return;
        const int now = storedCardOf (voice);
        if (page_model::cardOf (now) == page_model::kSmr4Card)
            jumperMemory[(size_t) voice] = page_model::jumperOf (now);
        card = juce::jlimit (0, page_model::kSmr4Card, card);
        setNormalised (p, p->convertTo0to1 ((float) page_model::storedCard (card, jumperMemory[(size_t) voice])));
    }

    void HardwarePanelView::stepCard (int voice, int delta)
    {
        auto* p = parameter (voiceCardId (voice));
        if (p == nullptr || delta == 0)
            return;
        p->beginChangeGesture();
        setCard (voice, page_model::cardOf (storedCardOf (voice)) + delta);
        p->endChangeGesture();
    }

    void HardwarePanelView::setJumper (int voice, bool on)
    {
        jumperMemory[(size_t) voice] = on;
        auto* p = parameter (voiceCardId (voice));
        if (p == nullptr || page_model::cardOf (storedCardOf (voice)) != page_model::kSmr4Card)
            return;
        p->beginChangeGesture();
        setNormalised (p, p->convertTo0to1 ((float) page_model::storedCard (page_model::kSmr4Card, on)));
        p->endChangeGesture();
    }
    void HardwarePanelView::key (juce::Graphics& gr, int cx, int y, const juce::String& label, bool down, Led led,
                                 std::function<void()> onClick, const juce::String& sectionName, const juce::String& note,
                                 bool active)
    {
        if (led != Led::None)
            gr.drawImageAt (sprite (led), cx - g.LD / 2, y - g.U);
        // One face for every key: a selected key is never darker than the rest;
        // its LED (or the page it opened) says it is on (M78).
        juce::ignoreUnused (down);
        gr.drawImageAt (sprites.key, cx - g.KW / 2, y);
        record (LayoutItem::button, "keys", label, { cx - g.KW / 2, y, sprites.key.getWidth(), sprites.key.getHeight() }, {}, {}, false);
        if (led != Led::None)
            record (LayoutItem::led, "leds", label, { cx - g.LD / 2, y - g.U, sprite (led).getWidth(), sprite (led).getHeight() }, {}, {}, false);
        const bool dualLegend = label == "SEQ";
        const bool programKey = label == "PREV PROG" || label == "NEXT PROG";
        const bool setupKey = y == g.q (102)
            && ((label == "OPTIONS" && cx == g.q (854))
                || (label == "EXTRAS" && cx == g.q (934)));

        const juce::String primary = label == "PREV PROG" ? "PREV"
                                   : label == "NEXT PROG" ? "NEXT"
                                   : label;

        if (primary.isNotEmpty())
        {
            if (programKey)
            {
                plateLabel (gr, primary + "\nPROG", cx, y + g.q (22),
                            active, g.KW);
                drawn.back().group = "key-plates";
            }
            else
            {
                plateLabel (gr, primary, cx, y + (setupKey ? g.q (24) : 2 * g.U),
                            active, g.q (kKeyPlate));
                drawn.back().group = "key-plates";

                if (dualLegend)
                {
                    plateLabel (gr, "PATT", cx, y + 2 * g.U + g.q (13),
                                active, g.q (kKeyPlate));
                    drawn.back().group = "key-plates";
                }
            }
        }

        Control c;
        const int w = juce::jmax (g.KW,
            juce::jmax (programKey ? g.KW : g.q (kKeyPlate),
                        textWidth (primary) + 2 * g.PAD));

        if (programKey)
            c.area = { cx - w / 2, y, w,
                       g.q (24) + 2 * g.FH + g.PAD };
        else
            c.area = { cx - w / 2, y - g.U, w,
                       (setupKey ? g.U + g.q (24) : 3 * g.U) + g.FH + g.PAD + (dualLegend ? g.q (13) : 0) };
        if (isCursor (c.area))
        {
            gr.setColour (ink[kLegend]);
            gr.drawRect (c.area.expanded (g.PAD), g.T);
        }
        c.label = label;
        c.section = sectionName;
        c.note = note;
        c.onClick = std::move (onClick);
        c.nav = true;
        c.keyFace = true;
        controls.push_back (c);
    }

    juce::Image HardwarePanelView::skinBackground (int forPage, int forSub)
    {
        // images/background-<page>-<1|2>, else background-<page>, else
        // background, at _1x / _1h5x; exactly the panel's size at that scale.
        // A missing _1h5x is the _1x picture scaled up. Kept per page.
        static const char* const names[] = { "synth", "mod", "multi", "library", "seq", "extras", "options" };
        const auto name = juce::String (names[juce::jlimit (0, 6, forPage)]);
        const auto key = name + "-" + juce::String (forSub + 1) + (g.big ? "@" : "");
        if (const auto it = backgrounds.find (key); it != backgrounds.end())
            return it->second;
        juce::Image found;
        for (const auto& stem : { name + "-" + juce::String (forSub + 1), name, juce::String() })
        {
            const auto file = "background" + (stem.isEmpty() ? juce::String() : "-" + stem);
            auto image = skinData->image (file + (g.big ? "_1h5x.png" : "_1x.png"));
            if (! image.isValid() && g.big)
            {
                const auto small = skinData->image (file + "_1x.png");
                if (small.getBounds().getBottomRight() == windowAt (4))
                    image = small.rescaled (windowAt (6).x, windowAt (6).y, juce::Graphics::highResamplingQuality);
            }
            if (image.getBounds().getBottomRight() == windowAt (g.big ? 6 : 4))
            {
                found = image;
                break;
            }
        }
        backgrounds[key] = found;
        return found;
    }

    juce::String HardwarePanelView::pageKeyName() const
    {
        static const char* const names[] = { "synth", "mod", "multi", "library", "seq" };
        const bool aside = page == page_model::kExtras || page == kOptionsPage;
        return names[juce::jlimit (0, 4, aside ? pageBeforeExtras : page)];
    }

    int HardwarePanelView::pageHalf() const
    {
        const bool aside = page == page_model::kExtras || page == kOptionsPage;
        return (aside ? subPageBeforeExtras : subPage) + 1;
    }

    std::vector<HardwarePanelView::Mapped> HardwarePanelView::sections() const
    {
        // Every framed section of the page, and the three blocks of row 0.
        std::vector<Mapped> list {
            { "PART", sc (26, 26, 148, 116), {} },
            { "DISPLAY", { g.q (178), g.q (44), g.LCDW, g.LCDH }, {} },
            { "SETUP", sc (806, 26, 176, 116), {} },
        };
        for (const auto& item : drawn)
            if (item.kind == LayoutItem::frame && item.group == "frames" && item.layer == 0)
                list.push_back ({ item.id, item.box, {} });
        return list;
    }

    void HardwarePanelView::compose()
    {
        const auto window = windowAt (g.big ? 6 : 4);
        if (canvas.getBounds().getBottomRight() != window)
            canvas = juce::Image (juce::Image::ARGB, window.x, window.y, false, juce::SoftwareImageType());
        juce::Graphics out (canvas);
        out.setImageResamplingQuality (juce::Graphics::lowResamplingQuality);
        const auto art = skinBackground (page == page_model::kExtras || page == kOptionsPage ? pageBeforeExtras : page, pageHalf() - 1);
        if (art.isValid())
            out.drawImageAt (art, 0, 0);
        else
            out.fillAll (ink[kPlate]);

        // Each section where the skin puts it; one the skin does not name
        // (validateLayout refuses that, but a state-dependent one could) stays put.
        mapped.clear();
        const auto key = pageKeyName();
        const int half = pageHalf();
        const float unit = g.big ? 1.5f : 1.0f;
        for (auto m : sections())
        {
            if (const auto* place = skinData->place (key, half, m.id))
                m.dest = { juce::roundToInt (place->x * unit), juce::roundToInt (place->y * unit),
                           juce::roundToInt (m.src.getWidth() * place->scale), juce::roundToInt (m.src.getHeight() * place->scale) };
            else
                m.dest = m.src;
            out.drawImage (sourceCanvas, m.dest.getX(), m.dest.getY(), m.dest.getWidth(), m.dest.getHeight(),
                           m.src.getX(), m.src.getY(), m.src.getWidth(), m.src.getHeight());
            mapped.push_back (m);
        }

        // Panels (OPTIONS, EXTRAS, SAVE, editing) centred; a list or the
        // library's menu moves with the section it opened from.
        const bool panel = saving || presetEditing || page == page_model::kExtras || page == kOptionsPage;
        overlayOffset = { (window.x - g.W) / 2, (window.y - g.H) / 2 };
        if (! panel)
        {
            juce::Point<int> anchor (-1, -1);
            if (listOpen())
                anchor = listOpener.getCentre();
            else if (! presetContextArea.isEmpty())
                anchor = presetContextArea.getPosition();
            for (const auto& m : mapped)
                if (m.src.contains (anchor))
                {
                    overlayOffset = m.dest.getPosition() - m.src.getPosition();
                    break;
                }
        }
        out.drawImageAt (overlayCanvas, overlayOffset.x, overlayOffset.y);
    }

    juce::Point<int> HardwarePanelView::fromWindow (juce::Point<int> p) const
    {
        // A press keeps the transform of where it started, so a drag that
        // leaves its section still moves its control smoothly.
        const bool held = juce::ModifierKeys::currentModifiers.isAnyMouseButtonDown();
        const auto viaSection = [this, p] (size_t i)
        {
            const auto& m = mapped[i];
            if (m.dest.isEmpty())
                return m.src.getPosition();
            return m.src.getPosition() + juce::Point<int> ((p.x - m.dest.getX()) * m.src.getWidth() / m.dest.getWidth(),
                                                           (p.y - m.dest.getY()) * m.src.getHeight() / m.dest.getHeight());
        };
        if (held && grabbedSection == -2)
            return p - overlayOffset;
        if (held && grabbedSection >= 0 && (size_t) grabbedSection < mapped.size())
            return viaSection ((size_t) grabbedSection);
        const auto o = p - overlayOffset;
        if (overlayCanvas.getBounds().contains (o) && overlayCanvas.getPixelAt (o.x, o.y).getAlpha() > 0)
        {
            grabbedSection = -2;
            return o;
        }
        for (size_t i = mapped.size(); i-- > 0;)
            if (mapped[i].dest.contains (p))
            {
                grabbedSection = (int) i;
                return viaSection (i);
            }
        grabbedSection = -1;
        // Between sections: nothing there, unless a panel is open (a click
        // anywhere outside it closes it, as on Panel).
        const bool panel = saving || presetEditing || page == page_model::kExtras || page == kOptionsPage;
        return panel ? o : juce::Point<int> (-100000, -100000);
    }

    juce::String HardwarePanelView::validateLayout()
    {
        for (const auto& problem : skinData->problems)
            if (problem.startsWith ("layout:"))
                return problem.fromFirstOccurrenceOf ("layout: ", false, false);
        const int keptPage = page, keptSub = subPage;
        juce::String refusal;
        const float unit = g.big ? 1.5f : 1.0f;
        for (int p = 0; p <= 4 && refusal.isEmpty(); ++p)
            for (int sub = 0; sub < 2 && refusal.isEmpty(); ++sub)
            {
                page = p;
                subPage = sub;
                render();
                const auto where = pageKeyName() + " page " + juce::String (sub + 1);
                std::vector<std::pair<juce::String, juce::Rectangle<float>>> placed;
                for (const auto& m : sections())
                {
                    const auto* place = skinData->place (pageKeyName(), sub + 1, m.id);
                    if (place == nullptr)
                    {
                        refusal = m.id + " has no place on the " + where;
                        break;
                    }
                    const juce::Rectangle<float> r ((float) place->x, (float) place->y,
                                                    m.src.getWidth() / unit * place->scale, m.src.getHeight() / unit * place->scale);
                    if (r.getWidth() < 8.0f || r.getHeight() < 8.0f)
                        refusal = m.id + " is too small on the " + where;
                    else if (r.getX() < 0 || r.getY() < 0 || r.getRight() > (float) skinData->width + 0.5f
                             || r.getBottom() > (float) skinData->height + 0.5f)
                        refusal = m.id + " is off the window on the " + where;
                    for (const auto& [other, o] : placed)
                        if (refusal.isEmpty() && r.intersects (o) && ! r.getIntersection (o).isEmpty())
                            refusal = m.id + " covers " + other + " on the " + where;
                    if (refusal.isNotEmpty())
                        break;
                    placed.push_back ({ m.id, r });
                }
                // Every control belongs to a section (true of Panel; a guard).
                const auto all = sections();
                for (const auto& c : controls)
                {
                    if (refusal.isNotEmpty() || c.area.getWidth() >= g.W / 2)
                        break;
                    const bool inside = std::any_of (all.begin(), all.end(), [&c] (const Mapped& m) { return m.src.contains (c.area.getCentre()); });
                    if (! inside)
                        refusal = "control " + c.label + " is outside every section on the " + where;
                }
            }
        page = keptPage;
        subPage = keptSub;
        dirty = true;
        return refusal;
    }

    void HardwarePanelView::drawStatic (juce::Graphics& gr)
    {
        // Plate: flat black with a lit edge; six screws. A skin's background
        // art for the page shown (under OPTIONS / EXTRAS: the page they opened
        // over) replaces the plate and its edge.
        if (remap)
            return;  // the sections are drawn on transparent; compose() puts the background under them
        const bool aside = page == page_model::kExtras || page == kOptionsPage;
        const auto background = skinBackground (aside ? pageBeforeExtras : page, aside ? subPageBeforeExtras : subPage);
        if (background.isValid())
            gr.drawImageAt (background, 0, 0);
        else
        {
            gr.fillAll (ink[kPlate]);
            frame (gr, kLit, 0, 0, kWidth, kHeight);
        }
        for (auto [x, y] : { std::pair { 4, 4 }, { 496, 4 }, { 988, 4 }, { 4, 628 }, { 496, 628 }, { 988, 628 } })
            gr.drawImageAt (sprites.screw, g.q (x), g.q (y));
    }

    HardwarePanelView::Box HardwarePanelView::box (juce::Graphics& gr,
                                                   std::initializer_list<std::pair<juce::String, int>> titles,
                                                   int c0, int n, int r0, int m)
    {
        return boxSpan (gr, titles, c0, n, rt1 (r0) + 2, 120 * m - 4);
    }

    HardwarePanelView::Box HardwarePanelView::boxSpan (juce::Graphics& gr,
                                                       std::initializer_list<std::pair<juce::String, int>> titles,
                                                       int c0, int n, int y, int h)
    {
        Box b { e1 (c0) + 2, y, 60 * n - 4, h, 0 };
        if (skinData->frames)
            frame (gr, kGrey, b.x, b.y, b.w, b.h);
        const juce::String boxId = titles.size() > 0 ? titles.begin()->first : juce::String();
        if (skinData->strips)
            fill (gr, stripInk (boxId), b.x + 1, b.y + 1, b.w - 2, 15);  // tinted by section family (M101)
        record (LayoutItem::frame, "frames", boxId, sc (b.x, b.y, b.w, b.h), sc (b.x + 1, b.y + 17, b.w - 2, b.h - 18));
        record (LayoutItem::frameHead, "frame-heads", boxId, sc (b.x + 1, b.y + 1, b.w - 2, 15), {}, {}, false);
        for (const auto& [title, c] : titles)
        {
            const int tx = juce::jmax (b.x, e1 (c) + 2) + 6;
            text (gr, title, tx, b.y + 5, kLegend);
            // Where the title sits, for skin guides (layout.json).
            record (LayoutItem::text, "frame-titles", title, sc (tx, b.y + 5, width1 (title), 7), sc (tx, b.y + 5, width1 (title), 7), {}, false);
        }
        b.top = b.y + 17;
        return b;
    }

    void HardwarePanelView::field (juce::Graphics& gr, const Box& b, const std::vector<Col>& cols, int y, int lines,
                                   int selectedLine, bool headRow)
    {
        // Inside the frame: the box's own border lines stay visible either side.
        const int x0 = juce::jmax (cols.front().x, b.x + 1), x1 = juce::jmin (cols.back().x + cols.back().w, b.x + b.w - 1);
        fill (gr, kHeld, x0, y, x1 - x0, lines * kLine);
        if (headRow)
            fill (gr, kField, x0, y, x1 - x0, kLine);
        // The selected line: a clearly lighter band than the field (UA-023).
        if (selectedLine >= 0 && selectedLine < lines)
            fill (gr, kLit, x0, y + selectedLine * kLine, x1 - x0, kLine);
        // Every line ruled, the last one closed by a bottom rule (M87 / M92).
        for (int i = 1; i <= lines; ++i)
            fill (gr, kLit, x0, y + i * kLine, x1 - x0, 1);
        for (size_t c = 1; c < cols.size(); ++c)
            fill (gr, kLit, cols[c].x, y, 1, lines * kLine);
        record (LayoutItem::table, "tables", juce::String (y), sc (x0, y, x1 - x0, lines * kLine + 1), {}, {}, false);
        drawn.back().hasClosingLine = true;
    }

    void HardwarePanelView::cellText (juce::Graphics& gr, const Col& col, int ty, const juce::String& s, bool atCursor,
                                      int inkIndex, bool selected)
    {
        const auto shown = page_model::fitValue (s, (col.w - 8) / 6);
        const int w = col.centred ? col.w - 4 : juce::jmin (col.w - 4, width1 (shown) + 8);
        if (selected)
            fill (gr, kLegend, col.x + 2, ty + 4, w, 16);
        // The cursor: a 1 px outline round the cell (2 px at 1.5x), the text as it was.
        if (atCursor)
            frame (gr, kLegend, col.x + 2, ty + 3, col.w - 4, 18);
        text (gr, shown, col.centred ? col.x + col.w / 2 : col.x + 6, ty + 9, selected ? kPlate : inkIndex, col.centred);
        const int tw = width1 (shown), tx = col.centred ? col.x + col.w / 2 - tw / 2 : col.x + 6;
        record (LayoutItem::text, "cell-text", shown, sc (col.x, ty, col.w, kLine), sc (tx, ty + 9, tw, 7), {}, false);
    }

    namespace
    {
        // A mark of centred rows (widths in pixels, one row each), at a base point.
        void marks (juce::Graphics& gr, juce::Colour colour, int cx, int y, std::initializer_list<int> widths, int rowHeight)
        {
            gr.setColour (colour);
            for (const int w : widths)
            {
                if (w > 0)
                    gr.fillRect (cx - w / 2, y, w, rowHeight);
                y += rowHeight;
            }
        }
    }

    // At 1.5x the marks are drawn with 2 px rows, so the 0.75x drawing (the
    // 1.5x one halved) keeps every row: 7 x 4 / 7 x 9 at 1x, 5 x 3 / 5 x 7 at 0.75x.
    void HardwarePanelView::arrow (juce::Graphics& gr, int x, int y, int inkIndex) const
    {
        if (g.big)
            marks (gr, ink[inkIndex], g.q (x + 3.5), g.q (y) + 1, { 10, 6, 2 }, 2);
        else
            marks (gr, ink[inkIndex], x + 3, y, { 7, 5, 3, 1 }, 1);
    }

    // x, w: the face; split: the line between its halves. Each triangle sits in
    // its own half, mirrored about the split with a gap row on each side of it
    // (A06-7), centred across the face at every size (A06-3); 0.75x (the 1.5x
    // drawing halved) keeps a 2 px gap, so up and down stay apart (A06-5).
    void HardwarePanelView::upDown (juce::Graphics& gr, int x, int w, int split, int inkIndex) const
    {
        if (g.big)
            marks (gr, ink[inkIndex], (g.q (x) + g.q (x + w)) / 2, g.q (split) - 8, { 2, 6, 10, 0, 0, 10, 6, 2 }, 2);
        else
            marks (gr, ink[inkIndex], x + w / 2, split - 5, { 1, 3, 5, 7, 0, 0, 7, 5, 3, 1 }, 1);
    }

    void HardwarePanelView::strike (juce::Graphics& gr, int x, int y, int w, int inkIndex) const
    {
        gr.setColour (ink[inkIndex]);
        gr.fillRect (g.q (x), g.q (y), g.q (x + w) - g.q (x), g.T);
    }

    void HardwarePanelView::chip (juce::Graphics& gr, int x, int y, int w, const juce::String& s, bool lit, bool inert,
                                  bool dim) const
    {
        fill (gr, lit ? kAccent : kBody, x, y, w, 16);
        record (LayoutItem::button, "chips-" + juce::String (w), s, sc (x, y, w, 16), {}, {}, false);
        if (! lit)
            frame (gr, kLit, x, y, w, 16);  // an unlit chip keeps its edge on a dark field (UA-023)
        const auto shown = page_model::fitValue (s, (w + 1) / 6);
        const int inkIndex = lit ? kPlate : (inert || dim) ? kGrey : kLegend;
        text (gr, shown, x + w / 2, y + 5, inkIndex, true);
        if (inert)
            strike (gr, x + 2, y + 8, w - 4, lit ? kPlate : kGrey);
    }

    void HardwarePanelView::chipStack (juce::Graphics& gr, int col, int row, juce::RangedAudioParameter* p,
                                       const juce::String& label, const juce::String& sectionName,
                                       const std::vector<juce::String>& names, int shift, const std::vector<bool>& inert)
    {
        // In a knob's place: the chips stacked on the knob centre, 4 px apart,
        // the label where the knob's label goes.
        const int cx = un (g.CX (col)) + shift, cy = un (g.CY (row));
        const int n = (int) names.size(), h = n * 16 + (n - 1) * 4;
        // MODE on an SMR4 card: LP lit, the others struck; on a 4P card: none lit.
        const int current = label == "MODE" && inert.size() == 3
                          ? (inert[0] ? -1 : 0) : indexOf (p);
        for (int i = 0; i < n; ++i)
        {
            const int y = cy - h / 2 + i * 20;
            const bool isInert = i < (int) inert.size() && inert[(size_t) i];
            chip (gr, cx - 24, y, 48, names[(size_t) i], i == current, isInert);
            Control c;
            c.kind = Kind::Chip;
            c.area = sc (cx - 24, y - 2, 48, 20);
            if (isCursor (c.area))
                frame (gr, kLegend, cx - 25, y - 1, 50, 18);
            c.param = p;
            c.label = label;
            c.section = sectionName;
            c.fixedValue = names[(size_t) i];
            c.nav = true;
            if (! isInert)
                c.onClick = [this, p, i] { setIndex (p, i); };
            controls.push_back (c);
        }
        drawText (gr, label, g.q (cx), g.CY (row) + 2 * g.U, ink[kLegend], true);
    }

    void HardwarePanelView::dropKnob (juce::Graphics& gr, int col, int row, juce::RangedAudioParameter* p,
                                      const juce::String& label, const juce::String& sectionName, int shift,
                                      const juce::String& note)
    {
        // A drop-down in a knob's place: a 48 x 16 chip with the value and the arrow.
        const int cx = un (g.CX (col)) + shift, cy = un (g.CY (row));
        const int x = cx - 24, y = cy - 8;
        fill (gr, kBody, x, y, 48, 16);
        record (LayoutItem::listCell, "drop-knobs", p != nullptr ? engineIdOf (p) : label, sc (x, y, 48, 16), {}, {}, false);
        {
            // Five characters fit before the arrow: the shared abbreviation,
            // cut only with a mark (UA-014); the LCD shows the whole value.
            text (gr, page_model::fitValue (valueText (p), 5), x + 4, y + 5, kLegend);
        }
        arrow (gr, x + 38, y + 6, kGrey);
        Control c;
        c.kind = Kind::DropDown;
        c.area = sc (x, y - 2, 48, 20);
        if (isCursor (c.area))
            frame (gr, kLegend, x - 1, y - 1, 50, 18);
        c.param = p;
        c.label = label;
        c.section = sectionName;
        c.note = note;
        c.nav = true;
        if (p != nullptr)
            c.onClick = [this, id = engineIdOf (p), area = c.area] { openListFor (id); listOpener = area; };
        controls.push_back (c);
        drawText (gr, label, g.q (cx), g.CY (row) + 2 * g.U, ink[p != nullptr ? kLegend : kGrey], true);
    }

    void HardwarePanelView::chipCell (juce::Graphics& gr, const Col& col, int ty, juce::RangedAudioParameter* p,
                                      const juce::String& label, const juce::String& sectionName,
                                      const std::vector<juce::String>& names, const juce::String& note, bool active,
                                      int only)
    {
        // One chip per value across the cell: 48 px chips, or half chips for a
        // pair in a 60 px cell; 4 px apart, centred. With `only`, the one chip
        // of that value, a table chip centred in its own cell.
        const int n = (int) names.size();
        const bool pair = n == 2 && col.w <= 60;
        const int w = only >= 0 ? kTableChip : pair ? (kTableChip - 4) / 2 : 48;
        const int total = only >= 0 ? w : n * w + (n - 1) * 4;
        int x = col.x + (col.w - total) / 2;
        // A cell that spans whole 60 px columns: one chip centred in each (A08-7).
        const int right = col.x + col.w;
        const bool onColumns = only < 0 && ! pair && n > 1 && col.w + 2 >= n * 60 && (right - e1 (0)) % 60 == 0;
        const int pitch = onColumns ? 60 : w + 4;
        if (onColumns)
            x = right - n * 60 + (60 - w) / 2;
        const int current = indexOf (p);
        for (int i = 0; i < n; ++i)
        {
            if (only >= 0 && i != only)
                continue;
            chip (gr, x, ty + 4, w, names[(size_t) i], active && i == current, false, ! active);
            Control c;
            c.kind = Kind::Chip;
            c.area = sc (x, ty + 2, w, 20);
            if (isCursor (c.area))
                frame (gr, kLegend, x - 1, ty + 3, w + 2, 18);
            c.param = p;
            c.label = label;
            c.section = sectionName;
            c.note = note;
            c.fixedValue = names[(size_t) i];
            c.nav = true;
            if (active)
                c.onClick = [this, p, i] { setIndex (p, i); };
            else
                c.fixedText = true;
            controls.push_back (c);
            x += pitch;
        }
    }

    void HardwarePanelView::dropCell (juce::Graphics& gr, const Col& col, int ty, juce::RangedAudioParameter* p,
                                      const juce::String& label, const juce::String& sectionName,
                                      const juce::String& note, int inkIndex, bool active)
    {
        // The value and a grey arrow at the cell's right: a click opens its list.
        const auto addition = controlAddition (p);
        const bool locked = (addition.has_value() && ! audioProcessor.extraOn (*addition)) || p == nullptr || ! active;
        Control c;
        c.kind = Kind::DropDown;
        c.area = sc (col.x, ty, col.w, kLine);
        c.param = p;
        c.label = label;
        c.section = sectionName;
        c.note = note;
        c.nav = true;
        c.fixedText = locked;
        c.fixedValue = locked && p != nullptr ? (active ? juce::String ("EXTRA off") : upper (valueText (p))) : juce::String();
        const auto value = upper (valueText (p));
        // Text from 6 px in, 2 px clear of the arrow, the arrow 4 px clear of
        // the rule: seven characters in a 60 px cell (SHUFFLE, LIQUID, LP4).
        const int room = juce::jmax (1, (col.w - 18) / 6);
        cellText (gr, { col.x, col.w + 8, false }, ty, page_model::fitValue (value, room), false, locked ? kGrey : inkIndex);
        if (isCursor (c.area))
            frame (gr, kLegend, col.x + 2, ty + 3, col.w - 4, 18);
        arrow (gr, col.x + col.w - 11, ty + 10, kGrey);
        record (LayoutItem::listCell, "drop-cells", p != nullptr ? engineIdOf (p) : label, sc (col.x, ty, col.w, kLine));
        if (! locked)
            c.onClick = [this, id = engineIdOf (p), area = c.area] { openListFor (id); listOpener = area; };
        controls.push_back (c);
    }

    void HardwarePanelView::paramCell (juce::Graphics& gr, const Col& col, int ty, juce::RangedAudioParameter* p,
                                       const juce::String& label, const juce::String& sectionName,
                                       const juce::String& note, int inkIndex, const juce::String& shown, Kind kind)
    {
        const auto addition = controlAddition (p);
        const bool extraOff = addition.has_value() && ! audioProcessor.extraOn (*addition);
        Control c;
        c.kind = kind;
        c.area = sc (col.x, ty, col.w, kLine);
        c.param = p;
        c.label = label;
        c.section = sectionName;
        c.note = note;
        c.nav = true;
        c.fixedText = extraOff || p == nullptr;
        c.fixedValue = extraOff ? juce::String ("EXTRA off") : juce::String();
        const auto value = shown.isNotEmpty() ? shown : upper (valueText (p));
        const int inkUsed = extraOff ? kGrey : inkIndex;
        record (LayoutItem::cell, "cells", p != nullptr ? engineIdOf (p) : label, sc (col.x, ty, col.w, kLine));
        if (kind == Kind::Number && p != nullptr)
        {
            // The number and a grey up/down mark at the cell's right.
            const int room = juce::jmax (1, (col.centred ? col.w - 28 : col.w - 22) / 6 + (col.centred ? 1 : 0));
            cellText (gr, col, ty, page_model::fitValue (value, room), isCursor (c.area), inkUsed);
            // The arrow face: an 11 x 22 button at the cell's right, its upper
            // half one step up, its lower half one step down (held: repeats).
            // The hit halves are the full line, 12 px each (A06-4); the mark is
            // grey like every other arrow (A06-6), dimmer when the value is fixed.
            const int fx = col.x + col.w - 15, fw = 11, split = ty + kLine / 2;
            if (! c.fixedText)
                fill (gr, kBody, fx, ty + 1, fw, kLine - 2);
            upDown (gr, fx, fw, split, c.fixedText ? kLit : kGrey);
            controls.push_back (c);
            if (! c.fixedText)
                for (const int step : { 1, -1 })
                {
                    Control half = c;
                    half.area = sc (fx, step > 0 ? ty : split, fw, kLine / 2);
                    half.arrowStep = step;
                    half.nav = false;
                    controls.push_back (half);
                }
            return;
        }
        cellText (gr, col, ty, value, isCursor (c.area), inkUsed);
        controls.push_back (c);
    }

    void HardwarePanelView::stepCell (juce::Graphics& gr, const Col& col, int ty, std::function<juce::String()> valueOf,
                                      int inkIndex, std::function<void (int)> onStep, const juce::String& label,
                                      const juce::String& sectionName, const juce::String& note)
    {
        Control c;
        c.area = sc (col.x, ty, col.w, kLine);
        c.label = label;
        c.section = sectionName;
        c.note = note;
        c.nav = true;
        c.fixedText = true;
        c.fixedValue = valueOf ? valueOf() : juce::String();
        c.valueOf = std::move (valueOf);
        c.onStep = std::move (onStep);
        if (! c.onStep)
        {
            cellText (gr, col, ty, upper (c.fixedValue), isCursor (c.area), inkIndex);
            controls.push_back (c);
            return;
        }
        // A stepped value carries the same up/down face as a number cell (A06-8).
        const int room = juce::jmax (1, (col.centred ? col.w - 28 : col.w - 22) / 6 + (col.centred ? 1 : 0));
        cellText (gr, col, ty, page_model::fitValue (upper (c.fixedValue), room), isCursor (c.area), inkIndex);
        const int fx = col.x + col.w - 15, fw = 11, split = ty + kLine / 2;
        fill (gr, kBody, fx, ty + 1, fw, kLine - 2);
        upDown (gr, fx, fw, split, kGrey);
        controls.push_back (c);
        for (const int step : { 1, -1 })
        {
            Control half = c;
            half.area = sc (fx, step > 0 ? ty : split, fw, kLine / 2);
            half.nav = false;
            half.onClick = [step, f = c.onStep] { f (step); };
            controls.push_back (half);
        }
    }

    void HardwarePanelView::seqBarCells (std::array<std::array<uint8_t, 8>, char_lcd::kColumns>& cells,
                                         std::array<bool, char_lcd::kColumns>& inverted)
    {
        // One cell per step, a bar 4 dots wide (the fifth column parts the steps) and
        // 1..8 dots high; a step with no gate is one dot on the floor. The step playing
        // now is drawn inverted, as the Ambika marks it.
        struct Lane { const char* label; const char* prefix; int sequence; int startCell; };
        const Lane lanes[2][2] = { { { "note", "pattern_note", 2, 0 }, { "vel", "pattern_velocity", 2, 21 } },
                                   { { "seq1", "seq1_step", 0, 0 }, { "seq2", "seq2_step", 1, 21 } } };
        const int part = audioProcessor.editedPart();
        auto raw = [this] (const juce::String& id)
        {
            auto* p = partParameter (id);
            return p == nullptr ? 0 : juce::roundToInt (p->convertFrom0to1 (p->getValue()));
        };
        auto norm = [this] (const juce::String& id)
        {
            auto* p = partParameter (id);
            return p == nullptr ? 0.0f : p->getValue();
        };
        for (const auto& lane : lanes[subPage == 1 ? 0 : 1])  // the half shown: 2/2 holds the pattern
        {
            const juce::String label (lane.label);
            const auto codes = char_lcd::fit (label);
            for (int c = 0; c < label.length(); ++c)
                cells[(size_t) (lane.startCell + c)] = char_lcd::glyph (codes[(size_t) c]);
            const bool pattern = lane.sequence == 2;
            int lo = 127, hi = 0;  // notes: scaled to the pattern's own range
            if (juce::String (lane.prefix) == "pattern_note")
                for (int i = 1; i <= 16; ++i)
                    if (raw ("pattern_gate" + juce::String (i)) != 0)
                    {
                        lo = juce::jmin (lo, raw ("pattern_note" + juce::String (i)));
                        hi = juce::jmax (hi, raw ("pattern_note" + juce::String (i)));
                    }
            const int playing = audioProcessor.currentStep (part, lane.sequence);
            const int first = lane.startCell + label.length();
            for (int i = 0; i < 16; ++i)
            {
                const juce::String id = lane.prefix + juce::String (i + 1);
                const bool gated = ! pattern || raw ("pattern_gate" + juce::String (i + 1)) != 0;
                int h = 1;
                if (gated && juce::String (lane.prefix) == "pattern_note")
                    h = hi > lo ? 2 + juce::roundToInt (6.0f * (float) (raw (id) - lo) / (float) (hi - lo)) : 5;
                else if (gated)
                    h = 1 + juce::roundToInt (7.0f * norm (id));
                auto& rows = cells[(size_t) (first + i)];
                for (int y = 0; y < 8; ++y)
                    rows[(size_t) y] = (uint8_t) (y >= 8 - h ? 0x0F : 0);
                inverted[(size_t) (first + i)] = i == playing;
            }
        }
    }

    void HardwarePanelView::drawLcd (juce::Graphics& gr)
    {
        const int x0 = g.q (178), y0 = g.q (44);
        const int W = g.LCDW, H = g.LCDH, T = g.T, BZ = g.U;
        gr.setColour (ink[kHeld]);
        gr.fillRect (x0, y0, W, H);
        gr.setColour (ink[kOutline]);
        gr.fillRect (x0, y0, W, T);
        gr.fillRect (x0, y0, T, H);
        gr.setColour (ink[kLit]);
        gr.fillRect (x0, y0 + H - T, W, T);
        gr.fillRect (x0 + W - T, y0, T, H);
        gr.setColour (ink[kOutline]);
        gr.fillRect (x0 + BZ - T, y0 + BZ - T, W - 2 * BZ + 2 * T, H - 2 * BZ + 2 * T);
        gr.setColour (ink[kLit]);
        gr.fillRect (x0 + BZ, y0 + BZ, W - 2 * BZ + T, H - 2 * BZ + T);
        gr.setColour (ink[kLcdBack]);
        gr.fillRect (x0 + BZ, y0 + BZ, W - 2 * BZ, H - 2 * BZ);

        // The two lines: what was touched last, or the part and its program.
        juce::String lines[2];
        bool seqBars = false;
        const auto now = juce::Time::getMillisecondCounter();
        const int part = audioProcessor.editedPart();
        if (focusValueOf)
            focusFixed = focusValueOf();  // follows the value while it turns
        const bool recent = dragging != nullptr || stepDrag || rangePart >= 0 || (touchTime != 0 && now - touchTime < (juce::uint32) kTouchMs);
        if (recent && (focused != nullptr || focusFixed.isNotEmpty() || focusNote.isNotEmpty()))
        {
            lines[0] = (focusSection.startsWith ("extras ") ? juce::String ("extras ") : focusSection.isNotEmpty() ? focusSection.toLowerCase() + " " : juce::String()) + focusLabel.toLowerCase();
            lines[1] = focusFixed.isNotEmpty() ? focusFixed : focusNote.isNotEmpty() ? focusNote : valueText (focused).toLowerCase();
            if (focused != nullptr && focusFixed.isEmpty())
                lines[0] = lines[0].paddedRight (' ', 24) + valueText (focused).toLowerCase();
            if (focusFixed.isEmpty() && focusNote.isNotEmpty())
                lines[1] = focusNote;
            else if (focusFixed.isEmpty())
                lines[1] = {};
            if (focusFixed.isNotEmpty() && focusNote.isNotEmpty())
            {
                lines[0] = lines[0].paddedRight (' ', 24) + focusFixed;
                lines[1] = focusNote;
            }
            // A note longer than one LCD line uses both lines, broken at a space,
            // instead of being cut off at the 40th character.
            if (focused != nullptr && page_model::isOscillatorShape (engineIdOf (focused))
                && ! audioProcessor.extraOn (AdditionId::Yam) && focused->getCurrentValueAsText().startsWithIgnoreCase ("yam_"))
                lines[1] = "yam off: " + focused->getCurrentValueAsText().toLowerCase() + " saved";
            if (lines[1].length() > char_lcd::kColumns)
            {
                const auto text = lines[1];
                int cut = text.substring (0, char_lcd::kColumns + 1).lastIndexOfChar (' ');
                if (cut <= 0)
                    cut = char_lcd::kColumns;
                lines[0] = text.substring (0, cut).trimEnd();
                lines[1] = text.substring (cut).trimStart();
            }
        }
        else
        {
            lines[0] = "part " + juce::String (part + 1) + "  " + audioProcessor.presets().presetName (part).toLowerCase()
                       + (audioProcessor.presets().isModified (part) ? "*" : "");
            const juce::String name = page == kOptionsPage ? juce::String ("options")
                                                           : juce::String (page_model::pageName (page)).toLowerCase();
            const bool twoHalves = page == page_model::kSeq;
            lines[1] = name + (twoHalves ? (subPage == 1 ? " 2/2" : " 1/2") : "");
            if (page != page_model::kSeq && focused != nullptr && ! focusLabel.isEmpty())
            {
                // As the firmware's LCD always shows the values under its knobs, the
                // idle LCD keeps the control touched last and its value (UA-025):
                // line 1 the part, program and page, line 2 the control and value.
                lines[0] = lines[0].substring (0, 31).paddedRight (' ', 33) + lines[1];
                lines[1] = ((focusSection.isNotEmpty() ? focusSection.toLowerCase() + " " : juce::String())
                            + focusLabel.toLowerCase()).substring (0, 23).paddedRight (' ', 24)
                           + valueText (focused).toLowerCase();
            }
            if (page == page_model::kSeq)
            {
                // Line 1: part and program, the page at the right; line 2: the two
                // step lanes of this half as bars (4 + 16 + 1 + 3 + 16 = 40 cells).
                lines[0] = lines[0].substring (0, 31).paddedRight (' ', 33) + lines[1];
                lines[1] = {};
                seqBars = true;
            }
        }
        const int tx = x0 + (W - (39 * g.CHX + 5 * g.DOT)) / 2, ty = y0 + (H - (g.CHY + 8 * g.DOT)) / 2;
        if (viewOn)
        {
            // VIEW: line 1 names what is shown (as the pixel SCOPE band does), line 2
            // draws the curve of the section touched last across its 200 x 8 dots.
            constexpr int dotsW = char_lcd::kColumns * 5, dotsH = 8;
            auto kind = scope::Kind::Mix;
            if (focusSection == "osc 1")
                kind = scope::Kind::Osc1;
            else if (focusSection == "osc 2")
                kind = scope::Kind::Osc2;
            else if (focusSection == "filter")
                kind = scope::Kind::Filter;
            else if (focusSection.startsWith ("lfo"))
                kind = scope::Kind::Lfo;
            else if (focusSection.startsWith ("env"))
                kind = scope::Kind::Envelope;
            else if (focusSection == "voice lfo")
                kind = scope::Kind::VoiceLfo;
            juce::String caption;
            const auto level = scope::levels (kind, juce::jlimit (1, 3, focusSection.getTrailingIntValue()), dotsW,
                                              [this] (const juce::String& id)
                                              {
                                                  auto* p = partParameter (id);
                                                  return p == nullptr ? 0 : page_model::effectiveOscillatorValue (id, juce::roundToInt (p->convertFrom0to1 (p->getValue())), audioProcessor.extraOn (AdditionId::Yam));
                                              },
                                              caption);
            bool on[dotsH][dotsW] {};
            auto yOf = [] (double v) { return dotsH - 1 - juce::roundToInt (juce::jlimit (0.0, 1.0, v) * (dotsH - 1)); };
            for (int i = 0; i < dotsW; ++i)
            {
                if (level[(size_t) i] < 0.0)
                    continue;
                const int y1 = yOf (level[(size_t) i]);
                const int yPrev = i > 0 && level[(size_t) i - 1] >= 0.0 ? yOf (level[(size_t) i - 1]) : y1;
                for (int yy = juce::jmin (yPrev, y1); yy <= juce::jmax (yPrev, y1); ++yy)
                    on[yy][i] = true;
            }
            for (int dy = 0; dy < dotsH; ++dy)
                for (int dx = 0; dx < dotsW; ++dx)
                {
                    gr.setColour (ink[on[dy][dx] ? kLcdOn : kLcdOff]);
                    gr.fillRect (tx + (dx / 5) * g.CHX + (dx % 5) * g.DOT, ty + g.CHY + dy * g.DOT, g.DOT, g.DOT);
                }
            const auto codes = char_lcd::fit (caption.toLowerCase());
            for (int ch = 0; ch < char_lcd::kColumns; ++ch)
            {
                const auto rows = char_lcd::glyph (codes[(size_t) ch]);
                for (int y = 0; y < 8; ++y)
                    for (int x = 0; x < 5; ++x)
                    {
                        gr.setColour (ink[((rows[(size_t) y] >> x) & 1) ? kLcdOn : kLcdOff]);
                        gr.fillRect (tx + ch * g.CHX + x * g.DOT, ty + y * g.DOT, g.DOT, g.DOT);
                    }
            }
            return;
        }
        std::array<std::array<uint8_t, 8>, char_lcd::kColumns> cells[2];
        std::array<bool, char_lcd::kColumns> inverted[2] {};
        for (int r = 0; r < 2; ++r)
        {
            const auto codes = char_lcd::fit (lines[r]);
            for (int ch = 0; ch < char_lcd::kColumns; ++ch)
                cells[r][(size_t) ch] = char_lcd::glyph (codes[(size_t) ch]);
        }
        if (seqBars)
            seqBarCells (cells[1], inverted[1]);
        for (int r = 0; r < 2; ++r)
        {
            for (int ch = 0; ch < char_lcd::kColumns; ++ch)
            {
                const auto& rows = cells[r][(size_t) ch];
                const bool inv = inverted[r][(size_t) ch];
                for (int y = 0; y < 8; ++y)
                    for (int x = 0; x < 5; ++x)
                    {
                        gr.setColour (ink[(((rows[(size_t) y] >> x) & 1) != 0) != inv ? kLcdOn : kLcdOff]);
                        gr.fillRect (tx + ch * g.CHX + x * g.DOT, ty + r * g.CHY + y * g.DOT, g.DOT, g.DOT);
                    }
            }
        }
    }
    void HardwarePanelView::render()
    {
        // The part changed (keys 1-6, the host, a PART key): DATA and +/- follow
        // the same control of the part now shown, never a hidden one (UA-019).
        if (const int part = audioProcessor.editedPart(); part != focusPart)
        {
            if (focused != nullptr)
            {
                const auto engineId = engineParameterId (focused->paramID);
                if (focused->paramID == partParameterId (focusPart, engineId))
                    focused = partParameter (engineId);
            }
            focusPart = part;
        }
        {
            // PART COLOURS: the display in the edited part's colour.
            const auto& roles = skin::panelRoles();
            const auto skinInk = [this, &roles] (int i) { return juce::Colour (skinData->colour (roles[(size_t) i - 1].name, roles[(size_t) i - 1].argb)); };
            if (audioProcessor.partColours())
            {
                const auto c = partColour (audioProcessor.editedPart());
                ink[kLcdOn] = c;
                ink[kLcdOff] = c.withMultipliedBrightness (0.17f).withMultipliedSaturation (1.1f);
                ink[kLcdBack] = c.withMultipliedBrightness (0.06f);
            }
            else
                for (int i : { kLcdBack, kLcdOff, kLcdOn })
                    ink[i] = skinInk (i);
        }
        controls.clear();
        drawn.clear();
        layoutLayer = 0;
        libraryScrollArea = {};
        libraryScrollTrack = {};
        libraryScrollThumb = {};
        if (remap)
            sourceCanvas.clear (sourceCanvas.getBounds());
        juce::Graphics gr (remap ? sourceCanvas : canvas);
        gr.setImageResamplingQuality (juce::Graphics::lowResamplingQuality);
        drawStatic (gr);
        drawLcd (gr);

        // PART: six keys with an LED and a number plate, in two columns of three.
        if (skinData->frames)
            frame (gr, kGrey, 26, 26, 148, 116);
        if (skinData->strips)
            fill (gr, stripInk ("PART"), 27, 27, 146, 15);
        text (gr, "PART", 32, 29, kLegend);
        const int edited = audioProcessor.editedPart();
        for (int n = 0; n < kNumParts; ++n)
        {
            const int x = 34 + 66 * (n >= 3 ? 1 : 0), y = 52 + 30 * (n % 3);
            bool sounding = false;
            for (int v = 0; v < kNumVoices; ++v)
                sounding = sounding || (audioProcessor.voiceOwner (v) == n && voiceLit (v));
            // White only (phaos): the edited part solid, note activity dim. A
            // note on the edited part dips it to dim for the flash; another
            // part is dim while it sounds; the rest are off.
            const bool flash = partFlashing (n, juce::Time::getMillisecondCounter());
            if (n == edited)
                gr.drawImageAt (partLed (! flash), g.q (x), g.q (y + 5));
            else if (flash || sounding)
                gr.drawImageAt (partLed (false), g.q (x), g.q (y + 5));
            else
                gr.drawImageAt (sprite (Led::Off), g.q (x), g.q (y + 5));
            // Every key looks the same, edited or not: the LED says which (M77/M78).
            // A click leaves no outline; only the arrow keys' cursor draws one.
            gr.drawImageAt (sprites.key, g.q (x + 12), g.q (y));
            if (audioProcessor.partColours())
                plateFace = partColour (n);
            plateLabel (gr, juce::String (n + 1), g.q (x + 54), g.q (y + 6));
            plateFace = {};
            drawn.back().group = "part-plates";
            Control c;
            c.area = sc (x, y, 72, 16);
            if (isCursor (c.area))
            {
                // Round the key and its number only: clear of this LED and the next column's.
                gr.setColour (ink[kLegend]);
                gr.drawRect (sc (x + 12, y, 50, 16).expanded (g.PAD), g.T);
            }
            c.label = "part " + juce::String (n + 1);
            c.nav = true;
            c.keyFace = true;
            c.onClick = [this, n]
            {
                if (saving)  // the save page names one part; switching mid-save would mix two (UA-010)
                    return;
                audioProcessor.setEditedPart (n); rescan(); dirty = true; repaint();
            };
            controls.push_back (c);
        }

        // The right block: the logo, SIZE, the DATA knob and VIEW.
        if (skinData->frames)
            frame (gr, kGrey, 806, 26, 176, 116);
        gr.drawImageAt (sprites.logo, g.q (813), g.q (34));
        {
            Control c;
            c.area = { g.q (813), g.q (34),
                       sprites.logo.getWidth(),
                       sprites.logo.getHeight() };
            c.label = "about";
            c.note = "click: about; shift-click: scope; ctrl-click: pixel theme";
            c.nav = true;
            c.onClick = [this]
            {
                const auto mods = juce::ModifierKeys::getCurrentModifiers();
                if (mods.isShiftDown())
                    setView (! viewOn);
                else if (mods.isCommandDown())
                {
                    if (onDirectThemeRequest)
                        onDirectThemeRequest (themes::pixel);
                }
                else
                    showInfo (true);
            };
            controls.push_back (std::move (c));
        }

        if (skinData->strips)
            fill (gr, stripInk ("SETUP"), 807, 66, 174, 15);
        text (gr, "SETUP", 812, 68, kLegend);




        drawPage (gr);

        // Row 4: PART SETUP, then the PAGE, SETUP and PROGRAM keys.
        box (gr, { { "PART SETUP", 0 } }, 0, 8, 4);
        const char* setupIds[8] = { "part_polyphony", "part_legato", "part_volume", "part_pan",
                                    "part_portamento", "part_octave", "part_tuning", "part_spread" };
        const char* setupLabels[8] = { "VOICING", "LEGATO", "VOLUME", "PAN", "GLIDE", "OCTAVE", "TUNE", "SPREAD" };
        // VOICING is a list of names: a drop-down; LEGATO is off/on: a toggle (UA-031).
        dropKnob (gr, 0, 4, partParameter (setupIds[0]), setupLabels[0], "part");
        if (auto* legato = partParameter (setupIds[1]); legato != nullptr && ! chipNamesOf (legato).empty())
            chipStack (gr, 1, 4, legato, setupLabels[1], "part", chipNamesOf (legato));
        else
            knob (gr, 1, 4, legato, setupLabels[1], "part");
        for (int i = 2; i < 8; ++i)
            knob (gr, i, 4, partParameter (setupIds[i]), setupLabels[i], "part");
        box (gr, { { "PAGE", 8 } }, 8, 4, 4);
        box (gr, { { "PROGRAM", 12 } }, 12, 4, 4);

        // Retain the original vertical module alignment
        // below the continuous PROGRAM header.
        fill (gr, kGrey, 864, 522, 1, 99);

        struct PageKeyDef { const char* label; int page; };
        const PageKeyDef keys[4] = {
            { "SYNTH", page_model::kSynth },
            { "MOD", page_model::kMod },
            { "SEQ", page_model::kSeq },
            { "MULTI", page_model::kMulti }
        };

        for (int i = 0; i < 4; ++i)
        {
            const bool on = page == keys[i].page && ! saving;
            const int target = keys[i].page;
            key (gr, g.CX (8 + i), g.CY (4),
                 keys[i].label, on,
                 on ? (subPage == 1 ? Led::Activity : Led::On) : Led::Off,
                 [this, target] { selectPage (target); });
        }

        // Global configuration beneath the original logo.
        const PageKeyDef setupKeys[2] = {
            { "OPTIONS", kOptionsPage },
            { "EXTRAS", page_model::kExtras }
        };

        for (int i = 0; i < 2; ++i)
        {
            const bool on = page == setupKeys[i].page && ! saving;
            const int target = setupKeys[i].page;
            key (gr, g.q (854 + 80 * i), g.q (102),
                 setupKeys[i].label, on,
                 on ? (subPage == 1 ? Led::Activity : Led::On) : Led::Off,
                 [this, target] { selectPage (target); });
        }

        // PROGRAM: navigation, library and storage.
        const bool libraryOn = page == page_model::kPresets && ! saving;
        key (gr, g.CX (12), g.CY (4), "LIBRARY", libraryOn,
             libraryOn ? (subPage == 1 ? Led::Activity : Led::On) : Led::Off,
             [this] { selectPage (page_model::kPresets); });

        key (gr, g.CX (13), g.CY (4), "SAVE", saving, saving ? Led::On : Led::Off,
             [this] { if (saving) return; auto& p = audioProcessor.presets(); const int part = audioProcessor.editedPart(); if (juce::ModifierKeys::getCurrentModifiers().isShiftDown() || ! preset_sort::writableCurrent (p, part, StorageObjectType::Program)) { openSave(); return; } const auto result = preset_sort::overwriteCurrent (p, part, StorageObjectType::Program); if (result.failed()) { openSave(); saveError = result.getErrorMessage(); } else { librarySelectionFile = p.presetFile (part); rescan(); focusNote = "Saved " + p.presetName (part); touchTime = juce::Time::getMillisecondCounter(); } dirty = true; repaint(); }, {},
             "save program; shift-click: save as");

        key (gr, g.CX (14), g.CY (4), "PREV", false, Led::None,
             [this] { if (! saving) stepPreset (-1); },
             "program", "loads the previous preset");

        key (gr, g.CX (15), g.CY (4), "NEXT", false, Led::None,
             [this] { if (! saving) stepPreset (1); },
             "program", "loads the next preset");


        // With a skin layout, panels and lists are drawn on their own layer.
        std::unique_ptr<juce::Graphics> overlayGraphics;
        if (remap)
        {
            overlayCanvas.clear (overlayCanvas.getBounds());
            overlayGraphics = std::make_unique<juce::Graphics> (overlayCanvas);
            overlayGraphics->setImageResamplingQuality (juce::Graphics::lowResamplingQuality);
        }
        auto& og = overlayGraphics != nullptr ? *overlayGraphics : gr;

        // An open OPTIONS or EXTRAS panel sits over the whole panel, row 4 included.
        ++layoutLayer;
        if (! saving && page == page_model::kExtras)
            extrasPage (og);
        else if (! saving && page == kOptionsPage)
            optionsPage (og);

        // An open drop-down's list sits over everything else.
        ++layoutLayer;
        if (listOpen() && ! saving)
            drawList (og);

        ++layoutLayer;
        if (saving)
            savePage (og);

        ++layoutLayer;
        if (presetEditing)
            drawPresetEdit (og);

        ++layoutLayer;
        drawPresetContext (og);
        overlayGraphics.reset();
        if (remap)
            compose();
        syncAccessibility();
        dirty = false;
    }

    void HardwarePanelView::programStatus (juce::Graphics& gr, const Box& b)
    {
        const int part = audioProcessor.editedPart();
        constexpr int columns = 9;
        constexpr int capacity = 2 * columns;

        auto name = upper (audioProcessor.presets().presetName (part));
        const bool modified = audioProcessor.presets().isModified (part);
        const int limit = capacity - (modified ? 1 : 0);

        // Preserve complete ordinary 16-character preset names.
        // Imported names exceeding the display capacity get a cut mark.
        if (name.length() > limit)
            name = name.substring (0, limit - 1) + ".";

        if (modified)
            name << '*';

        juce::String lines[2] { name, {} };

        if (name.length() > columns)
        {
            int cut = name.substring (0, columns + 1).lastIndexOfChar (' ');

            if (cut <= 0 || name.substring (cut).trimStart().length() > columns)
                cut = columns;

            lines[0] = name.substring (0, cut).trimEnd();
            lines[1] = name.substring (cut).trimStart();
        }

        // Same recessed bezel construction and inks as drawLcd(),
        // with a smaller bezel appropriate to this window.
        const auto window = sc (b.x, b.y, b.w, b.h);
        const int x0 = window.getX(), y0 = window.getY();
        const int W = window.getWidth(), H = window.getHeight();
        const int T = g.T, BZ = g.q (4);

        gr.setColour (ink[kHeld]);
        gr.fillRect (x0, y0, W, H);

        gr.setColour (ink[kOutline]);
        gr.fillRect (x0, y0, W, T);
        gr.fillRect (x0, y0, T, H);

        gr.setColour (ink[kLit]);
        gr.fillRect (x0, y0 + H - T, W, T);
        gr.fillRect (x0 + W - T, y0, T, H);

        gr.setColour (ink[kOutline]);
        gr.fillRect (x0 + BZ - T, y0 + BZ - T,
                     W - 2 * BZ + 2 * T, H - 2 * BZ + 2 * T);

        gr.setColour (ink[kLit]);
        gr.fillRect (x0 + BZ, y0 + BZ,
                     W - 2 * BZ + T, H - 2 * BZ + T);

        gr.setColour (ink[kLcdBack]);
        gr.fillRect (x0 + BZ, y0 + BZ, W - 2 * BZ, H - 2 * BZ);

        // Native integer-sized LCD dots at each Panel size.
        // Use the original character ROM, never the legend font.
        const int dot = g.T;
        const int pitch = 6 * dot;
        const int linePitch = 10 * dot;
        const int gridW = (columns - 1) * pitch + 5 * dot;
        const int gridH = linePitch + 8 * dot;
        const int tx = x0 + (W - gridW) / 2;
        const int ty = y0 + (H - gridH) / 2;

        for (int r = 0; r < 2; ++r)
        {
            const auto codes = char_lcd::fit (lines[r]);

            for (int ch = 0; ch < columns; ++ch)
            {
                const auto rows = char_lcd::glyph (codes[(size_t) ch]);

                for (int y = 0; y < 8; ++y)
                    for (int x = 0; x < 5; ++x)
                    {
                        gr.setColour (ink[
                            ((rows[(size_t) y] >> x) & 1)
                                ? kLcdOn : kLcdOff]);

                        gr.fillRect (tx + ch * pitch + x * dot,
                                     ty + r * linePitch + y * dot,
                                     dot, dot);
                    }
            }
        }

        Control current;
        current.area = sc (b.x, b.y, b.w, b.h);
        current.label = "preset";
        current.section = "program";
        current.note = "wheel: previous or next preset; click: open the preset library";
        current.description = "Current preset. Turn the mouse wheel to load the previous or next preset, or click to open the library.";
        current.onClick = [this] { openPresetLibrary(); };
        controls.push_back (std::move (current));
    }
    void HardwarePanelView::stepPreset (int direction)
    {
        if (direction == 0)
            return;
        const int part = audioProcessor.editedPart();
        const int count = juce::jmin (8, std::abs (direction));
        const int step = direction > 0 ? 1 : -1;
        for (int i = 0; i < count; ++i)
        {
            const auto file = audioProcessor.presets().neighbour (part, step);
            if (file == juce::File())
                break;
            const auto result = audioProcessor.presets().load (part, file);
            if (result.failed())
                break;

            touchTime = 0;
        }
        syncLibrarySelection();
        dirty = true;
        repaint();
    }

    void HardwarePanelView::openPresetLibrary()
    {
        showPage (page_model::kPresets, 0);
        const auto current = audioProcessor.presets().presetFile (audioProcessor.editedPart());
        for (int i = 0; i < (int) library.size(); ++i)
            if (library[(size_t) i].file == current)
            {
                librarySelected = i;
                libraryTop = juce::jlimit (0, juce::jmax (0, (int) library.size() - 14), i - 7);
                break;
            }
        dirty = true;
        repaint();
    }

    void HardwarePanelView::drawPage (juce::Graphics& gr)
    {
        if ((page == page_model::kExtras || page == kOptionsPage)
            && pageBeforeExtras != page_model::kExtras && pageBeforeExtras != kOptionsPage)
        {
            // OPTIONS and EXTRAS open over the page they were opened from: that
            // page stays in view, inert, and a click on it closes the panel.
            const int first = (int) controls.size();
            const int keptPage = page, keptSub = subPage;
            page = pageBeforeExtras;
            subPage = subPageBeforeExtras;
            drawPage (gr);
            page = keptPage;
            subPage = keptSub;
            for (size_t i = (size_t) first; i < controls.size(); ++i)
                controls[i].nav = false;
            Control c;
            c.area = { 0, 0, g.W, g.H };
            c.section = page == kOptionsPage ? "options" : "extras";
            c.note = "click: closes the panel";
            c.onClick = [this] { selectPage (page); };
            controls.push_back (c);
        }
        switch (page)
        {
            case page_model::kSynth:   synthPage (gr); break;
            case page_model::kMod:     modPage (gr); break;
            case page_model::kSeq:     seqPage (gr); break;
            case page_model::kMulti:   multiPage (gr); break;
            case page_model::kPresets: libraryPage (gr); break;
            // EXTRAS and OPTIONS are panels: render() draws them after row 4,
            // so no part of the panel paints over them.
            default: break;
        }
    }
    void HardwarePanelView::synthPage (juce::Graphics& gr)
    {
        const auto rawOf = [this] (const juce::String& id)
        {
            auto* p = parameter (id);
            return p != nullptr ? juce::roundToInt (p->convertFrom0to1 (p->getValue())) : 0;
        };
        const bool smr4 = page_model::partOnSmr4 (audioProcessor.editedPart(), rawOf);
        const bool fourPole = page_model::partOn4P (audioProcessor.editedPart(), rawOf);
        // A choice of 2-3 values: chips; 4 or more names: a drop-down; else a knob.
        const auto chipNames = [this] (juce::RangedAudioParameter* p) { return chipNamesOf (p); };
        const auto knobs = [&] (const juce::String& sectionName, int col, int r,
                                std::initializer_list<std::pair<const char*, const char*>> list)
        {
            int i = 0;
            for (const auto& [id, label] : list)
            {
                auto* p = partParameter (id);
                const juce::String engineId (id);
                const int c = col + i++;
                if (engineId.endsWith ("_shape") || engineId == "mix_operator")
                {
                    dropKnob (gr, c, r, p, label, sectionName);
                    continue;
                }
                if (const auto names = engineId == "filter_mode" ? chipNames (p) : std::vector<juce::String>(); ! names.empty())
                {
                    // SMR4: low-pass only, as on the hardware: LP lit, BP and HP struck through.
                    // 4P: the card ignores MODE, so every key is struck through.
                    const bool lpOnly = smr4 && engineId == "filter_mode";
                    const bool ignored = fourPole && engineId == "filter_mode";
                    const auto before = controls.size();
                    std::vector<bool> inert;
                    if (lpOnly)
                        inert = { false, true, true };
                    else if (ignored)
                        inert = { true, true, true };
                    chipStack (gr, c, r, p, label, sectionName, names, 0, inert);
                    if (lpOnly || ignored)
                        for (auto k = before; k < controls.size(); ++k)
                        {
                            controls[k].note = lpOnly ? "smr4: low-pass only, as on the hardware" : "4p: four-pole low-pass, mode ignored";
                            controls[k].description = lpOnly ? page_model::kSmr4ModeNote : page_model::k4PModeNote;
                        }
                    continue;
                }
                knob (gr, c, r, p, label, sectionName);
            }
        };
        box (gr, { { "OSC 1", 0 } }, 0, 4, 1);
        knobs ("osc 1", 0, 1, { { "osc1_shape", "SHAPE" }, { "osc1_parameter", "PARAM" },
                                { "osc1_range", "RANGE" }, { "osc1_tune", "TUNE" } });
        box (gr, { { "OSC 2", 4 } }, 4, 4, 1);
        knobs ("osc 2", 4, 1, { { "osc2_shape", "SHAPE" }, { "osc2_parameter", "PARAM" },
                                { "osc2_range", "RANGE" }, { "osc2_tune", "TUNE" } });
        box (gr, { { "MIXER", 0 } }, 0, 8, 2);
        knobs ("mixer", 0, 2, { { "mix_balance", "BALANCE" }, { "mix_operator", "XMOD" },
                                { "mix_amount", "AMOUNT" }, { "mix_sub_shape", "SUB" },
                                { "mix_sub_level", "SUB LVL" }, { "mix_noise", "NOISE" },
                                { "mix_fuzz", "FUZZ" }, { "mix_crush", "CRUSH" } });
        const auto filterBox = box (gr, { { "FILTER", 0 } }, 0, 5, 3);
        {
            // The part's CARD: drop-down cell in the head
            // strip over MODE, ENV 2 and LFO 2; a pick sets every voice on the
            // part. The list is the first voice's; MIXED when the voices differ.
            const auto cards = partCards();
            for (int s = 0; s < page_model::kNumPartCardSettings; ++s)
            {
                const bool model = s == page_model::kPartCard;
                const int w = model ? 48 : 55;
                const int x = model ? cx1 (2) - w / 2 : e1 (2 + s) + 2;
                const int valueY = un (g.CY (3) + 2 * g.U + g.FH + g.q (8));
                const int y = model ? valueY - 4 : filterBox.y + 1;
                auto* p = cards.voices.empty() ? nullptr : parameter (page_model::partCardId (s, cards.voices.front()));
                const bool on = p != nullptr;
                Control c;
                c.kind = Kind::DropDown;
                c.area = sc (x, y, w, 15);
                c.param = p;
                c.label = page_model::kPartCardLabels[s];
                c.section = "filter";
                c.note = on ? juce::String (page_model::kPartCardNote)
                       : juce::String ("no voice plays this part");
                c.nav = true;
                c.fixedText = ! on;
                const auto shown = [this, s]
                {
                    const int v = partCards().value[s];
                    const auto* q = parameter (page_model::partCardId (s, 0));
                    if (v < 0 || q == nullptr)
                        return juce::String (page_model::kPartCardMixed);

                    if (s == page_model::kPartCard)
                    {
                        if (page_model::cardOf (v) == page_model::kSmr4Card)
                            return juce::String (page_model::smr4PoleName (v));

                        if (page_model::k4PHidden && page_model::cardOf (v) == page_model::k4PCard)
                            return juce::String ("LEGACY");
                    }

                    return upper (q->getAllValueStrings()[v]);
                };
                c.fixedValue = p == nullptr ? juce::String ("-") : shown();
                c.valueOf = shown;
                fill (gr, kField, x, y + 1, w, 13);
                if (model)
                    text (gr, page_model::fitValue (c.fixedValue, 5),
                          x + (w - 8) / 2, y + 4, on ? kLegend : kGrey, true);
                else
                    text (gr, page_model::fitValue (c.fixedValue, (w - 18) / 6),
                          x + 6, y + 4, on ? kLegend : kGrey);
                arrow (gr, x + w - 11, y + 5, kGrey);
                if (isCursor (c.area))
                    frame (gr, kLegend, x, y, w, 15);
                record (LayoutItem::listCell, "part-card-cells", c.label, c.area, {}, {}, false);
                if (on)
                {
                    c.onClick = [this, s, area = c.area] { openPartCardList (s); listOpener = area; };
                    c.onStep = [this, s, p] (int delta)
                    {
                        setPartCard (s, s == page_model::kPartCard ? page_model::stepStoredCard (indexOf (p), -juce::jlimit (-1, 1, delta), valueCount (p))
                                                                   : juce::jlimit (0, valueCount (p) - 1, indexOf (p) - delta));
                    };
                }
                controls.push_back (c);
            }
        }
        knobs ("filter", 0, 3, { { "filter_cutoff", "CUTOFF" }, { "filter_resonance", "RESO" },
                                 { "filter_mode", "MODE" }, { "filter_env", "ENV 2" }, { "filter_lfo", "LFO 2" } });
        box (gr, { { "VOICE LFO", 5 } }, 5, 2, 3);
        knobs ("voice lfo", 5, 3, { { "voice_lfo_shape", "SHAPE" }, { "voice_lfo_rate", "RATE" } });
        box (gr, { { "OUT", 7 } }, 7, 1, 3);
        knob (gr, 7, 3, parameter (kOutputGainId), "GAIN", "output");
        for (int n = 1; n <= 3; ++n)
        {
            const juce::String e = "env" + juce::String (n), l = "lfo" + juce::String (n);
            // ENV and LFO in frames of their own, four columns each, every
            // control on its column centre (M86).
            box (gr, { { "ENV " + juce::String (n), 8 } }, 8, 4, n);
            box (gr, { { "LFO " + juce::String (n), 12 } }, 12, 4, n);
            const juce::String sec = "env " + juce::String (n), lsec = "lfo " + juce::String (n);
            knob (gr, 8, n, partParameter (e + "_attack"), "ATTACK", sec);
            knob (gr, 9, n, partParameter (e + "_decay"), "DECAY", sec);
            knob (gr, 10, n, partParameter (e + "_sustain"), "SUSTAIN", sec);
            knob (gr, 11, n, partParameter (e + "_release"), "RELEASE", sec);
            dropKnob (gr, 12, n, partParameter (l + "_shape"), "SHAPE", lsec);
            // RATE and its SYNC key (M91, after SRN-8): lit, the knob steps the
            // note lengths and reads SYNC RATE; out, it turns the speeds.
            auto* rate = partParameter (l + "_rate");
            const bool synced = isSyncRate (rate) && indexOf (rate) < knob_feel::kLfoSynced;
            knob (gr, 13, n, rate, synced ? "SYNC RATE" : "RATE", lsec);
            if (isSyncRate (rate))
                key (gr, g.CX (14), g.CY (n), "SYNC", synced, synced ? Led::On : Led::Off,
                     [this, rate, synced] { setSync (rate, ! synced); }, lsec,
                     synced ? "sync: the rate steps note lengths" : "sync out: the rate turns a speed");
            if (const auto names = chipNames (partParameter (l + "_sync")); ! names.empty())
                chipStack (gr, 15, n, partParameter (l + "_sync"), "TRIG", lsec, names);
            else
                knob (gr, 15, n, partParameter (l + "_sync"), "TRIG", lsec);
        }
    }

    void HardwarePanelView::modPage (juce::Graphics& gr)
    {
        // The 14 slots as one table: the slot, its source, destination and amount.
        const auto b = box (gr, { { "SLOT", 0 }, { "SOURCE", 1 }, { "DESTINATION", 4 }, { "AMOUNT", 7 } }, 0, 12, 1, 3);
        const std::vector<Col> cols { { e1 (0) + 2, 58, true }, { e1 (1), 180, false }, { e1 (4), 180, false },
                                      { e1 (7), e1 (12) - 2 - e1 (7), false } };
        field (gr, b, cols, b.top, 14, modSlot - 1, false);
        for (int s = 0; s < 14; ++s)
        {
            const juce::String n (s + 1), sec = "slot " + n;
            const int ty = b.top + s * kLine;
            auto* source = partParameter ("mod" + n + "_source");
            auto* dest = partParameter ("mod" + n + "_destination");
            auto* amount = partParameter ("mod" + n + "_amount");
            const float value = amount != nullptr ? amount->convertFrom0to1 (amount->getValue()) : 0.0f;
            const int rowInk = juce::roundToInt (value) == 0 ? kGrey : kLegend;
            const int slotNumber = s + 1;
            // The slot number is a plain cell: a click picks that slot (no step arrows,
            // which moved the selection relative to the current slot).
            stepCell (gr, cols[0], ty, [n] { return n; }, rowInk, nullptr, n, sec);
            controls.back().onClick = [this, slotNumber] { modSlot = slotNumber; repaint(); };
            // Drop-downs: a click opens the list, the wheel and DATA step them.
            dropCell (gr, cols[1], ty, source, "SOURCE", sec, "click: the list", rowInk);
            dropCell (gr, cols[2], ty, dest, "DEST", sec, "click: the list", rowInk);
            // The amount: a bar about zero with its number as the readout; a
            // drag (up or right) or the wheel moves it.
            const auto& col = cols[3];
            Control c;
            c.kind = Kind::Bar;
            c.area = sc (col.x, ty, col.w, kLine);
            c.param = amount;
            c.label = "AMOUNT";
            c.section = sec;
            c.nav = true;
            c.fixedText = amount == nullptr;
            if (isCursor (c.area))
                frame (gr, kLegend, col.x + 2, ty + 3, col.w - 4, 18);
            controls.push_back (c);
            text (gr, juce::String (juce::roundToInt (value)), col.x + 6, ty + 9, rowInk);
            const int x = col.x + 40, y = ty + 8, w = col.w - 52, z = x + w / 2;
            fill (gr, kLit, x, y + 3, w, 1);
            fill (gr, kGrey, z, y, 1, 8);
            if (amount != nullptr)
            {
                const auto& range = amount->getNormalisableRange();
                const float span = juce::jmax (std::abs (range.start), std::abs (range.end), 1.0f);
                const int end = z + juce::roundToInt (value / span * (float) (w / 2));
                fill (gr, s == modSlot - 1 ? kAccent : kGrey, juce::jmin (z, end), y + 1, std::abs (end - z), 6);
            }
        }

        // No separate slot box: the table's own cells are the slot's controls
        // (M72); the modifiers take the column from row 1.
        const auto m = box (gr, { { "MODIFIERS", 12 } }, 12, 4, 1, 3);
        const std::vector<Col> mc { { e1 (12) + 2, 58, true }, { e1 (13), 60, false }, { e1 (14), 60, true }, { e1 (15), 58, false } };
        field (gr, m, mc, m.top, 5, -1, true);
        const char* heads[4] = { "", "IN 1", "OP", "IN 2" };
        for (int c = 1; c < 4; ++c)
            cellText (gr, mc[(size_t) c], m.top, heads[c], false, kLegend);
        const char* roles[3] = { "_in1", "_operator", "_in2" };
        const char* labels[3] = { "IN 1", "OP", "IN 2" };
        for (int r = 0; r < 4; ++r)
        {
            const juce::String mn (r + 1);
            const int ty = m.top + (r + 1) * kLine;
            cellText (gr, mc[0], ty, mn, false, kLegend);
            for (int c = 0; c < 3; ++c)
                dropCell (gr, mc[(size_t) c + 1], ty, partParameter ("modifier" + mn + roles[c]), labels[c], "modifier " + mn,
                          "click: the list");
        }
        // Below the modifiers: the selected slot spelt out, then the help,
        // every line on the table's 24 px grid (A07-1, A07-7).
        const juce::String sn (modSlot);
        const auto line = [&] (int k) { return m.top + k * kLine + 9; };
        const auto readout = [&] (auto* p) { return p != nullptr ? page_model::fitValue (upper (valueText (p)), 28) : juce::String ("-"); };
        text (gr, "SLOT " + sn, m.x + 6, line (5), kLegend);
        text (gr, "SOURCE", m.x + 6, line (6), kGrey);
        text (gr, readout (partParameter ("mod" + sn + "_source")), e1 (13) + 6, line (6), kLegend);
        text (gr, "DEST", m.x + 6, line (7), kGrey);
        text (gr, readout (partParameter ("mod" + sn + "_destination")), e1 (13) + 6, line (7), kLegend);
        text (gr, "AMOUNT", m.x + 6, line (8), kGrey);
        text (gr, readout (partParameter ("mod" + sn + "_amount")), e1 (13) + 6, line (8), kLegend);
        if (audioProcessor.extraOn (AdditionId::Yam))
        {
            text (gr, "YAM VCF", m.x + 6, line (10), kLegend);
            knob (gr, 13, 3, partParameter ("yam_filter_velocity"), "VELO", "yam filter",
                  {}, "YAM velocity to cutoff");
            knob (gr, 14, 3, partParameter ("yam_filter_tracking"), "KEY", "yam filter",
                  {}, "YAM additional keyboard tracking to cutoff");
        }
        else
        {
            text (gr, "CLICK A NAME: ITS LIST.", m.x + 6, line (10), kGrey);
            text (gr, "WHEEL STEPS IT.", m.x + 6, line (11), kGrey);
            text (gr, "GREY = AMOUNT 0, NOT IN USE.", m.x + 6, line (12), kGrey);
            text (gr, "MODIFIER OUT = SOURCE MOD 1-4", m.x + 6, line (13), kGrey);
        }
    }

    void HardwarePanelView::seqPage (juce::Graphics& gr)
    {
        const int part = audioProcessor.editedPart();
        // The knob each playing step reads: steps 17-32 read the neighbouring
        // memory, as the hardware (PartSettings::sequence_value()), so the
        // light moves to the knob whose value plays (as the pixel theme).
        bool lit[3][16] = {};
        for (int s = 0; s < 2; ++s)
        {
            const int playing = audioProcessor.currentStep (part, s);
            if (playing >= 0 && playing < ambika::plugin::kMaxSequenceLength)
            {
                const int byte = (playing + 16 * s) & 0x1f;
                lit[byte >> 4][byte & 15] = true;
            }
        }
        {
            const int playing = audioProcessor.currentStep (part, 2);
            if (playing >= 0 && playing < 16)
                lit[2][playing] = true;
            else if (playing >= 16 && playing < ambika::plugin::kMaxSequenceLength)
                for (int b = 2 * (playing - 16); b < 2 * (playing - 16) + 2; ++b)
                    lit[b >> 4][b & 15] = true;
        }
        const auto steps = [&] (int r, const juce::String& title, const juce::String& prefix, const juce::String& sec, int sequence)
        {
            box (gr, { { title, 0 } }, 0, 16, r);
            for (int i = 0; i < 16; ++i)
            {
                knob (gr, i, r, partParameter (prefix + juce::String (i + 1)), juce::String (i + 1), sec);
                if (sequence >= 0)
                    gr.drawImageAt (sprite (lit[sequence][i] ? Led::On : Led::Off), g.CX (i) - g.LD / 2, g.CY (r) - g.q (30));
            }
        };
        if (subPage == 1)
        {
            steps (1, "NOTES", "pattern_note", "note", 2);
            steps (2, "VELOCITY", "pattern_velocity", "velocity", 2);
            box (gr, { { "GATE", 0 } }, 0, 16, 3);
            for (int i = 0; i < 16; ++i)
            {
                const juce::String step (i + 1);
                auto* gateParam = partParameter ("pattern_gate" + step);
                auto* tieParam = partParameter ("pattern_legato" + step);
                const bool gate = gateParam != nullptr && gateParam->getValue() > 0.5f;
                const bool tie = gate && tieParam != nullptr && tieParam->getValue() > 0.5f;
                key (gr, g.CX (i), g.CY (3), step, false, tie ? Led::Activity : gate ? Led::On : Led::Off,
                     [this, gateParam, tieParam, gate, tie]
                     {
                         const auto set = [this] (juce::RangedAudioParameter* p, bool on)
                         {
                             if (p == nullptr)
                                 return;
                             p->beginChangeGesture();
                             setNormalised (p, on ? 1.0f : 0.0f);
                             p->endChangeGesture();
                         };
                         set (gateParam, ! tie);
                         set (tieParam, gate && ! tie);
                         dirty = true;
                         repaint();
                     },
                     "gate", "gate: rest, note, tie. click to step");
            }
            return;
        }
        const auto a = box (gr, { { "ARPEGGIATOR", 0 } }, 0, 10, 1);
        // MODE as three chips, OCTAVE a number, the rest drop-downs:
        // 180 + 120 + 60 + 120 + 120 px.
        const std::vector<Col> ac { { e1 (0) + 2, 178, true }, { e1 (3), 120, true }, { e1 (5), 60, true },
                                    { e1 (6), 120, true }, { e1 (8), 118, true } };
        field (gr, a, ac, a.top, 2, -1, true);
        const char* heads[5] = { "MODE", "DIRECTION", "OCTAVE", "PATTERN", "DIVIDER" };
        const char* ids[5] = { "arp_mode", "arp_direction", "arp_octave", "arp_pattern", "arp_divider" };
        for (int i = 0; i < 5; ++i)
        {
            auto* p = partParameter (ids[i]);
            cellText (gr, ac[(size_t) i], a.top, heads[i], false, kLegend);
            const int ty = a.top + kLine;
            if (i == 0 && ! chipNamesOf (p).empty())
                chipCell (gr, ac[0], ty, p, heads[i], "arp", chipNamesOf (p));
            else if (i == 2)
                paramCell (gr, ac[2], ty, p, heads[i], "arp");
            else
                dropCell (gr, { ac[(size_t) i].x, ac[(size_t) i].w, false }, ty, p, heads[i], "arp", "click: the list");
        }
        if (auto* p = partParameter ("arp_pattern"))
        {
            const int n = juce::jlimit (0, (int) ambika::plugin::kNumArpeggiatorPatterns - 1, juce::roundToInt (p->convertFrom0to1 (p->getValue())));
            const auto bits = (unsigned) ambika::plugin::arpeggiator_patterns[n];
            juce::String shape;
            for (int s = 0; s < 16; ++s)
                shape << (((bits >> s) & 1u) != 0 ? "X" : ".");
            text (gr, "PATTERN " + juce::String (n + 1) + ":  " + shape, a.x + 6, a.top + 2 * kLine + 12, kGrey);
        }
        text (gr, "CLICK A VALUE, THEN DRAG OR WHEEL", a.x + 6, a.top + 3 * kLine + 6, kGrey);

        const auto l = box (gr, { { "LENGTH", 10 } }, 10, 6, 1);
        // On the 60 px columns of the knobs below (UA-021); RAGA, the long name, takes two.
        const std::vector<Col> lc { { e1 (10) + 2, 58, true }, { e1 (11), 60, true }, { e1 (12), 60, true },
                                    { e1 (13), 60, true }, { e1 (14), 118, true } };
        field (gr, l, lc, l.top, 2, -1, true);
        const char* lheads[5] = { "SEQ 1", "SEQ 2", "NOTES", "BPM", "RAGA" };
        juce::RangedAudioParameter* lparams[5] = { partParameter ("seq1_length"), partParameter ("seq2_length"),
                                                   partParameter ("pattern_length"), parameter (kTempoId),
                                                   partParameter ("part_raga") };
        const char* lsecs[5] = { "length", "length", "length", "clock", "scale" };
        for (int i = 0; i < 5; ++i)
        {
            cellText (gr, lc[(size_t) i], l.top, lheads[i], false, kLegend);
            if (i == 4)
                dropCell (gr, { lc[4].x, lc[4].w, false }, l.top + kLine, lparams[i], lheads[i], lsecs[i], "click: the list");
            else
                paramCell (gr, lc[(size_t) i], l.top + kLine, lparams[i], lheads[i], lsecs[i]);
        }
        text (gr, "STEPS PLAYED PER LANE", l.x + 6, l.top + 2 * kLine + 12, kGrey);

        steps (2, "SEQUENCE 1", "seq1_step", "seq 1", 0);
        steps (3, "SEQUENCE 2", "seq2_step", "seq 2", 1);
    }

    void HardwarePanelView::multiPage (juce::Graphics& gr)
    {
        const auto intOf = [] (juce::RangedAudioParameter* p)
        {
            return p != nullptr ? juce::roundToInt (p->convertFrom0to1 (p->getValue())) : 0;
        };
        // VOICES: one column per voice card.
        const auto v = box (gr, { { "VOICES", 0 } }, 0, 8, 1, 2);
        std::vector<Col> vc { { e1 (0) + 2, 118, false } };
        for (int i = 0; i < kNumVoices; ++i)
            vc.push_back ({ e1 (2 + i), i == kNumVoices - 1 ? 58 : 60, true });
        // Nine lines of 24 px (216 of the 218 the box holds): the card is one
        // lit chip of three, the jumper a pair of half chips.
        field (gr, v, vc, v.top, 9, -1, true);
        for (int i = 0; i < kNumVoices; ++i)
            cellText (gr, vc[(size_t) i + 1], v.top, juce::String (i + 1), false, kLegend);
        // Native filter section: SVF, 4P, SMR4, and the SMR4 jumper.
        // Preserve the original layout indices for the existing table controls.
        const char* vrows[8] = { "PART", "OUTPUT", "SVF", "4P", "SMR4", "", "", "JUMPER" };
        const auto lineOf = [] (int r)  // r: the line in vrows, 1-based on the table
        {
            if (! page_model::k4PHidden)  // SVF, 4P, SMR4, JUMPER
                return r <= 5 ? r : r == 8 ? 6 : -1;
            return r <= 3 ? r : r == 4 ? -1 : r == 5 ? 4 : r == 8 ? 5 : -1;
        };
        const int filterLines = page_model::k4PHidden ? 3 : 4;
        const int filterTop = v.top + 3 * kLine, filterHead = 58;  // one column: the labels in the next (A08-6)
        for (int r = 0; r < 8; ++r)
            if (const int line = lineOf (r + 1); line > 0)
                cellText (gr, r < 2 ? vc[0] : Col { vc[0].x + filterHead, vc[0].w - filterHead, false },
                          v.top + line * kLine, vrows[r], false, kLegend);
        fill (gr, kField, v.x + 1, filterTop, vc[0].x + filterHead - v.x - 1, filterLines * kLine);
        fill (gr, kLit, vc[0].x + filterHead, filterTop, 1, filterLines * kLine);
        text (gr, "FILTER", vc[0].x + filterHead / 2, filterTop + filterLines * kLine / 2 - 3, kLegend, true);
        fill (gr, kGrey, v.x + 1, filterTop, v.w - 2, 1);
        const juce::String voiceNote ("voice card settings, one column per voice");
        for (int i = 0; i < kNumVoices; ++i)
        {
            const auto& col = vc[(size_t) i + 1];
            const juce::String sec = "voice " + juce::String (i + 1);
            const Col cell { col.x, col.w, false };
            dropCell (gr, cell, v.top + kLine, parameter (voicePartId (i)), "PART", sec, voiceNote);
            chipCell (gr, col, v.top + 2 * kLine, parameter (voiceOutputId (i)), "OUTPUT", sec, { "MIX", "OWN" }, voiceNote,
                      audioProcessor.extraOn (AdditionId::OwnOutputs));
            const int stored = storedCardOf (i);
            const int card = page_model::cardOf (stored);
            auto* cardP = parameter (voiceCardId (i));
            const char* cardNames[3] = { "SVF", "4P", "SMR4" };
            for (int k = 0; k < 3; ++k)
            {
                if (lineOf (3 + k) < 0)
                    continue;
                const int ty = v.top + lineOf (3 + k) * kLine, x = col.x + (col.w - kTableChip) / 2;
                chip (gr, x, ty + 4, kTableChip, cardNames[k], card == k);
                Control c;
                c.kind = Kind::Chip;
                c.area = sc (x, ty + 2, kTableChip, 20);
                if (isCursor (c.area))
                    frame (gr, kLegend, x - 1, ty + 3, kTableChip + 2, 18);
                c.param = cardP;
                c.label = "CARD";
                c.section = sec;
                c.note = voiceNote;
                c.fixedValue = cardNames[k];
                c.nav = true;
                c.onClick = [this, i, k, cardP]
                {
                    if (cardP == nullptr)
                        return;
                    cardP->beginChangeGesture();
                    setCard (i, k);
                    cardP->endChangeGesture();
                };
                controls.push_back (c);
            }
            const bool smr4 = card == page_model::kSmr4Card;
            const bool twoPole = page_model::jumperOf (stored);
            const char* jumperNames[2] = { "24", "12" };
            for (int j = 0; j < 2; ++j)
            {
                const int half = (kTableChip - 4) / 2;
                const int ty = v.top + lineOf (8) * kLine, x = col.x + (col.w - kTableChip) / 2 + j * (half + 4);
                chip (gr, x, ty + 4, half, jumperNames[j], smr4 && twoPole == (j == 1), false, ! smr4);
                Control c;
                c.kind = Kind::Chip;
                c.area = sc (x, ty + 2, half, 20);
                if (isCursor (c.area))
                    frame (gr, kLegend, x - 1, ty + 3, half + 2, 18);
                c.label = "JUMPER";
                c.section = sec;
                c.note = smr4 ? juce::String ("jumper: 2-pole 12 db/oct, else 24 db/oct") : juce::String ("no smr4 card on this voice");
                c.description = page_model::kJumperNote;
                c.fixedValue = jumperNames[j];
                c.fixedText = ! smr4;
                c.nav = true;
                if (smr4)
                    c.onClick = [this, i, j] { setJumper (i, j == 1); };
                controls.push_back (c);
            }
        }

        // PARTS: one column per part.
        const auto p = box (gr, { { "PARTS", 8 } }, 8, 8, 1, 2);
        std::vector<Col> pc { { e1 (8) + 2, 118, false } };
        for (int i = 0; i < kNumParts; ++i)
            pc.push_back ({ e1 (10 + i), i == kNumParts - 1 ? 58 : 60, true });
        // The per-part settings, one cell per part column. The voice count per
        // part is the VOICES table's PART line, so it is not repeated here.
        field (gr, p, pc, p.top, 4, -1, true);
        for (int i = 0; i < kNumParts; ++i)
            cellText (gr, pc[(size_t) i + 1], p.top, juce::String (i + 1), false, kLegend);
        const char* prows[3] = { "MIDI CHANNEL", "KEY LOW", "KEY HIGH" };
        for (int r = 0; r < 3; ++r)
            cellText (gr, pc[0], p.top + (r + 1) * kLine, prows[r], false, kLegend);
        for (int i = 0; i < kNumParts; ++i)
        {
            const auto& col = pc[(size_t) i + 1];
            const juce::String sec = "part " + juce::String (i + 1);
            dropCell (gr, { col.x, col.w, false }, p.top + kLine, parameter (partChannelId (i)), "CHANNEL", sec);
            paramCell (gr, col, p.top + 2 * kLine, parameter (partKeyLowId (i)), "KEY LOW", sec);
            paramCell (gr, col, p.top + 3 * kLine, parameter (partKeyHighId (i)), "KEY HIGH", sec);
        }
        // The multi-wide settings: one value for all parts, so a table of their
        // own below, on the same columns: ALLOCATION over the label column,
        // GROOVE and LATCH two columns each. Multi bytes 25-27 are the internal
        // clock's groove, its amount and its latch (beats without a key before
        // the internal clock stops).
        const int headingY = p.top + 4 * kLine + 4;
        const int headingSplit = e1 (11);

        fill (gr, kTintMulti, p.x + 1, headingY,
              headingSplit - p.x - 2, 15);
        fill (gr, kTintConfig, headingSplit, headingY,
              p.x + p.w - headingSplit - 1, 15);

        text (gr, "VOICE ALLOCATION",
              p.x + 6, headingY + 4, kLegend);
        text (gr, "INTERNAL CLOCK",
              headingSplit + 6, headingY + 4, kLegend);
        const int my = p.top + 5 * kLine;
        const std::vector<Col> mc { { e1 (8) + 2, 118, true }, { e1 (10), 60, true }, { e1 (11), 120, true },
                                    { e1 (13), 60, true }, { e1 (14), 118, true } };
        field (gr, p, mc, my, 2, -1, true);
        const char* mheads[5] = { "ALLOCATION", "G.UNISON", "GROOVE", "AMOUNT", "LATCH" };
        for (int i = 0; i < 5; ++i)
            cellText (gr, mc[(size_t) i], my, mheads[i], false, kLegend);
        dropCell (gr, { mc[0].x, mc[0].w, false }, my + kLine, parameter (kVoiceModeId), "ALLOCATION", "voices",
                  "how the voices are shared between the parts");
        paramCell (gr, mc[1], my + kLine, parameter (kUnisonId), "GLOBAL UNISON", "voices");
        dropCell (gr, { mc[2].x, mc[2].w, false }, my + kLine, parameter (kGrooveTemplateId), "GROOVE", "clock",
                  "internal clock only; host or midi clock play straight");
        paramCell (gr, mc[3], my + kLine, parameter (kGrooveAmountId), "AMOUNT", "clock", "0 = straight");
        paramCell (gr, mc[4], my + kLine, parameter (kClockReleaseId), "LATCH", "clock",
                   "beats without a key before the internal clock stops");

        // KEY RANGES: a keyboard of 128 notes, one thin bar per part (dark
        // for a part with no voice). A range whose low key is above its high
        // key plays the keys outside it (as the hardware): two bars, from
        // the bottom to the high key and from the low key to the top.
        const auto k = box (gr, { { "KEY RANGES", 0 } }, 0, 16, 3);
        const int kx = 56, ky = k.top + 2 * kLine + 8;  // 896 px of keys centred in the 960 px box
        fill (gr, kGrey, kx, ky, 128 * 7, 36);
        for (int note = 0; note < 128; ++note)
        {
            const int pc12 = note % 12, x = kx + note * 7;
            if (pc12 == 1 || pc12 == 3 || pc12 == 6 || pc12 == 8 || pc12 == 10)
                fill (gr, kHeld, x, ky, 7, 22);
            if (pc12 == 0 || pc12 == 5)
                fill (gr, kBody, x, ky, 1, 36);
            if (pc12 == 0)
                text (gr, noteName (note), x + 2, ky + 26, kHeld);
        }
        const int edited = audioProcessor.editedPart();
        for (int i = 0; i < kNumParts; ++i)
        {
            bool hasVoices = false;
            for (int voice = 0; voice < kNumVoices; ++voice)
                hasVoices = hasVoices || audioProcessor.voiceOwner (voice) == i;
            const int low = intOf (parameter (partKeyLowId (i))), high = intOf (parameter (partKeyHighId (i)));
            // Six bars, 9 px apart, in the two lines over the keyboard.
            const int y = k.top + 2 + i * 9;
            text (gr, juce::String (i + 1), 36, y, i == edited ? kAccent : kLegend);
            const int ink = i == edited ? kAccent : hasVoices ? kLit : kHeld;
            std::vector<std::pair<int, int>> spans;
            if (low <= high)
                spans.push_back ({ low, high });
            else
                spans = { { 0, high }, { low, 127 } };
            for (const auto& [from, to] : spans)
            {
                const int x = kx + from * 7, w = (to - from + 1) * 7;
                fill (gr, ink, x, y, w, 7);
                Control c;
                c.area = sc (x, y - 1, w, 9);
                c.label = "key range";
                c.section = "part " + juce::String (i + 1);
                c.note = low <= high ? "drag an end: key low or high" : "inverted: plays the keys outside; drag an end";
                c.keyStrip = i;
                controls.push_back (c);
            }
        }
        // The hint sits at the right of the title bar, clear of the bars and the
        // keyboard (UA-022); 6 px a character.
        const juce::String hint ("DRAG A BAR END TO SET KEY LOW / HIGH");
        text (gr, hint, k.x + k.w - 6 - 6 * hint.length(), k.y + 5, kGrey);
    }

    void HardwarePanelView::extrasPage (juce::Graphics& gr)
    {
        const auto& rows = page_model::extrasRows();
        const bool master = audioProcessor.extrasMasterOn();
        std::vector<ListLine> lines;
        const auto toggle = [this] (juce::RangedAudioParameter* p, bool on)
        {
            return [this, p, on]
            {
                if (p == nullptr)
                    return;
                p->beginChangeGesture();
                p->setValueNotifyingHost (on ? 1.0f : 0.0f);
                p->endChangeGesture();
                dirty = true;
                repaint();
            };
        };
        {
            // BYPASS ALL is the master switch inverted: lit = the extras are bypassed.
            ListLine l;
            l.name = "SET ALL";
            l.note = "ONE CLICK FOR EVERY LINE BELOW";
            l.choices = { { page_model::kHardwareButton, false }, { page_model::kAllOnButton, false },
                          { page_model::kBypassAllButton, ! master }, { page_model::kSaveDefaultButton, false } };
            l.actions = { [this] { audioProcessor.setAllExtras (false); dirty = true; repaint(); },
                          [this] { audioProcessor.setAllExtras (true); dirty = true; repaint(); },
                          [this, master] { audioProcessor.setExtrasMaster (! master); dirty = true; repaint(); },
                          [this] { audioProcessor.saveExtrasAsDefault(); } };
            l.choiceNotes = { "every extra off: plays as the hardware", "every extra on",
                              page_model::kBypassAllHelp, "saved as the default" };
            lines.push_back (l);
        }
        {
            ListLine l;
            l.group = "ADDITIONS";
            lines.push_back (l);
        }
        for (const auto& row : rows)
        {
            if (row.id == AdditionId::Count || ! page_model::extraOffered (row.id))
                continue;
            auto* p = parameter (row.hostId);
            const bool on = p != nullptr && p->getValue() >= 0.5f;
            ListLine l;
            l.name = upper (row.label);
            l.note = upper (row.lcdNote);
            l.description = row.description;
            l.dim = ! master;
            l.choices = { { on ? "ON" : "OFF", on } };  // one switch per line (M97)
            l.toggle = true;
            l.packed = true;  // two to a row, so all of them fit above the key
            l.actions = { toggle (p, ! on) };
            lines.push_back (l);
        }
        listPage (gr, "EXTRAS: PLUG-IN ADDITIONS, NOT ON THE HARDWARE", lines, "extras", 13);
    }

    // AMBIKA LINK, opened from OPTIONS (its own list: OPTIONS is full).
    void HardwarePanelView::ambikaLinkPage (juce::Graphics& gr)
    {
        std::vector<ListLine> lines;
        {
            // AMBIKA LINK: Shambika as an editor for a real Ambika, through a
            // MIDI port the plug-in opens itself.
            auto& link = audioProcessor.ambikaLink();
            const bool open = link.isOpen();
            ListLine head;
            head.group = "AMBIKA LINK  " + (open ? (link.status().isNotEmpty() ? link.status() : juce::String ("LINKED")) : juce::String ("OFF"));
            lines.push_back (head);
            const auto portName = [] (const juce::String& id, bool output)
            {
                if (id.isEmpty())
                    return juce::String ("NONE");
                for (const auto& d : output ? juce::MidiOutput::getAvailableDevices() : juce::MidiInput::getAvailableDevices())
                    if (d.identifier == id)
                        return d.name.toUpperCase();
                return juce::String ("NOT FOUND");
            };
            const auto connect = [this] (const juce::String& in, const juce::String& out)
            {
                if (out.isEmpty())
                    return;
                const auto r = audioProcessor.connectAmbika (in, out);
                juce::ignoreUnused (r);
                dirty = true; repaint();
            };
            const auto choosePort = [this, connect] (bool output)
            {
                juce::PopupMenu menu;
                const auto current = output ? audioProcessor.ambikaOutputId() : audioProcessor.ambikaInputId();
                const auto devices = output ? juce::MidiOutput::getAvailableDevices() : juce::MidiInput::getAvailableDevices();
                if (! output)
                    menu.addItem (1, "None (no FOLLOW, no GET)", true, current.isEmpty());
                for (int i = 0; i < devices.size(); ++i)
                    menu.addItem (i + 2, devices[i].name, true, devices[i].identifier == current);
                juce::Component::SafePointer<HardwarePanelView> safe (this);
                menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [safe, devices, output, connect] (int r)
                {
                    if (safe == nullptr || r == 0) return;
                    const auto id = r == 1 ? juce::String() : devices[r - 2].identifier;
                    connect (output ? safe->audioProcessor.ambikaInputId() : id, output ? id : safe->audioProcessor.ambikaOutputId());
                });
            };
            {
                ListLine l;
                l.name = "MIDI OUT";
                l.note = "TO THE AMBIKA: " + portName (audioProcessor.ambikaOutputId(), true);
                l.choices = { { "CHOOSE", false } };
                l.actions = { [choosePort] { choosePort (true); } };
                l.choiceNotes = { "the MIDI port the Ambika's MIDI IN is on (the host must not use it too)" };
                lines.push_back (l);
            }
            {
                ListLine l;
                l.name = "MIDI IN";
                l.note = "FROM THE AMBIKA: " + portName (audioProcessor.ambikaInputId(), false);
                l.choices = { { "CHOOSE", false } };
                l.actions = { [choosePort] { choosePort (false); } };
                l.choiceNotes = { "the port the Ambika's MIDI OUT is on: for FOLLOW and GET" };
                lines.push_back (l);
            }
            {
                ListLine l;
                l.name = "LINK";
                l.note = "SEND ALL OR GET ALL FIRST, SO BOTH START IN STEP";
                l.choices = { { "OFF", ! open }, { "ON", open } };
                l.actions = { [this] { audioProcessor.disconnectAmbika(); dirty = true; repaint(); },
                              [this, connect] { connect (audioProcessor.ambikaInputId(), audioProcessor.ambikaOutputId()); } };
                lines.push_back (l);
            }
            {
                ListLine l;
                l.name = "SOUND";
                l.note = "WHAT PLAYS THE NOTES";
                const int sound = (int) link.sound();
                l.choices = { { "PLUGIN", sound == 0 }, { "AMBIKA", sound == 1 }, { "BOTH", sound == 2 } };
                for (int i = 0; i < 3; ++i)
                    l.actions.push_back ([this, i] { audioProcessor.setAmbikaSound ((HardwareLink::Sound) i); dirty = true; repaint(); });
                l.choiceNotes = { "the plug-in plays; the Ambika follows the edits",
                                  "notes go to the Ambika; the plug-in is silent",
                                  "the plug-in and the Ambika play together" };
                lines.push_back (l);
            }
            {
                ListLine l;
                l.name = "FOLLOW";
                l.note = "EDITS ON THE AMBIKA COME BACK (ITS MIDI OUT: CTRL)";
                const bool on = link.follows();
                l.choices = { { "OFF", ! on }, { "ON", on } };
                l.actions = { [this] { audioProcessor.setAmbikaFollow (false); dirty = true; repaint(); },
                              [this] { audioProcessor.setAmbikaFollow (true); dirty = true; repaint(); } };
                lines.push_back (l);
            }
            const int part = audioProcessor.editedPart();
            {
                ListLine l;
                l.name = "SEND";
                l.note = "THE PLUG-IN'S SOUNDS TO THE AMBIKA";
                l.choices = { { "ALL PARTS", false }, { "PART " + juce::String (part + 1), false } };
                l.actions = { [this] { audioProcessor.ambikaLink().sendAll(); dirty = true; repaint(); },
                              [this, part] { audioProcessor.ambikaLink().sendPart (part); dirty = true; repaint(); } };
                l.greyed = { ! open, ! open };
                lines.push_back (l);
            }
            {
                ListLine l;
                l.name = "GET";
                l.note = "THE AMBIKA'S SOUNDS INTO THE PLUG-IN";
                l.choices = { { "ALL PARTS", false }, { "PART " + juce::String (part + 1), false } };
                l.actions = { [this] { audioProcessor.ambikaLink().requestDump (-1); dirty = true; repaint(); },
                              [this, part] { audioProcessor.ambikaLink().requestDump (part); dirty = true; repaint(); } };
                l.greyed = { ! open, ! open };
                lines.push_back (l);
            }
        }
        lines.push_back ({});
        {
            ListLine l;
            l.name = "OPTIONS";
            l.note = "BACK TO THE OPTIONS";
            l.choices = { { "BACK", false } };
            l.actions = { [this] { optionsShowsLink = false; dirty = true; repaint(); } };
            lines.push_back (l);
        }
        listPage (gr, "AMBIKA LINK", lines, "options", 12);
    }

    void HardwarePanelView::optionsPage (juce::Graphics& gr)
    {
        if (optionsShowsLink)
        {
            ambikaLinkPage (gr);
            return;
        }
        std::vector<ListLine> lines;
        {
            ListLine l;
            l.group = "VIEW";
            lines.push_back (l);
        }
        {
            // Skins change the look only (Skin.h). NEXT steps through PANEL,
            // PIXEL and the user skins; RELOAD rereads the skin's files after
            // an edit; EXPORT copies the skin, every colour and picture, into
            // the skins folder (then shows the copy); FOLDER opens that folder.
            const auto next = skin::nextId (skinData->id);
            const auto nextName = skin::load (next)->name;
            ListLine l;
            l.name = "SKIN";
            l.note = "NOW: " + upper (skinData->name)
                     + (skinData->problems.isEmpty() ? juce::String()
                                                     : " - " + upper (skinData->problems[0])).substring (0, 40);
            l.choices = { { "NEXT", false }, { "RELOAD", false }, { "EXPORT", false }, { "FOLDER", false } };
            l.actions = { [this, next] { if (onSkinRequest) onSkinRequest (next); },
                          [this] { if (onSkinRequest) onSkinRequest (skinData->id); },
                          [this]
                          {
                              const auto copy = skin::exportCopy (*skinData);
                              if (copy.isNotEmpty() && onSkinRequest)
                                  onSkinRequest (copy);
                          },
                          [] { skin::openUserFolder(); } };
            l.choiceNotes = { "next skin: " + nextName,
                              "reread " + skinData->name + " from its files",
                              "copy " + skinData->name + " into the skins folder, ready to edit",
                              skin::userFolder().getFullPathName() };
            l.greyed = { false, skinData->builtIn(), false, false };
            lines.push_back (l);
        }
        {
            ListLine l;
            l.name = "SIZE";
            l.note = "WINDOW SCALE; OPENS AT THE LARGEST THAT FITS";
            const char* sizes[kNumSizes] = { "0.75X", "1X", "1.5X", "2X" };
            // 0.75x is only the automatic fallback when 1x does not fit the screen
            // (fitToScreen), so the row starts at 1x.
            for (int i = 1; i < kNumSizes; ++i)
            {
                const int s = kSizes[i];
                const bool fitsHere = fits (windowAt (s));
                l.choices.push_back ({ sizes[i], logicalQuarters == s });
                l.actions.push_back ([this, s, fitsHere] { if (fitsHere) setSizeQuarters (s); });
                l.choiceNotes.push_back (fitsHere ? juce::String() : juce::String ("too large for this screen"));
                l.inert.push_back (! fitsHere);
            }
            lines.push_back (l);
        }
        {
            ListLine l;
            l.name = "KNOB VALUES";
            l.note = "SHOW READOUTS BELOW THE KNOBS";
            const bool shown = audioProcessor.showKnobValues();
            // One switch each, the two sharing a row (as EXTRAS packs them).
            l.choices = { { shown ? "ON" : "OFF", shown } };
            l.toggle = true;
            l.packed = true;
            l.actions = { [this, shown] { audioProcessor.setShowKnobValues (! shown); dirty = true; repaint(); } };
            lines.push_back (l);
        }
        {
            ListLine l;
            l.name = "PART COLOUR";
            l.note = "DISPLAY AND PART KEYS IN EACH PART'S COLOUR";
            const bool on = audioProcessor.partColours();
            l.choices = { { on ? "ON" : "OFF", on } };
            l.toggle = true;
            l.packed = true;
            l.actions = { [this, on] { audioProcessor.setPartColours (! on); dirty = true; repaint(); } };
            lines.push_back (l);
        }
        lines.push_back ({});
        {
            ListLine l;
            l.group = "SOUND";
            lines.push_back (l);
        }
        {
            ListLine l;
            l.name = "OVERSAMPLING";
            l.note = "FILTER OVERSAMPLING, PER PROJECT";
            for (const int factor : { 2, 4 })
            {
                l.choices.push_back ({ juce::String (factor) + "X", audioProcessor.oversampling() == factor });
                l.actions.push_back ([this, factor] { audioProcessor.setOversampling (factor); dirty = true; repaint(); });
            }
            lines.push_back (l);
        }
        {
            ListLine l;
            l.name = "VOICES ON";
            l.note = "WHICH PARTS THE SIX VOICES PLAY";
            const int layout = audioProcessor.voiceLayout();
            const bool allowed = audioProcessor.extraOn (AdditionId::VoiceRouting);
            l.choices = { { "PART 1", layout == AmbikaAudioProcessor::kLayoutPart1 },
                          { "PARTS 1-2", layout == AmbikaAudioProcessor::kLayoutParts12 },
                          { "PARTS 1-6", layout == AmbikaAudioProcessor::kLayoutParts16 } };
            for (const int choice : { 0, 1, 2 })
                l.actions.push_back ([this, choice]
                {
                    if (choice != AmbikaAudioProcessor::kLayoutPart1 || audioProcessor.extraOn (AdditionId::VoiceRouting))
                        audioProcessor.setVoiceLayout (choice);
                    dirty = true; repaint();
                });
            l.greyed = { ! allowed, false, false };
            l.choiceNotes = { allowed ? "all six voices on part 1, every part on all channels" : "enable EXTRAS > VOICE LAYOUT first",
                              "voices 1, 3, 5 on part 1 and 2, 4, 6 on part 2, as the hardware starts",
                              "voice n on part n, part n on midi channel n: six parts, one voice each" };
            lines.push_back (l);
        }
        {
            // Two keys, not a choice (as the pixel theme's INIT popup): the
            // edited part, or every part with the voice routing, back to the
            // starting state. Each stores a version first, as the hardware INIT
            // (library.cc:376), so VERSIONS << brings it back.
            ListLine l;
            l.name = "INIT";
            l.note = "BACK TO THE STARTING PROGRAM";
            const int part = audioProcessor.editedPart();
            l.choices = { { "PART " + juce::String (part + 1), false }, { "ALL PARTS", false } };
            l.actions = { [this]
                          {
                              const int p = audioProcessor.editedPart();
                              audioProcessor.clipboard().snapshot (StorageClipboard::Object::Program, p);
                              audioProcessor.presets().initialise (p);
                              rescan(); dirty = true; repaint();
                          },
                          [this]
                          {
                              audioProcessor.clipboard().snapshot (StorageClipboard::Object::Multi, 0);
                              audioProcessor.presets().initialiseAll();
                              rescan(); dirty = true; repaint();
                          } };
            l.choiceNotes = { "the edited part: the starting program",
                              "every part, the voice routing and key ranges, the clock, the outputs and the extras default" };
            lines.push_back (l);
        }
        {
            ListLine l;
            l.name = "ALL CARDS";
            l.note = "EVERY VOICE NOW; ALSO NEW INSTANCES AND INIT ALL PARTS";
            for (int i = 0; i < page_model::kOfferedCards; ++i)
            {
                const int card = page_model::offeredCard (i);
                bool all = true;
                for (int v = 0; v < kNumVoices; ++v)
                    all = all && page_model::cardOf (storedCardOf (v)) == card;
                l.choices.push_back ({ voiceCardNames()[card].toUpperCase(), all });
                l.actions.push_back ([this, card] {
                    for (int v = 0; v < kNumVoices; ++v)
                        if (auto* p = parameter (voiceCardId (v)))
                        {
                            p->beginChangeGesture();
                            setCard (v, card);
                            p->endChangeGesture();
                        }
                    audioProcessor.setDefaultCard (storedCardOf (0));
                    dirty = true; repaint();
                });
            }
            lines.push_back (l);
        }
        {
            int smr4Cards = 0, twoPole = 0;
            for (int v = 0; v < kNumVoices; ++v)
                if (const int stored = storedCardOf (v); page_model::cardOf (stored) == page_model::kSmr4Card)
                {
                    ++smr4Cards;
                    twoPole += page_model::jumperOf (stored) ? 1 : 0;
                }
            ListLine l;
            l.name = "SMR4 JUMPER";
            l.note = "SETS EVERY SMR4 CARD NOW";
            l.description = page_model::kJumperNote;
            l.choices = { { "4-POLE", smr4Cards > 0 && twoPole == 0 }, { "2-POLE", smr4Cards > 0 && twoPole == smr4Cards } };
            for (const bool two : { false, true })
                l.actions.push_back ([this, two]
                {
                    for (int v = 0; v < kNumVoices; ++v) setJumper (v, two);
                    if (page_model::cardOf (audioProcessor.defaultCard()) == page_model::kSmr4Card)
                        audioProcessor.setDefaultCard (page_model::storedCard (page_model::kSmr4Card, two));
                    dirty = true; repaint();
                });
            l.choiceNotes = { "every smr4 card: 24 db/oct", "every smr4 card: 12 db/oct" };
            lines.push_back (l);
        }
        {
            // As the hardware, presets play through the cards fitted; LOAD
            // gives each program and multi its own saved cards instead.
            const bool load = audioProcessor.loadsPresetCards();
            ListLine l;
            l.name = "PRESET CARDS";
            l.note = "IGNORE: PRESETS PLAY THROUGH THE FITTED CARDS, AS THE HARDWARE";
            l.choices = { { "IGNORE", ! load }, { "LOAD", load } };
            l.actions = { [this] { audioProcessor.setLoadsPresetCards (false); dirty = true; repaint(); },
                          [this] { audioProcessor.setLoadsPresetCards (true); dirty = true; repaint(); } };
            l.choiceNotes = { "programs and multis keep the cards fitted now", "programs and multis load the cards saved with them" };
            lines.push_back (l);
        }
        lines.push_back ({});
        {
            // The heading shows where presets are read and saved.
            ListLine l;
            l.group = "FILES  " + upper (PresetManager::shortPath (audioProcessor.presetFolder(), 44));
            lines.push_back (l);
        }
        {
            // Two keys, not a choice (as the pixel theme's COLOURS): CHOOSE
            // opens the folder picker, DEFAULT goes back to the default
            // folder (does nothing while it is already the default).
            const bool isDefault = audioProcessor.presetFolderIsDefault();
            ListLine l;
            l.name = "PRESET FOLDER";
            l.note = "WHERE PRESETS ARE READ AND SAVED";
            l.choices = { { "CHOOSE", false }, { "DEFAULT", false } };
            l.actions = { [this] { choosePresetFolder(); },
                          [this, isDefault]
                          {
                              if (isDefault)
                                  return;
                              audioProcessor.setPresetFolder ({});
                              rescan();
                              dirty = true;
                              repaint();
                          } };
            l.choiceNotes = { "pick the folder presets are read from and saved in",
                              isDefault ? juce::String ("already the default folder")
                                        : "back to " + PresetManager::defaultDirectory().getFullPathName() };
            l.greyed = { false, isDefault };
            lines.push_back (l);
        }
        {
            ListLine l;
            l.name = "PROGRAM RX";
            l.note = "MIDI PROGRAM CHANGE RECEPTION, PER PROJECT";
            const bool on = audioProcessor.receivesPrograms();
            l.choices = { { "OFF", ! on }, { "ON", on } };
            l.actions = { [this] { audioProcessor.setReceivesPrograms (false); dirty = true; repaint(); },
                          [this] { audioProcessor.setReceivesPrograms (true); dirty = true; repaint(); } };
            lines.push_back (l);
        }
        {
            ListLine l;
            l.name = "IMPORT AS";
            l.note = "SOURCE FIRMWARE FOR HARDWARE FILES";
            const bool yam = audioProcessor.importsYam();
            l.choices = { { "STOCK", ! yam }, { "YAM", yam } };
            l.actions = { [this] { audioProcessor.setImportsYam (false); dirty = true; repaint(); },
                          [this] { audioProcessor.setImportsYam (true); dirty = true; repaint(); } };
            lines.push_back (l);
        }
        lines.push_back ({});
        {
            ListLine l;
            l.group = "INFO";
            lines.push_back (l);
        }
        {
            // Two keys, not a choice: the adapted Ambika manual and the credits.
            ListLine l;
            l.name = "SHAMBIKA";
            l.note = "HELP: THE MANUAL; ABOUT: CREDITS; LINK: A REAL AMBIKA";
            l.choices = { { "HELP", false }, { "ABOUT", false }, { "LINK", audioProcessor.ambikaLink().isOpen() } };
            l.actions = { [this] { showInfo (false); }, [this] { showInfo (true); },
                          [this] { optionsShowsLink = true; dirty = true; repaint(); } };
            l.choiceNotes = { "the Ambika manual, adapted to the plug-in (F1)", "credits and licences",
                              "AMBIKA LINK: edit a real Ambika from the plug-in" };
            lines.push_back (l);
        }
        listPage (gr, "OPTIONS", lines, "options", 12);
    }

    void HardwarePanelView::openPresetEdit()
    {
        if (librarySelected < 0 || librarySelected >= (int) library.size())
            return;

        const auto& info = library[(size_t) librarySelected];
        if (info.factory)
            return;

        presetEdit.begin (info);
        presetEditing = true;
        searchActive = false;
        listId = {};
        cursorArea = {};
        dirty = true;
        repaint();
    }

    void HardwarePanelView::applyPresetEdit()
    {
        juce::File target;
        if (! presetEdit.apply (audioProcessor.presets(), target))
            return;

        librarySelectionFile = target;
        presetEditing = false;
        libraryMessage = "PRESET UPDATED";
        rescan();
        dirty = true;
        repaint();
    }

    void HardwarePanelView::drawPresetEdit (juce::Graphics& gr)
    {
        controls.clear();
        libraryScrollArea = {};
        libraryScrollTrack = {};
        libraryScrollThumb = {};

        constexpr int px = 502, py = 154, w = 480, h = 192;

        fill (gr, kPlate, px, py, w, h);
        frame (gr, kGrey, px, py, w, h);
        fill (gr, stripInk ("OPTIONS"), px + 1, py + 1, w - 2, 15);
        text (gr, "EDIT PRESET", px + 8, py + 5, kLegend);

        const auto hit = [this] (
            int x, int y, int width, int height,
            const juce::String& label, std::function<void()> action)
        {
            Control c;
            c.area = sc (x, y, width, height);
            c.label = label;
            c.section = "preset edit";
            c.onClick = std::move (action);
            controls.push_back (std::move (c));
        };

        const auto field = [this, &gr, &hit] (
            int y, const juce::String& label, int index)
        {
            constexpr int fx = px + 88, fw = w - 98;
            const bool active = presetEdit.field == index;

            text (gr, label, px + 10, y + 6,
                  active ? kLegend : kGrey);

            fill (gr, kHeld, fx, y, fw, 20);
            frame (gr, active ? kLegend : kGrey, fx, y, fw, 20);

            text (gr, upper (presetEdit.shown (index, 60)),
                  fx + 6, y + 6, kLegend);

            hit (px + 6, y, w - 12, 20, label,
                 [this, index] { presetEdit.focus (index); });
        };

        field (py + 23, "NAME", 0);
        field (py + 48, "TAGS", 1);

        const auto& categories = PresetManager::standardTags();
        const auto selected = presetEdit.tags();

        for (int i = 0; i < categories.size() && i < 14; ++i)
        {
            const auto tag = categories[i];
            const int x = px + 10 + (i % 7) * 66;
            const int y = py + 74 + (i / 7) * 22;
            const bool on = selected.contains (tag, true);

            fill (gr, on ? kLegend : kBody, x, y, 62, 17);
            frame (gr, kGrey, x, y, 62, 17);
            text (gr, upper (tag), x + 31, y + 5,
                  on ? kPlate : kLegend, true);

            hit (x, y, 62, 17, tag,
                 [this, tag] { presetEdit.toggle (tag); });
        }

        field (py + 122, "AUTHOR", 2);

        if (presetEdit.error.isNotEmpty())
            text (gr, upper (presetEdit.error.substring (0, 70)),
                  px + 10, py + 149, kLegend);

        const auto action = [this, &gr, &hit] (
            int x, const juce::String& label, std::function<void()> cb)
        {
            constexpr int y = py + 166;
            fill (gr, kBody, x, y, 78, 18);
            frame (gr, kGrey, x, y, 78, 18);
            text (gr, label, x + 39, y + 6, kLegend, true);
            hit (x, y, 78, 18, label, std::move (cb));
        };

        action (px + w - 172, "CANCEL",
                [this] { presetEditing = false; });

        action (px + w - 88, "APPLY",
                [this] { applyPresetEdit(); });
    }

    void HardwarePanelView::libraryPage (juce::Graphics& gr)
    {
        // TAGS: ALL and the standard tags, two columns.
        const auto t = box (gr, { { "TAGS", 0 } }, 0, 4, 1, 3);
        const std::vector<Col> tc { { e1 (0) + 2, 118, false }, { e1 (2), 118, false } };
        const auto& tags = PresetManager::standardTags();
        // Each column as deep as its tags: no empty cell beside the last one (8 + 7 for ALL and 14 tags).
        const int tagCells = 1 + juce::jmin (14, tags.size());
        field (gr, t, { tc[0] }, t.top, juce::jmin (8, tagCells), -1, false);
        field (gr, t, { tc[1] }, t.top, juce::jmax (1, tagCells - 8), -1, false);
        fill (gr, kLit, tc[1].x, t.top, 1, juce::jmin (8, tagCells) * kLine);  // the rule between the columns
        for (int i = 0; i < 1 + juce::jmin (14, tags.size()); ++i)
        {
            const juce::String tag = i == 0 ? juce::String() : tags[i - 1];
            const bool on = libraryTag == tag;
            const auto& col = tc[(size_t) (i / 8)];
            const int ty = t.top + (i % 8) * kLine;
            cellText (gr, col, ty, i == 0 ? juce::String ("ALL") : upper (tag), isCursor (sc (col.x, ty, col.w, kLine)), kLegend, on);
            Control c;
            c.area = sc (col.x, ty, col.w, kLine);
            c.label = i == 0 ? juce::String ("all") : tag.toLowerCase();
            c.section = "tag";
            c.nav = true;
            c.onClick = [this, tag] { libraryTag = libraryTag == tag ? juce::String() : tag; libraryTop = 0; rescan(); dirty = true; repaint(); };
            controls.push_back (c);
        }
        // Origin is independent of the sound-category filter.
        for (int o = 0; o < 4; ++o)
        {
            const Col cell { e1 (0) + 2 + 58 * o, 57, false };
            const int y = t.top + 8 * kLine;
            cellText (gr, cell, y, preset_sort::originLabel (o),
                      isCursor (sc (cell.x, y, cell.w, kLine)),
                      kLegend, libraryOrigin == o);
            Control c;
            c.area = sc (cell.x, y, cell.w, kLine);
            c.label = juce::String ("origin ") + preset_sort::originLabel (o);
            c.section = "library";
            c.nav = true;
            c.onClick = [this, o]
            {
                libraryOrigin = o;
                libraryTop = 0;
                searchActive = false;
                rescan();
                dirty = true;
                repaint();
            };
            controls.push_back (c);
        }

        // SEARCH: names, tags and authors, under the tags; click, type, Return or Escape (UA-034).
        {
            const int sy = t.top + 9 * kLine;
            const Col label { e1 (0) + 2, 58, false }, value { e1 (1), 176, false };  // ends 1 px inside the frame
            text (gr, "SEARCH", label.x + 6, sy + 8, kLegend);
            const auto shown = librarySearch.isEmpty() && ! searchActive ? juce::String ("NAME TAG AUTHOR")
                                                                          : upper (librarySearch) + (searchActive ? "_" : "");
            fill (gr, searchActive ? kHeld : kBody, value.x, sy + 2, value.w, kLine - 4);
            cellText (gr, value, sy, shown, isCursor (sc (value.x, sy, value.w, kLine)),
                      librarySearch.isEmpty() && ! searchActive ? kGrey : kLegend, searchActive);
            Control c;
            c.area = sc (label.x, sy, value.x + value.w - label.x, kLine);
            c.label = "search";
            c.section = "library";
            c.nav = true;
            c.note = "type part of a name, tag or author; return or escape ends";
            c.onClick = [this] { searchActive = ! searchActive; dirty = true; repaint(); };
            controls.push_back (c);
        }
        // Object filter. The column headings retain all six sort orders.
        for (int o = 0; o < 5; ++o)
        {
            const int sy = t.top + 10 * kLine;
            const Col cell { e1 (0) + 2 + o * 46, 46, false };
            cellText (gr, cell, sy, preset_sort::filterLabel (o), isCursor (sc (cell.x, sy, cell.w, kLine)),
                      kLegend, libraryType == o);
            Control c;
            c.area = sc (cell.x, sy, cell.w, kLine);
            c.label = juce::String ("type ") + preset_sort::filterLabel (o);
            c.section = "library";
            c.nav = true;
            c.onClick = [this, o] { libraryType = o; libraryTop = 0; searchActive = false; rescan(); dirty = true; repaint(); };
            controls.push_back (c);
        }
        if (libraryMessage.isNotEmpty())
            text (gr, page_model::fitValue (libraryMessage, 38), t.x + 6, t.top + 11 * kLine + 8, kLegend);
        else
            text (gr, juce::String (library.size()) + (library.size() == 1 ? " PRESET" : " PRESETS"),
                  t.x + 6, t.top + 11 * kLine + 8, kGrey);

        // The list: number, name, tags and where it lives.
        // Headings PRESET, TAGS and FILE sort the list (same setting as the SORT
        // keys); the active heading is inverted, PRESET carrying its direction.
        const auto order = preset_sort::orderFromInt (audioProcessor.presetSortOrder());
        const juce::String presetHead = order == preset_sort::Order::NameZA ? "PRESET Z-A"
                                      : order == preset_sort::Order::NameAZ ? "PRESET A-Z" : "PRESET";
        const juce::String authorHead =
            order == preset_sort::Order::AuthorAZ ? "AUTHOR A-Z" :
            order == preset_sort::Order::AuthorZA ? "AUTHOR Z-A" : "AUTHOR";

        const auto b = box (gr, { { "#", 4 } }, 4, 9, 1, 3);
        const std::vector<Col> lc {
            { e1 (4) + 2, 40, true },
            { e1 (4) + 42, 144, false },
            { e1 (4) + 186, 162, false },
            { e1 (4) + 348, 132, false },
            { e1 (12), 44, false }
        };
        std::vector<Control> libraryHeaderControls;
        {
            const auto active = preset_sort::columnOf (order);
            const std::pair<preset_sort::Column, std::pair<juce::String, int>> heads[] {
                { preset_sort::Column::Name, { presetHead, 1 } },
                { preset_sort::Column::Author, { authorHead, 2 } },
                { preset_sort::Column::Tags, { "TAGS", 3 } },
                { preset_sort::Column::File, { "TYPE", 4 } } };
            for (const auto& [column, head] : heads)
            {
                const auto& col = lc[(size_t) head.second];
                const int hx = col.x + 2, tx = hx + 6;
                if (column == active)
                {
                    fill (gr, kLegend, tx - 4, b.y + 1, width1 (head.first) + 8, 13);
                    text (gr, head.first, tx, b.y + 4, kPlate);
                }
                else
                    text (gr, head.first, tx, b.y + 5, kLegend);
                Control c;
                c.area = sc (hx, b.y + 1, col.w - 2, 15);
                c.label = "sort by " + head.first.toLowerCase();
                c.section = "library";
                c.nav = true;
                c.note = column == preset_sort::Column::Name ? "sort by name; click again to reverse"
                                                              : "sort the list by this column";
                c.onClick = [this, column = column]
                {
                    const auto now = preset_sort::orderFromInt (audioProcessor.presetSortOrder());
                    audioProcessor.setPresetSortOrder ((int) preset_sort::headerClick (now, column));
                    libraryTop = 0;
                    cursorArea = {};
                    searchActive = false;
                    rescan();
                    dirty = true;
                    repaint();
                };
                libraryHeaderControls.push_back (c);
            }
        }
        field (gr, b, lc, b.top, 14, librarySelected >= libraryTop && librarySelected < libraryTop + 14 ? librarySelected - libraryTop : -1, false);
        for (int i = 0; i < 14; ++i)
        {
            const int index = libraryTop + i;
            if (index >= (int) library.size())
                break;
            const auto& info = library[(size_t) index];
            const int ty = b.top + i * kLine;

            // The preset loaded in the edited part: a dot at the start of its row
            // and its number lit (UA-020).
            const bool loaded = preset_sort::isCurrent (audioProcessor.presets(), audioProcessor.editedPart(), info);
            if (loaded)
                fill (gr, 9, lc[0].x + 2, ty + kLine / 2 - 2, 4, 4);
            cellText (gr, lc[0], ty, juce::String (index + 1) + (loaded && preset_sort::currentModified (audioProcessor.presets(), audioProcessor.editedPart(), info.objectType) ? "*" : ""), false, loaded ? kLegend : kGrey);
            const auto slotLabel = audioProcessor.presets().midiSlotLabelForFile (info.file);
            const auto displayedName = slotLabel.isEmpty() ? info.name
                : slotLabel.getLastCharacters (5).removeCharacters (" ") + " " + info.name;
            cellText (gr, lc[1], ty, upper (displayedName), false, kLegend);
            cellText (gr, lc[2], ty, upper (info.author), false, kLibrarySecondary);
            cellText (gr, lc[3], ty, upper (info.tags.joinIntoString (" ")), false, kGrey);
            cellText (gr, lc[4], ty, preset_sort::typeLabel (preset_sort::typeOf (info)), false, kGrey);
            Control c;
            c.area = sc (lc[0].x, ty, lc[4].x + lc[4].w - lc[0].x, kLine);
            c.label = info.name;
            c.section = "library";
            c.nav = true;
            c.note = juce::String (preset_sort::fullTypeLabel (info.objectType)) + " / " + preset_sort::provenanceLabel (info)
                + (slotLabel.isEmpty() ? juce::String() : " / " + slotLabel) + ": double-click to load";
            c.description = "Selects this preset without loading it.";
            c.presetRow = index;
            c.onClick = [this, index] { selectLibraryRow (index); };
            controls.push_back (c);
        }

        const int maxTop = juce::jmax (0, (int) library.size() - 14);
        const int trackX = b.x + b.w - 12, trackW = 8, trackH = 14 * kLine;
        libraryScrollArea = sc (lc[0].x, b.top, trackX + trackW - lc[0].x, trackH);
        if (maxTop > 0)
        {
            const int thumbH = juce::jmax (20, trackH * 14 / (int) library.size());
            const int thumbTravel = trackH - thumbH;
            const int thumbY = b.top + (maxTop > 0 ? juce::roundToInt ((float) thumbTravel * libraryTop / maxTop) : 0);
            fill (gr, kField, trackX, b.top, trackW, trackH);
            fill (gr, kGrey, trackX, thumbY, trackW, thumbH);
            libraryScrollTrack = sc (trackX, b.top, trackW, trackH);
            libraryScrollThumb = sc (trackX, thumbY, trackW, thumbH);
        }

        // ACTIONS and VERSIONS share rows 1-3: five key rows on the half-row
        // pitch (60), each box 13 px from its strip to its first key and from
        // its last plate to its border (a VERSIONS box of one grid row cut
        // its second row of plates off).
        constexpr int actionsY = 24 + 120 + 2, actionsH = 205, versionsY = actionsY + actionsH + 4;
        constexpr int versionsH = 24 + 120 * 4 - 2 - versionsY;
        boxSpan (gr, { { "ACTIONS", 13 } }, 13, 3, actionsY, actionsH);
        const auto ay = [this] (int r) { return g.q (actionsY + 30 + 60 * r); };
        key (gr, g.CX (13), ay (0), "LOAD", false, Led::None, [this]
        {
            loadLibrarySelection();
        }, "library");
        key (gr, g.CX (14), ay (0), "TO PART", false, Led::None,
             [this] { loadAmbikaFile(); }, "library", "load an Ambika object directly (MULTI loads all parts)");
        key (gr, g.CX (15), ay (0), "FOLDER", false, Led::None,
             [this] { auto& p = audioProcessor.presets(); p.prepareDirectory(); p.getDirectory().revealToUser(); }, "library");
        key (gr, g.CX (13), ay (1), "INIT", false, Led::None,
             [this]
             {
                 // As the hardware INIT (library.cc:376): the program is stored as a version first.
                 audioProcessor.clipboard().snapshot (StorageClipboard::Object::Program, audioProcessor.editedPart());
                 audioProcessor.presets().initialise (audioProcessor.editedPart());
             }, "library",
             "init: the default patch in the edited part");
        key (gr, g.CX (14), ay (1), "RESCAN", false, Led::None, [this] { rescan(); libraryMessage = {}; dirty = true; repaint(); },
             "library", "rescan: re-reads the preset folder");
        const bool selected = librarySelected >= 0 && librarySelected < (int) library.size();
        const bool writable = selected && ! library[(size_t) librarySelected].factory;
        key (gr, g.CX (15), ay (1), "EDIT", false, Led::None, [this, writable]
        {
            if (writable)
            {
                openPresetEdit();
            }
            else
                libraryMessage = librarySelected < 0 ? "SELECT A PRESET FIRST" : "ROM PRESETS ARE READ ONLY";
            dirty = true;
            repaint();
        }, "library", "edit: name, sound tags and author", writable);
        key (gr, g.CX (13), ay (2), "DELETE", deleteArmed >= 0 && deleteArmed == librarySelected, Led::None,
             [this] { deleteSelected(); dirty = true; repaint(); }, "library",
             "delete: press twice; the file goes to the trash", writable);
        key (gr, g.CX (14), ay (2), "IMPORT", false, Led::None, [this] { importFiles(); }, "library",
             "import: adds Ambika files to the library");
        key (gr, g.CX (15), ay (2), "SAVE AS", false, Led::None, [this] { openSaveAs (SaveMode::Part); }, "library",
             "save: choose PATCH, SEQUENCE, PROGRAM or MULTI");

        // VERSIONS: the hardware's copy | swap | paste / << | >> | keep
        // (version_manager.cc:56-108), two rows on the half-row pitch, on the
        // object of the TYPE filter of the edited part (ALL: the object last
        // stored as a version, else PROGRAM).
        boxSpan (gr, { { "VERSIONS", 13 } }, 13, 3, versionsY, versionsH);
        for (int a = 0; a < StorageClipboard::kNumActions; ++a)
        {
            const auto action = (StorageClipboard::Action) a;
            key (gr, g.CX (13 + a % 3), g.q (versionsY + 30 + 60 * (a / 3)), StorageClipboard::keyLabel (action), false, Led::None,
                 [this, action]
                 {
                     const auto object = audioProcessor.clipboard().objectFor (libraryType, audioProcessor.editedPart(), action);
                     libraryMessage = audioProcessor.clipboard().perform (action, object, audioProcessor.editedPart());
                     dirty = true;
                     repaint();
                 },
                 "library", StorageClipboard::keyNote (action));
        }

        // Header hits take priority over adjacent panel controls.
        controls.insert (controls.end(), libraryHeaderControls.begin(),
                         libraryHeaderControls.end());
    }

    void HardwarePanelView::listPage (juce::Graphics& gr, const juce::String& title, const std::vector<ListLine>& allLines,
                                      const juce::String& sectionName, int anchorColumn)
    {
        // A compact panel opened from its own key (M89 / M96-M98): the label
        // column as wide as the longest label, every button the same width,
        // the help one line in the foot for the line under the mouse (else the
        // line touched last). Both SETUP popups open below the upper-right
        // frame, with their right edges aligned to it and their choice
        // buttons right-aligned. A click outside, Escape or the
        // key again closes it. Everything keeps the one inset (M95).
        constexpr int in = layout::kInset;
        std::vector<ListLine> lines;
        for (const auto& l : allLines)
            if (l.group.isNotEmpty() || l.name.isNotEmpty())
                lines.push_back (l);
        int nameW = 0, buttonW = 48, maxButtons = 1;
        for (const auto& l : lines)
        {
            if (l.name.isEmpty())
                continue;
            nameW = juce::jmax (nameW, width1 (l.name));
            maxButtons = juce::jmax (maxButtons, l.toggle ? 1 : (int) l.choices.size());
            for (const auto& choice : l.choices)
                buttonW = juce::jmax (buttonW, width1 (choice.first) + 4 * in);
        }
        const int nameX = 2 * in, buttonsX = nameX + nameW + 3 * in;
        const int buttonsW = maxButtons * buttonW + (maxButtons - 1) * in;
        const int needed = juce::jmax (buttonsX + buttonsW + 2 * in, width1 (title) + 4 * in);
        const int columns = juce::jlimit (1, 16, (needed + 4 + 59) / 60);
        const int pw = 60 * columns - 4;
        const int x0 = e1 (16) - 2 - pw;
        const bool flipped = true;
        // Rows: one line each, except packed toggles, two to a row. The first
        // one's name sits in the label column and its key under the row above's
        // 2nd key; the second one's name under the 3rd key, its key under the 4th.
        std::vector<std::vector<size_t>> rows;
        for (size_t i = 0; i < lines.size(); ++i)
        {
            const bool packed = lines[i].packed && lines[i].toggle;
            if (packed && ! rows.empty() && rows.back().size() == 1 && lines[rows.back()[0]].packed)
                rows.back().push_back (i);
            else
                rows.push_back ({ i });
        }
        const int half = (maxButtons + 1) / 2;
        const int n = juce::jmin (17, (int) rows.size());
        // Anchored below SETUP. The popup does not cover either opener.
        // The existing right-aligned internal row layout is retained.
        const int keyLedTop = 102 - 16;
        const int h = 17 + (n + 1) * kLine + 1;
        const int y0 = 146;

        // The hint in the foot: the line under the mouse, else the line touched
        // last, else the first line's note.
        juce::String footNote;
        for (const auto& l : lines)
            if (l.name.isNotEmpty() && footNote.isEmpty())
                footNote = l.note;
        for (const auto& l : lines)
            if (l.name.isNotEmpty() && focusSection == sectionName + " " + l.name.toLowerCase() && focusNote.isNotEmpty())
                footNote = focusNote;
        if (hoverNote.isNotEmpty() && hoverSection.startsWith (sectionName))
            footNote = hoverNote;

        frame (gr, kOutline, x0 - 1, y0 - 1, pw + 2, h + 2);
        fill (gr, kHeld, x0, y0, pw, h);
        frame (gr, kLegend, x0, y0, pw, h);
        fill (gr, kLit, x0 + 1, y0 + 1, pw - 2, 15);
        text (gr, title, x0 + 2 * in, y0 + 5, kLegend);
        const int tx = 854 + 80 * (anchorColumn - 12) - 24;
        {
            Control c;  // the panel itself swallows clicks
            c.area = sc (x0, y0, pw, h);
            c.section = sectionName;
            c.onClick = [] {};
            controls.push_back (c);
        }
        const int top = y0 + 17;
        record (LayoutItem::popup, sectionName, sectionName, sc (x0, y0, pw, h),
                flipped ? sc (x0 + nameX - in, top + kLine, pw - 2 * nameX + 2 * in, n * kLine)
                        : sc (x0 + nameX - in, top + kLine, buttonsX + buttonsW + in - (nameX - in), n * kLine),
                sc (tx, keyLedTop, 48, 49));
        for (int i = 1; i <= n; ++i)
            fill (gr, kLit, x0 + 1, top + i * kLine, pw - 2, 1);
        {
            const auto hint = page_model::fitValue (upper (footNote), (pw - 2 * nameX + 1) / 6);
            text (gr, hint, x0 + nameX, top + 9, kGrey);
            record (LayoutItem::text, sectionName + "-hint", hint, sc (x0 + 1, top, pw - 2, kLine),
                    sc (x0 + nameX, top + 9, width1 (hint), 7), {}, false);
        }
        const int rowStart = flipped ? x0 + pw - 2 * in - buttonsW : x0 + buttonsX;
        for (int i = 0; i < n; ++i)
        for (size_t slot = 0; slot < rows[(size_t) i].size(); ++slot)
        {
            const auto& l = lines[rows[(size_t) i][slot]];
            const int ty = top + (i + 1) * kLine;
            const bool packed = l.packed && l.toggle;
            const int lx = packed && slot == 1 ? rowStart + half * (buttonW + in) - x0 : nameX;  // the name, from x0
            const int lw = packed && slot == 1 ? width1 (l.name) : nameW;
            if (l.group.isNotEmpty())
            {
                fill (gr, kField, x0 + 1, ty + 5, pw - 2, kLine - 9);  // inset: clear of the button rows
                text (gr, page_model::fitValue (l.group, (pw - 2 * nameX + 1) / 6), x0 + nameX, ty + 9, kGrey);
                continue;
            }
            text (gr, l.name, x0 + lx, ty + 9, l.dim ? kGrey : kLegend);
            record (LayoutItem::text, sectionName + "-names", l.name,
                    packed && slot == 1 ? sc (x0 + lx, ty, buttonW, kLine) : sc (x0 + 1, ty, buttonsX - in, kLine),
                    sc (x0 + lx, ty + 9, width1 (l.name), 7), {}, false);
            const auto lineSection = sectionName + " " + l.name.toLowerCase();
            {
                Control nc;  // the name: a click shows its note in the foot
                nc.area = sc (x0 + lx - 2, ty + 2, lw + 4, 20);
                nc.label = l.name.toLowerCase();
                nc.section = lineSection;
                nc.note = l.note;
                nc.description = l.description;
                nc.onClick = [this] { dirty = true; repaint(); };
                controls.push_back (nc);
            }
            const int rowButtons = l.toggle ? 1 : (int) l.choices.size();
            // Every choice row fills the same block, so all rows share both edges.
            const bool stretch = ! packed && ! l.toggle && rowButtons > 0;
            const int rowW = stretch ? buttonsW : rowButtons * buttonW + (rowButtons - 1) * in;
            int x = packed ? rowStart + ((int) slot * half + half - 1) * (buttonW + in)
                  : flipped ? x0 + pw - 2 * in - rowW : x0 + buttonsX;
            const int rowLeft = x;
            for (size_t c = 0; c < l.choices.size(); ++c)
            {
                const auto& [label, on] = l.choices[c];
                const bool inert = c < l.inert.size() && l.inert[c];
                const bool greyed = c < l.greyed.size() && l.greyed[c];
                const int w = stretch ? rowLeft + (rowW + in) * ((int) c + 1) / rowButtons - in - x : buttonW;
                const bool filled = on && ! l.toggle;
                fill (gr, filled ? kLegend : kBody, x, ty + 4, w, 16);
                if (! filled)
                    frame (gr, kLit, x, ty + 4, w, 16);
                if (l.toggle)
                {
                    // One switch per line: its LED says on; the white outline is
                    // only ever the cursor (M97).
                    gr.drawImageAt (sprite (on ? Led::On : Led::Off), g.q (x + 2 * in), g.q (ty + 8));
                    record (LayoutItem::led, sectionName + "-leds", l.name, { g.q (x + 2 * in), g.q (ty + 8), g.LD, g.LD }, {}, {}, false);
                    text (gr, on ? "ON" : "OFF", x + w / 2 + in, ty + 9, on && ! l.dim ? kLegend : kGrey, true);
                }
                else
                    text (gr, label, x + w / 2, ty + 9, on ? kPlate : (inert || greyed || l.dim) ? kGrey : kLegend, true);
                if (inert)
                    strike (gr, x + in, ty + 11, w - 2 * in, kGrey);  // a size too large: struck through
                record (LayoutItem::button, sectionName + "-buttons", lineSection + " " + label.toLowerCase(),
                        sc (x, ty + 4, w, 16), {}, {}, false);
                Control ctl;
                ctl.area = sc (x, ty + 2, w, 20);
                if (isCursor (ctl.area))
                    frame (gr, kLegend, x - 1, ty + 3, w + 2, 18);
                ctl.label = l.toggle ? l.name.toLowerCase() : label.toLowerCase();
                ctl.section = lineSection;
                ctl.note = c < l.choiceNotes.size() && l.choiceNotes[c].isNotEmpty() ? l.choiceNotes[c] : l.note.toLowerCase();
                ctl.description = l.description;
                ctl.nav = true;
                if (l.toggle)
                    ctl.fixedValue = on ? "on" : "off";
                if (c < l.actions.size())
                {
                    auto action = l.actions[c];
                    ctl.onClick = [this, action] { if (action) action(); dirty = true; repaint(); };
                }
                controls.push_back (ctl);
                x += w + in;
            }
        }
    }

    float HardwarePanelView::sharpTextScaleFor (float s)
    {
        return s > 1.01f && std::abs (s - std::round (s)) > 0.01f ? s : 0.0f;
    }

    void HardwarePanelView::drawDeviceText (juce::Graphics& device, float s)
    {
        const juce::Image::BitmapData with (textProbe, juce::Image::BitmapData::readOnly);
        const juce::Image::BitmapData without (canvas, juce::Image::BitmapData::readOnly);
        // One glyph dot in device pixels, and one stroke width for every label.
        const float dot = g.big ? s * 1.5f : s;
        const auto dev = [] (float v) { return (int) std::floor (v + 0.5f); };
        const int stroke = juce::jmax (1, dev (dot));
        for (const auto& run : textRuns)
        {
            juce::RectangleList<int> dots;
            auto* list = &dots;
            for (int k = 0; k < run.s.length(); ++k)
            {
                const auto c = run.s[k];
                auto rows = char_lcd::glyph (c == '\\' ? (uint8_t) 6 : (uint8_t) juce::jlimit (0, 255, (int) c));
            if (skinData->font != nullptr && c >= 0 && c < 128)  // a skin's lettering
                for (size_t r = 0; r < 7; ++r)
                    rows[r] = skinData->font->rows[(size_t) c][r];
                const int gx = run.x + k * g.FA;
                // A dot shows where drawing the text changed the canvas: text
                // under a pop-up or a cursor frame stays hidden.
                bool shown[7][5] {};
                int cy = run.y;
                for (int r = 0; r < 7; ++r)
                {
                    int cx = gx;
                    for (int n = 0; n < 5; ++n)
                    {
                        if (((rows[(size_t) r] >> n) & 1) && cx >= 0 && cy >= 0 && cx < canvas.getWidth() && cy < canvas.getHeight())
                            shown[r][n] = with.getPixelColour (cx, cy) != without.getPixelColour (cx, cy);
                        cx += g.big ? kWideCols[n] : 1;
                    }
                    cy += g.big ? kWideRows[r] : 1;
                }
                const int ox = dev ((float) gx * s), oy = dev ((float) run.y * s);
                for (int r = 0; r < 7; ++r)
                    for (int n = 0; n < 5; ++n)
                    {
                        if (! shown[r][n]) continue;
                        const int x0 = ox + dev ((float) n * dot), y0 = oy + dev ((float) r * dot);
                        list->addWithoutMerging ({ x0, y0, stroke, stroke });
                        // Join a dot to its right and lower neighbours, so strokes stay unbroken.
                        if (n < 4 && shown[r][n + 1])
                            list->addWithoutMerging ({ x0, y0, ox + dev ((float) (n + 1) * dot) - x0, stroke });
                        if (r < 6 && shown[r + 1][n])
                            list->addWithoutMerging ({ x0, y0, stroke, oy + dev ((float) (r + 1) * dot) - y0 });
                    }
            }
            device.setColour (run.colour);
            device.fillRectList (dots);
        }
    }

    void HardwarePanelView::buildDeviceFrame (float s)
    {
        // Nearest neighbour, as the host would stretch it, then the text on top.
        const auto& source = scaledCanvas.isValid() ? scaledCanvas : canvas;
        const float r = s * (float) canvas.getWidth() / (float) source.getWidth();  // device px per source px
        const int w = (int) std::ceil ((float) source.getWidth() * r - 0.001f), h = (int) std::ceil ((float) source.getHeight() * r - 0.001f);
        if (deviceFrame.getWidth() != w || deviceFrame.getHeight() != h)
            deviceFrame = juce::Image (juce::Image::ARGB, w, h, false, juce::SoftwareImageType());
        {
            const juce::Image::BitmapData from (source, juce::Image::BitmapData::readOnly);
            juce::Image::BitmapData to (deviceFrame, juce::Image::BitmapData::writeOnly);
            std::vector<int> columns ((size_t) w);
            for (int x = 0; x < w; ++x)
                columns[(size_t) x] = juce::jmin (source.getWidth() - 1, (int) (((float) x + 0.5f) / r));
            for (int y = 0; y < h; ++y)
            {
                const auto* in = reinterpret_cast<const juce::uint32*> (from.getLinePointer (juce::jmin (source.getHeight() - 1, (int) (((float) y + 0.5f) / r))));
                auto* out = reinterpret_cast<juce::uint32*> (to.getLinePointer (y));
                for (int x = 0; x < w; ++x)
                    out[x] = in[columns[(size_t) x]];
            }
        }
        juce::Graphics device (deviceFrame);
        drawDeviceText (device, s);
    }


    void HardwarePanelView::refresh()
    {
        const float sharp = remap ? 0.0f : sharpTextScaleFor (devicePerCanvas);
        if (! dirty && ! canvas.isNull() && dpi::near (sharp, sharpTextScale))
            return;
        if (sharp > 0.0f)
        {
            // First the canvas as it always is, kept only to see which text pixels show.
            if (textProbe.getBounds() != canvas.getBounds())
                textProbe = juce::Image (juce::Image::ARGB, canvas.getWidth(), canvas.getHeight(), false, juce::SoftwareImageType());
            std::swap (canvas, textProbe);
            render();
            std::swap (canvas, textProbe);
        }
        textRuns.clear();
        deferText = sharp > 0.0f;
        render();
        deferText = false;
        sharpTextScale = sharp;
        if (sharp <= 0.0f)
        {
            deviceFrame = {};
            textProbe = {};
        }
        if (quarters == 8)
            doubleInto (canvas, scaledCanvas);
        else if (quarters == 3)
            halveInto (canvas, scaledCanvas);
        else
            scaledCanvas = {};
        if (sharp > 0.0f)
            buildDeviceFrame (sharp);
    }

    void HardwarePanelView::paint (juce::Graphics& gr)
    {
        gr.setImageResamplingQuality (juce::Graphics::lowResamplingQuality);
        const float device = gr.getInternalContext().getPhysicalPixelScaleFactor();
        deviceScale = device > 0.0f ? device : 1.0f;
        devicePerCanvas = deviceScale * (quarters == 8 ? 2.0f : quarters == 3 ? 0.5f : 1.0f);
        refresh();
        if (sharpTextScale > 0.0f && deviceFrame.isValid())
        {
            // Already at device size: drawn one to one.
            juce::Graphics::ScopedSaveState state (gr);
            gr.addTransform (juce::AffineTransform::scale (1.0f / deviceScale));
            gr.drawImageAt (deviceFrame, 0, 0);
            return;
        }
        gr.drawImageAt (scaledCanvas.isValid() ? scaledCanvas : canvas, 0, 0);
    }

    int HardwarePanelView::countAccessible (juce::AccessibilityRole role) const
    {
        int n = 0;
        for (const auto& proxy : proxies)
            if (auto handler = static_cast<HardwareControlProxy&> (*proxy).createAccessibilityHandler())
                n += handler->getRole() == role ? 1 : 0;
        return n;
    }

    bool HardwarePanelView::setAccessibleValue (const juce::String& title, double value)
    {
        for (const auto& proxy : proxies)
            if (proxy->getTitle() == title)
                if (auto handler = static_cast<HardwareControlProxy&> (*proxy).createAccessibilityHandler())
                {
                    auto* v = handler->getValueInterface();
                    if (v == nullptr || v->isReadOnly())
                        return false;
                    v->setValue (value);
                    return true;
                }
        return false;
    }

    juce::Image HardwarePanelView::renderImage()
    {
        render();
        dirty = dirty || sharpTextScale > 0.0f;  // the canvas now has its text again
        if (quarters != 8 && quarters != 3)
            return canvas.createCopy();
        juce::Image out;
        if (quarters == 8)
            doubleInto (canvas, out);
        else
            halveInto (canvas, out);
        return out;
    }

    //==========================================================================
    // Mouse and keys

    juce::Point<int> HardwarePanelView::toBase (juce::Point<int> p) const
    {
        p = quarters == 8 ? juce::Point<int> (p.x / 2, p.y / 2) : quarters == 3 ? p * 2 : p;
        return remap ? fromWindow (p) : p;
    }

    const HardwarePanelView::Control* HardwarePanelView::controlAt (juce::Point<int> base) const
    {
        for (auto it = controls.rbegin(); it != controls.rend(); ++it)
            if (it->area.contains (base))
                return &*it;
        return nullptr;
    }
    void HardwarePanelView::touch (const Control& c)
    {
        // A key has no value: never show the last knob's value beside its name.
        focused = c.param;
        focusLabel = c.label;
        focusSection = c.section;
        const bool presetNavigation = c.section == "program"
            && (c.label == "PREV" || c.label == "NEXT");
        focusNote = presetNavigation ? juce::String() : c.note;
        focusFixed = c.fixedText ? c.fixedValue : juce::String();
        focusLocked = c.fixedText && c.param != nullptr;
        focusStep = c.onStep;
        focusValueOf = c.valueOf;
        if (focusValueOf)
            focusFixed = focusValueOf();
        if (c.nav && ! c.keyFace)
            cursorArea = c.area;  // a key clicked leaves no outline (M77): its LED shows it
        else if (c.keyFace)
            cursorArea = {};
        if (saving)
            for (int i = 0; i < 16; ++i)
                if (saveCell (i) == c.area)
                {
                    saveCursor = i; saveMetaField = 0;
                }
        if (c.section.startsWith ("slot "))
            modSlot = juce::jlimit (1, 14, c.section.getTrailingIntValue());
        touchTime = juce::jmax (1u, juce::Time::getMillisecondCounter());
        dirty = true;
        repaint();
    }

    void HardwarePanelView::setNormalised (juce::RangedAudioParameter* p, float v)
    {
        if (p == nullptr)
            return;
        v = juce::jlimit (0.0f, 1.0f, v);
        // A control the hardware lacks is locked while its EXTRA is off,
        // whichever way it is reached (DATA, wheel, keys) (UA-018).
        if (const auto addition = controlAddition (p); addition && ! audioProcessor.extraOn (*addition))
            return;
        // The added values stay out of reach while their EXTRA is off; a
        // value already there can still be turned back.
        if (const int hardwareMax = hardwareMaxIndex (audioProcessor, p); hardwareMax >= 0)
        {
            const int now = juce::roundToInt (p->convertFrom0to1 (p->getValue()));
            const int last = page_model::isOscillatorShape (engineIdOf (p)) ? hardwareMax : juce::jmax (hardwareMax, now);
            v = juce::jmin (v, p->convertTo0to1 ((float) last));
        }
        if (p->getValue() != v)
            p->setValueNotifyingHost (v);
    }

    int HardwarePanelView::steppedValues (const juce::RangedAudioParameter* p)
    {
        if (auto* choice = dynamic_cast<const juce::AudioParameterChoice*> (p))
            return page_model::isSteppedKnob (p->paramID, choice->choices.size(), true) ? choice->choices.size() : 0;
        if (dynamic_cast<const juce::AudioParameterBool*> (p) != nullptr)
            return 2;
        if (auto* integer = dynamic_cast<const juce::AudioParameterInt*> (p))
        {
            const int values = integer->getRange().getLength() + 1;
            return page_model::isSteppedKnob (p->paramID, values, false) ? values : 0;
        }
        return 0;
    }

    void HardwarePanelView::stepParameter (juce::RangedAudioParameter* p, int delta)
    {
        if (p == nullptr || delta == 0)
            return;
        if (isSyncRate (p))
        {
            setIndex (p, inMode (p, indexOf (p) + delta));  // DATA and + / - stay inside the SYNC mode (M91)
            return;
        }
        const auto& range = p->getNormalisableRange();
        const float step = range.interval > 0.0f ? range.interval : (range.end - range.start) / 100.0f;
        const float now = page_model::isOscillatorShape (engineIdOf (p)) ? (float) indexOf (p) : p->convertFrom0to1 (p->getValue());
        p->beginChangeGesture();
        setNormalised (p, p->convertTo0to1 (range.snapToLegalValue (juce::jlimit (range.start, range.end, now + (float) delta * step))));
        p->endChangeGesture();
    }

    // M91: an LFO rate is one value, its low range the synced note lengths
    // (0-14), its upper range a free speed. The SYNC key shows which range it is
    // in (derived from the value, nothing new in the patch); the knob, wheel and
    // DATA stay inside that range, and the last value of each range is kept.
    bool HardwarePanelView::isSyncRate (const juce::RangedAudioParameter* p) const
    {
        return p != nullptr && knob_feel::kindOf (engineIdOf (p), valueCount (p)) == knob_feel::Kind::LfoRate;
    }

    std::pair<int, int> HardwarePanelView::modeRange (const juce::RangedAudioParameter* p) const
    {
        const int last = juce::jmax (0, valueCount (p) - 1);
        if (! isSyncRate (p))
            return { 0, last };
        return indexOf (p) < knob_feel::kLfoSynced ? std::pair { 0, knob_feel::kLfoSynced - 1 }
                                                   : std::pair { knob_feel::kLfoSynced, last };
    }

    int HardwarePanelView::inMode (const juce::RangedAudioParameter* p, int index) const
    {
        const auto range = modeRange (p);
        return juce::jlimit (range.first, range.second, index);
    }

    int HardwarePanelView::syncDefault (const juce::RangedAudioParameter* p, bool sync) const
    {
        if (p != nullptr)
            if (const auto it = rateMemory.find (p->paramID); it != rateMemory.end() && it->second[sync ? 0 : 1] >= 0)
                return it->second[sync ? 0 : 1];
        // First switch: 1/4 for the note lengths, the middle of the speeds.
        return sync ? kSyncQuarter : knob_feel::kLfoSynced + (valueCount (p) - knob_feel::kLfoSynced) / 2;
    }

    void HardwarePanelView::setSync (juce::RangedAudioParameter* p, bool sync)
    {
        if (p == nullptr || ! isSyncRate (p))
            return;
        const int now = indexOf (p);
        const bool isSync = now < knob_feel::kLfoSynced;
        if (isSync == sync)
            return;
        auto& memory = rateMemory.try_emplace (p->paramID, std::array<int, 2> { -1, -1 }).first->second;
        memory[isSync ? 0 : 1] = now;
        setIndex (p, syncDefault (p, sync));
    }

    std::vector<juce::String> HardwarePanelView::chipNamesOf (const juce::RangedAudioParameter* p) const
    {
        // A choice of 2-3 values gets chips: their names, else none.
        std::vector<juce::String> names;
        const int n = valueCount (p);
        if (p != nullptr && dynamic_cast<const juce::AudioParameterFloat*> (p) == nullptr && n >= 2 && n <= 3)
            for (int i = 0; i < n; ++i)
                names.push_back (upper (p->getText (p->convertTo0to1 (p->getNormalisableRange().start + (float) i), 16)));
        return names;
    }

    int HardwarePanelView::valueCount (const juce::RangedAudioParameter* p) const
    {
        // The values a control offers now: the added ones only with their EXTRA on
        // (or while the value already sits there).
        if (p == nullptr)
            return 0;
        int count;
        const auto& range = p->getNormalisableRange();
        if (auto* choice = dynamic_cast<const juce::AudioParameterChoice*> (p))
            count = choice->choices.size();
        else if (dynamic_cast<const juce::AudioParameterFloat*> (p) != nullptr)
            count = range.interval > 0.0f ? juce::roundToInt ((range.end - range.start) / range.interval) + 1 : 128;
        else
            count = juce::roundToInt (range.end - range.start) + 1;
        if (const int hardwareMax = hardwareMaxIndex (audioProcessor, const_cast<juce::RangedAudioParameter*> (p)); hardwareMax >= 0)
            count = juce::jmin (count, juce::jmax (hardwareMax, indexOf (p)) + 1);
        return juce::jmax (1, count);
    }

    int HardwarePanelView::indexOf (const juce::RangedAudioParameter* p) const
    {
        if (p == nullptr)
            return 0;
        const auto& range = p->getNormalisableRange();
        const float step = range.interval > 0.0f && dynamic_cast<const juce::AudioParameterFloat*> (p) != nullptr ? range.interval : 1.0f;
        float v = p->convertFrom0to1 (p->getValue());
        if (page_model::isOscillatorShape (engineIdOf (p)))
            v = (float) page_model::effectiveOscillatorValue (engineIdOf (p), juce::roundToInt (v), audioProcessor.extraOn (AdditionId::Yam));
        return juce::jmax (0, juce::roundToInt ((v - range.start) / step));
    }

    void HardwarePanelView::setIndex (juce::RangedAudioParameter* p, int i, bool gesture)
    {
        if (p == nullptr)
            return;
        const auto& range = p->getNormalisableRange();
        const float step = range.interval > 0.0f && dynamic_cast<const juce::AudioParameterFloat*> (p) != nullptr ? range.interval : 1.0f;
        i = juce::jlimit (0, valueCount (p) - 1, i);
        if (gesture)
            p->beginChangeGesture();
        setNormalised (p, p->convertTo0to1 (juce::jlimit (range.start, range.end, range.start + (float) i * step)));
        if (gesture)
            p->endChangeGesture();
        focused = p;
        touchTime = juce::jmax (1u, juce::Time::getMillisecondCounter());
        dirty = true;
        repaint();
    }

    juce::String HardwarePanelView::engineIdOf (const juce::RangedAudioParameter* p) const
    {
        // The list id: the edited part's engine id, or "#" and the host id for a
        // parameter outside the part (the voice cards).
        if (p == nullptr)
            return {};
        const auto engineId = engineParameterId (p->paramID);
        if (partParameter (engineId) == p)
            return engineId;
        return "#" + p->paramID;
    }

    juce::RangedAudioParameter* HardwarePanelView::listParameter() const
    {
        if (listId.isEmpty())
            return nullptr;
        return listId.startsWithChar ('#') ? parameter (listId.substring (1)) : partParameter (listId);
    }

    void HardwarePanelView::moveListHighlight (int delta)
    {
        auto* p = listParameter();
        if (p == nullptr)
            return;
        const auto groups = listGroups (p);
        if (listLevel == 1)
        {
            // The categories: the highlight moves among them.
            listCatHighlight = juce::jlimit (0, juce::jmax (0, (int) groups.size() - 1),
                                             (listCatHighlight < 0 ? groupOfIndex (groups, indexOf (p)) : listCatHighlight) + delta);
        }
        else if (listLevel == 2 && listCategory >= 0 && listCategory < (int) groups.size())
        {
            // Inside the opened category only.
            const auto& group = groups[(size_t) listCategory];
            listHighlight = juce::jlimit (group.first, group.first + group.count - 1,
                                          (listHighlight < 0 ? group.first : listHighlight) + delta);
        }
        else
        {
            const int n = groups.empty() ? 1 : groups.back().first + groups.back().count;
            const int from = listHighlight < 0 ? indexOf (p) : listHighlight;
            const auto listed = [&groups] (int index)  // a list may leave a value out (the hidden 4P card)
            {
                for (const auto& group : groups)
                    if (index >= group.first && index < group.first + group.count)
                        return true;
                return false;
            };
            listHighlight = juce::jlimit (0, n - 1, from + delta);
            if (! listed (listHighlight))
                listHighlight = juce::jlimit (0, n - 1, listHighlight + (delta > 0 ? 1 : -1));
            if (! listed (listHighlight))
                listHighlight = from;
        }
        dirty = true;
        repaint();
    }

    void HardwarePanelView::record (LayoutItem::Kind kind, const juce::String& group, const juce::String& id,
                                    juce::Rectangle<int> box, juce::Rectangle<int> content, juce::Rectangle<int> anchor,
                                    bool onGrid) const
    {
        LayoutItem item;
        item.kind = kind;
        item.layer = layoutLayer;
        item.group = group;
        item.id = id;
        item.box = box;
        item.content = content;
        item.anchor = anchor;
        item.onGrid = onGrid;
        drawn.push_back (item);
    }

    void HardwarePanelView::collectLayout (std::vector<LayoutItem>& out) const
    {
        // The items of the drawing now shown, in window pixels: 2x doubles the
        // 1x drawing, 0.75x halves the 1.5x one.
        const_cast<HardwarePanelView*> (this)->refresh();
        const auto toWindow = [this] (juce::Rectangle<int> r)
        {
            if (r.isEmpty() && r.getPosition() == juce::Point<int>())
                return r;
            const auto a = fromBase (r.getTopLeft()), b = fromBase (r.getBottomRight());
            return juce::Rectangle<int>::leftTopRightBottom (a.x, a.y, b.x, b.y);
        };
        for (auto item : drawn)
        {
            item.box = toWindow (item.box);
            item.content = toWindow (item.content);
            item.anchor = toWindow (item.anchor);
            out.push_back (item);
        }
    }

    juce::String HardwarePanelView::debugState() const
    {
        // One line of what a click can open, close or pick: the open list, its
        // level (0 a flat list, 1 the categories, 2 a category's entries), the
        // category, the highlight; the panel; the page; the cursor; saving.
        juce::String s;
        if (listOpen())
        {
            juce::String cat ("-");
            int sel = listHighlight;
            if (auto* p = listParameter(); p != nullptr && listLevel > 0)
            {
                const auto groups = listGroups (p);
                const int gi = listLevel == 1 ? listCatHighlight : listCategory;
                if (gi >= 0 && gi < (int) groups.size())
                    cat = juce::String (groups[(size_t) gi].title);
                if (listLevel == 1)
                    sel = gi;
            }
            s << "list=" << listId << " level=" << listLevel << " cat=" << cat << " sel=" << sel;
            s << " scroll=" << listScroll << " max=" << listScrollMax;
            if (listPartCard >= 0)
                s << " partcard=" << listPartCard;
        }
        else
            s << "list=none";
        s << "; panel=" << (page == kOptionsPage ? "options" : page == page_model::kExtras ? "extras" : "none");
        s << "; page=" << page << "." << subPage;
        s << "; cursor=" << cursorArea.getX() << "," << cursorArea.getY();
        s << "; part=" << audioProcessor.editedPart();
        if (page == page_model::kPresets)
            s << "; search=" << librarySearch << "; rows=" << library.size() << "; selected=" << librarySelected
              << "; sort=" << preset_sort::longLabel (preset_sort::orderFromInt (audioProcessor.presetSortOrder()));
        if (saving)
            s << "; saving";
        if (viewOn)
            s << "; view";
        return s;
    }

    juce::Point<int> HardwarePanelView::gridOrigin() const
    {
        // Column line 0 at x 24 and the first 24 px line at y 24, at 1x.
        return { 24 * quarters / 4, 24 * quarters / 4 };
    }

    juce::Point<int> HardwarePanelView::gridStep() const
    {
        // Columns of 60 px, lines of 24 px, at 1x; scaled with the window.
        return { 60 * quarters / 4, 24 * quarters / 4 };
    }

    void HardwarePanelView::mouseMove (const juce::MouseEvent& e)
    {
        if (! presetContextArea.isEmpty())
        {
            const int action = presetContextAt (toBase (e.getPosition()));
            if (presetContextEnabled (action) && action != presetContextHighlight)
            {
                presetContextHighlight = action;
                dirty = true; repaint();
            }
            return;
        }
        // An open list follows the pointer: over a category its entries open
        // beside it; over an entry the highlight moves there.
        if (! listOpen())
        {
            // OPTIONS / EXTRAS: the foot shows the help of the line under the mouse.
            if (page != kOptionsPage && page != page_model::kExtras)
                return;
            refresh();
            const auto* c = controlAt (toBase (e.getPosition()));
            const auto note = c != nullptr && c->section.contains (" ") ? c->note : juce::String();
            const auto section = c != nullptr ? c->section : juce::String();
            if (note != hoverNote || section != hoverSection)
            {
                hoverNote = note;
                hoverSection = section;
                dirty = true;
                repaint();
            }
            return;
        }
        refresh();
        const auto* c = controlAt (toBase (e.getPosition()));
        if (c == nullptr)
            return;
        if (c->listGroup >= 0)
        {
            const int gi = c->listGroup;
            openListCategory (gi);
            return;
        }
        if (c->listEntry >= 0 && c->listEntry != listHighlight)
        {
            listHighlight = c->listEntry;
            listKeptHighlight = listHighlight;  // the pointer never scrolls the list
            dirty = true;
            repaint();
        }
    }

    page_model::PartCards HardwarePanelView::partCards() const
    {
        return page_model::partCards (audioProcessor.editedPart(), [this] (const juce::String& id)
        {
            auto* p = parameter (id);
            return p != nullptr ? juce::roundToInt (p->convertFrom0to1 (p->getValue())) : 0;
        });
    }

    void HardwarePanelView::openPartCardList (int setting)
    {
        if (setting != page_model::kPartCard) return;
        const auto cards = partCards();
        if (cards.voices.empty())
            return;
        openListFor (engineIdOf (parameter (page_model::partCardId (setting, cards.voices.front()))));
        listPartCard = setting;
    }

    void HardwarePanelView::setPartCard (int setting, int index)
    {
        for (const int v : partCards().voices)
            setIndex (parameter (page_model::partCardId (setting, v)), index);
    }

    void HardwarePanelView::pickList (int index)
    {
        if (listPartCard >= 0)
            setPartCard (listPartCard, index);
        else if (auto* p = listParameter())
        {
            if (listId.startsWith ("mod") && (listId.endsWith ("_source") || listId.endsWith ("_destination")))
            {
                p->beginChangeGesture();
                setNormalised (p, p->convertTo0to1 ((float) index));
                p->endChangeGesture();
                focused = p;
            }
            else
                setIndex (p, index);
        }
        closeList();
    }

    void HardwarePanelView::closeList()
    {
        // The one way a list closes (A05-8): the focus stays on the cell that opened it.
        listId = {};
        listPartCard = -1;
        listOpener = {};
        listHighlight = -1;
        listKeptHighlight = -1;
        listBarDrag = false;
        listLevel = 0;
        listCategory = -1;
        listCatHighlight = -1;
        dirty = true;
        repaint();
    }

    juce::Point<int> HardwarePanelView::fromBase (juce::Point<int> p) const
    {
        return quarters == 8 ? p * 2 : quarters == 3 ? juce::Point<int> (p.x / 2, p.y / 2) : p;
    }

    bool HardwarePanelView::presetContextValid() const
    {
        return ! presetContextArea.isEmpty() && page == page_model::kPresets && ! listOpen() && ! saving && ! presetEditing
            && presetContextPart == audioProcessor.editedPart()
            && juce::isPositiveAndBelow (librarySelected, (int) library.size())
            && librarySelectionFile == presetContextFile
            && library[(size_t) librarySelected].file == presetContextFile;
    }

    bool HardwarePanelView::presetContextEnabled (int action) const
    {
        if (! presetContextValid())
            return false;
        if (presetContextConfirm)
            return action == 0 || (action == 1 && ! library[(size_t) librarySelected].factory);
        const auto& info = library[(size_t) librarySelected];
        return action == 0 || ((action == 1 || action == 2) && ! info.factory)
            || (action == 3 && (info.objectType == StorageObjectType::Program || info.objectType == StorageObjectType::Multi));
    }

    int HardwarePanelView::presetContextAt (juce::Point<int> at) const
    {
        const int pad = g.q (4), pitch = g.q (18);
        const auto inside = presetContextArea.reduced (pad);
        if (! inside.contains (at))
            return -1;
        return (at.y - inside.getY()) / pitch;
    }

    bool HardwarePanelView::presetContextOffersParts() const
    {
        return presetContextValid() && ! presetContextConfirm
            && library[(size_t) librarySelected].objectType != StorageObjectType::Multi;
    }

    juce::Rectangle<int> HardwarePanelView::presetContextPartKey (int part) const
    {
        // On the LOAD row, right-aligned: six keys, the part numbers.
        const int pad = g.q (4), pitch = g.q (18), cell = g.q (15), gap = g.q (2);
        const auto r = presetContextArea;
        const int right = r.getRight() - pad - g.q (3);
        const int x = right - (kNumParts - part) * cell - (kNumParts - 1 - part) * gap;
        return { x, r.getY() + pad + g.q (2), cell, pitch - g.q (4) };
    }

    int HardwarePanelView::presetContextPartAt (juce::Point<int> at) const
    {
        if (! presetContextOffersParts())
            return -1;
        for (int part = 0; part < kNumParts; ++part)
            if (presetContextPartKey (part).expanded (g.q (1), g.q (2)).contains (at))
                return part;
        return -1;
    }

    void HardwarePanelView::choosePresetContextPart (int part)
    {
        if (! presetContextOffersParts() || ! juce::isPositiveAndBelow (part, kNumParts))
            return;
        const auto file = library[(size_t) librarySelected].file;
        closePresetContext();
        if (part != audioProcessor.editedPart())
        {
            // The panel follows the load: the screen, the knobs, VERSIONS and
            // SAVE then all show the part that was just loaded.
            audioProcessor.setEditedPart (part);
            rescan();
            librarySelectionFile = file;
            librarySelected = -1;
            for (int i = 0; i < (int) library.size(); ++i)
                if (library[(size_t) i].file == file)
                    librarySelected = i;
        }
        loadLibrarySelection();
    }

    void HardwarePanelView::closePresetContext()
    {
        presetContextArea = {};
        presetContextFile = juce::File();
        presetContextPart = -1;
        presetContextConfirm = false;
    }

    void HardwarePanelView::openPresetContext (int index, juce::Point<int> at)
    {
        if (! (page == page_model::kPresets && ! listOpen() && ! saving && ! presetEditing) || ! juce::isPositiveAndBelow (index, (int) library.size()))
            return;
        selectLibraryRow (index);
        deleteArmed = -1;
        presetContextFile = library[(size_t) index].file;
        presetContextPart = audioProcessor.editedPart();
        presetContextConfirm = false;
        presetContextHighlight = 0;
        const int pad = g.q (4), pitch = g.q (18), w = g.q (172), h = 4 * pitch + 2 * pad;
        const int edge = pad + 2;
        const int x = juce::jlimit (edge, g.W - w - edge, at.x);
        const int y = juce::jlimit (edge, g.H - h - edge, at.y + h + edge <= g.H ? at.y : at.y - h);
        presetContextArea = { x, y, w, h };
        dirty = true; repaint();
    }

    void HardwarePanelView::choosePresetContext (int action)
    {
        if (! presetContextEnabled (action))
            return;
        if (! presetContextConfirm && action == 2)
        {
            // The first DELETE cannot remove anything. The confirmation has a
            // different target row and defaults to CANCEL for keyboard users.
            presetContextConfirm = true;
            presetContextHighlight = 0;
            dirty = true; repaint();
            return;
        }
        const bool confirming = presetContextConfirm;
        const auto info = library[(size_t) librarySelected];
        closePresetContext();
        if (! confirming && action == 3)
        {
            juce::Component::SafePointer<HardwarePanelView> safe (this);
            showMidiSlotMenu (*this, audioProcessor.presets(), info,
                [safe] (const juce::Result& result, juce::String label)
                {
                    if (! safe) return;
                    safe->rescan();
                    safe->libraryMessage = result.wasOk() ? "COPIED TO " + label : upper (result.getErrorMessage());
                    safe->dirty = true; safe->repaint();
                });
            return;
        }
        if (confirming)
        {
            if (action == 1)
            {
                // Enter the existing two-stage delete handler from a clean state.
                deleteArmed = -1; deleteSelected(); deleteSelected();
            }
        }
        else if (action == 0)
            loadLibrarySelection();
        else if (action == 1)
            openPresetEdit();
        dirty = true; repaint();
    }

    void HardwarePanelView::drawPresetContext (juce::Graphics& gr)
    {
        if (presetContextArea.isEmpty())
            return;
        if (! presetContextValid())
        {
            closePresetContext();
            return;
        }
        const auto r = presetContextArea;
        const int pad = g.q (4), pitch = g.q (18);
        gr.setColour (ink[kPlate]);
        gr.fillRect (r);
        gr.setColour (ink[kGrey]);
        gr.drawRect (r, g.q (1));
        controls.clear();  // modal: do not expose underlying actions to accessibility
        const bool multiRow = library[(size_t) librarySelected].objectType == StorageObjectType::Multi;
        const juce::String labels[] { presetContextConfirm ? "CANCEL" : multiRow ? "LOAD ALL PARTS" : "LOAD",
                                      presetContextConfirm ? "CONFIRM DELETE" : "EDIT", "DELETE", "MIDI SLOT" };
        for (int i = 0; i < (presetContextConfirm ? 2 : 4); ++i)
        {
            const juce::Rectangle<int> line (r.getX() + pad, r.getY() + pad + i * pitch, r.getWidth() - 2 * pad, pitch);
            const bool enabled = presetContextEnabled (i), highlighted = enabled && presetContextHighlight == i;
            if (highlighted)
            {
                gr.setColour (ink[kLegend]);
                gr.fillRect (line);
            }
            if (! presetContextConfirm && i == 2)
            {
                gr.setColour (ink[kGrey]);
                gr.fillRect (line.getX(), line.getY(), line.getWidth(), g.q (1));
            }
            drawText (gr, labels[i], line.getX() + g.q (5), line.getY() + (pitch - g.FH) / 2,
                      ink[highlighted ? kPlate : enabled ? kLegend : kGrey], false);
            if (i == 0 && presetContextOffersParts())
            {
                // LOAD TO PART: one key per part. Lit: the edited part. Dim: a
                // part with no voices (it would load but not sound).
                for (int part = 0; part < kNumParts; ++part)
                {
                    const auto box = presetContextPartKey (part);
                    const bool hasVoices = audioProcessor.partHasVoices (part);
                    const bool current = part == audioProcessor.editedPart();
                    gr.setColour (ink[current ? kAccent : highlighted ? kPlate : kBody]);
                    gr.fillRect (box);
                    gr.setColour (ink[hasVoices ? kLegend : kGrey]);
                    gr.drawRect (box, g.q (1));
                    drawText (gr, juce::String (part + 1), box.getCentreX() - g.FW / 2, box.getY() + (box.getHeight() - g.FH) / 2,
                              ink[current ? kPlate : hasVoices ? kLegend : kGrey], false);
                    record (LayoutItem::button, "preset-menu-parts", "load to part " + juce::String (part + 1), box, {}, {}, false);
                    Control c;
                    c.area = box;
                    c.label = "load to part " + juce::String (part + 1);
                    c.section = "preset menu";
                    c.note = hasVoices ? juce::String() : juce::String ("part " + juce::String (part + 1) + " has no voices");
                    c.onClick = [this, part] { choosePresetContextPart (part); };
                    controls.push_back (std::move (c));
                }
            }
            if (enabled)
            {
                Control c;
                c.area = line;
                c.label = labels[i];
                c.section = "preset menu";
                c.onClick = [this, i] { choosePresetContext (i); };
                controls.push_back (std::move (c));
            }
        }
    }

    void HardwarePanelView::mouseDown (const juce::MouseEvent& e)
    {
        if (presetContextPress && e.getNumberOfClicks() > 1)
            return;
        presetContextPress = false;
        if (! presetContextArea.isEmpty())
        {
            presetContextPress = true;
            doubleBlocked = true;
            grabKeyboardFocus();
            const auto at = toBase (e.getPosition());
            const int action = presetContextAt (at);
            if (! presetContextValid() || e.mods.isPopupMenu() || ! presetContextArea.contains (at))
            {
                closePresetContext();
                dirty = true; repaint();
            }
            else if (const int part = presetContextPartAt (at); e.mods.isLeftButtonDown() && part >= 0)
                choosePresetContextPart (part);
            else if (e.mods.isLeftButtonDown() && action >= 0)
                choosePresetContext (action);
            return;
        }
        if (e.mods.isPopupMenu() && (page == page_model::kPresets && ! listOpen() && ! saving && ! presetEditing))
        {
            presetContextPress = true;
            doubleBlocked = true;
            grabKeyboardFocus();
            wheelBurst.end();
            stopHold();
            refresh();
            const auto at = toBase (e.getPosition());
            if (const auto* hit = controlAt (at); hit != nullptr && hit->presetRow >= 0
                && ! libraryScrollTrack.contains (at))
                openPresetContext (hit->presetRow, at);
            return;
        }
        if (presetEditing)
        {
            grabKeyboardFocus();
            refresh();

            const auto* c = controlAt (toBase (e.getPosition()));
            if (c != nullptr && c->onClick)
            {
                auto action = c->onClick;
                action();
            }

            doubleBlocked = true;

            if (! presetEditing)
            {
                pressClosedInside = true;
                pressClosedOverlay = true;
            }

            dirty = true;
            repaint();
            return;
        }
        grabKeyboardFocus();
        wheelBurst.end();  // anything touched ends a wheel gesture
        stopHold();
        refresh();  // act on what is shown now, never on controls from before the last change
        // A key held down shows pressed in until the mouse lets go.
        if (const auto* hit = controlAt (toBase (e.getPosition())); hit != nullptr && hit->keyFace)
        {
            pressedKey = hit->area;
            dirty = true;
            repaint();
        }
        // The second press of a double-click whose first press opened a list or
        // panel, or closed one from inside, is dropped: the double-click acted once.
        const bool secondOfDouble = e.getNumberOfClicks() >= 2;
        const bool afterOpen = std::exchange (pressOpenedOverlay, false);
        const bool afterInside = std::exchange (pressClosedInside, false);
        const bool afterClose = std::exchange (pressClosedOverlay, false);
        const auto* initialHit = controlAt (toBase (e.getPosition()));
        const bool listGesture = listOpen()
            || (initialHit != nullptr && initialHit->kind == Kind::DropDown);

        // Every physical dropdown press counts, including rapid repeats.
        // Suppress the extra double-click callback, not the press itself.
        doubleBlocked = listGesture || (secondOfDouble && (afterOpen || afterClose));
        if (! listGesture && secondOfDouble && (afterOpen || afterInside))
            return;
        if (! listOpen() && page == page_model::kPresets && libraryScrollTrack.contains (toBase (e.getPosition())))
        {
            libraryScrollBarDrag = true;
            libraryScrollGrab = libraryScrollThumb.contains (toBase (e.getPosition()))
                                    ? toBase (e.getPosition()).y - libraryScrollThumb.getY()
                                    : libraryScrollThumb.getHeight() / 2;
            scrollLibraryTo (toBase (e.getPosition()).y);
            return;
        }
        const auto overlayState = [this]
        {
            return listId + "|" + juce::String (saving ? 1 : 0) + "|" + juce::String (page == page_model::kExtras || page == kOptionsPage ? page : -1);
        };
        const auto overlayOpen = [this] { return saving || listOpen() || page == page_model::kExtras || page == kOptionsPage; };
        const auto stateBefore = overlayState();
        const bool overlayBefore = overlayOpen();
        bool onBackdrop = false;
        const juce::ScopeGuard overlayCheck { [this, &onBackdrop, stateBefore, overlayBefore, overlayState, overlayOpen]
        {
            if (overlayState() == stateBefore)
                return;
            if (overlayOpen())
                pressOpenedOverlay = true;
            else if (overlayBefore)
            {
                pressClosedOverlay = true;
                pressClosedInside = ! onBackdrop;
            }
        } };
        if (listOpen() && listBar.contains (toBase (e.getPosition())))
        {
            // The open list's bar: the thumb goes to the pointer and follows a drag.
            listBarDrag = true;
            scrollListTo (toBase (e.getPosition()).y);
            return;
        }
        if (listOpen() && ! listOpener.isEmpty() && listOpener.contains (toBase (e.getPosition())))
        {
            // A click on the cell that opened the list closes it, even where the
            // floating list overlaps that cell (M116).
            closeList();
            return;
        }
        const auto* c = controlAt (toBase (e.getPosition()));
        if (c == nullptr)
            return;
        onBackdrop =c->area == juce::Rectangle<int> (0, 0, g.W, g.H);
        if (listOpen() && onBackdrop)
        {
            closeList();
            refresh();
            c = controlAt (toBase (e.getPosition()));
            // Switch directly to another dropdown without activating
            // unrelated controls behind a dismissed list.
            if (c == nullptr || c->kind != Kind::DropDown)
                return;
        }
        lastDragPoint = e.position;
        dragAccum = 0.0f;
        dragMoved = false;
        if (c->arrowStep != 0 && c->param != nullptr && ! c->fixedText)
        {
            // An arrow half: one step now; held, it repeats; moved, it drags.
            touch (*c);
            holdParam = c->param;
            holdStep = c->arrowStep;
            holdRepeats = 0;
            holdNextMs = juce::Time::getMillisecondCounterHiRes() + 350.0;
            holdFrom = e.position;
            holdArea = c->area;
            dragKnobCentre = e.getPosition();  // the pointer comes back where it was pressed (UA-015)
            holdParam->beginChangeGesture();
            setIndex (holdParam, indexOf (holdParam) + holdStep, false);
            dirty = true;
            repaint();
            return;
        }
        if (c->label == "data")
        {
            // The encoder: edits the control touched last, so it does not take the focus.
            dataDrag = true;
            dataSteps = 0;
            dragStartY = e.y;
            if (focused != nullptr && ! focusStep)
                focused->beginChangeGesture();
            return;
        }
        touch (*c);
        if (c->onClick)
        {
            auto action = c->onClick;  // the handler may rebuild the controls
            action();
            dirty = true;
            repaint();
            return;
        }
        if (c->onStep)
        {
            stepDrag = true;
            stepDragDone = 0;
            dragStartY = e.y;
            return;
        }
        if (c->keyStrip >= 0)
        {
            rangePart = c->keyStrip;
            const int x = toBase (e.getPosition()).x;
            // The nearer of the low key's left edge and the high key's right
            // edge (an inverted range has them on two separate bars).
            const auto keyOf = [this] (const juce::String& id)
            {
                auto* p = parameter (id);
                return p != nullptr ? juce::roundToInt (p->convertFrom0to1 (p->getValue())) : 0;
            };
            const int lowEdge = 56 + keyOf (partKeyLowId (rangePart)) * 7;
            const int highEdge = 56 + (keyOf (partKeyHighId (rangePart)) + 1) * 7;
            const float xp = (float) x / (g.big ? 1.5f : 1.0f);  // as the drag below
            rangeEnd = std::abs (xp - (float) lowEdge) <= std::abs (xp - (float) highEdge) ? 0 : 1;
            if (auto* p = parameter (rangeEnd == 0 ? partKeyLowId (rangePart) : partKeyHighId (rangePart)))
                p->beginChangeGesture();
            return;
        }
        // Knobs, number cells and bars drag; chips, drop-downs and text do not.
        if (c->param != nullptr && ! c->fixedText && (c->kind == Kind::Knob || c->kind == Kind::Number || c->kind == Kind::Bar))
        {
            dragging = c->param;
            dragKind = c->kind;
            const int values = valueCount (dragging);
            auto kind = dragKind == Kind::Bar ? knob_feel::Kind::Smooth : knob_feel::kindOf (engineIdOf (dragging), values);
            // A SYNC rate knob drags inside its mode only (M91): the note
            // lengths step, the speeds turn smoothly.
            const auto range = modeRange (dragging);
            dragOffset = range.first;
            if (isSyncRate (dragging))
                kind = range.first == 0 ? knob_feel::Kind::Slow : knob_feel::Kind::Smooth;
            drag.begin (kind, range.second - range.first + 1, indexOf (dragging) - dragOffset);
            dragKnobCentre = e.getPosition();  // the pointer comes back where it was pressed (UA-015)
            dragging->beginChangeGesture();
            if (! testNoCursorWarp && dragKind != Kind::Bar && e.source.isMouse() && e.source.canDoUnboundedMovement())
                e.source.enableUnboundedMouseMovement (true);
        }
    }

    void HardwarePanelView::mouseDrag (const juce::MouseEvent& e)
    {
        if (presetContextPress || ! presetContextArea.isEmpty())
            return;
        if (presetEditing)
            return;
        // Distances in editor pixels, whatever the size.
        const float stepPixels = (float) page_model::kStepDragPixels;
        const auto now = [this] { touchTime = juce::jmax (1u, juce::Time::getMillisecondCounter()); dirty = true; repaint(); };
        if (listBarDrag)
        {
            scrollListTo (toBase (e.getPosition()).y);
            return;
        }
        if (libraryScrollBarDrag)
        {
            scrollLibraryTo (toBase (e.getPosition()).y);
            return;
        }
        if (holdParam != nullptr)
        {
            // Moved off the press: the repeat stops and the cell drags from here.
            if (e.position.getDistanceFrom (holdFrom) < 4.0f)
            {
                // Off the pressed half (into the other one, or out of the cell):
                // the repeat pauses until the pointer is back on it (A06-1).
                if (! holdArea.contains (toBase (e.getPosition())))
                    holdNextMs = juce::Time::getMillisecondCounterHiRes() + 350.0;
                return;
            }
            auto* p = holdParam;
            holdParam = nullptr;  // the gesture carries on into the drag
            holdStep = 0;
            dragging = p;
            dragKind = Kind::Number;
            const int values = valueCount (p);
            dragOffset = 0;
            drag.begin (knob_feel::kindOf (engineIdOf (p), values), values, indexOf (p));
            lastDragPoint = e.position;
            if (! testNoCursorWarp && e.source.isMouse() && e.source.canDoUnboundedMovement())
                e.source.enableUnboundedMouseMovement (true);
            return;
        }
        if (dataDrag)
        {
            const int steps = juce::roundToInt ((float) (dragStartY - e.y) / stepPixels);
            if (steps != dataSteps)
            {
                if (focusStep)
                    focusStep (steps - dataSteps);
                else if (focused != nullptr && ! focusLocked)
                    setIndex (focused, inMode (focused, indexOf (focused) + steps - dataSteps), false);
                dataTurns += steps - dataSteps;
                dataSteps = steps;
                now();
            }
            return;
        }
        if (stepDrag)
        {
            const int moved = (int) std::floor ((float) (dragStartY - e.y) / stepPixels + 0.5f);
            if (moved != stepDragDone && focusStep)
            {
                focusStep (moved - stepDragDone);
                stepDragDone = moved;
                now();
            }
            return;
        }
        if (rangePart >= 0)
        {
            // The bar end follows the pointer: 7 panel pixels per note.
            const int x = toBase (e.getPosition()).x;
            const int note = juce::jlimit (0, 127, (int) std::floor (((float) x / (g.big ? 1.5f : 1.0f) - 56.0f) / 7.0f));
            if (auto* p = parameter (rangeEnd == 0 ? partKeyLowId (rangePart) : partKeyHighId (rangePart)))
                setNormalised (p, p->convertTo0to1 ((float) note));
            now();
            return;
        }
        if (dragging == nullptr)
            return;
        const auto d = e.position - lastDragPoint;
        lastDragPoint = e.position;
        const float pixels = dragKind == Kind::Bar ? d.x - d.y : -d.y;
        if (pixels == 0.0f)
            return;
        dragMoved = true;
        const int index = drag.move (pixels, e.mods.isShiftDown()) + dragOffset;
        if (index != indexOf (dragging))
            setIndex (dragging, index, false);
        now();
    }

    void HardwarePanelView::mouseUp (const juce::MouseEvent& e)
    {
        if (presetContextPress)
            return;
        if (! pressedKey.isEmpty())
        {
            pressedKey = {};
            dirty = true;
            repaint();
        }
        // VIEW held down longer than a tap only peeks: letting go turns it back.
        if (viewPressTime != 0 && juce::Time::getMillisecondCounter() - viewPressTime > (juce::uint32) kPeekMs)
            setView (! viewOn);
        viewPressTime = 0;
        listBarDrag = false;
        libraryScrollBarDrag = false;
        stopHold();
        if (dataDrag && focused != nullptr && ! focusStep)
            focused->endChangeGesture();
        dataDrag = false;
        if (dragging != nullptr)
        {
            dragging->endChangeGesture();
            if (! testNoCursorWarp && dragKind != Kind::Bar && e.source.isMouse() && e.source.isUnboundedMouseMovementEnabled())
            {
                // The pointer comes back where it was pressed: a plain click never moves it.
                e.source.enableUnboundedMouseMovement (false);
                auto source = e.source;
                source.setScreenPosition (localPointToGlobal (dragKnobCentre).toFloat());
            }
        }
        dragging = nullptr;
        dragKind = Kind::Plain;
        if (rangePart >= 0)
            if (auto* p = parameter (rangeEnd == 0 ? partKeyLowId (rangePart) : partKeyHighId (rangePart)))
                p->endChangeGesture();
        rangePart = -1;
        stepDrag = false;
        const bool presetNavigation = focusSection == "program"
            && (focusLabel == "PREV" || focusLabel == "NEXT");
        touchTime = presetNavigation
            ? 0u
            : juce::jmax (1u, juce::Time::getMillisecondCounter());
        dirty = true;
        repaint();
    }

    void HardwarePanelView::mouseDoubleClick (const juce::MouseEvent& e)
    {
        if (presetContextPress || ! presetContextArea.isEmpty() || (e.mods.isPopupMenu() && (page == page_model::kPresets && ! listOpen() && ! saving && ! presetEditing)))
            return;
        if (presetEditing)
            return;
        if (std::exchange (doubleBlocked, false))
            return;  // the first press opened or closed a list or panel: nothing more
        refresh();
        const auto* c = controlAt (toBase (e.getPosition()));
        if (c == nullptr)
            return;
        if (! listOpen() && page == page_model::kPresets
            && c->section == "library" && libraryScrollArea.contains (c->area))
        {
            loadLibrarySelection();
            return;
        }
        // A value control (knob, bar, number cell) goes back to its default in
        // one undoable gesture (M80). Arrow halves, chips, drop-downs, keys and
        // text keep their single-click action and do nothing more.
        const bool valueControl = c->kind == Kind::Knob || c->kind == Kind::Bar || c->kind == Kind::Number;
        if (valueControl && c->arrowStep == 0 && c->param != nullptr && ! c->fixedText)
        {
            auto* p = c->param;
            const auto range = modeRange (p);
            p->beginChangeGesture();
            setNormalised (p, p->getDefaultValue());
            if (range.first > 0 || range.second < valueCount (p) - 1)
            {
                // A SYNC knob resets inside its mode (M91): the default when it is
                // in that mode, else the mode's first-switch value.
                const int i = indexOf (p);
                if (i < range.first || i > range.second)
                    setIndex (p, syncDefault (p, range.first == 0), false);
            }
            p->endChangeGesture();
            if (dragging == p)
                drag.restart (indexOf (dragging) - dragOffset);  // jitter after the reset never writes the old value back (UA-016)
            touch (*c);
        }
    }

    void HardwarePanelView::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
    {
        if (! presetContextArea.isEmpty())
        {
            const bool overLibrary = libraryScrollArea.contains (toBase (e.getPosition()));
            closePresetContext();
            dirty = true; repaint();
            if (! overLibrary)
                return;
        }
        if (presetEditing)
            return;
        refresh();
        const auto* c = controlAt (toBase (e.getPosition()));
        const int wheelStep = page_model::wheelSteps (wheelRest, wheel.isReversed ? -wheel.deltaY : wheel.deltaY);
        if (wheelStep == 0)
            return;
        if (listOpen())
        {
            // An open list takes the wheel: over it, it scrolls; elsewhere nothing
            // behind it changes.
            if (listArea.contains (toBase (e.getPosition())) && listScrollMax > 0)
            {
                listScroll = juce::jlimit (0, listScrollMax, listScroll - wheelStep);
                dirty = true;
                repaint();
            }
            return;
        }
        if (page == page_model::kPresets && library.size() > 14
            && libraryScrollArea.contains (toBase (e.getPosition())))
        {
            libraryTop = juce::jlimit (0, (int) library.size() - 14, libraryTop - wheelStep);
            dirty = true;
            repaint();
            return;
        }
        if (c != nullptr && c->section == "program")
        {
            stepPreset (-wheelStep);  // wheel up: previous preset
            return;
        }
        if (c == nullptr || dragging != nullptr || holdParam != nullptr)
            return;
        if (c->onStep)
        {
            touch (*c);
            if (focusStep)
                focusStep (wheelStep);
            dirty = true;
            repaint();
            return;
        }
        if (c->label == "data")
        {
            if (focusStep)
                focusStep (wheelStep);
            else if (! focusLocked)
                stepParameter (focused, wheelStep);
            dataTurns += wheelStep;
            touchTime = juce::jmax (1u, juce::Time::getMillisecondCounter());
            dirty = true;
            repaint();
            return;
        }
        // Knobs, number cells, bars and closed drop-downs step; chips, keys
        // and text never answer the wheel.
        const bool steps = c->kind == Kind::Knob || c->kind == Kind::Number || c->kind == Kind::Bar || c->kind == Kind::DropDown;
        if (! steps || c->param == nullptr || c->fixedText)
            return;
        auto* p = c->param;
        const double nowMs = juce::Time::getMillisecondCounterHiRes();
        if (lastNotchParam != p)
        {
            lastNotchParam = p;
            lastNotchMs = 0.0;
        }
        const int values = valueCount (p), index = indexOf (p);
        const auto range = modeRange (p);
        int target;
        if (c->kind == Kind::DropDown)
            target = juce::jlimit (0, values - 1, index - wheelStep);  // wheel up: the entry above, as in the open list (M88)
        else if (isSyncRate (p))
            target = range.first + knob_feel::wheelTarget (range.first == 0 ? knob_feel::Kind::Slow : knob_feel::Kind::Smooth,
                                                           range.second - range.first + 1, index - range.first, wheelStep,
                                                           e.mods.isShiftDown(), nowMs, lastNotchMs);  // inside its mode (M91)
        else
            target = knob_feel::wheelTarget (c->kind == Kind::Bar ? knob_feel::Kind::Smooth : knob_feel::kindOf (engineIdOf (p), values),
                                             values, index, wheelStep, e.mods.isShiftDown(), nowMs, lastNotchMs);
        touch (*c);
        wheelBurst.touch (p, nowMs);  // one host gesture for the whole burst
        if (target != index)
            setIndex (p, target, false);
        dirty = true;
        repaint();
    }

    void HardwarePanelView::showInfo (bool about)
    {
        const auto mode = about ? InfoOverlay::Mode::About : InfoOverlay::Mode::Help;
        if (info != nullptr)
        {
            info->setMode (mode);
            info->grabKeyboardFocus();
            return;
        }
        stopHold();
        InfoOverlay::Style s;
        s.pixel = false;
        s.baseWidth = kWidth;
        s.baseHeight = kHeight;
        s.ground = ink[kPlate];
        s.face = ink[kHeld];
        s.rule = ink[kLit];
        s.text = ink[kLegend];
        s.dim = ink[kGrey];
        s.heading = ink[kLcdOn];
        s.accent = ink[kAccent];
        s.strip = ink[kTintConfig];
        s.key = ink[kBody];
        s.keyLit = ink[kLegend];
        s.keyLitText = ink[kPlate];
        if (sprites.logo.isValid())
            s.logo = g.big ? sprites.logo.rescaled (juce::roundToInt (sprites.logo.getWidth() / 1.5),
                                                    juce::roundToInt (sprites.logo.getHeight() / 1.5),
                                                    juce::Graphics::highResamplingQuality)
                           : sprites.logo;
        info = std::make_unique<InfoOverlay> (s, mode);
        juce::Component::SafePointer<HardwarePanelView> safe (this);
        info->onClose = [safe] { if (safe != nullptr) safe->hideInfo(); };
        addAndMakeVisible (*info);
        info->setBounds (getLocalBounds());
        info->toFront (false);
        info->grabKeyboardFocus();
    }

    void HardwarePanelView::hideInfo()
    {
        if (info == nullptr)
            return;
        removeChildComponent (info.get());
        info.reset();
        if (isShowing())
            grabKeyboardFocus();
        dirty = true;
        repaint();
    }

    void HardwarePanelView::resized()
    {
        if (info != nullptr)
            info->setBounds (getLocalBounds());
    }

    bool HardwarePanelView::keyPressed (const juce::KeyPress& k)
    {
        if (k.getKeyCode() == juce::KeyPress::F1Key)
        {
            if (info != nullptr) hideInfo(); else showInfo (false);
            return true;
        }
        if (! presetContextArea.isEmpty())
        {
            if (! presetContextValid() || k == juce::KeyPress::escapeKey)
            {
                closePresetContext();
                dirty = true; repaint();
            }
            else if (k == juce::KeyPress::returnKey)
                choosePresetContext (presetContextHighlight);
            else if (const auto digit = k.getTextCharacter(); digit >= '1' && digit <= '6')
                choosePresetContextPart ((int) (digit - '1'));
            else if (k == juce::KeyPress::upKey || k == juce::KeyPress::downKey)
            {
                const int step = k == juce::KeyPress::downKey ? 1 : -1;
                const int count = presetContextConfirm ? 2 : 4;
                for (int i = 1; i <= count; ++i)
                {
                    const int next = (presetContextHighlight + step * i + count) % count;
                    if (presetContextEnabled (next))
                    {
                        presetContextHighlight = next;
                        break;
                    }
                }
                dirty = true; repaint();
            }
            return true;
        }
        if ((page == page_model::kPresets && ! listOpen() && ! saving && ! presetEditing) && k.getKeyCode() == juce::KeyPress::F10Key && k.getModifiers().isShiftDown())
        {
            refresh();
            if (juce::isPositiveAndBelow (librarySelected, (int) library.size()))
            {
                auto at = libraryScrollArea.getCentre();
                for (const auto& entry : controls)
                    if (entry.presetRow == librarySelected)
                    {
                        at = entry.area.getCentre();
                        break;
                    }
                openPresetContext (librarySelected, at);
            }
            return true;
        }
        if (presetEditing)
        {
            if (k == juce::KeyPress::escapeKey)
                presetEditing = false;
            else if (k == juce::KeyPress::returnKey)
                applyPresetEdit();
            else
                presetEdit.key (k);

            dirty = true;
            repaint();
            return true;
        }
        static const juce::String alphabet (" ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-");
        const auto ch = k.getTextCharacter();
        if (saving)
        {
            if (saveMode != SaveMode::Rename && k.getKeyCode() == juce::KeyPress::tabKey)
            {
                saveMetaField = (saveMetaField + (k.getModifiers().isShiftDown() ? 2 : 1)) % 3;
                cursorArea = {}; dirty = true; repaint(); return true;
            }
            if (saveMetaField != 0 && k != juce::KeyPress::escapeKey && k != juce::KeyPress::returnKey)
            {
                auto& field = saveMetaField == 1 ? saveExtraTags : saveAuthor;
                if (k == juce::KeyPress::backspaceKey) field = field.dropLastCharacters (1);
                else if (ch >= ' ' && field.length() < 120 && ! k.getModifiers().isCtrlDown() && ! k.getModifiers().isAltDown())
                    field += juce::String::charToString (ch);
                else return false;
                saveReplaceFile = juce::File(); saveError.clear(); dirty = true; repaint(); return true;
            }
            auto letters = saveName.paddedRight (' ', 16).substring (0, 16);
            const auto setLetter = [&] (juce::juce_wchar l)
            {
                saveName = letters.substring (0, saveCursor) + juce::String::charToString (l) + letters.substring (saveCursor + 1);
                saveReplaceFile = juce::File(); saveError.clear();
            };
            if (k == juce::KeyPress::escapeKey)
                saving = false;
            else if (k == juce::KeyPress::returnKey)
                saveNow();
            else if (k == juce::KeyPress::leftKey)
                saveCursor = juce::jmax (0, saveCursor - 1);
            else if (k == juce::KeyPress::rightKey)
                saveCursor = juce::jmin (15, saveCursor + 1);
            else if (k == juce::KeyPress::upKey || k == juce::KeyPress::downKey)
            {
                const int at = juce::jmax (0, alphabet.indexOfChar (letters[saveCursor]));
                const int n = alphabet.length();
                setLetter (alphabet[(at + (k == juce::KeyPress::upKey ? 1 : n - 1)) % n]);
            }
            else if (k == juce::KeyPress::backspaceKey)
            {
                saveCursor = juce::jmax (0, saveCursor - 1);
                letters = saveName.paddedRight (' ', 16).substring (0, 16);
                setLetter (' ');
            }
            else if (ch != 0 && alphabet.containsChar (juce::CharacterFunctions::toUpperCase (ch)))
            {
                setLetter (juce::CharacterFunctions::toUpperCase (ch));
                saveCursor = juce::jmin (15, saveCursor + 1);
            }
            else
                return false;
            if (saving && saveMetaField == 0)
                cursorArea = saveCell (saveCursor);
            dirty = true;
            repaint();
            return true;
        }
        if (searchActive && page != page_model::kPresets)
            searchActive = false;  // left the library: the search box is closed
        if (searchActive)
        {
            if (k == juce::KeyPress::escapeKey || k == juce::KeyPress::returnKey)
                searchActive = false;
            else if (k == juce::KeyPress::backspaceKey)
                librarySearch = librarySearch.dropLastCharacters (1);
            else if (ch >= ' ' && librarySearch.length() < 16)
                librarySearch += juce::String::charToString (ch);
            else
                return true;  // the search keeps every key while it is open
            rescan();
            dirty = true;
            repaint();
            return true;
        }
        if (! listOpen() && page == page_model::kPresets)
        {
            if (k == juce::KeyPress::escapeKey && librarySelectionFile != juce::File())
            {
                librarySelected = -1;
                librarySelectionFile = juce::File();
                deleteArmed = -1;
                cursorArea = {};
                libraryMessage = {};
                dirty = true;
                repaint();
                return true;
            }
            if (k == juce::KeyPress::upKey || k == juce::KeyPress::downKey)
            {
                if (! library.empty())
                    selectLibraryRow (juce::jlimit (0, (int) library.size() - 1,
                        librarySelected + (k == juce::KeyPress::upKey ? -1 : 1)));
                return true;
            }
            if (k == juce::KeyPress::returnKey && librarySelected >= 0)
            {
                loadLibrarySelection();
                return true;
            }
        }
        if (listOpen() && (k == juce::KeyPress::upKey || k == juce::KeyPress::downKey))
        {
            moveListHighlight (k == juce::KeyPress::upKey ? -1 : 1);
            return true;
        }
        if (listOpen() && (k == juce::KeyPress::pageUpKey || k == juce::KeyPress::pageDownKey))
        {
            moveListHighlight (k == juce::KeyPress::pageUpKey ? -8 : 8);
            return true;
        }
        if (listOpen() && listLevel == 1 && (k == juce::KeyPress::rightKey || k == juce::KeyPress::returnKey))
        {
            openListCategory (listCatHighlight);  // the categories: Right or Return opens one
            return true;
        }
        if (listOpen() && listLevel == 2 && k == juce::KeyPress::leftKey)
        {
            // Back to the categories, on the one just left.
            listLevel = 1;
            listCatHighlight = listCategory;
            listCategory = -1;
            listScroll = 0;
            dirty = true;
            repaint();
            return true;
        }
        if (listOpen() && k == juce::KeyPress::returnKey)
        {
            // Return picks the highlight, which starts on the ticked value (A05-5).
            if (auto* p = listParameter())
                pickList (listHighlight >= 0 ? listHighlight : indexOf (p));
            return true;
        }
        if (listOpen() && k == juce::KeyPress::escapeKey)
        {
            closeList();
            return true;
        }
        if (listOpen())
            return true;  // nothing behind an open list answers a key (A05-4)
        if ((page == page_model::kExtras || page == kOptionsPage) && k == juce::KeyPress::escapeKey)
        {
            selectPage (page);  // the panel closes, back to the page under it
            return true;
        }
        if (k == juce::KeyPress::upKey) { moveCursor (0, -1); return true; }
        if (k == juce::KeyPress::downKey) { moveCursor (0, 1); return true; }
        if (k == juce::KeyPress::leftKey) { moveCursor (-1, 0); return true; }
        if (k == juce::KeyPress::rightKey) { moveCursor (1, 0); return true; }
        if (ch == '+' || ch == '=' || ch == '-')
        {
            const int delta = ch == '-' ? -1 : 1;
            if (focusStep)
                focusStep (delta);
            else if (! focusLocked)
                stepParameter (focused, delta);
            dataTurns += delta;
            touchTime = juce::jmax (1u, juce::Time::getMillisecondCounter());
            dirty = true;
            repaint();
            return true;
        }
        if (k == juce::KeyPress::returnKey)
        {
            for (const auto& c : controls)
                if (c.area == cursorArea && c.onClick)
                {
                    auto action = c.onClick;
                    action();
                    dirty = true;
                    repaint();
                    return true;
                }
            return false;
        }
        if (ch >= '1' && ch <= '6')
        {
            audioProcessor.setEditedPart (ch - '1');
            rescan();
            dirty = true;
            repaint();
            return true;
        }
        return false;
    }

    void HardwarePanelView::moveCursor (int dx, int dy)
    {
        // The nearest control in the direction of travel, favouring the straight line.
        const Control* best = nullptr;
        if (cursorArea.isEmpty())
        {
            for (const auto& c : controls)
                if (c.nav) { best = &c; break; }
        }
        else
        {
            const auto from = cursorArea.getCentre();
            long bestScore = 0;
            for (const auto& c : controls)
            {
                if (! c.nav || c.area == cursorArea)
                    continue;
                const auto to = c.area.getCentre();
                const int along = dx != 0 ? (to.x - from.x) * dx : (to.y - from.y) * dy;
                const int across = std::abs (dx != 0 ? to.y - from.y : to.x - from.x);
                if (along <= 0)
                    continue;
                const long score = (long) along + 3L * across;
                if (best == nullptr || score < bestScore)
                {
                    best = &c;
                    bestScore = score;
                }
            }
        }
        if (best != nullptr)
        {
            const Control copy = *best;
            touch (copy);
        }
    }

    void HardwarePanelView::openListFor (const juce::String& engineId)
    {
        stopHold();
        listId = engineId;
        listPartCard = -1;  // the FILTER head cells set it after this
        listHighlight = -1;
        if (auto* p = listParameter())
            listHighlight = indexOf (p);  // Return at once picks the ticked value (A05-5)
        listScroll = -1;  // placed when drawn: the current value in view
        listKeptHighlight = -1;
        // A list of headed groups opens on its categories, the current one
        // highlighted (M82); drawList settles a flat list at level 0.
        listLevel = 0;
        listCategory = -1;
        listCatHighlight = -1;
        if (auto* p = listParameter())
        {
            const auto groups = listGroups (p);
            if (listCascades (groups))
            {
                listLevel = 1;
                listCatHighlight = groupOfIndex (groups, indexOf (p));
            }
        }
        dirty = true;
        repaint();
    }

    void HardwarePanelView::scrollLibraryTo (int thumbY)
    {
        const int maxTop = juce::jmax (0, (int) library.size() - 14);
        const int travel = libraryScrollTrack.getHeight() - libraryScrollThumb.getHeight();
        if (maxTop <= 0 || travel <= 0)
            return;
        const int y = juce::jlimit (libraryScrollTrack.getY(), libraryScrollTrack.getBottom() - libraryScrollThumb.getHeight(),
                                    thumbY - libraryScrollGrab);
        libraryTop = juce::roundToInt ((float) (y - libraryScrollTrack.getY()) * maxTop / travel);
        dirty = true;
        repaint();
    }

    void HardwarePanelView::scrollListTo (int baseY)
    {
        // The thumb's centre goes to the pointer, clamped to the track.
        if (listScrollMax <= 0 || listBar.isEmpty())
            return;
        const float y = (float) un (baseY) - (float) un (listBar.getY()) - (float) listThumbH * 0.5f;
        const float span = (float) (un (listBar.getBottom()) - un (listBar.getY()) - listThumbH);
        listScroll = juce::jlimit (0, listScrollMax, juce::roundToInt (span > 0.0f ? y / span * (float) listScrollMax : 0.0f));
        dirty = true;
        repaint();
    }

    void HardwarePanelView::stopHold()
    {
        if (holdParam != nullptr)
            holdParam->endChangeGesture();
        holdParam = nullptr;
        holdStep = 0;
    }

    void HardwarePanelView::tick (juce::Graphics& gr, int x, int y, juce::Colour colour) const
    {
        // A check mark in one character cell, drawn in the font's own dots.
        static const int dots[][2] = { { 0, 3 }, { 1, 4 }, { 2, 5 }, { 3, 4 }, { 4, 3 }, { 5, 2 }, { 6, 1 } };
        const int s = g.T;
        gr.setColour (colour);
        for (const auto& p : dots)
            gr.fillRect (x + p[0] * s, y + p[1] * s, s, 2 * s);
    }
    std::vector<page_model::ListGroup> HardwarePanelView::listGroups (const juce::RangedAudioParameter* p) const
    {
        // The open list's values in headed groups: the MOD lists and the shapes
        // have heads, every other drop-down is one group without a head.
        if (p == nullptr)
            return {};
        const auto engineId = engineParameterId (p->paramID);
        if (engineId.startsWith ("mod") && engineId.endsWith ("_source"))
            return page_model::modSourceGroups();
        if (engineId.startsWith ("mod") && engineId.endsWith ("_destination"))
            return page_model::modDestinationGroups (audioProcessor.extraOn (AdditionId::PanMod)
                                                     || indexOf (p) == page_model::kPanDestination);
        const int n = valueCount (p);
        if (page_model::k4PHidden && engineId.startsWith ("multi_voice") && engineId.endsWith ("_card"))
            return { { "", 0, page_model::k4PCard }, { "", page_model::k4PCard + 1, n - page_model::k4PCard - 1 } };  // not the 4P card
        auto groups = page_model::listGroupsFor (engineId, n);
        if (groups.empty())
            groups.push_back ({ "", 0, n });
        return groups;
    }

    bool HardwarePanelView::listCascades (const std::vector<page_model::ListGroup>& groups) const
    {
        // Every group headed, and more than one: the list opens on its categories.
        if (groups.size() < 2)
            return false;
        for (const auto& group : groups)
            if (juce::String (group.title).isEmpty())
                return false;
        return true;
    }

    int HardwarePanelView::groupOfIndex (const std::vector<page_model::ListGroup>& groups, int index) const
    {
        for (size_t i = 0; i < groups.size(); ++i)
            if (index >= groups[i].first && index < groups[i].first + groups[i].count)
                return (int) i;
        return groups.empty() ? -1 : 0;
    }

    void HardwarePanelView::openListCategory (int group)
    {
        // Level 2: the category's entries beside its line, the highlight on the
        // current value when it is there, else on the category's first entry.
        auto* p = listParameter();
        if (p == nullptr)
            return;
        const auto groups = listGroups (p);
        if (! listCascades (groups) || group < 0 || group >= (int) groups.size())
            return;
        if (listLevel == 2 && listCategory == group)
            return;
        listLevel = 2;
        listCategory = group;
        listCatHighlight = group;
        const int current = indexOf (p);
        listHighlight = groupOfIndex (groups, current) == group ? current : groups[(size_t) group].first;
        listScroll = -1;
        listKeptHighlight = -1;
        dirty = true;
        repaint();
    }

    void HardwarePanelView::drawList (juce::Graphics& gr)
    {
        // A drop-down's list as one floating layer over the page (M79): its own
        // fill, a dark outer line and a grey border, a shadow, and no rules
        // between entries; the highlight a lit band with a white bar at its left
        // (unlike a table cell's white plate or the cursor's outline), the
        // current value ticked. A list of headed groups cascades (M82/M83): the
        // first layer holds its categories, the opened category's entries stand
        // in a second layer beside its line. Other lists show every value, 12
        // lines at most and the rest scrolled (wheel, bar, keys). Not on the
        // hardware, which only turns a knob.
        auto* p = listParameter();
        if (p == nullptr)
        {
            listId = {};
            return;
        }
        const auto groups = listGroups (p);
        if (groups.empty())
            return;
        const int current = indexOf (p);
        const auto engineId = engineParameterId (p->paramID);
        const bool modList = engineId.startsWith ("mod") && (engineId.endsWith ("_source") || engineId.endsWith ("_destination"));
        const bool pattern = engineId == "arp_pattern";
        const juce::String sectionName = modList ? "slot " + juce::String (engineId.substring (3).getIntValue()) : focusSection;
        const auto openerLabel = focusLabel, openerSection = focusSection;
        const auto close = [this, openerLabel, openerSection]
        {
            listId = {};
            listHighlight = -1;
            listLevel = 0;
            listCategory = -1;
            focusLabel = openerLabel;
            focusSection = openerSection;
        };
        {
            Control c;  // a click outside the window closes it
            c.area = { 0, 0, g.W, g.H };
            c.label = openerLabel;
            c.section = openerSection;
            c.onClick = close;
            controls.push_back (c);
        }
        const auto nameOf = [&] (int index)
        {
            juce::String name;
            if (pattern)
            {
                // The pattern number, as the hardware shows it, then the
                // rhythm as a picture: X a note, . a rest.
                const auto bits = (unsigned) ambika::plugin::arpeggiator_patterns[juce::jlimit (0, (int) ambika::plugin::kNumArpeggiatorPatterns - 1, index)];
                name << juce::String (index + 1).paddedLeft (' ', 2) << "  ";
                for (int s = 0; s < 16; ++s)
                    name << (((bits >> s) & 1u) != 0 ? "X" : ".");
            }
            else if (isVoicePart (p) && index == 0)
                name = "-";
            else
                name = upper (p->getText (p->convertTo0to1 ((float) index), 32));
            return name;
        };

        const bool cascade = listCascades (groups);
        const int currentGroup = groupOfIndex (groups, current);
        if (! cascade)
            listLevel = 0;
        else if (listLevel == 0)
        {
            listLevel = 1;
            listCatHighlight = currentGroup;
        }
        if (listLevel == 2 && (listCategory < 0 || listCategory >= (int) groups.size()))
            listLevel = 1;
        listCatHighlight = juce::jlimit (0, (int) groups.size() - 1, listCatHighlight < 0 ? currentGroup : listCatHighlight);

        constexpr int panelL = 24, panelT = 24, panelR = 984, panelB = 624;
        constexpr int kMaxRows = 12, kMaxSubRows = 16;  // longer lists scroll
        constexpr int kBarW = 8, kShadow = 3, kGap = 4;
        const int in = layout::kInset;
        // A layer's width: whole columns from where it starts, so its edges
        // fall on the panel's column lines (A08-1); `offset` is its start past
        // the column line before it.
        const auto snapWidth = [] (int offset, int need) { return (offset + need + 4 + 59) / 60 * 60 - 4 - offset; };
        const auto columnOffset = [] (int x) { return x - (24 + juce::jmax (0, (x - 24) / 60) * 60); };
        // One layer: the shadow, the dark outer line, its fill and grey border;
        // a click on it does nothing (only its entries act).
        const auto layer = [&] (int x0, int y0, int w, int h, juce::Rectangle<int> anchor)
        {
            fill (gr, kOutline, x0 + kShadow, y0 + kShadow, w, h);
            frame (gr, kOutline, x0 - 1, y0 - 1, w + 2, h + 2);
            fill (gr, kBody, x0, y0, w, h);
            frame (gr, kGrey, x0, y0, w, h);
            Control c;
            c.area = sc (x0, y0, w, h);
            c.label = openerLabel;
            c.section = openerSection;
            c.note = page_model::kListNote;
            c.onClick = [] {};
            controls.push_back (c);
            record (LayoutItem::popup, "list", listId, c.area, sc (x0 + 1, y0 + 1, w - 2, h - 2), anchor);
        };
        // One entry line.
        const auto entry = [&] (int gx, int ty, int lineW, const juce::String& name, bool ticked, bool lit, bool opens)
        {
            if (lit)
            {
                fill (gr, kLit, gx + 1, ty + 2, lineW - 2, kLine - 4);
                fill (gr, kLegend, gx + 1, ty + 2, 2, kLine - 4);
            }
            if (ticked)
                tick (gr, g.q (gx + 5), g.q (ty + 7), ink[kLegend]);
            text (gr, name, gx + 16, ty + 9, kLegend);
            if (opens)
                text (gr, ">", gx + lineW - in - 5, ty + 9, lit ? kLegend : kGrey);
            record (LayoutItem::popupEntry, "list-entries", name, sc (gx, ty, lineW, kLine),
                    sc (gx + 16, ty + 9, width1 (name), 7));
        };

        // The anchor, the cell it opened from (this frame's drop-down of the
        // parameter, the one under the cursor if more than one shows it), at 1x.
        juce::Rectangle<int> listAnchor;
        for (const auto& c : controls)
            if (c.kind == Kind::DropDown && c.param != nullptr && engineIdOf (c.param) == listId
                && (listAnchor.isEmpty() || c.area == cursorArea))
                listAnchor = c.area;
        const bool anchored = ! listAnchor.isEmpty();
        const int ax = anchored ? un (listAnchor.getX()) : kWidth / 2, ay = anchored ? un (listAnchor.getY()) : kHeight / 2;
        const int aw = anchored ? un (listAnchor.getRight()) - ax : 0, ah = anchored ? un (listAnchor.getBottom()) - ay : 0;

        // The first layer's lines: the categories, or every value with a
        // headed group's head first (a small grey label and a rule).
        struct Line { int group, index; };  // index -1: a category or a head
        std::vector<Line> lines;
        int longest = 0;
        for (size_t gi = 0; gi < groups.size(); ++gi)
        {
            const juce::String title (groups[gi].title);
            if (cascade)
            {
                lines.push_back ({ (int) gi, -1 });
                longest = juce::jmax (longest, width1 (title) + 4 + 5);  // and the > mark
                continue;
            }
            if (title.isNotEmpty())
            {
                lines.push_back ({ (int) gi, -1 });
                longest = juce::jmax (longest, width1 (title) - 10 + 14);  // the head and a rule of 8 at least
            }
            for (int i = 0; i < groups[gi].count; ++i)
            {
                lines.push_back ({ (int) gi, groups[gi].first + i });
                longest = juce::jmax (longest, width1 (nameOf (groups[gi].first + i)));
            }
        }
        const int total = (int) lines.size();

        // Where: under the cell; over it when there is no room below; else on
        // the side with more room, with fewer lines shown. Never off the panel.
        const int want = cascade ? total : juce::jmin (total, kMaxRows);
        const int roomBelow = (panelB - (ay + ah) - 2) / kLine, roomAbove = (ay - panelT - 2) / kLine;
        const bool below = roomBelow >= want || (roomAbove < want && roomBelow >= roomAbove);
        const int rows = juce::jmax (1, juce::jmin (want, below ? roomBelow : roomAbove));
        const bool scrolls = ! cascade && total > rows;
        // Wide enough for the tick, the longest line, the inset after it (and
        // the bar), never narrower than the cell.
        const int need = juce::jmax (aw, 48, 16 + longest + in + 4 + (scrolls ? kBarW + 2 : 0));
        const int w = juce::jmin (panelR - panelL, snapWidth (columnOffset (ax), need));
        const int h = 2 + rows * kLine;
        const int x0 = juce::jlimit (panelL, panelR - w, ax);
        // The lines keep the table's: the first starts on the cell's last line.
        const int y0 = juce::jlimit (panelT, panelB - h, below ? ay + ah - 1 : ay - h + 1);

        // The lines shown: on opening the current value sits mid-window; then
        // the keyboard's highlight is kept in view; the wheel and the bar move it.
        const auto keepInView = [&] (const std::vector<Line>& shownLines, int shownRows)
        {
            const int n = (int) shownLines.size();
            const auto lineOf = [&] (int index)
            {
                for (int i = 0; i < n; ++i)
                    if (shownLines[(size_t) i].index == index)
                        return i;
                return 0;
            };
            listScrollMax = juce::jmax (0, n - shownRows);
            if (listScroll < 0)
                listScroll = lineOf (current) - shownRows / 2;
            if (listHighlight >= 0 && listHighlight != listKeptHighlight)
            {
                const int at = lineOf (listHighlight);
                if (at < listScroll)
                    listScroll = at > 0 && shownLines[(size_t) at - 1].index < 0 ? at - 1 : at;  // its group's head with it
                else if (at >= listScroll + shownRows)
                    listScroll = at - shownRows + 1;
            }
            listKeptHighlight = listHighlight;
            listScroll = juce::jlimit (0, listScrollMax, listScroll);
        };
        // A scrolled layer's bar: the track the layer's height, the thumb as
        // long as the share of lines shown, where they are. A click or drag moves it.
        const auto scrollBar = [&] (int lx, int lw, int top, int shownRows, int n)
        {
            const int bx = lx + lw - 1 - kBarW, trackH = shownRows * kLine;
            listThumbH = juce::jmax (16, trackH * shownRows / n);
            const int thumbY = top + (trackH - listThumbH) * listScroll / juce::jmax (1, listScrollMax);
            fill (gr, kField, bx, top, kBarW, trackH);
            fill (gr, listBarDrag ? kLegend : kGrey, bx + 1, thumbY + 1, kBarW - 2, listThumbH - 2);
            listBar = sc (bx, top, kBarW, trackH);
            Control c;  // the bar: handled in mouseDown before the controls
            c.area = listBar;
            c.label = openerLabel;
            c.section = openerSection;
            c.note = page_model::kListNote;
            controls.push_back (c);
        };
        const auto entryControl = [&] (int gx, int ty, int lineW, const juce::String& shown, int index)
        {
            Control c;
            c.area = sc (gx, ty, lineW, kLine);
            c.label = shown.toLowerCase();
            c.section = sectionName;
            c.listEntry = index;
            c.onClick = [this, index] { pickList (index); };
            controls.push_back (c);
        };

        listBar = {};
        if (! cascade)
            keepInView (lines, rows);
        else
        {
            listScrollMax = 0;
            if (listLevel == 1)
                listScroll = 0;
        }
        layer (x0, y0, w, h, listAnchor);
        listArea = sc (x0, y0, w, h);
        const int top = y0 + 1, gx = x0 + 1;
        const int lineW = w - 2 - (scrolls ? kBarW + 1 : 0);
        const int firstLine = cascade ? 0 : listScroll;
        for (int r = 0; r < rows && firstLine + r < total; ++r)
        {
            const auto& line = lines[(size_t) (firstLine + r)];
            const int ty = top + r * kLine;
            const juce::String title (groups[(size_t) line.group].title);
            if (cascade)
            {
                // A category: ticked when it holds the current value; > opens it.
                const bool lit = listLevel == 2 ? line.group == listCategory : line.group == listCatHighlight;
                const auto shown = page_model::fitValue (title, (lineW - 16 - in - 9) / 6);
                entry (gx, ty, lineW, shown, line.group == currentGroup, lit, true);
                Control c;
                c.area = sc (gx, ty, lineW, kLine);
                c.label = shown.toLowerCase();
                c.section = sectionName;
                c.note = "a category: its values open beside it";
                c.listGroup = line.group;
                c.onClick = [this, gi = line.group] { openListCategory (gi); };
                controls.push_back (c);
                continue;
            }
            if (line.index < 0)
            {
                // A group's head: a small grey label and a rule, not a choice.
                const auto shown = title.substring (0, (lineW - 12 - 8) / 6);
                text (gr, shown, gx + 6, ty + 9, kGrey);
                const int ruleX = gx + 6 + width1 (shown) + 6;
                if (ruleX < gx + lineW - in)
                    fill (gr, kLit, ruleX, ty + 12, gx + lineW - in - ruleX, 1);
                record (LayoutItem::text, "list-heads", shown, sc (gx, ty, lineW, kLine), sc (gx + 6, ty + 9, width1 (shown), 7));
                continue;
            }
            const int index = line.index;
            // Room from x + 16 to the inset short of the right edge: the width
            // above always holds the longest name whole (A05-1).
            const auto shown = page_model::fitValue (nameOf (index), (lineW - 16 - in) / 6);
            entry (gx, ty, lineW, shown, index == current, index == listHighlight, false);
            entryControl (gx, ty, lineW, shown, index);
        }
        if (scrolls)
            scrollBar (x0, w, top, rows, total);

        if (! cascade || listLevel != 2)
            return;
        // Level 2: the opened category's entries beside its line, on the side
        // with room, kept inside the panel; a long category scrolls.
        const auto& group = groups[(size_t) listCategory];
        std::vector<Line> sub;
        int subLongest = 0;
        for (int i = 0; i < group.count; ++i)
        {
            sub.push_back ({ listCategory, group.first + i });
            subLongest = juce::jmax (subLongest, width1 (nameOf (group.first + i)));
        }
        const int subTotal = (int) sub.size();
        const int subRows = juce::jmax (1, std::min ({ subTotal, (int) kMaxSubRows, (panelB - panelT - 2) / kLine }));
        const bool subScrolls = subTotal > subRows;
        const int subNeed = juce::jmax (48, 16 + subLongest + in + 4 + (subScrolls ? kBarW + 2 : 0));
        int sx = x0 + w + kGap;
        int sw = juce::jmin (panelR - panelL, snapWidth (columnOffset (sx), subNeed));
        if (sx + sw > panelR)
        {
            sw = juce::jmin (panelR - panelL, snapWidth (0, subNeed));
            sx = x0 - kGap - sw;
        }
        sx = juce::jlimit (panelL, panelR - sw, sx);
        const int sh = 2 + subRows * kLine;
        const int catTop = top + listCategory * kLine;
        const int sy = juce::jlimit (panelT, panelB - sh, catTop - 1);
        keepInView (sub, subRows);
        layer (sx, sy, sw, sh, sc (gx, catTop, lineW, kLine));
        listArea = sc (sx, sy, sw, sh);
        const int stop = sy + 1, sgx = sx + 1;
        const int subLineW = sw - 2 - (subScrolls ? kBarW + 1 : 0);
        for (int r = 0; r < subRows && listScroll + r < subTotal; ++r)
        {
            const int index = sub[(size_t) (listScroll + r)].index;
            const int ty = stop + r * kLine;
            const auto shown = page_model::fitValue (nameOf (index), (subLineW - 16 - in) / 6);
            entry (sgx, ty, subLineW, shown, index == current, index == listHighlight, false);
            entryControl (sgx, ty, subLineW, shown, index);
        }
        if (subScrolls)
            scrollBar (sx, sw, stop, subRows, subTotal);
    }

    juce::Rectangle<int> HardwarePanelView::saveCell (int i) const
    {
        return sc (244 + 30 * i, 213, 28, 20);
    }

    void HardwarePanelView::savePage (juce::Graphics& gr)
    {
        static const juce::String alphabet (" ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-");
        controls.clear();
        drawn.clear();
        libraryScrollArea = {};
        libraryScrollTrack = {};
        libraryScrollThumb = {};
        fill (gr, kPlate, 136, 156, 736, 336);
        key (gr, g.CX (13), g.CY (4), "SAVE", true, Led::On, [this] { saving = false; cursorArea = {}; dirty = true; repaint(); }, {}, "close save window");
        frame (gr, kGrey, 136, 156, 736, 336);
        fill (gr, stripInk ("OPTIONS"), 137, 157, 734, 15);
        const juce::String title = saveMode == SaveMode::Multi    ? juce::String ("SAVE MULTI (ALL SIX PARTS)")
                                   : saveMode == SaveMode::Rename ? "RENAME " + upper (renameFile.getFileNameWithoutExtension())
                                                                  : juce::String ("SAVE ") + preset_sort::fullTypeLabel (saveObjectType()) + " / PART " + juce::String (savePart + 1);
        text (gr, title, 144, 161, kLegend);
        const int nx = 244, ny = 213;
        text (gr, "NAME", 148, ny + 6, kLegend);
        const auto letters = saveName.paddedRight (' ', 16).substring (0, 16);
        for (int i = 0; i < 16; ++i)
        {
            const bool cur = saveMetaField == 0 && i == saveCursor;
            fill (gr, cur ? kLegend : kHeld, nx + 30 * i, ny, 28, 20);
            text (gr, juce::String::charToString (letters[i]), nx + 30 * i + 12, ny + 6, cur ? kPlate : kLegend);
            Control c;
            c.area = saveCell (i);
            c.label = "letter " + juce::String (i + 1);
            c.section = "save";
            c.nav = true;
            c.note = "wheel: the letter";
            c.valueOf = [this, i] { return saveName.paddedRight (' ', 16).substring (i, i + 1); };
            c.onStep = [this, i] (int delta)
            {
                const auto l = saveName.paddedRight (' ', 16).substring (0, 16);
                const int n = alphabet.length();
                const int at = juce::jmax (0, alphabet.indexOfChar (l[i]));
                const int next = ((at + delta) % n + n) % n;
                saveName = l.substring (0, i) + juce::String::charToString (alphabet[next]) + l.substring (i + 1);
                saveCursor = i; saveMetaField = 0;
                saveReplaceFile = juce::File(); saveError.clear();
                dirty = true;
                repaint();
            };
            controls.push_back (c);
        }


        const auto& tags = PresetManager::standardTags();
        if (saveMode != SaveMode::Rename)  // a rename keeps the preset's tags
            text (gr, "TAGS", 148, ny + 50, kLegend);
        for (int i = 0; i < tags.size() && i < 14 && saveMode != SaveMode::Rename; ++i)
        {
            const auto tag = tags[i];
            const bool on = saveTags.contains (tag);
            const int x = nx + (i % 7) * 83, y = ny + 44 + (i / 7) * 24;
            fill (gr, on ? kLegend : kBody, x, y, 79, 16);
            if (! on)
                frame (gr, kLit, x, y, 79, 16);
            text (gr, upper (tag), x + 39, y + 5, on ? kPlate : kLegend, true);
            Control c;
            c.area = sc (x, y, 79, 16);
            if (isCursor (c.area))
                frame (gr, kLegend, x - 2, y - 2, 83, 20);
            c.label = tag.toLowerCase();
            c.section = "save tag";
            c.nav = true;
            c.onClick = [this, tag]
            {
                if (saveTags.contains (tag))
                    saveTags.removeString (tag);
                else
                    saveTags.add (tag);
                dirty = true;
                repaint();
            };
            controls.push_back (c);
        }

        if (saveMode != SaveMode::Rename)
        {
            const SaveMode modes[] { SaveMode::Patch, SaveMode::Sequence, SaveMode::Part, SaveMode::Multi };
            for (int i = 0; i < 4; ++i)
            {
                const auto mode = modes[i];
                const Col col { nx + i * 104, 100, false };
                const int sy = 182;
                cellText (gr, col, sy, preset_sort::fullTypeLabel (preset_sort::scopeChoices[i]),
                          isCursor (sc (col.x, sy, col.w, kLine)), kLegend, mode == saveMode);
                Control c;
                c.area = sc (col.x, sy, col.w, kLine);
                c.label = preset_sort::fullTypeLabel (preset_sort::scopeChoices[i]);
                c.section = "save"; c.nav = true;
                c.onClick = [this, mode] { if (mode != saveMode) openSaveAs (mode); };
                controls.push_back (c);
            }
        }


        const auto trimmed = saveName.trim();
        const auto name = trimmed.isEmpty() ? juce::String ("UNTITLED") : trimmed;
        auto& presets = audioProcessor.presets();
        const auto original = preset_sort::currentInfo (presets, savePart, saveObjectType()).name;
        const auto actualName = name == upper (original).trim() ? original : name;
        const auto file = saveMode == SaveMode::Rename ? renameFile.getSiblingFile (name + renameFile.getFileExtension())
                                                        : preset_sort::destination (presets, saveObjectType(), actualName);
        if (saveMode != SaveMode::Rename)
        {
            for (int i = 1; i <= 2; ++i)
            {
                const int y = 313 + (i - 1) * 30;
                const juce::String label = i == 1 ? "EXTRA TAGS" : "AUTHOR";
                const auto value = i == 1 ? saveExtraTags : saveAuthor;
                text (gr, label, 148, y + 6, kLegend);
                fill (gr, saveMetaField == i ? kField : kHeld, 244, y, 580, 20);
                text (gr, (value + (saveMetaField == i ? "_" : "")).getLastCharacters (90), 250, y + 6, kLegend);
                Control c;
                c.area = sc (148, y, 676, 20); c.label = label; c.section = "save"; c.nav = true;
                c.onClick = [this, i] { saveMetaField = i; dirty = true; repaint(); };
                controls.push_back (c);
            }
        }

        if (saveMode != SaveMode::Rename)
        {
            const auto associated = preset_sort::currentInfo (presets, savePart, saveObjectType());
            text (gr, page_model::fitValue ("CURRENT: " + upper (associated.name) + (preset_sort::currentModified (presets, savePart, saveObjectType()) ? "*" : ""), 75), nx, 374, kLegend);
            key (gr, g.q (680), g.q (419), "SAVE", false, Led::None, [this] { if (saveCanOverwrite) saveCurrentObject(); }, "save", "save to the associated native file",
                 saveCanOverwrite);
        }
        if (saveError.isNotEmpty()) text (gr, page_model::fitValue (upper (saveError), 100), 148, 394, kLegend);
        key (gr, g.q (760), g.q (419), saveMode == SaveMode::Rename ? "RENAME" : (file == saveReplaceFile ? "REPLACE" : "SAVE AS"), false, Led::None, [this] { saveNow(); }, "save",
             "save as: writes a named file");
        key (gr, g.q (840), g.q (419), "CANCEL", false, Led::None, [this] { saving = false; cursorArea = {}; dirty = true; repaint(); },
             "save", "cancel: nothing is written");
    }

    StorageObjectType HardwarePanelView::saveObjectType() const
    {
        switch (saveMode)
        {
            case SaveMode::Patch: return StorageObjectType::Patch;
            case SaveMode::Sequence: return StorageObjectType::Sequence;
            case SaveMode::Multi: return StorageObjectType::Multi;
            default: return StorageObjectType::Program;
        }
    }

    void HardwarePanelView::saveCurrentObject()
    {
        auto& p = audioProcessor.presets();
        if (! saving || saveMode == SaveMode::Rename) return;
        const auto result = preset_sort::overwriteCurrent (p, savePart, saveObjectType());
        if (result.failed()) { saveError = result.getErrorMessage(); dirty = true; repaint(); return; }
        librarySelectionFile = preset_sort::currentInfo (p, savePart, saveObjectType()).file;
        saving = false; cursorArea = {}; rescan(); dirty = true; repaint();
    }

    void HardwarePanelView::openSave() { openSaveAs (SaveMode::Part); }

    void HardwarePanelView::openSaveAs (SaveMode mode)
    {
        // The part is fixed when the page opens: SAVE writes this part, whatever is edited later (UA-010).
        const int part = savePart = saving ? savePart : audioProcessor.editedPart();
        saveMode = mode;
        saveReplaceFile = juce::File();
        saveError.clear();
        searchActive = false;
        // An open OPTIONS or EXTRAS panel closes first, so CANCEL or a save
        // returns to the page under it rather than reopening the panel (M75 A15).
        if ((page == page_model::kExtras || page == kOptionsPage)
            && pageBeforeExtras != page_model::kExtras && pageBeforeExtras != kOptionsPage)
        {
            page = pageBeforeExtras;
            subPage = subPageBeforeExtras;
        }
        auto& presets = audioProcessor.presets();
        const auto info = preset_sort::currentInfo (presets, part, saveObjectType());
        // Start from the current preset's name; with none loaded, the part's program name (both themes alike).
        juce::String startName = info.name.trim();
        if ((startName.isEmpty() || startName == "Init") && saveObjectType() != StorageObjectType::Multi && presets.presetName (part).trim().isNotEmpty())
            startName = presets.presetName (part).trim();
        if (startName.isEmpty()) startName = "Init";
        saveTags.clear();
        juce::StringArray extra;
        for (const auto& tag : preset_sort::soundTags (info))
            if (PresetManager::standardTags().contains (tag, true)) saveTags.add (tag);
            else extra.add (tag);
        saveExtraTags = extra.joinIntoString (", "); saveAuthor = info.author; saveMetaField = 0;
        saveCanOverwrite = mode != SaveMode::Rename && preset_sort::writableCurrent (presets, part, saveObjectType());
        if (mode == SaveMode::Rename && librarySelected >= 0 && librarySelected < (int) library.size())
        {
            renameFile = library[(size_t) librarySelected].file;
            startName = library[(size_t) librarySelected].name;
        }
        saveName = upper (startName).paddedRight (' ', 16).substring (0, 16);
        saving = true;
        saveCursor = 0;
        listId = {};
        cursorArea = saveCell (0);
        dirty = true;
        repaint();
    }

    void HardwarePanelView::saveNow()
    {
        const int part = savePart;
        auto& presets = audioProcessor.presets();
        // A name typed as shown (upper case) keeps the original's case.
        const auto info = preset_sort::currentInfo (presets, part, saveObjectType());
        const auto original = saveMode == SaveMode::Rename ? renameFile.getFileNameWithoutExtension() : info.name;
        auto name = saveName.trim();
        if (name == upper (original).trim())
            name = original;
        if (name.isEmpty())
            return;
        juce::Result result = juce::Result::ok();
        if (saveMode == SaveMode::Rename)
        {
            auto renamedFile = renameFile;
            result = name == original ? juce::Result::ok()
                                      : presets.rename (renameFile, name, &renamedFile);
            if (result.wasOk())
                librarySelectionFile = renamedFile;
        }
        else
        {
            const auto file = preset_sort::destination (presets, saveObjectType(), name);
            if (file.existsAsFile() && saveReplaceFile != file)
            {
                saveReplaceFile = file; saveError = "FILE EXISTS - PRESS REPLACE TO CONFIRM";
                dirty = true; repaint(); return;
            }
            auto tags = saveTags;
            for (const auto& t : juce::StringArray::fromTokens (saveExtraTags, ",", ""))
                if (t.trim().isNotEmpty() && ! tags.contains (t.trim(), true)) tags.add (t.trim());
            result = preset_sort::saveAs (presets, part, saveObjectType(), name, tags, saveAuthor.trim(), info.comment,
                                          file == saveReplaceFile);
            if (result.wasOk()) librarySelectionFile = preset_sort::currentInfo (presets, part, saveObjectType()).file;
        }
        if (result.failed()) { saveError = result.getErrorMessage(); dirty = true; repaint(); return; }
        libraryMessage.clear();
        saving = false;
        cursorArea = {};
        rescan();
        dirty = true;
        repaint();
    }
}
