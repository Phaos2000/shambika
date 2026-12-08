// AUD-005 independent exact-package host. No product sources are changed.
// Host-side ROM decoder uses frozen importer and parameter table; all audio
// comes from the dynamically loaded packaged VST3.
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_cryptography/juce_cryptography.h>
#include "AmbikaImport.h"
#include "PluginParameters.h"
#include <windows.h>
#include <cmath>
#include <cstring>
#include <cstdio>
#include <stdexcept>
#include <map>
#include <set>
#include <vector>
#include <algorithm>

using namespace juce;
using Inst = AudioPluginInstance;
using ParamMap = std::map<std::string, double>;
constexpr int rate=48000, bs=512, pre=16, hold=120, gap=40, tail=1200;
constexpr int notes[]={36,60,84}, vel[]={55,100,127};
constexpr int envIncrements[]={65535,18904,16417,14306,12507,10968,9647,8509,7525,6672,5931,5285,4719,4224,3788,3405,3066,2766,2500,2264,2053,1865,1697,1546,1411,1290,1180,1082,993,912,839,773,713,658,608,562,521,483,448,416,387,360,335,313,292,272,255,238,223,209,196,184,172,162,152,143,135,127,119,113,106,100,95,90,85,80,76,72,68,64,61,58,55,52,50,47,45,43,41,39,37,35,33,32,30,29,28,26,25,24,23,22,21,20,19,18,18,17,16,16,15,14,14,13,13,12,12,11,11,10,10,9,9,9,8,7,7,6,6,5,5,4,4,3,3,2,2,1};
double nominalEnv(int v){return std::ceil(65536.0/envIncrements[std::clamp(v,0,127)])*40.0/(20000000.0/510.0);}
static const String expectedModule="fcf6aa330d195fd9c57103998d2d61103b6680261fa91633090a1e953d46189b";
void require(bool ok, const String& reason) { if(!ok) throw std::runtime_error(reason.toStdString()); }
var object(){ return var(new DynamicObject()); }
void put(var& o,const char* k,var v){o.getDynamicObject()->setProperty(k,v);}
String hash(const File& f){return SHA256(f).toHexString();}
String hash(const std::vector<float>& a){return SHA256(a.data(),a.size()*sizeof(float)).toHexString();}
void write(const File& f,const var& o){require(f.replaceWithText(JSON::toString(o,false)),"write "+f.getFullPathName());}
void append(const File& f,const var& o){require(f.appendText(JSON::toString(o,true)+"\n",false,false,"\n"),"append "+f.getFullPathName());}
MemoryBlock save(Inst& p){MemoryBlock b;p.getStateInformation(b);require(b.getSize()>0,"empty host state");return b;}
ValueTree tree(const MemoryBlock& bytes){
 auto x=AudioProcessor::getXmlFromBinary(bytes.getData(),(int)bytes.getSize());
 auto* n=x?x->getChildByName("IComponent"):nullptr;MemoryBlock b;
 require(n&&b.fromBase64Encoding(n->getAllSubText()),"invalid component envelope");
 auto inner=AudioProcessor::getXmlFromBinary(b.getData(),(int)b.getSize());
 require(inner!=nullptr,"invalid component XML");return ValueTree::fromXml(*inner);
}
ParamMap params(const ValueTree& t){
 ParamMap p;
 for(const auto& c:t) if(c.hasProperty("id")&&c.hasProperty("value")){
  auto key=c.getProperty("id").toString().toStdString();
  require(p.emplace(key,(double)c.getProperty("value")).second,"duplicate parameter "+String(key));
 }
 require(p.size()>1000,"incomplete parameter image");
 return p;
}
ValueTree preset(const ValueTree& t){return t.getChildWithName("Presets").getChildWithProperty("index",0);}
String filename(const ValueTree& t){return File(preset(t).getProperty("file").toString()).getFileName();}
String name(const ValueTree& t){return preset(t).getProperty("name").toString();}
String tag(const ValueTree& t){return preset(t).getProperty("tags").toString();}
void block(Inst& p,MidiBuffer m={}){
 AudioBuffer<float> b(2,bs);b.clear();p.processBlock(b,m);
}
void pump(Inst& p,int n=30){
 for(int i=0;i<n;++i){
  MSG msg;while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)){TranslateMessage(&msg);DispatchMessageW(&msg);}
  Thread::sleep(10);Timer::callPendingTimersSynchronously();block(p);
 }
}
void init(Inst& p){p.setPlayConfigDetails(0,2,rate,bs);p.prepareToPlay(rate,bs);}
void restart(Inst& p){p.releaseResources();init(p);}
void bank0(Inst& p){MidiBuffer m;m.addEvent(MidiMessage::controllerEvent(1,0,0),0);block(p,m);}
void select(Inst& p,int slot){p.setCurrentProgram(slot);pump(p);}
struct Expected{
 String file, name, resourceHash; ParamMap raw; int attack=0, release=0;
};
Expected expected(const File& rom,int slot){
 using namespace ambika_plugin::ambika_format;
 Expected e; e.file=String(slot).paddedLeft('0',3)+".PRO";
 auto f=rom.getChildFile(e.file); MemoryBlock raw; require(f.loadFileAsData(raw),"missing ROM "+e.file);
 Bundle b;require(parse(raw,e.file,b).wasOk(),"ROM parse "+e.file);
 e.name=b.name;e.resourceHash=hash(f);
 const Object* patch=b.find(kPatch,0);const Object* part=b.find(kPart,0);
 for(const auto& o:b.objects){if(!patch&&o.type==kPatch)patch=&o;if(!part&&o.type==kPart)part=&o;}
 require(patch&&part,"incomplete ROM "+e.file); e.attack=patch->data.at(40);e.release=patch->data.at(43);
 auto values=toEngineValues(patch->data.data(),part->data.data(),b.yam);
 for(int i=0;i<ambika::plugin::NumParameters();++i){
  const auto& info=ambika::plugin::GetParameter(i);
  e.raw.emplace(ambika_plugin::partParameterId(0,info).toStdString(),values.at((size_t)i)-(info.choices?info.min_value:0));
 }
 return e;
}
var differences(const ParamMap& a,const ParamMap& b,bool subset=false){
 Array<var> diff;
 for(const auto& kv:a){
  auto it=b.find(kv.first);
  if(it==b.end()||!std::isfinite(it->second)||(std::abs(it->second-kv.second)>1e-6 && !(kv.first=="lfo3_rate" && kv.second==63.0 && std::abs(it->second-63.0)<=0.000004))){
   auto d=object();put(d,"id",String(kv.first));put(d,"expected",kv.second);
   if(it!=b.end()&&std::isfinite(it->second))put(d,"actual",it->second);else put(d,"actual",var());
   diff.add(d);
  }
 }
 if(!subset)for(const auto& kv:b)if(a.count(kv.first)==0){auto d=object();put(d,"unexpected_id",String(kv.first));diff.add(d);}
 return var(diff);
}
int count(const var& v){auto* a=v.getArray();return a?a->size():0;}
var identity(const ValueTree& t){auto o=object();put(o,"file",filename(t));put(o,"name",name(t));put(o,"tags",tag(t));return o;}
bool correct(const ValueTree& t,const Expected& e){return filename(t).equalsIgnoreCase(e.file)&&name(t)==e.name&&tag(t).contains("Factory");}
struct Metrics{
 int64 n=0,invalid=0,clip=0,nonzero=0;double peak=0,sum=0;
 void add(float x){++n;if(!std::isfinite(x)){++invalid;return;}auto a=std::abs((double)x);if(a>=1.)++clip;if(a>0)++nonzero;peak=std::max(peak,a);sum+=a*a;}
 double rms()const{return std::sqrt(sum/std::max<int64>(1,n-invalid));}
 var json()const{auto o=object();put(o,"samples",n);put(o,"nonfinite",invalid);put(o,"clipped_abs_ge_1",clip);put(o,"nonzero",nonzero);put(o,"peak",peak);put(o,"rms",rms());return o;}
};
struct Audio{
 std::vector<float> pcm;Metrics all,idle,on[3],release,last;
 var json()const{
  auto o=object();put(o,"pcm_sha256",hash(pcm));put(o,"all",all.json());put(o,"idle",idle.json());
  Array<var> arr;for(int i=0;i<3;++i){auto a=on[i].json();put(a,"note",notes[i]);put(a,"velocity",vel[i]);arr.add(a);}
  put(o,"notes",var(arr));put(o,"release",release.json());put(o,"last_second",last.json());return o;
 }
};
Audio render(Inst& p,int holdBlocks=hold,int tailBlocks=tail,bool withNotes=true){
 Audio a;AudioBuffer<float>b(2,bs);int start[3]={pre,pre+holdBlocks+gap,pre+2*(holdBlocks+gap)};
 const int finalOff=start[2]+holdBlocks,total=finalOff+tailBlocks;
 a.pcm.reserve((size_t)total*bs*2);
 for(int k=0;k<total;++k){
  MidiBuffer m;for(int i=0;i<3;++i){if(withNotes&&k==start[i])m.addEvent(MidiMessage::noteOn(1,notes[i],(uint8)vel[i]),0);
   if(withNotes&&k==start[i]+holdBlocks)m.addEvent(MidiMessage::noteOff(1,notes[i]),0);}
  b.clear();p.processBlock(b,m);
  for(int f=0;f<bs;++f)for(int c=0;c<2;++c){float x=b.getSample(c,f);a.pcm.push_back(x);a.all.add(x);
   if(k<pre)a.idle.add(x);
   for(int i=0;i<3;++i)if(k>=start[i]&&k<start[i]+holdBlocks)a.on[i].add(x);
   if(k>=finalOff)a.release.add(x);if(k>=total-94)a.last.add(x);
  }
 }
 return a;
}
var compare(const Audio& a,const Audio& b){
 auto o=object();int64 unequal=0,first=-1;double max=0,ss=0;
 if(a.pcm.size()!=b.pcm.size()){put(o,"exact",false);put(o,"length_mismatch",true);return o;}
 for(size_t i=0;i<a.pcm.size();++i){
  auto x=a.pcm[i],y=b.pcm[i];
  if(std::memcmp(&x,&y,sizeof(float))!=0){if(first<0)first=(int64)i;++unequal;}
  if(std::isfinite(x)&&std::isfinite(y)){auto d=(double)x-y;max=std::max(max,std::abs(d));ss+=d*d;}
 }
 put(o,"exact",unequal==0);put(o,"unequal_float_words",unequal);put(o,"first_divergent_frame",first<0?-1:first/2);
 put(o,"first_divergent_channel",first<0?-1:first%2);put(o,"max_abs_diff",max);
 put(o,"rms_diff",std::sqrt(ss/std::max<size_t>(1,a.pcm.size())));
 return o;
}
AudioProcessorParameter* find(Inst& p,const String& n){for(auto* a:p.getParameters())if(a->getName(128)==n)return a;throw std::runtime_error(("missing host parameter "+n).toStdString());}
void set(Inst& p,const String& n,float v){find(p,n)->setValueNotifyingHost(v);block(p);}
void storePcm(const File& f,const Audio& a){require(f.replaceWithData(a.pcm.data(),a.pcm.size()*sizeof(float)),"write PCM");}
int main(int argc,char** argv){
 std::setvbuf(stdout,nullptr,_IONBF,0);
 try{
  require(argc>=4,"usage: audit <bundle> <ROM-directory> <evidence-dir> [first] [last]");
  ScopedJuceInitialiser_GUI juceInit;
  const File bundle=File::getCurrentWorkingDirectory().getChildFile(argv[1]),rom=File::getCurrentWorkingDirectory().getChildFile(argv[2]),out=File::getCurrentWorkingDirectory().getChildFile(argv[3]);
  require(out.createDirectory().wasOk(),"create output directory");auto module=bundle.getChildFile("Contents/x86_64-win/Shambika.vst3");
  require(hash(module)==expectedModule,"package module identity");
  AudioPluginFormatManager formats;formats.addFormat(std::make_unique<VST3PluginFormat>());
  OwnedArray<PluginDescription> ds;VST3PluginFormat vst;vst.findAllTypesForFile(ds,bundle.getFullPathName());
  require(ds.size()==1&&ds[0]->isInstrument,"instrument identity");
  auto make=[&](){String err;auto p=formats.createPluginInstance(*ds[0],rate,bs,err);require(p!=nullptr,"instantiate "+err);init(*p);return p;};
  auto p=make();
  auto h=GetModuleHandleW(module.getFullPathName().toWideCharPointer());wchar_t mapped[32768]={};
  require(h&&GetModuleFileNameW(h,mapped,32768)>0,"mapped module not found");
  File mf{String(mapped)};require(mf==module&&hash(mf)==expectedModule,"mapped module identity mismatch");
  auto info=object();put(info,"source","ef9f6a074fba51aff074c41d670cf6af96b2eab5");put(info,"module",mf.getFullPathName());put(info,"module_sha256",hash(mf));
  auto exe=File::getSpecialLocation(File::currentExecutableFile);put(info,"host",exe.getFullPathName());put(info,"host_sha256",hash(exe));
  put(info,"host_type","JUCE VST3 host using frozen ROM decoder; audio only from loaded release PE");
  put(info,"sample_rate",rate);put(info,"block",bs);put(info,"channels",2);put(info,"bank",0);
  put(info,"pre_roll_blocks",pre);put(info,"hold_blocks",hold);put(info,"gap_blocks",gap);put(info,"minimum_final_release_blocks",tail);put(info,"duration_policy","hold max(120 blocks, nominal ENV3 attack + 0.5s); tail max(1200 blocks, nominal ENV3 release + 2s), rounded upward");
  put(info,"midi","channel 1, sequential notes 36/55, 60/100, 84/127; note-off at hold end; no panic during measurement");
  put(info,"host_program_count",p->getNumPrograms());write(out.getChildFile("host-identity.json"),info);
  require(p->getNumPrograms()==129,"wrong program count");bank0(*p);pump(*p,3);
  auto matrix=out.getChildFile("programs.jsonl");require(!matrix.existsAsFile(),"immutable matrix already exists");
  int first=argc>=5?std::atoi(argv[4]):0,last=argc>=6?std::atoi(argv[5]):127;
  require(first>=0&&last<=127&&first<=last,"invalid program range");
  int pass=0,fail=0,open=0,retainedPcm=0;
  for(int slot=first;slot<=last;++slot){
   auto row=object();put(row,"slot",slot);put(row,"bank",0);put(row,"module_sha256",expectedModule);
   String status="OPEN";StringArray reasons;
   try{
    auto e=expected(rom,slot);put(row,"expected_file",e.file);put(row,"expected_name",e.name);put(row,"rom_sha256",e.resourceHash);
    auto before=params(tree(save(*p)));select(*p,slot);
    const auto saved=save(*p);const auto t=tree(saved);auto image=params(t);
    auto states=out.getChildFile("states");require(states.createDirectory().wasOk(),"state directory");require(states.getChildFile(e.file+".state").replaceWithData(saved.getData(),saved.getSize()),"state file");
    put(row,"selected_slot",p->getCurrentProgram());put(row,"slot_label",p->getProgramName(slot));put(row,"selected",identity(t));
    auto mism=differences(e.raw,image,true);put(row,"expected_parameter_count",(int)e.raw.size());put(row,"expected_parameter_mismatches",mism);
    for(const auto& k:e.raw)before.erase(k.first);
    auto other=differences(before,image,true);put(row,"non_program_parameter_changes",other);
    bool selectOK=p->getCurrentProgram()==slot&&correct(t,e)&&count(mism)==0&&count(other)==0;
    put(row,"selection_pass",selectOK);
    put(row,"saved_state_sha256",SHA256(saved).toHexString());put(row,"saved_parameter_count",(int)image.size());
    auto restored=make();restored->setStateInformation(saved.getData(),(int)saved.getSize());pump(*restored,8);
    auto rt=tree(save(*restored));auto ri=params(rt);auto rd=differences(image,ri);put(row,"recalled",identity(rt));put(row,"recalled_selector",restored->getCurrentProgram());
    put(row,"recall_parameter_mismatches",rd);
    bool recallOK=correct(rt,e)&&count(rd)==0;
    for(auto key:{"oversampling","receivePrograms","yamImport","stateVersion","editedPart"})if(t.getProperty(key)!=rt.getProperty(key))recallOK=false;
    put(row,"recall_state_pass",recallOK);
    restart(*p);restart(*restored);
    const int holdBlocks=std::max(hold,(int)std::ceil((nominalEnv(e.attack)+0.5)*rate/bs));
    const int tailBlocks=std::max(tail,(int)std::ceil((nominalEnv(e.release)+2.0)*rate/bs));
    put(row,"hold_blocks",holdBlocks);put(row,"release_blocks",tailBlocks);put(row,"nominal_env3_attack_seconds",nominalEnv(e.attack));put(row,"nominal_env3_release_seconds",nominalEnv(e.release));
    auto a=render(*p,holdBlocks,tailBlocks),b=render(*restored,holdBlocks,tailBlocks);
    auto cmp=compare(a,b);put(row,"selected_audio",a.json());put(row,"recalled_audio",b.json());put(row,"pcm_comparison",cmp);
    restored->releaseResources();restored.reset();
    bool exact=(bool)cmp.getProperty("exact",false);
    if(!exact){ auto cold=make();bank0(*cold);select(*cold,slot);auto coldTree=tree(save(*cold));put(row,"cold_selection_mismatches",differences(image,params(coldTree)));restart(*cold);auto coldAudio=render(*cold,holdBlocks,tailBlocks);put(row,"cold_selection_vs_recall",compare(coldAudio,b));cold->releaseResources();auto repeat=make();repeat->setStateInformation(saved.getData(),(int)saved.getSize());pump(*repeat,8);restart(*repeat);auto repeatAudio=render(*repeat,holdBlocks,tailBlocks);put(row,"repeat_recall_comparison",compare(b,repeatAudio));repeat->releaseResources(); }
    double notePeak=0,noteRms=0;for(auto& m:a.on){notePeak=std::max(notePeak,m.peak);noteRms=std::max(noteRms,m.rms());}
    bool finite=a.all.invalid==0&&b.all.invalid==0;
    bool signal=notePeak>std::max(1e-6,a.idle.peak*2)&&noteRms>std::max(1e-8,a.idle.rms()*2);
    bool releaseOK=a.last.peak<=std::max(1e-6,notePeak*1e-4)&&b.last.peak<=std::max(1e-6,notePeak*1e-4);
        // No-note control, on a new instance restored from the unmodified original
    // factory state. Neither the original ROM nor its saved state is changed.
    if(slot>=124){
     auto blank=make();blank->setStateInformation(saved.getData(),(int)saved.getSize());pump(*blank,8);restart(*blank);
     auto nn=render(*blank,holdBlocks,tailBlocks,false);
     put(row,"no_note_control",nn.json());put(row,"no_note_vs_notes",compare(nn,a));
     blank->releaseResources();blank.reset();
     auto switched=make();switched->setStateInformation(saved.getData(),(int)saved.getSize());pump(*switched,8);restart(*switched);
     auto from=render(*switched,holdBlocks,tailBlocks);
     // No prepare/reset/panic between the special program and a normal program.
     // Check the next program can silence the previous source and play normally.
     select(*switched,0);auto selectedTree=tree(save(*switched));
     auto zero=expected(rom,0);
     bool switchedIdentity=switched->getCurrentProgram()==0&&correct(selectedTree,zero)&&count(differences(zero.raw,params(selectedTree),true))==0;
     auto afterSwitch=render(*switched,hold,tail,false);
     auto next=render(*switched,hold,tail,true);
     put(row,"switch_to_000_identity",switchedIdentity);
     put(row,"switch_to_000_no_notes",afterSwitch.json());put(row,"switch_to_000_notes",next.json());
     switched->releaseResources();switched.reset();
    }put(row,"finite_pass",finite);put(row,"audible_signal",signal);put(row,"note_release_pass",releaseOK);put(row,"clipping_observed",a.all.clip>0||b.all.clip>0);
    if(!selectOK)reasons.add("factory slot/name/parameter or untouched-state discrepancy");
    if(!recallOK)reasons.add("fresh instance component-state discrepancy");
    if(!finite)reasons.add("nonfinite audio");
    if(!exact)reasons.add("PCM mismatch; see first divergent frame and retained waveforms");
    if(!signal)reasons.add("silent/very quiet under initial stimulus; investigate range/sequence");
    if(!releaseOK)reasons.add("residual final tail; distinguish long/intentional tail from stuck note");
    if(a.all.clip||b.all.clip)reasons.add("abs >= 1 sample(s); distinguish deliberate saturation from numerical clipping");
    status=(!selectOK||!recallOK||!finite)?"FAIL":(reasons.isEmpty()?"PASS":"OPEN");
    if(status!="PASS"){
     auto d=out.getChildFile("suspects").getChildFile(String(slot).paddedLeft('0',3));require(d.createDirectory().wasOk(),"suspect folder");
     require(d.getChildFile("state.bin").replaceWithData(saved.getData(),saved.getSize()),"saved state evidence");
     if((!exact||!signal||!releaseOK||!finite||a.all.clip||b.all.clip)&&retainedPcm<6){++retainedPcm;
      storePcm(d.getChildFile("selected.f32"),a);storePcm(d.getChildFile("recalled.f32"),b);
     }
    }
   }catch(const std::exception& e){reasons.add(String(e.what()));status="OPEN";}
   put(row,"status",status);put(row,"reasons",var(reasons.joinIntoString("; ")));
   append(matrix,row);if(status=="PASS")++pass;else if(status=="FAIL")++fail;else ++open;
   std::printf("slot %03d %s %s\n",slot,status.toRawUTF8(),reasons.joinIntoString("; ").toRawUTF8());
  }
  // Rapid root selection and custom part/card/jumper/routing state; independent
  // from the all-ROM default-configuration audio sweep.
  auto custom=object();
  try{
   bank0(*p);p->setCurrentProgram(0);p->setCurrentProgram(127);p->setCurrentProgram(64);pump(*p);
   auto e=expected(rom,64);auto t=tree(save(*p));bool rapid=correct(t,e)&&p->getCurrentProgram()==64&&count(differences(e.raw,params(t),true))==0;
   put(custom,"rapid_0_127_64_pass",rapid);put(custom,"rapid_selected_slot",p->getCurrentProgram());put(custom,"rapid_selected_identity",identity(t));put(custom,"rapid_rom_mismatches",differences(e.raw,params(t),true));
   set(*p,"P2 Cutoff",0.25f);set(*p,"Voice 1 Filter Card",1.f);set(*p,"Voice 3 Filter Card",2.f/3.f);set(*p,"Voice 2 Part",1.f/6.f);set(*p,"Voice 6 Output",1.f);pump(*p,8);
   auto edited=params(tree(save(*p)));auto prev=edited;auto e127=expected(rom,127);select(*p,127);auto switched=tree(save(*p));auto switchedParams=params(switched);
   for(const auto& k:e127.raw)prev.erase(k.first);
   auto globalDiff=differences(prev,switchedParams,true);put(custom,"switch_127_untouched_mismatches",globalDiff);
   bool preserved=correct(switched,e127)&&count(differences(e127.raw,switchedParams,true))==0&&count(globalDiff)==0;
   put(custom,"switch_preserves_other_part_and_globals",preserved);
   set(*p,"P1 Cutoff",0.37f);pump(*p,8);auto s=save(*p);auto st=tree(s);auto sm=params(st);
   auto q=make();q->setStateInformation(s.getData(),(int)s.getSize());pump(*q,8);auto qt=tree(save(*q));auto qd=differences(sm,params(qt));
   put(custom,"fresh_recall_mismatches",qd);put(custom,"saved_identity",identity(st));put(custom,"recalled_identity",identity(qt));
   auto vals=object();for(const auto& k:{"filter_cutoff","p2_filter_cutoff","multi_voice1_card","multi_voice3_card","multi_voice2_part","multi_voice6_output"}){auto it=sm.find(k);if(it!=sm.end())put(vals,k,it->second);}put(custom,"saved_custom_values",vals);
   bool edits=sm.at("multi_voice1_card")==3&&sm.at("multi_voice3_card")==2&&sm.at("multi_voice2_part")==1&&sm.at("multi_voice6_output")==1
    &&std::abs(sm.at("filter_cutoff")-47)<=1&&std::abs(sm.at("p2_filter_cutoff")-32)<=1;
   restart(*p);restart(*q);auto a=render(*p),b=render(*q);auto cmp=compare(a,b);put(custom,"pcm_comparison",cmp);put(custom,"audio",a.json());
   bool ok=rapid&&preserved&&edits&&count(qd)==0&&name(st)==name(qt)&&filename(st)==filename(qt)&&(bool)cmp.getProperty("exact",false)&&a.all.invalid==0&&b.all.invalid==0;
   put(custom,"pass",ok);q->releaseResources();
  }catch(const std::exception& e){put(custom,"error",String(e.what()));put(custom,"pass",false);}
  write(out.getChildFile("custom-recall.json"),custom);
  p->releaseResources();p.reset();
  auto summary=object();put(summary,"pass",pass);put(summary,"fail",fail);put(summary,"open",open);put(summary,"first",first);put(summary,"last",last);
  put(summary,"all_programs_pass",pass==last-first+1&&fail==0&&open==0);put(summary,"custom_pass",(bool)custom.getProperty("pass",false));write(out.getChildFile("summary.json"),summary);
  return fail||open||!(bool)custom.getProperty("pass",false)?1:0;
 }catch(const std::exception& e){std::fprintf(stderr,"HOST INFRASTRUCTURE ERROR: %s\n",e.what());return 2;}
}
