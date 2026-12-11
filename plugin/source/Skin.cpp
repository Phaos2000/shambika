// Modified 2026 by Phaos: new file, part of Shambika.

#include "Skin.h"

#include "CharLcd.h"
#include "PixelGfx.h"
#include "PresetManager.h"
#include "ThemePalette.h"
#include "ThemeView.h"
#include "ShambikaHardware.h"
#include "ShambikaSkins.h"

namespace ambika_plugin::skin
{
    namespace
    {
        constexpr const palette::Theme& kHw = palette::kHardware;

        juce::String hex (juce::uint32 argb)
        {
            const bool opaque = (argb >> 24) == 0xff;
            return "#" + juce::String::toHexString ((juce::int64) (opaque ? (argb & 0xffffff) : argb))
                             .paddedLeft ('0', opaque ? 6 : 8).toLowerCase();
        }

        std::shared_ptr<const Font5> fontFrom (const juce::Image& sheet)
        {
            if (sheet.getWidth() != 16 * 6 || sheet.getHeight() != 8 * 8)
                return {};
            auto f = std::make_shared<Font5>();
            for (int c = 0; c < 128; ++c)
                for (int r = 0; r < 7; ++r)
                {
                    uint8_t bits = 0;
                    for (int n = 0; n < 5; ++n)
                        if (sheet.getPixelAt ((c % 16) * 6 + n, (c / 16) * 8 + r).getAlpha() >= 128)
                            bits |= (uint8_t) (1u << n);
                    f->rows[(size_t) c][(size_t) r] = bits;
                }
            return f;
        }

        std::shared_ptr<Skin> builtIn (const juce::String& id)
        {
            auto s = std::make_shared<Skin>();
            s->id = id;
            s->author = "Phaos";
            if (id == kPixelId) { s->name = "Pixel"; s->base = themes::pixel; }
            else                { s->id = kPanelId; s->name = "Panel"; s->base = themes::hardware; }
            return s;
        }

        const std::vector<Role>& rolesFor (const juce::String& base)
        {
            return base == themes::pixel ? pixelRoles() : panelRoles();
        }
    }

    const std::vector<Role>& panelRoles()
    {
        static const std::vector<Role> roles {
            { "outline",          0xff000000, "outlines and the darkest shadows" },
            { "plate",            0xff0a0b0d, "panel ground; text on lit keys" },
            { "held",             0xff131518, "module faces, list backgrounds" },
            { "field",            0xff1c1f23, "value fields, the selected list line" },
            { "body",             0xff272a2e, "unlit keys and chips, bar bodies" },
            { "lit",              kHw.neutralStrip, "frame lines and table rules" },
            { "grey",             kHw.dimLegend, "dim legends, inactive keys" },
            { "legend",           0xfff6f6f2, "legends, lit keys, the value cursor" },
            { "white",            0xffffffff, "pure white highlights" },
            { "lcdBack",          0xff0b0f04, "display background" },
            { "lcdOff",           0xff1b2607, "display: unlit dots" },
            { "lcdOn",            0xffb4e61e, "display: lit dots, HELP headings" },
            { "green",            0xff3cdc3c, "spare green (OK marks)" },
            { "accent",           kHw.accent, "accent: selections, lit LEDs' meaning" },
            { "warning",          kHw.warning, "warnings, clipping" },
            { "accentDim",        kHw.accentDim, "dim accent (backgrounds of selections)" },
            { "activity",         kHw.activity, "note activity, second states (blue LEDs)" },
            { "tintWarm",         kHw.tintWarm, "section strips: oscillators, mixer" },
            { "tintCool",         kHw.tintCool, "section strips: filter, voice LFO, out" },
            { "tintSlate",        kHw.tintSlate, "section strips: envelopes, LFOs, modulation" },
            { "tintSequence",     kHw.tintSequence, "section strips: arpeggiator, sequencer" },
            { "tintMulti",        kHw.tintMulti, "section strips: voices" },
            { "tintConfig",       kHw.tintConfig, "section strips: settings, library, options" },
            { "librarySecondary", 0xffb8bbc0, "second-line text in the library" },
            { "keyFaceTop",       0xff303338, "key sprite: face, top" },
            { "keyFaceBottom",    0xff222428, "key sprite: face, bottom" },
            { "keyEdgeTop",       0xff373a3f, "key sprite: top edge" },
            { "keyEdgeBottom",    0xff17181b, "key sprite: bottom edge" },
        };
        return roles;
    }

