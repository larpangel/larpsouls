#include "larpsouls/adaptive_guard.hpp"
#include "larpsouls/animation_timing.hpp"
#include "larpsouls/gameplay_steel.hpp"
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
        if(enabled&&!steel)assert(x==SwordDefenseResult::Miss);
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
    assert(a::authorize(def.classify(.10,1.,rules),false)==SwordDefenseResult::Miss);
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
    assert(responsive.shift==50.&&responsive.turn==60.&&responsive.shoulder<=72.);
    assert(a::wide_pose_tuning().shoulder==110.&&a::wide_pose_tuning().wrist==95.);
    int response=0;
    for(double dt:{1./15.,1./30.,1./60.,1./120.,1./240.}){
        double elapsed=0.,oldTarget=0.,newTarget=0.,oldBlend=0.,newBlend=0.;
        for(int i=0;i<60;++i){
            using combat::animation::smooth_alpha;
            elapsed+=dt;
            oldTarget+=(1.-oldTarget)*smooth_alpha(dt,legacy.follow);
            newTarget+=(1.-newTarget)*smooth_alpha(dt,responsive.follow);
            oldBlend+=(1.-oldBlend)*smooth_alpha(dt,legacy.blend);
            newBlend+=(1.-newBlend)*smooth_alpha(dt,responsive.blend);
            const double old=oldTarget*oldBlend*std::min(1.,legacy.raise*elapsed);
            const double improved=newTarget*newBlend*std::min(1.,responsive.raise*elapsed);
            assert(improved>=old-1e-12);
            if(elapsed>=.15)assert(improved>=.95);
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
    int safety=0;
    for(int i=0;i<100000;++i){
        const double dt=.001+.12*q(rng),dist=150.*q(rng),angle=3.14*q(rng);
        const double slew=a::pose_slew(q(rng),dt,dist,angle);
        assert(slew>=0.&&slew<=1.&&slew*dist<=330.*dt+1e-9&&slew*angle<=9.*dt+1e-9);
        contact::Hit hit;hit.status=(i&1)?contact::Status::Overlap:contact::Status::Impact;
        hit.normal={1,0,0};hit.closing=(i%3==0)?0.:100.*q(rng);
        assert((contact::closingContact(hit).status==contact::Status::Impact)==(hit.closing>0.));
        ++safety;
    }
    // Synthetic game-only parallel proxy cases (no animation data).
    for(int i=0;i<1000;++i){
        const double y=4.0+1.4*q(rng);
        const contact::EdgeBlade A{{{{0,0,0},{0,0,0},{0,0,1},0},{0,0,13},{0,0,90},1.15},{1,0,0},1.};
        const contact::EdgeBlade B{{{{0,8,0},{0,y-8,0},{0,0,1},0},{0,8,13},{0,8,90},1.15},{1,0,0},1.};
        const contact::Query qv{1./60.,0.,1.};
        const auto strict=contact::gameplaySteel(A,B,qv,true,0.);
        const auto assisted=contact::gameplaySteel(A,B,qv,true,2.8);
        assert(strict.hit.status==contact::Status::Miss);
        assert(assisted.assisted&&assisted.hit.status==contact::Status::Impact);
        auto far=B;far.rod.m.travel={0,4,0};
        assert(contact::gameplaySteel(A,far,qv,true,2.8).hit.status==contact::Status::Miss);
        auto resting=B;resting.rod.m.travel={0,0,0};
        assert(contact::gameplaySteel(A,resting,qv,true,2.8).hit.status==contact::Status::Miss);
        ++safety;
    }
    std::printf("target slew, measured overlap and virtual tolerance checks=%d\n",safety);
    int choreography=0;
    assert(!a::latch_same(0,1,0,1)&&a::latch_same(4,1,4,1)&&!a::latch_same(4,1,4,2));
    for(int i=0;i<100000;++i){
        const double eta=.055+.295*q(rng),age=.6*q(rng);
        const double w=a::micro_envelope(age,eta);
        assert(w>=0.&&w<=1.);
        assert(a::micro_envelope(0.,eta)==0.&&a::micro_envelope(eta,eta)>.9999);
        assert(a::micro_envelope(eta+.16,eta)==0.);
        ++choreography;
    }
    std::printf("latched pose and choreography envelope checks=%d\n",choreography);
    int temporal=0;
    for(int i=0;i<100000;++i){
        const double age=.3*q(rng),window=200.*q(rng),phase=q(rng);
        assert(a::history_sample(age,window,phase,.02,.36)==(age>0.&&window>0.&&age<=window/1000.+1e-9&&phase>=.02&&phase<.36));
        assert(!a::history_sample(age,0.,phase,.02,.36));
        assert(a::enemy_clip_base(false)==.60&&a::enemy_clip_base(true)>.60);
        assert(a::deflect_scale(true)==.35&&a::deflect_scale(false)==1.);
        ++temporal;
    }
    std::printf("history timing and soft deflection checks=%d\n",temporal);
    int gates=0;
    for(int age=1;age<=200;++age)for(bool current:{false,true})for(bool committed:{false,true})for(bool spent:{false,true}){
        const bool valid=a::history_sample(age/1000.,200.,.34,.02,.36);
        assert(valid&&a::history_window(current,committed,spent,200.)==(current&&committed&&!spent));
        assert(!a::history_window(current,committed,spent,0.));++gates;
    }
    std::printf("independent history gate cases=%d\n",gates);
    int parries=0;
    for(int i=0;i<100000;++i){
        const double w=.06+.34*q(rng),peak=8.+112.*q(rng),age=w*q(rng);
        const double r=a::parry_radius(age,w,8.,peak,true);
        assert(r>=8.&&r<=peak+1e-12);
        assert(a::parry_radius(age*.5,w,8.,peak,true)>=r-1e-12);
        assert(a::parry_radius(w,w,8.,peak,true)==8.&&a::parry_radius(age,w,8.,peak,false)==8.);
        assert(a::parry_radius(age,w,8.,0.,true)==8.);
        ++parries;
    }
    // Virtual game shape trials: only the deliberately expanded radius can
    // contact this separated moving avatar animation; static pose remains a miss.
    for(int i=0;i<1000;++i){
        const double y=20.+50.*q(rng);
        const contact::Rod A{{{0,0,0},{0,0,0},{0,0,1},0},{0,0,13},{0,0,90},1.15};
        const contact::Rod B{{{0,y+10,0},{0,-10,0},{0,0,1},0},{0,y+10,13},{0,y+10,90},1.15};
        assert(contact::parryVolume(A,B,{1./60.,0.,1.},90.).status==contact::Status::Impact);
        assert(contact::parryVolume(A,B,{1./60.,0.,1.},8.).status==contact::Status::Miss);
        auto still=B;still.m.travel={0,0,0};
        assert(contact::parryVolume(A,still,{1./60.,0.,1.},90.).status==contact::Status::Miss);
        ++parries;
    }
    std::printf("timed virtual parry envelope checks=%d\n",parries);
    int scoring=0;
    for(int i=0;i<100000;++i){
        const double gap=80.*q(rng),error=40.*q(rng),parallel=q(rng);
        const double cross=a::guard_pose_score(gap,error,0.),oblique=a::guard_pose_score(gap,error,parallel);
        assert(cross<=oblique&&oblique-cross<=4.48+1e-10);
        // A large spatial loss must not win because its angle looks prettier.
        assert(a::guard_pose_score(gap+6.,error,0.)>oblique);
        assert(a::guard_pose_score(gap,error+1.,parallel)>=oblique);
        ++scoring;
    }
    std::printf("virtual guard orientation scoring checks=%d\n",scoring);
    int silhouettes=0;
    for(int i=0;i<100000;++i){
        const double gap=80.*q(rng),err=40.*q(rng),dot=q(rng),fit=2.*q(rng)-1.,height=25.*q(rng);
        const double best=a::high_guard_pose_score(gap,err,dot,1.,0.);
        const double score=a::high_guard_pose_score(gap,err,dot,fit,height);
        assert(best<=score&&std::isfinite(score));
        assert(a::high_guard_pose_score(gap,err,dot,fit,height+1.)>=score);
        assert(a::high_guard_pose_score(gap,err,dot,std::min(1.,fit+.1),height)<=score);
        ++silhouettes;
    }
    std::printf("high diagonal virtual silhouette checks=%d\n",silhouettes);
    int swingGates=0;
    for(int i=0;i<100000;++i){
        const double open=.1+.3*q(rng),close=open+.05+.2*q(rng),p=q(rng);
        assert(a::guard_swing_started(p,open,close)==(p>=open&&p<=close));
        assert(!a::guard_swing_started(open-.00001,open,close));
        assert(a::guard_swing_started(open,open,close));
        assert(!a::guard_swing_started(close+.00001,open,close));
        ++swingGates;
    }
    std::printf("actual incoming swing phase gates=%d\n",swingGates);
    int guardPreference=0;
    for(int i=0;i<100000;++i){
        const double left=120.*q(rng)-60.,right=120.*q(rng)-40.;
        // Known animations remain deterministic; a missing forecast never
        // delays A or changes the B pose.
        assert(a::prefer_high_guard(true,false,left,right));
        assert(a::prefer_high_guard(false,true,left,right)==(left<-28.&&right>38.&&left+right>0.));
        assert(a::prefer_high_guard(false,false,left,right)==(left<-16.&&right>24.));
        assert(a::begin_guard_plan(false,true,0.,1.));
        assert(!a::begin_guard_plan(true,true,2.,1.));
        assert(!a::begin_guard_plan(false,false,0.,1.));
        const double assist=q(rng),raise=q(rng),choice=q(rng);
        const double normal=a::guard_visual_weight(assist,raise,choice,false);
        const double high=a::guard_visual_weight(assist,raise,choice,true);
        assert(high>=normal-1e-12&&high<=1.&&normal>=0.);
        assert(a::guard_visual_weight(assist,raise,0.,true)==0.);
        ++guardPreference;
    }
    std::printf("virtual high-guard preference and bounded blending checks=%d\n",guardPreference);
    using Family=a::GuardClipFamily;
    assert(a::guard_clip_family("GS_Attack_A_Fast")==Family::A);
    assert(a::guard_clip_family("GS_Attack_A_Med")==Family::A);
    assert(a::guard_clip_family("GS_Attack_A_Heavy")==Family::A);
    assert(a::guard_clip_family("GS_Attack_B_Fast")==Family::B);
    assert(a::guard_clip_family("GS_Attack_B_Med")==Family::B);
    assert(a::guard_clip_family("GS_Attack_C_Fast")==Family::Unknown);
    assert(a::guard_clip_family("GS_Attack_A")==Family::Unknown);
    assert(a::guard_clip_family("")==Family::Unknown);
    int contactBlend=0;
    for(int i=0;i<100000;++i){
        const double t=.11*q(rng), v=a::guard_contact_visual_blend(t);
        assert(v>=0.&&v<=1.);
        assert(a::guard_contact_visual_blend(t+.001)>=v);
        assert(a::guard_contact_visual_blend(0.)==0.&&a::guard_contact_visual_blend(.055)==1.);
        ++contactBlend;
    }
    std::printf("guard animation family and contact presentation checks=%d\n",contactBlend+8);
    std::printf("adaptive outcomes=%d selection=%d bounded offsets=%d timing=%d virtual gap checks=%d and 6 fixed state checks\n",outcomes,selection,offsets,timing,geometry);
}
