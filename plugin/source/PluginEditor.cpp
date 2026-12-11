// Modified 2026 by Phaos: the editor is now a shell that holds one theme view.

#include "PluginEditor.h"

#include "HardwarePanelView.h"
#include "PixelFaceplateView.h"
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
        install (makeView (p.theme()));
        startTimerHz (30);
    }

    AmbikaAudioProcessorEditor::~AmbikaAudioProcessorEditor()
    {
        stopTimer();
        current.reset();
    }

    std::unique_ptr<ThemeView> AmbikaAudioProcessorEditor::makeView (const juce::String& id)
    {
        if (id == themes::hardware)
            return std::make_unique<HardwarePanelView> (audioProcessor);
        return std::make_unique<PixelFaceplateView> (audioProcessor);
    }

    void AmbikaAudioProcessorEditor::install (std::unique_ptr<ThemeView> v)
    {
        if (current != nullptr)
            removeChildComponent (current.get());
        current = std::move (v);
        installedSkin = audioProcessor.skin();
        addAndMakeVisible (*current);
        current->onPreferredSizeChanged = [this] { fitToView(); };
        current->sizeFits = [this] (juce::Point<int> size) { return sizeFitsScreen (size); };
        current->setHostPixelScale (appliedPixelScale);
        current->fitToScreen();
        juce::Component::SafePointer<AmbikaAudioProcessorEditor> safe (this);
        current->onDirectThemeRequest = [safe] (const juce::String& id)
        {
            juce::MessageManager::callAsync ([safe, id]
            {
                if (safe != nullptr)
                    safe->switchTheme (id, false);
            });
        };

        current->onSkinRequest = [safe] (const juce::String& id)
        {
            juce::MessageManager::callAsync ([safe, id]
            {
                if (safe != nullptr)
                    safe->switchSkin (id);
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
        // A look ("pixel" / "hardware") or a skin id (Skin.h).
        if (id == themes::pixel || id == themes::hardware)
            audioProcessor.setTheme (id);
        else
            audioProcessor.setSkin (id);
        if (current != nullptr && current->themeId() == audioProcessor.theme() && installedSkin == audioProcessor.skin())
            return;
        stopTimer();
        install (makeView (audioProcessor.theme()));
        if (keepOptions)
            current->showOptions();
        startTimerHz (30);
    }

    void AmbikaAudioProcessorEditor::switchSkin (const juce::String& id, bool keepOptions)
    {
        audioProcessor.setSkin (id);
        stopTimer();
        install (makeView (audioProcessor.theme()));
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
