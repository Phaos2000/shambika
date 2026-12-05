// Modified 2026 by Phaos: new file, part of the theme shell (Shambika).

// UI test (M81 / M94 click test, M80 double-click reset, M90 layout test).
//
// Builds both theme views at every size they offer, on every page, and with
// every list or panel that a click opens. On each:
//  - the layout the view reports (ThemeView::collectLayout) is checked: equal
//    sizes within a group, centred frame content, the column grid, closing
//    lines, text that fits, popups inside the window, the inset rule, popup
//    width and placement next to the trigger;
//  - every button, drop-down cell and popup entry gets one synthetic click and
//    must act exactly once (a list or panel opens on one click and closes on
//    the next); rapid dropdown presses count individually, without
//    an additional action from the double-click callback;
//  - every knob and bar gets a double-click that must reset it to its default
//    in one gesture and change nothing else; arrows must not reset.
//
// Usage: ambika_ui_test [--report]
// Prints one line per failure, "FAIL <theme> <size> <page> <kind> <id>: <reason>",
// then a summary. Exits 1 on any failure; --report always exits 0.

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <chrono>
#include <cstdio>
#include <deque>
#include <map>
#include <set>
#include <string>
#include <thread>

#include "HardwarePanelView.h"
#include "PixelFaceplateView.h"
#include "PluginParameters.h"
#include "PluginProcessor.h"
#include "ThemeView.h"

namespace
{
    using namespace ambika_plugin;
    using Item = LayoutItem;

    constexpr int kDoubleClickMs = 40;     // short, so the views' "second press" windows pass quickly
    constexpr int kMaxPopupEntries = 16;   // entries tried per open list
    constexpr int kMaxDepth = 2;           // a list, and a sub-list opened from it

    const char* kindName (Item::Kind k)
    {
        switch (k)
        {
            case Item::frame: return "frame";
            case Item::frameHead: return "frameHead";
            case Item::table: return "table";
            case Item::cell: return "cell";
            case Item::button: return "button";
            case Item::plate: return "plate";
            case Item::knob: return "knob";
            case Item::bar: return "bar";
            case Item::listCell: return "listCell";
            case Item::led: return "led";
            case Item::text: return "text";
            case Item::popup: return "popup";
            case Item::popupEntry: return "popupEntry";
        }
        return "?";
    }

    juce::String rectText (juce::Rectangle<int> r)
    {
        return juce::String (r.getX()) + "," + juce::String (r.getY()) + " " + juce::String (r.getWidth()) + "x"
               + juce::String (r.getHeight());
    }

    //==========================================================================
    // Failures, one line each, without repeats.

    struct Failures
    {
        std::set<std::string> seen;
        std::map<std::string, int> perTheme;
        std::map<std::string, int> perCheck;
        int total = 0;

        void add (const juce::String& theme, const juce::String& size, const juce::String& page, const juce::String& kind,
                  const juce::String& id, const juce::String& check, const juce::String& reason)
        {
            const auto line = "FAIL " + theme + " " + size + " " + page + " " + kind + " "
                              + (id.isEmpty() ? juce::String ("-") : id) + ": " + reason;
            if (! seen.insert (line.toStdString()).second)
                return;
            std::printf ("%s\n", line.toRawUTF8());
            std::fflush (stdout);
            ++perTheme[theme.toStdString()];
            ++perCheck[(theme + " " + check).toStdString()];
            ++total;
        }
    };

    Failures fails;

    //==========================================================================
    // Counts value changes and gestures of every parameter while switched on.

    struct Watch : juce::AudioProcessorParameter::Listener
    {
        std::vector<juce::AudioProcessorParameter*> params;
        std::vector<int> changes, depth;
        std::vector<bool> changedInGesture;
        int begins = 0, ends = 0, gesturesWithChange = 0, changesOutside = 0;
        bool on = false;

        explicit Watch (juce::AudioProcessor& p)
        {
            for (auto* q : p.getParameters())
                params.push_back (q);
            for (auto* q : params)
                q->addListener (this);
            reset();
        }
        ~Watch() override
        {
            for (auto* q : params)
                q->removeListener (this);
        }
        void reset()
        {
            changes.assign (params.size(), 0);
            depth.assign (params.size(), 0);
            changedInGesture.assign (params.size(), false);
            begins = ends = gesturesWithChange = changesOutside = 0;
        }
        void parameterValueChanged (int i, float) override
        {
            if (! on || i < 0 || i >= (int) params.size())
                return;
            ++changes[(size_t) i];
            if (depth[(size_t) i] > 0)
                changedInGesture[(size_t) i] = true;
            else
                ++changesOutside;
        }
        void parameterGestureChanged (int i, bool starting) override
        {
            if (! on || i < 0 || i >= (int) params.size())
                return;
            if (starting)
            {
                ++begins;
                ++depth[(size_t) i];
                changedInGesture[(size_t) i] = false;
            }
            else
            {
                ++ends;
                if (depth[(size_t) i] > 0)
                {
                    --depth[(size_t) i];
                    if (changedInGesture[(size_t) i])
                        ++gesturesWithChange;
                    changedInGesture[(size_t) i] = false;
                }
            }
        }
    };

    //==========================================================================
    // One theme: its sizes, its pages and how to draw it.

    struct Size
    {
        int value;
        juce::String label;
        float scale;
    };

    struct Page
    {
        juce::String name;
        std::function<void (ThemeView&)> setup;
    };

    struct Driver
    {
        juce::String name;
        std::vector<Size> sizes;
        std::vector<Page> pages;
        std::function<std::unique_ptr<ThemeView>()> make;
        std::function<void (ThemeView&, int)> setSize;
        std::function<void (ThemeView&)> render;
    };

    // What a click can change: the view's transient state, every parameter,
    // the processor's other state, the controls drawn and the theme choice.
    struct Sig
    {
        juce::String debug;
        std::vector<float> values;
        size_t stateHash = 0;
        int part = 0;
        size_t layoutHash = 0;
        int popups = 0;
        int themeRequests = 0;

        bool operator== (const Sig& o) const
        {
            return debug == o.debug && values == o.values && stateHash == o.stateHash && part == o.part
                   && layoutHash == o.layoutHash && popups == o.popups && themeRequests == o.themeRequests;
        }
        bool operator!= (const Sig& o) const { return ! (*this == o); }
    };

    // "list=x" / "panel=x" / "dialog=x" tokens of debugState that are not none.
    juce::String overlayTokens (const juce::String& debug)
    {
        juce::StringArray tokens;
        tokens.addTokens (debug.replaceCharacters (";,", "  "), " ", "\"");
        juce::String out;
        for (const auto& t : tokens)
        {
            for (const char* key : { "list=", "panel=", "dialog=", "popup=", "menu=" })
                if (t.startsWithIgnoreCase (key))
                {
                    const auto v = t.fromFirstOccurrenceOf ("=", false, false);
                    if (v.isNotEmpty() && ! v.equalsIgnoreCase ("none") && v != "-" && v != "0")
                        out << t << " ";
                }
        }
        return out;
    }

