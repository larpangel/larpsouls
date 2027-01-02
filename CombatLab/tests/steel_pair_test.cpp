#include "larpsouls/steel_pair.hpp"
#include <cstdio>
#include <cstdlib>
using namespace larpsouls::contact;
static int checks=0;
#define CHECK(e) do { ++checks; if(!(e)){std::printf("FAIL %d\n",__LINE__);std::exit(1);} }while(false)
static bool closeEnough(double x,double y){return std::abs(x-y)<1e-7;}

// The blades cross at t=.147 s after approaching with relative velocity
// (speed,slide,0). Move the crossing point along each sword independently.
static SteelPair run(int fps,double speed,double slide,double u,double v,V drift={}){
    const double dt=1./fps;
    const V va=V{speed,slide,0}*.5+drift,vb=V{-speed,-slide,0}*.5+drift;
    int collisions=0;
    SteelPair found;
    for(int i=0;i*dt<.21;++i){
        const V pa=V{-1.,-u*80,0}+va*(i*dt-.147);
        const V pb=V{1.,0,-v*80}+vb*(i*dt-.147);
        const Rod a{{pa,va*dt},pa,pa+V{0,80,0},1};
        const Rod b{{pb,vb*dt},pb,pb+V{0,0,80},1};
        const auto p=clash(a,b,{dt});
        if(p.result==Result::Rest)continue;
        ++collisions;
        found=p;
        CHECK(closeEnough((i+p.hit.time)*dt,.147));
        CHECK(closeEnough(p.hit.closing,speed)&&closeEnough(p.hit.sliding,slide));
        CHECK(p.retreatA>=0&&p.retreatB>=0&&p.retreatA+p.retreatB<12.000001);
        CHECK(closeEnough(p.slipA.dot(p.hit.normal),0));
        CHECK(p.slipA.length()+p.slipB.length()<6.000001);
        const auto mirror=clash(b,a,{dt});
        CHECK(mirror.result==p.result&&closeEnough(mirror.hold,p.hold));
        CHECK(closeEnough(mirror.retreatA,p.retreatB)&&closeEnough(mirror.retreatB,p.retreatA));
        CHECK((p.hit.normal+mirror.hit.normal).length()<1e-7);
        CHECK((p.slipA-mirror.slipB).length()<1e-7);
    }
    CHECK(collisions==1);
    return found;
}
int main(){
    for(int fps:{15,30,60,120,240}){
        auto p=run(fps,800,0,.5,.5);
        CHECK(p.result==Result::Rebound&&closeEnough(p.retreatA,2.8)&&closeEnough(p.retreatB,2.8));
        p=run(fps,100,10,.5,.5);
        CHECK(p.result==Result::Bind&&closeEnough(p.hold,.14)&&p.retreatA==0&&p.retreatB==0);
        p=run(fps,200,600,.5,.5,{23,-400,50});
        CHECK(p.result==Result::Glance&&p.slipA.y>0&&p.slipB.y<0);
        p=run(fps,1000,0,.05,.95);
        CHECK(p.result==Result::Displaced&&p.retreatA<p.retreatB);
        CHECK(run(fps,10,0,.5,.5).result==Result::Arrest);
        CHECK(closeEnough(run(fps,4000,0,.5,.5).retreatA,6.));
    }
    Rod a{{{-4,0,0},{4,0,0}},{-4,0,0},{-4,60,0},1};
    Rod b{{{4,0,0},{-4,0,0}},{4,0,0},{4,60,0},1};
    CHECK(clash(a,b,{.1}).result==Result::Rebound); // parallel, no bind
    CHECK(clash(a,b,{.1,0,.5}).result==Result::Rest);
    CHECK(clash(a,b,{.1,.8,1}).hit.status==Status::Overlap);
    CHECK(clash(a,b,{.2}).hit.status==Status::Invalid);
    CHECK(clash(a,b,{.1,0,1,.001,1}).hit.status==Status::Unresolved);
    b.m.travel={4,0,0};
    CHECK(clash(a,b,{.1}).result==Result::Rest);
    std::printf("PASS %d steel pair checks\n",checks);
}
