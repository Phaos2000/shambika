#include "PanelSkinManager.h"
#include "ShambikaSkins.h"

#include <cstring>
#include <utility>

namespace ambika_plugin
{
    namespace
    {
        constexpr int kManifestLimit = 8 * 1024;
        constexpr int kPaletteLimit = 16 * 1024;
        constexpr int kArtworkLimit = 2 * 1024 * 1024;
        constexpr int kArtworkWidth = 1008;
        constexpr int kArtworkHeight = 648;

        struct PanelColourField
        {
            const char* name;
            juce::uint32 palette::Theme::*member;
        };

        constexpr PanelColourField kPanelFields[] {
            { "accent", &palette::Theme::accent },
            { "accent_dim", &palette::Theme::accentDim },
            { "activity", &palette::Theme::activity },
            { "text_on_accent", &palette::Theme::textOnAccent },
            { "dim_legend", &palette::Theme::dimLegend },
            { "tint_warm", &palette::Theme::tintWarm },
            { "tint_cool", &palette::Theme::tintCool },
            { "tint_slate", &palette::Theme::tintSlate },
            { "neutral_strip", &palette::Theme::neutralStrip },
            { "warning", &palette::Theme::warning },
            { "tint_sequence", &palette::Theme::tintSequence },
            { "tint_multi", &palette::Theme::tintMulti },
            { "tint_config", &palette::Theme::tintConfig }
        };

        struct PixelColourField
        {
            const char* name;
            pixel::Ink ink;
        };

        constexpr PixelColourField kPixelFields[] {
            { "black", pixel::BLK },
            { "dark_1", pixel::D1 },
            { "dark_2", pixel::D2 },
            { "dark_3", pixel::D3 },
            { "mid", pixel::MID },
            { "light", pixel::LT },
            { "white", pixel::WH },
            { "display_off", pixel::VOFF },
            { "display_halo", pixel::VHALO },
            { "display_on", pixel::VON },
            { "led_off", pixel::LED_OFF },
            { "led_on", pixel::LED_ON },
            { "wood_dark", pixel::WOOD_DK },
            { "wood_light", pixel::WOOD_LT },
            { "gold", pixel::GOLD },
            { "navy", pixel::NAVY },
            { "gold_dim", pixel::GOLD_DIM },
            { "tint_warm", pixel::TINT_WARM },
            { "tint_cool", pixel::TINT_COOL },
            { "tint_slate", pixel::TINT_SLATE },
            { "tint_sequence", pixel::TINT_SEQ },
            { "tint_multi", pixel::TINT_MULTI },
            { "key_face", pixel::KEY_FACE },
            { "key_edge", pixel::KEY_EDGE }
        };

        PanelSkinLoadResult rejected (const juce::String& why)
        {
            PanelSkinLoadResult result;
            result.skin = PanelSkinManager::builtIn();
            result.valid = false;
            result.error = why;
            return result;
        }

        bool readText (const juce::File& file, int limit, juce::String& text)
        {
            if (! file.existsAsFile() || file.isSymbolicLink())
                return false;
            const auto size = file.getSize();
            if (size <= 0 || size > limit)
                return false;
            text = file.loadFileAsString();
            return text.isNotEmpty() && text.getNumBytesAsUTF8() <= limit;
        }

        bool parseColour (const juce::var& value, juce::uint32& colour)
        {
            if (! value.isString())
                return false;
            const auto text = value.toString();
            if (text.length() != 7 || text[0] != '#')
                return false;
            const auto hex = text.substring (1);
            if (! hex.containsOnly ("0123456789abcdefABCDEF"))
                return false;
            colour = 0xff000000u | (static_cast<juce::uint32> (hex.getHexValue32()) & 0x00ffffffu);
            return true;
        }

