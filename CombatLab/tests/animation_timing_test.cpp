#include "larpsouls/animation_timing.hpp"
#include <cassert>
#include <cstdio>
#include <random>
#include <limits>
using namespace larpsouls::combat::animation;
int main(){
    assert(std::abs(.6/speed(0,1.2)-1.2)<1e-12);
    assert(speed(1.,1.2)==1.);
    assert(speed(99.,1.2)==1.5);
    assert(speed(.01,1.2)==.35);
    assert(std::abs(speed(std::numeric_limits<double>::quiet_NaN(),1.2)-.5)<1e-12);
    std::mt19937_64 rng(0xA1107E);std::uniform_real_distribution<double> q(0.,1.);
    int timing=0,smoothing=0,refine=0,trace=0;
    for(int i=0;i<100000;++i){
        const double seconds=.7+.95*q(rng);assert(std::abs(.6/speed(0.,seconds)-seconds)<1e-12);++timing;
        const double dt=q(rng)*.75,rate=1.+q(rng)*30.;
        const double one=smooth_alpha(dt,rate);double remain=1.;
        const int n=1+int(rng()%40);double left=dt;
        for(int j=0;j<n;++j){double step=j==n-1?left:left*q(rng);left-=step;remain*=1.-smooth_alpha(step,rate);}
        assert(one>=0.&&one<=1.&&std::abs((1.-remain)-one)<1e-12);++smoothing;
        const double phase=q(rng)*.2,angle=q(rng)*2.,travel=q(rng)*80.;
        bool expected=phase>.002&&phase<=.125&&(phase>.018||angle>=.25||travel>=12.);
        assert(refine_interval(phase,angle,travel)==expected);++refine;
    }
    assert(refine_interval(1./(60.*1.2),.5,5.));
    assert(!refine_interval(1./(60.*1.2),.05,1.));
    assert(!refine_interval(.14,2.,100.));
    for(double scale:{.25,.3,.5,1.})for(int fps:{15,30,60,120,240})
    {
        double last=-100.;int poses=0;double prev=-100.;
        for(int i=0;i<fps*10;++i){double now=i*scale/fps;assert(!trace_due(0,now,last)&&trace_due(2,now,last));
            if(trace_due(1,now,last)){assert(now-prev>=1./30.-1e-8);prev=last=now;++poses;}++trace;}
        assert(poses<=1+int(std::ceil(10.*scale*30.)));
    }
    int retime=0;
    for(int i=0;i<100000;++i){
        const PhaseClock c{.15+.12*q(rng),.31+.10*q(rng)};
        if(!c.valid())continue;
        const double p=q(rng),t=q(rng);
        assert(std::abs(c.phase(c.time(p))-p)<1e-11);
        assert(std::abs(c.time(c.phase(t))-t)<1e-11);
        assert(std::abs(c.time(c.close)-c.time(c.open)-.42)<1e-12);
        const double h=c.horizon(p,1.2,1.,.35);
        assert(h>=0.&&c.advance(p,h,1.2)<=std::min(1.,p+.249)+1e-10);
        ++retime;
    }
    for(double duration:{.7,1.2,1.65})for(int fps:{30,60,120,240})for(double open:{.19,.21}){
        const PhaseClock c{open,open+.15};double p=0.;
        for(int n=0;n<int(duration*fps)-1;++n){
            p+=c.rate_for_step(p,1./fps,duration)/fps/duration;
            assert(std::abs(p-c.phase((n+1.)/fps/duration))<1e-10);++retime;
        }
    }
    for(int i=0;i<100000;++i){
        const PhaseClock c{.21,.36};const double d=.7+.95*q(rng),p=q(rng),dt=(.002+.04*q(rng)),elapsed=d*q(rng);
        const double base=c.rate_for_step(p,dt,d),r=c.rate_for_elapsed(p,elapsed,dt,d);
        assert(std::isfinite(r)&&r>0&&r>=base*.7-1e-12&&r<=base*1.3+1e-12);++retime;
    }
    std::printf("phase clock checks=%d\n",retime);
    std::printf("%d durations, %d interpolation partitions, %d refinement gates, %d trace cadence checks passed\n",timing,smoothing,refine,trace);
}
