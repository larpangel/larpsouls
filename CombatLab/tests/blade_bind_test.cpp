#include "larpsouls/blade_bind.hpp"
#include <cassert>
#include <cstdio>
#include <cmath>
#include <limits>
#include <array>
#include <vector>
#include <algorithm>
using namespace larpsouls::combat::bind;
int main(){
    Contest c; assert(c.start(0.,1.4,5.,0,true));assert(!c.edge(true,.01));assert(!c.edge(false,.02));
    assert(c.edge(true,.10));assert(!c.edge(true,.2));assert(!c.edge(false,.21));assert(c.edge(true,.22));
    c.cancel();assert(c.result==Result::Cancelled);assert(!c.edge(true,.8));assert(c.start(2.,1.4,5.,7));
    assert(!c.edge(true,1.99));assert(!c.edge(true,std::numeric_limits<double>::quiet_NaN()));
    c.update(4.);assert(c.result==Result::Enemy);assert(!c.edge(true,4.1));
    int cases=0;
    for(int seed=0;seed<100;++seed)
    for(int duration=8;duration<=20;++duration)
    for(int rate=3;rate<=9;++rate)
    for(int cps=0;cps<=14;++cps){
        Contest a,b;const double d=duration/10.;
        assert(a.start(10.,d,rate,seed));assert(b.start(10.,d,rate,seed));
        if(cps>0)for(int i=0;10.+.02+i/double(cps)<10.+d;++i){
            const double t=10.+.02+i/double(cps);
            // Identical physical edge stream with radically different update cadence.
            a.edge(true,t);b.update(t);b.edge(true,t);
            const double rel=t+.005;if(rel<10.+d){a.edge(false,rel);b.edge(false,rel);}
        }
        a.update(10.+d+1e-7);b.update(10.+d+1.);
        assert(a.player==b.player&&a.enemy==b.enemy&&a.result==b.result);
        assert(a.result==(a.player>b.enemy?Result::Player:a.player<b.enemy?Result::Enemy:Result::Draw));
        assert(a.player<=1+int(std::floor(d/.085)));assert(std::abs(a.pressure())<=1.);
        const int expected=d>=a.first?1+int(std::floor((d-a.first)*rate+1e-9)):0;
        assert(expected==a.enemy);assert(a.remaining(11.)==0.);++cases;
    }
    int cadence_cases=0;
    // Compare identical independent input events under diverse frame intervals and time scales.
    // At a timestamp, frame tick precedes edge in both the dense and sparse replay.
    struct Event{double at;int kind;};
    for(int seed=0;seed<64;++seed)
    for(double scale : {.25,.30,.50,1.})
    for(int cps=1;cps<=14;++cps)
    {
        const double d=1.4;
        std::vector<Event> input;
        for(double t=.012;t<d;t+=1./cps){input.push_back({t,1});if(t+.008<d)input.push_back({t+.008,2});}
        auto run=[&](int fps){
            Contest x;assert(x.start(0.,d,seed%2?5.:6.5,seed));
            std::vector<Event> events=input;
            for(double t=0.;t<d;t+=scale/fps)events.push_back({t,0});
            std::sort(events.begin(),events.end(),[](const Event& a,const Event& b){return a.at==b.at?a.kind<b.kind:a.at<b.at;});
            for(const auto& e:events)if(e.kind==0)x.update(e.at);else x.edge(e.kind==1,e.at);
            x.update(d+1e-8);return x;};
        const auto ref=run(144);
        for(int fps:{15,30,60,120,240}){const auto x=run(fps);assert(x.result==ref.result&&x.player==ref.player&&x.enemy==ref.enemy);++cadence_cases;}
    }
    std::printf("%d deterministic bind cases and %d cross-FPS/time-scale comparisons passed\n",cases,cadence_cases);
}
