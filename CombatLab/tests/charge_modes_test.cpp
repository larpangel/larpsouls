#include "larpsouls/charge_input.hpp"
#include <array>
#include <cstdlib>
#include <iostream>
using namespace larpsouls::combat;
constexpr auto L=MouseButton::Left,R=MouseButton::Right,E=MouseButton::SkillKey;
constexpr auto Normal=MouseIntent::NormalAttack,Parry=MouseIntent::ParryRequested,Start=MouseIntent::ChargeStarted,
               Cast=MouseIntent::SkillReleased,Cancel=MouseIntent::ChargeCancelled;
static unsigned tests=0;
void check(bool ok,const char* msg){++tests;if(!ok){std::cerr<<"FAIL "<<msg<<'\n';std::exit(1);}}
bool is(const std::optional<Intent>& a,MouseIntent b){return a&&a->kind==b;}
int main(){
    ChargeInput dedicated({},ChargeMode::DedicatedKey);
    check(is(dedicated.edge(L,true,0),Normal),"E mode immediate LMB");
    check(!dedicated.edge(L,true,1)&&!dedicated.edge(L,false,2),"repeat/release no action");
    check(!dedicated.edge(R,true,3)&&is(dedicated.edge(R,false,100),Parry),"RMB tap preview");
    check(is(dedicated.edge(E,true,200),Start),"E press cue");
    check(!dedicated.advance(1000)&&dedicated.charging(),"hold never autofires");
    check(dedicated.charge_permille(1000)==666,"E progress");
    check(!dedicated.edge(L,true,1001)&&!dedicated.edge(R,true,1002),"other keys do not fire");
    check(!dedicated.edge(R,false,1003),"RMB release does not cast");
    auto i=dedicated.edge(E,false,1400);
    check(is(i,Cast)&&i->held_ms==1200&&i->charge_permille==1000,"E full cast on release");
    check(!dedicated.edge(L,false,1401),"held alternate releases harmless");
    check(is(dedicated.edge(E,true,2000),Start)&&is(dedicated.edge(E,false,2349),Cancel),"E early cancels");
    check(is(dedicated.edge(L,true,2350),Normal)&&!dedicated.edge(E,true,2351),"LMB first no E conversion");
    check(!dedicated.edge(L,false,2352)&&!dedicated.edge(E,false,2353),"suppressed gesture releases");
    check(!dedicated.edge(R,true,2354)&&is(dedicated.edge(L,true,2355),Normal),"LMB instant even RMB held");
    check(!dedicated.edge(R,false,2356)&&!dedicated.edge(L,false,2357),"no parry double after attack");

    // Exercise every duration around tap, cue, minimum and full boundaries,
    // from many tick cadences including a frame crossing the cue entirely.
    for(Millis held=0;held<=1450;++held)for(Millis tick:{1,7,16,33,67,150,400,2000}){
        ChargeInput h({},ChargeMode::HoldLeft);
        check(!h.edge(L,true,0),"hold mode left down pending");
        int cue=0;
        for(Millis now=tick;now<held;now+=tick){
            auto a=h.advance(now);
            if(a){check(is(a,Start),"only cue emitted while held");++cue;}
        }
        check(cue<=1,"no duplicate cue");
        auto release=h.edge(L,false,held);
        check(is(release,held<140?Normal:held<350?Cancel:Cast),"all hold duration boundaries");
        if(held>=350)check(release->charge_permille==std::min<Millis>(held,1200)*1000/1200,"full fraction from initial press");
        check(!h.edge(L,false,held)&&!h.advance(held+1),"stale release / no auto-fire");
        check(!h.charging(),"charge cleared");
    }
    ChargeInput hold({},ChargeMode::HoldLeft);
    check(!hold.edge(L,true,100)&&!hold.advance(239),"no early cue");
    i=hold.advance(240);
    check(is(i,Start)&&i->held_ms==140&&hold.charge_permille(240)==116,"cue at exact threshold");
    check(is(hold.edge(L,false,449),Cancel),"349ms cancels");
    check(!hold.edge(L,true,450)&&is(hold.advance(590),Start),"fresh cue");
    check(is(hold.edge(L,false,800),Cast),"350ms releases");
    check(!hold.edge(E,true,900)&&!hold.edge(E,false,901),"E ignored in hold mode");
    check(!hold.edge(L,true,1000)&&!hold.edge(R,true,1010),"RMB during pending tap does not steal LMB");
    check(is(hold.advance(1200),Start)&&!hold.edge(R,false,1201)&&is(hold.edge(L,false,1202),Cancel),"LMB priority without parry double");
    check(!hold.edge(R,true,1300)&&is(hold.edge(R,false,1400),Parry),"RMB standalone preview");
    check(!hold.edge(L,true,1500,false)&&is(hold.advance(1700,true),Start)&&is(hold.edge(L,false,1900,true),Cancel),"recovery hold starts fresh");
    check(!hold.edge(L,true,1901)&&is(hold.edge(L,false,1902),Normal),"fresh after recovery");
    check(!hold.edge(L,true,2000)&&is(hold.advance(2140),Start),"charge before interruption");
    check(is(hold.advance(2200,false),Cancel)&&!hold.edge(L,false,2400,true),"eligibility loss cancels");
    check(!hold.edge(L,true,2500)&&!hold.cancel(2550)&&!hold.edge(L,false,2551),"pending tap canceled no normal");

    for(Millis busy:{1,50,140,350,1200,5000}){
        ChargeInput retry({},ChargeMode::HoldLeft);
        check(!retry.edge(R,true,0),"guard down");
        check(!retry.edge(L,true,1,false),"LMB while recovering from guard");
        check(!retry.poll_left(true,busy,false),"wait without cue");
        check(!retry.edge(R,false,busy),"no extra parry");
        auto ready=retry.poll_left(true,busy+1,true);
        check(is(ready,Start)&&ready->held_ms==0,"first eligible tick starts at zero");
        check(!retry.poll_left(true,busy+2,true),"no second cue");
        check(is(retry.edge(L,false,busy+351,true),Cast),"release after fresh minimum");
        check(!retry.poll_left(false,busy+352,true),"no repeat after release");
    }
    ChargeInput retry({},ChargeMode::HoldLeft);
    check(!retry.edge(L,true,0,false)&&!retry.edge(L,false,100,false)&&
          !retry.poll_left(false,500,true),"release before ready drops request");
    check(!retry.edge(L,true,600,false)&&!retry.edge(L,false,900,true)&&
          !retry.poll_left(false,900,true),"release on first ready frame stays silent");
    check(!retry.poll_left(true,1000,false)&&is(retry.poll_left(true,1500,true),Start),
          "missing press recovered from hardware state");
    check(is(retry.poll_left(true,1700,false),Cancel)&&is(retry.poll_left(true,1800,true),Start),
          "interrupted hold retries");
    check(is(retry.poll_left(false,2300,true),Cancel),"missing release cannot cast");
    check(!retry.edge(L,true,2400)&&!retry.pause_for_action(2410)&&
          is(retry.poll_left(true,2800,true),Start),"evade preserves held intent");
    check(is(retry.cancel(2900),Cancel)&&!retry.poll_left(true,3500,true)&&
          !retry.edge(L,false,3600),"explicit cancel still requires release");
    check(!retry.edge(R,true,4000)&&!retry.edge(L,true,4010)&&
          is(retry.advance(4150),Start)&&is(retry.edge(L,false,4400),Cast)&&
          !retry.edge(L,true,4401,false)&&is(retry.advance(5350),Start),
          "continued RMB cannot lock next LMB hold");
    ChargeInput modes({},ChargeMode::DedicatedKey);
    check(is(modes.edge(E,true,0),Start),"start mode switch test");
    check(is(modes.set_mode(ChargeMode::HoldLeft,200),Cancel),"mode change cancels visible charge");
    check(!modes.edge(L,true,201)&&!modes.edge(E,false,202)&&!modes.edge(L,false,203),"old held keys rearm");
    check(!modes.edge(L,true,300),"pending hold");
    check(!modes.set_mode(ChargeMode::LegacyChord,320)&&!modes.edge(L,false,321),"switch pending tap no attack");
    check(!modes.edge(R,true,330)&&is(modes.edge(L,true,331),Start),"legacy chord stable");
    check(is(modes.cancel(700),Cancel),"explicit Enhanced Input cancellation not cast");
    modes.reset_after_flush();
    check(!modes.edge(L,false,701)&&!modes.edge(R,false,702),"menu stale release ignored");
    check(is(modes.edge(L,true,703),Normal),"fresh legacy normal");
    check(!modes.edge(L,true,704),"repeat held");
    check(!modes.edge(L,false,705),"release normal");
    check(!modes.set_mode(ChargeMode::HoldLeft,704)&&modes.mode()==ChargeMode::LegacyChord,"backward mode switch rejected");
    // Fast, normal and slow configurable rules preserve tap classification and
    // cannot be changed during a charge, including on a low-FPS release.
    for(const auto rule:{ChargeRules{160,300,250,false,140},ChargeRules{250,750,250,false,140},ChargeRules{600,1600,250,false,140}}){
        for(const auto mode:{ChargeMode::HoldLeft,ChargeMode::DedicatedKey,ChargeMode::LegacyChord}){
            ChargeInput r({},mode);check(r.set_rules(rule,0),"neutral timing change");
            auto begin=[&](Millis t){if(mode==ChargeMode::DedicatedKey)r.edge(E,true,t);else if(mode==ChargeMode::LegacyChord){r.edge(R,true,t);r.edge(L,true,t);}else r.edge(L,true,t);};
            auto end=[&](Millis t){auto a=r.edge(mode==ChargeMode::DedicatedKey?E:L,false,t);if(mode==ChargeMode::LegacyChord)r.edge(R,false,t);return a;};
            begin(10);check(!r.set_rules({},11),"timing frozen while held");
            check(is(end(10+rule.minimum_ms-1),Cancel),"custom minimum early cancel");
            begin(2000);check(is(end(2000+rule.minimum_ms),Cast),"custom minimum accepted");
            begin(4000);auto full=end(4000+rule.full_ms);
            check(is(full,Cast)&&full->charge_permille==1000,"custom full charge");
            check(!r.set_rules(ChargeRules{700,200,250,false,140},6000),"invalid timing rejected");
        }
    }
    ChargeInput bad({100,200,0,false,140},ChargeMode::HoldLeft);
    check(!bad.configured(),"hold threshold >= min invalid");
    check(!bad.edge(L,true,0),"invalid fail closed");

    // Integrate accepted intents with the same portable Timeline used by UE;
    // verify only a release may incur cost and cancel/early release never pay.
    for(auto mode:{ChargeMode::DedicatedKey,ChargeMode::HoldLeft,ChargeMode::LegacyChord}){
        ChargeInput router({},mode);Timeline clock;
        Technique spec{280,100,330,stamina_points(18),100};
        auto consume=[&](std::optional<Intent> intent){
            if(is(intent,Cast))check(clock.request(spec)==RequestResult::Started,"skill only enters existing timeline");
        };
        auto begin=[&](Millis t){
            if(mode==ChargeMode::DedicatedKey)consume(router.edge(E,true,t));
            else if(mode==ChargeMode::LegacyChord){consume(router.edge(R,true,t));consume(router.edge(L,true,t));}
            else consume(router.edge(L,true,t));
        };
        auto end=[&](Millis t){
            consume(router.edge(mode==ChargeMode::DedicatedKey?E:L,false,t));
            if(mode==ChargeMode::LegacyChord)consume(router.edge(R,false,t));
        };
        begin(0);consume(router.advance(140));end(349);
        check(clock.stamina()==stamina_points(100),"early release no cost");
        begin(400);consume(router.advance(540));consume(router.advance(800));end(800);
        check(clock.stamina()==stamina_points(82),"accepted release spends once");
        check(clock.phase()==Phase::Windup,"skill windup unchanged");
        check(!router.edge(mode==ChargeMode::DedicatedKey?E:L,false,801),"no duplicate release");
    }
    std::cout<<"PASS: "<<tests<<" selectable charge mode checks\n";
}
