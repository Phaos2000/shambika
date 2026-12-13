#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_cryptography/juce_cryptography.h>
#include <juce_events/juce_events.h>
#include <juce_gui_basics/juce_gui_basics.h>
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <tlhelp32.h>
#include <cmath>
#include <chrono>
#include <stdexcept>
#include <filesystem>
#include <string>
#include <array>
#include <numeric>
#include <memory>
#include "realtime_schedule.h"
#include <algorithm>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <vector>
#include <atomic>
#include <cstdlib>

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
        for (MSG msg; PeekMessage (&msg, nullptr, 0, 0, PM_REMOVE);)
        {
            TranslateMessage (&msg);
            DispatchMessage (&msg);
        }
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
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE, GetCurrentProcessId());
    if (snap == INVALID_HANDLE_VALUE) throw std::runtime_error("module snapshot unavailable");
    MODULEENTRY32W entry{}; entry.dwSize = sizeof(entry);
    std::filesystem::path result;
    if (Module32FirstW(snap, &entry)) do {
        if (_wcsicmp(entry.szModule, expected.filename().c_str()) == 0 &&
            std::filesystem::equivalent(expected, entry.szExePath)) {
            result = entry.szExePath; break;
        }
    } while(Module32NextW(snap, &entry));
    CloseHandle(snap);
    if (result.empty()) throw std::runtime_error("expected VST3 module not mapped");
    return result;
}

static uint64_t threadTime100ns()
{
    FILETIME started, ended, kernel, user;
    if (!GetThreadTimes(GetCurrentThread(), &started, &ended, &kernel, &user))
        throw std::runtime_error("GetThreadTimes failed");
    auto count = [](FILETIME t) { return (uint64_t(t.dwHighDateTime) << 32) | t.dwLowDateTime; };
    return count(kernel) + count(user);
}

static int renderedResonance(juce::AudioPluginInstance& plugin)
{
    juce::MemoryBlock state, component;
    plugin.getStateInformation(state);
    const auto outer = juce::AudioProcessor::getXmlFromBinary(state.getData(), (int) state.getSize());
    const auto* node = outer ? outer->getChildByName("IComponent") : nullptr;
    if (!node || !component.fromBase64Encoding(node->getAllSubText()))
        return -1;
    const auto inner = juce::AudioProcessor::getXmlFromBinary(component.getData(), (int) component.getSize());
    if (!inner)
        return -1;
    return (int) juce::ValueTree::fromXml(*inner)
        .getChildWithProperty("id", "filter_resonance").getProperty("value", -1);
}

static void requireFreeAudioLane()
{
    const HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) throw std::runtime_error("Cannot inspect audio processes");
    PROCESSENTRY32W entry{};
    entry.dwSize = sizeof(entry);
    const std::array owners{L"ProTools.exe", L"reaper.exe", L"Renoise.exe", L"savihost.exe", L"Studio One.exe"};
    if (!Process32FirstW(snap, &entry)) {
        CloseHandle(snap);
        throw std::runtime_error("Cannot read audio process snapshot");
    }
    bool occupied = false;
    do {
        occupied |= std::any_of(owners.begin(), owners.end(),
                               [&](const auto* name) { return _wcsicmp(entry.szExeFile, name) == 0; });
    } while (Process32NextW(snap, &entry));
    CloseHandle(snap);
    if (occupied) throw std::runtime_error("A potentially competing DAW is running");
}

template <typename Render>
struct AsioRender final : juce::AudioIODeviceCallback {
    Render& render;
    const juce::AudioBuffer<float>& audio;
    const int total;
    int index = 0;
    std::atomic<bool> done{false}, failed{false};
    std::atomic<int> starts{0};

    AsioRender(Render& callback, const juce::AudioBuffer<float>& buffer, int count)
        : render(callback), audio(buffer), total(count) {}

    void audioDeviceAboutToStart(juce::AudioIODevice* device) override {
        if (starts.fetch_add(1) != 0 || !device || device->getCurrentSampleRate() != 96000.0
            || device->getCurrentBufferSizeSamples() != 64) failed.store(true);
    }
    void audioDeviceStopped() override {}
    void audioDeviceError(const juce::String&) override { failed.store(true); }

