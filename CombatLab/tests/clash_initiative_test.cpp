#include "larpsouls/clash_initiative.hpp"
#include "larpsouls/gameplay_steel.hpp"
#include <cassert>
#include <cstdio>
#include <random>
#include <limits>

namespace ci=larpsouls::initiative;
namespace c=larpsouls::contact;
using ci::Outcome;
static bool close(double a,double b){return std::abs(a-b)<1.e-8;}
static void special(){
    ci::Rules r;
    for(double invalid:{-1.,std::numeric_limits<double>::infinity(),std::numeric_limits<double>::quiet_NaN()}){
        auto d=ci::resolve({invalid,500,.05},.5,.1,r);
        assert(!d.reliable&&d.outcome==Outcome::Mutual);
    }
    assert(!ci::resolve({0,0,.05},0,.5,r).reliable);
    assert(!ci::resolve({300,100,.005},.5,.3,r).reliable);
    assert(ci::resolve({0,100,.05},.5,.3,r).outcome==Outcome::Enemy);
    assert(ci::resolve({300,300,.05},0,.5,r).outcome==Outcome::Mutual);
    assert(ci::resolve({450,225,.05},.1,.5,r).outcome==Outcome::Player);
    r.enemyMass=2.;
    assert(ci::resolve({450,225,.05},.4,.4,r).outcome==Outcome::Mutual);
    r.phase=0;r.enemyMass=1.;
    assert(ci::resolve({56,44,.05},.5,0,r).outcome==Outcome::Mutual);
    assert(ci::resolve({56.1,44,.05},.5,0,r).outcome==Outcome::Player);
    ci::History h;
    h.begin({1,1},10.);
    h.append({.05,10,20});
    auto early=h.measure({.005,1,2});
    h.append({.02,50,1}); // the post-impact acceleration cannot affect early
    assert(close(early.player,200)&&close(early.enemy,400));
    h.begin({1,2},10.07);assert(!h.measure({}).valid());
    h.append({.03,1,2});h.begin({1,2},10.25);assert(!h.measure({}).valid());
    h.append({.03,1,2});h.reset();assert(!h.measure({.04,1,2}).valid());
    h.begin({3,4},0);h.append({.01,100,0});assert(!h.measure({}).valid());
}
static void collisions(){
    ci::Gate g;
    const ci::Action ids{8,11};
    auto authorized=[&](double travel,double tolerance){
        c::Rod first{{},{0,0,0},{0,0,77},1.15};
        c::Rod second{{{20,-35,40},{travel,0,0}},{20,-35,40},{20,42,40},1.15};
        const auto pair=c::gameplaySteel({first,{1,0,0}},{second,{1,0,0}},{.04},true,tolerance);
        return g.accepts(ids,true,true,pair.hit.status==c::Status::Impact,pair.assisted,0.);
    };
    assert(!authorized(-4,5)); // forecast near an actual miss
    assert(!authorized(-12,5)); // margin only
    assert(!g.accepts(ids,true,true,true,false,60));
    assert(!g.accepts(ids,true,false,true,false,0)); // cancelled
    assert(!g.accepts(ids,false,true,true,false,0));
    assert(authorized(-32,5));
    g.last=ids;
    assert(!authorized(-32,5));
    assert(g.accepts({9,12},true,true,true,false,0));
}
static void symmetry(){
    std::mt19937 rng(91283);
    auto unit=[&](){return double(rng())/rng.max();};
    for(int i=0;i<100000;++i){
        ci::Rules r{.25+3.75*unit(),.25+3.75*unit(),.25+1.75*unit(),.5*unit(),.5*unit(),2*unit()};
        double a=2000*unit(),b=2000*unit(),p=unit(),q=unit();
        const auto d=ci::resolve({a,b,.065},p,q,r);
        std::swap(r.playerMass,r.enemyMass);
        const auto e=ci::resolve({b,a,.065},q,p,r);
        assert(close(d.a,e.b)&&close(d.b,e.a)&&close(d.a+d.b,1.));
        assert(close(d.delayA,e.delayB)&&close(d.delayB,e.delayA));
        assert(close(d.kickA,e.kickB)&&close(d.kickB,e.kickA)&&d.kickA<=12&&d.kickA>=0);
        if(d.outcome==Outcome::Player)assert(d.delayA<d.delayB&&e.outcome==Outcome::Enemy);
        if(d.outcome==Outcome::Mutual)assert(d.delayA==d.delayB&&e.outcome==Outcome::Mutual);
    }
}
// Constant angular speed on two opposing arcs with different animation tempos.
// Distances are measured from chords, just like a raw, unrefined pose pair.
static ci::Speed replay(int fps,double scale,double when,double a,double b){
    const double dt=scale/fps;
    ci::History h;
    auto step=[&](double t){return ci::History::Step{t,134*std::sin(a*t*.5),134*std::sin(b*t*.5)};};
    double t=0;
    for(;t+dt<when;t+=dt){h.begin({1,1},t);h.append(step(dt));}
    h.begin({1,1},t);
    return h.measure(step(when-t));
}
// Both tips meet close to 250 ms. Move the second path above the first to
// retain the same planned timing while producing a genuine geometry miss.
static void rotatingPairs(){
    int contacts=0,misses=0;
    for(int fps:{30,60,120,240})for(double scale:{1.,.5,.25})
    for(double ratio:{.5,1.,2.})for(double height:{0.,130.}){
        ci::History history;
        const double dt=scale/fps;
        bool scored=false;
        for(double t=0;t<.30;t+=dt){
            auto blade=[&](double side,double rate,c::V axis,double z){
                const c::V grip{-side*65,0,z};
                const auto dir=c::rotate({side,0,0},axis,(t-.25)*rate);
                return c::EdgeBlade{{{grip,{},axis,rate*dt},grip+dir*13,grip+dir*90,1.15},axis};
            };
            auto a=blade(1,ratio*5,{0,0,1},0),b=blade(-1,5,c::V{0,.4,1}.unit(),height);
            const auto hit=c::gameplaySteel(a,b,{dt},true,0.);
            history.begin({3,7},t);
            auto step=[&](double u){
                auto length=[&](const c::Rod& r){
                    const auto x=r.base+(r.tip-r.base)*.7;
                    return (r.m.at(x,u)-x).length();
                };
                return ci::History::Step{dt*u,length(a.rod),length(b.rod)};
            };
            if(hit.hit.status==c::Status::Impact){
                const auto speed=history.measure(step(hit.hit.time));
                const auto d=ci::resolve(speed,.4,.4,{});
                assert(speed.valid()&&height==0.);
                assert(d.outcome==(ratio<1.?Outcome::Enemy:ratio>1.?Outcome::Player:Outcome::Mutual));
                scored=true;++contacts;break;
            }
            history.append(step(1.));
        }
        assert(scored==(height==0.));
        if(!scored)++misses;
    }
    std::printf("Tapered rotating pairs: %d contacts, %d intentional misses\n",contacts,misses);
}
int main(){
    rotatingPairs();
    special();collisions();symmetry();
    double worst=0;int cases=0;
    for(int fps:{30,60,90,120,144,240})for(double scale:{1.,.75,.5,.25})
        for(int j=0;j<100;++j)for(double ratio:{.5,.75,1.,1.5,2.}){
            const auto v=replay(fps,scale,.2+j*.00137,5.*ratio,5.);
            assert(v.valid()&&close(v.seconds,.065));
            const auto d=ci::resolve(v,.35,.35,{});
            assert(d.outcome==(ratio==1.?Outcome::Mutual:ratio>1.?Outcome::Player:Outcome::Enemy));
            worst=std::max(worst,std::abs(v.player/(335.*ratio)-1.));++cases;
        }
    assert(worst<.005);
    std::printf("100000 symmetric pairs, %d tempo/FPS/dilation cases, max chord error %.4f%%, contact and cancellation gates passed\n",cases,worst*100);
}
