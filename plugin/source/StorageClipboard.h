// Modified 2026 by Phaos: changed for Shambika (see the git history for details).
//
// The Ambika's copy / swap / paste and version history (undo), for one
// plug-in instance. Hardware: controller/storage.h:108-119 (Copy, Paste,
// Swap), controller/storage.cc:231-273 (Snapshot, PreviousVersion,
// NextVersion), controller/ui_pages/version_manager.cc (the VERSIONS page:
// copy|swap|paste  << | >> |keep|exit) and controller/ui_pages/ui_page.cc:87-113
// (shift + S1/S2/S3/S7 on the editing pages: the active part's program).
// Findings: work/decide/clipboard-firmware.md.
//
// One clipboard and one "previous clipboard" per object type (PATCH,
// SEQUENCE, PROGRAM, MULTI), shared by all parts, as the hardware keeps one
// CLIPBRD file (and its ~ backup) per object folder. One history per part
// and object (one for the multi). The hardware keeps both on the SD card;
// here they live as long as the plug-in instance and are not saved with
// the song.
//
// Every change reaches the host as parameter changes: the changed
// parameters' gestures all open, the values are set, then all close, so one
// operation is one undoable step for hosts that group gestures.

#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include <array>
#include <map>
#include <optional>
#include <vector>

#include "AmbikaImport.h"
#include "PluginParameters.h"
#include "PresetManager.h"

namespace ambika_plugin
{
    class StorageClipboard
    {
    public:
        // The hardware's StorageObject order (storage.h:35-40).
        enum class Object { Patch, Sequence, Program, Multi };
        static constexpr int kNumObjects = 4;
        // The keys of the hardware's VERSIONS page (version_manager.cc:108),
        // without EXIT: copy | swap | paste | << | >> | keep.
        enum class Action { Copy, Swap, Paste, Previous, Next, Keep };
        static constexpr int kNumActions = 6;

        explicit StorageClipboard (juce::AudioProcessorValueTreeState& s) : state (s) {}

        static const char* label (Object o)
        {
            switch (o)
            {
                case Object::Patch: return "PATCH";
                case Object::Sequence: return "SEQUENCE";
                case Object::Program: return "PROGRAM";
                case Object::Multi: return "MULTI";
            }
            return "";
        }
        // The library's type filter (0 = ALL, then preset_sort::scopeChoices:
        // patch, sequence, program, multi) as the object the hardware's
        // library would have selected; ALL means PROGRAM, the hardware's
        // default object and the one the shift shortcuts use.
        static Object objectForFilter (int filter)
        {
            return filter >= 1 && filter <= 4 ? (Object) (filter - 1) : Object::Program;
        }
        // The object a VERSIONS key acts on for a part. TYPE ALL is not a
        // hardware setting: there COPY, SWAP, PASTE and KEEP act on the
        // PROGRAM (the hardware's default object), while << and >> follow the
        // object last stored as a version for that part (by a load, INIT,
        // PASTE, SWAP or KEEP), so << after loading a patch or a multi brings
        // it back; PROGRAM until anything is stored.
        Object objectFor (int filter, int part, Action a = Action::Previous) const
        {
            if (filter >= 1 && filter <= 4)
                return objectForFilter (filter);
            if (a != Action::Previous && a != Action::Next)
                return Object::Program;
            const auto& last = lastStored[(size_t) juce::jlimit (0, kNumParts - 1, part)];
            return last ? *last : Object::Program;
        }

        // The host parameters an object holds, in a fixed order. A patch or
        // sequence of part A pastes onto the same positions of part B.
        static juce::StringArray parameterIds (Object o, int part)
        {
            juce::StringArray ids;
            if (o == Object::Multi)
            {
                for (int p = 0; p < kNumParts; ++p)
                    ids.addArray (parameterIds (Object::Program, p));
                ids.addArray (PresetManager::multiParameterIds());
                ids.add (kOutputGainId);  // INIT ALL PARTS resets it: << brings it back
                return ids;
            }
            for (int i = 0; i < ambika::plugin::NumParameters(); ++i)
            {
                const auto& info = ambika::plugin::GetParameter (i);
                const bool owned = o == Object::Program
                    || (o == Object::Patch && info.target == ambika::plugin::TARGET_PATCH)
                    || (o == Object::Sequence && ambika_format::isSequenceField (info.target, info.address, false));
                if (owned)
                    ids.add (partParameterId (part, info));
            }
            return ids;
        }

        using Image = std::vector<float>;  // normalised values, parameterIds() order

        Image capture (Object o, int part) const
        {
            Image image;
            for (const auto& id : parameterIds (o, part))
                image.push_back (parameterFor (id) != nullptr ? parameterFor (id)->getValue() : 0.0f);
            return image;
        }

