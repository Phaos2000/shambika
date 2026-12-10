// Modified 2026 by Phaos: changed for Shambika (see the git history for details).

#include "PluginProcessor.h"
#include <cstring>

#include "PluginEditor.h"

#include <algorithm>
#include <climits>
#include <functional>
#include <cmath>
#if defined(AMBIKA_HOST_TIMING_TRACE)
#include <fstream>
#include <iomanip>
#include <locale>
namespace htt = ambika::host_timing_trace;
#endif

namespace ambika_plugin
{
    namespace
    {
        constexpr int kStateVersion = 6;  // 6: independent MIX ONLY routing; legacy host ID/polarity retained.

        // juce::XmlDocument (and XmlElement's destructor, and
        // ValueTree::fromXml) recurse once per nested element: a session blob
        // of a few hundred thousand nested tags overflows the stack and takes
        // the host down. Real states nest three levels, so refuse anything
        // deeper than kMaxStateDepth, and anything over kMaxStateBytes, before
        // JUCE parses it. Conservative: an unusual construct counts as deeper,
        // never shallower.
        constexpr int kMaxStateDepth = 64;
        constexpr int kMaxStateBytes = 64 * 1024 * 1024;

        bool stateBlobIsSafe (const void* data, int sizeInBytes)
        {
            if (data == nullptr || sizeInBytes <= 8 || sizeInBytes > kMaxStateBytes)
                return false;
            const auto* text = static_cast<const char*> (data) + 8;
            const auto declared = (int) juce::ByteOrder::littleEndianInt (static_cast<const char*> (data) + 4);
            const int n = juce::jmin (sizeInBytes - 8, declared);
            if (n <= 0)
                return false;
            auto find = [&] (int from, const char* token)
            {
                const auto length = (int) std::strlen (token);
                for (int i = from; i + length <= n; ++i)
                    if (std::memcmp (text + i, token, (size_t) length) == 0)
                        return i + length;
                return n;  // Unterminated: JUCE fails to parse it anyway.
            };
            int depth = 0;
            for (int i = 0; i < n; ++i)
            {
                if (text[i] != '<')
                    continue;
                const char next = i + 1 < n ? text[i + 1] : 0;
                if (next == '?')
                    i = find (i + 2, "?>") - 1;
                else if (next == '!' && i + 3 < n && text[i + 2] == '-' && text[i + 3] == '-')
                    i = find (i + 4, "-->") - 1;
                else if (next == '!' && i + 8 < n && std::memcmp (text + i + 2, "[CDATA[", 7) == 0)
                    i = find (i + 9, "]]>") - 1;
                else if (next == '!')
                    i = find (i + 2, ">") - 1;  // DOCTYPE: never in our states.
                else if (next == '/')
                {
                    --depth;
                    i = find (i + 2, ">") - 1;
                }
                else
                {
                    if (++depth > kMaxStateDepth)
                        return false;
                    // Scan the tag, skipping quoted attribute values, and
                    // close it again if it ends with "/>".
                    char quote = 0;
                    int j = i + 1;
                    for (; j < n; ++j)
                    {
                        const char c = text[j];
                        if (quote != 0) { if (c == quote) quote = 0; }
                        else if (c == '"' || c == '\'') quote = c;
                        else if (c == '>') break;
                    }
                    if (j < n && text[j - 1] == '/' && quote == 0)
                        --depth;
                    i = j;
                }
            }
            return true;
        }
    }

    namespace
    {
        std::unique_ptr<juce::PropertiesFile> openUserSettings()
        {
            juce::PropertiesFile::Options options;
            options.storageFormat = juce::PropertiesFile::storeAsXML;
            options.millisecondsBeforeSaving = 0; // write as soon as a value changes
            // Until the first write, the settings saved before Shambika (only
            // at the default place; tests point the file elsewhere).
            auto file = AmbikaAudioProcessor::userSettingsFile();
            if (file == AmbikaAudioProcessor::defaultUserSettingsFile() && ! file.existsAsFile()
                && AmbikaAudioProcessor::legacyUserSettingsFile().existsAsFile())
                file = AmbikaAudioProcessor::legacyUserSettingsFile();
            return std::make_unique<juce::PropertiesFile> (file, options);
        }

        // Before a write: the folder made, and the old settings copied over
        // first so the write keeps them. The old file is left as it is.
        void prepareUserSettings()
        {
            const auto file = AmbikaAudioProcessor::userSettingsFile();
            file.getParentDirectory().createDirectory();
            if (file == AmbikaAudioProcessor::defaultUserSettingsFile() && ! file.existsAsFile()
                && AmbikaAudioProcessor::legacyUserSettingsFile().existsAsFile())
                AmbikaAudioProcessor::legacyUserSettingsFile().copyFileTo (file);
        }
    }

    juce::File AmbikaAudioProcessor::defaultUserSettingsFile()
    {
       #if defined (AMBIKA_TEST_ISOLATED_PATHS)
        return juce::File (AMBIKA_TEST_DATA_ROOT).getChildFile ("AppData").getChildFile ("Shambika")
            .getChildFile ("Shambika.settings");
       #else
        return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
            .getChildFile ("Shambika")
            .getChildFile ("Shambika.settings");
       #endif
    }

    juce::File AmbikaAudioProcessor::legacyUserSettingsFile()
    {
       #if defined (AMBIKA_TEST_ISOLATED_PATHS)
        return juce::File (AMBIKA_TEST_DATA_ROOT).getChildFile ("AppData").getChildFile ("eureka")
            .getChildFile ("eureka.settings");
       #else
        return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
            .getChildFile ("eureka")
            .getChildFile ("eureka.settings");
       #endif
    }
    juce::File& AmbikaAudioProcessor::userSettingsFile()
    {
        static juce::File file = defaultUserSettingsFile();
        return file;
    }

    namespace
    {
        constexpr const char* kPresetFolderKey = "presetFolder";
    }

    void AmbikaAudioProcessor::setPresetFolder (const juce::File& folder)
    {
        const bool toDefault = folder == juce::File() || folder == PresetManager::defaultDirectory();
        presetManager.setDirectory (toDefault ? PresetManager::defaultDirectory() : folder);
        prepareUserSettings();
        auto settings = openUserSettings();
        if (toDefault)
            settings->removeValue (kPresetFolderKey);
        else
            settings->setValue (kPresetFolderKey, folder.getFullPathName());
    }

    void AmbikaAudioProcessor::loadPresetFolderSetting (const juce::PropertiesFile& settings)
    {
        // Only a full path counts; anything else is the default folder. No
        // file system access: this runs while hosts scan.
        const auto stored = settings.getValue (kPresetFolderKey);
        presetManager.setDirectory (juce::File::isAbsolutePath (stored) ? juce::File (stored)
                                                                        : PresetManager::defaultDirectory());
    }

    void AmbikaAudioProcessor::setEditorZoomHalves (int halves)
    {
        halves = juce::jlimit (2, 6, halves);
        if (editorZoomFactor.exchange (halves) == halves)
            return;
        prepareUserSettings();
        openUserSettings()->setValue ("editorZoomHalves", halves);
    }

    void AmbikaAudioProcessor::setTheme (const juce::String& id)
    {
        const juce::String t = id == "hardware" ? "hardware" : "pixel";
        if (themeSetting == t)
            return;
        themeSetting = t;
        prepareUserSettings();
        auto settings = openUserSettings();
        settings->setValue ("theme", t);
        if (! settings->containsKey ("showKnobValues"))
            showKnobValuesSetting = t == "hardware";
    }

    void AmbikaAudioProcessor::setShowKnobValues (bool show)
    {
        if (showKnobValuesSetting == show)
            return;
        showKnobValuesSetting = show;
        prepareUserSettings();
        openUserSettings()->setValue ("showKnobValues", show);
    }

    namespace
    {
        int hardwareQuarters (int q) { return q >= 8 ? 8 : q >= 6 ? 6 : q >= 4 ? 4 : 3; }
    }

    void AmbikaAudioProcessor::setHardwareZoomQuarters (int quarters)
    {
        quarters = hardwareQuarters (quarters);
        if (hardwareZoomSetting == quarters)
            return;
        hardwareZoomSetting = quarters;
        prepareUserSettings();
        openUserSettings()->setValue ("hardwareZoomQuarters", quarters);
    }

    namespace
    {
        constexpr const char* kPresetSortKey = "presetSort";
        int presetSortOf (const juce::PropertiesFile& settings) { return juce::jlimit (0, 5, settings.getIntValue (kPresetSortKey, 0)); }
    }

    void AmbikaAudioProcessor::setDefaultCard (int stored)
    {
        stored = juce::jlimit (0, kNumVoiceCards - 1, stored);
        if (defaultCard() == stored)
            return;
        defaultCardSetting = stored;
        prepareUserSettings();
        openUserSettings()->setValue ("defaultCard", stored);
    }

    void AmbikaAudioProcessor::setLoadsPresetCards (bool on)
    {
        if (loadsPresetCards() == on)
            return;
        presetCardsSetting = on;
        prepareUserSettings();
        openUserSettings()->setValue ("presetCards", on);
    }

    void AmbikaAudioProcessor::setPresetSortOrder (int order)
    {
        order = juce::jlimit (0, 5, order);
        if (presetSortSetting == order)
            return;
        presetSortSetting = order;
        prepareUserSettings();
        openUserSettings()->setValue (kPresetSortKey, order);
    }

    void AmbikaAudioProcessor::setBoolParameter (const juce::String& id, bool on)
    {
        if (auto* parameter = state.getParameter (id))
        {
            if ((parameter->getValue() >= 0.5f) == on)
                return;
            parameter->beginChangeGesture();
            parameter->setValueNotifyingHost (on ? 1.0f : 0.0f);
            parameter->endChangeGesture();
        }
    }

    void AmbikaAudioProcessor::setAllVoicesOnPart1 (bool on)
    {
        // Choosing the other layout applies it now; clicking the lit option
        // leaves the song's routing alone.
        if (on == allVoicesOnPart1())
            return;
        setBoolParameter (kAllVoicesOnPart1Id, on);
        presetManager.applyLayout (presetManager.initLayoutAllOnPart1());
    }

    uint32_t AmbikaAudioProcessor::extrasMask() const
    {
        const bool master = extrasMasterOn();
        if (! master)
            return extraSwitch (AdditionId::MixOnly) ? additionBit (AdditionId::MixOnly) : 0u;
        uint32_t mask = 0;
        for (int i = 0; i < kNumAdditions; ++i)
            if (extraSwitch (additionAt (i)) && page_model::extraOffered (additionAt (i)))
                mask |= additionBit (additionAt (i));
        return mask;
    }

    void AmbikaAudioProcessor::setExtrasMaster (bool on) { setBoolParameter (kExtrasMasterId, on); }

    void AmbikaAudioProcessor::setExtra (AdditionId id, bool on) { setBoolParameter (additionHostId (id), encodeAdditionFlag (id, on)); }

    void AmbikaAudioProcessor::setAllExtras (bool on)
    {
        // HARDWARE clears every flag, but leaves BYPASS ALL disengaged.
        if (! on) setExtrasMaster (false);
        for (int i = 0; i < kNumAdditions; ++i)
            setExtra (additionAt (i), on);
        setExtrasMaster (true);
    }

    ExtrasDefaults AmbikaAudioProcessor::extrasDefaults() const
    {
        return readExtrasDefaults (*openUserSettings());
    }

    void AmbikaAudioProcessor::saveExtrasAsDefault()
    {
        ExtrasDefaults d;
        d.master = extrasMasterOn();
        for (int i = 0; i < kNumAdditions; ++i)
            d.flags[(size_t) i] = extraSwitch (additionAt (i));
        d.allVoicesOnPart1 = allVoicesOnPart1();
        prepareUserSettings();
        writeExtrasDefaults (*openUserSettings(), d);
    }

    bool AmbikaAudioProcessor::applyOversampling (int factor, bool saveAsDefault)
    {
        factor = factor >= 4 ? 4 : 2;
        // All editors in this process share the user default. Project recall changes only this instance.
        static std::atomic<uint64_t> latestDefaultRequest { 0 };
        uint64_t request, defaultRequest = 0;
        double hostRate;
        bool alreadyApplied;
        {
            const juce::ScopedLock transaction (programTransaction);
            const juce::ScopedLock lock (getCallbackLock());
            request = ++oversamplingRequest;  // A no-op also supersedes an unfinished switch.
            if (saveAsDefault)
                defaultRequest = ++latestDefaultRequest;
            const auto current = engine->oversampling_state();
            hostRate = current.hostSampleRate;
            alreadyApplied = current.factor == factor;
        }

        if (saveAsDefault)
        {
            static juce::CriticalSection defaultWriteLock;
            const juce::ScopedLock lock (defaultWriteLock);
            if (defaultRequest == latestDefaultRequest.load())
            {
                prepareUserSettings();
                openUserSettings()->setValue ("oversampling", factor);
            }
        }
        if (alreadyApplied)
            return false;

        for (;;)
        {
#if defined(AMBIKA_TEST_ROOT_MAILBOX)
            if (oversamplingPreparationHook)
                oversamplingPreparationHook (oversamplingPreparationContext, factor, hostRate);
#endif
            auto prepared = ambika::plugin::Engine::PrepareOversampling (factor, hostRate);
            if (! prepared)
                return false;
            {
                const juce::ScopedLock transaction (programTransaction);
                const juce::ScopedLock lock (getCallbackLock());
                if (request != oversamplingRequest)
                    return false;
                if (engine->InstallPreparedOversampling (factor, prepared))
                {
                    oversamplingSetting.store (factor);
                    return true;
                }
                // The host changed its sample rate while the converter was being built.
                hostRate = engine->oversampling_state().hostSampleRate;
            }
        }
    }