    juce::String overlayKey (const Sig& s) { return juce::String (s.popups) + "|" + overlayTokens (s.debug); }
    bool isOverlay (const Sig& s) { return s.popups > 0 || overlayTokens (s.debug).isNotEmpty(); }

    bool containsWord (const juce::String& s, std::initializer_list<const char*> words)
    {
        for (auto* w : words)
            if (s.containsIgnoreCase (w))
                return true;
        return false;
    }

    // Controls a headless test must not press: they open the system's file
    // dialogs or move files.
    bool skipped (const Item& it)
    {
        const auto s = it.id + " " + it.group;
        return containsWord (s, { "import", "to part", "to library", "load file", "file", "browse", "export", "delete",
                                  "trash" });
    }

    bool isArrow (const Item& it) { return containsWord (it.id + " " + it.group, { "arrow" }); }

    //==========================================================================

    class Runner
    {
    public:
        Runner (AmbikaAudioProcessor& p, Driver& d, Watch& w) : processor (p), driver (d), watch (w)
        {
            juce::MemoryBlock block;
            processor.getStateInformation (block);
            baseBlock = block;
            baseHash = hashOf (block);
            juce::MemoryBlock again;
            processor.getStateInformation (again);
            stateIsStable = hashOf (again) == baseHash;
            basePart = processor.editedPart();
            for (auto* q : watch.params)
                baseValues.push_back (q->getValue());
        }

        void run (bool panelBackdropOnly = false, bool oneShotOnly = false, bool externalActionsOnly = false, bool popupEntryOnly = false, bool pixelOneShotOnly = false)
        {
            const double startMs = juce::Time::getMillisecondCounterHiRes();
            for (const auto& size : driver.sizes)
            {
                currentSize = size;
                seenOverlays.clear();
                for (int pageIndex = 0; pageIndex < (int) driver.pages.size(); ++pageIndex)
                {
                    if (popupEntryOnly && driver.pages[(size_t) pageIndex].name != "mod")
                        continue;
                    if (externalActionsOnly && driver.pages[(size_t) pageIndex].name != "library")
                        continue;
                    if (panelBackdropOnly && driver.pages[(size_t) pageIndex].name != "extras"
                        && driver.pages[(size_t) pageIndex].name != "options")
                        continue;
                    if ((oneShotOnly || pixelOneShotOnly) && driver.pages[(size_t) pageIndex].name != "synth"
                        && driver.pages[(size_t) pageIndex].name != "extras"
                        && driver.pages[(size_t) pageIndex].name != "options")
                        continue;
                    std::deque<State> queue;
                    queue.push_back ({ pageIndex, {}, driver.pages[(size_t) pageIndex].name, 0 });
                    while (! queue.empty())
                    {
                        const auto state = queue.front();
                        queue.pop_front();
                        if (! testState (state, queue, panelBackdropOnly, oneShotOnly, externalActionsOnly, popupEntryOnly, pixelOneShotOnly))
                            return;  // no layout: nothing to test
                    }
                }
                std::fprintf (stderr, "%s %s done after %.0f s\n", driver.name.toRawUTF8(), size.label.toRawUTF8(),
                              (juce::Time::getMillisecondCounterHiRes() - startMs) / 1000.0);
            }
            std::printf ("%s: %d states, %d clicks, %d double-clicks, %d value resets, %d skipped, %.1f s\n",
                         driver.name.toRawUTF8(), statesTested, clicksTested, doublesTested, resetsTested, skippedCount,
                         (juce::Time::getMillisecondCounterHiRes() - startMs) / 1000.0);
        }

    private:
        struct State
        {
            int page;
            std::vector<juce::Point<int>> clicks;  // replayed after the page setup
            juce::String label;
            int depth;
        };

        AmbikaAudioProcessor& processor;
        Driver& driver;
        Watch& watch;
        std::unique_ptr<ThemeView> view;
        Size currentSize {};
        juce::MemoryBlock baseBlock;
        size_t baseHash = 0;
        bool stateIsStable = true;
        int basePart = 0;
        std::vector<float> baseValues;
        int themeRequests = 0;
        juce::int64 clock = 1700000000000;  // event times, far apart between tests
        double quietUntilMs = 0.0;
        std::set<juce::String> seenOverlays;
        bool reportedLayout = false, reportedDebug = false, reportedGrid = false;
        int statesTested = 0, clicksTested = 0, doublesTested = 0, resetsTested = 0, skippedCount = 0;

        static size_t hashOf (const juce::MemoryBlock& b)
        {
            return std::hash<std::string> {} (std::string (static_cast<const char*> (b.getData()), b.getSize()));
        }

        juce::String fail (const State& s, const Item* it, const juce::String& check, const juce::String& reason)
        {
            fails.add (driver.name, currentSize.label, s.label.replaceCharacter (' ', '_'),
                       it != nullptr ? kindName (it->kind) : "view", it != nullptr ? it->id.replaceCharacter (' ', '_') : juce::String(),
                       check, reason);
            return reason;
        }

        //----------------------------------------------------------------------
        // The view, the processor and the clicks.

        void recreate()
        {
            view.reset();
            view = driver.make();
            auto* v = view.get();
            v->onPreferredSizeChanged = [v] { v->setSize (v->preferredSize().x, v->preferredSize().y); };
            v->onThemeRequest = [this] (const juce::String&) { ++themeRequests; };
            v->setVisible (true);
            driver.setSize (*v, currentSize.value);
            v->setSize (v->preferredSize().x, v->preferredSize().y);
        }

        void restoreProcessor()
        {
            watch.on = false;
            themeRequests = 0;  // a theme request is only counted, nothing switches
            if (stateIsStable)
            {
                juce::MemoryBlock now;
                processor.getStateInformation (now);
                if (hashOf (now) != baseHash)
                    processor.setStateInformation (baseBlock.getData(), (int) baseBlock.getSize());
            }
            processor.setEditedPart (basePart);
            for (size_t i = 0; i < watch.params.size(); ++i)
                if (watch.params[i]->getValue() != baseValues[i])
                    watch.params[i]->setValueNotifyingHost (baseValues[i]);
        }

        juce::MouseEvent event (juce::Point<int> at, int clicks, juce::int64 t, juce::int64 downT)
        {
            return { juce::Desktop::getInstance().getMainMouseSource(), at.toFloat(), juce::ModifierKeys::leftButtonModifier,
                     juce::MouseInputSource::defaultPressure, juce::MouseInputSource::defaultOrientation,
                     juce::MouseInputSource::defaultRotation, juce::MouseInputSource::defaultTiltX,
                     juce::MouseInputSource::defaultTiltY, view.get(), view.get(), juce::Time (t), at.toFloat(),
                     juce::Time (downT), clicks, false };
        }

