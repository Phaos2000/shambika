#pragma once

// Modified 2026 by Phaos: new file, part of the theme shell (Shambika).

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

namespace ambika_plugin
{
    // One look of the editor. The editor (a shell) owns exactly one view, gives
    // it its whole area, drives it from one timer and swaps it when the theme
    // changes. A view never resizes the window itself: it changes the size it
    // wants and calls onPreferredSizeChanged, and asks for another theme with
    // onThemeRequest (the shell switches later, never inside that call).
    class ThemeView : public juce::Component
    {
    public:
        ~ThemeView() override = default;

        virtual juce::String themeId() const = 0;
        virtual juce::Point<int> preferredSize() const = 0;
        // Called by the shell's timer, 30 times a second.
        virtual void tick() = 0;

        std::function<void()> onPreferredSizeChanged;
        std::function<void (const juce::String&)> onThemeRequest;
    };

    namespace themes
    {
        inline const char* const pixel = "pixel";        // the pixel faceplate (default)
        inline const char* const hardware = "hardware";  // the hardware panel sprites
    }
}
