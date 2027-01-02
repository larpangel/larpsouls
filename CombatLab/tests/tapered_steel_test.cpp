// Feed the temporary output of sword_orientation_audit.py on stdin.
// Run the production clash query against opposing recorded hand paths.
#include "larpsouls/tapered_steel.hpp"
#include <array>
#include <cstdio>
#include <cstdlib>
#include <iostream>
using namespace larpsouls::contact;
#define CHECK(expr) do { if(!(expr)){std::printf("FAIL line %d\n",__LINE__);std::exit(1);} }while(false)

struct Pose { V g,x,y,z; };
struct Clip { double lo,hi,player,enemy; };
constexpr Clip moves[]={{.21,.36,.60,1.12},{.19,.32,.60,1.12},{.280/.98,.380/.98,.98,1.65}};
static double roll=0.;
static Pose samples[3][101];

static Pose pose(int clip,double phase,bool enemy,V origin){
    const double f=phase*100.;
    const int k=int(f);
    CHECK(k>=0&&k<100);
    const Pose a=samples[clip][k],b=samples[clip][k+1];
    auto at=[&](V p,V q){
        const V v=p+(q-p)*(f-k);
        return enemy?V{-v.x,-v.y,v.z}:v;
    };
    const V z=at(a.z,b.z).unit();
    const V y=z.cross(at(a.x,b.x)).unit();
    const V x=y.cross(z);
    const V edge=rotate(x,z,clip==0?roll:0.);
    return {origin+at(a.g,b.g)+(x-edge)*5.,edge,z.cross(edge),z};
}
static Rod blade(Pose a,Pose b){
    const V s=a.x.cross(b.x)+a.y.cross(b.y)+a.z.cross(b.z);
    const double angle=std::atan2(s.length(),a.x.dot(b.x)+a.y.dot(b.y)+a.z.dot(b.z)-1.);
    const Motion m{a.g,b.g-a.g,angle<1e-9?V{0,0,1}:s.unit(),angle};
    Rod r{m,a.g+a.z*13.,a.g+a.z*90.,1.15};
    CHECK(r.valid()&&(m.at(r.tip,1.)-(b.g+b.z*90.)).length()<1e-5);
    return r;
}