    void AmbikaAudioProcessor::publishEngineLatency()
    {
        int latency;
        {
            const juce::ScopedLock lock (getCallbackLock());
            if (publishingEngineLatency)
                return;
            publishingEngineLatency = true;
            latency = engine->latency_samples();
        }
        for (;;)
        {
            // Host listeners may re-enter. One publisher drains any changes made during notification.
            setLatencySamples (latency);
            const juce::ScopedLock lock (getCallbackLock());
            const int current = engine->latency_samples();
            if (latency == current)
            {
                publishingEngineLatency = false;
                return;
            }
            latency = current;
        }
    }

    void AmbikaAudioProcessor::setOversampling (int factor)
    {
        if (applyOversampling (factor, true))
            publishEngineLatency();
    }

    void AmbikaAudioProcessor::setColours (juce::uint32 display, juce::uint32 led, bool save)
    {
        displayColourSetting = display & 0xffffff;
        ledColourSetting = led & 0xffffff;
        if (! save)
            return;
        const auto hex = [] (juce::uint32 c) { return c == 0 ? juce::String() : juce::String::toHexString ((int) c); };
        prepareUserSettings();
        auto settings = openUserSettings();
        settings->setValue ("displayColour", hex (displayColourSetting));
        settings->setValue ("ledColour", hex (ledColourSetting));
    }

    // The main mix, then one optional stereo output per voice card (off
    // until the host or the user enables it). The standalone app only has
    // the main output.
    juce::AudioProcessor::BusesProperties AmbikaAudioProcessor::makeBuses()
    {
        auto buses = BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true);
        if (juce::PluginHostType::getPluginLoadedAs() != juce::AudioProcessor::wrapperType_Standalone)
            for (int v = 0; v < kNumVoices; ++v)
                buses = buses.withOutput ("Voice " + juce::String (v + 1), juce::AudioChannelSet::stereo(), false);
        return buses;
    }

    AmbikaAudioProcessor::AmbikaAudioProcessor()
        : AudioProcessor (makeBuses()),
          state (*this, nullptr, "AmbikaState", createParameterLayout()),
          engine (std::make_unique<ambika::plugin::Engine>())
    {
        editorZoomFactor = juce::jlimit (2, 6, openUserSettings()->getIntValue ("editorZoomHalves", 4));
        oversamplingSetting = openUserSettings()->getIntValue ("oversampling", 2) >= 4 ? 4 : 2;
        displayColourSetting = (juce::uint32) openUserSettings()->getValue ("displayColour").getHexValue32() & 0xffffff;
        ledColourSetting = (juce::uint32) openUserSettings()->getValue ("ledColour").getHexValue32() & 0xffffff;
        themeSetting = openUserSettings()->getValue ("theme", "pixel") == "hardware" ? "hardware" : "pixel";
        showKnobValuesSetting = openUserSettings()->getBoolValue ("showKnobValues", themeSetting == "hardware");
        {
            // Older settings saved half steps (2, 3, 4) as "hardwareZoomHalves".
            const auto settings = openUserSettings();
            hardwareZoomSetting = settings->containsKey ("hardwareZoomQuarters")
                                      ? hardwareQuarters (settings->getIntValue ("hardwareZoomQuarters", 4))
                                      : hardwareQuarters (2 * settings->getIntValue ("hardwareZoomHalves", 2));
            presetSortSetting = presetSortOf (*settings);
            defaultCardSetting = juce::jlimit (0, kNumVoiceCards - 1, settings->getIntValue ("defaultCard", 0));
            presetCardsSetting = settings->getBoolValue ("presetCards", false);
            loadPresetFolderSetting (*settings);
        }
        rawExtrasMaster = state.getRawParameterValue (kExtrasMasterId);
        for (int i = 0; i < kNumAdditions; ++i)
            if (additionOffered (additionAt (i)))
                rawExtras[(size_t) i] = state.getRawParameterValue (additionHostId (additionAt (i)));
        rawAllVoicesOnPart1 = state.getRawParameterValue (kAllVoicesOnPart1Id);
        // New instances: the EXTRAS switches and the layout option as the
        // user's default.
        presetManager.extrasDefaults = [this] { return extrasDefaults(); };
        presetManager.presetCardsLoad = [this] { return loadsPresetCards(); };
        presetManager.defaultCard = [this] { return defaultCard(); };
        presetManager.fitDefaultCards();  // a new instance: the default card on every voice
        {
            const auto defaults = extrasDefaults();
            for (const auto& id : extrasHostIds())
                if (bool on = false; defaults.valueOf (id, on))
                    if (auto* parameter = state.getParameter (id))
                        parameter->setValueNotifyingHost (on ? 1.0f : 0.0f);
        }
        if (presetManager.initLayoutAllOnPart1())
            presetManager.applyLayout (true);
        const int count = ambika::plugin::NumParameters();
        for (int part = 0; part < kNumParts; ++part)
        {
            auto& raw = rawParameters[(size_t) part];
            raw.reserve ((size_t) count);
            for (int i = 0; i < count; ++i)
                raw.push_back (state.getRawParameterValue (partParameterId (part, ambika::plugin::GetParameter (i))));
            appliedValues[(size_t) part].assign ((size_t) count, INT_MIN);
            appliedRawValues[(size_t) part].resize ((size_t) count);
            rawKeyRange[(size_t) part] = { state.getRawParameterValue (partKeyLowId (part)),
                                           state.getRawParameterValue (partKeyHighId (part)),
                                           state.getRawParameterValue (partChannelId (part)) };
        }
        {
            // NRPN address map (controller/parameter.cc midi_nrpn_map):
            // 0..103 patch bytes (30, 38, 46 rejected), 104..111 rejected,
            // 112..127 part bytes 0..15, 128..191 the sequence data, 192.. rejected.
            using namespace ambika::plugin;
            nrpnParameter.fill (-1);
            nrpnFlagParameter.fill (-1);
            const auto find = [count] (ambika::plugin::ParameterTarget target, int address)
            {
                for (int i = 0; i < count; ++i)
                    if (GetParameter (i).target == target && GetParameter (i).address == address)
                        return (int16_t) i;
                return (int16_t) -1;
            };
            for (int a = 0; a < 104; ++a)
                if (a != 30 && a != 38 && a != 46)
                    nrpnParameter[(size_t) a] = find (TARGET_PATCH, a);
            constexpr int partBytes[16] = { PART_VOLUME, PART_OCTAVE, PART_TUNING, PART_SPREAD,
                                            PART_RAGA, PART_LEGATO, PART_PORTAMENTO, PART_ARP_MODE,
                                            PART_ARP_DIRECTION, PART_ARP_OCTAVE, PART_ARP_PATTERN,
                                            PART_ARP_DIVIDER, PART_SEQUENCE_LENGTH,
                                            PART_SEQUENCE_LENGTH + 1, PART_SEQUENCE_LENGTH + 2,
                                            PART_POLYPHONY_MODE };
            for (int b = 0; b < 16; ++b)
                nrpnParameter[(size_t) (112 + b)] = find (TARGET_PART, partBytes[b]);
            for (int s = 0; s < 2 * kNumSteps; ++s)
                nrpnParameter[(size_t) (128 + s)] = find (TARGET_PART, PART_SEQ1_STEP + s);
            for (int s = 0; s < kNumSteps; ++s)
            {
                nrpnParameter[(size_t) (160 + 2 * s)] = find (TARGET_PART, PART_PATTERN_NOTE + s);
                nrpnFlagParameter[(size_t) (160 + 2 * s)] = find (TARGET_PART, PART_PATTERN_GATE + s);
                nrpnParameter[(size_t) (161 + 2 * s)] = find (TARGET_PART, PART_PATTERN_VELOCITY + s);
                nrpnFlagParameter[(size_t) (161 + 2 * s)] = find (TARGET_PART, PART_PATTERN_LEGATO + s);
            }
            const auto total = (size_t) (kNumParts * count);
            nrpnTargets = std::make_unique<NrpnTarget[]> (total);
            nrpnRenderTargets.reserve (total);
        }
        for (int voice = 0; voice < kNumVoices; ++voice)
        {
            rawVoiceParts[(size_t) voice] = state.getRawParameterValue (voicePartId (voice));
            rawVoiceOutputs[(size_t) voice] = state.getRawParameterValue (voiceOutputId (voice));
            rawVoiceCards[(size_t) voice] = state.getRawParameterValue (voiceCardId (voice));
            appliedVoiceCards[(size_t) voice] = -1;
        }
        outputGain = state.getRawParameterValue (kOutputGainId);
        outputGainParameter = state.getParameter (kOutputGainId);
        voiceMode = state.getRawParameterValue (kVoiceModeId);
        unison = state.getRawParameterValue (kUnisonId);
        tempo = state.getRawParameterValue (kTempoId);
        grooveTemplate = state.getRawParameterValue (kGrooveTemplateId);
        grooveAmount = state.getRawParameterValue (kGrooveAmountId);
        clockRelease = state.getRawParameterValue (kClockReleaseId);

        partParameterCount = (size_t) count;
        const auto globalIds = PresetManager::multiParameterIds();
        globalParameterCount = (size_t) globalIds.size();
        outputGainTargetIndex = (size_t) kNumParts * partParameterCount + globalParameterCount;
        preparedParameterTouched.assign (outputGainTargetIndex + 1, 0);
        parameterPoints.resize (maxVST3ParameterPoints);
        parameterTargetsByPointer.reserve (preparedParameterTouched.size());
        for (int part = 0; part < kNumParts; ++part)
            for (int k = 0; k < count; ++k)
            {
                const auto id = partParameterId (part, ambika::plugin::GetParameter (k));
                const auto slot = (size_t) part * partParameterCount + (size_t) k;
                if (auto* parameter = state.getParameter (id))
                {
                    nrpnTargets[slot].parameter = parameter;
                    parameterTargetsByPointer.push_back ({ parameter, slot });
                }
            }
        for (int k = 0; k < globalIds.size(); ++k)
            if (auto* parameter = state.getParameter (globalIds[k]))
                parameterTargetsByPointer.push_back ({ parameter, (size_t) kNumParts * partParameterCount + (size_t) k });
        if (outputGainParameter != nullptr)
            parameterTargetsByPointer.push_back ({ outputGainParameter, outputGainTargetIndex });
        std::sort (parameterTargetsByPointer.begin(), parameterTargetsByPointer.end(),
                   [] (const ParameterTarget& a, const ParameterTarget& b)
                   {
                       return std::less<juce::AudioProcessorParameter*> {} (a.parameter, b.parameter);
                   });
        for (int p = 0; p < kNumParts; ++p)
        {
            const auto i = (size_t) p;
            renderFrame.parts[i].resize (rawParameters[i].size());
            captureFrame.parts[i].resize (rawParameters[i].size());
        }
        captureRenderParameters();

        // Engine needs a rate before the host calls prepareToPlay (some hosts
        // query state or open the editor first).
        engine->SetOversampling (oversamplingSetting.load());
        engine->Init (48000.0);
        for (auto& owner : voiceOwners)
            owner = 0;
        for (auto& step : currentSteps)
            step = 0xff;
        startTimer (10);
    }

    AmbikaAudioProcessor::~AmbikaAudioProcessor()
    {
        stopTimer();
#if defined(AMBIKA_HOST_TIMING_TRACE)
        hostTimingTraceCapture.store (false, std::memory_order_release);
        flushHostTimingTrace();
#endif
        if (preparedRenderActive.load (std::memory_order_acquire))
            finishOfflineProcessing();
    }

#if defined(AMBIKA_HOST_TIMING_TRACE)
    void AmbikaAudioProcessor::flushHostTimingTrace()
    {
        // Only flush during the host's quiescent lifecycle.
        if (! hostTimingTrace || hostTimingTrace->count == 0)
            return;

        const juce::File dir ("D:\\000 software projects\\shambika-arp-dropout-170-20261209-evidence\\captures");
        dir.createDirectory();
        const auto host = juce::File::getSpecialLocation (
            juce::File::currentExecutableFile).getFileNameWithoutExtension();
        const auto file = dir.getChildFile (
            "ARP170-" + host + "-" + juce::Uuid().toString() + ".csv");
        std::ofstream out (file.getFullPathName().toStdString(), std::ios::out | std::ios::trunc);
        out.imbue (std::locale::classic());
        if (! out)
            return;

        out << "# diagnostic_only=1,trace_schema=arp170-r1,production_base=ff5a1f6ce1dba9fa9e87c3456b5fe16f1b5df069,records="
            << hostTimingTrace->count << ",dropped=" << hostTimingTrace->dropped << "\n";
        out << "kind,block,frame,segment,native";
        for (int k = 0; k < 12; ++k) out << ",i" << k;
        for (int k = 0; k < 8; ++k) out << ",f" << k;
        out << "\n" << std::setprecision (17);
        for (size_t k = 0; k < hostTimingTrace->count; ++k)
        {
            const auto& r = hostTimingTrace->rows[k];
            out << r.kind << ',' << r.block << ',' << r.frame << ','
                << r.segment << ',' << r.native;
            for (auto v : r.i) out << ',' << v;
            for (auto v : r.f) out << ',' << v;
            out << '\n';
        }
        out.close();
        if (out.good())
        {
            hostTimingTrace->count = 0;
            hostTimingTrace->dropped = 0;
        }
    }