    void audioDeviceIOCallbackWithContext(const float* const*, int, float* const* outputs,
                                          int channels, int samples,
                                          const juce::AudioIODeviceCallbackContext&) override {
        if (!outputs || channels != 2 || !outputs[0] || !outputs[1] || samples != 64) {
            if (outputs && samples > 0)
                for (int c = 0; c < channels; ++c)
                    if (outputs[c]) juce::FloatVectorOperations::clear(outputs[c], samples);
            failed.store(true);
            return;
        }
        for (int c = 0; c < 2; ++c) juce::FloatVectorOperations::clear(outputs[c], samples);
        if (done.load() || failed.load()) return;
        try {
            render(index);
            const auto gain = 0.125f / float(audio.getNumChannels() / 2);
            for (int c = 0; c < audio.getNumChannels(); ++c)
                juce::FloatVectorOperations::addWithMultiply(outputs[c % 2], audio.getReadPointer(c), gain, samples);
            if (++index == total) done.store(true);
        } catch (...) {
            failed.store(true);
        }
    }
};

static int run(int argc, char** argv)
{
    if (argc < 9 || argc > 11) {
        std::fprintf(stderr, "host.exe <absolute bundle> <svf|4p|smr4|smr2|mixed> <rate> <block> <os> <directMask> <moving 0|1> <absolute output.csv> [seconds=8] [paced|asio]\n");
        return 2;
    }
    const std::filesystem::path bundle = std::filesystem::canonical(argv[1]);
    const std::filesystem::path expected = bundle / "Contents" / "x86_64-win" / "Shambika.vst3";
    const std::string patch = argv[2];
    const int rate = std::stoi(argv[3]), frames = std::stoi(argv[4]), os = std::stoi(argv[5]);
    const int mask = std::stoi(argv[6]), moving = std::stoi(argv[7]);
    const int seconds = argc > 9 ? std::stoi(argv[9]) : 8;
    const auto mode = argc == 11 ? std::string(argv[10]) : std::string{};
    const bool paced = mode == "paced", physical = mode == "asio";
    if ((patch != "svf" && patch != "4p" && patch != "smr4" && patch != "smr2" && patch != "mixed")
        || (rate != 44100 && rate != 48000 && rate != 96000) || (frames != 64 && frames != 256 && frames != 512)
        || (os != 2 && os != 4) || mask < 0 || mask > 63 || moving < 0 || moving > 1
        || seconds < 1 || seconds > 120 || (argc == 11 && !paced && !physical)
        || std::filesystem::exists(argv[8])) throw std::runtime_error("invalid workload or existing output");
    if (physical) {
        const auto* admission = std::getenv("SHAMBIKA_STUDIO_ASIO_AB");
        if (!admission || std::string(admission) != "exclusive-96k-64"
            || rate != 96000 || frames != 64 || os != 4 || !moving
            || (patch != "smr2" && patch != "smr4") || (mask != 0 && mask != 63)
            || std::getenv("SHAMBIKA_HOST_PCM"))
            throw std::runtime_error("Physical ASIO requires the confirmed exclusive 96 kHz / 64-frame comparison");
        requireFreeAudioLane();
        const auto moduleHash = juce::SHA256(juce::File(juce::String(expected.c_str()))).toHexString();
        if (moduleHash != "119a2acfe4d13ba74c01a8e8d22cfdff6b30e7f6f251c823823a7f34a0134f41"
            && moduleHash != "8beb29008c602fbed1e084224ec8b67fb4e35db01e89c5196b24c6ddbe46d188")
            throw std::runtime_error("Unqualified physical VST3 module");
    }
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
    if (!physical && (GetPriorityClass(GetCurrentProcess())!=NORMAL_PRIORITY_CLASS ||
        !SetThreadAffinityMask(GetCurrentThread(),DWORD_PTR(1)<<2) ||
        !SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_HIGHEST)))
        throw std::runtime_error("requires Normal process, logical CPU 2, Highest thread");
    LARGE_INTEGER freq,q0,q1; if (!QueryPerformanceFrequency(&freq)) throw std::runtime_error("QPC unavailable");
    ULONG64 c0,c1;
    QueryThreadCycleTime(GetCurrentThread(),&c0); QueryPerformanceCounter(&q0);
    for (volatile int spin=0;spin<200000000;++spin) {}
    QueryThreadCycleTime(GetCurrentThread(),&c1); QueryPerformanceCounter(&q1);
    const double cyclesPerSecond=double(c1-c0)*freq.QuadPart/(q1.QuadPart-q0.QuadPart);
    std::vector<double> ns; ns.reserve(measured);
    uint64_t cpuTicks=0,cycles=0,hash=1469598103934665603ull;
    int overruns=0,latePeriod=0,misses=0,worstBlock=0;
    double worstNs=0,maxWakeUs=0;
    std::vector<double> energy(channels,0);
    const auto clock=RealtimeSchedule::Clock::now;
    std::unique_ptr<RealtimeSchedule> schedule;
    if (paced) schedule=std::make_unique<RealtimeSchedule>(period);
    juce::MidiBuffer midi; midi.ensureSize(2048);
    std::unique_ptr<FILE, decltype(&std::fclose)> capture(nullptr, &std::fclose);
    if (const auto* path = std::getenv("SHAMBIKA_HOST_PCM")) {
        capture.reset(std::fopen(path, "wbx"));
        if (!capture) throw std::runtime_error("cannot create float capture");
    }
    int expectedResonance = 40;
    auto render = [&](int b) {
        if (b==0) for (int i=0;i<6;++i)
            midi.addEvent(juce::MidiMessage::noteOn(parts==3?i/2+1:1,notes[i],(juce::uint8)100),1);
        if (moving && b%8==0) for (int p=1;p<=parts;++p) {
            auto nrpn=[&](int addr,int value,int offset){
                midi.addEvent(juce::MidiMessage::controllerEvent(p,99,0),offset);
                midi.addEvent(juce::MidiMessage::controllerEvent(p,98,addr),offset+1);
                midi.addEvent(juce::MidiMessage::controllerEvent(p,6,0),offset+2);
                midi.addEvent(juce::MidiMessage::controllerEvent(p,38,value),offset+3);
            };
            const auto phase = (b/8)%36;
            expectedResonance = 43 + std::min(phase,36-phase);
            nrpn(16,60+((b/8)*13)%60,frames/4);
            nrpn(17,expectedResonance,frames/2);
        }
        buffer.clear();
        if (paced) schedule->WaitUntil(schedule->Release(b));
        const auto wake=clock();
        const uint64_t cpuStart=threadTime100ns();
        QueryThreadCycleTime(GetCurrentThread(),&c0); QueryPerformanceCounter(&q0);
        plugin->processBlock(buffer,midi);
        QueryPerformanceCounter(&q1); QueryThreadCycleTime(GetCurrentThread(),&c1);
        const uint64_t cpuEnd=threadTime100ns();
        const auto finish=clock();
        if (b>=warm) {
            const double time=double(q1.QuadPart-q0.QuadPart)*1e9/freq.QuadPart;
            ns.push_back(time); cpuTicks+=cpuEnd-cpuStart; cycles+=c1-c0;
            if (time>period*1e9) ++overruns;
            if (time>worstNs) { worstNs=time; worstBlock=b; }
            if (paced) {
                double wakeUs=std::chrono::duration<double,std::micro>(wake-schedule->Release(b)).count();
                maxWakeUs=std::max(maxWakeUs,wakeUs);
                if(wakeUs>=period*1e6) ++latePeriod;
                if(finish>schedule->Release(b+1)) ++misses;
            }
        }
        midi.clear();
        if (capture) for (int ch=0;ch<channels;++ch) {
            if (std::fwrite(buffer.getReadPointer(ch),sizeof(float),frames,capture.get()) != size_t(frames))
                throw std::runtime_error("float capture write failed");
        }
        for (int ch=0;ch<channels;++ch) for (int i=0;i<frames;++i) {
            const float v=buffer.getSample(ch,i);
            if (!std::isfinite(v)) throw std::runtime_error("nonfinite PCM");
            uint32_t bits; std::memcpy(&bits,&v,sizeof(bits));
            hash=(hash^bits)*1099511628211ull;
            if (b>=warm) energy[ch]+=double(v)*v;
        }
    };
    if (physical) {
        requireFreeAudioLane();
        std::unique_ptr<juce::AudioIODeviceType> asio(juce::AudioIODeviceType::createAudioIODeviceType_ASIO());
        if (!asio) throw std::runtime_error("ASIO backend unavailable");
        asio->scanForDevices();
        const juce::String name("Studio USB ASIO Driver");
        if (!asio->getDeviceNames(false).contains(name)) throw std::runtime_error("Studio USB ASIO unavailable");
        std::unique_ptr<juce::AudioIODevice> device(asio->createDevice(name, name));
        if (!device || device->getTypeName() != "ASIO") throw std::runtime_error("Studio ASIO binding failed");
        const auto rates = device->getAvailableSampleRates();
        const auto sizes = device->getAvailableBufferSizes();
        std::fprintf(stderr, "ASIO_CAPS,initial_rate=%.0f,initial_frames=%d,default_frames=%d\n",
                     device->getCurrentSampleRate(), device->getCurrentBufferSizeSamples(), device->getDefaultBufferSize());
        for (const auto value : rates) std::fprintf(stderr, "ASIO_RATE,%.0f\n", value);
        for (const auto value : sizes) std::fprintf(stderr, "ASIO_FRAMES,%d\n", value);
        // Open the same duplex geometry as the existing Studio 1810c fixture.
        // ASIO inputs are discarded by the benchmark callback.
        juce::BigInteger inputs, outputs;
        inputs.setBit(0);
        inputs.setBit(1);
        outputs.setBit(0);
        outputs.setBit(1);
        const auto error = device->open(inputs, outputs, rate, frames);
        if (error.isNotEmpty()) throw std::runtime_error(error.toStdString());
        if (device->getCurrentSampleRate() != rate || device->getCurrentBufferSizeSamples() != frames)
            throw std::runtime_error("Studio ASIO did not negotiate 96 kHz / 64 frames");
        AsioRender callback(render, buffer, warm + measured);
        const int before = device->getXRunCount();
        device->start(&callback);
        const auto stopAt = RealtimeSchedule::Clock::now() + std::chrono::seconds(seconds + 6);
        while (!callback.done.load() && !callback.failed.load() && RealtimeSchedule::Clock::now() < stopAt) {
            pump();
            juce::Thread::sleep(10);
        }
        device->stop();
        const int after = device->getXRunCount();
        device->close();
        std::fprintf(stderr, "ASIO,Studio USB ASIO Driver,%d,%d,%d,%d,%d\n", rate, frames,
                     before, after, callback.starts.load());
        if (callback.failed.load() || !callback.done.load() || callback.starts.load() != 1)
            throw std::runtime_error("Incomplete physical callback trial");
    } else {
        for (int b=0;b<warm+measured;++b) render(b);
    }
    if (capture && std::fclose(capture.release()) != 0) throw std::runtime_error("float capture close failed");
    const int actualResonance = renderedResonance(*plugin);
    if (moving && parts==1 && actualResonance != expectedResonance)
        throw std::runtime_error("moving resonance did not reach component state: got " +
                                 std::to_string(actualResonance) + ", expected " + std::to_string(expectedResonance));
    std::fprintf(stderr,"RESONANCE,%d,%d\n",actualResonance,expectedResonance);
    for (int ch=0;ch<channels;ch+=2) {
        if (!(ch==0 && mask==63) && energy[ch]+energy[ch+1]<=1e-15)
            throw std::runtime_error("routed stereo bus silent: channel "+std::to_string(ch));
    }
    plugin->releaseResources(); plugin.reset();
    if (const auto* trace=std::getenv("SHAMBIKA_HOST_CSV")) {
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
    std::fprintf(out,"patch,rate,block,os,direct_mask,moving,paced,warm,blocks,seconds,channels,latency,mean_pct,median_pct,p95_pct,p99_pct,max_pct,worst_us,worst_callback,overruns,thread_cpu_pct,cycle_cpu_pct,cycles_hz,max_wake_us,late_one_period,scheduled_misses,fixture_hash,pcm_hash,loaded_module\n");
    std::fprintf(out,"%s,%d,%d,%d,%d,%d,%d,%d,%d,%.9f,%d,%d,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%d,%d,%.6f,%.6f,%.0f,",patch.c_str(),rate,frames,os,mask,moving,int(paced),warm,measured,audio,channels,latency,wall/(audio*1e7),percentile(.5),percentile(.95),percentile(.99),percentile(1),worstNs/1000,worstBlock,overruns,cpuTicks*1e-5/audio,100.*cycles/(cyclesPerSecond*audio),cyclesPerSecond);
    if (paced) std::fprintf(out,"%.3f,%d,%d,",maxWakeUs,latePeriod,misses); else std::fprintf(out,",,,");
    std::fprintf(out,"%016llx,%016llx,\"%s\"\n",(unsigned long long)fixture,(unsigned long long)hash,loaded.string().c_str());
    if(std::fclose(out)) throw std::runtime_error("summary write failed");
    return 0;
}

int main(int argc,char** argv)
{
    try { return run(argc,argv); }
    catch(const std::exception& e) { std::fprintf(stderr,"%s\n",e.what()); return 1; }
}
