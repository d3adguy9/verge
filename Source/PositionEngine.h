#pragma once
#include "PositionHrir.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>
#if defined(_M_X64) || defined(__SSE2__)
#include <emmintrin.h>
#endif

namespace verge {
struct PositionOutput {float mid,side;};

class PositionEngine {
    static constexpr int directions=72, interval=32;
    static constexpr double pi=3.14159265358979323846;
    static constexpr float step=5.f;
    struct alignas(16) Tap { float midLeft,midRight,sideLeft,sideRight; };
    using Kernel=std::vector<Tap>;
    std::array<std::array<std::vector<float>,2>,directions> table;
    Kernel oldKernel,newKernel;
    std::vector<float> midHistory,sideHistory;
    int length=0,cursor=0,remaining=0,untilUpdate=0;
    float lowMid=0,lowSide=0,lowCoefficient=0,targetAngle=0;
    bool awake=false;

    static double sinc(double x){return std::abs(x)<1.e-9?1.:std::sin(pi*x)/(pi*x);}
    struct Blend {int lower,upper;float fraction;};
    static Blend neighbours(float angle){
        const float u=std::fmod(angle+360.f,360.f)/step;
        const int base=static_cast<int>(u)%directions;
        return {base,(base+1)%directions,u-static_cast<int>(u)};
    }
    float tap(Blend a,int ear,int i)const{
        const float lo=table[a.lower][ear][i],hi=table[a.upper][ear][i];
        return lo+a.fraction*(hi-lo);
    }
    void makeKernel(Kernel& dest,float angle)const{
        const auto centre=neighbours(angle),left=neighbours(angle-20),right=neighbours(angle+20);
        for(int i=0;i<length;++i){
            // Side drives a pair of opposed virtual sources around the mono centre.
            dest[i]={tap(centre,0,i),tap(centre,1,i),
                     .85f*(tap(left,0,i)-tap(right,0,i)),.85f*(tap(left,1,i)-tap(right,1,i))};
        }
    }
    std::array<float,2> render(const Kernel& kernel)const{
        const auto* mid=midHistory.data()+cursor;
        const auto* side=sideHistory.data()+cursor;
#if defined(_M_X64) || defined(__SSE2__)
        auto sum=_mm_setzero_ps();
        for(int i=0;i<length;++i){
            const auto source=_mm_set_ps(side[i],side[i],mid[i],mid[i]);
            sum=_mm_add_ps(sum,_mm_mul_ps(source,_mm_load_ps(&kernel[i].midLeft)));
        }
        alignas(16) float channels[4];
        _mm_store_ps(channels,sum);
        return {channels[0]+channels[2],channels[1]+channels[3]};
#else
        float left=0,right=0;
        for(int i=0;i<length;++i){
            const auto t=kernel[i];
            left+=mid[i]*t.midLeft+side[i]*t.sideLeft;
            right+=mid[i]*t.midRight+side[i]*t.sideRight;
        }
        return {left,right};
#endif
    }
public:
    void prepare(double rate){
        const double ratio=rate/hrirRate,cutoff=std::min(1.,ratio);
        length=std::max(1,int(std::ceil(hrirLength*ratio)));
        for(int direction=0;direction<directions;++direction){
            const bool mirror=direction>36;
            for(int ear=0;ear<2;++ear){
                const auto& input=horizontalHrir[mirror?directions-direction:direction][mirror?1-ear:ear];
                auto& output=table[direction][ear];
                output.assign(length,0);
                for(int i=0;i<length;++i){
                    const double time=i/ratio;
                    const int centre=int(std::floor(time));
                    double sum=0;
                    for(int j=std::max(0,centre-12);j<std::min(hrirLength,centre+13);++j){
                        const double offset=time-j;
                        if(std::abs(offset)<12)
                            sum+=input[j]*cutoff*sinc(offset*cutoff)*(.5+.5*std::cos(pi*offset/12));
                    }
                    output[i]=float(sum/ratio);
                }
            }
        }
        oldKernel.resize(length);newKernel.resize(length);
        midHistory.assign(length*2,0);sideHistory.assign(length*2,0);
        cursor=remaining=untilUpdate=0;lowMid=lowSide=0;awake=false;
        lowCoefficient=float(-std::expm1(-2*pi*125/rate));
    }

    PositionOutput process(float mid,float side,float x,float y,float amount){
        if(length==0)return {mid,side};
        lowMid+=lowCoefficient*(mid-lowMid);
        lowSide+=lowCoefficient*(side-lowSide);
        if(--cursor<0)cursor=length-1;
        midHistory[cursor]=midHistory[cursor+length]=mid-lowMid;
        sideHistory[cursor]=sideHistory[cursor+length]=side-lowSide;

        if(amount<=0){awake=false;return {mid,side};}
        const float radiusSquared=x*x+y*y;
        if(radiusSquared<1.e-8f){awake=false;return {mid,side};}
        const float wet=amount*std::min(1.f,std::sqrt(radiusSquared));
        if(!awake || untilUpdate--<=0){
            const float angle=float(std::atan2(x,y)*180/pi);
            untilUpdate=interval-1;
            if(!awake){
                awake=true;remaining=0;targetAngle=angle;
                makeKernel(newKernel,angle);
            }else if(std::abs(std::remainder(angle-targetAngle,360.f))>.12f){
                oldKernel.swap(newKernel);
                makeKernel(newKernel,angle);
                targetAngle=angle;remaining=interval;
            }
        }
        auto out=render(newKernel);
        if(remaining>0){
            const auto old=render(oldKernel);
            const float fade=float(remaining--)/interval;
            for(int ear=0;ear<2;++ear)out[ear]+=fade*(old[ear]-out[ear]);
        }
        const float placedMid=lowMid+.5f*(out[0]+out[1]);
        const float placedSide=lowSide+.5f*(out[0]-out[1]);
        return {mid+wet*(placedMid-mid),side+wet*(placedSide-side)};
    }
};
}
