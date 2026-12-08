// QA-only Studio USB ASIO transport for the original frozen VST3.
// No physical test is authorized merely by compiling this code.
#include "StudioAsioTrial.h"
#include "CandidateIdentity.h"
#include <filesystem>
#include <map>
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

// Require the registered COM driver image to be mapped in this process;
// mere ASIO enumeration or a matching display name does not suffice.
juce::String mappedStudioDriverPath() {
    constexpr auto key = L"CLSID\\{AA574D50-0956-4E63-9079-9592460984E0}\\InprocServer32";
    wchar_t registered[32768]{};
    DWORD bytes=sizeof(registered);
    require(RegGetValueW(HKEY_CLASSES_ROOT,key,nullptr,RRF_RT_REG_SZ|RRF_RT_REG_EXPAND_SZ,
                         nullptr,registered,&bytes)==ERROR_SUCCESS,
            "Cannot resolve registered Studio ASIO COM driver path");
    const std::filesystem::path expected(registered);
    require(expected.is_absolute() && std::filesystem::is_regular_file(expected),
            "Registered Studio ASIO driver image invalid");
    auto handle=GetModuleHandleW(expected.filename().c_str());
    require(handle!=nullptr,"Studio ASIO COM driver not mapped");
    wchar_t mapped[32768]{};
    auto size=GetModuleFileNameW(handle,mapped,32768);
    require(size>0 && size<32768,"Cannot query actual Studio ASIO mapped module");
    require(_wcsicmp(std::filesystem::canonical(expected).c_str(),
                     std::filesystem::canonical(std::filesystem::path(mapped)).c_str())==0,
            "Wrong Studio USB ASIO COM driver image mapped");
    return juce::String(mapped);
}

juce::String hostParameterImage(juce::AudioPluginInstance& plugin) {
    juce::String image;
    int index=0;
    for(auto* p:plugin.getParameters())
        image << index++ << "\t" << p->getName(128) << "\t" << p->getCurrentValueAsText() << "\n";
    return image;
}

