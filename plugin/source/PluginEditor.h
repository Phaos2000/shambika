#pragma once

// Modified 2026 by Phaos: the editor is now a shell that holds one theme view
// (the pixel faceplate, which used to be this class, or the hardware panel).

#include <juce_audio_processors/juce_audio_processors.h>

#include <memory>

#include "ThemeView.h"

namespace ambika_plugin
{
    class AmbikaAudioProcessor;

    // The editor window: owns one ThemeView, gives it the whole area, drives
    // it from one 30 Hz timer and takes the window size from it. A theme
    // change is done later on the message thread (never inside the view's own
    // handler): stop the timer, swap the view, resize, restart the timer.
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
        // Switches at once (tools and tests); the views ask through
        // onThemeRequest, which switches asynchronously.
        void switchTheme (const juce::String& id);

    private:
        void timerCallback() override;
        std::unique_ptr<ThemeView> makeView (const juce::String& id);
        void install (std::unique_ptr<ThemeView>);
        void fitToView();

        AmbikaAudioProcessor& audioProcessor;
        std::unique_ptr<ThemeView> current;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AmbikaAudioProcessorEditor)
    };
}
