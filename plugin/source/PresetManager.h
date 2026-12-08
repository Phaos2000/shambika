// Modified 2026 by Phaos: changed for Shambika (see the git history for details).

#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include <array>
#include <cstdint>
#include <functional>
#include <memory>
#include <vector>

#include "AmbikaImport.h"
#include "Extras.h"
#include "PluginParameters.h"

namespace ambika_plugin
{
    // A preset is the sound of one part: every patch and part parameter
    // (oscillators, mixer, filter, envelopes, LFOs, matrix, voicing, glide...),
    // plus the filter hardware of the voices playing the part: each voice's
    // filter card (with the SMR4's 2-pole jumper).
    // The multi setup (channels, key ranges, voice assignment) is not part of a
    // preset; it is saved with the host project.
    //
    // Presets are JSON files (.eurekapreset) holding engine values by parameter
    // ID, so they stay readable and survive parameter additions: a missing
    // parameter loads as its default, an unknown one is ignored.
    enum class StorageObjectType { Program, Patch, Sequence, Multi };

    struct PresetInfo
    {
        juce::File file;
        juce::String name;
        juce::StringArray tags;
        juce::String author;
        juce::String comment;
        juce::Time modified;
        bool factory = false;  // Built-in Ambika program: read only.
        bool multi = false;    // A multi (.eurekamulti): all six parts and the voice setup.
        juce::StringArray partNames;  // Multis only: what each part holds.
        StorageObjectType objectType = StorageObjectType::Program;
        bool imported = false; // Preserved hardware source payload, not a native save.
        bool ambikaOrigin = false; // Also covers older converted Ambika library objects.
    };

    enum class ScopedPresetType { Patch, Sequence };


    // Numeric-only, off-thread prepared MIDI payload. INT_MIN means preserve
    // an existing engine value; -1.f means preserve a normalized choice.
    // Global indices are in PresetManager::multiParameterIds() order.
    struct PreparedMidiSlot
    {
        bool multi = false;
        std::array<std::vector<int>, kNumParts> parts;
        std::vector<float> relativeFilters;
        std::vector<std::pair<size_t, float>> globals;
    };

    // Pre-sized image; no strings, file handles or ValueTree ownership.
    struct MidiParameterImage
    {
        std::array<std::vector<int>, kNumParts> parts;
        std::vector<float> globals;
    };



    // Off-audio metadata associated with exactly the decoded bank payload.
    struct PreparedMidiIdentity
    {
        PresetInfo program, multi;
        std::array<PresetInfo, kNumParts> parts;
    };

    struct PreparedMidiPartBaseline
    {
        std::vector<int> values;
        std::array<std::array<int, 2>, kNumVoices> filters {};
    };

    // Bounded last-writer record, not an event FIFO. A multi replaces all
    // part identities; later programs replace only their addressed parts.
    struct PreparedMidiCommit
    {
        std::array<int, kNumParts> partAddresses {};
        int multiAddress = -1;
        std::array<PreparedMidiPartBaseline, kNumParts> partBaselines;
        MidiParameterImage multiBaseline;
        void clearAddresses() noexcept { partAddresses.fill(-1); multiAddress = -1; }
    };

    enum class PreparedMidiSlotStatus : uint8_t { Missing, Invalid, Ready, Unsupported };

    // One immutable, explicitly prepared bank generation. The owner must
    // retain this object for the whole render session; lookup never owns or
    // destroys anything. Do not construct/destroy generations on the audio thread.
    class PreparedMidiBank
    {
    public:
        static constexpr int bankCount = 52, slotsPerBank = 128;
        static constexpr size_t addressCount = bankCount * slotsPerBank;
        PreparedMidiSlotStatus status (int bank, int slot) const noexcept;
        const PreparedMidiSlot* lookup (int bank, int slot) const noexcept;
        const PreparedMidiIdentity* identity(int address) const noexcept;
        size_t readyCount() const noexcept { return ready; }
        size_t invalidCount() const noexcept { return invalid; }
        uint64_t sourceRevision() const noexcept { return revision; }