    const std::vector<Role>& pixelRoles()
    {
        static const std::vector<Role> roles = []
        {
            const char* const names[pixel::kNumInks][2] = {
                { "black", "outlines, the darkest ground" },
                { "dark1", "faceplate ground" },
                { "dark2", "wells, frames" },
                { "dark3", "raised parts, knob bodies" },
                { "mid", "dim text, knob markings" },
                { "light", "legends" },
                { "white", "bright text, highlights" },
                { "displayOff", "display: unlit dots (the COLOURS display pick replaces it)" },
                { "displayHalo", "display: glow (the COLOURS display pick replaces it)" },
                { "displayOn", "display: lit dots (the COLOURS display pick replaces it)" },
                { "ledOff", "LED unlit (the COLOURS LED pick replaces it)" },
                { "ledOn", "LED lit (the COLOURS LED pick replaces it)" },
                { "woodDark", "section frames in some header styles" },
                { "woodLight", "spare" },
                { "accent", "accent: selections, the additions mark" },
                { "navy", "section frames in some header styles" },
                { "accentDim", "dim accent" },
                { "tintWarm", "section strips: oscillators, mixer" },
                { "tintCool", "section strips: filter, voice LFO, out" },
                { "tintSlate", "section strips: envelopes, LFOs, modulation" },
                { "tintSequence", "section strips: arpeggiator, sequencer" },
                { "tintMulti", "section strips: voices" },
                { "keyFace", "key faces" },
                { "keyEdge", "key edges" },
            };
            std::vector<Role> r;
            for (int i = 0; i < pixel::kNumInks; ++i)
                r.push_back ({ names[i][0], pixel::defaultArgb (i), names[i][1] });
            return r;
        }();
        return roles;
    }

    const std::vector<Picture>& panelPictures()
    {
        static const std::vector<Picture> pictures {
            { "knob",      "knob filmstrip: 31 square frames stacked top to bottom, minimum first" },
            { "knobdata",  "the DATA encoder: one square frame" },
            { "key",       "a key, up (its face is then painted with the keyFace/keyEdge colours: set those to #00000000 to keep your own face)" },
            { "keydown",   "a key, held down" },
            { "ledoff",    "LED, unlit" },
            { "ledorange", "LED, lit" },
            { "ledactivity", "LED, note activity (optional: without it, the built-in lit LED in the activity colour)" },
            { "ledred",    "LED, red (warnings)" },
            { "screw",     "corner screw" },
            { "logo",      "the logo, top left" },
        };
        return pictures;
    }

    bool parseColour (const juce::String& text, juce::uint32& out)
    {
        auto t = text.trim();
        if (! t.startsWithChar ('#'))
            return false;
        t = t.substring (1);
        if ((t.length() != 6 && t.length() != 8) || ! t.containsOnly ("0123456789abcdefABCDEF"))
            return false;
        out = (juce::uint32) t.getHexValue64();
        if (t.length() == 6)
            out |= 0xff000000u;
        return true;
    }

    const Placement* Skin::place (const juce::String& pageName, int half, const juce::String& id) const
    {
        for (const auto& key : { pageName + "-" + juce::String (half), pageName })
            if (const auto p = pages.find (key); p != pages.end())
                if (const auto m = p->second.find (id); m != p->second.end())
                    return &m->second;
        if (const auto m = modules.find (id); m != modules.end())
            return &m->second;
        return nullptr;
    }

    juce::uint32 Skin::colour (const juce::String& role, juce::uint32 fallback) const
    {
        const auto it = colours.find (role);
        return it != colours.end() ? it->second : fallback;
    }

    juce::MemoryBlock Skin::data (const juce::String& file) const
    {
        if (embedded)
        {
            for (int i = 0; i < ShambikaSkins::namedResourceListSize; ++i)
                if (file == ShambikaSkins::originalFilenames[i])
                {
                    int size = 0;
                    const char* bytes = ShambikaSkins::getNamedResource (ShambikaSkins::namedResourceList[i], size);
                    return { bytes, (size_t) size };
                }
            return {};
        }
        if (folder == juce::File())
            return {};
        const auto f = folder.getChildFile ("images").getChildFile (file);
        juce::MemoryBlock block;
        if (f.existsAsFile() && f.getSize() <= 16 * 1024 * 1024)
            f.loadFileAsData (block);
        return block;
    }

