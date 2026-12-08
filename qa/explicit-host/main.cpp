// QA-only. Never linked into the shipped instrument. No default plugin scan.
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_cryptography/juce_cryptography.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <windows.h>
#include <psapi.h>
#include <shellapi.h>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <cmath>
#include <vector>
#include <algorithm>
#include "StudioAsioTrial.h"
#include "CandidateIdentity.h"

#if ! JUCE_ASIO || ! JUCE_PLUGINHOST_VST3
#error This QA tool requires ASIO and VST3 hosting support
#endif
namespace fs = std::filesystem;
constexpr auto frozenHash = correctedCandidateModuleSha; // generated only from authenticated producer receipt
constexpr double rate = 48000.0;
constexpr int frames = 256;

void need(bool ok, const char* why) { if (!ok) throw std::runtime_error(why); }
juce::File jf(const fs::path& p) { return juce::File(juce::String(p.c_str())); }
std::string digest(const fs::path& p) {
    need(fs::is_regular_file(p), "missing PE");
    return juce::SHA256(jf(p)).toHexString().toStdString();
}
bool same(const fs::path& a, const fs::path& b) {
    return _wcsicmp(fs::canonical(a).c_str(),fs::canonical(b).c_str()) == 0;
}
std::vector<fs::path> mapped() {
    std::vector<HMODULE> handles(4096);
    DWORD bytes=0;
    need(EnumProcessModules(GetCurrentProcess(),handles.data(),
         static_cast<DWORD>(handles.size()*sizeof(HMODULE)),&bytes) != 0, "EnumProcessModules");
    need(bytes <= handles.size()*sizeof(HMODULE), "module list truncated");
    std::vector<fs::path> result;
    for (size_t i=0; i<bytes/sizeof(HMODULE); ++i) {
        wchar_t name[32768]{};
        auto n=GetModuleFileNameW(handles[i],name,32768);
        need(n>0 && n<32768,"GetModuleFileNameW");
        fs::path p(name);
        if (_wcsicmp(p.extension().c_str(),L".vst3")==0) result.push_back(p);
    }
    return result;
}
void attest(const fs::path& expected) {
    auto m=mapped();
    need(m.size()==1,"exactly one mapped VST3 required");
    need(same(m.front(),expected),"OS module path mismatch");
    need(digest(m.front())==frozenHash,"OS module SHA mismatch");
    std::cout << "MAPPED_PATH=" << jf(m.front()).getFullPathName().toRawUTF8()
              << "\nMAPPED_SHA=" << digest(m.front()) << "\nMAPPED_COUNT=1\n" << std::flush;
}
struct Signal { double peak=0, sum=0; size_t count=0; };
Signal render(juce::AudioPluginInstance& p, int blocks, int event) {
    Signal s;
    juce::AudioBuffer<float> a(std::max(2,std::max(p.getTotalNumInputChannels(),
                                                  p.getTotalNumOutputChannels())),frames);
    for (int b=0;b<blocks;++b) {
        a.clear();
        juce::MidiBuffer midi;
        if (b==0 && event==1) midi.addEvent(juce::MidiMessage::noteOn(1,60,(juce::uint8)100),0);
        if (b==0 && event==2) midi.addEvent(juce::MidiMessage::noteOff(1,60),0);
        p.processBlock(a,midi);
        for(int c=0;c<2;++c) for(int i=0;i<frames;++i) {
            double x=a.getSample(c,i);
            need(std::isfinite(x),"nonfinite audio");
            s.peak=std::max(s.peak,std::abs(x)); s.sum+=x*x; ++s.count;
        }
    }
    return s;
}
juce::AudioProcessorParameter* cutoff(juce::AudioPluginInstance& p) {
    for(auto* x:p.getParameters()) if(x->getName(64)=="P1 Cutoff") return x;
    throw std::runtime_error("P1 Cutoff missing");
}
int main() {
    try {
        int argc=0;
        auto argv=CommandLineToArgvW(GetCommandLineW(),&argc);
        const bool physical = argv && argc==6 && std::wstring(argv[3])==L"--studio-asio"
            && (std::wstring(argv[5])==L"create" || std::wstring(argv[5])==L"reopen");
        need(argv && (argc==3 || physical) && std::wstring(argv[1])==L"--vst3",
             "usage: --vst3 absolute-bundle [--studio-asio absolute-session-directory create|reopen]");
        fs::path evidenceDir;
        bool freshRestore=false;
        if(physical){
            evidenceDir=fs::path(argv[4]);
            freshRestore=std::wstring(argv[5])==L"reopen";
            const auto* admitted=std::getenv("SHAMBIKA_025_EXACT_ASIO_GRANT_VALIDATED");
            need(admitted && std::string(admitted)=="1",
                 "Refusing physical ASIO without separately validated owner-issued lease");
        }
        fs::path bundle(argv[2]); LocalFree(argv);
        need(bundle.is_absolute() && fs::is_directory(bundle),"absolute bundle required");
        bundle=fs::canonical(bundle);
        need(_wcsicmp(bundle.filename().c_str(),L"Shambika.vst3")==0,"unexpected bundle name");
        auto pe=bundle/L"Contents"/L"x86_64-win"/L"Shambika.vst3";
        need(digest(pe)==frozenHash,"preload PE SHA mismatch");
        size_t candidates=0;
        for(auto& entry:fs::recursive_directory_iterator(bundle))
            if(entry.is_regular_file() && _wcsicmp(entry.path().extension().c_str(),L".vst3")==0) ++candidates;
        need(candidates==1,"ambiguous bundle");
        auto meta=jf(bundle/L"Contents"/L"Resources"/L"moduleinfo.json").loadFileAsString();
        need(meta.contains("ABCDEF019182FAEB416B767353686231"),"component CID missing from package metadata");
        need(mapped().empty(),"VST3 present before explicit discovery");
        juce::ScopedJuceInitialiser_GUI init;
        juce::AudioPluginFormatManager formats;
        formats.addFormat(std::make_unique<juce::VST3PluginFormat>());
        juce::OwnedArray<juce::PluginDescription> descriptions;
        juce::VST3PluginFormat vst3;
        vst3.findAllTypesForFile(descriptions,jf(bundle).getFullPathName());
        need(descriptions.size()==1,"one explicit instrument description required");
        auto& d=*descriptions[0];
        need(d.name=="Shambika" && d.manufacturerName=="Phaos" && d.isInstrument
             && same(fs::path(d.fileOrIdentifier.toWideCharPointer()),bundle),"description identity mismatch");
        std::cout<<"TYPE_COUNT=1\nTYPE="<<d.name.toRawUTF8()<<"\nTYPE_UID="<<d.uniqueId<<"\n";
        // Creates the ASIO device type object only. Never enumerates or opens hardware in this gate.
        std::unique_ptr<juce::AudioIODeviceType> asio(juce::AudioIODeviceType::createAudioIODeviceType_ASIO());
        need(asio && asio->getTypeName()=="ASIO","ASIO type unavailable");
        std::cout<<"ASIO_COMPILED=1\nASIO_DEVICE_OPENED=0\n";
        auto open=[&] {
            juce::String error;
            auto p=formats.createPluginInstance(d,rate,frames,error);
            if(!p) throw std::runtime_error(error.toStdString());
            attest(pe);
            p->setPlayConfigDetails(0,2,rate,frames);
            p->prepareToPlay(rate,frames);
            return p;
        };
        if(physical){
            auto p=open(); // Attested exact OS-mapped frozen module BEFORE ASIO activation.
            const auto code=RunStudioAsioTrial(*asio,*p,evidenceDir,freshRestore);
            p->releaseResources();
            p.reset();
            return code;
        }
        auto pumpHostMessages=[] {
            // JUCE/VST3 controller-to-component publication can require the
            // normal host message thread. No sleeping or pumping in callbacks.
            for (int tick=0;tick<14;++tick) {
                MSG m{};
                while(PeekMessageW(&m,nullptr,0,0,PM_REMOVE)) {
                    TranslateMessage(&m);
                    DispatchMessageW(&m);
                }
                juce::Timer::callPendingTimersSynchronously();
                juce::Thread::sleep(10);
            }
        };
        auto storedCutoff = [](const juce::MemoryBlock& bytes) {
            auto outer=juce::AudioProcessor::getXmlFromBinary(bytes.getData(),(int)bytes.getSize());
            need(outer != nullptr,"VST3 outer state unavailable");
            auto* node=outer->getChildByName("IComponent");
            need(node != nullptr,"VST3 component state missing");
            juce::MemoryBlock component;
            need(component.fromBase64Encoding(node->getAllSubText()),"VST3 state decode failed");
            auto inner=juce::AudioProcessor::getXmlFromBinary(component.getData(),(int)component.getSize());
            need(inner != nullptr,"invalid component state");
            auto tree=juce::ValueTree::fromXml(*inner);
            auto field=tree.getChildWithProperty("id","filter_cutoff");
            need(field.isValid(),"serialized filter_cutoff missing");
            return field.getProperty("value").toString().getDoubleValue();
        };
        auto p=open();
        cutoff(*p)->setValueNotifyingHost(0.731f);
        const auto requested=cutoff(*p)->getValue();
        juce::MemoryBlock immediateState;
        p->getStateInformation(immediateState); // retained negative/control witness
        need(immediateState.getSize()>0,"empty immediate state");
        auto first=render(*p,120,1);
        auto release=render(*p,500,2);
        auto tail=render(*p,32,0);
        pumpHostMessages();
        const auto val=cutoff(*p)->getValue();
        need(std::abs(requested-val)<0.0001,"source cutoff changed after host message publication");
        juce::MemoryBlock state;
        p->getStateInformation(state);
        need(state.getSize()>0,"empty post-publication state");
        const auto textAtSave=cutoff(*p)->getCurrentValueAsText();
        const auto rawInState=storedCutoff(state);
        const auto rawImmediate=storedCutoff(immediateState);
        std::cout << "STATE_IMMEDIATE_BYTES=" << immediateState.getSize()
                  << "\nSTATE_PUBLISHED_BYTES=" << state.getSize()
                  << "\nSTATE_IMMEDIATE_CUTOFF_RAW=" << rawImmediate
                  << "\nSTATE_PUBLISHED_CUTOFF_RAW=" << rawInState
                  << "\nCUTOFF_REQUESTED=" << requested
                  << "\nCUTOFF_SOURCE_AFTER_PUMP=" << val
                  << "\nCUTOFF_SOURCE_TEXT=" << textAtSave.toRawUTF8() << "\n" << std::flush;
        need(std::abs(rawInState-textAtSave.getDoubleValue())<0.0001,
             "serialized cutoff does not match discrete musical value");
        need(first.peak>1e-5,"silent note");
        need(tail.peak < first.peak*0.01,"release did not decay");
        p->releaseResources(); p.reset();
        auto q=open();
        q->setStateInformation(state.getData(),static_cast<int>(state.getSize()));
        const auto immediateRecalled=cutoff(*q)->getValue();
        pumpHostMessages();
        const auto recalled=cutoff(*q)->getValue();
        const auto recalledText=cutoff(*q)->getCurrentValueAsText();
        std::cout << "CUTOFF_RECALLED_IMMEDIATE=" << immediateRecalled
                  << "\nCUTOFF_RECALLED_AFTER_PUMP=" << recalled
                  << "\nCUTOFF_RECALLED_TEXT=" << recalledText.toRawUTF8() << "\n" << std::flush;
        // Numeric host values may be quantized from arbitrary controller
        // fractions to a discrete 0..127 component field on project save.
        // Require the actual serialized musical value and recalled text match.
        need(recalledText==textAtSave
             && std::abs(rawInState-recalledText.getDoubleValue())<0.0001,
             "serialized cutoff musical value recall mismatch after host delivery");
        auto second=render(*q,120,1);
        need(second.peak>1e-5,"reopened silent note");
        render(*q,500,2);
        q->releaseResources(); q.reset();
        std::cout<<"NOTE_PEAK="<<first.peak<<"\nNOTE_RMS="<<std::sqrt(first.sum/first.count)
                 <<"\nRELEASE_PEAK="<<release.peak<<"\nTAIL_PEAK="<<tail.peak
                 <<"\nSTATE_BYTES="<<state.getSize()<<"\nCUTOFF_SAVED="<<val
                 <<"\nCUTOFF_RECALLED="<<recalled<<"\nREOPEN_NOTE_PEAK="<<second.peak
                 <<"\nDUMMY_GATE=PASS\n"<<std::flush;
        return 0;
    } catch(const std::exception& e) { std::cerr<<"FAIL: "<<e.what()<<std::endl; return 1; }
}
