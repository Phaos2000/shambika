// QA-only Studio USB ASIO transport for the original frozen VST3.
// No physical test is authorized merely by compiling this code.
#include "StudioAsioTrial.h"
#include <juce_cryptography/juce_cryptography.h>
#include <windows.h>
#include <atomic>
#include <cstdlib>
#include <string>
#include <algorithm>
#include <cmath>
#include <iostream>
#include <memory>
#include <stdexcept>

namespace {
void require (bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}
void validateStudioRegistration() {
    HKEY key = nullptr;
    const auto open = RegOpenKeyExW(HKEY_LOCAL_MACHINE,
        L"SOFTWARE\\ASIO\\Studio USB ASIO Driver", 0, KEY_READ, &key);
    require(open == ERROR_SUCCESS && key != nullptr,
            "Studio USB ASIO registry entry unavailable");
    wchar_t guid[96]{};
    DWORD size = sizeof(guid), type = 0;
    const auto read = RegQueryValueExW(key,L"CLSID",nullptr,&type,
                                      reinterpret_cast<LPBYTE>(guid),&size);
    RegCloseKey(key);
    require(read == ERROR_SUCCESS && type == REG_SZ
            && _wcsicmp(guid,L"{AA574D50-0956-4E63-9079-9592460984E0}") == 0,
            "Studio USB ASIO registration CLSID mismatch");
}

struct Callback final : juce::AudioIODeviceCallback {
    juce::AudioPluginInstance& instrument;
    explicit Callback(juce::AudioPluginInstance& i, double sr)
        : instrument(i), sampleRate(sr) {
        midi.ensureSize(1024);
        QueryPerformanceFrequency(&frequency);
    }
    juce::MidiBuffer midi;
    double sampleRate;
    LARGE_INTEGER frequency{};
    std::atomic<juce::int64> previousStart{0};
    std::atomic<juce::uint64> frames{0}, callbacks{0};
    std::atomic<juce::uint64> nonfinite{0}, clipped{0}, overruns{0}, callbackGaps{0}, wrongBuffers{0}, startNotifications{0};
    std::atomic<double> activeSum{0}, tailSum{0}, inputSum{0}, maxPeak{0};
    std::atomic<juce::uint64> activeSamples{0}, tailSamples{0}, inputSamples{0};
    std::atomic<bool> driverRestart{false}, audioError{false};

    void audioDeviceAboutToStart(juce::AudioIODevice* device) override {
        if (startNotifications.fetch_add(1)>0) driverRestart.store(true);
        if (device == nullptr || device->getCurrentSampleRate() != sampleRate
            || device->getCurrentBufferSizeSamples() != 256) driverRestart.store(true);
    }
    void audioDeviceStopped() override {}
    void audioDeviceError(const juce::String&) override { audioError.store(true); }

