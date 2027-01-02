#include "larpsouls/steel_assist.hpp"
#include "larpsouls/gameplay_steel.hpp"
#include <cassert>
#include <cstdio>
#include <random>

namespace c=larpsouls::contact;
namespace ai=larpsouls::steel_assist;
namespace ag=larpsouls::combat::adaptive_guard;
using c::V;
using ai::Blade;
struct RNG {
    std::mt19937 g;
    double noise(double span){return span*(2.*g()/g.max()-1.);}
};
struct Arc {
    V pivot,dir,axis;
    double turn;
    Blade at(double t,V shift={}) const {
        const V d=c::rotate(dir,axis,t*turn);
        return {pivot+shift+d*13.,pivot+shift+d*90.};
    }
    c::Rod rod(double t,double end,V shift={},V to={}) const {
        const auto b=at(t,shift);
        return {{pivot+shift,to-shift,axis,(end-t)*turn},b.base,b.tip,1.15};
    }
};
bool touch(const c::Hit& h){return h.status==c::Status::Impact||h.status==c::Status::Overlap;}
struct Score {int guards=0,margin=0,clean=0,clash=0,moves=0;};
constexpr double duration=.2;
int frames(int i){return 6<<(i%3);}
void guards(RNG& r,int i,ai::Weights w,bool old,Score& score){
    const double side=i%2?1.:-1.;
    const V axis=V{0,r.noise(.6),side}.unit();
    Arc swing{{112+r.noise(18),r.noise(26),r.noise(32)},c::rotate({-1,0,0},axis,-1.1),axis,1.75};
    const V error{r.noise(6),r.noise(8),r.noise(6)};
    double best=1e20;
    Blade pick{};
    for(double x:{35.,47.,59.})for(double y:{-22.,0.,22.})for(double lean:{-.65,.65}){
        const V hand{x,y-lean*31,side*35};
        const V d=V{.16,lean,-side}.unit();
        const Blade pose{hand+d*13.,hand+d*90.};
        for(int j=0;j<=6;++j){
            const auto a=swing.at(j/6.),b=swing.at(std::min(6,j+1)/6.);
            const auto p=c::segments(pose.base,pose.tip,a.base,a.tip);
            const double style=ag::guard_pose_score(0.,std::abs(x-47),std::abs(d.dot(a.axis())));
            const double cost=old?(p.a-p.b).length()+style:ai::guardCost(pose,a,b,j/6.,style,w);
            if(cost<best){best=cost;pick=pose;}
        }
    }
    swing.pivot=swing.pivot+error;
    bool paid=false;
    const c::Rod guard{{},pick.base,pick.tip,1.15},body{{},{10,0,-48},{10,0,48},26};
    const int n=frames(i);
    for(int j=0;j<n;++j){
        const auto moving=swing.rod(double(j)/n,double(j+1)/n);
        c::Query q{duration/n};
        const auto deadline=c::sweep(moving,body,q);
        if(touch(deadline))q.end=deadline.time;
        const auto result=c::gameplaySteel({guard,pick.axis().cross({1,0,0}).unit()},
            {moving,axis},q,true,paid?0.:8.);
        const auto hit=result.hit;
        if(!paid&&touch(hit)){paid=true;++score.margin;}
        if(result.assisted){if(touch(deadline))return;continue;}
        if(touch(hit)){
            ++score.guards;
            if(ai::rebound(hit,pick.axis(),swing.at((j+hit.time)/n).axis()))++score.clean;
            return;
        }
        if(touch(deadline))return;
    }
}
void clashes(RNG& r,int i,ai::Weights w,int mode,Score& score){
    const double side=i%2?1.:-1.;
    const V axis{0,0,side},other=V{0,r.noise(.8),side}.unit();
    Arc a{{-62,0,0},c::rotate({1,0,0},axis,-1.),axis,1.6};
    Arc b{{62,r.noise(22),r.noise(25)},c::rotate({-1,0,0},other,-1.+r.noise(.35)),other,1.6};
    ai::Window window;
    ai::Plan plan{};
    for(int j=0;j<=12;++j){
        const double t=j/12.;
        const auto x=a.at(t),y=b.at(t);
        const auto p=c::segments(x.base,x.tip,y.base,y.tip);
        const auto delta=p.b-p.a;
        window.add(delta,t*duration);
        const double gap=delta.length();
        if(mode==1&&t*duration>=.055&&gap>2.8&&gap<14.&&(!plan.eta||gap<plan.gap))
            plan={delta*.5,t*duration,gap};
    }
    if(mode==2)plan=window.choose(w);
    assert(plan.shift.length()<=7.);
    score.moves+=plan.eta>0.;
    b.pivot=b.pivot+V{r.noise(3),r.noise(3),r.noise(3)};
    const int n=frames(i);
    for(int j=0;j<n;++j){
        const double t=double(j)/n,u=double(j+1)/n;
        const auto x=plan.shift*ag::micro_envelope(t*duration,plan.eta);
        const auto y=plan.shift*ag::micro_envelope(u*duration,plan.eta);
        const auto hit=c::gameplaySteel({a.rod(t,u,x,y),axis},{b.rod(t,u,x*-1,y*-1),other},
            {duration/n},true,0.).hit;
        if(touch(hit)){++score.clash;return;}
    }
}
Score run(unsigned seed,int count,ai::Weights w,int mode,bool guard,bool clash){
    RNG a{std::mt19937(seed)},b{std::mt19937(seed+1)};
    Score result;
    for(int i=0;i<count;++i){
        if(guard)guards(a,i,w,mode!=2,result);
        if(clash)clashes(b,i,w,mode,result);
    }
    return result;
}
int main(){
    ai::Window window;
    window.add({14,0,0},.125);window.add({4,0,0},.04);
    assert(!window.choose().eta);
    window.add({8,0,0},.15);assert(window.choose().shift.x==4.);
    window.add({1,0,0},.19);assert(!window.choose().eta);
    c::Hit h;h.status=c::Status::Impact;h.closing=200;h.alongA=h.alongB=.5;
    assert(ai::rebound(h,{1,0,0},{0,1,0}));
    assert(!ai::rebound(h,{1,0,0},{1,0,0}));
    h.alongA=.95;assert(!ai::rebound(h,{1,0,0},{0,1,0}));
    h.alongA=.5;h.sliding=700;assert(!ai::rebound(h,{1,0,0},{0,1,0}));
    ai::Weights fit{};
    int best=-1;
    for(double early:{0.,2.,4.,8.,12.})for(double station:{0.,2.,5.,10.}){
        auto s=run(1123,900,{early,station,0},2,true,false);
        const int reward=3*s.guards+s.clean;
        if(reward>best){best=reward;fit.early=early;fit.station=station;}
    }
    best=-1;
    for(double k:{0.,.125,.25,.5,1.}){
        auto s=run(2941,1800,{0,0,k},2,false,true);
        if(s.clash>best){best=s.clash;fit.stability=k;}
    }
    std::printf("fit early=%g station=%g stability=%g\n",fit.early,fit.station,fit.stability);
    assert(ai::tuned.early==fit.early&&ai::tuned.station==fit.station&&ai::tuned.stability==fit.stability);
    Score base{};
    for(int mode:{0,1,2}){
        auto s=run(414191,6000,ai::tuned,mode,mode!=0,true);
        std::printf("mode %d /6000 guards %d with margin %d clean opportunities %d clashes %d nudges %d\n",
            mode,s.guards,s.margin,s.clean,s.clash,s.moves);
        if(mode==1)base=s;
        if(mode==2){
            assert(s.guards>base.guards&&s.margin>=base.margin&&s.clean>base.clean);
            assert(s.moves<=base.moves&&s.clash>=.97*base.clash);
        }
    }
}
