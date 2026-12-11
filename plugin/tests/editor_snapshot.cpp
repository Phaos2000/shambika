// Modified 2026 by Phaos: changed for Shambika (see the git history for details).

// Development tool: renders every page of the pixel faceplate to PNG at 1x
// and 2x, with a chord playing so the voice LEDs are lit.
//
// Usage: ambika_editor_snapshot <output directory>
// Writes <directory>/<page>-1x.png and <page>-2x.png and prints each path.

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <functional>

#include "HardwarePanelView.h"
#include "MidiSlotMenu.h"
#include "PixelFaceplateView.h"
#include "PluginEditor.h"
#include "PluginParameters.h"
#include "PluginProcessor.h"
#include "parameters.h"
#include "PresetSort.h"

namespace
{
    using Shell = ambika_plugin::AmbikaAudioProcessorEditor;
    using Editor = ambika_plugin::PixelFaceplateView;

    void render (ambika_plugin::AmbikaAudioProcessor& processor, juce::MidiBuffer midi)
    {
        juce::AudioBuffer<float> buffer (2, 512);
        for (int block = 0; block < 10; ++block)
        {
            processor.processBlock (buffer, midi);
            midi.clear();
        }
    }

    void setParameter (ambika_plugin::AmbikaAudioProcessor& processor, const juce::String& id, float value)
    {
        auto* parameter = processor.parameters().getParameter (id);
        if (parameter == nullptr)
        {
            std::printf ("no parameter %s\n", id.toRawUTF8());
            return;
        }
        parameter->setValueNotifyingHost (parameter->convertTo0to1 (value));
    }

    // The edited part's voices on mixed hardware cards. Restore when done.
    struct MixedPartCards
    {
        explicit MixedPartCards (ambika_plugin::AmbikaAudioProcessor& p) : processor (p)
        {
            using namespace ambika_plugin;
            keep (kExtrasMasterId);
            for (int v = 0; v < kNumVoices; ++v)
            {
                keep (voiceCardId (v));
            }
            setParameter (processor, kExtrasMasterId, 1.0f);
            bool first = true;
            for (int v = 0; v < kNumVoices; ++v)
                if (auto* part = processor.parameters().getParameter (voicePartId (v));
                    part != nullptr && juce::roundToInt (part->convertFrom0to1 (part->getValue())) == processor.editedPart() + 1)
                {
                    setParameter (processor, voiceCardId (v), first ? 2.0f : 1.0f);
                    first = false;
                }
        }
        ~MixedPartCards()
        {
            for (const auto& [p, value] : kept)
                p->setValueNotifyingHost (value);
        }
        void keep (const juce::String& id)
        {
            if (auto* p = processor.parameters().getParameter (id))
                kept.push_back ({ p, p->getValue() });
        }
        ambika_plugin::AmbikaAudioProcessor& processor;
        std::vector<std::pair<juce::RangedAudioParameter*, float>> kept;
    };

    int failures = 0;

    void writePng (const juce::Image& image, const juce::File& file)
    {
        file.deleteFile();
        juce::FileOutputStream stream (file);
        if (stream.openedOk() && juce::PNGImageFormat().writeImageToStream (image, stream))
            std::printf ("%s\n", file.getFullPathName().toRawUTF8());
        else
        {
            std::printf ("could not write %s\n", file.getFullPathName().toRawUTF8());
            ++failures;
        }
    }

    void snapshot (Editor& editor, const juce::File& dir, const juce::String& name)
    {
        const auto& canvas = editor.renderCanvas();
        writePng (canvas.toImage (2), dir.getChildFile (name + "-1x.png"));
        writePng (canvas.toImage (3), dir.getChildFile (name + "-1h5x.png"));
        writePng (canvas.toImage (4), dir.getChildFile (name + "-2x.png"));
    }
    // A mouse event at a point of the component, for driving its handlers directly.
    juce::MouseEvent mouseAt (juce::Component& c, juce::Point<int> at, juce::Point<int> down, bool dragged)
    {
        const auto now = juce::Time::getCurrentTime();
        return { juce::Desktop::getInstance().getMainMouseSource(), at.toFloat(), juce::ModifierKeys::leftButtonModifier,
                 juce::MouseInputSource::defaultPressure, juce::MouseInputSource::defaultOrientation,
                 juce::MouseInputSource::defaultRotation, juce::MouseInputSource::defaultTiltX,
                 juce::MouseInputSource::defaultTiltY, &c, &c, now, down.toFloat(), now, 1, dragged };
    }


    // Actual view dispatch on a disposable library. Setup uses the manager;
    // all workflow actions below go through the rendered editor controls.
    void paintView (ambika_plugin::ThemeView& view)
    {
        if (auto* p = dynamic_cast<Editor*> (&view)) p->renderCanvas();
        else if (auto* h = dynamic_cast<ambika_plugin::HardwarePanelView*> (&view)) h->renderImage();
    }

    bool clickLabel (ambika_plugin::ThemeView& view, const juce::String& label)
    {
        using Item = ambika_plugin::LayoutItem;
        paintView (view);
        std::vector<Item> items;
        view.collectLayout (items);
        const Item* best = nullptr;
        for (const auto& i : items)
            if (i.id.equalsIgnoreCase (label) && ! i.box.isEmpty()
                && (i.kind == Item::button || i.kind == Item::cell || i.kind == Item::text || i.kind == Item::popupEntry))
                if (best == nullptr || i.layer > best->layer
                    || (i.layer == best->layer && i.kind == Item::button && best->kind != Item::button))
                    best = &i;
        if (best == nullptr)
        {
            std::printf ("FAIL: no rendered control %s\n", label.toRawUTF8());
            ++failures;
            return false;
        }
        const auto at = best->box.getCentre();
        view.mouseDown (mouseAt (view, at, at, false));
        view.mouseUp (mouseAt (view, at, at, false));
        paintView (view);
        return true;
    }

    void keyView (ambika_plugin::ThemeView& view, int key)
    {
        view.keyPressed (juce::KeyPress (key));
        paintView (view);
    }

    void typeView (ambika_plugin::ThemeView& view, const juce::String& text)
    {
        for (int i = 0; i < text.length(); ++i)
            view.keyPressed (juce::KeyPress ((int) text[i], juce::ModifierKeys(), text[i]));
        paintView (view);
    }

    void libraryPage (ambika_plugin::ThemeView& view)
    {
        if (auto* pixel = dynamic_cast<Editor*> (&view))
        {
            pixel->setZoom (2, false); pixel->showPage (3);
        }
        else if (auto* panel = dynamic_cast<ambika_plugin::HardwarePanelView*> (&view))
        {
            panel->setSizeQuarters (4, false); panel->showPage (3, 0);
        }
        paintView (view);
    }

    bool fixtureIsolation (ambika_plugin::AmbikaAudioProcessor& p, const juce::File& root, const juce::File& settings)
    {
        using namespace ambika_plugin;
        const auto temp = juce::File::getSpecialLocation (juce::File::tempDirectory);
        const auto folder = p.presets().getDirectory();
        const bool safe = root.isDirectory() && root.isAChildOf (temp) && ! root.isSymbolicLink()
            && (folder == root || folder.isAChildOf (root))
            && AmbikaAudioProcessor::userSettingsFile() == settings && settings.isAChildOf (temp)
            && settings != AmbikaAudioProcessor::defaultUserSettingsFile()
            && PresetManager::documentsFolder().isAChildOf (temp)
            && PresetManager::documentsFolder() != juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
            && ! PresetManager::documentsFolder().isSymbolicLink();
        std::printf ("ISOLATION %s settings=%s library=%s documents=%s\n", safe ? "PASS" : "FAIL",
                     settings.getFullPathName().toRawUTF8(), folder.getFullPathName().toRawUTF8(),
                     PresetManager::documentsFolder().getFullPathName().toRawUTF8());
        return safe;
    }

    void libraryContrast (ambika_plugin::AmbikaAudioProcessor& processor, Shell& shell, const juce::File& dir,
                          const juce::File& importFile, bool baseline)
    {
        using namespace ambika_plugin;
        auto& manager = processor.presets();
        auto check = [] (bool ok, const char* what)
        {
            std::printf ("%s: %s\n", ok ? "PASS" : "FAIL", what);
            if (! ok) ++failures;
        };
        processor.setPresetSortOrder (0);
        const auto all = manager.scan();
        juce::File factory;
        for (const auto& i : all)
            if (i.factory && i.objectType == StorageObjectType::Program) { factory = i.file; break; }
        check (factory != juce::File(), "embedded factory PROGRAM available");
        check (manager.save (0, "000 PRIMARY LONG NAME", { "Fixture" }, "A Very Long Fixture Vendor Name", {}, false).wasOk(), "seed user PROGRAM");
        const auto user = manager.presetFile (0);
        check (manager.assignMidiSlot (user, 0, 42).wasOk(), "seed MIDI-addressed PROGRAM");
        const auto slot = manager.midiBankFile (0, 42);
        juce::StringArray errors;
        check (importFile.existsAsFile() && manager.importToLibrary ({ importFile }, errors, false) == 1 && errors.isEmpty(),
               "seed imported object");
        juce::File imported;
        for (const auto& i : manager.scan())
            if (i.imported && ! i.factory) { imported = i.file; break; }
        if (imported != juce::File())
        {
            juce::File renamed;
            const juce::String author ("Imported Fixture Vendor");
            check (manager.rename (imported, "000 IMPORTED", &renamed, nullptr, &author).wasOk(), "seed imported metadata");
            if (renamed != juce::File()) imported = renamed;
        }
        for (const auto& [name, file] : { std::pair { "factory-loaded", factory }, std::pair { "user-loaded", user },
                                         std::pair { "imported-loaded", imported }, std::pair { "midi-loaded", slot } })
        {
            if (file == juce::File()) { ++failures; continue; }
            check (manager.load (0, file).wasOk(), "fixture load");
            shell.switchTheme (themes::pixel, false);
            shell.switchTheme (themes::hardware, false);
            auto* panel = dynamic_cast<HardwarePanelView*> (shell.view());
            if (panel == nullptr) { ++failures; return; }
            panel->showPage (3, 0);
            for (int q : { 3, 4, 6, 8 })
            {
                panel->setSizeQuarters (q, false);
                const auto image = panel->renderImage();
                writePng (image, dir.getChildFile (juce::String (name) + "-q" + juce::String (q) + ".png"));
                if (! baseline && q != 3)
                {
                    int primary = 0, secondary = 0;
                    for (int y = 0; y < image.getHeight(); ++y)
                        for (int x = 0; x < image.getWidth(); ++x)
                        {
                            const auto ink = image.getPixelAt (x, y).getARGB();
                            primary += ink == 0xfff6f6f2;
                            secondary += ink == 0xffb8bbc0;
                        }
                    check (primary > 0 && secondary > 0, "actual primary and secondary ink present");
                    std::vector<LayoutItem> items;
                    panel->collectLayout (items);
                    for (const auto& item : items)
                        if (item.kind == LayoutItem::text && item.group == "cell-text" && ! item.content.isEmpty())
                            check (item.box.contains (item.content), "library cell ink contained");
                }
            }
            // Selected and loaded are distinct. A keyboard selection moves
            // without loading; the file identity remains unchanged.
            panel->setSizeQuarters (4, false);
            const auto before = manager.presetFile (0);
            keyView (*panel, juce::KeyPress::downKey);
            check (manager.presetFile (0) == before, "selection does not load");
            writePng (panel->renderImage(), dir.getChildFile (juce::String (name) + "-selected-other-q4.png"));
            auto* cutoff = processor.parameters().getParameter (partParameterId (0, "filter_cutoff"));
            if (cutoff != nullptr) cutoff->setValueNotifyingHost (cutoff->getValue() < 0.5f ? 0.9f : 0.1f);
            writePng (panel->renderImage(), dir.getChildFile (juce::String (name) + "-modified-q4.png"));
        }
    }


    // The panel as a screen at each host pixel scale shows it: the shell
    // snapshotted at the device scale, so JUCE applies the same transforms as
    // the peer. "legacy" is a build without host compensation (scale 1 in the
    // view, 1.5 on the device), the case reported from a 150% laptop.
    void panelDpiShots (Shell& shell, const juce::File& dir)
    {
        using namespace ambika_plugin;
        shell.switchTheme (themes::hardware, false);
        auto* h = dynamic_cast<HardwarePanelView*> (shell.view());
        h->showPage (0, 0);
        struct Shot { const char* name; float viewScale, deviceScale; int quarters; };
        const Shot shots[] = { { "scale100", 1.0f, 1.0f, 4 }, { "scale125", 1.25f, 1.25f, 4 }, { "scale150", 1.5f, 1.5f, 4 },
                               { "scale175", 1.75f, 1.75f, 4 }, { "legacy150", 1.0f, 1.5f, 4 }, { "legacy125", 1.0f, 1.25f, 4 },
                               { "scale125-size2x", 1.25f, 1.25f, 8 } };
        for (const auto& s : shots)
        {
            h->setHostPixelScale (s.viewScale);
            h->setSizeQuarters (s.quarters, false);
            writePng (shell.createComponentSnapshot (shell.getLocalBounds(), true, s.deviceScale),
                      dir.getChildFile (juce::String ("panel-") + s.name + ".png"));
        }
        // A pop-up list over the panel's labels: those labels stay hidden.
        h->setHostPixelScale (1.25f);
        h->setSizeQuarters (4, false);
        h->openListFor ("osc1_shape");
        writePng (shell.createComponentSnapshot (shell.getLocalBounds(), true, 1.25f), dir.getChildFile ("panel-scale125-list.png"));
        h->openListFor ({});
        h->setHostPixelScale (1.0f);
        h->setSizeQuarters (4, false);
    }

    void dpiMapping (ambika_plugin::AmbikaAudioProcessor& processor, Shell& shell)
    {
        using namespace ambika_plugin;
        auto check = [] (bool ok, const juce::String& what)
        {
            std::printf ("%s: %s\n", ok ? "PASS" : "FAIL", what.toRawUTF8());
            if (! ok) ++failures;
        };
        const float scales[] = { 1.0f, 1.25f, 1.5f, 1.75f, 2.0f };
        const int zooms[] = { 2, 3, 4, 6 };
        const int expected[5][4] = { {2,3,4,6}, {2,4,6,8}, {3,5,6,9}, {4,6,8,10}, {4,6,8,12} };
        shell.switchTheme (themes::pixel, false);
        auto* p = dynamic_cast<Editor*> (shell.view());
        for (int i = 0; i < 5; ++i)
        {
            p->setHostPixelScale (scales[i]);
            for (int j = 0; j < 4; ++j)
            {
                p->setZoom (zooms[j]);
                const int h = expected[i][j];
                const juce::Point<int> raster (Editor::canvasWidth * h / 2, Editor::canvasHeight * h / 2);
                const juce::Point<int> logical ((int) std::ceil (raster.x / scales[i]), (int) std::ceil (raster.y / scales[i]));
                check (p->rasterSize() == raster && p->getWidth() == raster.x && p->getHeight() == raster.y
                       && p->preferredSize() == logical && shell.getWidth() == logical.x && shell.getHeight() == logical.y
                       && processor.editorZoomHalves() == zooms[j],
                       "Pixel scale " + juce::String (scales[i]) + " zoom " + juce::String (zooms[j] / 2.0f));
            }
        }
        p->setHostPixelScale (1.25f);
        p->setZoom (6);
        p->sizeFits = [] (juce::Point<int> size) { return size.x <= Editor::canvasWidth; };
        p->fitToScreen();
        check (processor.editorZoomHalves() == 6 && p->preferredSize().x <= Editor::canvasWidth, "temporary screen fit preserves requested zoom");
        p->sizeFits = [] (juce::Point<int>) { return true; };
        p->fitToScreen();
        check (p->rasterSize().x == Editor::canvasWidth * 4, "larger screen restores requested zoom");
        shell.switchTheme (themes::hardware, false);
        auto* h = dynamic_cast<HardwarePanelView*> (shell.view());
        h->setSizeQuarters (4);
        for (float scale : scales)
        {
            h->setHostPixelScale (scale);
            const auto logical = h->preferredSize();
            const auto raster = h->rasterSize();
            check (logical == juce::Point<int> (1008,648) && shell.getWidth() == logical.x && shell.getHeight() == logical.y
                   && raster == (scale == 1.5f ? juce::Point<int> (1512,972) : scale == 2.0f ? juce::Point<int> (2016,1296) : logical), "Panel scale " + juce::String (scale));
        }
        for (int halves : { 2, 3, 4, 5, 6, 8, 9, 10, 12 })
        {
            pixel::Canvas c (32, 20);
            c.fill (0,0,32,20,pixel::D1);
            c.fill (1,2,17,11,pixel::VON);
            auto incremental = c.toImage (halves);
            c.fill (3,5,9,7,pixel::GOLD);
            c.toImage (incremental, halves, juce::Rectangle<int> (3,5,9,7));
            auto full = c.toImage (halves);
            bool equal = incremental.getBounds() == full.getBounds();
            for (int y = 0; y < full.getHeight() && equal; ++y)
                for (int x = 0; x < full.getWidth() && equal; ++x)
                    equal = incremental.getPixelAt (x,y) == full.getPixelAt (x,y);
            check (equal, "full/incremental nearest raster halves " + juce::String (halves));
        }
        processor.setEditorZoomHalves (3);
        shell.switchTheme (themes::pixel, false);
        check (shell.view()->rasterSize().x == Editor::canvasWidth * 3 / 2, "theme switch restores ordinary Pixel 1.5x");
        ambika_plugin::AmbikaAudioProcessor second;
        check (second.editorZoomHalves() == 3 && second.theme() == themes::pixel, "new processor loads saved theme and zoom");
        std::printf ("DPI mapping synthetic only: %d failures\n", failures);
    }


