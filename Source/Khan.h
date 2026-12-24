#pragma once
#include "Core.h"
#include "KhanPedal.h"
#include "KhanTriode.h"

namespace micro {
class Khan {
    struct Channel {
        KhanPedal pedal;
        KhanTriode v1,v2,negative;
        double drift=0;
        void reset() noexcept {
            pedal.reset();v1.reset();v2.reset();negative.reset();drift=0;
        }
    };
    std::array<Channel,2> channel;
    double ramp=0,pole=0,dcRate=0,meterRelease=0;
    double mix=0,valves=1,drive=0,tone=0,heat=0,beyond=0;
    bool running=false,mirrored=false;
    static double pct(double x) noexcept {return std::clamp(x*.01,0.,1.);}
    void track(double& x,double to) const noexcept {
        x+=std::clamp(to-x,-ramp,ramp);
    }
    void smooth(double& x,double percent) const noexcept {x+=pole*(pct(percent)-x);}
    void prime(const Parameters& p) noexcept {
        for(auto& c:channel)c.reset();
        drive=pct(p.drive);tone=pct(p.khanTone);heat=pct(p.khanHeat);beyond=pct(p.khanBeyond);
        valves=p.khanValves?1.:0.;mirrored=beyond>0;running=true;
        platePeak={};gridPeak={};
    }
public:
    std::array<double,2> platePeak{},gridPeak{};
    void prepare(double rate) noexcept {
        ramp=1./(.016*rate);pole=-std::expm1(-1./(.012*rate));
        dcRate=-std::expm1(-2*pi*34/rate);meterRelease=std::exp(-1./(.130*rate));
        for(auto& c:channel){
            c.pedal.prepare(rate);c.v1.prepare(rate,false);c.v2.prepare(rate,true);c.negative.prepare(rate,true);
        }
    }
    void reset(const Parameters& p) noexcept {prime(p);mix=p.khan?1.:0.;running=p.khan;}
    unsigned failures() const noexcept {
        unsigned n=0;
        for(auto& c:channel)n+=c.v1.failures()+c.v2.failures()+c.negative.failures();
        return n;
    }
    bool active(const Parameters& p) const noexcept {return p.khan||mix>0.;}
    bool solo(const Parameters& p) const noexcept {return p.khan&&mix==1.;}
    // Called after the FM input, before downsampling. Classic retains its own
    // histories across short crossfades. A full disengagement parks each path.
    void sample(double* frame,const double* classic,int ch,const Parameters& p) noexcept {
        if(!running)prime(p);
        track(mix,p.khan?1.:0.);track(valves,p.khanValves?1.:0.);
        smooth(drive,p.drive);smooth(tone,p.khanTone);smooth(heat,p.khanHeat);smooth(beyond,p.khanBeyond);
        if(beyond<1.e-7&&p.khanBeyond==0)beyond=0;
        if(!mirrored&&beyond>0)for(auto& c:channel){c.negative.reset();c.drift=0;}
        mirrored=beyond>0;
        // Buffered send and interstage pad. 0.4 V peak = full scale at the
        // pedal. A 1 kHz linearised pair has a gain of approximately 3285.
        const double send=1.+2.45*heat*heat;
        const double pad=.011+.043*heat*heat;
        const double trim=1./((36.+2160.*send*pad/(1.+29.*send*pad))*(1.+.78*heat+1.6*beyond*heat*heat));
        for(size_t j=0;j<2;++j){platePeak[j]*=meterRelease;gridPeak[j]*=meterRelease;}
        for(int i=0;i<ch;++i){
            auto& c=channel[size_t(i)];
            const double pedal=c.pedal.process(.4*frame[i],drive,tone);
            const double first=c.v1.process(send*pedal),second=c.v2.process(pad*first);
            double result=second;
            if(mirrored){
                // Even projection of the nonlinear stateful operator F. The
                // counterfactual path has its own six capacitor histories.
                const double even=.5*(second+c.negative.process(-pad*first));
                c.drift+=dcRate*(even-c.drift);
                result=(1.-.32*beyond)*second+2.2*beyond*(even-c.drift);
            }
            const double wet=(1.-valves)*(.92*pedal)+valves*trim*result;
            frame[i]=mix==1.?wet:classic[i]+mix*(wet-classic[i]);
            const auto update=[&](size_t j,const KhanTriode& stage){
                platePeak[j]=std::max(platePeak[j],std::max(0.,stage.point().ia)*1000.);
                gridPeak[j]=std::max(gridPeak[j],std::max(0.,stage.point().ig-stage.bias().ig)*1.e6);
            };
            update(0,c.v1);update(1,c.v2);
        }
        if(!p.khan&&mix==0.){running=false;platePeak={};gridPeak={};}
    }
};
}