        juce::uint32 readBigEndian (const juce::uint8* p)
        {
            return (static_cast<juce::uint32> (p[0]) << 24)
                 | (static_cast<juce::uint32> (p[1]) << 16)
                 | (static_cast<juce::uint32> (p[2]) << 8)
                 | static_cast<juce::uint32> (p[3]);
        }

        bool readExactly (juce::InputStream& stream, void* destination, int bytes)
        {
            auto* output = static_cast<juce::uint8*> (destination);
            int total = 0;
            while (total < bytes)
            {
                const int count = stream.read (output + total, bytes - total);
                if (count <= 0)
                    return false;
                total += count;
            }
            return true;
        }

        bool loadArtwork (const juce::File& file, juce::Image& image, juce::String& error)
        {
            if (! file.existsAsFile() || file.isSymbolicLink())
            {
                error = "panel.png is not a regular file";
                return false;
            }

            const auto size = file.getSize();
            if (size < 24 || size > kArtworkLimit)
            {
                error = "panel.png exceeds the size limit or is truncated";
                return false;
            }

            auto stream = file.createInputStream();
            if (stream == nullptr)
            {
                error = "panel.png could not be opened";
                return false;
            }

            juce::uint8 header[24] {};
            if (! readExactly (*stream, header, 24))
            {
                error = "panel.png has an incomplete header";
                return false;
            }

            constexpr juce::uint8 signature[8] { 137, 80, 78, 71, 13, 10, 26, 10 };
            if (std::memcmp (header, signature, sizeof (signature)) != 0
                || std::memcmp (header + 12, "IHDR", 4) != 0)
            {
                error = "panel.png must be a PNG image";
                return false;
            }

            if (readBigEndian (header + 16) != kArtworkWidth
                || readBigEndian (header + 20) != kArtworkHeight)
            {
                error = "panel.png must be exactly 1008 x 648 pixels";
                return false;
            }

            juce::MemoryBlock bytes;
            bytes.setSize (static_cast<size_t> (size), false);
            stream->setPosition (0);
            if (! readExactly (*stream, bytes.getData(), static_cast<int> (size)))
            {
                error = "panel.png could not be read completely";
                return false;
            }

            auto decoded = juce::ImageFileFormat::loadFrom (bytes.getData(), bytes.getSize());
            if (decoded.isNull() || decoded.getWidth() != kArtworkWidth || decoded.getHeight() != kArtworkHeight)
            {
                error = "panel.png could not be decoded at the required dimensions";
                return false;
            }

            image = decoded.convertedToFormat (juce::Image::ARGB);
            if (image.isNull())
            {
                error = "panel.png could not be converted";
                return false;
            }
            return true;
        }

        bool isDirectChild (const juce::File& folder, const juce::File& root)
        {
            if (! root.isDirectory() || root.isSymbolicLink()
                || ! folder.isDirectory() || folder.isSymbolicLink())
                return false;
            return folder.getParentDirectory().getFullPathName().equalsIgnoreCase (root.getFullPathName());
        }

        bool installBundledPixel (const juce::File& root)
        {
            if (root.isSymbolicLink())
                return false;
            root.createDirectory();
            if (! root.isDirectory())
                return false;

            const auto folder = root.getChildFile ("pixel");
            if (folder.exists() || folder.isSymbolicLink())
                return false;
            if (! folder.createDirectory().wasOk())
                return false;

            const bool manifestWritten = folder.getChildFile ("manifest.json").replaceWithData (
                ShambikaSkins::pixel_manifest_json,
                static_cast<size_t> (ShambikaSkins::pixel_manifest_jsonSize));
            const bool paletteWritten = folder.getChildFile ("palette.json").replaceWithData (
                ShambikaSkins::pixel_palette_json,
                static_cast<size_t> (ShambikaSkins::pixel_palette_jsonSize));
            if (! manifestWritten || ! paletteWritten)
            {
                folder.deleteRecursively();
                return false;
            }
            return true;
        }

