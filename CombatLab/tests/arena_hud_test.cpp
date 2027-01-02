#include "../../Plugins/LarpsoulsCombatLab/Source/LarpsoulsCombatLab/Private/LSHudMath.h"
#include <cassert>
using namespace ls_hud;
int main(){
assert(ratio(NAN,1)<0 && ratio(1,0)<0 && ratio(4,NAN)<0);
assert(ratio(-1,100)==0 && ratio(115,100)==1 && ratio(10,40)==.25f);
assert(follow(-1,.5,0,4)==.5 && follow(.9,0,0,3)==0);
float a=1,b=1;
for(int i=0;i<6;i++)a=follow(a,.25,1.f/30,22);
for(int i=0;i<12;i++)b=follow(b,.25,1.f/60,22);
assert(std::abs(a-b)<.0001 && a>.25 && a<.27);
assert(!relevant(2300,2200,600,true,true) && !relevant(601,2200,600,false,false));
assert(relevant(600,2200,600,false,false) && relevant(900,2200,600,true,false) && relevant(900,2200,600,false,true));
for(int i=0;i<100;i++)assert(edge(i*.01f,342,26)>edge((i+1)*.01f,342,26));
}
