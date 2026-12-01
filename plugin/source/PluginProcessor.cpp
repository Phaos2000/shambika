// Modified 2026 by Phaos: changed for Shambika (see the git history for details).

#include "PluginProcessor.h"

#include "PluginEditor.h"

#include <climits>

namespace ambika_plugin
{
    namespace
    {
        constexpr int kStateVersion = 4;  // 2: multi-part, 3: preset names, 4: EXTRAS switches.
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
        return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
            .getChildFile ("Shambika")
            .getChildFile ("Shambika.settings");
    }

    juce::File AmbikaAudioProcessor::legacyUserSettingsFile()
    {
        return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
            .getChildFile ("eureka")
            .getChildFile ("eureka.settings");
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
        if (! extrasMasterOn())
            return 0;
        uint32_t mask = 0;
        for (int i = 0; i < kNumAdditions; ++i)
            if (extraSwitch (additionAt (i)))
                mask |= additionBit (additionAt (i));
        return mask;
    }

    void AmbikaAudioProcessor::setExtrasMaster (bool on) { setBoolParameter (kExtrasMasterId, on); }

    void AmbikaAudioProcessor::setExtra (AdditionId id, bool on) { setBoolParameter (additionHostId (id), on); }

    void AmbikaAudioProcessor::setAllExtras (bool on)
    {
        setExtrasMaster (on);
        for (int i = 0; i < kNumAdditions; ++i)
            setExtra (additionAt (i), on);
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

    void AmbikaAudioProcessor::applyOversampling (int factor)
    {
        factor = factor >= 4 ? 4 : 2;
        if (oversamplingSetting.exchange (factor) == factor)
            return;
        {
            // Rebuilds the rate converters (it allocates): the audio callback waits.
            const juce::ScopedLock lock (getCallbackLock());
            engine->SetOversampling (factor);
        }
        setLatencySamples (engine->latency_samples());
    }

    void AmbikaAudioProcessor::setOversampling (int factor)
    {
        factor = factor >= 4 ? 4 : 2;
        applyOversampling (factor);
        // Also the default for new instances.
        prepareUserSettings();
        openUserSettings()->setValue ("oversampling", factor);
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
            loadPresetFolderSetting (*settings);
        }
        rawExtrasMaster = state.getRawParameterValue (kExtrasMasterId);
        for (int i = 0; i < kNumAdditions; ++i)
            rawExtras[(size_t) i] = state.getRawParameterValue (additionHostId (additionAt (i)));
        rawAllVoicesOnPart1 = state.getRawParameterValue (kAllVoicesOnPart1Id);
        // New instances: the EXTRAS switches and the layout option as the
        // user's default.
        presetManager.extrasDefaults = [this] { return extrasDefaults(); };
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
            rawKeyRange[(size_t) part] = { state.getRawParameterValue (partKeyLowId (part)),
                                           state.getRawParameterValue (partKeyHighId (part)),
                                           state.getRawParameterValue (partChannelId (part)) };
        }
        for (int voice = 0; voice < kNumVoices; ++voice)
        {
            rawVoiceParts[(size_t) voice] = state.getRawParameterValue (voicePartId (voice));
            rawVoiceOutputs[(size_t) voice] = state.getRawParameterValue (voiceOutputId (voice));
            rawVoiceCards[(size_t) voice] = { state.getRawParameterValue (voiceCardId (voice)),
                                              state.getRawParameterValue (voicePoleMixId (voice)),
                                              state.getRawParameterValue (voiceFlavourId (voice)) };
            appliedVoiceCards[(size_t) voice] = { -1, -1, -1 };
        }
        outputGain = state.getRawParameterValue (kOutputGainId);
        voiceMode = state.getRawParameterValue (kVoiceModeId);
        unison = state.getRawParameterValue (kUnisonId);
        tempo = state.getRawParameterValue (kTempoId);
        grooveTemplate = state.getRawParameterValue (kGrooveTemplateId);
        grooveAmount = state.getRawParameterValue (kGrooveAmountId);
        clockRelease = state.getRawParameterValue (kClockReleaseId);