    void dpiCoordinatesAndLifecycle (ambika_plugin::AmbikaAudioProcessor& processor, Shell& shell)
    {
        using namespace ambika_plugin;
        auto check = [] (bool ok, const juce::String& what)
        {
            std::printf ("%s: %s\n", ok ? "PASS" : "FAIL", what.toRawUTF8());
            if (! ok) ++failures;
        };
        const float scales[] = { 1.0f, 1.25f, 1.5f, 1.75f, 2.0f };
        auto verifyCoordinates = [&] (ThemeView& view, const juce::String& label)
        {
            const auto raster = view.rasterSize();
            const auto logical = view.preferredSize();
            shell.setSize (logical.x, logical.y);
            check (view.getBounds().getWidth() == raster.x && view.getBounds().getHeight() == raster.y
                   && shell.getWidth() == logical.x && shell.getHeight() == logical.y,
                   label + " logical/raster bounds");
            float transformedX = (float) raster.x, transformedY = (float) raster.y;
            view.getTransform().transformPoint (transformedX, transformedY);
            check (std::abs (transformedX - logical.x) <= 1.0f && std::abs (transformedY - logical.y) <= 1.0f,
                   label + " affine extent");
            const juce::Point<int> points[] { {0,0}, {1,1}, {raster.x / 2, raster.y / 2},
                                               {juce::jmax (0, raster.x - 1), juce::jmax (0, raster.y - 1)} };
            for (const auto point : points)
            {
                const auto parent = shell.getLocalPoint (&view, point);
                const auto back = view.getLocalPoint (&shell, parent);
                float expectedX = (float) point.x, expectedY = (float) point.y;
                view.getTransform().transformPoint (expectedX, expectedY);
                check (std::abs (back.x - point.x) <= 2 && std::abs (back.y - point.y) <= 2
                       && std::abs (parent.x - expectedX) <= 1.0f && std::abs (parent.y - expectedY) <= 1.0f,
                       label + " local/host coordinate round-trip");
            }
            const juce::Rectangle<int> dirty (raster.x / 4, raster.y / 4, juce::jmax (1, raster.x / 5), juce::jmax (1, raster.y / 6));
            const auto mappedDirty = shell.getLocalArea (&view, dirty);
            const auto dirtyA = shell.getLocalPoint (&view, dirty.getTopLeft());
            const auto dirtyB = shell.getLocalPoint (&view, dirty.getBottomRight());
            const auto expectedDirty = juce::Rectangle<int>::leftTopRightBottom (dirtyA.x, dirtyA.y, dirtyB.x, dirtyB.y);
            check (std::abs (mappedDirty.getX() - expectedDirty.getX()) <= 1 && std::abs (mappedDirty.getY() - expectedDirty.getY()) <= 1
                   && std::abs (mappedDirty.getWidth() - expectedDirty.getWidth()) <= 1 && std::abs (mappedDirty.getHeight() - expectedDirty.getHeight()) <= 1
                   && shell.getLocalBounds().expanded (1).contains (mappedDirty),
                   label + " dirty rectangle transform");
            std::vector<LayoutItem> items;
            paintView (view);
            view.collectLayout (items);
            int hitBoxes = 0, coordinateDetails = 0;
            for (const auto& item : items)
                if (! item.box.isEmpty() && (item.kind == LayoutItem::knob || item.kind == LayoutItem::button
                    || item.kind == LayoutItem::cell || item.kind == LayoutItem::listCell || item.kind == LayoutItem::bar
                    || item.kind == LayoutItem::popup || item.kind == LayoutItem::popupEntry))
                {
                    const auto parent = shell.getLocalPoint (&view, item.box.getCentre());
                    const auto back = view.getLocalPoint (&shell, parent);
                                        if (std::abs (back.x - item.box.getCentreX()) > 2 || std::abs (back.y - item.box.getCentreY()) > 2
                        || ! shell.getLocalBounds().expanded (1).contains (parent))
                    {
                        if (coordinateDetails++ < 5)
                            std::printf ("COORD %s id=%s group=%s kind=%d box=%d,%d,%d,%d parent=%d,%d back=%d,%d shell=%d,%d view=%d,%d\n",
                                label.toRawUTF8(), item.id.toRawUTF8(), item.group.toRawUTF8(), (int) item.kind,
                                item.box.getX(), item.box.getY(), item.box.getWidth(), item.box.getHeight(), parent.x, parent.y,
                                back.x, back.y, shell.getWidth(), shell.getHeight(), raster.x, raster.y);
                        check (false, label + " hit/overlay/accessibility coordinate mapping");
                    }
                    ++hitBoxes;
                }
            check (hitBoxes > 0, label + " hit/overlay inventory");
            for (int i = 0; i < view.getNumChildComponents(); ++i)
            {
                auto* child = view.getChildComponent (i);
                if (child == nullptr) continue;
                const auto childArea = shell.getLocalArea (&view, child->getBounds());
                check (! childArea.isEmpty() && shell.getLocalBounds().contains (childArea.expanded (1)),
                       label + " accessibility child bounds");
            }
        };

        shell.switchTheme (themes::pixel, false);
        auto* pixel = dynamic_cast<Editor*> (shell.view());
        if (pixel == nullptr) { check (false, "Pixel view exists"); return; }
        for (float scale : scales)
            for (int zoom : { 2, 3, 4, 6 })
            {
                pixel->setHostPixelScale (scale);
                pixel->setZoom (zoom, false);
                verifyCoordinates (*pixel, "Pixel " + juce::String (scale) + " / " + juce::String (zoom));
            }
        // Exercise a real selector after a scale change: the click is in raster
        // coordinates, while the popup anchor and dirty region are host logical.
        pixel->setHostPixelScale (1.75f);
        pixel->setZoom (3, false);
        pixel->showPage (0);
        paintView (*pixel);
        std::vector<LayoutItem> items;
        pixel->collectLayout (items);
        auto opener = std::find_if (items.begin(), items.end(), [] (const LayoutItem& i)
        { return i.kind == LayoutItem::listCell && i.id.endsWith ("osc1_waveform"); });
        if (opener == items.end()) check (false, "Pixel scaled selector hit target");
        else
        {
            const auto at = opener->box.getCentre();
            pixel->mouseDown (mouseAt (*pixel, at, at, false));
            pixel->mouseUp (mouseAt (*pixel, at, at, false));
            items.clear(); pixel->collectLayout (items);
            const auto popup = std::find_if (items.begin(), items.end(), [] (const LayoutItem& i)
            { return i.kind == LayoutItem::popup; });
            check (! pixel->debugState().contains ("list=none") && popup != items.end()
                   && ! popup->anchor.isEmpty(), "Pixel scaled hit opens anchored popup");
            if (popup != items.end())
            {
                const auto a = shell.getLocalPoint (pixel, popup->anchor.getCentre());
                const auto tl = shell.getLocalPoint (pixel, popup->box.getTopLeft());
                const auto br = shell.getLocalPoint (pixel, popup->box.getBottomRight());
                const auto logicalPopup = juce::Rectangle<int>::leftTopRightBottom (tl.x, tl.y, br.x, br.y);
                check (shell.getLocalBounds().contains (a) && shell.getLocalBounds().contains (logicalPopup),
                       "Pixel scaled popup anchor and bounds map into host coordinates");
            }
            pixel->keyPressed (juce::KeyPress (juce::KeyPress::escapeKey));
            check (pixel->debugState().contains ("list=none"),
                   "Pixel scaled popup dismissal");
        }

        shell.switchTheme (themes::hardware, false);
        auto* panel = dynamic_cast<HardwarePanelView*> (shell.view());
        if (panel == nullptr) { check (false, "Panel view exists"); return; }
        const int expectedPanelRaster[5][4] = { {3,4,6,8}, {4,4,8,8}, {4,6,8,8}, {3,4,6,8}, {6,8,6,8} };
        int panelScaleIndex = 0;
        for (float scale : scales)
        {
            int panelZoomIndex = 0;
            for (int zoom : { 3, 4, 6, 8 })
            {
                panel->setHostPixelScale (scale);
                panel->setSizeQuarters (zoom, false);
                const int compensatedQuarters = dpi::panelRasterQuarters (zoom, scale);
                const int rasterQuarters = compensatedQuarters > 0 ? compensatedQuarters : zoom;
                const auto expectedRaster = HardwarePanelView::sizeAt (rasterQuarters);
                const auto expectedLogical = compensatedQuarters > 0
                    ? juce::Point<int> (dpi::logicalPixels (expectedRaster.x, scale), dpi::logicalPixels (expectedRaster.y, scale))
                    : HardwarePanelView::sizeAt (zoom);
                check (rasterQuarters == expectedPanelRaster[panelScaleIndex][panelZoomIndex],
                       "Panel independent nearest-raster decision " + juce::String (scale) + " / " + juce::String (zoom));
                check (panel->sizeQuarters() == zoom && panel->rasterSize() == expectedRaster
                       && panel->preferredSize() == expectedLogical,
                       "Panel integer physical raster policy " + juce::String (scale) + " / " + juce::String (zoom));
                verifyCoordinates (*panel, "Panel " + juce::String (scale) + " / " + juce::String (zoom));
                ++panelZoomIndex;
            }
            ++panelScaleIndex;
        }
        panel->setHostPixelScale (1.0f);
        panel->setSizeQuarters (8, true);
        panel->sizeFits = [] (juce::Point<int> size) { return size.x <= 1008 && size.y <= 648; };
        panel->fitToScreen();
        check (panel->sizeQuarters() == 4 && processor.hardwareZoomQuarters() == 8,
               "Panel screen-fit fallback preserves requested zoom preference");
        panel->sizeFits = [] (juce::Point<int>) { return true; };
        panel->fitToScreen();
        check (panel->sizeQuarters() == 8 && processor.hardwareZoomQuarters() == 8,
               "Panel screen-fit restores requested zoom when space returns");
        panel->setHostPixelScale (1.25f);
        panel->setSizeQuarters (4, false);
        panel->showPage (0, 0);
        paintView (*panel);
        items.clear(); panel->collectLayout (items);
        opener = std::find_if (items.begin(), items.end(), [] (const LayoutItem& i)
        { return i.kind == LayoutItem::listCell && i.id.contains ("osc1_shape"); });
        if (opener == items.end()) check (false, "Panel scaled selector hit target");
        else
        {
            const auto at = opener->box.getCentre();
            panel->mouseDown (mouseAt (*panel, at, at, false));
            panel->mouseUp (mouseAt (*panel, at, at, false));
            items.clear(); panel->collectLayout (items);
            const auto popup = std::find_if (items.begin(), items.end(), [] (const LayoutItem& i)
            { return i.kind == LayoutItem::popup; });
            check (panel->listOpen() && popup != items.end() && ! popup->anchor.isEmpty(),
                   "Panel scaled hit opens anchored popup");
            if (popup != items.end())
            {
                const auto a = shell.getLocalPoint (panel, popup->anchor.getCentre());
                const auto tl = shell.getLocalPoint (panel, popup->box.getTopLeft());
                const auto br = shell.getLocalPoint (panel, popup->box.getBottomRight());
                const auto logicalPopup = juce::Rectangle<int>::leftTopRightBottom (tl.x, tl.y, br.x, br.y);
                check (shell.getLocalBounds().contains (a) && shell.getLocalBounds().contains (logicalPopup),
                       "Panel scaled popup anchor and bounds map into host coordinates");
            }
            panel->keyPressed (juce::KeyPress (juce::KeyPress::escapeKey));
            check (! panel->listOpen(), "Panel scaled popup dismissal");
        }

        // A new editor object reattaches the current theme and zoom preferences.
        processor.setTheme (themes::pixel);
        processor.setEditorZoomHalves (3);
        processor.setHardwareZoomQuarters (6);
        {
            Shell recreated (processor);
            check (recreated.view() != nullptr && recreated.view()->themeId() == themes::pixel,
                   "recreated editor restores selected theme");
            recreated.view()->setHostPixelScale (1.5f);
            recreated.setSize (recreated.view()->preferredSize().x, recreated.view()->preferredSize().y);
            check (recreated.view()->rasterSize().x == Editor::canvasWidth * 5 / 2
                   && recreated.view()->preferredSize().x == (int) std::ceil ((Editor::canvasWidth * 5 / 2) / 1.5f),
                   "recreated editor restores requested zoom with effective host scale");
            processor.setHardwareZoomQuarters (4);
            recreated.switchTheme (themes::hardware, false);
            recreated.view()->setHostPixelScale (1.5f);
            recreated.setSize (recreated.view()->preferredSize().x, recreated.view()->preferredSize().y);
            check (recreated.view()->themeId() == themes::hardware
                   && recreated.view()->rasterSize() == juce::Point<int> (1512, 972)
                   && recreated.view()->preferredSize() == juce::Point<int> (1008, 648),
                   "recreated Panel retains native 1.5x raster path");
        }
        processor.setHardwareZoomQuarters (6);
        check (processor.theme() == themes::hardware && processor.editorZoomHalves() == 3
               && processor.hardwareZoomQuarters() == 6, "editor destruction preserves zoom and theme preferences");
        std::printf ("DPI coordinate/lifecycle synthetic checks complete: %d failures\n", failures);
    }


    void storageImportSearchSort (ambika_plugin::AmbikaAudioProcessor& processor, Shell& shell,
                                  const juce::File& root, const juce::File& settings, const juce::File& patchInput)
    {
        using namespace ambika_plugin;
        using namespace ambika_plugin::ambika_format;
        auto check = [] (bool ok, const juce::String& what)
        {
            std::printf ("%s: %s\n", ok ? "PASS" : "FAIL", what.toRawUTF8());
            if (! ok) ++failures;
            return ok;
        };
        auto& manager = processor.presets();
        manager.setUseTrash (false);
        juce::String patchError;
        Bundle parsedPatch;
        if (patchInput == juce::File() || parseFile (patchInput, parsedPatch).failed()
            || parsedPatch.objects.size() != 1 || parsedPatch.objects[0].type != kPatch)
        {
            check (false, "valid standalone PATCH source fixture");
            return;
        }
        const auto patch = parsedPatch.objects[0].data;
        const std::vector<uint8_t> part (kPartSize, 0);
        const std::vector<uint8_t> sequence (kSequenceSize, 0);
        const std::vector<uint8_t> multi (kMultiSize, 0);
        const auto sourceDir = root.getChildFile ("typed-import-source");
        if (sourceDir.createDirectory().failed()) { check (false, "typed import source directory"); return; }
        auto riffObject = [] (juce::MemoryOutputStream& out, int type, int alias, const std::vector<uint8_t>& data)
        {
            out.write ("obj ", 4);
            out.writeInt ((int) data.size() + 4);
            out.writeByte ((char) (type + 1));
            out.writeByte ((char) alias);
            out.writeShort (0);
            out.write (data.data(), data.size());
        };
        auto writeRiff = [&] (const juce::String& name, const juce::File& file,
                              const std::function<void (juce::MemoryOutputStream&)>& objects)
        {
            juce::MemoryOutputStream body;
            body.write ("MBKS", 4);
            body.write ("name", 4);
            body.writeInt (16);
            char nameBytes[16];
            std::memset (nameBytes, ' ', sizeof (nameBytes));
            const auto utf8 = name.toRawUTF8();
            const auto copyBytes = std::min<size_t> (sizeof (nameBytes), (size_t) name.getNumBytesAsUTF8());
            std::memcpy (nameBytes, utf8, copyBytes);
            body.write (nameBytes, sizeof (nameBytes));
            objects (body);
            juce::MemoryOutputStream riff;
            riff.write ("RIFF", 4);
            riff.writeInt ((int) body.getDataSize());
            riff.write (body.getData(), body.getDataSize());
            return file.replaceWithData (riff.getData(), riff.getDataSize());
        };
        const auto seqFile = sourceDir.getChildFile ("GUI IMPORT SEQUENCE.SEQ");
        const auto programFile = sourceDir.getChildFile ("GUI IMPORT PROGRAM.PRO");
        const auto multiFile = sourceDir.getChildFile ("GUI IMPORT MULTI.MUL");
        const auto incompleteMulti = sourceDir.getChildFile ("GUI IMPORT INCOMPLETE.MUL");
        check (writeRiff ("GUI IMPORT SEQUENCE", seqFile, [&] (juce::MemoryOutputStream& out)
        { riffObject (out, kSequence, 0, sequence); }), "build complete SEQUENCE source");
        check (writeRiff ("GUI IMPORT PROGRAM", programFile, [&] (juce::MemoryOutputStream& out)
        { riffObject (out, kPatch, 0, patch); riffObject (out, kPart, 0, part); }), "build complete PROGRAM source");
        check (writeRiff ("GUI IMPORT MULTI", multiFile, [&] (juce::MemoryOutputStream& out)
        {
            riffObject (out, kMulti, 0, multi);
            for (int p = 1; p <= kNumParts; ++p)
            { riffObject (out, kPatch, p, patch); riffObject (out, kPart, p, part); }
        }), "build complete MULTI source");
        check (writeRiff ("GUI IMPORT INCOMPLETE", incompleteMulti, [&] (juce::MemoryOutputStream& out)
        { riffObject (out, kMulti, 0, multi); riffObject (out, kPatch, 1, patch); riffObject (out, kPart, 1, part); }),
              "build deliberately incomplete MULTI negative control");

        for (const auto& theme : { themes::pixel, themes::hardware })
        {
            const bool isPixel = theme == themes::pixel;
            const auto library = root.getChildFile (juce::String (theme) + "-import-search-sort");
            if (library.createDirectory().failed()) { check (false, "isolated import/search library"); continue; }
            processor.setPresetFolder (library);
            if (! fixtureIsolation (processor, root, settings)) { check (false, "import/search isolation guard"); continue; }
            processor.setEditedPart (0);
            processor.setPresetSortOrder ((int) preset_sort::Order::NameAZ);
            check (manager.save (0, "ZZZ GUI SORT ZULU", { "OTHER" }, "Zulu Author", {}, false).wasOk(), "seed Zulu search/sort program");
            check (manager.save (0, "AAA GUI SORT ALPHA", { "SEARCHTAG" }, "SEARCHAUTHOR", {}, false).wasOk(), "seed searchable program");
            check (manager.save (0, "MMM GUI SORT MIKE", { "OTHER" }, "Mike Author", {}, false).wasOk(), "seed Mike search/sort program");
            const auto identityBefore = manager.presetFile (0);
            setParameter (processor, partParameterId (0, "filter_cutoff"), 77);
            const bool dirtyBefore = manager.isModified (0);
            std::vector<float> valuesBefore;
            for (auto* p : processor.getParameters()) valuesBefore.push_back (p->getValue());
            shell.switchTheme (isPixel ? themes::hardware : themes::pixel, false);
            shell.switchTheme (theme, false);
            auto* view = shell.view();
            libraryPage (*view);
            auto requestImport = [&] (const juce::Array<juce::File>& files, bool changeContext)
            {
                ChooserCompletion pending;
                TestChooserKind kind = TestChooserKind::folder;
                testChooserResult = [&] (TestChooserKind k, ChooserCompletion cb) { kind = k; pending = std::move (cb); };
                processor.setImportsYam (false);
                const bool clicked = clickLabel (*view, isPixel ? "TO LIBRARY" : "IMPORT");
                check (clicked && pending && kind == TestChooserKind::import, "GUI import dispatch requests injected source chooser");
                if (changeContext) processor.setImportsYam (true);
                if (pending)
                {
                    auto callback = std::move (pending);
                    callback (files);
                    paintView (*view);
                }
                testChooserResult = {};
            };
            juce::Array<juce::File> validFiles;
            validFiles.add (patchInput);
            validFiles.add (seqFile);
            validFiles.add (programFile);
            validFiles.add (multiFile);
            validFiles.add (programFile); // deliberate duplicate import
            requestImport (validFiles, true);
            auto imported = std::vector<PresetInfo>();
            for (const auto& info : manager.scan())
                if (info.imported) imported.push_back (info);
            int patches = 0, sequences = 0, programs = 0, multis = 0, wrongYam = 0;
            for (const auto& info : imported)
            {
                if (info.objectType == StorageObjectType::Patch) ++patches;
                if (info.objectType == StorageObjectType::Sequence) ++sequences;
                if (info.objectType == StorageObjectType::Program) ++programs;
                if (info.objectType == StorageObjectType::Multi) ++multis;
                const auto json = juce::JSON::parse (info.file.loadFileAsString());
                if ((bool) json.getProperty ("yamHardware", true) == false) ++wrongYam;
            }
            check (patches == 1 && sequences == 1 && programs == 2 && multis == 1 && imported.size() == 5,
                   "GUI import preserves all four typed objects and duplicate import creates a second PROGRAM");
            check (wrongYam == 5, "GUI import preserves STOCK context captured before asynchronous chooser completion");
            const auto programCopies = library.getChildFile ("Imported").findChildFiles (juce::File::findFiles, false, "*.eurekapreset");
            check (programCopies.size() == 2 && programCopies[0] != programCopies[1],
                   "duplicate import uses a collision-safe distinct identity");

            // An incomplete MULTI and a native Eureka preset are wrong-type
            // inputs for this hardware import workflow. They must not mutate
            // the library, parameters, current identity or dirty baseline.
            const auto nativeCurrent = manager.presetFile (0);
            juce::Array<juce::File> invalidFiles;
            invalidFiles.add (incompleteMulti);
            invalidFiles.add (nativeCurrent);
            const auto importedCountBefore = (int) imported.size();
            requestImport (invalidFiles, false);
            int importedCountAfter = 0;
            for (const auto& info : manager.scan()) if (info.imported) ++importedCountAfter;
            std::vector<float> valuesAfter;
            for (auto* p : processor.getParameters()) valuesAfter.push_back (p->getValue());
            check (importedCountAfter == importedCountBefore && valuesAfter == valuesBefore
                   && manager.presetFile (0) == identityBefore && manager.isModified (0) == dirtyBefore,
                   "wrong-type import negative controls preserve library, parameters, identity and dirty state");

            // Search is a GUI action: Pixel accepts text on the library page;
            // Panel requires focusing its dedicated search field.
            libraryPage (*view);
            if (! isPixel)
            {
                const juce::Point<int> searchAt (143, 391); // 1x Panel search field
                view->mouseDown (mouseAt (*view, searchAt, searchAt, false));
                view->mouseUp (mouseAt (*view, searchAt, searchAt, false));
            }
            typeView (*view, "SEARCHTAG");
            auto debug = view->debugState();
            check (debug.contains ("search=SEARCHTAG") && debug.contains ("rows=1"),
                   "GUI search matches a tag and filters to exactly one row");
            if (isPixel) { keyView (*view, juce::KeyPress::escapeKey); keyView (*view, juce::KeyPress::escapeKey); }
            else
                for (int i = 0; i < 10; ++i) keyView (*view, juce::KeyPress::backspaceKey);
            if (! isPixel) typeView (*view, "SEARCHAUTHOR");
            else typeView (*view, "SEARCHAUTHOR");
            debug = view->debugState();
            check (debug.contains ("search=SEARCHAUTHOR") && debug.contains ("rows=1"),
                   "GUI search matches author metadata");
            if (isPixel) { keyView (*view, juce::KeyPress::escapeKey); keyView (*view, juce::KeyPress::escapeKey); }
            else
            {
                for (int i = 0; i < 12; ++i) keyView (*view, juce::KeyPress::backspaceKey);
                keyView (*view, juce::KeyPress::returnKey);
            }
            debug = view->debugState();
            const int rowsAt = debug.indexOf ("rows=");
            const int rowCount = rowsAt >= 0 ? debug.substring (rowsAt + 5).upToFirstOccurrenceOf (";", false, false).getIntValue() : -1;
            check (rowCount > 3,
                   "clearing GUI search restores the full library");

            // Sort headers dispatch through the real view and update the
            // persisted six-order preference without loading another preset.
            const auto clickSort = [&] (bool author)
            {
                const juce::Point<int> at = isPixel
                    ? juce::Point<int> (author ? 190 : 65, 174)
                    : juce::Point<int> (author ? 531 : 379, 152);
                view->mouseDown (mouseAt (*view, at, at, false));
                view->mouseUp (mouseAt (*view, at, at, false));
                paintView (*view);
            };
            processor.setPresetSortOrder ((int) preset_sort::Order::NameAZ);
            const auto expectedNameZA = preset_sort::headerClick (preset_sort::Order::NameAZ, preset_sort::Column::Name);
            clickSort (false);
            check (processor.presetSortOrder() == (int) expectedNameZA
                   && view->debugState().contains (preset_sort::longLabel (expectedNameZA)),
                   "GUI preset header toggles name sort to Z-A");
            std::vector<PresetInfo> sorted = manager.scan();
            preset_sort::sortPresets (sorted, expectedNameZA);
            juce::StringArray fixtureOrder;
            for (const auto& info : sorted) if (info.name.contains ("GUI SORT")) fixtureOrder.add (info.name);
            check (fixtureOrder.size() == 3 && fixtureOrder[0] == "ZZZ GUI SORT ZULU"
                   && fixtureOrder[1] == "MMM GUI SORT MIKE" && fixtureOrder[2] == "AAA GUI SORT ALPHA",
                   "independent expected-value table confirms Z-A row order");
            clickSort (false);
            check (processor.presetSortOrder() == (int) preset_sort::Order::NameAZ,
                   "GUI preset header toggles name sort back to A-Z");
            clickSort (true);
            check (processor.presetSortOrder() == (int) preset_sort::Order::AuthorAZ,
                   "GUI author header selects author A-Z");
            check (manager.presetFile (0) == identityBefore && manager.isModified (0) == dirtyBefore
                   && valuesAfter == valuesBefore,
                   "search/sort retains loaded identity, parameter values and dirty state");

            testChooserResult = {};
            processor.setPresetFolder (root);
        }
        std::printf ("Storage import/search/sort GUI checks complete: %d failures\n", failures);
    }