    void audioDeviceIOCallbackWithContext(const float* const* inputs, int numInputs,
                                          float* const* outputs, int numOutputs,
                                          int samples,
                                          const juce::AudioIODeviceCallbackContext&) override {
        const auto clearOutputs = [&] {
            for (int ch=0;ch<numOutputs;++ch)
                if(outputs != nullptr && outputs[ch] != nullptr && samples>0)
                    juce::FloatVectorOperations::clear(outputs[ch],samples);
        };
        if (samples<=0 || samples>4096 || numOutputs<2 || outputs==nullptr
            || outputs[0]==nullptr || outputs[1]==nullptr) {
            wrongBuffers.fetch_add(1);
            clearOutputs();
            return;
        }
        clearOutputs();
        LARGE_INTEGER begin{},end{};
        QueryPerformanceCounter(&begin);
        const auto prior=previousStart.exchange(begin.QuadPart);
        const auto expectedTicks=(double)samples * (double)frequency.QuadPart / sampleRate;
        if(prior>0 && ((double)(begin.QuadPart-prior))>1.6*expectedTicks)
            callbackGaps.fetch_add(1);
        const auto startFrame=frames.load(std::memory_order_relaxed);
        midi.clear();
        if(startFrame==0)
            midi.addEvent(juce::MidiMessage::noteOn(1,60,(juce::uint8)100),0);
        const auto noteOff=(juce::uint64)(sampleRate*2.0);
        if(startFrame<=noteOff && noteOff<startFrame+(juce::uint64)samples)
            midi.addEvent(juce::MidiMessage::noteOff(1,60),(int)(noteOff-startFrame));
        try {
            float* channels[]{outputs[0],outputs[1]};
            juce::AudioBuffer<float> audio(channels,2,samples);
            instrument.processBlock(audio,midi);
        } catch(...) {
            audioError.store(true);
            clearOutputs();
        }
        double activeSq=0, tailSq=0, capturedSq=0, peak=0;
        juce::uint64 activeCount=0, tailCount=0, captureCount=0, nanCount=0, clippedCount=0;
        const auto tailStart=(juce::uint64)(sampleRate*4.0);
        for(int n=0;n<samples;++n) {
            for(int ch=0;ch<2;++ch) {
                auto v=outputs[ch][n];
                if(!std::isfinite(v)){++nanCount;v=0;outputs[ch][n]=0;}
                const double x=(double)v;
                peak=std::max(peak,std::abs(x));
                if(std::abs(x)>1.001)++clippedCount;
                if(startFrame+(juce::uint64)n < noteOff){activeSq+=x*x;++activeCount;}
                else if(startFrame+(juce::uint64)n >=tailStart){tailSq+=x*x;++tailCount;}
            }
            for(int ch=0;ch<std::min(numInputs,2);++ch) {
                if(inputs==nullptr || inputs[ch]==nullptr)continue;
                const auto x=(double)inputs[ch][n];
                if(std::isfinite(x)){capturedSq+=x*x;++captureCount;}
            }
        }
        activeSum.fetch_add(activeSq);
        tailSum.fetch_add(tailSq);
        inputSum.fetch_add(capturedSq);
        activeSamples.fetch_add(activeCount);
        tailSamples.fetch_add(tailCount);
        inputSamples.fetch_add(captureCount);
        nonfinite.fetch_add(nanCount);
        clipped.fetch_add(clippedCount);
        auto current=maxPeak.load();
        while(current<peak && !maxPeak.compare_exchange_weak(current,peak)){}
        QueryPerformanceCounter(&end);
        if((double)(end.QuadPart-begin.QuadPart)>expectedTicks)overruns.fetch_add(1);
        frames.fetch_add((juce::uint64)samples);
        callbacks.fetch_add(1);
    }
};

juce::AudioProcessorParameter* cutoff(juce::AudioPluginInstance& p) {
    for(auto* parameter:p.getParameters())
        if(parameter->getName(64)=="P1 Cutoff")return parameter;
    throw std::runtime_error("Missing P1 Cutoff");
}
void drainMessageThread() {
    for(int tick=0;tick<15;++tick) {
        MSG message{};
        while(PeekMessageW(&message,nullptr,0,0,PM_REMOVE)) {
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
        juce::Timer::callPendingTimersSynchronously();
        juce::Thread::sleep(10);
    }
}
} // namespace

int RunStudioAsioTrial(juce::AudioIODeviceType& asio,
                       juce::AudioPluginInstance& plugin,
                       const std::filesystem::path& evidenceDirectory,
                       bool freshProcessRestore) {
    // The external owner-issued reservation wrapper must set this only after
    // validating grant, time window, protected lease and package hash.
    const auto* admitted=std::getenv("SHAMBIKA_025_EXACT_ASIO_GRANT_VALIDATED");
    require(admitted!=nullptr && std::string(admitted)=="1",
            "No validated time-bounded physical Studio ASIO admission");
    require(evidenceDirectory.is_absolute(),"ASIO evidence directory must be absolute");
    juce::File folder(juce::String(evidenceDirectory.c_str()));
    require(folder.createDirectory().wasOk(),"Cannot create QA evidence folder");
    validateStudioRegistration();
    asio.scanForDevices();
    const juce::String name("Studio USB ASIO Driver");
    const auto available=asio.getDeviceNames(false);
    require(available.contains(name,true),"Exact Studio USB ASIO device not enumerated");
    std::unique_ptr<juce::AudioIODevice> device(asio.createDevice(name,name));
    require(device!=nullptr && device->getTypeName()=="ASIO",
            "ASIO-only device binding failed; no fallback permitted");
    juce::BigInteger inputs, outputs;
    inputs.setBit(0); inputs.setBit(1);
    outputs.setBit(0); outputs.setBit(1);
    const auto error=device->open(inputs,outputs,48000.0,256);
    require(error.isEmpty() && device->isOpen(),"Studio ASIO failed to open");
    struct ScopeClose {
        juce::AudioIODevice* device;
        ~ScopeClose(){if(device){device->stop();device->close();}}
    } autoClose{device.get()};
    const auto negotiatedRate=device->getCurrentSampleRate();
    const auto negotiatedFrames=device->getCurrentBufferSizeSamples();
    require(negotiatedRate==48000.0 && negotiatedFrames==256,
            "ASIO negotiated rate/buffer does not match approved fixture");
    require(device->getActiveOutputChannels().countNumberOfSetBits()>=2,
            "No stereo physical ASIO outputs enabled");
    const auto stateFile=folder.getChildFile("frozen-vst3-state.bin");
    const auto cutoffTextFile=folder.getChildFile("frozen-cutoff-text.txt");
    if(freshProcessRestore) {
        juce::MemoryBlock state;
        require(stateFile.loadFileAsData(state) && state.getSize()>0,
                "Fresh process cannot read saved host/VST3 state");
        plugin.setStateInformation(state.getData(),(int)state.getSize());
        drainMessageThread();
        const auto recorded=cutoffTextFile.loadFileAsString().trim();
        require(recorded.isNotEmpty() && cutoff(plugin)->getCurrentValueAsText()==recorded,
                "Fresh-process component cutoff value differs from saved session");
    } else {
        cutoff(plugin)->setValueNotifyingHost(0.72f);
        drainMessageThread();
    }
    plugin.releaseResources();
    plugin.setPlayConfigDetails(0,2,negotiatedRate,negotiatedFrames);
    plugin.prepareToPlay(negotiatedRate,negotiatedFrames);
    const auto nativeBefore=device->getXRunCount();
    Callback callback(plugin,negotiatedRate);
    device->start(&callback);
    for(int elapsed=0;elapsed<5600;elapsed+=25){
        juce::Thread::sleep(25);
        MSG message{};
        while(PeekMessageW(&message,nullptr,0,0,PM_REMOVE)) {
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
    }
    device->stop();
    const auto nativeAfter=device->getXRunCount();
    plugin.releaseResources();
    drainMessageThread();
    juce::MemoryBlock saved;
    plugin.getStateInformation(saved);
    require(saved.getSize()>0,"Studio ASIO session produced empty project component state");
    if(!freshProcessRestore) {
        require(stateFile.replaceWithData(saved.getData(),saved.getSize()),
                "Cannot save QA host component state");
        require(cutoffTextFile.replaceWithText(cutoff(plugin)->getCurrentValueAsText()),
                "Cannot save independent cutoff state witness");
    }
    const auto actualRate=device->getCurrentSampleRate();
    const auto actualFrames=device->getCurrentBufferSizeSamples();
    const auto activeRms=std::sqrt(callback.activeSum.load()/(double)std::max<juce::uint64>(1,callback.activeSamples.load()));
    const auto tailRms=std::sqrt(callback.tailSum.load()/(double)std::max<juce::uint64>(1,callback.tailSamples.load()));
    const auto inputRms=std::sqrt(callback.inputSum.load()/(double)std::max<juce::uint64>(1,callback.inputSamples.load()));
    const bool validSoftware=callback.callbacks.load()>100
        && callback.frames.load()>=240000
        && callback.nonfinite.load()==0
        && callback.clipped.load()==0
        && callback.callbackGaps.load()==0
        && callback.audioError.load()==false
        && callback.wrongBuffers.load()==0
        && !callback.driverRestart.load()
        && callback.maxPeak.load()>1e-6
        && activeRms>1e-6
        && tailRms<0.001
        && callback.overruns.load()==0
        && actualRate==negotiatedRate && actualFrames==negotiatedFrames
        && (nativeBefore<0 || nativeAfter<0 || nativeAfter==nativeBefore);
    auto report=juce::var(new juce::DynamicObject());
    auto* data=report.getDynamicObject();
    data->setProperty("source","ef9f6a074fba51aff074c41d670cf6af96b2eab5");
    data->setProperty("phase",freshProcessRestore?"reopen":"create");
    data->setProperty("driver","Studio USB ASIO Driver");
    data->setProperty("driver_clsid","{AA574D50-0956-4E63-9079-9592460984E0}");
    data->setProperty("device_name",device->getName());
    data->setProperty("device_type",device->getTypeName());
    data->setProperty("sample_rate_hz",negotiatedRate);
    data->setProperty("buffer_frames",negotiatedFrames);
    data->setProperty("input_latency_samples",device->getInputLatencyInSamples());
    data->setProperty("output_latency_samples",device->getOutputLatencyInSamples());
    data->setProperty("callbacks",(juce::int64)callback.callbacks.load());
    data->setProperty("frames_delivered",(juce::int64)callback.frames.load());
    data->setProperty("callback_over_budget",(juce::int64)callback.overruns.load());
    data->setProperty("callback_gap_inferred",(juce::int64)callback.callbackGaps.load());
    data->setProperty("native_xrun_before",nativeBefore);
    data->setProperty("native_xrun_after",nativeAfter);
    data->setProperty("native_xrun_supported",nativeBefore>=0&&nativeAfter>=0);
    data->setProperty("nonfinite_samples",(juce::int64)callback.nonfinite.load());
    data->setProperty("clipped_samples",(juce::int64)callback.clipped.load());
    data->setProperty("main_peak",callback.maxPeak.load());
    data->setProperty("active_rms",activeRms);
    data->setProperty("tail_rms",tailRms);
    data->setProperty("physical_input_rms_unattributed",inputRms);
    data->setProperty("state_bytes",(juce::int64)saved.getSize());
    data->setProperty("state_sha256",juce::SHA256(saved.getData(),saved.getSize()).toHexString());
    data->setProperty("software_callback_gate",validSoftware?"PASS":"FAIL");
    data->setProperty("analogue_output_witness","OPEN_NO_AUTHENTICATED_LOOPBACK");
    data->setProperty("native_driver_overloads",nativeBefore<0||nativeAfter<0
                     ?"UNKNOWN_UNSUPPORTED":"REPORTED_DIFFERENCE");
    const auto dest=folder.getChildFile(freshProcessRestore?"studio-asio-reopen.json":"studio-asio-create.json");
    require(dest.replaceWithText(juce::JSON::toString(report,true)),
            "Failed writing physical ASIO session evidence");
    std::cout<<"STUDIO_ASIO_SOFTWARE_GATE="<<(validSoftware?"PASS":"FAIL")
             <<"\nSTUDIO_ASIO_EVIDENCE="<<dest.getFullPathName().toRawUTF8()
             <<"\nSTUDIO_ASIO_ANALOG_WITNESS=OPEN\n"<<std::flush;
    return validSoftware ? 0 : 1;
}
