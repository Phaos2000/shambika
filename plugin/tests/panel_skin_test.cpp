#include "HardwarePanelView.h"
#include "InfoOverlay.h"
#include "PanelSkinManager.h"
#include "PluginEditor.h"
#include "PluginParameters.h"
#include "PluginProcessor.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <iostream>
#include <vector>

#ifndef AMBIKA_TEST_DATA_ROOT
 #error AMBIKA_TEST_DATA_ROOT is required for the isolated Panel skin test
#endif
#ifndef AMBIKA_EXAMPLE_SKINS_DIR
 #error AMBIKA_EXAMPLE_SKINS_DIR is required for the Panel skin test
#endif

namespace
{
    int failures = 0;

    void check (bool condition, const juce::String& message)
    {
        if (! condition)
        {
            ++failures;
            std::cerr << "FAIL: " << message << "\n";
        }
    }

    juce::String manifest (const juce::String& id, int version = 1,
                           const juce::String& renderer = "panel")
    {
        return juce::String ("{\n  \"schema_version\": ") + juce::String (version)
            + ",\n  \"id\": \"" + id + "\",\n  \"name\": \"Test " + id
            + "\",\n  \"author\": \"Skin test\",\n  \"renderer\": \"" + renderer + "\"\n}\n";
    }

    juce::String panelPalette (const juce::String& accent)
    {
        return juce::String ("{\n")
            + "  \"schema_version\": 1,\n"
            + "  \"accent\": \"" + accent + "\",\n"
            + "  \"accent_dim\": \"#392612\",\n"
            + "  \"activity\": \"#70b6ef\",\n"
            + "  \"text_on_accent\": \"#111317\",\n"
            + "  \"dim_legend\": \"#99918a\",\n"
            + "  \"tint_warm\": \"#6d3d1d\",\n"
            + "  \"tint_cool\": \"#285a58\",\n"
            + "  \"tint_slate\": \"#394c72\",\n"
            + "  \"neutral_strip\": \"#4b4542\",\n"
            + "  \"warning\": \"#d94a32\",\n"
            + "  \"tint_sequence\": \"#59405f\",\n"
            + "  \"tint_multi\": \"#355e6b\",\n"
            + "  \"tint_config\": \"#642f25\"\n"
            + "}\n";
    }

    juce::File makePanelSkin (const juce::File& root, const juce::String& id,
                              const juce::String& accent, bool withPalette = true)
    {
        const auto folder = root.getChildFile (id);
        folder.createDirectory();
        folder.getChildFile ("manifest.json").replaceWithText (manifest (id));
        if (withPalette)
            folder.getChildFile ("palette.json").replaceWithText (panelPalette (accent));
        return folder;
    }

    bool sameLayout (const std::vector<ambika_plugin::LayoutItem>& a,
                     const std::vector<ambika_plugin::LayoutItem>& b)
    {
        const auto rectText = [] (const juce::Rectangle<int>& r)
        {
            return juce::String (r.getX()) + "," + juce::String (r.getY()) + ","
                 + juce::String (r.getWidth()) + "," + juce::String (r.getHeight());
        };
        if (a.size() != b.size())
        {
            std::cerr << "LAYOUT COUNT MISMATCH: " << a.size() << " vs " << b.size() << "\n";
            return false;
        }
        for (size_t i = 0; i < a.size(); ++i)
        {
            const auto& x = a[i];
            const auto& y = b[i];
            if (x.kind != y.kind || x.group != y.group || x.id != y.id
                || x.box != y.box || x.content != y.content || x.anchor != y.anchor
                || x.hasClosingLine != y.hasClosingLine || x.layer != y.layer || x.onGrid != y.onGrid)
            {
                std::cerr << "LAYOUT MISMATCH AT " << i
                          << ": kind " << static_cast<int> (x.kind) << "/" << static_cast<int> (y.kind)
                          << ", group " << x.group.toStdString() << "/" << y.group.toStdString()
                          << ", id " << x.id.toStdString() << "/" << y.id.toStdString()
                          << ", box " << rectText (x.box).toStdString() << "/" << rectText (y.box).toStdString()
                          << ", content " << rectText (x.content).toStdString() << "/" << rectText (y.content).toStdString()
                          << ", anchor " << rectText (x.anchor).toStdString() << "/" << rectText (y.anchor).toStdString()
                          << "\n";
                return false;
            }
        }
        return true;
    }

