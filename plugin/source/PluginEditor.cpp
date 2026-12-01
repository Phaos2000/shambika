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
        addAndMakeVisible (*current);
        current->onPreferredSizeChanged = [this] { fitToView(); };
        current->sizeFits = [this] (juce::Point<int> size) { return sizeFitsScreen (size); };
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
        audioProcessor.setTheme (id);
        if (current != nullptr && current->themeId() == audioProcessor.theme())
            return;
        stopTimer();
        install (makeView (audioProcessor.theme()));
        if (keepOptions)
            current->showOptions();
        startTimerHz (30);
    }

    bool AmbikaAudioProcessorEditor::sizeFitsScreen (juce::Point<int> size) const
    {
        if (! checkScreen)
            return true;
        const auto& displays = juce::Desktop::getInstance().getDisplays();
        const auto* display = isShowing() ? displays.getDisplayForRect (getScreenBounds())
                                          : displays.getDisplayForPoint (juce::Desktop::getMousePosition().toFloat());
        if (display == nullptr)
            display = displays.getPrimaryDisplay();
        if (display == nullptr)
            return true;
        const auto area = display->userBounds;  // the screen less the taskbar
        return size.x + kFrameWidth <= area.getWidth() && size.y + kFrameHeight <= area.getHeight();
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
            current->setBounds (getLocalBounds());
    }

    bool AmbikaAudioProcessorEditor::keyPressed (const juce::KeyPress& key)
    {
        // Keys reach the focused view first and bubble up here when it ignores them.
        return current != nullptr && ! current->hasKeyboardFocus (true) && current->keyPressed (key);
    }

    void AmbikaAudioProcessorEditor::timerCallback()
    {
        if (current != nullptr && ! fittedWhenShown && isShowing())
        {
            // The host may open the window on another display than the one
            // under the mouse: check once more where it really is.
            fittedWhenShown = true;
            current->fitToScreen();
        }
        if (current != nullptr)
            current->tick();
    }
}