        // One click, or a double-click (two clicks, then mouseDoubleClick).
        void click (juce::Point<int> at, bool twice, bool overlayBefore, bool dispatchDoubleClick = true)
        {
            const double now = juce::Time::getMillisecondCounterHiRes();
            if (now < quietUntilMs)
                std::this_thread::sleep_for (std::chrono::milliseconds ((int) (quietUntilMs - now) + 1));
            clock += 5000;
            const auto t = clock;
            view->mouseDown (event (at, 1, t, t));
            view->mouseUp (event (at, 1, t + 40, t));
            if (twice)
            {
                view->mouseDown (event (at, 2, t + 120, t + 120));
                view->mouseUp (event (at, 2, t + 160, t + 120));
                if (dispatchDoubleClick)
                    view->mouseDoubleClick (event (at, 2, t + 160, t + 120));
            }
            // A press that closed a list keeps the next press away for the
            // double-click time (both themes time it on the real clock).
            if (twice || overlayBefore)
                quietUntilMs = juce::Time::getMillisecondCounterHiRes() + kDoubleClickMs + 2;
            // The real pointer is never moved: the views skip their knob-release
            // pointer warp while ambika_plugin::testNoCursorWarp is set (main).
        }

        std::vector<Item> layout()
        {
            driver.render (*view);
            std::vector<Item> items;
            view->collectLayout (items);
            return items;
        }

        Sig signature (const std::vector<Item>& items)
        {
            Sig s;
            s.debug = view->debugState();
            for (auto* q : watch.params)
                s.values.push_back (q->getValue());
            if (stateIsStable)
            {
                juce::MemoryBlock b;
                processor.getStateInformation (b);
                s.stateHash = hashOf (b);
            }
            s.part = processor.editedPart();
            size_t h = 0;
            for (const auto& it : items)
            {
                if (it.kind == Item::text)
                    continue;
                auto key = juce::String ((int) it.kind) + "|" + it.id + "|" + it.group;
                if (it.kind == Item::popup || it.kind == Item::popupEntry)
                    key << "|" << rectText (it.box);
                h = h * 1000003u ^ std::hash<std::string> {} (key.toStdString());
                if (it.kind == Item::popup)
                    ++s.popups;
            }
            s.layoutHash = h;
            s.themeRequests = themeRequests;
            return s;
        }

        // Sets the state up: the page, then the clicks that opened its lists.
        Sig prepare (const State& s, std::vector<Item>& items)
        {
            driver.setSize (*view, currentSize.value);
            view->setSize (view->preferredSize().x, view->preferredSize().y);
            driver.pages[(size_t) s.page].setup (*view);
            for (auto pt : s.clicks)
            {
                items = layout();
                click (pt, false, isOverlay (signature (items)));
            }
            items = layout();
            return signature (items);
        }

        bool restore (const State& s, const Sig& base, std::vector<Item>& items)
        {
            restoreProcessor();
            if (prepare (s, items) == base)
                return true;
            recreate();
            restoreProcessor();
            return prepare (s, items) == base;
        }

        static juce::String describe (const Sig& a, const Sig& b, const std::vector<juce::AudioProcessorParameter*>& params)
        {
            juce::StringArray what;
            if (a.debug != b.debug)
                what.add ("state \"" + a.debug + "\" -> \"" + b.debug + "\"");
            int changed = 0;
            juce::String first;
            for (size_t i = 0; i < a.values.size() && i < b.values.size(); ++i)
                if (a.values[i] != b.values[i])
                {
                    if (changed++ == 0)
                        if (auto* p = dynamic_cast<juce::AudioProcessorParameterWithID*> (params[i]))
                            first = p->paramID;
                }
            if (changed > 0)
                what.add (juce::String (changed) + " parameter(s) changed (" + first + ")");
            if (a.stateHash != b.stateHash || a.part != b.part)
                what.add ("the processor state changed");
            if (a.popups != b.popups)
                what.add ("popups " + juce::String (a.popups) + " -> " + juce::String (b.popups));
            else if (a.layoutHash != b.layoutHash)
                what.add ("the drawn controls changed");
            if (a.themeRequests != b.themeRequests)
                what.add ("asked for another theme");
            return what.joinIntoString ("; ");
        }

        juce::RangedAudioParameter* parameterOf (const Item& it) const
        {
            if (it.id.isEmpty())
                return nullptr;
            if (auto* p = processor.parameters().getParameter (it.id))
                return p;
            return processor.parameters().getParameter (partParameterId (processor.editedPart(), it.id));
        }

        static float stepOf (const juce::RangedAudioParameter* p)
        {
            const int n = p->getNumSteps();
            return n > 1 && n <= 4096 ? 1.0f / (float) (n - 1) : 0.05f;
        }

        //----------------------------------------------------------------------

