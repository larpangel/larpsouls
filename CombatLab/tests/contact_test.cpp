#include "larpsouls/contact_scene.hpp"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <chrono>
using namespace larpsouls::contact;
static int checks=0;
#define REQUIRE(x) do { ++checks; if(!(x)){std::printf("FAIL line %d: %s\n",__LINE__,#x);std::exit(1);} }while(false)
static bool near(double x,double y,double eps=1e-6){return std::abs(x-y)<eps;}
static Rod rod(V a,V b,V travel={},double radius=1){
    return {{a,travel},a,b,radius};
}
static void geometry(){
    auto a=rod({-20,0,0},{-20,60,0},{40,0,0});
    auto b=rod({20,30,-20},{20,30,20},{-40,0,0});
    auto h=sweep(a,b,{1./30});
    REQUIRE(h.status==Status::Impact);
    REQUIRE(near(h.time,.475)&&near(h.alongA,.5)&&near(h.alongB,.5));
    REQUIRE(near(h.closing,2400));
    REQUIRE(sweep(a,b,{1./30,0,.47}).status==Status::Miss);
    REQUIRE(sweep(a,b,{1./30,.49,1}).status==Status::Overlap);
    REQUIRE(sweep(a,b,{.13}).status==Status::Invalid);
    REQUIRE(sweep(a,b,{.02,0,1,.001,1}).status==Status::Unresolved);
    auto swapped=sweep(b,a);
    REQUIRE(near(swapped.time,h.time)&&near(swapped.normal.dot(h.normal),-1));
    auto parallel=rod({-20,1,2.1},{-20,30,2.1},{40,0,0});
    REQUIRE(sweep(a,parallel).status==Status::Miss);
    auto crossing=segments({0,0,0},{1,0,0},{.5,-1e-8,0},{.5,1e-8,0});
    REQUIRE(near(crossing.u,.5)&&near(crossing.v,.5));
    REQUIRE(near(segments({},{},{0,-1,0},{0,1,0}).v,.5));
    Rod spinner=rod({13,0,0},{90,0,0});
    spinner.m.pivot={};spinner.m.turn=1.5707963267948966;
    auto target=rod({60,60,0},{60,60,0});
    auto arc=sweep(spinner,target);
    REQUIRE(arc.status==Status::Impact&&arc.time>.48&&arc.time<.5);
    REQUIRE(near(arc.time,(std::atan(1.)-std::asin(2/std::sqrt(7200.)))/spinner.m.turn,.00002));
    REQUIRE(arc.alongA>.9);
    auto invalid=a;invalid.base.x=std::numeric_limits<double>::quiet_NaN();
    REQUIRE(sweep(invalid,b).status==Status::Invalid);
    Box wall{{{0,30,0},{}},{.5,10,20}};
    auto block=sweep(a,wall);
    REQUIRE(block.status==Status::Impact&&near(block.time,.4625));
    wall.m.travel={-10,0,0};
    REQUIRE(near(sweep(a,wall).time,.37));
    wall.m.turn=.6;
    auto shield=sweep(a,wall);
    REQUIRE(shield.status==Status::Impact&&shield.time<.37);
    wall.m.pivot.z=30;
    REQUIRE(sweep(a,wall).status==Status::Miss);
    // Same world trajectory, different frame boundaries and no endpoint overlap.
    for(int fps=15;fps<=300;++fps){
        double first=-1;
        for(int k=0;k<fps;++k){
            const double dt=1./fps;
            double x=-501+1000*k*dt;
            auto sword=rod({x,0,0},{x,60,0},{1000*dt,0,0});
            auto foe=rod({-x,30,-10},{-x,30,10},{-1000*dt,0,0});
            auto hit=sweep(sword,foe,{dt});
            if(hit.status==Status::Impact){first=(k+hit.time)*dt;break;}
        }
        REQUIRE(near(first,.5));
    }
}

