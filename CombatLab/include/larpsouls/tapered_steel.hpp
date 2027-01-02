#pragma once
#include "steel_pair.hpp"

namespace larpsouls::contact {
// Local X points at a sharpened edge. The active part of the placeholder is
// Z=13..90 cm. The guard and pommel are deliberately outside this model.
struct EdgeBlade {
    Rod rod;
    V edge;
    double scale=1.;
    bool valid()const{
        const V z=(rod.tip-rod.base).unit();
        return rod.valid()&&z.length()>.99&&edge.finite()&&
            std::abs(edge.length()-1.)<1e-5&&std::abs(z.dot(edge))<1e-5&&scale>0&&scale<=4.;
    }
    V axis(double t)const{return rotate((rod.tip-rod.base).unit(),rod.m.axis,rod.m.turn*t);}
    V sharp(double t)const{return rotate(edge,rod.m.axis,rod.m.turn*t);}
};

namespace tapered {
struct Hull {
    V p[12],e[24];
    explicit Hull(const EdgeBlade& blade,double t){
        const auto& r=blade.rod;
        const V a=r.m.at(r.base,t),d=r.m.at(r.tip,t)-a;
        const V x=blade.sharp(t),y=blade.axis(t).cross(x);
        const double heights[]={13.,78.,90.};
        for(int j=0;j<3;++j){
            const double z=heights[j];
            const double width=z<=78.?2.6-.9*(z-8.)/70.:1.7*(91.-z)/13.;
            const double thick=z<=78.?.8-.15*(z-8.)/70.:.65*(91.-z)/13.;
            const V center=a+d*((z-13.)/77.);
            const V w=x*(width*blade.scale),h=y*(thick*blade.scale);
            const int i=j*4;
            p[i]=center+w;p[i+1]=center+h;p[i+2]=center-w;p[i+3]=center-h;
        }
        for(int i=0;i<12;++i)e[i]=p[(i/4)*4+(i+1)%4]-p[i];
        for(int i=0;i<8;++i)e[12+i]=p[i+4]-p[i];
        // The first two rings have different aspect ratios. Include the
        // outward triangulation diagonal connecting lower X to upper Y.
        for(int i=0;i<4;++i)e[20+i]=p[4+(i|1)]-p[(i+1)&2];
    }
};
struct Plane {
    double gap=-1e100;
    V n{};
    void test(V axis,const Hull& a,const Hull& b){
        const double len=axis.length();
        if(len<1e-10)return;
        const V u=axis*(1./len);
        double amin=1e100,amax=-1e100,bmin=1e100,bmax=-1e100;
        for(int i=0;i<12;++i){
            const double x=u.dot(a.p[i]),y=u.dot(b.p[i]);
            amin=std::min(amin,x);amax=std::max(amax,x);
            bmin=std::min(bmin,y);bmax=std::max(bmax,y);
        }
        if(amin-bmax>gap+1e-10){gap=amin-bmax;n=u;}
        if(bmin-amax>gap+1e-10){gap=bmin-amax;n=u*(-1.);}
    }
};
inline Plane separate(const Hull& a,const Hull& b){
    Plane s;
    // For tip-to-tip or ridge-to-ridge contact many planes can tie.
    // Prefer the centerline separation over an arbitrary sloped facet.
    auto axis=[](const Hull& h,int i){return (h.p[i]+h.p[i+2])*.5;};
    const auto pair=segments(axis(a,0),axis(a,8),axis(b,0),axis(b,8));
    s.test(pair.a-pair.b,a,b);
    for(const Hull* h:{&a,&b}){
        s.test(h->e[0].cross(h->e[1]),a,b);
        for(int i=0;i<8;++i){
            s.test(h->e[i].cross(h->e[12+i]),a,b);
            s.test(h->e[i+4].cross(h->e[12+i]),a,b);
            const int j=(i/4)*4+(i+1)%4;
            s.test(h->e[i].cross(h->e[12+j]),a,b);
            s.test(h->e[i+4].cross(h->e[12+j]),a,b);
        }
    }
    for(auto x:a.e)for(auto y:b.e)s.test(x.cross(y),a,b);
    return s;
}
// Closest points on supporting vertices/edges. For face vs vertex the
// vertex itself is the contact. For parallel edges use the nearest pair.
inline V contactPoint(const Hull& a,const Hull& b,V n){
    double lo=1e100,hi=-1e100;
    for(auto p:a.p)lo=std::min(lo,p.dot(n));
    for(auto p:b.p)hi=std::max(hi,p.dot(n));
    V pa[12],pb[12];int na=0,nb=0;
    for(auto p:a.p)if(p.dot(n)<=lo+1e-5)pa[na++]=p;
    for(auto p:b.p)if(p.dot(n)>=hi-1e-5)pb[nb++]=p;
    if(na==1)return pa[0];
    if(nb==1)return pb[0];
    double best=1e100;
    V point{};
    for(int i=0;i<na;++i)for(int j=i+1;j<na;++j)
        for(int k=0;k<nb;++k)for(int l=k+1;l<nb;++l){
            const auto pair=segments(pa[i],pa[j],pb[k],pb[l]);
            const double d=(pair.a-pair.b).length();
            if(d<best){best=d;point=(pair.a+pair.b)*.5;}
        }
    return point;
}
inline double station(const EdgeBlade& blade,V p,double t){
    const auto& r=blade.rod;
    return sat((p-r.m.at(r.base,t)).dot(blade.axis(t))/(r.tip-r.base).length());
}
// Every vertex pair must stay separated on this fixed axis until its
// quadratic lower bound reaches zero. Includes rotation around the long axis.
inline double safeStep(const Hull& a,const Hull& b,const Motion& ma,const Motion& mb,
                       double t,V n,double acceleration){
    double step=2.;
    for(auto p:a.p)for(auto q:b.p){
        const double d=(p-q).dot(n);
        if(d<=0)return 0.;
        const double v=(mb.velocity(q,t)-ma.velocity(p,t)).dot(n);
        if(acceleration==0){if(v>0)step=std::min(step,d/v);continue;}
        const double root=std::sqrt(v*v+2*acceleration*d);
        step=std::min(step,v<0?(root-v)/acceleration:2*d/(v+root));
    }
    return step;
}
} // namespace tapered

inline Hit edgeSweep(const EdgeBlade& a,const EdgeBlade& b,Query q={}){
    Hit h;
    if(!a.valid()||!b.valid()){h.status=Status::Invalid;return h;}
    // The original 1.15 cm capsule is too narrow for an edge-first hit.
    Rod x=a.rod,y=b.rod;x.radius=2.6*a.scale;y.radius=2.6*b.scale;
    const auto broad=sweep(x,y,q);
    if(broad.status==Status::Miss||broad.status==Status::Invalid)return broad;
    const auto& ma=x.m;const auto& mb=y.m;
    const double accel=(x.extent()+x.radius)*ma.turn*ma.turn+
                       (y.extent()+y.radius)*mb.turn*mb.turn;
    double t=broad.status==Status::Impact?broad.time:q.begin;
    while(h.probes<q.budget){
        ++h.probes;
        const tapered::Hull A(a,t),B(b,t);
        const auto plane=tapered::separate(A,B);
        const V n=plane.n;
        if(plane.gap<=q.tolerance){
            h.status=t==q.begin&&plane.gap< -1e-8?Status::Overlap:Status::Impact;
            h.normal=n;h.time=t;h.point=tapered::contactPoint(A,B,n);
            h.alongA=tapered::station(a,h.point,t);h.alongB=tapered::station(b,h.point,t);
            const V v=(ma.velocity(h.point,t)-mb.velocity(h.point,t))*(1./q.seconds);
            h.closing=std::max(0.,-v.dot(n));
            h.sliding=(v-n*v.dot(n)).length();
            return h;
        }
        if(t>=q.end)return h;
        const double dt=tapered::safeStep(A,B,ma,mb,t,n,accel);
        if(dt>q.end-t+1e-12)return h;
        if(t+dt<=t)break;
        t=std::min(q.end,t+dt);
    }
    h.status=Status::Unresolved;h.time=t;return h;
}

// Tangent to the *centerline* station, so twisting a stationary sword
// cannot masquerade as a cutting stroke. The contact test uses surface speed.
struct EdgeScore { double alignment=0,incidence=0,quality=0; };
inline EdgeScore scoreEdge(const EdgeBlade& blade,const Hit& h,bool second){
    if(h.status!=Status::Impact||h.closing<=0)return {};
    const double u=second?h.alongB:h.alongA;
    const auto& r=blade.rod;
    const V p=r.m.at(r.base+(r.tip-r.base)*u,h.time);
    const V v=r.m.velocity(p,h.time),z=blade.axis(h.time);
    const V crosswise=v-z*v.dot(z);
    if(crosswise.length()<1e-8)return {};
    const double alignment=sat(std::abs(blade.sharp(h.time).dot(crosswise.unit())));
    const double incidence=sat(v.unit().dot(h.normal)*(second?1.:-1.));
    return {alignment,incidence,100.*alignment*std::sqrt(incidence)};
}
} // namespace larpsouls::contact
