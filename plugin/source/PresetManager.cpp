// Modified 2026 by Phaos: changed for Shambika (see the git history for details).

#include "PresetManager.h"

#include "EurekaFactory.h"

namespace ambika_plugin
{
    namespace
    {
        constexpr const char* kFormat = "eureka-preset";
        constexpr const char* kMultiFormat = "eureka-multi";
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
            if (format != kFormat && format != kMultiFormat)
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
        info.multi = json.getProperty ("format", {}).toString() == kMultiFormat;
        info.partNames.clear();
        if (info.multi)
        {
            info.tags.addIfNotAlreadyThere ("Multi");
            if (auto* parts = json.getProperty ("parts", {}).getArray())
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

    std::vector<PresetInfo> PresetManager::scan() const
    {
        // Called when the browser opens or the user steps through presets.
        prepareDirectory();
        std::vector<PresetInfo> presets (factoryPresets());
        if (! directory.isDirectory())
            return presets;
        for (const auto& entry : juce::RangedDirectoryIterator (directory, true,
                                                                juce::String ("*") + fileExtension + ";*" + multiExtension,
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
        if (json.isVoid())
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
        takeSnapshot (part);
        return juce::Result::ok();
    }

    juce::Result PresetManager::save (int part, const juce::String& name, const juce::StringArray& tags,
                                      const juce::String& author, const juce::String& comment, bool overwrite)
    {
        if (name.trim().isEmpty())
            return juce::Result::fail ("Please give the preset a name.");
        const auto file = fileForName (name);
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

    void PresetManager::initialise (int part)
    {
        const auto values = defaultValues();
        applyValues (part, values);
        const juce::ScopedLock infoGuard (infoLock);
        current[(size_t) part] = Current();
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
        if (name.trim().isEmpty())
            return juce::Result::fail ("Please give the multi a name.");
        const auto file = multiFileForName (name);
        if (file.existsAsFile() && ! overwrite)
            return juce::Result::fail ("A multi called \"" + name.trim() + "\" already exists.");
        prepareDirectory();
        if (const auto created = multiDirectory().createDirectory(); created.failed())
            return juce::Result::fail ("Could not create the multi folder " + multiDirectory().getFullPathName()
                                       + ": " + created.getErrorMessage());

        juce::Array<juce::var> parts;
        for (int part = 0; part < kNumParts; ++part)
        {
            const auto& c = current[(size_t) part];
            const auto values = captureValues (part);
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
                multi->setProperty (id, juce::roundToInt (parameter->convertFrom0to1 (parameter->getValue())));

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
        currentMulti = { name.trim(), file, savedTags, author.trim(), comment.trim() };
        for (int part = 0; part < kNumParts; ++part)
        {
            auto& c = current[(size_t) part];
            if (captureValues (part) != c.snapshot || filterChanged (part))
            {
                c.file = juce::File();
                takeSnapshot (part);  // Saved, as part of the multi.
            }
        }
        return juce::Result::ok();
    }

    juce::Result PresetManager::loadMulti (const juce::File& file)
    {
        const auto json = parseFile (file);
        if (json.isVoid() || json.getProperty ("format", {}).toString() != kMultiFormat)
            return juce::Result::fail ("\"" + file.getFileName() + "\" is not a Shambika multi.");
        const auto* parts = json.getProperty ("parts", {}).getArray();
        if (parts == nullptr)
            return juce::Result::fail ("\"" + file.getFileName() + "\" has no parts.");

        const juce::ScopedLock infoGuard (infoLock);
        for (int part = 0; part < kNumParts; ++part)
        {
            auto& c = current[(size_t) part];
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
        currentMulti = { info.name, file, info.tags, info.author, info.comment };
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
                             factory ? juce::String ("Mutable Instruments") : juce::String(), {} };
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
            return juce::Result::ok();
        }
        // A .PAT or SysEx patch dump replaces the patch only and leaves the
        // part settings, as on the hardware.
        applyValues (part, toEngineValues (patch->data.data(), settings != nullptr ? settings->data.data() : nullptr),
                     settings == nullptr);
        remember (part, bundle.name);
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
        auto add = [&] (const juce::String& name, const Object* patch, const Object* settings, const juce::String& source)
        {
            auto file = folder.getChildFile (sanitiseFileName (name) + fileExtension);
            for (int n = 2; file.existsAsFile(); ++n)
                file = folder.getChildFile (sanitiseFileName (name) + " " + juce::String (n) + fileExtension);
            const auto values = toEngineValues (patch->data.data(), settings != nullptr ? settings->data.data() : nullptr);
            const auto result = writePresetFile (file, name, { "Ambika" }, {}, "Imported from " + source, values);
            if (result.wasOk())
                ++written;
            else
                errors.add (result.getErrorMessage());
        };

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
                if (const auto parsed = parseFile (file, bundle); parsed.failed())
                {
                    errors.add (file.getFileName() + ": " + parsed.getErrorMessage());
                    continue;
                }
                if (bundle.isMulti())
                {
                    for (int p = 0; p < kNumParts; ++p)
                        if (const auto* patch = bundle.find (kPatch, p + 1))
                            add (bundle.name + " part " + juce::String (p + 1), patch, bundle.find (kPart, p + 1),
                                 file.getFileName());
                    continue;
                }
                const Object* patch = nullptr;
                const Object* settings = nullptr;
                for (const auto& o : bundle.objects)
                {
                    if (patch == nullptr && o.type == kPatch) patch = &o;
                    if (settings == nullptr && o.type == kPart) settings = &o;
                }
                if (patch == nullptr)
                    errors.add (file.getFileName() + ": a sequence on its own has no sound to keep as a preset; "
                                "load it onto a part instead (it sets only the arpeggiator and steps)");
                else
                    add (bundle.name, patch, settings, file.getFileName());
            }
        }
        return written;
    }

    juce::Result PresetManager::rename (const juce::File& file, const juce::String& newName)
    {
        if (isFactory (file))
            return juce::Result::fail ("Factory presets cannot be renamed. Load it and use Save as...");
        if (newName.trim().isEmpty())
            return juce::Result::fail ("Please give the preset a name.");
        const auto json = parseFile (file);
        if (json.isVoid())
            return juce::Result::fail ("\"" + file.getFileName() + "\" is not a Shambika preset.");
        const auto target = file.getParentDirectory().getChildFile (sanitiseFileName (newName)
                                                                    + file.getFileExtension());
        if (target != file && target.existsAsFile())
            return juce::Result::fail ("A preset called \"" + newName.trim() + "\" already exists.");

        if (auto* object = json.getDynamicObject())
            object->setProperty ("name", newName.trim());
        if (! target.replaceWithText (juce::JSON::toString (json, false)))
            return juce::Result::fail ("Could not write " + target.getFullPathName());
        if (target != file)
            file.deleteFile();
        const juce::ScopedLock infoGuard (infoLock);
        if (currentMulti.file == file)
        {
            currentMulti.file = target;
            currentMulti.name = newName.trim();
        }

        for (auto& c : current)
            if (c.file == file)
            {
                c.file = target;
                c.name = newName.trim();
            }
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
            if (! candidate.multi)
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
        const auto presets = tree.getChildWithName (kStateNode);
        if (const auto multi = presets.getChildWithName (kMultiNode); multi.isValid())
        {
            currentMulti.name = multi.getProperty ("name", {}).toString();
            currentMulti.file = storedFile (multi.getProperty ("file", {}).toString());
            currentMulti.tags = juce::StringArray::fromTokens (multi.getProperty ("tags", {}).toString(), ",", {});
            currentMulti.tags.removeEmptyStrings();
            currentMulti.author = multi.getProperty ("author", {}).toString();
            currentMulti.comment = multi.getProperty ("comment", {}).toString();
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
        }
        // The project holds the sound as it was saved; that is the reference
        // for "modified" from now on.
        for (int part = 0; part < kNumParts; ++part)
            takeSnapshot (part);
    }
}
