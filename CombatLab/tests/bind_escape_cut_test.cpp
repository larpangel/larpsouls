#include "larpsouls/blade_bind.hpp"
#include "larpsouls/gameplay_cut.hpp"
#include <cassert>
#include <cstdio>
#include <random>
#include <vector>
#include <cmath>
using namespace larpsouls::combat::bind;
namespace gc=larpsouls::combat::gameplay_cut;
namespace cg=larpsouls::contact;

struct Outcome{int p,e;Result result;};
Outcome replay(int cps,int fps,int seed) {
    const double d=1.4;
    Contest c; assert(c.start(0.,d,6.5,seed,false,fps?1./fps:0.));
    auto q=[&](double t){return fps?std::ceil(t*fps-1e-10)/fps:t;};
    for(double t=(seed+.5)/1000/cps;t<d;t+=1./cps) {
        c.edge(true,q(t));c.edge(false,q(t+.04));
    }
    c.update(d+1.);
    return {c.player,c.enemy,c.result};
}
cg::Rod rod(cg::V a,cg::V b,double r){return {{a,{}},a,b,r};}
int main(){
    int masks=0;
    for(unsigned held=0;held<512;++held)for(unsigned next=0;next<512;++next){
        EscapeKeys k;k.reset(std::uint16_t(held));
        assert(k.update(std::uint16_t(next))==((next&~held)!=0));
        assert(!k.update(std::uint16_t(next)));
        assert(!k.update(0));
        assert(k.update(std::uint16_t(next))==(next!=0));
        ++masks;
    }
    int total=0,changes=0;
    for(int cps:{5,6,7,8,9,10,11,12,14})for(int fps:{15,30,60,120,240})for(int seed=0;seed<1000;++seed){
        auto a=replay(cps,0,seed),b=replay(cps,fps,seed);
        assert(a.e==b.e);
        changes+=a.result!=b.result;
        ++total;
    }
    // At most one genuine late press can reconcile; holding or duplicate callbacks never count.
    Contest late;assert(late.start(0.,1.4,5.,0,false,1./60));
    assert(late.edge(true,1.401));assert(!late.edge(true,1.402));assert(!late.edge(false,1.405));
    assert(!late.edge(true,1.410));late.update(1.42);assert(late.result!=Result::Running);
    Contest cap;assert(cap.start(0.,1.4,5.,0));
    for(int i=0;i<100;++i){cap.edge(true,i*.01);cap.edge(false,i*.01+.001);}
    assert(cap.player==1+int(std::floor(1.4/.085)));
    assert(cap.result==Result::Running);cap.cancel();assert(cap.result==Result::Cancelled);
    auto blade=rod({0,0,0},{100,0,0},1);
    auto graze=gc::rate(blade,rod({114,0,-10},{114,0,10},10));
    auto clean=gc::rate(blade,rod({95,0,-10},{95,0,10},10));
    auto deep=gc::rate(blade,rod({50,0,-10},{50,0,10},20));
    assert(graze.grade==gc::Grade::Graze&&clean.grade==gc::Grade::Clean&&deep.grade==gc::Grade::Deep);
    assert(graze.multiplier<=clean.multiplier&&clean.multiplier<=deep.multiplier);
    assert(gc::rate(blade,rod({50,0,0},{50,0,0},-1)).grade==gc::Grade::Unmeasured);
    std::mt19937_64 rng(0xC07B1ADE);std::uniform_real_distribution<double> p(-100,100),r(1,35),translate(-1000,1000);
    int cuts=0;double maxerror=0.;
    for(int i=0;i<10000;++i){
        cg::V a{p(rng),p(rng),p(rng)},b{p(rng),p(rng),p(rng)},x{p(rng),p(rng),p(rng)},y{p(rng),p(rng),p(rng)};
        auto B=rod(a,b,r(rng)/4),T=rod(x,y,r(rng));const auto q=gc::rate(B,T);
        const auto rev=gc::rate(rod(b,a,B.radius),T);
        assert(std::abs(rev.multiplier-q.multiplier)<1e-5);
        cg::V v{translate(rng),translate(rng),translate(rng)};
        const auto shifted=gc::rate(rod(a+v,b+v,B.radius),rod(x+v,y+v,T.radius));
        assert(std::abs(shifted.coverage-q.coverage)<1e-5);
        int n=0;constexpr int N=2048;const double rad=B.radius+T.radius+3.;
        for(int j=0;j<N;++j){auto P=a+(b-a)*((j+.5)/N);auto e=P-cg::segments(P,P,x,y).b;n+=e.dot(e)<=rad*rad;}
        const double error=std::abs(q.coverage-double(n)/N);maxerror=std::max(maxerror,error);
        assert(error<=2./N&&q.multiplier>=.25&&q.multiplier<=1.);
        ++cuts;
    }
    std::printf("escape masks=%d quantized comparisons=%d winner changes=%d cut checks=%d max coverage error=%.6f\n",masks,total,changes,cuts,maxerror);
}