static bool validation;
static double sumA[2],nA[2];
static int windows,entries,inside,misses,uncertain,probes,total,witness,splitLost;
static double score[3],counted[3];
static void replay(int i,int j,V origin,double shift){
    const auto a=moves[i],b=moves[j];
    const double pa=(a.lo+a.hi)*.5,pb=(b.lo+b.hi)*.5;
    const double lo=std::max((a.lo-pa)*a.player,(b.lo-pb)*b.enemy+shift);
    const double hi=std::min((a.hi-pa)*a.player,(b.hi-pb)*b.enemy+shift);
    if(hi<=lo)return;
    ++windows;
    const int n=int(std::ceil((hi-lo)*240));
    const double dt=(hi-lo)/n;
    for(int k=0;k<n;++k){
        const double t=lo+dt*k;
        auto player=[&](double s){return pose(i,pa+s/a.player,false,{});};
        auto enemy=[&](double s){return pose(j,pb+(s-shift)/b.enemy,true,origin);};
        EdgeBlade A{blade(player(t),player(t+dt)),player(t).x};
        EdgeBlade B{blade(enemy(t),enemy(t+dt)),enemy(t).x};
        auto hit=edgeSweep(A,B,{dt}),rev=edgeSweep(B,A,{dt});
        ++total;probes+=hit.probes;
        CHECK(hit.status==rev.status&&hit.status!=Status::Invalid);
        if(hit.status==Status::Overlap){++inside;return;}
        if(hit.status==Status::Unresolved)++uncertain;
        // Dense static SAT witness, skipping poses outside both enclosing radii.
        for(int step=0;step<=32;++step){
            const double u=step/32.;
            const auto p=nearest(A.rod,B.rod,u);
            if((p.a-p.b).length()>5.2)continue;
            if(tapered::separate(tapered::Hull(A,u),tapered::Hull(B,u)).gap>0.)continue;
            ++witness;
            if(hit.status!=Status::Impact||hit.time>u+1e-6)++misses;
            break;
        }
        if(hit.status!=Status::Impact||hit.closing<=0)continue;
        ++entries;
        CHECK(std::abs(hit.time-rev.time)<1e-6);
        CHECK((hit.normal+rev.normal).length()<1e-5);
        CHECK((hit.point-rev.point).length()<1e-3);
        const auto c=respond(A.rod,B.rod,{dt},hit),d=respond(B.rod,A.rod,{dt},rev);
        CHECK(c.result==d.result&&std::abs(c.retreatA-d.retreatB)<1e-4);
        const double sa=scoreEdge(A,hit,false).quality,sb=scoreEdge(B,hit,true).quality;
        CHECK(sa>=0&&sa<=100.0001&&sb>=0&&sb<=100.0001);
        CHECK(std::abs(sa-scoreEdge(A,rev,true).quality)<1e-4);
        if(i==0){sumA[validation]+=sa;++nA[validation];}
        if(j==0){sumA[validation]+=sb;++nA[validation];}
        score[i]+=sa;score[j]+=sb;++counted[i];++counted[j];
        if(edgeSweep(A,B,{dt,0,.5}).status!=Status::Impact&&
           edgeSweep(A,B,{dt,.5,1}).status!=Status::Impact)++splitLost;
        return;
    }
}
static void aligned(){
    for(int i=0;i<12;++i)for(int j=0;j<12;++j){
        const double pi=std::acos(-1.);
        const V ex{1,0,0},ez{0,0,1};
        const V x=rotate(ex,ez,i*pi/12.),y=rotate(ex,ez,j*pi/12.);
        EdgeBlade A{{{{0,0,0},{}},{0,0,13},{0,0,90},1.15},x};
        EdgeBlade B{{{{8,0,0},{-8,0,0}},{8,0,13},{8,0,90},1.15},y};
        const auto h=edgeSweep(A,B,{.03});
        CHECK(h.status==Status::Impact);
        const double w=2.6-.9*5./70.,f=.8-.15*5./70.;
        double distance=10;
        for(V u:{x,y})for(double sign:{-1.,1.}){
            const V axis=u*(1./w)+ez.cross(u)*(sign/f);
            if(std::abs(axis.x)<1e-10)continue;
            auto support=[&](V v){return std::max(w*std::abs(v.dot(axis)),f*std::abs(ez.cross(v).dot(axis)));};
            distance=std::min(distance,(support(x)+support(y))/std::abs(axis.x));
        }
        CHECK(std::abs(8*(1-h.time)-distance)<.003);
        CHECK(scoreEdge(A,h,false).quality==0);
        if(i==0&&j==0)CHECK(scoreEdge(B,h,true).quality>99.);
        if(j==6)CHECK(scoreEdge(B,h,true).quality<.001);
    }
    const V x{1,0,0},y{0,1,0};
    EdgeBlade A{{{{0,0,0},{},{0,0,1},1.57079632679},{0,0,13},{0,0,90}},y};
    EdgeBlade B{{{{4,0,0},{}},{4,0,13},{4,0,90}},x};
    auto hit=edgeSweep(A,B);
    CHECK(hit.status==Status::Impact&&hit.time>0&&hit.time<1);
    CHECK(scoreEdge(A,hit,false).quality==0);
    B.rod.m.pivot.x=B.rod.base.x=B.rod.tip.x=6.;
    CHECK(edgeSweep(A,B).status==Status::Miss);
}
static void tipAndScore(){
    const V x{1,0,0},z{0,0,1};
    const EdgeBlade a{{{{0,0,0},{}},z*13.,z*90.},x};
    // Opposing tips overlap axially by one cm. The exact combined
    // half-width there is (2 + 1) / 13 of the width at the shoulder.
    for(int fps:{15,30,60,120,240}){
        bool contact=false;
        for(int frame=0;frame<fps;++frame){
            const double dt=1./fps;
            const V start{8.-100.*frame*dt,0,179};
            const EdgeBlade b{{{start,{-100.*dt,0,0}},start-z*13.,start-z*90.},x};
            auto h=edgeSweep(a,b,{dt});
            if(h.status==Status::Miss)continue;
            CHECK(h.status==Status::Impact);
            CHECK(std::abs((frame+h.time)*dt-(8.-3.*1.7/13.)/100.)<.00002);
            CHECK(h.alongA>.98&&h.alongB>.98);
            contact=true;break;
        }
        CHECK(contact);
    }
    Hit h{};h.status=Status::Impact;h.closing=1.;h.normal=x*(-1.);
    double last=101.;
    for(int angle=0;angle<=90;angle+=5){
        EdgeBlade blade=a;blade.rod.m.travel=x;
        blade.edge=rotate(x,z,angle*std::acos(-1.)/180.);
        auto q=scoreEdge(blade,h,false);
        CHECK(q.quality<last);
        if(!angle)CHECK(q.quality>99.99);
        if(angle==90)CHECK(q.quality<.001);
        last=q.quality;
    }
}
int main(){
    aligned();tipAndScore();
    for(auto& clip:samples)for(auto& row:clip)
        for(V* v:{&row.g,&row.x,&row.y,&row.z})
            CHECK(std::cin>>v->x>>v->y>>v->z);
    for(double degrees:{-15.,-10.,-5.,0.,5.,10.,15.}){
        for(int m=0;m<2;++m)sumA[m]=nA[m]=0;
        roll=degrees*std::acos(-1.)/180.;
        windows=entries=inside=misses=uncertain=total=probes=witness=splitLost=0;
        for(int i=0;i<3;++i)score[i]=counted[i]=0;
        for(int i=0;i<3;++i)for(int j=0;j<3;++j)
            for(int y=90;y<=210;y+=20)for(int x=-60;x<=60;x+=15)
                for(int s=-6;s<=6;++s){validation=s%3==0;replay(i,j,{double(x),double(y),0.},s*.015);}
        std::printf("A roll %.0f: %d windows %d segments %d hits %d overlaps %d witnesses %d misses %d unresolved %d lost splits, scores %.2f %.2f %.2f\n",
            degrees,windows,total,entries,inside,witness,misses,uncertain,splitLost,
            score[0]/counted[0],score[1]/counted[1],score[2]/counted[2]);
        std::printf("steel-fit %.0f %.5f %.5f\n",degrees,sumA[0]/nA[0],sumA[1]/nA[1]);
        CHECK(entries>100&&!misses&&!uncertain&&!splitLost);
    }
}
