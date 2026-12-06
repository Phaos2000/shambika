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
    bool releaseLayout = false, releaseSelfTest = false, releaseInteractions = false, releaseInteractionSlice = false;
    juce::String boundedMode;
    int verifiedFaultCases = 0, verifiedInteractionStates = 0, verifiedResets = 0;
    int checkedBounds = 0, checkedInk = 0, checkedSizeGroups = 0, checkedSelections = 0;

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

        void run (bool layoutOnly = false)
        {
            if (boundedMode.isNotEmpty()) { runBounded(); return; }
            const double startMs = juce::Time::getMillisecondCounterHiRes();
            for (const auto& size : driver.sizes)
            {
                currentSize = size;
                if (releaseSelfTest && size.label != "1x") continue;
                seenOverlays.clear();
                for (int pageIndex = 0; pageIndex < (int) driver.pages.size(); ++pageIndex)
                {
                    if ((releaseSelfTest || releaseInteractions) && pageIndex != 0) continue;
                    std::deque<State> queue;
                    queue.push_back ({ pageIndex, {}, driver.pages[(size_t) pageIndex].name, 0 });
                    while (! queue.empty())
                    {
                        const auto state = queue.front();
                        queue.pop_front();
                        if (! testState (state, queue, layoutOnly))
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

        bool testState (const State& s, std::deque<State>& queue, bool layoutOnly)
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

            if (releaseLayout || releaseSelfTest || releaseInteractions) checkReleaseLayout (s, items);
            else checkLayout (s, items);
            if (releaseSelfTest) { verifyReleaseFaults (s); return true; }
            if (releaseInteractions) { verifyReleaseInteractions (s, items); return true; }
            if (layoutOnly) return true; // closed pages only; no synthetic clicks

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
                if (s.depth > 0 && ! onPopup (index, it))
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

        // Physical containment and comparable-size checks, independent of the
        // legacy global grid and uniform-section design assumptions.

        // Bounded independent acceptance: raw category ranges are intentionally
        // declared here, not obtained from the renderer's PageModel.
        void runBounded()
        {
            const bool pixel = driver.name == themes::pixel;

            if (boundedMode.startsWith ("--release-interactions-"))
            {
                const bool wantsPixel = boundedMode.contains ("-pixel-");
                if (wantsPixel != pixel) return;
                const auto token = boundedMode.fromLastOccurrenceOf ("-", false, false);
                const juce::String wanted = token == "075x" ? "0.75x" : token == "15x" ? "1.5x" : token;
                bool foundSize = false;
                for (const auto& size : driver.sizes)
                    if (size.label == wanted) { currentSize = size; foundSize = true; break; }
                if (! foundSize) { std::printf ("FAIL: unknown interaction slice size %s\n", wanted.toRawUTF8()); ++fails.total; return; }
                const State state { 0, {}, boundedMode, 0 };
                std::deque<State> queue { state };
                seenOverlays.clear();
                testState (state, queue, false);
                std::printf ("INTERACTION SLICE %s: states=%d resets=%d selections=%d failures=%d\n",
                             boundedMode.toRawUTF8(), verifiedInteractionStates, verifiedResets, checkedSelections, fails.total);
                return;
            }
            if ((pixel && ! boundedMode.endsWith ("-pixel")) || (! pixel && ! boundedMode.endsWith ("-panel")))
                return;
            const auto start = juce::Time::getMillisecondCounterHiRes();
            for (const auto& size : driver.sizes)
                if (size.label == "1x") currentSize = size;
            const bool mod = boundedMode.startsWith ("--selectors-mod") || boundedMode.startsWith ("--mod-bindings");
            const State s { mod ? 1 : 0, {}, boundedMode, 0 };
            auto setup = [&]
            {
                recreate();
                driver.pages[(size_t) s.page].setup (*view);
                layout();
            };
            auto raw = [] (juce::RangedAudioParameter* p) { return juce::roundToInt (p->convertFrom0to1 (p->getValue())); };
            auto setRaw = [] (juce::RangedAudioParameter* p, int value)
            {
                p->setValueNotifyingHost (p->convertTo0to1 ((float) value));
            };
            auto parameter = [&] (const juce::String& id)
            {
                return processor.parameters().getParameter (partParameterId (processor.editedPart(), id));
            };
            auto allValues = [&]
            {
                std::vector<float> values;
                for (auto* p : watch.params) values.push_back (p->getValue());
                return values;
            };
            auto checkMutation = [&] (juce::RangedAudioParameter* p, const std::vector<float>& before, const juce::String& label)
            {
                bool good = watch.begins == 1 && watch.ends == 1 && watch.gesturesWithChange == 1 && watch.changesOutside == 0;
                for (size_t i = 0; i < before.size(); ++i)
                    if (watch.params[i] != p && before[i] != watch.params[i]->getValue()) good = false;
                if (! good) fail (s, nullptr, "gesture/isolation", label);
            };
            auto key = [&] (int k) { return view->keyPressed (juce::KeyPress (k)); };

            auto findControl = [&] (juce::RangedAudioParameter* p, Item::Kind kind){
                Item result {};
                for (const auto& item : layout())
                    if (item.kind == kind && p != nullptr && (item.id == p->paramID || partParameterId (processor.editedPart(), item.id) == p->paramID)) result = item;
                return result.box;
            };
            auto modPoint = [&] (int slot, int column)
            {
                // Independent, 1x coordinates; x is inside the intended cell,
                // y alternates towards the top and bottom of each row.
                const int x = pixel ? (column == 0 ? 80 : column == 1 ? 180 : 300)
                                    : (column == 0 ? 150 : column == 1 ? 330 : 470);
                return juce::Point<int> (x, pixel ? 133 + slot * 13 + (slot % 2 ? 7 : -2) : 175 + slot * 24);
            };
            struct Group { const char* name; int first, count; };
            const std::vector<Group> oscillator { {"CLASSIC",0,5},{"DIGITAL",5,14},{"NOISE",19,1},{"WAVETABLE",20,18},{"YAM",38,7} };
            const std::vector<Group> lfo { {"BASIC",0,4},{"WAVETABLE",4,16} };
            const std::vector<Group> sources { {"ENVELOPES",0,3},{"LFOS",3,4},{"MODIFIERS",7,4},{"SEQUENCER",11,3},{"PERFORMANCE",14,6},{"VOICE",20,4},{"CONSTANT",24,1} };
            const std::vector<Group> destinations { {"OSCILLATORS",0,6},{"MIXER",6,6},{"FILTER",12,2},{"ENVELOPES",14,3},{"LFO & VCA",17,2},{"EXTRA",19,1} };
            int selections = 0, bindings = 0, drags = 0, cancellations = 0;
            auto choose = [&] (const juce::String& id, const Group& group, int target, juce::Point<int> at, bool requireNoExtra)
            {
                auto* p = parameter (id);
                if (p == nullptr || at == juce::Point<int>()) { fail (s, nullptr, "binding", "missing " + id); return; }
                const int initial = group.count == 1 ? (target == 0 ? 1 : 0)
                                                   : (target == group.first ? target + 1 : target - 1);
                setRaw (p, initial);
                const auto before = allValues();
                const int part = processor.editedPart();
                layout();
                click (at, false, false);
                auto items = layout();
                const auto debug = view->debugState();
                if (! debug.contains ("list=" + id + " ") && ! debug.contains ("list=" + p->paramID + " "))
                {
                    fail (s, nullptr, "binding", "wrong open list for " + id + ": " + debug);
                    key (juce::KeyPress::escapeKey);
                    return;
                }
                Item category {};
                int categories = 0;
                for (const auto& item : items)
                    if (item.kind == Item::popupEntry)
                    {
                        if (item.id.equalsIgnoreCase (group.name)) { category = item; ++categories; }
                        if (requireNoExtra && (item.id.equalsIgnoreCase ("YAM") || item.id.equalsIgnoreCase ("EXTRA")))
                            fail (s, &item, "gating", "unexpected extra category for " + id);
                    }
                if (categories != 1 || category.box.isEmpty())
                {
                    fail (s, nullptr, "category", id + ": " + group.name);
                    key (juce::KeyPress::escapeKey);
                    return;
                }
                click (category.box.getCentre(), false, true);
                items = layout();
                if (allValues() != before) fail (s, nullptr, "category", "opening changed values");
                // Current value is adjacent to the target except singleton
                // categories, whose first entry is highlighted on opening.
                if (group.count != 1)
                    key (initial < target ? juce::KeyPress::downKey : juce::KeyPress::upKey);
                items = layout();
                const auto expected = p->getText (p->convertTo0to1 ((float) target), 32);
                bool visible = false;
                for (const auto& item : items)
                    if (item.kind == Item::popupEntry && item.id.equalsIgnoreCase (expected)) visible = true;
                if (! visible) fail (s, nullptr, "selector", "target not rendered: " + id + " " + expected);
                watch.reset(); watch.on = true;
                key (juce::KeyPress::returnKey);
                watch.on = false;
                layout();
                ++selections;
                if (raw (p) != target || processor.editedPart() != part || ! view->debugState().contains ("list=none"))
                    fail (s, nullptr, "selector", id + " expected raw " + juce::String (target) + ": " + view->debugState());
                checkMutation (p, before, id + " " + expected);
            };
            auto allGroups = [&] (const juce::String& id, const std::vector<Group>& groups, int limit, juce::Point<int> at, bool noExtra)
            {
                for (const auto& g : groups)
                    for (int i = 0; i < g.count && g.first + i < limit; ++i)
                        choose (id, g, g.first + i, at, noExtra);
            };
            auto extra = [&] (AdditionId id, bool on)
            {
                auto* master = processor.parameters().getParameter (kExtrasMasterId);
                auto* p = processor.parameters().getParameter (additionHostId (id));
                if (master != nullptr && p != nullptr) { setRaw (master, 1); setRaw (p, on ? 1 : 0); }
                else fail (s, nullptr, "gating", "missing extras parameters");
            };
            auto drag = [&] (juce::RangedAudioParameter* p, juce::Point<int> at, bool horizontal, bool positive, bool interrupt)
            {
                if (p == nullptr || at == juce::Point<int>()) { fail (s, nullptr, "drag", "missing control"); return; }
                const auto before = allValues();
                const auto initial = raw (p);
                clock += 5000;
                const auto downTime = juce::Time (clock);
                auto make = [&] (juce::Point<int> point, bool moved)
                {
                    return juce::MouseEvent { juce::Desktop::getInstance().getMainMouseSource(), point.toFloat(), juce::ModifierKeys::leftButtonModifier,
                        juce::MouseInputSource::defaultPressure, juce::MouseInputSource::defaultOrientation,
                        juce::MouseInputSource::defaultRotation, juce::MouseInputSource::defaultTiltX, juce::MouseInputSource::defaultTiltY,
                        view.get(), view.get(), downTime, at.toFloat(), downTime, 1, moved };
                };
                watch.reset(); watch.on = true;
                view->mouseDown (make (at, false));
                auto end = at;
                for (int d = 5; d <= 45; d += 5)
                {
                    end = at + (horizontal ? juce::Point<int> (positive ? d : -d, 0) : juce::Point<int> (0, positive ? -d : d));
                    view->mouseDrag (make (end, true));
                }
                if (interrupt) view.reset();
                else view->mouseUp (make (end, true));
                watch.on = false;
                ++drags;
                if (positive ? raw (p) <= initial : raw (p) >= initial)
                    fail (s, nullptr, "drag", "wrong direction for " + p->paramID);
                checkMutation (p, before, p->paramID);
                if (interrupt) setup(); else layout();
            };
            setup();
            auto eventAt = [&] (juce::Point<int> at)
            {
                const auto now = juce::Time::getCurrentTime();
                return juce::MouseEvent { juce::Desktop::getInstance().getMainMouseSource(), at.toFloat(), juce::ModifierKeys(),
                    juce::MouseInputSource::defaultPressure, juce::MouseInputSource::defaultOrientation,
                    juce::MouseInputSource::defaultRotation, juce::MouseInputSource::defaultTiltX,
                    juce::MouseInputSource::defaultTiltY, view.get(), view.get(), now, at.toFloat(), now, 1, false };
            };
            auto wheelAt = [&] (juce::Point<int> at, float direction = 1.0f)
            {
                juce::MouseWheelDetails wheel;
                wheel.deltaY = direction;
                view->mouseWheelMove (eventAt (at), wheel);
            };
            auto popupEntryIds = [&] (const std::vector<Item>& items)
            {
                juce::StringArray ids;
                for (const auto& item : items)
                    if (item.kind == Item::popupEntry && item.group == "list-entries") ids.add (item.id);
                return ids;
            };
            if (boundedMode.startsWith ("--navigation"))
            {
                int selectors = 0, keyboardSequences = 0, outsideDismissals = 0, scrollChecks = 0;
                bool scrollChecked = false;
                for (int pageIndex = 0; pageIndex < (int) driver.pages.size(); ++pageIndex)
                {
                    recreate();
                    driver.pages[(size_t) pageIndex].setup (*view);
                    auto items = layout();
                    const int visibleLayer = items.empty() ? 0
                        : std::max_element (items.begin(), items.end(), [] (const Item& a, const Item& b)
                            { return a.layer < b.layer; })->layer;
                    std::set<juce::String> seen;
                    std::vector<Item> controls;
                    for (const auto& item : items)
                        if (item.layer == visibleLayer && item.kind == Item::listCell && ! item.box.isEmpty()
                            && parameterOf (item) != nullptr && seen.insert (item.id).second)
                            controls.push_back (item);
                    for (const auto& opener : controls)
                    {
                        auto* p = parameterOf (opener);
                        if (p == nullptr) continue;
                        if ((pixel && (opener.id.endsWith ("osc1_waveform") || opener.id.endsWith ("osc2_waveform")
                            || opener.id.contains ("mix_operator") || opener.id.contains ("mix_sub_shape")
                            || opener.id.contains ("lfo1_shape") || opener.id.contains ("lfo2_shape")
                            || opener.id.contains ("lfo3_shape") || opener.id.contains ("voice_lfo_shape")
                            || opener.id.contains ("part_polyphony")))
                            || (! pixel && (opener.id.contains ("osc1_shape") || opener.id.contains ("osc2_shape")
                            || opener.id.contains ("mix_operator") || opener.id.contains ("mix_sub_shape")))) continue;
                        if (! pixel && opener.id.contains ("multi_voice_mode"))
                        {
                            const auto disabledBefore = allValues();
                            click (opener.box.getCentre(), false, false);
                            layout();
                            if (! view->debugState().contains ("list=none") || allValues() != disabledBefore)
                                fail (s, &opener, "disabled", "disabled multi voice selector accepted input");
                            continue;
                        }
                        const auto before = allValues();
                        click (opener.box.getCentre(), false, false);
                        items = layout();
                        if (! view->debugState().contains ("list=") || view->debugState().contains ("list=none"))
                        {
                            fail (s, &opener, "navigation", "selector did not open: " + view->debugState());
                            continue;
                        }
                        for (int keyCode : { juce::KeyPress::downKey, juce::KeyPress::upKey }) key (keyCode);
                        items = layout();
                        ++keyboardSequences;
                        if (allValues() != before || view->debugState().contains ("list=none"))
                            fail (s, &opener, "navigation", "arrow navigation changed a value or dismissed the list");
                        const auto openState = view->debugState();
                        const int maxAt = openState.indexOf ("max=");
                        const int scrollMax = maxAt >= 0 ? openState.substring (maxAt + 4).upToFirstOccurrenceOf (";", false, false).getIntValue() : 0;
                        if (! scrollChecked && scrollMax > 0)
                        {
                            const auto beforeScroll = openState.substring (openState.indexOf ("scroll=") + 7).upToFirstOccurrenceOf (" ", false, false);
                            auto afterState = openState;
                            auto afterScroll = beforeScroll;
                            if (pixel)
                            {
                                for (int n = 0; n < scrollMax + 2; ++n) key (juce::KeyPress::downKey);
                                afterState = view->debugState();
                                afterScroll = afterState.substring (afterState.indexOf ("scroll=") + 7).upToFirstOccurrenceOf (" ", false, false);
                                if (afterScroll == beforeScroll)
                                {
                                    for (int n = 0; n < scrollMax + 2; ++n) key (juce::KeyPress::upKey);
                                    afterState = view->debugState();
                                    afterScroll = afterState.substring (afterState.indexOf ("scroll=") + 7).upToFirstOccurrenceOf (" ", false, false);
                                }
                            }
                            else
                            {
                                const auto entriesBefore = popupEntryIds (items);
                                const auto entry = std::find_if (items.begin(), items.end(),
                                    [] (const Item& i) { return i.kind == Item::popupEntry && i.group == "list-entries"; });
                                if (entry != items.end())
                                {
                                    wheelAt (entry->box.getCentre(), 1.0f);
                                    auto afterItems = layout();
                                    afterState = view->debugState();
                                    afterScroll = afterState.substring (afterState.indexOf ("scroll=") + 7).upToFirstOccurrenceOf (" ", false, false);
                                    if (afterScroll == beforeScroll && popupEntryIds (afterItems) != entriesBefore) afterScroll = "entries-changed";
                                }
                            }
                            if (afterScroll == beforeScroll)
                                fail (s, &opener, "scroll", "long selector did not scroll");
                            else ++scrollChecks;
                            if (allValues() != before || view->debugState().contains ("list=none"))
                                fail (s, &opener, "scroll", "scroll changed a parameter or dismissed the selector");
                            scrollChecked = true; items = layout();
                        }
                        key (juce::KeyPress::escapeKey);
                        items = layout();
                        if (! view->debugState().contains ("list=none") || allValues() != before)
                            fail (s, &opener, "dismiss", "Escape did not cancel the selector cleanly");
                        ++selectors;
                        click (opener.box.getCentre(), false, false);
                        items = layout();
                        if (! view->debugState().contains ("list=none"))
                        {
                            click ({ 1, 1 }, false, true);
                            items = layout();
                            ++outsideDismissals;
                            if (! view->debugState().contains ("list=none") || allValues() != before)
                                fail (s, &opener, "dismiss", "outside click did not cancel cleanly");
                        }
                    }
                }
                if (selectors == 0 || keyboardSequences != selectors || outsideDismissals != selectors)
                    fail (s, nullptr, "inventory", "selector navigation inventory incomplete");
                if (! scrollChecked || scrollChecks != 1)
                    fail (s, nullptr, "scroll", "no long-list scroll case was verified");
                std::printf ("NAVIGATION %s: selectors=%d keyboard=%d outside-dismiss=%d scroll=%d failures=%d\n",
                             boundedMode.toRawUTF8(), selectors, keyboardSequences, outsideDismissals, scrollChecks, fails.total);
            }
            else if (boundedMode.startsWith ("--sync-wheel"))
            {
                std::printf ("SYNC STEP 0 %s\n", boundedMode.toRawUTF8()); std::fflush (stdout);
                auto* rate = parameter ("lfo1_rate");
                if (rate == nullptr) { fail (s, nullptr, "sync", "missing lfo1_rate"); }
                else
                {
                    std::printf ("SYNC STEP 1 rate=%p\n", (void*) rate); std::fflush (stdout);
                    std::printf ("SYNC STEP 1A initial setup complete\n"); std::fflush (stdout);
                    auto findSync = [&]
                    {
                        Item found {};
                        for (const auto& item : layout())
                            if (item.kind == Item::button
                                && (pixel ? item.id.endsWith ("lfo1_rate-sync") : item.id == "SYNC"))
                            {
                                if (found.box.isEmpty() || item.box.getY() < found.box.getY()) found = item;
                            }
                        return found;
                    };
                    auto sync = findSync();
                    if (sync.box.isEmpty()) fail (s, nullptr, "sync", "missing LFO 1 SYNC control");
                    else
                    {
                        setRaw (rate, 3); setup();
                        sync = findSync();
                        std::printf ("SYNC STEP 2 setup and relayout\n"); std::fflush (stdout);
                        sync = findSync();
                        const auto before = allValues();
                        watch.reset(); watch.on = true;
                        std::printf ("SYNC STEP 3 click in\n"); std::fflush (stdout);
                        click (sync.box.getCentre(), false, false);
                        std::printf ("SYNC STEP 4 clicked in\n"); std::fflush (stdout);
                        watch.on = false;
                        if (raw (rate) < knob_feel::kLfoSynced || watch.begins != 1 || watch.ends != 1
                            || watch.gesturesWithChange != 1 || watch.changesOutside != 0)
                            fail (s, &sync, "sync", "SYNC-in transition or gesture balance failed");
                        watch.reset(); watch.on = true;
                        sync = findSync();
                        std::printf ("SYNC STEP 5 click out\n"); std::fflush (stdout);
                        click (sync.box.getCentre(), false, false);
                        std::printf ("SYNC STEP 6 clicked out\n"); std::fflush (stdout);
                        watch.on = false;
                        if (raw (rate) != 3 || watch.begins != 1 || watch.ends != 1 || watch.changesOutside != 0)
                            fail (s, &sync, "sync", "SYNC-out did not restore the remembered free rate");
                        juce::ignoreUnused (before);
                    }
                    setup();
                    auto rateBox = findControl (rate, Item::knob);
                    if (rateBox.isEmpty()) fail (s, nullptr, "wheel", "missing LFO 1 rate knob");
                    else
                    {
                        for (int mode : { 3, knob_feel::kLfoSynced + 5 })
                        {
                            setRaw (rate, mode); setup();
                            rateBox = findControl (rate, Item::knob);
                            const auto prior = allValues();
                            watch.reset(); watch.on = true;
                            std::printf ("SYNC STEP 7 wheel mode=%d\n", mode); std::fflush (stdout);
                            wheelAt (rateBox.getCentre());
                            std::printf ("SYNC STEP 8 wheeled\n"); std::fflush (stdout);
                            view->mouseDown (eventAt ({ 1, 1 }));
                            view->mouseUp (eventAt ({ 1, 1 }));
                            if (juce::MessageManager::getInstance() != nullptr) juce::MessageManager::getInstance()->runDispatchLoopUntil (350);
                            // The product editor's timer calls tick(), but the
                            // headless view is not owned by that editor. Pump
                            // the same timeout explicitly after the quiet span.
                            view->tick();
                            watch.on = false;
                            const int after = raw (rate);
                            int debugRateIndex = -1; for (int i = 0; i < (int) watch.params.size(); ++i) if (watch.params[(size_t) i] == rate) debugRateIndex = i;
                            std::printf ("SYNC WHEEL RESULT mode=%d after=%d begins=%d ends=%d changed=%d outside=%d depth=%d\n", mode, after, watch.begins, watch.ends, watch.gesturesWithChange, watch.changesOutside, debugRateIndex >= 0 ? watch.depth[(size_t) debugRateIndex] : -1); std::fflush (stdout);
                            const bool correctZone = mode < knob_feel::kLfoSynced
                                ? after >= 0 && after < knob_feel::kLfoSynced
                                : after >= knob_feel::kLfoSynced;
                            if (! correctZone || after == mode || watch.begins != 1 || watch.ends != 1
                                || watch.gesturesWithChange != 1 || watch.changesOutside != 0)
                                fail (s, nullptr, "wheel", "LFO wheel escaped its rate zone or gesture was unbalanced");
                            for (size_t i = 0; i < prior.size(); ++i)
                                if (watch.params[i] != rate && prior[i] != watch.params[i]->getValue())
                                    fail (s, nullptr, "wheel", "LFO wheel changed another parameter");
                        }
                        // Destroying a view with an open wheel burst must end
                        // the one host gesture before the parameter listener leaves.
                        setRaw (rate, 3); setup();
                        sync = findSync();
                        std::printf ("SYNC STEP 2 setup and relayout\n"); std::fflush (stdout);
                        rateBox = findControl (rate, Item::knob);
                        watch.reset(); watch.on = true;
                        std::printf ("SYNC STEP 9 interrupt wheel\n"); std::fflush (stdout);
                        wheelAt (rateBox.getCentre());
                        std::printf ("SYNC STEP 10 reset view\n"); std::fflush (stdout);
                        view.reset();
                        std::printf ("SYNC STEP 11 view reset\n"); std::fflush (stdout);
                        watch.on = false;
                        int rateIndex = -1;
                        for (int i = 0; i < (int) watch.params.size(); ++i) if (watch.params[(size_t) i] == rate) rateIndex = i;
                        if (watch.begins != 1 || watch.ends != 1 || rateIndex < 0 || watch.depth[(size_t) rateIndex] != 0)
                            fail (s, nullptr, "lifecycle", "editor destruction left the LFO wheel gesture open");
                        setup();
                    }
                }
                // PAN is a real disabled-control case in both renderers when
                // its EXTRA is off: clicks, wheel and double-click reset do nothing.
                extra (AdditionId::Pan, false);
                setup();
                auto* pan = parameter ("part_pan");
                Item disabled {};
                for (const auto& item : layout())
                    if (pan != nullptr && (item.kind == Item::knob || item.kind == Item::cell)
                        && (item.id == pan->paramID || partParameterId (processor.editedPart(), item.id) == pan->paramID))
                    { disabled = item; break; }
                if (pan == nullptr || disabled.box.isEmpty())
                    fail (s, nullptr, "disabled", "PAN disabled control not rendered");
                else
                {
                    const float value = pan->getValue();
                    watch.reset(); watch.on = true;
                    wheelAt (disabled.box.getCentre());
                    click (disabled.box.getCentre(), false, false);
                    click (disabled.box.getCentre(), true, false);
                    watch.on = false;
                    if (pan->getValue() != value || watch.begins != 0 || watch.ends != 0
                        || watch.changesOutside != 0)
                        fail (s, &disabled, "disabled", "disabled PAN control accepted input");
                }
                std::printf ("SYNC/WHEEL %s: sync transitions, 2 wheel zones, interrupted wheel, disabled PAN; failures=%d\n",
                             boundedMode.toRawUTF8(), fails.total);
            }

            if (boundedMode.startsWith ("--selectors-synth"))
            {
                for (bool yam : { false, true })
                {
                    extra (AdditionId::Yam, yam);
                    setup();
                    for (const char* id : { "osc1_shape", "osc2_shape" })
                        allGroups (id, oscillator, yam ? 45 : 38, findControl (parameter (id), Item::listCell).getCentre(), ! yam);
                }
                for (const char* id : { "lfo1_shape", "lfo2_shape", "lfo3_shape" })
                    allGroups (id, lfo, 20, findControl (parameter (id), Item::listCell).getCentre(), false);
                if (selections != 226) fail (s, nullptr, "inventory", "expected 226 selections");
            }
            else if (boundedMode.startsWith ("--selectors-mod"))
            {
                allGroups ("mod1_source", sources, 25, modPoint (0, 0), false);
                for (bool pan : { false, true })
                {
                    extra (AdditionId::PanMod, pan);
                    setRaw (parameter ("mod1_destination"), 0);
                    setup();
                    allGroups ("mod1_destination", destinations, pan ? 20 : 19, modPoint (0, 1), ! pan);
                }
                extra (AdditionId::PanMod, false);
                setRaw (parameter ("mod1_destination"), 19);
                setup();
                const auto before = allValues();
                click (modPoint (0, 1), false, false);
                bool retained = false;
                for (const auto& item : layout())
                    if (item.kind == Item::popupEntry && item.id.equalsIgnoreCase ("EXTRA")) retained = true;
                key (juce::KeyPress::escapeKey);
                layout();
                ++cancellations;
                if (! retained || allValues() != before || ! view->debugState().contains ("list=none"))
                    fail (s, nullptr, "gating", "retained PAN or Escape failed");
                if (selections != 64) fail (s, nullptr, "inventory", "expected 64 selections");
            }
            else if (boundedMode.startsWith ("--mod-bindings"))
            {
                extra (AdditionId::PanMod, false);
                for (int part = 0; part < 6; ++part)
                {
                    processor.setEditedPart (part);
                    setup();
                    for (int slot = 0; slot < 14; ++slot)
                    {
                        const auto prefix = "mod" + juce::String (slot + 1);
                        choose (prefix + "_source", sources[0], 1, modPoint (slot, 0), true);
                        choose (prefix + "_destination", destinations[0], 1, modPoint (slot, 1), true);
                        auto* amount = parameter (prefix + "_amount");
                        if (amount != nullptr)
                        {
                            setRaw (amount, 0);
                            drag (amount, modPoint (slot, 2), pixel, true, false);
                            setRaw (amount, 0);
                            drag (amount, modPoint (slot, 2), pixel, false, false);
                        }
                        ++bindings;
                    }
                }
                if (bindings != 84 || selections != 168 || drags != 168)
                    fail (s, nullptr, "inventory", "expected 84 slots, 168 selectors and 168 signed drags");
            }
            else if (boundedMode.startsWith ("--gesture-bindings"))
            {
                for (int part = 0; part < 6; ++part)
                {
                    processor.setEditedPart (part);
                    setup();
                    for (const char* id : { "filter_cutoff", "filter_env", "osc1_tune" })
                    {
                        auto* p = parameter (id);
                        if (p == nullptr) { fail (s, nullptr, "binding", id); continue; }
                        const auto& range = p->getNormalisableRange();
                        const int mid = juce::roundToInt ((range.start + range.end) / 2.0f);
                        setRaw (p, mid);
                        drag (p, findControl (p, Item::knob).getCentre(), false, true, false);
                        setRaw (p, mid);
                        drag (p, findControl (p, Item::knob).getCentre(), false, false, part == 5);
                    }
                }
                if (drags != 36) fail (s, nullptr, "inventory", "expected 36 drags");
            }
            std::printf ("BOUNDED %s: %d selections, %d slot bindings, %d drags, %d cancellations, %.2fs, %d failures\n",
                         boundedMode.toRawUTF8(), selections, bindings, drags, cancellations,
                         (juce::Time::getMillisecondCounterHiRes() - start) / 1000.0, fails.total);
        }

        void verifyReleaseFaults (const State& s)
        {
            // Only mutate test records, never the rendered editor or user data.
            const auto run = [&] (const char* check, std::vector<Item> records)
            {
                auto saved = fails;
                fails = {};
                checkReleaseLayout (s, records);
                const auto key = (driver.name + " " + check).toStdString();
                const bool detected = fails.total == 1 && fails.perCheck[key] == 1;
                fails = std::move (saved);
                if (detected)
                {
                    ++verifiedFaultCases;
                    std::printf ("PASS: %s detects intentional %s fault\n", driver.name.toRawUTF8(), check);
                }
                else fail (s, nullptr, "selftest", juce::String ("did not detect exactly one ") + check);
            };
            Item item {};
            item.id = "injected";
            item.kind = Item::button;
            item.box = { -1, 20, 10, 10 };
            run ("bounds", { item });
            item.kind = Item::text;
            item.box = { 20, 20, 20, 20 };
            item.content = { 19, 25, 10, 7 };
            run ("ink-bounds", { item });
            item.kind = Item::plate;
            item.content = { 21, 25, 10, 7 };
            run ("inset", { item });
            item.kind = Item::table;
            item.content = {};
            item.hasClosingLine = false;
            run ("closing-line", { item });
            item.kind = Item::knob;
            item.hasClosingLine = true;
            item.group = "knob-r13";
            auto other = item;
            other.id = "injected-other";
            other.box = { 60, 20, 23, 20 };
            run ("class-size", { item, other });
        }

        void verifyReleaseInteractions (const State& s, const std::vector<Item>& items)
        {
            const int before = fails.total;
            auto* shape = processor.parameters().getParameter (partParameterId (processor.editedPart(), "osc1_shape"));
            auto* cutoff = processor.parameters().getParameter (partParameterId (processor.editedPart(), "filter_cutoff"));
            Item selector {}, dial {};
            for (const auto& it : items)
            {
                if (it.kind == Item::listCell && parameterOf (it) == shape) selector = it;
                if (it.kind == Item::knob && parameterOf (it) == cutoff) dial = it;
            }
            if (! shape || ! cutoff || selector.box.isEmpty() || dial.box.isEmpty())
            {
                fail (s, nullptr, "interaction", "missing oscillator selector or cutoff dial");
                return;
            }
            const auto at = selector.box.getCentre();
            const auto base = signature (items);
            click (at, false, false);
            auto opened = layout();
            auto openSig = signature (opened);
            ++clicksTested;
            if (openSig.popups <= base.popups || openSig.values != base.values)
                fail (s, &selector, "interaction", "single click did not open list without editing patch");
            checkReleaseLayout (s, opened);
            click (at, false, true);
            const auto closed = signature (layout());
            if (closed.popups != base.popups || closed.values != base.values)
                fail (s, &selector, "interaction", "second click did not close list without editing patch");
            click (at, true, false);
            ++doublesTested;
            const auto rapid = signature (layout());
            if (rapid.popups != base.popups || rapid.values != base.values)
                fail (s, &selector, "interaction", "rapid double click left list open or edited patch");
            const float def = cutoff->getDefaultValue();
            const float away = def < 0.5f ? 0.9f : 0.1f;
            cutoff->setValueNotifyingHost (away);
            if (std::abs (cutoff->getValue() - def) < 0.1f)
                fail (s, &dial, "interaction", "could not move cutoff away from default");
            const auto preReset = signature (layout());
            watch.reset();
            watch.on = true;
            click (dial.box.getCentre(), true, false);
            watch.on = false;
            ++resetsTested;
            const auto postReset = signature (layout());
            if (std::abs (cutoff->getValue() - def) > 0.0001f ||
                watch.gesturesWithChange != 1 || watch.changesOutside != 0 || watch.begins != watch.ends)
                fail (s, &dial, "interaction", "double-click did not reset cutoff in one balanced gesture");
            for (size_t i = 0; i < preReset.values.size(); ++i)
                if (watch.params[i] != cutoff && preReset.values[i] != postReset.values[i])
                    fail (s, &dial, "interaction", "cutoff reset changed another parameter");
            if (postReset.popups != base.popups)
                fail (s, &dial, "interaction", "cutoff reset opened a popup");
            ++verifiedResets;
            // Verify explicit bindings on additional controls shared by both themes.
            // A detected state change alone cannot establish the correct parameter.
            for (const char* id : { "osc1_parameter", "osc1_range", "osc1_tune", "osc2_parameter", "osc2_range", "osc2_tune", "mix_balance", "mix_amount", "mix_sub_level", "mix_noise", "mix_fuzz", "mix_crush", "filter_resonance", "filter_env", "filter_lfo", "voice_lfo_rate", "env1_attack", "env1_decay", "env1_sustain", "env1_release", "env2_attack", "env2_decay", "env2_sustain", "env2_release", "env3_attack", "env3_decay", "env3_sustain", "env3_release" })
            {
                auto* param = processor.parameters().getParameter (partParameterId (processor.editedPart(), id));
                Item target {};
                for (const auto& it : layout())
                    if (it.kind == Item::knob && parameterOf (it) == param && param != nullptr)
                        target = it;
                if (param == nullptr || target.box.isEmpty())
                {
                    fail (s, nullptr, "binding", juce::String ("missing knob: ") + id);
                    continue;
                }
                const float initial = param->getValue();
                const float defaultValue = param->getDefaultValue();
                param->setValueNotifyingHost (defaultValue < 0.5f ? 0.9f : 0.1f);
                const auto pre = signature (layout());
                if (std::abs (param->getValue() - defaultValue) < 0.1f)
                    fail (s, &target, "binding", "could not establish non-default test value");
                watch.reset();
                watch.on = true;
                click (target.box.getCentre(), true, false);
                watch.on = false;
                ++resetsTested;
                ++verifiedResets;
                const auto post = signature (layout());
                if (std::abs (param->getValue() - defaultValue) > 0.0001f ||
                    watch.gesturesWithChange != 1 || watch.changesOutside != 0 || watch.begins != watch.ends)
                    fail (s, &target, "binding", "wrong reset value or unbalanced parameter gesture");
                for (size_t i = 0; i < pre.values.size(); ++i)
                    if (watch.params[i] != param && pre.values[i] != post.values[i])
                        fail (s, &target, "binding", "reset changed another parameter");
                if (post.popups != pre.popups || post.part != pre.part)
                    fail (s, &target, "binding", "reset changed popup or edited part");
                param->setValueNotifyingHost (initial);
            }
            // Match actual rendered row labels against the independent parameter
            // choice table, then click the row and verify its exact numeric value.
            struct ChoiceTest { const char* id; const char* category; int count; };
            for (const auto& spec : { ChoiceTest { "mix_operator", "", 0 },
                                      ChoiceTest { "mix_sub_shape", "", 0 },
                                      ChoiceTest { "osc1_shape", "CLASSIC", 5 },
                                      ChoiceTest { "osc2_shape", "CLASSIC", 5 },
                                      ChoiceTest { "lfo1_shape", "BASIC", 4 },
                                      ChoiceTest { "lfo2_shape", "BASIC", 4 },
                                      ChoiceTest { "lfo3_shape", "BASIC", 4 } })
            {
                auto* param = processor.parameters().getParameter (partParameterId (processor.editedPart(), spec.id));
                auto* choice = dynamic_cast<juce::AudioParameterChoice*> (param);
                if (choice == nullptr)
                {
                    fail (s, nullptr, "selection", juce::String ("missing choice parameter: ") + spec.id);
                    continue;
                }
                const int count = spec.count > 0 ? spec.count : choice->choices.size();
                const float initial = param->getValue();
                for (int index = 0; index < count; ++index)
                {
                    recreate();
                    driver.pages[(size_t) s.page].setup (*view);
                    param->setValueNotifyingHost (param->convertTo0to1 ((float) ((index + 1) % count)));
                    auto controls = layout();
                    Item opener {};
                    for (const auto& it : controls)
                        if (it.kind == Item::listCell && parameterOf (it) == param)
                            opener = it;
                    if (opener.box.isEmpty())
                    {
                        fail (s, nullptr, "selection", juce::String ("missing dropdown: ") + spec.id);
                        break;
                    }
                    const auto pre = signature (controls);
                    click (opener.box.getCentre(), false, false);
                    controls = layout();
                    if (signature (controls).popups <= pre.popups || signature (controls).values != pre.values)
                    {
                        fail (s, &opener, "selection", "opening dropdown failed or changed parameters");
                        break;
                    }
                    if (juce::String (spec.category).isNotEmpty())
                    {
                        Item category {};
                        for (const auto& it : controls)
                            if (it.kind == Item::popupEntry && it.id.equalsIgnoreCase (spec.category))
                                category = it;
                        if (category.box.isEmpty())
                        {
                            fail (s, &opener, "selection", juce::String ("missing category: ") + spec.category);
                            break;
                        }
                        click (category.box.getCentre(), false, true);
                        controls = layout();
                        if (signature (controls).values != pre.values)
                            fail (s, &opener, "selection", "opening category changed parameters");
                    }
                    const auto expectedValue = param->convertTo0to1 ((float) index);
                    const auto expectedLabel = param->getText (expectedValue, 32);
                    Item entry {};
                    int matches = 0;
                    for (const auto& it : controls)
                        if (it.kind == Item::popupEntry && it.id.equalsIgnoreCase (expectedLabel))
                        {
                            entry = it;
                            ++matches;
                        }
                    if (matches != 1)
                    {
                        fail (s, &opener, "selection", "missing or ambiguous choice row: " + expectedLabel);
                        continue;
                    }
                    watch.reset();
                    watch.on = true;
                    click (entry.box.getCentre(), false, true);
                    watch.on = false;
                    const auto post = signature (layout());
                    ++checkedSelections;
                    if (std::abs (param->getValue() - expectedValue) > 0.0001f ||
                        watch.gesturesWithChange != 1 || watch.changesOutside != 0 || watch.begins != watch.ends)
                        fail (s, &opener, "selection", "wrong value or gesture for " + expectedLabel);
                    for (size_t i = 0; i < pre.values.size(); ++i)
                        if (watch.params[i] != param && pre.values[i] != post.values[i])
                            fail (s, &opener, "selection", "choice changed another parameter");
                    if (post.popups != pre.popups || post.part != pre.part)
                        fail (s, &opener, "selection", "choice did not dismiss list or changed edited part");
                }
                param->setValueNotifyingHost (initial);
            }
            if (fails.total == before)
            {
                ++verifiedInteractionStates;
                std::printf ("PASS: %s %s list opening/closing, rapid click, 29 knob resets and dropdown selections\n",
                             driver.name.toRawUTF8(), currentSize.label.toRawUTF8());
            }
        }

        void checkReleaseLayout (const State& s, const std::vector<Item>& items)
        {
            const float scale = currentSize.scale;
            const int tol = std::abs (scale - std::round (scale)) > 0.01f ? 1 : 0;
            const juce::Rectangle<int> window (0, 0, view->getWidth(), view->getHeight());
            std::map<juce::String, std::vector<const Item*>> groups;
            for (const auto& it : items)
            {
                ++checkedBounds;
                if (it.box.isEmpty() || ! window.contains (it.box))
                    fail (s, &it, "bounds", "empty or outside window: " + rectText (it.box));
                if (it.kind == Item::text || it.kind == Item::plate
                    || it.kind == Item::frameHead || it.kind == Item::popupEntry)
                {
                    if (! it.content.isEmpty())
                    {
                        ++checkedInk;
                        if (! it.box.expanded (tol).contains (it.content))
                            fail (s, &it, "ink-bounds", "ink " + rectText (it.content)
                                  + " outside " + rectText (it.box));
                        if (it.kind == Item::plate)
                            checkInset (s, it, it.content, it.box,
                                        juce::jmax (0, juce::roundToInt (2 * scale) - tol), 0);
                    }
                }
                if (it.kind == Item::table && ! it.hasClosingLine)
                    fail (s, &it, "closing-line", "table has no closing line");
                const bool comparable = (it.kind == Item::knob
                    && (it.group.startsWith ("knob-r") || it.group.startsWith ("knobs-")))
                    || (it.kind == Item::button && (it.group == "keys" || it.group.startsWith ("chips-")))
                    || (it.kind == Item::listCell && it.group == "drop-knobs");
                if (comparable)
                    groups[juce::String (it.layer) + "|" + juce::String ((int) it.kind) + "|" + it.group].push_back (&it);
            }
            for (const auto& entry : groups)
            {
                const auto& members = entry.second;
                if (members.size() < 2) continue;
                ++checkedSizeGroups;
                const auto first = members.front()->box;
                for (auto* m : members)
                    if (std::abs (m->box.getWidth() - first.getWidth()) > tol
                        || std::abs (m->box.getHeight() - first.getHeight()) > tol)
                        fail (s, m, "class-size", "inconsistent size within " + entry.first);
            }
        }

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
                auto key = juce::String (it.layer) + "|" + juce::String ((int) it.kind) + "|" + it.group;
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
                        if (h.layer == it.layer && h.kind == Item::frameHead && it.box.contains (h.box))
                            heads.push_back (h.box);
                    for (const auto& c : items)
                    {
                        const bool control = c.kind == Item::knob || c.kind == Item::bar || c.kind == Item::button
                                             || c.kind == Item::listCell || c.kind == Item::led || c.kind == Item::plate
                                             || c.kind == Item::text;
                        if (c.layer != it.layer || ! control || ! it.box.contains (c.box.getCentre()))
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
                    if (c.layer != p->layer || ! p->box.contains (c.box.getCentre()))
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
        const auto page = [] (int p, int extra = 0)
        {
            return [p, extra] (ThemeView& v)
            {
                auto& editor = static_cast<Editor&> (v);
                editor.hideOptions();
                editor.showPage (p);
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
        d.pages = { { "synth", page (0) },   { "mod", page (1) },
                    { "multi", page (2) },   { "library", page (3) },       { "seq", page (4) },
                    { "extras", page (5) },  { "options", page (0, 1) }, { "save", page (0, 2) },
                    { "save-multi", page (0, 3) }, { "colours", page (0, 4) } };
        d.make = [&processor] { return std::make_unique<Editor> (processor); };
        d.setSize = [] (ThemeView& v, int h) { static_cast<Editor&> (v).setZoom (h, false); };
        d.render = [] (ThemeView& v) { static_cast<Editor&> (v).renderCanvas(); };
        return d;
    }

    //==========================================================================
    // BEGIN CLIPBOARD TESTS (decide-clipboard, 2026-12-06): ambika_ui_test --clipboard
    // The hardware's copy / swap / paste and version history (StorageClipboard.h,
    // work/decide/clipboard-firmware.md): copy then paste across parts and
    // objects, swap, undo restoring the previous state exactly, paste with an
    // empty clipboard doing nothing, one gesture per operation, and the keys
    // of both themes' library pages.

    struct ClipboardTests
    {
        AmbikaAudioProcessor& processor;
        Watch& watch;
        int checks = 0, failures = 0;
        juce::int64 clock = 1000000;
        using Clip = StorageClipboard;
        using Obj = Clip::Object;

        void expect (bool ok, const juce::String& what)
        {
            ++checks;
            if (! ok)
            {
                ++failures;
                std::printf ("FAIL clipboard: %s\n", what.toRawUTF8());
            }
        }
        Clip& clip() { return processor.clipboard(); }
        Clip::Image image (Obj o, int part) { return clip().capture (o, part); }
        std::vector<float> all()
        {
            std::vector<float> v;
            for (auto* p : watch.params)
                v.push_back (p->getValue());
            return v;
        }
        // Every parameter of an object set to a pseudo-random legal value.
        void scramble (Obj o, int part, juce::Random& r)
        {
            for (const auto& id : Clip::parameterIds (o, part))
                if (auto* p = processor.parameters().getParameter (id))
                {
                    p->beginChangeGesture();
                    p->setValueNotifyingHost (r.nextFloat());
                    p->endChangeGesture();
                }
        }
        // One operation, watched: every change inside a gesture, gestures closed.
        template <typename Fn>
        void gesture (const juce::String& what, Fn&& fn)
        {
            watch.reset();
            watch.on = true;
            fn();
            watch.on = false;
            expect (watch.changesOutside == 0 && watch.begins == watch.ends,
                    what + ": changes outside a gesture (" + juce::String (watch.changesOutside) + ") or open gestures");
        }

        void model()
        {
            juce::Random r (20261206);
            for (int p = 0; p < kNumParts; ++p)
                scramble (Obj::Program, p, r);
            scramble (Obj::Multi, 0, r);

            // Empty clipboard: paste and << change nothing.
            {
                const auto before = all();
                bool pasted = true;
                gesture ("empty paste", [&] { pasted = clip().paste (Obj::Patch, 0); });
                expect (! pasted && all() == before, "paste with an empty clipboard changed something");
                expect (clip().perform (Clip::Action::Paste, Obj::Sequence, 1).startsWith ("CLIPBOARD EMPTY") && all() == before,
                        "PASTE key with an empty clipboard");
            }

            // Patch: part 1 to part 3; part 3's sequence and part settings stay.
            {
                const auto source = image (Obj::Patch, 0), seq3 = image (Obj::Sequence, 2), prog1 = image (Obj::Program, 0);
                clip().copy (Obj::Patch, 0);
                gesture ("patch paste", [&] { clip().paste (Obj::Patch, 2); });
                expect (image (Obj::Patch, 2) == source, "patch copied from part 1 did not paste into part 3");
                expect (image (Obj::Sequence, 2) == seq3, "patch paste changed part 3's sequence");
                expect (image (Obj::Program, 0) == prog1, "patch paste changed the source part");
            }
            // Sequence: part 2 to part 6; part 6's patch stays.
            {
                const auto source = image (Obj::Sequence, 1), patch6 = image (Obj::Patch, 5);
                clip().copy (Obj::Sequence, 1);
                gesture ("sequence paste", [&] { clip().paste (Obj::Sequence, 5); });
                expect (image (Obj::Sequence, 5) == source, "sequence copied from part 2 did not paste into part 6");
                expect (image (Obj::Patch, 5) == patch6, "sequence paste changed part 6's patch");
            }
            // Program: part 4 to part 5, then undo and redo.
            {
                const auto source = image (Obj::Program, 3), before = image (Obj::Program, 4), everything = all();
                clip().copy (Obj::Program, 3);
                gesture ("program paste", [&] { clip().paste (Obj::Program, 4); });
                expect (image (Obj::Program, 4) == source, "program copied from part 4 did not paste into part 5");
                bool undone = false;
                gesture ("undo", [&] { undone = clip().undo (Obj::Program, 4); });
                expect (undone && image (Obj::Program, 4) == before, "<< after paste did not restore part 5 exactly");
                expect (all() == everything, "<< after paste left other parameters changed");
                bool redone = false;
                gesture ("redo", [&] { redone = clip().redo (Obj::Program, 4); });
                expect (redone && image (Obj::Program, 4) == source, ">> did not return to the pasted program");
                expect (clip().undo (Obj::Program, 4) && image (Obj::Program, 4) == before, "second << after >>");
                const auto now = all();
                expect (! clip().undo (Obj::Program, 4) && all() == now, "<< past the oldest version changed something");
            }
            // Undo returns to an edited state: edit, paste over it, <<.
            {
                scramble (Obj::Patch, 4, r);
                const auto edited = image (Obj::Program, 4);
                clip().paste (Obj::Program, 4);
                expect (clip().undo (Obj::Program, 4) && image (Obj::Program, 4) == edited, "<< did not restore the edits a paste replaced");
            }
            // Edits made after a paste are kept as a version by <<, and >>
            // returns to them (version_manager.cc:51-54). Part 6's program
            // history is still empty here.
            {
                const auto original = image (Obj::Program, 5);
                clip().paste (Obj::Program, 5);
                scramble (Obj::Patch, 5, r);
                const auto edited = image (Obj::Program, 5);
                expect (clip().undo (Obj::Program, 5) && image (Obj::Program, 5) == original, "<< from edits after a paste");
                expect (clip().redo (Obj::Program, 5) && image (Obj::Program, 5) == edited, ">> did not return to the edits << left");
            }
            // Swap: the object and the clipboard trade places.
            {
                clip().copy (Obj::Program, 0);
                const auto onClip = image (Obj::Program, 0), mine = image (Obj::Program, 1);
                gesture ("swap", [&] { clip().swap (Obj::Program, 1); });
                expect (image (Obj::Program, 1) == onClip, "swap did not load the clipboard");
                clip().paste (Obj::Program, 2);
                expect (image (Obj::Program, 2) == mine, "swap did not put the object on the clipboard");
                expect (clip().undo (Obj::Program, 1) && image (Obj::Program, 1) == mine, "<< after swap did not restore part 2");
            }
            // Multi: everything, then undo.
            {
                const auto source = all();
                clip().copy (Obj::Multi, 0);
                for (int p = 0; p < kNumParts; ++p)
                    scramble (Obj::Program, p, r);
                scramble (Obj::Multi, 0, r);
                const auto scrambled = image (Obj::Multi, 0);
                gesture ("multi paste", [&] { clip().paste (Obj::Multi, 3); });
                expect (image (Obj::Multi, 0) == clip().capture (Obj::Multi, 5), "multi image depends on the part");
                bool sameMulti = true;
                const auto ids = Clip::parameterIds (Obj::Multi, 0);
                for (const auto& id : ids)
                    for (size_t i = 0; i < watch.params.size(); ++i)
                        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (watch.params[i]); rp != nullptr && rp->paramID == id)
                            sameMulti = sameMulti && juce::exactlyEqual (rp->getValue(), source[i]);
                expect (sameMulti, "multi paste did not restore every multi and part parameter");
                expect (clip().undo (Obj::Multi, 0) && image (Obj::Multi, 0) == scrambled, "<< after multi paste");
            }
            // KEEP stores a version; << returns to it after a change.
            {
                const auto kept = image (Obj::Patch, 0);
                clip().perform (Clip::Action::Keep, Obj::Patch, 0);
                scramble (Obj::Patch, 0, r);
                expect (clip().undo (Obj::Patch, 0) && image (Obj::Patch, 0) == kept, "<< after KEEP and an edit");
            }
            // TYPE ALL: << and >> follow the object last stored for the part;
            // COPY, SWAP, PASTE and KEEP stay on the PROGRAM.
            {
                clip().snapshotBeforeLoad (StorageObjectType::Patch, 3, true);
                expect (clip().objectFor (0, 3, Clip::Action::Previous) == Obj::Patch
                            && clip().objectFor (0, 3, Clip::Action::Next) == Obj::Patch
                            && clip().objectFor (0, 3, Clip::Action::Copy) == Obj::Program
                            && clip().objectFor (2, 3, Clip::Action::Previous) == Obj::Sequence,
                        "TYPE ALL: << follows the last stored object, COPY the program");
                clip().snapshot (Obj::Multi, 0);
                expect (clip().objectFor (0, 5, Clip::Action::Previous) == Obj::Multi, "a MULTI version is the last stored for every part");
            }
            // A MULTI version holds OUT GAIN (INIT ALL PARTS resets it).
            {
                auto* gain = processor.parameters().getParameter (kOutputGainId);
                if (gain != nullptr)
                {
                    gain->setValueNotifyingHost (0.25f);
                    clip().perform (Clip::Action::Keep, Obj::Multi, 0);
                    gain->setValueNotifyingHost (0.75f);
                    expect (clip().undo (Obj::Multi, 0) && std::abs (gain->getValue() - 0.25f) < 1e-6f, "<< on MULTI brings OUT GAIN back");
                }
                else
                    expect (false, "OUT GAIN parameter missing");
            }
            // The clipboard is not part of the saved state.
            {
                juce::MemoryBlock a, b;
                processor.getStateInformation (a);
                clip().copy (Obj::Multi, 0);
                processor.getStateInformation (b);
                expect (a == b, "copy changed the saved state");
            }
        }

        // The keys on a theme's library page: PASTE (empty for PROGRAM in a
        // fresh clipboard is not possible here, so after COPY), << and INIT.
        template <typename View, typename Prepare, typename Render>
        void keys (const char* theme, Prepare&& prepare, Render&& render)
        {
            auto view = std::make_unique<View> (processor);
            prepare (*view);
            const auto press = [&] (const juce::String& label) -> bool
            {
                render (*view);
                std::vector<LayoutItem> items;
                view->collectLayout (items);
                for (const auto& it : items)
                    if (it.kind == LayoutItem::button && it.id == label)
                    {
                        const auto at = it.box.getCentre().toFloat();
                        const auto ev = [&] (juce::int64 t)
                        {
                            return juce::MouseEvent { juce::Desktop::getInstance().getMainMouseSource(), at, juce::ModifierKeys::leftButtonModifier,
                                                      juce::MouseInputSource::defaultPressure, juce::MouseInputSource::defaultOrientation,
                                                      juce::MouseInputSource::defaultRotation, juce::MouseInputSource::defaultTiltX,
                                                      juce::MouseInputSource::defaultTiltY, view.get(), view.get(), juce::Time (t), at,
                                                      juce::Time (clock), 1, false };
                        };
                        clock += 5000;
                        watch.reset();
                        watch.on = true;
                        view->mouseDown (ev (clock));
                        view->mouseUp (ev (clock + 40));
                        watch.on = false;
                        expect (watch.changesOutside == 0 && watch.begins == watch.ends,
                                juce::String (theme) + " " + label + ": changes outside one gesture");
                        render (*view);
                        return true;
                    }
                expect (false, juce::String (theme) + ": no " + label + " key on the library page");
                return false;
            };
            for (int a = 0; a < Clip::kNumActions; ++a)
            {
                bool found = false;
                render (*view);
                std::vector<LayoutItem> items;
                view->collectLayout (items);
                for (const auto& it : items)
                    found = found || (it.kind == LayoutItem::button && it.id == Clip::keyLabel ((Clip::Action) a));
                expect (found, juce::String (theme) + ": no " + Clip::keyLabel ((Clip::Action) a) + " key");
            }

            juce::Random r (theme[0]);
            const int part = processor.editedPart();
            scramble (Obj::Program, (part + 1) % kNumParts, r);
            const auto other = image (Obj::Program, (part + 1) % kNumParts);
            scramble (Obj::Program, part, r);
            const auto mine = image (Obj::Program, part);
            // COPY on another part, PASTE here (the TYPE filter is ALL: PROGRAM).
            processor.setEditedPart ((part + 1) % kNumParts);
            press ("COPY");
            processor.setEditedPart (part);
            press ("PASTE");
            expect (image (Obj::Program, part) == other, juce::String (theme) + ": COPY on one part, PASTE on another");
            press ("<<");
            expect (image (Obj::Program, part) == mine, juce::String (theme) + ": << after PASTE");
            press (">>");
            expect (image (Obj::Program, part) == other, juce::String (theme) + ": >> after <<");
            press ("SWAP");
            expect (image (Obj::Program, part) == other, juce::String (theme) + ": SWAP with the same program on the clipboard");
            // KEEP, an edit, <<.
            press ("KEEP");
            scramble (Obj::Patch, part, r);
            press ("<<");
            expect (image (Obj::Program, part) == other, juce::String (theme) + ": << after KEEP and an edit");
        }

        int run()
        {
            model();
            keys<HardwarePanelView> (themes::hardware,
                [] (HardwarePanelView& v) { v.setSizeQuarters (4, false); v.showPage (3, 0); },
                [] (HardwarePanelView& v) { v.renderImage(); });
            keys<PixelFaceplateView> (themes::pixel,
                [] (PixelFaceplateView& v) { v.setZoom (2, false); v.showPage (3); },
                [] (PixelFaceplateView& v) { v.renderCanvas(); });
            // The clipboard belongs to the instance: copied in one theme, pasted in the other.
            {
                juce::Random r (7);
                scramble (Obj::Program, 0, r);
                const auto source = image (Obj::Program, 0);
                processor.setEditedPart (0);
                {
                    HardwarePanelView v (processor);
                    v.setSizeQuarters (4, false);
                    v.showPage (3, 0);
                    v.renderImage();
                }
                clip().copy (Obj::Program, 0);
                scramble (Obj::Program, 0, r);
                {
                    PixelFaceplateView v (processor);
                }
                clip().paste (Obj::Program, 0);
                expect (image (Obj::Program, 0) == source, "clipboard lost when the editor was rebuilt");
            }
            std::printf ("Clipboard: %d checks, %d failure(s)\n", checks, failures);
            return failures;
        }
    };
    // END CLIPBOARD TESTS
}

int main (int argc, char* argv[])
{
    bool report = false, layoutOnly = false, clipboardOnly = false;
    for (int i = 1; i < argc; ++i)
        if (juce::String (argv[i]) == "--report")
            report = true;
        else if (juce::String (argv[i]) == "--clipboard")  // CLIPBOARD TESTS
            clipboardOnly = true;
        else if (juce::String (argv[i]) == "--layout-only")
            layoutOnly = true;
        else if (juce::String (argv[i]) == "--release-layout")
            releaseLayout = layoutOnly = true;
        else if (juce::String (argv[i]) == "--release-layout-selftest")
            releaseSelfTest = layoutOnly = true;
        else if (juce::String (argv[i]) == "--release-interactions")
            releaseInteractions = layoutOnly = true;
        else if (juce::String (argv[i]).startsWith ("--release-interactions-"))
            boundedMode = argv[i], releaseInteractions = releaseInteractionSlice = true;
        else if (juce::String (argv[i]).startsWith ("--selectors-") || juce::String (argv[i]).startsWith ("--mod-bindings-") || juce::String (argv[i]).startsWith ("--gesture-bindings-") || juce::String (argv[i]).startsWith ("--navigation-") || juce::String (argv[i]).startsWith ("--sync-wheel-"))
            boundedMode = argv[i];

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

        // CLIPBOARD TESTS: --clipboard runs only them (see ClipboardTests).
        if (clipboardOnly)
        {
            Watch watch (processor);
            ClipboardTests tests { processor, watch };
            result = tests.run() == 0 ? 0 : 1;
            processor.releaseResources();
            presetDir.deleteRecursively();
            settingsFile.deleteFile();
            return result;
        }
        {
            Watch watch (processor);
            auto hardware = hardwareDriver (processor);
            auto pixel = pixelDriver (processor);
            for (auto* d : { &hardware, &pixel })
            {
                Runner runner (processor, *d, watch);
                runner.run (layoutOnly);
            }
        }

        std::printf ("\nSUMMARY: %d failure(s)\n", fails.total);
        for (const char* theme : { themes::hardware, themes::pixel })
            std::printf ("  %s: %d\n", theme, fails.perTheme[theme]);
        for (auto& [check, n] : fails.perCheck)
            std::printf ("    %s: %d\n", check.c_str(), n);
        if (fails.total == 0)
            std::printf ("ALL CLEAR\n");
        if (releaseLayout)
        {
            std::printf ("Release layout: %d bounds, %d ink rectangles, %d comparable size groups\n",
                         checkedBounds, checkedInk, checkedSizeGroups);
            if (checkedBounds == 0 || checkedInk == 0 || checkedSizeGroups == 0)
                ++fails.total;
        }
        if (releaseSelfTest)
        {
            std::printf ("Fault detection: %d/10 verified\n", verifiedFaultCases);
            if (verifiedFaultCases != 10) ++fails.total;
        }
        if (releaseInteractions && ! releaseInteractionSlice)
        {
            std::printf ("Interaction states: %d/8 verified\n", verifiedInteractionStates);
            std::printf ("Dropdown selections: %d checked\n", checkedSelections);
            std::printf ("Knob resets: %d checked\n", verifiedResets);
            if (verifiedInteractionStates != 8 || verifiedResets != 232 || checkedSelections != 312) ++fails.total;
        }
        else if (releaseInteractionSlice)
            std::printf ("Interaction slice: %d state(s), %d resets, %d selections\n", verifiedInteractionStates, verifiedResets, checkedSelections);
        result = fails.total > 0 && (! report || releaseLayout || releaseSelfTest || releaseInteractions) ? 1 : 0;

        processor.releaseResources();
        presetDir.deleteRecursively();
    }
    settingsFile.deleteFile();
    return result;
}
