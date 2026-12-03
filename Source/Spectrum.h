#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
// Two real channels packed in one complex FFT. Mirror-bin powers sum to the
// stereo power, including signals with opposite polarity in the two channels.
class BandSpectrum {
    static constexpr int size=2048;
    using Complex=std::complex<float>;
    std::array<Complex,size> history{},fft{};
    std::array<Complex,size/2> roots{};
    std::array<float,size> window{};
    int next=0;
public:
    std::array<float,80> levels{};
    BandSpectrum(){
        for(int i=0;i<size;++i){
            const float angle=6.283185307f*i/size;
            window[i]=.5f-.5f*std::cos(angle);
            if(i<size/2)roots[i]={std::cos(angle),-std::sin(angle)};
        }
    }
    void push(float l,float r){history[next]={l,r};next=(next+1)%size;}
    void update(double rate,bool received){
        std::array<float,80> peaks{};
        if(received){
            for(int i=0,j=0;i<size;++i){
                fft[j]=history[(next+i)%size]*window[i];
                int bit=size/2;
                while(bit && (j&bit)){j^=bit;bit>>=1;}
                j^=bit;
            }
            for(int length=2;length<=size;length*=2){
                for(int start=0;start<size;start+=length){
                    for(int offset=0;offset<length/2;++offset){
                        auto& a=fft[start+offset];auto& b=fft[start+offset+length/2];
                        const auto t=b*roots[offset*(size/length)];
                        b=a-t;a+=t;
                    }
                }
            }
            for(size_t i=0;i<peaks.size();++i){
                const double base=20000./30;
                int low=std::max(1,int(std::round(30*std::pow(base,double(i)/peaks.size())*size/rate)));
                int high=std::min(size/2+1,std::max(low+1,int(std::round(30*std::pow(base,double(i+1)/peaks.size())*size/rate))));
                float power=0;
                for(int bin=low;bin<high;++bin)power=std::max(power,std::norm(fft[bin])+std::norm(fft[size-bin]));
                peaks[i]=std::clamp((10*std::log10(std::max(1e-12f,4*power/(size*size)))+72)/72,0.f,1.f);
            }
        }
        for(size_t i=0;i<levels.size();++i)levels[i]=std::max(peaks[i],levels[i]*.90f);
    }
};
