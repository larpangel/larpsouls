#include "larpsouls/clash_timing.hpp"
#include "larpsouls/blade_sweep.hpp"
#include <cassert>
#include <cstdio>
using larpsouls::combat::clash_open;
namespace blade=larpsouls::combat::blade;
int main()
{
    int checks=0;
    for(int duration_ms=400;duration_ms<=3000;duration_ms+=20)
    for(int phase=1;phase<=80;++phase)
    for(int lead=0;lead<=250;lead+=10)
    {
        const double d=duration_ms/1000.,open=phase/100.,close=open+.15;
        const double s=clash_open(open,d,lead);
        assert(s>=0.&&s<=open);
        assert(std::abs((open-s)*d-std::min(open*d,lead/1000.))<1e-10);
        if(lead==0)assert(s==open);
        if(s<open)
        {
            const double mid=(s+open)*.5;
            assert(blade::clip(s,mid,s,close));
            assert(!blade::clip(s,mid,open,close));
            assert(blade::clip(open,close,open,close));
        }
        ++checks;
    }
    assert(clash_open(.21,1.,140)>.06999&&clash_open(.21,1.,140)<.07001);
    assert(clash_open(.19,1.,140)>.04999&&clash_open(.19,1.,140)<.05001);
    assert(clash_open(.10,1.,250)==0.);
    std::printf("%d timing cases passed\n",checks+3);
}
