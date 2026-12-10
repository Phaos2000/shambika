#pragma once

#include <juce_graphics/juce_graphics.h>

#include "PixelGfx.h"
#include "ThemePalette.h"

namespace ambika_plugin
{
    inline constexpr const char* kBuiltinPanelSkinId = "panel";
    inline constexpr const char* kPixelSkinId = "pixel";

    enum class PanelSkinRenderer { panel, pixel };

    // A skin is a bounded, data-only appearance profile. It never supplies
    // controls, geometry, parameter IDs, event handlers or executable code.
    struct PanelSkin
    {
        juce::String id { kBuiltinPanelSkinId };
        juce::String name { "Panel" };
        juce::String author;
        PanelSkinRenderer renderer = PanelSkinRenderer::panel;
        palette::Theme colours { palette::kPanel };
        pixel::Palette pixelColours;
        int headerStyle = 5;
        int logoLook = 3;
        juce::Image artwork; // optional decorative 1008 x 648 backplate only
        bool custom = false;
    };

    struct PanelSkinLoadResult
    {
        PanelSkin skin;
        bool valid = false;
        juce::String error;
    };

    class PanelSkinManager
    {
    public:
        static juce::File userSkinsDirectory();
        static juce::String canonicalPreference (const juce::String& stored);
        static bool isSafeId (const juce::String& id);
        static PanelSkin builtIn();
        static PanelSkinLoadResult load (const juce::String& id);
        static PanelSkinLoadResult loadFromDirectory (const juce::File& folder,
                                                      const juce::File& root);
    };
}