        bool testState (const State& s, std::deque<State>& queue, bool panelBackdropOnly, bool oneShotOnly, bool externalActionsOnly, bool popupEntryOnly, bool pixelOneShotOnly)
        {
            recreate();
            restoreProcessor();
            std::vector<Item> items;
            const Sig base = prepare (s, items);
            ++statesTested;

            if (items.empty())
            {
                if (! reportedLayout)
                {
                    fails.add (driver.name, currentSize.label, s.label.replaceCharacter (' ', '_'), "view", "-", "layout",
                               "no layout from " + driver.name);
                    reportedLayout = true;
                }
                return false;
            }
            if (base.debug.isEmpty() && ! reportedDebug)
            {
                fail (s, nullptr, "layout", "no debugState from " + driver.name);
                reportedDebug = true;
            }

            if (pixelOneShotOnly)
            {
                int tested = 0;
                std::deque<State> ignored;
                const auto candidates = items;
                for (const auto& it : candidates)
                {
                    const bool target = (s.label == "synth" && (it.id == "<" || it.id == ">"
                        || it.id == "part_legato" || it.id.endsWith ("lfo2_rate-sync")))
                        || (s.label == "extras" && (it.id == "BYPASS ALL" || it.id == "extras_pan"
                            || it.id == "extras_pan_mod" || it.id == "extras_voice_modes"))
                        || (s.label == "options" && it.id == "PANEL");
                    if (it.kind != Item::button || ! target)
                        continue;
                    if (! restore (s, base, items))
                    {
                        fail (s, &it, "restore", "could not restore pixel button baseline");
                        break;
                    }
                    testClick (s, base, it, items, ignored);
                    ++tested;
                }
                const int expected = s.label == "options" ? 1 : 4;
                if (tested != expected)
                    fail (s, nullptr, "pixel-one-shot", "expected " + juce::String (expected)
                        + " target buttons, exercised " + juce::String (tested));
                std::printf ("%s %s %s: %d targeted pixel one-shot checks\n",
                    driver.name.toRawUTF8(), currentSize.label.toRawUTF8(), s.label.toRawUTF8(), tested);
                return true;
            }
            if (popupEntryOnly)
            {
                int opened = 0, selected = 0;
                const auto initialItems = items;
                for (const auto& opener : initialItems)
                {
                    if (opener.kind != Item::listCell
                        || (opener.id != "modifier1_in1" && opener.id != "modifier1_operator"))
                        continue;
                    ++opened;
                    const auto at = opener.box.getCentre();
                    if (! restore (s, base, items))
                    {
                        fail (s, &opener, "restore", "could not restore unopened dropdown baseline");
                        continue;
                    }
                    // The opener remains a two-physical-press control; compare
                    // with and without the extra JUCE double-click callback.
                    click (at, true, false, false);
                    const auto rapid = signature (layout());
                    if (isOverlay (rapid))
                        fail (s, &opener, "rapid-click", "two rapid opener presses did not close the dropdown");
                    if (! restore (s, base, items))
                    {
                        fail (s, &opener, "restore", "could not restore before the double-click callback");
                        continue;
                    }
                    click (at, true, false);
                    if (signature (layout()) != rapid)
                        fail (s, &opener, "double-click", "callback changed two-press opener result");
                    if (! restore (s, base, items))
                    {
                        fail (s, &opener, "restore", "could not restore before selecting an entry");
                        continue;
                    }
                    State popupState = s;
                    popupState.clicks.push_back (at);
                    popupState.label = s.label + ">" + opener.id;
                    popupState.depth = 1;
                    const auto popupBase = prepare (popupState, items);
                    if (! isOverlay (popupBase))
                    {
                        fail (popupState, &opener, "popup-entry", "one click did not open the list");
                        continue;
                    }
                    const auto entries = items;
                    int found = 0;
                    for (const auto& entry : entries)
                    {
                        if (entry.kind != Item::popupEntry)
                            continue;
                        const bool target = opener.id == "modifier1_in1"
                            ? (entry.id == "ENV 1" || entry.id == "ENV 2" || entry.id == "ENV 3")
                            : (entry.id == "NONE" || entry.id == "ADD" || entry.id == "PROD");
                        if (! target)
                            continue;
                        ++found;
                        if (! restore (popupState, popupBase, items))
                        {
                            fail (popupState, &entry, "restore", "could not restore open list baseline");
                            continue;
                        }
                        click (entry.box.getCentre(), false, true);
                        const auto once = signature (layout());
                        if (isOverlay (once))
                            fail (popupState, &entry, "popup-entry", "a single selection did not close its list");
                        if (! restore (popupState, popupBase, items))
                        {
                            fail (popupState, &entry, "restore", "could not restore for repeated selection");
                            continue;
                        }
                        click (entry.box.getCentre(), true, true);
                        const auto twice = signature (layout());
                        if (twice != once)
                            fail (popupState, &entry, "popup-entry", "double-click leaked through the selected entry ("
                                + describe (once, twice, watch.params) + ")");
                        ++selected;
                    }
                    if (found != 3)
                        fail (popupState, &opener, "popup-entry", "expected three known overlapping entry targets, found "
                            + juce::String (found));
                }
                if (opened != 2 || selected != 6)
                    fail (s, nullptr, "popup-entry", "expected two openers and six selection comparisons");
                std::printf ("%s %s: %d dropdown openers, %d single-versus-double selection comparisons\n",
                             driver.name.toRawUTF8(), currentSize.label.toRawUTF8(), opened, selected);
                return true;
            }
            if (externalActionsOnly)
            {
                int tested = 0;
                for (const auto& it : items)
                {
                    if (it.kind != Item::button || ! it.id.equalsIgnoreCase ("FOLDER"))
                        continue;
                    const int before = ambika_plugin::testFolderRevealRequests;
                    click (it.box.getCentre(), false, false);
                    const int requests = ambika_plugin::testFolderRevealRequests - before;
                    if (requests != 1)
                        fail (s, &it, "external-action", "folder click did not request exactly one isolated reveal");
                    else
                        std::printf ("PASS %s %s: folder reveal requested without OS launch\n", driver.name.toRawUTF8(), currentSize.label.toRawUTF8());
                    ++tested;
                }
                if (tested != 1)
                    fail (s, nullptr, "external-action", "expected exactly one FOLDER button");
                return true;
            }
            if (oneShotOnly)
            {
                int tested = 0;
                std::deque<State> ignored;
                const auto candidates = items;
                for (const auto& it : candidates)
                {
                    const bool target = (s.label == "synth" && (it.id == "SYNC" || it.id == "SEQ"
                        || it.id == "PREV" || it.id == "NEXT" || it.id == "PREV PROG" || it.id == "NEXT PROG"))
                        || (s.label == "extras" && (it.id.startsWith ("extras pan ")
                            || it.id.startsWith ("extras voicing ")))
                        || (s.label == "options" && it.id == "options theme pixel");
                    if (it.kind != Item::button || ! target)
                        continue;
                    if (! restore (s, base, items))
                    {
                        fail (s, &it, "restore", "could not restore the one-shot button baseline");
                        break;
                    }
                    testClick (s, base, it, items, ignored);
                    ++tested;
                }
                // Pan, pan modulation and voicing are three distinct extras controls.
                const int expected = s.label == "synth" ? 6 : s.label == "extras" ? 3 : 1;
                if (tested != expected)
                    fail (s, nullptr, "one-shot", "expected " + juce::String (expected)
                          + " target buttons, exercised " + juce::String (tested));
                std::printf ("%s %s %s: %d targeted one-shot button checks\n", driver.name.toRawUTF8(),
                             currentSize.label.toRawUTF8(), s.label.toRawUTF8(), tested);
                return true;
            }
            if (! panelBackdropOnly)
                checkLayout (s, items);

            // Which items to press: on a page all of them; in an open list only
            // what lies in the list (spread over its entries).
            // The views list items in drawing order: an item listed after a
            // popup that holds its centre lies on that popup, one listed before
            // it lies under it (and the popup takes its clicks).
            std::vector<Item> targets;
            std::vector<std::pair<size_t, juce::Rectangle<int>>> popups;
            for (size_t i = 0; i < items.size(); ++i)
                if (items[i].kind == Item::popup)
                    popups.push_back ({ i, items[i].box });
            const auto onPopup = [&popups] (size_t index, const Item& it)
            {
                for (auto& [pi, p] : popups)
                    if (pi < index && p.contains (it.box.getCentre()))
                        return true;
                return false;
            };
            const auto underPopup = [&popups] (size_t index, const Item& it)
            {
                for (auto& [pi, p] : popups)
                    if (pi > index && p.contains (it.box.getCentre()))
                        return true;
                return false;
            };
            // The hardware options/extras panels are modal across the entire
            // underlying page, not just inside their painted rectangle.
            // Test their outside-click dismissal explicitly instead of
            // attempting to reset knobs that are deliberately inert.
            const bool modalPanel = driver.name == themes::hardware
                && (base.debug.contains ("panel=options") || base.debug.contains ("panel=extras"));
            if (modalPanel && s.depth == 0)
            {
                bool exercised = false;
                for (size_t index = 0; index < items.size(); ++index)
                {
                    const auto& it = items[index];
                    if (it.kind != Item::knob || onPopup (index, it) || underPopup (index, it))
                        continue;
                    click (it.box.getCentre(), false, true);
                    const auto after = signature (layout());
                    if (isOverlay (after) || after.values != base.values || after.part != base.part)
                        fail (s, &it, "backdrop", "an outside click must only dismiss the modal panel");
                    else
                        std::printf ("PASS %s %s %s: modal backdrop dismisses without editing the underlying knob\n",
                                     driver.name.toRawUTF8(), currentSize.label.toRawUTF8(), s.label.toRawUTF8());
                    exercised = true;
                    break;
                }
                if (! exercised)
                    fail (s, nullptr, "backdrop", "no underlying knob outside the modal panel was available for the dismissal test");
            }
            if (panelBackdropOnly)
                return true;

            std::set<juce::String> done;
            for (size_t index = 0; index < items.size(); ++index)
            {
                const auto& it = items[index];
                const bool clickable = it.kind == Item::button || it.kind == Item::listCell || it.kind == Item::popupEntry;
                const bool value = it.kind == Item::knob || it.kind == Item::bar;
                if (! clickable && ! value)
                    continue;
                if (underPopup (index, it))
                    continue;  // under an open list or panel: it takes the click
                if ((s.depth > 0 || modalPanel) && ! onPopup (index, it))
                    continue;  // in an opened state only what it opened
                const auto key = juce::String ((int) it.kind) + it.id + rectText (it.box);
                if (! done.insert (key).second)
                    continue;
                if (skipped (it))
                {
                    ++skippedCount;
                    continue;
                }
                targets.push_back (it);
            }
            if (s.depth > 0 && (int) targets.size() > kMaxPopupEntries)
            {
                std::vector<Item> spread;
                for (int i = 0; i < kMaxPopupEntries; ++i)
                    spread.push_back (targets[(size_t) (i * ((int) targets.size() - 1) / (kMaxPopupEntries - 1))]);
                targets = spread;
            }

            bool restoreReported = false;
            for (const auto& it : targets)
            {
                if (! restore (s, base, items))
                {
                    if (! restoreReported)
                        fail (s, &it, "restore", "could not get back to the state for the next control (test skipped the rest)");
                    restoreReported = true;
                    break;
                }
                if (it.kind == Item::knob || it.kind == Item::bar)
                    testValue (s, base, it, items);
                else
                    testClick (s, base, it, items, queue);
            }
            return true;
        }

