#include "../Source/LarpsoulsCombatLab/Private/LSViewmodelFraming.h"
#include <iostream>
#include <cstdlib>
using namespace LS::Viewmodel;
int Checks=0;
void Check(bool Condition,const char* Message){++Checks;if(!Condition){std::cerr<<Message<<'\n';std::exit(1);}}
bool Equal(Vec A,Vec B){return std::hypot(A.X-B.X,A.Y-B.Y,A.Z-B.Z)<1e-8;}
int main()
{
    const Vec Neutral=Unit({.55,-.30,.78});
    const Frustum Default=MakeFrustum(90,16./9.);
    const Vec Rest=FitGrip({80,30,-29},Default);
    Check(Equal(Rest,{80,30,-29}),"rest placement");
    Check(Rest.Y>0&&Rest.Z<0,"lower right");
    Check(Equal(FitBladeDirection(Rest,Neutral,Neutral,64.8,Default),Neutral),"rest direction preserved");
    const Vec A=FitBladeDirection(Rest,{.6,.65,.4},Neutral,64.8,Default);
    const Vec B=FitBladeDirection(Rest,{.6,-.65,.4},Neutral,64.8,Default);
    Check(A.Y>B.Y+.5,"visible authored lateral cut");
    for(double Fov:{60.,75.,90.,110.,120.})
    for(double Aspect:{.75,1.33,1.77,2.33,4.})
    for(double X:{-100.,80.,120.,300.})
    for(double Y:{-90.,-34.,0.,30.,64.})
    for(double Z:{-90.,-28.,0.,29.,90.})
    for(double Length:{36.,64.8,90.})
    for(Vec Proposed: {Vec{1,0,0},Vec{-1,0,0},Vec{0,1,0},Vec{0,-1,0},Vec{0,0,1},Vec{0,0,-1},Vec{.3,.6,.4},Vec{-.3,-.6,-.4}})
    {
        const Frustum F=MakeFrustum(Fov,Aspect);
        const Vec Grip=FitGrip({X,Y,Z},F);
        const Vec D=FitBladeDirection(Grip,Proposed,Neutral,Length,F);
        Check(Fits(Grip,F)&&Grip.X>=80&&Grip.X<=120,"grip inside frustum/depth");
        Check(D.X>=.12-1e-8&&Fits(Add(Grip,Scale(D,Length)),F),"blade forward & inside frustum");
        Check(std::abs(std::hypot(D.X,D.Y,D.Z)-1)<1e-8,"blade direction normalized");
        Check((Grip.X-18)*.22>10,"near plane handle allowance at min camera depth scale");
    }
    std::cout<<Checks<<" viewmodel framing checks passed\n";
}
