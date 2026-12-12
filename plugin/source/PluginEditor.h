#pragma once

// Modified 2026 by Phaos: the editor shell owns one Panel view. Visual skins
// alter its appearance without creating another editor or control layout.

#include <juce_audio_processors/juce_audio_processors.h>

#include <memory>

#include "ThemeView.h"

namespace ambika_plugin
{
    class AmbikaAudioProcessor;

    // The editor window owns one ThemeView, gives it the whole area, drives
    // it from one 30 Hz timer and takes the window size from it. A skin change
    // is deferred to the message thread: stop the timer, swap the view, resize,
    // and restart the timer.
    class AmbikaAudioProcessorEditor final : public juce::AudioProcessorEditor,
                                             private juce::Timer
    {
    public:
        explicit AmbikaAudioProcessorEditor (AmbikaAudioProcessor&);
        ~AmbikaAudioProcessorEditor() override;

        void paint (juce::Graphics&) override;
        void resized() override;
        bool keyPressed (const juce::KeyPress&) override;

        ThemeView* view() const { return current.get(); }
        // Switches the per-user Panel skin. Views ask through onThemeRequest,
        // which switches asynchronously.
        void switchTheme (const juce::String& id, bool keepOptions = true);
        // Off: every size counts as fitting (tests, so results do not depend
        // on the screen of the machine they run on).
        static inline bool checkScreen = true;
        // Whether a window of this size fits the usable area of the display
        // the editor is on (or, before it is shown, the one under the mouse),
        // leaving kFrameWidth x kFrameHeight for the host window around it.
        bool sizeFitsScreen (juce::Point<int> size) const;
        // A host's plug-in window adds a title bar and a thin border (about 30-40 px
        // in Reaper, Bitwig, Ableton and FL); 48 lets 1.5x (972 high) fit a 1080p
        // screen with a taskbar (about 1040 usable), as 80 did not (UA-037).
        static constexpr int kFrameWidth = 16, kFrameHeight = 48;

    private:
        void timerCallback() override;
        std::unique_ptr<ThemeView> makeView (const juce::String& id);
        void install (std::unique_ptr<ThemeView>);
        void fitToView();
        float effectivePixelScale() const;
        juce::Rectangle<int> displayWorkArea() const;

        AmbikaAudioProcessor& audioProcessor;
        std::unique_ptr<ThemeView> current;
        std::unique_ptr<juce::DialogWindow> hardwareMidi;
        unsigned hardwareMidiGeneration = 0;
        float appliedPixelScale = 1.0f;
        juce::Rectangle<int> lastWorkArea;
        bool fittedWhenShown = false;  // fitted again once on the real display

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AmbikaAudioProcessorEditor)
    };
}
