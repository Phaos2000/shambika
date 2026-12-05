// GPL-3.0-or-later. Dedicated stock waveform acceptance; never scan/load before isolation.
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginParameters.h"
#include "Extras.h"
#include "AmbikaImport.h"
#include "preview.h"
#include "yam_oscillator.h"
#include <array>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <stdexcept>
#include <vector>
#include <memory>
#include <cstdio>

namespace {
namespace ap = ambika::plugin;
namespace ui = ambika_plugin;
namespace fmt = ambika_plugin::ambika_format;
using Values = std::vector<int>;
constexpr int blockSize = 256;
void require(bool ok, const char* why) { if (!ok) throw std::runtime_error(why); }

// The argument must identify a separately approved disposable profile root.
// Verify the same OS special-folder API the VST3 uses, not environment guesses.
bool isolated(const juce::File& root) {
#if defined(AMBIKA_TEST_ISOLATED_PATHS)
    namespace fs = std::filesystem;
    auto blocked = [] (const char* reason) { std::fprintf(stderr, "isolation preflight: %s\n", reason); return false; };
    if (!root.isDirectory()) return blocked("configured root does not exist");
    std::error_code ec;
    const fs::path canonicalRoot = fs::canonical(root.getFullPathName().toStdString(), ec);
    if (ec) return blocked("cannot canonicalize configured root");
    const fs::path configuredRoot = fs::canonical(AMBIKA_TEST_DATA_ROOT, ec);
    if (ec || canonicalRoot != configuredRoot) return blocked("provided root does not match compiled root");
    const auto app = root.getChildFile("AppData");
    const auto docs = root.getChildFile("Documents");
    if (!app.isDirectory() || !docs.isDirectory()) return blocked("AppData and Documents subdirectories are required");
    const fs::path canonicalApp = fs::canonical(app.getFullPathName().toStdString(), ec);
    if (ec) return blocked("cannot canonicalize test AppData");
    const fs::path canonicalDocs = fs::canonical(docs.getFullPathName().toStdString(), ec);
    if (ec) return blocked("cannot canonicalize test Documents");
    auto sameOrBelow = [] (const fs::path& path, const fs::path& parent) {
        const auto rel = path.lexically_relative(parent);
        // lexical_relative() is empty for unrelated Windows volumes as well
        // as for equality. Treat only true equality as containment.
        if (rel.empty()) return path == parent;
        return rel == "." || (!rel.is_absolute() && *rel.begin() != "..");
    };
    const auto systemApp = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory);
    const auto systemDocs = juce::File::getSpecialLocation(juce::File::userDocumentsDirectory);
    for (const auto& location : { systemApp, systemDocs }) {
        const fs::path systemPath = fs::weakly_canonical(location.getFullPathName().toStdString(), ec);
        if (!ec && (sameOrBelow(canonicalRoot, systemPath) || sameOrBelow(systemPath, canonicalRoot)))
            return blocked("test root overlaps an operating-system shell folder");
        ec.clear();
    }
    if (!sameOrBelow(canonicalApp, canonicalRoot) || !sameOrBelow(canonicalDocs, canonicalRoot)
        || canonicalApp == canonicalRoot || canonicalDocs == canonicalRoot)
        return blocked("test shell-folder paths escape the configured root");
    return true;
#else
    const auto app = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory);
    const auto docs = juce::File::getSpecialLocation(juce::File::userDocumentsDirectory);
    const auto skin = juce::SystemStats::getEnvironmentVariable("EUREKA_SKIN_DIR", {});
    if (!root.isDirectory() || !app.isAChildOf(root) || !docs.isAChildOf(root)
        || (!skin.isEmpty() && !juce::File(skin).isAChildOf(root))) return false;
    if (!root.getChildFile("SHAMBIKA_DISPOSABLE_PROFILE_APPROVED").existsAsFile()) return false;
    const auto canonical = std::filesystem::canonical(root.getFullPathName().toStdString());
    auto inside = [&](const juce::File& f) {
        if (!f.isDirectory()) return false;
        const auto path = std::filesystem::canonical(f.getFullPathName().toStdString());
        const auto rel = path.lexically_relative(canonical);
        return !rel.empty() && rel != "." && !rel.is_absolute() && *rel.begin() != "..";
    };
    return inside(app) && inside(docs) && (skin.isEmpty() || inside(juce::File(skin)));