        void testClick (const State& s, const Sig& base, const Item& it, std::vector<Item>& items, std::deque<State>& queue)
        {
            const auto at = it.box.getCentre();
            const bool overlayBase = isOverlay (base);
            ++clicksTested;
            watch.reset();
            watch.on = true;
            click (at, false, overlayBase);
            auto after = layout();
            const Sig one = signature (after);
            watch.on = false;
            const auto changes = watch.changes;

            if (one == base)
            {
                click (at, false, overlayBase);
                const Sig two = signature (layout());
                if (two != base)
                    fail (s, &it, "click", "needed two clicks to act (" + describe (base, two, watch.params) + ")");
                else if (it.kind == Item::listCell)
                    fail (s, &it, "click", "a click does not open its list");
            }
            else
            {
                for (size_t i = 0; i < changes.size(); ++i)
                    if (changes[i] >= 2 && one.values[i] == base.values[i])
                        fail (s, &it, "click", "one click acted twice (a value changed and went back)");

                const bool opened = isOverlay (one) && overlayKey (one) != overlayKey (base);
                if (opened)
                {
                    const auto key = overlayTokens (one.debug) + "|" + juce::String (one.popups) + "|" + juce::String (one.layoutHash);
                    if (s.depth < kMaxDepth && seenOverlays.insert (key).second)
                    {
                        State next = s;
                        next.clicks.push_back (at);
                        next.label = s.label + ">" + (it.id.isEmpty() ? juce::String (kindName (it.kind)) : it.id);
                        next.depth = s.depth + 1;
                        queue.push_back (next);
                    }
                    bool covered = false;
                    for (const auto& p : after)
                        if (p.kind == Item::popup && p.box.contains (at))
                            covered = true;
                    if (! covered)
                    {
                        click (at, false, true);
                        const Sig two = signature (layout());
                        if (overlayKey (two) != overlayKey (base))
                            fail (s, &it, "click", "the second click does not close what the first opened ("
                                                       + describe (one, two, watch.params) + ")");
                    }
                }
            }

            // Dropdowns count both physical presses, but the additional
            // double-click callback must not act on the underlying control.
            if (it.kind == Item::listCell && isOverlay (one)
                && overlayKey (one) != overlayKey (base))
            {
                if (! restore (s, base, items))
                    return;

                click (at, true, overlayBase, false);
                const Sig rapid = signature (layout());

                if (overlayKey (rapid) != overlayKey (base))
                    fail (s, &it, "rapid-click", "two rapid dropdown presses did not close the list");

                if (rapid.values != one.values)
                    fail (s, &it, "rapid-click", "closing the dropdown changed parameter values");

                if (! restore (s, base, items))
                    return;

                ++doublesTested;
                click (at, true, overlayBase);
                const Sig twice = signature (layout());

                if (twice != rapid)
                    fail (s, &it, "double-click", "extra callback changed the rapid-click result ("
                          + describe (rapid, twice, watch.params) + ")");
                return;
            }

            // Preserve the existing non-dropdown double-click checks.
            if (isArrow (it))
                return;
            if (! restore (s, base, items))
                return;
            ++doublesTested;
            click (at, true, overlayBase);
            const Sig twice = signature (layout());
            if (twice != one)
            {
                const bool libraryLoad = one != base && containsWord (it.id + " " + it.group, { "library", "preset" });
                if (! libraryLoad)
                    fail (s, &it, "double-click", "a double-click does more than one click (" + describe (one, twice, watch.params) + ")");
            }
        }

