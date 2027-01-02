#pragma once
#include "contact_response.hpp"
#include <type_traits>

namespace larpsouls::contact {
// Per interval inputs use the same clock. Geometry and action IDs remain
// distinct so a new swing never inherits an old hit or a stopped trajectory.
struct Weapon {
    Key action=0;
    Rod shape;
    double from=0,to=1;
    double release=-1; // normalized projectile-release instant, or negative
    V forward{1,0,0};
};
struct Body { Key owner; Rod shape; V forward{1,0,0}; };
struct Obstacle { Key owner; Box shape; bool shield=false; V forward{1,0,0}; };
struct Frame {
    std::vector<Decision> decisions;
    int pairs=0, probes=0, rejected=0, overlaps=0;
    bool complete=true;
};
inline Frame simulate(double now,double seconds,const std::vector<Weapon>& weapons,
        const std::vector<Body>& bodies,const std::vector<Obstacle>& solids,
        std::vector<Action>& states,std::vector<Guard>& guards,const Tuning& tuning={}){
    Frame f;
    std::vector<Candidate> queue;
    auto state=[&](Key id)->const Action*{
        for(auto& s:states)if(s.id==id)return &s;
        return nullptr;
    };
    if(!(seconds>0&&seconds<=.125&&std::isfinite(now)&&now>=0)){
        f.complete=false;return f;
    }
    for(const auto& weapon:weapons){
        const auto* a=state(weapon.action);
        if(!a||!a->owner||!a->id||!weapon.shape.valid()||
           !(0<=weapon.from&&weapon.from<=weapon.to&&weapon.to<=1)){
            f.complete=false;return f;
        }
        if(a->stopped||!a->attacking)continue;
        if(weapon.release>=weapon.from&&weapon.release<=weapon.to)
            queue.push_back({now+seconds*weapon.release,Kind::Launch,a->id,0,0,{},0});
        auto collect=[&](const auto& shape,Kind kind,Key target,V forward,Key other=0){
            if(target==a->owner)return;
            auto h=sweep(weapon.shape,shape,{seconds,weapon.from,weapon.to});
            ++f.pairs;f.probes+=h.probes;
            if(h.status==Status::Invalid||h.status==Status::Unresolved){
                ++f.rejected;f.complete=false;return;
            }
            if(h.status==Status::Overlap){++f.overlaps;f.complete=false;return;}
            if(h.status!=Status::Impact)return;
            const V incoming=weapon.shape.m.center(h.time)-shape.m.center(h.time);
            const double facing=forward.unit().dot(incoming.unit());
            Candidate event{now+seconds*h.time,kind,a->id,other,target,h,facing};
            if constexpr(std::is_same_v<std::decay_t<decltype(shape)>,Rod>){
                if(kind==Kind::Body)event.edge=engagement(weapon.shape,shape,h,tuning);
            }
            queue.push_back(event);
        };
        for(const auto& s:solids)
            collect(s.shape,s.shield?Kind::Shield:Kind::Wall,s.owner,s.forward);
        for(const auto& b:bodies)collect(b.shape,Kind::Body,b.owner,b.forward);
        for(const auto& other:weapons){
            const auto* b=state(other.action);
            if(!b||b->stopped||a->id==b->id)continue;
            // Both blades remain real outside damage windows. Submit each
            // pair once if active intervals coincide. The first response
            // invalidates at least one path and suppresses mirrored events.
            if(b->attacking&&a->id>b->id&&weapon.from==other.from&&weapon.to==other.to)continue;
            collect(other.shape,Kind::Steel,b->owner,other.forward,b->id);
        }
    }
    // Uncertain predictions are diagnostics only. Never spend a guard or
    // award a hit from an incomplete frame.
    if(f.complete)f.decisions=resolve(queue,states,guards,tuning);
    return f;
}
} // namespace larpsouls::contact
