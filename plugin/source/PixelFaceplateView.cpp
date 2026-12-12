// Modified 2026 by Phaos: the pixel faceplate theme, moved here from eureka's PluginEditor.cpp and changed for Shambika.

#include "PixelFaceplateView.h"

#include "PresetSort.h"
#include "PresetEditPopup.h"
#include "MidiSlotMenu.h"
#include "Scope.h"
#include "ThemePalette.h"
#include "Skin.h"

#include <cstring>

#include <cmath>

#include "AmbikaImport.h"
#include "PluginParameters.h"
#include "analog.h"
#include "engine.h"
#include "parameters.h"
#include "preview.h"

namespace ambika_plugin
{
    using namespace pixel;

    namespace
    {
        // MODE's fixed value on a 4P card: shown as "4p", no key lit.
        constexpr const char* kNoModeFixed = "4p";
        constexpr juce::uint32 kDetailMs = 1500;  // detailed display line after an edit
        constexpr juce::uint32 kToastMs = 3000;
        constexpr int kLibraryRows = 16;  // under the PRESET / TAGS / FILE heading line

        // Everything sits between x = kLeft and kRight. Sections are kGap apart across and
        // kRowGap apart down; both leave 5 clear pixels between frames (one gutter).
        constexpr int kLeft = 10, kRight = 630, kGap = 6;
        // Knob rows: a section band at y, the knob centre at y + kKnobDy and the
        // label band at y + kLabelDy; a row is kRowH high.
        constexpr int kRowY[] { 112, 184, 256, 328 };
        constexpr int kRowH = 66, kKnobDy = 32, kLabelDy = 54, kKnobR = 13;
        constexpr int kRowGap = kRowY[1] - kRowY[0] - kRowH;
        static_assert (kRowGap == kGap, "one gutter across and down");
        constexpr int kPitch = 38;
        // Header: the PART box is three knob pitches wide and the PAGE box five
        // (one per page button), so both end on the pitch grid at x = 320, where
        // the right half of the panel (mixer, scope, rhythm) starts.
        constexpr int kPartBoxW = 3 * kPitch, kPageBoxX = kLeft + kPartBoxW + kGap, kPageBoxW = 5 * kPitch;
        static_assert (kPageBoxX + kPageBoxW == 320, "header boxes end on the grid");

        // The OPTIONS and colours popups, under the SETUP box: one grid, a
        // caption column at x + 8 and the choices from x + 64 to x + w - 8.
        constexpr int kPopX = 370, kPopY = 106, kPopW = 216, kPopRowH = 22;
        constexpr int kPopCaptionX = kPopX + 8, kPopButtonX = kPopX + 64, kPopButtonW = kPopW - 72;
        // Every popup opens with its title band (A20-5); the rows start a gutter under it.
        constexpr int kPopBandH = Canvas::bandHeight;
        constexpr int popRowY (int row) { return kPopY + 7 + kPopBandH + row * kPopRowH; }
        // Colour wheel: a hue / saturation disc at one brightness, filling rows 1 to 3.
        constexpr int kWheelR = 30, kWheelX = kPopButtonX + kWheelR, kWheelY = popRowY (1) + kWheelR;
        constexpr float kWheelBrightness = 0.94f;  // the default display green's

        // Lays out buttons in a box from x to x + w: each as wide as its label
        // (at least minW) plus an even share of the room left over, 4 pixels apart.
        // Choice rows: n equal buttons 4 pixels apart, so two-, three- and
        // four-way choices in one column share their edges.
        std::vector<juce::Range<int>> equalRow (int x, int w, int n)
        {
            // Strictly equal (M85): the pixels left over go to the two outer
            // margins, not to the last button.
            const int room = w - 4 - 4 * (n - 1), cell = room / n;
            std::vector<juce::Range<int>> out;
            int bx = x + 2 + (room - cell * n) / 2;
            for (int i = 0; i < n; ++i)
            {
                out.push_back ({ bx, bx + cell });
                bx += cell + 4;
            }
            return out;
        }

        std::vector<juce::Range<int>> buttonRow (int x, int w, const juce::StringArray& labels, int minW = 18)
        {
            const int n = labels.size();
            std::vector<int> widths;
            int total = 4 * (n - 1);
            for (const auto& s : labels)
            {
                widths.push_back (juce::jmax (minW, Canvas::width7 (s) + 6));
                total += widths.back();
            }
            const int room = juce::jmax (0, w - 4 - total);
            int bx = x + 2 + (room % n) / 2;
            std::vector<juce::Range<int>> out;
            for (int i = 0; i < n; ++i)
            {
                const int bw = widths[(size_t) i] + room / n;
                out.push_back ({ bx, bx + bw });
                bx += bw + 4;
            }
            return out;
        }

        struct KnobSpec
        {
            const char* id;
            const char* label;
            const char* shortName;
        };

        juce::String lower (const juce::String& s) { return s.toLowerCase(); }

        const ambika::plugin::ParameterInfo* findParameterInfo (const juce::String& engineId)
        {
            for (int i = 0; i < ambika::plugin::NumParameters(); ++i)
                if (engineId == ambika::plugin::GetParameter (i).id)
                    return &ambika::plugin::GetParameter (i);
            return nullptr;
        }
    }

    //==========================================================================
    PixelFaceplateView::PixelFaceplateView (AmbikaAudioProcessor& p)
        : audioProcessor (p), state (p.parameters()), presets (p.presets())
    {
        zoomHalves = juce::jlimit (2, 6, p.editorZoomHalves());
        rasterHalves = zoomHalves;
        timerParameters.reserve ((size_t) audioProcessor.getParameters().size());
        for(auto* parameter : audioProcessor.getParameters()) {
            auto* id = dynamic_cast<juce::RangedAudioParameter*>(parameter);
            auto* raw = id ? state.getRawParameterValue(id->paramID) : nullptr;
            timerParameters.push_back({parameter, raw, 0});
        }
        setOpaque (true);
        setWantsKeyboardFocus (true);
        buildPlate();
        refreshLibrary();
        const auto applySkin = [this] (std::shared_ptr<const skin::Skin> chosen)
        {
            // The skin's inks under the COLOURS display and LED picks.
            skinData = chosen;
            if (skinData->base != themes::pixel)
                skinData = skin::load (skin::kPixelId);
            remap = skinData->hasLayout;
            windowW = remap ? skinData->width : canvasWidth;
            windowH = remap ? skinData->height : canvasHeight;
            composed = pixel::Canvas (windowW, windowH);
            composedPlate = pixel::Canvas (windowW, windowH);
            composedPlate.plate();
            std::array<juce::uint32, pixel::kNumInks> inks {};
            const auto& roles = skin::pixelRoles();
            for (int i = 0; i < pixel::kNumInks; ++i)
                inks[(size_t) i] = skinData->colour (roles[(size_t) i].name, roles[(size_t) i].argb);
            palette.setBase (inks);
            // Background art seen through the skin's see-through inks.
            juce::uint32 mask = 0;
            for (int i = 0; i < pixel::kNumInks; ++i)
                if (skinData->seeThrough.contains (roles[(size_t) i].name))
                    mask |= 1u << i;
            const auto art = skinData->image ("background_1x.png");
            palette.setBackdrop (art.getWidth() == windowW && art.getHeight() == windowH ? art : juce::Image(), mask);
            pixel::setLettering (skinData->font != nullptr
                                     ? std::shared_ptr<const pixel::Font5Rows> (skinData->font, &skinData->font->rows)
                                     : nullptr);
        };
        applySkin (skin::load (p.skin()));
        shufflePalettes();
        applyTint();
        if (remap)
        {
            // A layout that would hide anything is refused: Pixel as built.
            layoutRefused = validateLayout();
            if (layoutRefused.isNotEmpty())
            {
                applySkin (skin::load (skin::kPixelId));
                tintApplied = false;
                applyTint();
                notify ("skin refused: " + layoutRefused, true);
            }
        }
        setSize (scaled (windowW), scaled (windowH));
        render();
        shown().toImage (image, rasterHalves, palette);
        shownPixels = shown().pixels();
        shownPaletteVersion = palette.version();
    }

    PixelFaceplateView::~PixelFaceplateView()
    {
        cancelPendingUpdate();
        wheelBurst.end();
        if (dragParam != nullptr)
            dragParam->endChangeGesture();
    }

    //==========================================================================
    void PixelFaceplateView::paint (juce::Graphics& g)
    {
        g.setImageResamplingQuality (juce::Graphics::lowResamplingQuality);
        g.drawImageAt (image, 0, 0);
        if (overlayZoomed.isValid())
            g.drawImageAt (overlayZoomed, overlayZoomedOrigin.x, overlayZoomedOrigin.y);
    }

    juce::Rectangle<int> PixelFaceplateView::buildOverlay()
    {
        if (! overlay1x.isValid())
        {
            overlayZoomed = {};
            return {};
        }
        const auto origin = overlayOrigin + overlayOffset;
        const auto out = Canvas::outputArea ({ origin.x, origin.y, overlay1x.getWidth(), overlay1x.getHeight() },
                                             rasterHalves);
        overlayZoomed = juce::Image (juce::Image::ARGB, out.getWidth(), out.getHeight(), true, juce::SoftwareImageType());
        overlayZoomedOrigin = out.getPosition();
        pixel::drawOverlay (overlayZoomed, overlayZoomedOrigin, overlay1x, origin, rasterHalves);
        return out;
    }

    juce::Image PixelFaceplateView::paintedImage (int halves)
    {
        render();
        auto out = shown().toImage (halves, palette);
        if (overlay1x.isValid())
            pixel::drawOverlay (out, {}, overlay1x, overlayOrigin + overlayOffset, halves);
        return out;
    }

    void PixelFaceplateView::applyTint()
    {
        const auto display = audioProcessor.partColours()
                                 ? (palette.argb (pixel::PART1 + juce::jlimit (0, kNumParts - 1, audioProcessor.editedPart())) & 0xffffff)
                                 : audioProcessor.displayColour();
        const auto led = audioProcessor.ledColour();
        if (tintApplied && display == appliedDisplay && led == appliedLed)
            return;
        palette.setTint (display, led);
        appliedDisplay = display;
        appliedLed = led;
        tintApplied = true;
    }

    void PixelFaceplateView::tick()
    {
        // Mouse and key edits redraw at once; the timer picks up host automation,
        // preset loads, the voice LEDs and messages timing out. Anything else the
        // hash misses still shows within a second.
        wheelBurst.expire (juce::Time::getMillisecondCounterHiRes());
        const auto now = juce::Time::getMillisecondCounter();
        const auto hash = shownStateHash();
        if (hash == timerStateHash && now - timerRefreshTime < 1000 && timerParametersMatch())
            return;
        juce::ignoreUnused (hash);
        refresh();
    }

    juce::uint32 PixelFaceplateView::timerParameterBits (const TimerParameter& p)
    {
        const float value = p.raw ? p.raw->load(std::memory_order_relaxed) : p.parameter->getValue();
        juce::uint32 bits; std::memcpy(&bits,&value,sizeof(bits)); return bits;
    }

    bool PixelFaceplateView::timerParametersMatch() const
    {
        for(const auto& p : timerParameters) if(timerParameterBits(p)!=p.bits) return false;
        return true;
    }

    juce::uint64 PixelFaceplateView::shownStateHash() const
    {
        juce::uint64 hash = 14695981039346656037ull;
        const auto mix = [&hash] (juce::uint32 value) { hash = (hash ^ value) * 1099511628211ull; };
        mix ((juce::uint32) audioProcessor.editedPart());
        for (int v = 0; v < kNumVoices; ++v)
            mix ((voiceLit (v) ? 1u : 0u) | (audioProcessor.voiceDirect (v) ? 2u : 0u));
        if (page == 4)
            for (int sequence = 0; sequence < 4; ++sequence)
                mix ((juce::uint32) (audioProcessor.currentStep (audioProcessor.editedPart(), sequence) + 1));
        const auto now = juce::Time::getMillisecondCounter();
        mix (toast.isNotEmpty() && now - toastTime < kToastMs ? 1u : 0u);
        mix (lastEditTime != 0 && now - lastEditTime < kDetailMs ? 1u : 0u);
        mix ((juce::uint32) palette.version());
        if (dialog == Dialog::Link)
            mix ((juce::uint32) audioProcessor.ambikaLink().status().hashCode());
        mix (audioProcessor.extrasMask() | (audioProcessor.extrasMasterOn() ? 1u << 31 : 0u));
        return hash;
    }

    void PixelFaceplateView::handleAsyncUpdate()
    {
        refresh();
    }

    void PixelFaceplateView::refresh()
    {
        // Record what is drawn, so the next tick does not draw the same state again.
        for(auto& p : timerParameters) p.bits=timerParameterBits(p);
        timerStateHash = shownStateHash();
        timerRefreshTime = juce::Time::getMillisecondCounter();
        render();
        const auto overlayArea = buildOverlay();
        if (overlayArea != overlayShownArea)
            repaint (overlayShownArea);
        if (! overlayArea.isEmpty())
            repaint (overlayArea);
        overlayShownArea = overlayArea;
        const auto& px = shown().pixels();
        const int cw = shown().width(), ch = shown().height();
        if (image.getWidth() != scaled (cw) || shownPixels.size() != px.size()
            || shownPaletteVersion != palette.version())
        {
            shownPixels = px;
            shownPaletteVersion = palette.version();
            shown().toImage (image, rasterHalves, palette);
            repaint();
            return;
        }
        // Convert and repaint only the rectangle that changed.
        int minX = cw, maxX = -1, minY = ch, maxY = -1;
        for (int y = 0; y < ch; ++y)
        {
            const auto* a = px.data() + (size_t) y * cw;
            const auto* b = shownPixels.data() + (size_t) y * cw;
            if (std::memcmp (a, b, cw) == 0)
                continue;
            int x0 = 0, x1 = cw - 1;
            while (a[x0] == b[x0])
                ++x0;
            while (a[x1] == b[x1])
                --x1;
            minX = std::min (minX, x0);
            maxX = std::max (maxX, x1);
            minY = std::min (minY, y);
            maxY = y;
        }
        if (maxY < 0)
            return;
        const juce::Rectangle<int> area (minX, minY, maxX - minX + 1, maxY - minY + 1);
        for (int y = minY; y <= maxY; ++y)
            std::memcpy (shownPixels.data() + (size_t) y * cw + minX, px.data() + (size_t) y * cw + minX,
                         (size_t) area.getWidth());
        shown().toImage (image, rasterHalves, area, palette);
        repaint (pixel::Canvas::outputArea (area, rasterHalves));
    }

    const Canvas& PixelFaceplateView::renderCanvas()
    {
        render();
        return shown();
    }

    void PixelFaceplateView::render()
    {
        renderOnce();
        // The display always follows a control of the page: pick the first one
        // when the focused control is not on it (the presets page has none).
        if (page != 3 && ! focusVisible() && knobs.size() > firstPageKnob)
        {
            focus = knobs[firstPageKnob];
            renderOnce();
        }
    }

    void PixelFaceplateView::renderOnce()
    {
        hits.clear();
        knobs.clear();
        listAnchors.clear();
        layoutItems.clear();
        layoutLayer = 0;
        cardAnchors = {};
        listBarArea = {};
        overlay1x = {};
        overlayBox = {};
        presetContextScrollArea = {};
        applyTint();
        canvas.unclip();
        canvas.copyFrom (plateCache);
        drawHeader();
        firstPageKnob = knobs.size();
        // EXTRAS is a panel under its key, over the page it was opened on.
        const int shown = page == page_model::kExtras
                              ? (pageBeforeExtras == page_model::kExtras ? 0 : pageBeforeExtras) : page;
        switch (shown)
        {
            case 0: drawSynthPage(); break;
            case 1: drawModPage(); break;
            case 2: drawMultiPage(); break;
            case 4: drawSeqPage(); break;
            default: drawPresetsPage(); break;
        }
        if (page == page_model::kExtras)
        {
            firstPageKnob = knobs.size();
            ++layoutLayer;
            drawExtrasPage();
        }
        drawDisplay();
        if (remap)
            pageCanvas.copyFrom (canvas);
        if (dialog != Dialog::None) ++layoutLayer;
        if (dialog == Dialog::Init)
            drawInitPopup();
        else if (dialog == Dialog::Options)
            drawOptionsPopup();
        else if (dialog == Dialog::Colours)
            drawColoursPopup();
        else if (dialog == Dialog::List)
            drawModList();
        else if (dialog == Dialog::Link)
            drawLinkPopup();
        else if (dialog != Dialog::None)
            drawDialog();
        ++layoutLayer;
        drawPresetContext();
        if (remap)
            compose();
    }

    bool PixelFaceplateView::focusVisible() const
    {
        if (focus.param == nullptr)
            return false;
        for (const auto& k : knobs)
            if (k.param == focus.param && k.section == focus.section)
                return true;
        return false;
    }

    juce::String PixelFaceplateView::pageKeyName() const
    {
        static const char* const names[] = { "synth", "mod", "multi", "library", "seq" };
        const int shownPage = page == page_model::kExtras ? (pageBeforeExtras == page_model::kExtras ? 0 : pageBeforeExtras) : page;
        return names[juce::jlimit (0, 4, shownPage)];
    }

    std::vector<PixelFaceplateView::Mapped> PixelFaceplateView::sections() const
    {
        // The logo and the two displays, then every framed section of the
        // page (the control row's included), named by the band inside it.
        std::vector<Mapped> list {
            { "LOGO", { kLeft, 8, 104, 42 }, {} },
            { "DISPLAY", { 122, 8, 256, 42 }, {} },
            { "PROGRAM DISPLAY", { 386, 8, kRight - 386, 42 }, {} },
        };
        for (const auto& item : layoutItems)
        {
            if (item.kind != LayoutItem::frame || item.layer != 0)
                continue;
            juce::String name;
            for (const auto& head : layoutItems)
                if (head.kind == LayoutItem::frameHead && head.layer == 0 && item.box.contains (head.box))
                {
                    name = head.id;
                    break;
                }
            if (name.isEmpty())
                name = item.box.getX() >= 590 && item.box.getY() < 120 ? juce::String ("OUT") : "SECTION";
            int n = 1;
            for (const auto& m : list)
                if (m.id == name || m.id.upToFirstOccurrenceOf ("#", false, false) == name)
                    ++n;
            // The synth page's PART section is Panel's PART SETUP.
            list.push_back ({ n > 1 && name == "PART" ? juce::String ("PART SETUP") : n > 1 ? name + "#" + juce::String (n) : name, item.box, {} });
        }
        return list;
    }

    void PixelFaceplateView::compose()
    {
        composed.copyFrom (composedPlate);
        const auto blit = [this] (const Canvas& from, juce::Rectangle<int> src, juce::Rectangle<int> dest)
        {
            for (int y = 0; y < dest.getHeight(); ++y)
                for (int x = 0; x < dest.getWidth(); ++x)
                {
                    const int sx = src.getX() + x * src.getWidth() / dest.getWidth();
                    const int sy = src.getY() + y * src.getHeight() / dest.getHeight();
                    if (sx >= 0 && sy >= 0 && sx < from.width() && sy < from.height())
                        composed.put (dest.getX() + x, dest.getY() + y, from.at (sx, sy));
                }
        };
        mapped.clear();
        const auto key = pageKeyName();
        for (auto m : sections())
        {
            if (const auto* place = skinData->place (key, 1, m.id))
                m.dest = { place->x, place->y, juce::roundToInt (m.src.getWidth() * place->scale),
                           juce::roundToInt (m.src.getHeight() * place->scale) };
            else
                m.dest = m.src;  // validateLayout refuses that; a state-dependent section stays put
            if (! m.dest.isEmpty())
                blit (pageCanvas, m.src, m.dest);
            mapped.push_back (m);
        }

        // What was drawn over the page: lists, panels, dialogs.
        auto box = overlayBox;
        for (const auto& item : layoutItems)
            if (item.layer > 0 && (item.kind == LayoutItem::popup || item.kind == LayoutItem::frame))
                box = box.isEmpty() ? item.box : box.getUnion (item.box);
        overlayBox = box.getIntersection ({ 0, 0, canvasWidth, canvasHeight });
        overlayOffset = { (windowW - canvasWidth) / 2, (windowH - canvasHeight) / 2 };
        juce::Point<int> anchor (-1, -1);
        if (dialog == Dialog::List)
            anchor = listAnchor.getCentre();
        else if (! presetContextArea.isEmpty())
            anchor = presetContextArea.getPosition();
        if (anchor.x >= 0)
            for (const auto& m : mapped)
                if (m.src.contains (anchor))
                {
                    overlayOffset = m.dest.getPosition() - m.src.getPosition();
                    break;
                }
        if (! overlayBox.isEmpty())
        {
            overlayOffset.x = juce::jlimit (-overlayBox.getX(), windowW - overlayBox.getRight(), overlayOffset.x);
            overlayOffset.y = juce::jlimit (-overlayBox.getY(), windowH - overlayBox.getBottom(), overlayOffset.y);
            blit (canvas, overlayBox, overlayBox + overlayOffset);
        }
    }

    juce::Point<int> PixelFaceplateView::fromWindow (juce::Point<int> p) const
    {
        // A press keeps the mapping of where it started, so a drag that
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
        if ((overlayBox + overlayOffset).contains (p))
        {
            grabbedSection = -2;
            return p - overlayOffset;
        }
        if (overlayBox.isEmpty() || dialog == Dialog::None)
            for (size_t i = mapped.size(); i-- > 0;)
                if (mapped[i].dest.contains (p))
                {
                    grabbedSection = (int) i;
                    return viaSection (i);
                }
        grabbedSection = -1;
        // Outside an open overlay: a point of the backdrop only (it closes
        // the overlay); otherwise nothing.
        if (! overlayBox.isEmpty())
            for (const auto corner : { juce::Point<int> (0, 0), { canvasWidth - 1, canvasHeight - 1 }, { 0, canvasHeight - 1 }, { canvasWidth - 1, 0 } })
                if (! overlayBox.contains (corner))
                    return corner;
        return { -100000, -100000 };
    }

    juce::String PixelFaceplateView::validateLayout()
    {
        for (const auto& problem : skinData->problems)
            if (problem.startsWith ("layout:"))
                return problem.fromFirstOccurrenceOf ("layout: ", false, false);
        const int keptPage = page;
        juce::String refusal;
        for (int p = 0; p <= 4 && refusal.isEmpty(); ++p)
        {
            page = p;
            render();
            const auto where = pageKeyName() + " page";
            const auto all = sections();
            std::vector<std::pair<juce::String, juce::Rectangle<int>>> placed;
            for (const auto& m : all)
            {
                const auto* place = skinData->place (pageKeyName(), 1, m.id);
                if (place == nullptr)
                {
                    refusal = m.id + " has no place on the " + where;
                    break;
                }
                const juce::Rectangle<int> r (place->x, place->y, juce::roundToInt (m.src.getWidth() * place->scale),
                                              juce::roundToInt (m.src.getHeight() * place->scale));
                if (r.getWidth() < 8 || r.getHeight() < 8)
                    refusal = m.id + " is too small on the " + where;
                else if (r.getX() < 0 || r.getY() < 0 || r.getRight() > windowW || r.getBottom() > windowH)
                    refusal = m.id + " is off the window on the " + where;
                for (const auto& [other, o] : placed)
                    if (refusal.isEmpty() && r.intersects (o))
                        refusal = m.id + " covers " + other + " on the " + where;
                if (refusal.isNotEmpty())
                    break;
                placed.push_back ({ m.id, r });
            }
            // Every control lies in a section.
            for (const auto& item : layoutItems)
            {
                if (refusal.isNotEmpty())
                    break;
                if (item.layer != 0 || ! (item.kind == LayoutItem::knob || item.kind == LayoutItem::button
                                          || item.kind == LayoutItem::listCell || item.kind == LayoutItem::bar))
                    continue;
                const bool inside = std::any_of (all.begin(), all.end(), [&item] (const Mapped& m) { return m.src.contains (item.box.getCentre()); });
                if (! inside)
                    refusal = "control " + item.id + " is outside every section on the " + where;
            }
        }
        page = keptPage;
        render();
        return refusal;
    }

    void PixelFaceplateView::buildPlate()
    {
        auto& c = plateCache;
        c.plate();
        c.well (kLeft, 8, 104, 42);
        c.fill (kLeft + 2, 10, 100, 38, BLK);
        {
            // The logo follows the section headers.
            const bool red = headerStyle == 5 || headerStyle == 9;
            const bool silver = headerStyle == 6 || headerStyle == 7;
            if ((red || silver) && logoVariant == 0)
                for (int yy = 0; yy < 38; ++yy)
                    for (int xx = 0; xx < 100; ++xx)
                    {
                        const double f = yy / 37.0;
                        c.fill (kLeft + 2 + xx, 10 + yy, 1, 1,
                                silver ? Canvas::ramp ({ WH, LT, LT, MID }, f, xx, yy)
                                : headerStyle == 9 ? Canvas::ramp ({ LED_ON, LED_ON, LED_OFF }, f, xx, yy)
                                                   : Canvas::ramp ({ LED_OFF, LED_OFF, LED_OFF, BLK }, f, xx, yy));
                    }
            // The mark over the name, the name in the panel print at twice its
            // size (94 of the box's 100 pixels, so the mark cannot sit beside
            // it): stacked and centred in the box, on the canvas grid.
            const int look = logoLook();
            const juce::String name ("SHAMBIKA");
            const int markH = Canvas::logoHeight(), gap = 3, wordH = 7 * 2, wordW = Canvas::logoWordWidth (name, 2);
            const int top = 10 + (38 - (markH + gap + wordH)) / 2;
            c.logoMark (kLeft + 2 + (100 - markH) / 2, top, look);
            c.logoWord (name, kLeft + 2 + (100 - wordW) / 2, top + markH + gap, 2, look);
        }
        c.well (122, 8, 256, 42);
        c.fill (126, 12, 248, 34, BLK);
        c.well (386, 8, kRight - 386, 42);
        c.fill (390, 12, kRight - 394, 34, BLK);
    }

    //==========================================================================
    // Parameters

    juce::RangedAudioParameter* PixelFaceplateView::parameter (const juce::String& id) const
    {
        return state.getParameter (id);
    }

    juce::RangedAudioParameter* PixelFaceplateView::partParameter (const juce::String& engineId) const
    {
        return parameter (partParameterId (audioProcessor.editedPart(), engineId));
    }

    int PixelFaceplateView::engineValue (const juce::String& engineId) const
    {
        return rawInt (partParameterId (audioProcessor.editedPart(), engineId));
    }

    int PixelFaceplateView::rawInt (const juce::String& id) const
    {
        if (auto* raw = state.getRawParameterValue (id))
            return juce::roundToInt (raw->load());
        return 0;
    }

    juce::String PixelFaceplateView::engineIdOf (const juce::String& parameterId)
    {
        return ambika_plugin::engineParameterId (parameterId);
    }

    bool PixelFaceplateView::isStepped (const Knob& k)
    {
        if (k.card >= 0)
            return true;
        if (k.param == nullptr || dynamic_cast<juce::AudioParameterFloat*> (k.param) != nullptr)
            return false;
        const bool named = k.maxIndex >= 0 || dynamic_cast<juce::AudioParameterChoice*> (k.param) != nullptr
                           || dynamic_cast<juce::AudioParameterBool*> (k.param) != nullptr;
        return page_model::isSteppedKnob (k.param->paramID, stepCount (k), named);
    }