        palette::Theme panelThemeFromPixel (const pixel::Palette& p)
        {
            return {
                p.argb (pixel::GOLD),
                p.argb (pixel::GOLD_DIM),
                p.argb (pixel::LED_ON),
                p.argb (pixel::D1),
                p.argb (pixel::MID),
                p.argb (pixel::TINT_WARM),
                p.argb (pixel::TINT_COOL),
                p.argb (pixel::TINT_SLATE),
                p.argb (pixel::D3),
                p.argb (pixel::LED_ON),
                p.argb (pixel::TINT_SEQ),
                p.argb (pixel::TINT_MULTI),
                p.argb (pixel::NAVY)
            };
        }
    }

    juce::File PanelSkinManager::userSkinsDirectory()
    {
       #if defined (AMBIKA_TEST_ISOLATED_PATHS)
        return juce::File (AMBIKA_TEST_DATA_ROOT).getChildFile ("AppData")
            .getChildFile ("Shambika").getChildFile ("Skins");
       #else
        return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
            .getChildFile ("Shambika").getChildFile ("Skins");
       #endif
    }

    juce::String PanelSkinManager::canonicalPreference (const juce::String& stored)
    {
        if (stored.isEmpty() || stored == "hardware")
            return kBuiltinPanelSkinId;
        return isSafeId (stored) ? stored : juce::String (kBuiltinPanelSkinId);
    }

    bool PanelSkinManager::isSafeId (const juce::String& id)
    {
        return id.isNotEmpty() && id.length() <= 40
            && id.containsOnly ("abcdefghijklmnopqrstuvwxyz0123456789-_");
    }

    PanelSkin PanelSkinManager::builtIn()
    {
        PanelSkin skin;
        skin.id = kBuiltinPanelSkinId;
        skin.name = "Panel";
        skin.renderer = PanelSkinRenderer::panel;
        skin.colours = palette::kPanel;
        skin.custom = false;
        return skin;
    }

    PanelSkinLoadResult PanelSkinManager::load (const juce::String& requestedId)
    {
        auto* manager = juce::MessageManager::getInstance();
        jassert (manager == nullptr || manager->isThisTheMessageThread());

        const auto id = canonicalPreference (requestedId);
        if (id == kBuiltinPanelSkinId)
            return { builtIn(), true, {} };

        const auto root = userSkinsDirectory();
        const auto folder = root.getChildFile (id);
        if (id == kPixelSkinId && ! folder.exists() && ! folder.isSymbolicLink())
        {
            if (! installBundledPixel (root))
                return rejected ("The shipped Pixel skin could not be installed in the user Skins folder");
        }

        return loadFromDirectory (folder, root);
    }

