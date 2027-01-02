#pragma once
#include "adaptive_guard.hpp"

namespace larpsouls::steel_assist {
using contact::V;
struct Blade {
    V base,tip;
    V axis()const{return (tip-base).unit();}
    Blade toward(Blade end,double t)const{
        return {base+(end.base-base)*t,tip+(end.tip-tip)*t};
    }
};
struct Weights { double early=12.,station=5.,stability=0.; };
inline constexpr Weights tuned{};

// Compare reachable guard poses across a short slice of the predicted arc.
// Keep the original IK error, crossing and silhouette costs in styleCost.
inline double guardCost(Blade pose,Blade a,Blade b,double phase,double styleCost,Weights w=tuned){
    double best=1.e20;
    for(int j=0;j<=4;++j){
        const auto target=a.toward(b,j*.25);
        const auto p=contact::segments(pose.base,pose.tip,target.base,target.tip);
        const double gap=(p.a-p.b).length();
        const double weak=std::max(0.,p.u-.65)*2.+std::max(0.,p.v-.88);
        const double cost=gap+w.early*contact::sat(phase+j/24.)+w.station*weak;
        best=std::min(best,cost);
    }
    return best+styleCost;
}

struct Sample { V delta; double eta=0; };
struct Plan { V shift; double eta=0,gap=0; };
struct Window {
    std::array<Sample,13> samples{};
    int count=0;
    void add(V delta,double eta){
        if(count<13&&delta.finite()&&std::isfinite(eta))samples[count++]={delta,eta};
    }
    Plan choose(Weights w=tuned)const{
        Plan result{};
        double best=1.e20;
        for(int i=0;i<count;++i){
            const auto s=samples[i];
            const double gap=s.delta.length();
            if(gap<=1.3)return {}; // keep an already aligned pair untouched
            if(gap>=14.||s.eta<.055||s.eta>.35)continue;
            // Prefer corrections still useful one forecast step either side.
            double drift=0.;
            for(int k:{i-1,i+1})if(k>=0&&k<count){
                const auto n=samples[k];
                const auto offset=s.delta*combat::adaptive_guard::micro_envelope(n.eta,s.eta);
                drift+=std::min(14.,(n.delta-offset).length());
            }
            const double cost=gap+w.stability*drift;
            if(cost<best){best=cost;result={s.delta*.5,s.eta,gap};}
        }
        if(result.eta>0.){
            // Remove the portion of the error already being closed by the
            // swing. Interpolate only inside a locally coherent pair.
            for(int i=1;i<count;++i){
                const Sample a=samples[i-1],b=samples[i];
                if(a.eta!=result.eta&&b.eta!=result.eta)continue;
                const V v=b.delta-a.delta;
                if(b.eta<=a.eta||v.length()>12.||v.length()<1.e-6)continue;
                const double t=contact::sat(-a.delta.dot(v)/v.dot(v));
                const double eta=a.eta+(b.eta-a.eta)*t;
                const V delta=a.delta+v*t;
                if(eta>=.055&&eta<=.35&&delta.length()<result.gap)
                    result={delta*.5,eta,delta.length()};
            }
        }
        return result;
    }
};

// Called only for current, unassisted contacts. A paid guard may stop
// a decisive crossing without awarding a timed parry or initiating a bind.
inline bool rebound(const contact::Hit& h,V guard,V incoming){
    return h.status==contact::Status::Impact&&h.closing>=65.&&h.closing>=.35*h.sliding&&
        h.alongA>=.04&&h.alongA<=.85&&h.alongB>=.04&&h.alongB<=.96&&
        guard.unit().cross(incoming.unit()).length()>=.5;
}
}