        // Sets the object's parameters to the image in one gesture. Returns
        // the number of parameters that changed.
        int apply (Object o, int part, const Image& image)
        {
            const auto ids = parameterIds (o, part);
            if ((int) image.size() != ids.size())
                return 0;
            std::vector<std::pair<juce::RangedAudioParameter*, float>> changes;
            for (int i = 0; i < ids.size(); ++i)
                if (auto* p = parameterFor (ids[i]))
                    if (! juce::exactlyEqual (p->getValue(), image[(size_t) i]))
                        changes.emplace_back (p, image[(size_t) i]);
            for (auto& c : changes) c.first->beginChangeGesture();
            for (auto& c : changes) c.first->setValueNotifyingHost (c.second);
            for (auto& c : changes) c.first->endChangeGesture();
            return (int) changes.size();
        }

        // storage.h:108 Copy: the clipboard moves to the previous clipboard
        // (Save renames CLIPBRD to its ~ backup, storage.cc:495-505), then
        // the object is written to the clipboard.
        void copy (Object o, int part)
        {
            auto& c = clip (o);
            c.previous = c.current;
            c.current = capture (o, part);
        }
        // storage.h:111 Paste: snapshot, then load the clipboard. With an
        // empty clipboard the load fails and nothing changes (the snapshot
        // is still taken, as on the hardware). Returns true when it loaded.
        bool paste (Object o, int part)
        {
            snapshot (o, part);
            const auto& c = clip (o);
            if (! c.current)
                return false;
            const auto image = *c.current;
            apply (o, part, image);
            return true;
        }
        // storage.h:115 Swap: snapshot, copy, then load what was on the
        // clipboard before the copy (now the previous clipboard).
        bool swap (Object o, int part)
        {
            snapshot (o, part);
            copy (o, part);
            const auto& c = clip (o);
            if (! c.previous)
                return false;
            const auto image = *c.previous;
            apply (o, part, image);
            return true;
        }
        bool hasClipboard (Object o) const { return clip (o).current.has_value(); }

        // storage.cc:232 Snapshot: save at the current version, step past it
        // and remove the next file, so >> cannot go forward over the gap.
        void snapshot (Object o, int part)
        {
            auto& h = history (o, part);
            h.versions[h.version] = capture (o, part);
            ++h.version;
            h.versions.erase (h.version);
            if (o == Object::Multi)
                lastStored.fill (o);
            else
                lastStored[(size_t) juce::jlimit (0, kNumParts - 1, part)] = o;
        }
        // storage.cc:252 / 264: load the version before / after, if it exists.
        bool previousVersion (Object o, int part) { return step (o, part, -1); }
        bool nextVersion (Object o, int part) { return step (o, part, +1); }
        // Version number shown on the VERSIONS page (version_manager.cc:96).
        int version (Object o, int part) const { return history (o, part).version; }

        // The VERSIONS page's << as one key: entering the page takes a
        // snapshot and loads it back (version_manager.cc:51-54), so the state
        // on screen can be returned to with >>; then << loads the version
        // before. Here the entry step is taken only when the state on screen
        // is not already the current version (a second << goes on back).
        bool undo (Object o, int part)
        {
            auto& h = history (o, part);
            const auto found = h.versions.find (h.version);
            if (found == h.versions.end() || found->second != capture (o, part))
            {
                snapshot (o, part);
                --h.version;  // PreviousVersion() reloads the snapshot just taken: no change
            }
            return previousVersion (o, part);
        }
        bool redo (Object o, int part) { return nextVersion (o, part); }
        bool canUndo (Object o, int part) const
        {
            const auto& h = history (o, part);
            return h.versions.count ((uint8_t) (h.version - 1)) != 0;
        }
        bool canRedo (Object o, int part) const
        {
            const auto& h = history (o, part);
            return h.versions.count ((uint8_t) (h.version + 1)) != 0;
        }

