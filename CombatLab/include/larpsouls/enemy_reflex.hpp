#pragma once
#include "contact_geometry.hpp"
#include <cstdint>

namespace larpsouls::enemy {
// Clock starts at first sight of an actual attack, never on input or charge.
struct Reflex {
    std::uint64_t seen=0;
    double show=0,ready=0,end=0,next=0;
    bool pending=false;
    void cancel(){pending=false;}
    bool raised(double now)const{return pending&&now>=show&&now<end;}
    bool step(double now,std::uint64_t swing,bool free,bool visible,double range,
              double facing,double aim,double delay=.055){
        if(!free||!visible||!(range>=0&&range<=235&&facing>=.5&&aim>=.25)){
            cancel();return false;
        }
        if(pending&&(now>=end||swing!=seen))cancel();
        if(!pending&&swing&&swing!=seen&&now>=next){
            seen=swing;pending=true;
            show=now+delay;
            ready=show+.055;
            end=ready+.62;
            next=end+.32;
        }
        return pending;
    }
    // Clamp to the part of this exact pose interval with a raised guard.
    contact::Hit intercept(std::uint64_t swing,double now,double dt,double from,double to,
                           const contact::Rod& attack,const contact::Rod& defense)const{
        if(!pending||seen!=swing||!(dt>0&&dt<=.125))return {};
        const double start=now-dt;
        const double lo=std::max(from,(ready-start)/dt);
        const double hi=std::min(to,(end-start)/dt);
        if(!(lo<hi))return {};
        auto h=contact::sweep(attack,defense,{dt,lo,hi});
        if(h.status!=contact::Status::Impact||h.closing<=0)return {};
        return h;
    }
};
} // namespace larpsouls::enemy
