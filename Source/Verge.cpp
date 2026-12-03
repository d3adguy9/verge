#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <juce_audio_processors/juce_audio_processors.h>
#if defined(VERGE_EMBEDDED_ASSETS)
#include "VergeAssets.h"
#else
#include <windows.h>
#endif
#include "BandLayout.h"
#include "Spectrum.h"
#include "PositionEngine.h"
#include "FactoryPresets.h"
#include <array>
#include <cmath>

using namespace juce;
namespace verge {
enum Id { Width, Punch, Guard, Mix, Body, Air, Split, Power, Mono, Delta, Cut1, Cut2, W1, W2, Use1, Use2, UseSplit, PositionOn, PositionX, PositionY, BandsOn, N };
constexpr const char* names[N]={"Width","Punch","Low Guard","Mix","Body","Air","Crossover","Power","Mono Check","Delta","Crossover B","Crossover C","Band B Width","Band C Width","Band B Active","Band C Active","Original Crossover Active","Position Enabled","Position L-R","Position Front-Back","Bands Enabled"};
constexpr const char* keys[N]={"width","punch","lowGuard","mix","body","air","crossover","power","mono","delta","cutB","cutC","widthB","widthC","useB","useC","useSplit","positionOn","positionX","positionY","bandsOn"};
constexpr float initial[N]={100,0,120,100,100,100,1000,1,0,0,240,4000,100,100,0,0,1,0,0,0,1};
constexpr float maximum[N]={200,100,500,100,200,200,16000,1,1,1,16000,16000,200,200,1,1,1,1,100,100,1};
constexpr bool isCut(int id){return id==Split || id==Cut1 || id==Cut2;}
constexpr float minimum(int id){return isCut(id)?50.f:id==PositionX||id==PositionY?-100.f:0.f;}
constexpr int cutIds[]={Split,Cut1,Cut2}, widthIds[]={Body,Air,W1,W2};
constexpr int edgeActiveIds[]={UseSplit,Use1,Use2};
constexpr bool presetAffects(int id){return id!=Power && id!=Mono && id!=Delta;}
inline std::array<float,N> presetValues(const FactoryPreset& preset){
    std::array<float,N> values{};
    std::copy_n(initial,N,values.begin());
    values[Width]=preset.width.amount;
    values[Punch]=preset.width.punch;
    values[Guard]=preset.width.lowGuard;
    values[Mix]=preset.width.mix;
    for(int i=0;i<3;++i)values[cutIds[i]]=preset.bands.cuts[i];
    for(int i=0;i<4;++i)values[widthIds[i]]=preset.bands.widths[i];
    values[Use1]=preset.bands.count>=3?1.f:0.f;
    values[Use2]=preset.bands.count>=4?1.f:0.f;
    values[PositionX]=preset.position.x;
    values[PositionY]=preset.position.y;
    values[PositionOn]=preset.position.enabled?1.f:0.f;
    return values;
}
using State=AudioProcessorValueTreeState;
State::ParameterLayout layout(){
    State::ParameterLayout out;
    for(int i=0;i<N;++i){
        auto id=ParameterID(keys[i],1);
        if((i>=Power && i<=Delta)||(i>=Use1 && i<=PositionOn)||i==BandsOn)out.add(std::make_unique<AudioParameterBool>(id,names[i],initial[i]!=0));
        else {
            NormalisableRange<float> range(minimum(i),maximum[i],i>=PositionX?.1f:1.f);
            if(isCut(i))range.setSkewForCentre(1000);
            out.add(std::make_unique<AudioParameterFloat>(id,names[i],range,initial[i]));
        }
    }
    return out;
}
struct Sample {float mid,side,postMid,postSide;};
class Processor:public AudioProcessor{
public:
    Processor():AudioProcessor(BusesProperties().withInput("Input",AudioChannelSet::stereo(),true).withOutput("Output",AudioChannelSet::stereo(),true)),state(*this,nullptr,"VERGE",layout()){
        for(int i=0;i<N;++i)raw[i]=state.getRawParameterValue(keys[i]);
    }
    State state;
    std::atomic<int> soloSlot{-1};
    std::atomic<bool> showSpectrum{false};
    AbstractFifo spectrumQueue{16384};
    std::array<std::array<float,2>,16384> spectrumSamples{};
    std::atomic<double> displayRate{44100};
    AbstractFifo fifo{8192};
    std::array<Sample,8192> samples{};
    float value(int i)const{return raw[i]->load(std::memory_order_relaxed);}
    int selectedPreset()const{return presetIndex.load(std::memory_order_relaxed);}
    bool matchesPreset(int index)const{
        if(index<0 || index>=int(factoryPresets.size()))return false;
        const auto values=presetValues(factoryPresets[size_t(index)]);
        for(int id=0;id<N;++id)
            if(presetAffects(id) && std::abs(value(id)-values[id])>.051f)return false;
        return true;
    }
    void loadFactoryPreset(int index){
        if(index<0 || index>=int(factoryPresets.size()))return;
        const auto values=presetValues(factoryPresets[size_t(index)]);
        soloSlot.store(-1);
        for(int id=0;id<N;++id){
            if(!presetAffects(id) || std::abs(value(id)-values[id])<.001f)continue;
            auto* parameter=state.getParameter(keys[id]);
            parameter->beginChangeGesture();
            parameter->setValueNotifyingHost(parameter->convertTo0to1(values[id]));
            parameter->endChangeGesture();
        }
        presetIndex.store(index,std::memory_order_relaxed);
    }
    ActiveEdges activeEdges() const {
        return ensureTwoBands({value(UseSplit)>.5f,value(Use1)>.5f,value(Use2)>.5f});
    }
    const String getName()const override{return "VERGE";}
    bool acceptsMidi()const override{return false;}
    bool producesMidi()const override{return false;}
    bool isMidiEffect()const override{return false;}
    double getTailLengthSeconds()const override{return .15;}
    int getNumPrograms()override{return 1;}
    int getCurrentProgram()override{return 0;}
    void setCurrentProgram(int)override{}
    const String getProgramName(int)override{return "Init";}
    void changeProgramName(int,const String&)override{}
    void getStateInformation(MemoryBlock& b)override{
        auto tree=state.copyState();
        const int chosen=selectedPreset();
        if(chosen>=0 && chosen<int(factoryPresets.size()))
            tree.setProperty("factoryPreset",factoryPresets[size_t(chosen)].name,nullptr);
        else
            tree.removeProperty("factoryPreset",nullptr);
        if(auto xml=tree.createXml())copyXmlToBinary(*xml,b);
    }
    void setStateInformation(const void* data,int n)override{if(auto xml=getXmlFromBinary(data,n))if(xml->hasTagName("VERGE")){
        auto tree=ValueTree::fromXml(*xml);
        for(int id=Cut1;id<N;++id)if(!tree.getChildWithProperty("id",keys[id]).isValid()){
            ValueTree child("PARAM");child.setProperty("id",keys[id],nullptr);child.setProperty("value",initial[id],nullptr);
            tree.appendChild(child,nullptr);
        }
        soloSlot.store(-1);
        const String saved=tree.getProperty("factoryPreset").toString();
        state.replaceState(tree);
        int chosen=matchesPreset(0)?0:-1;
        for(int i=0;i<int(factoryPresets.size());++i)
            if(saved==factoryPresets[size_t(i)].name){chosen=i;break;}
        presetIndex.store(chosen,std::memory_order_relaxed);
    }}
    bool isBusesLayoutSupported(const BusesLayout& b)const override{
        return b.getMainOutputChannelSet()==AudioChannelSet::stereo()&&(b.getMainInputChannelSet()==AudioChannelSet::mono()||b.getMainInputChannelSet()==AudioChannelSet::stereo());
    }
    void prepareToPlay(double sr,int)override{
        rate=sr;displayRate.store(sr);bank={};positioner.prepare(sr);
        for(auto& gain:soloGains){gain.reset(sr,.012);gain.setCurrentAndTargetValue(0);}
        delay.assign((size_t)std::ceil(sr*.022)+2,0);pos=0;
        for(int j=0;j<3;++j)taps[j]=roundToInt(sr*(j==0?.0053:j==1?.0107:.0179));
        const auto active=activeEdges();
        for(int j=0;j<N;++j){sm[j].reset(sr,.018);sm[j].setCurrentAndTargetValue(value(j));}
        for(int j=0;j<3;++j)sm[edgeActiveIds[j]].setCurrentAndTargetValue(active[j]?1.f:0.f);
        fast=slow=duck=lowSide=0;highpass.fill(0);tick=0;
        fastK=env(.0008);slowK=env(.026);attackK=env(.00045);releaseK=env(.03);
    }
    void releaseResources()override{}
    void processBlock(AudioBuffer<float>& b,MidiBuffer&)override{
        ScopedNoDenormals noDenormals;
        if(b.getNumChannels()<2||delay.empty())return;
        auto* l=b.getWritePointer(0);auto* r=b.getWritePointer(1);
        const bool monoInput=getTotalNumInputChannels()==1;
        const auto active=activeEdges();
        int listen=soloSlot.load();
        if(value(BandsOn)<.5f && listen>=0){soloSlot.store(-1);listen=-1;}
        if(listen>0 && !active[listen-1])listen=-1;
        for(int i=0;i<4;++i)soloGains[i].setTargetValue(i==listen ? 1.f:0.f);
        if(showSpectrum.load(std::memory_order_relaxed)){
            auto write=spectrumQueue.write(b.getNumSamples());
            int sample=0;
            write.forEach([&](int dest){
                spectrumSamples[dest]={l[sample],monoInput?l[sample]:r[sample]};
                ++sample;
            });
        }
        for(int k=0;k<Use1;++k)sm[k].setTargetValue(value(k));
        for(int k=PositionOn;k<N;++k)sm[k].setTargetValue(value(k));
        for(int j=0;j<3;++j){
            auto& enabled=sm[edgeActiveIds[j]];
            // A re-used crossover may have been on the other side of the graph.
            if(active[j] && enabled.getTargetValue()==0)
                sm[cutIds[j]].setCurrentAndTargetValue(value(cutIds[j]));
            enabled.setTargetValue(active[j]?1.f:0.f);
        }
        for(int i=0;i<b.getNumSamples();++i){
            float v[N];for(int k=0;k<N;++k)v[k]=sm[k].getNextValue();
            if((tick&15)==0){gK=filter(jmax(15.f,v[Guard]));bank.tune({{{v[Split],0},{v[Cut1],1},{v[Cut2],2}}},rate);}
            float left=l[i],right=monoInput?left:r[i],mid=.5f*(left+right),side=.5f*(left-right);
            delay[pos]=mid;
            float cloud=0;
            for(int j=0;j<3;++j){auto p=pos-taps[j];if(p<0)p+=(int)delay.size();cloud+=delay[(size_t)p]*(j==0?.75f:j==1?-.53f:.32f);}
            if(++pos==(int)delay.size())pos=0;
            const float protection=jlimit(0.f,1.f,v[Guard]/15.f);
            lowSide+=gK*(side-lowSide);const float guarded=side-lowSide*protection;
            for(auto& z:highpass){z+=gK*(cloud-z);cloud-=z*protection;}
            float widths[4],audition[4],auditionMix=0;
            for(int j=0;j<4;++j){
                widths[j]=v[Width]*v[widthIds[j]]*.0001f-1;
                audition[j]=soloGains[j].getNextValue();
                auditionMix+=audition[j];
            }
            const float enabled[]={v[UseSplit],v[Use1],v[Use2]};
            auto bands=bank.process({mid,side,guarded,cloud},widths,enabled,audition);
            const float energy=jmax(std::abs(left),std::abs(right));
            fast+=fastK*(energy-fast);slow+=slowK*(energy-slow);
            const float onset=jlimit(0.f,1.f,(fast-1.42f*slow-.006f)/(2.9f*slow+.018f));
            duck+=(onset-duck)*(onset>duck?attackK:releaseK);
            const float amount=v[Mix]*.01f*(1.f-.0094f*v[Punch]*duck);
            const float globalWidth=v[Width]*.01f-1;
            const float globalChange=globalWidth*guarded+.8f*jmax(0.f,globalWidth)*cloud;
            const float bandChange=(1-auditionMix)*bands.change+bands.soloChange;
            const float change=(globalChange*(1-v[BandsOn])+bandChange*v[BandsOn])*amount;
            const float auditionMid=(1-auditionMix)*mid+bands.soloMid;
            const float auditionSide=(1-auditionMix)*side+bands.soloSide;
            const float wideSide=auditionSide+change;
            const auto placed=positioner.process(auditionMid,wideSide,v[PositionX]*.01f,v[PositionY]*.01f,
                                                 v[PositionOn]*v[Mix]*.01f);
            if((tick++&7)==0){
                auto write=fifo.write(1);
                if(write.blockSize1)
                    samples[(size_t)write.startIndex1]={mid,side,mid+v[Power]*(placed.mid-auditionMid),
                        side+v[Power]*((globalChange*(1-v[BandsOn])+bands.change*v[BandsOn])*amount+placed.side-wideSide)};
            }
            const float wetSide=placed.side*(1.f-v[Mono]);
            const float monitorMid=placed.mid-v[Delta]*auditionMid;
            const float deltaSide=change+(placed.side-wideSide);
            const float monitorSide=wetSide+(deltaSide-wetSide)*v[Delta];
            l[i]=left+(monitorMid+monitorSide-left)*v[Power];
            r[i]=right+(monitorMid-monitorSide-right)*v[Power];
        }
    }
    bool hasEditor()const override{return true;}
    AudioProcessorEditor* createEditor()override;
private:
    std::atomic<int> presetIndex{0};
    BandBank bank;
    PositionEngine positioner;
    std::array<SmoothedValue<float>,4> soloGains;
    float env(double t)const{return (float)-std::expm1(-1/(rate*t));}
    float filter(float hz)const{return (float)-std::expm1(-MathConstants<double>::twoPi*jmin(rate*.45,(double)hz)/rate);}
    std::array<std::atomic<float>*,N> raw{};std::array<SmoothedValue<float>,N> sm;
    std::vector<float> delay;std::array<float,4> highpass{};
    int taps[3]{},pos=0;unsigned tick=0;double rate=44100;
    float fast=0,slow=0,duck=0,lowSide=0,fastK=0,slowK=0,attackK=0,releaseK=0,gK=0;
};
#include "Editor.inc"
AudioProcessorEditor* Processor::createEditor(){return new Editor(*this);}
}
AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new verge::Processor();}