    bool clickFolderChoose (ambika_plugin::ThemeView& view, bool pixel)
    {
        using Item = ambika_plugin::LayoutItem;
        view.showOptions(); paintView (view);
        std::vector<Item> items; view.collectLayout (items);
        const Item* best = nullptr;
        for (const auto& item : items)
            if (item.kind == Item::button
                && (pixel ? item.id.equalsIgnoreCase ("CHOOSE") : item.id.endsWithIgnoreCase ("preset folder choose"))
                && (best == nullptr || item.box.getY() > best->box.getY()))
                best = &item;
        if (best == nullptr) { std::printf ("FAIL: no preset folder CHOOSE button\n"); ++failures; return false; }
        const auto at = best->box.getCentre();
        view.mouseDown (mouseAt (view, at, at, false));
        view.mouseUp (mouseAt (view, at, at, false));
        paintView (view);
        return true;
    }

    void storageWorkflow (ambika_plugin::AmbikaAudioProcessor& processor, Shell& shell, const juce::File& root,
                          const juce::File& settings, ambika_plugin::StorageObjectType type, const juce::File& input)
    {
        using namespace ambika_plugin;
        using Type = StorageObjectType;
        auto& manager = processor.presets();
        manager.setUseTrash (false);
        auto check = [] (bool ok, const char* what)
        {
            std::printf ("%s: %s\n", ok ? "PASS" : "FAIL", what);
            if (! ok) ++failures;
            return ok;
        };
        auto raw = [&] (int part, const char* id)
        {
            auto* p = processor.parameters().getParameter (partParameterId (part, id));
            return p != nullptr ? juce::roundToInt (p->convertFrom0to1 (p->getValue())) : -10000;
        };
        auto set = [&] (int part, const char* id, int value)
        {
            setParameter (processor, partParameterId (part, id), (float) value);
        };
        auto values = [&]
        {
            std::vector<float> v;
            for (auto* p : processor.getParameters()) v.push_back (p->getValue());
            return v;
        };
        for (const auto& theme : { themes::pixel, themes::hardware })
        {
            const bool isPixel = theme == themes::pixel;
            const auto base = root.getChildFile (juce::String (theme) + "-" + preset_sort::fullTypeLabel (type));
            const auto libraryA = base.getChildFile ("A"), libraryB = base.getChildFile ("B");
            if (libraryA.createDirectory().failed() || libraryB.createDirectory().failed()) { ++failures; return; }
            processor.setPresetFolder (libraryA);
            if (! fixtureIsolation (processor, root, settings)) { ++failures; return; }
            processor.setEditedPart (0);
            processor.setPresetSortOrder (0);
            shell.switchTheme (isPixel ? themes::hardware : themes::pixel, false);
            shell.switchTheme (theme, false);
            auto* view = shell.view();
            libraryPage (*view);
            const juce::String name ("000 GUI FIXTURE"), renamedName ("000 GUI RENAMED");
            const auto file = preset_sort::destination (manager, type, name);
            const auto renamed = preset_sort::destination (manager, type, renamedName);
            if (! file.isAChildOf (libraryA) || ! renamed.isAChildOf (libraryA)) { ++failures; return; }
            auto openSave = [&] (const juce::String& n)
            {
                libraryPage (*view);
                if (! clickLabel (*view, "SAVE AS")) return false;
                if (type != Type::Program && ! clickLabel (*view, preset_sort::fullTypeLabel (type))) return false;
                if (isPixel)
                {
                    for (int i = 0; i < 32; ++i) view->keyPressed (juce::KeyPress (juce::KeyPress::backspaceKey));
                    typeView (*view, n);
                }
                else
                    typeView (*view, n.paddedRight (' ', 16));
                return true;
            };
            set (0, "filter_cutoff", 33); set (0, "seq1_step1", 71);
            set (1, "filter_cutoff", 44); set (1, "seq1_step1", 72);
            if (! openSave (name)) continue;
            keyView (*view, juce::KeyPress::returnKey);
            if (! check (file.existsAsFile(), "GUI save created correct typed file")) continue;
            check (preset_sort::currentInfo (manager, 0, type).file == file && ! preset_sort::currentModified (manager, 0, type),
                   "saved identity and clean baseline");
            const auto firstBytes = file.loadFileAsString();
            set (0, "filter_cutoff", 55); set (0, "seq1_step1", 93);
            set (1, "filter_cutoff", 66); set (1, "seq1_step1", 94);
            clickLabel (*view, "LOAD");
            const bool patch = type != Type::Sequence, sequence = type != Type::Patch, multi = type == Type::Multi;
            check (raw (0, "filter_cutoff") == (patch ? 33 : 55) && raw (0, "seq1_step1") == (sequence ? 71 : 93)
                && raw (1, "filter_cutoff") == (multi ? 44 : 66) && raw (1, "seq1_step1") == (multi ? 72 : 94),
                "GUI load restores independent object scope and preserves other parts");
            check (preset_sort::currentInfo (manager, 0, type).file == file && ! preset_sort::currentModified (manager, 0, type),
                   "load restores identity and dirty baseline");
            set (0, patch ? "filter_cutoff" : "seq1_step1", patch ? 81 : 121);
            const auto beforeCancel = values();
            if (openSave (name))
            {
                keyView (*view, juce::KeyPress::returnKey);
                check (file.loadFileAsString() == firstBytes && values() == beforeCancel, "collision first press protects bytes and parameters");
                keyView (*view, juce::KeyPress::escapeKey);
                check (file.loadFileAsString() == firstBytes && values() == beforeCancel
                       && preset_sort::currentInfo (manager, 0, type).file == file && preset_sort::currentModified (manager, 0, type),
                       "cancel replacement preserves identity and dirty state");
            }
            if (openSave (name))
            {
                keyView (*view, juce::KeyPress::returnKey);
                keyView (*view, juce::KeyPress::returnKey);
                check (file.loadFileAsString() != firstBytes && ! preset_sort::currentModified (manager, 0, type),
                       "explicit replacement updates the intended typed file");
            }
            auto edit = [&]
            {
                if (! clickLabel (*view, "EDIT")) return false;
                typeView (*view, renamedName);
                keyView (*view, juce::KeyPress::tabKey); typeView (*view, "GUI TAG");
                keyView (*view, juce::KeyPress::tabKey); typeView (*view, "GUI AUTHOR");
                return true;
            };
            const auto updated = file.loadFileAsString();
            if (edit())
            {
                keyView (*view, juce::KeyPress::escapeKey);
                check (! renamed.existsAsFile() && file.loadFileAsString() == updated, "cancel metadata edit");
            }
            if (edit())
            {
                keyView (*view, juce::KeyPress::returnKey);
                PresetInfo info;
                check (renamed.existsAsFile() && ! file.existsAsFile() && PresetManager::readInfo (renamed, info)
                    && info.author == "GUI AUTHOR" && info.tags.contains ("GUI TAG", true), "GUI metadata rename and tag/author save");
                check (preset_sort::currentInfo (manager, 0, type).file == renamed, "rename preserves loaded typed identity");
            }

            if (renamed.existsAsFile())
            {
                // Operate through the actual context menu. The first Delete
                // request is non-destructive and the confirmation defaults to Cancel.
                const auto bytes = renamed.loadFileAsString();
                const auto state = values();
                auto openDelete = [&]
                {
                    view->keyPressed (juce::KeyPress (juce::KeyPress::F10Key, juce::ModifierKeys::shiftModifier, 0));
                    paintView (*view);
                    keyView (*view, juce::KeyPress::downKey);
                    keyView (*view, juce::KeyPress::downKey);
                    keyView (*view, juce::KeyPress::returnKey);
                };
                openDelete();
                check (renamed.existsAsFile() && renamed.loadFileAsString() == bytes && values() == state,
                       "delete first request preserves bytes and parameters");
                keyView (*view, juce::KeyPress::returnKey);
                check (renamed.existsAsFile() && renamed.loadFileAsString() == bytes && values() == state,
                       "default delete confirmation cancellation is non-destructive");
                openDelete();
                keyView (*view, juce::KeyPress::downKey);
                keyView (*view, juce::KeyPress::returnKey);
                check (! renamed.existsAsFile() && values() == state,
                       "explicit context confirmation deletes only the selected typed file");
            }
            // The actual row action requests a chooser. Inject a result only
            // after the part/source changes, and exercise cancellation.
            ChooserCompletion pending;
            TestChooserKind kind = TestChooserKind::folder;
            testChooserResult = [&] (TestChooserKind k, ChooserCompletion cb) { kind = k; pending = std::move (cb); };
            auto complete = [&] (const juce::Array<juce::File>& paths)
            {
                if (! pending) { ++failures; return; }
                auto callback = std::move (pending); pending = {}; callback (paths); paintView (*view);
            };
            processor.setEditedPart (0);
            processor.setImportsYam (false);
            libraryPage (*view);
            auto before = values();
            if (clickLabel (*view, "TO PART"))
            {
                check (pending && kind == TestChooserKind::load, "direct-load chooser requested");
                complete ({});
                check (values() == before, "cancelled load leaves all parameters unchanged");
            }
            if (input.existsAsFile() && clickLabel (*view, "TO PART"))
            {
                processor.setEditedPart (1); processor.setImportsYam (true);
                const int untouched = raw (1, "filter_cutoff");
                const int part0 = raw (0, "filter_cutoff");
                complete ({ input });
                check (raw (1, "filter_cutoff") == untouched, "late chooser result keeps captured part");
                check (raw (0, "filter_cutoff") != part0 || preset_sort::currentInfo (manager, 0, Type::Patch).file == input
                    || preset_sort::currentInfo (manager, 0, Type::Program).file == input, "direct-load result applied to original part");
            }
            processor.setImportsYam (false);
            if (input.existsAsFile() && clickLabel (*view, isPixel ? "TO LIBRARY" : "IMPORT"))
            {
                processor.setImportsYam (true);
                check (pending && kind == TestChooserKind::import, "library import chooser requested");
                complete ({ input });
                bool found = false;
                for (const auto& info : manager.scan())
                    if (info.imported && info.file.isAChildOf (libraryA))
                    {
                        const auto json = juce::JSON::parse (info.file.loadFileAsString());
                        if (! (bool) json.getProperty ("yamHardware", true)) found = true;
                    }
                check (found, "import retains STOCK context captured before callback");
            }
            view->showOptions(); paintView (*view);
            if (clickFolderChoose (*view, isPixel))
            {
                check (pending && kind == TestChooserKind::folder, "folder chooser requested");
                complete ({ libraryB });
                check (processor.presetFolder() == libraryB && fixtureIsolation (processor, root, settings), "GUI folder switch uses isolated B");
                view->showOptions(); paintView (*view);
                if (clickFolderChoose (*view, isPixel))
                {
                    complete ({});
                    check (processor.presetFolder() == libraryB, "folder cancellation preserves B");
                }
            }
            // Callback retained after destruction must be harmless.
            libraryPage (*view);
            if (clickLabel (*view, "TO PART"))
            {
                before = values();
                auto late = std::move (pending); pending = {};
                shell.switchTheme (isPixel ? themes::hardware : themes::pixel, false);
                view = shell.view();
                if (late) late ({ input });
                check (values() == before, "late callback after theme destruction has no effect");
            }
            testChooserResult = {};
            processor.setPresetFolder (root);
        }
    }

    // The hardware MOD page with the mouse: a drag on an AMOUNT cell moves it, a
    // click on a SOURCE or DESTINATION cell opens its list.
    void hardwareMouse (ambika_plugin::AmbikaAudioProcessor& processor, ambika_plugin::HardwarePanelView& panel,
                        const juce::File& dir)
    {
        const int keptQuarters = panel.sizeQuarters();
        panel.setSizeQuarters (4);
        panel.showPage (1, 0);
        panel.renderImage();
        auto* amount = processor.parameters().getParameter (
            ambika_plugin::partParameterId (processor.editedPart(), juce::String ("mod1_amount")));
        const float before = amount != nullptr ? amount->getValue() : 0.0f;
        const juce::Point<int> cell { 470, 175 };
        panel.mouseDown (mouseAt (panel, cell, cell, false));
        for (int dy = 4; dy <= 40; dy += 4)
            panel.mouseDrag (mouseAt (panel, cell - juce::Point<int> (0, dy), cell, true));
        panel.mouseUp (mouseAt (panel, cell - juce::Point<int> (0, 40), cell, true));
        if (amount == nullptr || amount->getValue() <= before)
        {
            std::printf ("hardware: dragging the slot 1 AMOUNT cell up did not raise it\n");
            ++failures;
        }
        for (const auto& [x, what] : { std::pair { 150, "source" }, { 330, "destination" } })
        {
            panel.showPage (1, 0);
            panel.renderImage();
            const juce::Point<int> at { x, 175 };
            panel.mouseDown (mouseAt (panel, at, at, false));
            panel.mouseUp (mouseAt (panel, at, at, false));
            if (! panel.listOpen())
            {
                std::printf ("hardware: a click on the slot 1 %s cell did not open its list\n", what);
                ++failures;
            }
            panel.openListFor ({});
        }
        // The cursor on the edited part's key: its frame clear of the LEDs.
        const juce::Point<int> key { 34 + 66 * (processor.editedPart() >= 3 ? 1 : 0) + 24, 52 + 30 * (processor.editedPart() % 3) + 8 };
        panel.mouseDown (mouseAt (panel, key, key, false));
        panel.mouseUp (mouseAt (panel, key, key, false));
        for (const int q : { 4, 8 })
        {
            panel.setSizeQuarters (q);
            writePng (panel.renderImage(), dir.getChildFile (juce::String ("part-cursor-") + (q == 4 ? "1x" : "2x") + ".png"));
        }
        panel.setSizeQuarters (keptQuarters);
        if (amount != nullptr)
            amount->setValueNotifyingHost (before);
    }

