#include "larpsouls/health_regen.hpp"
#include <cassert>
#include <cmath>
#include <cstdio>
using larpsouls::regen::Clock;
static bool near(double a,double b){return std::abs(a-b)<1.e-6;}
static double tick(Clock& c,double now,double hp,double mx,double rate=.25,double delay=4.,bool whole=false){
    const double next=c.propose(now,hp,mx,rate,delay,whole);c.applied(hp,next,mx);return next;
}
int main(){
    Clock c;assert(tick(c,0,3,5)==3);assert(tick(c,3.99,3,5)==3);assert(near(tick(c,4.5,3,5),3.125));
    c.note(5);assert(tick(c,8.999,3,5)==3);assert(near(tick(c,9.5,3,5),3.125));
    assert(tick(c,10,0,5)==0);assert(tick(c,20,0,5)==0);assert(tick(c,20.1,3,5)==3);
    Clock d;double hp=2;tick(d,0,hp,5,.25,0,true);
    for(int i=1;i<=80;++i)hp=tick(d,i*.1,hp,5,.25,0,true);
    assert(hp==4);d.note(8);assert(tick(d,10,3,5,.25,4,true)==3);
    Clock e;hp=4;tick(e,0,hp,5,2,0);
    assert(tick(e,1,hp,5,0,0)==hp);assert(near(tick(e,1.1,hp,5,2,0),4.2));
    assert(tick(e,2,hp,5,2,0)==5);
    Clock f;float actual=2.f;tick(f,0,actual,5,.25,0);
    for(int i=1;i<=600;++i){
        double before=actual;
        const double target=f.propose(i/60.,actual,5,.25,0,false);
        actual=static_cast<float>(target);f.applied(before,actual,5);
    }
    assert(near(actual,4.5));
    Clock g;hp=3;tick(g,0,hp,5,.25,0);
    g.note(1); // accepted combat contact with unchanged HP
    assert(tick(g,4.99,hp,5,.25,4)==hp);assert(near(tick(g,5.4,hp,5,.25,4),3.1));
    std::puts("HEALTH_REGEN_TEST_PASS");
}
