#include "../../Plugins/LarpsoulsCombatLab/Source/LarpsoulsCombatLab/Private/LSHudMath.h"
#include <cassert>
#include <initializer_list>
using namespace ls_hud;
int main(){
assert(ratio(NAN,1)<0 && ratio(1,0)<0 && ratio(4,NAN)<0);
assert(ratio(-1,100)==0 && ratio(115,100)==1 && ratio(10,40)==.25f);
assert(follow(-1,.5,0,4)==.5 && follow(.9f,0,0,3)==.9f);
float a=1,b=1;
for(int i=0;i<6;i++)a=follow(a,.25,1.f/30,22);
for(int i=0;i<12;i++)b=follow(b,.25,1.f/60,22);
assert(std::abs(a-b)<.0001 && a>.25 && a<.27);
assert(!relevant(2300,2200,600,true,true) && !relevant(601,2200,600,false,false));
assert(relevant(600,2200,600,false,false) && relevant(900,2200,600,true,false) && relevant(900,2200,600,false,true));
for(int i=0;i<100;i++)assert(edge(i*.01f,342,26)>edge((i+1)*.01f,342,26));
assert(player_width(1,1,1920)==342.f);
assert(player_width(1,0,1920)==player_width(1,.65f,1920));
assert(player_width(1,3,1920)==player_width(1,1.6f,1920));
assert(player_width(2,1.6f,100)==100);
for(double scale:{.5,1.,2.}) for(float length:{.65f,1.f,1.6f}) {
    const double w=player_width(static_cast<float>(scale),length,10000),h=26*scale,total=full_area(w,h);
    double prev=0;
    for(int i=0;i<=1000;++i){double f=i/1000.,cut=diagonal_cut(f,w,h);assert(cut>=prev);prev=cut;assert(std::abs(fill_area(cut,w,h)/total-f)<.00001);}
    const double cut=diagonal_cut(.01,w,h);assert(cut<h && std::abs(cut*cut/2-total*.01)<.05*scale*scale);
    assert(shoulder_fraction(w,h)>.5 && shoulder_fraction(w,h)<.8);
}
// The fixed bottom boss bar is much wider but must keep the exact diagonal
// area refill, the shoulder color threshold and the tiny final triangle.
for(double scale:{.5,1.,2.}){
    const double w=900*scale,h=29*scale,total=full_area(w,h);
    for(int i=0;i<=1000;++i){const double f=i/1000.;assert(std::abs(fill_area(diagonal_cut(f,w,h),w,h)/total-f)<.00001);}
    const double tail=diagonal_cut(.01,w,h);assert(tail<h&&std::abs(tail*tail/2-total*.01)<.1*scale*scale);
    assert(shoulder_fraction(w,h)>.5&&shoulder_fraction(w,h)<.8);
}
assert(enemy_scale(0,2200,.07f)==1.f && enemy_scale(2200,2200,.07f)>.92f);
assert(smoothstep(.2f,.27f,.2f)==0 && smoothstep(.2f,.27f,.27f)==1);
}