        // Engine needs a rate before the host calls prepareToPlay (some hosts
        // query state or open the editor first).
        engine->SetOversampling (oversamplingSetting.load());
        engine->Init (48000.0);
        for (auto& owner : voiceOwners)
            owner = 0;
        for (auto& step : currentSteps)
            step = 0xff;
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
        engine->Init (sampleRate);
        midiClock.reset (sampleRate);
        sampleClock = 0;
        // Engine::Init restores the defaults; push every parameter again.
        for (auto& values : appliedValues)
            std::fill (values.begin(), values.end(), INT_MIN);
        appliedVoiceParts.fill (INT_MIN);
        appliedVoiceMode = appliedUnison = -1;
        for (auto& range : appliedKeyRange)
            range.fill (INT_MIN);
        applyParameters();
        setLatencySamples (engine->latency_samples());

        left.assign ((size_t) juce::jmax (1, samplesPerBlock), 0.0f);
        right.assign (left.size(), 0.0f);
        voiceScratch.assign (left.size() * 2 * kNumVoices, 0.0f);
        gainSmoothed.reset (sampleRate, 0.02);
        gainSmoothed.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (outputGainDb()));
    }

    void AmbikaAudioProcessor::applyParameters()
    {
        // Voice assignment first, so that patch values reach the right voices.
        bool assignmentChanged = false;
        uint8_t voiceParts[kNumVoices];
        for (int v = 0; v < kNumVoices; ++v)
        {
            // Choice index: 0 = off, 1..6 = part.
            const int owner = juce::roundToInt (rawVoiceParts[(size_t) v]->load (std::memory_order_relaxed));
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
        // jumper. The engine mutes the 4P mode and flavour while the
        // 4P MODES extra is off.
        for (int v = 0; v < kNumVoices; ++v)
        {
            const auto& raw = rawVoiceCards[(size_t) v];
            auto& applied = appliedVoiceCards[(size_t) v];
            const int card = juce::roundToInt (raw[0]->load (std::memory_order_relaxed));
            const int mix = juce::roundToInt (raw[1]->load (std::memory_order_relaxed));
            const int flavour = juce::roundToInt (raw[2]->load (std::memory_order_relaxed));
            if (card != applied[0])
                engine->SetVoiceCard ((uint8_t) v, (uint8_t) juce::jmin (card, 2), card == 3);
            if (mix != applied[1] || flavour != applied[2])
                engine->SetVoiceFourPoleExtras ((uint8_t) v, (uint8_t) mix, (uint8_t) flavour);
            applied = { card, mix, flavour };
        }

        // EXTRAS. A change to how notes reach the voices (voice modes,
        // unison) first releases every note, so none hangs on a card the new
        // allocation no longer knows about. VOICE ROUTING only picks the INIT ALL
        // layout, so it releases nothing.
        const uint32_t mask = extrasMask();
        if (appliedExtrasMask != (int64_t) mask)
        {
            const uint32_t allocation = additionBit (AdditionId::VoiceModes) | additionBit (AdditionId::Unison);
            if (appliedExtrasMask >= 0 && (((uint32_t) appliedExtrasMask ^ mask) & allocation) != 0)
                engine->AllNotesOff();
            appliedExtrasMask = mask;
        }
        if (engine->additions() != mask)
            engine->SetAdditions (mask);

        // VOICE MODES off: voicing per part, as on the hardware. UNISON off:
        // one card per note.
        const int mode = (mask & additionBit (AdditionId::VoiceModes)) != 0
                             ? juce::roundToInt (voiceMode->load (std::memory_order_relaxed)) : 0;
        const int voices = (mask & additionBit (AdditionId::Unison)) != 0
                               ? juce::roundToInt (unison->load (std::memory_order_relaxed)) : 1;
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
            const auto& raw = rawParameters[(size_t) part];
            auto& applied = appliedValues[(size_t) part];

            for (size_t i = 0; i < raw.size(); ++i)
            {
                const auto& info = ambika::plugin::GetParameter ((int) i);
                const int value = toEngineValue (info, raw[i]->load (std::memory_order_relaxed));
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
            if (settingsChanged)
                enginePart.SetSettings (settings);

            // MIDI channel and keyboard split.
            const std::array<int, 3> range { juce::roundToInt (rawKeyRange[(size_t) part][0]->load (std::memory_order_relaxed)),
                                             juce::roundToInt (rawKeyRange[(size_t) part][1]->load (std::memory_order_relaxed)),
                                             juce::roundToInt (rawKeyRange[(size_t) part][2]->load (std::memory_order_relaxed)) };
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

    void AmbikaAudioProcessor::handleMidi (const juce::MidiMessage& message)
    {
        const auto channel = (uint8_t) juce::jlimit (0, 15, message.getChannel() - 1);
        if (message.isNoteOn())
            engine->NoteOn (channel, (uint8_t) message.getNoteNumber(), message.getVelocity());
        else if (message.isNoteOff())
            engine->NoteOff (channel, (uint8_t) message.getNoteNumber());
        else if (message.isPitchWheel())
            engine->PitchBend (channel, (uint16_t) message.getPitchWheelValue());
        else if (message.isController())
            engine->ControlChange (channel, (uint8_t) message.getControllerNumber(),
                                   (uint8_t) message.getControllerValue());
        else if (message.isChannelPressure())
            engine->ChannelPressure (channel, (uint8_t) message.getChannelPressureValue());
        else if (message.isAftertouch())
            engine->PolyPressure (channel, (uint8_t) message.getNoteNumber(),
                                  (uint8_t) message.getAfterTouchValue());
    }

    void AmbikaAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
    {
        juce::ScopedNoDenormals noDenormals;
        const int numSamples = buffer.getNumSamples();
        if ((int) left.size() < numSamples)
        {
            left.resize ((size_t) numSamples);  // Only if the host breaks its own block size.
            right.resize ((size_t) numSamples);
            voiceScratch.resize ((size_t) numSamples * 2 * kNumVoices);
        }

        applyParameters();

        // A voice set to "own output" plays there only while the host has
        // that bus enabled; otherwise it stays in the main mix.
        int busMask = 0, directMask = 0;
        for (int v = 0; v < kNumVoices; ++v)
        {
            if (auto* bus = getBus (false, kVoiceBusOffset + v); bus != nullptr && bus->isEnabled()
                                                                  && bus->getNumberOfChannels() > 0)
                busMask |= 1 << v;
            if (juce::roundToInt (rawVoiceOutputs[(size_t) v]->load (std::memory_order_relaxed)) == 1
                && (busMask & (1 << v)) && extraOn (AdditionId::OwnOutputs))
                directMask |= 1 << v;
        }
        engine->SetDirectOutputs ((uint8_t) directMask);
        voiceBusMask.store (busMask, std::memory_order_relaxed);
        voiceDirectMask.store (directMask, std::memory_order_relaxed);

        // Tempo and transport for synced LFOs, the arpeggiator and the
        // sequencers. The host's tempo and song position win; without them
        // (as in the standalone app) incoming MIDI clock, else the BPM knob,
        // with the clock running free from the first note.
        for (const auto metadata : midi)
            midiClock.handle (metadata.getMessage(), sampleClock + metadata.samplePosition);
        bool playing = false, hostTempo = false;
        double ppq = 0.0;
        if (auto* host = getPlayHead())
        {
            if (auto position = host->getPosition())
            {
                if (auto bpm = position->getBpm())
                {
                    engine->SetTempo (*bpm);
                    hostTempo = true;
                }
                if (auto songPosition = position->getPpqPosition(); songPosition && position->getIsPlaying())
                {
                    playing = true;
                    ppq = *songPosition;
                }
            }
        }
        const bool clockIn = ! playing && midiClock.present (sampleClock + numSamples);
        if (! hostTempo)
            engine->SetTempo (clockIn ? midiClock.bpm() : (double) tempo->load (std::memory_order_relaxed));
        if (clockIn && midiClock.running() && midiClock.ppq (sampleClock) >= 0.0)
        {
            playing = true;
            ppq = midiClock.ppq (sampleClock);
        }
        engine->SetClockGroove ((uint8_t) juce::roundToInt (grooveTemplate->load (std::memory_order_relaxed)),
                                (uint8_t) juce::roundToInt (grooveAmount->load (std::memory_order_relaxed)),
                                (uint8_t) juce::roundToInt (clockRelease->load (std::memory_order_relaxed)));
        engine->SetTransport (playing, ppq);
        sampleClock += numSamples;

        const size_t stride = left.size();
        auto renderTo = [&] (int from, int to)
        {
            float* voiceOutputs[2 * kNumVoices];
            for (int c = 0; c < 2 * kNumVoices; ++c)
                voiceOutputs[c] = voiceScratch.data() + (size_t) c * stride + (size_t) from;
            engine->Render (left.data() + from, right.data() + from, to - from, voiceOutputs);
        };

        // Render between MIDI events so that note timing is sample-accurate.
        int rendered = 0;
        for (const auto metadata : midi)
        {
            const int position = juce::jlimit (0, numSamples, metadata.samplePosition);
            if (position > rendered)
            {
                renderTo (rendered, position);
                rendered = position;
            }
            handleMidi (metadata.getMessage());
        }
        if (rendered < numSamples)
            renderTo (rendered, numSamples);

        // Output gain, on the mix and on every voice output.
        float* direct[kNumVoices * 2];
        int numDirect = 0;
        for (int v = 0; v < kNumVoices; ++v)
            if (directMask & (1 << v))
                for (int c = 0; c < 2; ++c)
                    direct[numDirect++] = voiceScratch.data() + (size_t) (2 * v + c) * stride;
        gainSmoothed.setTargetValue (juce::Decibels::decibelsToGain (outputGainDb()));
        for (int i = 0; i < numSamples; ++i)
        {
            const float gain = gainSmoothed.getNextValue();
            left[(size_t) i] *= gain;
            right[(size_t) i] *= gain;
            for (int c = 0; c < numDirect; ++c)
                direct[c][i] *= gain;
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
            if (! (directMask & (1 << v)))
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
        loadPresetFolderSetting (*settings);
        return new AmbikaAudioProcessorEditor (*this);
    }

    void AmbikaAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
    {
        auto tree = state.copyState();
        tree.setProperty ("stateVersion", kStateVersion, nullptr);
        tree.setProperty ("editedPart", editedPart(), nullptr);
        tree.setProperty ("oversampling", oversampling(), nullptr);
        presetManager.writeState (tree);
        if (auto xml = tree.createXml())
            copyXmlToBinary (*xml, destData);
    }

    void AmbikaAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
    {
        if (auto xml = getXmlFromBinary (data, sizeInBytes))
        {
            if (xml->hasTagName (state.state.getType()))
            {
                auto tree = juce::ValueTree::fromXml (*xml);
                setEditedPart (tree.getProperty ("editedPart", 0));
                // The project's oversampling, so that it renders the same on
                // every machine. Older projects keep this instance's setting.
                if (tree.hasProperty ("oversampling"))
                    applyOversampling ((int) tree.getProperty ("oversampling"));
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
                    const ExtrasDefaults factory;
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
                {
                    keep (voiceCardId (v), 0);
                    keep (voicePoleMixId (v), 0);
                    keep (voiceFlavourId (v), 0);
                }
                state.replaceState (tree);
                presetManager.readState (tree);
            }
        }
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ambika_plugin::AmbikaAudioProcessor();
}
