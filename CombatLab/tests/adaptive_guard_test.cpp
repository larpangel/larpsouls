#include "larpsouls/adaptive_guard.hpp"
#include "larpsouls/animation_timing.hpp"
#include <cassert>
#include <cstdio>
#include <vector>
#include <random>
#include <algorithm>
#include <limits>
using namespace larpsouls;
namespace a=combat::adaptive_guard;
using combat::SwordDefenseResult;
int main(){
    int outcomes=0;
    for(auto r:{SwordDefenseResult::Miss,SwordDefenseResult::Block,SwordDefenseResult::Perfect})
    for(bool steel:{false,true})for(bool enabled:{false,true}){
        auto x=a::authorize(r,steel,enabled);
        if(r==SwordDefenseResult::Perfect&&enabled&&!steel)assert(x==SwordDefenseResult::Block);
        else assert(x==r);
        ++outcomes;
    }
    std::mt19937_64 rng(0xADAB710E);int selection=0,offsets=0,timing=0;
    std::uniform_real_distribution<double> d(0.,320.*320.),v(-300.,300.),q(0.,1.);
    for(int k=0;k<15000;++k){
        std::vector<a::Threat> all;std::uint64_t want=0;double bd=240.*240.;
        for(std::uint64_t id=1;id<=16;++id){
            a::Threat t{id,d(rng),bool(rng()%2),bool(rng()%2),bool(rng()%2)};
            if(k%3==0)t.distance2=std::floor(t.distance2/10000.)*10000.;
            if(k%5==0&&id==4)t.distance2=std::numeric_limits<double>::quiet_NaN();
            if(t.committed&&t.visible&&t.facing&&std::isfinite(t.distance2)&&t.distance2>=0.&&t.distance2<=bd){
                if(t.distance2<bd||want==0||t.id<want){want=t.id;bd=t.distance2;}
            }
            all.push_back(t);
        }
        for(int i=0;i<4;++i){
            std::shuffle(all.begin(),all.end(),rng);a::Threat best{};
            for(auto& t:all)if(a::better(t,best,240.*240.))best=t;
            assert(best.id==want);++selection;
        }
    }
    for(int i=0;i<100000;++i){
        contact::V x{v(rng),v(rng),v(rng)};
        double limit=q(rng)*22.;auto y=a::limited_offset(x,limit);
        assert(y.length()<=limit+1e-10);
        assert(std::abs(y.length()-std::min(x.length(),limit))<1e-10);
        assert(y.dot(x)>=0.); ++offsets;
        const double first=q(rng),second=q(rng);
        assert(a::contact_before_sample(first,second)==(first<=second));
        assert(a::contact_before_sample(first,first));
        assert(!a::contact_before_sample(2.,second));++timing;
    }
    // Existing guard clock remains one perfect per press. No-body-collision
    // path cannot synthesize a perfect, even inside its timing window.
    combat::SwordDefense def;combat::SwordDefenseRules rules;
    assert(def.begin(0.,rules));
    assert(a::authorize(def.classify(.10,1.,rules),false)==SwordDefenseResult::Block);
    assert(a::authorize(def.classify(.10,1.,rules),true)==SwordDefenseResult::Perfect);
    def.consume_perfect();
    assert(a::authorize(def.classify(.11,1.,rules),true)==SwordDefenseResult::Block);
    assert(a::authorize(def.classify(.12,-1.,rules),true)==SwordDefenseResult::Miss);
    def.end();assert(a::authorize(def.classify(.13,1.,rules),true)==SwordDefenseResult::Miss);
    assert(a::limited_offset({std::numeric_limits<double>::infinity(),0,0},22).length()==0.);
    // Synthetic virtual segments: steering toward closest predicted station
    // can shorten the predicted gap without authorizing an actual contact.
    int geometry=0;
    for(int i=0;i<50000;++i){
        contact::V p{v(rng),v(rng),v(rng)},r{v(rng),v(rng),v(rng)},z{v(rng),v(rng),v(rng)},w{v(rng),v(rng),v(rng)};
        const auto old=contact::segments(p,r,z,w);const auto shift=a::limited_offset(old.b-old.a,22.);
        const auto next=contact::segments(p+shift,r+shift,z,w);
        const double g=(old.a-old.b).length(),h=(next.a-next.b).length();
        assert(h<=g+1e-7);
        assert(h<=std::max(0.,g-22.)+1e-7);++geometry;
    }
    const auto legacy=a::pose_tuning(false),responsive=a::pose_tuning(true);
    assert(legacy.shift==22.&&legacy.turn==20.&&legacy.follow==16.);
    assert(responsive.shift==44.&&responsive.turn==58.&&responsive.shoulder<=72.);
    int response=0;
    for(double dt:{1./15.,1./30.,1./60.,1./120.,1./240.}){
        double elapsed=0.,oldTarget=0.,newTarget=0.,oldBlend=0.,newBlend=0.;
        for(int i=0;i<60;++i){
            using combat::animation::smooth_alpha;
            elapsed+=dt;
            oldTarget+=(1.-oldTarget)*smooth_alpha(dt,legacy.follow);
            newTarget=i==0?1.:newTarget+(1.-newTarget)*smooth_alpha(dt,responsive.follow);
            oldBlend+=(1.-oldBlend)*smooth_alpha(dt,legacy.blend);
            newBlend+=(1.-newBlend)*smooth_alpha(dt,responsive.blend);
            const double old=oldTarget*oldBlend*std::min(1.,legacy.raise*elapsed);
            const double improved=newTarget*newBlend*std::min(1.,responsive.raise*elapsed);
            assert(improved>=old-1e-12);
            if(elapsed>=.1)assert(improved>=.97);
            ++response;
        }
    }
    for(int i=0;i<100000;++i){
        contact::V d0{v(rng),v(rng),v(rng)};
        auto x=a::limited_offset(d0,responsive.shift);
        assert(x.length()<=responsive.shift+1e-10);
        assert(x.length()+1e-10>=a::limited_offset(d0,legacy.shift).length());
        ++response;
    }
    std::printf("responsive guard checks=%d\n",response);
    int combo=0;
    for(int side:{-1,0,1})for(int i=0;i<1000;++i){
        const double duration=.70+.95*q(rng);
        const double gap=.05+.20*q(rng);
        assert(!a::combo_continues(100.,duration,1.5,true));
        bool alternate=a::choose_alternate(false,false,side);
        assert(alternate==(side==1));
        for(int j=0;j<5;++j){
            const bool continuing=a::combo_continues(duration+gap,duration,1.5,true);
            assert(continuing);
            const bool next=a::choose_alternate(continuing,!alternate,(j&1));
            assert(next!=alternate);
            alternate=next;++combo;
        }
        assert(!a::combo_continues(std::max(1.5,duration+.30)+.001,duration,1.5,true));
        assert(a::combo_continues(1.5,duration,1.5,false));
        assert(!a::combo_continues(1.501,duration,1.5,false));
        ++combo;
    }
    std::printf("predictive combo checks=%d\n",combo);
    std::printf("adaptive outcomes=%d selection=%d bounded offsets=%d timing=%d virtual gap checks=%d and 6 fixed state checks\n",outcomes,selection,offsets,timing,geometry);
}
