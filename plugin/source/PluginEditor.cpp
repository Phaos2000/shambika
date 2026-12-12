// Modified 2026 by Phaos: the editor is now a shell that holds one theme view.

#include "PluginEditor.h"

#include "AmbikaHardwareMidiDialog.h"
#include "HardwarePanelView.h"
#include "PanelSkinManager.h"
#if defined (AMBIKA_ENABLE_PIXEL_LEGACY_TESTS)
 #include "PixelFaceplateView.h"
#endif
#include "PluginProcessor.h"

namespace ambika_plugin
{
    AmbikaAudioProcessorEditor::AmbikaAudioProcessorEditor (AmbikaAudioProcessor& p)
        : AudioProcessorEditor (p), audioProcessor (p)
    {
        setOpaque (true);
        setName ("Shambika");
        setTitle ("Shambika");
        setDescription ("Shambika by Phaos: a VST3 port of the Mutable Instruments Ambika, based on eureka. GPL v3.");
        auto initialView = makeView (p.theme());
        p.setTheme (initialView->preferenceId());
        install (std::move (initialView));
        startTimerHz (30);
    }

    AmbikaAudioProcessorEditor::~AmbikaAudioProcessorEditor()
    {
        stopTimer();
        current.reset();
    }

    std::unique_ptr<ThemeView> AmbikaAudioProcessorEditor::makeView (const juce::String& id)
    {
       #if defined (AMBIKA_ENABLE_PIXEL_LEGACY_TESTS)
        if (id == themes::pixel)
            return std::make_unique<PixelFaceplateView> (audioProcessor);
       #endif

        auto loaded = PanelSkinManager::load (id);
        if (! loaded.valid)
            return std::make_unique<HardwarePanelView> (audioProcessor, PanelSkinManager::builtIn());
        return std::make_unique<HardwarePanelView> (audioProcessor, std::move (loaded.skin));
    }

    void AmbikaAudioProcessorEditor::install (std::unique_ptr<ThemeView> v)
    {
        if (current != nullptr)
            removeChildComponent (current.get());
        current = std::move (v);
        addAndMakeVisible (*current);
        current->onPreferredSizeChanged = [this] { fitToView(); };
        current->sizeFits = [this] (juce::Point<int> size) { return sizeFitsScreen (size); };
        current->setHostPixelScale (appliedPixelScale);
        current->fitToScreen();
        juce::Component::SafePointer<AmbikaAudioProcessorEditor> safe (this);
        if (audioProcessor.wrapperType == juce::AudioProcessor::wrapperType_Standalone
            || audioProcessor.wrapperType == juce::AudioProcessor::wrapperType_VST3)
            current->onHardwareMidiRequest = [this]
            {
                if (hardwareMidi == nullptr || ! hardwareMidi->isVisible())
                {
                    hardwareMidiGeneration = audioProcessor.hardwareMidiStateGeneration();
                    hardwareMidi = createAmbikaHardwareMidiDialog (
                        audioProcessor.editedPart(), audioProcessor.hardwareMidiConfiguration(),
                        [this] (HardwareMidiConfiguration config)
                        {
                            audioProcessor.setHardwareMidiConfiguration (std::move (config), hardwareMidiGeneration);
                        },
                        {
                            [this] (int part, int offset, stock_ambika::Firmware firmware) -> std::optional<int>
                            {
                                if (hardwareMidiGeneration != audioProcessor.hardwareMidiStateGeneration())
                                    return {};
                                return readStockParameter (audioProcessor.parameters(), part, offset, firmware);
                            },
                            [this] (int part, int offset, int value, stock_ambika::Firmware firmware)
                            {
                                return hardwareMidiGeneration == audioProcessor.hardwareMidiStateGeneration()
                                    && applyStockParameter (audioProcessor.parameters(), part, offset, value, firmware);
                            },
                            [this] (int part, stock_ambika::Object object, const stock_ambika::Patch& hardware, stock_ambika::Firmware firmware)
                                -> std::optional<stock_ambika::Patch>
                            {
                                if (hardwareMidiGeneration != audioProcessor.hardwareMidiStateGeneration())
                                    return {};
                                return captureStockControls (audioProcessor.parameters(), part, object, hardware, firmware);
                            },
                            [this] (int part, stock_ambika::Object object, const stock_ambika::Patch& hardware, stock_ambika::Firmware firmware)
                            {
                                return hardwareMidiGeneration == audioProcessor.hardwareMidiStateGeneration()
                                    && applyStockControls (audioProcessor.parameters(), part, object, hardware, firmware);
                            }
                        });
                    hardwareMidi->centreAroundComponent (this, hardwareMidi->getWidth(), hardwareMidi->getHeight());
                    hardwareMidi->setVisible (true);
                }
                hardwareMidi->toFront (true);
            };
        current->onDirectThemeRequest = [safe] (const juce::String& id)
        {
            juce::MessageManager::callAsync ([safe, id]
            {
                if (safe != nullptr)
                    safe->switchTheme (id, false);
            });
        };

        current->onThemeRequest = [safe] (const juce::String& id)
        {
            juce::MessageManager::callAsync ([safe, id]
            {
                if (safe != nullptr)
                    safe->switchTheme (id);
            });
        };
        fitToView();
        if (isShowing())
            current->grabKeyboardFocus();
    }

