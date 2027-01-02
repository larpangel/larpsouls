#include "larpsouls/evade_session.hpp"
#include "larpsouls/charge_input.hpp"
#include <cstdlib>
#include <iostream>
#include <random>
using namespace larpsouls::combat;
int tests=0;
void check(bool b,const char* message){++tests;if(!b){std::cerr<<"FAIL "<<message<<'\n';std::exit(1);}}
int main(){
    Timeline pool;
    EvadeSession evade;
    EvadeRules rules{350,250,350,stamina_points(14)};
    int calls=0;
    auto apply=[&](const EvadeIntent& i){++calls;return i.requested_distance_cm==350&&i.duration_ms==250;};
    auto edge=[&](bool down,Direction2 d={1,1},bool grounded=true,bool ready=true){
        return evade.edge(down,rules,d,grounded,ready,pool,apply);
    };
    check(!evade.busy(0),"idle");
    check(!evade.edge(true,rules,{0,0},true,true,pool,[](const EvadeIntent&){return false;}),"engine rejected motion");
    check(pool.stamina()==stamina_points(100)&&!evade.busy(0),"no cost or cooldown on rejected motion");
    check(!edge(true),"held retry blocked");
    edge(false);
    check(!edge(true,{0,0},false),"airborne denied");edge(false);
    check(!edge(true,{0,0},true,false),"charge or montage busy denied");edge(false);
    check(edge(true),"fresh input starts once");
    check(calls==1&&pool.stamina()==stamina_points(86)&&evade.active(0),"one motion and one shared debit");
    check(!edge(true),"repeat denied");edge(false);
    check(!edge(true),"mid-motion denied");edge(false);
    check(evade.advance(pool,249)&&evade.active(pool.now()),"still active before exact boundary");
    check(evade.advance(pool,1)&&evade.recovering(pool.now()),"exact recovery boundary");
    check(!edge(true),"mid-recovery denied");edge(false);
    check(evade.advance(pool,349)&&evade.busy(pool.now())&&pool.stamina()==stamina_points(86),"no regen until recovery");
    check(evade.advance(pool,1)&&!evade.busy(pool.now()),"ready exactly at 600ms");
    check(edge(true,{0,0}),"fresh neutral dodge accepted");edge(false);
    evade.interrupt();
    check(!evade.active(pool.now())&&evade.busy(pool.now()),"interrupt stops motion but retains lock");
    check(!edge(true),"interruption not a cancel exploit");
    evade.reset_input_after_flush();
    check(!edge(true),"flush cannot circumvent cooldown");edge(false);
    check(evade.advance(pool,600)&&!evade.busy(pool.now()),"interruption expires normally");
    check(pool.request(Technique{})==RequestResult::Started,"attack can start after recovery");
    check(!edge(true),"attack state denies dodge");edge(false);

    Timeline poor(Rules{stamina_points(13),0,300}); EvadeSession noMoney;
    check(!noMoney.edge(true,rules,{1,0},true,true,poor,apply)&&poor.stamina()==stamina_points(13),"insufficient stamina");

    // Adjustable dash distance/cost must preserve direction, timing and cooldown.
    for(int cm=100;cm<=700;++cm)for(int cost: {0,14,40}){
        Timeline a; EvadeSession x;
        EvadeRules tuned{double(cm),250,350,stamina_points(cost)};
        check(x.edge(true,tuned,{1,1},true,true,a,[&](const EvadeIntent& i){
            return i.requested_distance_cm==cm&&i.cost==stamina_points(cost)&&
                i.duration_ms==250&&std::abs(std::hypot(i.local_direction.x,i.local_direction.y)-1.)<1e-12;
        }),"adjustable dash captured");
        check(a.stamina()==stamina_points(100-cost),"adjusted cost debited once");
        x.edge(false,tuned,{0,0},true,true,a,apply);
        tuned.distance_cm=700;
        check(!x.edge(true,tuned,{1,0},true,true,a,apply),"changed preference cannot restart active dash");
        check(x.advance(a,250)&&x.recovering(a.now()),"same active duration");
        check(x.advance(a,350)&&!x.busy(a.now()),"same recovery duration");
    }

    // Chunk invariance including crossing cooldown/regen boundaries.
    std::mt19937 rng(12345);
    for(int i=0;i<1000;++i){
        Timeline a,b; EvadeSession x,y;
        auto accepted=[](const EvadeIntent&){return true;};
        const Millis total=600+rng()%1000;
        const Millis step=1+rng()%100;
        check(x.edge(true,rules,{1,0},true,true,a,accepted)&&y.edge(true,rules,{1,0},true,true,b,accepted),"paired starts");
        check(x.advance(a,total),"whole-step update");
        for(Millis elapsed=0;elapsed<total;){const auto d=std::min(step,total-elapsed);y.advance(b,d);elapsed+=d;}
        check(a.now()==b.now()&&a.stamina()==b.stamina()&&x.busy(a.now())==y.busy(b.now()),"frame partition invariance");
    }
    Timeline c; EvadeSession z;
    check(z.edge(true,rules,{1,0},true,true,c,apply),"external regen scenario");
    check(z.advance(c,800,true)&&c.stamina()==stamina_points(86),"external suspension survives dodge");
    check(z.advance(c,100,false)&&c.stamina()==stamina_points(88),"external suspension release");
    std::cout<<"PASS: "<<tests<<" unified evade checks\n";
}
