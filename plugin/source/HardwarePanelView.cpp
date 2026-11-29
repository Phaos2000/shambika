// Modified 2026 by Phaos: new file, part of Shambika (based on eureka).

#include "HardwarePanelView.h"

#include <cstring>
#include <optional>

#include "CharLcd.h"
#include "parameters.h"
#include "PageModel.h"
#include "PluginParameters.h"
#include "Scope.h"
#include "ShambikaHardware.h"

namespace ambika_plugin
{
    namespace
    {
        // The theme's 16 inks (index 0 is transparent).
        constexpr juce::uint32 kInks[16] = {
            0x00000000, 0xff000000, 0xff0a0b0d, 0xff131518, 0xff1c1f23, 0xff272a2e, 0xff474a50, 0xff7a7e85,
            0xfff6f6f2, 0xffffffff, 0xff0b0f04, 0xff1b2607, 0xffb4e61e, 0xff3cdc3c, 0xfff09a1e, 0xffd83a2a,
        };
        enum Ink { kOutline = 1, kPlate = 2, kHeld = 3, kBody = 5, kLit = 6, kGrey = 7, kLegend = 8,
                   kLcdBack = 10, kLcdOff = 11, kLcdOn = 12 };

        constexpr int kFrames = 31;
        constexpr int kTouchMs = 2500;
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
            for (int v = 0; v < kNumVoices; ++v)
            {
                if (id == voiceOutputId (v))
                    return AdditionId::OwnOutputs;
                if (id == voicePoleMixId (v) || id == voiceFlavourId (v))
                    return AdditionId::FourPoleModes;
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
        for (int i = 0; i < 16; ++i)
            ink[i] = juce::Colour (kInks[i]);
        setOpaque (true);
        setWantsKeyboardFocus (true);
        setTitle ("Shambika hardware panel");
        quarters = nearestSize (p.hardwareZoomQuarters());
        loadGeometry();
        rescan();
    }

    HardwarePanelView::~HardwarePanelView() = default;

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
            if (param != nullptr || c.fixedText)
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
        return sizeAt (quarters);
    }

    void HardwarePanelView::loadGeometry()
    {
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
        g.W = 68 * g.U;
        g.H = 42 * g.U;

        const juce::String s = big ? "_1h5x_png" : "_1x_png";
        const auto get = [&s] (const char* base) { return load ((juce::String (base) + s).toRawUTF8()); };
        sprites.knob = get ("knob");
        sprites.knobData = get ("knobdata");
        sprites.key = get ("key");
        sprites.keyDown = get ("keydown");
        sprites.ledOff = get ("ledoff");
        sprites.ledGreen = get ("ledgreen");
        sprites.ledOrange = get ("ledorange");
        sprites.ledRed = get ("ledred");
        sprites.screw = get ("screw");
        sprites.logo = get ("logo");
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
            if (s > quarters && fits (sizeAt (s)))
                return s;
        return kSizes[0];
    }

    void HardwarePanelView::fitToScreen()
    {
        int q = quarters;
        while (q > kSizes[0] && ! fits (sizeAt (q)))
            q = nearestSize (q - 1);
        setSizeQuarters (q, false);
    }

    void HardwarePanelView::setSizeQuarters (int newQuarters, bool remember)
    {
        newQuarters = nearestSize (newQuarters);
        if (remember)
            audioProcessor.setHardwareZoomQuarters (newQuarters);
        if (newQuarters == quarters)
            return;
        quarters = newQuarters;
        loadGeometry();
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
        const int previous = page;
        page = juce::jlimit (0, kOptionsPage, newPage);
        const auto aside = [] (int p) { return p == page_model::kExtras || p == kOptionsPage; };
        if (aside (page) && ! aside (previous))
        {
            pageBeforeExtras = previous;
            subPageBeforeExtras = subPage;
        }
        subPage = newSubPage;
        if (page != page_model::kMod)
            listId = {};  // the source or destination list belongs to the MOD page
        if (page == page_model::kPresets)
            rescan();
        dirty = true;
        repaint();
    }

    void HardwarePanelView::selectPage (int newPage)
    {
        // Pressing the shown page's key again turns to its second page, as on the hardware.
        listId = {};
        const bool twoPages = newPage == page_model::kMod || newPage == page_model::kSeq || newPage == page_model::kMulti;
        if (newPage == page && twoPages)
            showPage (page, 1 - subPage);
        else if (newPage == page && (page == page_model::kExtras || page == kOptionsPage))
            showPage (pageBeforeExtras, subPageBeforeExtras);  // pressed again: back
        else
            showPage (newPage, 0);
    }

    void HardwarePanelView::rescan()
    {
        library.clear();
        for (const auto& info : audioProcessor.presets().scan())  // factory presets included
            library.push_back (info);
        if (libraryTag.isNotEmpty())
            library.erase (std::remove_if (library.begin(), library.end(),
                                           [this] (const PresetInfo& i) { return ! i.tags.contains (libraryTag, true); }),
                           library.end());
        libraryTop = 0;
        librarySelected = -1;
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
        return p->getCurrentValueAsText();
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
        mix (touchTime != 0 && now - touchTime < (juce::uint32) kTouchMs ? 1u : 0u);
        return hash;
    }

