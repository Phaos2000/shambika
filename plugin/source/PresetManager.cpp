// Modified 2026 by Phaos: changed for Shambika (see the git history for details).

#include "PresetManager.h"
#include "LegacyMultiSnapshot.h"

#include "EurekaFactory.h"

#include <climits>
#include <cmath>
#include <optional>
#include <filesystem>
#if JUCE_WINDOWS
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #include <windows.h>
#elif JUCE_MAC
 #include <stdio.h>
 #include <unistd.h>
#elif JUCE_LINUX
 #include <fcntl.h>
 #include <sys/syscall.h>
 #include <unistd.h>
#endif

namespace ambika_plugin
{
    namespace
    {
        juce::File storedFile (const juce::String& path);

        // No overwrite, including a late competing destination. A native
        // exclusive rename also works on filesystems without hard links.
        // The fallback never uses the replacing POSIX rename operation.
        bool publishPresetWithoutOverwrite (const juce::File& stage, const juce::File& target)
        {
#if JUCE_WINDOWS
            return MoveFileExW (stage.getFullPathName().toWideCharPointer(),
                                target.getFullPathName().toWideCharPointer(),
                                MOVEFILE_WRITE_THROUGH) != 0;
#else
            const auto from = stage.getFullPathName();
            const auto to = target.getFullPathName();
 #if JUCE_MAC && defined (RENAME_EXCL)
            if (renamex_np (from.toRawUTF8(), to.toRawUTF8(), RENAME_EXCL) == 0)
                return true;
 #elif JUCE_LINUX && defined (SYS_renameat2)
            // Linux RENAME_NOREPLACE is bit 0. Old kernels/filesystems can
            // reject it; the hard-link fallback remains non-destructive.
            if (syscall (SYS_renameat2, AT_FDCWD, from.toRawUTF8(),
                         AT_FDCWD, to.toRawUTF8(), 1u) == 0)
                return true;
 #endif
 #if JUCE_MAC
            // link(2) is available on the existing macOS 10.13 deployment target.
            // It atomically fails if the destination exists; never replace it.
            return ::link (from.toRawUTF8(), to.toRawUTF8()) == 0;
 #else
            std::error_code error;
            std::filesystem::create_hard_link (from.toRawUTF8(), to.toRawUTF8(), error);
            return ! error;
 #endif
#endif
        }

        constexpr const char* kFormat = "eureka-preset";
        constexpr const char* kMultiFormat = "eureka-multi";
        const char* scopedFormat (ScopedPresetType type)
        {
            return type == ScopedPresetType::Patch ? "shambika-patch" : "shambika-sequence";
        }
        const char* scopedExtension (ScopedPresetType type)
        {
            return type == ScopedPresetType::Patch ? ".eurekapatch" : ".eurekaseq";
        }
        bool ownsParameter (ScopedPresetType type, const ambika::plugin::ParameterInfo& p)
        {
            return type == ScopedPresetType::Patch
                ? p.target == ambika::plugin::TARGET_PATCH
                : ambika_format::isSequenceField (p.target, p.address, false);
        }
        constexpr const char* kImportFormat = "shambika-ambika-import";
        using Kind = StorageObjectType;
        // Strictly classify a complete, unambiguous storage object. A single
        // addressed SysEx patch is not a multi. Incomplete multis are refused
        // for library import rather than silently inventing missing programs.
        bool classifyImport (const ambika_format::Bundle& b, Kind& kind)
        {
            using namespace ambika_format;
            if (b.find (kMulti, 0) != nullptr)
            {
                if (b.objects.size() != 1 + 2 * kNumParts) return false;
                for (int p = 1; p <= kNumParts; ++p)
                    if (! b.find (kPatch, p) || ! b.find (kPart, p)) return false;
                kind = Kind::Multi;
                return true;
            }
            if (b.objects.size() == 1 && b.objects[0].alias >= 0 && b.objects[0].alias <= kNumParts)
            {
                if (b.objects[0].type == kPatch) { kind = Kind::Patch; return true; }
                if (b.objects[0].type == kSequence) { kind = Kind::Sequence; return true; }
            }
            if (b.objects.size() == 2)
                for (int p = 0; p <= kNumParts; ++p)
                    if (b.find (kPatch, p) && b.find (kPart, p)) { kind = Kind::Program; return true; }
            return false;
        }
        const char* kindExtension (Kind kind)
        {
            switch (kind)
            {
                case Kind::Patch: return scopedExtension (ScopedPresetType::Patch);
                case Kind::Sequence: return scopedExtension (ScopedPresetType::Sequence);
                case Kind::Multi: return PresetManager::multiExtension;
                default: return PresetManager::fileExtension;
            }
        }
        // Parse the original bytes again before any parameter mutation.
        bool decodeImport (const juce::var& json, const juce::File& file, ambika_format::Bundle& bundle, Kind& kind)
        {
            if ((int) json.getProperty ("version", 0) != 1) return false;
            juce::MemoryOutputStream bytes;
            if (! juce::Base64::convertFromBase64 (bytes, json.getProperty ("sourceData", {}).toString())) return false;
            if (ambika_format::parse (bytes.getMemoryBlock(), file.getFileNameWithoutExtension(), bundle).failed()
                || ! classifyImport (bundle, kind) || ! file.hasFileExtension (kindExtension (kind))) return false;
            bundle.name = json.getProperty ("name", bundle.name).toString();
            bundle.yam = (bool) json.getProperty ("yamHardware", false);
            // Non-multi objects load onto the selected part, not a source alias.
            if (kind != Kind::Multi)
                for (auto& object : bundle.objects) object.alias = 0;
            return true;
        }
        constexpr int kFormatVersion = 1;
        const juce::Identifier kStateNode { "Presets" };
        const juce::Identifier kPartNode { "Part" };
        const juce::Identifier kMultiNode { "Multi" };

        // juce::JSON::parse recurses once per nested [ or {: a file of a few
        // hundred thousand brackets overflows the stack and takes the host
        // down (and scan() reads every file in the folder). Real presets nest
        // a handful of levels, so refuse anything deeper before parsing.
        juce::Result parseJsonGuarded (const juce::String& text, juce::var& out)
        {
            constexpr int kMaxDepth = 64;
            int depth = 0;
            bool inString = false, escaped = false;
            for (auto p = text.getCharPointer(); ! p.isEmpty(); ++p)
            {
                const auto c = *p;
                if (inString)
                {
                    if (escaped) escaped = false;
                    else if (c == '\\') escaped = true;
                    else if (c == '"') inString = false;
                }
                else if (c == '"') inString = true;
                else if (c == '[' || c == '{')
                {
                    if (++depth > kMaxDepth)
                        return juce::Result::fail ("JSON nested too deeply");
                }
                else if (c == ']' || c == '}') --depth;
            }
            return juce::JSON::parse (text, out);
        }

        juce::var parseJsonGuarded (const juce::String& text)
        {
            juce::var json;
            return parseJsonGuarded (text, json).wasOk() ? json : juce::var();
        }

        juce::var parseFile (const juce::File& file)
        {
            juce::var json;
            juce::String text;
            if (ambika_format::readTextFileCapped (file, text).failed()
                || parseJsonGuarded (text, json).failed())
                return {};
            const auto format = json.getProperty ("format", {}).toString();
            if (format != kFormat && format != kMultiFormat && format != kImportFormat
                && format != scopedFormat (ScopedPresetType::Patch) && format != scopedFormat (ScopedPresetType::Sequence))
                return {};
            return json;
        }

        // Native Eureka files may omit newer fields and contain obsolete IDs.
        // Keep that compatibility, but do not coerce broken known values or
        // incomplete six-part files into a different instrument.
        bool validNativeParameters (const juce::var& parameters)
        {
            if (parameters.getDynamicObject() == nullptr) return false;
            for (int i = 0; i < ambika::plugin::NumParameters(); ++i)
            {
                const auto& p = ambika::plugin::GetParameter (i);
                if (! parameters.hasProperty (p.id)) continue;
                const auto v = parameters.getProperty (p.id, {});
                if (! v.isInt() && ! v.isInt64()) return false;
            }
            return true;
        }

        bool validNativeObject (const juce::var& json, Kind kind)
        {
            if (json.hasProperty ("version"))
            {
                const auto version = json.getProperty ("version", {});
                if ((! version.isInt() && ! version.isInt64()) || (juce::int64) version != kFormatVersion)
                    return false;
            }
            if (kind == Kind::Program)
                return validNativeParameters (json.getProperty ("parameters", {}));
            if (kind == Kind::Multi)
            {
                const auto* parts = json.getProperty ("parts", {}).getArray();
                if (parts == nullptr || parts->size() != kNumParts) return false;
                for (const auto& part : *parts)
                    if (! validNativeParameters (part.getProperty ("parameters", {}))) return false;
                const auto multi = json.getProperty ("multi", {});
                const auto* object = multi.getDynamicObject();
                if (object == nullptr) return false;
                for (const auto& prop : object->getProperties())
                    if (! prop.value.isInt() && ! prop.value.isInt64() && ! prop.value.isBool()) return false;
            }
            return true;
        }

        juce::StringArray toStringArray (const juce::var& value)
        {
            juce::StringArray result;
            if (auto* array = value.getArray())
                for (const auto& item : *array)
                    if (item.toString().trim().isNotEmpty())
                        result.addIfNotAlreadyThere (item.toString().trim());
            return result;
        }

        juce::var toVar (const juce::StringArray& strings)
        {
            juce::Array<juce::var> array;
            for (const auto& s : strings)
                array.add (s);
            return array;
        }

        std::vector<int> defaultValues()
        {
            std::vector<int> values;
            for (int i = 0; i < ambika::plugin::NumParameters(); ++i)
                values.push_back (ambika::plugin::GetParameter (i).default_value);
            return values;
        }
    }

    const juce::StringArray& PresetManager::standardTags()
    {
        static const juce::StringArray tags { "Bass", "Lead", "Pad", "Keys", "Pluck", "Brass", "Strings",
                                              "Vocal", "Bell", "Drum", "FX", "Texture", "Mono", "Poly" };
        return tags;
    }

