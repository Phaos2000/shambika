// Native macOS adaptation of Chat 3 whole-VST3 Windows measurement fixture, 2026-12-07.
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_events/juce_events.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <mach-o/dyld.h>
#include <time.h>
#include <thread>
#include <cstdlib>
#include <system_error>
#include <cmath>
#include <chrono>
#include <stdexcept>
#include <filesystem>
#include <string>
#include <array>
#include <numeric>
#include <memory>
// Native macOS scheduling; the Windows fixture and DSP interval remain unchanged.
#include <algorithm>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <vector>

namespace
{
    bool verbose = false;
    int problems = 0;

    juce::AudioProcessorParameter* find (juce::AudioPluginInstance& p, const juce::String& name)
    {
        for (auto* q : p.getParameters())
            if (q->getName (64) == name)
                return q;
        return nullptr;
    }

    void set (juce::AudioPluginInstance& p, const juce::String& name, const juce::String& text)
    {
        auto* q = find (p, name);
        if (q == nullptr) { std::fprintf (stderr, "missing parameter %s\n", name.toRawUTF8()); ++problems; return; }
        q->setValueNotifyingHost (q->getValueForText (text));
        const auto got = q->getCurrentValueAsText();
        if (!got.equalsIgnoreCase(text)) ++problems;
        if (verbose || ! got.equalsIgnoreCase (text))
            std::fprintf (stderr, "%s %s = %s (wanted %s)\n", got.equalsIgnoreCase (text) ? "  " : "!!",
                          name.toRawUTF8(), got.toRawUTF8(), text.toRawUTF8());
    }

    void pump()
    {
        juce::MessageManager::getInstance()->runDispatchLoopUntil(50);
    }

    bool setOversampling (juce::AudioPluginInstance& plugin, int os)
    {
        juce::MemoryBlock original;
        plugin.getStateInformation (original);
        auto outer = juce::AudioProcessor::getXmlFromBinary (original.getData(), (int) original.getSize());
        if (! outer) return false;
        auto* component = outer->getChildByName ("IComponent");
        juce::MemoryBlock bytes, state;
        if (! component || ! bytes.fromBase64Encoding (component->getAllSubText())) return false;
        auto inner = juce::AudioProcessor::getXmlFromBinary (bytes.getData(), (int) bytes.getSize());
        if (! inner) return false;
        inner->setAttribute ("oversampling", os);
        juce::AudioProcessor::copyXmlToBinary (*inner, bytes);
        component->deleteAllChildElements();
        component->addTextElement (bytes.toBase64Encoding());
        juce::AudioProcessor::copyXmlToBinary (*outer, state);
        plugin.setStateInformation (state.getData(), (int) state.getSize());
        juce::MemoryBlock check;
        plugin.getStateInformation(check);
        auto readback = juce::AudioProcessor::getXmlFromBinary(check.getData(), (int) check.getSize());
        if (!readback || !readback->getChildByName("IComponent")) return false;
        if (!bytes.fromBase64Encoding(readback->getChildByName("IComponent")->getAllSubText())) return false;
        auto verify = juce::AudioProcessor::getXmlFromBinary(bytes.getData(), (int) bytes.getSize());
        return verify && verify->getIntAttribute("oversampling", -1) == os;
    }
}


static std::filesystem::path loadedModule(const std::filesystem::path& expected)
{
    for (uint32_t i=0; i<_dyld_image_count(); ++i) {
        const char* name=_dyld_get_image_name(i);
        if (!name) continue;
        std::error_code ec;
        if (std::filesystem::equivalent(expected, name, ec) && !ec)
            return std::filesystem::canonical(name);
    }
    throw std::runtime_error("expected VST3 Mach-O image not mapped");
}
static uint64_t threadTimeNs()
{
    timespec ts{};
    if (clock_gettime(CLOCK_THREAD_CPUTIME_ID, &ts))
        throw std::runtime_error("CLOCK_THREAD_CPUTIME_ID failed");
    return uint64_t(ts.tv_sec)*1000000000ull+uint64_t(ts.tv_nsec);
}
using Clock=std::chrono::steady_clock;
#if defined(__aarch64__) || defined(__arm64__)
static constexpr const char* kArchitecture="arm64";
#elif defined(__x86_64__)
static constexpr const char* kArchitecture="x86_64";
#else
#error Unsupported macOS architecture
#endif