static void timeline(){
    Hit h{};h.status=Status::Impact;h.closing=600;h.alongA=h.alongB=.5;
    Candidate steel{.010,Kind::Steel,11,22,2,h,1};
    Candidate body{.012,Kind::Body,11,0,2,h,1};
    Candidate counter{.013,Kind::Body,22,0,1,h,1};
    Candidate launch{.011,Kind::Launch,11,0,0,{},0};
    Candidate stone{.009,Kind::Wall,11,0,8,h,0};
    std::vector<Action> pair={{1,11},{2,22}};
    std::vector<Guard> guards;
    std::array<int,4> order{0,1,2,3};
    std::array<Candidate,4> cases{steel,body,counter,launch};
    do{
        auto actions=pair;
        std::vector<Candidate> events;
        for(auto k:order)events.push_back(cases[k]);
        auto result=resolve(events,actions,guards);
        REQUIRE(result.size()==1&&result.front().result==Result::Rebound);
        REQUIRE(actions[0].stopped&&actions[1].stopped&&!actions[0].launched);
    }while(std::next_permutation(order.begin(),order.end()));
    auto actions=pair;
    auto out=resolve({steel,stone,body,counter},actions,guards);
    REQUIRE(out.size()==2&&out[0].event.kind==Kind::Wall&&out[1].result==Result::Cut);
    actions=pair;launch.at=.005;
    out=resolve({launch,steel,launch,body},actions,guards);
    REQUIRE(out.size()==2&&actions[0].launched);
    actions=pair;body.at=.009;
    out=resolve({steel,body},actions,guards);
    REQUIRE(out.size()==1&&out[0].result==Result::Cut);
    actions=pair;body.at=.00999;
    out=resolve({steel,body},actions,guards);
    REQUIRE(out.size()==1&&out[0].result==Result::Rebound);
    actions=pair;steel.hit.alongA=.1;steel.hit.alongB=.95;
    out=resolve({steel,counter},actions,guards);
    REQUIRE(out.size()==1&&!actions[0].stopped&&actions[1].stopped);
    actions=pair;steel.hit=h;steel.hit.sliding=1600;
    REQUIRE(resolve({steel},actions,guards).front().result==Result::Glance);
    actions=pair;actions[0].braced=actions[1].braced=true;
    steel.hit=h;steel.hit.closing=100;
    REQUIRE(resolve({steel},actions,guards).front().result==Result::Bind);
    actions=pair;steel.hit=h;steel.hit.status=Status::Overlap;
    REQUIRE(resolve({steel},actions,guards).empty());
    actions=pair;steel.hit=h;steel.hit.closing=0;
    REQUIRE(resolve({steel},actions,guards).empty());
    actions=pair;steel.hit=h;guards.resize(1);guards[0].owner=2;
    REQUIRE(guards[0].state.begin(0));
    out=resolve({steel,body},actions,guards);
    REQUIRE(out.size()==1&&out[0].result==Result::Perfect&&out[0].damage==0);
    actions=pair;steel.at=.020;
    out=resolve({steel},actions,guards);
    REQUIRE(out.size()==1&&out[0].result==Result::Block&&near(out[0].damage,.35));
    guards[0].state.end();REQUIRE(guards[0].state.begin(1));
    actions=pair;steel.at=1.221;
    REQUIRE(resolve({steel},actions,guards).front().result==Result::Block);
    actions=pair;steel.facing=-1;
    REQUIRE(resolve({steel},actions,guards).front().result==Result::Rebound);
    auto v=redirect({-10,10,0},{1,0,0},.4,.2);
    REQUIRE(near(v.x,4)&&near(v.y,8));
    for(int fps:{30,60,120,240}){
        Mount m;m.strike({0,1,0},1);
        for(int i=0;i<fps;++i){m.advance(1./fps);REQUIRE(m.offset.length()<=1.000001);}
        REQUIRE(m.offset.length()<.00001);
    }
}

