#include "larpsouls/hit_reaction.hpp"
#include <cassert>
#include <cstdio>
using larpsouls::reaction::Recovery;
int main(){
    Recovery r;
    assert(!r.update(1,5,true,true,.5f,180).apply);
    assert(!r.update(1.01,5,true,true,.5f,180).apply); // no actual hit
    auto x=r.update(2,4,true,false,.5f,180);assert(x.apply&&!x.reset&&x.blend==.5f);
    x=r.update(2.12,4,true,false,.5f,180);assert(x.apply&&!x.reset&&x.blend<.3f);
    x=r.update(2.19,4,true,false,.1f,180);assert(x.apply&&!x.reset&&x.blend==0.f);
    x=r.update(2.20,4,true,true,0.f,180);assert(x.apply&&x.reset);
    assert(!r.update(2.21,4,true,true,0.f,180).apply);
    r.update(3,3,true,true,.5f,600);
    assert(!r.update(3.19,3,true,true,.3f,60).reset); // snapshot per actual hit
    assert(r.update(3.61,3,true,true,.1f,60).reset);
    r.update(4,2,true,true,.5f,180);
    assert(!r.update(4.1,0,true,true,.5f,180).apply); // death veto
    Recovery t;t.update(1,5,false,true,0,180);assert(!t.update(2,4,false,false,1,180).apply); // full ragdoll veto
    assert(!t.update(3,4,true,true,.5,180).apply); // no delayed fake hit
    t.update(4,3,true,false,.5f,180);t.update(4.1,2,true,false,.5f,180);
    assert(!t.update(4.19,2,true,true,.3f,180).reset);assert(t.update(4.29,2,true,true,.1f,180).reset);
    std::puts("HIT_REACTION_TEST_PASS");
}