static int run(int argc, char** argv)
{
    if (argc < 9 || argc > 11) {
        std::fprintf(stderr, "ambika_macos_cpu_host <absolute bundle> <svf|4p|smr4|smr2|mixed> <rate> <block> <os> <directMask> <moving 0|1> <absolute output.csv> [seconds=8] [paced]\n");
        return 2;
    }
    if (!std::filesystem::path(argv[1]).is_absolute() || !std::filesystem::path(argv[8]).is_absolute())
        throw std::runtime_error("absolute bundle and summary paths required");
    const std::filesystem::path bundle = std::filesystem::canonical(argv[1]);
    const std::filesystem::path expected = std::filesystem::canonical(bundle / "Contents" / "MacOS" / "Shambika");
    const std::string patch = argv[2];
    const int rate = std::stoi(argv[3]), frames = std::stoi(argv[4]), os = std::stoi(argv[5]);
    const int mask = std::stoi(argv[6]), moving = std::stoi(argv[7]);
    const int seconds = argc > 9 ? std::stoi(argv[9]) : 8;
    const bool paced = argc == 11;
    if ((patch != "svf" && patch != "4p" && patch != "smr4" && patch != "smr2" && patch != "mixed")
        || (rate != 44100 && rate != 48000 && rate != 96000) || (frames != 64 && frames != 256 && frames != 512)
        || (os != 2 && os != 4) || mask < 0 || mask > 63 || moving < 0 || moving > 1
        || seconds < 1 || seconds > 120 || (paced && std::string(argv[10]) != "paced")
        || std::filesystem::exists(argv[8])) throw std::runtime_error("invalid workload or existing output");
    juce::ScopedJuceInitialiser_GUI juceInit;
    juce::AudioPluginFormatManager formats;
    formats.addFormat(std::make_unique<juce::VST3PluginFormat>());
    juce::OwnedArray<juce::PluginDescription> desc;
    juce::VST3PluginFormat scanner;
    scanner.findAllTypesForFile(desc, bundle.string());
    if (desc.size() != 1) throw std::runtime_error("expected exactly one VST3 component");
    juce::String error;
    auto plugin = formats.createPluginInstance(*desc[0], rate, frames, error);
    if (!plugin) throw std::runtime_error(error.toStdString());
    const auto loaded = loadedModule(expected);
    auto layout = plugin->getBusesLayout();
    if (layout.outputBuses.size() != 7) throw std::runtime_error("expected main plus six voice buses");
    for (int i=1; i<=6; ++i)
        layout.getChannelSet(false,i) = (mask & (1 << (i-1))) ? juce::AudioChannelSet::stereo() : juce::AudioChannelSet::disabled();
    if (!plugin->setBusesLayout(layout)) throw std::runtime_error("output layout refused");
    if (!setOversampling(*plugin,os)) throw std::runtime_error("oversampling readback failed");
    plugin->setRateAndBufferSizeDetails(rate, frames);
    plugin->prepareToPlay(rate,frames);
    pump();
    if (!(plugin->getBusesLayout() == layout)) throw std::runtime_error("output layout changed");
    const int channels = plugin->getTotalNumOutputChannels();
    for (auto* q : plugin->getParameters())
        if (q->getName(64).startsWith("Extra ")) q->setValueNotifyingHost(1.0f);
    set(*plugin,"Extras","On");
    set(*plugin,"Voice Mode","per part");
    const int parts = patch=="mixed" ? 3 : 1;
    for (int v=0; v<6; ++v) {
        auto voice = "Voice " + juce::String(v+1) + " ";
        int part = parts==3 ? v/2+1 : 1;
        const char* card = patch=="mixed" ? (part==1 ? "SVF" : part==2 ? "SMR4" : "4P") :
                           patch=="svf" ? "SVF" : patch=="4p" ? "4P" : patch=="smr2" ? "SMR4 2-pole" : "SMR4";
        set(*plugin,voice+"Part","part "+juce::String(part));
        set(*plugin,voice+"Output",mask & (1<<v) ? "own output" : "main");
        set(*plugin,voice+"Filter Card",card);
    }
    for (int p=1; p<=parts; ++p) {
        auto part = "P"+juce::String(p)+" ";
        set(*plugin,part+"Cutoff","90"); set(*plugin,part+"Reso","40");
        set(*plugin,part+"Voicing","poly");
        set(*plugin,"Part "+juce::String(p)+" MIDI Channel",juce::String(p));
    }
    if (problems) throw std::runtime_error("fixture parameter readback failed");
    // Capture complete host-visible patch identity before the first note.
    uint64_t fixture=1469598103934665603ull;
    auto addByte=[&](uint8_t byte){ fixture=(fixture^byte)*1099511628211ull; };
    for (auto* q:plugin->getParameters()) {
        const std::string name=q->getName(128).toStdString();
        for (char ch:name) addByte((uint8_t)ch);
        addByte(0);
        const float normalized=q->getValue();
        uint32_t bits;
        std::memcpy(&bits,&normalized,sizeof(bits));
        for(int shift=0;shift<32;shift+=8) addByte((uint8_t)(bits>>shift));
    }
    const int notes[6]={48,52,55,59,62,65};
    const double period=double(frames)/rate;
    const int warm=int(1.0/period), measured=int(seconds/period);
    juce::AudioBuffer<float> buffer(channels,frames);
    const int latency=plugin->getLatencySamples();
    // Native default thread QoS, no pinning or Windows cycle calibration.
    std::vector<double> ns; ns.reserve(measured);
    uint64_t cpuNs=0,hash=1469598103934665603ull;
    int overruns=0,latePeriod=0,misses=0,worstBlock=0;
    double worstNs=0,maxWakeUs=0;
    std::vector<double> energy(channels,0);
    const auto epoch=Clock::now()+std::chrono::milliseconds(20);
    const auto release=[&](int b) {
        return epoch+std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(period*b));
    };
    juce::MidiBuffer midi; midi.ensureSize(2048);
    for (int b=0;b<warm+measured;++b) {
        if (b==0) for (int i=0;i<6;++i)
            midi.addEvent(juce::MidiMessage::noteOn(parts==3?i/2+1:1,notes[i],(juce::uint8)100),1);
        if (moving && b%4==0) for (int p=1;p<=parts;++p) {
            auto nrpn=[&](int addr,int value,int offset){
                midi.addEvent(juce::MidiMessage::controllerEvent(p,99,0),offset);
                midi.addEvent(juce::MidiMessage::controllerEvent(p,98,addr),offset+1);
                midi.addEvent(juce::MidiMessage::controllerEvent(p,6,0),offset+2);
                midi.addEvent(juce::MidiMessage::controllerEvent(p,38,value),offset+3);
            };
            nrpn(16,32+((b/4)*7)%92,frames/4);
            nrpn(17,24+((b/4)*3)%40,frames/2);
        }
        buffer.clear();
        if (paced) {
            const auto target=release(b);
            const auto early=target-std::chrono::microseconds(60);
            if (Clock::now()<early) std::this_thread::sleep_until(early);
            while (Clock::now()<target) {}
        }
        const auto wake=Clock::now();
        const uint64_t cpuStart=threadTimeNs();
        const auto start=Clock::now();
        plugin->processBlock(buffer,midi);
        const auto finish=Clock::now();
        const uint64_t cpuEnd=threadTimeNs();
        if (b>=warm) {
            const double time=std::chrono::duration<double,std::nano>(finish-start).count();
            ns.push_back(time); cpuNs+=cpuEnd-cpuStart;
            if (time>period*1e9) ++overruns;
            if (time>worstNs) { worstNs=time; worstBlock=b; }
            if (paced) {
                const double wakeUs=std::chrono::duration<double,std::micro>(wake-release(b)).count();
                maxWakeUs=std::max(maxWakeUs,wakeUs);
                if(wakeUs>=period*1e6) ++latePeriod;
                if(finish>release(b+1)) ++misses;
            }
        }
        midi.clear();
        for (int ch=0;ch<channels;++ch) for (int i=0;i<frames;++i) {
            const float v=buffer.getSample(ch,i);
            if (!std::isfinite(v)) throw std::runtime_error("nonfinite PCM");
            uint32_t bits; std::memcpy(&bits,&v,sizeof(bits));
            hash=(hash^bits)*1099511628211ull;
            if (b>=warm) energy[ch]+=double(v)*v;
        }
    }
    for (int ch=0;ch<channels;ch+=2) {
        if (!(ch==0 && mask==63) && energy[ch]+energy[ch+1]<=1e-15)
            throw std::runtime_error("routed stereo bus silent: channel "+std::to_string(ch));
    }
    plugin->releaseResources(); plugin.reset();
    if (const auto* trace=std::getenv("SHAMBIKA_HOST_CSV")) {
        if (!std::filesystem::path(trace).is_absolute())
            throw std::runtime_error("absolute trace path required");
        FILE* out=std::fopen(trace,"wx"); if (!out) throw std::runtime_error("cannot create host trace");
        std::fprintf(out,"callback,frames,host_ns\n");
        for(int i=0;i<measured;++i) std::fprintf(out,"%d,%d,%.0f\n",warm+i,frames,ns[i]);
        if(std::fclose(out)) throw std::runtime_error("host trace write failed");
    }
    const double wall=std::accumulate(ns.begin(),ns.end(),0.0);
    const double audio=period*measured;
    std::sort(ns.begin(),ns.end());
    auto percentile=[&](double p){ return ns[std::min(ns.size()-1,size_t(ns.size()*p))]/(period*1e7); };
    FILE* out=std::fopen(argv[8],"wx"); if(!out) throw std::runtime_error("cannot create summary");
    std::fprintf(out,"patch,rate,block,os,direct_mask,moving,paced,warm,blocks,seconds,channels,latency,mean_pct,median_pct,p95_pct,p99_pct,max_pct,worst_us,worst_callback,overruns,thread_cpu_pct,max_wake_us,late_one_period,scheduled_misses,fixture_hash,pcm_hash,loaded_module,architecture,scheduling\n");
    std::fprintf(out,"%s,%d,%d,%d,%d,%d,%d,%d,%d,%.9f,%d,%d,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%d,%d,%.6f,",patch.c_str(),rate,frames,os,mask,moving,int(paced),warm,measured,audio,channels,latency,wall/(audio*1e7),percentile(.5),percentile(.95),percentile(.99),percentile(1),worstNs/1000,worstBlock,overruns,cpuNs/(audio*1e7));
    if (paced) std::fprintf(out,"%.3f,%d,%d,",maxWakeUs,latePeriod,misses); else std::fprintf(out,",,,");
    std::fprintf(out,"%016llx,%016llx,\"%s\",%s,default-qos-unpinned\n",(unsigned long long)fixture,(unsigned long long)hash,loaded.string().c_str(),kArchitecture);
    if(std::fclose(out)) throw std::runtime_error("summary write failed");
    return 0;
}

int main(int argc,char** argv)
{
    try { return run(argc,argv); }
    catch(const std::exception& e) { std::fprintf(stderr,"%s\n",e.what()); return 1; }
}