        void testValue (const State& s, const Sig& base, const Item& it, std::vector<Item>& items)
        {
            auto* p = parameterOf (it);
            if (p == nullptr)
            {
                ++skippedCount;
                return;
            }
            const int index = p->getParameterIndex();
            const float def = p->getDefaultValue();
            const float step = stepOf (p);
            const bool arrow = isArrow (it);
            const float away = juce::jlimit (0.0f, 1.0f, def + (def < 0.5f ? 1.0f : -1.0f) * step * (arrow ? 3.0f : 1.0f));
            const auto setAway = [&]
            {
                p->setValueNotifyingHost (away);
                return std::abs (p->getValue() - def) > step * 0.5f;
            };
            if (! setAway())
            {
                ++skippedCount;
                return;
            }
            const auto at = it.box.getCentre();
            const bool overlayBase = isOverlay (base);

            // One click first: what the double-click may do besides the reset.
            click (at, false, overlayBase);
            const Sig one = signature (layout());

            if (! restore (s, base, items) || ! setAway())
                return;
            const Sig before = signature (layout());
            ++resetsTested;
            watch.reset();
            watch.on = true;
            click (at, true, overlayBase);
            watch.on = false;
            const Sig twice = signature (layout());
            const bool isDefault = std::abs (p->getValue() - def) <= std::max (1.0e-4f, step * 0.5f);
            if (arrow)
            {
                if (isDefault)
                    fail (s, &it, "reset", "a double-click on an arrow reset the value");
                return;
            }
            if (! isDefault)
            {
                fail (s, &it, "reset", "a double-click does not reset to the default (" + p->getCurrentValueAsText() + ")");
                return;
            }
            if (watch.gesturesWithChange != 1 || watch.changesOutside != 0 || watch.begins != watch.ends)
                fail (s, &it, "reset", "the reset is not one undo step (" + juce::String (watch.gesturesWithChange)
                                           + " gestures with changes, " + juce::String (watch.changesOutside)
                                           + " changes outside a gesture, " + juce::String (watch.begins) + " begins, "
                                           + juce::String (watch.ends) + " ends)");
            for (size_t i = 0; i < before.values.size(); ++i)
                if ((int) i != index && before.values[i] != twice.values[i])
                {
                    auto* q = dynamic_cast<juce::AudioProcessorParameterWithID*> (watch.params[i]);
                    fail (s, &it, "reset", "the double-click also changed " + (q != nullptr ? q->paramID : juce::String ((int) i)));
                }
            if (twice.debug != one.debug || overlayKey (twice) != overlayKey (one))
                fail (s, &it, "reset", "the double-click did more than reset (" + describe (one, twice, watch.params) + ")");
        }

        //----------------------------------------------------------------------
        // Layout (M90).

        void checkLayout (const State& s, const std::vector<Item>& items)
        {
            const float scale = currentSize.scale;
            const bool fractional = std::abs (scale - std::round (scale)) > 0.01f;
            const int tol = fractional ? 1 : 0;
            const int inset = layout::inset (scale);
            const juce::Rectangle<int> window (0, 0, view->getWidth(), view->getHeight());

            // Same kind and group: the same size.
            // Popups of one group are different lists (and cascade layers), so
            // they are not compared; entries only within their own popup.
            // Frames, heads and tables span whole columns, so only their
            // heights must match.
            std::map<juce::String, std::vector<const Item*>> groups;
            for (const auto& it : items)
            {
                if (it.group.isEmpty() || it.kind == Item::text || it.kind == Item::popup)
                    continue;
                auto key = juce::String ((int) it.kind) + "|" + it.group;
                if (it.kind == Item::popupEntry)
                    for (size_t pi = 0; pi < items.size(); ++pi)
                        if (items[pi].kind == Item::popup && items[pi].box.contains (it.box.getCentre()))
                            key << "|" << (int) pi;
                groups[key].push_back (&it);
            }
            const auto heightOnly = [] (const Item* m)
            { return m->kind == Item::frame || m->kind == Item::frameHead || m->kind == Item::table; };
            for (auto& [key, members] : groups)
            {
                std::map<std::pair<int, int>, int> counts;
                for (auto* m : members)
                    ++counts[{ heightOnly (m) ? 0 : m->box.getWidth(), m->box.getHeight() }];
                auto common = counts.begin()->first;
                int best = 0;
                for (auto& [size, n] : counts)
                    if (n > best)
                    {
                        best = n;
                        common = size;
                    }
                for (auto* m : members)
                {
                    if (heightOnly (m))
                    {
                        if (std::abs (m->box.getHeight() - common.second) > tol)
                            fail (s, m, "group-size", "is " + juce::String (m->box.getHeight()) + " px high, the rest of group "
                                                          + m->group + " is " + juce::String (common.second));
                    }
                    else if (std::abs (m->box.getWidth() - common.first) > tol
                             || std::abs (m->box.getHeight() - common.second) > tol)
                        fail (s, m, "group-size", "is " + juce::String (m->box.getWidth()) + "x" + juce::String (m->box.getHeight())
                                                      + ", the rest of group " + m->group + " is "
                                                      + juce::String (common.first) + "x" + juce::String (common.second));
                }
            }

            const auto grid0 = view->gridOrigin();
            const auto step = view->gridStep();
            if (step.x <= 0 && ! reportedGrid)
            {
                fail (s, nullptr, "grid", "the view reports no grid (gridStep 0)");
                reportedGrid = true;
            }
            // Lines at origin + k * step / 2 (column edges and column centres).
            // Everything in doubled coordinates, so an odd step's half pixel
            // and a box's half-pixel centre both count exactly.
            const auto onGrid = [&] (juce::Rectangle<int> b, int origin, int stepFull, bool horizontal)
            {
                if (stepFull <= 0)
                    return true;
                const int lo = horizontal ? b.getX() : b.getY();
                const int hi = horizontal ? b.getRight() : b.getBottom();
                const auto near2 = [&] (int v2)
                {
                    const int d = ((v2 - 2 * origin) % stepFull + stepFull) % stepFull;
                    return std::min (d, stepFull - d) <= 2 * (1 + tol);
                };
                return near2 (2 * lo) || near2 (2 * hi) || near2 (lo + hi);
            };

            std::vector<const Item*> popupItems, entries, texts;
            for (const auto& it : items)
            {
                switch (it.kind)
                {
                    case Item::popup: popupItems.push_back (&it); break;
                    case Item::popupEntry: entries.push_back (&it); break;
                    case Item::text: texts.push_back (&it); break;
                    default: break;
                }

                // The column grid.
                const bool gridKind = it.kind == Item::frame || it.kind == Item::frameHead || it.kind == Item::table
                                      || it.kind == Item::cell || it.kind == Item::button || it.kind == Item::plate
                                      || it.kind == Item::knob || it.kind == Item::bar || it.kind == Item::listCell
                                      || it.kind == Item::led;
                if (gridKind && it.onGrid && step.x > 0)
                {
                    if (! onGrid (it.box, grid0.x, step.x, true))
                        fail (s, &it, "grid", "off the column grid (x " + juce::String (it.box.getX()) + ".."
                                                  + juce::String (it.box.getRight()) + ", columns every "
                                                  + juce::String (step.x) + " from " + juce::String (grid0.x) + ")");
                    if (step.y > 0 && ! onGrid (it.box, grid0.y, step.y, false))
                        fail (s, &it, "grid", "off the line grid (y " + juce::String (it.box.getY()) + ".."
                                                  + juce::String (it.box.getBottom()) + ", lines every "
                                                  + juce::String (step.y) + " from " + juce::String (grid0.y) + ")");
                }

                if (it.kind == Item::table && ! it.hasClosingLine)
                    fail (s, &it, "closing-line", "the table has no closing line");

                if (it.kind == Item::text && ! it.content.isEmpty()
                    && (it.content.getWidth() > it.box.getWidth() + tol || it.content.getHeight() > it.box.getHeight() + tol))
                    fail (s, &it, "text", "needs " + juce::String (it.content.getWidth()) + "x" + juce::String (it.content.getHeight())
                                              + ", its box is " + juce::String (it.box.getWidth()) + "x"
                                              + juce::String (it.box.getHeight()));

                if ((it.kind == Item::popup || it.kind == Item::popupEntry) && ! window.contains (it.box))
                    fail (s, &it, "window", "outside the window (" + rectText (it.box) + " in " + rectText (window) + ")");

                // Frames: content centred, and the inset kept.
                // What a frame holds: the controls and texts inside its box,
                // not its title strip (views differ in what they give as a
                // frame's content, so the test works it out itself).
                if (it.kind == Item::frame)
                {
                    juce::Rectangle<int> held;
                    std::vector<juce::Rectangle<int>> heads;
                    for (const auto& h : items)
                        if (h.kind == Item::frameHead && it.box.contains (h.box))
                            heads.push_back (h.box);
                    for (const auto& c : items)
                    {
                        const bool control = c.kind == Item::knob || c.kind == Item::bar || c.kind == Item::button
                                             || c.kind == Item::listCell || c.kind == Item::led || c.kind == Item::plate
                                             || c.kind == Item::text;
                        if (! control || ! it.box.contains (c.box.getCentre()))
                            continue;
                        bool inHead = false;
                        for (auto& h : heads)
                            inHead = inHead || h.contains (c.box.getCentre());
                        if (inHead)
                            continue;
                        const auto r = c.kind == Item::text && ! c.content.isEmpty() ? c.content : c.box;
                        held = held.isEmpty() ? r : held.getUnion (r);
                    }
                    if (! held.isEmpty())
                    {
                        const int off2 = (held.getX() + held.getRight()) - (it.box.getX() + it.box.getRight());
                        if (std::abs (off2) > 2 + 2 * tol)
                            fail (s, &it, "centre", "content is " + juce::String (std::abs (off2) / 2.0, 1) + " px "
                                                        + (off2 > 0 ? "right" : "left") + " of the frame centre");
                        checkInset (s, it, held, it.box, inset, tol);
                    }
                }
                if (it.kind == Item::plate && ! it.content.isEmpty())
                    checkInset (s, it, it.content, it.box, inset, tol);
            }

            for (auto* p : popupItems)
            {
                // The entries (or the declared content) keep the inset from the border.
                // The text on the popup (entry texts and other text runs drawn
                // after it) keeps the inset from its border; an entry's
                // highlight may run to the border.
                const auto pIndex = (size_t) (p - items.data());
                juce::Rectangle<int> inside;
                int widest = 0;
                const auto take = [&] (juce::Rectangle<int> r)
                {
                    inside = inside.isEmpty() ? r : inside.getUnion (r);
                    widest = std::max (widest, r.getWidth());
                };
                for (size_t i = pIndex + 1; i < items.size(); ++i)
                {
                    const auto& c = items[i];
                    if (! p->box.contains (c.box.getCentre()))
                        continue;
                    if ((c.kind == Item::popupEntry || c.kind == Item::text) && ! c.content.isEmpty())
                        take (c.content);
                }
                if (! inside.isEmpty())
                    checkInset (s, *p, inside, p->box, inset, tol);
                else if (! p->content.isEmpty() && ! p->box.contains (p->content))
                    fail (s, p, "inset", "its content " + rectText (p->content) + " leaves the popup " + rectText (p->box));

                // No wider than the widest entry text plus its padding: the
                // popup's inset, the entry's inset, room for a tick and a
                // sub-list mark, and (on a view with a column grid) up to one
                // column to end on a column line.
                if (widest > 0)
                {
                    const int allowed = widest + 4 * inset + juce::roundToInt (16.0f * scale) + 2 + tol
                                        + std::max (0, step.x);
                    if (p->box.getWidth() > allowed)
                        fail (s, p, "popup-width", "is " + juce::String (p->box.getWidth()) + " px wide for "
                                                       + juce::String (widest) + " px of text (at most "
                                                       + juce::String (allowed) + ")");
                }
                // A cascade layer opens at the entry of the layer before it.
                std::vector<juce::Rectangle<int>> others;
                for (auto* e : entries)
                    if (! p->box.contains (e->box.getCentre()))
                        others.push_back (e->box);
                checkAnchor (s, *p, window, inset, others);
            }
        }