    juce::StringArray Skin::files() const
    {
        juce::StringArray list;
        if (embedded)
        {
            for (int i = 0; i < ShambikaSkins::namedResourceListSize; ++i)
                if (juce::String (ShambikaSkins::originalFilenames[i]).endsWithIgnoreCase (".png"))
                    list.add (ShambikaSkins::originalFilenames[i]);
        }
        else if (folder != juce::File())
            for (const auto& f : folder.getChildFile ("images").findChildFiles (juce::File::findFiles, false, "*.png"))
                list.add (f.getFileName());
        list.sortNatural();
        return list;
    }

    juce::Image Skin::image (const juce::String& file) const
    {
        const auto bytes = data (file);
        if (bytes.isEmpty())
            return {};
        auto image = juce::ImageFileFormat::loadFrom (bytes.getData(), bytes.getSize());
        if (! image.isValid())
            return {};
        return juce::SoftwareImageType().convert (image.convertedToFormat (juce::Image::ARGB));
    }

    juce::File userFolder() { return PresetManager::userFolder().getChildFile ("Skins"); }

    juce::StringArray available()
    {
        juce::StringArray ids { kPanelId, kPixelId, kAmbikaId };
        juce::StringArray names;
        for (const auto& d : userFolder().findChildFiles (juce::File::findDirectories, false))
            if (d.getChildFile ("skin.json").existsAsFile())
                names.add (d.getFileName());
        names.sortNatural();
        for (const auto& n : names)
            ids.add (kUserPrefix + n);
        return ids;
    }

