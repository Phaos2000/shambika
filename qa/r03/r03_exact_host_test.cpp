// Exact-package VST3 fresh-instance recall for R03 renamed preset states.
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_events/juce_events.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_cryptography/juce_cryptography.h>
#include <windows.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

using namespace juce;
namespace
{
    constexpr double rate=48000.0;
    constexpr int blockSize=512;
    constexpr const char* expectedModule="f4692ad5105fa6971e2a27b547bb1131c3278e7a0982f149e80f19318720a4c2";
    int failures=0;
    void check(bool ok,const String& text)
    {
        std::printf("%s: %s\n",ok?"PASS":"FAIL",text.toRawUTF8());
        if(!ok)++failures;
    }
    struct Audio
    {
        std::vector<float> pcm;
        bool finite=true;
        double peak=0,rms=0;
    };
    Audio render(AudioPluginInstance& p)
    {
        Audio out;
        AudioBuffer<float> buffer(2,blockSize);
        constexpr int blocks=48;
        out.pcm.reserve((size_t)blocks*blockSize*2);
        double energy=0;
        for(int b=0;b<blocks;++b)
        {
            MidiBuffer midi;
            if(b==0)
            {
                midi.addEvent(MidiMessage::noteOn(1,60,(uint8)100),0);
                midi.addEvent(MidiMessage::noteOn(1,67,(uint8)88),64);
            }
            if(b==24)
            {
                midi.addEvent(MidiMessage::noteOff(1,60),0);
                midi.addEvent(MidiMessage::noteOff(1,67),0);
            }
            buffer.clear();
            p.processBlock(buffer,midi);
            for(int i=0;i<blockSize;++i)
                for(int c=0;c<2;++c)
                {
                    const float x=buffer.getSample(c,i);
                    out.pcm.push_back(x);
                    if(!std::isfinite(x))out.finite=false;
                    out.peak=std::max(out.peak,std::abs((double)x));
                    energy+=(double)x*x;
                }
        }
        out.rms=std::sqrt(energy/std::max<size_t>(1,out.pcm.size()));
        return out;
    }
    bool sameAudio(const Audio& a,const Audio& b)
    {
        return a.finite&&b.finite&&a.pcm.size()==b.pcm.size()
            &&std::equal(a.pcm.begin(),a.pcm.end(),b.pcm.begin());
    }
    ValueTree componentState(const MemoryBlock& outerBytes)
    {
        auto outer=AudioProcessor::getXmlFromBinary(outerBytes.getData(),(int)outerBytes.getSize());
        auto* node=outer?outer->getChildByName("IComponent"):nullptr;
        MemoryBlock component;
        if(!node||!component.fromBase64Encoding(node->getAllSubText()))return {};
        auto inner=AudioProcessor::getXmlFromBinary(component.getData(),(int)component.getSize());
        return inner?ValueTree::fromXml(*inner):ValueTree();
    }
    MemoryBlock wrapComponent(const MemoryBlock& component)
    {
        XmlElement outer("VST3PluginState");
        outer.createNewChildElement("IComponent")->addTextElement(component.toBase64Encoding());
        MemoryBlock result;
        AudioProcessor::copyXmlToBinary(outer,result);
        return result;
    }
    std::unique_ptr<AudioPluginInstance> create(AudioPluginFormatManager& formats,
                                                 const PluginDescription& desc)
    {
        String error;
        auto p=formats.createPluginInstance(desc,rate,blockSize,error);
        check(p!=nullptr,"instantiate exact packaged Shambika VST3 "+error);
        if(p)
        {
            p->setPlayConfigDetails(0,2,rate,blockSize);
            p->prepareToPlay(rate,blockSize);
        }
        return p;
    }
    bool qualifyState(AudioPluginFormatManager& formats,const PluginDescription& desc,
                      const File& stateFile,const File& presetRoot,
                      const String& expectedName,const File& expectedFile,const String& label)
    {
        MemoryBlock component;
        check(stateFile.loadFileAsData(component),label+": source-generated renamed component state exists");
        if(component.isEmpty())return false;
        auto wrapped=wrapComponent(component);
        auto plugin=create(formats,desc);
        if(!plugin)return false;
        plugin->setStateInformation(wrapped.getData(),(int)wrapped.getSize());
        MemoryBlock saved;
        plugin->getStateInformation(saved);
        auto state=componentState(saved);
        auto presetList=state.getChildWithName("Presets");
        auto part=presetList.getChildWithProperty("index",0);
        const String actualName=part.getProperty("name").toString();
        const File actualFile(part.getProperty("file").toString());
        check(state.isValid()&&actualName==expectedName,
              label+": exact packaged VST3 restores renamed preset metadata");
        check(actualFile==expectedFile&&actualFile.existsAsFile(),
              label+": exact packaged VST3 restores renamed file identity");
        check(actualFile.isAChildOf(presetRoot)||actualFile==presetRoot,
              label+": recalled preset remains inside isolated R03 preset root");
        const auto filter=state.getChildWithProperty("id","filter_cutoff");
        check(filter.isValid()&&(float)filter.getProperty("value")==116.0f,
              label+": exact packaged VST3 restores the renamed sound parameters");
        plugin->releaseResources();
        plugin->prepareToPlay(rate,blockSize);
        const auto first=render(*plugin);
        check(first.finite&&first.rms>1.0e-6,label+": exact packaged VST3 renders finite audible stereo PCM");
        MemoryBlock freshState;
        plugin->getStateInformation(freshState);
        auto fresh=create(formats,desc);
        if(!fresh)return false;
        fresh->setStateInformation(freshState.getData(),(int)freshState.getSize());
        fresh->releaseResources();
        fresh->prepareToPlay(rate,blockSize);
        MemoryBlock freshBytes;
        fresh->getStateInformation(freshBytes);
        const auto freshTree=componentState(freshBytes);
        const auto freshPart=freshTree.getChildWithName("Presets").getChildWithProperty("index",0);
        check(freshPart.getProperty("name").toString()==expectedName
                  &&File(freshPart.getProperty("file").toString())==expectedFile,
              label+": second fresh VST3 instance retains renamed preset identity");
        const auto second=render(*fresh);
        check(sameAudio(first,second),
              label+": exact packaged VST3 fresh-instance stereo PCM is bit-exact");
        plugin->releaseResources();
        fresh->releaseResources();
        return failures==0;
    }
}
int main(int argc,char**argv)
{
    ScopedJuceInitialiser_GUI gui;
    if(argc<4)
    {
        std::fprintf(stderr,"usage: r03_exact_host_test <Shambika.vst3> <preset-root> <state-directory>\n");
        return 2;
    }
    const File bundle(argv[1]),presetRoot(argv[2]),states(argv[3]);
    const auto module=bundle.getChildFile("Contents/x86_64-win/Shambika.vst3");
    check(SHA256(module).toHexString()==expectedModule,"package PE file hash matches frozen R03 identity");
    AudioPluginFormatManager formats;
    formats.addFormat(std::make_unique<VST3PluginFormat>());
    OwnedArray<PluginDescription> descriptions;
    VST3PluginFormat vst;
    vst.findAllTypesForFile(descriptions,bundle.getFullPathName());
    check(descriptions.size()==1&&descriptions[0]->isInstrument,
          "exact package contains one Shambika instrument VST3");
    if(descriptions.size()!=1)return 2;
    auto moduleWitness=create(formats,*descriptions[0]);
    if(moduleWitness!=nullptr)
    {
        HMODULE mapped=GetModuleHandleW(module.getFileName().toWideCharPointer());
        wchar_t mappedPath[32768]={};
        const auto mappedLength=mapped!=nullptr?GetModuleFileNameW(mapped,mappedPath,32768):0;
        check(mapped!=nullptr&&mappedLength>0,"OS confirms exact VST3 PE is loaded after instantiation");
        if(mappedLength>0)
        {
            const File loadedModule{String(mappedPath)};
            check(loadedModule.existsAsFile()
                      &&loadedModule.getFullPathName().equalsIgnoreCase(module.getFullPathName())
                      &&SHA256(loadedModule).toHexString()==expectedModule,
                  "OS-mapped module path and SHA-256 match supplied exact package");
        }
        else check(false,"OS-mapped exact VST3 module path is readable");
        moduleWitness->releaseResources();
        moduleWitness.reset();
    }
    else check(false,"OS-mapped module witness instance created");
    bool ok=true;
    ok &= qualifyState(formats,*descriptions[0],states.getChildFile("r03-a-to-y.state"),presetRoot,
                       "Yellow Pad",presetRoot.getChildFile("a-to-y").getChildFile("Yellow Pad.eurekapreset"),"A-to-Y");
    ok &= qualifyState(formats,*descriptions[0],states.getChildFile("r03-z-to-b.state"),presetRoot,
                       "Beta Pad",presetRoot.getChildFile("z-to-b").getChildFile("Beta Pad.eurekapreset"),"Z-to-B");
    ok &= qualifyState(formats,*descriptions[0],states.getChildFile("r03-bank-a-to-y.state"),presetRoot,
                       "Bank Yellow Pad",presetRoot.getChildFile("a-to-y").getChildFile("MIDI Banks").getChildFile("Programs").getChildFile("A").getChildFile("042.eurekapreset"),
                       "MIDI bank A/042 after A-to-Y");
    ok &= qualifyState(formats,*descriptions[0],states.getChildFile("r03-bank-z-to-b.state"),presetRoot,
                       "Bank Beta Pad",presetRoot.getChildFile("z-to-b").getChildFile("MIDI Banks").getChildFile("Programs").getChildFile("A").getChildFile("043.eurekapreset"),
                       "MIDI bank A/043 after Z-to-B");
    std::printf("R03_EXACT_VST3_VERDICT=%s\n",ok&&failures==0?"PASS":"FAIL");
    return ok&&failures==0?0:1;
}
