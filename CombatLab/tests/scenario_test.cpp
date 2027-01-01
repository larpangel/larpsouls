#include "larpsouls/technique.hpp"
#include "larpsouls/charge_input.hpp"
#include "larpsouls/evade_session.hpp"
#include <cstdlib>
#include <iostream>
using namespace larpsouls::combat;

int checks=0;
void check(bool ok,const char* note){
    ++checks;if(!ok){std::cerr<<"FAIL "<<note<<'\n';std::exit(1);}
}
// Test harness exercises contract shared by the uncompiled Unreal bridge.
// It deliberately doesn't simulate geometry, animation, AI or actual HP damage.
struct Scenario {
    Timeline clock;
    ChargeInput input;
    LockTracker lock;
    SprintPreference sprint;
    Technique technique;
    EvadeSession evade;
    int normal_requests=0,parry_requests=0,skill_starts=0,charge_cancellations=0;
    void mouse(MouseButton b,bool pressed) {
        auto event=input.edge(b,pressed,clock.now());
        if(evade.busy(clock.now())){input.cancel(clock.now());return;}
        if(!event)return;
        switch(event->kind){
          case MouseIntent::NormalAttack: if(clock.phase()==Phase::Ready)++normal_requests;break;
          case MouseIntent::ParryRequested: if(clock.phase()==Phase::Ready)++parry_requests;break;
          case MouseIntent::ChargeStarted: if(clock.phase()!=Phase::Ready){input.cancel(clock.now());++charge_cancellations;}break;
          case MouseIntent::SkillReleased:
            if(clock.phase()==Phase::Ready&&clock.request(technique)==RequestResult::Started)++skill_starts;
            else ++charge_cancellations;
            break;
          case MouseIntent::ChargeCancelled:++charge_cancellations;break;
        }
    }
    void step(Millis n){check(evade.advance(clock,n),"time step");}
    void interrupt(){input.cancel(clock.now());clock.cancel();evade.interrupt();lock.clear();sprint.reset_after_input_flush();}
};
int main(){
    const auto L=MouseButton::Left,R=MouseButton::Right;
    Scenario s;
    std::vector<TargetObservation> opponents{{7,450,5,true,true},{8,150,50,true,true}};
    check(s.lock.toggle(opponents)&&s.lock.target()==7,"lock on centered target");
    s.sprint.ctrl_edge(true);
    check(s.sprint.active(true,true,true,true),"sprint starts");
    s.mouse(R,true);s.mouse(L,true);
    s.step(349);check(s.input.charging()&&s.clock.stamina()==stamina_points(100),"charge no stamina spent");
    s.mouse(R,false);s.mouse(L,false);
    check(s.skill_starts==0&&s.parry_requests==0&&s.charge_cancellations==1,"early chord only cancels");
    s.mouse(R,true);s.mouse(L,true);s.step(1200);
    s.mouse(L,false);s.mouse(R,false);
    check(s.skill_starts==1&&s.parry_requests==0&&s.clock.stamina()==stamina_points(82),"charged release spends once");
    check(!s.sprint.active(true,true,s.clock.phase()==Phase::Ready,true),"sprint gated during technique");
    check(!request_evade({}, {1,0},true,s.clock.phase()==Phase::Ready,s.clock.stamina()),"evade unavailable during technique");
    check(!s.clock.accept_hit(7),"no windup hit");
    s.step(280);
    check(s.lock.visible()&&s.clock.accept_hit(7)&&!s.clock.accept_hit(7),"active target hit accepted once");
    s.lock.update(1,{{7,450,5,false,true}});
    check(!s.lock.visible(),"observation loses visibility immediately; adapter must reject through-wall hit");
    s.step(430);check(s.clock.phase()==Phase::Ready,"recovery complete");
    s.mouse(R,true);
    check(s.evade.edge(true,{}, {1,1},true,true,s.clock,[](const EvadeIntent&){return true;})&&s.clock.stamina()==stamina_points(68),"evade and skill share stamina");
    s.input.cancel(s.clock.now()); // accepted evade disarms an armed tap
    s.mouse(R,false);
    s.mouse(R,true);s.mouse(R,false);
    check(s.parry_requests==0,"parry suppressed during evade");
    s.step(460);check(!s.evade.busy(s.clock.now()),"evade recovery expires");
    s.mouse(R,true);s.step(100);s.mouse(R,false);
    check(s.parry_requests==1&&s.skill_starts==1,"right-only tap independent");
    s.mouse(L,true);s.mouse(L,false);check(s.normal_requests==1,"normal attack remains separate");
    s.mouse(R,true);s.mouse(L,true);s.step(500);s.interrupt();
    s.mouse(R,false);s.mouse(L,false);
    check(s.skill_starts==1&&s.parry_requests==1&&!s.input.charging()&&!s.lock.target()&&!s.sprint.desired(),"interrupt clears intent, lock and sprint");
    std::cout<<"PASS: "<<checks<<" combined scenario checks\n";
}