std::map<std::string,double> componentParameterImage(const juce::MemoryBlock& bytes) {
    auto outer=juce::AudioProcessor::getXmlFromBinary(bytes.getData(),(int)bytes.getSize());
    require(outer!=nullptr,"Missing VST3 outer state");
    auto* child=outer->getChildByName("IComponent");
    juce::MemoryBlock component;
    require(child && component.fromBase64Encoding(child->getAllSubText()),"Invalid VST3 component stream");
    auto xml=juce::AudioProcessor::getXmlFromBinary(component.getData(),(int)component.getSize());
    require(xml!=nullptr,"Missing component XML");
    auto tree=juce::ValueTree::fromXml(*xml);
    std::map<std::string,double> result;
    for(int i=0;i<tree.getNumChildren();++i) {
        auto entry=tree.getChild(i);
        if(entry.hasType("PARAM") && entry.hasProperty("id") && entry.hasProperty("value"))
            require(result.emplace(entry.getProperty("id").toString().toStdString(),
                         entry.getProperty("value").toString().getDoubleValue()).second,
                    "Duplicate serialized component parameter");
    }
    require(result.size()>1000,"Incomplete component parameter image");
    return result;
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
    // Output-only by default. Do not activate microphone or line inputs
    // without an explicitly approved, identified physical loopback witness.
    outputs.setBit(0); outputs.setBit(1);
    const auto error=device->open(inputs,outputs,48000.0,256);
    require(error.isEmpty() && device->isOpen(),"Studio ASIO failed to open");
    struct ScopeClose {
        juce::AudioIODevice* device = nullptr;
        bool startAttempted = false;
        bool stopAttempted = false;
        bool stopped = false;
        bool closeAttempted = false;
        bool closed = false;
        int stopCalls = 0;
        int closeCalls = 0;
        juce::String closeError;

        void start(juce::AudioIODeviceCallback* callback) {
            require(device != nullptr && !closeAttempted, "Invalid ASIO device lifecycle start");
            startAttempted = true;
            device->start(callback);
        }
        void stopOnce() {
            if (device != nullptr && startAttempted && !stopAttempted) {
                stopAttempted = true;
                device->stop();
                stopped = !device->isPlaying();
                ++stopCalls;
                if (!stopped && closeError.isEmpty())
                    closeError = "AudioIODevice::stop left the device playing";
            }
        }
        juce::String closeOnce() {
            if (device != nullptr && !closeAttempted) {
                stopOnce();
                closeAttempted = true;
                device->close(); // JUCE AudioIODevice::close() returns void.
                ++closeCalls;
                closed = !device->isOpen();
                if (!closed && closeError.isEmpty())
                    closeError = "AudioIODevice::close left the device open";
            }
            return closeError;
        }
        ~ScopeClose() noexcept {
            try { (void) closeOnce(); }
            catch (...) {}
        }
    } autoClose{device.get()};
    require(device->getName().equalsIgnoreCase(name),"Wrong activated ASIO device name");
    const auto driverMappedPath=mappedStudioDriverPath();
    const auto driverMappedSha=juce::SHA256(juce::File(driverMappedPath)).toHexString();
    const auto negotiatedRate=device->getCurrentSampleRate();
    const auto negotiatedFrames=device->getCurrentBufferSizeSamples();
    require(negotiatedRate==48000.0 && negotiatedFrames==256,
            "ASIO negotiated rate/buffer does not match approved fixture");
    require(device->getActiveOutputChannels().countNumberOfSetBits()>=2,
            "No stereo physical ASIO outputs enabled");
    const auto stateFile=folder.getChildFile("frozen-vst3-state.bin");
    const auto cutoffTextFile=folder.getChildFile("frozen-cutoff-text.txt");
    const auto parameterImageFile=folder.getChildFile("frozen-parameter-image.tsv");
    bool restoredParameterImage=false;
    if(freshProcessRestore) {
        juce::MemoryBlock state;
        require(stateFile.loadFileAsData(state) && state.getSize()>0,
                "Fresh process cannot read saved host/VST3 state");
        plugin.setStateInformation(state.getData(),(int)state.getSize());
        drainMessageThread();
        const auto recorded=cutoffTextFile.loadFileAsString().trim();
        require(recorded.isNotEmpty() && cutoff(plugin)->getCurrentValueAsText()==recorded,
                "Fresh-process component cutoff value differs from saved session");
        juce::MemoryBlock restored;
        plugin.getStateInformation(restored);
        restoredParameterImage=componentParameterImage(restored)==componentParameterImage(state)
             && parameterImageFile.existsAsFile()
             && hostParameterImage(plugin)==parameterImageFile.loadFileAsString();
        require(restoredParameterImage,"Fresh-process serialized or host-visible parameter image mismatch");
    } else {
        cutoff(plugin)->setValueNotifyingHost(0.72f);
        drainMessageThread();
    }
    plugin.releaseResources();
    plugin.setPlayConfigDetails(0,2,negotiatedRate,negotiatedFrames);
    plugin.prepareToPlay(negotiatedRate,negotiatedFrames);
    Callback callback(plugin,negotiatedRate);
    const auto nativePreStart=device->getXRunCount();
    autoClose.start(&callback);
    const auto nativeBefore=device->getXRunCount(); // raw driver counter while active
    for(int elapsed=0;elapsed<5600;elapsed+=25){
        juce::Thread::sleep(25);
        MSG message{};
        while(PeekMessageW(&message,nullptr,0,0,PM_REMOVE)) {
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
    }
    const bool playingDuringMeasurement=device->isPlaying();
    const auto nativeAfter=device->getXRunCount(); // sample before stop/reset
    const auto activeRate=device->getCurrentSampleRate();
    const auto activeFrames=device->getCurrentBufferSizeSamples();
    autoClose.stopOnce();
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
        const auto image=hostParameterImage(plugin);
        require(parameterImageFile.replaceWithData(image.toRawUTF8(),image.getNumBytesAsUTF8()),
                "Cannot save full host-visible parameter image");
        (void)componentParameterImage(saved);
    }
    const auto actualRate=device->getCurrentSampleRate();
    const auto actualFrames=device->getCurrentBufferSizeSamples();
    const auto deviceName=device->getName();
    const auto deviceType=device->getTypeName();
    const auto inputLatency=device->getInputLatencyInSamples();
    const auto outputLatency=device->getOutputLatencyInSamples();
    const auto activeRms=std::sqrt(callback.activeSum.load()/(double)std::max<juce::uint64>(1,callback.activeSamples.load()));
    const auto tailRms=std::sqrt(callback.tailSum.load()/(double)std::max<juce::uint64>(1,callback.tailSamples.load()));
    const auto inputRms=std::sqrt(callback.inputSum.load()/(double)std::max<juce::uint64>(1,callback.inputSamples.load()));

    // Close is explicitly completed and checked before writing a PASS receipt.
    // The scope destructor is only a fallback and becomes a no-op after this.
    const auto closeError=autoClose.closeOnce();
    const bool lifecyclePass=autoClose.stopAttempted && autoClose.stopped
        && autoClose.closeAttempted && autoClose.closed
        && autoClose.stopCalls==1 && autoClose.closeCalls==1
        && closeError.isEmpty();
    const bool validCallback=playingDuringMeasurement && activeRate==negotiatedRate
        && activeFrames==negotiatedFrames
        && (!freshProcessRestore || restoredParameterImage)
        && callback.callbacks.load()>100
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
    const bool validSoftware=validCallback && lifecyclePass;
    auto report=juce::var(new juce::DynamicObject());
    auto* data=report.getDynamicObject();
    data->setProperty("source",correctedCandidateSource);
    data->setProperty("module_sha256",correctedCandidateModuleSha);
    data->setProperty("phase",freshProcessRestore?"reopen":"create");
    data->setProperty("driver","Studio USB ASIO Driver");
    data->setProperty("driver_clsid","{AA574D50-0956-4E63-9079-9592460984E0}");
    data->setProperty("device_name",deviceName);
    data->setProperty("device_type",deviceType);
    data->setProperty("mapped_driver_path",driverMappedPath);
    data->setProperty("mapped_driver_sha256",driverMappedSha);
    data->setProperty("actual_driver_playing",playingDuringMeasurement);
    data->setProperty("fresh_process_parameter_image_equal",restoredParameterImage);
    data->setProperty("input_capture_enabled",false);
    data->setProperty("sample_rate_hz",negotiatedRate);
    data->setProperty("buffer_frames",negotiatedFrames);
    data->setProperty("input_latency_samples",inputLatency);
    data->setProperty("output_latency_samples",outputLatency);
    data->setProperty("device_stop_attempted",autoClose.stopAttempted);
    data->setProperty("device_stop_calls",autoClose.stopCalls);
    data->setProperty("device_stopped",autoClose.stopped);
    data->setProperty("device_close_attempted",autoClose.closeAttempted);
    data->setProperty("device_close_calls",autoClose.closeCalls);
    data->setProperty("device_closed",autoClose.closed);
    data->setProperty("device_close_error",closeError);
    data->setProperty("device_lifecycle_gate",lifecyclePass?"PASS":"FAIL");
    data->setProperty("callbacks",(juce::int64)callback.callbacks.load());
    data->setProperty("frames_delivered",(juce::int64)callback.frames.load());
    data->setProperty("callback_over_budget",(juce::int64)callback.overruns.load());
    data->setProperty("callback_gap_inferred",(juce::int64)callback.callbackGaps.load());
    data->setProperty("driver_start_notifications",(juce::int64)callback.startNotifications.load());
    data->setProperty("native_xrun_pre_start",nativePreStart);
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
