#include "larpsouls/impact_feedback.hpp"
#include <cassert>
#include <cmath>
#include <iostream>
#include <limits>
using namespace larpsouls::combat::impact;
static bool zero(Offset x){return x.right_cm==0&&x.up_cm==0&&x.roll_deg==0;}
int main(){
    assert(zero(sample(0.,.13,.65,false)));
    assert(zero(sample(.13,.13,.65,false)));
    assert(zero(sample(.06,.13,0.,false)));
    assert(zero(sample(-.01,.13,.65,true)));
    assert(zero(sample(.01,.01,.65,false)));
    assert(zero(sample(.01,.13,std::numeric_limits<double>::quiet_NaN(),false)));
    unsigned checked=0;
    for(double duration:{.06,.13,.25})for(double strength:{.05,.65,1.,2.,10.})
      for(bool skill:{false,true})for(int i=0;i<=1000;++i){
        const double t=duration*i/1000.;
        const auto x=sample(t,duration,strength,skill);
        const double amplitude=std::min(strength,2.)*(skill?1.2:1.);
        assert(std::isfinite(x.right_cm)&&std::abs(x.right_cm)<=1.3*amplitude);
        assert(std::isfinite(x.up_cm)&&std::abs(x.up_cm)<=.8*amplitude);
        assert(std::isfinite(x.roll_deg)&&std::abs(x.roll_deg)<=.7*amplitude);
        ++checked;
      }
    const auto n=sample(.03,.13,.65,false),s=sample(.03,.13,.65,true);
    assert(std::abs(s.roll_deg-1.2*n.roll_deg)<1e-9);
    assert(!zero(n));
    std::cout<<"impact feedback PASS "<<checked<<" samples\n";
}