    // The hardware theme: every page and second page at every size; the
    // window follows the panel size.
    void hardwareSnapshots (ambika_plugin::AmbikaAudioProcessor& processor, Shell& shell, const juce::File& dir)
    {
        using Panel = ambika_plugin::HardwarePanelView;
        dir.createDirectory();
        shell.switchTheme (ambika_plugin::themes::hardware);
        auto* panel = dynamic_cast<Panel*> (shell.view());
        if (panel == nullptr)
        {
            std::printf ("the hardware theme did not install the hardware panel\n");
            ++failures;
            return;
        }
        struct Shot { const char* name; int page, subPage; };
        const Shot shots[] = { { "synth", 0, 0 }, { "mod", 1, 0 }, { "multi", 2, 0 },
                               { "library", 3, 0 }, { "seq", 4, 0 }, { "seq-arp", 4, 1 },
                               { "extras", 5, 0 }, { "options", Panel::kOptionsPage, 0 } };
        const char* sizes[] = { "0h75x", "1x", "1h5x", "2x" };
        for (int si = 0; si < Panel::kNumSizes; ++si)
        {
            const int quarters = Panel::kSizes[si];
            panel->setSizeQuarters (quarters);
            const auto image = panel->renderImage();
            if (shell.getWidth() != Panel::kWidth * quarters / 4 || shell.getHeight() != Panel::kHeight * quarters / 4
                || image.getWidth() != shell.getWidth() || image.getHeight() != shell.getHeight())
            {
                std::printf ("hardware size %d/4 did not resize the editor (%d x %d, image %d x %d)\n", quarters,
                             shell.getWidth(), shell.getHeight(), image.getWidth(), image.getHeight());
                ++failures;
            }
            for (const auto& shot : shots)
            {
                panel->showPage (shot.page, shot.subPage);
                writePng (panel->renderImage(), dir.getChildFile (juce::String (shot.name) + "-" + sizes[si] + ".png"));
            }
            for (const char* list : { "source", "destination" })
            {
                panel->showPage (1, 0);
                panel->openListFor (juce::String ("mod1_") + list);
                writePng (panel->renderImage(), dir.getChildFile (juce::String ("mod-list-") + list + "-" + sizes[si] + ".png"));
            }
            panel->showPage (0, 0);
            panel->openListFor ("osc1_shape");
            writePng (panel->renderImage(), dir.getChildFile (juce::String ("osc-shape-list-") + sizes[si] + ".png"));
            panel->showPage (0, 0);
            panel->openListFor ("lfo1_shape");
            writePng (panel->renderImage(), dir.getChildFile (juce::String ("lfo-shape-list-") + sizes[si] + ".png"));
            // A grouped list opens its categories; Right opens the lit one beside it (M82 / M83).
            for (const char* list : { "source", "destination" })
            {
                panel->showPage (1, 0);
                panel->openListFor (juce::String ("mod1_") + list);
                panel->keyPressed (juce::KeyPress (juce::KeyPress::rightKey));
                writePng (panel->renderImage(), dir.getChildFile (juce::String ("mod-sublist-") + list + "-" + sizes[si] + ".png"));
            }
            panel->openListFor ({});
            // The multi page's short lists: under their cells.
            const std::pair<juce::String, const char*> multiLists[] = {
                { juce::String ("#") + ambika_plugin::kGrooveTemplateId, "groove-list-" },
                { "#" + ambika_plugin::voicePartId (0), "voice-part-list-" },
                { "#" + ambika_plugin::partChannelId (0), "channel-list-" } };
            for (const auto& [id, name] : multiLists)
            {
                panel->showPage (2, 0);
                panel->renderImage();
                panel->openListFor (id);
                writePng (panel->renderImage(), dir.getChildFile (juce::String (name) + sizes[si] + ".png"));
            }
            panel->openListFor ({});
            {
                // The FILTER head's mixed CARD selection and list.
                const MixedPartCards mixed (processor);
                panel->showPage (0, 0);
                writePng (panel->renderImage(), dir.getChildFile (juce::String ("synth-part-cards-") + sizes[si] + ".png"));
                panel->openPartCardList (ambika_plugin::page_model::kPartCard);
                writePng (panel->renderImage(), dir.getChildFile (juce::String ("part-card-list-") + sizes[si] + ".png"));
                panel->openListFor ({});
            }
            panel->showPage (0, 0);
            panel->openSave();
            writePng (panel->renderImage(), dir.getChildFile (juce::String ("save-") + sizes[si] + ".png"));
            panel->showPage (0, 0);
            panel->setView (true);
            writePng (panel->renderImage(), dir.getChildFile (juce::String ("view-") + sizes[si] + ".png"));
            panel->setView (false);
            panel->showPage (0, 0);
        }

        hardwareMouse (processor, *panel, dir);

        // Screen readers: one titled child per control, sliders for the knobs.
        panel->showPage (0, 0);
        panel->renderImage();
        int untitled = 0;
        for (auto* child : panel->getChildren())
            untitled += child->getTitle().isEmpty() ? 1 : 0;
        const int sliders = panel->countAccessible (juce::AccessibilityRole::slider);
        const int buttons = panel->countAccessible (juce::AccessibilityRole::button);
        if (panel->getNumChildComponents() == 0 || untitled > 0 || sliders == 0 || buttons == 0)
        {
            std::printf ("hardware accessibility: %d children, %d untitled, %d sliders, %d buttons\n",
                         panel->getNumChildComponents(), untitled, sliders, buttons);
            ++failures;
        }
        // A second press of EXTRAS returns to the page it was pressed on.
        panel->showPage (4, 0);
        panel->selectPage (ambika_plugin::page_model::kExtras);
        const int inExtras = panel->currentPage();
        panel->selectPage (ambika_plugin::page_model::kExtras);
        if (inExtras != ambika_plugin::page_model::kExtras || panel->currentPage() != 4)
        {
            std::printf ("hardware: EXTRAS does not toggle back (%d, %d)\n", inExtras, panel->currentPage());
            ++failures;
        }
        // EXTRAS off: an added control is locked, and the added values (the
        // YAM shapes) are out of reach, as on the pixel theme.
        {
            using ambika_plugin::AdditionId;
            auto* shape = processor.parameters().getParameter (ambika_plugin::partParameterId (processor.editedPart(), juce::String ("osc1_shape")));
            processor.setExtra (AdditionId::Unison, false);
            processor.setExtra (AdditionId::Yam, false);
            if (shape != nullptr)
                shape->setValueNotifyingHost (shape->getDefaultValue());
            panel->showPage (2, 0);
            panel->renderImage();
            const bool unisonLocked = ! panel->setAccessibleValue ("voices global unison", 1.0);
            panel->showPage (0, 0);
            panel->renderImage();
            const bool shapeSet = panel->setAccessibleValue ("osc 1 shape", 1.0);
            const int shapeIndex = shape != nullptr ? juce::roundToInt (shape->convertFrom0to1 (shape->getValue())) : -1;
            processor.setExtra (AdditionId::Unison, true);
            processor.setExtra (AdditionId::Yam, true);
            panel->showPage (2, 0);
            panel->renderImage();
            const bool unisonFree = panel->setAccessibleValue ("voices global unison", 0.0);
            if (! unisonLocked || ! unisonFree || ! shapeSet || shapeIndex != ambika::WAVEFORM_LAST - 1)
            {
                std::printf ("hardware EXTRAS greying: unison locked %d, free %d, shape set %d, shape %d (want %d)\n",
                             unisonLocked, unisonFree, shapeSet, shapeIndex, (int) ambika::WAVEFORM_LAST - 1);
                ++failures;
            }
            if (shape != nullptr)
                shape->setValueNotifyingHost (shape->getDefaultValue());
        }
        panel->showPage (0, 0);
        if (processor.hardwareZoomQuarters() != 8)
        {
            std::printf ("the hardware size is not kept\n");
            ++failures;
        }
        // Fit to a 1024 x 728 screen: the boxed panel fits at 1x (1008 x 648), the
        // saved size stays 2x, and OPTIONS greys the sizes that do not fit.
        const auto shellFits = panel->sizeFits;
        panel->sizeFits = [] (juce::Point<int> s)
        {
            return s.x + Shell::kFrameWidth <= 1024 && s.y + Shell::kFrameHeight <= 728;
        };
        panel->fitToScreen();
        if (panel->sizeQuarters() != 4 || processor.hardwareZoomQuarters() != 8 || shell.getWidth() != 1008
            || shell.getHeight() != 648)
        {
            std::printf ("hardware fit to 1024 x 728: size %d/4, saved %d/4, window %d x %d (want 4, 8, 1008 x 648)\n",
                         panel->sizeQuarters(), processor.hardwareZoomQuarters(), shell.getWidth(), shell.getHeight());
            ++failures;
        }
        panel->showPage (Panel::kOptionsPage, 0);
        writePng (panel->renderImage(), dir.getChildFile ("options-fitted-0h75x.png"));
        panel->sizeFits = shellFits;
        panel->showPage (0, 0);
        panel->setSizeQuarters (4);
        shell.switchTheme (ambika_plugin::themes::pixel);
    }
}