    private:
        friend class PresetManager;
        static constexpr size_t index (int bank, int slot) noexcept
        {
            return (size_t)bank * slotsPerBank + (size_t)slot;
        }
        std::array<std::unique_ptr<const PreparedMidiSlot>, addressCount> entries {};
        std::array<std::unique_ptr<const PreparedMidiIdentity>, addressCount> identities {};
        std::array<PreparedMidiSlotStatus, addressCount> statuses {};
        size_t ready = 0, invalid = 0;
        uint64_t revision = 0;
    };

    class PresetManager
    {
    public:
        static constexpr const char* fileExtension = ".eurekapreset";
        // A multi is the whole instrument: the six parts, each exactly as it
        // is (sound, arpeggiator, sequences), plus the voice cards, voice
        // mode, unison, key splits and voice outputs. Stored in
        // <directory>/Multis, so the browser lists them with the presets.
        static constexpr const char* multiExtension = ".eurekamulti";

        // Suggested tags offered in the save dialog and the browser filter.
        static const juce::StringArray& standardTags();

        explicit PresetManager (juce::AudioProcessorValueTreeState& state);

        // The per-user folder, Documents/Shambika: Presets (with Multis and
        // Imported inside) and Skin. Before Shambika it was Documents/eureka
        // (presets, skin); see migrateLegacyFolder().
        static juce::File& documentsFolder();  // Documents; tests point it at a temp folder
        static juce::File userFolder();        // <documents>/Shambika
        static juce::File legacyUserFolder();  // <documents>/eureka
        static juce::File defaultDirectory();  // <documents>/Shambika/Presets
        // Copies the old folder into the new one when Documents/eureka exists
        // and Documents/Shambika does not (presets -> Presets, skin -> Skin,
        // everything else as it is). Never deletes or moves the old folder.
        // Returns true when it copied.
        static bool migrateLegacyFolder();
        // A folder path for the options panels, at most maxChars long: the
        // end of the path kept, the start cut to "...".
        static juce::String shortPath (const juce::File& folder, int maxChars);

        // Defaults to defaultDirectory(), created on first use (never while
        // the host is merely loading or scanning the plug-in); the user can
        // choose another one (the processor stores it). Tests point it elsewhere.
        void setDirectory (const juce::File& directory);
        juce::File getDirectory() const { const juce::ScopedLock guard (directoryLock); return directory; }
        bool usesDefaultDirectory() const { return getDirectory() == defaultDirectory(); }
        // Control-thread only: revision for the selected MIDI library.
        uint64_t midiBankRevision() const { const juce::ScopedLock guard (directoryLock); return bankRevision; }
        // First use: the old folder copied over (default folder only), then
        // the folder created. Scan, save, import and the FOLDER key call it.
        juce::Result prepareDirectory() const;
        // Deleted presets go to the Trash; tests turn that off.
        void setUseTrash (bool shouldUseTrash) { useTrash = shouldUseTrash; }

        // All presets: the user's (directory and sub-folders) and the 128
        // factory programs of the Ambika, sorted by name.
        std::vector<PresetInfo> scan() const;
        static bool readInfo (const juce::File& file, PresetInfo& info);

        // The Ambika factory programs (compiled in). Their files are virtual
        // paths under /eureka-factory/ that only this class understands.
        static const std::vector<PresetInfo>& factoryPresets();
        static bool isFactory (const juce::File& file);
        static bool isEurekaPreset (const juce::File& file);
        static bool isEurekaMulti (const juce::File& file);

