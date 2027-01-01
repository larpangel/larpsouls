#include "larpsouls/target_and_movement.hpp"
#include <cstdlib>
#include <iostream>
#include <limits>
#include <random>
using namespace larpsouls::combat;
int tests=0;
void check(bool ok,const char* message){++tests;if(!ok){std::cerr<<"FAIL "<<message<<'\n';std::exit(1);}}
int main(){
    const LockRules defaults{};
    std::vector<TargetObservation> candidates{{1,500,0,true,true},{2,120,50,true,true},{3,200,4,false,true},{4,100,0,true,false},{5,100,90,true,true}};
    check(choose_target(defaults,candidates)==1,"centered eligible visible target preferred");
    check(!choose_target(defaults,{{1,1100,0,true,true},{2,200,80,true,true}}),"out of acquisition rejected");
    check(choose_target(defaults,{{3,500,0,true,true},{2,500,0,true,true}})==2,"stable tie-break");
    check(!choose_target(defaults,{{1,-1,0,true,true},{2,100,std::numeric_limits<double>::quiet_NaN(),true,true}}),"invalid observations rejected");
    check(!choose_target(defaults,{{1,500,0,true,true},{1,300,2,true,true}}),"duplicate observations fail closed");
    LockTracker lock;
    check(lock.toggle(candidates)&&lock.target()==1&&lock.visible(),"acquire on Q");
    check(lock.update(16,{{1,1200,160,true,true}})&&lock.target()==1,"retain outside acquire radius/angle while circling");
    check(lock.update(299,{{1,1100,160,false,true}})&&lock.target()==1&&!lock.visible(),"occluded grace no visible target");
    check(lock.update(1,{{1,1100,160,false,true}})&&!lock.target(),"release on exact occlusion boundary");
    check(lock.update(100,candidates)&&!lock.target(),"never automatic reacquire");
    lock.toggle(candidates);
    check(lock.update(16,{{1,1251,0,true,true}})&&!lock.target(),"retention range exceeded");
    lock.toggle(candidates);lock.update(200,{{1,500,0,false,true}});
    check(lock.update(16,{{1,500,0,true,true}})&&lock.visible(),"visibility regained");
    check(lock.update(299,{{1,500,0,false,true}})&&lock.target().has_value(),"grace resets on visibility");
    check(!lock.update(-1,{})&&lock.target().has_value(),"bad tick preserves state");
    check(lock.toggle(candidates)&&!lock.target(),"Q manually unlocks");
    lock.toggle(candidates);
    check(!lock.update(0,{{1,500,0,true,true},{1,600,0,true,true}})&&!lock.target(),"ambiguous duplicate invalidates");
    lock.toggle(candidates);check(lock.update(0,{})&&!lock.target(),"lost actor releases");
    LockTracker invalid({1000,0,1200,.5,100});check(!invalid.toggle(candidates),"invalid lock rules");

    EvadeRules r;
    auto e=request_evade(r,{1,1},true,true,stamina_points(100));
    check(e&&std::abs(std::hypot(e->local_direction.x,e->local_direction.y)-1)<1e-10,"diagonal normalized");
    auto neutral=request_evade(r,{0,0},true,true,stamina_points(14));
    check(neutral&&neutral->local_direction.x==0&&neutral->local_direction.y==-1,"neutral backstep");
    check(!request_evade(r,{1,0},false,true,stamina_points(100)),"airborne denied by default");
    check(!request_evade(r,{1,0},true,false,stamina_points(100)),"busy action denied");
    check(!request_evade(r,{1,0},true,true,stamina_points(13)),"insufficient stamina denied");
    check(!request_evade(r,{std::numeric_limits<double>::infinity(),0},true,true,stamina_points(100)),"invalid direction denied");
    check(e->requested_distance_cm==220&&e->duration_ms==280&&e->cost==stamina_points(14),"intent only configurable values");

    Timeline shared;
    check(neutral&&shared.try_spend_external(neutral->cost)&&shared.stamina()==stamina_points(86),"evade spends shared resource once");
    check(shared.request(Technique{})==RequestResult::Started&&shared.stamina()==stamina_points(68),"same shared attack resource");
    check(!shared.try_spend_external(stamina_points(1))&&!shared.try_spend_external(-1),"active attack cannot spend mobility stamina");
    shared.advance(710);shared.set_regeneration_suspended(true);
    shared.advance(500);check(shared.stamina()==stamina_points(68),"no regen during externally suspended mobility");
    shared.set_regeneration_suspended(false);shared.advance(500);check(shared.stamina()==stamina_points(78),"shared regen resumes");
    check(!shared.try_spend_external(stamina_points(79))&&shared.stamina()==stamina_points(78),"insufficient shared pool no double charge");

    SprintPreference sprint;
    check(sprint.ctrl_edge(true)&&sprint.desired(),"Ctrl toggles on");
    check(!sprint.ctrl_edge(true)&&sprint.desired(),"key auto-repeat not toggle");
    check(sprint.active(true,true,true,true),"moving and allowed sprint");
    check(!sprint.active(false,true,true,true)&&!sprint.active(true,false,true,true)&&
          !sprint.active(true,true,false,true)&&!sprint.active(true,true,true,false),"gates");
    check(!sprint.ctrl_edge(false)&&sprint.ctrl_edge(true)&&!sprint.desired(),"fresh press toggles off");
    sprint.ctrl_edge(false);sprint.ctrl_edge(true);sprint.reset_after_input_flush();
    check(!sprint.desired(),"focus reset");

    std::mt19937 rng(73);
    for(int i=0;i<1000;++i){
        const double x=static_cast<double>(static_cast<int>(rng()%2001)-1000);
        const double y=static_cast<double>(static_cast<int>(rng()%2001)-1000);
        auto movement=request_evade(r,{x,y},true,true,stamina_points(100));
        check(movement&&std::abs(std::hypot(movement->local_direction.x,movement->local_direction.y)-1)<1e-9,"random direction normalized");
        std::shuffle(candidates.begin(),candidates.end(),rng);
        check(choose_target(defaults,candidates)==1,"selection independent of target list ordering");
    }
    std::cout<<"PASS: "<<tests<<" target and movement checks including 1000 randomized geometry/order pairs\n";
}
