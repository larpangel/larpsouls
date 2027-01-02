#include "larpsouls/sword_defense.hpp"
#include <cassert>
#include <limits>
#include <initializer_list>
using namespace larpsouls::combat;
int main(){
    SwordDefense d;SwordDefenseRules r;
    assert(d.classify(0,1)==SwordDefenseResult::Miss);
    assert(d.begin(1,r)&&!d.begin(1.01,r));
    assert(d.classify(1.1,-1)==SwordDefenseResult::Miss);
    assert(d.classify(1.1,0)==SwordDefenseResult::Miss);
    assert(d.classify(1.1,.5)==SwordDefenseResult::Perfect);
    assert(d.classify(1.219,1)==SwordDefenseResult::Perfect);
    assert(d.classify(1.221,1)==SwordDefenseResult::Block);
    d.consume_perfect();assert(d.classify(1.12,1)==SwordDefenseResult::Block);
    d.end();assert(d.classify(1.13,1)==SwordDefenseResult::Miss);
    assert(!d.begin(1.44,r)&&d.begin(1.46,r));
    assert(d.classify(1.47,1)==SwordDefenseResult::Perfect);
    assert(d.classify(1.70,1)==SwordDefenseResult::Block);
    assert(d.classify(1.4,1)==SwordDefenseResult::Miss);
    assert(d.classify(std::numeric_limits<double>::infinity(),1)==SwordDefenseResult::Miss);
    assert(d.classify(1.7,std::numeric_limits<double>::quiet_NaN())==SwordDefenseResult::Miss);
    d.end();assert(d.classify(2,1)==SwordDefenseResult::Miss);
    assert(r.block_multiplier>0&&r.block_multiplier<1&&r.block_cost>r.start_cost);
    for(int hz:{30,60,120,240}){SwordDefense a; assert(a.begin(0,r));for(int i=0;i<=hz;++i){double t=double(i)/hz; assert(a.classify(t,1)==(t<=r.perfect_seconds?SwordDefenseResult::Perfect:SwordDefenseResult::Block));}}
}