        // Message thread only: these change host parameters.
        // Loads a eureka! preset, a factory program, or an Ambika file
        // (.PAT/.PRO/.syx into the part; a .MUL multi into all six parts with
        // its key ranges and voice assignment).
        juce::Result load (int part, const juce::File& file, bool yamHardware = false);
        // Stable MIDI addresses, independent of browser sorting or filtering.
        juce::File midiBankFile (int bank, int program) const;
        // Copy a saved PROGRAM/MULTI (including ROM or preserved imports) to
        // a stable address, without loading it or changing any current identity.
        juce::Result assignMidiSlot (const juce::File& source, int bank, int program, bool overwrite = false);
        static juce::String midiSlotLabel (int bank, int program);
        juce::String midiSlotLabelForFile (const juce::File& file) const;
        juce::Result loadMidiProgram (int bank, int program, uint8_t partMask);
        // Non-audio preparation and test/reference capture. The prepared
        // payload can then be applied to an already sized numeric image
        // without disk access, allocation, locks or parameter callbacks.
        juce::Result prepareMidiSlot (int bank, int program, PreparedMidiSlot& out, PreparedMidiIdentity* identity=nullptr) const;
        juce::Result commitPreparedMidiState (const PreparedMidiBank&, const MidiParameterImage&, const MidiParameterImage&, const PreparedMidiCommit&);
        void writePreparedMidiState(juce::ValueTree&,const PreparedMidiBank&,const MidiParameterImage&,const MidiParameterImage&,const PreparedMidiCommit&) const;
        // Explicit non-realtime, owner-thread snapshot preparation. Reads
        // the observed files, not an atomic transaction across the filesystem.
        std::unique_ptr<const PreparedMidiBank> prepareMidiBank() const;
        MidiParameterImage captureMidiParameterImage() const;
        static juce::StringArray multiParameterIds();
        static bool applyPreparedMidiSlot (const PreparedMidiSlot&, uint8_t partMask, MidiParameterImage&, bool loadCards) noexcept;

        // A multi file also loads through load(), whatever the part.
        juce::Result loadMulti (const juce::File& file);
        juce::Result loadAmbika (int part, const ambika_format::Bundle& bundle, const juce::File& source);

        // Preserves complete Ambika source objects in <directory>/Imported.
        // One library entry per source file. Returns how many were written.
        int importToLibrary (const juce::Array<juce::File>& files, juce::StringArray& errors, bool yamHardware = false);
        juce::Result save (int part, const juce::String& name, const juce::StringArray& tags,
                           const juce::String& author, const juce::String& comment, bool overwrite);
        juce::Result saveMulti (const juce::String& name, const juce::StringArray& tags, const juce::String& author,
                                const juce::String& comment, bool overwrite);
        // Native partial objects: exact Ambika parameter domains. These do not
        // change complete-program identity or its modification baseline.
        juce::File scopedFileForName (ScopedPresetType type, const juce::String& name) const;
        juce::Result saveScoped (int part, ScopedPresetType type, const juce::String& name,
                                 const juce::StringArray& tags, const juce::String& author, bool overwrite);
        // SAVE targets the associated native file; SAVE AS uses the named save APIs.
        juce::Result overwriteProgram (int part);
        juce::Result overwriteMulti();
        juce::Result overwriteScoped (int part, ScopedPresetType type);
        PresetInfo scopedInfo (int part, ScopedPresetType type) const;
        bool isScopedModified (int part, ScopedPresetType type) const;
        void initialise (int part);
        // All six parts, plus the voice routing (card assignment, voice mode,
        // unison, keyboard splits) back to the defaults, and the EXTRAS
        // switches to the per-user default. The voice layout is the one the
        // "all voices on part 1" option gives (with EXTRAS and VOICE ROUTING
        // on); the option itself stays as it is.
        void initialiseAll();
        // Voice cards and MIDI channels: the hardware layout (false) or every
        // voice on part 1 listening on all channels (true). Key ranges stay.
        void applyLayout (bool allOnPart1);
        // The layout initialiseAll() gives, from the current parameters.
        bool initLayoutAllOnPart1() const;
        // The per-user EXTRAS default (the processor reads eureka.settings);
        // without it, the built-in defaults.
        std::function<ExtrasDefaults()> extrasDefaults;
        ExtrasDefaults userExtrasDefaults() const { return extrasDefaults ? extrasDefaults() : ExtrasDefaults(); }
        // The filter cards, as on the hardware: they are the installed
        // voicecards, so programs and multis play through them (the per-user
        // PRESET CARDS setting off). With it on, a preset's own cards load.
        std::function<bool()> presetCardsLoad;
        bool loadsPresetCards() const { return presetCardsLoad && presetCardsLoad(); }
        // The per-user default card (stored choice: SVF, 4P, SMR4, SMR4
        // 2-pole) that new instances and INIT ALL PARTS fit to every voice.
        std::function<int()> defaultCard;
        void fitDefaultCards();

