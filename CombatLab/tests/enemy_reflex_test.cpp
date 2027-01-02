#include "larpsouls/enemy_reflex.hpp"
#include <cstdio>
#include <cstdlib>
using namespace larpsouls::contact;
using larpsouls::enemy::Reflex;
static int checks=0;
#define CHECK(e) do { ++checks; if(!(e)){std::printf("FAIL %d\n",__LINE__);std::exit(1);} }while(false)
int main(){
    Reflex g;
    CHECK(!g.step(0,0,true,true,150,1,1)); // no swing, no read
    CHECK(!g.step(0,1,false,true,150,1,1)); // busy
    CHECK(!g.step(0,1,true,false,150,1,1)); // wall
    CHECK(!g.step(0,1,true,true,150,-1,1)); // behind
    CHECK(!g.step(0,1,true,true,150,1,-1)); // aiming away
    CHECK(!g.step(0,1,true,true,280,1,1));
    CHECK(g.step(0,1,true,true,150,1,1));
    CHECK(!g.raised(.05)&&g.raised(.06));
    const Rod player{{{-20,0,0},{40,0,0}},{-20,0,0},{-20,60,0},1.15};
    Rod bot{{{20,30,-20},{-40,0,0}},{20,30,-20},{20,30,20},1.15};
    auto hit=[&](double now){return g.intercept(1,now,.03,0,1,player,bot);};
    CHECK(hit(.12).status==Status::Miss); // arrives before guard
    CHECK(hit(.15).status==Status::Impact);
    CHECK(g.intercept(1,.15,.03,0,.4,player,bot).status==Status::Miss);
    CHECK(g.intercept(2,.15,.03,0,1,player,bot).status==Status::Miss);
    bot.tip.y=bot.base.y=63;
    CHECK(hit(.15).status==Status::Miss);
    CHECK(!g.step(.16,1,false,true,150,1,1));
    CHECK(!g.raised(.17));
    CHECK(!g.step(.18,2,true,true,150,1,1));
    CHECK(g.step(1.1,2,true,true,150,1,1));
    CHECK(!g.step(1.2,2,true,false,150,1,1));
    CHECK(!g.step(2.3,2,true,true,150,1,1)); // no retry
    CHECK(g.step(2.4,3,true,true,150,1,1));
    CHECK(!g.step(3.2,3,true,true,150,1,1));
    for(int fps:{15,30,60,120,240}){
        Reflex r;
        CHECK(r.step(0,1,true,true,150,1,1));
        int count=0;
        for(int i=0;i<fps/3;++i){
            double dt=1./fps,x=-60+400*i*dt;
            Rod a{{{x,0,0},{400*dt,0,0}},{x,0,0},{x,60,0},1.15};
            Rod b{{{-x,30,-20},{-400*dt,0,0}},{-x,30,-20},{-x,30,20},1.15};
            auto h=r.intercept(1,(i+1)*dt,dt,0,1,a,b);
            if(h.status==Status::Impact){
                ++count;
                CHECK(std::abs((i+h.time)*dt-.147125)<1e-6);
            }
        }
        CHECK(count==1);
    }
    std::printf("PASS %d guard checks\n",checks);
}