static void cuts(){
    // Blade runs from y=0 to 60. Translate at constant world velocity.
    auto slice=[](double y,double speed,int fps,double drift=0.,Tuning tuning=Tuning{}){
        std::vector<Guard> guards;
        std::vector<Action> state={{1,11}};
        for(int i=0;i<fps;++i){
            double time=double(i)/fps;
            double x=-30.5+(speed+drift)*time;
            Rod blade=rod({x,0,0},{x,60,0},{(speed+drift)/fps,0,0});
            Rod torso=rod({time*drift,y,-10},{time*drift,y,10},{drift/fps,0,0},12);
            auto f=simulate(time,1./fps,{{11,blade}},{{2,torso}},{},state,guards,tuning);
            REQUIRE(f.complete);
            if(f.decisions.empty())continue;
            REQUIRE(f.decisions.size()==1&&state.front().stopped);
            auto again=simulate(time,1./fps,{{11,blade}},{{2,torso}},{},state,guards,tuning);
            REQUIRE(again.decisions.empty());
            return f.decisions.front();
        }
        return Decision{};
    };
    auto full=slice(30,800,30),partial=slice(60,800,30),graze=slice(72.9,800,30);
    REQUIRE(full.result==Result::Cut&&near(full.damage,1));
    REQUIRE(near(full.event.edge.cm,2*std::sqrt(87.),.001));
    REQUIRE(partial.damage>.5&&partial.damage<.65);
    REQUIRE(graze.damage>=.10&&graze.damage<.12);
    REQUIRE(slice(73.5,800,30).result==Result::Rest);
    REQUIRE(slice(30,200,30).damage<partial.damage);
    REQUIRE(slice(30,800,30,450).damage==full.damage);
    REQUIRE(slice(30,800,30,-450).damage==full.damage);
    for(int fps:{15,30,60,120,240}){
        REQUIRE(near(slice(72.9,800,fps).damage,graze.damage,1e-5));
        REQUIRE(near(slice(60,800,fps).damage,partial.damage,1e-5));
        REQUIRE(near(slice(30,800,fps).damage,full.damage,1e-5));
    }
    // Parallel contact can select the tip as the closest feature despite
    // substantial edge contact. Reversing endpoint order must not change it.
    Rod parallel=rod({-20,60,0},{-20,0,0},{30,0,0});
    Rod torso=rod({0,60,0},{0,36,0},{},12);
    auto h=sweep(parallel,torso,{1./30});
    auto span=engagement(parallel,torso,h);
    REQUIRE(h.status==Status::Impact&&span.cm>=24);
    std::swap(parallel.base,parallel.tip);
    auto reverse=sweep(parallel,torso,{1./30});
    REQUIRE(near(engagement(parallel,torso,reverse).cm,span.cm,.001));
    REQUIRE(near(cutMultiplier(reverse,engagement(parallel,torso,reverse)),1));
    auto slow=h;slow.closing=11;
    REQUIRE(cutMultiplier(slow,span)==0);
    slow=h;slow.status=Status::Overlap;
    REQUIRE(cutMultiplier(slow,span)==0);
    Tuning custom;custom.chip=.25;
    REQUIRE(slice(72.9,800,30,0,custom).damage>=.25);
    std::printf("damage: graze %.3f partial %.3f full %.3f\n",graze.damage,partial.damage,full.damage);
}

static void arena(){
    cuts();
    const Rod attacker=rod({-20,0,0},{-20,60,0},{40,0,0});
    const Rod defender=rod({20,30,-20},{20,30,20},{-40,0,0});
    std::vector<Weapon> swords={{11,attacker,0,1,.65},{22,defender}};
    std::vector<Action> original={{1,11},{2,22}};
    const std::vector<Body> bodies={{2,rod({18,25,0},{18,30,0},{},4),{-1,0,0}}};
    std::vector<Guard> guards;
    auto actions=original;
    auto f=simulate(0,1./30,swords,bodies,{},actions,guards);
    REQUIRE(f.complete&&f.decisions.size()==1&&f.decisions[0].result==Result::Rebound);
    REQUIRE(!actions[0].launched);
    auto reverse=swords;std::reverse(reverse.begin(),reverse.end());actions=original;
    f=simulate(0,1./30,reverse,bodies,{},actions,guards);
    REQUIRE(f.decisions.size()==1&&f.decisions[0].result==Result::Rebound);
    actions=original;
    const Obstacle wall{9,{{{-8,30,0},{}},{.5,12,40}},false};
    f=simulate(0,1./30,{swords[0]},bodies,{wall},actions,guards);
    REQUIRE(f.decisions.size()==1&&f.decisions[0].event.kind==Kind::Wall);
    REQUIRE(!actions[0].launched);
    auto embedded=wall;embedded.shape.m.pivot.x=-20;
    auto fresh=original;
    auto unsafe=simulate(0,1./30,{swords[0]},bodies,{embedded},fresh,guards);
    REQUIRE(!unsafe.complete&&unsafe.overlaps==1&&unsafe.decisions.empty());
    REQUIRE(!fresh[0].stopped&&!fresh[0].launched);
    Weapon slow=swords[0];slow.shape.m.travel.x=.2;
    embedded.shape.m.pivot.x=-18.4;
    auto soft=simulate(0,1./30,{slow},bodies,{embedded},fresh,guards);
    REQUIRE(soft.complete&&soft.decisions.size()==1&&soft.decisions.front().result==Result::Arrest);
    REQUIRE(fresh[0].stopped&&!fresh[0].launched);
    auto target=constrain(attacker,f.decisions.front(),false,.01,{},50);
    REQUIRE(target.constrained&&!target.disengage&&target.tip.x<-1.49);
    REQUIRE(near((target.tip-target.base).length(),60));
    REQUIRE(constrain(attacker,f.decisions.front(),false,.01,{},1).disengage);
    actions=original;
    f=simulate(0,1./30,{swords[0]},bodies,{},actions,guards);
    REQUIRE(actions[0].launched&&f.decisions.size()==2&&f.decisions[1].result==Result::Cut);
    actions=original;actions[1].attacking=false;
    guards.resize(1);guards[0].owner=2;REQUIRE(guards[0].state.begin(0));
    swords[1].forward={-1,0,0};
    // Grip pivots include an offset. Align defender with incoming grip.
    swords[1].forward=V{-2,-30,20}.unit();
    f=simulate(.20,1./30,swords,bodies,{},actions,guards);
    REQUIRE(f.decisions.size()==1&&f.decisions[0].result==Result::Perfect);
    REQUIRE(!actions[0].launched);
    actions=original;actions[1].attacking=false;
    f=simulate(.3,1./30,swords,bodies,{},actions,guards);
    REQUIRE(f.decisions.size()==1&&f.decisions[0].result==Result::Block);
    actions=original;
    f=simulate(.4,.20,swords,bodies,{},actions,guards);
    REQUIRE(!f.complete&&!actions[0].stopped);
    auto shield=wall;shield.shield=true;shield.owner=2;
    actions=original;guards.clear();
    f=simulate(0,1./30,{swords[0]},bodies,{shield},actions,guards);
    REQUIRE(f.decisions.size()==1&&f.decisions[0].event.kind==Kind::Shield);
}

