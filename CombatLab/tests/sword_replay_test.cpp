// Feed the temporary output of sword_orientation_audit.py on stdin.
// Run the production clash query against opposing recorded hand paths.
#include "larpsouls/steel_pair.hpp"
#include <array>
#include <cstdio>
#include <cstdlib>
#include <iostream>
using namespace larpsouls::contact;
#define CHECK(expr) do { if(!(expr)){std::printf("FAIL line %d\n",__LINE__);std::exit(1);} }while(false)

struct Pose { V g,x,y,z; };
struct Clip { double lo,hi,player,enemy; };
constexpr Clip moves[]={{.21,.36,.60,1.12},{.19,.32,.60,1.12},{.280/.98,.380/.98,.98,1.65}};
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
    return {origin+at(a.g,b.g),y.cross(z),y,z};
}
static Rod blade(Pose a,Pose b){
    const V s=a.x.cross(b.x)+a.y.cross(b.y)+a.z.cross(b.z);
    const double angle=std::atan2(s.length(),a.x.dot(b.x)+a.y.dot(b.y)+a.z.dot(b.z)-1.);
    const Motion m{a.g,b.g-a.g,angle<1e-9?V{0,0,1}:s.unit(),angle};
    Rod r{m,a.g+a.z*13.,a.g+a.z*90.,1.15};
    CHECK(r.valid()&&(m.at(r.tip,1.)-(b.g+b.z*90.)).length()<1e-5);
    return r;
}
static int windows=0,segmentsChecked=0,entries=0,overlaps=0,uncertain=0;
static int witnesses=0,misses=0,splitMisses=0;
static int sections[12][12]{};
static void replay(int i,int j,V origin,double shift){
    const auto a=moves[i],b=moves[j];
    // Stagger the centers of the two active windows in seconds.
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
        const auto A=blade(player(t),player(t+dt)),B=blade(enemy(t),enemy(t+dt));
        const auto c=clash(A,B,{dt}),d=clash(B,A,{dt});
        ++segmentsChecked;
        CHECK(c.hit.status==d.hit.status&&c.result==d.result);
        CHECK(c.hit.status!=Status::Invalid);
        if(c.hit.status==Status::Unresolved)++uncertain;
        if(c.hit.status==Status::Overlap){++overlaps;return;}
        // Independent time stepping, shared finite segment distance routine.
        for(int step=0;step<=32;++step){
            const double u=step/32.;
            const auto p=nearest(A,B,u);
            if((p.a-p.b).length()>2.30)continue;
            ++witnesses;
            if(c.hit.status!=Status::Impact||c.hit.time>u+1e-6)++misses;
            break;
        }
        if(c.result==Result::Rest)continue;
        ++entries;
        CHECK(std::abs(c.hit.time-d.hit.time)<1e-6);
        CHECK((c.hit.normal+d.hit.normal).length()<1e-5);
        CHECK(std::abs(c.retreatA-d.retreatB)<1e-4);
        const int u=std::min(11,int(12*c.hit.alongA)),v=std::min(11,int(12*c.hit.alongB));
        ++sections[u][v];
        const auto first=clash(A,B,{dt,0,.5});
        const auto second=clash(A,B,{dt,.5,1});
        if(first.result==Result::Rest&&second.result==Result::Rest)++splitMisses;
        return;
    }
}

// Construct perpendicular crossings at all 12 x 12 pairs, including
// placements not present in the sampled animation timing grid.
static void allStations(){
    for(int i=0;i<12;++i)for(int j=0;j<12;++j){
        const double u=(i+.5)/12,v=(j+.5)/12;
        const V a{-10,-(13+77*u),0},b{10,0,-(13+77*v)};
        const Rod A{{a,{20,0,0}},a+V{0,13,0},a+V{0,90,0},1.15};
        const Rod B{{b,{-20,0,0}},b+V{0,0,13},b+V{0,0,90},1.15};
        auto h=clash(A,B,{1./30});
        CHECK(h.result!=Result::Rest);
        CHECK(std::abs(h.hit.alongA-u)<1e-6&&std::abs(h.hit.alongB-v)<1e-6);
        CHECK(std::abs(h.hit.time-(20.-2.30)/40.)<1e-6);
    }
    std::puts("144/144 controlled station pairs passed");
}

// Parallel at one station. For equal, axis-aligned diamond sections the
// exact center separation at first touch is twice their support radius.
// The round proxy is invariant to twist. Count differences explicitly.
static void rollSweep(){
    int falsePositive=0,falseNegative=0;
    for(int i=0;i<12;++i){
        const double z=13+77*(i+.5)/12;
        const double w=z<=78?2.6-.9*(z-8)/70:1.7*(91-z)/13;
        const double h=z<=78?.8-.15*(z-8)/70:.65*(91-z)/13;
        for(double half:{w,h})for(int k=1;k<=60;++k){
            const double distance=k*.1;
            const Rod a{{{0,0,z},{}},{0,0,z},{0,0,z},1.15};
            const Rod b{{{distance,0,z},{}},{distance,0,z},{distance,0,z},1.15};
            const bool proxy=sweep(a,b).status!=Status::Miss;
            const bool mesh=distance<=2*half;
            falsePositive+=proxy&&!mesh;
            falseNegative+=!proxy&&mesh;
        }
    }
    std::printf("1440 aligned cross sections: proxy only %d, diamond only %d\n",falsePositive,falseNegative);
}
int main(){
    for(auto& clip:samples)for(auto& row:clip)
        for(V* v:{&row.g,&row.x,&row.y,&row.z})
            CHECK(std::cin>>v->x>>v->y>>v->z);
    for(int i=0;i<3;++i)for(int j=0;j<3;++j)
        for(int y=90;y<=210;y+=20)for(int x=-60;x<=60;x+=15)
            for(int s=-6;s<=6;++s)replay(i,j,{double(x),double(y),0.},s*.015);
    int pairs=0;
    for(const auto& row:sections)for(int count:row)pairs+=count>0;
    std::printf("windows %d, intervals %d, responses %d, paired zones %d/144, overlaps %d\n",
        windows,segmentsChecked,entries,pairs,overlaps);
    std::printf("witnesses %d, misses %d, unresolved %d, lost on split %d\n",
        witnesses,misses,uncertain,splitMisses);
    allStations();
    rollSweep();
    CHECK(windows>6000&&entries>100&&misses==0&&splitMisses==0&&uncertain==0);
}
