#pragma once
#include <algorithm>
#include <cmath>

namespace LS::Viewmodel
{
struct Vec { double X,Y,Z; };
inline Vec Add(Vec A,Vec B){return {A.X+B.X,A.Y+B.Y,A.Z+B.Z};}
inline Vec Scale(Vec V,double S){return {V.X*S,V.Y*S,V.Z*S};}
inline Vec Unit(Vec V,Vec Fallback={1,0,0})
{
    const double Len=std::hypot(V.X,V.Y,V.Z);
    return std::isfinite(Len)&&Len>1e-8?Scale(V,1.0/Len):Fallback;
}
inline double Clamp(double X,double Lo,double Hi){return X<Lo?Lo:(X>Hi?Hi:X);}
struct Frustum
{
    double TanH,TanV;
};
inline Frustum MakeFrustum(double HorizontalFov,double Aspect)
{
    constexpr double Pi=3.14159265358979323846;
    const double H=std::tan(Clamp(HorizontalFov,60.0,120.0)*Pi/360.0);
    return {H,H/Clamp(Aspect,.75,4.0)};
}
inline bool Fits(Vec P,Frustum F,double Margin=.90)
{
    return P.X>0.0&&std::abs(P.Y)<=P.X*F.TanH*Margin+1e-8&&
        std::abs(P.Z)<=P.X*F.TanV*Margin+1e-8;
}
inline Vec FitGrip(Vec P,Frustum F)
{
    // Leave a little near-plane depth when the camera's first-person scale
    // shrinks the geometry. Only the visual representation is fitted.
    P.X=Clamp(P.X,80.0,120.0);
    const double Y=P.X*F.TanH*.76,Z=P.X*F.TanV*.76;
    return {P.X,Clamp(P.Y,-Y,Y),Clamp(P.Z,-Z,Z)};
}
inline Vec FitBladeDirection(Vec Grip,Vec Proposed,Vec Neutral,double Length,Frustum F)
{
    Proposed=Unit(Proposed);
    Neutral=Unit(Neutral);
    // A proposed direction from the evaluated animation can point behind the
    // camera. Preserve as much of it as possible, while keeping the visible
    // blade tip and grip in the frustum, by blending towards a safe direction.
    const auto Accept=[&](Vec D){return D.X>=.12&&Fits(Add(Grip,Scale(D,Length)),F);};
    if(Accept(Proposed))return Proposed;
    if(!Accept(Neutral))Neutral=Unit({1,-Grip.Y/Length,-Grip.Z/Length});
    if(!Accept(Neutral))Neutral={1,0,0};
    for(int I=15;I>=0;--I)
    {
        const double W=I/16.0;
        const Vec D=Unit(Add(Scale(Proposed,W),Scale(Neutral,1.0-W)),Neutral);
        if(Accept(D))return D;
    }
    return Neutral;
}
}
