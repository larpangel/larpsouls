#pragma once
// Rigid contact queries over one shared interval. cm, seconds, radians.
// No engine types. No collision filters, damage, or mutation of scene state.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>

namespace larpsouls::contact {
struct V {
    double x=0,y=0,z=0;
    V operator+(V b) const { return {x+b.x,y+b.y,z+b.z}; }
    V operator-(V b) const { return {x-b.x,y-b.y,z-b.z}; }
    V operator*(double k) const { return {x*k,y*k,z*k}; }
    double dot(V b) const { return x*b.x+y*b.y+z*b.z; }
    V cross(V b) const { return {y*b.z-z*b.y,z*b.x-x*b.z,x*b.y-y*b.x}; }
    double length() const { return std::sqrt(dot(*this)); }
    bool finite() const { return std::isfinite(x)&&std::isfinite(y)&&std::isfinite(z); }
    V unit() const { double n=length(); return n>1e-10 ? *this*(1/n) : V{}; }
    double axis(int i) const { return i==0?x:i==1?y:z; }
};
inline double sat(double x){ return std::clamp(x,0.,1.); }
inline V rotate(V p,V axis,double angle){
    if(angle==0) return p;
    const double c=std::cos(angle);
    return p*c+axis.cross(p)*std::sin(angle)+axis*(axis.dot(p)*(1-c));
}
struct Motion {
    V pivot,travel;              // grip or obstacle center at t=0, displacement
    V axis{0,0,1}; double turn=0; // world rotation, shortest signed arc
    V center(double t)const{return pivot+travel*t;}
    V at(V p,double t)const{return center(t)+rotate(p-pivot,axis,turn*t);}
    V velocity(V p,double t)const{return travel+axis.cross(p-center(t))*turn;} // per interval
    bool valid()const{
        return pivot.finite()&&travel.finite()&&axis.finite()&&
            std::abs(axis.dot(axis)-1)<1e-5&&std::abs(turn)<=3.141592654;
    }
};
struct Rod {
    Motion m;
    V base,tip; // world endpoints at t=0. A point capsule is a sphere.
    double radius=1;
    double extent()const{return std::max((base-m.pivot).length(),(tip-m.pivot).length());}
    bool valid()const{return m.valid()&&base.finite()&&tip.finite()&&radius>0&&radius<10000;}
};
struct Box {
    Motion m;
    V half;
    std::array<V,3> basis{{{1,0,0},{0,1,0},{0,0,1}}};
    double extent()const{return half.length();}
    bool valid()const{
        return m.valid()&&half.finite()&&half.x>0&&half.y>0&&half.z>0&&
            std::abs(basis[0].length()-1)<1e-6&&std::abs(basis[1].length()-1)<1e-6&&
            std::abs(basis[0].dot(basis[1]))<1e-6&&
            (basis[0].cross(basis[1])-basis[2]).length()<1e-6;
    }
};
struct Pair { V a,b; double u=0,v=0; };

// Closest features on finite segments, including zero-length and parallel cases.
inline Pair segments(V p,V q,V r,V s){
    const V a=q-p,b=s-r,d=p-r;
    const double aa=a.dot(a),bb=b.dot(b),ab=a.dot(b),ad=a.dot(d),bd=b.dot(d);
    double u=0,v=0;
    if(aa<=1e-16){ if(bb>1e-16)v=sat(bd/bb); }
    else if(bb<=1e-16)u=sat(-ad/aa);
    else{
        const V normal=a.cross(b);
        const double det=normal.dot(normal);
        if(det>1e-26*aa*bb)u=sat(b.cross(d).dot(normal)/det);
        v=(ab*u+bd)/bb;
        if(v<0){v=0;u=sat(-ad/aa);}
        else if(v>1){v=1;u=sat((ab-ad)/aa);}
    }
    return {p+a*u,r+b*v,u,v};
}
inline Pair nearest(const Rod& a,const Rod& b,double t){
    return segments(a.m.at(a.base,t),a.m.at(a.tip,t),b.m.at(b.base,t),b.m.at(b.tip,t));
}

// In box space the squared distance is piecewise quadratic. Split at all
// six slab planes and minimize each piece, including shield edges and corners.
inline Pair nearest(const Rod& a,const Box& b,double t){
    V p=a.m.at(a.base,t),d=a.m.at(a.tip,t)-p;
    std::array<V,3> axes;
    double x[3],v[3],knots[8]={0,1};
    int count=2;
    for(int j=0;j<3;++j){
        axes[j]=rotate(b.basis[j],b.m.axis,t*b.m.turn);
        x[j]=(p-b.m.center(t)).dot(axes[j]);v[j]=d.dot(axes[j]);
        if(std::abs(v[j])<1e-12)continue;
        for(double sign:{-1.,1.}){
            double k=(sign*b.half.axis(j)-x[j])/v[j];
            if(k>0&&k<1)knots[count++]=k;
        }
    }
    for(int j=1;j<count;++j)
        for(int k=j;k>0&&knots[k]<knots[k-1];--k)std::swap(knots[k],knots[k-1]);
    Pair result{};
    double best=std::numeric_limits<double>::infinity();
    for(int i=1;i<count;++i){
        const double lo=knots[i-1],hi=knots[i],mid=(lo+hi)*.5;
        double slope=0,curvature=0;
        for(int j=0;j<3;++j){
            const double h=b.half.axis(j),m=x[j]+v[j]*mid;
            if(std::abs(m)>h){
                slope+=v[j]*(x[j]-std::copysign(h,m));
                curvature+=v[j]*v[j];
            }
        }
        const double u=curvature>0?std::clamp(-slope/curvature,lo,hi):lo;
        V point=b.m.center(t);
        for(int j=0;j<3;++j){
            double h=b.half.axis(j);
            point=point+axes[j]*std::clamp(x[j]+v[j]*u,-h,h);
        }
        V delta=p+d*u-point;
        if(delta.dot(delta)<best){best=delta.dot(delta);result={p+d*u,point,u,0};}
    }
    return result;
}
inline double skin(const Rod& r){return r.radius;}
inline double skin(const Box&){return 0;}
enum class Status { Miss, Impact, Overlap, Unresolved, Invalid };
struct Hit {
    Status status=Status::Miss;
    double time=0,alongA=0,alongB=0,closing=0,sliding=0;
    V point,normal;
    int probes=0;
};
struct Query {
    double seconds=1./60,begin=0,end=1,tolerance=.001;
    int budget=96;
};
// Tighten the safe interval using fixed-plane support features. Every
// endpoint pair (or endpoint/corner pair) must remain separated on this
// plane until its quadratic lower bound can reach zero.
template<class F> void features(const Rod& b,double t,F fn){
    fn(b.m.at(b.base,t));fn(b.m.at(b.tip,t));
}
template<class F> void features(const Box& b,double t,F fn){
    for(int i=0;i<8;++i){
        V corner=b.m.pivot;
        for(int j=0;j<3;++j)
            corner=corner+b.basis[j]*(b.half.axis(j)*((i&(1<<j))?1.:-1.));
        fn(b.m.at(corner,t));
    }
}
template<class Other>
double horizon(const Rod& a,const Other& b,V n,double t,double radius,double acceleration){
    double safe=2;
    features(a,t,[&](V p){
        features(b,t,[&](V q){
            const double d=(p-q).dot(n)-radius;
            const double closing=(b.m.velocity(q,t)-a.m.velocity(p,t)).dot(n);
            if(d<=0){safe=0;return;}
            if(acceleration==0){
                if(closing>0)safe=std::min(safe,d/closing);
                return;
            }
            const double root=std::sqrt(closing*closing+2*acceleration*d);
            const double step=closing<0?(root-closing)/acceleration:2*d/(closing+root);
            safe=std::min(safe,step);
        });
    });
    return safe;
}

// Conservative speed bound for *both* trajectories. Tighten it along the
// current separating plane: only inward translation can close that gap.
template<class Other>
Hit sweep(const Rod& a,const Other& b,Query q={}){
    Hit h{};
    if(!a.valid()||!b.valid()||!(q.seconds>0&&q.seconds<=.125)||
       !(q.begin>=0&&q.begin<=q.end&&q.end<=1&&q.tolerance>0&&q.tolerance<=.1)||
       q.budget<1){h.status=Status::Invalid;return h;}
    const V travel=a.m.travel-b.m.travel;
    const double ra=a.extent(),rb=b.extent(),radius=a.radius+skin(b);
    // Bounding spheres swept along the two pivot paths at the same time.
    const V origin=a.m.pivot-b.m.pivot;
    const double speed2=travel.dot(travel);
    double nearTime=speed2>0?std::clamp(-origin.dot(travel)/speed2,q.begin,q.end):q.begin;
    if((origin+travel*nearTime).length()>ra+rb+radius+q.tolerance)return h;
    const double spin=ra*std::abs(a.m.turn)+rb*std::abs(b.m.turn);
    double t=q.begin;
    while(h.probes<q.budget){
        ++h.probes;
        const Pair pair=nearest(a,b,t);
        const V separation=pair.a-pair.b;
        const double gap=separation.length()-radius;
        if(!std::isfinite(gap)){h.status=Status::Invalid;return h;}
        const V n=separation.unit();
        if(gap<=q.tolerance){
            h.status=(t==q.begin&&gap<0)?Status::Overlap:Status::Impact;
            h.time=t;h.alongA=pair.u;h.alongB=pair.v;
            h.normal=n;h.point=pair.a-n*a.radius;
            const V relative=(a.m.velocity(pair.a,t)-b.m.velocity(pair.b,t))*(1/q.seconds);
            h.closing=std::max(0.,-relative.dot(n));
            h.sliding=(relative-n*relative.dot(n)).length();
            return h;
        }
        const double bound=spin-travel.dot(n);
        if(t==q.end||bound<=0||gap>bound*(q.end-t)+q.tolerance)return h;
        double step=gap/bound;
        if(spin>0 && h.probes>=3){
            const double acceleration=ra*a.m.turn*a.m.turn+rb*b.m.turn*b.m.turn;
            step=std::max(step,horizon(a,b,n,t,radius,acceleration));
        }
        const double next=std::min(q.end,t+step);
        if(next<=t)break;
        t=next;
    }
    h.status=Status::Unresolved;h.time=t;
    return h;
}
} // namespace larpsouls::contact
