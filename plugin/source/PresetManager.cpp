// Modified 2026 by Phaos: changed for Shambika (see the git history for details).

#include "PresetManager.h"

#include "EurekaFactory.h"

namespace ambika_plugin
{
    namespace
    {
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
            // Non-multi objects load onto the selected part, not a source alias.
            if (kind != Kind::Multi)
                for (auto& object : bundle.objects) object.alias = 0;
            return true;
        }
        constexpr int kFormatVersion = 1;
        const juce::Identifier kStateNode { "Presets" };
        const juce::Identifier kPartNode { "Part" };
        const juce::Identifier kMultiNode { "Multi" };

        juce::var parseFile (const juce::File& file)
        {
            juce::var json;
            if (juce::JSON::parse (file.loadFileAsString(), json).failed())
                return {};
            const auto format = json.getProperty ("format", {}).toString();
            if (format != kFormat && format != kMultiFormat && format != kImportFormat
                && format != scopedFormat (ScopedPresetType::Patch) && format != scopedFormat (ScopedPresetType::Sequence))
                return {};
            return json;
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
        static juce::File folder = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory);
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
        if (usesDefaultDirectory())
            migrateLegacyFolder();
        return directory.createDirectory();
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
        directory = newDirectory;
    }

    juce::String PresetManager::sanitiseFileName (const juce::String& name)
    {
        auto legal = juce::File::createLegalFileName (name.trim());
        return legal.isEmpty() ? juce::String ("Untitled") : legal;
    }

    juce::File PresetManager::fileForName (const juce::String& name) const
    {
        return directory.getChildFile (sanitiseFileName (name) + fileExtension);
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
                values[(size_t) i] = (int) parameters.getProperty (info.id, info.default_value);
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
            ids.add (voicePoleMixId (voice));
            ids.add (voiceFlavourId (voice));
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

    std::vector<PresetInfo> PresetManager::scan() const
    {
        // Called when the browser opens or the user steps through presets.
        prepareDirectory();
        std::vector<PresetInfo> presets (factoryPresets());
        if (! directory.isDirectory())
            return presets;
        for (const auto& entry : juce::RangedDirectoryIterator (directory, true,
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
            if (patchOnly && info.target != ambika::plugin::TARGET_PATCH)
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
            entry->setProperty ("mode", rawChoice (voicePoleMixId (voice)));
            entry->setProperty ("flavour", rawChoice (voiceFlavourId (voice)));
            list.add (juce::var (entry));
        }
        return list.isEmpty() ? juce::var() : juce::var (list);
    }

    void PresetManager::applyFilter (int part, const juce::var& filter)
    {
        const auto* list = filter.getArray();
        if (list == nullptr || list->isEmpty())
            return;
        auto setChoice = [this] (const juce::String& id, const juce::var& entry, const char* key)
        {
            auto* parameter = state.getParameter (id);
            if (parameter == nullptr || ! entry.hasProperty (key))
                return;
            const int value = juce::jlimit (0, juce::jmax (0, parameter->getNumSteps() - 1), (int) entry.getProperty (key, 0));
            const float normalised = parameter->convertTo0to1 ((float) value);
            if (juce::exactlyEqual (parameter->getValue(), normalised))
                return;
            parameter->beginChangeGesture();
            parameter->setValueNotifyingHost (normalised);
            parameter->endChangeGesture();
        };
        int k = 0;
        for (int voice = 0; voice < kNumVoices; ++voice)
        {
            if (! voiceOnPart (voice, part))
                continue;
            const auto& entry = list->getReference (k++ % list->size());
            setChoice (voiceCardId (voice), entry, "card");
            setChoice (voicePoleMixId (voice), entry, "mode");
            setChoice (voiceFlavourId (voice), entry, "flavour");
        }
    }

    std::array<std::array<int, 4>, kNumVoices> PresetManager::captureFilterSnapshot (int part) const
    {
        std::array<std::array<int, 4>, kNumVoices> snapshot {};
        for (int voice = 0; voice < kNumVoices; ++voice)
            snapshot[(size_t) voice] = { voiceOnPart (voice, part) ? 1 : 0, rawChoice (voiceCardId (voice)),
                                         rawChoice (voicePoleMixId (voice)), rawChoice (voiceFlavourId (voice)) };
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

    juce::Result PresetManager::load (int part, const juce::File& file)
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
                parsed = ambika_format::parseFile (file, bundle);
            if (parsed.failed())
                return juce::Result::fail ("\"" + file.getFileName() + "\": " + parsed.getErrorMessage());
            return loadAmbika (part, bundle, file);
        }
        const auto json = parseFile (file);
        if (json.isVoid() || json.getProperty ("format", {}).toString() != kFormat)
            return juce::Result::fail ("\"" + file.getFileName() + "\" is not a Shambika preset.");

        // A preset saved before the arpeggiator and sequences were stored
        // leaves the part's ones as they are.
        const auto parameters = json.getProperty ("parameters", {});
        auto values = valuesFromJson (parameters);
        const auto before = captureValues (part);
        for (int i = 0; i < ambika::plugin::NumParameters(); ++i)
        {
            const auto& p = ambika::plugin::GetParameter (i);
            if (ambika_format::isSequenceField (p.target, p.address, true) && ! parameters.hasProperty (p.id))
                values[(size_t) i] = before[(size_t) i];
        }
        applyValues (part, values);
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
            return juce::Result::fail ("Could not create the preset folder " + directory.getFullPathName()
                                       + ": " + created.getErrorMessage());

        const auto values = captureValues (part);
        if (const auto written = writePresetFile (file, name, tags, author, comment, values, captureFilter (part));
            written.failed())
            return written;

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
        return directory.getChildFile (type == ScopedPresetType::Patch ? "Patches" : "Sequences")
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
        if (juce::JSON::parse (file.loadFileAsString(), json).failed()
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
            const auto v = parameters.getProperty (p.id, {});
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

    void PresetManager::initialiseAll()
    {
        for (int part = 0; part < kNumParts; ++part)
            initialise (part);

        {
            const juce::ScopedLock infoGuard (infoLock);
            currentMulti = CurrentMulti();
        }
        // Everything a multi or the voice routing sets, plus the output
        // gain, each voice's output, and the 4-Pole Mission mode and flavour
        // (back to the hardware sound, LP4 liquid). The filter card is the
        // installed hardware and stays.
        juce::StringArray routing { kVoiceModeId, kUnisonId, kTempoId, kGrooveTemplateId, kGrooveAmountId, kClockReleaseId, kOutputGainId };
        for (int voice = 0; voice < kNumVoices; ++voice)
        {
            routing.add (voicePartId (voice));
            routing.add (voiceOutputId (voice));
            routing.add (voicePoleMixId (voice));
            routing.add (voiceFlavourId (voice));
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
        applyLayout (initLayoutAllOnPart1());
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
        prepareDirectory();
        if (const auto created = file.getParentDirectory().createDirectory(); created.failed())
            return juce::Result::fail ("Could not create the multi folder " + file.getParentDirectory().getFullPathName()
                                       + ": " + created.getErrorMessage());

        juce::Array<juce::var> parts;
        std::vector<int> savedSnapshot;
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
        auto* multi = new juce::DynamicObject();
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
        const auto* parts = json.getProperty ("parts", {}).getArray();
        if (parts == nullptr)
            return juce::Result::fail ("\"" + file.getFileName() + "\" has no parts.");

        const juce::ScopedLock infoGuard (infoLock);
        for (int part = 0; part < kNumParts; ++part)
        {
            auto& c = current[(size_t) part];
            scoped[(size_t) part] = {};
            if (part >= parts->size())
            {
                initialise (part);
                continue;
            }
            const auto& entry = parts->getReference (part);
            applyValues (part, valuesFromJson (entry.getProperty ("parameters", {})));
            c.name = entry.getProperty ("name", "Init").toString();
            c.file = storedFile (entry.getProperty ("file", {}).toString());
            c.tags = toStringArray (entry.getProperty ("tags", {}));
            c.author = entry.getProperty ("author", {}).toString();
            c.comment = entry.getProperty ("comment", {}).toString();
            c.snapshot = captureValues (part);  // filter snapshot below, after the routing
        }
        const auto multi = json.getProperty ("multi", {});
        const auto defaults = userExtrasDefaults();
        for (const auto& id : multiParameterIds())
        {
            if (auto* parameter = state.getParameter (id))
            {
                // Multis saved before part channels existed: all channels, as
                // then. Multis saved before the EXTRAS switches: the per-user
                // default.
                bool extra = false;
                const float value = multi.hasProperty (id) ? parameter->convertTo0to1 ((float) multi.getProperty (id, 0))
                                    : id.endsWith ("_channel")    ? 0.0f
                                    : defaults.valueOf (id, extra) ? (extra ? 1.0f : 0.0f)
                                                                   : parameter->getDefaultValue();
                parameter->beginChangeGesture();
                parameter->setValueNotifyingHost (value);
                parameter->endChangeGesture();
            }
        }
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
            // A multi replaces everything: each part's patch and settings
            // (a part the file leaves out is initialised, as the hardware
            // multi always holds all six), then the routing.
            for (int p = 0; p < kNumParts; ++p)
            {
                const auto* patch = bundle.find (kPatch, p + 1);
                const auto* settings = bundle.find (kPart, p + 1);
                if (patch == nullptr)
                {
                    initialise (p);
                    continue;
                }
                applyValues (p, toEngineValues (patch->data.data(), settings != nullptr ? settings->data.data() : nullptr), settings == nullptr);
                remember (p, bundle.name + " " + juce::String (p + 1));
            }
            if (const auto* multi = bundle.find (kMulti, 0))
            {
                // PartMapping x6: midi channel, key low, key high, voice
                // allocation bits. A voice belongs to the first part
                // claiming it, as on the hardware.
                std::array<int, kNumVoices> owner;
                owner.fill (0);
                for (int p = kNumParts - 1; p >= 0; --p)
                {
                    const auto* mapping = multi->data.data() + p * 4;
                    setParameter (partKeyLowId (p), (float) juce::jlimit (0, 127, (int) mapping[1]));
                    setParameter (partKeyHighId (p), (float) juce::jlimit (0, 127, (int) mapping[2]));
                    setParameter (partChannelId (p), (float) juce::jlimit (0, 16, (int) mapping[0]));
                    for (int v = 0; v < kNumVoices; ++v)
                        if (mapping[3] & (1 << v))
                            owner[(size_t) v] = p + 1;
                }
                for (int v = 0; v < kNumVoices; ++v)
                    setParameter (voicePartId (v), (float) owner[(size_t) v]);
                setParameter (kVoiceModeId, 0.0f);  // Per part, like the hardware.
                setParameter (kUnisonId, 1.0f);
                // Byte 24: the internal clock in BPM; below 40 the hardware
                // follows external clock, which leaves the knob as it is.
                if (multi->data.size() > 24 && multi->data[24] >= 40)
                    setParameter (kTempoId, (float) juce::jmin (240, (int) multi->data[24]));
                // Bytes 25-27: groove template, groove amount, clock release.
                if (multi->data.size() > 27)
                {
                    setParameter (kGrooveTemplateId, (float) juce::jmin (5, (int) multi->data[25]));
                    setParameter (kGrooveAmountId, (float) juce::jmin (127, (int) multi->data[26]));
                    setParameter (kClockReleaseId, (float) juce::jmin (8, (int) multi->data[27]));
                }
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
        applyValues (part, toEngineValues (patch->data.data(), settings != nullptr ? settings->data.data() : nullptr),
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

    int PresetManager::importToLibrary (const juce::Array<juce::File>& files, juce::StringArray& errors)
    {
        using namespace ambika_format;
        const auto folder = directory.getChildFile ("Imported");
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
                Kind kind;
                if (! file.loadFileAsData (bytes)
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
        const auto json = parseFile (file);
        if (json.isVoid())
            return juce::Result::fail ("\"" + file.getFileName() + "\" is not a Shambika preset.");
        const auto originalName = json.getProperty (
            "name", file.getFileNameWithoutExtension()).toString();
        const auto target = newName.trim() == originalName
            ? file
            : file.getParentDirectory().getChildFile (
                sanitiseFileName (newName) + file.getFileExtension());
        if (target != file && target.existsAsFile())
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
        if (! target.replaceWithText (juce::JSON::toString (json, false)))
            return juce::Result::fail ("Could not write " + target.getFullPathName());
        if (target != file)
            file.deleteFile();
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

    juce::Result PresetManager::remove (const juce::File& file)
    {
        if (isFactory (file))
            return juce::Result::fail ("Factory presets cannot be deleted.");
        if (! file.existsAsFile())
            return juce::Result::fail ("The preset file no longer exists.");
        if (! (useTrash && file.moveToTrash()) && ! file.deleteFile())
            return juce::Result::fail ("Could not delete " + file.getFullPathName());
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

    bool PresetManager::isModified (int part) const
    {
        return captureValues (part) != current[(size_t) part].snapshot || filterChanged (part);
    }

    juce::File PresetManager::neighbour (int part, int direction) const
    {
        const auto presets = scan();
        if (presets.empty())
            return {};
        const auto& file = current[(size_t) part].file;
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
            const auto saved = juce::JSON::parse (multi.getProperty ("snapshotV1", {}).toString());
            const auto* array = saved.getArray();
            if (array != nullptr && (size_t) array->size() == reference.size())
            {
                for (const auto& value : *array)
                {
                    if (! value.isInt()) { currentMulti.snapshot.clear(); break; }
                    currentMulti.snapshot.push_back ((int) value);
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
                const auto saved = juce::JSON::parse (entry.getProperty ("snapshotV1", {}).toString());
                const auto* values = saved.getArray();
                if (values == nullptr || (size_t) values->size() != captureScoped (part, type).size()) continue;
                bool valid = true;
                for (const auto& value : *values)
                {
                    if (! value.isInt()) { valid = false; break; }
                    item.snapshot.push_back ((int) value);
                }
                if (! valid) { item = {}; continue; }
                item.info.name = entry.getProperty ("name", {}).toString();
                item.info.file = storedFile (entry.getProperty ("file", {}).toString());
                item.info.tags = toStringArray (juce::JSON::parse (entry.getProperty ("tags", {}).toString()));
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
