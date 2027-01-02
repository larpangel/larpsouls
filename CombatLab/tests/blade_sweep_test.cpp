#include "larpsouls/blade_sweep.hpp"
#include <array>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <vector>

using namespace larpsouls::combat::blade;
static unsigned checks=0;
static void check(bool v,const char* what) {
    ++checks;
    if (!v) { std::cerr<<"FAIL: "<<what<<'\n'; std::exit(1); }
}
static bool near(double a,double b) {return std::abs(a-b)<1.e-9;}
struct Vec { double x,y; };
static Vec point(double t,double r,double velocity,double angular_speed) {
    const double yaw=-2.3+angular_speed*t;
    return {velocity*t+r*std::cos(yaw),r*std::sin(yaw)};
}
static double distance_to_segment(Vec p,Vec a,Vec b) {
    const double x=b.x-a.x,y=b.y-a.y;
    const double k=std::clamp(((p.x-a.x)*x+(p.y-a.y)*y)/(x*x+y*y),0.,1.);
    return std::hypot(p.x-a.x-k*x,p.y-a.y-k*y);
}
static void run(double frame_seconds,double phase_offset,double duration,
                double open,double close,double velocity,double angular_speed) {
    constexpr double radius=5.;
    // Dense synthetic targets at physically intersected blade centerline
    // locations, placed near the outer edge and also at the blade root.
    std::vector<Vec> targets;
    for(int i=0;i<=32;++i) {
        const double t=duration*(open+(close-open)*i/32.);
        for(double r:{13.,42.,90.}) targets.push_back(point(t,r,velocity,angular_speed));
    }
    // True pre/post-window positions need not be disjoint from the active
    // path. Only retain positions robustly separated from it.
    std::vector<Vec> rejected;
    for(double t:{0.,duration*.04,duration*.92,duration}) {
        const auto p=point(t,90.,velocity,angular_speed);
        double best=1.e10;
        for(int i=0;i<=2000;++i) {
            const double s=duration*(open+(close-open)*i/2000.);
            best=std::min(best,distance_to_segment(p,point(s,13.,velocity,angular_speed),
                                                       point(s,90.,velocity,angular_speed)));
        }
        if(best>radius+2.) rejected.push_back(p);
    }
    std::vector<bool> hit(targets.size(),false);
    double previous=0.;
    double clipped_total=0.;
    unsigned frame=0;
    while(previous<duration) {
        // Small reproducible jitter and arbitrary frame phase (not aligned
        // with the active edges). Same code path as runtime helper.
        const double nominal=frame==0?phase_offset:frame_seconds*(frame%2==0?.83:1.17);
        const double current=std::min(duration,previous+nominal);
        if(auto s=clip(previous/duration,current/duration,open,close)) {
            const double a=previous+(current-previous)*s->begin;
            const double b=previous+(current-previous)*s->end;
            check(a>=duration*open-1.e-9&&b<=duration*close+1.e-9,"not outside active interval");
            clipped_total+=b-a;
            check(continuous(current-previous,std::abs(velocity*(current-previous)),
                 std::abs(angular_speed*(current-previous))),"valid motion accepted");
            const double bound=(std::abs(velocity)+90*std::abs(angular_speed))*(b-a);
            const int n=subdivisions(bound,radius);
            check(n>0&&n<=max_steps,"bounded query count");
            check(bound/n<=radius*.5+1.e-9,"half radius bound");
            for(int i=0;i<=n;++i) {
                const double t=a+(b-a)*i/n;
                const Vec base=point(t,13.,velocity,angular_speed);
                const Vec tip=point(t,90.,velocity,angular_speed);
                for(std::size_t j=0;j<targets.size();++j)
                    if(distance_to_segment(targets[j],base,tip)<=radius) hit[j]=true;
                for(const auto &p:rejected)
                    check(distance_to_segment(p,base,tip)>radius,"no pre/post-window hit");
            }
        }
        previous=current;
        ++frame;
    }
    check(near(clipped_total,duration*(close-open)),"whole active window sampled");
    for(bool found:hit)check(found,"moving blade centerline target covered");
}
int main() {
    const double nan=std::numeric_limits<double>::quiet_NaN();
    check(near(extended_tip(13.,90.,1.),90.),"original blade at multiplier 1");
    check(near(extended_tip(13.,90.,1.2),105.4),"extend from blade base, not grip");
    check(near(extended_tip(13.,90.,.8),74.6),"shortened test blade");
    check(near(reach_scale(nan),1.)&&near(reach_scale(4.),1.6),"invalid and capped reach");
    check(near(hit_radius(nan),5.)&&near(hit_radius(99.),15.)&&near(hit_radius(0.),3.),"radius validation");
    check(near(reach_extension(77.,1.,1.2,6.5,5.),16.9),"enemy commit/contact extends by same physical change");
    check(!clip(0,.1,.2,.5),"pre-windup");
    check(!clip(.5,.7,.2,.5),"post-recovery");
    check(!clip(.1,.2,.2,.5),"touch open without duration");
    check(!clip(.4,.4,.2,.5),"paused");
    check(!clip(.4,.3,.2,.5),"rewind");
    check(!clip(nan,.3,.2,.5),"non-finite timestamp");
    check(!clip(.1,.3,.5,.2),"inverted window");
    check(!clip(.1,.3,-.1,.2),"invalid open");
    check(!clip(.1,1.1,.2,.5),"invalid frame");
    const auto begin=clip(.1,.3,.2,.5);
    check(begin&&near(begin->begin,.5)&&near(begin->end,1.),"entry clip");
    const auto end=clip(.4,.6,.2,.5);
    check(end&&near(end->begin,0.)&&near(end->end,.5),"exit clip");
    const auto whole=clip(.1,.6,.2,.5);
    check(whole&&near(whole->begin,.2)&&near(whole->end,.8),"both boundaries in one frame");
    check(subdivisions(0,5)==1,"stationary still samples");
    check(subdivisions(64,5)==26,"fast v4 tip travel");
    check(subdivisions(240,5)==96,"budget exact");
    check(subdivisions(240.001,5)==0,"budget exceeded");
    check(subdivisions(nan,5)==0,"non-finite travel");
    check(subdivisions(-1,5)==0,"negative travel");
    check(subdivisions(1,0)==0,"zero radius");
    check(continuous(.033,20,1.2),"ordinary sprinting cut");
    check(!continuous(.2,20,1.2),"hitch veto");
    check(!continuous(.033,151,.5),"teleport veto");
    check(!continuous(.033,20,2.1),"abrupt rotation veto");
    check(!continuous(nan,20,1.2),"invalid elapsed");
    for(double fps:{30.,60.,120.,144.})
        for(int shift=1;shift<=10;++shift)
            for(double velocity:{0.,300.,750.,-350.}) {
                const double frame=1./fps,offset=frame*shift/10.;
                run(frame,offset,.60,.34,.61,velocity,13.);
                run(frame,offset,.71,.28/.71,.38/.71,velocity,22.);
            }
    std::cout<<"blade_sweep_test: "<<checks<<" checks passed\n";
}