        juce::Result rename (const juce::File& file, const juce::String& newName,
                             juce::File* renamedFile = nullptr,
                             const juce::StringArray* newTags = nullptr,
                             const juce::String* newAuthor = nullptr);
        // Permanent removal requires explicit operator confirmation in the UI.
        juce::Result remove (const juce::File& file, bool permanent = false, bool* trashFailed = nullptr);
#if defined (AMBIKA_TEST_ROOT_MAILBOX)
        std::function<bool (const juce::File&)> testMoveToTrash;
        std::function<void (const juce::File&, const juce::File&)> testRenameStage;
#endif

        juce::File fileForName (const juce::String& name) const;
        juce::File multiDirectory() const { return getDirectory().getChildFile ("Multis"); }
        juce::File multiFileForName (const juce::String& name) const;

        // The multi last loaded or saved (empty name if none).
        juce::String multiName() const { const juce::ScopedLock guard (infoLock); return currentMulti.name; }
        juce::File multiFile() const { const juce::ScopedLock guard (infoLock); return currentMulti.file; }
        juce::StringArray multiTags() const { const juce::ScopedLock guard (infoLock); return currentMulti.tags; }
        juce::String multiAuthor() const { const juce::ScopedLock guard (infoLock); return currentMulti.author; }
        juce::String multiComment() const { const juce::ScopedLock guard (infoLock); return currentMulti.comment; }
        bool isMultiModified() const;
        // True when a multi load should store a version first: the multi was
        // changed, or no multi baseline exists yet (nothing loaded or saved).
        bool multiNeedsVersion() const;

        // What each part currently holds, for the editor.
        juce::String presetName (int part) const { const juce::ScopedLock guard (infoLock); return current[(size_t) part].name; }
        juce::File presetFile (int part) const { const juce::ScopedLock guard (infoLock); return current[(size_t) part].file; }
        juce::StringArray presetTags (int part) const { const juce::ScopedLock guard (infoLock); return current[(size_t) part].tags; }
        juce::String presetAuthor (int part) const { const juce::ScopedLock guard (infoLock); return current[(size_t) part].author; }
        juce::String presetComment (int part) const { const juce::ScopedLock guard (infoLock); return current[(size_t) part].comment; }
        // Coherent metadata for the browser and save dialog (never audio-thread).
        PresetInfo currentInfo (int part, StorageObjectType type) const;
        // True when the part's parameters differ from the loaded/saved preset.
        bool isModified (int part) const;

        // Neighbouring preset in scan order (direction -1 / +1), for the
        // previous/next buttons; multis are skipped. Returns an empty file if
        // there is none.
        juce::File neighbour (int part, int direction) const;

        // Persistence of the per-part preset names in the plug-in state.
        void writeState (juce::ValueTree& tree) const;
        void readState (const juce::ValueTree& tree);

    private:
        MidiParameterImage reconcilePreparedMidiImage (const MidiParameterImage&, const MidiParameterImage&, const juce::ValueTree&) const;
        struct Current
        {
            juce::String name { "Init" };
            juce::File file;
            juce::StringArray tags;
            juce::String author;
            juce::String comment;
            std::vector<int> snapshot;  // Engine values when loaded/saved.
            // Per voice: on this part (1/0), card, when
            // loaded/saved. A voice on the part then and now counts towards
            // "modified"; moving voices between parts does not.
            std::array<std::array<int, 2>, kNumVoices> filterSnapshot {};
        };
        struct CurrentMulti
        {
            juce::String name;
            juce::File file;
            juce::StringArray tags;
            juce::String author;
            juce::String comment;
            std::vector<int> snapshot;
        };

