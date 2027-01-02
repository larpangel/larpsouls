#pragma once
#include <algorithm>
#include <cmath>

namespace ls_hud
{
inline float ratio(double value, double capacity)
{
    if (!std::isfinite(value) || !std::isfinite(capacity) || capacity <= 0) return -1;
    return static_cast<float>(std::clamp(value / capacity, 0., 1.));
}

inline float follow(float previous, float target, float dt, float rate)
{
    if (previous < 0 || target < 0 || rate <= 0) return target;
    const float remaining = (previous - target) * std::exp(-rate * std::max(dt, 0.f));
    return std::abs(remaining) < .001f ? target : target + remaining;
}

// Right edge at normalized depth y. The lower shelf joins the tip with a bevel.
inline float player_width(float scale,float length,float available)
{
    return std::min(342.f*scale*std::clamp(length,.65f,1.6f),std::max(available,0.f));
}
inline float edge(float y, float width, float height)
{
    return y < .64f ? width - y * height * .65f
                    : width * .57f - (y - .64f) * height * .75f;
}
// Exact (piecewise linear) area under the fixed silhouette to the left of
// x+y=cut; the cut is a 45-degree slash in screen coordinates. This preserves
// actual HP as a fraction of lit area, including the last corner triangle.
inline double positive_integral(double a,double b,double lo,double hi)
{
    const double v0=a+b*lo,v1=a+b*hi;
    if(v0>=0 && v1>=0)return (v0+v1)*(hi-lo)*.5;
    if(v0<=0 && v1<=0)return 0.;
    const double root=-a/b;
    return v0>0?v0*(root-lo)*.5:v1*(hi-root)*.5;
}
inline double fill_area(double cut,double w,double h)
{
    const double step=.64*h;
    auto area=[&](double a,double b,double lo,double hi){
        return positive_integral(cut,-1,lo,hi)-positive_integral(cut-a,-1-b,lo,hi);
    };
    return area(w,-.65,0.,step)+area(.57*w+.75*step,-.75,step,h);
}
inline double full_area(double w,double h){return fill_area(w+h,w,h);}
inline double diagonal_cut(double fraction,double w,double h)
{
    if(fraction<=0)return 0.;if(fraction>=1)return w+h;
    const double goal=full_area(w,h)*fraction;
    double lo=0.,hi=w+h;
    for(int i=0;i<22;++i){const double mid=(lo+hi)*.5;if(fill_area(mid,w,h)<goal)lo=mid;else hi=mid;}
    return (lo+hi)*.5;
}
inline double shoulder_fraction(double w,double h)
{
    // At this threshold the long, slim upper extension is entirely depleted.
    return fill_area(.57*w+.64*h,w,h)/full_area(w,h);
}
inline float smoothstep(float a,float b,float x)
{
    const float t=std::clamp((x-a)/(b-a),0.f,1.f);return t*t*(3.f-2.f*t);
}
inline float enemy_scale(float distance,float range,float variation)
{
    return 1.f-std::clamp(variation,0.f,.25f)*smoothstep(0.f,std::max(1.f,range),distance);
}
inline bool relevant(float distance, float range, float nearRange, bool focused, bool hurt)
{
    return distance <= range && (focused || hurt || distance <= nearRange);
}
}
