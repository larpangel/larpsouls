#include "LarpsoulsMouseMath.h"
#include <cstdlib>
#include <iostream>
#include <limits>
#include <random>
using namespace larpsouls::settings;
int checks=0;
void require(bool condition,const char* message) {
    ++checks;if(!condition){std::cerr<<"FAIL: "<<message<<'\n';std::exit(1);}
}
bool near(double a,double b) { return std::abs(a-b)<1e-9*std::max(1.0,std::abs(b)); }
int main(){
    MouseProfile p{};
    const auto base=match(p);
    require(base && near(base->cm_per_turn,51.95454545454545),"CS2 1.0 at 800 DPI");
    require(near(base->yaw_deg_per_count,0.022)&&near(base->edpi,800),"baseline angular gain/eDPI");
    p.sensitivity=2;p.cs_dpi=400;p.unreal_dpi=800;
    auto other=match(p);
    require(other&&near(other->cm_per_turn,base->cm_per_turn)&&near(other->yaw_deg_per_count,0.022),"DPI normalization");
    auto by_counts=raw_rotation(p,1000,200);
    require(by_counts&&near(by_counts->yaw,22)&&near(by_counts->pitch,4.4),"1000 raw horizontal counts");
    p.invert_pitch=true;by_counts=raw_rotation(p,1000,200);
    require(by_counts&&near(by_counts->yaw,22)&&near(by_counts->pitch,-4.4),"invert only pitch");
    auto factor=multiplier(p,Calibration{2.5,1.25});
    require(factor&&near(factor->yaw,0.022/2.5)&&near(factor->pitch,-0.022/1.25),"distinct measured base axis multipliers");
    p.cs_yaw=.0165;p.cs_pitch=.025;
    auto advanced=match(p);
    require(advanced&&near(advanced->yaw_deg_per_count,.0165)&&near(advanced->pitch_deg_per_count,.025),"editable custom yaw/pitch");
    p={};p.sensitivity=0;require(!match(p),"reject zero sens");
    p.sensitivity=std::numeric_limits<double>::quiet_NaN();require(!match(p),"reject NaN");
    p={};p.unreal_dpi=0;require(!match(p),"reject zero DPI");
    p={};p.cs_dpi=-800;require(!match(p),"reject negative DPI");
    p={};require(!multiplier(p,{0,1}),"reject zero measured yaw");
    require(!multiplier(p,{1,std::numeric_limits<double>::infinity()}),"reject non-finite calibration");
    require(!raw_rotation(p,std::numeric_limits<double>::infinity(),0),"reject nonfinite counts");
    std::mt19937 rng(90210);
    for(int i=0;i<1000;++i){
        MouseProfile test{};
        test.sensitivity=.05+double(rng()%995)/100;
        test.cs_dpi=100+rng()%31900;
        test.unreal_dpi=100+rng()%31900;
        auto matched=match(test);
        require(matched&&near(matched->cm_per_turn*test.unreal_dpi/2.54*matched->yaw_deg_per_count,360),"one measured physical revolution");
        double x=rng()%10000,y=rng()%10000;
        auto total=raw_rotation(test,x,y);
        auto a=raw_rotation(test,x*.2,y*.6),b=raw_rotation(test,x*.8,y*.4);
        require(total&&a&&b&&near(total->yaw,a->yaw+b->yaw)&&near(total->pitch,a->pitch+b->pitch),"packet/frame split invariance");
    }
    std::cout<<"PASS: "<<checks<<" checks, 1000 randomized DPI matches and split invariance pairs\n";
}
