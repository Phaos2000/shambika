#pragma once

// Modified 2026 by Phaos: new file, part of the theme shell (Shambika).

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <vector>

namespace ambika_plugin
{
    namespace layout
    {
        // M95 padding rule, shared by both themes: the least distance between
        // any border (frame, table cell, button plate, drop-down layer, panel)
        // and its content, in base pixels at 1x (one sixth of the 24 px grid
        // line). Scale it with the window size through inset().
        constexpr int kInset = 4;
        inline int inset (float scale) { return juce::roundToInt ((float) kInset * scale); }
    }

    // One drawn element as the layout and click tests see it (M90). A view
    // lists what it draws, in window pixels at its current size.
    struct LayoutItem
    {
        enum Kind
        {
            frame,      // a framed group; children inside must keep the inset
            frameHead,  // a frame's title strip
            table,      // a table; hasClosingLine says whether its bottom rule is drawn
            cell,       // one table cell
            button,     // key / button / chip / toggle (clickable)
            plate,      // a label plate under a button
            knob,       // knob / encoder (value control)
            bar,        // amount bar / slider / number field (value control)
            listCell,   // a closed drop-down (clickable, opens a list)
            led,
            text,       // a text run; box is where it is drawn, content its needed size
            popup,      // an open list / panel layer
            popupEntry  // one entry of an open popup
        };

        Kind kind;
        juce::String group;               // same-kind elements in one group must match in size
        juce::String id;                  // parameter id or control name (unique per page)
        juce::Rectangle<int> box;         // drawn bounds
        juce::Rectangle<int> content;     // for frames/popups/plates/text: the bounds of what is inside
        juce::Rectangle<int> anchor;      // for popups: the trigger it opened from
        bool hasClosingLine = true;       // tables only
        bool onGrid = true;               // false: deliberately exempt from the column-grid check
    };

    class ThemeView;

    // Tests set this true: views then never move the system cursor (no
    // setScreenPosition / setMousePosition warps during knob drags).
    inline bool testNoCursorWarp = false;
    // Tests set this true: no native file chooser or folder reveal is launched.
    // The requested action is still observable by the harness.
    inline bool testNoFileChooser = false;
    inline int testFolderChooserRequests = 0;
    inline int testFolderRevealRequests = 0;
}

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

        // Steps down from the saved size, without saving, when that size does
        // not fit the screen (see sizeFits). The shell calls it on opening.
        virtual void fitToScreen() {}

        // Opens the options (the theme choice lives there); the shell calls it
        // after a theme change so the options stay open in the new view.
        virtual void showOptions() {}

        // Tests only (M90 / M81). collectLayout lists what the view draws now,
        // including any open popup. debugState is a short text of the view's
        // transient state (open list / panel and its level, selection, focus)
        // so a test can tell whether a click acted once. gridOrigin / gridStep
        // describe the column grid the view lays out on, in window pixels.
        virtual void collectLayout (std::vector<LayoutItem>&) const {}
        virtual juce::String debugState() const { return {}; }
        virtual juce::Point<int> gridOrigin() const { return {}; }
        virtual juce::Point<int> gridStep() const { return {}; }

        std::function<void()> onPreferredSizeChanged;
        std::function<void (const juce::String&)> onThemeRequest;
        std::function<void (const juce::String&)> onDirectThemeRequest;
        // Set by the shell: whether a window of this size fits the usable area
        // of the display the editor is on, with room left for the host's frame.
        // Unset (tools, tests): everything fits.
        std::function<bool (juce::Point<int>)> sizeFits;

    protected:
        bool fits (juce::Point<int> size) const { return ! sizeFits || sizeFits (size); }
    };

    namespace themes
    {
        inline const char* const pixel = "pixel";        // the pixel faceplate (default)
        inline const char* const hardware = "hardware";  // the hardware panel sprites
    }
}