    int PixelFaceplateView::stepCount (const Knob& k)
    {
        if (k.card >= 0)
            return page_model::kOfferedCards;
        if (k.maxIndex >= 0)
            return k.maxIndex + 1 - k.minIndex;
        if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (k.param))
            return choice->choices.size();
        const auto& range = k.param->getNormalisableRange();
        if (dynamic_cast<juce::AudioParameterFloat*> (k.param) != nullptr)
            return juce::roundToInt ((range.end - range.start) / 0.5f) + 1;
        return juce::roundToInt (range.end - range.start) + 1;
    }

    int PixelFaceplateView::indexOf (const Knob& k)
    {
        const auto& range = k.param->getNormalisableRange();
        const float step = dynamic_cast<juce::AudioParameterFloat*> (k.param) != nullptr ? 0.5f : 1.0f;
        float raw = k.param->convertFrom0to1 (k.param->getValue());
        if (k.maxIndex == ambika::WAVEFORM_LAST - 1 && page_model::isOscillatorShape (engineIdOf (k.param->paramID)))
            raw = (float) page_model::effectiveOscillatorValue (engineIdOf (k.param->paramID), juce::roundToInt (raw), false);
        if (k.card >= 0)
            return page_model::cardPosition (page_model::cardOf (juce::roundToInt (raw)));  // -1 on a hidden card: none lit
        return juce::jlimit (0, stepCount (k) - 1, juce::roundToInt ((raw - range.start) / step) - k.minIndex);
    }

    void PixelFaceplateView::setIndex (const Knob& k, int index)
    {
        const auto& range = k.param->getNormalisableRange();
        const float step = dynamic_cast<juce::AudioParameterFloat*> (k.param) != nullptr ? 0.5f : 1.0f;
        index = juce::jlimit (0, stepCount (k) - 1, index);
        if (k.card >= 0)
        {
            const int now = juce::roundToInt (k.param->convertFrom0to1 (k.param->getValue()));
            auto& jumper = jumperMemory[(size_t) k.card];
            if (page_model::cardOf (now) == page_model::kSmr4Card)
                jumper = page_model::jumperOf (now);
            k.param->setValueNotifyingHost (k.param->convertTo0to1 ((float) page_model::storedCard (page_model::offeredCard (index), jumper)));
            return;
        }
        k.param->setValueNotifyingHost (k.param->convertTo0to1 (range.start + (float) (index + k.minIndex) * step));
    }

    void PixelFaceplateView::setJumper (int voice, bool on)
    {
        jumperMemory[(size_t) voice] = on;
        auto* p = parameter (voiceCardId (voice));
        if (p == nullptr || page_model::cardOf (rawInt (voiceCardId (voice))) != page_model::kSmr4Card)
            return;
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 ((float) page_model::storedCard (page_model::kSmr4Card, on)));
        p->endChangeGesture();
    }

    juce::String PixelFaceplateView::valueText (const juce::RangedAudioParameter* p) const
    {
        auto text = plainValueText (p);
        if (p != nullptr && page_model::isOscillatorShape (engineIdOf (p->paramID))
            && ! audioProcessor.extraOn (AdditionId::Yam) && p->getCurrentValueAsText().startsWithIgnoreCase ("yam_"))
            return text + " (yam off)";
        if (valueIsOff (p))
            text << " (off)";
        return text;
    }

    juce::String PixelFaceplateView::plainValueText (const juce::RangedAudioParameter* p) const
    {
        if (p == nullptr)
            return {};
        const int raw = juce::roundToInt (p->convertFrom0to1 (p->getValue()));
        if (dynamic_cast<const juce::AudioParameterFloat*> (p) != nullptr)
            return juce::String::formatted ("%+.1f db", p->convertFrom0to1 (p->getValue()));
        const auto id = p->getParameterID();
        if (const int at = id.lastIndexOf ("pattern_note"); at >= 0)
            return engineValue ("pattern_gate" + id.substring (at + 12)) != 0 ? lower (noteName (raw)) : juce::String ("-");
        const int effective = page_model::effectiveOscillatorValue (engineIdOf (id), raw, audioProcessor.extraOn (AdditionId::Yam));
        auto text = lower (effective == raw ? p->getCurrentValueAsText() : p->getText (p->convertTo0to1 ((float) effective), 32));
        if (auto* choice = dynamic_cast<const juce::AudioParameterChoice*> (p);
            choice != nullptr && knob_feel::kindOf (engineIdOf (id), choice->choices.size()) == knob_feel::Kind::LfoRate)
            return raw < knob_feel::kLfoSynced ? "sync " + text : text;  // M91: a free rate is just its number
        if (dynamic_cast<const juce::AudioParameterInt*> (p) != nullptr && p->getNormalisableRange().start < 0
            && raw > 0 && ! text.startsWithChar ('+'))
            text = "+" + text;
        return text;
    }

    void PixelFaceplateView::edited()
    {
        lastEditTime = juce::Time::getMillisecondCounter();
    }

    //==========================================================================
    // Panel parts

    void PixelFaceplateView::addHit (juce::Rectangle<int> area, std::function<void()> onClick)
    {
        Hit h;
        h.area = area;
        h.onClick = std::move (onClick);
        hits.push_back (std::move (h));
    }

    void PixelFaceplateView::addBackdrop (std::function<void()> close)
    {
        addHit ({ 0, 0, canvasWidth, canvasHeight }, std::move (close));
        hits.back().backdrop = true;
    }

    juce::Rectangle<int> PixelFaceplateView::overlayTrigger() const
    {
        switch (dialog)
        {
            case Dialog::List: return listAnchor;
            case Dialog::Options:
            case Dialog::Link:
            case Dialog::Colours: return optionsKeyArea;
            case Dialog::Init: return initKeyArea;
            default: break;
        }
        return page == page_model::kExtras ? extrasKeyArea : juce::Rectangle<int> {};
    }

    void PixelFaceplateView::button (int x, int y, int w, const juce::String& label, bool on,
                                             std::function<void()> onClick, bool withLed)
    {
        canvas.button (x, y, w, label, on, withLed);
        addHit ({ x - 1, y - 1, w + 2, Canvas::buttonHeight + 2 }, std::move (onClick));
        const int tw = Canvas::width7 (label);
        layoutItem (LayoutItem::button, { x, y, w, Canvas::buttonHeight }, label, {},
                    { x + (w >> 1) - (tw >> 1), y + 5, tw, 7 });
        layoutItems.back().onGrid = false;
        if (withLed)
        {
            layoutItem (LayoutItem::led, { x + (w >> 1) - 2, y - 8, 4, 3 }, label, "button-leds");
            layoutItems.back().onGrid = false;
        }
    }

    void PixelFaceplateView::layoutItem (LayoutItem::Kind kind, juce::Rectangle<int> box, const juce::String& id,
                                         const juce::String& group, juce::Rectangle<int> content)
    {
        LayoutItem item;
        item.kind = kind;
        item.layer = layoutLayer;
        item.box = box;
        item.id = id;
        item.group = group;
        item.content = content;
        layoutItems.push_back (std::move (item));
    }

    void PixelFaceplateView::collectLayout (std::vector<LayoutItem>& out) const
    {
        // A frame lists what lies inside it as its content (the M86 centring check).
        std::vector<LayoutItem> items = layoutItems;
        for (auto& f : items)
        {
            if (f.kind != LayoutItem::frame || ! f.content.isEmpty())
                continue;
            for (const auto& c : items)
                if ((c.kind == LayoutItem::knob || c.kind == LayoutItem::button || c.kind == LayoutItem::listCell
                     || c.kind == LayoutItem::bar)
                    && c.layer == f.layer && f.box.contains (c.box))
                    f.content = f.content.isEmpty() ? c.box : f.content.getUnion (c.box);
        }
        const auto toWindow = [this] (juce::Rectangle<int> r)
        {
            if (r.isEmpty())
                return r;
            const int x0 = scaled (r.getX()), y0 = scaled (r.getY());
            return juce::Rectangle<int> (x0, y0, scaled (r.getRight()) - x0, scaled (r.getBottom()) - y0);
        };
        for (auto item : items)
        {
            item.box = toWindow (item.box);
            item.content = toWindow (item.content);
            item.anchor = toWindow (item.anchor);
            out.push_back (std::move (item));
        }
    }

    juce::String PixelFaceplateView::debugState() const
    {
        juce::String s ("page=");
        s << page << "; list=";
        if (dialog == Dialog::List)
        {
            if (cardSettingsVoice >= 0)
                s << "card" << cardSettingsVoice;
            else if (partCardList >= 0)
                s << "partcard" << partCardList;
            else
                s << (listKnob.param != nullptr ? engineIdOf (listKnob.param->paramID) : juce::String ("?"));
            const bool cascades = listCascades();
            s << " level=" << (cascades ? listLevel : 0) << " cat="
              << (cascades && listCatHighlight >= 0 && listCatHighlight < (int) listGroups.size()
                      ? juce::String (listGroups[(size_t) listCatHighlight].title) : juce::String ("-"))
              << " sel=" << listHighlight;
        }
        else
            s << "none";
        if (dialog == Dialog::List) s << " scroll=" << listScroll << " max=" << std::max (0, listLineCount - listVisible);
        s << "; panel=";
        switch (dialog)
        {
            case Dialog::Options: s << "options"; break;
            case Dialog::Colours: s << "colours"; break;
            case Dialog::Init: s << "init"; break;
            case Dialog::List: s << "list"; break;
            case Dialog::Link: s << "link"; break;
            default: s << (page == page_model::kExtras ? "extras" : (dialog == Dialog::None ? "none" : "dialog")); break;
        }
        s << "; focus=" << (focus.param != nullptr ? focus.param->paramID : juce::String ("-"))
          << "; part=" << audioProcessor.editedPart();
        if (page == page_model::kPresets)
            s << "; search=" << search << "; rows=" << filtered.size() << "; selected=" << selectedRow
              << "; sort=" << preset_sort::longLabel (preset_sort::orderFromInt (audioProcessor.presetSortOrder()));
        return s;
    }

    juce::Point<int> PixelFaceplateView::gridOrigin() const { return { scaled (kLeft), scaled (kRowY[0]) }; }
    juce::Point<int> PixelFaceplateView::gridStep() const { return { scaled (kPitch), 0 }; /* rows differ per page: columns only */ }

    void PixelFaceplateView::sectionBand (int x, int y, int w, const juce::String& title, const juce::String& right)
    {
        static const int titleInks[] = { LT, WH, WH, GOLD, VON, WH, BLK, LED_OFF, WH, WH };
        static const int rightInks[] = { MID, LT, LT, LT, LT, LT, LT, LT, MID, LT };
        static const int tints[] = { -1, TINT_WARM, TINT_COOL, TINT_SLATE, TINT_SEQ, TINT_MULTI };
        const int family = tints[(int) palette::sectionOf (title)];
        canvas.headerBand (x, y, w, Canvas::width7 (title) + 4, headerStyle,
                           headerStyle == 5 ? family : -1);
        const int plusAt = title.indexOfChar ('+');

        if (title.startsWith ("ENVELOPE ") && plusAt > 0)
        {
            const auto before = title.substring (0, plusAt);
            const auto after = title.substring (plusAt + 1);
            const int start = x + 4;
            const int plusX = start + Canvas::width7 (before) + 2;
            const int alignedX = plusX - (plusX & 1);
            const int afterX = plusX + Canvas::width7 ("+") + 2;

            canvas.text7 (before, start, y + 2, titleInks[headerStyle]);
            canvas.text7 ("+", alignedX, y + 2, titleInks[headerStyle]);
            canvas.text7 (after, afterX, y + 2, titleInks[headerStyle]);
        }
        else
            canvas.text7 (title, x + 4, y + 2, titleInks[headerStyle]);
        if (right.isNotEmpty())
            canvas.text7 (right, x + w - 4 - Canvas::width7 (right), y + 2, rightInks[headerStyle]);
        layoutItem (LayoutItem::frameHead, { x, y, w, Canvas::bandHeight }, title, {},
                    { x + 4, y + 2, Canvas::width7 (title), 7 });
        layoutItems.back().onGrid = false;
    }

    void PixelFaceplateView::popupPanel (int x, int y, int w, int h, const juce::String& title, const juce::String& right)
    {
        canvas.fill (x - 1, y - 1, w + 2, h + 2, BLK);
        canvas.well (x, y, w, h);
        canvas.fill (x + 1, y + 1, w - 2, h - 2, D1);  // keys read as keys on it (A14-8)
        sectionBand (x + 1, y + 1, w - 2, title, right);
        layoutItem (LayoutItem::popup, { x - 1, y - 1, w + 2, h + 2 }, title, "panels");
        layoutItems.back().onGrid = false;
    }

    void PixelFaceplateView::sectionFrame (int x, int y, int w, int h, const juce::String& title)
    {
        static const int inks[] = { -1, NAVY, NAVY, WOOD_DK, VOFF, LED_OFF, D3, D3, LED_OFF, LED_OFF };
        // A synth section is framed in its family tint (M101); control
        // groups, MOD and the rest keep the style ink.
        static const int tints[] = { -1, TINT_WARM, TINT_COOL, TINT_SLATE, TINT_SEQ, TINT_MULTI };
        const int family = tints[(int) palette::sectionOf (title)];
        if (inks[headerStyle] >= 0)
            canvas.frame (x - 1, y - 1, w + 1, h + 1, headerStyle == 5 && family >= 0 ? family : inks[headerStyle]);  // inside x + w, like the bottom
        layoutItem (LayoutItem::frame, { x - 1, y - 1, w + 1, h + 1 });
        layoutItems.back().onGrid = false;  // the knobs inside carry the grid
    }

    // An EXTRA off: the hardware ranges. The YAM shapes and the pan target
    // sit at the end of their lists, so a control stops before them (a value
    // already there can still be turned back). -1: no limit. One rule for the
    // dial, the wheel and the list (A17-1).
    int PixelFaceplateView::hardwareMaxOf (const juce::RangedAudioParameter* p) const
    {
        if (p == nullptr)
            return -1;
        const auto engineId = engineIdOf (p->paramID);
        int hardwareMax = -1;
        if ((engineId == "osc1_shape" || engineId == "osc2_shape") && ! audioProcessor.extraOn (AdditionId::Yam))
            hardwareMax = ambika::WAVEFORM_LAST - 1;
        else if (engineId.startsWith ("mod") && engineId.endsWith ("_destination")
                 && ! audioProcessor.extraOn (AdditionId::PanMod))
            hardwareMax = ambika::MOD_DST_LAST - 1;
        if (hardwareMax < 0)
            return -1;
        if (page_model::isOscillatorShape (engineId)) return hardwareMax;
        return juce::jmax (hardwareMax, juce::roundToInt (p->convertFrom0to1 (p->getValue())));
    }

    bool PixelFaceplateView::isLfoRate (const juce::RangedAudioParameter* p)
    {
        const auto* choice = dynamic_cast<const juce::AudioParameterChoice*> (p);
        return choice != nullptr
               && knob_feel::kindOf (engineIdOf (choice->paramID), choice->choices.size()) == knob_feel::Kind::LfoRate;
    }

    // How a knob answers a drag and the wheel. An LFO rate covers one mode
    // only (M91), so it feels as a plain knob of that many values.
    knob_feel::Kind PixelFaceplateView::feelOf (const Knob& k, int values)
    {
        if (k.horizontal)
            return knob_feel::Kind::Smooth;
        if (k.param != nullptr && isLfoRate (k.param) && k.maxIndex >= 0)
            return values <= knob_feel::kSlowMaxValues ? knob_feel::Kind::Slow : knob_feel::Kind::Smooth;
        return knob_feel::kindOf (engineIdOf (k.param->paramID), values);
    }

    // The SYNC key: the rate moves to the other mode, to the value last used
    // there (first time: 1/4, or a mid speed). One undoable gesture.
    void PixelFaceplateView::toggleLfoSync (juce::RangedAudioParameter* rate)
    {
        if (rate == nullptr)
            return;
        const auto& range = rate->getNormalisableRange();
        const int all = juce::roundToInt (range.end - range.start) + 1;
        const int now = juce::roundToInt (rate->convertFrom0to1 (rate->getValue()) - range.start);
        const bool synced = now < knob_feel::kLfoSynced;
        (synced ? lfoSyncMemory : lfoUnsyncedMemory)[rate->paramID] = now;
        const auto& other = synced ? lfoUnsyncedMemory : lfoSyncMemory;
        const auto it = other.find (rate->paramID);
        constexpr int kQuarter = 6;  // "1/4" in the synced divisions
        const int target = it != other.end() ? it->second
                           : synced ? knob_feel::kLfoSynced + (all - knob_feel::kLfoSynced) / 2 : kQuarter;
        rate->beginChangeGesture();
        rate->setValueNotifyingHost (rate->convertTo0to1 (range.start + (float) target));
        rate->endChangeGesture();
    }

    void PixelFaceplateView::knob (int cx, int cy, int r, int labelBandY, juce::RangedAudioParameter* p,
                                           const juce::String& label, const juce::String& shortName,
                                           const juce::String& section, bool enabled, int maxIndex,
                                           const juce::String& fixedValue)
    {
        if (p == nullptr)
            return;
        Knob k;
        k.param = p;
        k.label = label;
        k.shortName = shortName;
        k.section = section;
        k.enabled = enabled && fixedValue.isEmpty();
        enabled = k.enabled;
        k.maxIndex = maxIndex;
        k.fixedValue = fixedValue;
        if (k.maxIndex < 0)
            k.maxIndex = hardwareMaxOf (p);
        if (isLfoRate (p))
        {
            // M91: SYNC lit, the knob covers the synced divisions; off, the free rates.
            const int all = dynamic_cast<juce::AudioParameterChoice*> (p)->choices.size();
            const bool synced = juce::roundToInt (p->convertFrom0to1 (p->getValue())) < knob_feel::kLfoSynced;
            k.minIndex = synced ? 0 : knob_feel::kLfoSynced;
            k.maxIndex = synced ? knob_feel::kLfoSynced - 1 : all - 1;

        }
        if (const auto* info = findParameterInfo (engineIdOf (p->paramID)))
            k.longName = lower (juce::String (info->name));
        else
            k.longName = lower (p->getName (32));
        const int steps = stepCount (k);
        const float value = steps > 1 && fixedValue.isEmpty() ? (float) indexOf (k) / (float) (steps - 1) : 0.0f;
        // A whole control the hardware lacks is greyed out while its EXTRA
        // is off; a knob merely showing an added value (a YAM shape, the pan
        // target) stays usable so it can be turned back.
        if (const auto addition = isAddition (p); addition && isAdditionControl (p) && ! audioProcessor.extraOn (*addition))
            enabled = k.enabled = false;
        k.control = controlOf (k);
        const int wellSize = k.control == Control::Buttons ? 36 : 32;
        const bool showValue = false;
        if (showValue)
            labelBandY -= 7;  // make room below the printed label for its value
        const int labelGap = Canvas::width7 (k.label) > kPitch - 4 ? 1 : 2;
        if (! engineIdOf (p->paramID).startsWith ("pattern_note"))
            canvas.bandLabel (k.label, cx, labelBandY, mouseFocus.param == p && mouseFocus.section == k.section, enabled, labelGap);
        {
            const int tw = Canvas::width7 (k.label, labelGap);
            layoutItem (LayoutItem::text, { cx - kPitch / 2 + 1, labelBandY, kPitch - 2, Canvas::bandHeight },
                        p->paramID + "-label", {}, { cx - tw / 2, labelBandY + 2, tw, 7 });
            layoutItems.back().onGrid = false;
            if (k.control == Control::Dial)
                layoutItem (LayoutItem::knob, { cx - r, cy - r, 2 * r + 1, 2 * r + 1 }, p->paramID,
                            "knob-r" + juce::String (r));
            else
                layoutItem (k.control == Control::DropDown ? LayoutItem::listCell : LayoutItem::button,
                            { cx - wellSize / 2, cy - wellSize / 2, wellSize, wellSize }, p->paramID, "wells");
        }
        knobs.push_back (k);
        Hit h;
        h.area = { cx - r - 4, cy - r - 4, 2 * r + 9, labelBandY + Canvas::bandHeight - (cy - r - 4) };
        h.knob = (int) knobs.size() - 1;
        if (k.control != Control::Dial)
        {
            h.area = h.area.getUnion ({ cx - wellSize / 2, cy - wellSize / 2, wellSize, wellSize });
            hits.push_back (std::move (h));
            drawWell (k, (int) knobs.size() - 1, cx, cy);
            return;
        }
        canvas.knob (cx, cy, r, value, enabled);
        if (showValue)
        {
            const auto shown = shortValue (valueText (p));
            const int textWidth = Canvas::width5 (shown);
            const int textX = cx - textWidth / 2;
            const int textY = labelBandY + Canvas::bandHeight + 2;
            canvas.text5 (shown, textX, textY, enabled ? VHALO : MID);
            layoutItem (LayoutItem::text, { cx - kPitch / 2 + 1, textY, kPitch - 2, 7 },
                        p->paramID + "-value", "knob-values", { textX, textY, textWidth, 7 });
            layoutItems.back().onGrid = false;
            h.area = h.area.withBottom (textY + 7);
        }
        if (feelOf (k, steps) == knob_feel::Kind::LfoRate)
        {
            // The border between the synced divisions and the free rates.
            const double a = (-135.0 + 270.0 * (knob_feel::kLfoSynced - 0.5) / (steps - 1)) * juce::MathConstants<double>::pi / 180.0;
            for (int d = r + 1; d <= r + 4; ++d)
                canvas.put (cx + juce::roundToInt (std::sin (a) * d), cy - juce::roundToInt (std::cos (a) * d), enabled ? LT : D3);
        }
        hits.push_back (std::move (h));
    }

    PixelFaceplateView::Control PixelFaceplateView::controlOf (const Knob& k)
    {
        if (k.horizontal || k.param == nullptr)
            return Control::Dial;
        if (k.card >= 0)
            return Control::Buttons;
        if (engineIdOf (k.param->paramID) == "part_raga")
            return Control::DropDown;  // many named scales: a list, as the hardware theme (UA-112)
        if (dynamic_cast<juce::AudioParameterBool*> (k.param) != nullptr)
            return Control::Toggle;
        if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (k.param))
        {
            const auto& names = choice->choices;
            if (names.size() == 2 && names[0].equalsIgnoreCase ("off") && names[1].equalsIgnoreCase ("on"))
                return Control::Toggle;
            if (knob_feel::kindOf (engineIdOf (k.param->paramID), names.size()) == knob_feel::Kind::LfoRate)
                return Control::Dial;
            return names.size() <= 3 ? Control::Buttons : Control::DropDown;
        }
        return Control::Dial;
    }

    juce::String PixelFaceplateView::shortValue (const juce::String& text)
    {
        return page_model::fitValue (text, 5);  // a well holds 5 characters (UA-014)
    }

    void PixelFaceplateView::drawWell (const Knob& k, int knobIndex, int cx, int cy)
    {
        const int wellSize = k.control == Control::Buttons ? 36 : 32;
        const int x = cx - wellSize / 2, y = cy - wellSize / 2;
        if (k.control == Control::Buttons)
            canvas.well (x, y, wellSize, wellSize);
        else
            canvas.selectorWell (x, y, wellSize, wellSize);
        const bool usable = k.enabled;
        const auto addLineHit = [&] (juce::Rectangle<int> area, std::function<void()> onClick)
        {
            Hit h;
            h.area = area;
            h.knob = knobIndex;
            h.onClick = std::move (onClick);
            hits.push_back (std::move (h));
        };
        const auto optionText = [&k] (int i) -> juce::String
        {
            if (k.card >= 0)
                return voiceCardNames()[page_model::offeredCard (i)];
            const float raw = k.param->getNormalisableRange().start + (float) i;
            return shortValue (k.param->getText (k.param->convertTo0to1 (raw), 32));
        };
        if (k.control == Control::Buttons)
        {
            const int n = stepCount (k), lineH = wellSize / n;
            // A fixed value (MODE on an SMR4 card) lights its option and strikes the others through.
            int current = indexOf (k);
            if (k.fixedValue == kNoModeFixed)
                current = -1;
            else if (k.fixedValue.isNotEmpty())
                for (int i = 0; i < n; ++i)
                    if (optionText (i).equalsIgnoreCase (k.fixedValue))
                        current = i;
            for (int i = 0; i < n; ++i)
            {
                const int ly = y + i * lineH, ty = ly + (lineH - 7) / 2 + 1;
                const auto s = optionText (i);
                const bool lit = i == current, struck = k.fixedValue.isNotEmpty() && ! lit;
                if (lit)
                    canvas.fill (x + 2, ly + 1, wellSize - 4, lineH - 2, usable || k.fixedValue.isNotEmpty() ? LT : MID);
                canvas.text7Box (s, x + 2, ly + 1, wellSize - 4, lineH - 2, lit ? D1 : struck || ! usable ? MID : LT);
                if (struck)
                    canvas.fill (cx - Canvas::width7 (s) / 2 - 1, ty + 3, Canvas::width7 (s) + 2, 1, MID);
                addLineHit ({ x, ly, wellSize, i == n - 1 ? wellSize - i * lineH : lineH }, [this, k, i]
                {
                    if (k.fixedValue.isNotEmpty())
                        notify (k.fixedValue == kNoModeFixed ? page_model::k4PModeNote : page_model::kSmr4ModeNote);
                    if (! k.enabled)
                        return;
                    k.param->beginChangeGesture();
                    setIndex (k, i);
                    k.param->endChangeGesture();
                    edited();
                });
            }
        }
        else if (k.control == Control::Toggle)
        {
            const bool on = indexOf (k) != 0;
            if (on)
                canvas.fill (x + 2, y + (wellSize - 12) / 2, wellSize - 4, 12, usable ? LT : MID);
            canvas.text7Box (on ? "ON" : "OFF", x, y, wellSize, wellSize, on ? D1 : usable ? LT : MID);
            addLineHit ({ x, y, wellSize, wellSize }, [this, k]
            {
                if (! k.enabled)
                    return;
                k.param->beginChangeGesture();
                setIndex (k, indexOf (k) == 0 ? 1 : 0);
                k.param->endChangeGesture();
                edited();
            });
        }
        else
        {
            // Measure the proportional font, not the character count.
            // Keep the usual tracking where it fits; compact only tight labels.
            // Reserve the bevel plus one clear interior pixel on either side.
            const auto full = plainValueText (k.param);
            const int room = wellSize - 4;
            auto shown = shortValue (full);
            int gap = Canvas::width7 (shown) <= room - 2 ? 2 : 1;
            for (int chars = 4; Canvas::width7 (shown, gap) > room && chars >= 1; --chars)
                shown = page_model::fitValue (full, chars);
            canvas.text7Box (shown, x + 2, y, room, wellSize, usable ? LT : MID, gap);
            for (int row = 0; row < 4; ++row)  // the grey down-arrow, 7 x 4
                canvas.fill (cx - 3 + row, y + wellSize - 8 + row, 7 - 2 * row, 1, usable ? MID : D3);
            listAnchors[k.param] = { x, y, wellSize, wellSize };
            addLineHit ({ x, y, wellSize, wellSize }, [this, k] { if (k.enabled) openList (k); });
        }
    }

    bool PixelFaceplateView::isAdditionControl (const juce::RangedAudioParameter* p) const
    {
        if (p == nullptr)
            return false;
        const auto engineId = engineIdOf (p->paramID);
        return isAddition (p).has_value() && ! (engineId == "osc1_shape" || engineId == "osc2_shape"
                                                || (engineId.startsWith ("mod") && engineId.endsWith ("_destination")));
    }

    std::optional<AdditionId> PixelFaceplateView::isAddition (const juce::RangedAudioParameter* p) const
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
        const auto engineId = engineIdOf (id);
        if (engineId == "part_pan")
            return AdditionId::Pan;
        if (engineId.startsWith ("yam_filter_"))
            return AdditionId::Yam;
        for (int v = 0; v < kNumVoices; ++v)
        {
            if (id == voiceOutputId (v))
                return AdditionId::OwnOutputs;
        }
        // Values the hardware lacks: the YAM shapes and the pan mod target.
        const auto text = lower (p->getCurrentValueAsText());
        if ((engineId == "osc1_shape" || engineId == "osc2_shape") && text.startsWith ("yam_"))
            return AdditionId::Yam;
        if (engineId.startsWith ("mod") && engineId.endsWith ("_destination") && text == "pan")
            return AdditionId::PanMod;
        return std::nullopt;
    }

    bool PixelFaceplateView::valueIsOff (const juce::RangedAudioParameter* p) const
    {
        const auto addition = isAddition (p);
        if (! addition || audioProcessor.extraOn (*addition))
            return false;
        if (page_model::isOscillatorShape (engineIdOf (p->paramID))) return false;
        if (! isAdditionControl (p))
            return true;  // a YAM shape or the pan target
        // A whole control: off only when it holds something other than what
        // the hardware does (per part, unison 1, centre, 0 dB, main mix, lp4).
        const float raw = p->convertFrom0to1 (p->getValue());
        if (p->paramID == kUnisonId)
            return juce::roundToInt (raw) != 1;
        return std::abs (raw) > 0.01f;
    }

    const PixelFaceplateView::Hit* PixelFaceplateView::hitAt (juce::Point<int> p) const
    {
        for (auto it = hits.rbegin(); it != hits.rend(); ++it)
            if (it->area.contains (p))
                return &*it;
        return nullptr;
    }

    void PixelFaceplateView::notify (const juce::String& message, bool isError)
    {
        toast = message;
        toastIsError = isError;
        toastTime = juce::Time::getMillisecondCounter();
    }

    juce::StringArray PixelFaceplateView::wrap (const juce::String& text, int columns)
    {
        juce::StringArray lines;
        for (const auto& paragraph : juce::StringArray::fromLines (text))
        {
            juce::String line;
            for (auto word : juce::StringArray::fromTokens (paragraph, " ", ""))
            {
                if (word.isEmpty())
                    continue;
                while (word.length() > columns)
                {
                    if (line.isNotEmpty())
                        lines.add (line);
                    lines.add (word.substring (0, columns));
                    word = word.substring (columns);
                    line = {};
                }
                if (line.isEmpty())
                    line = word;
                else if (line.length() + 1 + word.length() <= columns)
                    line << " " << word;
                else
                {
                    lines.add (line);
                    line = word;
                }
            }
            lines.add (line);
        }
        return lines;
    }

    //==========================================================================
    // Header: logo, display, program window, part/page/program/zoom buttons, output

    int PixelFaceplateView::logoLook() const
    {
        const bool red = headerStyle == 5 || headerStyle == 9;
        const bool silver = headerStyle == 6 || headerStyle == 7;
        return logoVariant == 3 ? 0 : logoVariant == 2 ? 2 : red ? (logoVariant == 0 ? 2 : 3) : silver && logoVariant == 0 ? 1 : 0;
    }

    void PixelFaceplateView::showInfo (bool about)
    {
        const auto mode = about ? InfoOverlay::Mode::About : InfoOverlay::Mode::Help;
        if (info != nullptr)
        {
            info->setMode (mode);
            info->grabKeyboardFocus();
            return;
        }
        wheelBurst.end();
        InfoOverlay::Style s;
        s.pixel = true;
        s.baseWidth = canvasWidth;
        s.baseHeight = canvasHeight;
        s.palette = &palette;
        s.headerStyle = headerStyle;
        s.logoLook = logoLook();
        info = std::make_unique<InfoOverlay> (s, mode);
        juce::Component::SafePointer<PixelFaceplateView> safe (this);
        info->onClose = [safe] { if (safe != nullptr) safe->hideInfo(); };
        addAndMakeVisible (*info);
        info->setBounds (getLocalBounds());
        info->grabKeyboardFocus();
    }

    void PixelFaceplateView::hideInfo()
    {
        if (info == nullptr)
            return;
        removeChildComponent (info.get());
        info.reset();
        if (isShowing())
            grabKeyboardFocus();
        refresh();
    }

    void PixelFaceplateView::resized()
    {
        if (info != nullptr)
            info->setBounds (getLocalBounds());
    }

    void PixelFaceplateView::drawHeader()
    {
        const int part = audioProcessor.editedPart();
        // The logo opens ABOUT (HELP and ABOUT are also in OPTIONS, and F1).
        addHit ({ kLeft, 8, 104, 42 }, [this] { dialog = Dialog::None; showInfo (true); });

        // Program window.
        juce::String line0 = "p" + juce::String (part + 1) + " " + lower (presets.presetName (part))
                             + (presets.isModified (part) ? "*" : "");
        juce::String line1;
        if (toast.isNotEmpty() && juce::Time::getMillisecondCounter() - toastTime < kToastMs)
            line1 = (toastIsError ? "! " : "") + lower (toast);
        else
        {
            const auto tags = presets.presetTags (part);
            line1 = tags.isEmpty() ? juce::String ("no tags") : lower (tags.joinIntoString (", "));
        }
        canvas.vfd (395, 21, line0, line1, 38);

        // The control row. Each group is a box whose edges line up with the
        // sections of the first row below; the buttons sit two pixels inside it.
        constexpr int by = 69, bandY = by + 23, boxY = by - 11, boxH = 48;

        // Parts.
        {
            juce::StringArray labels;
            for (int i = 0; i < kNumParts; ++i)
                labels.add (juce::String (i + 1));
            const auto xs = buttonRow (kLeft, kPartBoxW, labels, 12);
            for (int i = 0; i < kNumParts; ++i)
                button (xs[(size_t) i].getStart(), by, xs[(size_t) i].getLength(), labels[i], i == part, [this, i] { editPart (i); });
            // PART LEDs white only (phaos): the edited part solid, a part
            // with a sounding voice dim, the rest off (black, not red).
            for (int i = 0; i < kNumParts; ++i)
            {
                bool sounding = false;
                for (int v = 0; v < kNumVoices; ++v)
                    sounding = sounding || (audioProcessor.voiceOwner (v) == i && voiceLit (v));
                const int ledX = xs[(size_t) i].getStart() + (xs[(size_t) i].getLength() >> 1) - 2;
                canvas.fill (ledX, by - 8, 4, 3, i == part ? WH : sounding ? MID : BLK);
            }
            if (audioProcessor.partColours())
                for (int i = 0; i < kNumParts; ++i)
                    canvas.fill (xs[(size_t) i].getStart() + 2, by + Canvas::buttonHeight + 1, xs[(size_t) i].getLength() - 4, 2, pixel::PART1 + i);
        }
        sectionBand (kLeft, bandY, kPartBoxW, "PART");
        sectionFrame (kLeft, boxY, kPartBoxW, boxH);

        // Pages, one knob pitch each; the Seq page (index 4) sits after Mod.
        {
            const auto& keys = page_model::pageKeys();
            juce::StringArray labels;
            for (const auto& key : keys)
                labels.add (key.label);
            const auto xs = buttonRow (kPageBoxX, kPageBoxW, labels);
            for (int i = 0; i < labels.size(); ++i)
            {
                const int target = keys[(size_t) i].page;
                button (xs[(size_t) i].getStart(), by, xs[(size_t) i].getLength(), labels[i], target == page,
                        [this, target] { showPage (target); });
            }
        }
        sectionBand (kPageBoxX, bandY, kPageBoxW, "PAGE");
        sectionFrame (kPageBoxX, boxY, kPageBoxW, boxH);

        // Program.
        {
            const auto xs = buttonRow (326, 154, { "<", ">", "SAVE", "INIT" });
            auto at = [&] (int i) { return xs[(size_t) i].getStart(); };
            auto wd = [&] (int i) { return xs[(size_t) i].getLength(); };
            button (at (0), by, wd (0), "<", false, [this] { stepPreset (-1); }, false);
            button (at (1), by, wd (1), ">", false, [this] { stepPreset (1); }, false);
            button (at (2), by, wd (2), "SAVE", dialog == Dialog::Save || dialog == Dialog::SaveMulti, [this] { if (dialog == Dialog::Save || dialog == Dialog::SaveMulti) closeDialog(); else if (juce::ModifierKeys::getCurrentModifiers().isShiftDown()) showSaveDialog(); else quickSave(); }, false);
            saveKeyArea = hits.back().area;
            button (at (3), by, wd (3), "INIT", dialog == Dialog::Init, [this] { dialog = Dialog::Init; }, false);
            initKeyArea = hits.back().area;
        }
        sectionBand (326, bandY, 154, "PROGRAM");
        sectionFrame (326, boxY, 154, boxH);

        // Setup: the options popup, and the EXTRAS page.
        {
            const auto xs = buttonRow (486, 100, { page_model::kOptionsKey, page_model::kExtrasKey });
            const bool open = dialog == Dialog::Options || dialog == Dialog::Colours;
            button (xs[0].getStart(), by, xs[0].getLength(), page_model::kOptionsKey, open,
                    [this, open]
                    {
                        // OPTIONS opened from EXTRAS closes EXTRAS first, as the panel theme does.
                        if (! open && page == page_model::kExtras)
                            showPage (pageBeforeExtras == page_model::kExtras ? 0 : pageBeforeExtras);
                        dialog = open ? Dialog::None : Dialog::Options;
                    }, true);
            optionsKeyArea = hits.back().area;
            button (xs[1].getStart(), by, xs[1].getLength(), page_model::kExtrasKey, page == page_model::kExtras,
                    [this] { dialog = Dialog::None; toggleExtras(); }, true);
            extrasKeyArea = hits.back().area;
        }
        sectionBand (486, bandY, 100, "SETUP");
        sectionFrame (486, boxY, 100, boxH);

        // Output level.
        canvas.band (592, bandY, kRight - 592);
        sectionFrame (592, boxY, kRight - 592, boxH);
        knob (611, by + 7, kKnobR, bandY, parameter (kOutputGainId), "OUT", "out", "output");
    }

    //==========================================================================
    // Character display

    void PixelFaceplateView::displayLines (juce::String& line0, juce::String& line1) const
    {
        const int part = audioProcessor.editedPart();
        if (! focusVisible())
        {
            line0 = "part " + juce::String (part + 1) + ": " + lower (presets.presetName (part))
                    + (presets.isModified (part) ? "*" : "");
            if (page == 3)
            {
                line1 = juce::String ((int) filtered.size()) + " of " + juce::String ((int) library.size()) + " presets";
                if (search.isNotEmpty())
                    line1 << " matching \"" << lower (search) << "\"";
            }
            return;
        }

        std::vector<const Knob*> group;
        for (const auto& k : knobs)
            if (k.section == focus.section && group.size() < 8)
                group.push_back (&k);

        juce::String lines[2];
        int focusLine = 0;
        for (int i = 0; i < 8; ++i)
        {
            juce::String cell;
            cell << (i % 4 == 0 ? ' ' : kDelimiter);
            if (i < (int) group.size())
            {
                auto name = group[(size_t) i]->shortName.substring (0, 4);
                if (group[(size_t) i]->param == focus.param)
                {
                    name = name.substring (0, 1).toUpperCase() + name.substring (1);
                    focusLine = i / 4;
                }
                const auto* cellParam = group[(size_t) i]->param;
                const bool fixed = group[(size_t) i]->fixedValue.isNotEmpty();
                auto value = fixed ? group[(size_t) i]->fixedValue : plainValueText (cellParam);
                // An LFO rate: the cell shows the rate itself ("1/16" synced has a
                // slash, a free rate is a number); the detail line keeps the prefix.
                if (value.startsWith ("sync "))
                    value = value.substring (5);
                value = value.replace ("smr4 2-pole", "sm2p");
                // A value an EXTRA that is off ignores: three characters and a '*'
                // (the detail line spells out "(off)"); else the shared fit (UA-096).
                const bool off = ! fixed && valueIsOff (cellParam);
                const bool lowerCase = value == value.toLowerCase();
                value = page_model::fitValue (value, off ? 3 : 4);
                if (lowerCase)
                    value = value.toLowerCase();
                if (off)
                    value << '*';
                cell << name.paddedRight (' ', 4) << ' ' << value.paddedLeft (' ', 4);
            }
            else
                cell = cell.paddedRight (' ', 10);
            lines[i / 4] << cell;
        }

        if (lastEditTime != 0 && juce::Time::getMillisecondCounter() - lastEditTime < kDetailMs)
        {
            juce::String detail;
            // The name gives way first; the value keeps all but a long tail (UA-093).
            const auto value = (focus.fixedValue.isNotEmpty() ? focus.fixedValue : valueText (focus.param)).substring (0, 32);
            const int nameW = 38 - value.length();
            detail << ' ' << focus.longName.substring (0, nameW).paddedRight (' ', nameW) << kDelimiter << value;
            lines[focusLine] = detail;
        }
        line0 = lines[0];
        line1 = lines[1];
    }

    void PixelFaceplateView::drawDisplay()
    {
        juce::String line0, line1;
        displayLines (line0, line1);
        // UA-082: contextual MOD notes now live in the existing display.
        if (page == page_model::kMod)
        {
            const juce::String n (selectedSlot + 1);
            if (focusVisible() && focus.section.startsWith ("modifier"))
                line1 = focus.section + " output: matrix source";
            else if (! focusVisible() || focus.section.startsWith ("slot"))
            {
                if (! focusVisible())
                    line0 = "slot " + n + ": " + valueText (partParameter ("mod" + n + "_source"))
                            + " " + juce::String::charToString (kArrow) + " "
                            + valueText (partParameter ("mod" + n + "_destination")) + ", "
                            + valueText (partParameter ("mod" + n + "_amount"));
                line1 = selectedSlot == 13 ? "slot 14: scaled by mod wheel"
                                           : "slot " + n + ": click names; drag amount";
            }
        }
        canvas.vfd (131, 21, line0.substring (0, 40), line1.substring (0, 40), 40);
    }

    //==========================================================================
    // Synth page

    void PixelFaceplateView::drawSynthPage()
    {
        auto row = [this] (int x, int rowIndex, const juce::String& title, const juce::String& section,
                           std::initializer_list<KnobSpec> specs, std::function<bool (const juce::String&)> enabled = {},
                           std::function<int (const juce::String&)> maxIndex = {},
                           std::function<juce::String (const juce::String&)> fixed = {}, int pitch = kPitch)
        {
            const int y = kRowY[rowIndex];
            const int w = (int) specs.size() * pitch;
            sectionBand (x, y, w, title);
            canvas.band (x, y + kLabelDy, w);
            sectionFrame (x, y, w, kRowH, title);
            int i = 0;
            for (const auto& s : specs)
            {
                const juce::String id (s.id);
                knob (x + pitch / 2 + i * pitch, y + kKnobDy, kKnobR, y + kLabelDy, partParameter (id), s.label, s.shortName, section,
                      enabled ? enabled (id) : true, maxIndex ? maxIndex (id) : -1, fixed ? fixed (id) : juce::String());
                ++i;
            }
        };

        for (int o = 1; o <= 2; ++o)
        {
            const juce::String n (o);
            const auto id = [&] (const char* suffix) { return "osc" + n + suffix; };
            const juce::String shape = id ("_shape"), param = id ("_parameter"), range = id ("_range"), tune = id ("_tune");
            row (o == 1 ? kLeft : 168, 0, "OSC " + n, "osc " + n,
                 { { shape.toRawUTF8(), "SHAPE", "shap" }, { param.toRawUTF8(), "PARAM", "parm" },
                   { range.toRawUTF8(), "RANGE", "rang" }, { tune.toRawUTF8(), "TUNE", "tune" } });
        }
        row (326, 0, "MIXER", "mixer",
             { { "mix_balance", "BAL", "bal" }, { "mix_operator", "XMOD", "xmod" }, { "mix_amount", "AMOUNT", "amt" },
               { "mix_sub_shape", "SUB", "sub" }, { "mix_sub_level", "SUB LV", "slvl" }, { "mix_noise", "NOISE", "nois" },
               { "mix_fuzz", "FUZZ", "fuzz" }, { "mix_crush", "CRUSH", "crsh" } });

        // On an SMR4 card the mode has no effect (the card is low-pass only):
        // MODE is greyed and reads LP; the stored mode is kept.
        const bool smr4 = page_model::partOnSmr4 (audioProcessor.editedPart(), [this] (const juce::String& id) { return rawInt (id); });
        // On a 4P card MODE does nothing at all: no key lit, every key struck.
        const bool fourPole = page_model::partOn4P (audioProcessor.editedPart(), [this] (const juce::String& id) { return rawInt (id); });
        row (kLeft, 1, "FILTER", "filter",
             { { "filter_cutoff", "CUTOFF", "cut" }, { "filter_resonance", "RESO", "res" }, { "filter_mode", "MODE", "mode" },
               { "filter_env", "ENV 2", "env2" }, { "filter_lfo", "LFO 2", "lfo2" } },
             {}, {}, [smr4, fourPole] (const juce::String& id)
             {
                 if (id != "filter_mode") return juce::String();
                 return smr4 ? juce::String ("lp") : fourPole ? juce::String (kNoModeFixed) : juce::String();
             });
        // The part's CARD: key in the FILTER head strip
        // over MODE, ENV 2 and LFO 2, as the SYNC key; a click lists the values
        // and the pick sets every voice on the part. MIXED when they differ.
        {
            const auto cards = page_model::partCards (audioProcessor.editedPart(), [this] (const juce::String& id) { return rawInt (id); });
            const juce::StringArray names[] = { voiceCardNames() };
            for (int s = 0; s < page_model::kNumPartCardSettings; ++s)
            {
                const int kx = kLeft + (2 + s) * kPitch + layout::kInset, ky = kRowY[1], kw = kPitch - 2 * layout::kInset;
                const bool on = ! cards.voices.empty();
                const int value = cards.value[s];
                const auto selected = value < 0 ? juce::String (page_model::kPartCardMixed)
                                    : s == page_model::kPartCard && page_model::cardOf (value) == page_model::kSmr4Card
                                        ? juce::String (page_model::smr4PoleName (value)) : names[s][value];
                const auto text = page_model::fitValue (selected, 5);
                const int tw = Canvas::width5 (text), lx = kx + (kw - tw) / 2;
                if (on)
                    canvas.selectorWell (kx, ky, kw, Canvas::bandHeight);
                else
                    canvas.fill (kx, ky, kw, Canvas::bandHeight, BLK);
                canvas.text5 (text, lx, ky + 2, ! on ? D3 : value < 0 ? LT : WH);
                const juce::String reason = "No voice plays this part (the MULTI page)";
                addHit ({ kx, ky, kw, Canvas::bandHeight }, [this, s, on, reason]
                {
                    if (! on)
                        return notify (reason, true);
                    showPartCards (s);
                });
                layoutItem (LayoutItem::button, { kx, ky, kw, Canvas::bandHeight }, juce::String ("part-") + page_model::kPartCardLabels[s],
                            "part-card-keys", { lx, ky + 2, tw, 7 });
                layoutItems.back().onGrid = false;
            }
        }

        for (int e = 1; e <= 3; ++e)
        {
            const juce::String n (e);
            juce::StringArray ids;
            for (const char* s : { "env#_attack", "env#_decay", "env#_sustain", "env#_release", "lfo#_shape", "lfo#_rate", "lfo#_sync" })
                ids.add (juce::String (s).replace ("#", n));
            const int x = e == 2 ? kLeft : 282;
            const int r = e == 1 ? 1 : 2;
            row (x, r, "ENVELOPE " + n + " + LFO " + n, "env/lfo " + n,
                 { { ids[0].toRawUTF8(), "ATK", "atk" }, { ids[1].toRawUTF8(), "DEC", "dec" },
                   { ids[2].toRawUTF8(), "SUS", "sus" }, { ids[3].toRawUTF8(), "REL", "rel" },
                   { ids[4].toRawUTF8(), "SHAPE", "shap" }, { ids[5].toRawUTF8(), "RATE", "rate" },
                   { ids[6].toRawUTF8(), "TRIG", "trig" } });
            // M91: the SYNC key over RATE, in the head strip: its LED lit while
            // the rate is a synced division.
            if (auto* rate = partParameter (ids[5]); isLfoRate (rate))
            {
                const int kx = x + 5 * kPitch + layout::kInset, ky = kRowY[r], kw = kPitch - 2 * layout::kInset;
                const bool synced = juce::roundToInt (rate->convertFrom0to1 (rate->getValue())) < knob_feel::kLfoSynced;
                const int tw = Canvas::width5 ("SYNC"), lx = kx + (kw - tw) / 2;
                canvas.selectorWell (kx, ky, kw, Canvas::bandHeight);
                canvas.text5 ("SYNC", lx, ky + 2, synced ? LED_ON : LT);
                addHit ({ kx, ky, kw, Canvas::bandHeight }, [this, rate] { toggleLfoSync (rate); });
                layoutItem (LayoutItem::button, { kx, ky, kw, Canvas::bandHeight }, rate->paramID + "-sync",
                            "lfo-sync-keys", { lx, ky + 2, tw, 7 });
                layoutItems.back().onGrid = false;
            }
        }
        // VOICE LFO follows FILTER, as on the hardware: its two knobs sit on a
        // 35 pixel pitch so it fills the 70 pixels up to ENVELOPE 1's column.
        constexpr int kVoiceLfoPitch = 35;
        row (kLeft + 5 * kPitch + kGap, 1, "VOICE LFO", "voice lfo",
             { { "voice_lfo_shape", "SHAPE", "shap" }, { "voice_lfo_rate", "RATE", "rate" } }, {}, {}, {}, kVoiceLfoPitch);

        // Maker's print: the right column, centred over rows 1 and 2 (off under
        // the OPTIONS, COLOURS and EXTRAS panels, which would cut it, A15-5).
        if (dialog != Dialog::Options && dialog != Dialog::Colours && page != page_model::kExtras)
        {
            constexpr int mid = (kRowY[1] + kRowY[2] + kRowH) / 2;
            canvas.text7c ("6 PART", 592, mid - 20, MID);
            canvas.text7c ("HYBRID", 592, mid - 10, MID);
            canvas.text7c ("POLYSYNTH", 592, mid, MID);
            canvas.fill (560, mid + 12, 64, 1, D3);
        }

        row (kLeft, 3, "PART", "part",
             { { "part_polyphony", "VOICE", "voic" }, { "part_legato", "LEG", "lega" }, { "part_volume", "VOLUME", "vol" },
               { "part_pan", "PAN", "pan" }, { "part_portamento", "GLIDE", "glid" }, { "part_octave", "OCT", "oct" },
               { "part_tuning", "TUNE", "tune" }, { "part_spread", "SPREAD", "sprd" } });

        // Scope: the waveform, curve or response of the section being edited.
        juce::String caption;
        const int sw = kRight - 320;
        canvas.well (320, kRowY[3] + 12, sw, kRowH - 13);
        drawScope (324, kRowY[3] + 16, sw - 8, kRowH - 21, caption);
        sectionBand (320, kRowY[3], sw, "SCOPE", caption);
        sectionFrame (320, kRowY[3], sw, kRowH);
    }

    void PixelFaceplateView::drawScope (int x, int y, int w, int h, juce::String& caption)
    {
        canvas.fill (x - 2, y - 2, w + 4, h + 4, BLK);
        canvas.fill (x, y, w, h, VOFF);
        const auto id = focus.param != nullptr ? engineIdOf (focus.param->paramID) : juce::String();
        const auto& section = focus.section;
        auto kind = scope::Kind::Mix;
        int index = section.getTrailingIntValue();
        if (section == "osc 1")
            kind = scope::Kind::Osc1;
        else if (section == "osc 2")
            kind = scope::Kind::Osc2;
        else if (section == "filter")
            kind = scope::Kind::Filter;
        else if (section.startsWith ("env/lfo"))
            kind = id.startsWith ("lfo") ? scope::Kind::Lfo : scope::Kind::Envelope;
        else if (section == "voice lfo")
            kind = scope::Kind::VoiceLfo;
        const auto level = scope::levels (kind, index, w, [this] (const juce::String& engineId) { return page_model::effectiveOscillatorValue (engineId, engineValue (engineId), audioProcessor.extraOn (AdditionId::Yam)); },
                                          caption);

        // Curve, then a halo around it.
        auto yOf = [&] (double v) { return y + h - 2 - juce::roundToInt (juce::jlimit (0.0, 1.0, v) * (h - 3)); };
        for (int i = 0; i < w; ++i)
        {
            if (level[(size_t) i] < 0.0)
                continue;
            const int y1 = yOf (level[(size_t) i]);
            const int y0 = i > 0 && level[(size_t) i - 1] >= 0.0 ? yOf (level[(size_t) i - 1]) : y1;
            for (int yy = juce::jmin (y0, y1); yy <= juce::jmax (y0, y1); ++yy)
                canvas.put (x + i, yy, VON);
        }
        std::vector<juce::Point<int>> halo;
        for (int yy = y; yy < y + h; ++yy)
            for (int xx = x; xx < x + w; ++xx)
                if (canvas.at (xx, yy) == VOFF
                    && ((xx > x && canvas.at (xx - 1, yy) == VON) || (xx < x + w - 1 && canvas.at (xx + 1, yy) == VON)
                        || (yy > y && canvas.at (xx, yy - 1) == VON) || (yy < y + h - 1 && canvas.at (xx, yy + 1) == VON)))
                    halo.push_back ({ xx, yy });
        for (auto p : halo)
            canvas.put (p.x, p.y, VHALO);
    }

    //==========================================================================
    // Modulation page

    void PixelFaceplateView::drawModPage()
    {
        constexpr int slotCount = 14, rowPitch = 13;
        const int matrixY = kRowY[0], matrixH = kRowY[2] - kRowY[0] + kRowH;
        sectionBand (kLeft, matrixY, kRight - kLeft, "MODULATION MATRIX", "SLOTS 1-14 OF 14");
        canvas.well (kLeft, matrixY + 12, kRight - kLeft, matrixH - 13);
        canvas.fill (kLeft + 4, matrixY + 16, kRight - kLeft - 8, matrixH - 21, BLK);

        for (int slot = 0; slot < slotCount; ++slot)
        {
            const juce::String n (slot + 1);
            const int y = matrixY + 21 + slot * rowPitch;
            const bool selected = slot == selectedSlot;
            auto* source = partParameter ("mod" + n + "_source");
            auto* destination = partParameter ("mod" + n + "_destination");
            auto* amount = partParameter ("mod" + n + "_amount");
            if (source == nullptr || destination == nullptr || amount == nullptr)
                continue;
            const int ink = selected ? BLK : VON;
            if (selected)
                canvas.fill (17, y - 3, 606, 13, VON);
            canvas.text5 (n.paddedLeft ('0', 2), 22, y, ink);
            // 13 characters, then the drop-down mark at the cell's right end.
            canvas.text5 (page_model::fitValue (valueText (source), 13), 42, y, ink);
            canvas.text5 (page_model::fitValue (valueText (destination), 13), 134, y, ink);
            const auto amountText = valueText (amount).toUpperCase();
            canvas.text5 (amountText, 243 - Canvas::width5 (amountText), y, ink);

            // Amount bar: 16 segments each way from the centre.
            const int value = juce::roundToInt (amount->convertFrom0to1 (amount->getValue()));
            const int lit = juce::roundToInt (std::abs (value) / 63.0 * 16.0);
            // Columns: amount ends 243, bar 252..542, last column 552..617 (8 px inset like the left).
            constexpr int barC = 396, segPitch = 9, segW = 8;
            canvas.fill (barC, y - 1, 2, 9, ink);
            for (int s = 0; s < 16; ++s)
            {
                const bool right = s < lit && value > 0, left = s < lit && value < 0;
                const int off = selected ? VHALO : VOFF;
                canvas.fill (barC + 3 + s * segPitch, y, segW, 7, right ? ink : off);
                canvas.fill (barC - 9 - s * segPitch, y, segW, 7, left ? ink : off);
            }
            if (slot == 13)
                canvas.text5 ("x WHEEL", 552, y, ink);  // scaled by the mod wheel; not cross-mod (UA-179)

            // The row is the slot: a click anywhere selects it and focuses its
            // amount; only the amount (its number and bar) drags (UA-055).
            const juce::String section = "slot " + n;
            Knob k;
            k.param = amount;
            k.label = "AMOUNT";
            k.shortName = "amt";
            k.longName = "mod " + n + " amount";
            k.section = section;
            k.horizontal = true;
            knobs.push_back (k);
            const int amountKnob = (int) knobs.size() - 1;
            {
                Hit row;
                row.area = { 15, y - 3, 610, rowPitch };
                row.onClick = [this, slot, k] { selectedSlot = slot; focus = k; };
                hits.push_back (std::move (row));
            }
            {
                Hit h;
                h.area = { 222, y - 3, 544 - 222, rowPitch };  // amount text 222..243, bar 252..542
                h.knob = amountKnob;
                h.onClick = [this, slot] { selectedSlot = slot; };
                hits.push_back (std::move (h));
            }
            // The source and destination are drop-downs: a click opens the
            // list under the cell, the wheel steps the value (within the
            // EXTRAS range, A17-1); the mark is the MULTI cells' (A20-1).
            for (const auto& [id, cx] : { std::pair<juce::String, int> { "mod" + n + "_source", 40 },
                                          std::pair<juce::String, int> { "mod" + n + "_destination", 132 } })
            {
                auto* p = partParameter (id);
                const bool isSource = id.endsWith ("_source");
                Knob dk;
                dk.control = Control::DropDown;
                dk.param = p;
                dk.label = isSource ? "SOURCE" : "DEST";
                dk.shortName = isSource ? "src" : "dst";
                dk.longName = "mod " + n + (isSource ? " source" : " destination");
                dk.section = section;
                dk.maxIndex = hardwareMaxOf (p);
                knobs.push_back (dk);
                Hit cell;
                cell.area = { cx, y - 3, 90, rowPitch };
                cell.knob = (int) knobs.size() - 1;
                cell.onClick = [this, slot, dk] { selectedSlot = slot; openList (dk); };
                listAnchors[p] = cell.area;
                hits.push_back (std::move (cell));
                for (int row = 0; row < 3; ++row)  // 5 x 3, as on the MULTI channel cells
                    canvas.fill (cx + 83 + row, y + 2 + row, 5 - 2 * row, 1, selected ? BLK : MID);
            }
        }

        layoutItem (LayoutItem::table, { kLeft, matrixY + 12, kRight - kLeft, matrixH - 13 }, "mod-matrix");
        layoutItems.back().onGrid = false;  // a text table: its columns follow the text, not the knob pitch
        sectionFrame (kLeft, matrixY, kRight - kLeft, matrixH, "MODULATION MATRIX");

        // Modifiers.
        for (int m = 0; m < 4; ++m)
        {
            const int x = kLeft + m * (3 * kPitch + kGap);
            const juce::String k (m + 1);
            const juce::String section = "modifier " + k;
            const int y = kRowY[3];
            sectionBand (x, y, 3 * kPitch, "MODIFIER " + k);
            canvas.band (x, y + kLabelDy, 3 * kPitch);
            knob (x + kPitch / 2, y + kKnobDy, kKnobR, y + kLabelDy, partParameter ("modifier" + k + "_in1"), "IN 1", "in1", section);
            knob (x + kPitch / 2 + kPitch, y + kKnobDy, kKnobR, y + kLabelDy, partParameter ("modifier" + k + "_operator"), "OP", "op", section);
            knob (x + kPitch / 2 + 2 * kPitch, y + kKnobDy, kKnobR, y + kLabelDy, partParameter ("modifier" + k + "_in2"), "IN 2", "in2", section);
            sectionFrame (x, y, 3 * kPitch, kRowH, "MODIFIER " + k);
        }
        // YAM filter additions occupy the unused end of the MOD page, not
        // the stock filter or modifier layout.
        if (audioProcessor.extraOn (AdditionId::Yam))
        {
            const int x = kLeft + 4 * (3 * kPitch + kGap), y = kRowY[3], w = 2 * kPitch;
            sectionBand (x, y, w, "YAM VCF");
            canvas.band (x, y + kLabelDy, w);
            knob (x + kPitch / 2, y + kKnobDy, kKnobR, y + kLabelDy,
                  partParameter ("yam_filter_velocity"), "VELO", "velo", "yam filter");
            knob (x + 3 * kPitch / 2, y + kKnobDy, kKnobR, y + kLabelDy,
                  partParameter ("yam_filter_tracking"), "KEY", "key", "yam filter");
            sectionFrame (x, y, w, kRowH, "YAM VCF");
        }
        else
        {
            canvas.text7c ("6 PART", 560, kRowY[3] + 15, MID);
            canvas.text7c ("HYBRID", 560, kRowY[3] + 25, MID);
            canvas.text7c ("POLYSYNTH", 560, kRowY[3] + 35, MID);
            canvas.fill (528, kRowY[3] + 47, 64, 1, D3);
        }
    }

    //==========================================================================
    // Multi page

    void PixelFaceplateView::drawMultiPage()
    {
        const int edited = audioProcessor.editedPart();

        // Voice cards.
        constexpr int cardY = kRowY[0], cardH = 106;
        const bool ownOutputs = audioProcessor.extraOn (AdditionId::OwnOutputs);
        for (int v = 0; v < kNumVoices; ++v)
        {
            const int x = kLeft + v * (kRight - kLeft + kGap) / kNumVoices;
            const int w = kLeft + (v + 1) * (kRight - kLeft + kGap) / kNumVoices - kGap - x;
            const int owner = rawInt (voicePartId (v)) - 1;  // -1 = off
            sectionBand (x, cardY, w, "VOICE " + juce::String (v + 1));
            // The display: the part and its patch. The well below shows the
            // card, so the card line has gone. The LEDs sit at its right end:
            // the card sounding, and the card on its own output bus.
            const int card = juce::jlimit (0, kNumVoiceCards - 1, rawInt (voiceCardId (v)));
            const bool fourPole = page_model::cardOf (card) == 1, smr4Card = page_model::cardOf (card) == page_model::kSmr4Card;
            canvas.well (x, cardY + 12, w, 23);
            canvas.fill (x + 2, cardY + 14, w - 4, 19, BLK);
            const juce::StringArray text = owner < 0 ? juce::StringArray { "off", "" }
                                                     : juce::StringArray { "part " + juce::String (owner + 1),
                                                                           lower (presets.presetName (owner)) };
            canvas.vfd (x + 5, cardY + 16, text, 13);
            canvas.led (x + w - 9, cardY + 17, voiceLit (v));
            canvas.led (x + w - 9, cardY + 26, audioProcessor.voiceDirect (v));

            // EDIT, then OUTPUT as two buttons: MIX and OWN.
            const int by = cardY + 36;
            const bool ownOutput = rawInt (voiceOutputId (v)) == 1;
            canvas.button (x + 3, by, 30, "EDIT", owner >= 0 && owner == edited, false);
            canvas.button (x + 35, by, 30, "MIX", ! ownOutput, false);
            canvas.button (x + 67, by, 30, "OWN", ownOutput, false);
            if (! ownOutputs)
                canvas.fill (x + 72, by + 9, 20, 1, MID);  // struck through: the extra is off
            addHit ({ x + 2, by - 1, 32, Canvas::buttonHeight + 2 }, [this, owner]
            {
                if (owner >= 0)
                {
                    editPart (owner);
                    showPage (0);
                }
            });
            const auto setOutput = [this, v] (bool own)
            {
                if (own && ! audioProcessor.extraOn (AdditionId::OwnOutputs))
                    return notify ("Turn on EXTRAS > OWN OUTS to give a voice its own output", true);
                if (auto* p = parameter (voiceOutputId (v)))
                {
                    p->beginChangeGesture();
                    p->setValueNotifyingHost (own ? 1.0f : 0.0f);
                    p->endChangeGesture();
                }
            };
            addHit ({ x + 34, by - 1, 32, Canvas::buttonHeight + 2 }, [setOutput] { setOutput (false); });
            addHit ({ x + 66, by - 1, 32, Canvas::buttonHeight + 2 }, [setOutput] { setOutput (true); });

            // The wells: the PART drop-down and the FILTER CARD buttons, on the
            // 38 px pitch; the CARD SETTINGS key at the right.
            const juce::String voiceNumber (v + 1);
            const int wellY = cardY + 74, labelY = cardY + 94;
            canvas.band (x, labelY, w);
            knob (x + 21, wellY, kKnobR, labelY, parameter (voicePartId (v)), "PART", "v" + voiceNumber, "voices");
            if (auto* p = parameter (voiceCardId (v)))
            {
                Knob k;
                k.param = p;
                k.label = "CARD";
                k.shortName = "card";
                k.longName = "voice " + voiceNumber + " card";
                k.section = "card " + voiceNumber;
                k.card = v;
                k.control = Control::Buttons;
                canvas.bandLabel (k.label, x + 59, labelY, mouseFocus.param == p && mouseFocus.section == k.section, true);
                knobs.push_back (k);
                Hit h;
                h.area = { x + 41, wellY - 18, 36, 36 };
                h.knob = (int) knobs.size() - 1;
                hits.push_back (std::move (h));
                drawWell (k, (int) knobs.size() - 1, x + 59, wellY);
            }
            const bool settings = smr4Card;
            const int sx = x + 79, sy = wellY - 18;
            if (settings)
                canvas.selectorWell (sx, sy, 16, 36);
            else
                canvas.well (sx, sy, 16, 36);
            for (int row = 0; row < 3; ++row)  // the down-arrow, 5 x 3
                canvas.fill (sx + 6 + row, sy + 16 + row, 5 - 2 * row, 1, settings ? LT : D3);
            cardAnchors[(size_t) v] = { sx, sy, 16, 36 };
            addHit ({ sx, sy, 16, 36 }, [this, v, settings, fourPole]
            {
                if (! settings)
                    return notify (! fourPole ? "The SVF card has no settings of its own"
                                   : "The 4P card is a 4-pole low-pass, with no settings of its own",
                                   ! fourPole ? false : true);
                showCardSettings (v);
            });
            sectionFrame (x, cardY, w, cardH, "VOICE " + juce::String (v + 1));
        }

        // Allocation.
        const int mode = rawInt (kVoiceModeId);
        const int unison = rawInt (kUnisonId);
        constexpr int y2 = cardY + cardH + kRowGap, allocW = 4 * kPitch;
        sectionBand (kLeft, y2, allocW, "VOICE ALLOCATION");
        canvas.band (kLeft, y2 + kLabelDy, 2 * kPitch);
        knob (kLeft + kPitch / 2, y2 + kKnobDy, kKnobR, y2 + kLabelDy, parameter (kVoiceModeId), "MODE", "mode", "allocation");
        knob (kLeft + kPitch / 2 + kPitch, y2 + kKnobDy, kKnobR, y2 + kLabelDy, parameter (kUnisonId), "G.UNI", "guni", "allocation", mode != 0);
        canvas.well (kLeft + 80, y2 + 17, 62, 30);
        canvas.fill (kLeft + 82, y2 + 19, 58, 26, BLK);
        // With EXTRAS > VOICE MODES off the stored mode is kept but every part
        // uses its own voicing: the box says so on its own line.
        const bool modesOff = valueIsOff (parameter (kVoiceModeId));
        canvas.vfdBox (kLeft + 82, y2 + 19, 58, 26, juce::StringArray { page_model::fitValue (plainValueText (parameter (kVoiceModeId)), 9).toLowerCase(),
                    modesOff ? juce::String ("(off)")
                             : mode == 0 ? juce::String ("unison -") : "unison " + juce::String (unison) }, 9, 2);

        // Three lines under the knobs: the CLOCK box takes the row below (UA-033).
        constexpr int allocH = kRowY[3] - kRowGap - y2;
        juce::String description;
        if (modesOff)
            description = "EXTRAS > VOICING is off: each part uses its own Voicing (Synth page), as the hardware.";
        else if (mode == 0)
            description = "Each part plays its own cards with its Voicing from the Synth page.";
        else
            description = (mode == 1 ? juce::String ("Notes step through cards 1 to 6, whatever part each plays.")
                                     : juce::String ("Each note takes the card resting longest; else the oldest."))
                          + (unison > 1 ? " Unison " + juce::String (unison) + "." : juce::String());
        canvas.well (kLeft, y2 + 66, allocW, allocH - 66);
        canvas.fill (kLeft + 2, y2 + 68, allocW - 4, allocH - 70, BLK);
        auto lines = wrap (lower (description), 24);
        lines.removeRange (3, lines.size());
        canvas.vfdBox (kLeft + 2, y2 + 68, allocW - 4, allocH - 70, lines, 24, 3);
        sectionFrame (kLeft, y2, allocW, allocH, "VOICE ALLOCATION");

        // The internal clock, as the hardware's multi page: tempo, groove
        // template and amount, and how long the clock runs on after the
        // last note (UA-033).
        {
            const int y = kRowY[3];
            sectionBand (kLeft, y, allocW, "CLOCK");
            canvas.band (kLeft, y + kLabelDy, allocW);
            const auto at = [] (int i) { return kLeft + kPitch / 2 + i * kPitch; };
            knob (at (0), y + kKnobDy, kKnobR, y + kLabelDy, parameter (kTempoId), "BPM", "bpm", "clock");
            knob (at (1), y + kKnobDy, kKnobR, y + kLabelDy, parameter (kGrooveTemplateId), "GROOVE", "grov", "clock");
            knob (at (2), y + kKnobDy, kKnobR, y + kLabelDy, parameter (kGrooveAmountId), "AMNT", "amnt", "clock");  // six letters overrun the 38 px pitch
            knob (at (3), y + kKnobDy, kKnobR, y + kLabelDy, parameter (kClockReleaseId), "LATCH", "ltch", "clock");
            sectionFrame (kLeft, y, allocW, kRowH, "CLOCK");
        }

        // Key ranges.
        constexpr int keysX = kLeft + allocW + kGap, keysW = kRight - keysX, keysH = allocH;
        sectionBand (keysX, y2, keysW, "MIDI CHANNELS AND KEY RANGES");
        canvas.well (keysX, y2 + 12, keysW, keysH - 13);
        canvas.fill (keysX + 2, y2 + 14, keysW - 4, keysH - 17, BLK);
        const int tableX = keysX + (keysW - 455) / 2;
        const int tableY = y2 + 14 +
            (keysH - 17 - (12 * (kNumParts - 1) + 7)) / 2;
        for (int p = 0; p < kNumParts; ++p)
        {
            const int y = tableY + p * 12;
            const int low = rawInt (partKeyLowId (p)), high = rawInt (partKeyHighId (p));
            const int ink = p == edited ? VON : VHALO;
            // The MIDI channel is a drop-down (omni, 1 .. 16): a click opens
            // its list, the wheel steps it; a grey arrow follows the value.
            const int channel = rawInt (partChannelId (p));
            canvas.text5 ("p" + juce::String (p + 1), tableX + 6, y, ink);
            canvas.text5 (channel == 0 ? juce::String ("omni") : "ch" + juce::String (channel), tableX + 24, y, ink);
            for (int row = 0; row < 3; ++row)  // 5 x 3
                canvas.fill (tableX + 50 + row, y + 2 + row, 5 - 2 * row, 1, MID);
            canvas.text5 (lower (noteName (low)).paddedRight (' ', 3) + " " + lower (noteName (high)), tableX + 60, y, ink);
            if (auto* pc = parameter (partChannelId (p)))
            {
                Knob k;
                k.param = pc;
                k.label = "MIDI CHANNEL";
                k.shortName = "ch";
                k.longName = "part " + juce::String (p + 1) + " midi channel";
                k.section = "part " + juce::String (p + 1);
                k.control = Control::DropDown;
                knobs.push_back (k);
                Hit h;
                h.area = { tableX + 22, y - 2, 36, 12 };  // rows 12 apart: the cells touch, no dead line (UA-056)
                h.knob = (int) knobs.size() - 1;
                listAnchors[k.param] = h.area;
                h.onClick = [this, k] { openList (k); };
                hits.push_back (std::move (h));
            }
            for (int note = 0; note < 128; ++note)
            {
                const int pc = note % 12;
                const bool black = pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10;
                // low above high plays the keys outside the range, as the hardware.
                const bool in = low <= high ? (note >= low && note <= high) : (note <= high || note >= low);
                canvas.fill (tableX + 98 + note * 2, y, 2, 7, in ? (black ? VHALO : VON) : (pc == 0 ? VHALO : VOFF));
            }
            canvas.text5 (lower (presets.presetName (p)).substring (0, 15), tableX + 360, y, ink);
        }
        layoutItem (LayoutItem::table, { keysX, y2 + 12, keysW, keysH - 13 }, "part-channels");
        layoutItems.back().onGrid = false;
        sectionFrame (keysX, y2, keysW, keysH, "MIDI CHANNELS AND KEY RANGES");
        for (int p = 0; p < kNumParts; ++p)
        {
            const int x = keysX + p * (keysW + kGap) / kNumParts, y = kRowY[3];
            const int w = keysX + (p + 1) * (keysW + kGap) / kNumParts - kGap - x;
            const juce::String n (p + 1);
            const juce::String section = p < 4 ? "keys 1-4" : "keys 5-6";
            sectionBand (x, y, w, "PART " + n);
            canvas.band (x, y + kLabelDy, w);
            knob (x + w / 4, y + kKnobDy, kKnobR, y + kLabelDy, parameter (partKeyLowId (p)), "LOW", n + "lo", section);
            knob (x + w - w / 4, y + kKnobDy, kKnobR, y + kLabelDy, parameter (partKeyHighId (p)), "HIGH", n + "hi", section);
            sectionFrame (x, y, w, kRowH, "PART " + n);
        }
    }

    //==========================================================================
    // Seq page: arpeggiator, the two step sequences and the note pattern

    void PixelFaceplateView::setEngineValue (const juce::String& engineId, int value)
    {
        if (auto* p = partParameter (engineId))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (p->convertTo0to1 ((float) value));
            p->endChangeGesture();
            edited();
        }
    }

    void PixelFaceplateView::drawSeqPage()
    {
        const int part = audioProcessor.editedPart();

        // Row 0, under the header boxes: lengths under PART, the arpeggiator
        // under PAGE, the rhythm of the arpeggiator, then the internal clock
        // (the hardware's multi page) and the part's raga.
        auto smallRow = [this] (int x, const juce::String& title, const juce::String& section,
                                std::initializer_list<KnobSpec> specs)
        {
            const int y = kRowY[0], w = (int) specs.size() * kPitch;
            sectionBand (x, y, w, title);
            canvas.band (x, y + kLabelDy, w);
            sectionFrame (x, y, w, kRowH, title);
            int i = 0;
            for (const auto& s : specs)
                knob (x + kPitch / 2 + kPitch * i++, y + kKnobDy, kKnobR, y + kLabelDy, partParameter (s.id), s.label,
                      s.shortName, section);
        };
        smallRow (kLeft, "LENGTH", "length",
                  { { "seq1_length", "SEQ 1", "seq1" }, { "seq2_length", "SEQ 2", "seq2" }, { "pattern_length", "PATT", "patt" } });
        smallRow (kPageBoxX, "ARPEGGIATOR", "arpeggiator",
                  { { "arp_mode", "MODE", "mode" }, { "arp_direction", "DIR", "dir" }, { "arp_octave", "OCT", "oct" },
                    { "arp_pattern", "PATTERN", "patt" }, { "arp_divider", "STEP", "step" } });
        {
            const int x = 326, y = kRowY[0], w = kRight - 2 * (kPitch + kGap) - x;
            const int pattern = engineValue ("arp_pattern");
            const int playing = audioProcessor.currentStep (part, 3);
            const juce::String bits (ambika::plugin::ArpeggiatorPatternName (pattern));
            sectionBand (x, y, w, "ARP PATTERN", juce::String (pattern + 1));
            canvas.well (x, y + 12, w, kRowH - 13);
            canvas.fill (x + 2, y + 14, w - 4, kRowH - 17, BLK);
            const int cellsX = x + 8, cellsW = w - 16;
            int step = 0;
            for (auto c : bits)
            {
                if (c != 'x' && c != '.')
                    continue;
                const int cx0 = cellsX + step * cellsW / 16, cx1 = cellsX + (step + 1) * cellsW / 16 - 4;
                const bool on = c == 'x';
                const int ink = step == playing && on ? VON : on ? VHALO : VOFF;
                canvas.fill (cx0, y + 22, cx1 - cx0, 14, ink);
                canvas.text5 (juce::String (step + 1), cx0 + (cx1 - cx0 - Canvas::width5 (juce::String (step + 1))) / 2, y + 40,
                              step == playing ? VON : VOFF);
                ++step;
            }
            sectionFrame (x, y, w, kRowH, "ARP PATTERN");
        }
        const auto oneKnob = [this] (int x, const juce::String& title, juce::RangedAudioParameter* p,
                                     const juce::String& label, const juce::String& shortName, const juce::String& section)
        {
            const int y = kRowY[0];
            sectionBand (x, y, kPitch, title);
            canvas.band (x, y + kLabelDy, kPitch);
            sectionFrame (x, y, kPitch, kRowH, title);
            knob (x + kPitch / 2, y + kKnobDy, kKnobR, y + kLabelDy, p, label, shortName, section);
        };
        oneKnob (kRight - 2 * kPitch - kGap, "CLOCK", parameter (kTempoId), "BPM", "bpm", "clock");
        oneKnob (kRight - kPitch, "SCALE", partParameter ("part_raga"), "RAGA", "raga", "scale");

        // Rows 1-3: 16 steps across the whole panel; the display shows them
        // eight at a time.
        const auto stepX = [] (int i) { return kLeft + (2 * i + 1) * (kRight - kLeft) / 32; };
        // The knob each playing step reads (steps 17-32 read the neighbouring
        // memory, as the hardware: see PartSettings::sequence_value()).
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
        for (int s = 0; s < 2; ++s)
        {
            const int y = kRowY[1 + s];
            const juce::String n (s + 1), prefix = "seq" + n + "_step";
            sectionBand (kLeft, y, kRight - kLeft, "SEQUENCE " + n, "LENGTH " + juce::String (engineValue ("seq" + n + "_length")));
            canvas.band (kLeft, y + kLabelDy, kRight - kLeft);
            sectionFrame (kLeft, y, kRight - kLeft, kRowH, "SEQUENCE " + n);
            for (int i = 0; i < 16; ++i)
            {
                const int cx = stepX (i);
                const juce::String step (i + 1);
                knob (cx, y + kKnobDy, kKnobR, y + kLabelDy, partParameter (prefix + step), step, "st" + step,
                      "seq " + n + (i < 8 ? " 1-8" : " 9-16"));
                canvas.led (cx - 2, y + 12, lit[s][i]);
            }
        }
        {
            const int y = kRowY[3];
            sectionBand (kLeft, y, kRight - kLeft, "PATTERN",
                         "CLICK NAME: REST / NOTE / TIE   BAR: VELOCITY   LENGTH "
                             + juce::String (engineValue ("pattern_length")));
            canvas.band (kLeft, y + kLabelDy, kRight - kLeft);
            sectionFrame (kLeft, y, kRight - kLeft, kRowH, "PATTERN");
            for (int i = 0; i < 16; ++i)
            {
                const int cx = stepX (i);
                const juce::String step (i + 1);
                const int note = engineValue ("pattern_note" + step);
                const int velocity = engineValue ("pattern_velocity" + step);
                const bool gate = engineValue ("pattern_gate" + step) != 0;
                const bool tie = gate && engineValue ("pattern_legato" + step) != 0;
                knob (cx, y + kKnobDy, kKnobR, y + kLabelDy, partParameter ("pattern_note" + step),
                      gate ? lower (noteName (note)) : juce::String ("REST"), "nt" + step,
                      juce::String ("pattern") + (i < 8 ? " 1-8" : " 9-16"), true);
                canvas.led (cx - 2, y + 12, lit[2][i]);
                // Velocity: centred horizontally beneath the note knob.
                constexpr int barW = 27, barH = 4;
                const int barX = cx - barW / 2;
                const int barY = y + kKnobDy + kKnobR + 3;
                const int filled = (velocity * barW + 63) / 127;
                const auto* velocityParam = partParameter ("pattern_velocity" + step);
                const bool barFocus = velocityParam != nullptr && focus.param == velocityParam;
                canvas.fill (barX, barY, barW, barH, barFocus ? D2 : D1);
                canvas.fill (barX, barY, filled, barH, gate || barFocus ? LT : MID);
                if (auto* vp = partParameter ("pattern_velocity" + step))
                {
                    Knob k;
                    k.param = vp;
                    k.label = "VELOCITY";
                    k.shortName = "vl" + step;
                    k.longName = "pattern step " + step + " velocity";
                    k.section = juce::String ("pattern") + (i < 8 ? " 1-8" : " 9-16");
                    k.control = Control::Dial;
                    knobs.push_back (k);
                    Hit bar;
                    // Velocity hit area excludes the visible knob and label.
                    bar.area = { barX - 1, barY - 2, barW + 2, barH + 4 };
                    bar.knob = (int) knobs.size() - 1;
                    hits.push_back (std::move (bar));
                }
                // Note states: explicit REST, normal note, inverted tie.
                const int labelY = y + kLabelDy;
                auto noteLabel = lower (noteName (note));

                if (tie)
                {
                    const auto spaced = noteLabel + " T";
                    noteLabel = Canvas::width7 (spaced) <= 32
                        ? spaced : noteLabel + "T";
                }

                if (! gate)
                    canvas.text7c ("REST", cx, labelY + 2, MID);
                else
                    canvas.bandLabel (noteLabel, cx, labelY, tie, true);

                // Focus underline, independent of the note state.
                if (focus.param != nullptr &&
                    focus.param == partParameter ("pattern_note" + step))
                    canvas.fill (cx - 2, labelY + Canvas::bandHeight - 2,
                                 5, 1, tie ? D1 : LT);

                Hit h;
                h.area = { cx - 17, y + kLabelDy, 34, Canvas::bandHeight };
                h.onClick = [this, step, gate, tie]
                {
                    // rest -> note -> tie -> rest
                    setEngineValue ("pattern_gate" + step, tie ? 0 : 1);
                    setEngineValue ("pattern_legato" + step, gate && ! tie ? 1 : 0);
                    focusParameter ("pattern_note" + step);
                };
                hits.push_back (std::move (h));
            }
        }
    }

    //==========================================================================
    // Presets page

    juce::StringArray PixelFaceplateView::libraryTags() const
    {
        auto tags = PresetManager::standardTags();
        for (const auto& info : library)
            for (const auto& t : info.tags)
                if (! tags.contains (t, true))
                    tags.add (t);
        return tags;
    }

    // The EXTRAS panel, under its key like OPTIONS: one toggle per feature
    // eureka adds to the hardware, the master first. A click on a line flips
    // it. A click outside, the key again or Escape closes it.
    void PixelFaceplateView::drawExtrasPage()
    {
        // Sized to its content (M96-M98): two columns of extras keys and a
        // third of SET ALL keys, all of one width, under the EXTRAS key; the
        // help for the key under focus below, wrapped to the panel.
        // Every control here is a key of one width on the popup's key grid
        // (kPopRowH down, 4 px apart across, as equalRow); lit = on. Red LEDs
        // belong only over the PART and PAGE keys, so none here.
        constexpr int in = layout::kInset, perColumn = 6, keyGap = 4, y = kPopY;
        const auto& rows = page_model::extrasRows();
        const juce::StringArray keys { page_model::kHardwareButton, page_model::kAllOnButton,
                                       page_model::kBypassAllButton, page_model::kSaveDefaultButton };
        int keyW = 0;
        for (const auto& row : rows)
            if (row.id != AdditionId::Count)
                keyW = juce::jmax (keyW, Canvas::width7 (row.label) + 2 * in + 2);
        for (const auto& s : keys)
            keyW = juce::jmax (keyW, Canvas::width7 (s) + 2 * in + 2);
        const int colW = keyW;
        const int w = in + colW + keyGap + colW + kGap + keyW + in;
        const int keyX = extrasKeyArea.isEmpty() ? kRight : extrasKeyArea.getX();
        const int x0 = juce::jmin (keyX, kRight - w);
        constexpr int descY = popRowY (perColumn), descLines = 4, descH = descLines * 9 + 8;
        constexpr int h = descY + descH + in + 2 - y;
        const bool master = audioProcessor.extrasMasterOn();
        const auto summary = page_model::extrasSummary (master, audioProcessor.extrasMask());
        addBackdrop ([this] { toggleExtras(); });
        addHit ({ x0 - 1, y - 1, w + 2, h + 2 }, [] {});
        popupPanel (x0, y, w, h, "EXTRAS", summary);

        static const char* const shortNames[] = { "xtra", "pan", "pmod", "vmod", "unis", "yam",
                                                   "rout", "outs", "gain", "", "whis", "lvl", "slfo" };
        static_assert (std::size (shortNames) == 1 + kNumAdditions, "one slot per stable extras bit plus master");
        // The master switch is the BYPASS ALL key now, not a line; with no line
        // under focus the help shows what BYPASS ALL does.
        const page_model::ExtrasRow* described = nullptr;
        int slot = 0;
        for (size_t i = 0; i < rows.size(); ++i)
        {
            const auto& row = rows[i];
            auto* p = parameter (row.hostId);
            if (p == nullptr || row.id == AdditionId::Count || ! page_model::extraOffered (row.id))
                continue;
            const bool isMaster = false;
            const bool on = audioProcessor.extraSwitch (row.id);
            const int column = slot / perColumn, x = x0 + in + column * (colW + keyGap);
            const int ry = popRowY (slot % perColumn);
            ++slot;
            const juce::String section = column == 0 ? "extras" : "extras 2";

            Knob k;
            k.param = p;
            k.label = row.label;
            k.shortName = shortNames[(size_t) row.id + 1];
            k.longName = lower ("extras " + row.label);
            k.section = section;
            k.control = Control::Toggle;  // a click flips it; no drag, no wheel
            knobs.push_back (k);
            Hit hit;
            hit.area = { x - 1, ry - 1, colW + 2, Canvas::buttonHeight + 2 };
            hit.knob = (int) knobs.size() - 1;
            hit.onClick = [this, isMaster, id = row.id, on]
            {
                edited();
                if (isMaster)
                    audioProcessor.setExtrasMaster (! on);
                else
                    audioProcessor.setExtra (id, ! on);
            };
            hits.push_back (std::move (hit));

            // The key under focus is named in the help below; while bypassed
            // every key shows off (each keeps its switch, the help says so).
            if (focus.param == p)
                described = &row;
            canvas.button (x, ry, colW, row.label, on && master, false);
            const int tw = Canvas::width7 (row.label);
            layoutItem (LayoutItem::button, { x, ry, colW, Canvas::buttonHeight }, row.hostId, "extras-toggles",
                        { x + (colW >> 1) - (tw >> 1), ry + 5, tw, 7 });
            layoutItems.back().onGrid = false;
        }

        // SET ALL: four keys, a group of their own (kGap) right of the extras,
        // from the same first row.
        {
            const int kx = x0 + w - in - keyW;
            const std::function<void()> actions[] = {
                [this]
                {
                    audioProcessor.setAllExtras (false);
                    notify ("EXTRAS off: the plug-in behaves as the hardware");
                },
                [this]
                {
                    audioProcessor.setAllExtras (true);
                    notify ("Every EXTRA on");
                },
                [this, master]
                {
                    edited();
                    audioProcessor.setExtrasMaster (! master);
                    notify (master ? "BYPASS ALL: plays exactly like the Ambika" : "EXTRAS back as they were set");
                },
                [this]
                {
                    audioProcessor.saveExtrasAsDefault();
                    notify ("These EXTRAS are now the default for new instances and INIT ALL");
                } };
            // HARDWARE lit when every extra is off, ALL ON when every one is on
            // and not bypassed, BYPASS ALL while the extras are bypassed.
            // Each extra's own switch, which BYPASS ALL leaves as it is.
            bool anyOn = false, allOn = true;
            for (int a = 0; a < kNumAdditions; ++a)
            {
                if (! additionOffered (additionAt (a))) continue;
                const bool s = audioProcessor.extraSwitch (additionAt (a));
                anyOn = anyOn || s;
                allOn = allOn && s;
            }
            const bool lit[] = { ! anyOn, master && allOn, ! master, false };
            for (int i = 0; i < 4; ++i)
                button (kx, popRowY (i), keyW, keys[i], lit[i], actions[i], false);
        }

        // What the row under focus does, and what off means; with none, BYPASS ALL.
        {
            juce::StringArray text;
            const int chars = (w - 2 * in - 12) / 6;
            if (described == nullptr)
            {
                text.add (juce::String ("bypass all: ") + (master ? "off" : "on"));
                text.addArray (wrap (juce::String (page_model::kBypassAllHelp).fromFirstOccurrenceOf (": ", false, false), chars));
            }
            else
            {
                const bool on = audioProcessor.extraSwitch (described->id);
                text.add (lower (described->label) + ": " + (on ? "on" : "off")
                          + (on && ! master ? " (bypassed)" : ""));
                text.addArray (wrap (lower (described->description), chars));
            }
            while (text.size() > descLines)
                text.remove (text.size() - 1);
            canvas.well (x0 + in, descY, w - 2 * in, descH);
            canvas.fill (x0 + in + 2, descY + 2, w - 2 * in - 4, descH - 4, BLK);
            canvas.vfd (x0 + in + 6, descY + 4, text, chars);
        }
    }

    void PixelFaceplateView::drawPresetsPage()
    {
        // Search.
        constexpr int leftW = 388, rightX = kLeft + leftW + kGap, rightW = kRight - rightX;
        constexpr int top = kRowY[0], libY = top + 40, actionY = kRowY[3] + 24, bottom = kRowY[3] + kRowH;
        // Search and sort share one section: the field (names, tags, authors),
        // then the four sort keys, the active one lit and named in the band.
        // The keys keep the 3 px inset and 4 px gap of the TAGS keys, so the lit one
        // stays inside the frame.
        constexpr int sortKeyW = 36, sortW = 5 * sortKeyW + 4 * 4, sortX = kLeft + leftW - 3 - sortW,
                      searchW = sortX - 4 - kLeft;
        const int currentSort = audioProcessor.presetSortOrder();
        sectionBand (kLeft, top, leftW, "SEARCH / TYPE",
                     juce::String ("SORT ") + preset_sort::longLabel (preset_sort::orderFromInt (currentSort)));
        canvas.well (kLeft, top + 12, searchW, 20);
        canvas.fill (kLeft + 2, top + 14, searchW - 4, 16, BLK);
        canvas.vfd (kLeft + 7, top + 18, juce::StringArray { lower (search).getLastCharacters ((searchW - 14) / 6 - 1) + "_" }, (searchW - 14) / 6);
        addHit ({ kLeft, top + 12, searchW, 20 }, [] {});  // typing goes here anyway; Escape clears (A01-1)
        for (int o = 0; o < 5; ++o)
            button (sortX + o * (sortKeyW + 4), top + 13, sortKeyW,
                    preset_sort::filterLabel (o), libraryType == o, [this, o]
                    {
                        libraryType = o; scrollRow = 0; applyFilter();
                    }, false);
        sectionFrame (kLeft, top, leftW, 33);

        // Library.
        const int libH = actionY - 8 - libY;
        sectionBand (kLeft, libY, leftW, "LIBRARY", juce::String ((int) filtered.size()) + " PRESETS");
        canvas.well (kLeft, libY + 12, leftW, libH - 13);
        canvas.fill (kLeft + 2, libY + 14, leftW - 4, libH - 17, BLK);
        const int rows = (int) filtered.size();
        scrollRow = juce::jlimit (0, juce::jmax (0, rows - kLibraryRows), scrollRow);
        // Heading line: PRESET, TAGS, FILE; clicking one sorts by it (PRESET again
        // reverses), the active one lit like a selected row.
        constexpr int nameX = kLeft + 6, authorX = kLeft + 120, tagsX = kLeft + 258, fileX = kLeft + leftW - 50, headY = libY + 18;
        const auto sortOrder = preset_sort::orderFromInt (currentSort);
        const juce::String presetHead = sortOrder == preset_sort::Order::NameZA ? "preset z-a"
                                      : sortOrder == preset_sort::Order::NameAZ ? "preset a-z" : "preset";
        const juce::String authorHead =
            sortOrder == preset_sort::Order::AuthorAZ ? "author a-z" :
            sortOrder == preset_sort::Order::AuthorZA ? "author z-a" : "author";

        struct Head { preset_sort::Column column; juce::String label; int x, w; };
        const Head heads[] { { preset_sort::Column::Name, presetHead, nameX, authorX - nameX - 6 },
                              { preset_sort::Column::Author, authorHead, authorX, tagsX - authorX - 6 },
                             { preset_sort::Column::Tags, "tags", tagsX, fileX - tagsX - 6 },
                             { preset_sort::Column::File, "type", fileX, kLeft + leftW - 10 - fileX } };
        for (const auto& h : heads)
        {
            const bool active = h.column == preset_sort::columnOf (sortOrder);
            if (active)
                canvas.fill (h.x - 3, headY - 1, Canvas::width5 (h.label) + 6, 9, VON);
            canvas.text5 (h.label, h.x, headY, active ? BLK : VHALO);
        }
        canvas.fill (kLeft + 3, headY + 9, leftW - 12, 1, D1);
        for (int i = 0; i < kLibraryRows; ++i)
        {
            const int row = scrollRow + i;
            const int y = headY + 12 + i * 10;
            if (row >= rows)
                break;
            const auto& info = filtered[(size_t) row];
            const bool selected = row == selectedRow;
            const bool loaded = preset_sort::isCurrent (presets, audioProcessor.editedPart(), info);
            if (selected)
                canvas.fill (kLeft + 3, y - 1, leftW - 12, 9, D3);
            if (loaded)
                canvas.fill (kLeft + 6, y + 1, 4, 4, WH);
            const auto slotLabel = presets.midiSlotLabelForFile (info.file);
            const auto displayedName = slotLabel.isEmpty() ? info.name
                : slotLabel.getLastCharacters (5).removeCharacters (" ") + " " + info.name;
            canvas.text5 ((displayedName + (loaded && preset_sort::currentModified (presets, audioProcessor.editedPart(), info.objectType) ? "*" : "")).substring (0, (authorX - (kLeft + 12) - 6) / 6), kLeft + 12, y, VON);
            canvas.text5 (info.author.substring (0, (tagsX - authorX - 6) / 6),
                          authorX, y, VON);
            canvas.text5 (info.tags.joinIntoString (",").substring (0, (fileX - tagsX - 6) / 6), tagsX, y, VHALO);
            canvas.text5 (lower (preset_sort::typeLabel (preset_sort::typeOf (info))), fileX, y, VHALO);
            Hit h;
            h.area = { kLeft + 2, y - 1, leftW - 10, 10 };
            h.presetRow = row;
            h.onClick = [this, row] { selectRow (row); };
            h.onDoubleClick = [this, row] { selectRow (row); loadSelected(); };
            h.onWheel = [this] (int d) { scrollRow -= d * 3; };
            hits.push_back (std::move (h));
        }
        if (rows > kLibraryRows)
        {
            const int track = libH - 23, trackY = libY + 15, barX = kLeft + leftW - 7;
            const int barH = juce::jmax (6, track * kLibraryRows / rows);
            const int barY = trackY + (track - barH) * scrollRow / juce::jmax (1, rows - kLibraryRows);
            canvas.fill (barX, trackY, 2, track, D1);
            canvas.fill (barX, barY, 2, barH, MID);
            // The bar drags like the drop-down's (A17-4).
            libraryBarArea = { barX - 3, trackY, 8, track };
            libraryThumbH = barH;
            libraryThumbY = barY;
        }
        else
            libraryBarArea = {};
        {
            Hit h;  // wheel anywhere on the list
            h.area = { kLeft, libY + 12, leftW, libH - 13 };
            presetContextScrollArea = h.area;
            h.onWheel = [this] (int d) { scrollRow -= d * 3; };
            hits.insert (hits.end() - juce::jmin ((int) hits.size(), juce::jmin (kLibraryRows, juce::jmax (0, rows - scrollRow))), h);
        }
        if (! libraryBarArea.isEmpty())
        {
            Hit bar;
            bar.area = libraryBarArea;
            bar.onClick = [this]
            {
                const int at = clickPoint.y - libraryThumbY;
                libraryGrabOffset = at >= 0 && at < libraryThumbH ? at : -1;
                libraryBarDragging = true;
                dragLibraryBar (clickPoint.y);
            };
            bar.onWheel = [this] (int d) { scrollRow -= d * 3; };
            hits.push_back (std::move (bar));
        }

        for (const auto& h : heads)
            addHit ({ h.x - 3, headY - 2, h.w + 6, 11 }, [this, column = h.column]
            {
                const auto now = preset_sort::orderFromInt (audioProcessor.presetSortOrder());
                audioProcessor.setPresetSortOrder ((int) preset_sort::headerClick (now, column));
                scrollRow = 0;
                applyFilter();
            });

        sectionFrame (kLeft, libY, leftW, libH);

        // Tags.
        constexpr int tagsH = 104;
        sectionBand (rightX, top, rightW, "TAGS",
                     juce::String ("ORIGIN ") + preset_sort::originLabel (libraryOrigin));
        addHit ({ rightX + rightW - 90, top, 90, 12 }, [this]
        {
            libraryOrigin = (libraryOrigin + 1) % 4;
            scrollRow = 0;
            applyFilter();
        });
        const auto tags = libraryTags();
        for (int i = 0; i < juce::jmin (16, tags.size()); ++i)
        {
            const auto tag = tags[i];
            const bool on = activeTags.contains (tag, true);
            auto label = tag;
            while (Canvas::width7 (label) > 46)
                label = label.dropLastCharacters (1);
            button (rightX + 3 + (i % 4) * 56, top + 15 + (i / 4) * 22, 52, label, on, [this, tag]
            {
                if (activeTags.contains (tag, true))
                    activeTags.removeString (tag, true);
                else
                    activeTags.add (tag);
                applyFilter();
            }, false);
        }

        sectionFrame (rightX, top, rightW, tagsH);

        // Details of the selected preset, above VERSIONS.
        const int actionH = bottom - actionY, versionsY = actionY - 8 - actionH;
        const int detailsY = top + tagsH + 7, detailsH = versionsY - 8 - detailsY;
        sectionBand (rightX, detailsY, rightW, "DETAILS");
        canvas.well (rightX, detailsY + 12, rightW, detailsH - 13);
        canvas.fill (rightX + 2, detailsY + 14, rightW - 4, detailsH - 17, BLK);
        constexpr int cols = 36;
        juce::StringArray lines;
        if (const auto* info = selectedPreset())
        {
            lines.add (info->name);
            const auto slotLabel = presets.midiSlotLabelForFile (info->file);
            lines.add (slotLabel.isEmpty() ? juce::String (preset_sort::fullTypeLabel (info->objectType)) + " / " + preset_sort::provenanceLabel (*info)
                                           : slotLabel + " / " + preset_sort::provenanceLabel (*info));
            lines.addArray (wrap ("tags: " + (info->tags.isEmpty() ? juce::String ("-") : info->tags.joinIntoString (", ")), cols));
            lines.add ("by: " + (info->author.isEmpty() ? juce::String ("-") : info->author));
            lines.add (info->factory ? juce::String ("factory program, read only")
                                     : "saved " + info->modified.formatted ("%Y-%m-%d %H:%M"));
            if (info->multi)
            {
                lines.add ("MULTI: LOADS ALL SIX PARTS");
                for (int p = 0; p < info->partNames.size(); p += 2)
                    lines.add (juce::String (p + 1) + " " + lower (info->partNames[p]).substring (0, 14).paddedRight (' ', 15)
                               + (p + 1 < info->partNames.size() ? juce::String (p + 2) + " " + info->partNames[p + 1].substring (0, 14) : juce::String()));
            }
            lines.add ({});
            lines.addArray (wrap (lower (info->comment), cols));
        }
        else
        {
            lines.addArray (wrap ("no preset selected.", cols));
            lines.add ({});
            lines.addArray (wrap ("click a preset to select it; double-click or enter loads it into part "
                                      + juce::String (audioProcessor.editedPart() + 1) + ".",
                                  cols));
            lines.add ({});
            lines.addArray (wrap ("ESC deselects. Type to search. Filter object type and origin.", cols));
        }
        const int detailLines = (detailsH - 20) / 9;  // 9 px VFD line pitch inside the well
        lines.removeRange (detailLines, lines.size());
        while (lines.size() < detailLines)
            lines.add ({});
        canvas.vfd (rightX + 6, detailsY + 18, lines, cols);
        sectionFrame (rightX, detailsY, rightW, detailsH);

        // VERSIONS: the hardware's copy | swap | paste | << | >> | keep
        // (version_manager.cc), on the object of the TYPE filter of the
        // edited part (ALL: the object last stored as a version, else PROGRAM).
        {
            auto& clip = audioProcessor.clipboard();
            using Clip = StorageClipboard;
            const int part = audioProcessor.editedPart();
            const auto object = clip.objectFor (libraryType, part);
            sectionBand (rightX, versionsY, rightW, "VERSIONS",
                         juce::String (Clip::label (object)) + (object == Clip::Object::Multi ? juce::String() : " PT" + juce::String (part + 1))
                             + " V" + juce::String (clip.version (object, part)));
            juce::StringArray labels;
            for (int a = 0; a < Clip::kNumActions; ++a)
                labels.add (Clip::keyLabel ((Clip::Action) a));
            const auto xs = buttonRow (rightX, rightW, labels);
            for (int a = 0; a < Clip::kNumActions; ++a)
            {
                const auto action = (Clip::Action) a;
                button (xs[(size_t) a].getStart(), versionsY + 16, xs[(size_t) a].getLength(), labels[a], false, [this, action]
                {
                    auto& c = audioProcessor.clipboard();
                    const auto o = c.objectFor (libraryType, audioProcessor.editedPart(), action);
                    notify (c.perform (action, o, audioProcessor.editedPart()));
                }, false);
            }
            sectionFrame (rightX, versionsY, rightW, actionH);
        }

        // Actions.
        const int actionButtonY = actionY + 16;
        const auto* selected = selectedPreset();
        sectionBand (kLeft, actionY, leftW, "PRESET", selected != nullptr && selected->factory ? "READ ONLY" : "");
        const auto ax = buttonRow (kLeft, leftW, { "LOAD", "EDIT", "DELETE", "FOLDER", "RESCAN", "SAVE AS" });
        const auto at = [&ax] (int i) { return ax[(size_t) i].getStart(); };
        const auto aw = [&ax] (int i) { return ax[(size_t) i].getLength(); };
        button (at (0), actionButtonY, aw (0), "LOAD", false, [this] { loadSelected(); }, false);
        button (at (1), actionButtonY, aw (1), "EDIT", false, [this] { openRename(); }, false);
        button (at (2), actionButtonY, aw (2), deleteArmed ? "SURE?" : "DELETE", deleteArmed, [this] { deleteSelected(); }, false);
        button (at (3), actionButtonY, aw (3), "FOLDER", false, [this]
        {
            presets.prepareDirectory();
            presets.getDirectory().revealToUser();
        }, false);
        button (at (4), actionButtonY, aw (4), "RESCAN", false, [this]
        {
            refreshLibrary();
            notify ("Library rescanned: " + juce::String ((int) library.size()) + " presets");
        }, false);
        button (at (5), actionButtonY, aw (5), "SAVE AS", false, [this] { showSaveDialog(); }, false);
        sectionFrame (kLeft, actionY, leftW, actionH);

        // Ambika files.
        sectionBand (rightX, actionY, rightW, "IMPORT AMBIKA FILES");
        {
            const auto xs = buttonRow (rightX, rightW, { "TO PART", "TO LIBRARY" });
            button (xs[0].getStart(), actionButtonY, xs[0].getLength(), "TO PART", false, [this] { loadAmbikaFile(); }, false);
            button (xs[1].getStart(), actionButtonY, xs[1].getLength(), "TO LIBRARY", false, [this] { importToLibrary(); }, false);
        }
        sectionFrame (rightX, actionY, rightW, actionH);
    }

    //==========================================================================
    // Save / rename dialog and the INIT popup

    void PixelFaceplateView::textField (int x, int y, int w, const juce::String& label, int field)
    {
        const bool focused = focusedField == field;
        if (focused)
        {
            canvas.fill (x - 91, y + 5, Canvas::width7 (label) + 6, 11, LT);
            canvas.text7 (label, x - 88, y + 7, D1);
        }
        else
            canvas.text7 (label, x - 88, y + 7, LT);
        canvas.well (x, y, w, 20);
        canvas.fill (x + 2, y + 2, w - 4, 16, BLK);
        const int columns = (w - 12) / 6;
        auto text = fieldText[field] + (focused ? "_" : "");
        if (text.length() > columns)
            text = text.substring (text.length() - columns);
        canvas.text5 (text, x + 6, y + 6, VON);
        addHit ({ x - 91, y, w + 91, 20 }, [this, field] { focusedField = field; });
    }

    bool PixelFaceplateView::dialogClash() const
    {
        const auto name = fieldText[0].trim();
        if (name.isEmpty())
            return false;
        const bool multi = dialog == Dialog::SaveMulti
                           || (dialog == Dialog::Rename && PresetManager::isEurekaMulti (renaming));
        const auto file = dialog == Dialog::Rename ? (multi ? presets.multiFileForName (name) : presets.fileForName (name))
                                                   : preset_sort::destination (presets, saveType, name);
        if (dialog == Dialog::Rename)
            return file.existsAsFile() && file != renaming;
        return file.existsAsFile();
    }

    void PixelFaceplateView::drawDialog()
    {
        if (dialog == Dialog::Rename)
        {
            drawPresetEdit();
            return;
        }
        addHit ({ 0, 0, canvasWidth, canvasHeight }, [] {});  // modal
        addHit (saveKeyArea, [this] { closeDialog(); });
        const bool rename = dialog == Dialog::Rename;
        constexpr int x0 = 60, y0 = kRowY[0], w0 = 520, h0 = 228, fx = x0 + 96, fw = 416;
        static_assert (fx + fw == x0 + w0 - 8, "dialog content keeps 8 px from both sides");
        canvas.fill (x0 - 1, y0 - 1, w0 + 2, h0 + 1, BLK);
        canvas.well (x0, y0, w0, h0);
        sectionBand (x0, y0, w0, rename ? juce::String (PresetManager::isEurekaMulti (renaming) ? "RENAME MULTI" : "RENAME PRESET")
                                 : juce::String ("SAVE ") + preset_sort::fullTypeLabel (saveType)
                                   + (saveType == StorageObjectType::Multi ? juce::String (" / ALL SIX PARTS") : " / PART " + juce::String (savePart + 1)));
        sectionFrame (x0, y0, w0, h0);

        textField (fx, y0 + 48, fw, "NAME", 0);
        if (! rename)
        {
            canvas.text7 ("TAGS", fx - 88, y0 + 83, LT);
            const auto& standard = PresetManager::standardTags();
            for (int i = 0; i < standard.size(); ++i)
            {
                const auto tag = standard[i];
                button (fx + (i % 7) * 60, y0 + 78 + (i / 7) * 22, 56, tag, dialogTags.contains (tag, true), [this, tag]
                {
                    if (dialogTags.contains (tag, true))
                        dialogTags.removeString (tag, true);
                    else
                        dialogTags.add (tag);
                }, false);
            }
            textField (fx, y0 + 128, fw, "EXTRA TAGS", 1);
            textField (fx, y0 + 154, fw, "AUTHOR", 2);
            canvas.text7 ("TYPE", fx - 88, y0 + 27, LT);
            for (int i = 0; i < 4; ++i)
            {
                const auto type = preset_sort::scopeChoices[i];
                button (fx + i * 104, y0 + 20, 100, preset_sort::fullTypeLabel (type), saveType == type,
                        [this, type] { if (type != saveType) openStorageSave (type, savePart); }, false);
            }
        }

        juce::String warning = dialogError;
        if (warning.isEmpty() && dialogClash())
            warning = rename ? "Another file already has this name."
                             : "File exists. Press SAVE AS to request replacement.";
        if (warning.isNotEmpty())
        {
            auto text = warning;
            while (Canvas::width7 (text) > fw)
                text = text.dropLastCharacters (1);
            if (text.isNotEmpty())
                canvas.text7 (text, fx, y0 + 182, LED_ON);
        }
        const int by = y0 + 202;
        if (! rename)
        {
            const auto i = preset_sort::currentInfo (presets, savePart, saveType);
            const bool writable = saveCanOverwrite;
            if (writable) button (fx + fw - 224, by, 72, "SAVE", false, [this] { saveCurrentObject(); }, false);
            else { canvas.button (fx + fw - 224, by, 72, "SAVE", false, false); canvas.text7c ("SAVE", fx + fw - 188, by + (Canvas::buttonHeight - 7) / 2, D3); }
            const auto label = i.name + (preset_sort::currentModified (presets, savePart, saveType) ? "*" : "");
            canvas.text7 (("CURRENT: " + label).substring (0, 36), x0 + 8, by + 5, MID);
        }

        button (fx + fw - 72, by, 72, "CANCEL", false, [this] { closeDialog(); }, false);
        const bool canConfirm = fieldText[0].trim().isNotEmpty() && ! (rename && dialogClash());
        const auto target = preset_sort::destination (presets, saveType, fieldText[0].trim());
        const juce::String confirm = rename ? "RENAME" : (target == saveReplaceFile ? "REPLACE" : "SAVE AS");
        const int cx = fx + fw - 148;
        canvas.button (cx, by, 72, confirm, false, false);
        if (canConfirm)
            addHit ({ cx - 1, by - 1, 74, Canvas::buttonHeight + 2 }, [this] { confirmDialog(); });
        else
            canvas.text7c (confirm, cx + 36, by + (Canvas::buttonHeight - 7) / 2, D3);
    }

    static_assert (page_model::kPanDestination == ambika::MOD_DST_LAST, "the pan target follows the firmware's");

    void PixelFaceplateView::openList (const juce::String& engineId)
    {
        Knob k;
        k.param = partParameter (engineId);
        if (k.param == nullptr)
            return;
        const bool mod = engineId.startsWith ("mod") && (engineId.endsWith ("_source") || engineId.endsWith ("_destination"));
        k.section = mod ? "slot " + juce::String (engineId.substring (3).getIntValue()) : juce::String();
        k.label = mod ? juce::String (engineId.endsWith ("_destination") ? "DEST" : "SOURCE") : engineId.replaceCharacter ('_', ' ').toUpperCase();
        k.control = Control::DropDown;
        k.maxIndex = hardwareMaxOf (k.param);  // the EXTRAS range, as the dial and the wheel (A01-2)
        openList (k);
    }

    void PixelFaceplateView::openList (const Knob& k)
    {
        if (k.param == nullptr || ! k.enabled)
            return;
        wheelBurst.end();
        cardSettingsVoice = partCardList = -1;
        listKnob = k;
        listHighlight = indexOf (k);
        listAnchor = clickedArea;
        resetListScroll();
        listLevel = 0;
        listCategory = listCatHighlight = -1;  // the current value's category, once drawn
        listGroups.clear();
        dialog = Dialog::List;
        focus = k;
    }

    void PixelFaceplateView::openListCategory (int category)
    {
        if (category < 0 || category >= (int) listGroups.size())
            return;
        const auto& g = listGroups[(size_t) category];
        listLevel = 1;
        listCategory = listCatHighlight = category;
        const int current = indexOf (listKnob);
        listHighlight = current >= g.first && current < g.first + g.count ? current : g.first;
    }

    int PixelFaceplateView::listCount() const
    {
        return listKnob.param == nullptr ? 0 : stepCount (listKnob);
    }

    void PixelFaceplateView::stepDropDown (const Knob& k, int direction)
    {
        // A closed drop-down steps one choice a notch, and stops at the ends:
        // wheel up (direction > 0) gives the entry above, as in the open list (M88).
        const int target = juce::jlimit (0, stepCount (k) - 1, indexOf (k) - direction);
        if (target == indexOf (k))
            return;
        wheelBurst.touch (k.param, juce::Time::getMillisecondCounterHiRes());  // a burst is one undo step (UA-045)
        setIndex (k, target);
        edited();
    }

    // The list of an open drop-down, over the first two rows: groups flow down
    // the columns (a head never ends a column), or one group per column when
    // they all fit; lists with no groups flow 8 values a column. A plug-in
    // convenience: the hardware only turns a knob.
    void PixelFaceplateView::drawModList()
    {
        if (cardSettingsVoice >= 0)
            return drawCardSettings();
        if (partCardList >= 0)
            return drawPartCards();
        auto* p = listKnob.param;
        const int count = listCount();
        if (p == nullptr || count <= 0)
        {
            dialog = Dialog::None;
            return;
        }
        const juce::String engineId = engineIdOf (p->paramID);
        const bool mod = engineId.startsWith ("mod") && (engineId.endsWith ("_source") || engineId.endsWith ("_destination"));
        const bool destination = mod && engineId.endsWith ("_destination");
        const int current = indexOf (listKnob);
        std::vector<page_model::ListGroup> groups;
        if (mod)
            groups = destination
                ? page_model::modDestinationGroups (audioProcessor.extraOn (AdditionId::PanMod) || current == page_model::kPanDestination)
                : page_model::modSourceGroups();
        else
            groups = page_model::listGroupsFor (engineId, count);

        // Each line is a group head or a value; with no groups, the values.
        std::vector<ListLine> lines;
        const auto value = [&] (int index)
        {
            ListLine l;
            l.text = p->getText (p->convertTo0to1 ((float) index), 32).toUpperCase();
            l.on = index == current;
            l.index = index;
            l.pick = [this, index] { pickListValue (index); };
            lines.push_back (std::move (l));
        };
        // Only the values the list offers (the EXTRAS range); a group with none left goes.
        listGroups.clear();
        for (auto g : groups)
        {
            g.count = std::min (g.count, count - g.first);
            if (g.count > 0)
                listGroups.push_back (g);
        }
        auto anchor = listAnchors.count (p) > 0 ? listAnchors[p] : listAnchor;
        if (listCascades())
        {
            std::vector<std::vector<ListLine>> entries;
            for (const auto& g : listGroups)
            {
                lines.clear();
                for (int i = 0; i < g.count; ++i)
                    value (g.first + i);
                entries.push_back (std::move (lines));
            }
            lines.clear();
            return drawCascade (entries, anchor);
        }
        if (listGroups.empty())
            for (int i = 0; i < count; ++i)
                value (i);
        for (const auto& g : listGroups)
        {
            ListLine h;
            h.text = g.title;
            h.head = true;
            lines.push_back (std::move (h));
            for (int i = 0; i < g.count; ++i)
                value (g.first + i);
        }
        drawDropDown (lines, anchor, [this] { dialog = Dialog::None; });
    }

    // M79: an open list floats over the page: a key-grey face (the tables and
    // fields below are black), a light rim, a black shadow 2 px right and down.
    void PixelFaceplateView::listLayer (int x, int y, int w, int h)
    {
        overlayBox = overlayBox.isEmpty() ? juce::Rectangle<int> (x, y, w + 2, h + 2) : overlayBox.getUnion ({ x, y, w + 2, h + 2 });
        canvas.fill (x + 2, y + 2, w, h, BLK);
        canvas.fill (x, y, w, h, LT);
        canvas.fill (x + 1, y + 1, w - 2, h - 2, D2);
    }

    // One entry: its 13 px row starts at the layer's inset; the current value
    // has a tick and white text, the keyboard's or pointer's line a grey bar
    // (neither is the table's lit cell nor the edit cursor).
    void PixelFaceplateView::listEntry (const ListLine& l, int x, int y, int w, bool highlighted)
    {
        if (highlighted)
            canvas.fill (x, y, w, 13, D3);
        if (l.on)
        {
            static const int dots[][2] = { { 0, 3 }, { 1, 4 }, { 2, 5 }, { 3, 4 }, { 4, 3 }, { 5, 2 }, { 6, 1 } };
            for (const auto& d : dots)
                canvas.fill (x + 2 + d[0], y + 3 + d[1], 1, 2, VON);
        }
        canvas.text5 (l.text, x + 12, y + 3, l.on ? WH : LT);
        layoutItem (LayoutItem::popupEntry, { x, y, w, 13 }, l.text, "list-entries",
                    { x + 12, y + 3, Canvas::width5 (l.text), 7 });
    }

    // M82 / M83: the categories under the cell, the open one's entries beside
    // its row, both inside the window; no scrolling (the longest group is 18).
    void PixelFaceplateView::drawCascade (const std::vector<std::vector<ListLine>>& entries, juce::Rectangle<int> anchor)
    {
        constexpr int pitch = 14, in = layout::kInset, top = 2, bottom = canvasHeight - 4, right = canvasWidth - 4;
        if (anchor.isEmpty())
            anchor = { kLeft, kRowY[0], 90, 14 };
        const int n = (int) listGroups.size();
        const int current = indexOf (listKnob);
        int currentCat = 0;
        for (int c = 0; c < n; ++c)
            if (current >= listGroups[(size_t) c].first && current < listGroups[(size_t) c].first + listGroups[(size_t) c].count)
                currentCat = c;
        if (listCatHighlight < 0 || listCatHighlight >= n)
            listCatHighlight = currentCat;
        if (listCategory >= n)
            listLevel = 0, listCategory = -1;
        listLineCount = listVisible = 0;
        listBarArea = {};
        listOffered.clear();

        // Level 0: tick column, title, the arrow, the inset each side.
        int longest = 0;
        for (const auto& g : listGroups)
            longest = std::max (longest, Canvas::width5 (g.title));
        const int w0 = std::max (anchor.getWidth(), in + 12 + longest + 8 + 3 + in);
        const int h0 = n * pitch + 2 * in - 1;
        const bool below = anchor.getBottom() + 1 + h0 <= bottom || anchor.getY() - 1 - h0 < top;
        const int x0 = juce::jlimit (top, right - w0, anchor.getX());
        const int y0 = juce::jlimit (top, bottom - h0, below ? anchor.getBottom() + 1 : anchor.getY() - 1 - h0);

        addBackdrop ([this] { dialog = Dialog::None; });
        const auto catWheel = [this, n] (int direction)
        {
            listCatHighlight = juce::jlimit (0, n - 1, listCatHighlight - direction);
            if (listLevel == 1)
                openListCategory (listCatHighlight);
        };
        {
            Hit panel;
            panel.area = { x0 - 1, y0 - 1, w0 + 2, h0 + 2 };
            panel.onClick = [] {};
            panel.onWheel = catWheel;
            hits.push_back (std::move (panel));
        }
        listLayer (x0, y0, w0, h0);
        layoutItem (LayoutItem::popup, { x0, y0, w0, h0 }, engineIdOf (listKnob.param->paramID), "list-level0",
                    { x0 + in, y0 + in, w0 - 2 * in, h0 - 2 * in });
        layoutItems.back().anchor = anchor;
        int openRowY = y0 + in;
        for (int c = 0; c < n; ++c)
        {
            const int ry = y0 + in + c * pitch, rx = x0 + in, rw = w0 - 2 * in;
            if (c == listCategory)
                openRowY = ry;
            ListLine l;
            l.text = listGroups[(size_t) c].title;
            l.on = c == currentCat;
            listEntry (l, rx, ry, rw, c == listCatHighlight);
            for (int i = 0; i < 3; ++i)  // the opening arrow, 3 x 5
                canvas.fill (rx + rw - 3 + i, ry + 4 + i, 1, 5 - 2 * i, c == listCategory ? WH : MID);
            Hit row;
            row.area = { rx, ry, rw, pitch };
            row.onClick = [this, c] { openListCategory (c); listPressArmed = true; };
            row.onHover = [this, c] { if (listCategory != c) openListCategory (c); };
            row.hoverAlways = true;
            row.onWheel = catWheel;
            hits.push_back (std::move (row));
        }
        if (listLevel != 1 || listCategory < 0)
            return;

        // Level 1: the category's entries, the first one level with its row,
        // on the right of the categories (on the left when there is no room).
        const auto& lines = entries[(size_t) listCategory];
        int longestEntry = 0;
        for (const auto& l : lines)
            longestEntry = std::max (longestEntry, Canvas::width5 (l.text));
        const int w1 = in + 12 + longestEntry + in + 4;
        const int h1 = (int) lines.size() * pitch + 2 * in - 1;
        int x1 = x0 + w0 + 1;
        if (x1 + w1 > right)
            x1 = std::max (top, x0 - w1 - 1);
        const int y1 = juce::jlimit (top, bottom - h1, openRowY - in);
        for (const auto& l : lines)
            listOffered.emplace_back (l.index, l.pick);
        const auto entryWheel = [this] (int direction) { stepListHighlight (-direction); };
        {
            Hit panel;
            panel.area = { x1 - 1, y1 - 1, w1 + 2, h1 + 2 };
            panel.onClick = [] {};
            panel.onWheel = entryWheel;
            hits.push_back (std::move (panel));
        }
        listLayer (x1, y1, w1, h1);
        layoutItem (LayoutItem::popup, { x1, y1, w1, h1 }, listGroups[(size_t) listCategory].title, "list-level1",
                    { x1 + in, y1 + in, w1 - 2 * in, h1 - 2 * in });
        layoutItems.back().anchor = { x0 + in, openRowY, w0 - 2 * in, pitch };
        for (int i = 0; i < (int) lines.size(); ++i)
        {
            const auto& l = lines[(size_t) i];
            const int ry = y1 + in + i * pitch, rx = x1 + in, rw = w1 - 2 * in;
            listEntry (l, rx, ry, rw, l.index == listHighlight);
            Hit line;
            line.area = { rx, ry, rw, pitch };
            const int index = l.index;
            line.onClick = [this, index] { listHighlight = index; listPressArmed = true; };
            line.onHover = [this, index] { listHighlight = index; };
            line.hoverAlways = true;
            line.onRelease = l.pick;
            line.onWheel = entryWheel;
            hits.push_back (std::move (line));
        }
    }

    void PixelFaceplateView::dragListBar (int y)
    {
        const int range = listBarArea.getHeight() - listThumbH, lines = listLineCount - listVisible;
        if (range <= 0 || lines <= 0)
            return;
        // The thumb keeps the point it was grabbed at; a press on the track
        // outside it centres it there (A17-5).
        const int grab = listGrabOffset >= 0 ? listGrabOffset : listThumbH / 2;
        listScroll = juce::jlimit (0, lines, juce::roundToInt ((y - listBarArea.getY() - grab) * (double) lines / range));
    }

    void PixelFaceplateView::dragLibraryBar (int y)
    {
        const int rows = (int) filtered.size(), lines = rows - kLibraryRows;
        const int range = libraryBarArea.getHeight() - libraryThumbH;
        if (range <= 0 || lines <= 0)
            return;
        const int grab = libraryGrabOffset >= 0 ? libraryGrabOffset : libraryThumbH / 2;
        scrollRow = juce::jlimit (0, lines, juce::roundToInt ((y - libraryBarArea.getY() - grab) * (double) lines / range));
    }

    // The open drop-down at its cell (the hardware theme's rule, M71): one
    // column of up to 12 lines at a 14 px pitch, at least as wide as the cell
    // and as wide as its longest line; under the cell, or over it when there
    // is no room below, else on the larger side. A longer list scrolls (wheel,
    // keys, the bar), opening with the current value in the middle.
    void PixelFaceplateView::drawDropDown (const std::vector<ListLine>& lines, juce::Rectangle<int> anchor,
                                           std::function<void()> close)
    {
        constexpr int pitch = 14, maxLines = 12, pad = layout::kInset, barW = 6, top = 2, bottom = canvasHeight - 4;
        if (anchor.isEmpty())
            anchor = { kLeft, kRowY[0], 90, 14 };
        const int n = (int) lines.size();
        int longest = 0;
        for (const auto& l : lines)
            longest = std::max (longest, l.text.length());
        int visible = std::min (n, maxLines);
        const auto heightOf = [&] (int count) { return count * pitch + 2 * pad; };
        const int roomBelow = bottom - (anchor.getBottom() + 1), roomAbove = anchor.getY() - 1 - top;
        const bool below = heightOf (visible) <= roomBelow || (heightOf (visible) > roomAbove && roomBelow >= roomAbove);
        visible = std::min (visible, std::max (1, ((below ? roomBelow : roomAbove) - 2 * pad) / pitch));
        const bool scrolls = n > visible;
        // Text starts 16 px in (4 inset, 12 for the tick); the same padding
        // after the longest line, as the hardware list (A19-7).
        const int w = std::min (kRight - kLeft, std::max (anchor.getWidth(), 16 + longest * 6 + 8 + (scrolls ? barW + 2 : 0)));
        const int x = juce::jlimit (kLeft, kRight - w, anchor.getX());
        const int h = heightOf (visible);
        const int y = below ? anchor.getBottom() + 1 : anchor.getY() - 1 - h;
        listLineCount = n;
        listVisible = visible;
        listOffered.clear();
        for (const auto& l : lines)
            if (! l.head && l.index >= 0)
                listOffered.emplace_back (l.index, l.pick);

        // Scroll: the current value in the middle on opening; the keyboard's
        // line kept in view as it moves.
        const auto lineOf = [&] (int index)
        {
            for (int i = 0; i < n; ++i)
                if (! lines[(size_t) i].head && lines[(size_t) i].index == index && index >= 0)
                    return i;
            return -1;
        };
        if (! listScrollSet)
        {
            int at = -1;
            for (int i = 0; i < n && at < 0; ++i)
                if (lines[(size_t) i].on)
                    at = i;
            listScroll = at < 0 ? 0 : at - visible / 2;
            listScrollSet = true;
            listKeptHighlight = listHighlight;
        }
        if (listHighlight != listKeptHighlight)
        {
            const int at = lineOf (listHighlight);
            if (at >= 0 && at < listScroll)
                listScroll = at;
            else if (at >= listScroll + visible)
                listScroll = at - visible + 1;
            listKeptHighlight = listHighlight;
        }
        listScroll = juce::jlimit (0, std::max (0, n - visible), listScroll);

        // Hits: outside closes; over the panel and its lines the wheel moves
        // the highlight (the list scrolls to keep it in view), and Return or
        // a click picks it (UA-040). The bar scrolls.
        addBackdrop (close);
        const auto scrollBy = [this] (int direction) { stepListHighlight (-direction); };
        const auto scrollBar = [this] (int direction)
        {
            listScroll = juce::jlimit (0, std::max (0, listLineCount - listVisible), listScroll - direction);
        };
        {
            Hit panel;
            panel.area = { x - 1, y - 1, w + 2, h + 2 };
            panel.onClick = [] {};
            panel.onWheel = scrollBy;
            hits.push_back (std::move (panel));
        }
        listLayer (x, y, w, h);
        layoutItem (LayoutItem::popup, { x, y, w, h }, listKnob.param != nullptr ? engineIdOf (listKnob.param->paramID) : "card",
                    "list", { x + pad, y + pad, w - 2 * pad, h - 2 * pad });
        layoutItems.back().anchor = anchor;
        const int textW = w - (scrolls ? barW + 2 : 0);
        const int maxChars = (textW - 20) / 6;
        for (int i = 0; i < visible; ++i)
        {
            const auto& l = lines[(size_t) (listScroll + i)];
            const int lx = x + pad, ly = y + pad + i * pitch, lw = textW - 2 * pad;
            auto shown = l;
            shown.text = l.text.length() > maxChars ? l.text.substring (0, maxChars) : l.text;
            if (l.head)
            {
                // A group head is a small label on a rule, not a row (M79).
                canvas.text5 (shown.text, lx + 2, ly + 3, MID);
                const int rx = lx + 2 + Canvas::width5 (shown.text) + 4;
                if (rx < lx + lw)
                    canvas.fill (rx, ly + 6, lx + lw - rx, 1, D3);
                continue;
            }
            listEntry (shown, lx, ly, lw, l.index >= 0 && l.index == listHighlight);
            // Press highlights, release picks: press-drag-release works (UA-040).
            Hit line;
            line.area = { lx, ly, lw, pitch };
            line.hoverAlways = true;
            const int index = l.index;
            line.onClick = [this, index] { listHighlight = index; listPressArmed = true; };
            line.onHover = [this, index] { listHighlight = index; };
            line.onRelease = l.pick;
            line.onWheel = scrollBy;
            hits.push_back (std::move (line));
        }
        if (scrolls)
        {
            const int bx = x + w - barW - pad, by = y + pad, bh = h - 2 * pad;
            listThumbH = std::max (8, bh * visible / n);
            const int thumbY = by + (bh - listThumbH) * listScroll / std::max (1, n - visible);
            canvas.fill (bx, by, barW, bh, D1);
            canvas.fill (bx, thumbY, barW, listThumbH, MID);
            listBarArea = { bx - 1, by, barW + 2, bh };
            Hit bar;
            bar.area = listBarArea;
            bar.onClick = [] {};
            bar.onWheel = scrollBar;
            hits.push_back (std::move (bar));
        }
    }

    void PixelFaceplateView::stepListHighlight (int direction)
    {
        if (listOffered.empty() || direction == 0)
            return;
        int at = -1;
        for (int i = 0; i < (int) listOffered.size(); ++i)
            if (listOffered[(size_t) i].first == listHighlight)
                at = i;
        at = at < 0 ? (direction > 0 ? 0 : (int) listOffered.size() - 1)
                    : juce::jlimit (0, (int) listOffered.size() - 1, at + direction);
        listHighlight = listOffered[(size_t) at].first;
    }

    void PixelFaceplateView::pickListHighlight()
    {
        for (const auto& offered : listOffered)
            if (offered.first == listHighlight && offered.second)
            {
                const auto pick = offered.second;
                return pick();
            }
    }

    // A voice card's settings in the list panel: the SMR4 card's jumper pair.
    void PixelFaceplateView::drawCardSettings()
    {
        const int v = cardSettingsVoice;
        const int card = juce::jlimit (0, kNumVoiceCards - 1, rawInt (voiceCardId (v)));
        const bool smr4 = page_model::cardOf (card) == page_model::kSmr4Card;
        if (! smr4)
        {
            cardSettingsVoice = -1;
            dialog = Dialog::None;
            return;
        }
        std::vector<ListLine> lines;
        int entries = 0;  // the lines' own numbering, for the keys (A12-1)
        const auto entry = [&] (const juce::String& text, bool on, std::function<void()> pick)
        {
            ListLine l;
            l.text = text.toUpperCase();
            l.on = on;
            l.index = entries++;
            l.pick = [this, pick] { pick(); dialog = Dialog::None; cardSettingsVoice = -1; };
            lines.push_back (std::move (l));
        };
        const auto head = [&] (const char* title)
        {
            ListLine l;
            l.text = title;
            l.head = true;
            lines.push_back (std::move (l));
        };
        const bool jumper = page_model::jumperOf (card);
        head ("JUMPER");
        entry ("24 db 4-pole", ! jumper, [this, v] { setJumper (v, false); notify (page_model::kJumperNote); });
        entry ("12 db 2-pole", jumper, [this, v] { setJumper (v, true); notify (page_model::kJumperNote); });
        drawDropDown (lines, cardAnchors[(size_t) v].isEmpty() ? listAnchor : cardAnchors[(size_t) v],
                      [this] { dialog = Dialog::None; cardSettingsVoice = -1; });
    }

    void PixelFaceplateView::showPartCards (int setting)
    {
        if (setting != page_model::kPartCard) return;
        wheelBurst.end();
        listKnob = {};
        listHighlight = -1;
        listAnchor = clickedArea;
        resetListScroll();
        cardSettingsVoice = -1;
        partCardList = setting;
        dialog = Dialog::List;
        refresh();
    }

    // The part's CARD in the list panel: every value,
    // ticked when all the part's voices have it; a pick sets them all.
    void PixelFaceplateView::drawPartCards()
    {
        const int s = partCardList;
        const auto cards = page_model::partCards (audioProcessor.editedPart(), [this] (const juce::String& id) { return rawInt (id); });
        const auto close = [this] { dialog = Dialog::None; partCardList = -1; };
        if (cards.voices.empty())
            return close();
        const auto names = voiceCardNames();
        std::vector<ListLine> lines;
        ListLine h;
        h.text = page_model::kPartCardLabels[s];
        h.head = true;
        lines.push_back (std::move (h));
        for (int i = 0; i < names.size(); ++i)
        {
            if (s == page_model::kPartCard && ! page_model::storedCardOffered (i))
                continue;
            ListLine l;
            l.text = names[i].toUpperCase();
            l.on = i == cards.value[s];
            l.index = i;
            l.pick = [this, s, i, close, voices = cards.voices, name = names[i]]
            {
                for (const int v : voices)
                    if (auto* p = parameter (page_model::partCardId (s, v)))
                    {
                        p->beginChangeGesture();
                        p->setValueNotifyingHost (p->convertTo0to1 ((float) i));
                        p->endChangeGesture();
                    }
                edited();
                close();
                notify (juce::String (page_model::kPartCardLabels[s]) + " " + name.toUpperCase() + " on "
                        + (voices.size() == 1 ? juce::String ("the part's voice") : "all " + juce::String ((int) voices.size()) + " voices of the part"));
            };
            lines.push_back (std::move (l));
        }
        drawDropDown (lines, listAnchor, close);
    }

    void PixelFaceplateView::pickListValue (int index)
    {
        dialog = Dialog::None;
        auto* p = listKnob.param;
        if (p == nullptr || index < 0 || index >= listCount())
            return;
        p->beginChangeGesture();
        setIndex (listKnob, index);
        p->endChangeGesture();
        const juce::String engineId = engineIdOf (p->paramID);
        if (engineId.startsWith ("mod") && (engineId.endsWith ("_source") || engineId.endsWith ("_destination")))
            notify ("Slot " + juce::String (engineId.substring (3).getIntValue())
                    + (engineId.endsWith ("_destination") ? " destination: " : " source: ") + valueText (p)
                    + " (the list is a plug-in convenience)");
        else
            edited();
    }

    void PixelFaceplateView::drawInitPopup()
    {
        addBackdrop ([this] { dialog = Dialog::None; });
        constexpr int w = 168, x = 326 + 154 - w, y = kPopY, h = 12 + kPopBandH + 2 * kPopRowH - 2;
        addHit ({ x - 1, y - 1, w + 2, h + 2 }, [] {});  // a click on the panel keeps it open (A15-6, A17-3)
        popupPanel (x, y, w, h, "INIT");
        const int part = audioProcessor.editedPart();
        button (x + 8, popRowY (0), w - 16, "INIT PART " + juce::String (part + 1), false, [this, part]
        {
            dialog = Dialog::None;
            audioProcessor.clipboard().snapshot (StorageClipboard::Object::Program, part);  // as the hardware INIT (library.cc:376)
            presets.initialise (part);
            notify ("Part " + juce::String (part + 1) + " initialised");
        }, false);
        button (x + 8, popRowY (1), w - 16, "INIT ALL PARTS", false, [this]
        {
            dialog = Dialog::None;
            audioProcessor.clipboard().snapshot (StorageClipboard::Object::Multi, 0);  // as the hardware INIT (library.cc:376)
            presets.initialiseAll();
            notify ("Everything initialised: all parts and the voice routing");
        }, false);
    }

    // Options popup, under the SETUP box: a caption column, then the choices.
    void PixelFaceplateView::drawOptionsPopup()
    {
        // Sized to its content (M89): the caption column as wide as the longest
        // caption, one button area as wide as the widest row needs (each row's
        // buttons equal, as wide as its longest label plus the inset), and its
        // top-left corner at the OPTIONS key, moved left only as far as the
        // window needs.
        // The last row has no keys: the preset folder's path, under its keys.
        static const char* const captions[] = { "skin", "size", "oversamp", "voices on", "cards", "jumper", "preset cards", "colours", "presets", "program rx", "import as", "info" };
        static const juce::StringArray rowLabels[] = { { "NEXT", "RELOAD", "EXPORT", "FOLDER" }, { "1X", "1.5X", "2X", "3X" }, { "2X", "4X" },
                                                       { "PART 1", "PARTS 1-2", "PARTS 1-6" },
                                                       page_model::k4PHidden ? juce::StringArray { "SVF", "SMR4" } : juce::StringArray { "SVF", "4P", "SMR4" },
                                                       { "4-POLE", "2-POLE" }, { "IGNORE", "LOAD" }, { "CHOOSE", "DEFAULT" }, { "CHOOSE", "DEFAULT" },
                                                       { "OFF", "ON" }, { "STOCK", "YAM" }, { "HELP", "ABOUT", "LINK" } };
        // Twelve rows and the path: 20 px rows (the other popups' 22 would
        // run past the window's foot).
        constexpr int rows = 12, pathRow = rows, y = kPopY, rowH = 20, h = 12 + kPopBandH + (rows + 1) * rowH;
        const auto popRowY = [] (int r) { return kPopY + 7 + kPopBandH + r * rowH; };
        int captionW = 0, bw = 0;
        for (int r = 0; r < rows; ++r)
        {
            captionW = juce::jmax (captionW, Canvas::width5 (captions[r]));
            int widest = 0;
            for (const auto& s : rowLabels[r])
                widest = juce::jmax (widest, Canvas::width7 (s) + 2 * layout::kInset + 2);
            const int n = rowLabels[r].size();
            bw = juce::jmax (bw, n * widest + 4 * (n - 1) + 4);
        }
        bw = (bw + 11) / 12 * 12;  // a multiple of 2, 3 and 4: every row's buttons then share both outer edges
        const int w = 2 * layout::kInset + captionW + layout::kInset + bw + layout::kInset;
        const int keyX = optionsKeyArea.isEmpty() ? kRight : optionsKeyArea.getX();
        const int x = juce::jmin (keyX, kRight - w);
        addBackdrop ([this] { dialog = Dialog::None; });
        addHit ({ x - 1, y - 1, w + 2, h + 2 }, [] {});
        popupPanel (x, y, w, h, "OPTIONS", "SKIN: " + skinData->name.toUpperCase().substring (0, 16)
                                               + (skinData->problems.isEmpty() ? "" : " (!)"));
        const int cx = x + 2 * layout::kInset, bx = cx + captionW + layout::kInset;
        auto row = [&] (int r, const juce::String& caption, const juce::StringArray& labels, int on,
                        std::function<void (int)> pick)
        {
            jassert (caption == captions[r] && labels == rowLabels[r]);
            const int ry = popRowY (r);
            canvas.text5 (caption, cx, ry + (Canvas::buttonHeight - 7) / 2, VHALO);
            const auto xs = equalRow (bx, bw, labels.size());
            for (int i = 0; i < labels.size(); ++i)
                button (xs[(size_t) i].getStart(), ry, xs[(size_t) i].getLength(), labels[i], i == on,
                        [pick, i] { pick (i); }, false);
        };
        static const int halves[] = { 2, 3, 4, 6 };
        int zoomIndex = 0;
        for (int i = 0; i < 4; ++i)
            if (zoomHalves == halves[i])
                zoomIndex = i;
        // The same rows, in the same order, as the hardware OPTIONS page.
        // Skins change the look only (Skin.h): NEXT steps through PANEL, PIXEL
        // and the user skins, RELOAD rereads this skin's files, EXPORT copies
        // it (every colour) into the skins folder and shows the copy, FOLDER
        // opens that folder. The skin's name is in the title band.
        row (0, "skin", rowLabels[0], -1, [this] (int i)
        {
            if (i == 0 && onSkinRequest)
                onSkinRequest (skin::nextId (skinData->id));
            else if (i == 1 && onSkinRequest && ! skinData->builtIn())
                onSkinRequest (skinData->id);
            else if (i == 2)
            {
                const auto copy = skin::exportCopy (*skinData);
                if (copy.isEmpty())
                    notify ("Could not write to " + skin::userFolder().getFullPathName(), true);
                else if (onSkinRequest)
                    onSkinRequest (copy);
            }
            else if (i == 3)
            {
                skin::openUserFolder();
                notify ("Skins: " + skin::userFolder().getFullPathName());
            }
        });
        row (1, "size", { "1X", "1.5X", "2X", "3X" }, zoomIndex, [this] (int i)
        {
            // A size too large for this screen gives the largest that fits.
            const int fitted = largestFittingZoom (halves[i]);
            audioProcessor.setEditorZoomHalves (halves[i]);
            setZoom (fitted, false);
            if (fitted != halves[i])
                notify ("Too large for this screen: " + juce::String (fitted == 3 ? "1.5" : juce::String (fitted / 2)) + "x");
        });
        {
            // A size that does not fit this screen is struck through.
            const auto xs = equalRow (bx, bw, 4);
            const int ry = popRowY (1);
            for (int i = 0; i < 4; ++i)
                if (largestFittingZoom (halves[i]) != halves[i])
                    canvas.fill (xs[(size_t) i].getStart() + 4, ry + Canvas::buttonHeight / 2, xs[(size_t) i].getLength() - 8, 1, MID);
        }
        row (2, "oversamp", { "2X", "4X" }, audioProcessor.oversampling() == 4 ? 1 : 0, [this] (int i)
        {
            const int factor = i == 0 ? 2 : 4;
            audioProcessor.setOversampling (factor);
            notify ("Filter oversampling " + juce::String (factor) + "x");
        });
        // Which parts the six voices play; a click applies it now. PART 1 and
        // PARTS 1-2 are also what INIT ALL gives.
        row (3, "voices on", { "PART 1", "PARTS 1-2", "PARTS 1-6" }, audioProcessor.voiceLayout(), [this] (int i)
        {
            if (! audioProcessor.extraOn (AdditionId::VoiceRouting) && i == AmbikaAudioProcessor::kLayoutPart1)
            {
                notify ("Turn on EXTRAS > VOICE LAYOUT to put every voice on part 1", true);
                return;
            }
            audioProcessor.setVoiceLayout (i);
            notify (i == AmbikaAudioProcessor::kLayoutPart1 ? "All six voices on part 1, every part on all channels"
                    : i == AmbikaAudioProcessor::kLayoutParts12 ? "Voices 1, 3, 5 on part 1 (channel 1), 2, 4, 6 on part 2 (channel 2)"
                    : "Voice n on part n, part n on MIDI channel n: six parts, one voice each");
        });
        // The filter card of all six voices at once (per voice: the Multi
        // page). Lit when all six agree. A hardware choice.
        int allCards = page_model::cardOf (rawInt (voiceCardId (0)));
        int smr4Cards = 0, twoPole = 0;
        for (int v = 0; v < kNumVoices; ++v)
        {
            const int stored = rawInt (voiceCardId (v));
            if (page_model::cardOf (stored) != allCards)
                allCards = -1;
            if (page_model::cardOf (stored) == page_model::kSmr4Card)
            {
                ++smr4Cards;
                twoPole += page_model::jumperOf (stored) ? 1 : 0;
            }
        }
        row (4, "cards", rowLabels[4], allCards < 0 ? -1 : page_model::cardPosition (allCards), [this] (int i)
        {
            for (int v = 0; v < kNumVoices; ++v)
                if (auto* p = parameter (voiceCardId (v)))
                {
                    Knob k;
                    k.param = p;
                    k.card = v;
                    p->beginChangeGesture();
                    setIndex (k, i);
                    p->endChangeGesture();
                }
            audioProcessor.setDefaultCard (rawInt (voiceCardId (0)));
            notify ("All six voices: " + voiceCardNames()[page_model::offeredCard (i)] + " filter card (also the default for new sounds)");
        });
        // The SMR4 jumper of every SMR4 card. Lit when they all agree.
        row (5, "jumper", { "4-POLE", "2-POLE" }, smr4Cards == 0 ? -1 : twoPole == smr4Cards ? 1 : twoPole == 0 ? 0 : -1,
             [this] (int i)
        {
            for (int v = 0; v < kNumVoices; ++v)
                setJumper (v, i == 1);
            if (page_model::cardOf (audioProcessor.defaultCard()) == page_model::kSmr4Card)
                audioProcessor.setDefaultCard (page_model::storedCard (page_model::kSmr4Card, i == 1));
            notify (page_model::kJumperNote);
        });
        row (6, "preset cards", { "IGNORE", "LOAD" }, audioProcessor.loadsPresetCards() ? 1 : 0, [this] (int i)
        {
            audioProcessor.setLoadsPresetCards (i == 1);
            notify (i ? "Programs and multis load their own filter cards"
                      : "Programs and multis play through the cards fitted, as the hardware");
        });
        // EXTRAS has one home, its key in the header (a second press returns).
        // The colours are the plug-in's look, not an EXTRA.
        // Two keys, not a choice: CHOOSE opens the picker, DEFAULT puts the
        // default colours back (greyed while they are already the defaults).
        const bool custom = audioProcessor.displayColour() != 0 || audioProcessor.ledColour() != 0;
        // PARTS: each part's own colour on the display and under its key.
        const bool parts = audioProcessor.partColours();
        row (7, "colours", { "CHOOSE", "DEFAULT", "PARTS" }, parts ? 2 : -1, [this, custom, parts] (int i)
        {
            if (i == 2)
            {
                audioProcessor.setPartColours (! parts);
                notify (parts ? "Part colours off" : "Part colours on: the display and part keys in each part's colour");
            }
            else if (i == 0)
                dialog = Dialog::Colours;
            else if (custom)
            {
                setColours (0, 0);
                notify ("Default display and LED colours");
            }
        });
        if (! custom)
        {
            const auto xs = equalRow (bx, bw, 3);
            const int ry = popRowY (7), bxs = xs[1].getStart(), bws = xs[1].getLength();
            canvas.fill (bxs + 1, ry + 1, bws - 2, Canvas::buttonHeight - 2, D2);
            canvas.text7c ("DEFAULT", bxs + (bws >> 1), ry + (Canvas::buttonHeight - 7) / 2, MID);
        }
        // Where presets are read and saved. The same two keys as COLOURS:
        // CHOOSE opens the folder picker, DEFAULT goes back to
        // Documents/Shambika/Presets (greyed while it is the default).
        const bool defaultFolder = audioProcessor.presetFolderIsDefault();
        row (8, "presets", { "CHOOSE", "DEFAULT" }, -1, [this, defaultFolder] (int i)
        {
            if (i == 0)
                choosePresetFolder();
            else if (! defaultFolder)
            {
                audioProcessor.setPresetFolder ({});
                refreshLibrary();
                notify ("Presets in " + audioProcessor.presetFolder().getFullPathName());
            }
        });
        if (defaultFolder)
        {
            const auto xs = equalRow (bx, bw, 2);
            const int ry = popRowY (8), bxs = xs[1].getStart(), bws = xs[1].getLength();
            canvas.fill (bxs + 1, ry + 1, bws - 2, Canvas::buttonHeight - 2, D2);
            canvas.text7c ("DEFAULT", bxs + (bws >> 1), ry + (Canvas::buttonHeight - 7) / 2, MID);
        }
        row (9, "program rx", { "OFF", "ON" }, audioProcessor.receivesPrograms() ? 1 : 0,
             [this] (int i) { audioProcessor.setReceivesPrograms (i == 1); notify (i ? "MIDI program receive on" : "MIDI program receive off"); });
        row (10, "import as", { "STOCK", "YAM" }, audioProcessor.importsYam() ? 1 : 0,
             [this] (int i) { audioProcessor.setImportsYam (i == 1); notify (i ? "Import hardware files as YAM" : "Import hardware files as stock Ambika"); });
        // HELP (the adapted Ambika manual) and ABOUT (the credits): two keys, not a choice.
        // HELP, ABOUT, and LINK (AMBIKA LINK: Shambika as an editor for a
        // real Ambika): keys, not a choice.
        row (11, "info", { "HELP", "ABOUT", "LINK" }, audioProcessor.ambikaLink().isOpen() ? 2 : -1, [this] (int i)
        {
            if (i == 2) { linkPortList = 0; dialog = Dialog::Link; return; }
            dialog = Dialog::None;
            showInfo (i == 1);
        });
        {
            // The path, as much of its end as fits the key column.
            // The 5x7 font has no backslash: Windows paths show with /.
            const auto path = PresetManager::shortPath (audioProcessor.presetFolder(), (bw + 1) / 6).replaceCharacter ('\\', '/');
            canvas.text5 (path, bx, popRowY (pathRow) + (Canvas::buttonHeight - 7) / 2, VHALO);
        }
    }

    // AMBIKA LINK popup, opened from OPTIONS: the ports, what plays, and the
    // transfers. The port keys open a drop-down of this computer's MIDI ports.
    void PixelFaceplateView::drawLinkPopup()
    {
        auto& link = audioProcessor.ambikaLink();
        static const char* const captions[] = { "midi out", "midi in", "link", "sound", "follow", "firmware", "send", "get" };
        constexpr int rows = 8, rowH = 20, w = 320, h = 12 + kPopBandH + (rows + 1) * rowH;
        const auto popRowY = [] (int r) { return kPopY + 7 + kPopBandH + r * rowH; };
        const int keyX = optionsKeyArea.isEmpty() ? kRight : optionsKeyArea.getX();
        const int x = juce::jmin (keyX, kRight - w), y = kPopY;
        addBackdrop ([this] { dialog = Dialog::None; linkPortList = 0; });
        addHit ({ x - 1, y - 1, w + 2, h + 2 }, [] {});
        popupPanel (x, y, w, h, "AMBIKA LINK");
        int captionW = 0;
        for (const auto* c : captions)
            captionW = juce::jmax (captionW, Canvas::width5 (c));
        const int cx = x + 2 * layout::kInset, bx = cx + captionW + layout::kInset, bw = x + w - layout::kInset - bx;
        auto row = [&] (int r, const juce::StringArray& labels, int on, std::function<void (int)> pick, bool greyed = false)
        {
            const int ry = popRowY (r);
            canvas.text5 (captions[r], cx, ry + (Canvas::buttonHeight - 7) / 2, VHALO);
            const auto xs = equalRow (bx, bw, labels.size());
            for (int i = 0; i < labels.size(); ++i)
            {
                const auto area = juce::Rectangle<int> (xs[(size_t) i].getStart(), ry, xs[(size_t) i].getLength(), Canvas::buttonHeight);
                if (r < 2)
                    linkPortAnchors[(size_t) r] = area;
                button (area.getX(), ry, area.getWidth(), labels[i], i == on,
                        greyed ? std::function<void()> ([] {}) : std::function<void()> ([pick, i] { pick (i); }), false);
            }
        };
        const auto portName = [] (const juce::String& id, bool output)
        {
            if (id.isEmpty())
                return juce::String ("NONE");
            for (const auto& d : output ? juce::MidiOutput::getAvailableDevices() : juce::MidiInput::getAvailableDevices())
                if (d.identifier == id)
                    return d.name.toUpperCase().substring (0, 40);
            return juce::String ("(NOT FOUND)");
        };
        const auto reconnect = [this, &link] (bool on)
        {
            if (! on) { audioProcessor.disconnectAmbika(); notify ("Ambika link off"); return; }
            if (audioProcessor.ambikaOutputId().isEmpty()) { notify ("Choose the MIDI OUT port the Ambika is on", true); return; }
            const auto r = audioProcessor.connectAmbika (audioProcessor.ambikaInputId(), audioProcessor.ambikaOutputId());
            notify (r.wasOk() ? juce::String ("Ambika linked: SEND ALL or GET ALL to start in step") : "Link failed: " + r.getErrorMessage(), ! r.wasOk());
            juce::ignoreUnused (link);
        };
        const bool open = link.isOpen();
        row (0, { portName (audioProcessor.ambikaOutputId(), true) }, -1, [this] (int) { linkPortList = linkPortList == 1 ? 0 : 1; });
        row (1, { portName (audioProcessor.ambikaInputId(), false) }, -1, [this] (int) { linkPortList = linkPortList == 2 ? 0 : 2; });
        row (2, { "OFF", "ON" }, open ? 1 : 0, [reconnect] (int i) { reconnect (i == 1); });
        row (3, { "PLUGIN", "AMBIKA", "BOTH" }, (int) link.sound(), [this] (int i)
        {
            audioProcessor.setAmbikaSound ((HardwareLink::Sound) i);
            notify (i == 0 ? "The plug-in plays" : i == 1 ? "The Ambika plays (notes go to it; the plug-in is silent)" : "Both play");
        });
        row (4, { "OFF", "ON" }, link.follows() ? 1 : 0, [this] (int i)
        {
            audioProcessor.setAmbikaFollow (i == 1);
            notify (i ? "Edits on the Ambika come back (its MIDI OUT: ctrl)" : "Edits on the Ambika are ignored");
        });
        row (5, { "STOCK", "YAM" }, audioProcessor.importsYam() ? 1 : 0, [this] (int i) { audioProcessor.setImportsYam (i == 1); });
        const int part = audioProcessor.editedPart();
        row (6, { "ALL PARTS", "PART " + juce::String (part + 1) }, -1, [this, &link, part] (int i)
        {
            if (! link.isOpen()) { notify ("Turn the link on first", true); return; }
            if (i == 0) link.sendAll();
            else link.sendPart (part);
        });
        row (7, { "ALL PARTS", "PART " + juce::String (part + 1) }, -1, [this, &link, part] (int i)
        {
            if (! link.isOpen()) { notify ("Turn the link on first", true); return; }
            link.requestDump (i == 0 ? -1 : part);
        });
        {
            auto status = link.status();
            if (status.isEmpty())
                status = open ? "LINKED" : "NOT LINKED";
            canvas.text5 (status.toLowerCase(), cx, popRowY (rows) + (Canvas::buttonHeight - 7) / 2, VHALO);
        }
        if (linkPortList != 0)
        {
            ++layoutLayer;
            const bool output = linkPortList == 1;
            const auto current = output ? audioProcessor.ambikaOutputId() : audioProcessor.ambikaInputId();
            std::vector<ListLine> lines;
            int index = 0;
            const auto choose = [this, output] (const juce::String& id)
            {
                const auto in = output ? audioProcessor.ambikaInputId() : id;
                const auto out = output ? id : audioProcessor.ambikaOutputId();
                linkPortList = 0;
                if (out.isEmpty()) { notify ("Choose the MIDI OUT port the Ambika is on", true); return; }
                const auto r = audioProcessor.connectAmbika (in, out);
                notify (r.wasOk() ? juce::String ("Ambika linked: SEND ALL or GET ALL to start in step") : "Link failed: " + r.getErrorMessage(), ! r.wasOk());
            };
            ListLine head;
            head.text = output ? "MIDI OUT TO THE AMBIKA" : "MIDI IN FROM THE AMBIKA";
            head.head = true;
            lines.push_back (head);
            if (! output)
            {
                ListLine none;
                none.text = "NONE (NO FOLLOW, NO GET)";
                none.on = current.isEmpty();
                none.index = index++;
                none.pick = [choose] { choose ({}); };
                lines.push_back (none);
            }
            for (const auto& d : output ? juce::MidiOutput::getAvailableDevices() : juce::MidiInput::getAvailableDevices())
            {
                ListLine l;
                l.text = d.name.toUpperCase().substring (0, 40);
                l.on = d.identifier == current;
                l.index = index++;
                const auto id = d.identifier;
                l.pick = [choose, id] { choose (id); };
                lines.push_back (l);
            }
            if (index == 0)
            {
                ListLine l;
                l.text = "NO MIDI PORTS FOUND";
                l.head = true;
                lines.push_back (l);
            }
            drawDropDown (lines, linkPortAnchors[(size_t) (linkPortList - 1)], [this] { linkPortList = 0; });
        }
    }

    void PixelFaceplateView::choosePresetFolder()
    {
        juce::Component::SafePointer<PixelFaceplateView> safe (this);
        const ChooserCompletion complete = [safe] (const juce::Array<juce::File>& files)
        {
            if (safe == nullptr || files.isEmpty() || files[0] == juce::File()) return;
            const auto folder = files[0];
            safe->audioProcessor.setPresetFolder (folder);
            safe->refreshLibrary();
            safe->notify ("Presets in " + folder.getFullPathName());
            safe->refresh();
        };
        if (testChooserResult) { testChooserResult (TestChooserKind::folder, complete); return; }
        if (testNoFileChooser) { ++testFolderChooserRequests; return; }
        chooser = std::make_unique<juce::FileChooser> ("Choose the Shambika preset folder", audioProcessor.presetFolder());
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                              [complete] (const juce::FileChooser& fc) { complete (fc.getResults()); });
    }

    void PixelFaceplateView::setColours (juce::uint32 display, juce::uint32 led, bool save)
    {
        audioProcessor.setColours (display, led, save);
    }

    void PixelFaceplateView::showColours (juce::int64 seed)
    {
        if (seed != 0)
        {
            random.setSeed (seed);
            shufflePalettes();
        }
        dialog = Dialog::Colours;
        refresh();
    }

    // Four display + LED pairs, one per scheme of the old colour wheel's
    // random palettes: the LED hue sits where that scheme put the second
    // part's colour (spread round the wheel 1/6, neighbours, three groups 1/3,
    // two opposites 1/2), with a little jitter. Saturation and brightness stay
    // where a lit display reads on black.
    void PixelFaceplateView::shufflePalettes()
    {
        static constexpr float offsets[] = { 1.0f / 6.0f, 0.07f, 1.0f / 3.0f, 0.5f };
        const auto make = [this] (float hue)
        {
            hue -= std::floor (hue);
            const float saturation = 0.5f + random.nextFloat() * 0.35f;
            const float brightness = 0.82f + random.nextFloat() * 0.15f;
            return juce::Colour (hue, saturation, brightness, 1.0f).getARGB() & 0xffffffu;
        };
        for (size_t i = 0; i < palettes.size(); ++i)
        {
            const float base = random.nextFloat();
            const float jitter = (random.nextFloat() - 0.5f) * 0.03f;
            const auto display = make (base);
            palettes[i] = { display, make (base + offsets[i] + jitter) };
        }
    }

    void PixelFaceplateView::pickWheel (juce::Point<int> p)
    {
        const double dx = p.x - kWheelX, dy = p.y - kWheelY;
        double hue = std::atan2 (-dy, dx) / juce::MathConstants<double>::twoPi;
        hue -= std::floor (hue);
        const double saturation = juce::jmin (1.0, std::sqrt (dx * dx + dy * dy) / kWheelR);
        const auto colour = juce::Colour ((float) hue, (float) saturation, kWheelBrightness, 1.0f).getARGB() & 0xffffffu;
        // Saved on mouse up, not on every move of a drag.
        if (colourTarget == 0)
            setColours (colour, audioProcessor.ledColour(), false);
        else
            setColours (audioProcessor.displayColour(), colour, false);
    }

    // Colours popup, over the OPTIONS popup and on its grid: what the wheel
    // sets, the wheel with the colours it gives, four random palettes, then
    // SHUFFLE and RESET.
    void PixelFaceplateView::drawColoursPopup()
    {
        constexpr int x = kPopX, y = kPopY, w = kPopW, rows = 9, h = 12 + kPopBandH + rows * kPopRowH;
        constexpr int cx = kPopCaptionX, bx = kPopButtonX, bw = kPopButtonW;
        constexpr int textDy = (Canvas::buttonHeight - 7) / 2;
        addBackdrop ([this] { dialog = Dialog::None; });
        addHit ({ x - 1, y - 1, w + 2, h + 2 }, [] {});
        popupPanel (x, y, w, h, "COLOURS");
        overlay1x = juce::Image (juce::Image::ARGB, w, h, true, juce::SoftwareImageType());
        overlayOrigin = { x, y };
        const auto overlayPut = [this] (int px, int py, juce::uint32 rgb)
        {
            const int ox = px - overlayOrigin.x, oy = py - overlayOrigin.y;
            if (ox >= 0 && oy >= 0 && ox < overlay1x.getWidth() && oy < overlay1x.getHeight())
                overlay1x.setPixelAt (ox, oy, juce::Colour (rgb | 0xff000000u));
        };
        const auto overlayFill = [&] (int fx, int fy, int fw, int fh, juce::uint32 rgb)
        {
            for (int yy = fy; yy < fy + fh; ++yy)
                for (int xx = fx; xx < fx + fw; ++xx)
                    overlayPut (xx, yy, rgb);
        };
        const auto caption = [&] (int r, const juce::String& s) { canvas.text5 (s, cx, popRowY (r) + textDy, VHALO); };
        const auto hex = [] (juce::uint32 c) { return "#" + juce::String::toHexString ((int) (c & 0xffffff)).paddedLeft ('0', 6).toUpperCase(); };

        // Row 0: what the wheel sets.
        caption (0, "set");
        {
            const juce::StringArray labels { "DISPLAY", "LED" };
            const auto xs = equalRow (bx, bw, labels.size());
            for (int i = 0; i < labels.size(); ++i)
                button (xs[(size_t) i].getStart(), popRowY (0), xs[(size_t) i].getLength(), labels[i], i == colourTarget,
                        [this, i] { colourTarget = i; }, false);
        }

        // Rows 1-3: the wheel, the target's colour marked on it; to its right
        // the colours as the panel shows them, in the panel's own inks.
        caption (1, "wheel");
        const auto shownDisplay = palette.argb (VON) & 0xffffffu, shownLed = palette.argb (LED_ON) & 0xffffffu;
        for (int dy = -kWheelR; dy <= kWheelR; ++dy)
            for (int dx = -kWheelR; dx <= kWheelR; ++dx)
            {
                const double d = std::sqrt ((double) (dx * dx + dy * dy));
                if (d > kWheelR + 0.3)
                    continue;
                double hue = std::atan2 ((double) -dy, (double) dx) / juce::MathConstants<double>::twoPi;
                hue -= std::floor (hue);
                overlayPut (kWheelX + dx, kWheelY + dy,
                            juce::Colour ((float) hue, (float) juce::jmin (1.0, d / kWheelR), kWheelBrightness, 1.0f).getARGB());
            }
        {
            const auto target = juce::Colour (colourTarget == 0 ? shownDisplay : shownLed);
            const double angle = target.getHue() * juce::MathConstants<double>::twoPi;
            const double radius = target.getSaturation() * kWheelR;
            const int mx = kWheelX + (int) std::lround (std::cos (angle) * radius);
            const int my = kWheelY - (int) std::lround (std::sin (angle) * radius);
            for (int i : { -1, 1 })
            {
                overlayPut (mx + i, my, 0x000000);
                overlayPut (mx, my + i, 0x000000);
                overlayPut (mx + 2 * i, my, 0xffffff);
                overlayPut (mx, my + 2 * i, 0xffffff);
            }
        }
        addHit ({ kWheelX - kWheelR, kWheelY - kWheelR, 2 * kWheelR + 1, 2 * kWheelR + 1 }, [this]
        {
            // Only a press on the drawn disc picks; a drag from it keeps to the rim (A17-6).
            const int dx = clickPoint.x - kWheelX, dy = clickPoint.y - kWheelY;
            if (dx * dx + dy * dy > (kWheelR + 1) * (kWheelR + 1))
                return;
            wheelDragging = true;
            pickWheel (clickPoint);
        });
        {
            constexpr int rx = kPopButtonX + 2 * kWheelR + 8, rw = kPopButtonX + kPopButtonW - rx;
            const int r1 = popRowY (1), r2 = popRowY (2), r3 = popRowY (3);
            canvas.well (rx, r1, rw, Canvas::buttonHeight);
            canvas.fill (rx + 2, r1 + 2, rw - 4, Canvas::buttonHeight - 4, BLK);
            canvas.text5 ("SHAMBIKA", rx + (rw - Canvas::width5 ("SHAMBIKA")) / 2, r1 + textDy, VON);
            canvas.fill (rx + 2, r2 + textDy + 2, 4, 3, VON);
            canvas.fill (rx + 8, r2 + textDy + 2, 4, 3, VOFF);
            canvas.text5 (hex (shownDisplay), rx + 16, r2 + textDy, VON);
            canvas.led (rx + 2, r3 + textDy + 2, true);
            canvas.led (rx + 8, r3 + textDy + 2, false);
            canvas.text5 (hex (shownLed), rx + 16, r3 + textDy, LED_ON);
        }

        // Rows 4-7: random palettes, the display colour then the LED colour.
        static const char* const schemes[] = { "spread", "near", "triad", "opposite" };
        for (int i = 0; i < 4; ++i)
        {
            const int ry = popRowY (4 + i);
            const auto [display, led] = palettes[(size_t) i];
            caption (4 + i, schemes[i]);
            const bool on = audioProcessor.displayColour() == display && audioProcessor.ledColour() == led;
            button (bx, ry, bw, {}, on, [this, display = display, led = led] { setColours (display, led); }, false);
            constexpr int inner = kPopButtonW - 9, dw = inner * 2 / 3;
            overlayFill (bx + 3, ry + 3, dw, Canvas::buttonHeight - 6, display);  // no sink when chosen (A14-7)
            overlayFill (bx + 6 + dw, ry + 3, inner - dw, Canvas::buttonHeight - 6, led);
        }

        // Row 8: new palettes, or back to the defaults.
        {
            const juce::StringArray labels { "SHUFFLE", "RESET" };
            const auto xs = equalRow (bx, bw, labels.size());
            button (xs[0].getStart(), popRowY (8), xs[0].getLength(), labels[0], false, [this] { shufflePalettes(); }, false);
            button (xs[1].getStart(), popRowY (8), xs[1].getLength(), labels[1], false, [this]
            {
                setColours (0, 0);
                notify ("Default display and LED colours");
            }, false);
        }
    }

    //==========================================================================
    // Navigation

    void PixelFaceplateView::toggleExtras()
    {
        showPage (page == page_model::kExtras ? pageBeforeExtras : (int) page_model::kExtras);
    }

    void PixelFaceplateView::showPage (int index)
    {
        closePresetContext();
        const int previous = page;
        page = juce::jlimit (0, (int) page_model::kNumPages - 1, index);
        if (page == page_model::kExtras && previous != page_model::kExtras)
            pageBeforeExtras = previous;
        deleteArmed = false;
        if (dialog == Dialog::List && page != previous)
            dialog = Dialog::None;  // a drop-down's list belongs to its page
        if (page == 3)
        {
            refreshLibrary();
            syncLibrarySelection();
        }
        refresh();
    }

    void PixelFaceplateView::editPart (int part)
    {
        audioProcessor.setEditedPart (part);
        syncLibrarySelection();
        // Keep the same control in focus on the new part.
        if (focus.param != nullptr)
        {
            const auto engineId = engineIdOf (focus.param->paramID);
            if (findParameterInfo (engineId) != nullptr)
                focus.param = partParameter (engineId);
        }
        refresh();
    }

    int PixelFaceplateView::largestFittingZoom (int halves) const
    {
        static const int steps[] = { 6, 4, 3, 2 };
        for (int s : steps)
            if (s <= halves && fits (logicalSizeAt (s)))
                return s;
        return 2;
    }

    void PixelFaceplateView::fitToScreen()
    {
        const int fitted = largestFittingZoom (audioProcessor.editorZoomHalves());
        if (fitted != zoomHalves)
            setZoom (fitted, false);
    }

    void PixelFaceplateView::setHostPixelScale (float scale)
    {
        scale = dpi::validScale (scale);
        if (dpi::near (scale, hostPixelScale)) return;
        hostPixelScale = scale;
        setZoom (largestFittingZoom (audioProcessor.editorZoomHalves()), false);
    }

    void PixelFaceplateView::setZoom (int halves, bool remember)
    {
        closePresetContext();
        zoomHalves = juce::jlimit (2, 6, halves);
        rasterHalves = dpi::pixelRasterHalves (zoomHalves, hostPixelScale);
        setTransform (juce::AffineTransform::scale (1.0f / hostPixelScale));
        if (remember)
            audioProcessor.setEditorZoomHalves (zoomHalves);
        setSize (scaled (windowW), scaled (windowH));
        render();
        shownPixels = shown().pixels();
        shown().toImage (image, rasterHalves, palette);
        overlayShownArea = buildOverlay();
        repaint();
        if (onPreferredSizeChanged)
            onPreferredSizeChanged();
    }

    void PixelFaceplateView::setLogoVariant (int variant)
    {
        logoVariant = variant;
        setHeaderStyle (headerStyle);
    }

    void PixelFaceplateView::setHeaderStyle (int style)
    {
        headerStyle = juce::jlimit (0, 9, style);
        buildPlate();
        render();
        shownPixels = shown().pixels();
        shown().toImage (image, rasterHalves, palette);
        repaint();
    }

    void PixelFaceplateView::selectSlot (int slot)
    {
        selectedSlot = juce::jlimit (0, 13, slot);
        page = 1;
        focusParameter ("mod" + juce::String (selectedSlot + 1) + "_amount");
    }

    void PixelFaceplateView::focusParameter (const juce::String& id, bool asEdit)
    {
        renderOnce();
        auto* p = findParameterInfo (id) != nullptr ? partParameter (id) : parameter (id);
        for (const auto& k : knobs)
            if (k.param == p && k.section.isNotEmpty())
            {
                focus = k;
                break;
            }
        if (asEdit)
            edited();
        render();
    }

    //==========================================================================
    // Mouse and keys

    bool PixelFaceplateView::presetContextValid() const
    {
        return ! presetContextArea.isEmpty() && page == page_model::kPresets && dialog == Dialog::None
            && presetContextPart == audioProcessor.editedPart()
            && juce::isPositiveAndBelow (selectedRow, (int) filtered.size())
            && selectedLibraryFile == presetContextFile
            && filtered[(size_t) selectedRow].file == presetContextFile;
    }

    bool PixelFaceplateView::presetContextEnabled (int action) const
    {
        if (! presetContextValid())
            return false;
        if (presetContextConfirm)
            return action == 0 || (action == 1 && ! filtered[(size_t) selectedRow].factory);
        const auto& info = filtered[(size_t) selectedRow];
        return action == 0 || ((action == 1 || action == 2) && ! info.factory)
            || (action == 3 && (info.objectType == StorageObjectType::Program || info.objectType == StorageObjectType::Multi));
    }

    int PixelFaceplateView::presetContextAt (juce::Point<int> at) const
    {
        const int pad = 4, pitch = 14;
        const auto inside = presetContextArea.reduced (pad);
        if (! inside.contains (at))
            return -1;
        return (at.y - inside.getY()) / pitch;
    }

    bool PixelFaceplateView::presetContextOffersParts() const
    {
        return presetContextValid() && ! presetContextConfirm
            && filtered[(size_t) selectedRow].objectType != StorageObjectType::Multi;
    }

    juce::Rectangle<int> PixelFaceplateView::presetContextPartKey (int part) const
    {
        // On the LOAD row, right-aligned: six keys, the part numbers.
        const int pad = 4, pitch = 14, cell = 11, gap = 2;
        const auto r = presetContextArea;
        const int right = r.getRight() - pad - 2;
        return { right - (kNumParts - part) * cell - (kNumParts - 1 - part) * gap, r.getY() + pad + 1, cell, pitch - 3 };
    }

    int PixelFaceplateView::presetContextPartAt (juce::Point<int> at) const
    {
        if (! presetContextOffersParts())
            return -1;
        for (int part = 0; part < kNumParts; ++part)
            if (presetContextPartKey (part).expanded (1, 1).contains (at))
                return part;
        return -1;
    }

    void PixelFaceplateView::choosePresetContextPart (int part)
    {
        if (! presetContextOffersParts() || ! juce::isPositiveAndBelow (part, kNumParts))
            return;
        const auto file = filtered[(size_t) selectedRow].file;
        closePresetContext();
        if (part != audioProcessor.editedPart())
        {
            // The faceplate follows the load: the display, the knobs, VERSIONS
            // and SAVE then all show the part that was just loaded.
            editPart (part);
            selectedLibraryFile = file;
            applyFilter();
        }
        loadSelected();
        refresh();
    }

    void PixelFaceplateView::closePresetContext()
    {
        presetContextArea = {};
        presetContextFile = juce::File();
        presetContextPart = -1;
        presetContextConfirm = false;
    }

    void PixelFaceplateView::openPresetContext (int index, juce::Point<int> at)
    {
        if (! (page == page_model::kPresets && dialog == Dialog::None) || ! juce::isPositiveAndBelow (index, (int) filtered.size()))
            return;
        selectRow (index);
        deleteArmed = false; armedAtClick = false;
        presetContextFile = filtered[(size_t) index].file;
        presetContextPart = audioProcessor.editedPart();
        presetContextConfirm = false;
        presetContextHighlight = 0;
        const int pad = 4, pitch = 14, w = 132, h = 4 * pitch + 2 * pad;
        const int edge = pad + 2;
        const int x = juce::jlimit (edge, canvasWidth - w - edge, at.x);
        const int y = juce::jlimit (edge, canvasHeight - h - edge, at.y + h + edge <= canvasHeight ? at.y : at.y - h);
        presetContextArea = { x, y, w, h };
        refresh();
    }

    void PixelFaceplateView::choosePresetContext (int action)
    {
        if (! presetContextEnabled (action))
            return;
        if (! presetContextConfirm && action == 2)
        {
            // The first DELETE cannot remove anything. The confirmation has a
            // different target row and defaults to CANCEL for keyboard users.
            presetContextConfirm = true;
            presetContextHighlight = 0;
            refresh();
            return;
        }
        const bool confirming = presetContextConfirm;
        const auto info = filtered[(size_t) selectedRow];
        closePresetContext();
        if (! confirming && action == 3)
        {
            juce::Component::SafePointer<PixelFaceplateView> safe (this);
            showMidiSlotMenu (*this, presets, info,
                [safe] (const juce::Result& result, juce::String label)
                {
                    if (! safe) return;
                    safe->refreshLibrary();
                    safe->notify (result.wasOk() ? "Copied to " + label : result.getErrorMessage(), result.failed());
                    safe->refresh();
                });
            return;
        }
        if (confirming)
        {
            if (action == 1)
            {
                // Enter the existing two-stage delete handler from a clean state.
                deleteArmed = false; armedAtClick = false; deleteSelected(); armedAtClick = true; deleteSelected();
            }
        }
        else if (action == 0)
            loadSelected();
        else if (action == 1)
            openRename();
        refresh();
    }

    void PixelFaceplateView::drawPresetContext()
    {
        if (presetContextArea.isEmpty())
            return;
        if (! presetContextValid())
        {
            closePresetContext();
            return;
        }
        const auto r = presetContextArea;
        const int pad = 4, pitch = 14;
        listLayer (r.getX(), r.getY(), r.getWidth(), r.getHeight());
        const bool multiRow = filtered[(size_t) selectedRow].objectType == StorageObjectType::Multi;
        const juce::String labels[] { presetContextConfirm ? "CANCEL" : multiRow ? "LOAD ALL PARTS" : "LOAD",
                                      presetContextConfirm ? "CONFIRM DELETE" : "EDIT", "DELETE", "MIDI SLOT" };
        for (int i = 0; i < (presetContextConfirm ? 2 : 4); ++i)
        {
            const int x = r.getX() + pad, y = r.getY() + pad + i * pitch, width = r.getWidth() - 2 * pad;
            if (presetContextEnabled (i) && presetContextHighlight == i)
                canvas.fill (x, y, width, pitch - 1, D3);
            if (! presetContextConfirm && i == 2)
                canvas.fill (x, y, width, 1, MID);
            canvas.text5 (labels[i], x + 5, y + 3, presetContextEnabled (i) ? LT : MID);
            if (i == 0 && presetContextOffersParts())
            {
                // LOAD TO PART: one key per part. Lit: the edited part. Dim: a
                // part with no voices (it would load but not sound).
                for (int part = 0; part < kNumParts; ++part)
                {
                    const auto box = presetContextPartKey (part);
                    const bool hasVoices = audioProcessor.partHasVoices (part);
                    const bool current = part == audioProcessor.editedPart();
                    canvas.fill (box.getX(), box.getY(), box.getWidth(), box.getHeight(), current ? GOLD : D1);
                    canvas.frame (box.getX(), box.getY(), box.getWidth(), box.getHeight(), hasVoices ? LT : D3);
                    canvas.text5 (juce::String (part + 1), box.getX() + 4, box.getY() + 2, current ? BLK : hasVoices ? LT : MID);
                    layoutItem (LayoutItem::button, box, "load to part " + juce::String (part + 1), "preset-menu-parts");
                }
            }
        }
    }

    void PixelFaceplateView::mouseDown (const juce::MouseEvent& e)
    {
        if (presetContextPress && e.getNumberOfClicks() > 1)
            return;
        presetContextPress = false;
        if (! presetContextArea.isEmpty())
        {
            presetContextPress = true;
            pressSwallowed = true;
            grabKeyboardFocus();
            const auto at = toCanvas (e.getPosition());
            const int action = presetContextAt (at);
            if (! presetContextValid() || e.mods.isPopupMenu() || ! presetContextArea.contains (at))
            {
                closePresetContext();
                refresh();
            }
            else if (const int part = presetContextPartAt (at); e.mods.isLeftButtonDown() && part >= 0)
                choosePresetContextPart (part);
            else if (e.mods.isLeftButtonDown() && action >= 0)
                choosePresetContext (action);
            return;
        }
        if (e.mods.isPopupMenu() && (page == page_model::kPresets && dialog == Dialog::None))
        {
            presetContextPress = true;
            pressSwallowed = true;
            grabKeyboardFocus();
            wheelBurst.end();

            refresh();
            const auto at = toCanvas (e.getPosition());
            if (const auto* hit = hitAt (at); hit != nullptr && hit->presetRow >= 0
                && ! libraryBarArea.contains (at))
                openPresetContext (hit->presetRow, at);
            return;
        }
        grabKeyboardFocus();
        const double nowMs = juce::Time::getMillisecondCounterHiRes();
        const auto at = toCanvas (e.getPosition());
        // M80 / UA-011: the second press of a double-click where a list line was
        // just picked, or on the key that just opened or closed an overlay,
        // does nothing (and its double-click does nothing either).
        pressSwallowed = (nowMs < swallowUntilMs && at.getDistanceFrom (swallowPoint) <= 4)
                         || (e.getNumberOfClicks() > 1 && lastOverlayPress.contains (at));
        swallowUntilMs = 0.0;
        lastOverlayPress = {};
        if (pressSwallowed)
            return;
        const bool wasList = dialog == Dialog::List;
        // Process the press normally, but do not let its double-click
        // callback operate on controls underneath a dropdown.
        if (wasList)
            pressSwallowed = true;
        armedAtClick = deleteArmed;
        deleteArmed = false;
        listPressArmed = false;
        const auto* hit = hitAt (at);
        // M81 / M94: a press outside an open overlay closes it and, unless it
        // is on the overlay's own key or cell, acts on what lies under it, so
        // one click does one thing (no second click to reach the control).
        if (hit != nullptr && hit->backdrop)
        {
            const auto trigger = overlayTrigger();
            const auto close = hit->onClick;
            wheelBurst.end();
            if (close)
                close();
            render();  // the hits of the page under it
            hit = trigger.contains (at) ? nullptr : hitAt (at);
            if (hit != nullptr && hit->backdrop)
                hit = nullptr;  // another overlay under it: one press closes one layer
            if (hit == nullptr)
            {
                lastOverlayPress = ! wasList && trigger.contains (at)
                    ? trigger : juce::Rectangle<int> {};
                refresh();
                return;
            }
        }
        if (hit == nullptr)
        {
            refresh();
            return;
        }
        const Hit h = *hit;
        clickPoint = at;
        const auto overlayBefore = std::make_pair (dialog, page);
        const juce::ScopeGuard overlayCheck { [this, overlayBefore, area = h.area]
        {
            if (dialog == Dialog::List || overlayBefore.first == Dialog::List)
            {
                pressSwallowed = true;
                return;
            }
            if (std::make_pair (dialog, page) != overlayBefore)
                lastOverlayPress = area;
        } };
        if (dialog == Dialog::List && listBarArea.contains (clickPoint))
        {
            listBarDragging = true;
            const int thumbY = listBarArea.getY() + (listBarArea.getHeight() - listThumbH) * listScroll
                                                    / std::max (1, listLineCount - listVisible);
            const int grab = clickPoint.y - thumbY;
            listGrabOffset = grab >= 0 && grab < listThumbH ? grab : -1;
            dragListBar (clickPoint.y);
            refresh();
            return;
        }
        clickedArea = h.area;  // a list opened by this click drops from it
        wheelBurst.end();  // anything touched ends a wheel gesture
        if (h.knob >= 0)
        {
            const Knob k = knobs[(size_t) h.knob];
            if (k.section.isNotEmpty())
            {
                focus = k;
                if (k.enabled && k.control == Control::Dial && ! k.horizontal)
                    mouseFocus = k;
            }
            if (k.enabled && k.control == Control::Dial)
            {
                dragKnob = k;
                dragParam = k.param;
                dragStartIndex = indexOf (k);
                const int values = stepCount (k);
                drag.begin (feelOf (k, values),
                            values, dragStartIndex);
                lastDragPoint = e.position;
                dragKnobCentre = e.getPosition();
                if (e.source.isMouse() && ! ambika_plugin::testNoCursorWarp)  // a test never moves the real cursor
                    e.source.enableUnboundedMouseMovement (true);  // hidden pointer, endless travel
                dragParam->beginChangeGesture();
            }
        }
        if (h.onClick)
            h.onClick();
        clickedArea = {};
        refresh();
    }

    void PixelFaceplateView::mouseDrag (const juce::MouseEvent& e)
    {
        if (presetContextPress || ! presetContextArea.isEmpty())
            return;
        if (listBarDragging)
        {
            dragListBar (toCanvas (e.getPosition()).y);
            triggerAsyncUpdate();
            return;
        }
        if (libraryBarDragging)
        {
            dragLibraryBar (toCanvas (e.getPosition()).y);
            triggerAsyncUpdate();
            return;
        }
        if (listPressArmed)
        {
            // Press-drag-release in an open list: the line under the pointer lights.
            if (const auto* hit = hitAt (toCanvas (e.getPosition())); hit != nullptr && hit->onHover)
            {
                const auto hover = hit->onHover;
                hover();
                triggerAsyncUpdate();
            }
            return;
        }
        if (wheelDragging)
        {
            pickWheel (toCanvas (e.getPosition()));
            triggerAsyncUpdate();
            return;
        }
        if (dragParam == nullptr)
            return;
        // Knobs: up raises; bars (matrix rows): right raises. The movement
        // adds up in editor pixels, whatever the size (knob feel, KnobFeel.h).
        const auto delta = e.position - lastDragPoint;
        lastDragPoint = e.position;
        const int index = drag.move (dragKnob.horizontal ? delta.x : -delta.y, e.mods.isShiftDown());
        if (index != indexOf (dragKnob))
        {
            setIndex (dragKnob, index);
            edited();
            // Redraw once the queued mouse moves are handled, not once per move.
            triggerAsyncUpdate();
        }
    }

    void PixelFaceplateView::mouseUp (const juce::MouseEvent& e)
    {
        if (presetContextPress)
            return;
        listBarDragging = false;
        listGrabOffset = -1;
        libraryBarDragging = false;
        libraryGrabOffset = -1;
        if (std::exchange (listPressArmed, false) && dialog == Dialog::List)
        {
            // A release on a line picks it; released elsewhere the list stays open.
            if (const auto* hit = hitAt (toCanvas (e.getPosition())); hit != nullptr && hit->onRelease)
            {
                const auto release = hit->onRelease;
                release();
                if (dialog == Dialog::None)  // the list closed: a double-click's second press here ends there
                {
                    swallowUntilMs = juce::Time::getMillisecondCounterHiRes() + juce::MouseEvent::getDoubleClickTimeout();
                    swallowPoint = toCanvas (e.getPosition());
                }
            }
            refresh();
        }
        if (wheelDragging)
        {
            wheelDragging = false;
            setColours (audioProcessor.displayColour(), audioProcessor.ledColour());
        }
        if (dragParam != nullptr)
        {
            dragParam->endChangeGesture();
            dragParam = nullptr;
            if (e.source.isMouse() && ! ambika_plugin::testNoCursorWarp)  // a test never moves the real cursor
            {
                auto source = e.source;
                source.enableUnboundedMouseMovement (false);
                source.setScreenPosition (localPointToGlobal (dragKnobCentre).toFloat());  // back on the knob
            }
        }
        if (mouseFocus.param != nullptr)
        {
            mouseFocus = {};
            refresh();
        }
    }

    void PixelFaceplateView::mouseMove (const juce::MouseEvent& e)
    {
        if (! presetContextArea.isEmpty())
        {
            const int action = presetContextAt (toCanvas (e.getPosition()));
            if (presetContextEnabled (action) && action != presetContextHighlight)
            {
                presetContextHighlight = action;
                refresh();
            }
            return;
        }
        // An open list's rows follow the pointer: a category opens its entries (M82).
        if (dialog != Dialog::List)
            return;
        if (const auto* hit = hitAt (toCanvas (e.getPosition())); hit != nullptr && hit->hoverAlways && hit->onHover)
        {
            const auto hover = hit->onHover;
            hover();
            refresh();
        }
    }

    void PixelFaceplateView::mouseDoubleClick (const juce::MouseEvent& e)
    {
        if (presetContextPress || ! presetContextArea.isEmpty() || (e.mods.isPopupMenu() && (page == page_model::kPresets && dialog == Dialog::None)))
            return;
        if (std::exchange (pressSwallowed, false))
            return;
        const auto* hit = hitAt (toCanvas (e.getPosition()));
        if (hit == nullptr)
            return;
        const Hit h = *hit;
        if (h.knob >= 0)
        {
            const Knob k = knobs[(size_t) h.knob];
            if (! k.enabled || k.control != Control::Dial)  // only knobs and bars reset
                return;
            const bool open = dragParam == k.param;
            if (! open)
                k.param->beginChangeGesture();
            k.param->setValueNotifyingHost (k.param->getDefaultValue());
            if (! open)
                k.param->endChangeGesture();
            else
                drag.restart (indexOf (dragKnob));  // jitter after the reset never writes the old value back (UA-016)
            edited();
        }
        else if (h.onDoubleClick)
            h.onDoubleClick();
        refresh();
    }

    void PixelFaceplateView::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
    {
        if (! presetContextArea.isEmpty())
        {
            const bool overLibrary = presetContextScrollArea.contains (toCanvas (e.getPosition()));
            closePresetContext();
            refresh();
            if (! overLibrary)
                return;
        }
        if (dialog == Dialog::Rename)
            return;
        const float delta = std::abs (wheel.deltaY) > 0.0f ? wheel.deltaY : wheel.deltaX;
        if (delta == 0.0f)
            return;
        const int direction = page_model::wheelSteps (wheelRest, wheel.isReversed ? -delta : delta);
        if (direction == 0)
            return;
        const auto* hit = hitAt (toCanvas (e.getPosition()));
        if (hit == nullptr)
            return;
        const Hit h = *hit;
        if (h.knob >= 0)
        {
            const Knob k = knobs[(size_t) h.knob];
            if (k.section.isNotEmpty())
                focus = k;
            if (dialog == Dialog::List || dragParam != nullptr)
                return refresh();
            const double now = juce::Time::getMillisecondCounterHiRes();
            if (k.param != lastNotchParam)
                lastNotchMs = now - 1000.0;  // a new knob starts paused
            lastNotchParam = k.param;
            if (k.enabled && k.control == Control::Dial)
            {
                const int values = stepCount (k);
                const auto kind = feelOf (k, values);
                const int target = knob_feel::wheelTarget (kind, values, indexOf (k), direction, e.mods.isShiftDown(), now, lastNotchMs);
                wheelBurst.touch (k.param, now);
                if (target != indexOf (k))
                    setIndex (k, target);
                edited();
            }
            else if (k.enabled && k.control == Control::DropDown)
                stepDropDown (k, direction);
            // Buttons and toggles ignore the wheel.
        }
        else if (h.onWheel)
            for (int i = 0; i < std::abs (direction); ++i)
                h.onWheel (direction > 0 ? 1 : -1);
        refresh();
    }

    bool PixelFaceplateView::editText (juce::String& text, const juce::KeyPress& key, int maxLength)
    {
        if (key.getKeyCode() == juce::KeyPress::backspaceKey)
        {
            text = text.dropLastCharacters (1);
            return true;
        }
        if (key.getModifiers().isCommandDown() && key.getKeyCode() == 'V')
        {
            text = (text + juce::SystemClipboard::getTextFromClipboard().upToFirstOccurrenceOf ("\n", false, false))
                       .substring (0, maxLength);
            return true;
        }
        const auto c = key.getTextCharacter();
        if (c >= 32 && c < 127 && ! key.getModifiers().isCommandDown())
        {
            if (text.length() < maxLength)
                text += juce::String::charToString (c);
            return true;
        }
        return false;
    }

    bool PixelFaceplateView::keyPressed (const juce::KeyPress& key)
    {
        if (key.getKeyCode() == juce::KeyPress::F1Key)
        {
            if (info != nullptr) hideInfo(); else showInfo (false);
            return true;
        }
        if (! presetContextArea.isEmpty())
        {
            if (! presetContextValid() || key == juce::KeyPress::escapeKey)
            {
                closePresetContext();
                refresh();
            }
            else if (key == juce::KeyPress::returnKey)
                choosePresetContext (presetContextHighlight);
            else if (const auto digit = key.getTextCharacter(); digit >= '1' && digit <= '6')
                choosePresetContextPart ((int) (digit - '1'));
            else if (key == juce::KeyPress::upKey || key == juce::KeyPress::downKey)
            {
                const int step = key == juce::KeyPress::downKey ? 1 : -1;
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
                refresh();
            }
            return true;
        }
        if ((page == page_model::kPresets && dialog == Dialog::None) && key.getKeyCode() == juce::KeyPress::F10Key && key.getModifiers().isShiftDown())
        {
            refresh();
            if (juce::isPositiveAndBelow (selectedRow, (int) filtered.size()))
            {
                auto at = presetContextScrollArea.getCentre();
                for (const auto& entry : hits)
                    if (entry.presetRow == selectedRow)
                    {
                        at = entry.area.getCentre();
                        break;
                    }
                openPresetContext (selectedRow, at);
            }
            return true;
        }
        if (dialog == Dialog::Rename)
        {
            if (key == juce::KeyPress::escapeKey)
                closeDialog();
            else if (key == juce::KeyPress::returnKey)
                applyPresetEdit();
            else
                presetEdit.key (key);

            refresh();
            return true;
        }
        bool handled = false;
        if (dialog == Dialog::Init || dialog == Dialog::Options || dialog == Dialog::Colours || dialog == Dialog::List)
        {
            if (key == juce::KeyPress::escapeKey)
            {
                dialog = Dialog::None;
                handled = true;
            }
            else if (dialog == Dialog::List && listCascades() && listLevel == 0)
            {
                // Categories: Up / Down move, Right or Return opens one (M83).
                const int n = (int) listGroups.size();
                if (key == juce::KeyPress::upKey || key == juce::KeyPress::downKey)
                    listCatHighlight = juce::jlimit (0, n - 1, listCatHighlight + (key == juce::KeyPress::downKey ? 1 : -1));
                else if (key == juce::KeyPress::rightKey || key == juce::KeyPress::returnKey)
                    openListCategory (listCatHighlight);
                handled = true;
            }
            else if (dialog == Dialog::List && listCascades() && key == juce::KeyPress::leftKey)
            {
                listLevel = 0;  // back to the categories, the one left still highlighted
                listCategory = -1;
                handled = true;
            }
            else if (dialog == Dialog::List && (key == juce::KeyPress::upKey || key == juce::KeyPress::downKey))
            {
                // The keys walk the lines the list offers, so they skip a
                // value the list hides (A17-1) and work for card settings (A12-1).
                stepListHighlight (key == juce::KeyPress::downKey ? 1 : -1);
                handled = true;
            }
            else if (dialog == Dialog::List && key == juce::KeyPress::returnKey)
            {
                pickListHighlight();
                handled = true;
            }
        }
        else if (dialog != Dialog::None)
        {
            const int fields = dialog == Dialog::Rename ? 1 : 3;
            handled = true;
            if (key == juce::KeyPress::escapeKey)
                closeDialog();
            else if (key == juce::KeyPress::returnKey)
                confirmDialog();
            else if (key.getKeyCode() == juce::KeyPress::tabKey)
                focusedField = (focusedField + (key.getModifiers().isShiftDown() ? fields - 1 : 1)) % fields;
            else if (editText (fieldText[focusedField], key, focusedField == 0 ? 16 : 120))
            {
                dialogError.clear();
                saveReplaceFile = juce::File();
            }
            else
                handled = false;  // host shortcuts pass through (UA-061)
        }
        else if (page == page_model::kExtras && key == juce::KeyPress::escapeKey)
        {
            toggleExtras();
            handled = true;
        }
        else if (page == 3)
        {
            const int rows = (int) filtered.size();
            if (key == juce::KeyPress::upKey || key == juce::KeyPress::downKey)
            {
                if (rows > 0)
                {
                    const int row = juce::jlimit (0, rows - 1, selectedRow + (key == juce::KeyPress::upKey ? -1 : 1));
                    selectRow (row);
                    if (row < scrollRow)
                        scrollRow = row;
                    else if (row >= scrollRow + kLibraryRows)
                        scrollRow = row - kLibraryRows + 1;
                }
                handled = true;
            }
            else if (key == juce::KeyPress::returnKey)
            {
                loadSelected();
                handled = true;
            }
            else if (key == juce::KeyPress::escapeKey)
            {
                if (selectedLibraryFile != juce::File())
                    selectRow (-1);
                else
                {
                    search.clear();
                    applyFilter();
                }
                handled = true;
            }
            else if (editText (search, key, 60))
            {
                applyFilter();
                handled = true;
            }
        }
        if (handled)
            refresh();
        return handled;
    }

    //==========================================================================
    // Presets

    void PixelFaceplateView::refreshLibrary()
    {
        library = presets.scan();
        for (auto& info : library)
            info.tags = preset_sort::soundTags (info);
        applyFilter();
    }

    void PixelFaceplateView::applyFilter()
    {
        closePresetContext();
        const auto previous = selectedLibraryFile;
        filtered.clear();
        for (const auto& info : library)
        {
            bool ok = preset_sort::originMatches (info, libraryOrigin) && preset_sort::typeMatches (info, libraryType);
            for (const auto& tag : activeTags)
                ok = ok && info.tags.contains (tag, true);
            if (ok && ! preset_sort::presetMatches (info, search))
                ok = search.isNotEmpty() && presets.midiSlotLabelForFile (info.file).removeCharacters (" ").containsIgnoreCase (search.removeCharacters (" "));
            if (ok)
                filtered.push_back (info);
        }
        preset_sort::sortPresets (filtered, preset_sort::orderFromInt (audioProcessor.presetSortOrder()));
        selectedRow = -1;
        for (size_t i = 0; i < filtered.size(); ++i)
            if (previous != juce::File() && filtered[i].file == previous)
                selectedRow = (int) i;
        deleteArmed = false;
        armedAtClick = false;
        scrollRow = juce::jlimit (0, juce::jmax (0, (int) filtered.size() - kLibraryRows), scrollRow);
    }

    const PresetInfo* PixelFaceplateView::selectedPreset() const
    {
        return juce::isPositiveAndBelow (selectedRow, (int) filtered.size()) ? &filtered[(size_t) selectedRow] : nullptr;
    }

    void PixelFaceplateView::selectRow (int row)
    {
        if (selectedRow != row)
        {
            deleteArmed = false;
            armedAtClick = false;
        }
        selectedRow = row;
        selectedLibraryFile = juce::isPositiveAndBelow (row, (int) filtered.size())
                            ? filtered[(size_t) row].file : juce::File();
    }

    void PixelFaceplateView::syncLibrarySelection()
    {
        selectedLibraryFile = presets.presetFile (audioProcessor.editedPart());
        applyFilter();
        if (selectedRow >= 0)
            scrollRow = juce::jlimit (0, juce::jmax (0, (int) filtered.size() - kLibraryRows),
                                     selectedRow - kLibraryRows / 2);
    }

    void PixelFaceplateView::loadSelected()
    {
        const auto* info = selectedPreset();
        if (info == nullptr)
            return;
        const int part = audioProcessor.editedPart();
        const auto name = info->name;
        const auto type = info->objectType;
        // As the hardware: a load with unsaved changes stores a version first (<< returns to it).
        audioProcessor.clipboard().snapshotBeforeLoad (type, part, presets);
        const auto result = presets.load (part, info->file);
        if (result.wasOk() && type != StorageObjectType::Multi && ! audioProcessor.partHasVoices (part))
            notify ("Loaded onto part " + juce::String (part + 1) + ", which has no voices: OPTIONS > VOICES ON or the MULTI page", true);
        else if (result.wasOk())
            notify (juce::String ("Loaded ") + preset_sort::fullTypeLabel (type) + " \"" + name + "\""
                    + (type == StorageObjectType::Multi ? juce::String (" / all parts") : " / part " + juce::String (part + 1)));
        else
            notify (result.getErrorMessage(), true);
    }

    void PixelFaceplateView::stepPreset (int direction)
    {
        const int part = audioProcessor.editedPart();
        const auto file = presets.neighbour (part, direction);
        if (file == juce::File())
        {
            notify ("No presets saved yet. Use Save as... to create one.");
            return;
        }
        const auto result = presets.load (part, file);
        if (result.failed())
            notify (result.getErrorMessage(), true);
        else
            syncLibrarySelection();
    }

    void PixelFaceplateView::quickSave()
    {
        const int part = audioProcessor.editedPart();
        if (! preset_sort::writableCurrent (presets, part, StorageObjectType::Program))
        {
            showSaveDialog(); return;
        }
        const auto result = preset_sort::overwriteCurrent (presets, part, StorageObjectType::Program);
        notify (result.wasOk() ? "Saved " + presets.presetName (part) : result.getErrorMessage(), result.failed());
        refreshLibrary();
    }

    void PixelFaceplateView::showSaveDialog() { openStorageSave (StorageObjectType::Program, audioProcessor.editedPart()); }
    void PixelFaceplateView::showSaveMultiDialog() { openStorageSave (StorageObjectType::Multi, audioProcessor.editedPart()); }

    void PixelFaceplateView::openStorageSave (StorageObjectType type, int part)
    {
        saveType = type; savePart = part;
        saveReplaceFile = juce::File();
        saveCanOverwrite = preset_sort::writableCurrent (presets, part, type);
        const auto info = preset_sort::currentInfo (presets, part, type);
        // Start from the current preset's name; with none loaded, the part's program name (both themes alike).
        fieldText[0] = info.name.trim();
        if ((fieldText[0].isEmpty() || fieldText[0] == "Init") && type != StorageObjectType::Multi && presets.presetName (part).trim().isNotEmpty())
            fieldText[0] = presets.presetName (part).trim();
        if (fieldText[0].isEmpty()) fieldText[0] = "Init";
        dialogTags.clear();
        juce::StringArray extra;
        for (const auto& tag : preset_sort::soundTags (info))
        {
            if (PresetManager::standardTags().contains (tag, true)) dialogTags.add (tag);
            else extra.add (tag);
        }
        fieldText[1] = extra.joinIntoString (", ");
        fieldText[2] = info.author;
        fieldText[3] = info.comment; // preserve existing metadata, no COMMENT input
        focusedField = 0; dialogError.clear(); dialog = Dialog::Save;
        refresh();
    }

    void PixelFaceplateView::saveCurrentObject()
    {
        const auto result = preset_sort::overwriteCurrent (presets, savePart, saveType);
        if (result.failed()) { dialogError = result.getErrorMessage(); refresh(); return; }
        selectedLibraryFile = preset_sort::currentInfo (presets, savePart, saveType).file;
        notify ("Saved " + preset_sort::currentInfo (presets, savePart, saveType).name);
        closeDialog(); refreshLibrary();
    }

    void PixelFaceplateView::drawPresetEdit()
    {
        addHit ({ 0, 0, canvasWidth, canvasHeight }, [] {});

        constexpr int w = 384, h = 178;
        const int px = kRight - w, py = kRowY[0];

        canvas.fill (px - 1, py - 1, w + 2, h + 2, BLK);
        canvas.well (px, py, w, h);
        sectionBand (px, py, w, "EDIT PRESET");
        sectionFrame (px, py, w, h);

        const auto field = [this, px, w] (
            int y, const juce::String& label, int index)
        {
            const int fx = px + 88, fw = w - 96;
            const bool active = presetEdit.field == index;

            if (active)
                canvas.fill (px + 5, y + 5,
                             Canvas::width7 (label) + 6, 11, LT);

            canvas.text7 (label, px + 8, y + 7, active ? D1 : LT);
            canvas.well (fx, y, fw, 20);
            canvas.fill (fx + 2, y + 2, fw - 4, 16, BLK);
            canvas.text5 (presetEdit.shown (index, (fw - 12) / 6),
                          fx + 6, y + 6, VON);

            addHit ({ px + 5, y, w - 13, 20 },
                    [this, index] { presetEdit.focus (index); });
        };

        field (py + 18, "NAME", 0);
        field (py + 43, "TAGS", 1);

        const auto& categories = PresetManager::standardTags();
        const auto selected = presetEdit.tags();

        for (int i = 0; i < categories.size() && i < 14; ++i)
        {
            const auto tag = categories[i];

            button (px + 6 + (i % 7) * 53,
                    py + 66 + (i / 7) * 22,
                    50, tag, selected.contains (tag, true),
                    [this, tag] { presetEdit.toggle (tag); }, false);
        }

        field (py + 111, "AUTHOR", 2);

        if (presetEdit.error.isNotEmpty())
            canvas.text5 (presetEdit.error.substring (0, 59),
                          px + 8, py + 137, VON);

        button (px + w - 136, py + 151, 62, "CANCEL", false,
                [this] { closeDialog(); }, false);

        button (px + w - 68, py + 151, 62, "APPLY", false,
                [this] { applyPresetEdit(); }, false);
    }

    void PixelFaceplateView::applyPresetEdit()
    {
        juce::File target;
        if (! presetEdit.apply (presets, target))
            return;

        selectedLibraryFile = target;
        closeDialog();
        refreshLibrary();
        notify ("Preset updated");
        refresh();
    }

    void PixelFaceplateView::openRename()
    {
        const auto* info = selectedPreset();
        if (info == nullptr)
            return;

        if (info->factory)
        {
            notify ("Factory programs are read only", true);
            return;
        }

        presetEdit.begin (*info);
        dialog = Dialog::Rename;
        refresh();
    }

    void PixelFaceplateView::deleteSelected()
    {
        const auto* info = selectedPreset();
        if (info == nullptr)
            return;
        if (info->factory)
        {
            notify ("Factory programs are read only", true);
            return;
        }
        if (! armedAtClick)
        {
            deleteArmed = true;
            return;
        }
        const auto name = info->name;
        const auto result = presets.remove (info->file);
        if (result.wasOk())
            selectedLibraryFile = juce::File();
        deleteArmed = false;
        armedAtClick = false;
        if (result.wasOk())
            notify ("Moved \"" + name + "\" to the Trash");
        else
            notify (result.getErrorMessage(), true);
        refreshLibrary();
    }

    void PixelFaceplateView::loadAmbikaFile()
    {
        const int part = audioProcessor.editedPart();
        const bool yamHardware = audioProcessor.importsYam();
        juce::Component::SafePointer<PixelFaceplateView> safe (this);
        const ChooserCompletion complete = [safe, part, yamHardware] (const juce::Array<juce::File>& files)
        {
            if (safe == nullptr || files.isEmpty() || files[0] == juce::File()) return;
            const auto file = files[0];
            // As a library load: a version first, so << returns to it.
            safe->audioProcessor.clipboard().snapshotBeforeLoad (StorageClipboard::typeOfAmbikaFile (file), part, safe->presets);
            const auto result = safe->presets.load (part, file, yamHardware);
            if (result.wasOk()) safe->notify ("Loaded \"" + file.getFileName() + "\"");
            else safe->notify (result.getErrorMessage(), true);
            safe->refresh();
        };
        if (testChooserResult) { testChooserResult (TestChooserKind::load, complete); return; }
        if (testNoFileChooser) return;
        chooser = std::make_unique<juce::FileChooser> (juce::String ("Load ") + (yamHardware ? "YAM" : "stock Ambika") + " file into part " + juce::String (part + 1), juce::File(), ambika_format::kFilePatterns);
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [complete] (const juce::FileChooser& fc) { complete (fc.getResults()); });
    }

    void PixelFaceplateView::importToLibrary()
    {
        const bool yamHardware = audioProcessor.importsYam();
        juce::Component::SafePointer<PixelFaceplateView> safe (this);
        const ChooserCompletion complete = [safe, yamHardware] (const juce::Array<juce::File>& files)
        {
            if (safe == nullptr || files.isEmpty()) return;
            juce::StringArray errors;
            const int added = safe->presets.importToLibrary (files, errors, yamHardware);
            juce::String message = "Added " + juce::String (added) + " preset(s) to Imported";
            if (! errors.isEmpty()) message << " (" << errors.size() << " skipped: " << errors[0] << ")";
            safe->notify (message, added == 0);
            safe->refreshLibrary();
            safe->refresh();
        };
        if (testChooserResult) { testChooserResult (TestChooserKind::import, complete); return; }
        if (testNoFileChooser) return;
        chooser = std::make_unique<juce::FileChooser> (juce::String ("Add ") + (yamHardware ? "YAM" : "stock Ambika") + " files to the Shambika library", juce::File(), ambika_format::kFilePatterns);
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles
                                  | juce::FileBrowserComponent::canSelectMultipleItems,
                              [complete] (const juce::FileChooser& fc) { complete (fc.getResults()); });
    }

    void PixelFaceplateView::confirmDialog()
    {
        const auto name = fieldText[0].trim();
        if (name.isEmpty())
            return;
        if (name.length() > 16)
        {
            dialogError = "Name must contain 1-16 characters.";
            return;
        }
        if (dialog == Dialog::Rename)
        {
            if (dialogClash())
                return;
            juce::File renamedFile;
            const auto result = presets.rename (renaming, name, &renamedFile);
            if (result.wasOk())
                selectedLibraryFile = renamedFile;
            if (result.failed())
            {
                dialogError = result.getErrorMessage();
                return;
            }
            notify ("Renamed to \"" + name + "\"");
        }
        else if (dialog == Dialog::Save || dialog == Dialog::SaveMulti)
        {
            auto tags = dialogTags;
            for (const auto& t : juce::StringArray::fromTokens (fieldText[1], ",", ""))
                if (t.trim().isNotEmpty() && ! tags.contains (t.trim(), true))
                    tags.add (t.trim());
            const auto file = preset_sort::destination (presets, saveType, name);
            if (file.existsAsFile() && file != saveReplaceFile)
            {
                saveReplaceFile = file;
                dialogError = "File exists. Press REPLACE to confirm.";
                refresh(); return;
            }
            const auto result = preset_sort::saveAs (presets, savePart, saveType, name, tags, fieldText[2].trim(),
                                                      fieldText[3], file == saveReplaceFile);
            if (result.failed())
            {
                dialogError = result.getErrorMessage();
                return;
            }
            selectedLibraryFile = preset_sort::currentInfo (presets, savePart, saveType).file;
            notify ("Saved \"" + name + "\"");
        }
        closeDialog();
        refreshLibrary();
    }

    void PixelFaceplateView::closeDialog()
    {
        dialog = Dialog::None;
        dialogError.clear();
    }
}