    std::shared_ptr<const Skin> load (const juce::String& id)
    {
        auto s = std::make_shared<Skin>();
        s->id = id;
        juce::var json;
        if (id == kAmbikaId)
        {
            s->embedded = true;
            s->name = "Hardware";
            int size = 0;
            const char* text = ShambikaSkins::getNamedResource ("skin_json", size);
            json = juce::JSON::parse (juce::String::fromUTF8 (text, size));
        }
        else if (! id.startsWith (kUserPrefix))
            return builtIn (id);
        else
        {
            const auto folder = userFolder().getChildFile (id.fromFirstOccurrenceOf (kUserPrefix, false, false));
            const auto file = folder.getChildFile ("skin.json");
            if (! file.existsAsFile())
                return builtIn (kPanelId);
            s->folder = folder;
            s->name = folder.getFileName();
            json = juce::JSON::parse (file);
        }
        if (! json.isObject())
        {
            s->base = themes::hardware;
            s->problems.add ("skin.json is not valid JSON");
            return s;
        }
        if (const auto n = json.getProperty ("name", {}).toString().trim(); n.isNotEmpty())
            s->name = n.substring (0, 24);
        s->author = json.getProperty ("author", {}).toString().substring (0, 40);
        const auto base = json.getProperty ("base", "panel").toString().trim().toLowerCase();
        s->base = base == "pixel" ? themes::pixel : themes::hardware;
        if (base != "pixel" && base != "panel")
            s->problems.add ("base \"" + base + "\" unknown: panel used");

        if (auto* panel = json.getProperty ("panel", {}).getDynamicObject())
        {
            s->frames = ! panel->hasProperty ("frames") || (bool) panel->getProperty ("frames");
            s->strips = ! panel->hasProperty ("strips") || (bool) panel->getProperty ("strips");
        }
        if (auto* layout = json.getProperty ("layout", {}).getDynamicObject())
        {
            // [x, y], [x, y, scale] or { "x", "y", "scale" }.
            const auto placement = [&s] (const juce::String& where, const juce::var& v, Placement& out)
            {
                juce::var x, y, scale = 1.0;
                if (auto* a = v.getArray(); a != nullptr && (a->size() == 2 || a->size() == 3))
                {
                    x = (*a)[0]; y = (*a)[1];
                    if (a->size() == 3) scale = (*a)[2];
                }
                else if (auto* o = v.getDynamicObject())
                {
                    x = o->getProperty ("x"); y = o->getProperty ("y");
                    if (o->hasProperty ("scale")) scale = o->getProperty ("scale");
                }
                const auto number = [] (const juce::var& n) { return n.isInt() || n.isInt64() || n.isDouble(); };
                if (! number (x) || ! number (y) || ! number (scale) || (double) scale < 0.5 || (double) scale > 2.0)
                {
                    s->problems.add ("layout: " + where + " needs [x, y] or [x, y, scale 0.5-2]");
                    return false;
                }
                out = { juce::roundToInt ((double) x), juce::roundToInt ((double) y), (float) (double) scale };
                return true;
            };
            s->hasLayout = true;
            s->width = juce::jlimit (640, 2048, layout->hasProperty ("width") ? (int) layout->getProperty ("width") : 1008);
            s->height = juce::jlimit (400, 1400, layout->hasProperty ("height") ? (int) layout->getProperty ("height") : 648);
            if (auto* modules = layout->getProperty ("modules").getDynamicObject())
                for (const auto& m : modules->getProperties())
                {
                    Placement p;
                    if (placement (m.name.toString(), m.value, p))
                        s->modules[m.name.toString()] = p;
                }
            if (auto* pagesObject = layout->getProperty ("pages").getDynamicObject())
                for (const auto& page : pagesObject->getProperties())
                    if (auto* sections = page.value.getDynamicObject())
                        for (const auto& m : sections->getProperties())
                        {
                            Placement p;
                            if (placement (page.name.toString() + " " + m.name.toString(), m.value, p))
                                s->pages[page.name.toString()][m.name.toString()] = p;
                        }
        }
        if (auto* pixelOptions = json.getProperty ("pixel", {}).getDynamicObject())
            if (auto* list = pixelOptions->getProperty ("seeThrough").getArray())
                for (const auto& v : *list)
                {
                    const auto role = v.toString();
                    const auto& pr = pixelRoles();
                    if (std::any_of (pr.begin(), pr.end(), [&] (const Role& r) { return role == r.name; }))
                        s->seeThrough.addIfNotAlreadyThere (role);
                    else
                        s->problems.add ("seeThrough: unknown ink " + role);
                }
        if (const auto sheet = s->image ("font.png"); sheet.isValid())
        {
            s->font = fontFrom (sheet);
            if (s->font == nullptr)
                s->problems.add ("font.png is not 96 x 64");
        }

        const auto& roles = rolesFor (s->base);
        if (auto* colours = json.getProperty ("colours", {}).getDynamicObject())
            for (const auto& p : colours->getProperties())
            {
                const auto role = p.name.toString();
                const bool known = std::any_of (roles.begin(), roles.end(),
                                                [&] (const Role& r) { return role == r.name; });
                juce::uint32 c = 0;
                if (! known)
                    s->problems.add ("unknown colour role " + role);
                else if (! parseColour (p.value.toString(), c))
                    s->problems.add (role + ": not a #rrggbb colour");
                else
                    s->colours[role] = c;
            }
        return s;
    }

    juce::String baseOf (const juce::String& id)
    {
        if (id == kPixelId) return themes::pixel;
        if (! id.startsWith (kUserPrefix) && id != kAmbikaId) return themes::hardware;
        return load (id)->base;
    }