static void stress(){
    std::mt19937 gen(572901);
    auto random=[&](){return double(gen())/double(gen.max())*2-1;};
    auto vec=[&](){return V{random(),random(),random()};};
    auto sample=[&](){
        V p=vec()*42,axis=vec().unit();
        Rod r=rod(p+axis*10,p+axis*90,vec()*40,1.15);
        r.m.pivot=p;r.m.axis=vec().unit();r.m.turn=random()*2.05;
        return r;
    };
    int actual=0,confirmed=0,uncertain=0,probes=0;
    for(int test=0;test<4000;++test){
        auto a=sample(),b=sample();
        auto h=sweep(a,b);
        probes+=h.probes;
        REQUIRE(h.status!=Status::Invalid);
        if(h.status==Status::Unresolved)++uncertain;
        if(h.status==Status::Impact||h.status==Status::Overlap){
            ++actual;
            auto p=nearest(a,b,h.time);
            REQUIRE((p.a-p.b).length()<=a.radius+b.radius+.001001);
        }
        // Dense witness search checks advancement, not independent closest-point math.
        for(int i=0;i<=2048;++i){
            double t=i/2048.;
            auto p=nearest(a,b,t);
            if((p.a-p.b).length()>a.radius+b.radius)continue;
            ++confirmed;
            REQUIRE(h.status!=Status::Miss);
            if(h.status!=Status::Unresolved)REQUIRE(h.time<=t+1e-7);
            break;
        }
    }
    std::printf("4000 seeded pairs: contacts=%d witnesses=%d unresolved=%d probes=%d\n",
                actual,confirmed,uncertain,probes);
    REQUIRE(confirmed>50&&uncertain==0);

    // Wall-clock context only. No pass/fail threshold or reference search here.
    gen.seed(572901);
    std::vector<std::pair<Rod,Rod>> batch;
    for(int i=0;i<4000;++i){
        Rod a=sample(),b=sample();
        batch.emplace_back(a,b);
    }
    int total=0;
    const auto start=std::chrono::steady_clock::now();
    for(int run=0;run<50;++run)
        for(const auto& p:batch)total+=sweep(p.first,p.second).probes;
    const auto duration=std::chrono::steady_clock::now()-start;
    std::printf("200000 rod queries: %.3f us/pair (solver only)\n",
                std::chrono::duration<double,std::micro>(duration).count()/200000.);
    REQUIRE(total==50*probes);
}

int main(){
    geometry();timeline();arena();stress();
    std::printf("PASS %d checks\n",checks);
}
