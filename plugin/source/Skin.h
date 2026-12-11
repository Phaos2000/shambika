// Modified 2026 by Phaos: new file, part of Shambika.

// User skins. A skin changes how the editor looks, never where anything is:
// every colour either look (Panel or Pixel) draws with, and Panel's pictures
// (knobs, keys, LEDs, screws, logo). Two skins are built in, PANEL (the
// default) and PIXEL; user skins are folders in Documents/Shambika/Skins,
// each with a skin.json and, for Panel, an optional images folder. Anything
// a skin leaves out, or gets wrong, falls back to its base look.

#pragma once

#include <juce_graphics/juce_graphics.h>

#include <array>
#include <map>
#include <memory>
#include <vector>

namespace ambika_plugin::skin
{
    // One colour role: its name in skin.json, its built-in value, and where
    // it shows (for SKINNING.md and the exported template).
    struct Role
    {
        const char* name;
        juce::uint32 argb;
        const char* where;
    };

    // Panel's roles in ink order: role i is the panel's ink i + 1 (ink 0 is
    // transparent), then the four key-face shades.
    const std::vector<Role>& panelRoles();
    constexpr int kPanelInkRoles = 24;
    // Pixel's roles in pixel::Ink order.
    const std::vector<Role>& pixelRoles();

    // Panel's pictures: file stems (images/<stem>_1x.png and _1h5x.png).
    struct Picture { const char* stem; const char* where; };
    const std::vector<Picture>& panelPictures();

    inline const char* const kPanelId = "panel";
    inline const char* const kPixelId = "pixel";
    inline const char* const kAmbikaId = "ambika";  // HARDWARE, built in (plugin/skins/Hardware)
    inline const char* const kUserPrefix = "user:";

    // A 5x7 lettering font from a skin's images/font.png: 16 columns by 8
    // rows of 6 x 8 cells, ASCII 0-127 left to right, top to bottom; a glyph
    // is the cell's top-left 5 x 7, an opaque pixel (alpha >= 128) is ink.
    // rows[c][r] bit n = column n from the left.
    struct Font5
    {
        std::array<std::array<uint8_t, 7>, 128> rows {};
    };

    // Where a skin puts one section of Panel (a frame, the display, the PART
    // keys...), in 1x window pixels; scale enlarges or shrinks it (0.5 - 2).
    struct Placement
    {
        int x = 0, y = 0;
        float scale = 1.0f;
    };

    struct Skin
    {
        juce::String id;      // kPanelId, kPixelId or kUserPrefix + folder name
        juce::String name;    // as listed (upper case in the options)
        juce::String author;
        juce::String base;    // themes::hardware or themes::pixel
        juce::File folder;    // user skins only
        bool embedded = false;  // HARDWARE: its files are in the plug-in
        std::map<juce::String, juce::uint32> colours;  // only the roles the skin sets
        juce::StringArray problems;  // what was ignored, for the options note

        // Panel: draw the built-in module frames and their tinted title strips
        // (a skin with its own background art usually turns them off; titles
        // are still drawn, in the legend colour).
        bool frames = true, strips = true;
        // Pixel: inks drawn as see-through, showing the skin's background art.
        juce::StringArray seeThrough;
        // Panel skins with their own layout ("layout" in skin.json): the
        // window size at 1x and where every section goes, for all pages
        // (modules) and per page ("synth-1", "synth"...: pages). The editor
        // refuses a layout that leaves any section unplaced, off the window,
        // or over another (see HardwarePanelView::validateLayout).
        bool hasLayout = false;
        int width = 1008, height = 648;
        std::map<juce::String, Placement> modules;
        std::map<juce::String, std::map<juce::String, Placement>> pages;
        // The placement of section `id` on page `pageName` half `half` (1, 2), or null.
        const Placement* place (const juce::String& pageName, int half, const juce::String& id) const;

        // The lettering, if the skin has images/font.png (else built in).
        std::shared_ptr<const Font5> font;

        juce::uint32 colour (const juce::String& role, juce::uint32 fallback) const;
        // images/<file>, ARGB; null when the skin has none (or it does not load).
        juce::Image image (const juce::String& file) const;
        // images/<file> as stored (empty: none), and every file in images/.
        juce::MemoryBlock data (const juce::String& file) const;
        juce::StringArray files() const;
        bool builtIn() const { return ! id.startsWith (kUserPrefix); }
    };

    // Documents/Shambika/Skins (not created here).
    juce::File userFolder();

    // Every skin id: the two built-in ones first, then the user skins found
    // (folders holding a skin.json) in name order.
    juce::StringArray available();

    // Loads a skin; an unknown or broken id gives the built-in Panel. Never null.
    std::shared_ptr<const Skin> load (const juce::String& id);

    // The base look of a skin id (themes::hardware or themes::pixel) without
    // keeping the skin.
    juce::String baseOf (const juce::String& id);

    // Writes a complete, editable copy of the skin to `dir` (created): its
    // skin.json with every role filled in and, for a Panel skin, every
    // picture (the skin's own or the built-in one). Returns false on a write
    // error. The copy is named after `name`.
    bool exportTo (const Skin&, const juce::File& dir, const juce::String& name);

    // A free folder in userFolder() for an export of `skin` ("<name> copy",
    // "<name> copy 2"...).
    juce::File exportFolderFor (const Skin&);

    // The skin after `current` in available(), wrapping round.
    juce::String nextId (const juce::String& current);

    // EXPORT: a complete copy of `skin` in userFolder() (see exportFolderFor),
    // named "<name> copy". Returns its id, or empty on a write error.
    juce::String exportCopy (const Skin&);

    // FOLDER: creates userFolder() and opens it in the file browser (tests:
    // only counts testFolderChooserRequests).
    void openUserFolder();

    // The built-in lettering of a look as a font sheet (see Font5), for EXPORT.
    juce::Image builtInFontSheet (const juce::String& base);

    // Parses "#rrggbb" or "#aarrggbb"; false if it is neither.
    bool parseColour (const juce::String&, juce::uint32& out);
}