    bool exportTo (const Skin& s, const juce::File& dir, const juce::String& name)
    {
        if (! dir.createDirectory())
            return false;
        const bool pixelBase = s.base == themes::pixel;
        auto* root = new juce::DynamicObject();
        root->setProperty ("name", name);
        root->setProperty ("author", s.author);
        root->setProperty ("base", pixelBase ? "pixel" : "panel");
        auto* colours = new juce::DynamicObject();
        for (const auto& r : rolesFor (s.base))
            colours->setProperty (r.name, hex (s.colour (r.name, r.argb)));
        root->setProperty ("colours", juce::var (colours));
        if (pixelBase)
        {
            auto* options = new juce::DynamicObject();
            juce::Array<juce::var> list;
            for (const auto& r : s.seeThrough)
                list.add (r);
            options->setProperty ("seeThrough", list);
            root->setProperty ("pixel", juce::var (options));
        }
        else
        {
            auto* options = new juce::DynamicObject();
            options->setProperty ("frames", s.frames);
            options->setProperty ("strips", s.strips);
            root->setProperty ("panel", juce::var (options));
        }
        if (s.hasLayout)
        {
            const auto placed = [] (const Placement& p)
            {
                juce::Array<juce::var> a { p.x, p.y };
                if (p.scale != 1.0f)
                    a.add (p.scale);
                return juce::var (a);
            };
            auto* layout = new juce::DynamicObject();
            layout->setProperty ("width", s.width);
            layout->setProperty ("height", s.height);
            auto* modules = new juce::DynamicObject();
            for (const auto& [id, p] : s.modules)
                modules->setProperty (id, placed (p));
            layout->setProperty ("modules", juce::var (modules));
            auto* pagesObject = new juce::DynamicObject();
            for (const auto& [page, sections] : s.pages)
            {
                auto* o = new juce::DynamicObject();
                for (const auto& [id, p] : sections)
                    o->setProperty (id, placed (p));
                pagesObject->setProperty (page, juce::var (o));
            }
            layout->setProperty ("pages", juce::var (pagesObject));
            root->setProperty ("layout", juce::var (layout));
        }
        if (! dir.getChildFile ("skin.json").replaceWithText (juce::JSON::toString (juce::var (root)) + "\n"))
            return false;

        const auto images = dir.getChildFile ("images");
        if (! images.createDirectory())
            return false;
        // Every file of the skin (backgrounds, pictures, the font) byte for
        // byte, never decoded and saved again (that would round soft edges);
        // the built-in font sheet and pictures for what the skin has not.
        for (const auto& file : s.files())
            if (! images.getChildFile (file).replaceWithData (s.data (file).getData(), s.data (file).getSize()))
                return false;
        if (! images.getChildFile ("font.png").existsAsFile())
        {
            juce::FileOutputStream out (images.getChildFile ("font.png"));
            if (! out.openedOk() || ! juce::PNGImageFormat().writeImageToStream (builtInFontSheet (s.base), out))
                return false;
        }
        if (pixelBase)
            return true;
        for (const auto& p : panelPictures())
            for (const char* scale : { "_1x.png", "_1h5x.png" })
            {
                const juce::String file = juce::String (p.stem) + scale;
                const auto out = images.getChildFile (file);
                if (out.existsAsFile())
                    continue;
                int size = 0;
                const char* data = ShambikaHardware::getNamedResource (file.replaceCharacter ('.', '_').toRawUTF8(), size);
                if (data != nullptr && ! out.replaceWithData (data, (size_t) size))
                    return false;
            }
        return true;
    }

    juce::File exportFolderFor (const Skin& s)
    {
        const auto base = juce::File::createLegalFileName (s.name + " copy");
        auto dir = userFolder().getChildFile (base);
        for (int n = 2; dir.exists() && n < 1000; ++n)
            dir = userFolder().getChildFile (base + " " + juce::String (n));
        return dir;
    }

    juce::String nextId (const juce::String& current)
    {
        const auto ids = available();
        const int at = ids.indexOf (current);
        return ids[(at + 1) % ids.size()];
    }

    juce::String exportCopy (const Skin& s)
    {
        if (! userFolder().createDirectory())
            return {};
        const auto dir = exportFolderFor (s);
        if (! exportTo (s, dir, s.name + " copy"))
            return {};
        return kUserPrefix + dir.getFileName();
    }

    void openUserFolder()
    {
        if (testNoFileChooser) { ++testFolderChooserRequests; return; }
        const auto dir = userFolder();
        if (dir.createDirectory())
            dir.startAsProcess();
    }

    juce::Image builtInFontSheet (const juce::String& base)
    {
        juce::Image sheet (juce::Image::ARGB, 16 * 6, 8 * 8, true);
        for (int c = 0; c < 128; ++c)
            for (int r = 0; r < 7; ++r)
            {
                const int bits = base == themes::pixel ? pixel::glyph5Row ((juce::juce_wchar) c, r)
                                                       : char_lcd::glyph (c == '\\' ? (uint8_t) 6 : (uint8_t) c)[(size_t) r];
                for (int n = 0; n < 5; ++n)
                    if ((bits >> n) & 1)
                        sheet.setPixelAt ((c % 16) * 6 + n, (c / 16) * 8 + r, juce::Colours::white);
            }
        return sheet;
    }
}
