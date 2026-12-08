// R03 focused persistence regression. Test-only; never linked into the shipped VST3.
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>
#include "PluginProcessor.h"
#include "PresetSort.h"

using namespace juce;
using namespace ambika_plugin;

namespace
{
    int failures=0;
    void check(bool ok,const String& text)
    {
        std::printf("%s: %s\n",ok?"PASS":"FAIL",text.toRawUTF8());
        if(!ok)++failures;
    }
    void set(AmbikaAudioProcessor& p,const String& id,float value)
    {
        auto* q=p.parameters().getParameter(id);
        if(q==nullptr){check(false,"parameter exists: "+id);return;}
        q->setValueNotifyingHost(q->convertTo0to1(value));
    }
    struct AudioWitness
    {
        std::vector<float> pcm;
        bool finite=true;
        double peak=0,rms=0;
    };
    AudioWitness render(AmbikaAudioProcessor& p)
    {
        constexpr double rate=48000.0;
        constexpr int blockSize=512,blocks=48;
        p.prepareToPlay(rate,blockSize);
        AudioBuffer<float> audio(2,blockSize);
        AudioWitness out;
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
            audio.clear();
            p.processBlock(audio,midi);
            for(int i=0;i<blockSize;++i)
                for(int c=0;c<2;++c)
                {
                    const float x=audio.getSample(c,i);
                    out.pcm.push_back(x);
                    if(!std::isfinite(x))out.finite=false;
                    out.peak=std::max(out.peak,std::abs((double)x));
                    energy+=(double)x*x;
                }
        }
        out.rms=std::sqrt(energy/std::max<size_t>(1,out.pcm.size()));
        p.releaseResources();
        return out;
    }
    bool samePcm(const AudioWitness& a,const AudioWitness& b)
    {
        return a.finite&&b.finite&&a.pcm.size()==b.pcm.size()
            &&std::equal(a.pcm.begin(),a.pcm.end(),b.pcm.begin());
    }
    bool writeState(const File& file,const MemoryBlock& state)
    {
        return file.replaceWithData(state.getData(),state.getSize());
    }
    AudioWitness renderFresh(const MemoryBlock& state,const File& dir,
                             const String& expectedName,const File& expectedFile,
                             const String& label)
    {
        AmbikaAudioProcessor fresh;
        fresh.presets().setDirectory(dir);
        fresh.setStateInformation(state.getData(),(int)state.getSize());
        check(fresh.presets().presetName(0)==expectedName,
              label+": fresh instance restores renamed preset name");
        check(fresh.presets().presetFile(0)==expectedFile,
              label+": fresh instance restores renamed file identity");
        return render(fresh);
    }
    bool sameProperty(const var& a,const var& b,const char* key)
    {
        const auto av=a.getProperty(key,{});
        const auto bv=b.getProperty(key,{});
        return JSON::toString(av,false)==JSON::toString(bv,false);
    }
    struct CaseFiles
    {
        File renamed;
        File bankSlot;
        File state;
        File bankState;
        String displayName;
    };
    CaseFiles runRenameCase(const File& root,const File& evidence,
                            const String& oldName,const String& newName,
                            const String& id,int bankProgram)
    {
        CaseFiles result;
        const auto label=id;
        const auto dir=root.getChildFile(id);
        check(dir.createDirectory().wasOk(),label+": isolated preset directory created");
        AmbikaAudioProcessor p;
        p.presets().setDirectory(dir);
        check(p.presets().prepareDirectory().wasOk(),label+": preset directory prepared");
        const auto& factory=PresetManager::factoryPresets();
        check(factory.size()==128,label+": original factory bank remains 128 programs");
        if(factory.empty())return result;
        check(p.presets().load(0,factory[0].file).wasOk(),label+": load factory sound for rename fixture");
        set(p,"filter_cutoff",116.0f);
        set(p,"filter_resonance",19.0f);
        set(p,"osc1_waveform",16.0f);
        check(p.presets().save(0,oldName,{"Pad","R03"}, "R03 persistence", "loaded-sound preservation",false).wasOk(),
              label+": save original named preset with tags, author and comment");
        const auto original=p.presets().presetFile(0);
        check(original==dir.getChildFile(oldName+".eurekapreset")&&original.existsAsFile(),
              label+": original preset file identity established");
        check(p.presets().load(2,original).wasOk(),label+": same preset also loaded into a second part");
        const auto originalText=original.loadFileAsString();
        const auto originalJson=JSON::parse(originalText);
        MemoryBlock beforeState;
        p.getStateInformation(beforeState);
        const auto beforeParameterTree=p.parameters().copyState();
        const auto beforeAudio=renderFresh(beforeState,dir,oldName,original,label+" before rename");
        check(beforeAudio.finite&&beforeAudio.rms>1.0e-6,label+": original preset produces finite audible stereo output");
        File renamedOut;
        const auto rename=p.presets().rename(original,newName,&renamedOut);
        result.renamed=renamedOut;
        check(rename.wasOk(),label+": successful rename returned success");
        check(renamedOut==dir.getChildFile(newName+".eurekapreset")
                  &&renamedOut.existsAsFile()&&!original.existsAsFile(),
              label+": rename moved the same file identity to the new path");
        check(p.presets().presetFile(0)==renamedOut&&p.presets().presetFile(2)==renamedOut
                  &&p.presets().presetName(0)==newName&&p.presets().presetName(2)==newName,
              label+": all loaded parts follow the renamed file without loading another sound");
        const auto afterJson=JSON::parse(renamedOut.loadFileAsString());
        check(afterJson.getProperty("name", {}).toString()==newName,label+": renamed display metadata updated");
        check(sameProperty(originalJson,afterJson,"parameters")
                  &&sameProperty(originalJson,afterJson,"tags")
                  &&sameProperty(originalJson,afterJson,"author")
                  &&sameProperty(originalJson,afterJson,"comment")
                  &&sameProperty(originalJson,afterJson,"format")
                  &&sameProperty(originalJson,afterJson,"version"),
              label+": all parameter content and non-name metadata preserved");
        PresetInfo info;
        check(PresetManager::readInfo(renamedOut,info)&&info.name==newName
                  &&info.author=="R03 persistence"&&info.comment=="loaded-sound preservation"
                  &&info.tags.contains("R03")&&info.tags.contains("Pad"),
              label+": renamed file independently parses with author, comment and tags");
        check(p.parameters().copyState().isEquivalentTo(beforeParameterTree),
              label+": rename does not mutate the currently loaded parameter image");
        MemoryBlock afterState;
        p.getStateInformation(afterState);
        const auto afterAudio=renderFresh(afterState,dir,newName,renamedOut,label+" after rename");
        check(samePcm(beforeAudio,afterAudio),
              label+": A/B stereo PCM is bit-exact before and after rename");
        result.state=evidence.getChildFile("r03-"+id+".state");
        check(writeState(result.state,afterState),label+": renamed project state retained for exact VST3 test");

        const auto collision=dir.getChildFile("Occupied.eurekapreset");
        check(collision.replaceWithText("R03 collision sentinel"),label+": collision fixture created");
        const auto renamedBytes=renamedOut.loadFileAsString();
        const auto collisionBytes=collision.loadFileAsString();
        const auto beforeFailureParameters=p.parameters().copyState();
        File failedOutput;
        const auto failed=p.presets().rename(renamedOut,"Occupied",&failedOutput);
        check(failed.failed()&&failedOutput==File(),label+": destination collision is reported as failure");
        check(renamedOut.existsAsFile()&&renamedOut.loadFileAsString()==renamedBytes
                  &&collision.loadFileAsString()==collisionBytes,
              label+": failed rename preserves original bytes and destination bytes");
        check(p.presets().presetFile(0)==renamedOut&&p.presets().presetName(0)==newName
                  &&p.parameters().copyState().isEquivalentTo(beforeFailureParameters),
              label+": failed rename preserves loaded identity and parameter image");
        MemoryBlock failedState;
        p.getStateInformation(failedState);
        const auto failedAudio=renderFresh(failedState,dir,newName,renamedOut,label+" after failed rename");
        check(samePcm(afterAudio,failedAudio),label+": failed rename leaves loaded sound bit-exact");
        auto rows=p.presets().scan();
        auto selected=renamedOut;
        int firstVisible=5;
        const auto oldRow=preset_sort::indexOfFile(rows,selected);
        const auto cancelRow=preset_sort::followRename(rows,false,collision,selected,14,firstVisible);
        check(cancelRow==oldRow&&selected==renamedOut&&firstVisible==5
                  &&renamedOut.loadFileAsString()==renamedBytes,
              label+": cancelled rename preserves selected file, viewport and original bytes");
        collision.deleteFile();

        result.bankSlot=p.presets().midiBankFile(0,bankProgram);
        result.displayName="Bank "+newName;
        check(p.presets().assignMidiSlot(renamedOut,0,bankProgram).wasOk(),
              label+": renamed preset copied to a fixed MIDI bank slot");
        check(result.bankSlot.existsAsFile()
                  &&result.bankSlot.getParentDirectory().getFileName()=="A"
                  &&result.bankSlot.getFileName()==String(bankProgram).paddedLeft('0',3)+".eurekapreset",
              label+": MIDI slot has stable A-bank address");
        check(p.presets().loadMidiProgram(0,bankProgram,1).wasOk()
                  &&p.presets().presetFile(0)==result.bankSlot
                  &&p.presets().presetName(0)==newName,
              label+": MIDI bank slot loads the renamed preset at its original address");
        const auto bankParameters=p.parameters().copyState();
        MemoryBlock bankBeforeState;
        p.getStateInformation(bankBeforeState);
        const auto bankBeforeAudio=renderFresh(bankBeforeState,dir,newName,result.bankSlot,label+" bank before slot rename");
        const auto bankJsonBefore=JSON::parse(result.bankSlot.loadFileAsString());
        File bankRenameOut;
        const auto bankRename=p.presets().rename(result.bankSlot,result.displayName,&bankRenameOut);
        check(bankRename.wasOk()&&bankRenameOut==result.bankSlot
                  &&p.presets().midiBankFile(0,bankProgram)==result.bankSlot
                  &&result.bankSlot.existsAsFile()
                  &&!dir.getChildFile(result.displayName+".eurekapreset").exists(),
              label+": renaming a numbered MIDI slot keeps its file and bank/program address");
        check(p.presets().presetFile(0)==result.bankSlot
                  &&p.presets().presetName(0)==result.displayName
                  &&p.parameters().copyState().isEquivalentTo(bankParameters),
              label+": MIDI slot rename changes metadata only, not the loaded sound");
        check(p.presets().loadMidiProgram(0,bankProgram,1).wasOk()
                  &&p.presets().presetFile(0)==result.bankSlot
                  &&p.presets().presetName(0)==result.displayName
                  &&p.parameters().copyState().isEquivalentTo(bankParameters),
              label+": renamed MIDI program remains selectable through the same bank slot with unchanged sound");
        const auto bankJsonAfter=JSON::parse(result.bankSlot.loadFileAsString());
        check(sameProperty(bankJsonBefore,bankJsonAfter,"parameters")
                  &&sameProperty(bankJsonBefore,bankJsonAfter,"tags")
                  &&sameProperty(bankJsonBefore,bankJsonAfter,"author")
                  &&sameProperty(bankJsonBefore,bankJsonAfter,"comment"),
              label+": fixed MIDI slot rename preserves complete payload and non-name metadata");
        MemoryBlock bankState;
        p.getStateInformation(bankState);
        const auto bankAudio=renderFresh(bankState,dir,result.displayName,result.bankSlot,
                                         label+" fixed MIDI slot");
        check(bankAudio.finite&&bankAudio.rms>1.0e-6,label+": fixed MIDI slot produces finite audible audio");
        check(samePcm(bankBeforeAudio,bankAudio),label+": fixed MIDI slot rename preserves loaded stereo PCM bit-exact");
        result.bankState=evidence.getChildFile("r03-bank-"+id+".state");
        check(writeState(result.bankState,bankState),label+": bank-slot project state retained for exact VST3 test");
        return result;
    }
}

int main(int argc,char**argv)
{
    ScopedJuceInitialiser_GUI gui;
    if(argc<2){std::fprintf(stderr,"usage: r03_persistence_test <evidence-directory>\n");return 2;}
    const File evidence(argv[1]);
    check(evidence.createDirectory().wasOk(),"evidence directory available");
    const auto root=evidence.getChildFile("presets");
    check(root.createDirectory().wasOk(),"isolated R03 preset root created");
    const auto aToY=runRenameCase(root,evidence,"Amber Pad","Yellow Pad","a-to-y",42);
    const auto zToB=runRenameCase(root,evidence,"Zulu Pad","Beta Pad","z-to-b",43);
    const bool complete=aToY.state.existsAsFile()&&aToY.bankState.existsAsFile()
        &&zToB.state.existsAsFile()&&zToB.bankState.existsAsFile();
    check(complete,"all four renamed project states are ready for exact-package VST3 recall");
    std::printf("R03_PERSISTENCE_VERDICT=%s\n",failures==0&&complete?"PASS":"FAIL");
    return failures==0&&complete?0:1;
}