    bool sameHitTargets (const std::vector<ambika_plugin::HardwarePanelView::HitTarget>& a,
                         const std::vector<ambika_plugin::HardwarePanelView::HitTarget>& b)
    {
        const auto rectText = [] (const juce::Rectangle<int>& r)
        {
            return juce::String (r.getX()) + "," + juce::String (r.getY()) + ","
                 + juce::String (r.getWidth()) + "," + juce::String (r.getHeight());
        };
        if (a.size() != b.size())
        {
            std::cerr << "HIT TARGET COUNT MISMATCH: " << a.size() << " vs " << b.size() << "\n";
            return false;
        }
        for (size_t i = 0; i < a.size(); ++i)
        {
            const auto& x = a[i];
            const auto& y = b[i];
            if (x.label != y.label || x.section != y.section || x.fixedValue != y.fixedValue
                || x.note != y.note || x.description != y.description || x.area != y.area
                || x.cursorTarget != y.cursorTarget || x.kind != y.kind || x.keyStrip != y.keyStrip
                || x.arrowStep != y.arrowStep || x.listGroup != y.listGroup || x.listEntry != y.listEntry
                || x.presetRow != y.presetRow || x.fixedText != y.fixedText || x.nav != y.nav
                || x.keyFace != y.keyFace || x.hasParameter != y.hasParameter || x.hasClick != y.hasClick
                || x.hasStep != y.hasStep || x.hasValue != y.hasValue)
            {
                std::cerr << "HIT TARGET MISMATCH AT " << i
                          << ": section " << x.section.toStdString() << "/" << y.section.toStdString()
                          << ", label " << x.label.toStdString() << "/" << y.label.toStdString()
                          << ", area " << rectText (x.area).toStdString() << "/" << rectText (y.area).toStdString()
                          << ", cursor " << rectText (x.cursorTarget).toStdString() << "/" << rectText (y.cursorTarget).toStdString()
                          << ", kind " << x.kind << "/" << y.kind << "\n";
                return false;
            }
        }
        return true;
    }

    bool imagesDiffer (const juce::Image& a, const juce::Image& b)
    {
        if (a.isNull() || b.isNull() || a.getWidth() != b.getWidth() || a.getHeight() != b.getHeight())
            return true;
        for (int y = 0; y < a.getHeight(); y += 7)
            for (int x = 0; x < a.getWidth(); x += 7)
                if (a.getPixelAt (x, y) != b.getPixelAt (x, y))
                    return true;
        return false;
    }

    void writePng (const juce::File& file, int width, int height, juce::Colour colour)
    {
        juce::Image image (juce::Image::ARGB, width, height, true);
        juce::Graphics g (image);
        g.fillAll (colour);
        juce::FileOutputStream stream (file);
        if (stream.openedOk())
        {
            juce::PNGImageFormat png;
            png.writeImageToStream (image, stream);
            stream.flush();
        }
    }

    bool writeImagePng (const juce::File& file, const juce::Image& image)
    {
        if (image.isNull())
            return false;
        file.getParentDirectory().createDirectory();
        juce::FileOutputStream stream (file);
        if (! stream.openedOk())
            return false;
        juce::PNGImageFormat png;
        const bool ok = png.writeImageToStream (image, stream);
        stream.flush();
        return ok;
    }

    bool sameState (const juce::MemoryBlock& a, const juce::MemoryBlock& b)
    {
        return a.getSize() == b.getSize()
            && std::memcmp (a.getData(), b.getData(), a.getSize()) == 0;
    }

    void checkRasterSizes (ambika_plugin::AmbikaAudioProcessor& processor,
                           const ambika_plugin::PanelSkin& skin,
                           const juce::String& label)
    {
        ambika_plugin::HardwarePanelView view (processor, skin);
        view.setSizeQuarters (4, false);
        auto one = view.renderImage();
        check (! one.isNull() && one.getWidth() == 1008 && one.getHeight() == 648,
               label + " renders at 100%");

        view.setSizeQuarters (8, false);
        auto two = view.renderImage();
        check (! two.isNull() && two.getWidth() == 2016 && two.getHeight() == 1296,
               label + " renders at 200%");
    }
}