        struct CurrentScoped
        {
            PresetInfo info;
            std::vector<int> snapshot;
        };
        using ScopedPair = std::array<CurrentScoped, 2>;
        static size_t scopedIndex (ScopedPresetType type) { return type == ScopedPresetType::Patch ? 0 : 1; }
        std::array<ScopedPair, kNumParts> scoped;
        std::vector<int> captureScoped (int part, ScopedPresetType type) const;
        void rememberScoped (int part, ScopedPresetType type, const PresetInfo& info);
        juce::Result saveProgramTo (int part, const juce::File& file, const juce::String& name,
                                    const juce::StringArray& tags, const juce::String& author,
                                    const juce::String& comment, bool overwrite);
        juce::Result saveMultiTo (const juce::File& file, const juce::String& name,
                                  const juce::StringArray& tags, const juce::String& author,
                                  const juce::String& comment, bool overwrite);
        juce::Result saveScopedTo (int part, ScopedPresetType type, const juce::File& file,
                                   const juce::String& name, const juce::StringArray& tags,
                                   const juce::String& author, bool overwrite);
        std::vector<int> captureMultiSnapshot() const;
        juce::Result loadScoped (int part, ScopedPresetType type, const juce::File& file);
        std::vector<int> captureValues (int part) const;
        // The filter settings of the voices on a part.
        int rawChoice (const juce::String& id) const;
        bool voiceOnPart (int voice, int part) const;
        // The preset's "filter" list: one {voice, card} per
        // voice on the part, in voice order; void when no voice is on it.
        juce::var captureFilter (int part) const;
        // Voice k of the part takes entry k (wrapping round). Anything but a
        // non-empty list leaves the cards as they are.
        void applyFilter (int part, const juce::var& filter);
        std::array<std::array<int, 2>, kNumVoices> captureFilterSnapshot (int part) const;
        bool filterChanged (int part) const;
        void takeSnapshot (int part);  // values and filter
        juce::Result writePresetFile (const juce::File& file, const juce::String& name, const juce::StringArray& tags,
                                      const juce::String& author, const juce::String& comment,
                                      const std::vector<int>& values, const juce::var& filter = {}) const;
        void setParameter (const juce::String& id, float denormalisedValue);
        // patchOnly: set the patch parameters and leave the part settings.
        void applyValues (int part, const std::vector<int>& values, bool patchOnly = false);
        static juce::String sanitiseFileName (const juce::String& name);
        static std::vector<int> valuesFromJson (const juce::var& parameters);
        void noteMidiBankMutation (const juce::File& file) const;
        static juce::File midiBankFileAt (const juce::File& root, int bank, int program);
        juce::Result resolveMidiProgramFile (const juce::File& root, int bank, int program, juce::File&) const;
        juce::Result prepareMidiSlotAt (const juce::File& root, int bank, int program, PreparedMidiSlot&, PreparedMidiIdentity*) const;
        static std::vector<int> nativeProgramValues (const juce::var& parameters);
        std::vector<float> preparedFilterChoices (const juce::var&) const;
        std::vector<std::pair<size_t, float>> nativeMultiGlobals (const juce::var&, bool loadCards) const;
        std::vector<std::pair<size_t, float>> hardwareMultiGlobals (const ambika_format::Object&) const;
        void applyPreparedGlobals (const std::vector<std::pair<size_t, float>>&);


        juce::AudioProcessorValueTreeState& state;
        // Copy the root/revision together; never scan or read files while held.
        mutable juce::CriticalSection directoryLock;
        juce::File directory;
        mutable uint64_t bankRevision = 1;
        bool useTrash = true;
        std::array<Current, kNumParts> current;
        CurrentMulti currentMulti;
        // Guards current and currentMulti: the host may save the project
        // (writeState) on another thread while the editor loads or renames.
        mutable juce::CriticalSection infoLock;
    };
}
