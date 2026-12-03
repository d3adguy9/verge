#pragma once
#include <algorithm>
#include <array>
#include <cmath>

namespace verge {
struct BandEdge { float frequency; int slot; };
using BandEdges = std::array<BandEdge,3>;
inline void orderEdges(BandEdges& edges){
    std::sort(edges.begin(),edges.end(),[](auto a,auto b){
        return a.frequency==b.frequency ? a.slot<b.slot : a.frequency<b.frequency;
    });
}
struct BandSignal {
    float mid{},side{},guarded{},cloud{};
    BandSignal operator-(BandSignal x)const{return {mid-x.mid,side-x.side,guarded-x.guarded,cloud-x.cloud};}
    void follow(BandSignal x,float k){
        mid+=k*(x.mid-mid); side+=k*(x.side-side);
        guarded+=k*(x.guarded-guarded); cloud+=k*(x.cloud-cloud);
    }
};
struct BandResult {float change{},soloMid{},soloSide{},soloChange{};};
class BandBank {
    std::array<BandSignal,3> lows{};
    BandEdges edges{};
    float coefficients[3]{};
    std::array<float,3> previousFrequencies{};
    double previousRate=0;
public:
    void tune(BandEdges boundaries,double sampleRate){
        std::array<float,3> frequencies{boundaries[0].frequency,boundaries[1].frequency,boundaries[2].frequency};
        if(sampleRate==previousRate && frequencies==previousFrequencies)return;
        previousFrequencies=frequencies;
        previousRate=sampleRate;
        orderEdges(boundaries);
        edges=boundaries;
        for(auto edge:edges)
            coefficients[edge.slot]=float(-std::expm1(-6.283185307179586*std::min(double(edge.frequency),sampleRate*.45)/sampleRate));
    }
    BandResult process(BandSignal input,const float widths[4],const float enabled[3],const float audition[4]){
        BandResult out{};
        BandSignal previous{};
        float width=widths[0],solo=audition[0],positive=std::max(0.f,width);
        for(int i=0;i<4;++i){
            auto upper=input;
            if(i<3){
                int slot=edges[i].slot;
                lows[slot].follow(input,coefficients[slot]);
                upper=lows[slot];
            }
            auto band=upper-previous;
            previous=upper;
            float change=width*band.guarded+.8f*positive*band.cloud;
            out.change+=change;
            out.soloChange+=solo*change;
            out.soloMid+=solo*band.mid;
            out.soloSide+=solo*band.side;
            if(i<3){
                int slot=edges[i].slot;
                const float blend=enabled[slot];
                width+=blend*(widths[slot+1]-width);
                positive+=blend*(std::max(0.f,widths[slot+1])-positive);
                solo+=blend*(audition[slot+1]-solo);
            }
        }
        return out;
    }
};
}