int main (int argc, char** argv)
{
    Shell::checkScreen = false;  // sizes in this test do not depend on the screen it runs on
    ambika_plugin::testNoCursorWarp = true;  // the drags here never move the real cursor
    ambika_plugin::testNoFileChooser = true;  // PRESET FOLDER > CHOOSE never opens a file chooser
    if (argc < 2)
    {
        std::printf ("usage: %s <output directory>\n", argv[0]);
        return 2;
    }
    juce::ScopedJuceInitialiser_GUI juceInit;
    const juce::File dir { juce::String (argv[1]) };
    dir.createDirectory();

    // Never touch the user's real settings (the zoom is remembered there).
    const auto settingsFile = juce::File::createTempFile ("eureka-snapshot.settings");
    ambika_plugin::AmbikaAudioProcessor::userSettingsFile() = settingsFile;
    ambika_plugin::PresetManager::documentsFolder() = juce::File::createTempFile ("shambika-snapshot-docs");

    ambika_plugin::AmbikaAudioProcessor processor;
    // Never touch the user's real preset folder.
    const auto presetDir = juce::File::createTempFile ("eureka-snapshot-presets");
    presetDir.createDirectory();
    processor.setPresetFolder (presetDir);
    processor.setPlayConfigDetails (0, 2, 48000.0, 512);
    processor.prepareToPlay (48000.0, 512);

    juce::MidiBuffer chord;
    for (int note : { 48, 55, 60, 64 })
        chord.addEvent (juce::MidiMessage::noteOn (1, note, (juce::uint8) 100), 0);
    render (processor, chord);

    std::unique_ptr<Shell> shell (dynamic_cast<Shell*> (processor.createEditor()));
    if (shell != nullptr)  // Panel is the default look; these modes start in Pixel, options closed
        shell->switchTheme (ambika_plugin::themes::pixel, false);
    auto* editor = shell != nullptr ? dynamic_cast<Editor*> (shell->view()) : nullptr;
    if (editor == nullptr)
    {
        std::printf ("the editor is not the pixel faceplate\n");
        return 1;
    }
    const juce::String requestedMode = argc > 2 ? juce::String (argv[2]) : juce::String();
    if (requestedMode == "--library-contrast" || requestedMode == "--library-before"
        || requestedMode.startsWith ("--storage-") || requestedMode == "--mod-screenshots" || requestedMode == "--dpi-mapping" || requestedMode == "--panel-dpi-shots" || requestedMode == "--dpi-coordinates" || requestedMode == "--storage-import-search-sort")
    {
        using namespace ambika_plugin;
        if (! fixtureIsolation (processor, presetDir, settingsFile)) return 1;
        const juce::File input = argc > 3 ? juce::File (juce::String (argv[3])) : juce::File();
        if (requestedMode == "--library-contrast" || requestedMode == "--library-before")
            libraryContrast (processor, *shell, dir, input, requestedMode == "--library-before");
        else if (requestedMode == "--dpi-mapping") dpiMapping (processor, *shell);
        else if (requestedMode == "--panel-dpi-shots") panelDpiShots (*shell, dir);
        else if (requestedMode == "--dpi-coordinates") dpiCoordinatesAndLifecycle (processor, *shell);
        else if (requestedMode == "--storage-import-search-sort") storageImportSearchSort (processor, *shell, presetDir, settingsFile, input);
        else if (requestedMode == "--mod-screenshots")
        {
            editor->setZoom (2, false);
            setParameter (processor, "mod1_amount", 40);
            setParameter (processor, "mod2_amount", -25);
            setParameter (processor, "mod14_amount", 63);
            for (int slot : { 0, 13 })
            {
                editor->selectSlot (slot);
                snapshot (*editor, dir, "mod-slot-" + juce::String (slot + 1));
            }
        }
        else
        {
            auto type = StorageObjectType::Program;
            if (requestedMode == "--storage-patch") type = StorageObjectType::Patch;
            else if (requestedMode == "--storage-sequence") type = StorageObjectType::Sequence;
            else if (requestedMode == "--storage-multi") type = StorageObjectType::Multi;
            else if (requestedMode != "--storage-program") return 2;
            storageWorkflow (processor, *shell, presetDir, settingsFile, type, input);
        }
        testChooserResult = {};
        processor.editorBeingDeleted (shell.get());
        shell.reset();
        processor.releaseResources();
        presetDir.deleteRecursively();
        settingsFile.deleteFile();
        std::printf ("GUI fixture %s: %d failures\n", requestedMode.toRawUTF8(), failures);
        return failures ? 1 : 0;
    }
    if (argc > 2 && juce::String (argv[2]) == "--midi-slots")
    {
        using namespace ambika_plugin;
        auto& manager = processor.presets();
        auto check = [&] (bool ok, const char* what) {
            std::printf ("%s: %s\n", ok ? "PASS" : "FAIL", what);
            if (! ok) ++failures;
        };
        processor.setPresetSortOrder (0);
        manager.setUseTrash (false);
        check (manager.save (0, "000 MIDI Test", {}, {}, {}, false).wasOk(), "create source");
        const auto source = manager.presetFile (0);
        const auto sourceBytes = source.loadFileAsString();
        check (manager.save (0, "Other Sound", {}, {}, {}, false).wasOk(), "create occupied source");
        const auto other = manager.presetFile (0);
        for (const auto& theme : { themes::pixel, themes::hardware })
        {
            shell->switchTheme (theme);
            const auto prefix = juce::String (theme == themes::pixel ? "pixel-" : "panel-");
            auto* view = shell->view();
            auto* pixel = dynamic_cast<Editor*> (view);
            auto* panel = dynamic_cast<HardwarePanelView*> (view);
            const auto paint = [&] { return pixel ? pixel->paintedImage (2) : panel->renderImage(); };
            const int bank = pixel ? 1 : 2, slot = 42;
            const auto target = manager.midiBankFile (bank, slot);
            if (panel) panel->setSizeQuarters (4, false);
            if (pixel) pixel->showPage (3); else panel->showPage (3, 0);
            view->keyPressed (juce::KeyPress (juce::KeyPress::escapeKey));
            view->keyPressed (juce::KeyPress (juce::KeyPress::downKey));
            auto open = [&] {
                view->keyPressed (juce::KeyPress (juce::KeyPress::F10Key, juce::ModifierKeys::shiftModifier, 0));
                view->keyPressed (juce::KeyPress (juce::KeyPress::upKey));
                writePng (paint(), dir.getChildFile (prefix + "midi-context.png"));
                view->keyPressed (juce::KeyPress (juce::KeyPress::returnKey));
            };
            auto route = [&] (int confirm, int expectedSteps) {
                int steps = 0;
                testMidiMenuSelection = [&] (const juce::PopupMenu& menu) {
                    ++steps;
                    const int id = steps == 1 ? bank + 1 : steps == 2 ? slot + 1 : confirm;
                    int selectable = 0; bool found = false;
                    juce::PopupMenu::MenuItemIterator iter (menu, true);
                    while (iter.next())
                    {
                        const auto& item = iter.getItem();
                        if (item.itemID > 0 && item.isEnabled)
                        {
                            ++selectable;
                            if (item.itemID == id) found = true;
                        }
                    }
                    check (selectable == (steps == 1 ? 26 : steps == 2 ? 128 : 2), "menu covers complete address range");
                    check (found, "selected menu item present");
                    return id;
                };
                open();
                testMidiMenuSelection = {};
                check (steps == expectedSteps, "context keyboard path reached expected menus");
            };
            route (1, 2);
            check (target.existsAsFile() && target.loadFileAsString() == sourceBytes, "theme copied selected saved PROGRAM");
            check (manager.presetFile (0) == other, "assignment does not load source");
            check (manager.assignMidiSlot (other, bank, slot, true).wasOk(), "prepare occupied slot");
            const auto occupiedBytes = target.loadFileAsString();
            route (1, 3);
            check (target.loadFileAsString() == occupiedBytes, "cancel protects occupied slot");
            route (2, 3);
            check (target.loadFileAsString() == sourceBytes, "explicit confirmation replaces occupied slot");
            writePng (paint(), dir.getChildFile (prefix + "midi-assigned.png"));
            check (manager.remove (target).wasOk(), "remove temporary test slot");
        }
        testMidiMenuSelection = {};
        std::printf ("MIDI slot theme checks: %d failures\n", failures);
        shell.reset();
        processor.releaseResources();
        presetDir.deleteRecursively();
        settingsFile.deleteFile();
        return failures ? 1 : 0;
    }

    if (argc > 2 && juce::String (argv[2]) == "--ambika-link")
    {
        // AMBIKA LINK: OPTIONS > AMBIKA LINK in the pixel theme (popup and
        // port list) and the panel theme's OPTIONS list.
        using namespace ambika_plugin;
        int linkFailures = 0;
        const auto shotPresets = presetDir.getChildFile ("Shambika").getChildFile ("Presets");
        shotPresets.createDirectory();
        processor.setPresetFolder (shotPresets);
        for (const auto& theme : { themes::pixel, themes::hardware })
        {
            shell->switchTheme (theme);
            auto* view = shell->view();
            auto* pixel = dynamic_cast<Editor*> (view);
            auto* panel = dynamic_cast<HardwarePanelView*> (view);
            if (pixel) pixel->setZoom (2, false); else panel->setSizeQuarters (4, false);
            const auto paint = [&] { return pixel ? pixel->paintedImage (2) : panel->renderImage(); };
            const auto prefix = juce::String (pixel ? "pixel-" : "panel-");
            view->showOptions();
            writePng (paint(), dir.getChildFile (prefix + "options.png"));
            if (pixel)
            {
                clickLabel (*view, "LINK");
                const bool shown = pixel->ambikaLinkShown();
                std::printf ("%s: OPTIONS > LINK opens AMBIKA LINK\n", shown ? "PASS" : "FAIL");
                linkFailures += shown ? 0 : 1;
                writePng (paint(), dir.getChildFile ("pixel-link.png"));
                pixel->showAmbikaLink (1);
                writePng (paint(), dir.getChildFile ("pixel-link-ports.png"));
                pixel->hideOptions();
            }
            else
            {
                panel->showAmbikaLink();
                writePng (paint(), dir.getChildFile ("panel-link.png"));
            }
        }
        return linkFailures == 0 ? 0 : 1;
    }

    if (argc > 2 && juce::String (argv[2]) == "--help-shots")
    {
        // HELP: the plain 1x pages the help pictures are annotated from
        // (tools/help_shots.py), then every help topic and ABOUT as the
        // overlay draws them, in both themes.
        using namespace ambika_plugin;
        // A neutral folder name for the OPTIONS path line.
        const auto shotPresets = presetDir.getChildFile ("Shambika").getChildFile ("Presets");
        shotPresets.createDirectory();
        processor.setPresetFolder (shotPresets);
        const auto raw = dir.getChildFile ("raw");
        const auto views = dir.getChildFile ("overlay");
        raw.createDirectory();
        views.createDirectory();
        for (const auto& theme : { themes::pixel, themes::hardware })
        {
            shell->switchTheme (theme);
            const bool isPixel = theme == themes::pixel;
            const auto prefix = juce::String (isPixel ? "pixel-" : "panel-");
            auto* view = shell->view();
            auto* pixel = dynamic_cast<Editor*> (view);
            auto* panel = dynamic_cast<HardwarePanelView*> (view);
            if (pixel) pixel->setZoom (2, false); else panel->setSizeQuarters (4, false);
            const auto paint = [&] { return pixel ? pixel->paintedImage (2) : panel->renderImage(); };
            const auto show = [&] (int page, int sub) { if (pixel) pixel->showPage (page); else panel->showPage (page, sub); };
            static const char* const names[] = { "synth", "mod", "multi", "presets", "seq" };
            for (int page = 0; page <= 4; ++page)
                for (int sub = 0; sub < (panel && page == 4 ? 2 : 1); ++sub)
                {
                    show (page, sub);
                    writePng (paint(), raw.getChildFile (prefix + names[page] + (sub ? "-2" : "") + ".png"));
                }
            show (0, 0);
            if (pixel) pixel->showPage (page_model::kExtras); else panel->showPage (page_model::kExtras, 0);
            writePng (paint(), raw.getChildFile (prefix + "extras.png"));
            show (0, 0);
            view->showOptions();
            writePng (paint(), raw.getChildFile (prefix + "options.png"));
            if (pixel) pixel->hideOptions();
            show (0, 0);

            auto check = [&] (bool ok, const juce::String& what) {
                std::printf ("%s: %s%s\n", ok ? "PASS" : "FAIL", prefix.toRawUTF8(), what.toRawUTF8());
                if (! ok) ++failures;
            };
            auto overlayOf = [&] { return pixel ? pixel->infoOverlay() : panel->infoOverlay(); };
            // The logo opens ABOUT.
            {
                const juce::Point<int> logo = pixel ? juce::Point<int> (60, 30) : juce::Point<int> (880, 45);
                paintView (*view);
                view->mouseDown (mouseAt (*view, logo, logo, false));
                view->mouseUp (mouseAt (*view, logo, logo, false));
                check (view->infoShown() && overlayOf()->mode() == InfoOverlay::Mode::About, "logo click opens ABOUT");
                view->hideInfo();
                check (! view->infoShown(), "ABOUT closes");
            }
            // F1 opens and closes HELP.
            view->keyPressed (juce::KeyPress (juce::KeyPress::F1Key));
            check (view->infoShown() && overlayOf()->mode() == InfoOverlay::Mode::Help, "F1 opens HELP");
            view->keyPressed (juce::KeyPress (juce::KeyPress::F1Key));
            check (! view->infoShown(), "F1 again closes HELP");
            // OPTIONS > HELP and ABOUT.
            for (const bool about : { false, true })
            {
                view->showOptions();
                clickLabel (*view, pixel ? juce::String (about ? "ABOUT" : "HELP")
                                         : juce::String (about ? "options shambika about" : "options shambika help"));
                check (view->infoShown() && overlayOf()->mode() == (about ? InfoOverlay::Mode::About : InfoOverlay::Mode::Help),
                       about ? "OPTIONS > ABOUT" : "OPTIONS > HELP");
                view->hideInfo();
                if (pixel) pixel->hideOptions();
                show (0, 0);
            }
            // Panel: OPTIONS > INIT > ALL PARTS (the pixel theme's INIT popup).
            if (panel != nullptr)
            {
                auto* tempo = processor.parameters().getParameter (ambika_plugin::kTempoId);
                tempo->setValueNotifyingHost (tempo->convertTo0to1 (200.0f));
                view->showOptions();
                clickLabel (*view, "options init all parts");
                check (juce::roundToInt (tempo->convertFrom0to1 (tempo->getValue())) == 120, "OPTIONS > INIT > ALL PARTS");
                show (0, 0);
            }
            // Every topic and every picture it names, for this theme.
            {
                const auto topics = InfoOverlay::parseHelp (InfoOverlay::helpText(), pixel != nullptr);
                check (topics.size() >= 12, "help has its topics (" + juce::String ((int) topics.size()) + ")");
                bool hasNative4P = false;
                for (const auto& t : topics)
                    for (const auto& b : t.blocks)
                    {
                        if (b.kind == InfoOverlay::Block::Picture)
                            check (InfoOverlay::picture (b.text, pixel != nullptr).isValid(), "picture " + b.text);
                        if (t.title == "FILTER" && b.kind == InfoOverlay::Block::Bullet && b.text.startsWith ("4P:"))
                        {
                            hasNative4P = b.text.containsIgnoreCase ("low-pass");
                            check (! b.text.containsIgnoreCase ("Mission"), "4P help describes the Ambika card");
                        }
                    }
                check (hasNative4P, "FILTER help includes the four-pole low-pass card");
            }

            const auto under = paint();  // the page ABOUT opens over
            view->showInfo (false);
            auto* overlay = overlayOf();
            if (overlay == nullptr) { check (false, "no help overlay"); continue; }
            for (int t = 0; t < overlay->topicCount(); ++t)
            {
                overlay->showTopic (t);
                writePng (overlay->renderBase(), views.getChildFile (prefix + "help-" + juce::String (t + 1).paddedLeft ('0', 2) + ".png"));
            }
            overlay->setMode (InfoOverlay::Mode::About);
            writePng (overlay->renderBase (under), views.getChildFile (prefix + "about.png"));
            {
                // ABOUT is a dialog over the plug-in, not a full window.
                const auto d = overlay->dialogArea();
                const auto full = overlay->renderBase().getBounds();
                check (! d.isEmpty() && d.getWidth() < full.getWidth() && d.getHeight() <= full.getHeight() * 4 / 5
                           && d.getCentreX() == full.getCentreX(),
                       "ABOUT is a compact centred dialog");
            }
            // A long list scrolls instead of breaking the layout.
            for (int i = 0; i < 20; ++i)
                InfoOverlay::testCredits.push_back ({ "Contributor " + juce::String (i + 1),
                                                      i % 3 == 0 ? "a longer role that runs over more than one line of the list to test wrapping in the role column"
                                                                 : "testing and ideas" });
            writePng (overlay->renderBase (under), views.getChildFile (prefix + "about-20.png"));
            check (overlay->scrollable(), "a 20-name credit list scrolls");
            check (overlay->dialogArea().getHeight() <= overlay->renderBase().getHeight() * 4 / 5,
                   "a long list grows the dialog only to 80% of the plug-in");
            overlay->keyPressed (juce::KeyPress (juce::KeyPress::endKey));
            writePng (overlay->renderBase (under), views.getChildFile (prefix + "about-20-end.png"));
            InfoOverlay::testCredits.clear();
            overlay->setMode (InfoOverlay::Mode::About);
            overlay->renderBase();
            check (! overlay->scrollable(), "the real credit list fits without scrolling");
            view->hideInfo();
        }
        shell->switchTheme (themes::pixel);
        processor.editorBeingDeleted (shell.get());
        shell.reset();
        processor.releaseResources();
        presetDir.deleteRecursively();
        settingsFile.deleteFile();
        std::printf ("help shots: %d failures\n", failures);
        return failures ? 1 : 0;
    }

    if (argc > 2 && juce::String (argv[2]) == "--audit-pages")
    {
        // GUI audit 2026-12-05: every page and sub-page of both themes, with
        // EXTRAS at its hardware default and with every addition on, plus
        // the options, colours, save and list overlays. Also a host-to-GUI
        // check: an automated value must show in the next drawing.
        using namespace ambika_plugin;
        auto check = [&] (bool ok, const juce::String& what) {
            std::printf ("%s: %s\n", ok ? "PASS" : "FAIL", what.toRawUTF8());
            if (! ok) ++failures;
        };
        auto setAll = [&] (bool on) {
            setParameter (processor, kExtrasMasterId, 1.0f);
            for (int i = 0; i < kNumAdditions; ++i)
                if (additionOffered (additionAt (i))) setParameter (processor, additionHostId (additionInfo (additionAt (i)).id), on ? 1.0f : 0.0f);
        };
        static const char* const pageNames[] = { "synth", "mod", "multi", "presets", "seq", "extras", "options" };
        for (const auto& theme : { themes::pixel, themes::hardware })
        {
            shell->switchTheme (theme);
            const auto prefix = juce::String (theme == themes::pixel ? "pixel-" : "panel-");
            auto* view = shell->view();
            auto* pixel = dynamic_cast<Editor*> (view);
            auto* panel = dynamic_cast<HardwarePanelView*> (view);
            check (pixel != nullptr || panel != nullptr, prefix + "theme view");
            if (pixel == nullptr && panel == nullptr) continue;
            if (pixel) pixel->setZoom (2, false); else panel->setSizeQuarters (4, false);
            const auto paint = [&] { return pixel ? pixel->paintedImage (2) : panel->renderImage(); };
            for (const bool extrasOn : { false, true })
            {
                setAll (extrasOn);
                const auto state = juce::String (extrasOn ? "extras-on-" : "default-");
                for (int page = 0; page <= 5; ++page)
                    for (int sub = 0; sub < (panel ? 2 : 1); ++sub)
                    {
                        if (pixel) pixel->showPage (page); else panel->showPage (page, sub);
                        writePng (paint(), dir.getChildFile (prefix + state + pageNames[page]
                                                             + (panel ? "-" + juce::String (sub + 1) : juce::String()) + ".png"));
                    }
                view->showOptions();
                writePng (paint(), dir.getChildFile (prefix + state + "options.png"));
                if (pixel) pixel->hideOptions(); else panel->showPage (0, 0);
            }
            setAll (false);
            if (pixel)
            {
                pixel->showPage (0);
                pixel->showColours (1);
                writePng (paint(), dir.getChildFile (prefix + "colours.png"));
                pixel->showPage (0);
                pixel->showSaveDialog();
                writePng (paint(), dir.getChildFile (prefix + "save.png"));
                view->keyPressed (juce::KeyPress (juce::KeyPress::escapeKey));
                pixel->showSaveMultiDialog();
                writePng (paint(), dir.getChildFile (prefix + "save-multi.png"));
                view->keyPressed (juce::KeyPress (juce::KeyPress::escapeKey));
                pixel->showList ("osc1_shape");
                writePng (paint(), dir.getChildFile (prefix + "list-osc1.png"));
                view->keyPressed (juce::KeyPress (juce::KeyPress::escapeKey));
            }
            else
            {
                panel->showPage (0, 0);
                panel->openListFor ("osc1_shape");
                writePng (paint(), dir.getChildFile (prefix + "list-osc1.png"));
                panel->closeList();
                panel->openSave();
                writePng (paint(), dir.getChildFile (prefix + "save.png"));
                view->keyPressed (juce::KeyPress (juce::KeyPress::escapeKey));
            }
            // Automation reaches the drawing: change the cutoff from the "host"
            // and the next paint must differ; put it back and it matches again.
            if (pixel) pixel->showPage (0); else panel->showPage (0, 0);
            auto* cutoff = processor.parameters().getParameter ("filter_cutoff");
            const float was = cutoff->getValue();
            view->tick();
            const auto before = paint();
            cutoff->setValueNotifyingHost (was < 0.5f ? 0.9f : 0.1f);
            view->tick();
            const auto after = paint();
            bool differs = false;
            for (int y = 0; y < before.getHeight() && ! differs; ++y)
                for (int x = 0; x < before.getWidth() && ! differs; ++x)
                    differs = before.getPixelAt (x, y) != after.getPixelAt (x, y);
            check (differs, prefix + "host automation of the cutoff redraws the panel");
            cutoff->setValueNotifyingHost (was);
            view->tick();
        }
        shell->switchTheme (themes::pixel);
        processor.editorBeingDeleted (shell.get());
        shell.reset();
        processor.releaseResources();
        presetDir.deleteRecursively();
        settingsFile.deleteFile();
        std::printf ("audit pages: %d failures\n", failures);
        return failures ? 1 : 0;
    }

    if (argc > 2 && juce::String (argv[2]) == "--all-selector-fit")
    {
        using namespace ambika_plugin;
        namespace px = ambika_plugin::pixel;
        editor->setZoom (2, false);
        processor.setAllExtras (true);
        int checked=0, controls=0, minMargin=32;
        for (int page : {0,1,2,4})
        {
            editor->showPage (page);
            editor->paintedImage (2);
            std::vector<LayoutItem> items;
            editor->collectLayout (items);
            for (const auto& item : items)
            {
                if (item.kind != LayoutItem::listCell || item.group != "wells") continue;
                auto* p=dynamic_cast<juce::AudioParameterChoice*>(processor.parameters().getParameter(item.id));
                if (!p) { std::printf("FAIL: missing choice %s\n",item.id.toRawUTF8()); ++failures; continue; }
                const float original=static_cast<juce::RangedAudioParameter*>(p)->getValue();
                const auto box=item.box;
                if (box.getWidth()!=32 || box.getHeight()!=32) { ++failures; continue; }
                ++controls;
                for (int n=0;n<p->choices.size();++n)
                {
                    p->setValueNotifyingHost(p->convertTo0to1((float)n));
                    const auto img=editor->paintedImage(2);
                    int lo=32, hi=-1;
                    for(int y=11;y<22;++y) for(int x=0;x<32;++x)
                    {
                        const auto ink=img.getPixelAt(box.getX()+x,box.getY()+y).getARGB();
                        if(ink==px::defaultArgb(px::LT) || ink==px::defaultArgb(px::MID))
                        { lo=juce::jmin(lo,x); hi=juce::jmax(hi,x); }
                    }
                    const int margin=juce::jmin(lo,31-hi);
                    minMargin=juce::jmin(minMargin,margin);
                    if(hi<lo || margin<2)
                    { ++failures; std::printf("FAIL: %s %s margin %d\n",item.id.toRawUTF8(),p->choices[n].toRawUTF8(),margin); }
                    ++checked;
                }
                p->setValueNotifyingHost(original);
                std::printf("Checked %s: %d choices\n",item.id.toRawUTF8(),p->choices.size());
            }
        }
        std::printf("All dropdown wells: %d controls, %d choices, min margin %d, %d failures\n",controls,checked,minMargin,failures);
        return checked>0 && !failures ? 0 : 1;
    }

    if (argc > 2 && juce::String (argv[2]) == "--selector-fit")
    {
        using namespace ambika_plugin;
        namespace px = ambika_plugin::pixel;
        editor->setZoom (2, false);
        editor->showPage (0);
        processor.setExtra (AdditionId::Yam, true);
        const auto a = partParameterId (processor.editedPart(), "osc1_shape");
        const auto b = partParameterId (processor.editedPart(), "osc2_shape");
        auto* choice = dynamic_cast<juce::AudioParameterChoice*> (processor.parameters().getParameter (a));
        if (!choice) return 1;
        juce::Image sheet (juce::Image::RGB, 8 * 64, ((choice->choices.size() + 7) / 8) * 64, true);

        int checked = 0, minMargin = 32;
        for (int n=0; n<choice->choices.size(); ++n)
        {
            setParameter (processor, a, (float)n);
            setParameter (processor, b, (float)n);
            const auto img = editor->paintedImage (2);
            std::vector<LayoutItem> items;
            editor->collectLayout (items);
            for (const auto& id : {a,b})
            {
                juce::Rectangle<int> box;
                for (const auto& item : items)
                    if (item.kind == LayoutItem::listCell && item.id == id && item.group == "wells")
                        box = item.box;
                if (box.getWidth()!=32 || box.getHeight()!=32) { ++failures; continue; }
                // The label occupies the middle seven rows; the arrow is below.
                int lo=32, hi=-1;
                for (int y=11; y<22; ++y)
                    for (int x=0; x<32; ++x)
                        if (img.getPixelAt(box.getX()+x,box.getY()+y).getARGB() == px::defaultArgb(px::LT))
                        { lo=juce::jmin(lo,x); hi=juce::jmax(hi,x); }
                const int margin = juce::jmin(lo,31-hi);
                minMargin=juce::jmin(minMargin,margin);
                if (hi<lo || margin<2)
                {
                    std::printf("FAIL %s %s ink %d..%d margin %d\n",id.toRawUTF8(),choice->choices[n].toRawUTF8(),lo,hi,margin);
                    ++failures;
                }
                ++checked;
                if (id==a)
                {
                    for (int y=0; y<64; ++y)
                        for (int x=0; x<64; ++x)
                            sheet.setPixelAt((n%8)*64+x,(n/8)*64+y,
                                img.getPixelAt(box.getX()+x/2,box.getY()+y/2));
                }
            }
            if (choice->choices[n]=="yam_qpwm" || choice->choices[n]=="waves")
                writePng (editor->paintedImage (4),dir.getChildFile (choice->choices[n]+".png"));
        }
        writePng (sheet,dir.getChildFile ("all-waveforms.png"));
        std::printf("Selector pixel ink: %d controls checked, minimum margin %d, %d failures\n",checked,minMargin,failures);
        return failures ? 1 : 0;
    }

    if (argc > 2 && juce::String (argv[2]) == "--yam-check")
    {
        using namespace ambika_plugin;
        for (const auto& theme : { themes::pixel, themes::hardware })
        {
            shell->switchTheme (theme);
            const juce::String prefix = theme == themes::pixel ? "pixel-" : "panel-";
            auto* view = shell->view();
            auto* pixel = dynamic_cast<Editor*> (view);
            auto* panel = dynamic_cast<HardwarePanelView*> (view);
            if (! pixel && ! panel) return 1;
            if (panel) panel->setSizeQuarters (4, false);
            const auto paint = [&]() { return pixel ? pixel->paintedImage (2) : panel->renderImage(); };
            const auto show = [&]() { if (pixel) pixel->showPage (0); else panel->showPage (0, 0); };
            const auto shapeId = partParameterId (processor.editedPart(), "osc1_shape");
            const auto shape2Id = partParameterId (processor.editedPart(), "osc2_shape");
            auto* shape = processor.parameters().getParameter (shapeId);
            if (!shape) return 1;
            processor.setAllExtras (false);
            processor.setExtra (AdditionId::Yam, true);
            setParameter (processor, shapeId, 39.0f);
            setParameter (processor, shape2Id, 42.0f);
            show();
            writePng (paint(), dir.getChildFile (prefix + "yam-on.png"));
            processor.setExtra (AdditionId::Yam, false);
            show();
            writePng (paint(), dir.getChildFile (prefix + "yam-off.png"));
            const auto stored = [&]() { return juce::roundToInt (shape->convertFrom0to1 (shape->getValue())); };
            const bool kept = stored() == 39;
            std::vector<LayoutItem> items;
            view->collectLayout (items);
            juce::Rectangle<int> box;
            for (const auto& item : items)
                if (item.kind == LayoutItem::listCell && (pixel ? item.id == shapeId : item.group == "drop-knobs" && item.id == "osc1_shape"))
                    box = item.box;
            if (box.isEmpty()) { std::printf ("FAIL: %s shape control missing\n",prefix.toRawUTF8()); ++failures; continue; }
            const auto at = box.getCentre();
            view->mouseDown (mouseAt (*view, at, at, false));
            view->mouseUp (mouseAt (*view, at, at, false));
            writePng (paint(), dir.getChildFile (prefix + "yam-off-list.png"));
            const bool stillKept = stored() == 39;
            items.clear();
            view->collectLayout (items);
            for (const auto& item : items)
                if (item.id.containsIgnoreCase ("YAM") && (item.group.containsIgnoreCase ("list") || item.group.containsIgnoreCase ("category")))
                {
                    std::printf ("FAIL: %s disabled YAM list item %s\n", prefix.toRawUTF8(), item.id.toRawUTF8());
                    ++failures;
                }
            show();
            processor.setExtra (AdditionId::Yam, true);
            writePng (paint(), dir.getChildFile (prefix + "yam-restored.png"));
            const bool restored = stored() == 39;
            // MOD controls are real live-editor knobs; the stock page does not
            // acquire any new controls when the YAM extra is off.
            const auto showMod = [&] { if (pixel) pixel->showPage (1); else panel->showPage (1, 0); };
            const auto velId = partParameterId (processor.editedPart(), "yam_filter_velocity");
            const auto keyId = partParameterId (processor.editedPart(), "yam_filter_tracking");
            setParameter (processor, velId, 47.0f);
            setParameter (processor, keyId, -35.0f);
            showMod();
            writePng (paint(), dir.getChildFile (prefix + "yam-mod-on.png"));
            items.clear();
            view->collectLayout (items);
            int yamKnobs = 0;
            for (const auto& item : items)
                if (item.kind == LayoutItem::knob && item.id.contains ("yam_filter_"))
                    ++yamKnobs;
            if (yamKnobs != 2) { std::printf ("FAIL: %s YAM MOD knobs %d\n", prefix.toRawUTF8(), yamKnobs); ++failures; }
            processor.setExtra (AdditionId::Yam, false);
            showMod();
            writePng (paint(), dir.getChildFile (prefix + "yam-mod-off.png"));
            items.clear();
            view->collectLayout (items);
            for (const auto& item : items)
                if (item.kind == LayoutItem::knob && item.id.contains ("yam_filter_"))
                    ++failures;
            processor.setExtra (AdditionId::Yam, true);
            showMod();
            const auto raw = [&] (const juce::String& id) { return processor.parameters().getRawParameterValue (id)->load(); };
            if (raw (velId) != 47 || raw (keyId) != -35) ++failures;
            if (pixel) pixel->showOptions(); else panel->showPage (HardwarePanelView::kOptionsPage, 0);
            processor.setReceivesPrograms (true);
            processor.setImportsYam (false);
            writePng (paint(), dir.getChildFile (prefix + "yam-rx-options.png"));
            // Exercise the actual option buttons, not just processor setters.
            for (int i = 0; i < 4; ++i)
            {
                const char* pixelIds[] = { "OFF", "ON", "YAM", "STOCK" };
                const char* panelIds[] = { "options program rx off", "options program rx on",
                                          "options import as yam", "options import as stock" };
                items.clear();
                paint();
                view->collectLayout (items);
                juce::Rectangle<int> target;
                int count = 0;
                for (const auto& item : items)
                    if (item.kind == LayoutItem::button && item.layer > 0
                        && item.id.equalsIgnoreCase (pixel ? pixelIds[i] : panelIds[i]))
                    {
                        target = item.box;
                        ++count;
                    }
                if (count != 1 || target.isEmpty())
                {
                    std::printf ("FAIL: %s option %s has %d matching buttons\n", prefix.toRawUTF8(), pixelIds[i], count);
                    ++failures;
                    continue;
                }
                const auto at = target.getCentre();
                view->mouseDown (mouseAt (*view, at, at, false));
                view->mouseUp (mouseAt (*view, at, at, false));
                const bool rx = i != 0;
                const bool yam = i == 2;
                const bool ok = processor.receivesPrograms() == rx && processor.importsYam() == yam;
                std::printf ("%s: %s option %s activates exact setting\n", ok ? "PASS" : "FAIL", prefix.toRawUTF8(), pixelIds[i]);
                if (! ok) ++failures;
            }
            const auto clickOption = [&] (const char* pixelId, const char* panelId)
            {
                paint();
                items.clear();
                view->collectLayout (items);
                juce::Rectangle<int> target;
                int count = 0;
                for (const auto& item : items)
                    if (item.kind == LayoutItem::button && item.layer > 0
                        && item.id.equalsIgnoreCase (pixel ? pixelId : panelId))
                    {
                        target = item.box;
                        ++count;
                    }
                if (count != 1 || target.isEmpty())
                {
                    std::printf ("FAIL: %s option %s matches %d buttons\n", prefix.toRawUTF8(), pixelId, count);
                    ++failures;
                    return;
                }
                const auto at = target.getCentre();
                view->mouseDown (mouseAt (*view, at, at, false));
                view->mouseUp (mouseAt (*view, at, at, false));
            };
            const auto check = [&] (bool ok, const char* label)
            {
                std::printf ("%s: %s %s\n", ok ? "PASS" : "FAIL", prefix.toRawUTF8(), label);
                if (! ok) ++failures;
            };
            const auto layoutIs = [&] (bool all)
            {
                if (processor.allVoicesOnPart1() != all) return false;
                for (int v = 0; v < kNumVoices; ++v)
                    if (raw (voicePartId (v)) != (all ? 1 : 1 + v % 2)) return false;
                for (int p = 0; p < kNumParts; ++p)
                    if (raw (partChannelId (p)) != (all ? 0 : p + 1)) return false;
                return true;
            };
            processor.setExtra (AdditionId::VoiceRouting, true);
            processor.setAllVoicesOnPart1 (true);
            clickOption ("PARTS 1-2", "options voices on parts 1-2");
            check (layoutIs (false), "hardware split layout");
            processor.setExtra (AdditionId::VoiceRouting, false);
            clickOption ("PART 1", "options voices on part 1");
            check (layoutIs (false), "all-on-1 correctly gated");
            processor.setExtra (AdditionId::VoiceRouting, true);
            clickOption ("PART 1", "options voices on part 1");
            check (layoutIs (true), "all-on-1 layout");
            clickOption ("PARTS 1-2", "options voices on parts 1-2");
            check (layoutIs (false), "restored split layout");
            clickOption ("PARTS 1-6", "options voices on parts 1-6");
            {
                bool six = processor.voiceLayout() == AmbikaAudioProcessor::kLayoutParts16;
                for (int v = 0; v < kNumVoices; ++v) six = six && raw (voicePartId (v)) == v + 1;
                for (int p = 0; p < kNumParts; ++p) six = six && raw (partChannelId (p)) == p + 1;
                check (six, "six-part layout: voice n on part n, part n on channel n");
            }
            clickOption ("PARTS 1-2", "options voices on parts 1-2");
            check (layoutIs (false), "back from six parts to the split layout");
            processor.setExtra (AdditionId::VoiceRouting, false);
            const auto cardsAre = [&] (int value)
            {
                for (int v = 0; v < kNumVoices; ++v)
                    if (raw (voiceCardId (v)) != value) return false;
                return true;
            };
            clickOption ("SMR4", "options all cards smr4");
            clickOption ("2-POLE", "options smr4 jumper 2-pole");
            check (cardsAre (3), "all SMR4 2-pole");
            clickOption ("4-POLE", "options smr4 jumper 4-pole");
            check (cardsAre (2), "all SMR4 4-pole");
            clickOption ("SVF", "options all cards svf");
            check (cardsAre (0), "all SVF");
            writePng (paint(), dir.getChildFile (prefix + "yam-rx-options-restored.png"));
            show();
            processor.setExtrasMaster (false);
            show();
            writePng (paint(), dir.getChildFile (prefix + "yam-bypassed.png"));
            const bool bypassed = stored() == 39;
            if (panel)
            {
                panel->renderImage();
                const bool changed = panel->setAccessibleValue ("osc 1 shape", 2.0 / 44.0);
                processor.setExtrasMaster (true);
                if (!changed || stored() != 2) { std::printf ("FAIL: panel explicit stock choice: %d\n",stored()); ++failures; }
            }
            if (!(kept && stillKept && restored && bypassed)) ++failures;
            std::printf ("%s: %s retained YAM through off, list open, on and bypass\n",kept && stillKept && restored && bypassed ? "PASS":"FAIL",prefix.toRawUTF8());
        }
        std::printf ("YAM editor checks: %d failure(s)\n",failures);
        return failures ? 1 : 0;
    }

    if (argc > 2 && juce::String (argv[2]) == "--extras-check")
    {
        using namespace ambika_plugin;
        for (const auto& theme : { themes::pixel, themes::hardware })
        {
            shell->switchTheme (theme);
            const juce::String prefix = theme == themes::pixel ? "pixel-" : "panel-";
            auto* view = shell->view();
            auto* pixel = dynamic_cast<Editor*> (view);
            auto* panel = dynamic_cast<HardwarePanelView*> (view);
            if (! pixel && ! panel) return 1;
            if (panel) panel->setSizeQuarters (4, false);
            const auto paint = [&]() { return pixel ? pixel->paintedImage (2) : panel->renderImage(); };
            const auto show = [&](int page) { if (pixel) pixel->showPage (page); else panel->showPage (page, 0); };
            processor.setAllExtras (false);
            show (5);
            writePng (paint(), dir.getChildFile (prefix + "extras-default.png"));
            std::vector<LayoutItem> items;
            view->collectLayout (items);
            for (const auto& id : { AdditionId::LevelMatch, AdditionId::TunedWhistle, AdditionId::Unison, AdditionId::VoiceRouting })
            {
                const auto label = juce::String (additionInfo (id).label).toLowerCase();
                const auto paramId = additionHostId (id);
                processor.setAllExtras (false);
                paint();
                items.clear();
                view->collectLayout (items);
                juce::Rectangle<int> box;
                for (const auto& item : items)
                    if (item.kind == LayoutItem::button &&
                        (pixel ? item.group == "extras-toggles" && item.id == paramId
                               : item.group == "extras-buttons" && item.id == "extras " + label + " off"))
                        box = item.box;
                if (box.isEmpty()) { std::printf ("Missing %s %s\n", prefix.toRawUTF8(), label.toRawUTF8()); ++failures; continue; }
                const auto at = box.getCentre();
                view->mouseDown (mouseAt (*view, at, at, false));
                view->mouseUp (mouseAt (*view, at, at, false));
                writePng (paint(), dir.getChildFile (prefix + paramId + ".png"));
                const bool ok = processor.extrasMasterOn() && processor.extrasMask() == additionBit (id);
                std::printf ("%s: %s %s click activates only its EXTRA\n", ok ? "PASS" : "FAIL", prefix.toRawUTF8(), label.toRawUTF8());
                if (! ok) ++failures;
            }
            processor.setAllExtras (false);
            processor.setExtra (AdditionId::VoiceModes, true);
            processor.setExtra (AdditionId::Unison, true);
            setParameter (processor, kVoiceModeId, 2.0f);
            setParameter (processor, kUnisonId, 3.0f);
            show (2);
            writePng (paint(), dir.getChildFile (prefix + "multi-global-unison.png"));
        }
        std::printf ("EXTRAS editor checks: %d failure(s)\n", failures);
        return failures ? 1 : 0;
    }

    if (argc > 2 && juce::String (argv[2]) == "--skin-guides")
    {
        // For skin makers (docs/SKINNING.md): every page of both looks, drawn
        // as built in, at 1x and 1.5x (Panel) / 1x (Pixel), plus layout.json:
        // where every frame, title and control sits on each page, in 1x pixels.
        using namespace ambika_plugin;
        static const char* const names[] = { "synth", "mod", "multi", "library", "seq" };
        auto* root = new juce::DynamicObject();
        const auto itemsOf = [] (ThemeView& view, float scale)
        {
            std::vector<LayoutItem> items;
            view.collectLayout (items);
            juce::Array<juce::var> list;
            static const char* const kinds[] = { "frame", "frameHead", "table", "cell", "button", "plate", "knob", "bar",
                                                 "listCell", "led", "text", "popup", "popupEntry" };
            for (const auto& item : items)
            {
                if (item.kind == LayoutItem::cell || item.kind == LayoutItem::popupEntry
                    || (item.kind == LayoutItem::text && item.group != "frame-titles"))
                    continue;
                auto* o = new juce::DynamicObject();
                o->setProperty ("kind", kinds[item.kind]);
                o->setProperty ("group", item.group);
                o->setProperty ("id", item.id);
                const auto b = item.box.toFloat() / scale;
                o->setProperty ("x", juce::roundToInt (b.getX()));
                o->setProperty ("y", juce::roundToInt (b.getY()));
                o->setProperty ("w", juce::roundToInt (b.getWidth()));
                o->setProperty ("h", juce::roundToInt (b.getHeight()));
                list.add (juce::var (o));
            }
            return list;
        };
        shell->switchTheme (themes::hardware, false);
        auto* panel = dynamic_cast<HardwarePanelView*> (shell->view());
        auto* panelPages = new juce::DynamicObject();
        auto* panelLayoutPages = new juce::DynamicObject();
        for (int quarters : { 4, 6 })
        {
            panel->setSizeQuarters (quarters, false);
            for (int page = 0; page <= 4; ++page)
                for (int sub = 0; sub < 2; ++sub)
                {
                    panel->showPage (page, sub);
                    const auto name = juce::String (names[page]) + "-" + juce::String (sub + 1);
                    writePng (panel->renderImage(), dir.getChildFile ("panel-" + name + (quarters == 4 ? "_1x.png" : "_1h5x.png")));
                    if (quarters == 4)
                    {
                        panelPages->setProperty (name, itemsOf (*panel, 1.0f));
                        auto* placed = new juce::DynamicObject();
                        for (const auto& m : panel->sections())
                            placed->setProperty (m.id, juce::Array<juce::var> { m.src.getX(), m.src.getY() });
                        panelLayoutPages->setProperty (name, juce::var (placed));
                    }
                }
        }
        panel->setSizeQuarters (4, false);
        panel->showPage (0, 0);
        root->setProperty ("panel", juce::var (panelPages));
        shell->switchTheme (themes::pixel, false);
        auto* pixel = dynamic_cast<Editor*> (shell->view());
        auto* pixelPages = new juce::DynamicObject();
        auto* pixelLayoutPages = new juce::DynamicObject();
        pixel->setZoom (2, false);
        for (int page = 0; page <= 4; ++page)
        {
            pixel->showPage (page);
            writePng (pixel->paintedImage (2), dir.getChildFile ("pixel-" + juce::String (names[page]) + "_1x.png"));
            pixelPages->setProperty (names[page], itemsOf (*pixel, 1.0f));
            auto* placed = new juce::DynamicObject();
            for (const auto& m : pixel->sections())
                placed->setProperty (m.id, juce::Array<juce::var> { m.src.getX(), m.src.getY() });
            pixelLayoutPages->setProperty (names[page], juce::var (placed));
        }
        root->setProperty ("pixel", juce::var (pixelPages));
        // Starting layouts: every section where it is built in. Paste one as
        // "layout" into a skin.json and move things from there.
        const auto starter = [&dir] (const juce::String& file, int w, int h, juce::DynamicObject* pages)
        {
            auto* layout = new juce::DynamicObject();
            layout->setProperty ("width", w);
            layout->setProperty ("height", h);
            layout->setProperty ("pages", juce::var (pages));
            dir.getChildFile (file).replaceWithText (juce::JSON::toString (juce::var (layout)));
        };
        starter ("layout-panel.json", 1008, 648, panelLayoutPages);
        starter ("layout-pixel.json", 640, 400, pixelLayoutPages);
        dir.getChildFile ("layout.json").replaceWithText (juce::JSON::toString (juce::var (root)));
        std::printf ("skin guides written\n");
        return 0;
    }

    if (argc > 2 && juce::String (argv[2]) == "--skin-check")
    {
        // User skins (Skin.h): Panel is the default; an exported skin draws
        // exactly as the skin it came from; a skin's colours and same-size
        // pictures change the drawing, wrong-size pictures and unknown roles
        // fall back; NEXT steps through every skin.
        using namespace ambika_plugin;
        auto check = [&] (bool ok, const juce::String& what) {
            std::printf ("%s: %s\n", ok ? "PASS" : "FAIL", what.toRawUTF8());
            if (! ok) ++failures;
        };
        const auto same = [] (const juce::Image& a, const juce::Image& b)
        {
            if (a.getBounds() != b.getBounds()) return false;
            for (int y = 0; y < a.getHeight(); ++y)
                for (int x = 0; x < a.getWidth(); ++x)
                    if (a.getPixelAt (x, y) != b.getPixelAt (x, y)) return false;
            return true;
        };
        const auto paint = [&] (int quarters)
        {
            auto* view = shell->view();
            if (auto* panel = dynamic_cast<HardwarePanelView*> (view))
            {
                panel->setSizeQuarters (quarters, false);
                panel->showPage (0, 0);
                return panel->renderImage();
            }
            auto* pixel = dynamic_cast<Editor*> (view);
            pixel->showPage (0);
            return pixel->paintedImage (2);
        };
        {
            // A new user (no settings) gets Panel; a user who had picked the
            // Pixel theme before skins keeps Pixel.
            const auto kept = AmbikaAudioProcessor::userSettingsFile();
            const auto fresh = juce::File::createTempFile ("shambika-skin.settings");
            AmbikaAudioProcessor::userSettingsFile() = fresh;
            {
                AmbikaAudioProcessor first;
                check (first.skin() == skin::kPanelId && first.theme() == themes::hardware, "a new user gets the Panel skin");
            }
            fresh.replaceWithText ("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<PROPERTIES>\n  <VALUE name=\"theme\" val=\"pixel\"/>\n</PROPERTIES>\n");
            {
                AmbikaAudioProcessor upgraded;
                check (upgraded.skin() == skin::kPixelId && upgraded.theme() == themes::pixel, "a saved Pixel theme becomes the Pixel skin");
            }
            AmbikaAudioProcessor::userSettingsFile() = kept;
            fresh.deleteFile();
        }
        shell->switchSkin (skin::kPanelId, false);
        check (processor.skin() == skin::kPanelId && shell->view()->themeId() == themes::hardware, "PANEL selected");
        check (skin::available() == juce::StringArray ({ skin::kPanelId, skin::kPixelId }), "two built-in skins, no user skins yet");
        // Export round trips, Panel at 1x and 1.5x, Pixel.
        const auto panel1 = paint (4), panel15 = paint (6);
        writePng (panel1, dir.getChildFile ("panel.png"));
        const auto panelCopy = skin::exportCopy (*skin::load (skin::kPanelId));
        check (panelCopy == juce::String (skin::kUserPrefix) + "Panel copy", "EXPORT makes Skins/Panel copy");
        shell->switchSkin (panelCopy, false);
        check (processor.skin() == panelCopy && shell->view()->themeId() == themes::hardware, "the copy is shown");
        check (same (paint (4), panel1) && same (paint (6), panel15), "the exported Panel draws exactly as Panel (1x, 1.5x)");
        shell->switchSkin (skin::kPixelId, false);
        const auto pixel1 = paint (4);
        writePng (pixel1, dir.getChildFile ("pixel.png"));
        const auto pixelCopy = skin::exportCopy (*skin::load (skin::kPixelId));
        shell->switchSkin (pixelCopy, false);
        check (shell->view()->themeId() == themes::pixel && same (paint (4), pixel1), "the exported Pixel draws exactly as Pixel");
        check (skin::available().size() == 4, "both copies are listed");
        {
            juce::StringArray seen;
            auto id = juce::String (skin::kPanelId);
            for (int i = 0; i < 4; ++i) { seen.add (id); id = skin::nextId (id); }
            check (id == skin::kPanelId && seen == skin::available() && seen[1] == skin::kPixelId, "NEXT steps through every skin and wraps");
        }

        // Edit the Panel copy: an accent, a knob picture of the right size,
        // a key picture of the wrong size, an unknown role.
        const auto folder = skin::userFolder().getChildFile ("Panel copy");
        auto json = juce::JSON::parse (folder.getChildFile ("skin.json"));
        auto* colours = json.getProperty ("colours", {}).getDynamicObject();
        colours->setProperty ("accent", "#ff00ff");
        colours->setProperty ("tintWarm", "#205020");
        colours->setProperty ("nonsense", "#123456");
        folder.getChildFile ("skin.json").replaceWithText (juce::JSON::toString (json));
        {
            auto knob = juce::ImageFileFormat::loadFrom (folder.getChildFile ("images/knob_1x.png"));
            knob = knob.convertedToFormat (juce::Image::ARGB);
            juce::Graphics g (knob);
            g.setColour (juce::Colour (0xff20c0ff));
            for (int y = 0; y < knob.getHeight(); y += knob.getWidth())
                g.fillEllipse ((float) knob.getWidth() * 0.4f, (float) y + knob.getWidth() * 0.4f, knob.getWidth() * 0.2f, knob.getWidth() * 0.2f);
            folder.getChildFile ("images/knob_1x.png").deleteFile();
            juce::FileOutputStream out (folder.getChildFile ("images/knob_1x.png"));
            juce::PNGImageFormat().writeImageToStream (knob, out);
        }
        {
            juce::Image wrong (juce::Image::ARGB, 7, 7, true);
            folder.getChildFile ("images/key_1x.png").deleteFile();
            juce::FileOutputStream out (folder.getChildFile ("images/key_1x.png"));
            juce::PNGImageFormat().writeImageToStream (wrong, out);
        }
        shell->switchSkin (panelCopy, false);  // RELOAD
        const auto edited = paint (4);
        writePng (edited, dir.getChildFile ("panel-edited.png"));
        const auto loaded = skin::load (panelCopy);
        check (loaded->problems.size() == 1 && loaded->problems[0].contains ("nonsense"), "an unknown colour role is reported");
        int accentPixels = 0, knobPixels = 0;
        for (int y = 0; y < edited.getHeight(); ++y)
            for (int x = 0; x < edited.getWidth(); ++x)
            {
                const auto c = edited.getPixelAt (x, y).getARGB() & 0xffffffu;
                accentPixels += c == 0xff00ffu;
                knobPixels += c == 0x20c0ffu;
            }
        check (accentPixels > 0, "the skin's accent colour is drawn");
        check (knobPixels > 0, "the skin's knob picture is drawn");
        {
            // The wrong-size key fell back: a key's face matches Panel's.
            bool keysSame = true;
            std::vector<LayoutItem> items;
            shell->view()->collectLayout (items);
            int keys = 0;
            for (const auto& item : items)
                if (item.kind == LayoutItem::button && item.group.containsIgnoreCase ("key") && keys < 4)
                {
                    ++keys;
                    const auto r = item.box.reduced (item.box.getWidth() / 3, item.box.getHeight() / 3);
                    for (int y = r.getY(); y < r.getBottom(); ++y)
                        for (int x = r.getX(); x < r.getRight(); ++x)
                            keysSame = keysSame && edited.getPixelAt (x, y) == panel1.getPixelAt (x, y);
                }
            check (keys > 0 && keysSame, "a wrong-size picture falls back to the built-in one");
        }
        shell->switchSkin (skin::kPanelId, false);
        check (same (paint (4), panel1), "back to the built-in Panel");

        // A broken skin.json gives Panel, with the problem named.
        skin::userFolder().getChildFile ("Broken").createDirectory();
        skin::userFolder().getChildFile ("Broken/skin.json").replaceWithText ("{ not json");
        const auto broken = skin::load (juce::String (skin::kUserPrefix) + "Broken");
        check (broken->base == themes::hardware && broken->colours.empty() && ! broken->problems.isEmpty(), "a broken skin.json falls back to Panel");

        // A user skin on Pixel's look: an ink changes the drawing.
        const auto pixelFolder = skin::userFolder().getChildFile ("Pixel copy");
        auto pj = juce::JSON::parse (pixelFolder.getChildFile ("skin.json"));
        pj.getProperty ("colours", {}).getDynamicObject()->setProperty ("dark1", "#203040");
        {
            // Background art seen through one ink, and a lettering sheet.
            auto* options = new juce::DynamicObject();
            options->setProperty ("seeThrough", juce::Array<juce::var> { "dark1" });
            pj.getDynamicObject()->setProperty ("pixel", juce::var (options));
            juce::Image art (juce::Image::ARGB, Editor::canvasWidth, Editor::canvasHeight, false);
            art.clear (art.getBounds(), juce::Colour (0xff10e0a0));
            pixelFolder.getChildFile ("images/background_1x.png").deleteFile();
            juce::FileOutputStream out (pixelFolder.getChildFile ("images/background_1x.png"));
            juce::PNGImageFormat().writeImageToStream (art, out);
        }
        pixelFolder.getChildFile ("skin.json").replaceWithText (juce::JSON::toString (pj));
        shell->switchSkin (pixelCopy, false);
        const auto pixelEdited = paint (4);
        writePng (pixelEdited, dir.getChildFile ("pixel-edited.png"));
        check (! same (pixelEdited, pixel1), "a Pixel skin's ink is drawn");
        {
            int artPixels = 0;
            for (int y = 0; y < pixelEdited.getHeight(); ++y)
                for (int x = 0; x < pixelEdited.getWidth(); ++x)
                    artPixels += (pixelEdited.getPixelAt (x, y).getARGB() & 0xffffffu) == 0x10e0a0u;
            check (artPixels > 1000, "a Pixel skin's background shows through its see-through ink");
            check (skin::load (pixelCopy)->font != nullptr, "an exported skin carries its lettering sheet");
        }
        shell->view()->showOptions();
        writePng (paint (4), dir.getChildFile ("pixel-options.png"));
        shell->switchSkin (panelCopy, false);
        shell->view()->showOptions();
        if (auto* panel = dynamic_cast<HardwarePanelView*> (shell->view()))
            writePng (panel->renderImage(), dir.getChildFile ("panel-options.png"));
        for (int arg = 3; arg < argc; ++arg)
        {
            // The example skin shipped in the source (argv[3]): installs, loads
            // with no problems, and draws.
            const juce::File example { juce::String (argv[arg]) };
            const auto installed = skin::userFolder().getChildFile (example.getFileName());
            check (example.getChildFile ("skin.json").existsAsFile() && example.copyDirectoryTo (installed), example.getFileName() + " installs");
            const auto id = juce::String (skin::kUserPrefix) + example.getFileName();
            const auto loadedExample = skin::load (id);
            check (loadedExample->problems.isEmpty() && ! loadedExample->colours.empty(), example.getFileName() + " loads with no problems");
            shell->switchSkin (id, false);
            const auto shot = paint (4);
            writePng (shot, dir.getChildFile (example.getFileName() + ".png"));
            writePng (paint (6), dir.getChildFile (example.getFileName() + "-15x.png"));
            shell->view()->showOptions();
            if (auto* panel = dynamic_cast<HardwarePanelView*> (shell->view()))
                writePng (panel->renderImage(), dir.getChildFile (example.getFileName() + "-options.png"));
            if (auto* panel = dynamic_cast<HardwarePanelView*> (shell->view()))
                for (int page = 1; page <= 4; ++page)
                {
                    panel->setSizeQuarters (4, false);
                    panel->showPage (page, 0);
                    writePng (panel->renderImage(), dir.getChildFile (example.getFileName() + "-page" + juce::String (page) + ".png"));
                }
            check (! same (shot, panel1), example.getFileName() + " draws");
        }
        {
            // The test layout (tests/skins/Layout): every section moved, and
            // still played by the mouse where it now is.
            const juce::String layoutId = juce::String (skin::kUserPrefix) + "Layout";
            shell->switchSkin (layoutId, false);
            auto* hw = dynamic_cast<HardwarePanelView*> (shell->view());
            check (hw != nullptr && hw->layoutRefusal().isEmpty() && hw->rasterSize() == juce::Point<int> (1260, 680),
                   "the test layout is accepted, window 1260 x 680");
            hw->setSizeQuarters (4, false);
            hw->showPage (0, 0);
            hw->renderImage();
            std::vector<LayoutItem> items;
            hw->collectLayout (items);
            const auto find = [&items] (LayoutItem::Kind kind, const juce::String& id)
            {
                for (const auto& item : items)
                    if (item.kind == kind && item.id == id)
                        return item.box;
                return juce::Rectangle<int>();
            };
            // Drag CUTOFF up at its new place.
            auto* cutoff = processor.parameters().getParameter ("filter_cutoff");
            const auto knobBox = find (LayoutItem::knob, "filter_cutoff");
            const float before = cutoff->getValue();
            const auto at = hw->toWindow (knobBox.getCentre());
            check (! knobBox.isEmpty() && at != knobBox.getCentre(), "CUTOFF has moved");
            hw->mouseDown (mouseAt (*hw, at, at, false));
            hw->mouseDrag (mouseAt (*hw, at - juce::Point<int> (0, 40), at, true));
            hw->mouseUp (mouseAt (*hw, at - juce::Point<int> (0, 40), at, true));
            check (cutoff->getValue() > before, "dragging CUTOFF where the layout puts it turns it up");
            // The MOD page key at its new place.
            hw->renderImage();
            items.clear();
            hw->collectLayout (items);
            juce::Rectangle<int> modKey;
            for (const auto& item : items)
                if (item.kind == LayoutItem::button && item.id.containsIgnoreCase ("mod") && item.box.getY() > 500)
                    modKey = item.box;
            const auto keyAt = hw->toWindow (modKey.getCentre());
            hw->mouseDown (mouseAt (*hw, keyAt, keyAt, false));
            hw->mouseUp (mouseAt (*hw, keyAt, keyAt, false));
            hw->renderImage();
            check (! modKey.isEmpty() && hw->debugState().contains ("page=1."), "the MOD key where the layout puts it opens MOD");
            writePng (hw->renderImage(), dir.getChildFile ("layout-mod.png"));
            for (int page : { 2, 3, 4 })
            {
                hw->showPage (page, 0);
                writePng (hw->renderImage(), dir.getChildFile ("layout-page" + juce::String (page) + ".png"));
            }
            hw->showPage (4, 1);
            writePng (hw->renderImage(), dir.getChildFile ("layout-page4-2.png"));
            hw->showPage (0, 0);
            hw->showOptions();
            writePng (hw->renderImage(), dir.getChildFile ("layout-options.png"));
            hw->showPage (0, 0);
            hw->openListFor ("osc1_shape");
            writePng (hw->renderImage(), dir.getChildFile ("layout-list.png"));
            hw->closeList();
            hw->setSizeQuarters (6, false);
            hw->showPage (0, 0);
            const auto big = hw->renderImage();
            check (big.getWidth() == 1890 && big.getHeight() == 1020, "the layout at 1.5x is 1890 x 1020");
            writePng (big, dir.getChildFile ("layout-15x.png"));
            hw->setSizeQuarters (4, false);
        }
        {
            // Layouts that would hide something are refused, with the reason,
            // and Panel is shown.
            const auto refusalFor = [&] (const juce::String& name, std::function<void (juce::DynamicObject&)> edit)
            {
                const auto folder = skin::userFolder().getChildFile (name);
                skin::exportTo (*skin::load (juce::String (skin::kUserPrefix) + "Layout"), folder, name);
                auto json = juce::JSON::parse (folder.getChildFile ("skin.json"));
                edit (*json.getProperty ("layout", {}).getDynamicObject());
                folder.getChildFile ("skin.json").replaceWithText (juce::JSON::toString (json));
                shell->switchSkin (juce::String (skin::kUserPrefix) + name, false);
                auto* view = dynamic_cast<HardwarePanelView*> (shell->view());
                return view != nullptr ? view->layoutRefusal() : juce::String ("no panel view");
            };
            const auto missing = refusalFor ("No OSC 1", [] (juce::DynamicObject& l)
            {
                l.getProperty ("pages").getDynamicObject()->getProperty ("synth").getDynamicObject()->removeProperty ("OSC 1");
            });
            check (missing.contains ("OSC 1") && missing.contains ("no place"), "a section left out is refused: " + missing);
            const auto over = refusalFor ("Overlap", [] (juce::DynamicObject& l)
            {
                l.getProperty ("pages").getDynamicObject()->getProperty ("synth").getDynamicObject()->setProperty ("OSC 2", juce::Array<juce::var> { 70, 170 });
            });
            check (over.contains ("covers"), "sections over each other are refused: " + over);
            const auto off = refusalFor ("Off", [] (juce::DynamicObject& l)
            {
                l.getProperty ("modules").getDynamicObject()->setProperty ("PROGRAM", juce::Array<juce::var> { 1200, 544 });
            });
            check (off.contains ("off the window"), "a section off the window is refused: " + off);
            auto* view = dynamic_cast<HardwarePanelView*> (shell->view());
            check (view != nullptr && view->rasterSize() == HardwarePanelView::sizeAt (4), "a refused skin shows Panel");
        }
        {
            // Pixel takes a layout too: every section moved 60 right, 40 down
            // in a 760 x 480 window, still played where it is shown.
            shell->switchSkin (skin::kPixelId, false);
            auto* built = dynamic_cast<Editor*> (shell->view());
            built->setZoom (2, false);
            auto* pagesObject = new juce::DynamicObject();
            const juce::var pagesHeld (pagesObject);
            static const char* const pageNames[] = { "synth", "mod", "multi", "library", "seq" };
            for (int page = 0; page <= 4; ++page)
            {
                built->showPage (page);
                built->renderCanvas();
                auto* placed = new juce::DynamicObject();
                for (const auto& m : built->sections())
                    placed->setProperty (m.id, juce::Array<juce::var> { m.src.getX() + 60, m.src.getY() + 40 });
                pagesObject->setProperty (pageNames[page], juce::var (placed));
            }
            built->showPage (0);
            const auto writeSkin = [&] (const juce::String& name, std::function<void (juce::DynamicObject&)> edit)
            {
                auto* layout = new juce::DynamicObject();
                layout->setProperty ("width", 760);
                layout->setProperty ("height", 480);
                layout->setProperty ("pages", juce::JSON::parse (juce::JSON::toString (pagesHeld)));
                if (edit) edit (*layout);
                auto* root = new juce::DynamicObject();
                root->setProperty ("name", name);
                root->setProperty ("base", "pixel");
                root->setProperty ("layout", juce::var (layout));
                const auto folder = skin::userFolder().getChildFile (name);
                folder.createDirectory();
                folder.getChildFile ("skin.json").replaceWithText (juce::JSON::toString (juce::var (root)));
                shell->switchSkin (juce::String (skin::kUserPrefix) + name, false);
                return dynamic_cast<Editor*> (shell->view());
            };
            auto* px = writeSkin ("Pixel moved", {});
            check (px != nullptr && px->layoutRefusal().isEmpty(), "a Pixel layout is accepted: " + (px != nullptr ? px->layoutRefusal() : juce::String()));
            if (px != nullptr)
            {
                px->setZoom (2, false);
                check (px->rasterSize() == juce::Point<int> (760, 480), "the Pixel layout's window is 760 x 480");
                px->showPage (0);
                px->renderCanvas();
                std::vector<LayoutItem> items;
                px->collectLayout (items);
                juce::Rectangle<int> knobBox, modKey;
                juce::String knobId;
                for (const auto& item : items)
                {
                    if (item.kind == LayoutItem::knob && item.layer == 0 && item.id.containsIgnoreCase ("cutoff") && knobBox.isEmpty())
                        { knobBox = item.box; knobId = item.id; }
                    if (item.kind == LayoutItem::button && item.layer == 0 && item.id == "MOD")
                        modKey = item.box;
                }
                auto* cutoff = processor.parameters().getParameter (knobId);
                check (cutoff != nullptr && ! modKey.isEmpty(), "Pixel CUTOFF and MOD found");
                if (cutoff != nullptr)
                {
                    const float before = cutoff->getValue();
                    const auto at = px->toWindow (knobBox.getCentre());
                    check (at == knobBox.getCentre() + juce::Point<int> (60, 40), "Pixel CUTOFF is shown moved");
                    px->mouseDown (mouseAt (*px, at, at, false));
                    px->mouseDrag (mouseAt (*px, at - juce::Point<int> (0, 30), at, true));
                    px->mouseUp (mouseAt (*px, at - juce::Point<int> (0, 30), at, true));
                    check (cutoff->getValue() > before, "dragging Pixel CUTOFF where the layout puts it turns it up");
                }
                writePng (px->paintedImage (2), dir.getChildFile ("pixel-layout.png"));
                const auto keyAt = px->toWindow (modKey.getCentre());
                px->mouseDown (mouseAt (*px, keyAt, keyAt, false));
                px->mouseUp (mouseAt (*px, keyAt, keyAt, false));
                px->renderCanvas();
                check (px->debugState().startsWith ("page=1"), "the Pixel MOD key where the layout puts it opens MOD");
                writePng (px->paintedImage (2), dir.getChildFile ("pixel-layout-mod.png"));
                px->showOptions();
                writePng (px->paintedImage (2), dir.getChildFile ("pixel-layout-options.png"));
                px->showPage (0);
                px->renderCanvas();
            }
            auto* refused = writeSkin ("Pixel no OSC 1", [] (juce::DynamicObject& l)
            {
                l.getProperty ("pages").getDynamicObject()->getProperty ("synth").getDynamicObject()->removeProperty ("OSC 1");
            });
            check (refused != nullptr && refused->layoutRefusal().contains ("OSC 1"), "a Pixel layout missing a section is refused: "
                   + (refused != nullptr ? refused->layoutRefusal() : juce::String()));
            if (refused != nullptr)
            {
                refused->setZoom (2, false);
                check (refused->rasterSize() == juce::Point<int> (640, 400), "a refused Pixel layout shows Pixel");
            }
        }
        {
            // PART COLOURS (OPTIONS, off by default): the display and part keys
            // in each part's colour, on Panel and Pixel.
            check (! processor.partColours(), "part colours are off by default");
            shell->switchSkin (skin::kPanelId, false);
            const auto plain = paint (4);
            processor.setPartColours (true);
            processor.setEditedPart (2);
            shell->switchSkin (skin::kPanelId, false);
            const auto coloured = paint (4);
            check (! same (plain, coloured), "Panel draws part colours");
            const auto lcdHas = [] (const juce::Image& im, juce::Colour c)
            {
                for (int y = 50; y < 110; ++y)
                    for (int x = 200; x < 790; ++x)
                        if (im.getPixelAt (x, y).getPixelARGB().getNativeARGB() == c.getPixelARGB().getNativeARGB())
                            return true;
                return false;
            };
            check (lcdHas (coloured, juce::Colour (0xfff0647a)), "Panel's display is in part 3's colour (coral)");
            writePng (coloured, dir.getChildFile ("panel-part-colours.png"));
            shell->switchSkin (skin::kPixelId, false);
            auto* px = dynamic_cast<Editor*> (shell->view());
            px->renderCanvas();
            check (px->currentPalette().argb (pixel::VON) == 0xfff0647a, "Pixel's display is in part 3's colour");
            writePng (px->paintedImage (4), dir.getChildFile ("pixel-part-colours.png"));
            processor.setEditedPart (4);
            px->renderCanvas();
            check (px->currentPalette().argb (pixel::VON) == 0xff6cb8ff, "Pixel's display follows the edited part (part 5, sky)");
            processor.setPartColours (false);
            processor.setEditedPart (0);
            px->renderCanvas();
            check (px->currentPalette().argb (pixel::VON) == pixel::defaultArgb (pixel::VON), "part colours off: the usual display");
        }
        shell->switchSkin (skin::kPanelId, false);
        std::printf ("skin checks: %d failure(s)\n", failures);
        return failures ? 1 : 0;
    }

    if (argc > 2 && juce::String (argv[2]) == "--pole-check")
    {
        using namespace ambika_plugin;
        // Render the actual closed card selector in both themes. No mockups.
        for (const auto& theme : { themes::pixel, themes::hardware })
        {
            shell->switchTheme (theme);
            for (int mode = 0; mode < 4; ++mode)
            {
                const int values[4] = { 0, 2, 3, 2 };
                for (int v = 0; v < kNumVoices; ++v)
                {
                    setParameter (processor, voicePartId (v), 1.0f);
                    setParameter (processor, voiceCardId (v), (float) (mode == 3 && v == 0 ? 3 : values[mode]));
                }
                const char* names[] = { "svf", "smr4p", "smr2p", "mixed" };
                const auto file = dir.getChildFile (juce::String (theme == themes::pixel ? "pixel-" : "panel-") + names[mode] + ".png");
                if (auto* pixel = dynamic_cast<Editor*> (shell->view()))
                {
                    pixel->showPage (0);
                    writePng (pixel->paintedImage (2), file);
                }
                else if (auto* panel = dynamic_cast<HardwarePanelView*> (shell->view()))
                {
                    panel->setSizeQuarters (4, false);
                    panel->showPage (0, 0);
                    writePng (panel->renderImage(), file);
                }
                else return 1;
                if (! file.existsAsFile()) return 1;
            }
        }
        std::puts ("POLE SELECTOR: eight actual editor renders written");
        return 0;
    }
    // The historical general snapshot exercises extras explicitly.
    processor.setAllExtras (true);
    processor.setExtra (ambika_plugin::AdditionId::TunedWhistle, false);
    if (shell->getWidth() != editor->preferredSize().x || shell->getHeight() != editor->preferredSize().y)
    {
        std::printf ("editor size %d x %d does not match the zoom\n", shell->getWidth(), shell->getHeight());
        ++failures;
    }

    // A second press of EXTRAS returns to the page it was pressed on.
    {
        editor->showPage (4);
        editor->toggleExtras();
        const int inExtras = editor->currentPage();
        editor->toggleExtras();
        const int afterKey = editor->currentPage();
        if (inExtras != ambika_plugin::page_model::kExtras || afterKey != 4)
        {
            std::printf ("pixel: EXTRAS does not toggle back (%d, %d)\n", inExtras, afterKey);
            ++failures;
        }
        editor->showPage (0);
    }

    // Synth page: default focus, then the detailed line after an edit, then
    // each scope.
    editor->showPage (0);
    snapshot (*editor, dir, "synth");
    editor->focusParameter ("filter_cutoff", true);
    snapshot (*editor, dir, "synth-filter-edit");
    editor->focusParameter ("env1_attack");
    snapshot (*editor, dir, "synth-envelope");
    editor->focusParameter ("lfo2_shape");
    snapshot (*editor, dir, "synth-lfo");
    editor->focusParameter ("mix_balance");
    snapshot (*editor, dir, "synth-mixer");

    // UA-082: all 14 modulation slots on one page; slot 14 is the mod-wheel slot.
    setParameter (processor, "mod1_amount", 40.0f);
    setParameter (processor, "mod2_amount", -25.0f);
    setParameter (processor, "mod10_amount", 63.0f);
    editor->showPage (1);
    editor->selectSlot (0);
    snapshot (*editor, dir, "mod-all-slots-first");
    editor->selectSlot (13);
    snapshot (*editor, dir, "mod-all-slots-last");
    // Each cascading list: its first level, then one group opened beside it.
    editor->showList ("mod14_source");
    snapshot (*editor, dir, "mod-list-source");
    editor->showListCategory (1);
    snapshot (*editor, dir, "mod-list-source-group");
    editor->showList ("mod14_destination");
    snapshot (*editor, dir, "mod-list-destination");
    editor->showListCategory (2);
    snapshot (*editor, dir, "mod-list-destination-group");
    editor->showPage (0);
    editor->showList ("osc1_shape");
    snapshot (*editor, dir, "osc-shape-list");
    editor->showListCategory (1);
    snapshot (*editor, dir, "osc-shape-list-group");
    editor->showList ("lfo1_shape");
    snapshot (*editor, dir, "lfo-shape-list");
    editor->showListCategory (1);
    snapshot (*editor, dir, "lfo-shape-list-group");
    editor->showPage (0);
    if (auto* card = processor.parameters().getParameter (ambika_plugin::voiceCardId (0)))
    {
        // Voice 1 on an SMR4 card: its settings list (the jumper).
        const float keptCard = card->getValue();
        card->setValueNotifyingHost (card->convertTo0to1 (2.0f));
        editor->showPage (2);
        editor->showCardSettings (0);
        snapshot (*editor, dir, "card-settings-list");
        card->setValueNotifyingHost (keptCard);
    }
    {
        // The FILTER head's mixed CARD selection and list.
        const MixedPartCards mixed (processor);
        editor->showPage (0);
        snapshot (*editor, dir, "synth-part-cards");
        editor->showPartCards (ambika_plugin::page_model::kPartCard);
        snapshot (*editor, dir, "part-card-list");
    }
    editor->showPage (1);
    editor->focusParameter ("modifier2_operator");
    snapshot (*editor, dir, "mod-modifier");

    // Seq page: an arpeggio running, a sequence ramp, a pattern with rests,
    // a tie and varied velocities.
    setParameter (processor, "arp_mode", 1.0f);
    setParameter (processor, "arp_pattern", 5.0f);
    for (int i = 1; i <= 16; ++i)
    {
        const juce::String n (i);
        setParameter (processor, "seq1_step" + n, (float) (i * 15));
        setParameter (processor, "seq2_step" + n, (float) ((i * 97) % 256));
        setParameter (processor, "pattern_note" + n, (float) (48 + (i * 5) % 24));
        setParameter (processor, "pattern_velocity" + n, (float) (40 + (i * 23) % 88));
        setParameter (processor, "pattern_gate" + n, i % 5 == 0 ? 0.0f : 1.0f);
        setParameter (processor, "pattern_legato" + n, i == 3 || i == 12 ? 1.0f : 0.0f);
    }
    setParameter (processor, "seq2_steps", 12.0f);
    juce::MidiBuffer arpChord;
    for (int note : { 48, 52, 55 })
        arpChord.addEvent (juce::MidiMessage::noteOn (1, note, (juce::uint8) 100), 0);
    render (processor, arpChord);
    editor->showPage (4);
    snapshot (*editor, dir, "seq");
    editor->focusParameter ("pattern_note3", true);
    snapshot (*editor, dir, "seq-pattern-edit");
    setParameter (processor, "arp_mode", 0.0f);

    editor->showPage (2);
    snapshot (*editor, dir, "multi");

    // Two parts: voices 1-3 on part 1, 4-6 on part 2, a different patch on
    // part 2, part 2 from C3 up.
    for (int v = 0; v < 6; ++v)
        setParameter (processor, ambika_plugin::voicePartId (v), v < 3 ? 1.0f : 2.0f);
    setParameter (processor, ambika_plugin::kVoiceModeId, 1.0f);  // cyclic
    setParameter (processor, ambika_plugin::kUnisonId, 2.0f);
    setParameter (processor, "p2_osc1_waveform", 21.0f);
    setParameter (processor, "p2_filter_mode", 1.0f);
    setParameter (processor, "p2_filter_resonance", 50.0f);
    setParameter (processor, "p2_env1_attack", 60.0f);
    setParameter (processor, ambika_plugin::partKeyLowId (1), 60.0f);
    juce::MidiBuffer twoParts;
    twoParts.addEvent (juce::MidiMessage::noteOn (1, 48, (juce::uint8) 100), 0);
    twoParts.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100), 0);
    render (processor, twoParts);
    snapshot (*editor, dir, "multi-2parts");

    // Filter cards: voice 2 a hardware 4P, voice 3 an SMR4, voice 6 an SMR4 with the 2-pole jumper.
    setParameter (processor, ambika_plugin::voiceCardId (1), 1.0f);
    setParameter (processor, ambika_plugin::voiceCardId (2), 2.0f);
    setParameter (processor, ambika_plugin::voiceCardId (5), 3.0f);
    editor->showPage (2);
    snapshot (*editor, dir, "multi-cards");
    editor->focusParameter (ambika_plugin::voiceCardId (1), true);
    snapshot (*editor, dir, "multi-cards-edit");
    for (int v = 0; v < 6; ++v)
        setParameter (processor, ambika_plugin::voiceCardId (v), 0.0f);

    editor->editPart (1);
    editor->showPage (0);
    editor->focusParameter ("osc1_shape");
    snapshot (*editor, dir, "synth-part2");

    // Part 2 with a resonant low-pass on the filter graph.
    setParameter (processor, "p2_filter_mode", 0.0f);
    setParameter (processor, "p2_filter_cutoff", 60.0f);
    setParameter (processor, "p2_filter_resonance", 45.0f);
    editor->focusParameter ("filter_cutoff");
    snapshot (*editor, dir, "synth-filter");

    // Presets: a few saved sounds.
    auto& presets = processor.presets();
    presets.save (0, "Warm Saw Keys", { "Keys", "Poly" }, "eureka", "Default-ish saw, slow filter.", true);
    presets.save (1, "Vox Choir", { "Vocal", "Pad" }, "eureka", "Male formant wavetable through the BP filter.", true);
    presets.save (2, "Acid Line", { "Bass", "Mono", "acid" }, "someone", {}, true);
    presets.save (3, "Glass Bell", { "Bell", "FX" }, {}, {}, true);
    presets.saveMulti ("Split Setup", { "Keys" }, "eureka", "Keys below C3, choir above.", true);
    setParameter (processor, "p2_filter_resonance", 30.0f);
    editor->showPage (3);
    snapshot (*editor, dir, "presets");

    // The section header looks, on the synth page.
    editor->showPage (0);
    editor->focusParameter ("osc1_shape");
    for (int style = 0; style < 10; ++style)
    {
        editor->setHeaderStyle (style);
        snapshot (*editor, dir, "header-style-" + juce::String (style));
    }

    // Comparison sheet of the header options, written beside the snapshot
    // directory. The purple row recolours the navy ink, so it is a mock-up
    // outside the 16-colour palette.
    {
        struct Option { int style; const char* label; bool purple; };
        static const Option options[] = {
            { 2, "1  Navy, white text (current)", false },
            { 3, "2  Wood brown, gold text", false },
            { 4, "3  Dark teal, bright teal text", false },
            { 5, "4  Dark red, white text", false },
            { 6, "5  Silver, black text", false },
            { 7, "6  Silver, dark red text", false },
            { 8, "7  Silkscreen: plain band, white text, red rule", false },
            { 2, "8  Royal purple, white text (would replace navy in the palette)", true },
            { 9, "9  Bright red, white text", false } };
        const int count = (int) std::size (options);
        const int cropY = 132, cropH = 220, labelH = 24, w = Editor::canvasWidth * 2;
        juce::Image sheet (juce::Image::ARGB, w, count * (cropH + labelH), true, juce::SoftwareImageType());
        {
            juce::Graphics g (sheet);
            g.fillAll (juce::Colours::black);
            g.setFont (16.0f);
            for (int i = 0; i < count; ++i)
            {
                editor->setHeaderStyle (options[i].style);
                auto image = editor->renderCanvas().toImage (4);
                if (options[i].purple)
                    for (int y = cropY; y < cropY + cropH; ++y)
                        for (int x = 0; x < w; ++x)
                            if (image.getPixelAt (x, y) == juce::Colour (0xff000080))
                                image.setPixelAt (x, y, juce::Colour (0xff4a1090));
                const int top = i * (cropH + labelH);
                g.setColour (juce::Colours::white);
                g.drawText (options[i].label, 8, top, w - 16, labelH, juce::Justification::centredLeft);
                g.drawImage (image, 0, top + labelH, w, cropH, 0, cropY, w, cropH);
            }
        }
        const auto optionsDir = dir.getSiblingFile ("header-options");
        optionsDir.createDirectory();
        writePng (sheet, optionsDir.getChildFile ("sheet.png"));
    }

    // Full-page mock-ups of the red and silver looks. Each shows the page with
    // the logo on a panel in the header colour and, under it, the top strip
    // with the other logo treatment (letters in the header colour on black).
    {
        struct Mock { int style; const char* file; const char* label; const char* other; };
        static const Mock mocks[] = {
            { 5, "mock-dark-red.png", "Dark red headers, white text.  Logo A: white letters on a dark red panel", "Logo B: red letters on black" },
            { 9, "mock-bright-red.png", "Bright red headers, white text.  Logo A: white letters on a red panel", "Logo B: red letters on black" },
            { 6, "mock-silver.png", "Silver headers, black text.  Logo A: black letters on a silver panel", "Logo B: silver letters on black (the logo as it is now)" } };
        const int w = Editor::canvasWidth * 2, pageH = Editor::canvasHeight * 2, stripH = 232, labelH = 24;
        const auto optionsDir = dir.getSiblingFile ("header-options");
        for (const auto& mock : mocks)
        {
            juce::Image out (juce::Image::ARGB, w, labelH + pageH + labelH + stripH, true, juce::SoftwareImageType());
            {
                juce::Graphics g (out);
                g.fillAll (juce::Colours::black);
                g.setFont (16.0f);
                g.setColour (juce::Colours::white);
                editor->setHeaderStyle (mock.style);
                editor->setLogoVariant (0);
                g.drawText (mock.label, 8, 0, w - 16, labelH, juce::Justification::centredLeft);
                g.drawImageAt (editor->renderCanvas().toImage (4), 0, labelH);
                editor->setLogoVariant (1);
                g.drawText (mock.other, 8, labelH + pageH, w - 16, labelH, juce::Justification::centredLeft);
                g.drawImage (editor->renderCanvas().toImage (4), 0, labelH + pageH + labelH, w, stripH, 0, 0, w, stripH);
            }
            writePng (out, optionsDir.getChildFile (mock.file));
        }
        {
            juce::Image out (juce::Image::ARGB, w, labelH + pageH + labelH + stripH, true, juce::SoftwareImageType());
            juce::Graphics g (out);
            g.fillAll (juce::Colours::black);
            g.setFont (16.0f);
            g.setColour (juce::Colours::white);
            editor->setHeaderStyle (5);
            editor->setLogoVariant (3);
            g.drawText ("Dark red headers.  Logo D: silver letters on black (default)", 8, 0, w - 16, labelH, juce::Justification::centredLeft);
            g.drawImageAt (editor->renderCanvas().toImage (4), 0, labelH);
            editor->setLogoVariant (2);
            g.drawText ("Logo C: white letters on black", 8, labelH + pageH, w - 16, labelH, juce::Justification::centredLeft);
            g.drawImage (editor->renderCanvas().toImage (4), 0, labelH + pageH + labelH, w, stripH, 0, 0, w, stripH);
            writePng (out, optionsDir.getChildFile ("mock-logo-silver.png"));
        }
        editor->setLogoVariant (3);
    }
    editor->setHeaderStyle (5);

    // Character display size options, as one labelled comparison sheet of the top bar.
    {
        namespace px = ambika_plugin::pixel;
        editor->showPage (0);
        const auto& live = editor->renderCanvas();
        px::Canvas plate (Editor::canvasWidth, Editor::canvasHeight);
        plate.plate();
        constexpr int stripH = 108, labelH = 14;
        const juce::String d = juce::String::charToString (px::kDelimiter);
        const juce::String readout = "shap  saw" + d + "parm    0" + d + "rang    0" + d + "tune    0";
        const juce::String message = "saved: warm analog brass ensemble";
        const juce::String name = "p2 warm analog brass ensemble*", tags = "brass, pad, poly, vintage, ensemble";

        auto strip = [&] (const juce::String& label, int option)
        {
            px::Canvas c (Editor::canvasWidth, labelH + stripH);
            for (int y = 0; y < stripH; ++y)
                for (int x = 0; x < Editor::canvasWidth; ++x)
                    c.put (x, labelH + y, live.at (x, y));
            c.fill (0, 0, Editor::canvasWidth, labelH, px::BLK);
            c.text7 (label, 6, 4, px::WH);
            auto restore = [&] (int x0, int y0, int w, int h)
            {
                for (int y = y0; y < y0 + h; ++y)
                    for (int x = x0; x < x0 + w; ++x)
                        c.put (x, labelH + y, plate.at (x, y));
            };
            const int o = labelH;
            if (option == 0)  // B: as built now
            {
                c.fill (131, o + 21, 239, 16, px::BLK);
                c.vfd (131, o + 21, readout, message, 40);
                c.fill (395, o + 21, 227, 16, px::BLK);
                c.vfd (395, o + 21, name, tags, 38);
            }
            else
            {
                restore (118, 4, 522, 50);
                c.well (122, o + 8, 508, 42);
                c.fill (126, o + 12, 500, 34, px::BLK);
                c.vfd (137, o + 13, readout, message, 40, 2);
                if (option == 1)  // A: small logo, narrow program window under it
                {
                    restore (0, 4, 118, 50);
                    c.well (10, o + 8, 106, 16);
                    c.fill (12, o + 10, 102, 12, px::BLK);
                    c.logo (40, o + 10, 1, 0);
                    c.well (10, o + 26, 106, 24);
                    c.fill (12, o + 28, 102, 20, px::BLK);
                    c.vfd (15, o + 30, name.substring (0, 16), tags.substring (0, 16), 16);
                }
                else  // C: no program window; the name goes in the PROGRAM caption
                {
                    auto caption = name.toUpperCase();
                    while (px::Canvas::width7 (caption) > 146)
                        caption = caption.dropLastCharacters (1);
                    c.headerBand (326, o + 92, 154, px::Canvas::width7 (caption) + 4, 5);
                    c.text7 (caption, 330, o + 94, px::WH);
                }
            }
            return c.toImage (4);
        };

        std::vector<juce::Image> strips;
        const auto before = juce::ImageFileFormat::loadFrom (dir.getSiblingFile ("before").getChildFile ("synth-2x.png"));
        if (before.isValid())
        {
            px::Canvas label (Editor::canvasWidth, labelH);
            label.fill (0, 0, Editor::canvasWidth, labelH, px::BLK);
            label.text7 ("BEFORE: LAST COMMIT (SMALLER KNOBS AND LETTERING)", 6, 4, px::WH);
            juce::Image img (juce::Image::RGB, 1280, (labelH + stripH) * 2, true);
            juce::Graphics g (img);
            g.drawImageAt (label.toImage (4), 0, 0);
            g.drawImage (before, 0, labelH * 2, 1280, stripH * 2, 0, 0, 1280, stripH * 2);
            strips.push_back (img);
        }
        strips.push_back (strip ("B: KEEP THE DISPLAY TEXT SIZE (BUILT NOW)", 0));
        strips.push_back (strip ("A: DOUBLE THE DISPLAY - SMALL LOGO, 16-COLUMN PROGRAM WINDOW UNDER IT", 1));
        strips.push_back (strip ("C: DOUBLE THE DISPLAY - NO PROGRAM WINDOW, NAME IN THE PROGRAM CAPTION", 2));
        int h = 0;
        for (auto& s : strips)
            h += s.getHeight() + 8;
        juce::Image sheet (juce::Image::RGB, 1280, h, true);
        {
            juce::Graphics g (sheet);
            g.fillAll (juce::Colours::black);
            int y = 0;
            for (auto& s : strips)
            {
                g.drawImageAt (s, 0, y);
                y += s.getHeight() + 8;
            }
        }
        const auto displayDir = dir.getParentDirectory().getSiblingFile ("display-options");
        displayDir.createDirectory();
        writePng (sheet, displayDir.getChildFile ("sheet.png"));
    }

    // YAM oscillators: yam_csaw (notch) on osc 1, yam_square with PWM on osc 2.
    setParameter (processor, "p2_osc1_waveform", 43.0f);  // yam_csaw
    setParameter (processor, "p2_osc1_parameter", 70.0f);
    setParameter (processor, "p2_osc2_waveform", 38.0f);  // yam_square
    setParameter (processor, "p2_osc2_parameter", 60.0f);
    snapshot (*editor, dir, "synth-yam");
    editor->showPage (0);
    editor->showSaveDialog();
    snapshot (*editor, dir, "save-dialog");
    editor->showSaveMultiDialog();
    snapshot (*editor, dir, "save-multi-dialog");
    editor->showOptions();
    snapshot (*editor, dir, "options");

    // The EXTRAS page: all on, a mix with PAN MOD in focus, and the hardware.
    editor->hideOptions();
    editor->showPage (5);
    snapshot (*editor, dir, "extras");
    processor.setExtra (ambika_plugin::AdditionId::Unison, false);
    processor.setExtra (ambika_plugin::AdditionId::Yam, false);
    editor->focusParameter (ambika_plugin::additionHostId (ambika_plugin::AdditionId::PanMod));
    snapshot (*editor, dir, "extras-mixed");
    processor.setExtrasMaster (false);
    editor->showPage (5);
    snapshot (*editor, dir, "extras-hardware");
    editor->showPage (2);
    snapshot (*editor, dir, "multi-hardware");
    processor.setAllExtras (true);
    processor.setExtra (ambika_plugin::AdditionId::TunedWhistle, false);
    editor->showPage (0);

    // Colours popup, in its own folder: the wheel and swatches are outside
    // the 16 inks. Default colours, then a chosen pair with seeded palettes.
    {
        const auto coloursDir = dir.getSiblingFile ("colours-popup");
        coloursDir.createDirectory();
        const auto both = [&] (const juce::String& name)
        {
            writePng (editor->paintedImage (2), coloursDir.getChildFile (name + "-1x.png"));
            writePng (editor->paintedImage (4), coloursDir.getChildFile (name + "-2x.png"));
        };
        editor->setColours (0, 0);
        editor->showColours (20261128);
        both ("colours-default");
        editor->setColours (0x40c8f0, 0xf05030);
        both ("colours-custom");
        if ((editor->currentPalette().argb (ambika_plugin::pixel::VON) & 0xffffffu) != 0x40c8f0u || (editor->currentPalette().argb (ambika_plugin::pixel::LED_ON) & 0xffffffu) != 0xf05030u
            || editor->currentPalette().argb (ambika_plugin::pixel::GOLD) != ambika_plugin::pixel::defaultArgb (ambika_plugin::pixel::GOLD))
        {
            std::printf ("the chosen colours did not tint the display and LED inks only\n");
            ++failures;
        }
        processor.setAllExtras (false);
        editor->paintedImage (2);
        if ((editor->currentPalette().argb (ambika_plugin::pixel::VON) & 0xffffffu) != 0x40c8f0u)
        {
            std::printf ("EXTRAS off changed the chosen colours (the colours are not an EXTRA)\n");
            ++failures;
        }
        processor.setAllExtras (true);
        editor->setColours (0, 0);
        editor->showOptions();
        editor->renderCanvas();
    }

    // Zoom: the window follows, and the setting is kept in the plug-in state.
    editor->setZoom (6);
    if (shell->getWidth() != Editor::canvasWidth * 3 || processor.editorZoomHalves() != 6)
    {
        std::printf ("zoom 3x did not resize the editor\n");
        ++failures;
    }
    editor->setZoom (3);
    if (shell->getWidth() != 960 || shell->getHeight() != 600 || processor.editorZoomHalves() != 3)
    {
        std::printf ("zoom 1.5x did not resize the editor\n");
        ++failures;
    }

    // The last size picked is remembered for new instances, and a song cannot change it.
    {
        ambika_plugin::AmbikaAudioProcessor second;
        juce::MemoryBlock song;
        processor.getStateInformation (song);
        second.setEditorZoomHalves (6);
        second.setStateInformation (song.getData(), (int) song.getSize());
        if (second.editorZoomHalves() != 6)
        {
            std::printf ("loading a song changed the zoom\n");
            ++failures;
        }
        second.setEditorZoomHalves (3);
    }
    {
        ambika_plugin::AmbikaAudioProcessor third;
        if (third.editorZoomHalves() != 3)
        {
            std::printf ("a new instance did not open at the last zoom (got %d)\n", third.editorZoomHalves());
            ++failures;
        }
    }
    editor->setZoom (4);

    hardwareSnapshots (processor, *shell, dir.getSiblingFile ("hardware"));

    presetDir.deleteRecursively();
    settingsFile.deleteFile();
    processor.editorBeingDeleted (shell.get());
    shell.reset();
    return failures == 0 ? 0 : 1;
}