    void HardwarePanelView::tick()
    {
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

    juce::Image& HardwarePanelView::sprite (Led led)
    {
        switch (led)
        {
            case Led::Green:  return sprites.ledGreen;
            case Led::Orange: return sprites.ledOrange;
            case Led::Red:    return sprites.ledRed;
            default:          return sprites.ledOff;
        }
    }

    void HardwarePanelView::drawText (juce::Graphics& gr, const juce::String& s, int x, int y, juce::Colour colour,
                                      bool centred) const
    {
        if (centred)
            x -= textWidth (s) >> 1;
        gr.setColour (colour);
        for (int k = 0; k < s.length(); ++k)
        {
            const auto c = s[k];
            const auto rows = char_lcd::glyph (c == '\\' ? (uint8_t) 6 : (uint8_t) juce::jlimit (0, 255, (int) c));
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

    void HardwarePanelView::plateLabel (juce::Graphics& gr, const juce::String& s, int cx, int y, bool active) const
    {
        const int tw = textWidth (s), x0 = cx - (tw >> 1) - g.PAD;
        gr.setColour (ink[active ? kLegend : kGrey]);
        gr.fillRect (x0, y - g.PAD, tw + 2 * g.PAD, g.FH + 2 * g.PAD);
        drawText (gr, s, x0 + g.PAD, y, ink[kPlate], false);
    }

    void HardwarePanelView::section (juce::Graphics& gr, const juce::String& title, int col, int span, int row) const
    {
        head (gr, title, g.colX (col) - g.HK, g.colX (col + span - 1) + g.HK, g.rowY (row) - 2 * g.U);
    }

    void HardwarePanelView::knob (juce::Graphics& gr, int col, int row, juce::RangedAudioParameter* p,
                                  const juce::String& label, const juce::String& sectionName,
                                  const juce::String& fixedValue, const juce::String& note)
    {
        // A fixed value: the knob has no effect here, so it rests at its first
        // position with a grey legend and shows what applies instead.
        // A control the hardware lacks, with its EXTRA off: greyed and locked
        // where it stands, as the pixel theme does.
        const auto addition = controlAddition (p);
        const bool extraOff = addition.has_value() && ! audioProcessor.extraOn (*addition);
        const bool fixed = fixedValue.isNotEmpty() || extraOff;
        const int cx = g.colX (col), cy = g.rowY (row);
        const float v = p != nullptr && (! fixed || extraOff) ? p->getValue() : 0.0f;
        const int frame = juce::jlimit (0, kFrames - 1, juce::roundToInt (v * (kFrames - 1)));
        gr.drawImage (sprites.knob, cx - g.HK, cy - g.HK, g.KN, g.KN, 0, frame * g.KN, g.KN, g.KN);
        const bool isFocused = p != nullptr && p == focused;
        if (isFocused)
            plateLabel (gr, label, cx, cy + 2 * g.U);
        else
            drawText (gr, label, cx, cy + 2 * g.U, ink[p != nullptr && ! fixed ? kLegend : kGrey], true);
        Control c;
        c.area = { cx - g.HK, cy - g.HK, g.KN, g.KN + 2 * g.U + g.FH - g.HK + g.PAD };
        c.param = p;
        c.label = label;
        c.section = sectionName;
        c.fixedText = fixed;
        c.fixedValue = fixedValue.isEmpty() && extraOff ? juce::String ("EXTRA off") : fixedValue;
        c.note = note;
        controls.push_back (c);
    }

    void HardwarePanelView::cardKnob (juce::Graphics& gr, int col, int row, int voice, const juce::String& label,
                                      const juce::String& sectionName)
    {
        // Three positions, SVF, 4P and SMR4; the SMR4 jumper is its own switch
        // (the Multi page's second half, and OPTIONS).
        auto* p = parameter (voiceCardId (voice));
        const int card = page_model::cardOf (storedCardOf (voice));
        const int cx = g.colX (col), cy = g.rowY (row);
        const int frame = juce::roundToInt ((float) card / (float) page_model::kSmr4Card * (float) (kFrames - 1));
        gr.drawImage (sprites.knob, cx - g.HK, cy - g.HK, g.KN, g.KN, 0, frame * g.KN, g.KN, g.KN);
        if (p != nullptr && p == focused)
            plateLabel (gr, label, cx, cy + 2 * g.U);
        else
            drawText (gr, label, cx, cy + 2 * g.U, ink[kLegend], true);
        Control c;
        c.area = { cx - g.HK, cy - g.HK, g.KN, g.KN + 2 * g.U + g.FH - g.HK + g.PAD };
        c.param = p;
        c.label = label;
        c.section = sectionName;
        c.fixedText = true;  // edited through the card, not the stored choice
        c.fixedValue = cardText (voice);
        c.cardVoice = voice;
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
        auto text = voiceCardNames()[card].toLowerCase();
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
        gr.drawImageAt (down ? sprites.keyDown : sprites.key, cx - g.KW / 2, y);
        if (label.isNotEmpty())
            plateLabel (gr, label, cx, y + 2 * g.U, active);
        jassert (textWidth (label) + 2 * g.PAD <= 4 * g.U - g.PAD);  // plates keep to the 4-unit column
        Control c;
        const int w = juce::jmax (g.KW, textWidth (label) + 2 * g.PAD);
        c.area = { cx - w / 2, y - g.U, w, 3 * g.U + g.FH + g.PAD };
        c.label = label;
        c.section = sectionName;
        c.note = note;
        c.onClick = std::move (onClick);
        controls.push_back (c);
    }

    void HardwarePanelView::drawStatic (juce::Graphics& gr)
    {
        // Plate: flat black with a lit edge top and left and a dark edge bottom and right.
        gr.fillAll (ink[kPlate]);
        gr.setColour (ink[kLit]);
        gr.fillRect (0, 0, g.W, g.T);
        gr.fillRect (0, 0, g.T, g.H);
        gr.setColour (ink[kOutline]);
        gr.fillRect (0, g.H - g.T, g.W, g.T);
        gr.fillRect (g.W - g.T, 0, g.T, g.H);
        const int e = g.q (8), f = g.q (24);
        for (auto [x, y] : { std::pair { e, e }, { g.W / 2 - e, e }, { g.W - f, e },
                             { e, g.H - f }, { g.W / 2 - e, g.H - f }, { g.W - f, g.H - f } })
            gr.drawImageAt (sprites.screw, x, y);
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
        for (const auto& lane : lanes[subPage == 1 ? 1 : 0])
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
        const int x0 = g.colX (3) - g.HK, y0 = g.lcdCY() - g.LCDH / 2;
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
        if (focusCard >= 0)
            focusFixed = cardText (focusCard);  // follows the knob while it turns
        const bool recent = dragging != nullptr || cardDrag >= 0 || (touchTime != 0 && now - touchTime < (juce::uint32) kTouchMs);
        if (recent && (focused != nullptr || focusFixed.isNotEmpty() || focusNote.isNotEmpty()))
        {
            lines[0] = (focusSection.isNotEmpty() ? focusSection.toLowerCase() + " " : juce::String()) + focusLabel.toLowerCase();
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
        }
        else
        {
            lines[0] = "part " + juce::String (part + 1) + "  " + audioProcessor.presets().presetName (part).toLowerCase()
                       + (audioProcessor.presets().isModified (part) ? "*" : "");
            const juce::String name = page == kOptionsPage ? juce::String ("options")
                                                           : juce::String (page_model::pageName (page)).toLowerCase();
            const bool twoHalves = page == page_model::kMod || page == page_model::kSeq || page == page_model::kMulti;
            lines[1] = name + (twoHalves ? (subPage == 1 ? " 2/2" : " 1/2") : "");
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
                                                  return p == nullptr ? 0 : juce::roundToInt (p->convertFrom0to1 (p->getValue()));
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
        controls.clear();
        juce::Graphics gr (canvas);
        gr.setImageResamplingQuality (juce::Graphics::lowResamplingQuality);
        drawStatic (gr);
        drawLcd (gr);

        // PART: six keys with an LED and a number plate, in two columns of three.
        const int top = g.lcdCY() - g.LCDH / 2, headY = top - g.q (8);
        const int px = g.colX (0) - g.HK;
        head (gr, "PART", px, g.colX (2) + g.HK, headY);
        const int edited = audioProcessor.editedPart();
        for (int n = 0; n < kNumParts; ++n)
        {
            const int x = px + (n % 2) * 6 * g.U, y = g.lcdCY() + ((n / 2) - 1) * 2 * g.U;
            bool sounding = false;
            for (int v = 0; v < kNumVoices; ++v)
                sounding = sounding || (audioProcessor.voiceOwner (v) == n && voiceLit (v));
            gr.drawImageAt (sprite (n == edited ? Led::Green : sounding ? Led::Orange : Led::Off), x, y - g.LD / 2);
            gr.drawImageAt (n == edited ? sprites.keyDown : sprites.key, x + g.U, y - g.KH / 2);
            plateLabel (gr, juce::String (n + 1), x + g.q (60), y - (g.FH >> 1));
            Control c;
            c.area = { x, y - g.KH / 2, g.q (72), g.KH };
            c.label = "part " + juce::String (n + 1);
            c.onClick = [this, n] { audioProcessor.setEditedPart (n); rescan(); dirty = true; repaint(); };
            controls.push_back (c);
        }

        // The right block: the logo on the rule, SIZE, the DATA knob and VIEW.
        const int rx = g.colX (13) - g.HK;
        gr.setColour (ink[kLegend]);
        gr.fillRect (rx, headY, g.colX (15) + g.HK - rx, g.T);
        gr.drawImageAt (sprites.logo, rx, headY - g.q (4) - sprites.logo.getHeight());
        gr.drawImageAt (sprites.knobData, g.colX (14) - g.HK, g.lcdCY() - g.HK);
        drawText (gr, "DATA", g.colX (14), g.lcdCY() + 2 * g.U, ink[kLegend], true);
        {
            Control c;
            c.area = { g.colX (14) - g.HK, g.lcdCY() - g.HK, g.KN, g.KN };
            c.label = "data";
            c.note = "data: edits the control touched last";
            controls.push_back (c);
        }
        const int keyY = g.lcdCY() - g.KH / 2;
        key (gr, g.colX (13), keyY, "SIZE", false, Led::None,
             [this] { setSizeQuarters (nextFittingSize()); }, {}, "size: 0.75x, 1x, 1.5x, 2x, as far as the screen allows (not on the hardware)");
        key (gr, g.colX (15), keyY, "VIEW", viewOn, viewOn ? Led::Green : Led::Off,
             [this] { setView (! viewOn); viewPressTime = juce::jmax (1u, juce::Time::getMillisecondCounter()); }, {},
             "view: scope. tap keeps, hold peeks");

        drawPage (gr);
        if (page == page_model::kMod && listId.isNotEmpty())
            drawModList (gr);

        // Row 3: PART SETUP, then the PAGE and PROGRAM keys.
        section (gr, "PART SETUP", 0, 8, 3);
        const char* setupIds[8] = { "part_polyphony", "part_legato", "part_volume", "part_pan",
                                    "part_portamento", "part_octave", "part_tuning", "part_spread" };
        const char* setupLabels[8] = { "VOICING", "LEGATO", "VOLUME", "PAN", "GLIDE", "OCTAVE", "TUNE", "SPREAD" };
        for (int i = 0; i < 8; ++i)
            knob (gr, i, 3, partParameter (setupIds[i]), setupLabels[i], "part");

        const int y3 = g.rowY (3);
        section (gr, "PAGE", 8, 4, 3);
        section (gr, "SETUP", 12, 2, 3);
        struct PageKeyDef { const char* label; int page; };
        const PageKeyDef keys[6] = { { "SYNTH", page_model::kSynth }, { "MOD", page_model::kMod },
                                     { "SEQ", page_model::kSeq }, { "MULTI", page_model::kMulti },
                                     { "OPTIONS", kOptionsPage }, { "EXTRAS", page_model::kExtras } };
        for (int i = 0; i < 6; ++i)
        {
            const bool on = page == keys[i].page;
            const int target = keys[i].page;
            key (gr, g.colX (8 + i), y3, keys[i].label, on, on ? (subPage == 1 ? Led::Orange : Led::Green) : Led::Off,
                 [this, target] { selectPage (target); });
        }
        section (gr, "PROGRAM", 14, 2, 3);
        key (gr, g.colX (14), y3, "LIBRARY", page == page_model::kPresets,
             page == page_model::kPresets ? Led::Green : Led::Off, [this] { selectPage (page_model::kPresets); });
        key (gr, g.colX (15), y3, "SAVE", false, Led::None, [this] { savePreset(); });

        syncAccessibility();
        dirty = false;
    }

    void HardwarePanelView::drawPage (juce::Graphics& gr)
    {
        switch (page)
        {
            case page_model::kSynth:   synthPage (gr); break;
            case page_model::kMod:     modPage (gr); break;
            case page_model::kSeq:     seqPage (gr); break;
            case page_model::kMulti:   multiPage (gr); break;
            case page_model::kExtras:  extrasPage (gr); break;
            case page_model::kPresets: libraryPage (gr); break;
            case kOptionsPage:         optionsPage (gr); break;
            default: break;
        }
    }

    void HardwarePanelView::synthPage (juce::Graphics& gr)
    {
        const bool smr4 = page_model::partOnSmr4 (audioProcessor.editedPart(), [this] (const juce::String& id)
        {
            auto* p = parameter (id);
            return p != nullptr ? juce::roundToInt (p->convertFrom0to1 (p->getValue())) : 0;
        });
        const auto row = [&] (const juce::String& title, const juce::String& sectionName, int col, int r,
                              std::initializer_list<std::pair<const char*, const char*>> knobs, int span = 0)
        {
            section (gr, title, col, span > 0 ? span : (int) knobs.size(), r);
            int i = 0;
            for (const auto& [id, label] : knobs)
            {
                const bool lpOnly = smr4 && juce::String (id) == "filter_mode";
                knob (gr, col + i++, r, partParameter (id), label, sectionName, lpOnly ? "lp" : "",
                      lpOnly ? "smr4: low-pass only, as on the hardware" : "");
                if (lpOnly)
                    controls.back().description = page_model::kSmr4ModeNote;
            }
        };
        row ("OSC 1", "osc 1", 0, 0, { { "osc1_shape", "SHAPE" }, { "osc1_parameter", "PARAM" },
                                       { "osc1_range", "RANGE" }, { "osc1_tune", "TUNE" } });
        row ("OSC 2", "osc 2", 4, 0, { { "osc2_shape", "SHAPE" }, { "osc2_parameter", "PARAM" },
                                       { "osc2_range", "RANGE" }, { "osc2_tune", "TUNE" } });
        row ("MIXER", "mixer", 8, 0, { { "mix_balance", "BALANCE" }, { "mix_operator", "XMOD" },
                                       { "mix_amount", "AMOUNT" }, { "mix_sub_shape", "SUB" },
                                       { "mix_sub_level", "SUB LVL" }, { "mix_noise", "NOISE" },
                                       { "mix_fuzz", "FUZZ" }, { "mix_crush", "CRUSH" } });
        row ("FILTER", "filter", 0, 1, { { "filter_cutoff", "CUTOFF" }, { "filter_resonance", "RESO" },
                                         { "filter_mode", "MODE" }, { "filter_env", "ENV 2" },
                                         { "filter_lfo", "LFO 2" } });
        row ("VOICE LFO", "voice lfo", 5, 1, { { "voice_lfo_shape", "SHAPE" }, { "voice_lfo_rate", "RATE" } });
        for (int n = 1; n <= 3; ++n)
        {
            const juce::String e = "env" + juce::String (n), l = "lfo" + juce::String (n);
            const int col = n == 2 ? 0 : 7, r = n == 1 ? 1 : 2;
            section (gr, "ENV " + juce::String (n), col, 4, r);
            section (gr, "LFO " + juce::String (n), col + 4, 3, r);
            const juce::String sec = "env " + juce::String (n);
            knob (gr, col + 0, r, partParameter (e + "_attack"), "ATTACK", sec);
            knob (gr, col + 1, r, partParameter (e + "_decay"), "DECAY", sec);
            knob (gr, col + 2, r, partParameter (e + "_sustain"), "SUSTAIN", sec);
            knob (gr, col + 3, r, partParameter (e + "_release"), "RELEASE", sec);
            const juce::String lsec = "lfo " + juce::String (n);
            knob (gr, col + 4, r, partParameter (l + "_shape"), "SHAPE", lsec);
            knob (gr, col + 5, r, partParameter (l + "_rate"), "RATE", lsec);
            knob (gr, col + 6, r, partParameter (l + "_sync"), "TRIG", lsec);
        }
        section (gr, "OUT", 14, 2, 2);
        knob (gr, 14, 2, parameter (kOutputGainId), "GAIN", "output");
    }

    void HardwarePanelView::modPage (juce::Graphics& gr)
    {
        // R18-3: columns 14-15 hold the page's own keys, so every row runs the full
        // panel width: the two halves below on both halves, the lists above on 1/2.
        section (gr, "HALF", 14, 2, 2);
        for (int h = 0; h < 2; ++h)
            key (gr, g.colX (14 + h), g.rowY (2), h == 0 ? "SLOTS" : "MODS", subPage == h,
                 subPage == h ? (h == 1 ? Led::Orange : Led::Green) : Led::Off,
                 [this, h] { showPage (page_model::kMod, h); }, "half",
                 h == 0 ? "the 14 modulation slots (1/2)" : "the four modifiers (2/2)");
        if (subPage == 0)
        {
            const char* roles[3] = { "_source", "_destination", "_amount" };
            const char* titles[3] = { "SOURCE", "DESTINATION", "AMOUNT" };
            int slot = 1;  // the slot touched last
            for (int r = 0; r < 3; ++r)
            {
                section (gr, titles[r], 0, 14, r);
                for (int s = 0; s < 14; ++s)
                {
                    auto* p = partParameter ("mod" + juce::String (s + 1) + roles[r]);
                    knob (gr, s, r, p, juce::String (s + 1), "slot " + juce::String (s + 1));
                    if (p != nullptr && p == focused)
                        slot = s + 1;
                }
            }
            // R18-2: the slot numbers are print, as under every knob; the lists of every
            // value open from two keys (a plug-in convenience).
            const juce::String n (slot);
            section (gr, "LIST", 14, 2, 0);
            key (gr, g.colX (14), g.rowY (0), "SOURCE", false, Led::None, [this, n] { openListFor ("mod" + n + "_source"); },
                 "list", "every source for slot " + n + " (plug-in)");
            key (gr, g.colX (15), g.rowY (0), "DEST", false, Led::None, [this, n] { openListFor ("mod" + n + "_destination"); },
                 "list", "every destination for slot " + n + " (plug-in)");
            return;
        }
        // R07-1: one section per modifier (IN 1, OP, IN 2), as the pixel MODIFIER boxes,
        // four columns apart like the synth page's sections.
        const char* roles[3] = { "_in1", "_operator", "_in2" };
        const char* labels[3] = { "IN 1", "OP", "IN 2" };
        for (int m = 0; m < 4; ++m)
        {
            const juce::String n (m + 1);
            section (gr, "MODIFIER " + n, 4 * m, 3, 0);
            for (int r = 0; r < 3; ++r)
                knob (gr, 4 * m + r, 0, partParameter ("modifier" + n + roles[r]), labels[r], "modifier " + n);
        }
    }

    void HardwarePanelView::seqPage (juce::Graphics& gr)
    {
        const int part = audioProcessor.editedPart();
        const auto steps = [&] (int r, const juce::String& title, const juce::String& prefix, const juce::String& sec, int sequence)
        {
            section (gr, title, 0, 16, r);
            const int playing = sequence >= 0 ? audioProcessor.currentStep (part, sequence) : -1;
            for (int i = 0; i < 16; ++i)
            {
                knob (gr, i, r, partParameter (prefix + juce::String (i + 1)), juce::String (i + 1), sec);
                if (sequence >= 0)  // one LED per step right of its number, lit on the playing step
                    gr.drawImageAt (sprite (i == playing ? Led::Green : Led::Off), g.colX (i) + g.U,
                                    g.rowY (r) + 2 * g.U + (g.FH >> 1) - g.LD / 2);
            }
        };
        if (subPage == 1)
        {
            // One step per column: its note, velocity and gate. A gate key steps
            // rest -> note -> tie (LED off, green, orange), as the pixel PATTERN does.
            steps (0, "NOTES", "pattern_note", "note", 2);
            steps (1, "VELOCITY", "pattern_velocity", "velocity", 2);
            section (gr, "GATE", 0, 16, 2);
            for (int i = 0; i < 16; ++i)
            {
                const juce::String step (i + 1);
                auto* gateParam = partParameter ("pattern_gate" + step);
                auto* tieParam = partParameter ("pattern_legato" + step);
                const bool gate = gateParam != nullptr && gateParam->getValue() > 0.5f;
                const bool tie = gate && tieParam != nullptr && tieParam->getValue() > 0.5f;
                key (gr, g.colX (i), g.rowY (2), step, false, tie ? Led::Orange : gate ? Led::Green : Led::Off,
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
        section (gr, "LENGTH", 0, 3, 0);
        knob (gr, 0, 0, partParameter ("seq1_length"), "SEQ 1", "length");
        knob (gr, 1, 0, partParameter ("seq2_length"), "SEQ 2", "length");
        knob (gr, 2, 0, partParameter ("pattern_length"), "NOTES", "length");
        section (gr, "ARPEGGIATOR", 4, 5, 0);
        knob (gr, 4, 0, partParameter ("arp_mode"), "MODE", "arp");
        knob (gr, 5, 0, partParameter ("arp_direction"), "DIR", "arp");
        knob (gr, 6, 0, partParameter ("arp_octave"), "OCTAVE", "arp");
        knob (gr, 7, 0, partParameter ("arp_pattern"), "PATTERN", "arp");
        knob (gr, 8, 0, partParameter ("arp_divider"), "DIVIDER", "arp");
        // The internal clock (the hardware's multi page) and the part's raga.
        section (gr, "CLOCK", 10, 1, 0);
        knob (gr, 10, 0, parameter (kTempoId), "BPM", "clock");
        section (gr, "SCALE", 12, 1, 0);
        knob (gr, 12, 0, partParameter ("part_raga"), "RAGA", "scale");
        steps (1, "SEQUENCE 1", "seq1_step", "seq 1", 0);
        steps (2, "SEQUENCE 2", "seq2_step", "seq 2", 1);
    }

    void HardwarePanelView::multiPage (juce::Graphics& gr)
    {
        if (subPage == 0)
        {
            section (gr, "VOICE TO PART", 0, 6, 0);
            section (gr, "FILTER CARD", 0, 6, 1);
            section (gr, "OUTPUT", 0, 6, 2);
            for (int v = 0; v < kNumVoices; ++v)
            {
                const juce::String label = "VOICE " + juce::String (v + 1), sec = "voice " + juce::String (v + 1);
                knob (gr, v, 0, parameter (voicePartId (v)), label, sec);
                cardKnob (gr, v, 1, v, label, sec);
                knob (gr, v, 2, parameter (voiceOutputId (v)), label, sec);
            }
            section (gr, "MIDI CHANNEL", 7, 6, 0);
            section (gr, "KEY LOW", 7, 6, 1);
            section (gr, "KEY HIGH", 7, 6, 2);
            for (int p = 0; p < kNumParts; ++p)
            {
                const juce::String label = "PART " + juce::String (p + 1), sec = "part " + juce::String (p + 1);
                knob (gr, 7 + p, 0, parameter (partChannelId (p)), label, sec);
                knob (gr, 7 + p, 1, parameter (partKeyLowId (p)), label, sec);
                knob (gr, 7 + p, 2, parameter (partKeyHighId (p)), label, sec);
            }
            section (gr, "VOICES", 14, 2, 0);
            knob (gr, 14, 0, parameter (kVoiceModeId), "MODE", "voices");
            knob (gr, 15, 0, parameter (kUnisonId), "UNISON", "voices");
            return;
        }
        section (gr, "POLE MIX", 0, 6, 0);
        section (gr, "FLAVOUR", 0, 6, 1);
        section (gr, "SMR4 JUMPER", 0, 6, 2);
        for (int v = 0; v < kNumVoices; ++v)
        {
            const juce::String label = "VOICE " + juce::String (v + 1), sec = "voice " + juce::String (v + 1);
            // Pole mix and flavour act only on a 4P card with 4P MODES on; elsewhere they are
            // drawn as the synth page draws a knob with no effect (grey legend, first position).
            const int stored = storedCardOf (v);
            const bool fourP = page_model::cardOf (stored) == page_model::k4PCard && audioProcessor.extraOn (AdditionId::FourPoleModes);
            knob (gr, v, 0, parameter (voicePoleMixId (v)), label, sec, fourP ? juce::String() : "no effect", "only on a 4p card");
            knob (gr, v, 1, parameter (voiceFlavourId (v)), label, sec, fourP ? juce::String() : "no effect", "only on a 4p card");
            // The jumper: lit = 2-pole. No LED and a grey plate on a voice without an SMR4 card.
            const bool smr4 = page_model::cardOf (stored) == page_model::kSmr4Card, on = page_model::jumperOf (stored);
            key (gr, g.colX (v), g.rowY (2), label, on, smr4 ? (on ? Led::Green : Led::Off) : Led::None,
                 [this, v, on] { setJumper (v, ! on); }, sec + " 2-pole",
                 smr4 ? "jumper: 2-pole 12 db/oct, else 24 db/oct" : "no smr4 card on this voice", smr4);
            if (smr4)
                controls.back().description = page_model::kJumperNote;
        }
    }

    void HardwarePanelView::extrasPage (juce::Graphics& gr)
    {
        const auto& rows = page_model::extrasRows();
        const bool master = audioProcessor.extrasMasterOn();
        section (gr, "EXTRAS", 0, 1, 0);
        section (gr, "SET ALL", 2, 3, 0);
        int col = 0, r = 0;
        for (const auto& row : rows)
        {
            auto* p = parameter (row.hostId);
            const bool on = p != nullptr && p->getValue() >= 0.5f;
            const bool isMaster = row.id == AdditionId::Count;
            if (! isMaster && col == 0 && r == 0)
            {
                r = 1;
                section (gr, "ADDITIONS", 0, (int) rows.size() - 1, 1);
            }
            key (gr, g.colX (col), g.rowY (r), isMaster ? juce::String ("MASTER") : row.label, on,
                 on ? (isMaster || master ? Led::Green : Led::Orange) : Led::Off,
                 [this, p]
                 {
                     if (p == nullptr)
                         return;
                     p->beginChangeGesture();
                     p->setValueNotifyingHost (p->getValue() >= 0.5f ? 0.0f : 1.0f);
                     p->endChangeGesture();
                 },
                 "extras", row.lcdNote);
            controls.back().description = row.description;
            col = isMaster ? 0 : col + 1;
        }
        key (gr, g.colX (2), g.rowY (0), page_model::kHardwareButton, false, Led::None,
             [this] { audioProcessor.setAllExtras (false); }, "extras", "every extra off: plays as the hardware");
        key (gr, g.colX (3), g.rowY (0), page_model::kAllOnButton, false, Led::None,
             [this] { audioProcessor.setAllExtras (true); }, "extras", "every extra on");
        key (gr, g.colX (4), g.rowY (0), "DEFAULT", false, Led::None,
             [this] { audioProcessor.saveExtrasAsDefault(); }, "extras", "saved as the default for new instances");
    }

    void HardwarePanelView::optionsPage (juce::Graphics& gr)
    {
        section (gr, "THEME", 0, 2, 0);
        key (gr, g.colX (0), g.rowY (0), "PIXEL", false, Led::Off,
             [this] { if (onThemeRequest) onThemeRequest (themes::pixel); }, "theme", "pixel faceplate");
        key (gr, g.colX (1), g.rowY (0), "PANEL", true, Led::Green, [] {}, "theme", "hardware panel");
        // A size too large for this screen is greyed and does nothing, so the
        // OPTIONS and SIZE keys always stay on the screen.
        section (gr, "SIZE", 3, kNumSizes, 0);
        const char* sizes[kNumSizes] = { "0.75X", "1X", "1.5X", "2X" };
        for (int i = 0; i < kNumSizes; ++i)
        {
            const int s = kSizes[i];
            const bool fitsHere = fits (sizeAt (s));
            key (gr, g.colX (3 + i), g.rowY (0), sizes[i], quarters == s, quarters == s ? Led::Green : Led::Off,
                 [this, s, fitsHere] { if (fitsHere) setSizeQuarters (s); }, "size",
                 fitsHere ? juce::String() : juce::String ("too large for this screen"), fitsHere);
        }
        section (gr, "OVERSAMPLING", 8, 2, 0);
        for (int i = 0; i < 2; ++i)
        {
            const int factor = i == 0 ? 2 : 4;
            const bool on = audioProcessor.oversampling() == factor;
            key (gr, g.colX (8 + i), g.rowY (0), juce::String (factor) + "X", on, on ? Led::Green : Led::Off,
                 [this, factor] { audioProcessor.setOversampling (factor); dirty = true; repaint(); },
                 "oversampling", "filter oversampling " + juce::String (factor) + "x");
        }
        // The SMR4 jumper of every voice at once (per voice: the Multi page,
        // second half). Lit when every SMR4 card agrees.
        section (gr, "SMR4 JUMPER", 11, 2, 0);
        int smr4Cards = 0, twoPole = 0;
        for (int v = 0; v < kNumVoices; ++v)
            if (const int stored = storedCardOf (v); page_model::cardOf (stored) == page_model::kSmr4Card)
            {
                ++smr4Cards;
                twoPole += page_model::jumperOf (stored) ? 1 : 0;
            }
        for (int i = 0; i < 2; ++i)
        {
            const bool on = smr4Cards > 0 && (i == 1 ? twoPole == smr4Cards : twoPole == 0);
            key (gr, g.colX (11 + i), g.rowY (0), i == 0 ? "4-POLE" : "2-POLE", on, on ? Led::Green : Led::Off,
                 [this, i] { for (int v = 0; v < kNumVoices; ++v) setJumper (v, i == 1); }, "smr4 jumper",
                 i == 0 ? "every smr4 card: 24 db/oct (4th stage)" : "every smr4 card: 12 db/oct (2nd stage)");
            controls.back().description = page_model::kJumperNote;
        }
    }

    void HardwarePanelView::libraryPage (juce::Graphics& gr)
    {
        // Row 0: the tag keys. Rows 1 and 2: the list window, and its actions.
        section (gr, "TAGS", 0, 15, 0);
        key (gr, g.colX (0), g.rowY (0), "ALL", libraryTag.isEmpty(), libraryTag.isEmpty() ? Led::Green : Led::Off,
             [this] { libraryTag = {}; rescan(); dirty = true; repaint(); }, "tag");
        const auto& tags = PresetManager::standardTags();
        for (int i = 0; i < tags.size() && i < 14; ++i)
        {
            const auto tag = tags[i];
            const bool on = libraryTag == tag;
            key (gr, g.colX (1 + i), g.rowY (0), upper (tag), on, on ? Led::Green : Led::Off,
                 [this, tag] { libraryTag = libraryTag == tag ? juce::String() : tag; rescan(); dirty = true; repaint(); },
                 "tag");
        }
        drawList (gr);
        section (gr, "ACTIONS", 13, 3, 1);
        key (gr, g.colX (13), g.rowY (1), "LOAD", false, Led::None, [this]
        {
            if (librarySelected >= 0 && librarySelected < (int) library.size())
                audioProcessor.presets().load (audioProcessor.editedPart(), library[(size_t) librarySelected].file);
        }, "library");
        key (gr, g.colX (14), g.rowY (1), "UP", false, Led::None,
             [this] { libraryTop = juce::jmax (0, libraryTop - 30); dirty = true; repaint(); }, "library");
        key (gr, g.colX (15), g.rowY (1), "DOWN", false, Led::None, [this]
        {
            if (libraryTop + 30 < (int) library.size())
                libraryTop += 30;
            dirty = true;
            repaint();
        }, "library");
        key (gr, g.colX (13), g.rowY (2), "INIT", false, Led::None,
             [this] { audioProcessor.presets().initialise (audioProcessor.editedPart()); }, "library");
        key (gr, g.colX (14), g.rowY (2), "RESCAN", false, Led::None, [this] { rescan(); dirty = true; repaint(); },
             "library");
    }

    void HardwarePanelView::drawList (juce::Graphics& gr)
    {
        // A window recessed like the display, three columns of ten names.
        const int x0 = g.colX (0) - g.HK, x1 = g.colX (11) + g.HK;
        const int y0 = g.rowY (1) - 2 * g.U - g.FH - g.q (3), y1 = g.rowY (2) + 2 * g.U + g.FH + g.PAD;
        const int W = x1 - x0, H = y1 - y0, T = g.T;
        gr.setColour (ink[kHeld]);
        gr.fillRect (x0, y0, W, H);
        gr.setColour (ink[kOutline]);
        gr.fillRect (x0, y0, W, T);
        gr.fillRect (x0, y0, T, H);
        gr.setColour (ink[kLit]);
        gr.fillRect (x0, y0 + H - T, W, T);
        gr.fillRect (x0 + W - T, y0, T, H);
        const int colW = (W - 2 * g.U) / 3, lineH = (H - 2 * g.U) / 10;
        for (int i = 0; i < 30; ++i)
        {
            const int index = libraryTop + i;
            if (index >= (int) library.size())
                break;
            const auto& info = library[(size_t) index];
            const int x = x0 + g.U + (i / 10) * colW, y = y0 + g.U + (i % 10) * lineH;
            const juce::String name = upper (info.name).substring (0, (colW - g.U) / g.FA);
            if (index == librarySelected)
            {
                gr.setColour (ink[kLegend]);
                gr.fillRect (x - g.PAD, y - g.PAD, colW - g.U, g.FH + 2 * g.PAD);
                drawText (gr, name, x, y, ink[kPlate], false);
            }
            else
            {
                drawText (gr, name, x, y, ink[info.factory ? kGrey : kLegend], false);
            }
            Control c;
            c.area = { x - g.PAD, y - g.PAD, colW - g.U, lineH };
            c.label = info.name;
            c.section = "library";
            c.onClick = [this, index] { librarySelected = index; dirty = true; repaint(); };
            controls.push_back (c);
        }
    }

    void HardwarePanelView::paint (juce::Graphics& gr)
    {
        gr.setImageResamplingQuality (juce::Graphics::lowResamplingQuality);
        if (dirty || canvas.isNull())
        {
            render();
            if (quarters == 8)
                doubleInto (canvas, scaledCanvas);
            else if (quarters == 3)
                halveInto (canvas, scaledCanvas);
            else
                scaledCanvas = {};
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
        return quarters == 8 ? juce::Point<int> (p.x / 2, p.y / 2) : quarters == 3 ? p * 2 : p;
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
        jassert (c.note.length() <= 40);  // the hardware display has 40 columns
        focusLabel = c.label;
        focusSection = c.section;
        focusNote = c.note;
        focusFixed = c.fixedText ? c.fixedValue : juce::String();
        focusCard = c.cardVoice;
        touchTime = juce::Time::getMillisecondCounter();
        if (touchTime == 0)
            touchTime = 1;
        dirty = true;
        repaint();
    }

    void HardwarePanelView::setNormalised (juce::RangedAudioParameter* p, float v)
    {
        if (p == nullptr)
            return;
        v = juce::jlimit (0.0f, 1.0f, v);
        // The added values stay out of reach while their EXTRA is off; a
        // value already there can still be turned back.
        if (const int hardwareMax = hardwareMaxIndex (audioProcessor, p); hardwareMax >= 0)
        {
            const int now = juce::roundToInt (p->convertFrom0to1 (p->getValue()));
            v = juce::jmin (v, p->convertTo0to1 ((float) juce::jmax (hardwareMax, now)));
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
        const auto& range = p->getNormalisableRange();
        const float step = range.interval > 0.0f ? range.interval : (range.end - range.start) / 100.0f;
        const float now = p->convertFrom0to1 (p->getValue());
        p->beginChangeGesture();
        setNormalised (p, p->convertTo0to1 (range.snapToLegalValue (juce::jlimit (range.start, range.end, now + (float) delta * step))));
        p->endChangeGesture();
    }

    void HardwarePanelView::mouseDown (const juce::MouseEvent& e)
    {
        grabKeyboardFocus();
        const auto* c = controlAt (toBase (e.getPosition()));
        if (c == nullptr)
            return;
        touch (*c);
        if (c->label == "data")
        {
            dataDrag = true;
            dataSteps = 0;
            dragStartY = e.y;
            if (focused != nullptr)
                focused->beginChangeGesture();
            return;
        }
        if (c->onClick)
        {
            auto action = c->onClick;  // the handler may rebuild the controls
            action();
            dirty = true;
            repaint();
            return;
        }
        if (c->cardVoice >= 0 && c->param != nullptr)
        {
            cardDrag = c->cardVoice;
            cardDragStart = page_model::cardOf (storedCardOf (cardDrag));
            dragStartY = e.y;
            c->param->beginChangeGesture();
            return;
        }
        if (c->param != nullptr && ! c->fixedText)
        {
            dragging = c->param;
            dragStart = dragging->getValue();
            dragStartY = e.y;
            dragging->beginChangeGesture();
        }
    }

    void HardwarePanelView::mouseDrag (const juce::MouseEvent& e)
    {
        const float pixels = 200.0f * (float) quarters / 4.0f;
        if (dataDrag)
        {
            // The encoder: one step per kStepDragPixels at 1x, applied to the control touched last.
            const int steps = juce::roundToInt ((float) (dragStartY - e.y) / ((float) page_model::kStepDragPixels * (float) quarters / 4.0f));
            if (focusCard >= 0 && steps != dataSteps)
            {
                setCard (focusCard, page_model::cardOf (storedCardOf (focusCard)) + steps - dataSteps);
                dataSteps = steps;
                touchTime = juce::jmax (1u, juce::Time::getMillisecondCounter());
            }
            else if (focused != nullptr && steps != dataSteps)
            {
                const auto& range = focused->getNormalisableRange();
                const float step = range.interval > 0.0f ? range.interval : (range.end - range.start) / 100.0f;
                const float now = focused->convertFrom0to1 (focused->getValue());
                const float next = range.snapToLegalValue (juce::jlimit (range.start, range.end, now + (float) (steps - dataSteps) * step));
                setNormalised (focused, focused->convertTo0to1 (next));
                dataSteps = steps;
                touchTime = juce::jmax (1u, juce::Time::getMillisecondCounter());
            }
            return;
        }
        if (cardDrag >= 0)
        {
            // A stepped knob: one card per kStepDragPixels at 1x.
            const int moved = juce::roundToInt ((float) (dragStartY - e.y) / ((float) page_model::kStepDragPixels * (float) quarters / 4.0f));
            setCard (cardDrag, cardDragStart + moved);
            touchTime = juce::jmax (1u, juce::Time::getMillisecondCounter());
            return;
        }
        if (dragging == nullptr)
            return;
        if (const int values = steppedValues (dragging); values > 0)
        {
            // A stepped knob: one value per kStepDragPixels at 1x; shift changes nothing.
            const auto& range = dragging->getNormalisableRange();
            const float stepPixels = (float) page_model::kStepDragPixels * (float) quarters / 4.0f;
            const int moved = (int) std::floor ((float) (dragStartY - e.y) / stepPixels + 0.5f);
            const float step = range.interval > 0.0f ? range.interval : 1.0f;
            const float start = dragging->convertFrom0to1 (dragStart);
            const float next = range.snapToLegalValue (juce::jlimit (range.start, range.end, start + (float) moved * step));
            if (std::abs (dragging->convertTo0to1 (next) - dragging->getValue()) > 1.0e-6f)
                setNormalised (dragging, dragging->convertTo0to1 (next));
            touchTime = juce::jmax (1u, juce::Time::getMillisecondCounter());
            return;
        }
        const float fine = e.mods.isShiftDown() ? 0.2f : 1.0f;
        setNormalised (dragging, dragStart + fine * (float) (dragStartY - e.y) / pixels);
        touchTime = juce::jmax (1u, juce::Time::getMillisecondCounter());
    }

    void HardwarePanelView::mouseUp (const juce::MouseEvent&)
    {
        // VIEW held down longer than a tap only peeks: letting go turns it back.
        if (viewPressTime != 0 && juce::Time::getMillisecondCounter() - viewPressTime > (juce::uint32) kPeekMs)
            setView (! viewOn);
        viewPressTime = 0;
        if (dataDrag && focused != nullptr)
            focused->endChangeGesture();
        dataDrag = false;
        if (dragging != nullptr)
            dragging->endChangeGesture();
        dragging = nullptr;
        if (cardDrag >= 0)
            if (auto* p = parameter (voiceCardId (cardDrag)))
                p->endChangeGesture();
        cardDrag = -1;
        touchTime = juce::jmax (1u, juce::Time::getMillisecondCounter());
        dirty = true;
        repaint();
    }

    void HardwarePanelView::mouseDoubleClick (const juce::MouseEvent& e)
    {
        const auto* c = controlAt (toBase (e.getPosition()));
        if (c == nullptr)
            return;
        if (c->section == "library" && librarySelected >= 0 && librarySelected < (int) library.size() && c->param == nullptr
            && c->label == library[(size_t) librarySelected].name)
        {
            audioProcessor.presets().load (audioProcessor.editedPart(), library[(size_t) librarySelected].file);
            return;
        }
        if (c->cardVoice >= 0 && c->param != nullptr)
        {
            c->param->beginChangeGesture();
            setCard (c->cardVoice, page_model::cardOf (juce::roundToInt (c->param->convertFrom0to1 (c->param->getDefaultValue()))));
            c->param->endChangeGesture();
            return;
        }
        if (c->param != nullptr && ! c->fixedText)
        {
            c->param->beginChangeGesture();
            setNormalised (c->param, c->param->getDefaultValue());
            c->param->endChangeGesture();
        }
    }

    void HardwarePanelView::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
    {
        const auto* c = controlAt (toBase (e.getPosition()));
        const int wheelStep = page_model::wheelSteps (wheelRest, wheel.isReversed ? -wheel.deltaY : wheel.deltaY);
        if (wheelStep == 0)
            return;
        if (c != nullptr && c->cardVoice >= 0)
        {
            touch (*c);
            stepCard (c->cardVoice, wheelStep);
            return;
        }
        if (c != nullptr && c->label == "data" && focusCard >= 0)
        {
            stepCard (focusCard, wheelStep);
            return;
        }
        auto* p = c != nullptr && c->param != nullptr && ! c->fixedText ? c->param : (c != nullptr && c->label == "data" ? focused : nullptr);
        if (p == nullptr)
            return;
        if (c->param != nullptr)
            touch (*c);
        stepParameter (p, wheelStep);
    }

    bool HardwarePanelView::keyPressed (const juce::KeyPress& k)
    {
        if (listId.isNotEmpty() && k == juce::KeyPress::escapeKey)
        {
            listId = {};
            dirty = true;
            repaint();
            return true;
        }
        if (focusCard >= 0 && (k == juce::KeyPress::upKey || k == juce::KeyPress::rightKey
                               || k == juce::KeyPress::downKey || k == juce::KeyPress::leftKey))
        {
            stepCard (focusCard, k == juce::KeyPress::upKey || k == juce::KeyPress::rightKey ? 1 : -1);
            return true;
        }
        if (k == juce::KeyPress::upKey || k == juce::KeyPress::rightKey)
        {
            stepParameter (focused, 1);
            return focused != nullptr;
        }
        if (k == juce::KeyPress::downKey || k == juce::KeyPress::leftKey)
        {
            stepParameter (focused, -1);
            return focused != nullptr;
        }
        const auto c = k.getTextCharacter();
        if (c >= '1' && c <= '6')
        {
            audioProcessor.setEditedPart (c - '1');
            dirty = true;
            repaint();
            return true;
        }
        return false;
    }

    void HardwarePanelView::openListFor (const juce::String& engineId)
    {
        listId = engineId;
        dirty = true;
        repaint();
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

    void HardwarePanelView::drawModList (juce::Graphics& gr)
    {
        // Over the slots: a window recessed like the library's, one group per
        // two columns, the group heads on row 0's line and the values on the
        // unit grid below. Not on the hardware, which only turns a knob.
        auto* p = partParameter (listId);
        if (p == nullptr)
        {
            listId = {};
            return;
        }
        const bool destination = listId.endsWith ("_destination");
        const int current = juce::roundToInt (p->convertFrom0to1 (p->getValue()));
        const auto groups = destination
            ? page_model::modDestinationGroups (audioProcessor.extraOn (AdditionId::PanMod) || current == page_model::kPanDestination)
            : page_model::modSourceGroups();
        const juce::String slot (listId.substring (3).getIntValue());
        const auto slotLabel = slot, slotSection = "slot " + slot;

        const int x0 = g.colX (0) - g.HK - g.U, x1 = g.colX (13) + g.HK + g.U;
        const int y0 = g.rowY (0) - 2 * g.U - g.q (3) - g.FH - g.U, y1 = g.rowY (2) + 2 * g.U + g.FH + g.U;
        const auto close = [this, slotLabel, slotSection]
        {
            listId = {};
            focusLabel = slotLabel;
            focusSection = slotSection;
        };
        {
            Control c;  // a click outside the window closes it
            c.area = { 0, 0, g.W, g.H };
            c.label = slotLabel;
            c.section = slotSection;
            c.onClick = close;
            controls.push_back (c);
        }
        {
            Control c;  // the window itself swallows clicks
            c.area = { x0, y0, x1 - x0, y1 - y0 };
            c.label = slotLabel;
            c.section = slotSection;
            c.note = page_model::kListNote;
            c.onClick = [] {};
            controls.push_back (c);
        }
        const int W = x1 - x0, H = y1 - y0, T = g.T;
        gr.setColour (ink[kHeld]);
        gr.fillRect (x0, y0, W, H);
        gr.setColour (ink[kOutline]);
        gr.fillRect (x0, y0, W, T);
        gr.fillRect (x0, y0, T, H);
        gr.setColour (ink[kLit]);
        gr.fillRect (x0, y0 + H - T, W, T);
        gr.fillRect (x0 + W - T, y0, T, H);

        head (gr, "SLOT " + slot + (destination ? " DESTINATION" : " SOURCE") + " LIST (PLUG-IN, NOT ON THE HARDWARE)",
              g.colX (0) - g.HK, g.colX (13) + g.HK, g.rowY (0) - 2 * g.U);

        const int tickW = g.PAD + 7 * g.T + g.q (3);  // mark plus the 1x 3-unit gap, at every size
        for (size_t gi = 0; gi < groups.size(); ++gi)
        {
            const auto& grp = groups[gi];
            const int gx0 = g.colX (2 * (int) gi) - g.HK, gx1 = g.colX (2 * (int) gi + 1) + g.HK;
            head (gr, grp.title, gx0, gx1, g.rowY (0));
            for (int i = 0; i < grp.count; ++i)
            {
                const int index = grp.first + i, y = g.rowY (0) + g.U + 2 * g.U * i;
                const bool on = index == current;
                const auto name = upper (p->getText (p->convertTo0to1 ((float) index), 32));
                if (on)
                {
                    gr.setColour (ink[kLegend]);
                    gr.fillRect (gx0, y - g.PAD, gx1 - gx0, g.FH + 2 * g.PAD);
                    tick (gr, gx0 + g.PAD, y - (g.big ? g.T : 0), ink[kPlate]);  // 1.5x: inside the bar
                }
                drawText (gr, name, gx0 + tickW, y, ink[on ? kPlate : kLegend], false);
                Control c;
                c.area = { gx0, y - g.U / 2, gx1 - gx0, 2 * g.U };
                c.label = name.toLowerCase();
                c.section = slotSection;
                c.onClick = [this, index, close]
                {
                    if (auto* param = partParameter (listId))
                    {
                        param->beginChangeGesture();
                        param->setValueNotifyingHost (param->convertTo0to1 ((float) index));
                        param->endChangeGesture();
                        focused = param;
                    }
                    close();
                };
                controls.push_back (c);
            }
        }
    }

    void HardwarePanelView::savePreset()
    {
        // The hardware asks for a name on the display; here a small window asks for it.
        const int part = audioProcessor.editedPart();
        auto* window = new juce::AlertWindow ("Save program", "Name for part " + juce::String (part + 1) + ":",
                                              juce::MessageBoxIconType::NoIcon, this);
        window->addTextEditor ("name", audioProcessor.presets().presetName (part));
        window->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
        window->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
        juce::Component::SafePointer<HardwarePanelView> safe (this);
        window->enterModalState (true, juce::ModalCallbackFunction::create ([safe, window, part] (int result)
        {
            if (safe == nullptr || result != 1)
                return;
            const auto name = window->getTextEditorContents ("name").trim();
            if (name.isEmpty())
                return;
            auto& presets = safe->audioProcessor.presets();
            presets.save (part, name, presets.presetTags (part), presets.presetAuthor (part), presets.presetComment (part), true);
            safe->rescan();
            safe->dirty = true;
            safe->repaint();
        }), true);
    }
}