        void checkInset (const State& s, const Item& it, juce::Rectangle<int> content, juce::Rectangle<int> box, int inset, int tol)
        {
            const int left = content.getX() - box.getX(), right = box.getRight() - content.getRight();
            const int top = content.getY() - box.getY(), bottom = box.getBottom() - content.getBottom();
            juce::StringArray close;
            if (left < inset - tol) close.add ("left " + juce::String (left));
            if (right < inset - tol) close.add ("right " + juce::String (right));
            if (top < inset - tol) close.add ("top " + juce::String (top));
            if (bottom < inset - tol) close.add ("bottom " + juce::String (bottom));
            if (! close.isEmpty())
                fail (s, &it, "inset", "content closer to the border than the inset " + juce::String (inset) + " px ("
                                           + close.joinIntoString (", ") + ")");
        }

        void checkAnchor (const State& s, const Item& p, juce::Rectangle<int> window, int inset,
                          const std::vector<juce::Rectangle<int>>& cascadeAnchors)
        {
            if (p.anchor.isEmpty())
            {
                fail (s, &p, "anchor", "the popup gives no anchor");
                return;
            }
            // Where a popup may be pushed to stay inside: the window, or the
            // panel area within the grid margin.
            const auto margin = view->gridOrigin();
            const auto area = window.reduced (std::max (0, margin.x), std::max (0, margin.y));
            const int tol = inset + 2;
            const auto near = [tol] (int x, int y) { return std::abs (x - y) <= tol; };
            const auto b = p.box;
            // Empty: placed right at this anchor; otherwise why not.
            const auto judge = [&] (juce::Rectangle<int> a) -> juce::String
            {
                const bool xDown = near (b.getX(), a.getX()) || near (b.getX(), a.getRight());  // at it, or beside it
                const bool xFlip = near (b.getRight(), a.getRight()) || near (b.getRight(), a.getX());
                const bool xClamp = near (b.getX(), window.getX()) || near (b.getRight(), window.getRight())
                                    || near (b.getX(), area.getX()) || near (b.getRight(), area.getRight());
                const bool yDown = near (b.getY(), a.getY()) || near (b.getY(), a.getBottom());
                const bool yFlip = near (b.getBottom(), a.getBottom()) || near (b.getBottom(), a.getY());
                const bool yClamp = near (b.getY(), window.getY()) || near (b.getBottom(), window.getBottom())
                                    || near (b.getY(), area.getY()) || near (b.getBottom(), area.getBottom());
                if (! (xDown || xFlip || xClamp) || ! (yDown || yFlip || yClamp))
                    return "the popup " + rectText (b) + " does not open at its trigger " + rectText (a);
                if (! xDown && ! xClamp && xFlip && a.getX() + b.getWidth() <= window.getRight())
                    return "the popup is flipped left although it fits at its trigger " + rectText (a);
                if (! yDown && ! yClamp && yFlip && a.getY() + b.getHeight() <= window.getBottom())
                    return "the popup is flipped up although it fits at its trigger " + rectText (a);
                return {};
            };
            const auto why = judge (p.anchor);
            if (why.isEmpty())
                return;
            for (auto& a : cascadeAnchors)
                if (judge (a).isEmpty())
                    return;
            fail (s, &p, "anchor", why);
        }
    };