    void AmbikaAudioProcessorEditor::switchTheme (const juce::String& id, bool keepOptions)
    {
        // Always reload the selected package: a user may have edited its
        // palette or optional artwork and then selected the same skin again.
        auto nextView = makeView (id);
        audioProcessor.setTheme (nextView->preferenceId());
        stopTimer();
        install (std::move (nextView));
        if (keepOptions)
            current->showOptions();
        startTimerHz (30);
    }

    juce::Rectangle<int> AmbikaAudioProcessorEditor::displayWorkArea() const
    {
        const auto& displays = juce::Desktop::getInstance().getDisplays();
        const auto* display = isShowing() ? displays.getDisplayForRect (getScreenBounds())
                                          : displays.getDisplayForPoint (juce::Desktop::getMousePosition().toFloat());
        if (display == nullptr)
            display = displays.getPrimaryDisplay();
        return display != nullptr ? display->userBounds.getSmallestIntegerContainer() : juce::Rectangle<int>();
    }

    bool AmbikaAudioProcessorEditor::sizeFitsScreen (juce::Point<int> size) const
    {
        if (! checkScreen) return true;
        const auto area = displayWorkArea();
        return area.isEmpty() || (size.x + kFrameWidth <= area.getWidth() && size.y + kFrameHeight <= area.getHeight());
    }

    float AmbikaAudioProcessorEditor::effectivePixelScale() const
    {
        // Pinned JUCE VST3 PluginScaleFactorManager sets the host-supplied
        // factor as the peer's custom platform scale. Do not multiply by a
        // second GetDpiForWindow value. Match its host-bounds conversion.
        if (auto* peer = getPeer())
            return dpi::validScale (getDesktopScaleFactor() * (float) peer->getPlatformScaleFactor());
        return 1.0f;
    }

    void AmbikaAudioProcessorEditor::fitToView()
    {
        const auto size = current->preferredSize();
        if (getWidth() == size.x && getHeight() == size.y)
            resized();
        else
            setSize (size.x, size.y);
    }

    void AmbikaAudioProcessorEditor::paint (juce::Graphics& g)
    {
        g.fillAll (juce::Colours::black);
    }

    void AmbikaAudioProcessorEditor::resized()
    {
        if (current != nullptr)
        {
            const auto raster = current->rasterSize();
            current->setBounds (0, 0, raster.x, raster.y);
        }
    }

    bool AmbikaAudioProcessorEditor::keyPressed (const juce::KeyPress& key)
    {
        // Keys reach the focused view first and bubble up here when it ignores them.
        return current != nullptr && ! current->hasKeyboardFocus (true) && current->keyPressed (key);
    }

    void AmbikaAudioProcessorEditor::timerCallback()
    {
        if (hardwareMidi != nullptr && hardwareMidiGeneration != audioProcessor.hardwareMidiStateGeneration())
            hardwareMidi.reset();
        if (current != nullptr && isShowing())
        {
            const auto scale = effectivePixelScale();
            const auto area = displayWorkArea();
            const bool changedScale = ! dpi::near (scale, appliedPixelScale);
            if (changedScale)
            {
                appliedPixelScale = scale;
                current->setHostPixelScale (scale);
            }
            if (! fittedWhenShown || area != lastWorkArea)
            {
                fittedWhenShown = true;
                lastWorkArea = area;
                if (! changedScale) current->fitToScreen();
            }
        }
        if (current != nullptr)
            current->tick();
    }
}