    PanelSkinLoadResult PanelSkinManager::loadFromDirectory (const juce::File& folder,
                                                              const juce::File& root)
    {
        auto* manager = juce::MessageManager::getInstance();
        jassert (manager == nullptr || manager->isThisTheMessageThread());

        if (! isDirectChild (folder, root))
            return rejected ("Choose a skin folder directly inside the Shambika Skins folder");

        const auto manifestFile = folder.getChildFile ("manifest.json");
        juce::String manifestText;
        if (! readText (manifestFile, kManifestLimit, manifestText))
            return rejected ("manifest.json is missing, unreadable or too large");

        const auto manifest = juce::JSON::parse (manifestText);
        const auto* manifestObject = manifest.getDynamicObject();
        if (manifestObject == nullptr)
            return rejected ("manifest.json is not a valid JSON object");

        const auto manifestVersion = manifestObject->getProperty ("schema_version");
        if (! manifestVersion.isInt() || static_cast<int> (manifestVersion) != 1)
            return rejected ("This skin uses an unsupported manifest version");

        const auto idValue = manifestObject->getProperty ("id");
        const auto nameValue = manifestObject->getProperty ("name");
        const auto authorValue = manifestObject->getProperty ("author");
        const auto rendererValue = manifestObject->getProperty ("renderer");
        if (! idValue.isString() || ! nameValue.isString()
            || (! authorValue.isVoid() && ! authorValue.isString())
            || (! rendererValue.isVoid() && ! rendererValue.isString()))
            return rejected ("manifest.json has invalid field types");

        const auto id = idValue.toString();
        const auto name = nameValue.toString();
        const auto author = authorValue.toString();
        const auto rendererName = rendererValue.isVoid() ? juce::String ("panel") : rendererValue.toString();
        if (! isSafeId (id) || id != folder.getFileName())
            return rejected ("The manifest id must match the skin folder name");
        if (id == kBuiltinPanelSkinId)
            return rejected ("The id 'panel' is reserved for the built-in Panel");
        if (name.trim().isEmpty() || name.length() > 64 || author.length() > 64)
            return rejected ("The skin name or author is invalid");
        if (rendererName != "panel" && rendererName != "pixel")
            return rejected ("The skin requests an unsupported renderer");

        const auto headerValue = manifestObject->getProperty ("header_style");
        const auto logoValue = manifestObject->getProperty ("logo_look");
        if ((! headerValue.isVoid() && ! headerValue.isInt())
            || (! logoValue.isVoid() && ! logoValue.isInt()))
            return rejected ("manifest.json has invalid visual-style settings");
        const int headerStyle = headerValue.isVoid() ? 5 : static_cast<int> (headerValue);
        const int logoLook = logoValue.isVoid() ? 0 : static_cast<int> (logoValue);
        if (headerStyle < 0 || headerStyle > 9 || logoLook < 0 || logoLook > 3)
            return rejected ("manifest.json visual-style setting is out of range");

        const auto paletteFile = folder.getChildFile ("palette.json");
        juce::String paletteText;
        if (! readText (paletteFile, kPaletteLimit, paletteText))
            return rejected ("palette.json is missing, unreadable or too large");

        const auto paletteValue = juce::JSON::parse (paletteText);
        const auto* paletteObject = paletteValue.getDynamicObject();
        if (paletteObject == nullptr)
            return rejected ("palette.json is not a valid JSON object");

        const auto paletteVersion = paletteObject->getProperty ("schema_version");
        if (! paletteVersion.isInt() || static_cast<int> (paletteVersion) != 1)
            return rejected ("This skin uses an unsupported palette version");

        auto loaded = builtIn();
        if (rendererName == "pixel")
        {
            std::array<juce::uint32, pixel::kNumInks> inks {};
            for (const auto& field : kPixelFields)
            {
                juce::uint32 colour = 0;
                if (! parseColour (paletteObject->getProperty (field.name), colour))
                    return rejected (juce::String ("palette.json has an invalid or missing colour: ") + field.name);
                inks[(size_t) field.ink] = colour;
            }
            loaded.pixelColours.setInks (inks);
            loaded.colours = panelThemeFromPixel (loaded.pixelColours);
            loaded.renderer = PanelSkinRenderer::pixel;
        }
        else
        {
            for (const auto& field : kPanelFields)
            {
                juce::uint32 colour = 0;
                if (! parseColour (paletteObject->getProperty (field.name), colour))
                    return rejected (juce::String ("palette.json has an invalid or missing colour: ") + field.name);
                loaded.colours.*(field.member) = colour;
            }
            loaded.renderer = PanelSkinRenderer::panel;
        }

        const auto artworkFile = folder.getChildFile ("panel.png");
        if (artworkFile.exists() || artworkFile.isSymbolicLink())
        {
            juce::String error;
            if (! loadArtwork (artworkFile, loaded.artwork, error))
                return rejected (error);
        }

        loaded.id = id;
        loaded.name = name.trim();
        loaded.author = author.trim();
        loaded.headerStyle = headerStyle;
        loaded.logoLook = logoLook;
        loaded.custom = true;
        return { std::move (loaded), true, {} };
    }
}