#endif
    void AmbikaAudioProcessor::releaseResources()
    {
#if defined(AMBIKA_HOST_TIMING_TRACE)
        hostTimingTraceCapture.store (false, std::memory_order_release);
        flushHostTimingTrace();
#endif
        noteOnInPreviousBlock = false;
        if (! finishOfflineProcessing())
            return;
        const juce::ScopedLock transaction (programTransaction);
        preparedRenderBank.reset();
        preparedBankReady.store (false, std::memory_order_release);
    }

    void AmbikaAudioProcessor::reset()
    {
        // VST3 setProcessing(false) is followed by the wrapper's explicit
        // finishOfflineProcessing bridge. Do not destroy the active image here:
        // hosts may stop and restart processing without deactivating the unit.
    }

    bool AmbikaAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
    {
        const auto& out = layouts.getMainOutputChannelSet();
        if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
            return false;
        // Voice outputs: off, mono (folded down) or stereo.
        for (int bus = 1; bus < layouts.outputBuses.size(); ++bus)
        {
            const auto& set = layouts.outputBuses.getReference (bus);
            if (! set.isDisabled() && set != juce::AudioChannelSet::mono() && set != juce::AudioChannelSet::stereo())
                return false;
        }
        return layouts.inputBuses.isEmpty() || layouts.getMainInputChannelSet().isDisabled();
    }

    void AmbikaAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
    {
#if defined(AMBIKA_HOST_TIMING_TRACE)
        hostTimingTraceCapture.store (false, std::memory_order_release);
        flushHostTimingTrace();
        hostTimingTrace = std::make_unique<htt::Buffer>();
        hostTimingTraceHasStarted = false;
        hostTimingTraceBlock = 0;
        hostTimingTraceStartFrame = -1;
#endif
        {
            // Host preparation and a live editor switch may overlap. Keep the full engine reset
            // and parameter reapplication together so both use the same rate and voice cards.
            const juce::ScopedLock lock (getCallbackLock());
            engine->Init (sampleRate);
            midiClock.reset (sampleRate);
            sampleClock = 0;
            expectedHostSampleValid = false;
            expectedHostPpqValid = false;
            noteOnInPreviousBlock = false;
            transportSampleRate = sampleRate;
            for (auto& values : appliedValues)
                std::fill (values.begin(), values.end(), INT_MIN);
            appliedRawValid.fill (false);
            appliedVoiceParts.fill (INT_MIN);
            appliedVoiceMode = appliedUnison = -1;
            for (auto& range : appliedKeyRange)
                range.fill (INT_MIN);
            captureRenderParameters();
            applyParameters();
        }

        left.assign ((size_t) juce::jmax (1, samplesPerBlock), 0.0f);
        right.assign (left.size(), 0.0f);
        voiceScratch.assign (left.size() * 2 * kNumVoices, 0.0f);
        gainSmoothed.reset (sampleRate, 0.02);
        gainSmoothed.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (renderFrame.gainDb));
        publishEngineLatency();
    }


    void AmbikaAudioProcessor::beginRenderTransaction()
    {
        if (renderTransactionDepth++ == 0)
        {
            renderParameterEpoch.fetch_add (1, std::memory_order_relaxed);
            // Publish the odd marker before any subsequent atomic payload write.
            std::atomic_thread_fence (std::memory_order_release);
        }
    }

    void AmbikaAudioProcessor::endRenderTransaction()
    {
        jassert (renderTransactionDepth > 0);
        if (--renderTransactionDepth == 0)
            renderParameterEpoch.fetch_add (1, std::memory_order_release);
    }



    void AmbikaAudioProcessor::publishPreparedRender() noexcept
    {
        // Audio is the only writer after initial preparation. Never wait for
        // the UI/host: one serialized reader can pin at most one of three slots.
        const int previous=preparedPublished.load(std::memory_order_acquire);
        for(int i=0;i<(int)preparedPublications.size();++i)
        {
            if(i==previous) continue;
            auto& dst=preparedPublications[(size_t)i];
            unsigned free=0;
            if(!dst.owned.compare_exchange_strong(free,1,std::memory_order_acq_rel)) continue;
            const auto copyImage=[](const MidiParameterImage& from,MidiParameterImage& to)
            {
                for(size_t p=0;p<kNumParts;++p)
                    std::copy(from.parts[p].begin(),from.parts[p].end(),to.parts[p].begin());
                std::copy(from.globals.begin(),from.globals.end(),to.globals.begin());
            };
            copyImage(preparedImage,dst.image);
            copyImage(observedImage,dst.observed);
            dst.commit.partAddresses=preparedCommit.partAddresses;
            dst.commit.multiAddress=preparedCommit.multiAddress;
            for(size_t p=0;p<kNumParts;++p)
            {
                const auto& from=preparedCommit.partBaselines[p];
                auto& to=dst.commit.partBaselines[p];
                std::copy(from.values.begin(),from.values.end(),to.values.begin());
                to.filters=from.filters;
            }
            copyImage(preparedCommit.multiBaseline,dst.commit.multiBaseline);
            dst.epoch=preparedEpoch;
            preparedPublished.store(i,std::memory_order_release);
            dst.owned.store(0,std::memory_order_release);
            return;
        }
    }

    bool AmbikaAudioProcessor::copyPreparedRender(MidiParameterImage& image,
        MidiParameterImage& observed,PreparedMidiCommit& commit,uint64_t& epoch)
    {
        // Caller holds programTransaction, serializing readers and lifecycle.
        // Only this non-audio reader may retry. A pinned slot remains intact
        // even if newer snapshots are published concurrently.
        for(;;)
        {
            const int index=preparedPublished.load(std::memory_order_acquire);
            if(index<0) return false;
            auto& src=preparedPublications[(size_t)index];
            unsigned free=0;
            if(!src.owned.compare_exchange_strong(free,1,std::memory_order_acq_rel))
            {
                std::this_thread::yield();
                continue;
            }
            const juce::ScopeGuard release{[&]{src.owned.store(0,std::memory_order_release);}};
            // If the slot was recycled between reading the index and pinning
            // it, the ownership CAS still guarantees a complete newer frame.
            image=src.image;
            observed=src.observed;
            commit=src.commit;
            epoch=src.epoch;
            return true;
        }
    }

    bool AmbikaAudioProcessor::preparePreparedMidiStorageLocked()
    {
        // This control-thread lifecycle boundary may replace the bank.
        // An active render retains its immutable generation; do not publish
        // or destroy banks in processBlock or in a folder-setting callback.
        if (! preparedRenderBank || preparedRenderBank->sourceRevision() != presetManager.midiBankRevision())
        {
            preparedBankReady.store (false, std::memory_order_release);
            bool current = false;
            for (int attempt = 0; attempt < 3; ++attempt)
            {
                auto replacement = presetManager.prepareMidiBank();
                if (! replacement) return false;
                if (replacement->sourceRevision() != presetManager.midiBankRevision())
                    continue;
                preparedRenderBank = std::move (replacement);
                current = true;
                break;
            }
            if (! current) return false;
        }

        const auto ids = PresetManager::multiParameterIds();
        if (preparedGlobalParams.size() != (size_t) ids.size())
        {
            preparedGlobalParams.clear();
            preparedGlobalRaw.clear();
            preparedGlobalParams.reserve ((size_t) ids.size());
            preparedGlobalRaw.reserve ((size_t) ids.size());
            for (const auto& id : ids)
            {
                auto* parameter = state.getParameter (id);
                auto* raw = state.getRawParameterValue (id);
                if (parameter == nullptr || raw == nullptr)
                    return false;
                preparedGlobalParams.push_back (parameter);
                preparedGlobalRaw.push_back (raw);
            }
        }

        preparedImage = presetManager.captureMidiParameterImage();
        observedImage = preparedImage;
        preparedCommit.clearAddresses();
        preparedCommit.multiBaseline = preparedImage;
        for (size_t p = 0; p < kNumParts; ++p)
            preparedCommit.partBaselines[p].values.resize (preparedImage.parts[p].size());
        capturedGlobals.resize (preparedGlobalParams.size());
        for (size_t k = 0; k < capturedGlobals.size(); ++k)
            capturedGlobals[k] = preparedGlobalParams[k]->convertTo0to1 (preparedGlobalRaw[k]->load());
        preparedOutputGain = outputGainParameter != nullptr ? outputGainParameter->getValue() : 0.f;
        observedOutputGain = preparedOutputGain;
        preparedObserved = false;
        preparedEpoch = renderParameterEpoch.load (std::memory_order_acquire);
        preparedPublished.store (-1, std::memory_order_relaxed);
        for (auto& slot : preparedPublications)
        {
            slot.image = preparedImage;
            slot.observed = observedImage;
            slot.commit = preparedCommit;
            slot.epoch = preparedEpoch;
            slot.owned.store (0, std::memory_order_relaxed);
        }
        publishPreparedRender();
        preparedBankReady.store (true, std::memory_order_release);
        return true;
    }

    bool AmbikaAudioProcessor::prepareOfflineMidiBank() noexcept
    {
        try
        {
            const juce::ScopedLock transaction (programTransaction);
            if (preparedRenderActive.load (std::memory_order_acquire))
                return true;
            if (preparedBankReady.load (std::memory_order_acquire) && preparedRenderBank
                && preparedRenderBank->sourceRevision() == presetManager.midiBankRevision())
                return true;
            if (! preparePreparedMidiStorageLocked())
            {
                preparedRenderBank.reset();
                preparedBankReady.store (false, std::memory_order_release);
                offlinePreparationUnavailable.store (true, std::memory_order_release);
                return false;
            }
            offlinePreparationUnavailable.store (false, std::memory_order_release);
            return true;
        }
        catch (...)
        {
            preparedRenderBank.reset();
            preparedBankReady.store (false, std::memory_order_release);
            offlinePreparationUnavailable.store (true, std::memory_order_release);
            return false;
        }
    }

    bool AmbikaAudioProcessor::beginOfflineProcessing() noexcept
    {
        if (! prepareOfflineMidiBank())
            return false;
        try
        {
            return beginPreparedMidiRender();
        }
        catch (...)
        {
            offlinePreparationUnavailable.store (true, std::memory_order_release);
            return false;
        }
    }

    bool AmbikaAudioProcessor::finishOfflineProcessing() noexcept
    {
        try
        {
            if (preparedRenderActive.load (std::memory_order_acquire))
            {
                const auto result = commitPreparedMidiRender();
                if (! result.wasOk())
                {
                    offlinePreparationUnavailable.store (true, std::memory_order_release);
                    return false;
                }
            }
            else if (offlineTransitionPending.exchange (false, std::memory_order_acq_rel))
            {
                const juce::ScopedLock transaction (programTransaction);
                advanceMidiGeneration (false);
                finishMidiGeneration();
            }
            offlinePreparationUnavailable.store (false, std::memory_order_release);
            return true;
        }
        catch (...)
        {
            offlinePreparationUnavailable.store (true, std::memory_order_release);
            return false;
        }
    }

    bool AmbikaAudioProcessor::beginPreparedMidiRender()
    {
        if (! prepareOfflineMidiBank())
            return false;
        const juce::ScopedLock transaction (programTransaction);
        if (preparedRenderActive.load())
            return false;
        // This lifecycle entry runs with processing stopped. Seed the prepared
        // image and its host observation with any preceding live edits.
        publishNrpnToHost();
        if (! preparePreparedMidiStorageLocked())
            return false;

        // Preserve a root selector announced before setProcessing(true), but
        // invalidate older asynchronous FIFO deliveries from the realtime path.
        rootMailbox.beginPreparedGeneration();

        preparedRenderActive.store (true, std::memory_order_release);
        offlineTransitionPending.store (true, std::memory_order_release);
        offlinePreparationUnavailable.store (false, std::memory_order_release);
        return true;
    }
    void AmbikaAudioProcessor::endPreparedMidiRender()
    {
        const juce::ScopedLock transaction (programTransaction);
        preparedRenderActive.store(false, std::memory_order_release);
        advanceMidiGeneration(false);
        finishMidiGeneration();
        preparedPublished.store(-1,std::memory_order_release);
        preparedRenderBank.reset();
        preparedBankReady.store (false, std::memory_order_release);
        offlineTransitionPending.store (false, std::memory_order_release);
        offlinePreparationUnavailable.store (false, std::memory_order_release);
        preparedObserved = false;
    }

    juce::Result AmbikaAudioProcessor::commitPreparedMidiRender()
    {
        const juce::ScopedLock transaction(programTransaction);
        if(!preparedRenderActive.load()) return juce::Result::fail("No prepared render session");
        // The no-allocation offline transition may have inherited a live edit.
        // Reconcile its host mirror before comparing the final prepared image.
        publishNrpnToHost();
        if(captureRenderParameters()) mergePreparedHostFrame();
        beginRenderTransaction();
        const juce::ScopeGuard finish{[this]{endRenderTransaction();}};
        const auto result=presetManager.commitPreparedMidiState (*preparedRenderBank, preparedImage, observedImage, preparedCommit);
        if(result.wasOk()) endPreparedMidiRender();
        return result;
    }

    void AmbikaAudioProcessor::mergePreparedHostFrame()
    {
        const auto epoch = acceptedRenderEpoch;
        // A completed state replacement wins over the whole local image.
        // Explicit VST3 points are excluded here and replayed at their offsets.
        const bool reset = ! preparedObserved || epoch != preparedEpoch;
        if (reset)
            preparedCommit.clearAddresses();
        for (size_t p = 0; p < kNumParts; ++p)
            for (size_t k = 0; k < preparedImage.parts[p].size(); ++k)
            {
                const int value = toEngineValue (ambika::plugin::GetParameter ((int) k), renderFrame.parts[p][k]);
                const size_t target = p * partParameterCount + k;
                if (target >= preparedParameterTouched.size() || ! preparedParameterTouched[target])
                    if (reset || value != observedImage.parts[p][k])
                        preparedImage.parts[p][k] = value;
                observedImage.parts[p][k] = value;
            }
        const size_t globalBase = (size_t) kNumParts * partParameterCount;
        for (size_t k = 0; k < capturedGlobals.size(); ++k)
        {
            const float value = capturedGlobals[k];
            const size_t target = globalBase + k;
            if (target >= preparedParameterTouched.size() || ! preparedParameterTouched[target])
                if (reset || value != observedImage.globals[k])
                    preparedImage.globals[k] = value;
            observedImage.globals[k] = value;
        }
        if (outputGainTargetIndex >= preparedParameterTouched.size()
            || ! preparedParameterTouched[outputGainTargetIndex])
            if (reset || capturedOutputGain != observedOutputGain)
                preparedOutputGain = capturedOutputGain;
        observedOutputGain = capturedOutputGain;
        preparedObserved = true;
        preparedEpoch = epoch;
    }
    void AmbikaAudioProcessor::projectPreparedFrame()
    {
        const auto raw = [&](size_t index)
        {
            return preparedGlobalParams[index]->convertFrom0to1(preparedImage.globals[index]);
        };
        const auto choice = [&](size_t index) { return juce::roundToInt(raw(index)); };
        for (size_t p = 0; p < kNumParts; ++p)
            for (size_t k = 0; k < preparedImage.parts[p].size(); ++k)
            {
                const auto& info = ambika::plugin::GetParameter((int)k);
                const int value = preparedImage.parts[p][k];
                renderFrame.parts[p][k] = (float)(info.choices != nullptr ? value - info.min_value : value);
            }
        renderFrame.mode = choice(0);
        renderFrame.unison = choice(1);
        renderFrame.bpm = raw(2);
        renderFrame.groove = choice(3);
        renderFrame.grooveDepth = choice(4);
        renderFrame.release = choice(5);
        for (size_t v = 0; v < kNumVoices; ++v)
        {
            const auto base = 6 + 3*v;
            renderFrame.owners[v] = choice(base);
            renderFrame.outputs[v] = choice(base+1);
            renderFrame.cards[v] = choice(base+2);
        }
        constexpr size_t rangeBase = 6 + 3*kNumVoices;
        for (size_t p = 0; p < kNumParts; ++p)
            for(size_t k=0; k<3; ++k) renderFrame.ranges[p][k] = choice(rangeBase+3*p+k);
        constexpr size_t extrasBase = rangeBase + 3*kNumParts;
        renderFrame.extras = 0;
        const bool master = raw(extrasBase) >= .5f;
        size_t index = extrasBase + 1;
        for (int k=0; k<kNumAdditions; ++k)
        {
            const auto id = additionAt(k);
            if (! additionOffered(id)) continue;
            const bool on = decodeAdditionFlag (id, raw(index++) >= .5f);
            if (on && (master || id == AdditionId::MixOnly)) renderFrame.extras |= additionBit(id);
        }
        renderFrame.gainDb = (renderFrame.extras & additionBit(AdditionId::OutputGain))
            ? (outputGainParameter != nullptr ? outputGainParameter->convertFrom0to1 (preparedOutputGain)
                                              : outputGain->load (std::memory_order_relaxed))
            : 0.f;
    }

    void AmbikaAudioProcessor::activatePreparedMidiRenderNoAlloc() noexcept
    {
        if (! preparedBankReady.load (std::memory_order_acquire) || ! preparedRenderBank)
        {
            offlinePreparationUnavailable.store (true, std::memory_order_release);
            return;
        }
        for (size_t p = 0; p < kNumParts; ++p)
        {
            if (preparedImage.parts[p].size() != renderFrame.parts[p].size()
                || observedImage.parts[p].size() != renderFrame.parts[p].size())
            {
                offlinePreparationUnavailable.store (true, std::memory_order_release);
                return;
            }
            for (size_t k = 0; k < renderFrame.parts[p].size(); ++k)
            {
                const int value = toEngineValue (ambika::plugin::GetParameter ((int) k), renderFrame.parts[p][k]);
                preparedImage.parts[p][k] = value;
                observedImage.parts[p][k] = value;
            }
        }
        if (preparedImage.globals.size() != preparedGlobalParams.size()
            || observedImage.globals.size() != preparedGlobalParams.size()
            || capturedGlobals.size() != preparedGlobalParams.size())
        {
            offlinePreparationUnavailable.store (true, std::memory_order_release);
            return;
        }
        for (size_t k = 0; k < preparedGlobalParams.size(); ++k)
        {
            const float value = preparedGlobalParams[k]->convertTo0to1 (preparedGlobalRaw[k]->load());
            preparedImage.globals[k] = value;
            observedImage.globals[k] = value;
            capturedGlobals[k] = value;
        }
        preparedOutputGain = outputGainParameter != nullptr ? outputGainParameter->getValue() : 0.f;
        observedOutputGain = preparedOutputGain;
        preparedCommit.clearAddresses();
        for (size_t p = 0; p < kNumParts; ++p)
        {
            if (preparedCommit.partBaselines[p].values.size() != preparedImage.parts[p].size())
            {
                offlinePreparationUnavailable.store (true, std::memory_order_release);
                return;
            }
            std::copy (preparedImage.parts[p].begin(), preparedImage.parts[p].end(),
                       preparedCommit.partBaselines[p].values.begin());
        }
        for (size_t p = 0; p < kNumParts; ++p)
        {
            std::copy (preparedImage.parts[p].begin(), preparedImage.parts[p].end(),
                       preparedCommit.multiBaseline.parts[p].begin());
        }
        std::copy (preparedImage.globals.begin(), preparedImage.globals.end(),
                   preparedCommit.multiBaseline.globals.begin());
        preparedObserved = true;
        preparedEpoch = acceptedRenderEpoch;
        preparedPublished.store (-1, std::memory_order_relaxed);
        for (auto& slot : preparedPublications)
        {
            slot.image = preparedImage;
            slot.observed = observedImage;
            slot.commit = preparedCommit;
            slot.epoch = preparedEpoch;
            slot.owned.store (0, std::memory_order_relaxed);
        }
        publishPreparedRender();
        preparedRenderActive.store (true, std::memory_order_release);
    }

    void AmbikaAudioProcessor::beginVST3ParameterChanges (bool flush) noexcept
    {
        currentParameterBatchIsFlush = flush;
        if (! flush)
        {
            const auto pending = pendingFlushPointCount.load (std::memory_order_acquire);
            parameterPointCount.store (pending, std::memory_order_release);
        }
    }

    void AmbikaAudioProcessor::addVST3ParameterPoint (juce::AudioProcessorParameter* parameter,
                                                       float normalizedValue,
                                                       int sampleOffset) noexcept
    {
        if (parameter == nullptr || ! std::isfinite (normalizedValue))
            return;
        const auto found = std::lower_bound (
            parameterTargetsByPointer.begin(), parameterTargetsByPointer.end(), parameter,
            [] (const ParameterTarget& target, const juce::AudioProcessorParameter* value)
            {
                return std::less<const juce::AudioProcessorParameter*> {} (target.parameter, value);
            });
        if (found == parameterTargetsByPointer.end() || found->parameter != parameter)
            return;
        auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (parameter);
        if (ranged == nullptr)
            return;

        const auto count = parameterPointCount.load (std::memory_order_relaxed);
        if (count >= maxVST3ParameterPoints)
        {
            parameterPointOverflow.store (true, std::memory_order_release);
            return;
        }
        parameterPoints[count] = { found->targetIndex, ranged, juce::jlimit (0.f, 1.f, normalizedValue),
                                   juce::jlimit (0, INT_MAX, currentParameterBatchIsFlush ? 0 : sampleOffset),
                                   nextParameterPointSequence++, renderParameterEpoch.load (std::memory_order_acquire) };
        parameterPointCount.store (count + 1, std::memory_order_release);
        if (currentParameterBatchIsFlush)
            pendingFlushPointCount.store (count + 1, std::memory_order_release);
    }

    void AmbikaAudioProcessor::clearVST3ParameterPoints() noexcept
    {
        parameterPointCount.store (0, std::memory_order_release);
        pendingFlushPointCount.store (0, std::memory_order_release);
        parameterPointOverflow.store (false, std::memory_order_release);
        std::fill (preparedParameterTouched.begin(), preparedParameterTouched.end(), (uint8_t) 0);
    }

    bool AmbikaAudioProcessor::applyVST3ParameterPointsAt (int sampleOffset,
                                                            size_t& index,
                                                            size_t count) noexcept
    {
        bool changed = false;
        const size_t partTargets = (size_t) kNumParts * partParameterCount;
        while (index < count && parameterPoints[index].sampleOffset == sampleOffset)
        {
            const auto& point = parameterPoints[index++];
            if (point.projectEpoch != acceptedRenderEpoch
                || renderParameterEpoch.load (std::memory_order_acquire) != acceptedRenderEpoch
                || (acceptedRenderEpoch & 1u) != 0
                || point.parameter == nullptr || point.targetIndex >= preparedParameterTouched.size())
                continue;
            const auto target = point.targetIndex;
            if (target < partTargets)
            {
                const size_t part = target / partParameterCount;
                const size_t parameterIndex = target % partParameterCount;
                const auto& info = ambika::plugin::GetParameter ((int) parameterIndex);
                const float raw = point.parameter->convertFrom0to1 (point.normalizedValue);
                preparedImage.parts[part][parameterIndex] = toEngineValue (info, raw);
            }
            else if (target < outputGainTargetIndex)
            {
                const size_t globalIndex = target - partTargets;
                if (globalIndex < preparedImage.globals.size())
                    preparedImage.globals[globalIndex] = point.normalizedValue;
            }
            else if (target == outputGainTargetIndex)
                preparedOutputGain = point.normalizedValue;
            changed = true;
        }
        return changed;
    }
    bool AmbikaAudioProcessor::applyPreparedProgram (uint8_t channel, uint8_t slot,
                                                     std::optional<MidiRootMailbox::Epoch> claimedRootEpoch)
    {
        const auto selection = rootMailbox.snapshot();
        const auto epoch = MidiRootMailbox::generation (selection);
        if ((epoch & 1u) || !receivesPrograms() || (claimedRootEpoch && *claimedRootEpoch != epoch))
            return false;
        // Publishing the root already set its selector. Only a new raw MIDI
        // event may select a slot here, and only within its original epoch.
        if (!claimedRootEpoch && channel == 0 && !rootMailbox.selectRawSlot (epoch, slot))
            return false;
        const auto bank = (int) MidiRootMailbox::bank (selection);
        const auto* payload = preparedRenderBank->lookup(bank,slot);
        if (!payload) return false;
        uint8_t mask = 0;
        for (size_t p=0;p<kNumParts;++p)
        {
            const auto receive=renderFrame.ranges[p][2];
            if (!receive || receive==channel+1) mask |= (uint8_t)(1u<<p);
        }
        if (!payload->multi && !mask) return false;
        if (!PresetManager::applyPreparedMidiSlot(*payload,mask,preparedImage,loadsPresetCards())) return false;
        projectPreparedFrame();
        const int address=bank*PreparedMidiBank::slotsPerBank+slot;
        for(size_t p=0;p<kNumParts;++p)
        {
            if(!payload->multi && !(mask&(1u<<p))) continue;
            preparedCommit.partAddresses[p]=address;
            auto& baseline=preparedCommit.partBaselines[p];
            std::copy(preparedImage.parts[p].begin(),preparedImage.parts[p].end(),baseline.values.begin());
            for(size_t v=0;v<kNumVoices;++v)
                baseline.filters[v]={renderFrame.owners[v]==(int)p+1?1:0,renderFrame.cards[v]};
        }
        if(payload->multi)
        {
            preparedCommit.multiAddress=address;
            for(size_t p=0;p<kNumParts;++p)
                std::copy(preparedImage.parts[p].begin(),preparedImage.parts[p].end(),preparedCommit.multiBaseline.parts[p].begin());
            std::copy(preparedImage.globals.begin(),preparedImage.globals.end(),preparedCommit.multiBaseline.globals.begin());
        }
        applyParameters();
        return true;
    }

    bool AmbikaAudioProcessor::captureRenderParameters()
    {
        const auto epoch = renderParameterEpoch.load (std::memory_order_acquire);
        if (epoch & 1u)
            return false;

        auto& f = captureFrame;
        const auto read = [] (const std::atomic<float>* p)
        {
            return p->load (std::memory_order_relaxed);
        };
        const auto choice = [&] (const std::atomic<float>* p)
        {
            return juce::roundToInt (read (p));
        };
        for (int v = 0; v < kNumVoices; ++v)
        {
            const auto i = (size_t) v;
            f.owners[i] = choice (rawVoiceParts[i]);
            f.outputs[i] = choice (rawVoiceOutputs[i]);
            f.cards[i] = choice (rawVoiceCards[i]);
        }
        for (int p = 0; p < kNumParts; ++p)
        {
            const auto i = (size_t) p;
            for (size_t k = 0; k < rawParameters[i].size(); ++k)
                f.parts[i][k] = read (rawParameters[i][k]);
            for (size_t k = 0; k < 3; ++k)
                f.ranges[i][k] = choice (rawKeyRange[i][k]);
        }
        f.extras = extrasMask();
        f.mode = choice (voiceMode);
        f.unison = choice (unison);
        f.bpm = read (tempo);
        f.groove = choice (grooveTemplate);
        f.grooveDepth = choice (grooveAmount);
        f.release = choice (clockRelease);
        f.gainDb = (f.extras & additionBit (AdditionId::OutputGain)) ? read (outputGain) : 0.f;
        capturedOutputGain = outputGainParameter != nullptr
            ? outputGainParameter->convertTo0to1 (read (outputGain)) : 0.f;

        if (preparedRenderActive.load(std::memory_order_relaxed))
            for (size_t k=0;k<capturedGlobals.size();++k)
                capturedGlobals[k]=preparedGlobalParams[k]->convertTo0to1(read(preparedGlobalRaw[k]));

        // A live edit updates the parameter itself immediately. Its APVTS raw
        // mirror catches up when listeners run. Follow only the edited targets
        // during that interval, including any intervening host parameter write.
        for (size_t n = nrpnRenderTargets.size(); n > 0; --n)
        {
            const auto slot = nrpnRenderTargets[n - 1];
            auto& target = nrpnTargets[slot];
            target.outputOffset = NrpnTarget::untouched;
            auto& raw = f.parts[slot / partParameterCount][slot % partParameterCount];
            const auto current = target.parameter->convertFrom0to1 (target.parameter->getValue());
            if (juce::exactlyEqual (raw, current))
            {
                target.following = false;
                nrpnRenderTargets[n - 1] = nrpnRenderTargets.back();
                nrpnRenderTargets.pop_back();
            }
            else
                raw = current;
        }

        // Pair with the writer's release fence if any sampled atomic value
        // came from an in-flight transaction. The epoch check then rejects
        // that frame. A completed writer also changes the epoch. The raw
        // parameters themselves are atomic; no concurrent non-atomic reads.
        std::atomic_thread_fence (std::memory_order_acquire);
        if (renderParameterEpoch.load (std::memory_order_relaxed) != epoch) return false;
        std::swap (renderFrame, captureFrame);
        acceptedRenderEpoch = epoch;
        return true;
    }

    void AmbikaAudioProcessor::applyParameters()
    {
        // Voice assignment first, so that patch values reach the right voices.
        bool assignmentChanged = false;
        uint8_t voiceParts[kNumVoices];
        for (int v = 0; v < kNumVoices; ++v)
        {
            // Choice index: 0 = off, 1..6 = part.
            const int owner = renderFrame.owners[(size_t) v];
            voiceParts[v] = owner == 0 ? ambika::plugin::kNoPart : (uint8_t) (owner - 1);
            if (owner != appliedVoiceParts[(size_t) v])
            {
                appliedVoiceParts[(size_t) v] = owner;
                assignmentChanged = true;
            }
        }
        if (assignmentChanged)
            engine->SetVoiceAssignment (voiceParts);

        // Filter cards. Choice index: SVF, 4P, SMR4, SMR4 with the 2-pole
        // jumper. Legacy mode/flavour values are not sent to the engine.
        for (int v = 0; v < kNumVoices; ++v)
        {
            const int card = renderFrame.cards[(size_t) v];
            auto& applied = appliedVoiceCards[(size_t) v];
            if (card != applied)
                engine->SetVoiceCard ((uint8_t) v, (uint8_t) juce::jmin (card, 2), card == 3);
            applied = card;
        }

        // EXTRAS. A change to how notes reach the voices (voice modes,
        // unison) first releases every note, so none hangs on a card the new
        // allocation no longer knows about. VOICE ROUTING only picks the INIT ALL
        // layout, so it releases nothing.
        const uint32_t mask = renderFrame.extras;
        if (appliedExtrasMask != (int64_t) mask)
        {
            const uint32_t allocation = additionBit (AdditionId::VoiceModes) | additionBit (AdditionId::Unison);
            if (appliedExtrasMask >= 0 && (((uint32_t) appliedExtrasMask ^ mask) & allocation) != 0)
                engine->AllNotesOff();
            appliedExtrasMask = mask;
        }
        if (engine->additions() != mask)
            engine->SetAdditions (mask);
        // SMOOTH LFOS: set on the parts directly every block (survives Init).
        {
            const bool smooth = (mask & additionBit (AdditionId::SmoothSyncLfos)) != 0;
            for (uint8_t p = 0; p < ambika::plugin::kNumParts; ++p)
                engine->part (p).set_smooth_sync_lfos (smooth);
        }

        // VOICE MODES off: voicing per part, as on the hardware. UNISON off:
        // one card per note.
        const int mode = (mask & additionBit (AdditionId::VoiceModes)) != 0
                             ? renderFrame.mode : 0;
        const int voices = (mask & additionBit (AdditionId::Unison)) != 0
                               ? renderFrame.unison : 1;
        if (mode != appliedVoiceMode || voices != appliedUnison)
        {
            appliedVoiceMode = mode;
            appliedUnison = voices;
            engine->SetVoiceMode ((uint8_t) mode, (uint8_t) voices);
        }

        for (int part = 0; part < kNumParts; ++part)
        {
            auto& enginePart = engine->part ((uint8_t) part);
            auto settings = enginePart.settings();
            bool settingsChanged = false;
            const auto& raw = renderFrame.parts[(size_t) part];
            auto& applied = appliedValues[(size_t) part];

            auto& prior = appliedRawValues[(size_t) part];
            const bool valid = appliedRawValid[(size_t) part];
            if (!valid || std::memcmp(raw.data(), prior.data(), raw.size() * sizeof(float)) != 0)
            {
                for (size_t i = 0; i < raw.size(); ++i)
                {
                    if (valid && std::memcmp(&raw[i], &prior[i], sizeof(float)) == 0) continue;
                    const auto& info = ambika::plugin::GetParameter ((int) i);
                    const int value = toEngineValue (info, raw[i]);
                    if (value == applied[i])
                        continue;
                    applied[i] = value;
    
                    if (info.target == ambika::plugin::TARGET_PATCH)
                    {
                        enginePart.SetPatchValue (info.address, (uint8_t) (int8_t) value);
                    }
                    else
                    {
                        ambika::plugin::SetPartField (&settings, info.address, value);
                        settingsChanged = true;
                    }
                }
                std::memcpy(prior.data(), raw.data(), raw.size() * sizeof(float));
                appliedRawValid[(size_t) part] = true;
            }
            if (settingsChanged)
                enginePart.SetSettings (settings);

            // MIDI channel and keyboard split.
            const auto& range = renderFrame.ranges[(size_t) part];
            if (range != appliedKeyRange[(size_t) part])
            {
                appliedKeyRange[(size_t) part] = range;
                ambika::plugin::PartMapping mapping;
                mapping.keyrange_low = (uint8_t) range[0];
                mapping.keyrange_high = (uint8_t) range[1];
                mapping.midi_channel = (uint8_t) range[2];
                engine->SetPartMapping ((uint8_t) part, mapping);
            }

        }
    }

    uint8_t AmbikaAudioProcessor::midiProgramPartMask (uint8_t channel) const
    {
#if defined(AMBIKA_TEST_ROOT_MAILBOX)
        if (programMaskHook) programMaskHook (programMaskContext);
#endif
        uint8_t mask = 0;
        for (int p = 0; p < kNumParts; ++p)
        {
            const int receive = juce::roundToInt (rawKeyRange[(size_t) p][2]->load (std::memory_order_relaxed));
            if (receive == 0 || receive == channel + 1)
                mask |= (uint8_t) (1 << p);
        }
        return mask;
    }

    void AmbikaAudioProcessor::selectMidiBank (uint8_t bank)
    {
        rootMailbox.selectBank (MidiRootMailbox::generation (rootMailbox.snapshot()), bank);
    }

    void AmbikaAudioProcessor::advanceMidiGeneration (bool resetSelection)
    {
        // Only under programTransaction. Closing preserves any selector
        // updates committed before the invalidation boundary.
        rootMailbox.close (resetSelection);
    }

    void AmbikaAudioProcessor::finishMidiGeneration()
    {
        rootMailbox.reopen();
    }

    void AmbikaAudioProcessor::setReceivesPrograms (bool on)
    {
        const juce::ScopedLock transaction (programTransaction);
        if (receivesPrograms() == on) return;
        advanceMidiGeneration (false);
        receivePrograms.store (on, std::memory_order_release);
        finishMidiGeneration();
    }

    void AmbikaAudioProcessor::enqueueMidiProgram (uint8_t channel, uint8_t slot)
    {
        const auto selection = rootMailbox.snapshot();
        const auto epoch = MidiRootMailbox::generation (selection);
        if ((epoch & 1u) || ! receivesPrograms()) return;
        const int bank = (int) MidiRootMailbox::bank (selection);
        if (channel == 0 && ! rootMailbox.selectRawSlot (epoch, slot)) return;
        if (bank >= 52) return;
        const auto parts = midiProgramPartMask (channel);
        if (bank < 26 && ! parts) return;
        const auto write = midiProgramFifo.write (1);
        if (write.blockSize1)
            midiProgramQueue[(size_t) write.startIndex1] =
                { epoch, (uint8_t) bank, slot, parts };
        // ScopedWrite commits only the available element; a full queue drops
        // the incoming request rather than blocking the audio thread.
    }

    const juce::String AmbikaAudioProcessor::getProgramName (int index)
    {
        if (index == 128) return "Current setup";
        if (index < 0 || index >= 128) return {};
        return "MIDI slot " + juce::String (index).paddedLeft ('0', 3);
    }

    void AmbikaAudioProcessor::setCurrentProgram (int index)
    {
        const auto epoch = MidiRootMailbox::generation (rootMailbox.snapshot());
        if (index < 0 || index > 128 || (epoch & 1u) || ! receivesPrograms()) return;
        // VST3's root program selector has no channel; use MIDI channel 1.
        // Capture routing before the atomic selection/publication. The
        // mailbox captures the bank at the successful CAS; 128 cancels.
        const auto parts = index == 128 ? 0u : (unsigned) midiProgramPartMask (0);
        rootMailbox.publishRoot (epoch, (unsigned) index, parts);
    }

    void AmbikaAudioProcessor::timerCallback()
    {
        if (offlineTransitionPending.load (std::memory_order_acquire)
            || preparedRenderActive.load (std::memory_order_acquire))
            return;
        bool expected = false;
        if (! timerDeliveryActive.compare_exchange_strong (expected, true, std::memory_order_acq_rel))
            return;
        const juce::ScopeGuard deliveryDone { [this] { timerDeliveryActive.store (false, std::memory_order_release); } };
        if (offlineTransitionPending.load (std::memory_order_acquire)
            || preparedRenderActive.load (std::memory_order_acquire))
            return;
        const juce::ScopedLock transaction (programTransaction);
        if (offlineTransitionPending.load (std::memory_order_acquire)
            || preparedRenderActive.load (std::memory_order_acquire))
            return;
        // NRPN edits first: they arrived before any program change queued now.
        publishNrpnToHost();
        const auto deliver = [this] (const MidiProgramRequest& r)
        {
            if (receivesPrograms() && (r.epoch & 1u) == 0
                && r.epoch == MidiRootMailbox::generation (rootMailbox.snapshot()))
            {
                beginRenderTransaction();
                const juce::ScopeGuard end { [this] { endRenderTransaction(); } };
                presetManager.loadMidiProgram (r.bank, r.slot, r.parts);
            }
        };
        // Bounded drain: heavy file parsing / parameter notification stays on
        // the message thread, just like a manual library load.
        for (int i = 0; i < 4; ++i)
        {
            MidiProgramRequest request;
            {
                const auto read = midiProgramFifo.read (1);
                if (! read.blockSize1) break;
                request = midiProgramQueue[(size_t) read.startIndex1];
            }
            deliver (request);
        }
        if (const auto host = rootMailbox.takePending())
            deliver ({ host->epoch, (uint8_t) host->bank, (uint8_t) host->slot, (uint8_t) host->parts });
    }

    void AmbikaAudioProcessor::handleMidi (const juce::MidiMessage& message)
    {
        const auto channel = (uint8_t) juce::jlimit (0, 15, message.getChannel() - 1);
        if (message.isNoteOn())
            engine->NoteOn (channel, (uint8_t) message.getNoteNumber(), message.getVelocity());
        else if (message.isNoteOff())
            engine->NoteOff (channel, (uint8_t) message.getNoteNumber());
        else if (message.isPitchWheel())
            engine->PitchBend (channel, (uint16_t) message.getPitchWheelValue());
        else if (message.isProgramChange())
            enqueueMidiProgram (channel, (uint8_t) message.getProgramChangeNumber());
        else if (message.isController())
        {
            if (message.getControllerNumber() == 0)
                selectMidiBank ((uint8_t) message.getControllerValue());
            else if (handleNrpn (channel, message.getControllerNumber(),
                                 (uint8_t) message.getControllerValue()))
                return;
            else if (message.getControllerNumber() != 32)
                engine->ControlChange (channel, (uint8_t) message.getControllerNumber(),
                                       (uint8_t) message.getControllerValue());
        }
        else if (message.isChannelPressure())
            engine->ChannelPressure (channel, (uint8_t) message.getChannelPressureValue());
        else if (message.isAftertouch())
            engine->PolyPressure (channel, (uint8_t) message.getNoteNumber(),
                                  (uint8_t) message.getAfterTouchValue());
    }

    bool AmbikaAudioProcessor::handleNrpn (uint8_t channel, int controller, uint8_t value)
    {
        enum { kDataEntryMsb = 6, kDataEntryLsb = 38, kIncrement = 96, kDecrement = 97,
               kNrpnLsb = 98, kNrpnMsb = 99 };
        if (controller != kDataEntryMsb && controller != kDataEntryLsb && controller != kIncrement
            && controller != kDecrement && controller != kNrpnLsb && controller != kNrpnMsb)
            return false;
        using namespace ambika::plugin;
        const bool prepared = preparedRenderActive.load (std::memory_order_acquire);
        for (int p = 0; p < kNumParts; ++p)
        {
            const int receive = appliedKeyRange[(size_t) p][2];
            if (receive < 0 || (receive != 0 && receive != channel + 1))
                continue;
            auto& s = nrpn[(size_t) p];
            switch (controller)
            {
                case kNrpnMsb: s.addressMsb = value ? 128 : 0; s.dataMsb = 0; continue;
                case kNrpnLsb: s.address = (uint8_t) (value | s.addressMsb); s.addressMsb = 0; s.dataMsb = 0; continue;
                case kDataEntryMsb: s.dataMsb = value ? 128 : 0; continue;
                default: break;
            }
            const int index = nrpnParameter[s.address];
            if (index < 0)
                continue;
            const int flagIndex = nrpnFlagParameter[s.address];
            const auto& applied = appliedValues[(size_t) p];
            const auto& info = GetParameter (index);
            const auto current = [&] (int i)
            {
                return applied[(size_t) i] != INT_MIN ? applied[(size_t) i] : GetParameter (i).default_value;
            };
            const int entered = value | s.dataMsb;
            if (flagIndex >= 0)
            {
                // A pattern byte: 7-bit value plus a flag in the top bit, edited
                // as one unsigned byte (the firmware's raw sequence parameter).
                int byte = (current (index) & 0x7f) | (current (flagIndex) ? 0x80 : 0);
                if (controller == kDataEntryLsb)
                    byte = entered;
                else if (const int next = byte + (controller == kIncrement ? 1 : -1); next >= 0 && next <= 255)
                    byte = next;
                applyNrpnValue (p, index, juce::jlimit<int> (info.min_value, info.max_value, byte & 0x7f), prepared);
                applyNrpnValue (p, flagIndex, byte >> 7, prepared);
                continue;
            }
            int next = current (index);
            if (controller == kDataEntryLsb)
            {
                // Parameter::Clamp: signed parameters read the byte as int8.
                int v = info.min_value < 0 ? (int) (int8_t) entered : entered;
                if (info.target == TARGET_PART && info.address == PART_POLYPHONY_MODE && v == 4)
                    v = 1;  // CHAIN has no meaning in a plug-in: poly, as on import.
                next = juce::jlimit<int> (info.min_value, info.max_value, v);
            }
            else if (const int stepped = next + (controller == kIncrement ? 1 : -1);
                     stepped >= info.min_value && stepped <= info.max_value)
                next = stepped;  // Parameter::Increment: no change at either end.
            applyNrpnValue (p, index, next, prepared);
        }
        return true;
    }

    void AmbikaAudioProcessor::applyNrpnValue (int part, int index, int value, bool prepared)
    {
        using namespace ambika::plugin;
        if (renderParameterEpoch.load (std::memory_order_acquire) != acceptedRenderEpoch)
            return; // A state replacement superseded this block's MIDI.
        auto& applied = appliedValues[(size_t) part][(size_t) index];
        const auto& info = GetParameter (index);
        if (value != applied)
        {
            applied = value;
            auto& enginePart = engine->part ((uint8_t) part);
            if (info.target == TARGET_PATCH)
                enginePart.SetPatchValue (info.address, (uint8_t) (int8_t) value);
            else
            {
                auto settings = enginePart.settings();
                SetPartField (&settings, info.address, value);
                enginePart.SetSettings (settings);
            }
        }
        if (prepared)
        {
            // Offline render: the prepared image is what the render commits
            // to the project afterwards; keep the frame in step with it.
            if ((size_t) index < preparedImage.parts[(size_t) part].size())
                preparedImage.parts[(size_t) part][(size_t) index] = value;
            renderFrame.parts[(size_t) part][(size_t) index]
                = (float) (info.choices != nullptr ? value - info.min_value : value);
            return;
        }
        const auto slot = (size_t) part * partParameterCount + (size_t) index;
        auto& target = nrpnTargets[slot];
        const auto raw = (float) (info.choices != nullptr ? value - info.min_value : value);
        // Part controls are JUCE AudioParameterInt/Choice. Their plain setter
        // writes the atomic value without invoking APVTS or host listeners.
        target.parameter->setValue (target.parameter->convertTo0to1 (raw));
        renderFrame.parts[(size_t) part][(size_t) index] = raw;
        appliedRawValues[(size_t) part][(size_t) index] = raw;
        if (! target.following)
        {
            nrpnRenderTargets.push_back (slot);
            target.following = true;
        }
        target.outputOffset = eventSampleOffset;
        target.notify.store (true, std::memory_order_release);
        nrpnPendingAny.store (true, std::memory_order_release);
    }

    void AmbikaAudioProcessor::visitRealtimeNrpnOutputs (void* context,
        void (*emit) (void*, int, int, float)) noexcept
    {
        for (const auto slot : nrpnRenderTargets)
        {
            auto& target = nrpnTargets[slot];
            const auto offset = std::exchange (target.outputOffset, NrpnTarget::untouched);
            if (emit && offset >= 0 && renderParameterEpoch.load (std::memory_order_acquire) == acceptedRenderEpoch)
                emit (context, target.parameter->getParameterIndex(), offset, target.parameter->getValue());
        }
    }

    void AmbikaAudioProcessor::publishNrpnToHost()
    {
        if (! nrpnPendingAny.exchange (false, std::memory_order_acq_rel))
            return;
        for (size_t slot = 0; slot < kNumParts * partParameterCount; ++slot)
        {
            auto& target = nrpnTargets[slot];
            if (! target.notify.exchange (false, std::memory_order_acq_rel))
                continue;
            // Notify using the current value. Replaying a cached MIDI value
            // here would overwrite host automation received since the edit.
            auto* parameter = target.parameter;
            const auto current = parameter->getValue();
            if (! juce::exactlyEqual (parameter->convertFrom0to1 (current),
                    rawParameters[slot / partParameterCount][slot % partParameterCount]->load()))
            {
                // The VST3 processor already reported this MIDI via its output
                // queue. Refresh listeners without generating a new host edit.
                const juce::ScopedValueSetter<juce::AudioProcessorParameter*> refreshing (
                    VST3ParameterEventSink::nrpnListenerRefresh, parameter);
                parameter->sendValueChangedMessageToListeners (current);
            }
        }
    }

    void AmbikaAudioProcessor::clearNrpnPending()
    {
        // The restore epoch is already closed. Wait for a callback that entered
        // before it closed, then discard its unpublished values. replaceState
        // skips a setter when its raw mirror already equals the incoming state.
        const juce::ScopedLock lock (getCallbackLock());
        if (! nrpnPendingAny.exchange (false, std::memory_order_acq_rel))
            return;
        for (size_t slot = 0; slot < kNumParts * partParameterCount; ++slot)
        {
            auto& target = nrpnTargets[slot];
            if (target.notify.exchange (false, std::memory_order_acq_rel))
            {
                const auto raw = rawParameters[slot / partParameterCount][slot % partParameterCount]->load();
                target.parameter->setValue (target.parameter->convertTo0to1 (raw));
            }
        }
    }

    void AmbikaAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
    {
        juce::ScopedNoDenormals noDenormals;
        const int numSamples = buffer.getNumSamples();
#if defined(AMBIKA_HOST_TIMING_TRACE)
        if (hostTimingTrace && ! hostTimingTraceHasStarted && ! isNonRealtime())
        {
            for (const auto metadata : midi)
            {
                const auto message = metadata.getMessage();
                if (message.isNoteOn())
                {
                    hostTimingTraceHasStarted = true;
                    hostTimingTraceStartFrame = sampleClock + metadata.samplePosition;
                    hostTimingTraceCapture.store (true, std::memory_order_release);
                    break;
                }
            }
        }
        const bool timingTraceActive = hostTimingTraceCapture.load (std::memory_order_acquire);
        htt::Scope timingTraceScope (
            timingTraceActive ? hostTimingTrace.get() : nullptr,
            hostTimingTraceBlock++, sampleClock);
        if (timingTraceActive)
        {
            const auto& raw = htt::raw;
            htt::push("raw", {raw.present, raw.state, raw.samples, raw.mode, raw.events,
                raw.project_samples, raw.continuous_samples, raw.numerator, raw.denominator,
                raw.next_clock}, {raw.rate, raw.ppq, raw.bar, raw.cycle_start, raw.cycle_end, raw.bpm});
            int midiCount = 0;
            for (const auto metadata : midi) ++midiCount;
            const double internalRate = ambika::plugin::Engine::kNativeSampleRate * engine->oversampling();
            htt::push("process",
                {numSamples, midiCount, engine->latency_samples(), engine->oversampling(),
                 engine->direct_outputs(), static_cast<int64_t>(engine->render_control_block_count()),
                 isNonRealtime(), sampleClock},
                {getSampleRate(), engine->input_frames_ahead_of_host(), internalRate,
                 1000.0 * 40.0 / ambika::plugin::Engine::kNativeSampleRate});
            for (const auto metadata : midi)
            {
                const auto message = metadata.getMessage();
                if (!message.isNoteOn() && !message.isNoteOff()) continue;
                const auto* raw = message.getRawData();
                htt::push("midi_in",
                    {metadata.samplePosition, raw != nullptr ? raw[0] : 0,
                     message.getChannel(), message.getNoteNumber(),
                     static_cast<int64_t>(message.getVelocity()),
                     sampleClock, engine->latency_samples(), engine->oversampling()},
                    {});
            }
        }
#endif
        bool noteOnThisBlock = false;
        if ((int) left.size() < numSamples)
        {
            left.resize ((size_t) numSamples);  // Only if the host breaks its own block size.
            right.resize ((size_t) numSamples);
            voiceScratch.resize ((size_t) numSamples * 2 * kNumVoices);
        }

        const bool offline = isNonRealtime();
        bool prepared = preparedRenderActive.load (std::memory_order_acquire);
        if (offline && ! prepared)
            offlineTransitionPending.store (true, std::memory_order_release);
        const bool captured = captureRenderParameters();

        if (offline && ! prepared)
        {
            if (offlinePreparationUnavailable.load (std::memory_order_acquire)
                || ! captured
                || ! preparedBankReady.load (std::memory_order_acquire)
                || timerDeliveryActive.load (std::memory_order_acquire)
                || parameterPointOverflow.load (std::memory_order_acquire))
            {
                offlinePreparationUnavailable.store (true, std::memory_order_release);
                clearVST3ParameterPoints();
                buffer.clear();
                midi.clear();
                noteOnInPreviousBlock = false;
                return; // Never fall back to the asynchronous message-thread loader.
            }
            activatePreparedMidiRenderNoAlloc();
            prepared = preparedRenderActive.load (std::memory_order_acquire);
            if (! prepared)
            {
                offlinePreparationUnavailable.store (true, std::memory_order_release);
                clearVST3ParameterPoints();
                buffer.clear();
                midi.clear();
                noteOnInPreviousBlock = false;
                return;
            }
        }

        // JUCE applies the final realtime host value before processBlock. Only
        // interleaved NRPN data needs the original host offsets to resolve a
        // subsequent automation point on the same control.
        const auto hasNrpnData = [&]
        {
            for (const auto event : midi)
                if (event.numBytes == 3 && (event.data[0] & 0xf0) == 0xb0
                    && (event.data[1] == 38 || event.data[1] == 96 || event.data[1] == 97))
                    return true;
            return false;
        };
        size_t parameterPointCountForBlock = 0;
        if (prepared || (parameterPointCount.load (std::memory_order_relaxed) != 0 && hasNrpnData()))
        {
            const bool parameterEpochCurrent = captured
                && renderParameterEpoch.load (std::memory_order_acquire) == acceptedRenderEpoch
                && (acceptedRenderEpoch & 1u) == 0;
            parameterPointCountForBlock = parameterEpochCurrent
                ? parameterPointCount.load (std::memory_order_acquire) : 0;
            if (prepared && parameterPointOverflow.load (std::memory_order_acquire))
            {
                offlinePreparationUnavailable.store (true, std::memory_order_release);
                clearVST3ParameterPoints();
                buffer.clear();
                midi.clear();
                noteOnInPreviousBlock = false;
                return;
            }
            if (prepared)
                std::fill (preparedParameterTouched.begin(), preparedParameterTouched.end(), (uint8_t) 0);
            for (size_t i = 0; i < parameterPointCountForBlock; ++i)
            {
                auto& point = parameterPoints[i];
                point.sampleOffset = juce::jlimit (0, numSamples, point.sampleOffset);
                if (prepared && point.projectEpoch == acceptedRenderEpoch && point.targetIndex < preparedParameterTouched.size())
                    preparedParameterTouched[point.targetIndex] = 1;
            }
            std::sort (parameterPoints.begin(), parameterPoints.begin() + parameterPointCountForBlock,
                       [] (const ParameterPoint& a, const ParameterPoint& b)
                       {
                           return a.sampleOffset != b.sampleOffset ? a.sampleOffset < b.sampleOffset
                                                                  : a.sequence < b.sequence;
                       });
            if (prepared)
            {
                if (captured)
                    mergePreparedHostFrame();
                projectPreparedFrame();
            }
        }
        applyParameters();

        // OWN is hardware routing. MIX ONLY overrides the render mask,
        // never the stored assignments. An unavailable bus falls back to MIX.
        int busMask = 0, directMask = 0;
        for (int v = 0; v < kNumVoices; ++v)
        {
            if (auto* bus = getBus (false, kVoiceBusOffset + v); bus != nullptr && bus->isEnabled()
                                                                  && bus->getNumberOfChannels() > 0)
                busMask |= 1 << v;
            if (renderFrame.outputs[(size_t) v] == 1
                && (busMask & (1 << v)) && !(renderFrame.extras & additionBit (AdditionId::MixOnly)))
                directMask |= 1 << v;
        }
        engine->SetDirectOutputs ((uint8_t) directMask);
        voiceBusMask.store (busMask, std::memory_order_relaxed);
        voiceDirectMask.store (directMask, std::memory_order_relaxed);

        // Host transport wins when playing. Otherwise external MIDI clock
        // is delivered in event order below, not pre-scanned from the future.
        // With neither source, the BPM knob/host tempo drives the internal clock.
        bool playing = false, hostTempo = false, discontinuity = false, nextHostSampleValid = false;
        bool hostLooping = false, loopWrap = false;
        double ppq = 0.0, hostBpm = 0.0;
        bool nextHostPpqValid = false;
        const double previousExpectedHostPpq = expectedHostPpq;
        const double previousExpectedHostPpqTolerance = expectedHostPpqTolerance;
        const bool previousExpectedHostPpqValid = expectedHostPpqValid;
        juce::Optional<juce::AudioPlayHead::LoopPoints> hostLoopPoints;
        if (auto* host = getPlayHead())
        {
            if (auto position = host->getPosition())
            {
                hostLooping = position->getIsLooping();
                hostLoopPoints = position->getLoopPoints();
                if (auto bpm = position->getBpm(); bpm && std::isfinite (*bpm) && *bpm >= 1.0 && *bpm <= 1000.0)
                {
                    engine->SetTempo (*bpm);
                    hostBpm = *bpm;
                    hostTempo = true;
                }
                if (auto songPosition = position->getPpqPosition(); songPosition && std::isfinite (*songPosition)
                    && std::abs (*songPosition) <= 1.0e9 && position->getIsPlaying())
                {
                    playing = true;
                    ppq = *songPosition;
                    if (auto sample = position->getTimeInSamples(); sample && *sample <= INT64_MAX - numSamples)
                    {
                        // The sample counter may be rounded or rebased even
                        // when musical time is continuous. Resetting on that
                        // alone restarts the arpeggio's melody at bar edges.
                        // Preserve genuine seeks/loop wraps: a discontinuous
                        // PPQ position still goes through the existing reset.
                        const bool musicalContinuity = expectedHostPpqValid
                            && std::abs (ppq - expectedHostPpq) <= expectedHostPpqTolerance;
                        discontinuity = expectedHostSampleValid && *sample != expectedHostSample
                            && ! musicalContinuity;
                        expectedHostSample = *sample + numSamples;
                        nextHostSampleValid = true;
                    }
                    if (hostTempo && std::isfinite (transportSampleRate) && transportSampleRate > 0.0)
                    {
                        const double ppqPerSample = hostBpm / (60.0 * transportSampleRate);
                        expectedHostPpq = ppq + numSamples * ppqPerSample;
                        // Permit two samples of host timestamp rounding, not
                        // a whole MIDI tick. The previous block's tempo
                        // predicts the next position across a tempo change.
                        expectedHostPpqTolerance = 2.0 * ppqPerSample;
                        nextHostPpqValid = true;
                    }
                }
            }
        }
        // A loop wrap is not an arbitrary seek. Renoise reports the PPQ
        // jump at the start of the block after the wrap, while the previous
        // block's predicted PPQ can already be beyond loopEnd. Confirm that
        // both positions straddle the host's declared loop points within one
        // processing block. This remains valid with either project-relative
        // or monotonic host sample counters.
        if (playing && hostLooping && hostLoopPoints && hostTempo
            && previousExpectedHostPpqValid
            && std::isfinite (transportSampleRate) && transportSampleRate > 0.0)
        {
            const double loopStart = hostLoopPoints->ppqStart;
            const double loopEnd = hostLoopPoints->ppqEnd;
            const double ppqPerSample = hostBpm / (60.0 * transportSampleRate);
            const double blockPpq = numSamples * ppqPerSample;
            const double tolerance = std::max (previousExpectedHostPpqTolerance,
                                               2.0 * ppqPerSample);
            const double beforeWrap = previousExpectedHostPpq - loopEnd;
            const double afterWrap = ppq - loopStart;
            const bool withinBlock = beforeWrap >= -tolerance && afterWrap >= -tolerance
                && beforeWrap <= blockPpq + tolerance && afterWrap <= blockPpq + tolerance;
            const bool spansBlock = std::abs (beforeWrap + afterWrap - blockPpq) <= 2.0 * tolerance
                || (std::abs (beforeWrap) <= tolerance && std::abs (afterWrap) <= tolerance);
            loopWrap = std::isfinite (loopStart) && std::isfinite (loopEnd)
                && loopEnd > loopStart && withinBlock && spansBlock;
        }
#if defined(AMBIKA_HOST_TIMING_TRACE)
        if (timingTraceActive)
        {
            htt::current.segment = sampleClock;
            htt::push("host",
                {playing, hostTempo, hostLooping, loopWrap, discontinuity,
                 bool(hostLoopPoints), nextHostSampleValid, expectedHostSampleValid,
                 expectedHostSample, nextHostSampleValid ? expectedHostSample - numSamples : -1},
                {ppq, hostBpm,
                 hostLoopPoints ? hostLoopPoints->ppqStart : 0.0,
                 hostLoopPoints ? hostLoopPoints->ppqEnd : 0.0,
                 expectedHostPpq, expectedHostPpqTolerance,
                 transportSampleRate, getSampleRate()});
        }
#endif
        expectedHostSampleValid = nextHostSampleValid;
        expectedHostPpqValid = nextHostPpqValid;
        if (! hostTempo)
            engine->SetTempo ((double) renderFrame.bpm);
        if (playing) midiClock.takePosition();
        // After explicit Stop and loss of the external stream, permit internal
        // auditioning again. A running external clock pauses on missing pulses;
        // never manufacture ticks or restart its sequence on a dropout.
        if (playing || (engine->external_clock() && ! engine->external_running()
                         && ! midiClock.present (sampleClock)))
            engine->SetExternalClock (false);
        engine->SetClockGroove ((uint8_t) renderFrame.groove,
                                (uint8_t) renderFrame.grooveDepth,
                                (uint8_t) renderFrame.release);
        // A host can deliver a first Note On before its playing flag or
        // transport frame settles. Protect that hit from the next callback's
        // start/forward-jump reset, while still re-anchoring host clock state.
#if defined(AMBIKA_HOST_TIMING_TRACE)
        htt::current.segment = sampleClock;
        htt::current.native = -1;
#endif
        engine->SetTransport (playing, ppq, discontinuity, loopWrap,
                              noteOnInPreviousBlock);

        const size_t stride = left.size();
        int writtenDirect = directMask;
        if (prepared)
            for (int c=0;c<2*kNumVoices;++c)
                std::fill_n(voiceScratch.data()+(size_t)c*stride,numSamples,0.f);
        const auto refreshPreparedRouting = [&]
        {
            directMask = 0;
            for(int v=0;v<kNumVoices;++v)
                if(renderFrame.outputs[(size_t)v]==1 && (busMask&(1<<v))
                    && !(renderFrame.extras&additionBit(AdditionId::MixOnly)))
                    directMask |= 1<<v;
            writtenDirect |= directMask;
            engine->SetDirectOutputs((uint8_t)directMask);
            voiceDirectMask.store(directMask,std::memory_order_relaxed);
            if(!hostTempo) engine->SetTempo((double)renderFrame.bpm);
            engine->SetClockGroove((uint8_t)renderFrame.groove,(uint8_t)renderFrame.grooveDepth,
                                  (uint8_t)renderFrame.release);
        };
        auto renderTo = [&] (int from, int to)
        {
#if defined(AMBIKA_HOST_TIMING_TRACE)
            htt::current.segment = sampleClock + from;
#endif
            float* voiceOutputs[2 * kNumVoices];
            for (int c = 0; c < 2 * kNumVoices; ++c)
                voiceOutputs[c] = voiceScratch.data() + (size_t) c * stride + (size_t) from;
            engine->Render (left.data() + from, right.data() + from, to - from, voiceOutputs);
            if (prepared)
            {
                gainSmoothed.setTargetValue(juce::Decibels::decibelsToGain(renderFrame.gainDb));
                if (!gainSmoothed.isSmoothing())
                {
                    const float gain=gainSmoothed.getTargetValue();
                    const int count=to-from;
                    juce::FloatVectorOperations::multiply(left.data()+from,gain,count);
                    juce::FloatVectorOperations::multiply(right.data()+from,gain,count);
                    for (int v=0;v<kNumVoices;++v)
                        if (directMask&(1<<v))
                            for (int c=0;c<2;++c)
                                juce::FloatVectorOperations::multiply(voiceScratch.data()+(size_t)(2*v+c)*stride+from,gain,count);
                }
                else
                for (int i=from;i<to;++i)
                {
                    const auto gain=gainSmoothed.getNextValue();
                    left[(size_t)i]*=gain;
                    right[(size_t)i]*=gain;
                    for(int v=0;v<kNumVoices;++v)
                        if(directMask&(1<<v))
                            for(int c=0;c<2;++c)
                                voiceScratch[(size_t)(2*v+c)*stride+(size_t)i]*=gain;
                }
            }
        };

        // Merge timestamped VST3 parameter points with MIDI at each sample
        // position. At equal offsets the accepted contract is bank, PROGRAM/
        // MULTI, ordinary automation, other MIDI, then notes.
        int rendered = 0;
        auto handleClockOrMidi = [&] (const juce::MidiMessage& message, int position)
        {
#if defined(AMBIKA_HOST_TIMING_TRACE)
            htt::current.segment = sampleClock + position;
            htt::current.native = -1;
            if (message.isNoteOn() || message.isNoteOff())
            {
                const double ahead = engine->input_frames_ahead_of_host();
                const double internalRate = ambika::plugin::Engine::kNativeSampleRate * engine->oversampling();
                const double aheadHost = internalRate > 0.0 ? ahead * getSampleRate() / internalRate : 0.0;
                htt::push("midi_dispatch",
                    {position, message.getRawDataSize() > 0 ? message.getRawData()[0] : 0,
                     message.getChannel(), message.getNoteNumber(),
                     static_cast<int64_t>(message.getVelocity()),
                     static_cast<int64_t>(engine->render_control_block_count()),
                     engine->latency_samples(), engine->oversampling()},
                    {ahead, aheadHost, getSampleRate(), internalRate});
            }
#endif
            if (message.isNoteOn())
                noteOnThisBlock = true;
            if (midiClock.handle (message, sampleClock + position))
            {
                if (! playing)
                {
                    engine->SetExternalClock (true);
                    if (message.isMidiStart() || message.isMidiContinue())
                        engine->ExternalClockStart (midiClock.takePosition());
                    else if (message.isMidiStop())
                        engine->ExternalClockStop();
                    else if (message.isMidiClock())
                        engine->ExternalClockTick();
                    else if (message.isSongPositionPointer() && engine->external_running())
                        engine->ExternalClockStart (midiClock.takePosition());
                }
                else
                    midiClock.takePosition();
            }
            else
                handleMidi (message);
        };

        if (prepared)
        {
            // Direct root calls have block-boundary timing. Do not infer a
            // duplicate from matching MIDI program numbers: these are distinct
            // event sources and must both retain their provenance.
            auto root = rootMailbox.takePending();
#if defined(AMBIKA_TEST_ROOT_MAILBOX)
            if (root && preparedRootClaimHook) preparedRootClaimHook (*this);
#endif

            auto midiIt = midi.begin();
            const auto midiEnd = midi.end();
            size_t parameterIndex = 0;
            while (midiIt != midiEnd || parameterIndex < parameterPointCountForBlock || root)
            {
                const int midiPosition = midiIt != midiEnd
                    ? juce::jlimit (0, numSamples, (*midiIt).samplePosition) : numSamples + 1;
                const int parameterPosition = parameterIndex < parameterPointCountForBlock
                    ? parameterPoints[parameterIndex].sampleOffset : numSamples + 1;
                const int position = root ? 0 : juce::jmin (midiPosition, parameterPosition);
                if (position > rendered)
                {
                    renderTo (rendered, position);
                    rendered = position;
                }

                const auto groupBegin = midiIt;
                auto groupEnd = midiIt;
                while (groupEnd != midiEnd
                       && juce::jlimit (0, numSamples, (*groupEnd).samplePosition) == position)
                    ++groupEnd;

                // 1. All bank selections at this offset precede program loads.
                for (auto it = groupBegin; it != groupEnd; ++it)
                {
                    const auto message = (*it).getMessage();
                    if (message.isController() && message.getControllerNumber() == 0)
                        handleMidi (message);
                }

                // 2. The untimestamped root selector is anchored at sample zero.
                if (root)
                {
                    if (applyPreparedProgram (0, (uint8_t) root->slot, root->epoch))
                        refreshPreparedRouting();
                    root.reset();
                }

                // 3. Timestamped MIDI PROGRAM/MULTI events retain source order.
                for (auto it = groupBegin; it != groupEnd; ++it)
                {
                    const auto message = (*it).getMessage();
                    if (message.isProgramChange())
                        if (applyPreparedProgram ((uint8_t) (message.getChannel() - 1),
                                                  (uint8_t) message.getProgramChangeNumber()))
                            refreshPreparedRouting();
                }

                // 4. Explicit automation points, including repeated values.
                if (applyVST3ParameterPointsAt (position, parameterIndex, parameterPointCountForBlock))
                {
                    projectPreparedFrame();
                    applyParameters();
                    refreshPreparedRouting();
                }

                // 5. Other non-note MIDI (clock, controllers, pressure, bend).
                for (auto it = groupBegin; it != groupEnd; ++it)
                {
                    const auto message = (*it).getMessage();
                    if (message.isProgramChange()
                        || (message.isController() && message.getControllerNumber() == 0)
                        || message.isNoteOn() || message.isNoteOff())
                        continue;
                    handleClockOrMidi (message, position);
                }

                // 6. Notes see the completed bank/program/automation state.
                for (auto it = groupBegin; it != groupEnd; ++it)
                {
                    const auto message = (*it).getMessage();
                    if (message.isNoteOn() || message.isNoteOff())
                        handleClockOrMidi (message, position);
                }

                midiIt = groupEnd;
            }
        }
        else
        {
            size_t pointIndex = 0;
            const auto replayHostThrough = [&] (int end)
            {
                while (pointIndex < parameterPointCountForBlock && parameterPoints[pointIndex].sampleOffset <= end)
                {
                    const auto& point = parameterPoints[pointIndex++];
                    if (point.projectEpoch != acceptedRenderEpoch || point.targetIndex >= kNumParts * partParameterCount)
                        continue;
                    auto& target = nrpnTargets[point.targetIndex];
                    if (target.outputOffset == NrpnTarget::untouched)
                        continue;
                    if (point.sampleOffset > rendered)
                    {
                        renderTo (rendered, point.sampleOffset);
                        rendered = point.sampleOffset;
                    }
                    const auto part = (int) (point.targetIndex / partParameterCount);
                    const auto index = (int) (point.targetIndex % partParameterCount);
                    const auto raw = point.parameter->convertFrom0to1 (point.normalizedValue);
                    applyNrpnValue (part, index, toEngineValue (ambika::plugin::GetParameter (index), raw), false);
                    target.outputOffset = NrpnTarget::automated;
                }
            };
            for (const auto metadata : midi)
            {
                const int position = juce::jlimit (0, numSamples, metadata.samplePosition);
                const auto message = metadata.getMessage();
                replayHostThrough (position);
                eventSampleOffset = position;
                if (position > rendered)
                {
                    renderTo (rendered, position);
                    rendered = position;
                }
                handleClockOrMidi (message, position);
            }
            replayHostThrough (numSamples);
        }

        if (rendered < numSamples)
            renderTo (rendered, numSamples);
        sampleClock += numSamples;
#if defined(AMBIKA_HOST_TIMING_TRACE)
        if (timingTraceActive && hostTimingTraceStartFrame >= 0
            && sampleClock - hostTimingTraceStartFrame >= static_cast<int64_t>(getSampleRate() * 32.0))
            hostTimingTraceCapture.store (false, std::memory_order_release);
#endif
        if (prepared)
            publishPreparedRender();
        clearVST3ParameterPoints();
        // Output gain, on the mix and on every voice output.
        if (!prepared)
        {
        float* direct[kNumVoices * 2];
        int numDirect = 0;
        for (int v = 0; v < kNumVoices; ++v)
            if (directMask & (1 << v))
                for (int c = 0; c < 2; ++c)
                    direct[numDirect++] = voiceScratch.data() + (size_t) (2 * v + c) * stride;
        gainSmoothed.setTargetValue (juce::Decibels::decibelsToGain (renderFrame.gainDb));
        if (!gainSmoothed.isSmoothing())
        {
            const float gain = gainSmoothed.getTargetValue();
            juce::FloatVectorOperations::multiply(left.data(),gain,numSamples);
            juce::FloatVectorOperations::multiply(right.data(),gain,numSamples);
            for (int c=0;c<numDirect;++c)
                juce::FloatVectorOperations::multiply(direct[c],gain,numSamples);
        }
        else
        for (int i = 0; i < numSamples; ++i)
        {
            const float gain = gainSmoothed.getNextValue();
            left[(size_t) i] *= gain;
            right[(size_t) i] *= gain;
            for (int c = 0; c < numDirect; ++c)
                direct[c][i] *= gain;
        }

        }
        // Every channel the host gave us is written: the mix, the voice
        // outputs, and silence everywhere else.
        buffer.clear();
        auto writePair = [numSamples] (juce::AudioBuffer<float> out, const float* l, const float* r)
        {
            if (out.getNumChannels() >= 2)
            {
                out.copyFrom (0, 0, l, numSamples);
                out.copyFrom (1, 0, r, numSamples);
            }
            else if (out.getNumChannels() == 1)
            {
                // Mono bus: fold the stereo signal down.
                out.copyFrom (0, 0, l, numSamples, 0.5f);
                out.addFrom (0, 0, r, numSamples, 0.5f);
            }
        };
        writePair (getBusBuffer (buffer, false, 0), left.data(), right.data());
        for (int v = 0; v < kNumVoices; ++v)
        {
            if (! (writtenDirect & (1 << v)))
                continue;
            const float* l = voiceScratch.data() + (size_t) (2 * v) * stride;
            const float* r = voiceScratch.data() + (size_t) (2 * v + 1) * stride;
            writePair (getBusBuffer (buffer, false, kVoiceBusOffset + v), l, r);
        }

        for (int v = 0; v < kNumVoices; ++v)
        {
            voiceLevels[(size_t) v].store (engine->voice_level (v), std::memory_order_relaxed);
            voiceOwners[(size_t) v].store (engine->voice_part ((uint8_t) v), std::memory_order_relaxed);
            voiceTriggerCounts[(size_t) v].store (engine->voice_triggers (v), std::memory_order_relaxed);
        }
        for (int p = 0; p < kNumParts; ++p)
        {
            const auto& part = engine->part ((uint8_t) p);
            for (int k = 0; k < 3; ++k)
                currentSteps[(size_t) (p * 4 + k)].store (part.current_step ((uint8_t) k), std::memory_order_relaxed);
            currentSteps[(size_t) (p * 4 + 3)].store (part.current_rhythm_step(), std::memory_order_relaxed);
        }
#if defined(AMBIKA_HOST_TIMING_TRACE)
        if (timingTraceActive)
        {
            std::array<int64_t, 12> voiceState {};
            for (int v = 0; v < kNumVoices; ++v)
            {
                voiceState[(size_t)v] = engine->voice(v).gate();
                voiceState[(size_t)v + kNumVoices] = engine->voice(v).trigger_count();
            }
            double peakL = 0.0, peakR = 0.0, sumL = 0.0, sumR = 0.0;
            for (int i = 0; i < numSamples; ++i)
            {
                const double l = left[(size_t)i], r = right[(size_t)i];
                peakL = std::max(peakL, std::abs(l));
                peakR = std::max(peakR, std::abs(r));
                sumL += l*l;
                sumR += r*r;
            }
            htt::current.segment = sampleClock - numSamples;
            htt::current.native = -1;
            htt::push("audio_out", voiceState, {peakL, peakR, sumL, sumR,
                static_cast<double>(numSamples), static_cast<double>(directMask)});
        }
#endif
        noteOnInPreviousBlock = noteOnThisBlock;
    }

    juce::AudioProcessorEditor* AmbikaAudioProcessor::createEditor()
    {
        // The colours and the theme are per-user settings: pick up a change
        // another instance saved since this one started.
        auto settings = openUserSettings();
        displayColourSetting = (juce::uint32) settings->getValue ("displayColour").getHexValue32() & 0xffffff;
        ledColourSetting = (juce::uint32) settings->getValue ("ledColour").getHexValue32() & 0xffffff;
        themeSetting = settings->getValue ("theme", "pixel") == "hardware" ? "hardware" : "pixel";
        showKnobValuesSetting = settings->getBoolValue ("showKnobValues", themeSetting == "hardware");
        presetSortSetting = presetSortOf (*settings);
        defaultCardSetting = juce::jlimit (0, kNumVoiceCards - 1, settings->getIntValue ("defaultCard", 0));
        presetCardsSetting = settings->getBoolValue ("presetCards", false);
        loadPresetFolderSetting (*settings);
        return new AmbikaAudioProcessorEditor (*this);
    }

    void AmbikaAudioProcessor::writeUnpublishedNrpn (juce::ValueTree& tree) const
    {
        // A listener may re-enter project save partway through the timer's
        // pass, after the timer has claimed its per-instance pending flag.
        const auto* refreshing = VST3ParameterEventSink::nrpnListenerRefresh;
        if (! refreshing && ! nrpnPendingAny.load (std::memory_order_acquire))
            return;
        for (size_t slot = 0; slot < kNumParts * partParameterCount; ++slot)
        {
            const auto& target = nrpnTargets[slot];
            if (target.parameter != refreshing && ! target.notify.load (std::memory_order_acquire))
                continue;
            auto* parameter = target.parameter;
            auto node = tree.getChildWithProperty ("id", parameter->paramID);
            if (node.isValid())
                node.setProperty ("value", parameter->convertFrom0to1 (parameter->getValue()), nullptr);
        }
    }

    void AmbikaAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
    {
        const juce::ScopedLock transaction (programTransaction);
        auto tree = state.copyState();
        writeUnpublishedNrpn (tree);
        tree.setProperty ("stateVersion", kStateVersion, nullptr);
        tree.setProperty ("editedPart", editedPart(), nullptr);
        tree.setProperty ("oversampling", oversampling(), nullptr);
        tree.setProperty ("receivePrograms", receivesPrograms(), nullptr);
        tree.setProperty ("yamImport", importsYam(), nullptr);
        presetManager.writeState (tree);
        if(preparedRenderActive.load(std::memory_order_acquire))
        {
            MidiParameterImage image,observed;
            PreparedMidiCommit commit;
            uint64_t epoch=0;
            if(copyPreparedRender(image,observed,commit,epoch)
                && epoch==renderParameterEpoch.load(std::memory_order_acquire))
                presetManager.writePreparedMidiState(tree,*preparedRenderBank,image,observed,commit);
        }
        if (auto xml = tree.createXml())
            copyXmlToBinary (*xml, destData);
    }

    void AmbikaAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
    {
        if (! stateBlobIsSafe (data, sizeInBytes))
            return;  // Too deep or too large to parse safely: keep the current state.
        bool latencyChanged = false;
        if (auto xml = getXmlFromBinary (data, sizeInBytes))
        {
            if (xml->hasTagName (state.state.getType()))
            {
                const juce::ScopedLock transaction (programTransaction);
                beginRenderTransaction();
                const juce::ScopeGuard endRender { [this] { endRenderTransaction(); } };
                advanceMidiGeneration (true);
                const juce::ScopeGuard reopen { [this] { finishMidiGeneration(); } };
                clearNrpnPending();  // The restored project wins over unpublished NRPN edits.
                auto tree = juce::ValueTree::fromXml (*xml);
                setEditedPart (tree.getProperty ("editedPart", 0));
                // The project's oversampling, so that it renders the same on
                // every machine. Older projects keep this instance's setting.
                if (tree.hasProperty ("oversampling"))
                    latencyChanged = applyOversampling ((int) tree.getProperty ("oversampling"));
                tree.removeProperty ("oversampling", nullptr);
                // EXTRAS (state version 4). Songs saved before version 4 played
                // every addition that existed then, so they load with the
                // factory switches (all on; the in-tune whistle, which came
                // with version 4, off), and the single "additions" switch of
                // version 3 becomes the master. A later song that lacks a
                // newer switch takes the user's default for it. The INIT ALL
                // layout is a per-user choice either way.
                {
                    const bool beforeSwitches = (int) tree.getProperty ("stateVersion", 1) < 4;
                    const auto user = extrasDefaults();
                    const auto factory = ExtrasDefaults::legacy();
                    for (const auto& id : extrasHostIds())
                    {
                        if (tree.getChildWithProperty ("id", id).isValid())
                            continue;
                        bool on = false;
                        (beforeSwitches && id != kAllVoicesOnPart1Id ? factory : user).valueOf (id, on);
                        if (id == kExtrasMasterId && tree.hasProperty ("additions"))
                            on = (bool) tree.getProperty ("additions");
                        juce::ValueTree child ("PARAM");
                        child.setProperty ("id", id, nullptr);
                        child.setProperty ("value", on ? 1.0f : 0.0f, nullptr);
                        tree.appendChild (child, nullptr);
                    }
                }
                // Legacy projects with BYPASS ALL engaged were always mixed,
                // even with OWN enabled. Preserve the audible routing by
                // storing MIX ONLY explicitly, without rewriting voice choices.
                if ((int) tree.getProperty ("stateVersion", 1) < 6)
                {
                    const auto master = tree.getChildWithProperty ("id", kExtrasMasterId);
                    auto own = tree.getChildWithProperty ("id", kMixOnlyHostId);
                    if (master.isValid() && own.isValid() && (float) master.getProperty ("value") < 0.5f)
                        own.setProperty ("value", 0.0f, nullptr);
                }
                tree.removeProperty ("additions", nullptr);
                // Older states also carry "editorZoomHalves" / "editorZoom"; the zoom
                // is a per-user setting now, so a song never changes it.
                tree.removeProperty ("editorZoomHalves", nullptr);
                tree.removeProperty ("editorZoom", nullptr);
                // Older states lack some routing parameters: they get the layout
                // those builds had (every voice on part 1, every part on all
                // channels), not today's hardware defaults.
                auto keep = [&tree] (const juce::String& id, int value)
                {
                    if (! tree.getChildWithProperty ("id", id).isValid())
                    {
                        juce::ValueTree child ("PARAM");
                        child.setProperty ("id", id, nullptr);
                        child.setProperty ("value", value, nullptr);
                        tree.appendChild (child, nullptr);
                    }
                };
                // Projects from before the waveform and length ranges grew
                // store those values under the old host IDs (bug 7).
                for (const auto& [oldId, newId] : renamedHostIds())
                {
                    auto child = tree.getChildWithProperty ("id", oldId);
                    if (child.isValid() && ! tree.getChildWithProperty ("id", newId).isValid())
                        child.setProperty ("id", newId, nullptr);
                }
                for (int v = 0; v < kNumVoices; ++v)
                    keep (voicePartId (v), 1);
                for (int p = 0; p < kNumParts; ++p)
                    keep (partChannelId (p), 0);
                // States from before the filter cards: every voice an SVF card.
                for (int v = 0; v < kNumVoices; ++v)
                    keep (voiceCardId (v), 0);
                // Strip old Shruthi parameters, even if a host saved duplicate
                // nodes. Preserve every hardware card and surviving extra.
                for (int i = tree.getNumChildren(); --i >= 0;)
                {
                    const auto id = tree.getChild(i).getProperty("id").toString();
                    if (id == additionHostId(AdditionId::FourPoleModes)
                        || (id.startsWith("multi_voice") && (id.endsWith("_4p_mode") || id.endsWith("_4p_flavour"))))
                        tree.removeChild(i, nullptr);
                }
                receivePrograms.store ((bool) tree.getProperty ("receivePrograms", true), std::memory_order_relaxed);
                yamImport.store ((bool) tree.getProperty ("yamImport", false), std::memory_order_relaxed);
                tree.removeProperty ("receivePrograms", nullptr);
                tree.removeProperty ("yamImport", nullptr);
                for (int p = 0; p < kNumParts; ++p)
                {
                    keep (partParameterId (p, "yam_filter_velocity"), 0);
                    keep (partParameterId (p, "yam_filter_tracking"), 0);
                }
                // The generation remains closed until parameters and
                // preset identities have both been restored.
                state.replaceState (tree);
                presetManager.readState (tree);
            }
        }
        if (latencyChanged)
            publishEngineLatency();
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ambika_plugin::AmbikaAudioProcessor();
}
