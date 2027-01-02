#pragma once
#include <algorithm>
#include <cmath>

namespace larpsouls::charged_slash {
struct Vec {
    double x=0,y=0,z=0;
    Vec operator+(Vec b)const{return {x+b.x,y+b.y,z+b.z};}
    Vec operator-(Vec b)const{return {x-b.x,y-b.y,z-b.z};}
    Vec operator*(double k)const{return {x*k,y*k,z*k};}
    double dot(Vec b)const{return x*b.x+y*b.y+z*b.z;}
    double len()const{return std::sqrt(dot(*this));}
    bool finite()const{return std::isfinite(x)&&std::isfinite(y)&&std::isfinite(z);}
    Vec unit()const{const double l=len();return l>1e-6&&std::isfinite(l)?*this*(1/l):Vec{};}
};
struct Basis {Vec direction,span; bool valid=false;};
// The flight is the exact camera/crosshair ray. The sampled outgoing sword
// tangent determines the transverse visual span only, never launch yaw/pitch.
inline Basis basis(Vec prior,Vec current,Vec aim,Vec blade){
    if(!prior.finite()||!current.finite()||!aim.finite()||!blade.finite())return {};
    const Vec f=aim.unit(),t=(current-prior).unit();
    if(f.len()<.9||t.len()<.9)return {};
    Vec side=(t-f*t.dot(f)).unit();
    if(side.len()<.9)side=(blade-f*blade.dot(f)).unit();
    if(side.len()<.9)return {};
    return {f,side,true};
}
// Project the actual emission pose onto the crosshair ray, clamped to a
// depth ahead of the avatar. The center stays exactly on that ray at every
// distance, including the third-person shoulder-camera offset.
inline Vec spawn_center(Vec eye,Vec aim,Vec body,Vec blade_mid){
    const Vec dir=aim.unit();
    const double body_depth=(body-eye).dot(dir);
    const double offset=std::clamp((blade_mid-body).dot(dir),25.,110.);
    return eye+dir*(body_depth+offset);
}
constexpr double speed=1700., lifetime=.52, max_step=.035;
constexpr double half_width=89., bow=28., radius=10.;
constexpr int spans=12;
inline double station(int i){return std::clamp(i,0,spans)*2./spans-1.;}
inline double bulge(double u){return bow*(1.-std::clamp(u*u,0.,1.));}
inline double travel(double dt,double age){
    if(!std::isfinite(dt)||!std::isfinite(age)||dt<=0||age<0||age>=lifetime)return 0.;
    return speed*std::min({dt,lifetime-age,max_step});
}
inline bool before_wall(double hit,double wall){return std::isfinite(hit)&&std::isfinite(wall)&&hit>=0&&hit<=1&&hit+1e-4<wall;}
} // namespace larpsouls::charged_slash