#endif
}
int indexOf(const juce::String& id) {
    for (int i=0;i<ap::NumParameters();++i) if (id == ap::GetParameter(i).id) return i;
    throw std::runtime_error("unknown engine parameter: " + id.toStdString());
}
void put(Values& v, const juce::String& id, int n) {
    const int i=indexOf(id); const auto& info=ap::GetParameter(i);
    require(n>=info.min_value && n<=info.max_value,"fixture parameter out of range"); v.at(i)=n;
}
Values defaults() {
    const auto& patch=ap::DefaultPatch(); ap::PartSettings part; Values v;
    for(int i=0;i<ap::NumParameters();++i){
        const auto& p=ap::GetParameter(i);
        int value=ap::GetPartField(part,p.address);
        if(p.target==ap::TARGET_PATCH){
            auto b=reinterpret_cast<const uint8_t*>(&patch)[p.address];
            value=p.min_value<0?int(static_cast<int8_t>(b)):int(b);
        }
        v.push_back(std::clamp(value,int(p.min_value),int(p.max_value)));
    }
    return v;
}
Values wave(int osc,int parameter,int shape=ambika::WAVEFORM_WAVEQUENCE) {
    auto v=defaults();
    for(int i=1;i<=2;++i){
        const juce::String p="osc"+juce::String(i);
        put(v,p+"_shape",i==osc?shape:ambika::WAVEFORM_NONE);
        put(v,p+"_parameter",i==osc?parameter:0);
        put(v,p+"_range",0); put(v,p+"_tune",0);
    }
    put(v,"mix_balance",osc==1?0:63); put(v,"mix_operator",ambika::OP_SUM);
    for(auto id:{"mix_sub_level","mix_noise","mix_fuzz","mix_crush","filter_env","filter_lfo","filter_resonance"}) put(v,id,0);
    put(v,"filter_cutoff",96);
    put(v,"env3_attack",0);put(v,"env3_decay",0);put(v,"env3_sustain",127);put(v,"env3_release",20);
    // Preserve envelope/velocity VCA routing; eliminate other modulation.
    for(int i=1;i<=ambika::kNumModulations;++i){
        const juce::String p="mod"+juce::String(i);
        if(v.at(indexOf(p+"_destination"))!=ambika::MOD_DST_VCA)put(v,p+"_amount",0);
    }
    return v;
}
std::unique_ptr<juce::XmlElement> inner(const juce::MemoryBlock& outerBytes) {
    auto outer=juce::AudioProcessor::getXmlFromBinary(outerBytes.getData(),int(outerBytes.getSize()));
    require(bool(outer),"invalid VST3 outer state");
    auto* c=outer->getChildByName("IComponent");juce::MemoryBlock bytes;
    require(c && bytes.fromBase64Encoding(c->getAllSubText()),"invalid IComponent state");
    auto xml=juce::AudioProcessor::getXmlFromBinary(bytes.getData(),int(bytes.getSize()));
    require(bool(xml),"invalid processor state");return xml;
}
void stateValue(juce::XmlElement& xml,const juce::String& id,int value){
    auto* child=xml.getChildByAttribute("id",id);
    require(child!=nullptr,("missing state parameter "+id.toStdString()).c_str());
    child->setAttribute("value",value);
}
juce::MemoryBlock configured(const juce::MemoryBlock& seed,const Values& v,int os,bool yam){
    auto outer=juce::AudioProcessor::getXmlFromBinary(seed.getData(),int(seed.getSize()));
    auto xml=inner(seed);
    xml->setAttribute("oversampling",os);
    xml->setAttribute("yamImport",false);
    xml->setAttribute("receivePrograms",false);
    for(int i=0;i<ap::NumParameters();++i){
        const auto& info=ap::GetParameter(i);
        stateValue(*xml,ui::partParameterId(0,info),v.at(i)-(info.choices?info.min_value:0));
    }
    stateValue(*xml,ui::kExtrasMasterId,yam?1:0);
    for(int i=0;i<ui::kNumAdditions;++i)
        stateValue(*xml,ui::additionHostId(ui::additionAt(i)),yam && ui::additionAt(i)==ui::AdditionId::Yam?1:0);
    for(int i=0;i<ap::kNumVoices;++i){
        stateValue(*xml,ui::voicePartId(i),1);
        stateValue(*xml,ui::voiceCardId(i),0);
        stateValue(*xml,ui::voiceOutputId(i),0);
        stateValue(*xml,ui::voicePoleMixId(i),0);
        stateValue(*xml,ui::voiceFlavourId(i),0);
    }
    for(int i=0;i<ap::kNumParts;++i){
        stateValue(*xml,ui::partChannelId(i),i+1);
        stateValue(*xml,ui::partKeyLowId(i),0);stateValue(*xml,ui::partKeyHighId(i),127);
    }
    stateValue(*xml,ui::kVoiceModeId,0);stateValue(*xml,ui::kUnisonId,1);
    stateValue(*xml,ui::kTempoId,120);stateValue(*xml,ui::kGrooveTemplateId,0);
    stateValue(*xml,ui::kGrooveAmountId,0);stateValue(*xml,ui::kClockReleaseId,4);
    stateValue(*xml,ui::kOutputGainId,0);
    juce::MemoryBlock bytes,out;
    juce::AudioProcessor::copyXmlToBinary(*xml,bytes);
    auto* c=outer->getChildByName("IComponent");
    c->deleteAllChildElements();c->addTextElement(bytes.toBase64Encoding());
    juce::AudioProcessor::copyXmlToBinary(*outer,out);return out;
}
void checkState(juce::AudioPluginInstance& p,const Values& v,int os){
    juce::MemoryBlock b;p.getStateInformation(b);auto xml=inner(b);
    require(xml->getIntAttribute("oversampling")==os,"oversampling recall");
    for(int i=0;i<ap::NumParameters();++i){
        const auto& info=ap::GetParameter(i);
        auto* child=xml->getChildByAttribute("id",ui::partParameterId(0,info));
        require(child && child->getIntAttribute("value")==v.at(i)-(info.choices?info.min_value:0),"parameter readback");
    }
}
void configureEngine(ap::Engine& e,const Values& v,double rate,int os,bool yam){
    e.SetOversampling(os);e.Init(rate);e.SetAdditions(yam?(1u<<ap::kExtraYam):0u);
    e.SetTempo(120);e.SetClockGroove(0,0,4);e.SetDirectOutputs(0);
    for(int i=0;i<ap::kNumVoices;++i)e.SetVoiceCard(i,0,false);
    for(int i=0;i<ap::kNumParts;++i){ap::PartMapping m;m.midi_channel=uint8_t(i+1);e.SetPartMapping(i,m);}
    auto settings=e.part(0).settings();
    for(int i=0;i<ap::NumParameters();++i){
        const auto& p=ap::GetParameter(i);
        if(p.target==ap::TARGET_PATCH)e.part(0).SetPatchValue(p.address,uint8_t(v.at(i)));
        else ap::SetPartField(&settings,p.address,v.at(i));
    }
    e.part(0).SetSettings(settings);
}
void automate(juce::AudioPluginInstance& p,const juce::String& id,int value){
    const auto& info=ap::GetParameter(indexOf(id));
    const auto name="P1 "+juce::String(info.name);
    for(auto* param:p.getParameters())if(param->getName(64)==name){
        param->setValueNotifyingHost(float(value-info.min_value)/float(info.max_value-info.min_value));return;
    }
    throw std::runtime_error("missing host automation parameter");
}
struct Result{double energy=0,maxError=0;size_t compared=0;uint64_t host=14695981039346656037ull,reference=14695981039346656037ull;};
void hash(uint64_t& h,float x){std::array<unsigned char,4> b;std::memcpy(b.data(),&x,4);for(auto c:b)h=(h^c)*1099511628211ull;}
Result render(juce::AudioPluginInstance& p,ap::Engine& e,const std::vector<int>& notes,int blocks,const std::vector<std::pair<int,int>>& changes={},int osc=1){
    juce::ScopedNoDenormals noDenormals;Result r;
    juce::AudioBuffer<float> buffer(2,blockSize);std::array<float,blockSize> l{},rr{};
    for(int b=0;b<blocks;++b){
        juce::MidiBuffer midi;
        if(b==0)for(int n:notes){midi.addEvent(juce::MidiMessage::noteOn(1,n,juce::uint8(100)),0);e.NoteOn(0,uint8_t(n),100);}
        if(b==blocks*3/4)for(int n:notes){midi.addEvent(juce::MidiMessage::noteOff(1,n),0);e.NoteOff(0,uint8_t(n));}
        for(auto [at,value]:changes)if(b==at){
            const auto id="osc"+juce::String(osc)+"_parameter";
            automate(p,id,value);e.part(0).SetPatchValue(ap::GetParameter(indexOf(id)).address,uint8_t(value));
        }
        buffer.clear();p.processBlock(buffer,midi);e.SetTransport(false,0,false);e.Render(l.data(),rr.data(),blockSize);
        for(int ch=0;ch<2;++ch)for(int i=0;i<blockSize;++i){
            float a=buffer.getSample(ch,i),ref=ch?rr[i]:l[i];require(std::isfinite(a)&&std::isfinite(ref),"nonfinite audio");
            r.energy+=double(ref)*ref;r.maxError=std::max(r.maxError,std::abs(double(a)-ref));hash(r.host,a);hash(r.reference,ref);++r.compared;
        }
    }
    return r;
}
void log(std::ostream& out,const std::string& family,int rate,int os,int osc,int index,int scenario,const Result& r){
    out<<family<<','<<rate<<','<<os<<','<<osc<<','<<index<<','<<scenario<<','<<r.compared<<','<<std::setprecision(17)<<r.energy<<','<<r.maxError<<','<<std::hex<<r.host<<','<<r.reference<<std::dec<<','<<(r.maxError==0&&r.host==r.reference?"PASS":"FAIL")<<'\n';out.flush();
}
std::vector<float> renderImported(const Values& v,int rate,int os,int scenario,bool yam) {
    juce::ScopedNoDenormals noDenormals;
    auto e=std::make_unique<ap::Engine>();e->Init(rate);e->SetOversampling(os);
    e->SetAdditions(yam?(1u<<ap::kExtraYam):uint32_t(0));e->SetTempo(120);
    for(int i=0;i<ap::kNumVoices;++i)e->SetVoiceCard(i,0,false);
    auto patch=ap::DefaultPatch();auto part=e->part(0).settings();
    for(int i=0;i<ap::NumParameters();++i){
        const auto& info=ap::GetParameter(i);
        if(info.target==ap::TARGET_PATCH)reinterpret_cast<uint8_t*>(&patch)[info.address]=uint8_t(v.at(i));
        else ap::SetPartField(&part,info.address,v.at(i));
    }
    e->part(0).SetSettings(part);e->part(0).SetPatch(patch);
    const auto notes=scenario==0?std::vector<int>{48}:scenario==1?std::vector<int>{72}:std::vector<int>{48,55,60,64,67,72};
    for(int n:notes)e->NoteOn(0,uint8_t(n),100);
    std::vector<float> out;out.reserve(49152*2);std::array<float,256> l{},r{};
    for(int i=0;i<49152;i+=256){
        if(i==36864)for(int n:notes)e->NoteOff(0,uint8_t(n));
        e->Render(l.data(),r.data(),256);
        for(int j=0;j<256;++j){require(std::isfinite(l[j])&&std::isfinite(r[j]),"nonfinite import audio");out.push_back(l[j]);out.push_back(r[j]);}
    }
    return out;
}
int engineImportCheck(const char* input,const char* prefix) {
    std::vector<std::filesystem::path> paths;
    for(auto& f:std::filesystem::directory_iterator(input))if(f.path().extension()==".PRO")paths.push_back(f.path());
    std::sort(paths.begin(),paths.end());require(paths.size()==125,"125 creator files");
    const int rates[]={44100,48000,96000};
    std::array<std::ifstream,3> references;
    for(int i=0;i<3;++i){
        references[i].open(std::string(prefix)+"-"+std::to_string(rates[i])+".f32",std::ios::binary);
        require(references[i].good(),"raw independently rendered reference file");
    }
    int parsed=0,waves=0,compared=0,yamChecks=0,malformed=0;
    for(auto& f:paths){
        fmt::Bundle b;require(fmt::parseFile(juce::File(juce::String(f.wstring().c_str())),b).wasOk(),"creator parse");
        const auto* p=b.find(fmt::kPatch,0);const auto* q=b.find(fmt::kPart,0);
        require(p&&q&&p->data.size()==112&&q->data.size()==84,"creator objects");
        const auto stock=fmt::toEngineValues(p->data.data(),q->data.data(),false);
        const auto yam=fmt::toEngineValues(p->data.data(),q->data.data(),true);
        ++parsed;bool isWave=false;
        for(int osc=0;osc<2;++osc)if(p->data[4*osc]==37){
            const auto id="osc"+juce::String(osc+1);isWave=true;
            require(stock.at(indexOf(id+"_shape"))==37&&yam.at(indexOf(id+"_shape"))==37,"shape 37 import");
            require(stock.at(indexOf(id+"_parameter"))==p->data[4*osc+1]&&yam.at(indexOf(id+"_parameter"))==p->data[4*osc+1],"seven-bit import preservation");
        }
        if(!isWave)continue;
        ++waves;int id=std::stoi(f.stem().string());
        for(int ri=0;ri<3;++ri)for(int scenario=0;scenario<3;++scenario)for(int os:{2,4}){
            auto a=renderImported(stock,rates[ri],os,scenario,false);
            std::vector<float> expected(a.size());
            references[ri].read(reinterpret_cast<char*>(expected.data()),std::streamsize(expected.size()*sizeof(float)));
            require(references[ri].gcount()==std::streamsize(expected.size()*sizeof(float)),"reference length");
            require(std::memcmp(a.data(),expected.data(),a.size()*sizeof(float))==0,"import versus raw engine render");
            ++compared;
            if(id==70){auto y=renderImported(stock,rates[ri],os,scenario,true);require(y==a,"stock Wavy1 changed under YAM extra");++yamChecks;}
        }
    }
    for(auto& f:references)require(f.peek()==std::char_traits<char>::eof(),"reference trailing data");
    auto patch=ap::DefaultPatch();
    for(int osc=0;osc<2;++osc)for(int p=128;p<=255;++p){
        patch.osc[osc].shape=37;patch.osc[osc].parameter=uint8_t(p);
        for(bool yam:{false,true}){
            auto v=fmt::toEngineValues(reinterpret_cast<const uint8_t*>(&patch),nullptr,yam);
            require(v.at(indexOf("osc"+juce::String(osc+1)+"_parameter"))==127,"malformed import saturation");++malformed;
        }
    }
    require(parsed==125&&waves==4&&compared==72&&yamChecks==18&&malformed==512,"import accounting");
    std::printf("PASS %d production-format parses, %d wave programs, %d exact cross-rate mapped renders, %d YAM-toggle exact comparisons, %d malformed import clamps; no module loaded\n",parsed,waves,compared,yamChecks,malformed);return 0;
}
}
int main(int argc,char** argv){
    try{
        if(argc==4 && std::string(argv[1])=="--engine-import-check")return engineImportCheck(argv[2],argv[3]);
        if(argc==3 && std::string(argv[1])=="--preflight"){
            const bool ok=isolated(juce::File(juce::String(argv[2])));
            std::printf("%s: disposable shell-folder isolation %s; no module loaded\n",ok?"PASS":"BLOCKED",ok?"verified":"NOT established");return ok?0:3;
        }
        require(argc==5,"usage: wave_sequence_host_test <disposable root> <staged .vst3> <creator input-waveseq> <output.csv>");
        require(isolated(juce::File(juce::String(argv[1]))),"BLOCKED: disposable shell-folder isolation not established");
        juce::ScopedJuceInitialiser_GUI gui;
        juce::AudioPluginFormatManager formats;formats.addFormat(std::make_unique<juce::VST3PluginFormat>());
        juce::OwnedArray<juce::PluginDescription> descriptions;juce::VST3PluginFormat vst3;
        vst3.findAllTypesForFile(descriptions,juce::String(argv[2]));require(descriptions.size()==1,"one VST3 instrument");
        auto make=[&](double rate){juce::String error;auto p=formats.createPluginInstance(*descriptions[0],rate,blockSize,error);require(bool(p),error.toRawUTF8());p->setPlayConfigDetails(0,2,rate,blockSize);return p;};
        auto initial=make(48000);juce::MemoryBlock seed;initial->getStateInformation(seed);initial.reset();
        std::ofstream csv(argv[4]);require(csv.good(),"output CSV");
        csv<<"family,rate,os,osc,index,scenario,samples,reference_energy,max_error,host_hash,reference_hash,status\n";
        size_t passed=0,failed=0,staticCases=0,creatorCases=0;
        auto run=[&](const std::string& family,int rate,int os,int osc,int param,int scenario,const Values& v,const std::vector<int>& notes,int blocks,bool yam=false,const std::vector<std::pair<int,int>>& changes=std::vector<std::pair<int,int>>{}){
            auto p=make(rate);auto state=configured(seed,v,os,yam);p->setStateInformation(state.getData(),int(state.getSize()));p->prepareToPlay(rate,blockSize);
            checkState(*p,v,os);auto e=std::make_unique<ap::Engine>();configureEngine(*e,v,rate,os,yam);
            auto r=render(*p,*e,notes,blocks,changes,osc);log(csv,family,rate,os,osc,param,scenario,r);
            if(r.maxError==0 && r.host==r.reference)++passed;else ++failed;
            p->releaseResources();
        };
        for(int rate:{44100,48000,96000})for(int os:{2,4})for(int osc:{1,2})for(int p=0;p<128;++p){
            run("static",rate,os,osc,p,0,wave(osc,p),{60},32);++staticCases;
        }
        require(staticCases==1536,"static case accounting");
        for(int osc:{1,2}){
            run("held",48000,2,osc,79,0,wave(osc,79),{60},96,false,{{12,80},{24,82},{36,83},{48,126},{60,127},{68,79}});
            auto v=wave(osc,95);put(v,"mod1_source",ambika::MOD_SRC_LFO_1);
            put(v,"mod1_destination",osc==1?ambika::MOD_DST_PARAMETER_1:ambika::MOD_DST_PARAMETER_2);
            put(v,"mod1_amount",63);put(v,"lfo1_rate",ap::GetParameter(indexOf("lfo1_rate")).max_value);
            run("modulation",48000,4,osc,95,0,v,{48,55,60,64,67,72},96);
            v=wave(osc,127);put(v,"mix_operator",ambika::OP_SYNC);put(v,"osc"+juce::String(3-osc)+"_shape",ambika::WAVEFORM_SAW);
            put(v,"osc2_range",12);put(v,"mix_balance",32);
            run("hard-sync",48000,2,osc,127,0,v,{60},96);
            for(int p:{79,80,83,127})run("yam-stock",48000,2,osc,p,0,wave(osc,p),{60},32,true);
            for(int shape=ap::kFirstYamWaveform;shape<ap::kNumWaveforms;++shape)
                for(bool yam:{false,true})run("yam-added",48000,2,osc,64,shape,wave(osc,64,shape),{60},32,yam);
        }
        std::vector<std::filesystem::path> paths;for(auto& f:std::filesystem::directory_iterator(argv[3]))if(f.path().extension()==".PRO")paths.push_back(f.path());
        std::sort(paths.begin(),paths.end());require(paths.size()==4,"four isolated creator programs required");
        for(const auto& path:paths){
            fmt::Bundle b;require(fmt::parseFile(juce::File(juce::String(path.wstring().c_str())),b).wasOk(),"creator import parse");
            const auto* patch=b.find(fmt::kPatch,0);const auto* part=b.find(fmt::kPart,0);
            if(!patch)patch=b.find(fmt::kPatch,1);if(!part)part=b.find(fmt::kPart,1);
            require(patch&&part,"creator patch/part objects");
            const auto v=fmt::toEngineValues(patch->data.data(),part->data.data(),false);const int id=std::stoi(path.stem().string());
            for(int rate:{44100,48000,96000})for(int os:{2,4})for(int scenario=0;scenario<3;++scenario){
                auto notes=scenario==0?std::vector<int>{48}:scenario==1?std::vector<int>{72}:std::vector<int>{48,55,60,64,67,72};
                run("creator-mapped",rate,os,0,id,scenario,v,notes,192);++creatorCases;
            }
        }
        require(creatorCases==72,"creator case accounting");
        // These cases are explicit save/restore into an independent VST3 instance.
        for(int p:{79,80,83,127}){
            auto v=wave(1,p);auto a=make(48000);auto state=configured(seed,v,2,false);
            a->setStateInformation(state.getData(),int(state.getSize()));a->prepareToPlay(48000,blockSize);
            juce::MemoryBlock saved;a->getStateInformation(saved);auto b=make(48000);
            b->setStateInformation(saved.getData(),int(saved.getSize()));b->prepareToPlay(48000,blockSize);checkState(*b,v,2);
            auto e=std::make_unique<ap::Engine>();configureEngine(*e,v,48000,2,false);
            auto r=render(*b,*e,{60},32);log(csv,"recall",48000,2,1,p,0,r);
            if(r.maxError==0&&r.host==r.reference)++passed;else ++failed;
            b->releaseResources();a->releaseResources();
        }
        // Reverse creator order in the same host process and compare each case to its exact engine reference.
        std::reverse(paths.begin(),paths.end());
        for(const auto& path:paths){
            fmt::Bundle bundle;require(fmt::parseFile(juce::File(juce::String(path.wstring().c_str())),bundle).wasOk(),"repeat import parse");
            const auto* patch=bundle.find(fmt::kPatch,0);const auto* part=bundle.find(fmt::kPart,0);
            require(patch&&part,"repeat creator objects");
            const int id=std::stoi(path.stem().string());
            run("creator-repeat",48000,2,0,id,1,fmt::toEngineValues(patch->data.data(),part->data.data(),false),{72},192);
        }
        // Two simultaneously alive processors, independent references and alternating callback order.
        {
            const std::array<Values,2> vals{wave(1,79),wave(2,127)};
            std::array<std::unique_ptr<juce::AudioPluginInstance>,2> ps;
            std::array<std::unique_ptr<ap::Engine>,2> es;
            std::array<Result,2> rs;
            for(int k=0;k<2;++k){
                ps[k]=make(48000);auto state=configured(seed,vals[k],2,k==1);
                ps[k]->setStateInformation(state.getData(),int(state.getSize()));ps[k]->prepareToPlay(48000,blockSize);
                checkState(*ps[k],vals[k],2);es[k]=std::make_unique<ap::Engine>();configureEngine(*es[k],vals[k],48000,2,k==1);
            }
            juce::ScopedNoDenormals noDenormals;
            for(int b=0;b<64;++b)for(int order=0;order<2;++order){
                const int k=(order+(b&1))&1,note=k?72:48;
                juce::MidiBuffer midi;
                if(b==0){midi.addEvent(juce::MidiMessage::noteOn(1,note,juce::uint8(100)),0);es[k]->NoteOn(0,uint8_t(note),100);}
                if(b==48){midi.addEvent(juce::MidiMessage::noteOff(1,note),0);es[k]->NoteOff(0,uint8_t(note));}
                juce::AudioBuffer<float> buffer(2,blockSize);buffer.clear();std::array<float,blockSize> l{},r{};
                ps[k]->processBlock(buffer,midi);es[k]->SetTransport(false,0,false);es[k]->Render(l.data(),r.data(),blockSize);
                for(int ch=0;ch<2;++ch)for(int i=0;i<blockSize;++i){
                    const float x=buffer.getSample(ch,i),y=ch?r[i]:l[i];require(std::isfinite(x)&&std::isfinite(y),"nonfinite interleaved audio");
                    rs[k].energy+=double(y)*y;rs[k].maxError=std::max(rs[k].maxError,std::abs(double(x)-y));
                    hash(rs[k].host,x);hash(rs[k].reference,y);++rs[k].compared;
                }
            }
            for(int k=0;k<2;++k){
                log(csv,"interleaved",48000,2,k+1,k?127:79,k,rs[k]);
                if(rs[k].maxError==0&&rs[k].host==rs[k].reference)++passed;else ++failed;
                ps[k]->releaseResources();
            }
        }
        // Raw invalid project state must not escape the stock seven-bit lookup.
        for(int osc:{1,2})for(int bad:{128,255}){
            auto good=wave(osc,127),invalid=good;
            invalid.at(indexOf("osc"+juce::String(osc)+"_parameter"))=bad;
            auto p=make(48000);auto state=configured(seed,invalid,2,false);
            p->setStateInformation(state.getData(),int(state.getSize()));p->prepareToPlay(48000,blockSize);
            auto e=std::make_unique<ap::Engine>();configureEngine(*e,good,48000,2,false);
            auto r=render(*p,*e,{60},32);log(csv,"malformed-state",48000,2,osc,bad,0,r);
            if(r.maxError==0&&r.host==r.reference)++passed;else ++failed;
            p->releaseResources();
        }
        std::printf("static=%zu creator=%zu pass=%zu fail=%zu\n",staticCases,creatorCases,passed,failed);return failed?1:0;
    }catch(const std::exception& e){std::fprintf(stderr,"FAIL: %s\n",e.what());return 1;}
}