    //==========================================================================

    Driver hardwareDriver (AmbikaAudioProcessor& processor)
    {
        using Panel = HardwarePanelView;
        Driver d;
        d.name = themes::hardware;
        for (int q : Panel::kSizes)
            d.sizes.push_back ({ q, juce::String (q / 4.0, q % 4 == 0 ? 0 : 2).trimCharactersAtEnd ("0") + "x", q / 4.0f });
        const auto page = [] (int p, int sub, bool viewOn = false, bool save = false)
        {
            return [p, sub, viewOn, save] (ThemeView& v)
            {
                auto& panel = static_cast<Panel&> (v);
                panel.closeList();
                panel.setView (viewOn);
                panel.showPage (p, sub);
                if (save && ! panel.isSaving())
                    panel.openSave();
            };
        };
        d.pages = { { "synth", page (0, 0) },  { "mod", page (1, 0) },       { "multi", page (2, 0) },
                    { "library", page (3, 0) }, { "seq", page (4, 0) },      { "arp", page (4, 1) },
                    { "extras", page (5, 0) },  { "options", page (Panel::kOptionsPage, 0) },
                    { "view", page (0, 0, true) }, { "save", page (3, 0, false, true) } };
        d.make = [&processor] { return std::make_unique<Panel> (processor); };
        d.setSize = [] (ThemeView& v, int q) { static_cast<Panel&> (v).setSizeQuarters (q, false); };
        d.render = [] (ThemeView& v) { static_cast<Panel&> (v).renderImage(); };
        return d;
    }

    Driver pixelDriver (AmbikaAudioProcessor& processor)
    {
        using Editor = PixelFaceplateView;
        Driver d;
        d.name = themes::pixel;
        for (int h : { 2, 3, 4, 6 })
            d.sizes.push_back ({ h, juce::String (h / 2.0, h % 2 == 0 ? 0 : 1) + "x", h / 2.0f });
        const auto page = [] (int p, int matrix = 0, int extra = 0)
        {
            return [p, matrix, extra] (ThemeView& v)
            {
                auto& editor = static_cast<Editor&> (v);
                editor.hideOptions();
                editor.showPage (p);
                if (p == 1)
                    editor.showMatrixPage (matrix);
                if (extra == 1)
                    editor.showOptions();
                else if (extra == 2)
                    editor.showSaveDialog();
                else if (extra == 3)
                    editor.showSaveMultiDialog();
                else if (extra == 4)
                    editor.showColours (1);
            };
        };
        d.pages = { { "synth", page (0) },   { "mod", page (1, 0) },        { "mod2", page (1, 1) },
                    { "multi", page (2) },   { "library", page (3) },       { "seq", page (4) },
                    { "extras", page (5) },  { "options", page (0, 0, 1) }, { "save", page (0, 0, 2) },
                    { "save-multi", page (0, 0, 3) }, { "colours", page (0, 0, 4) } };
        d.make = [&processor] { return std::make_unique<Editor> (processor); };
        d.setSize = [] (ThemeView& v, int h) { static_cast<Editor&> (v).setZoom (h, false); };
        d.render = [] (ThemeView& v) { static_cast<Editor&> (v).renderCanvas(); };
        return d;
    }
}

int main (int argc, char* argv[])
{
    bool report = false, panelBackdropOnly = false, oneShotOnly = false, externalActionsOnly = false, popupEntryOnly = false, pixelOneShotOnly = false;
    for (int i = 1; i < argc; ++i)
        if (juce::String (argv[i]) == "--report")
            report = true;
        else if (juce::String (argv[i]) == "--panel-backdrop-only")
            panelBackdropOnly = true;
        else if (juce::String (argv[i]) == "--one-shot-only")
            oneShotOnly = true;
        else if (juce::String (argv[i]) == "--external-actions-only")
            externalActionsOnly = true;
        else if (juce::String (argv[i]) == "--popup-entry-only")
            popupEntryOnly = true;
        else if (juce::String (argv[i]) == "--pixel-one-shot-only")
            pixelOneShotOnly = true;

    // Never move the user's real pointer: the views skip their knob-release
    // pointer warp while this is set.
    ambika_plugin::testNoCursorWarp = true;
    ambika_plugin::testNoFileChooser = true;  // and never open a real file chooser

    juce::ScopedJuceInitialiser_GUI juceInit;
    juce::MouseEvent::setDoubleClickTimeout (kDoubleClickMs);

    // Never touch the user's real settings or preset folder.
    const auto settingsFile = juce::File::createTempFile ("eureka-ui-test.settings");
    AmbikaAudioProcessor::userSettingsFile() = settingsFile;
    PresetManager::documentsFolder() = juce::File::createTempFile ("shambika-ui-test-docs");
    int result = 0;
    {
        AmbikaAudioProcessor processor;
        const auto presetDir = juce::File::createTempFile ("eureka-ui-test-presets");
        presetDir.createDirectory();
        processor.presets().setDirectory (presetDir);
        processor.setPlayConfigDetails (0, 2, 48000.0, 512);
        processor.prepareToPlay (48000.0, 512);

        {
            Watch watch (processor);
            auto hardware = hardwareDriver (processor);
            auto pixel = pixelDriver (processor);
            for (auto* d : { &hardware, &pixel })
            {
                if ((panelBackdropOnly || oneShotOnly || popupEntryOnly) && d->name != themes::hardware)
                    continue;
                if (pixelOneShotOnly && d->name != themes::pixel)
                    continue;
                Runner runner (processor, *d, watch);
                runner.run (panelBackdropOnly, oneShotOnly, externalActionsOnly, popupEntryOnly, pixelOneShotOnly);
            }
        }

        std::printf ("\nSUMMARY: %d failure(s)\n", fails.total);
        for (const char* theme : { themes::hardware, themes::pixel })
            std::printf ("  %s: %d\n", theme, fails.perTheme[theme]);
        for (auto& [check, n] : fails.perCheck)
            std::printf ("    %s: %d\n", check.c_str(), n);
        if (fails.total == 0)
            std::printf ("ALL CLEAR\n");
        result = fails.total > 0 && ! report ? 1 : 0;

        processor.releaseResources();
        presetDir.deleteRecursively();
    }
    settingsFile.deleteFile();
    return result;
}