int main()
{
    juce::ScopedJuceInitialiser_GUI gui;

    const juce::File dataRoot (AMBIKA_TEST_DATA_ROOT);
    dataRoot.deleteRecursively();
    dataRoot.createDirectory();

    const auto skinsRoot = ambika_plugin::PanelSkinManager::userSkinsDirectory();
    skinsRoot.createDirectory();

    auto settingsFile = ambika_plugin::AmbikaAudioProcessor::userSettingsFile();
    settingsFile.getParentDirectory().createDirectory();
    settingsFile.deleteFile();

    // The clean product default is Panel; Pixel is a built-in skin, not a
    // second editor or a separate theme view.
    const auto builtIn = ambika_plugin::PanelSkinManager::load ("panel");
    const auto shippedPixel = ambika_plugin::PanelSkinManager::load ("pixel");
    check (builtIn.valid && builtIn.skin.id == "panel" && builtIn.skin.name == "Panel",
           "clean install resolves to the only built-in Panel skin");
    check (shippedPixel.valid && shippedPixel.skin.id == "pixel" && shippedPixel.skin.custom
           && shippedPixel.skin.renderer == ambika_plugin::PanelSkinRenderer::pixel,
           "the shipped Pixel package is installed as a normal per-user skin");
    check (skinsRoot.getChildFile ("pixel").getChildFile ("manifest.json").existsAsFile()
           && skinsRoot.getChildFile ("pixel").getChildFile ("palette.json").existsAsFile(),
           "the shipped Pixel skin is materialized as manifest and palette files");
    check (ambika_plugin::PanelSkinManager::canonicalPreference ("hardware") == "panel",
           "legacy hardware preference maps to Panel");

    {
        ambika_plugin::AmbikaAudioProcessor cleanInstall;
        check (cleanInstall.theme() == "panel", "clean install defaults to Panel");
    }

    // A pre-skin installation with Pixel selected migrates to Panel, while
    // retaining the user's old display and LED colour preferences.
    settingsFile.deleteFile();
    {
        juce::PropertiesFile::Options options;
        options.storageFormat = juce::PropertiesFile::storeAsXML;
        options.millisecondsBeforeSaving = 0;
        juce::PropertiesFile oldSettings (settingsFile, options);
        oldSettings.setValue ("theme", "pixel");
        oldSettings.setValue ("displayColour", "123456");
        oldSettings.setValue ("ledColour", "654321");
        oldSettings.saveIfNeeded();
    }

    ambika_plugin::AmbikaAudioProcessor migrated;
    check (migrated.theme() == "panel", "legacy Pixel preference migrates to Panel");
    check (migrated.displayColour() == 0x123456 && migrated.ledColour() == 0x654321,
           "legacy Pixel display and LED colours are preserved");
    {
        juce::PropertiesFile::Options options;
        options.storageFormat = juce::PropertiesFile::storeAsXML;
        juce::PropertiesFile newSettings (settingsFile, options);
        check (newSettings.getValue ("theme") == "panel", "migration persists Panel selection");
        check (newSettings.getIntValue ("themeSchemaVersion", 0) == 1,
               "migration writes the skin preference schema version");
    }

    // Shipped example packages load through the same bounded data-only reader.
    const juce::File exampleRoot (AMBIKA_EXAMPLE_SKINS_DIR);
    const auto examplePanel = ambika_plugin::PanelSkinManager::loadFromDirectory (
        exampleRoot.getChildFile ("ember"), exampleRoot);
    check (examplePanel.valid && examplePanel.skin.id == "ember"
           && examplePanel.skin.renderer == ambika_plugin::PanelSkinRenderer::panel,
           "checked-in Ember Panel package loads");

    const auto examplePixel = ambika_plugin::PanelSkinManager::loadFromDirectory (
        exampleRoot.getChildFile ("pixel"), exampleRoot);
    check (examplePixel.valid && examplePixel.skin.id == "pixel"
           && examplePixel.skin.renderer == ambika_plugin::PanelSkinRenderer::pixel,
           "checked-in Pixel package loads as a Panel skin");

    const auto userPixelFolder = skinsRoot.getChildFile ("pixel");
    userPixelFolder.deleteRecursively();
    check (exampleRoot.getChildFile ("pixel").copyDirectoryTo (userPixelFolder),
           "Pixel package copies into the user Skins directory");
    const auto installedPixel = ambika_plugin::PanelSkinManager::load ("pixel");
    check (installedPixel.valid && installedPixel.skin.custom
           && installedPixel.skin.renderer == ambika_plugin::PanelSkinRenderer::pixel,
           "installed Pixel package is selected by its skin id");

    const auto emberFolder = makePanelSkin (skinsRoot, "ember", "#d48a32");
    const auto cobaltFolder = makePanelSkin (skinsRoot, "cobalt", "#3b86d8");
    const auto ember = ambika_plugin::PanelSkinManager::load ("ember");
    const auto cobalt = ambika_plugin::PanelSkinManager::load ("cobalt");
    check (ember.valid && ember.skin.id == "ember", "valid Panel skin loads");
    check (cobalt.valid && cobalt.skin.id == "cobalt", "second Panel skin loads");
    check (ember.skin.colours.accent != cobalt.skin.colours.accent,
           "different skin palettes remain distinct");

    // Missing, corrupt, incompatible and unsafe packages reject completely
    // to the built-in Panel rather than leaving a partial palette active.
    const auto missingManifest = skinsRoot.getChildFile ("missing-manifest");
    missingManifest.createDirectory();
    missingManifest.getChildFile ("palette.json").replaceWithText (panelPalette ("#d48a32"));
    const auto missing = ambika_plugin::PanelSkinManager::loadFromDirectory (missingManifest, skinsRoot);
    check (! missing.valid && missing.skin.id == "panel", "missing manifest falls back to Panel");

    const auto corrupt = makePanelSkin (skinsRoot, "corrupt", "#d48a32");
    corrupt.getChildFile ("manifest.json").replaceWithText ("{");
    const auto corruptManifest = ambika_plugin::PanelSkinManager::loadFromDirectory (corrupt, skinsRoot);
    check (! corruptManifest.valid && corruptManifest.skin.id == "panel", "corrupt manifest falls back to Panel");

    const auto future = makePanelSkin (skinsRoot, "future", "#d48a32");
    future.getChildFile ("manifest.json").replaceWithText (manifest ("future", 2));
    const auto incompatible = ambika_plugin::PanelSkinManager::loadFromDirectory (future, skinsRoot);
    check (! incompatible.valid && incompatible.skin.id == "panel", "future schema falls back to Panel");

    const auto noPalette = makePanelSkin (skinsRoot, "no-palette", "#d48a32", false);
    const auto missingPalette = ambika_plugin::PanelSkinManager::loadFromDirectory (noPalette, skinsRoot);
    check (! missingPalette.valid && missingPalette.skin.id == "panel", "missing palette falls back to Panel");

    const auto badPalette = makePanelSkin (skinsRoot, "bad-palette", "#d48a32");
    badPalette.getChildFile ("palette.json").replaceWithText ("not json");
    const auto corruptPalette = ambika_plugin::PanelSkinManager::loadFromDirectory (badPalette, skinsRoot);
    check (! corruptPalette.valid && corruptPalette.skin.id == "panel", "corrupt palette falls back to Panel");

    const auto corruptArt = makePanelSkin (skinsRoot, "corrupt-art", "#d48a32");
    corruptArt.getChildFile ("panel.png").replaceWithText ("not a png");
    const auto invalidArtwork = ambika_plugin::PanelSkinManager::loadFromDirectory (corruptArt, skinsRoot);
    check (! invalidArtwork.valid && invalidArtwork.skin.id == "panel", "corrupt artwork rejects the complete skin");

    const auto wrongArt = makePanelSkin (skinsRoot, "wrong-art", "#d48a32");
    writePng (wrongArt.getChildFile ("panel.png"), 2, 2, juce::Colours::orange);
    const auto wrongDimensions = ambika_plugin::PanelSkinManager::loadFromDirectory (wrongArt, skinsRoot);
    check (! wrongDimensions.valid && wrongDimensions.skin.id == "panel", "wrong artwork dimensions fall back to Panel");

    const auto largeArt = makePanelSkin (skinsRoot, "large-art", "#d48a32");
    juce::MemoryBlock oversizedPng;
    oversizedPng.setSize (2 * 1024 * 1024 + 1, true);
    largeArt.getChildFile ("panel.png").replaceWithData (oversizedPng.getData(), oversizedPng.getSize());
    const auto oversizedArtwork = ambika_plugin::PanelSkinManager::loadFromDirectory (largeArt, skinsRoot);
    check (! oversizedArtwork.valid && oversizedArtwork.skin.id == "panel",
           "artwork above the 2 MiB limit falls back to Panel");

    const auto largePalette = makePanelSkin (skinsRoot, "large-palette", "#d48a32");
    juce::String oversizedText;
    for (int i = 0; i < 17 * 1024; ++i)
        oversizedText << ' ';
    largePalette.getChildFile ("palette.json").replaceWithText (oversizedText);
    const auto oversized = ambika_plugin::PanelSkinManager::loadFromDirectory (largePalette, skinsRoot);
    check (! oversized.valid && oversized.skin.id == "panel", "oversized palette is rejected");

    const auto outside = dataRoot.getChildFile ("outside-skin");
    outside.createDirectory();
    outside.getChildFile ("manifest.json").replaceWithText (manifest ("outside-skin"));
    outside.getChildFile ("palette.json").replaceWithText (panelPalette ("#d48a32"));
    const auto unsafe = ambika_plugin::PanelSkinManager::loadFromDirectory (outside, skinsRoot);
    check (! unsafe.valid && unsafe.skin.id == "panel", "skin outside the user root is rejected");

    const auto artworkFolder = makePanelSkin (skinsRoot, "artwork", "#d48a32");
    writePng (artworkFolder.getChildFile ("panel.png"), 1008, 648, juce::Colour (0xff20242a));
    const auto artwork = ambika_plugin::PanelSkinManager::load ("artwork");
    check (artwork.valid && artwork.skin.artwork.isValid()
           && artwork.skin.artwork.getWidth() == 1008 && artwork.skin.artwork.getHeight() == 648,
           "optional exact-size decorative backplate loads");

    // The per-user skin choice cannot change project state, automation values
    // or host parameter IDs, and a project reopen cannot restore an old skin.
    auto* cutoff = migrated.parameters().getParameter (
        ambika_plugin::partParameterId (0, "filter_cutoff"));
    check (cutoff != nullptr, "automation parameter exists");
    if (cutoff != nullptr)
        cutoff->setValueNotifyingHost (0.73f);

    juce::MemoryBlock projectBefore;
    migrated.getStateInformation (projectBefore);
    const auto parameterBefore = cutoff != nullptr ? cutoff->getValue() : 0.0f;
    const int parameterCountBefore = migrated.getParameters().size();
    migrated.setTheme ("ember");
    juce::MemoryBlock projectAfterSkinChange;
    migrated.getStateInformation (projectAfterSkinChange);
    check (sameState (projectBefore, projectAfterSkinChange), "skin preference is not serialized in project state");
    check (cutoff == nullptr || std::abs (cutoff->getValue() - parameterBefore) < 0.0001f,
           "skin selection does not alter automation values");
    check (migrated.getParameters().size() == parameterCountBefore,
           "skin selection does not change the host parameter inventory");

    ambika_plugin::AmbikaAudioProcessor reopened;
    reopened.setTheme ("panel");
    reopened.setStateInformation (projectBefore.getData(), static_cast<int> (projectBefore.getSize()));
    check (reopened.theme() == "panel", "project reopen leaves the per-user skin preference unchanged");
    auto* reopenedCutoff = reopened.parameters().getParameter (
        ambika_plugin::partParameterId (0, "filter_cutoff"));
    check (cutoff == nullptr || (reopenedCutoff != nullptr
           && std::abs (reopenedCutoff->getValue() - parameterBefore) < 0.0001f),
           "project reopen restores the automated parameter value");

    {
        ambika_plugin::AmbikaAudioProcessor processor;
        ambika_plugin::AmbikaAudioProcessorEditor editor (processor);
        const auto started = juce::Time::getMillisecondCounterHiRes();
        editor.switchTheme ("ember");
        const auto switchMs = juce::Time::getMillisecondCounterHiRes() - started;
        check (editor.view()->preferenceId() == "ember" && processor.theme() == "ember",
               "the live editor applies and saves the selected custom skin");
        std::cout << "Live editor Panel-to-Ember switch: " << switchMs << " ms\n";
    }
    {
        ambika_plugin::AmbikaAudioProcessor processor;
        ambika_plugin::AmbikaAudioProcessorEditor editor (processor);
        check (processor.theme() == "ember" && editor.view()->preferenceId() == "ember",
               "a fresh processor and editor reopen the saved custom skin");
        editor.switchTheme ("pixel");
        const auto* pixel = dynamic_cast<const ambika_plugin::HardwarePanelView*> (editor.view());
        check (pixel != nullptr && pixel->currentSkin().renderer == ambika_plugin::PanelSkinRenderer::pixel,
               "the live editor switches to the installed Pixel skin");
        editor.switchTheme ("panel");
        check (editor.view()->preferenceId() == "panel" && processor.theme() == "panel",
               "the live editor resets to the built-in Panel skin");
    }

    {
        ambika_plugin::AmbikaAudioProcessor original;
        const ambika_plugin::HardwareMidiConfiguration route { "test-midi-input", "test-midi-output", 6, 3, ambika_plugin::stock_ambika::Firmware::yam };
        original.setHardwareMidiConfiguration (route, original.hardwareMidiStateGeneration());
        juce::MemoryBlock project;
        original.getStateInformation (project);
        ambika_plugin::AmbikaAudioProcessor reopened;
        const auto generation = reopened.hardwareMidiStateGeneration();
        reopened.setStateInformation (project.getData(), (int) project.getSize());
        check (reopened.hardwareMidiConfiguration() == route && reopened.hardwareMidiStateGeneration() != generation,
               "project state reopens hardware MIDI selections");
        reopened.setHardwareMidiConfiguration ({}, generation);
        check (reopened.hardwareMidiConfiguration() == route,
               "stale editor cannot overwrite the restored hardware MIDI selections");
    }

    {
        ambika_plugin::AmbikaAudioProcessor processor;
        auto& state = processor.parameters();
        const auto otherPart = ambika_plugin::readStockParameter (state, 1, 3);
        check (ambika_plugin::applyStockParameter (state, 2, 3, -23)
               && ambika_plugin::readStockParameter (state, 2, 3) == -23
               && ambika_plugin::readStockParameter (state, 1, 3) == otherPart,
               "signed oscillator tune transfers only to the selected synth part");
        check (ambika_plugin::applyStockParameter (state, 2, 114, -25)
               && ambika_plugin::readStockParameter (state, 2, 114) == -25
               && ambika_plugin::readStockParameter (state, 2, 3) == -23,
               "hardware part tune uses the part parameter independently of patch tune");
        check (ambika_plugin::applyStockParameter (state, 2, 123, 5)
               && ambika_plugin::readStockParameter (state, 2, 123) == 5,
               "indexed arp grid values round trip through the host parameter");
        check (! ambika_plugin::applyStockParameter (state, 2, 127, 4)
               && ! ambika_plugin::applyStockParameter (state, 2, 104, 1)
               && ! ambika_plugin::readStockParameter (state, 6, 3),
               "CHAIN, reserved patch bytes and invalid parts cannot be copied into Shambika");
        using ambika_plugin::stock_ambika::Object;
        using ambika_plugin::stock_ambika::Firmware;
        check (ambika_plugin::applyStockParameter (state, 2, 0, 1, Firmware::yam)
               && ambika_plugin::readStockParameter (state, 2, 0, Firmware::yam) == 1
               && ! ambika_plugin::readStockParameter (state, 2, 0),
               "YAM saw maps reversibly to its distinct Shambika waveform");
        check (ambika_plugin::applyStockParameter (state, 2, 104, 61, Firmware::yam)
               && ambika_plugin::applyStockParameter (state, 2, 105, -47, Firmware::yam)
               && ambika_plugin::readStockParameter (state, 2, 104, Firmware::yam) == 61
               && ambika_plugin::readStockParameter (state, 2, 105, Firmware::yam) == -47
               && ! ambika_plugin::applyStockParameter (state, 2, 104, -1, Firmware::yam)
               && ! ambika_plugin::readStockParameter (state, 2, 105)
               && ! ambika_plugin::applyStockParameter (state, 2, 18, 3, Firmware::yam),
               "YAM cutoff fields round trip without leaking into stock or mapping unsupported notch mode");
        check (ambika_plugin::applyStockParameter (state, 2, 0, 1), "restore stock saw for the next section test");
        ambika_plugin::stock_ambika::Patch templateBytes {};
        templateBytes[30] = 0x81;
        templateBytes[19] = 17;
        templateBytes[104] = 0xf1;
        const auto patchControls = ambika_plugin::captureStockControls (state, 2, Object::patch, templateBytes);
        check (patchControls && (*patchControls)[3] == 233 && (*patchControls)[30] == 0x81 && (*patchControls)[104] == 0xf1 && (*patchControls)[19] == 17,
               "grouped patch export preserves reserved bytes and the hardware-only second filter");
        templateBytes[40] = 0xa5;
        const auto partControls = ambika_plugin::captureStockControls (state, 2, Object::part, templateBytes);
        check (partControls && (*partControls)[2] == 231 && (*partControls)[40] == 0xa5,
               "grouped part export preserves the hardware's sequence data");
        if (partControls)
        {
            auto invalid = *partControls;
            invalid[0] = 99;
            invalid[15] = 4;
            const auto originalVolume = ambika_plugin::readStockParameter (state, 3, 112);
            check (! ambika_plugin::applyStockControls (state, 3, Object::part, invalid)
                   && ambika_plugin::readStockParameter (state, 3, 112) == originalVolume,
                   "a hardware-only mode rejects grouped panel import before applying other values");
            check (ambika_plugin::applyStockControls (state, 3, Object::part, *partControls)
                   && ambika_plugin::readStockParameter (state, 3, 114) == -25,
                   "supported part controls import into the selected Shambika part");
        }
    }

    // Old Pixel colours are applied only as display/LED overrides to the
    // Pixel appearance; third-party Panel skins keep their own palettes.
    ambika_plugin::HardwarePanelView pixelView (migrated, shippedPixel.skin);
    check (pixelView.currentSkin().pixelColours.argb (ambika_plugin::pixel::VON) == 0xff123456,
           "legacy display colour overrides the Pixel skin display");
    check (pixelView.currentSkin().pixelColours.argb (ambika_plugin::pixel::LED_ON) == 0xff654321,
           "legacy LED colour overrides the Pixel skin LED");

    ambika_plugin::HardwarePanelView firstView (migrated, ember.skin);
    ambika_plugin::HardwarePanelView secondView (reopened, cobalt.skin);
    firstView.setSizeQuarters (4, false);
    secondView.setSizeQuarters (4, false);
    auto firstOneX = firstView.renderImage();
    auto secondOneX = secondView.renderImage();
    check (firstOneX.getWidth() == 1008 && firstOneX.getHeight() == 648
           && secondOneX.getWidth() == 1008 && secondOneX.getHeight() == 648,
           "separate instances render at 100%");
    check (imagesDiffer (firstOneX, secondOneX), "two instances render their own palettes");

    std::vector<ambika_plugin::LayoutItem> firstLayout, secondLayout;
    firstView.collectLayout (firstLayout);
    secondView.collectLayout (secondLayout);
    check (sameLayout (firstLayout, secondLayout), "Panel skins keep identical geometry and hit targets");
    check (firstView.countAccessible (juce::AccessibilityRole::button)
           == secondView.countAccessible (juce::AccessibilityRole::button),
           "Panel skins keep identical accessibility control counts");

    pixelView.setSizeQuarters (4, false);
    const auto pixelOneX = pixelView.renderImage();
    check (imagesDiffer (firstOneX, pixelOneX), "Pixel changes visual treatment");
    std::vector<ambika_plugin::HardwarePanelView::HitTarget> panelHitTargets, pixelHitTargets;
    firstView.collectHitTargets (panelHitTargets);
    pixelView.collectHitTargets (pixelHitTargets);
    check (sameHitTargets (panelHitTargets, pixelHitTargets),
           "Pixel skin retains Panel geometry and hit targets");
    check (firstView.countAccessible (juce::AccessibilityRole::button)
           == pixelView.countAccessible (juce::AccessibilityRole::button),
           "Pixel skin retains Panel accessibility control counts");

    firstView.setSizeQuarters (8, false);
    pixelView.setSizeQuarters (8, false);
    std::vector<ambika_plugin::HardwarePanelView::HitTarget> panelHitTargets200, pixelHitTargets200;
    firstView.collectHitTargets (panelHitTargets200);
    pixelView.collectHitTargets (pixelHitTargets200);
    check (sameHitTargets (panelHitTargets200, pixelHitTargets200),
           "Pixel skin retains Panel geometry and hit targets at 200%");
    check (firstView.countAccessible (juce::AccessibilityRole::button)
           == pixelView.countAccessible (juce::AccessibilityRole::button),
           "Pixel skin retains Panel accessibility controls at 200%");
    firstView.setSizeQuarters (4, false);
    pixelView.setSizeQuarters (4, false);
    check (writeImagePng (dataRoot.getChildFile ("pixel-100.png"), pixelOneX),
           "actual Pixel skin 100% screenshot is written");
    pixelView.setSizeQuarters (8, false);
    const auto pixelTwoX = pixelView.renderImage();
    check (pixelTwoX.getWidth() == 2016 && pixelTwoX.getHeight() == 1296,
           "Pixel skin renders at 200%");
    check (writeImagePng (dataRoot.getChildFile ("pixel-200.png"), pixelTwoX),
           "actual Pixel skin 200% screenshot is written");

    ambika_plugin::AmbikaAudioProcessor panelScreenshotProcessor;
    ambika_plugin::HardwarePanelView panelScreenshot (panelScreenshotProcessor, builtIn.skin);
    panelScreenshot.setSizeQuarters (4, false);
    const auto panelOneX = panelScreenshot.renderImage();
    check (writeImagePng (dataRoot.getChildFile ("panel-100.png"), panelOneX),
           "actual Panel 100% screenshot is written");
    panelScreenshot.setSizeQuarters (8, false);
    const auto panelTwoX = panelScreenshot.renderImage();
    check (writeImagePng (dataRoot.getChildFile ("panel-200.png"), panelTwoX),
           "actual Panel 200% screenshot is written");

    const auto checkHeaderTitles = [] (const juce::Image& image, int quarters, const juce::String& skinName)
    {
        const double scale = quarters / 4.0;
        const bool integerScale = quarters % 4 == 0;
        const double rasterScale = integerScale ? 1.0 : 1.5;
        const double outputScale = scale / rasterScale;
        for (const auto& header : { juce::Rectangle<int> (32, 27, 23, 15), juce::Rectangle<int> (812, 66, 29, 15) })
        {
            const int left = static_cast<int> (std::floor (header.getX() * scale));
            const int right = static_cast<int> (std::ceil (header.getRight() * scale));
            const int rasterTop = juce::roundToInt (header.getY() * rasterScale);
            const int rasterBottom = skinName == "Pixel"
                ? rasterTop + juce::roundToInt (header.getHeight() * rasterScale)
                : juce::roundToInt (header.getBottom() * rasterScale);
            const double stripTop = rasterTop * outputScale, stripBottom = rasterBottom * outputScale;
            const int top = static_cast<int> (std::floor (stripTop));
            const int bottom = static_cast<int> (std::ceil (stripBottom));
            const int sampleX = static_cast<int> (std::floor ((header.getX() - 3) * scale));
            int first = bottom;
            int last = top - 1;
            for (int y = top; y < bottom; ++y)
                for (int x = left; x < right; ++x)
                {
                    const auto pixel = image.getPixelAt (x, y);
                    const auto background = image.getPixelAt (sampleX, y);
                    const bool hasGlyph = quarters == 3
                        ? pixel.getRed() - background.getRed() > 32
                          && pixel.getGreen() - background.getGreen() > 32
                          && pixel.getBlue() - background.getBlue() > 32
                        : pixel.getRed() > 200 && pixel.getGreen() > 200 && pixel.getBlue() > 200;
                    if (hasGlyph)
                    {
                        first = juce::jmin (first, y);
                        last = juce::jmax (last, y);
                    }
                }
            const bool partHeader = header.getY() == 27;
            const auto title = skinName + (partHeader ? " PART" : " SETUP") + " at " + juce::String (scale) + "x";
            const double topPadding = first - stripTop;
            const double bottomPadding = stripBottom - last - 1;
            const int minimumGlyphHeight = static_cast<int> (std::floor (7 * scale));
            const bool centred = integerScale
                ? first == (header.getY() + 4) * scale && last == (header.getBottom() - 4) * scale - 1
                : last - first + 1 >= minimumGlyphHeight && std::abs (topPadding - bottomPadding) <= 1.0;
            std::cout << title.toStdString() << " padding " << topPadding << "/" << bottomPadding << " px\n";
            check (centred, title + " glyphs are centred");
        }
    };
    checkHeaderTitles (panelOneX, 4, "Panel");
    checkHeaderTitles (panelTwoX, 8, "Panel");
    checkHeaderTitles (pixelOneX, 4, "Pixel");
    checkHeaderTitles (pixelTwoX, 8, "Pixel");
    for (const int quarters : { 3, 6 })
    {
        panelScreenshot.setSizeQuarters (quarters, false);
        pixelView.setSizeQuarters (quarters, false);
        checkHeaderTitles (panelScreenshot.renderImage(), quarters, "Panel");
        checkHeaderTitles (pixelView.renderImage(), quarters, "Pixel");
    }

    firstView.setSizeQuarters (8, false);
    secondView.setSizeQuarters (8, false);
    const auto firstTwoX = firstView.renderImage();
    const auto secondTwoX = secondView.renderImage();
    check (firstTwoX.getWidth() == 2016 && firstTwoX.getHeight() == 1296
           && secondTwoX.getWidth() == 2016 && secondTwoX.getHeight() == 1296,
           "separate instances render at 200%");
    check (imagesDiffer (firstTwoX, secondTwoX), "instances retain independent palettes at 200%");

    constexpr juce::uint32 partAccents[] {
        0xfff0a33a, 0xff3cc8b4, 0xfff0647a, 0xffa6d84a, 0xff5aa8f0, 0xffb08cf5
    };
    static_assert (sizeof (partAccents) / sizeof (partAccents[0]) == ambika_plugin::kNumParts);
    const int savedPart = migrated.editedPart();
    const auto legatoHasColour = [] (const juce::Image& image, int scale, juce::uint32 colour)
    {
        return image.getPixelAt (94 * scale, 544 * scale).getARGB() == colour
            || image.getPixelAt (94 * scale, 564 * scale).getARGB() == colour;
    };
    for (const int scale : { 1, 2 })
    {
        pixelView.setSizeQuarters (4 * scale, false);
        panelScreenshot.setSizeQuarters (4 * scale, false);
        for (int part = 0; part < ambika_plugin::kNumParts; ++part)
        {
            migrated.setEditedPart (part);
            check (legatoHasColour (pixelView.renderImage(), scale, partAccents[part]),
                   "Pixel LEGATO uses part " + juce::String (part + 1) + " colour at " + juce::String (scale) + "x");
            check (legatoHasColour (panelScreenshot.renderImage(), scale, partAccents[0]),
                   "the other editor keeps its own part colour");
        }
    }
    migrated.setEditedPart (savedPart);
    check (pixelView.currentSkin().pixelColours.argb (ambika_plugin::pixel::VON) == 0xff123456
           && pixelView.currentSkin().pixelColours.argb (ambika_plugin::pixel::LED_ON) == 0xff654321,
           "part changes preserve the user's Pixel display and global LED colours");

    checkRasterSizes (reopened, shippedPixel.skin, "shipped Pixel user skin");
    checkRasterSizes (reopened, installedPixel.skin, "installed Pixel skin");
    checkRasterSizes (reopened, ember.skin, "Panel skin");
    checkRasterSizes (reopened, artwork.skin, "Panel skin with decorative artwork");
    checkRasterSizes (reopened, builtIn.skin, "built-in Panel fallback");

    const auto panelTopics = ambika_plugin::InfoOverlay::parseHelp (
        ambika_plugin::InfoOverlay::helpText(), false);
    bool foundSkinHelp = false, leakedPixelOptions = false;
    for (const auto& topic : panelTopics)
        for (const auto& item : topic.blocks)
        {
            foundSkinHelp = foundSkinHelp || item.text.containsIgnoreCase ("PANEL SKIN");
            leakedPixelOptions = leakedPixelOptions || item.text.containsIgnoreCase ("COLOURS: CHOOSE");
        }
    check (foundSkinHelp, "Panel Help documents the skin selector");
    check (! leakedPixelOptions, "Panel Help hides Pixel-only colour-wheel instructions");

    // Render the actual product Panel Options page so the annotated Help
    // screenshot can be refreshed from the tested UI, not a hand-drawn mock.
    ambika_plugin::AmbikaAudioProcessor screenshotProcessor;
    ambika_plugin::HardwarePanelView optionsScreenshot (screenshotProcessor, builtIn.skin);
    optionsScreenshot.setSizeQuarters (4, false);
    optionsScreenshot.showOptions();
    const auto optionsImage = optionsScreenshot.renderImage();
    check (optionsImage.getWidth() == 1008 && optionsImage.getHeight() == 648,
           "Panel Options screenshot has the approved 100% dimensions");
    std::vector<ambika_plugin::LayoutItem> optionsLayout;
    optionsScreenshot.collectLayout (optionsLayout);
    const bool hasPanelSkinRow = std::any_of (optionsLayout.begin(), optionsLayout.end(),
        [] (const auto& item) { return item.kind == ambika_plugin::LayoutItem::text && item.id == "PANEL SKIN"; });
    check (hasPanelSkinRow, "Panel Options screenshot contains the new PANEL SKIN row");
    check (writeImagePng (dataRoot.getChildFile ("panel-options.png"), optionsImage),
           "actual Panel Options screenshot is written for Help");

    std::cout << (failures == 0 ? "PANEL SKIN TEST PASS" : "PANEL SKIN TEST FAIL")
              << " (" << failures << " failures)\n";
    return failures == 0 ? 0 : 1;
}