    // Documents/Shambika on every platform: easy to find, and writable from
    // sandboxed hosts that cannot write to ~/Library.
    juce::File& PresetManager::documentsFolder()
    {
        #if defined (AMBIKA_TEST_ISOLATED_PATHS)
        static juce::File folder = juce::File (AMBIKA_TEST_DATA_ROOT).getChildFile ("Documents");
       #else
        static juce::File folder = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory);
       #endif
        return folder;
    }

    juce::File PresetManager::userFolder() { return documentsFolder().getChildFile ("Shambika"); }
    juce::File PresetManager::legacyUserFolder() { return documentsFolder().getChildFile ("eureka"); }
    juce::File PresetManager::defaultDirectory() { return userFolder().getChildFile ("Presets"); }

    bool PresetManager::migrateLegacyFolder()
    {
        const auto from = legacyUserFolder(), to = userFolder();
        if (! from.isDirectory() || to.exists())
            return false;
        if (to.createDirectory().failed())
            return false;
        bool ok = true;
        for (const auto& entry : juce::RangedDirectoryIterator (from, false, "*",
                                                                juce::File::findFilesAndDirectories | juce::File::ignoreHiddenFiles))
        {
            const auto item = entry.getFile();
            auto name = item.getFileName();
            if (entry.isDirectory() && name.equalsIgnoreCase ("presets"))
                name = "Presets";
            else if (entry.isDirectory() && name.equalsIgnoreCase ("skin"))
                name = "Skin";
            const auto target = to.getChildFile (name);
            ok = (entry.isDirectory() ? item.copyDirectoryTo (target) : item.copyFileTo (target)) && ok;
        }
        return ok;
    }

    juce::String PresetManager::shortPath (const juce::File& folder, int maxChars)
    {
        const auto full = folder.getFullPathName();
        if (full.length() <= maxChars || maxChars < 8)
            return full;
        // Keep whole folder names from the end where possible.
        auto tail = full.getLastCharacters (maxChars - 3);
        const int sep = tail.indexOfChar (juce::File::getSeparatorChar());
        if (sep > 0)
            tail = tail.substring (sep);
        return "..." + tail;
    }

    juce::Result PresetManager::prepareDirectory() const
    {
        const auto root = getDirectory();
        if (root == defaultDirectory())
            migrateLegacyFolder();
        return root.createDirectory();
    }

    PresetManager::PresetManager (juce::AudioProcessorValueTreeState& s)
        : state (s), directory (defaultDirectory())
    {
        // No file system access here: hosts construct the plug-in while
        // scanning, and touching ~/Documents from a scanner process triggers a
        // macOS privacy check it cannot answer (Ableton then marks the plug-in
        // as failed). The folder is created when presets are first used.
        for (auto& c : current)
            c.snapshot = defaultValues();
    }

    void PresetManager::setDirectory (const juce::File& newDirectory)
    {
        const juce::ScopedLock guard (directoryLock);
        if (directory == newDirectory) return;
        directory = newDirectory;
        ++bankRevision;
    }

    void PresetManager::noteMidiBankMutation (const juce::File& file) const
    {
        const juce::ScopedLock guard (directoryLock);
        // Lexical path test only: never hold this lock over filesystem I/O.
        if (file.isAChildOf (directory.getChildFile ("MIDI Banks")))
            ++bankRevision;
    }

    juce::String PresetManager::sanitiseFileName (const juce::String& name)
    {
        // createLegalFileName keeps control characters and Windows device
        // names; both make the write fail (or hit the device) on Windows.
        juce::String printable;
        for (auto c : name)
            printable << (c < 32 || c == 127 ? juce::String (" ") : juce::String::charToString (c));
        auto legal = juce::File::createLegalFileName (printable.trim());
        if (legal.isEmpty())
            return "Untitled";
        // Windows reserves CON, PRN, AUX, NUL, COM0-9, LPT0-9 (also ¹²³), in
        // any case, before the first dot and ignoring trailing spaces or dots.
        const auto dot = legal.indexOfChar ('.');
        auto stem = dot < 0 ? legal : legal.substring (0, dot);
        stem = stem.trimCharactersAtEnd (" .").toUpperCase();
        const bool numbered = stem.length() == 4 && (stem.startsWith ("COM") || stem.startsWith ("LPT"))
                              && (juce::CharacterFunctions::isDigit (stem[3])
                                  || stem[3] == 0xb9 || stem[3] == 0xb2 || stem[3] == 0xb3);
        if (stem == "CON" || stem == "PRN" || stem == "AUX" || stem == "NUL" || numbered)
            legal = dot < 0 ? legal + "_" : legal.substring (0, dot) + "_" + legal.substring (dot);
        return legal;
    }

    juce::File PresetManager::fileForName (const juce::String& name) const
    {
        return getDirectory().getChildFile (sanitiseFileName (name) + fileExtension);
    }

    bool PresetManager::readInfo (const juce::File& file, PresetInfo& info)
    {
        const auto json = parseFile (file);
        if (json.isVoid())
            return false;
        info.file = file;
        info.name = json.getProperty ("name", file.getFileNameWithoutExtension()).toString();
        info.tags = toStringArray (json.getProperty ("tags", {}));
        info.author = json.getProperty ("author", {}).toString();
        info.comment = json.getProperty ("comment", {}).toString();
        info.modified = file.getLastModificationTime();
        const auto format = json.getProperty ("format", {}).toString();
        info.objectType = format == kMultiFormat ? Kind::Multi
                        : format == scopedFormat (ScopedPresetType::Patch) ? Kind::Patch
                        : format == scopedFormat (ScopedPresetType::Sequence) ? Kind::Sequence : Kind::Program;
        info.imported = format == kImportFormat;
        info.ambikaOrigin = info.imported || info.tags.contains ("Ambika", true)
            || file.getParentDirectory().getFileName().equalsIgnoreCase ("Imported");
        if (info.imported)
        {
            ambika_format::Bundle bundle;
            if (! decodeImport (json, file, bundle, info.objectType)) return false;
        }
        if (! info.imported && (! file.hasFileExtension (kindExtension (info.objectType))
            || ! validNativeObject (json, info.objectType))) return false;
        info.multi = info.objectType == Kind::Multi;
        info.partNames.clear();
        if (info.multi)
        {
            info.tags.addIfNotAlreadyThere ("Multi");
            if (format == kImportFormat)
                for (int p = 1; p <= kNumParts; ++p) info.partNames.add (info.name + " " + juce::String (p));
            else if (auto* parts = json.getProperty ("parts", {}).getArray())
                for (const auto& part : *parts)
                    info.partNames.add (part.getProperty ("name", "Init").toString());
        }
        return true;
    }

    juce::File PresetManager::multiFileForName (const juce::String& name) const
    {
        return multiDirectory().getChildFile (sanitiseFileName (name) + multiExtension);
    }

    std::vector<int> PresetManager::valuesFromJson (const juce::var& parameters)
    {
        auto values = defaultValues();
        for (int i = 0; i < ambika::plugin::NumParameters(); ++i)
        {
            const auto& info = ambika::plugin::GetParameter (i);
            if (parameters.hasProperty (info.id))
            {
                const auto v = (juce::int64) parameters.getProperty (info.id, info.default_value);
                values[(size_t) i] = (int) juce::jlimit<juce::int64> (info.min_value, info.max_value, v);
            }
        }
        return values;
    }

    juce::StringArray PresetManager::multiParameterIds()
    {
        juce::StringArray ids { kVoiceModeId, kUnisonId, kTempoId, kGrooveTemplateId, kGrooveAmountId, kClockReleaseId };
        for (int voice = 0; voice < kNumVoices; ++voice)
        {
            ids.add (voicePartId (voice));
            ids.add (voiceOutputId (voice));
            ids.add (voiceCardId (voice));
        }
        for (int part = 0; part < kNumParts; ++part)
        {
            ids.add (partKeyLowId (part));
            ids.add (partKeyHighId (part));
            ids.add (partChannelId (part));
        }
        ids.addArray (extrasHostIds());
        return ids;
    }

    std::vector<int> PresetManager::captureMultiSnapshot() const
    {
        std::vector<int> snapshot;
        for (int part = 0; part < kNumParts; ++part)
        {
            const auto values = captureValues (part);
            snapshot.insert (snapshot.end(), values.begin(), values.end());
        }
        for (const auto& id : multiParameterIds())
            if (auto* parameter = state.getParameter (id))
                snapshot.push_back (juce::roundToInt (parameter->convertFrom0to1 (parameter->getValue())));
        return snapshot;
    }

    bool PresetManager::isMultiModified() const
    {
        const juce::ScopedLock guard (infoLock);
        return ! currentMulti.snapshot.empty() && captureMultiSnapshot() != currentMulti.snapshot;
    }

    bool PresetManager::multiNeedsVersion() const
    {
        const juce::ScopedLock guard (infoLock);
        return currentMulti.snapshot.empty() || captureMultiSnapshot() != currentMulti.snapshot;
    }

    std::vector<PresetInfo> PresetManager::scan() const
    {
        // Called when the browser opens or the user steps through presets.
        const auto root = getDirectory();
        if (root == defaultDirectory()) migrateLegacyFolder();
        root.createDirectory();
        std::vector<PresetInfo> presets (factoryPresets());
        if (! root.isDirectory())
            return presets;
        for (const auto& entry : juce::RangedDirectoryIterator (root, true,
                                                                juce::String ("*") + fileExtension + ";*" + multiExtension
                                                                    + ";*.eurekapatch;*.eurekaseq",
                                                                juce::File::findFiles))
        {
            PresetInfo info;
            if (readInfo (entry.getFile(), info))
                presets.push_back (std::move (info));
        }
        std::sort (presets.begin(), presets.end(), [] (const PresetInfo& a, const PresetInfo& b)
                   { return a.name.compareNatural (b.name) < 0; });
        return presets;
    }

    std::vector<int> PresetManager::captureValues (int part) const
    {
        std::vector<int> values;
        for (int i = 0; i < ambika::plugin::NumParameters(); ++i)
        {
            const auto& info = ambika::plugin::GetParameter (i);
            auto* raw = state.getRawParameterValue (partParameterId (part, info));
            values.push_back (toEngineValue (info, raw->load()));
        }
        return values;
    }

    void PresetManager::applyValues (int part, const std::vector<int>& values, bool patchOnly)
    {
        for (int i = 0; i < ambika::plugin::NumParameters(); ++i)
        {
            const auto& info = ambika::plugin::GetParameter (i);
            if (values[(size_t)i] == INT_MIN || (patchOnly && info.target != ambika::plugin::TARGET_PATCH))
                continue;
            auto* parameter = state.getParameter (partParameterId (part, info));
            const int value = juce::jlimit<int> (info.min_value, info.max_value, values[(size_t) i]);
            const float denormalised = (float) (info.choices != nullptr ? value - info.min_value : value);
            const float normalised = parameter->convertTo0to1 (denormalised);
            if (! juce::exactlyEqual (parameter->getValue(), normalised))
            {
                parameter->beginChangeGesture();
                parameter->setValueNotifyingHost (normalised);
                parameter->endChangeGesture();
            }
        }
    }

    int PresetManager::rawChoice (const juce::String& id) const
    {
        const auto* raw = state.getRawParameterValue (id);
        return raw == nullptr ? 0 : juce::roundToInt (raw->load());
    }

    bool PresetManager::voiceOnPart (int voice, int part) const
    {
        return rawChoice (voicePartId (voice)) == part + 1;  // 0 is "off"
    }

    juce::var PresetManager::captureFilter (int part) const
    {
        juce::Array<juce::var> list;
        for (int voice = 0; voice < kNumVoices; ++voice)
        {
            if (! voiceOnPart (voice, part))
                continue;
            auto* entry = new juce::DynamicObject();
            entry->setProperty ("voice", voice + 1);
            entry->setProperty ("card", rawChoice (voiceCardId (voice)));
            list.add (juce::var (entry));
        }
        return list.isEmpty() ? juce::var() : juce::var (list);
    }

    void PresetManager::applyFilter (int part, const juce::var& filter)
    {
        if (! loadsPresetCards()) return;
        const auto rows = preparedFilterChoices (filter);
        if (rows.empty()) return;
        size_t k = 0;
        for (int voice = 0; voice < kNumVoices; ++voice)
        {
            if (! voiceOnPart (voice, part)) continue;
            const auto value = rows[k++ % rows.size()];
            if (auto* parameter = state.getParameter (voiceCardId (voice)); value >= 0.f && parameter
                && !juce::exactlyEqual (parameter->getValue(), value))
            {
                parameter->beginChangeGesture();
                parameter->setValueNotifyingHost (value);
                parameter->endChangeGesture();
            }
        }
    }

    std::array<std::array<int, 2>, kNumVoices> PresetManager::captureFilterSnapshot (int part) const
    {
        std::array<std::array<int, 2>, kNumVoices> snapshot {};
        for (int voice = 0; voice < kNumVoices; ++voice)
            snapshot[(size_t) voice] = { voiceOnPart (voice, part) ? 1 : 0, rawChoice (voiceCardId (voice)) };
        return snapshot;
    }

    bool PresetManager::filterChanged (int part) const
    {
        const auto now = captureFilterSnapshot (part);
        const auto& then = current[(size_t) part].filterSnapshot;
        for (int voice = 0; voice < kNumVoices; ++voice)
            if (now[(size_t) voice][0] == 1 && then[(size_t) voice][0] == 1 && now[(size_t) voice] != then[(size_t) voice])
                return true;
        return false;
    }

    void PresetManager::takeSnapshot (int part)
    {
        auto& c = current[(size_t) part];
        c.snapshot = captureValues (part);
        c.filterSnapshot = captureFilterSnapshot (part);
    }

    juce::File PresetManager::midiBankFile (int bank, int program) const
    {
        return midiBankFileAt (getDirectory(), bank, program);
    }

    juce::File PresetManager::midiBankFileAt (const juce::File& root, int bank, int program)
    {
        if (bank < 0 || bank >= 52 || program < 0 || program >= 128) return {};
        const bool multi = bank >= 26;
        const auto letter = juce::String::charToString ((juce::juce_wchar) ('A' + bank % 26));
        const auto slot = juce::String (program).paddedLeft ('0', 3);
        return root.getChildFile ("MIDI Banks").getChildFile (multi ? "Multis" : "Programs")
                        .getChildFile (letter).getChildFile (slot + (multi ? multiExtension : fileExtension));
    }

    juce::String PresetManager::midiSlotLabel (int bank, int program)
    {
        if (bank < 0 || bank >= 52 || program < 0 || program >= 128) return {};
        return juce::String (bank >= 26 ? "MULTI " : "PROGRAM ")
            + juce::String::charToString ((juce::juce_wchar) ('A' + bank % 26))
            + " " + juce::String (program).paddedLeft ('0', 3);
    }

    juce::String PresetManager::midiSlotLabelForFile (const juce::File& file) const
    {
        const auto stem = file.getFileNameWithoutExtension();
        const auto letter = file.getParentDirectory().getFileName();
        if (stem.length() != 3 || ! stem.containsOnly ("0123456789")
            || letter.length() != 1 || letter[0] < 'A' || letter[0] > 'Z') return {};
        const int bank = (int) letter[0] - 'A' + (file.hasFileExtension (multiExtension) ? 26 : 0);
        const int program = stem.getIntValue();
        return file == midiBankFile (bank, program) ? midiSlotLabel (bank, program) : juce::String();
    }

    juce::Result PresetManager::assignMidiSlot (const juce::File& source, int bank, int program, bool overwrite)
    {
        const auto slot = midiBankFile (bank, program);
        if (slot == juce::File()) return juce::Result::fail ("Invalid MIDI address.");
        const auto wanted = bank >= 26 ? Kind::Multi : Kind::Program;
        juce::MemoryBlock bytes;
        if (isFactory (source))
        {
            if (wanted != Kind::Program) return juce::Result::fail ("A PROGRAM cannot occupy a MULTI slot.");
            int size = 0;
            const char* data = nullptr;
            for (int i = 0; i < EurekaFactory::namedResourceListSize && data == nullptr; ++i)
                if (source.getFileName() == EurekaFactory::originalFilenames[i])
                    data = EurekaFactory::getNamedResource (EurekaFactory::namedResourceList[i], size);
            ambika_format::Bundle bundle;
            Kind kind;
            if (! data || ambika_format::parse (juce::MemoryBlock (data, (size_t) size),
                    source.getFileNameWithoutExtension(), bundle).failed()
                || ! classifyImport (bundle, kind) || kind != wanted)
                return juce::Result::fail ("Invalid ROM PROGRAM.");
            // Store the exact original payload, rather than materialising a
            // program by altering the current part. Stock provenance is explicit.
            auto* root = new juce::DynamicObject();
            root->setProperty ("format", kImportFormat);
            root->setProperty ("version", 1);
            root->setProperty ("name", bundle.name);
            root->setProperty ("tags", toVar ({ "Ambika", "Factory" }));
            root->setProperty ("author", "Mutable Instruments");
            root->setProperty ("comment", "Copied from ROM " + source.getFileName());
            root->setProperty ("sourceData", juce::Base64::toBase64 (data, (size_t) size));
            root->setProperty ("yamHardware", false);
            const auto json = juce::JSON::toString (juce::var (root), false);
            bytes.append (json.toRawUTF8(), json.getNumBytesAsUTF8());
        }
        else
        {
            // Validate exactly the bytes to be copied, not a separate read.
            if (ambika_format::readFileCapped (source, bytes).failed()) return juce::Result::fail ("Cannot read source.");
            juce::var json;
            if (parseJsonGuarded (bytes.toString(), json).failed())
                return juce::Result::fail ("Invalid source preset.");
            const auto format = json.getProperty ("format", {}).toString();
            if (format == kImportFormat)
            {
                ambika_format::Bundle bundle;
                Kind kind;
                if (! decodeImport (json, source, bundle, kind) || kind != wanted)
                    return juce::Result::fail ("Source type does not match MIDI bank.");
            }
            else if (! source.hasFileExtension (kindExtension (wanted))
                     || format != (wanted == Kind::Multi ? kMultiFormat : kFormat)
                     || ! validNativeObject (json, wanted))
                return juce::Result::fail ("Source type does not match MIDI bank.");
        }
        if (slot == source) return juce::Result::ok();
        if (slot.exists() && (! overwrite || ! slot.existsAsFile()))
            return juce::Result::fail ("MIDI slot is occupied.");
        if (const auto ready = prepareDirectory(); ready.failed()) return ready;
        if (const auto ready = slot.getParentDirectory().createDirectory(); ready.failed()) return ready;
        // replaceWithData uses a temporary file, so a failed write does not
        // truncate an occupied slot. Recheck after preparing the directory.
        if (slot.exists() && (! overwrite || ! slot.existsAsFile()))
            return juce::Result::fail ("MIDI slot is occupied.");
        if (! slot.replaceWithData (bytes.getData(), bytes.getSize()))
            return juce::Result::fail ("Could not write MIDI slot.");
        noteMidiBankMutation (slot);
        return juce::Result::ok();
    }

    juce::Result PresetManager::resolveMidiProgramFile (const juce::File& root, int bank, int program, juce::File& file) const
    {
        const auto slot = midiBankFileAt (root, bank, program);
        if (slot == juce::File()) return juce::Result::fail ("Unsupported MIDI bank or program");
        const bool multi = bank >= 26;
        file = slot;
        if (file.existsAsFile())
        {
            PresetInfo info;
            if (! readInfo (file, info) || info.objectType != (multi ? Kind::Multi : Kind::Program))
                return juce::Result::fail ("Invalid MIDI bank slot");
        }
        else if (bank == 0)
        {
            // Match original numbered resource names, not the browser order.
            const auto number = juce::String (program).paddedLeft ('0', 3) + ".PRO";
            for (const auto& info : factoryPresets())
                if (info.file.getFileName().equalsIgnoreCase (number))
                {
                    file = info.file;
                    break;
                }
        }
        if (! isFactory (file) && ! file.existsAsFile())
            return juce::Result::fail ("Empty MIDI bank slot");
        return juce::Result::ok();
    }

    juce::Result PresetManager::loadMidiProgram (int bank, int program, uint8_t partMask)
    {
        const auto root = getDirectory();
        if (midiBankFileAt (root, bank, program) == juce::File())
            return juce::Result::fail ("Unsupported MIDI bank or program");
        const bool multi = bank >= 26;
        if (!multi && !(partMask & 0x3f)) return juce::Result::ok();
        juce::File file;
        if (const auto resolved = resolveMidiProgramFile (root, bank, program, file); resolved.failed()) return resolved;
        if (multi) return load (0, file);
        for (int part = 0; part < kNumParts; ++part)
            if (partMask & (1 << part))
            {
                const auto result = load (part, file);
                if (result.failed()) return result;
            }
        return juce::Result::ok();
    }


    std::vector<int> PresetManager::nativeProgramValues (const juce::var& parameters)
    {
        auto values = valuesFromJson (parameters);
        for (int i = 0; i < ambika::plugin::NumParameters(); ++i)
        {
            const auto& p = ambika::plugin::GetParameter (i);
            if (ambika_format::isSequenceField (p.target, p.address, true) && ! parameters.hasProperty (p.id))
                values[(size_t) i] = INT_MIN;
        }
        return values;
    }

    std::vector<float> PresetManager::preparedFilterChoices (const juce::var& filter) const
    {
        std::vector<float> result;
        const auto* list = filter.getArray();
        if (list == nullptr || list->isEmpty()) return result;
        auto* parameter = state.getParameter (voiceCardId (0));
        // Retain the row position even if an old row only has retired fields.
        for (int i = 0; i < juce::jmin (kNumVoices, list->size()); ++i)
        {
            const auto& entry = list->getReference (i);
            float value = -1.f;
            if (parameter && entry.hasProperty("card"))
                value = parameter->convertTo0to1((float) juce::jlimit(0, parameter->getNumSteps()-1, (int) entry.getProperty("card",0)));
            result.push_back(value);
        }
        return result;
    }

    std::vector<std::pair<size_t, float>> PresetManager::nativeMultiGlobals (const juce::var& multi, bool loadCards) const
    {
        std::vector<std::pair<size_t, float>> result;
        const auto ids = multiParameterIds();
        const auto defaults = userExtrasDefaults();
        for (int i = 0; i < ids.size(); ++i)
        {
            const auto& id = ids[i];
            if (! loadCards && id.endsWith ("_card"))
                continue;  // the installed cards stay, as on the hardware
            if (auto* parameter = state.getParameter (id))
            {
                bool extra = false;
                float value = multi.hasProperty (id) ? parameter->convertTo0to1 ((float) multi.getProperty (id, 0))
                                    : id.endsWith ("_channel")    ? 0.0f
                                    : defaults.valueOf (id, extra) ? (extra ? 1.0f : 0.0f)
                                                                   : parameter->getDefaultValue();
                if (id == kMixOnlyHostId && ! multi.hasProperty (kMixOnlyRoutingVersionKey)
                    && (multi.hasProperty (kExtrasMasterId) || multi.hasProperty (kMixOnlyHostId))
                    && ! (bool) multi.getProperty (kExtrasMasterId, defaults.master))
                    value = 0.0f;  // old bypass forced MIX regardless of the saved OWN flag
                result.emplace_back ((size_t) i, value);
            }
        }
        return result;
    }

    std::vector<std::pair<size_t, float>> PresetManager::hardwareMultiGlobals (const ambika_format::Object& multi) const
    {
        std::vector<std::pair<size_t, float>> result;
        const auto ids = multiParameterIds();
        const auto add = [&](const juce::String& id, float raw)
        {
            const int i = ids.indexOf (id);
            if (auto* p = state.getParameter (id); i >= 0 && p)
                result.emplace_back ((size_t) i, p->convertTo0to1 (raw));
        };
        std::array<int, kNumVoices> owner {};
        for (int p = kNumParts - 1; p >= 0; --p)
        {
            const auto* mapping = multi.data.data() + p * 4;
            add (partKeyLowId (p), (float) juce::jlimit (0, 127, (int) mapping[1]));
            add (partKeyHighId (p), (float) juce::jlimit (0, 127, (int) mapping[2]));
            add (partChannelId (p), (float) juce::jlimit (0, 16, (int) mapping[0]));
            for (int v = 0; v < kNumVoices; ++v)
                if (mapping[3] & (1 << v)) owner[(size_t) v] = p + 1;
        }
        for (int v = 0; v < kNumVoices; ++v)
            add (voicePartId (v), (float) owner[(size_t) v]);
        add (kVoiceModeId, 0.f);
        add (kUnisonId, 1.f);
        if (multi.data.size() > 24 && multi.data[24] >= 40)
            add (kTempoId, (float) juce::jmin (240, (int) multi.data[24]));
        if (multi.data.size() > 27)
        {
            add (kGrooveTemplateId, (float) juce::jmin (5, (int) multi.data[25]));
            add (kGrooveAmountId, (float) juce::jmin (127, (int) multi.data[26]));
            add (kClockReleaseId, (float) juce::jmin (8, (int) multi.data[27]));
        }
        return result;
    }

    void PresetManager::applyPreparedGlobals (const std::vector<std::pair<size_t, float>>& values)
    {
        const auto ids = multiParameterIds();
        for (const auto& [index, value] : values)
            if (auto* p = state.getParameter (ids[(int) index]))
            {
                p->beginChangeGesture();
                p->setValueNotifyingHost (value);
                p->endChangeGesture();
            }
    }

    MidiParameterImage PresetManager::captureMidiParameterImage() const
    {
        MidiParameterImage image;
        for (int p = 0; p < kNumParts; ++p)
            image.parts[(size_t) p] = captureValues (p);
        for (const auto& id : multiParameterIds())
            image.globals.push_back (state.getParameter (id)->getValue());
        return image;
    }

    bool PresetManager::applyPreparedMidiSlot (const PreparedMidiSlot& slot, uint8_t partMask, MidiParameterImage& image, bool loadCards) noexcept
    {
        // multiParameterIds: 6 clock/allocation values, 3 choices per
        // physical voice (owner, output, card), then ranges
        // and extras. This layout is checked by preparation before use.
        constexpr size_t voiceBase = 6, voiceStride = 3;
        const auto count = (size_t) ambika::plugin::NumParameters();
        if (image.globals.size() < voiceBase + voiceStride * kNumVoices)
            return false;
        for (size_t p = 0; p < kNumParts; ++p)
            if (image.parts[p].size() != count
                || ((slot.multi || (partMask & (1u << p)))
                    && slot.parts[slot.multi ? p : 0].size() != count))
                return false;
        for (const auto& [index, value] : slot.globals)
            if (index >= image.globals.size() || ! std::isfinite (value) || value < 0.f || value > 1.f)
                return false;

        for (size_t p = 0; p < kNumParts; ++p)
        {
            if (! slot.multi && !(partMask & (1u << p))) continue;
            const auto& values = slot.parts[slot.multi ? p : 0];
            for (size_t k = 0; k < count; ++k)
                if (values[k] != INT_MIN) image.parts[p][k] = values[k];
            if (loadCards && ! slot.multi && ! slot.relativeFilters.empty())
            {
                size_t filter = 0;
                for (size_t v = 0; v < kNumVoices; ++v)
                {
                    const auto base = voiceBase + v * voiceStride;
                    if (juce::roundToInt (image.globals[base] * kNumParts) != (int) p + 1) continue;
                    const auto card = slot.relativeFilters[filter++ % slot.relativeFilters.size()];
                    if (card >= 0.f) image.globals[base + 2] = card;
                }
            }
        }
        for (const auto& [index, value] : slot.globals)
        {
            const bool card = index >= voiceBase && index < voiceBase + voiceStride * kNumVoices
                && (index - voiceBase) % voiceStride == 2;
            if (loadCards || ! card) image.globals[index] = value;
        }
        return true;
    }


    PreparedMidiSlotStatus PreparedMidiBank::status (int bank, int slot) const noexcept
    {
        if (bank < 0 || bank >= bankCount || slot < 0 || slot >= slotsPerBank)
            return PreparedMidiSlotStatus::Unsupported;
        return statuses[index(bank, slot)];
    }

    const PreparedMidiSlot* PreparedMidiBank::lookup (int bank, int slot) const noexcept
    {
        return status(bank, slot) == PreparedMidiSlotStatus::Ready
            ? entries[index(bank, slot)].get() : nullptr;
    }


    const PreparedMidiIdentity* PreparedMidiBank::identity(int address) const noexcept
    {
        return address >= 0 && (size_t)address < addressCount
            ? identities[(size_t)address].get() : nullptr;
    }

    MidiParameterImage PresetManager::reconcilePreparedMidiImage (const MidiParameterImage& image,
        const MidiParameterImage& observed, const juce::ValueTree& hostTree) const
    {
        auto reconciled = image;
        for (int p = 0; p < kNumParts; ++p)
            for (int k = 0; k < ambika::plugin::NumParameters(); ++k)
            {
                const auto& info = ambika::plugin::GetParameter (k);
                const auto id = partParameterId (p, info);
                const auto node = hostTree.getChildWithProperty ("id", id);
                if (! node.isValid())
                    continue;
                const int hostValue = toEngineValue (info, (float) node.getProperty ("value"));
                if (hostValue != observed.parts[(size_t) p][(size_t) k])
                    reconciled.parts[(size_t) p][(size_t) k] = hostValue;
            }
        const auto ids = multiParameterIds();
        for (int i = 0; i < ids.size(); ++i)
        {
            const auto node = hostTree.getChildWithProperty ("id", ids[i]);
            auto* parameter = state.getParameter (ids[i]);
            if (! node.isValid() || parameter == nullptr)
                continue;
            const float hostValue = parameter->convertTo0to1 ((float) node.getProperty ("value"));
            if (! juce::exactlyEqual (hostValue, observed.globals[(size_t) i]))
                reconciled.globals[(size_t) i] = hostValue;
        }
        return reconciled;
    }

    juce::Result PresetManager::commitPreparedMidiState (const PreparedMidiBank& bank,
        const MidiParameterImage& image, const MidiParameterImage& observed, const PreparedMidiCommit& commit)
    {
        for (int p = 0; p < kNumParts; ++p)
            if (commit.partAddresses[(size_t) p] >= 0 && ! bank.identity (commit.partAddresses[(size_t) p]))
                return juce::Result::fail ("Missing prepared part identity");
        if (commit.multiAddress >= 0 && ! bank.identity (commit.multiAddress))
            return juce::Result::fail ("Missing prepared multi identity");

        const auto hostTree = state.copyState();
        const auto reconciled = reconcilePreparedMidiImage (image, observed, hostTree);
        const auto ids = multiParameterIds();
        if (reconciled.globals.size() != (size_t) ids.size())
            return juce::Result::fail ("Invalid prepared global image");
        for (int p = 0; p < kNumParts; ++p)
            if (reconciled.parts[(size_t) p].size() != (size_t) ambika::plugin::NumParameters())
                return juce::Result::fail ("Invalid prepared part image");
        for (int p = 0; p < kNumParts; ++p)
            applyValues (p, reconciled.parts[(size_t) p]);
        for (int i = 0; i < ids.size(); ++i)
            if (auto* parameter = state.getParameter (ids[i]); parameter
                && ! juce::exactlyEqual (parameter->getValue(), reconciled.globals[(size_t) i]))
            {
                parameter->beginChangeGesture();
                parameter->setValueNotifyingHost (reconciled.globals[(size_t) i]);
                parameter->endChangeGesture();
            }

        const juce::ScopedLock infoGuard (infoLock);
        for (int p = 0; p < kNumParts; ++p)
        {
            const auto index = (size_t) p;
            const int address = commit.partAddresses[index];
            if (address < 0) continue;
            const auto* identity = bank.identity (address);
            const auto& info = address / PreparedMidiBank::slotsPerBank >= 26
                ? identity->parts[index] : identity->program;
            auto& c = current[index];
            c.name = info.name; c.file = info.file; c.tags = info.tags; c.author = info.author; c.comment = info.comment;
            c.snapshot = commit.partBaselines[index].values;
            c.filterSnapshot = commit.partBaselines[index].filters;
            scoped[index] = {};
        }
        if (commit.multiAddress >= 0)
        {
            const auto& info = bank.identity (commit.multiAddress)->multi;
            std::vector<int> baseline;
            for (const auto& part : commit.multiBaseline.parts)
                baseline.insert (baseline.end(), part.begin(), part.end());
            for (int i = 0; i < ids.size(); ++i)
                baseline.push_back (juce::roundToInt (state.getParameter (ids[i])->convertFrom0to1 (
                    commit.multiBaseline.globals[(size_t) i])));
            currentMulti = { info.name, info.file, info.tags, info.author, info.comment, std::move (baseline) };
        }
        return juce::Result::ok();
    }
    void PresetManager::writePreparedMidiState(juce::ValueTree& tree,const PreparedMidiBank& bank,
        const MidiParameterImage& image,const MidiParameterImage& observed,const PreparedMidiCommit& commit) const
    {
        // Serialize a copy, not the live APVTS or preset manager. The current
        // tree already contains the host's most recent ordinary parameter
        // values. Retain any later edits relative to the published observation.
        const auto reconciled = reconcilePreparedMidiImage (image, observed, tree);
        const auto ids=multiParameterIds();
        for(int p=0;p<kNumParts;++p)
            for(int k=0;k<ambika::plugin::NumParameters();++k)
            {
                const auto& info=ambika::plugin::GetParameter(k);
                const auto parameterId=partParameterId(p,info);
                auto node=tree.getChildWithProperty("id",parameterId);
                auto* parameter=state.getParameter(parameterId);
                if(!node.isValid() || parameter==nullptr) continue;
                const int now=toEngineValue(info,(float)node.getProperty("value"));
                if(now==observed.parts[(size_t)p][(size_t)k])
                {
                    const int value=reconciled.parts[(size_t)p][(size_t)k];
                    const float denormalised=(float)(info.choices!=nullptr?value-info.min_value:value);
                    const float normalised=parameter->convertTo0to1(denormalised);
                    const float changed=parameter->convertFrom0to1(normalised);
                    // Match JUCE APVTS ParameterAdapter cache semantics: if
                    // the snapped conversion is only approximately different,
                    // retain the existing denormalised cache representation.
                    const auto* raw=state.getRawParameterValue(parameterId);
                    const float previous=raw!=nullptr?raw->load():changed;
                    const float serialised=juce::approximatelyEqual(previous,changed)?previous:changed;
                    node.setProperty("value",serialised,nullptr);
                }
            }
        for(int i=0;i<ids.size();++i)
        {
            auto node=tree.getChildWithProperty("id",ids[i]);
            if(auto* param=state.getParameter(ids[i]); param && node.isValid())
            {
                const float now=param->convertTo0to1((float)node.getProperty("value"));
                if(juce::exactlyEqual(now,observed.globals[(size_t)i]))
                    node.setProperty("value",param->convertFrom0to1(reconciled.globals[(size_t)i]),nullptr);
            }
        }
        auto presets=tree.getChildWithName(kStateNode);
        const auto writeIdentity=[](juce::ValueTree& node,const PresetInfo& info)
        {
            node.setProperty("name",info.name,nullptr);
            node.setProperty("file",info.file.getFullPathName(),nullptr);
            node.setProperty("tags",info.tags.joinIntoString(","),nullptr);
            node.setProperty("author",info.author,nullptr);
            node.setProperty("comment",info.comment,nullptr);
        };
        for(int p=0;p<kNumParts;++p)
        {
            const int address=commit.partAddresses[(size_t)p];
            if(const auto* identity=bank.identity(address))
            {
                auto node=presets.getChildWithProperty("index",p);
                if(!node.isValid()) continue;
                const auto& info=address/PreparedMidiBank::slotsPerBank>=26
                    ?identity->parts[(size_t)p]:identity->program;
                writeIdentity(node,info);
                node.removeAllChildren(nullptr);
            }
        }
        if(const auto* identity=bank.identity(commit.multiAddress))
        {
            auto node=presets.getChildWithName(kMultiNode);
            if(!node.isValid())
            {
                node=juce::ValueTree(kMultiNode);
                presets.appendChild(node,nullptr);
            }
            writeIdentity(node,identity->multi);
            juce::Array<juce::var> baseline;
            for(const auto& part:commit.multiBaseline.parts)
                for(const auto value:part) baseline.add(value);
            for(int i=0;i<ids.size();++i)
                baseline.add(juce::roundToInt(state.getParameter(ids[i])->convertFrom0to1(
                    commit.multiBaseline.globals[(size_t)i])));
            node.setProperty("snapshotV1",juce::JSON::toString(juce::var(baseline),true),nullptr);
        }
    }

    std::unique_ptr<const PreparedMidiBank> PresetManager::prepareMidiBank() const
    {
        // Every slot belongs to the same selected library, even if the
        // editor changes folders concurrently with host preparation.
        auto result = std::make_unique<PreparedMidiBank>();
        juce::File root;
        {
            const juce::ScopedLock guard (directoryLock);
            root = directory;
            result->revision = bankRevision;
        }
        const auto add = [&](int bank, int slot)
        {
            const auto index = PreparedMidiBank::index(bank, slot);
            if (result->statuses[index] != PreparedMidiSlotStatus::Missing) return;
            PreparedMidiSlot payload;
            PreparedMidiIdentity identity;
            if (prepareMidiSlotAt(root, bank, slot, payload,&identity).wasOk())
            {
                result->entries[index] = std::make_unique<const PreparedMidiSlot>(std::move(payload));
                result->identities[index] = std::make_unique<const PreparedMidiIdentity>(std::move(identity));
                result->statuses[index] = PreparedMidiSlotStatus::Ready;
                ++result->ready;
            }
            else
            {
                result->statuses[index] = PreparedMidiSlotStatus::Invalid;
                ++result->invalid;
            }
        };
        // A000-A127 have embedded ROM fallback. Existing invalid files must
        // remain invalid (the normal loader does not silently use the ROM).
        for (int slot = 0; slot < PreparedMidiBank::slotsPerBank; ++slot)
            add(0, slot);
        // Only inspect exact numbered files in each other bank folder.
        // No library migration, directory creation or recursive scan.
        for (int bank = 1; bank < PreparedMidiBank::bankCount; ++bank)
        {
            const auto folder = midiBankFileAt(root, bank, 0).getParentDirectory();
            if (!folder.isDirectory()) continue;
            const auto pattern = juce::String("*") + (bank >= 26 ? multiExtension : fileExtension);
            for (const auto& entry : juce::RangedDirectoryIterator(folder, false, pattern, juce::File::findFiles))
            {
                const auto file = entry.getFile();
                const auto stem = file.getFileNameWithoutExtension();
                if (stem.length() != 3 || !stem.containsOnly("0123456789")) continue;
                const int slot = stem.getIntValue();
                if (slot >= PreparedMidiBank::slotsPerBank || file != midiBankFileAt(root, bank, slot)) continue;
                add(bank, slot);
            }
        }
        return result;
    }

    juce::Result PresetManager::prepareMidiSlot (int bank, int program, PreparedMidiSlot& out, PreparedMidiIdentity* identity) const
    {
        return prepareMidiSlotAt (getDirectory(), bank, program, out, identity);
    }

    juce::Result PresetManager::prepareMidiSlotAt (const juce::File& root, int bank, int program, PreparedMidiSlot& out, PreparedMidiIdentity* identity) const
    {
        out = {};
        if(identity) *identity={};
        juce::File file;
        if (const auto resolved = resolveMidiProgramFile (root, bank, program, file); resolved.failed()) return resolved;
        PreparedMidiSlot prepared;
        prepared.multi = bank >= 26;
        // Keep the numeric voice layout contract explicit; fail preparation
        // if the parameter table changes, rather than misrouting voices.
        const auto ids = multiParameterIds();
        for (int v = 0; v < kNumVoices; ++v)
        {
            const int i = 6 + 3 * v;
            if (ids[i] != voicePartId(v) || ids[i+1] != voiceOutputId(v)
                || ids[i+2] != voiceCardId(v))
                return juce::Result::fail ("MIDI voice layout changed");
        }
        using namespace ambika_format;
        Bundle bundle;
        Kind kind;
        juce::var sourceJson;
        const bool factory=isFactory(file);
        auto infoFromJson = [&](const juce::var& entry, const juce::File& path, const juce::String& fallback)
        {
            PresetInfo info;
            info.name=entry.getProperty("name",fallback).toString();
            info.file=path;
            info.tags=toStringArray(entry.getProperty("tags",{}));
            info.author=entry.getProperty("author",{}).toString();
            info.comment=entry.getProperty("comment",{}).toString();
            return info;
        };
        if (factory)
        {
            int size = 0;
            const char* bytes = nullptr;
            for (int i = 0; i < EurekaFactory::namedResourceListSize && !bytes; ++i)
                if (file.getFileName() == EurekaFactory::originalFilenames[i])
                    bytes = EurekaFactory::getNamedResource (EurekaFactory::namedResourceList[i], size);
            if (!bytes || parse (juce::MemoryBlock (bytes, (size_t)size), file.getFileNameWithoutExtension(), bundle).failed()
                || !classifyImport (bundle, kind) || kind != Kind::Program)
                return juce::Result::fail ("Invalid ROM MIDI program");
        }
        else
        {
            const auto json = parseFile (file);
            sourceJson = json;
            const auto format = json.getProperty ("format", {}).toString();
            if (format == kImportFormat)
            {
                if (!decodeImport (json, file, bundle, kind)
                    || kind != (prepared.multi ? Kind::Multi : Kind::Program))
                    return juce::Result::fail ("Invalid imported MIDI slot");
            }
            else
            {
                if (format != (prepared.multi ? kMultiFormat : kFormat)
                    || !validNativeObject (json, prepared.multi ? Kind::Multi : Kind::Program))
                    return juce::Result::fail ("Invalid native MIDI slot");
                if (prepared.multi)
                {
                    const auto* parts = json.getProperty ("parts", {}).getArray();
                    for (int p = 0; p < kNumParts; ++p)
                        prepared.parts[(size_t)p] = valuesFromJson (parts->getReference(p).getProperty("parameters", {}));
                    prepared.globals = nativeMultiGlobals (json.getProperty ("multi", {}), true);
                    if (identity)
                    {
                        identity->multi=infoFromJson(json,file,file.getFileNameWithoutExtension());
                        identity->multi.tags.removeString("Multi",true);
                        for (int p=0;p<kNumParts;++p)
                        {
                            const auto& entry=parts->getReference(p);
                            identity->parts[(size_t)p]=infoFromJson(entry,storedFile(entry.getProperty("file",{}).toString()),"Init");
                        }
                    }
                }
                else
                {
                    prepared.parts[0] = nativeProgramValues (json.getProperty ("parameters", {}));
                    prepared.relativeFilters = preparedFilterChoices (json.getProperty ("filter", {}));
                    if (identity)
                        identity->program=infoFromJson(json,file,file.getFileNameWithoutExtension());
                }
                out = std::move (prepared);
                return juce::Result::ok();
            }
        }
        if (prepared.multi)
        {
            for (int p = 0; p < kNumParts; ++p)
                prepared.parts[(size_t)p] = toEngineValues (bundle.find (kPatch, p+1)->data.data(),
                                                            bundle.find (kPart, p+1)->data.data(), bundle.yam);
            prepared.globals = hardwareMultiGlobals (*bundle.find(kMulti, 0));
            if (identity)
            {
                identity->multi=infoFromJson(sourceJson,file,bundle.name);
                identity->multi.name=bundle.name;
                for (int p=0;p<kNumParts;++p)
                {
                    auto& info=identity->parts[(size_t)p];
                    info.name=bundle.name+" "+juce::String(p+1);
                    info.tags={"Ambika"};
                }
            }
        }
        else
        {
            // Classification proved a complete PROGRAM. Match the legacy
            // loader's preference for alias 0, otherwise first of each type.
            const Object* patch = bundle.find (kPatch, 0);
            const Object* settings = bundle.find (kPart, 0);
            for (const auto& object : bundle.objects)
            {
                if (!patch && object.type == kPatch) patch = &object;
                if (!settings && object.type == kPart) settings = &object;
            }
            if (!patch || !settings) return juce::Result::fail ("Incomplete MIDI program");
            prepared.parts[0] = toEngineValues (patch->data.data(), settings->data.data(), bundle.yam);
            if (identity)
            {
                if (factory)
                {
                    identity->program.name=bundle.name;
                    identity->program.file=file;
                    identity->program.tags={"Factory"};
                    identity->program.author="Mutable Instruments";
                }
                else
                {
                    identity->program=infoFromJson(sourceJson,file,bundle.name);
                    identity->program.name=bundle.name;
                }
            }
        }
        out = std::move (prepared);
        return juce::Result::ok();
    }

    juce::Result PresetManager::load (int part, const juce::File& file, bool yamHardware)
    {
        if (part < 0 || part >= kNumParts) return juce::Result::fail ("Invalid part.");
        if (! isFactory (file) && (isEurekaPreset (file) || isEurekaMulti (file)
            || file.hasFileExtension (".eurekapatch;.eurekaseq")))
        {
            const auto json = parseFile (file);
            if (json.getProperty ("format", {}).toString() == kImportFormat)
            {
                ambika_format::Bundle bundle;
                Kind kind;
                if (! decodeImport (json, file, bundle, kind)) return juce::Result::fail ("Invalid imported object.");
                const auto result = loadAmbika (part, bundle, file);
                if (result.wasOk() && (kind == Kind::Program || kind == Kind::Multi))
                {
                    const juce::ScopedLock guard (infoLock);
                    const auto tags = toStringArray (json.getProperty ("tags", {}));
                    const auto author = json.getProperty ("author", {}).toString();
                    const auto comment = json.getProperty ("comment", {}).toString();
                    if (kind == Kind::Multi)
                    {
                        // loadAmbika has already captured the actual loaded multi.
                        currentMulti.name = bundle.name;
                        currentMulti.file = file;
                        currentMulti.tags = tags;
                        currentMulti.author = author;
                        currentMulti.comment = comment;
                    }
                    else
                    {
                        auto& c = current[(size_t) part];
                        c.file = file; c.tags = tags; c.author = author; c.comment = comment;
                    }
                }
                else if (result.wasOk())
                {
                    PresetInfo info;
                    if (readInfo (file, info))
                        rememberScoped (part, kind == Kind::Patch ? ScopedPresetType::Patch : ScopedPresetType::Sequence, info);
                }
                return result;
            }
        }
        if (file.hasFileExtension (scopedExtension (ScopedPresetType::Patch)))
            return loadScoped (part, ScopedPresetType::Patch, file);
        if (file.hasFileExtension (scopedExtension (ScopedPresetType::Sequence)))
            return loadScoped (part, ScopedPresetType::Sequence, file);
        if (isEurekaMulti (file))
            return loadMulti (file);
        if (isFactory (file) || ! isEurekaPreset (file))
        {
            ambika_format::Bundle bundle;
            juce::Result parsed = juce::Result::ok();
            if (isFactory (file))
            {
                int size = 0;
                const char* bytes = nullptr;
                for (int i = 0; i < EurekaFactory::namedResourceListSize && bytes == nullptr; ++i)
                    if (file.getFileName() == EurekaFactory::originalFilenames[i])
                        bytes = EurekaFactory::getNamedResource (EurekaFactory::namedResourceList[i], size);
                if (bytes == nullptr)
                    return juce::Result::fail ("Unknown factory program " + file.getFileName());
                parsed = ambika_format::parse (juce::MemoryBlock (bytes, (size_t) size), file.getFileNameWithoutExtension(), bundle);
            }
            else
            {
                parsed = ambika_format::parseFile (file, bundle);
                bundle.yam = yamHardware;
            }
            if (parsed.failed())
                return juce::Result::fail ("\"" + file.getFileName() + "\": " + parsed.getErrorMessage());
            Kind kind;
            if (! classifyImport (bundle, kind))
                return juce::Result::fail ("Incomplete or ambiguous Ambika storage object.");
            if (kind != Kind::Multi)
                for (auto& object : bundle.objects) object.alias = 0;
            return loadAmbika (part, bundle, file);
        }
        const auto json = parseFile (file);
        if (json.isVoid() || json.getProperty ("format", {}).toString() != kFormat)
            return juce::Result::fail ("\"" + file.getFileName() + "\" is not a Shambika preset.");

        if (! validNativeObject (json, Kind::Program))
            return juce::Result::fail ("Invalid PROGRAM parameters or version.");
        // A preset saved before the arpeggiator and sequences were stored
        // leaves the part's ones as they are.
        const auto parameters = json.getProperty ("parameters", {});
        applyValues (part, nativeProgramValues (parameters));
        // The filter hardware of the voices on the part. Presets without it
        // (older ones, Ambika imports) leave the cards as they are.
        applyFilter (part, json.getProperty ("filter", {}));

        const juce::ScopedLock infoGuard (infoLock);
        auto& c = current[(size_t) part];
        PresetInfo info;
        readInfo (file, info);
        c.name = info.name;
        c.file = file;
        c.tags = info.tags;
        c.author = info.author;
        c.comment = info.comment;
        scoped[(size_t) part] = {};
        takeSnapshot (part);
        return juce::Result::ok();
    }

    std::vector<int> PresetManager::captureScoped (int part, ScopedPresetType type) const
    {
        const auto values = captureValues (part);
        std::vector<int> result;
        for (int i = 0; i < ambika::plugin::NumParameters(); ++i)
            if (ownsParameter (type, ambika::plugin::GetParameter (i)))
                result.push_back (values[(size_t) i]);
        return result;
    }

    void PresetManager::rememberScoped (int part, ScopedPresetType type, const PresetInfo& info)
    {
        const juce::ScopedLock lock (infoLock);
        scoped[(size_t) part][scopedIndex (type)] = { info, captureScoped (part, type) };
    }

    PresetInfo PresetManager::scopedInfo (int part, ScopedPresetType type) const
    {
        const juce::ScopedLock lock (infoLock);
        if (part < 0 || part >= kNumParts) return {};
        return scoped[(size_t) part][scopedIndex (type)].info;
    }

    bool PresetManager::isScopedModified (int part, ScopedPresetType type) const
    {
        const juce::ScopedLock lock (infoLock);
        if (part < 0 || part >= kNumParts) return false;
        const auto& snapshot = scoped[(size_t) part][scopedIndex (type)].snapshot;
        return ! snapshot.empty() && captureScoped (part, type) != snapshot;
    }

    juce::Result PresetManager::overwriteProgram (int part)
    {
        if (part < 0 || part >= kNumParts) return juce::Result::fail ("Invalid part.");
        const juce::ScopedLock lock (infoLock);
        const auto c = current[(size_t) part];
        if (! c.file.existsAsFile() || isFactory (c.file)
            || parseFile (c.file).getProperty ("format", {}).toString() != kFormat)
            return juce::Result::fail ("No writable native program. Use Save As.");
        return saveProgramTo (part, c.file, c.name, c.tags, c.author, c.comment, true);
    }

    juce::Result PresetManager::overwriteMulti()
    {
        const juce::ScopedLock lock (infoLock);
        const auto c = currentMulti;
        if (! c.file.existsAsFile() || isFactory (c.file)
            || parseFile (c.file).getProperty ("format", {}).toString() != kMultiFormat)
            return juce::Result::fail ("No writable native multi. Use Save As.");
        return saveMultiTo (c.file, c.name, c.tags, c.author, c.comment, true);
    }

    juce::Result PresetManager::overwriteScoped (int part, ScopedPresetType type)
    {
        if (part < 0 || part >= kNumParts) return juce::Result::fail ("Invalid part.");
        const juce::ScopedLock lock (infoLock);
        const auto c = scoped[(size_t) part][scopedIndex (type)].info;
        if (! c.file.existsAsFile() || isFactory (c.file)
            || parseFile (c.file).getProperty ("format", {}).toString() != scopedFormat (type))
            return juce::Result::fail ("No writable native scoped preset. Use Save As.");
        return saveScopedTo (part, type, c.file, c.name, c.tags, c.author, true);
    }

    juce::Result PresetManager::save (int part, const juce::String& name, const juce::StringArray& tags,
                                      const juce::String& author, const juce::String& comment, bool overwrite)
    {
        return saveProgramTo (part, fileForName (name), name, tags, author, comment, overwrite);
    }

    juce::Result PresetManager::saveProgramTo (int part, const juce::File& file, const juce::String& name,
                                               const juce::StringArray& tags, const juce::String& author,
                                               const juce::String& comment, bool overwrite)
    {
        if (part < 0 || part >= kNumParts || name.trim().isEmpty())
            return juce::Result::fail ("Invalid part or preset name.");
        if (file.existsAsFile() && parseFile (file).getProperty ("format", {}).toString() == kImportFormat)
            return juce::Result::fail ("Imported hardware data is protected. Use another name.");
        if (file.existsAsFile() && ! overwrite)
            return juce::Result::fail ("A preset called \"" + name.trim() + "\" already exists.");
        if (const auto created = prepareDirectory(); created.failed())
            return juce::Result::fail ("Could not create the preset folder " + getDirectory().getFullPathName()
                                       + ": " + created.getErrorMessage());

        const auto values = captureValues (part);
        if (const auto written = writePresetFile (file, name, tags, author, comment, values, captureFilter (part));
            written.failed())
            return written;
        noteMidiBankMutation (file);

        const juce::ScopedLock infoGuard (infoLock);
        auto& c = current[(size_t) part];
        c.name = name.trim();
        c.file = file;
        c.tags = tags;
        c.author = author.trim();
        c.comment = comment.trim();
        c.snapshot = values;
        c.filterSnapshot = captureFilterSnapshot (part);
        return juce::Result::ok();
    }

    juce::File PresetManager::scopedFileForName (ScopedPresetType type, const juce::String& name) const
    {
        return getDirectory().getChildFile (type == ScopedPresetType::Patch ? "Patches" : "Sequences")
                        .getChildFile (sanitiseFileName (name) + scopedExtension (type));
    }

    juce::Result PresetManager::saveScoped (int part, ScopedPresetType type, const juce::String& name,
                                             const juce::StringArray& tags, const juce::String& author, bool overwrite)
    {
        return saveScopedTo (part, type, scopedFileForName (type, name), name, tags, author, overwrite);
    }

    juce::Result PresetManager::saveScopedTo (int part, ScopedPresetType type, const juce::File& file,
                                              const juce::String& name, const juce::StringArray& tags,
                                              const juce::String& author, bool overwrite)
    {
        if (part < 0 || part >= kNumParts || name.trim().isEmpty())
            return juce::Result::fail ("Invalid part or preset name.");
        if (file.existsAsFile() && parseFile (file).getProperty ("format", {}).toString() == kImportFormat)
            return juce::Result::fail ("Imported hardware data is protected. Use another name.");
        if (file.exists() && ! overwrite)
            return juce::Result::fail ("A preset with this name already exists.");
        if (const auto result = prepareDirectory(); result.failed())
            return result;
        if (const auto result = file.getParentDirectory().createDirectory(); result.failed())
            return result;

        const auto values = captureValues (part);
        auto* parameters = new juce::DynamicObject();
        for (int i = 0; i < ambika::plugin::NumParameters(); ++i)
        {
            const auto& p = ambika::plugin::GetParameter (i);
            if (ownsParameter (type, p))
                parameters->setProperty (p.id, values[(size_t) i]);
        }
        auto* root = new juce::DynamicObject();
        root->setProperty ("format", scopedFormat (type));
        root->setProperty ("version", 1);
        root->setProperty ("name", name.trim());
        root->setProperty ("tags", toVar (tags));
        root->setProperty ("author", author.trim());
        root->setProperty ("parameters", juce::var (parameters));
        if (! file.replaceWithText (juce::JSON::toString (juce::var (root), false)))
            return juce::Result::fail ("Could not write " + file.getFullPathName());
        PresetInfo info;
        readInfo (file, info);
        rememberScoped (part, type, info);
        return juce::Result::ok();
    }

    juce::Result PresetManager::loadScoped (int part, ScopedPresetType type, const juce::File& file)
    {
        if (part < 0 || part >= kNumParts)
            return juce::Result::fail ("Invalid part.");
        juce::var json;
        juce::String text;
        if (ambika_format::readTextFileCapped (file, text).failed()
            || parseJsonGuarded (text, json).failed()
            || json.getProperty ("format", {}).toString() != scopedFormat (type)
            || (int) json.getProperty ("version", 0) != 1)
            return juce::Result::fail ("Invalid scoped preset format.");
        const auto parameters = json.getProperty ("parameters", {});
        const auto* object = parameters.getDynamicObject();
        if (object == nullptr)
            return juce::Result::fail ("Missing parameters.");
        // Validate the entire object before touching any host parameter.
        auto values = captureValues (part);
        int count = 0;
        for (int i = 0; i < ambika::plugin::NumParameters(); ++i)
        {
            const auto& p = ambika::plugin::GetParameter (i);
            if (! ownsParameter (type, p))
                continue;
            ++count;
            auto v = parameters.getProperty (p.id, {});
            if (v.isVoid() && (juce::String (p.id) == "yam_filter_velocity" || juce::String (p.id) == "yam_filter_tracking"))
            {
                --count;
                v = 0;
            }
            if (! v.isInt() && ! v.isInt64())
                return juce::Result::fail ("Missing or invalid parameter: " + juce::String (p.id));
            const auto value = static_cast<juce::int64> (v);
            if (value < p.min_value || value > p.max_value)
                return juce::Result::fail ("Out-of-range parameter: " + juce::String (p.id));
            values[(size_t) i] = (int) value;
        }
        if (object->getProperties().size() != count)
            return juce::Result::fail ("Unexpected parameter outside preset scope.");
        for (int i = 0; i < ambika::plugin::NumParameters(); ++i)
        {
            const auto& p = ambika::plugin::GetParameter (i);
            if (ownsParameter (type, p))
                setParameter (partParameterId (part, p),
                              (float) (p.choices != nullptr ? values[(size_t) i] - p.min_value : values[(size_t) i]));
        }
        PresetInfo info;
        readInfo (file, info);
        rememberScoped (part, type, info);
        return juce::Result::ok();
    }

    void PresetManager::initialise (int part)
    {
        const auto values = defaultValues();
        applyValues (part, values);
        const juce::ScopedLock infoGuard (infoLock);
        current[(size_t) part] = Current();
        scoped[(size_t) part] = {};
        takeSnapshot (part);
    }

    void PresetManager::fitDefaultCards()
    {
        if (! defaultCard)
            return;
        const int stored = defaultCard();
        for (int voice = 0; voice < kNumVoices; ++voice)
            if (auto* parameter = state.getParameter (voiceCardId (voice)))
            {
                const float value = parameter->convertTo0to1 ((float) juce::jlimit (0, juce::jmax (0, parameter->getNumSteps() - 1), stored));
                if (juce::exactlyEqual (parameter->getValue(), value))
                    continue;
                parameter->beginChangeGesture();
                parameter->setValueNotifyingHost (value);
                parameter->endChangeGesture();
            }
    }

    void PresetManager::initialiseAll()
    {
        for (int part = 0; part < kNumParts; ++part)
            initialise (part);

        {
            const juce::ScopedLock infoGuard (infoLock);
            currentMulti = CurrentMulti();
        }
        // Everything a multi or the voice routing sets, plus output gain
        // and each voice's output. Every voice gets the per-user default
        // card (OPTIONS > CARDS), as a freshly fitted unit.
        juce::StringArray routing { kVoiceModeId, kUnisonId, kTempoId, kGrooveTemplateId, kGrooveAmountId, kClockReleaseId, kOutputGainId };
        for (int voice = 0; voice < kNumVoices; ++voice)
        {
            routing.add (voicePartId (voice));
            routing.add (voiceOutputId (voice));
        }
        for (int part = 0; part < kNumParts; ++part)
        {
            routing.add (partKeyLowId (part));
            routing.add (partKeyHighId (part));
        }
        for (const auto& id : routing)
        {
            if (auto* parameter = state.getParameter (id))
            {
                parameter->beginChangeGesture();
                parameter->setValueNotifyingHost (parameter->getDefaultValue());
                parameter->endChangeGesture();
            }
        }
        const auto defaults = userExtrasDefaults();
        for (const auto& id : extrasHostIds())
        {
            bool on = false;
            if (id == kAllVoicesOnPart1Id || ! defaults.valueOf (id, on))
                continue;
            if (auto* parameter = state.getParameter (id))
            {
                parameter->beginChangeGesture();
                parameter->setValueNotifyingHost (on ? 1.0f : 0.0f);
                parameter->endChangeGesture();
            }
        }
        fitDefaultCards();
        applyLayout (initLayoutAllOnPart1());

        // The new filter cards and voice routing are part of the Init sound,
        // not user edits. Take the baseline after the entire operation.
        const juce::ScopedLock infoGuard (infoLock);
        for (int part = 0; part < kNumParts; ++part)
            takeSnapshot (part);
    }

    bool PresetManager::initLayoutAllOnPart1() const
    {
        const auto on = [this] (const juce::String& id)
        {
            const auto* raw = state.getRawParameterValue (id);
            return raw != nullptr && raw->load() >= 0.5f;
        };
        return on (kAllVoicesOnPart1Id) && on (kExtrasMasterId) && on (additionHostId (AdditionId::VoiceRouting));
    }

    void PresetManager::applyLayout (bool allOnPart1)
    {
        auto set = [this] (const juce::String& id, int value)
        {
            if (auto* parameter = state.getParameter (id))
            {
                parameter->beginChangeGesture();
                parameter->setValueNotifyingHost (value < 0 ? parameter->getDefaultValue()
                                                            : parameter->convertTo0to1 ((float) value));
                parameter->endChangeGesture();
            }
        };
        for (int voice = 0; voice < kNumVoices; ++voice)
            set (voicePartId (voice), allOnPart1 ? 1 : -1);
        for (int part = 0; part < kNumParts; ++part)
            set (partChannelId (part), allOnPart1 ? 0 : -1);
    }

    juce::Result PresetManager::writePresetFile (const juce::File& file, const juce::String& name,
                                                 const juce::StringArray& tags, const juce::String& author,
                                                 const juce::String& comment, const std::vector<int>& values,
                                                 const juce::var& filter) const
    {
        auto* parameters = new juce::DynamicObject();
        for (int i = 0; i < ambika::plugin::NumParameters(); ++i)
            parameters->setProperty (ambika::plugin::GetParameter (i).id, values[(size_t) i]);

        auto* root = new juce::DynamicObject();
        root->setProperty ("format", kFormat);
        root->setProperty ("version", kFormatVersion);
        root->setProperty ("name", name.trim());
        root->setProperty ("tags", toVar (tags));
        root->setProperty ("author", author.trim());
        root->setProperty ("comment", comment.trim());
        root->setProperty ("parameters", juce::var (parameters));
        if (filter.isArray())
            root->setProperty ("filter", filter);

        if (! file.replaceWithText (juce::JSON::toString (juce::var (root), false)))
            return juce::Result::fail ("Could not write " + file.getFullPathName()
                                       + (file.getParentDirectory().hasWriteAccess()
                                              ? juce::String()
                                              : juce::String (" (no write permission for this folder)")));
        return juce::Result::ok();
    }

    //==============================================================================
    namespace
    {
        // Virtual folder of the factory programs (never read from disk).
        const juce::String kFactoryFolder { "/eureka-factory/" };

        // Separators as '/', without a Windows drive ("C:"), so a path
        // saved on one system is recognised on the other.
        juce::String portablePath (const juce::String& path)
        {
            auto p = path.replaceCharacter ('\\', '/');
            if (p.length() >= 2 && p[1] == ':')
                p = p.substring (2);
            return p;
        }

        juce::File factoryFile (const juce::String& fileName)
        {
           #if JUCE_WINDOWS
            return juce::File ("C:\\eureka-factory\\" + fileName);
           #else
            return juce::File (kFactoryFolder + fileName);
           #endif
        }

        // A preset path as saved in a project or multi.
        juce::File storedFile (const juce::String& path)
        {
            if (portablePath (path).startsWith (kFactoryFolder))
                return factoryFile (path.fromLastOccurrenceOf ("/", false, false)
                                        .fromLastOccurrenceOf ("\\", false, false));
            return juce::File::isAbsolutePath (path) ? juce::File (path) : juce::File();
        }
    }

    bool PresetManager::isFactory (const juce::File& file)
    {
        // On Windows juce::File makes "/eureka-factory/x" into "C:\eureka-factory\x":
        // compare with the drive letter removed and forward slashes.
        return portablePath (file.getFullPathName()).startsWith (kFactoryFolder);
    }

    bool PresetManager::isEurekaPreset (const juce::File& file)
    {
        return file.hasFileExtension (fileExtension);
    }

    bool PresetManager::isEurekaMulti (const juce::File& file)
    {
        return file.hasFileExtension (multiExtension);
    }

    juce::Result PresetManager::saveMulti (const juce::String& name, const juce::StringArray& tags,
                                           const juce::String& author, const juce::String& comment, bool overwrite)
    {
        return saveMultiTo (multiFileForName (name), name, tags, author, comment, overwrite);
    }

    juce::Result PresetManager::saveMultiTo (const juce::File& file, const juce::String& name,
                                            const juce::StringArray& tags, const juce::String& author,
                                            const juce::String& comment, bool overwrite)
    {
        if (name.trim().isEmpty())
            return juce::Result::fail ("Please give the multi a name.");
        if (file.existsAsFile() && parseFile (file).getProperty ("format", {}).toString() == kImportFormat)
            return juce::Result::fail ("Imported hardware data is protected. Use another name.");
        if (file.existsAsFile() && ! overwrite)
            return juce::Result::fail ("A multi called \"" + name.trim() + "\" already exists.");
        if (const auto prepared = prepareDirectory(); prepared.failed())
            return juce::Result::fail ("Could not create the preset folder " + getDirectory().getFullPathName()
                                       + ": " + prepared.getErrorMessage());
        if (const auto created = file.getParentDirectory().createDirectory(); created.failed())
            return juce::Result::fail ("Could not create the multi folder " + file.getParentDirectory().getFullPathName()
                                       + ": " + created.getErrorMessage());

        juce::Array<juce::var> parts;
        std::vector<int> savedSnapshot;
        // current[] is shared with the load and save paths: read it under the
        // same lock they take, and release it before the file write below.
        std::optional<juce::ScopedLock> partsGuard;
        partsGuard.emplace (infoLock);
        for (int part = 0; part < kNumParts; ++part)
        {
            const auto& c = current[(size_t) part];
            const auto values = captureValues (part);
            savedSnapshot.insert (savedSnapshot.end(), values.begin(), values.end());
            auto* parameters = new juce::DynamicObject();
            for (int i = 0; i < ambika::plugin::NumParameters(); ++i)
                parameters->setProperty (ambika::plugin::GetParameter (i).id, values[(size_t) i]);
            // A part changed since its preset was loaded is the multi's own
            // sound: it keeps the name but no longer points at that preset.
            const bool modified = values != c.snapshot || filterChanged (part);
            auto* entry = new juce::DynamicObject();
            entry->setProperty ("name", c.name);
            entry->setProperty ("file", modified ? juce::String() : c.file.getFullPathName());
            entry->setProperty ("tags", toVar (c.tags));
            entry->setProperty ("author", c.author);
            entry->setProperty ("comment", c.comment);
            entry->setProperty ("parameters", juce::var (parameters));
            parts.add (juce::var (entry));
        }
        partsGuard.reset();
        auto* multi = new juce::DynamicObject();
        multi->setProperty (kMixOnlyRoutingVersionKey, 1);
        for (const auto& id : multiParameterIds())
            if (auto* parameter = state.getParameter (id))
            {
                const int value = juce::roundToInt (parameter->convertFrom0to1 (parameter->getValue()));
                multi->setProperty (id, value);
                savedSnapshot.push_back (value);
            }

        juce::StringArray savedTags (tags);
        savedTags.removeString ("Multi", true);  // Added when the file is read.
        auto* root = new juce::DynamicObject();
        root->setProperty ("format", kMultiFormat);
        root->setProperty ("version", kFormatVersion);
        root->setProperty ("name", name.trim());
        root->setProperty ("tags", toVar (savedTags));
        root->setProperty ("author", author.trim());
        root->setProperty ("comment", comment.trim());
        root->setProperty ("parts", parts);
        root->setProperty ("multi", juce::var (multi));
        if (! file.replaceWithText (juce::JSON::toString (juce::var (root), false)))
            return juce::Result::fail ("Could not write " + file.getFullPathName());
        noteMidiBankMutation (file);

        const juce::ScopedLock infoGuard (infoLock);
        currentMulti = { name.trim(), file, savedTags, author.trim(), comment.trim(), std::move (savedSnapshot) };
        // A multi save must not rebase or detach independent program identities.
        // Its embedded edited programs have their own values and no false file link.
        return juce::Result::ok();
    }

    juce::Result PresetManager::loadMulti (const juce::File& file)
    {
        const auto json = parseFile (file);
        if (json.getProperty ("format", {}).toString() == kImportFormat)
            return isEurekaMulti (file) ? load (0, file) : juce::Result::fail ("Not a multi.");
        if (json.isVoid() || json.getProperty ("format", {}).toString() != kMultiFormat)
            return juce::Result::fail ("\"" + file.getFileName() + "\" is not a Shambika multi.");
        if (! validNativeObject (json, Kind::Multi))
            return juce::Result::fail ("Invalid or incomplete MULTI parameters or version.");
        const auto* parts = json.getProperty ("parts", {}).getArray();

        const juce::ScopedLock infoGuard (infoLock);
        for (int part = 0; part < kNumParts; ++part)
        {
            auto& c = current[(size_t) part];
            scoped[(size_t) part] = {};
            const auto& entry = parts->getReference (part);
            applyValues (part, valuesFromJson (entry.getProperty ("parameters", {})));
            c.name = entry.getProperty ("name", "Init").toString();
            c.file = storedFile (entry.getProperty ("file", {}).toString());
            c.tags = toStringArray (entry.getProperty ("tags", {}));
            c.author = entry.getProperty ("author", {}).toString();
            c.comment = entry.getProperty ("comment", {}).toString();
            c.snapshot = captureValues (part);  // filter snapshot below, after the routing
        }
        applyPreparedGlobals (nativeMultiGlobals (json.getProperty ("multi", {}), loadsPresetCards()));
        // The multi's own voice cards and routing are the reference now.
        for (int part = 0; part < kNumParts; ++part)
            current[(size_t) part].filterSnapshot = captureFilterSnapshot (part);

        PresetInfo info;
        readInfo (file, info);
        info.tags.removeString ("Multi", true);
        currentMulti = { info.name, file, info.tags, info.author, info.comment, captureMultiSnapshot() };
        return juce::Result::ok();
    }

    const std::vector<PresetInfo>& PresetManager::factoryPresets()
    {
        static const std::vector<PresetInfo> presets = []
        {
            std::vector<PresetInfo> list;
            for (int i = 0; i < EurekaFactory::namedResourceListSize; ++i)
            {
                int size = 0;
                const auto* bytes = EurekaFactory::getNamedResource (EurekaFactory::namedResourceList[i], size);
                ambika_format::Bundle bundle;
                const juce::String fileName (EurekaFactory::originalFilenames[i]);
                if (bytes == nullptr
                    || ambika_format::parse (juce::MemoryBlock (bytes, (size_t) size), fileName, bundle).failed())
                    continue;
                PresetInfo info;
                info.file = factoryFile (fileName);
                info.name = bundle.name;
                info.tags = { "Factory" };
                info.author = "Mutable Instruments";
                info.comment = "Ambika factory program " + fileName.upToFirstOccurrenceOf (".", false, false) + ".";
                info.factory = true;
                list.push_back (info);
            }
            return list;
        }();
        return presets;
    }

    void PresetManager::setParameter (const juce::String& id, float value)
    {
        if (auto* parameter = state.getParameter (id))
        {
            parameter->beginChangeGesture();
            parameter->setValueNotifyingHost (parameter->convertTo0to1 (value));
            parameter->endChangeGesture();
        }
    }

    juce::Result PresetManager::loadAmbika (int part, const ambika_format::Bundle& bundle, const juce::File& source)
    {
        using namespace ambika_format;
        const bool factory = isFactory (source);
        auto remember = [&] (int p, const juce::String& name)
        {
            const juce::ScopedLock infoGuard (infoLock);
            auto& c = current[(size_t) p];
            c.name = name;
            c.file = factory ? source : juce::File();  // Imported files are not saved over.
            c.tags = factory ? juce::StringArray { "Factory" } : juce::StringArray { "Ambika" };
            c.author = factory ? "Mutable Instruments" : juce::String();
            c.comment = {};
            scoped[(size_t) p] = {};
            takeSnapshot (p);
        };

        if (bundle.isMulti())
        {
            // All entry points validate the complete six-part object before
            // mutation. Never interpret an addressed patch as a multi.
            Kind kind;
            if (! classifyImport (bundle, kind) || kind != Kind::Multi)
                return juce::Result::fail ("Incomplete Ambika multi.");
            for (int p = 0; p < kNumParts; ++p)
            {
                const auto* patch = bundle.find (kPatch, p + 1);
                const auto* settings = bundle.find (kPart, p + 1);
                jassert (patch != nullptr && settings != nullptr);
                applyValues (p, toEngineValues (patch->data.data(), settings->data.data(), bundle.yam));
                remember (p, bundle.name + " " + juce::String (p + 1));
            }
            if (const auto* multi = bundle.find (kMulti, 0))
            {
                applyPreparedGlobals (hardwareMultiGlobals (*multi));
            }
            const juce::ScopedLock infoGuard (infoLock);
            for (int p = 0; p < kNumParts; ++p)
                current[(size_t) p].filterSnapshot = captureFilterSnapshot (p);  // after the routing
            currentMulti = { bundle.name, factory ? source : juce::File(),
                             factory ? juce::StringArray { "Factory" } : juce::StringArray { "Ambika" },
                             factory ? juce::String ("Mutable Instruments") : juce::String(), {}, captureMultiSnapshot() };
            return juce::Result::ok();
        }

        // A patch or program for one part: prefer objects addressed to the
        // current part, else the first of each kind.
        const Object* patch = bundle.find (kPatch, 0);
        const Object* settings = bundle.find (kPart, 0);
        for (const auto& o : bundle.objects)
        {
            if (patch == nullptr && o.type == kPatch) patch = &o;
            if (settings == nullptr && o.type == kPart) settings = &o;
        }
        if (patch == nullptr)
        {
            // A sequence on its own (.SEQ): set the arpeggiator and step
            // settings of the current part and keep its patch, as the
            // hardware does. The preset itself is unchanged.
            const Object* sequence = nullptr;
            for (const auto& o : bundle.objects)
                if (sequence == nullptr && o.type == kSequence)
                    sequence = &o;
            if (sequence == nullptr || sequence->data.size() < (size_t) kSequenceSize)
                return juce::Result::fail ("\"" + bundle.name + "\" has no patch or sequence.");
            const auto data = sequenceAsPart (sequence->data.data(), nullptr);
            const auto values = toEngineValues (nullptr, data.data());
            for (int i = 0; i < ambika::plugin::NumParameters(); ++i)
            {
                const auto& info = ambika::plugin::GetParameter (i);
                if (! isSequenceField (info.target, info.address, false))
                    continue;
                const int value = values[(size_t) i];
                setParameter (partParameterId (part, info),
                              (float) (info.choices != nullptr ? value - info.min_value : value));
            }
            PresetInfo info;
            info.name = bundle.name;
            info.objectType = Kind::Sequence;
            info.tags = juce::StringArray { "Ambika" };
            rememberScoped (part, ScopedPresetType::Sequence, info);
            return juce::Result::ok();
        }
        // A .PAT or SysEx patch dump replaces the patch only and leaves the
        // part settings, as on the hardware.
        applyValues (part, toEngineValues (patch->data.data(), settings != nullptr ? settings->data.data() : nullptr, bundle.yam),
                     settings == nullptr);
        if (settings != nullptr) remember (part, bundle.name);
        else
        {
            PresetInfo info;
            info.name = bundle.name;
            info.objectType = Kind::Patch;
            info.tags = juce::StringArray { "Ambika" };
            rememberScoped (part, ScopedPresetType::Patch, info);
        }
        return juce::Result::ok();
    }

    int PresetManager::importToLibrary (const juce::Array<juce::File>& files, juce::StringArray& errors, bool yamHardware)
    {
        using namespace ambika_format;
        const auto folder = getDirectory().getChildFile ("Imported");
        prepareDirectory();
        if (const auto created = folder.createDirectory(); created.failed())
        {
            errors.add ("Could not create " + folder.getFullPathName());
            return 0;
        }
        int written = 0;
        for (const auto& item : files)
        {
            juce::Array<juce::File> inputs;
            if (item.isDirectory())
                for (const auto& entry : juce::RangedDirectoryIterator (item, true, kFilePatterns, juce::File::findFiles))
                    inputs.add (entry.getFile());
            else
                inputs.add (item);

            for (const auto& file : inputs)
            {
                Bundle bundle;
                juce::MemoryBlock bytes;
                Kind kind = Kind::Program; // classifyImport must succeed before use
                if (ambika_format::readFileCapped (file, bytes).failed()
                    || ambika_format::parse (bytes, file.getFileNameWithoutExtension(), bundle).failed()
                    || ! classifyImport (bundle, kind))
                {
                    errors.add (file.getFileName() + ": incomplete, invalid or ambiguous Ambika storage object.");
                    continue;
                }
                const auto extension = kindExtension (kind);
                auto destination = folder.getChildFile (sanitiseFileName (bundle.name) + extension);
                for (int n = 2; destination.exists(); ++n)
                    destination = folder.getChildFile (sanitiseFileName (bundle.name) + " " + juce::String (n) + extension);
                auto* root = new juce::DynamicObject();
                root->setProperty ("format", kImportFormat);
                root->setProperty ("version", 1);
                root->setProperty ("name", bundle.name);
                root->setProperty ("tags", toVar ({ "Ambika" }));
                root->setProperty ("comment", "Imported from " + file.getFileName());
                root->setProperty ("sourceData", juce::Base64::toBase64 (bytes.getData(), bytes.getSize()));
                root->setProperty ("yamHardware", yamHardware);
                if (destination.replaceWithText (juce::JSON::toString (juce::var (root), false))) ++written;
                else errors.add ("Could not write " + destination.getFullPathName());
            }
        }
        return written;
    }

    juce::Result PresetManager::rename (const juce::File& file, const juce::String& newName,
                                       juce::File* renamedFile,
                                       const juce::StringArray* newTags,
                                       const juce::String* newAuthor)
    {
        if (isFactory (file))
            return juce::Result::fail ("Factory presets cannot be renamed. Load it and use Save as...");
        if (newName.trim().isEmpty())
            return juce::Result::fail ("Please give the preset a name.");
        juce::MemoryBlock originalBytes;
        if (ambika_format::readFileCapped (file, originalBytes).failed())
            return juce::Result::fail ("Could not read original preset: " + file.getFullPathName());
        const auto originalStillMatches = [&]
        {
            juce::MemoryBlock currentBytes;
            return ambika_format::readFileCapped (file, currentBytes).wasOk()
                && currentBytes == originalBytes;
        };
        const auto json = parseFile (file);
        if (json.isVoid())
            return juce::Result::fail ("\"" + file.getFileName() + "\" is not a Shambika preset.");
        const auto originalName = json.getProperty (
            "name", file.getFileNameWithoutExtension()).toString();
        // A numbered MIDI bank slot has a stable address. EDIT can change
        // display metadata, but must not move the file to a named path.
        const auto stem = file.getFileNameWithoutExtension();
        const auto letter = file.getParentDirectory().getFileName();
        bool fixedSlot = false;
        if (stem.length() == 3 && stem.containsOnly ("0123456789")
            && letter.length() == 1 && letter[0] >= 'A' && letter[0] <= 'Z')
        {
            const int bank = (int) letter[0] - 'A' + (file.hasFileExtension (multiExtension) ? 26 : 0);
            fixedSlot = file == midiBankFile (bank, stem.getIntValue());
        }
        const auto target = fixedSlot || newName.trim() == originalName
            ? file
            : file.getParentDirectory().getChildFile (
                sanitiseFileName (newName) + file.getFileExtension());
        if (target != file && target.exists())
            return juce::Result::fail ("A preset called \"" + newName.trim() + "\" already exists.");

        juce::StringArray updatedTags;
        if (auto* object = json.getDynamicObject())
        {
            object->setProperty ("name", newName.trim());
            if (newTags != nullptr)
            {
                updatedTags = *newTags;
                for (const auto& tag : toStringArray (json.getProperty ("tags", {})))
                    if (tag.equalsIgnoreCase ("Ambika") || tag.equalsIgnoreCase ("Multi"))
                        updatedTags.addIfNotAlreadyThere (tag, true);
                object->setProperty ("tags", toVar (updatedTags));
            }
            if (newAuthor != nullptr)
                object->setProperty ("author", newAuthor->trim());
        }
        // Stage in the same directory, outside the preset scan extensions.
        // JUCE replaceWithText ignores appendText's return value; verify the
        // complete serialized bytes before allowing any pathname mutation.
        juce::TemporaryFile stage (target.withFileExtension (".tmp"));
        const auto text = juce::JSON::toString (json, false);
        const juce::MemoryBlock expected (text.toRawUTF8(), text.getNumBytesAsUTF8());
        {
            juce::FileOutputStream out (stage.getFile());
            if (! out.openedOk() || ! out.write (expected.getData(), expected.getSize()))
                return juce::Result::fail ("Could not stage " + target.getFullPathName());
            out.flush();
            if (out.getStatus().failed())
                return juce::Result::fail ("Could not flush " + target.getFullPathName());
        }
#if defined (AMBIKA_TEST_ROOT_MAILBOX)
        if (testRenameStage) testRenameStage (stage.getFile(), target);
#endif
        juce::MemoryBlock stagedBytes;
        if (! stage.getFile().loadFileAsData (stagedBytes) || stagedBytes != expected)
            return juce::Result::fail ("Incomplete staged preset: " + target.getFullPathName());

        if (! originalStillMatches())
            return juce::Result::fail ("Original preset changed; rename cancelled: " + file.getFullPathName());

        if (target == file)
        {
            if (! stage.getFile().replaceFileIn (target))
                return juce::Result::fail ("Could not update " + target.getFullPathName());
        }
        else
        {
            // Publish without replacing an existing destination, including
            // one created between the initial existence check and commit.
            if (! publishPresetWithoutOverwrite (stage.getFile(), target))
                return juce::Result::fail ("Could not publish preset without overwriting: " + target.getFullPathName());

            // Keep the complete recovery copy on failure. Deleting it by
            // pathname could race another process replacing that pathname.
            // The original and active identity remain unchanged; the error
            // explicitly identifies the extra copy, never false success.
            if (! originalStillMatches())
                return juce::Result::fail ("Rename failed: original changed; no deletion attempted. Complete recovery copy at "
                    + target.getFullPathName());
            if (! file.deleteFile())
                return juce::Result::fail ("Rename failed: could not remove original " + file.getFullPathName()
                    + ". Original retained; complete recovery copy at " + target.getFullPathName());
        }
        noteMidiBankMutation (target);
        if (target != file) noteMidiBankMutation (file);
        const juce::ScopedLock infoGuard (infoLock);
        if (currentMulti.file == file)
        {
            currentMulti.file = target;
            currentMulti.name = newName.trim();
            if (newTags != nullptr)
                currentMulti.tags = updatedTags;
            if (newAuthor != nullptr)
                currentMulti.author = newAuthor->trim();
        }

        for (auto& c : current)
            if (c.file == file)
            {
                c.file = target;
                c.name = newName.trim();
                if (newTags != nullptr)
                    c.tags = updatedTags;
                if (newAuthor != nullptr)
                    c.author = newAuthor->trim();
            }
        for (auto& pair : scoped)
            for (auto& item : pair)
                if (item.info.file == file)
                {
                    item.info.file = target;
                    item.info.name = newName.trim();
                    if (newTags != nullptr) item.info.tags = updatedTags;
                    if (newAuthor != nullptr) item.info.author = newAuthor->trim();
                }
        if (renamedFile != nullptr)
            *renamedFile = target;
        return juce::Result::ok();
    }

    juce::Result PresetManager::remove (const juce::File& file, bool permanent, bool* trashFailed)
    {
        if (trashFailed != nullptr) *trashFailed = false;
        if (isFactory (file))
            return juce::Result::fail ("Factory presets cannot be deleted.");
        if (! file.existsAsFile())
            return juce::Result::fail ("The preset file no longer exists.");
        if (useTrash && ! permanent)
        {
#if defined (AMBIKA_TEST_ROOT_MAILBOX)
            const bool moved = testMoveToTrash ? testMoveToTrash (file) : file.moveToTrash();
#else
            const bool moved = file.moveToTrash();
#endif
            if (! moved)
            {
                if (trashFailed != nullptr) *trashFailed = true;
                return juce::Result::fail ("Could not move preset to Trash: " + file.getFullPathName()
                    + ". No permanent deletion attempted.");
            }
        }
        else if (! file.deleteFile())
            return juce::Result::fail ("Could not permanently delete " + file.getFullPathName());
        noteMidiBankMutation (file);
        const juce::ScopedLock infoGuard (infoLock);
        for (auto& c : current)
            if (c.file == file)
                c.file = juce::File();
        for (auto& pair : scoped)
            for (auto& item : pair)
                if (item.info.file == file) item.info.file = juce::File();
        if (currentMulti.file == file)
            currentMulti.file = juce::File();
        return juce::Result::ok();
    }

    PresetInfo PresetManager::currentInfo (int part, StorageObjectType type) const
    {
        if (type == StorageObjectType::Patch || type == StorageObjectType::Sequence)
            return scopedInfo (part, type == StorageObjectType::Patch ? ScopedPresetType::Patch : ScopedPresetType::Sequence);
        const juce::ScopedLock guard (infoLock);
        PresetInfo info;
        info.objectType = type;
        info.multi = type == StorageObjectType::Multi;
        const auto copy = [&info] (const auto& c)
        {
            info.name = c.name;
            info.file = c.file;
            info.tags = c.tags;
            info.author = c.author;
            info.comment = c.comment;
        };
        if (info.multi)
            copy (currentMulti);
        else if (part >= 0 && part < kNumParts)
            copy (current[(size_t) part]);
        info.factory = isFactory (info.file);
        return info;
    }

    bool PresetManager::isModified (int part) const
    {
        const juce::ScopedLock guard (infoLock);
        if (part < 0 || part >= kNumParts) return false;
        return captureValues (part) != current[(size_t) part].snapshot || filterChanged (part);
    }

    juce::File PresetManager::neighbour (int part, int direction) const
    {
        const auto presets = scan();
        if (presets.empty())
            return {};
        if (part < 0 || part >= kNumParts) return {};
        const auto file = presetFile (part);
        int index = -1;
        const int count = (int) presets.size();
        for (int i = 0; i < count; ++i)
            if (presets[(size_t) i].file == file)
                index = i;
        if (index < 0)
            index = direction > 0 ? count - 1 : 0;  // Steps onto the first / last.
        for (int step = 1; step <= count; ++step)
        {
            const auto& candidate = presets[(size_t) (((index + direction * step) % count + count) % count)];
            if (candidate.objectType == Kind::Program)
                return candidate.file;
        }
        return {};
    }

    void PresetManager::writeState (juce::ValueTree& tree) const
    {
        const juce::ScopedLock infoGuard (infoLock);
        tree.removeChild (tree.getChildWithName (kStateNode), nullptr);
        juce::ValueTree presets (kStateNode);
        for (int part = 0; part < kNumParts; ++part)
        {
            const auto& c = current[(size_t) part];
            juce::ValueTree node (kPartNode);
            node.setProperty ("index", part, nullptr);
            node.setProperty ("name", c.name, nullptr);
            node.setProperty ("file", c.file.getFullPathName(), nullptr);
            node.setProperty ("tags", c.tags.joinIntoString (","), nullptr);
            node.setProperty ("author", c.author, nullptr);
            node.setProperty ("comment", c.comment, nullptr);
            for (const auto type : { ScopedPresetType::Patch, ScopedPresetType::Sequence })
            {
                const auto& item = scoped[(size_t) part][scopedIndex (type)];
                if (item.info.name.isEmpty()) continue;
                juce::ValueTree entry (type == ScopedPresetType::Patch ? "Patch" : "Sequence");
                entry.setProperty ("name", item.info.name, nullptr);
                entry.setProperty ("file", item.info.file.getFullPathName(), nullptr);
                entry.setProperty ("tags", juce::JSON::toString (toVar (item.info.tags), true), nullptr);
                entry.setProperty ("author", item.info.author, nullptr);
                entry.setProperty ("comment", item.info.comment, nullptr);
                juce::Array<juce::var> values;
                for (const auto v : item.snapshot) values.add (v);
                entry.setProperty ("snapshotV1", juce::JSON::toString (juce::var (values), true), nullptr);
                node.appendChild (entry, nullptr);
            }
            presets.appendChild (node, nullptr);
        }
        if (currentMulti.name.isNotEmpty())
        {
            juce::ValueTree node (kMultiNode);
            node.setProperty ("name", currentMulti.name, nullptr);
            node.setProperty ("file", currentMulti.file.getFullPathName(), nullptr);
            node.setProperty ("tags", currentMulti.tags.joinIntoString (","), nullptr);
            node.setProperty ("author", currentMulti.author, nullptr);
            node.setProperty ("comment", currentMulti.comment, nullptr);
            juce::Array<juce::var> snapshot;
            for (const auto value : currentMulti.snapshot)
                snapshot.add (value);
            node.setProperty ("snapshotV1", juce::JSON::toString (juce::var (snapshot), true), nullptr);
            presets.appendChild (node, nullptr);
        }
        tree.appendChild (presets, nullptr);
    }

    void PresetManager::readState (const juce::ValueTree& tree)
    {
        const juce::ScopedLock infoGuard (infoLock);
        for (int part = 0; part < kNumParts; ++part)
            current[(size_t) part] = Current();
        currentMulti = CurrentMulti();
        scoped = {};
        const auto presets = tree.getChildWithName (kStateNode);
        if (const auto multi = presets.getChildWithName (kMultiNode); multi.isValid())
        {
            currentMulti.name = multi.getProperty ("name", {}).toString();
            currentMulti.file = storedFile (multi.getProperty ("file", {}).toString());
            currentMulti.tags = juce::StringArray::fromTokens (multi.getProperty ("tags", {}).toString(), ",", {});
            currentMulti.tags.removeEmptyStrings();
            currentMulti.author = multi.getProperty ("author", {}).toString();
            currentMulti.comment = multi.getProperty ("comment", {}).toString();
            const auto reference = captureMultiSnapshot();
            const auto saved = parseJsonGuarded (multi.getProperty ("snapshotV1", {}).toString());
            const auto* array = saved.getArray();
            if (array != nullptr && (size_t) array->size() <= reference.size() + 2 * kNumVoices + 1)
            {
                std::vector<int> values;
                values.reserve ((size_t) array->size());
                for (const auto& value : *array)
                {
                    if (! value.isInt()) { values.clear(); break; }
                    values.push_back ((int) value);
                }
                if (! values.empty())
                    currentMulti.snapshot = migrateMultiSnapshot (values, reference.size(),
                        (size_t) ambika::plugin::NumParameters(), kNumParts, kNumVoices,
                        (size_t) AdditionId::FourPoleModes,
                        (int) tree.getProperty ("stateVersion", 1) < 5);
                // The positional layout and raw OWN slot stay stable. Apply
                // the same old-bypass migration to the reference snapshot,
                // so clean multis remain clean and real edits stay dirty.
                if (! currentMulti.snapshot.empty() && (int) tree.getProperty ("stateVersion", 1) < 6)
                {
                    const auto ids = multiParameterIds();
                    const auto base = (size_t) kNumParts * (size_t) ambika::plugin::NumParameters();
                    const int master = ids.indexOf (kExtrasMasterId), own = ids.indexOf (kMixOnlyHostId);
                    if (master >= 0 && own >= 0 && currentMulti.snapshot[base + (size_t) master] == 0)
                        currentMulti.snapshot[base + (size_t) own] = 0;
                }
            }
            // Old projects did not store a multi baseline; retain their prior
            // behavior by using the restored instrument as the reference.
            if (currentMulti.snapshot.empty() && currentMulti.name.isNotEmpty())
                currentMulti.snapshot = reference;
        }
        for (const auto& node : presets)
        {
            if (! node.hasType (kPartNode))
                continue;
            const int part = node.getProperty ("index", -1);
            if (part < 0 || part >= kNumParts)
                continue;
            auto& c = current[(size_t) part];
            c.name = node.getProperty ("name", "Init").toString();
            c.file = storedFile (node.getProperty ("file", {}).toString());
            c.tags = juce::StringArray::fromTokens (node.getProperty ("tags", {}).toString(), ",", {});
            c.tags.removeEmptyStrings();
            c.author = node.getProperty ("author", {}).toString();
            c.comment = node.getProperty ("comment", {}).toString();
            for (const auto type : { ScopedPresetType::Patch, ScopedPresetType::Sequence })
            {
                const auto entry = node.getChildWithName (type == ScopedPresetType::Patch ? "Patch" : "Sequence");
                if (! entry.isValid()) continue;
                auto& item = scoped[(size_t) part][scopedIndex (type)];
                const auto saved = parseJsonGuarded (entry.getProperty ("snapshotV1", {}).toString());
                const auto* values = saved.getArray();
                const auto expectedSize = captureScoped (part, type).size();
                if (values == nullptr) continue;
                const bool legacyYam = type == ScopedPresetType::Patch && (size_t) values->size() + 2 == expectedSize;
                if ((size_t) values->size() != expectedSize && ! legacyYam) continue;
                bool valid = true;
                for (const auto& value : *values)
                {
                    if (! value.isInt()) { valid = false; break; }
                    item.snapshot.push_back ((int) value);
                }
                if (! valid) { item = {}; continue; }
                if (legacyYam)
                {
                    item.snapshot.push_back (0);
                    item.snapshot.push_back (0);
                }
                item.info.name = entry.getProperty ("name", {}).toString();
                item.info.file = storedFile (entry.getProperty ("file", {}).toString());
                item.info.tags = toStringArray (parseJsonGuarded (entry.getProperty ("tags", {}).toString()));
                item.info.author = entry.getProperty ("author", {}).toString();
                item.info.comment = entry.getProperty ("comment", {}).toString();
                item.info.objectType = type == ScopedPresetType::Patch ? Kind::Patch : Kind::Sequence;
            }
        }
        // The project holds the sound as it was saved; that is the reference
        // for "modified" from now on.
        for (int part = 0; part < kNumParts; ++part)
            takeSnapshot (part);
    }
}
