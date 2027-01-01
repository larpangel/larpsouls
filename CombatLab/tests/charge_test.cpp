#include "larpsouls/charge_input.hpp"
#include <cstdlib>
#include <iostream>
using namespace larpsouls::combat;
static int tests=0;
void check(bool ok,const char* msg){++tests;if(!ok){std::cerr<<"FAIL "<<msg<<'\n';std::exit(1);}}
bool is(const std::optional<Intent>& i,MouseIntent k){return i&&i->kind==k;}
int main(){
    const auto L=MouseButton::Left,R=MouseButton::Right;
    ChargeInput p;
    check(is(p.edge(L,true,0),MouseIntent::NormalAttack),"instant normal press");
    check(!p.edge(L,true,1),"repeated down no second attack");
    check(!p.edge(L,false,2),"normal release no action");
    check(!p.edge(R,true,3),"right press no premature parry");
    check(is(p.edge(R,false,100),MouseIntent::ParryRequested),"right tap parry request");
    check(!p.edge(R,true,200)&&is(p.edge(L,true,200),MouseIntent::ChargeStarted),"simultaneous right-first chord");
    check(p.charging()&&p.charge_permille(500)==250,"progress after both held");
    check(!p.edge(L,true,510),"held press dedup");
    auto cast=p.edge(R,false,550);
    check(is(cast,MouseIntent::SkillReleased)&&cast->held_ms==350&&cast->charge_permille==291,"release minimum casts");
    check(!p.edge(L,false,700),"second release no double cast");
    check(!p.edge(R,true,800)&&is(p.edge(L,true,900),MouseIntent::ChargeStarted),"fresh chord");
    auto early=p.edge(L,false,1249);
    check(is(early,MouseIntent::ChargeCancelled),"early release cancels");
    check(!p.edge(R,false,1250),"early cancellation no parry");
    p.edge(R,true,1300);p.edge(L,true,1400);
    check(p.charge_permille(9000)==1000,"full charge caps and waits");
    auto full=p.edge(L,false,9000);
    check(is(full,MouseIntent::SkillReleased)&&full->charge_permille==1000&&full->held_ms==1200,"overhold no overflow");
    check(!p.edge(R,false,9001),"no parry after full charge");
    check(is(p.edge(L,true,9002),MouseIntent::NormalAttack),"resume normal attack");
    check(!p.edge(R,true,9003)&&!p.charging(),"left-first doesn't double-fire");
    check(!p.edge(L,false,9500)&&!p.edge(R,false,9501),"left-first no parry");
    p.edge(R,true,9600);p.edge(L,true,9601);
    check(is(p.cancel(9700),MouseIntent::ChargeCancelled),"cancel clears active charge");
    check(!p.edge(R,false,9800)&&!p.edge(L,false,9801),"no stale release after interruption");
    check(!p.edge(R,true,9900)&&!p.edge(R,false,10151),"long RMB hold not a tap");
    check(!p.edge(L,true,10000),"backward timestamp rejected");
    check(is(p.edge(L,true,10152),MouseIntent::NormalAttack),"invalid edge did not mutate held state");
    ChargeInput focus;focus.edge(R,true,0);focus.edge(L,true,1);focus.cancel(2);focus.reset_after_flush();
    check(!focus.edge(L,false,3)&&!focus.edge(R,false,3),"post-flush stale releases harmless");
    check(is(focus.edge(L,true,4),MouseIntent::NormalAttack),"fresh focus press unblocked");
    ChargeInput custom({100,200,0,true});
    custom.edge(R,true,0);custom.edge(L,true,1);
    check(is(custom.edge(R,false,201),MouseIntent::ChargeCancelled),"left-only mode disarms on right release");
    check(!custom.edge(L,false,202),"no late cast");
    custom.edge(R,true,210);
    check(is(custom.edge(R,false,1000),MouseIntent::ParryRequested),"custom unlimited tap configuration");
    ChargeInput invalid({0,100,100,false});
    check(!invalid.configured()&&!invalid.edge(L,true,0),"invalid rules fail closed");
    std::cout<<"PASS: "<<tests<<" charge/control edge checks\n";
}
