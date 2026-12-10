// Diagnostic replay of the 170 BPM Renoise callback contract.
// All values below are transport/MIDI timing, not the user's preset or project data.
static int runArp170Replay(const char* mode)
{
    const juce::String scenario(mode);
    const bool captured = scenario == "capture" || scenario == "capture-monotonic";
    const bool continuous = scenario == "continuous" || scenario == "continuous-short";
    const bool monotonic = continuous || scenario == "capture-monotonic";
    const bool shortRun = captured || scenario == "continuous-short";
    constexpr int block = 256, rate = 48000, preroll = 1254;
    const bool twoBeat = scenario == "two-beat";
    const int64_t cycleNumerator = twoBeat ? 576000 : 2304000;
    constexpr int64_t cycleDenominator = 17;
    const double loopBeats = twoBeat ? 2.0 : 8.0;
    constexpr double period = 48000.0 * 60.0 / 170.0 / 2.0;
    const int slots = shortRun ? 137 : 101 * (twoBeat ? 4 : 16);
    const int blocks = shortRun ? 4513 :
        static_cast<int>((101 * cycleNumerator - 1) / (cycleDenominator * block));
    const int repetitions = shortRun ? 9 : 101;
    struct Head final : juce::AudioPlayHead
    {
        double ppq = 0.0, loopBeats = 8.0;
        juce::int64 sample = 0;
        bool playing = false, looping = true;
        juce::Optional<PositionInfo> getPosition() const override
        {
            PositionInfo p;
            p.setBpm(170.0);
            p.setPpqPosition(ppq);
            p.setTimeInSamples(sample);
            p.setIsPlaying(playing);
            p.setIsLooping(looping);
            if(looping) p.setLoopPoints(LoopPoints{0.0,loopBeats});
            return p;
        }
    };
    Head head;
    AmbikaAudioProcessor p;
    p.setPlayHead(&head);
    head.looping = !continuous;
    head.loopBeats = loopBeats;
    bool exactState = false;
    if (const char* statePath = std::getenv("SHAMBIKA_QA_ARP170_STATE_XML"))
    {
        auto xml = juce::XmlDocument::parse(juce::File(juce::String::fromUTF8(statePath)));
        check(xml != nullptr, "ARP170 exact supplied state is readable");
        if (!xml) return 1;
        juce::MemoryBlock state;
        AmbikaAudioProcessor::copyXmlToBinary(*xml,state);
        p.setStateInformation(state.getData(),static_cast<int>(state.getSize()));
        exactState = true;
    }
    else
    {
        p.setAllExtras(false);
        for(int v=0;v<kNumVoices;++v)
            set(p,voicePartId(v),v%2==0?1.0f:2.0f);
        for(int part=0;part<kNumParts;++part)
            set(p,partChannelId(part),float(part+1));
        set(p,"arp_mode",1.0f);
        set(p,"arp_direction",0.0f);
        set(p,"arp_octave",1.0f);
        set(p,"arp_pattern",0.0f);
        set(p,"arp_divider",10.0f);
        set(p,"part_polyphony",1.0f);
        set(p,"part_volume",120.0f);
        set(p,"env1_attack",0.0f);
        set(p,"env1_decay",40.0f);
        set(p,"env1_sustain",20.0f);
        set(p,"env1_release",60.0f);
        p.setOversampling(4);
    }
    auto value=[&](const char* id)
    {
        const auto* v=p.parameters().getRawParameterValue(id);
        return v?v->load():-1.0f;
    };
    check(p.oversampling()==4 && value("arp_mode")==1.0f &&
          value("arp_divider")==10.0f && value("arp_pattern")==0.0f,
          "ARP170 fixture: 4x, ARP, six ticks/step, alternating pattern");
    p.prepareToPlay(rate,block);
    juce::AudioBuffer<float> audio(2,block);
    juce::MidiBuffer midi;
    std::array<unsigned,kNumVoices> previous{};
    auto render=[&]()
    {
        audio.clear();
        p.processBlock(audio,midi);
        midi.clear();
        unsigned delta=0;
        for(int v=0;v<kNumVoices;++v)
        {
            const unsigned next=p.voiceTriggers(v);
            delta+=(next-previous[v])&255u;
            previous[v]=next;
        }
        return delta;
    };
    unsigned idleTriggers=0;
    for(int i=0;i<preroll;++i)
        idleTriggers+=render();
    check(idleTriggers==0,"ARP170 idle native-phase seed has no attacks");
    head.playing=true;
    std::vector<unsigned> attacks(slots,0), activeProbes(slots,0);
    std::vector<float> peak(slots,0.0f);
    unsigned unexpected=0, restGateBlocks=0, activeGateBlocks=0, silentActiveBlocks=0;
    unsigned total=0;
    uint64_t pcm=14695981039346656037ull;
    int rep=0;
    auto boundary=[=](int n)->int64_t
    {
        return (int64_t(n)*cycleNumerator+cycleDenominator-1)/cycleDenominator;
    };
    for(int n=0;n<blocks;++n)
    {
        const int64_t frame=int64_t(n)*block;
        const int64_t cycle=(frame*cycleDenominator)/cycleNumerator;
        const int64_t phase=(frame*cycleDenominator)%cycleNumerator;
        head.ppq=continuous?double(frame)*170.0/(60.0*rate):
            double(phase)*loopBeats/double(cycleNumerator);
        head.sample=monotonic?frame:frame-boundary(static_cast<int>(cycle));
        while(rep<repetitions && boundary(rep)<frame+block)
        {
            const auto at=boundary(rep)-frame;
            if(at<0) { ++unexpected; ++rep; continue; }
            if(rep>0) midi.addEvent(juce::MidiMessage::noteOff(1,48),static_cast<int>(at));
            midi.addEvent(juce::MidiMessage::noteOn(1,48,(juce::uint8)127),static_cast<int>(at));
            ++rep;
        }
        const unsigned delta=render();
        total+=delta;
        const int hit=static_cast<int>(std::llround((double(frame)+block/2.0)/period));
        if(delta)
        {
            if(hit<0||hit>=slots||std::abs(double(frame)+block/2.0-hit*period)>512.0)
                unexpected+=delta;
            else attacks[hit]+=delta;
        }
        const double end=double(frame+block-1);
        const int slot=static_cast<int>(std::floor(end/period));
        const double offset=end-slot*period;
        const int gates=p.arpGateCountForTimingTest();
        if(slot>=0&&slot<slots)
        {
            if(offset>=960.0&&offset<=3360.0)
            {
                ++activeGateBlocks;
                if(gates>0)++activeProbes[slot]; else ++silentActiveBlocks;
                for(int c=0;c<2;++c)
                    for(int s=0;s<block;++s)
                        peak[slot]=std::max(peak[slot],std::abs(audio.getSample(c,s)));
            }
            if(offset>=period/2.0+960.0&&offset<=period-512.0&&gates)
                ++restGateBlocks;
        }
        if(continuous)
            for(int c=0;c<2;++c)
                for(int s=0;s<block;++s)
                {
                    const float x=audio.getSample(c,s);
                    uint32_t bits=0;
                    std::memcpy(&bits,&x,sizeof(bits));
                    pcm=(pcm^bits)*1099511628211ull;
                }
    }
    int missing=0, duplicate=0, silentSlots=0, audioMissing=0;
    auto sorted=peak;
    std::sort(sorted.begin(),sorted.end());
    const float threshold=sorted[sorted.size()/2]*0.25f;
    for(int i=0;i<slots;++i)
    {
        if(!attacks[i])
        {
            ++missing;
            std::printf("ARP170 MISSING slot=%d expected_frame=%.3f peak=%.9g gate_probes=%u\n",
                i,i*period,peak[i],activeProbes[i]);
        }
        if(attacks[i]>1) duplicate+=int(attacks[i])-1;
        if(!activeProbes[i])++silentSlots;
        if(peak[i]<threshold||peak[i]<=1e-7f)++audioMissing;
    }
    std::printf("ARP170 RESULT mode=%s state=%s blocks=%d repetitions=%d expected=%d generated=%u missing=%d duplicate=%d off_grid=%u silent_slots=%d audio_missing=%d rest_gate_blocks=%u active_gate_blocks=%u silent_active_blocks=%u pcm=%016llx\n",
        mode,exactState?"exact":"transport-fixture",blocks,rep,slots,total,missing,duplicate,
        unexpected,silentSlots,audioMissing,restGateBlocks,activeGateBlocks,silentActiveBlocks,
        static_cast<unsigned long long>(pcm));
    check(rep==repetitions,"ARP170 all scheduled host retriggers dispatched");
    check(missing==0&&total==static_cast<unsigned>(slots),"ARP170 no missing attacks");
    check(duplicate==0&&unexpected==0,"ARP170 no duplicate or off-grid attacks");
    check(silentSlots==0&&silentActiveBlocks==0&&audioMissing==0&&threshold>1e-7f,
          "ARP170 every attack has a sounding gated voice and audio");
    check(restGateBlocks==0,"ARP170 intentional rests have no active gate");
    head.playing=false;
    midi.addEvent(juce::MidiMessage::noteOff(1,48),0);
    check(render()==0&&p.arpGateCountForTimingTest()==0,
          "ARP170 stop releases without a duplicate attack");
    p.setPlayHead(nullptr);
    p.releaseResources();
    return failures?1:0;
}