        static const char* keyLabel (Action a)
        {
            constexpr const char* labels[] { "COPY", "SWAP", "PASTE", "<<", ">>", "KEEP" };
            return labels[(int) a];
        }
        static const char* keyNote (Action a)
        {
            switch (a)
            {
                case Action::Copy: return "copy: the object to the clipboard";
                case Action::Swap: return "swap: exchange the object and the clipboard";
                case Action::Paste: return "paste: the clipboard into the object";
                case Action::Previous: return "<<: back to the version before (undo)";
                case Action::Next: return ">>: forward to the version after (redo)";
                case Action::Keep: return "keep: store the object as a new version";
            }
            return "";
        }
        // Runs one key on the object of a part and returns the message to show.
        juce::String perform (Action a, Object o, int part)
        {
            const auto where = juce::String (label (o)) + (o == Object::Multi ? juce::String() : " / PART " + juce::String (part + 1));
            switch (a)
            {
                case Action::Copy:
                    copy (o, part);
                    return "COPIED " + where;
                case Action::Swap:
                    return swap (o, part) ? "SWAPPED " + where : "COPIED " + where + " (CLIPBOARD WAS EMPTY)";
                case Action::Paste:
                    return paste (o, part) ? "PASTED " + where : juce::String ("CLIPBOARD EMPTY: NOTHING PASTED");
                case Action::Previous:
                    return undo (o, part) ? "VERSION " + juce::String (version (o, part)) + " / " + where
                                          : juce::String ("NO EARLIER VERSION");
                case Action::Next:
                    return redo (o, part) ? "VERSION " + juce::String (version (o, part)) + " / " + where
                                          : juce::String ("NO LATER VERSION");
                case Action::Keep:
                    snapshot (o, part);
                    return "KEPT VERSION " + juce::String (version (o, part) - 1) + " / " + where;
            }
            return {};
        }
        // Library loads and INIT take a snapshot first, as the hardware's
        // library does when the object has unsaved changes (storage.h:120-125,
        // called from library.cc:126) and before INIT (library.cc:376), so <<
        // returns to it.
        static Object objectFor (StorageObjectType t)
        {
            switch (t)
            {
                case StorageObjectType::Patch: return Object::Patch;
                case StorageObjectType::Sequence: return Object::Sequence;
                case StorageObjectType::Multi: return Object::Multi;
                default: return Object::Program;
            }
        }
        void snapshotBeforeLoad (StorageObjectType t, int part, bool modified)
        {
            if (modified)
                snapshot (objectFor (t), part);
        }
        // The same for a load through the library or TO PART: a multi counts
        // as changed while no multi has been loaded or saved yet (there is
        // no baseline to compare with), so its first load can be undone.
        void snapshotBeforeLoad (StorageObjectType t, int part, const PresetManager& presets)
        {
            snapshotBeforeLoad (t, part, t == StorageObjectType::Multi ? presets.multiNeedsVersion() : presets.isModified (part));
        }
        // What an Ambika file holds, for TO PART (PROGRAM when unknown).
        static StorageObjectType typeOfAmbikaFile (const juce::File& file)
        {
            ambika_format::Bundle bundle;
            if (! ambika_format::parseFile (file, bundle).wasOk())
                return StorageObjectType::Program;
            if (bundle.isMulti())
                return StorageObjectType::Multi;
            bool patch = false, part = false, sequence = false;
            for (const auto& o : bundle.objects)
            {
                patch = patch || o.type == ambika_format::kPatch;
                part = part || o.type == ambika_format::kPart || o.type == ambika_format::kProgram;
                sequence = sequence || o.type == ambika_format::kSequence;
            }
            if (patch && ! part && ! sequence)
                return StorageObjectType::Patch;
            if (sequence && ! patch && ! part)
                return StorageObjectType::Sequence;
            return StorageObjectType::Program;
        }

    private:
        struct Clip
        {
            std::optional<Image> current, previous;
        };
        struct History
        {
            uint8_t version = 0;  // uint8_t like the hardware's version_[] (storage.cc:77)
            std::map<uint8_t, Image> versions;
        };

        juce::RangedAudioParameter* parameterFor (const juce::String& id) const
        {
            return state.getParameter (id);
        }
        Clip& clip (Object o) { return clips[(size_t) o]; }
        const Clip& clip (Object o) const { return clips[(size_t) o]; }
        // StorageLocation::index(): part * 3 + object, the multi last.
        History& history (Object o, int part)
        {
            return o == Object::Multi ? histories.back() : histories[(size_t) (juce::jlimit (0, kNumParts - 1, part) * 3 + (int) o)];
        }
        const History& history (Object o, int part) const
        {
            return const_cast<StorageClipboard*> (this)->history (o, part);
        }
        bool step (Object o, int part, int direction)
        {
            auto& h = history (o, part);
            const auto target = (uint8_t) (h.version + direction);
            const auto found = h.versions.find (target);
            if (found == h.versions.end())
                return false;
            const auto image = found->second;
            apply (o, part, image);
            h.version = target;
            return true;
        }

        juce::AudioProcessorValueTreeState& state;
        std::array<Clip, kNumObjects> clips;
        std::array<History, kNumParts * 3 + 1> histories;
        std::array<std::optional<Object>, kNumParts> lastStored;
    };
}
