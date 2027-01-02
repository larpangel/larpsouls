#pragma once
#include <algorithm>
#include <cmath>
namespace larpsouls::regen {
// Real elapsed simulation time; only the portion of a tick beyond the last
// combat delay contributes. Caller commits the actual reflected HP written,
// conserving fractional healing even for integral health or float rounding.
struct Clock {
    bool initialized=false;
    double last=0.,combat=0.,credit=0.;
    void reset(double now) { initialized=true;last=combat=now;credit=0.; }
    void note(double now) {
        if(!std::isfinite(now))return;
        if(!initialized||now<last)reset(now);
        combat=std::max(combat,now);credit=0.;
    }
    double propose(double now,double hp,double maximum,double rate,double delay,bool whole) {
        if(!std::isfinite(now))return hp;
        if(!initialized||now<last){reset(now);return hp;}
        if(!std::isfinite(hp)||!std::isfinite(maximum)||hp<=0.||maximum<=0.){
            reset(now);return hp;
        }
        const double elapsed=std::max(0.,now-std::max(last,combat+std::clamp(delay,0.,15.)));
        last=now;
        if(!std::isfinite(rate)||!std::isfinite(delay)||rate<=0.||hp>=maximum){
            credit=0.;return hp;
        }
        const double cap=maximum-hp;
        credit=std::min(cap,credit+std::clamp(rate,0.,2.)*elapsed);
        const double available=std::max(0.,credit);
        const double offer=whole?std::floor(std::min(cap,available)+1.e-9):std::min(cap,available);
        return std::min(maximum,hp+offer);
    }
    void applied(double before,double after,double maximum){
        if(!std::isfinite(before)||!std::isfinite(after)||after<before||after>=maximum){credit=0.;return;}
        credit-=after-before;
    }
};
} // namespace larpsouls::regen
