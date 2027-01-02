#pragma once
#include "contact_geometry.hpp"
#include "sword_defense.hpp"
#include <vector>
#include <tuple>

namespace larpsouls::contact {
using Key=std::uint64_t;
enum class Kind { Wall, Shield, Steel, Body, Launch };
enum class Result { Rest, Arrest, Rebound, Glance, Bind, Displaced, Perfect, Block, Cut, Released };
struct Tuning {
    double minimumClosing=12;     // cm/s
    double bindSpeed=165;
    double glanceRatio=1.8;
    double advantage=1.55;
    double bindSeconds=.14;
    double tieSeconds=.0001;
    double maxKickDegrees=1.25;
    double cutBand=3;            // cm of surface proximity, only AFTER confirmed contact
    double fullEdge=18;          // cm of engaged blade
    double fullClosing=650;      // cm/s normal relative speed
    double chip=.10;             // fraction of authored damage

};
struct Action {
    Key owner=0,id=0;
    double stability=1;          // relative resistance about the grip
    bool attacking=true;
    bool braced=false;
    bool stopped=false;
    bool launched=false;
};
struct EdgeSpan {
    double from=0,to=0,cm=0;
};
// At first touch true penetration is zero. Measure the blade inside a thin
// surface band at that instant. No future poses or frame-end penetration.
// A capsule is convex, so the near region is one interval containing alongA.
inline EdgeSpan engagement(const Rod& blade,const Rod& body,const Hit& h,const Tuning& t={}){
    if(h.status!=Status::Impact||!(t.cutBand>0))return {};
    const V p=blade.m.at(blade.base,h.time),edge=blade.m.at(blade.tip,h.time)-p;
    const V a=body.m.at(body.base,h.time),b=body.m.at(body.tip,h.time);
    const double radius=blade.radius+body.radius+t.cutBand;
    auto inside=[&](double u){
        const V point=p+edge*u;
        const V delta=point-segments(point,point,a,b).b;
        return delta.dot(delta)<=radius*radius;
    };
    if(!inside(h.alongA))return {};
    auto boundary=[&](double outside){
        if(inside(outside))return outside;
        double within=h.alongA;
        for(int i=0;i<18;++i){
            double mid=(within+outside)*.5;
            if(inside(mid))within=mid;
            else outside=mid;
        }
        return within;
    };
    double lo=boundary(0),hi=boundary(1);
    return {lo,hi,(hi-lo)*edge.length()};
}
inline double cutMultiplier(const Hit& h,EdgeSpan span,const Tuning& t={}){
    if(h.status!=Status::Impact||!(h.closing>0&&h.closing>=t.minimumClosing)||
       !(t.fullEdge>0&&t.fullClosing>t.minimumClosing))return 0;
    const double width=sat(span.cm/t.fullEdge);
    const double drive=sat((h.closing-t.minimumClosing)/(t.fullClosing-t.minimumClosing));
    const double floorDamage=sat(t.chip);
    return floorDamage+(1-floorDamage)*width*width*(3-2*width)*drive;
}
struct Candidate {
    double at=0;                // absolute game seconds
    Kind kind=Kind::Steel;
    Key a=0,b=0;                // action IDs. b=0 for non-weapon targets
    Key target=0;               // stable object ID for walls, hurtboxes, shields
    Hit hit{};
    double facing=0;
    EdgeSpan edge{};
};
struct Decision {
    Candidate event;
    Result result=Result::Rest;
    bool stopA=false,stopB=false;
    double damage=0,hold=0,kick=0;
};
struct Guard {
    Key owner=0;
    combat::SwordDefense state;
    combat::SwordDefenseRules rules;
    bool canPay=true;
};
inline double support(const Action& action,double along){
    return std::clamp(action.stability,.1,10.)/(.25+sat(along));
}
// A response is an instruction for the host, never an impulse on a pawn.
// Only the existing deliberate guard can earn a perfect or reduced damage.
inline Decision classify(const Candidate& c,const Action& a,const Action* b,
                         Guard* guard,const Tuning& tuning){
    Decision d{c};
    const auto& h=c.hit;
    if(c.kind==Kind::Launch){d.result=Result::Released;return d;}
    if(h.status!=Status::Impact||h.closing<=0)return d;
    if(h.closing<tuning.minimumClosing){
        d.result=Result::Arrest;d.stopA=true;d.stopB=b!=nullptr;return d;
    }
    d.kick=tuning.maxKickDegrees*sat(h.closing/1800.);
    if(c.kind==Kind::Wall){d.result=Result::Rebound;d.stopA=true;return d;}
    if(c.kind!=Kind::Body&&guard&&guard->owner==c.target&&a.attacking&&guard->owner!=a.owner){
        const auto defense=guard->state.classify(c.at,c.facing,guard->rules);
        if(defense==combat::SwordDefenseResult::Perfect){
            guard->state.consume_perfect();
            d.result=Result::Perfect;d.stopA=true;return d;
        }
        if(defense==combat::SwordDefenseResult::Block&&guard->canPay){
            d.result=Result::Block;d.stopA=true;d.damage=guard->rules.block_multiplier;return d;
        }
    }
    if(c.kind==Kind::Shield){d.result=Result::Rebound;d.stopA=true;return d;}
    if(c.kind==Kind::Body){d.result=Result::Cut;d.stopA=true;d.damage=cutMultiplier(h,c.edge,tuning);return d;}
    if(!b)return d;
    if(!b->attacking&&!b->braced){
        d.result=Result::Displaced;d.stopB=true;return d;
    }
    if(h.sliding>h.closing*tuning.glanceRatio){
        d.result=Result::Glance;
        // Invalidate both original paths. Re-query a corrected slide next step.
        d.stopA=d.stopB=true;
        return d;
    }
    const double sa=support(a,h.alongA),sb=support(*b,h.alongB);
    if(std::max(sa,sb)>std::min(sa,sb)*tuning.advantage){
        d.result=Result::Displaced;d.stopA=sa<sb;d.stopB=sb<sa;return d;
    }
    d.stopA=d.stopB=true;
    if(h.closing<tuning.bindSpeed&&a.braced&&b->braced){
        d.result=Result::Bind;d.hold=tuning.bindSeconds;
    }else d.result=Result::Rebound;
    return d;
}

// Resolve one immutable candidate batch. Persist action flags across intervals.
// Call once per scene interval; stable identifiers must be unique and nonzero.
// Priority applies only inside a tiny tie bucket, never to all contacts in a frame.
inline std::vector<Decision> resolve(std::vector<Candidate> events,
        std::vector<Action>& actions,std::vector<Guard>& guards,const Tuning& tuning={}){
    auto find=[&](Key id)->Action*{
        for(auto& x:actions)if(x.id==id&&id)return &x;
        return nullptr;
    };
    events.erase(std::remove_if(events.begin(),events.end(),[](const Candidate& e){
        return !std::isfinite(e.at)||e.at<0;
    }),events.end());
    std::sort(events.begin(),events.end(),[](const Candidate& a,const Candidate& b){
        return a.at<b.at;
    });
    std::vector<Decision> out;
    for(auto first=events.begin();first!=events.end();){
        auto last=first+1;
        while(last!=events.end()&&last->at-first->at<=tuning.tieSeconds)++last;
        std::sort(first,last,[](const Candidate& a,const Candidate& b){
            return std::tie(a.kind,a.at,a.a,a.b,a.target)<std::tie(b.kind,b.at,b.a,b.b,b.target);
        });
        for(auto i=first;i!=last;++i){
            auto* a=find(i->a);
            auto* b=find(i->b);
            if(!a||a->stopped||!a->attacking||a->owner==i->target)continue;
            if(i->kind==Kind::Steel&&(!b||b->owner!=i->target||b->stopped))continue;
            if(i->kind==Kind::Launch&&a->launched)continue;
            Guard* guard=nullptr;
            for(auto& g:guards)if(g.owner==i->target){guard=&g;break;}
            Decision d=classify(*i,*a,b,guard,tuning);
            if(d.result==Result::Rest)continue;
            if(d.result==Result::Released)a->launched=true;
            if(d.stopA)a->stopped=true;
            if(d.stopB&&b)b->stopped=true;
            out.push_back(d);
        }
        first=last;
    }
    return out;
}

// Relative motion at the contacted point. Preserve tangential slip but
// remove inward motion. The host must re-sweep any remaining corrected arc.
inline V redirect(V relative,V outward,double restitution,double friction){
    V n=outward.unit();
    double vn=relative.dot(n);
    if(vn>=0||n.length()<.99)return relative;
    return (relative-n*vn)*(1-sat(friction))-n*(sat(restitution)*vn);
}

// A bounded contact-space target for the hand/IK layer, never a teleport.
// The caller supplies the obstacle's resolved contact-point displacement.
// Keep the blade at impact orientation, project translation along the contact
// plane, then withdraw. Re-query the proposed motion against other obstacles.
struct HandTarget {
    V grip,base,tip;
    bool constrained=false;
    bool disengage=false;
};
inline HandTarget constrain(const Rod& weapon,const Decision& d,bool second,
                            double elapsed,V surfaceDelta={},double armBudget=22){
    const Hit& h=d.event.hit;
    const V n=h.normal*(second?-1.:1.);
    const bool blocked=second?d.stopB:d.stopA;
    const auto pose=[&](double t,V shift,bool held,bool detach){
        return HandTarget{weapon.m.center(t)+shift,weapon.m.at(weapon.base,t)+shift,
                          weapon.m.at(weapon.tip,t)+shift,held,detach};
    };
    if(!blocked||h.status!=Status::Impact)return pose(1,{},false,false);
    if(!(elapsed>=0&&armBudget>0)||!surfaceDelta.finite()||n.length()<.99)
        return pose(h.time,{},true,true);
    const V remaining=weapon.m.travel*(1-h.time)-surfaceDelta;
    const V tangent=remaining-n*remaining.dot(n);
    const double slip=d.result==Result::Glance?.85:d.result==Result::Bind?0.:.12;
    const double retreat=d.result==Result::Bind?0.:
        std::min(9.,h.closing*elapsed*(d.result==Result::Glance?.025:.12));
    const double sink=d.result==Result::Cut?std::min(2.,h.closing*elapsed*.04):0.;
    const double slide=std::min(1.,8./std::max(1.,tangent.length()));
    const V correction=surfaceDelta+tangent*(slip*slide)+n*(retreat-sink);
    // If the grip cannot reach safely, break the action rather than extending
    // the arm or dragging the pawn by its wrist.
    if((correction-weapon.m.travel*(1-h.time)).length()>armBudget)
        return pose(h.time,{},true,true);
    return pose(h.time,correction,true,d.result==Result::Bind&&elapsed>=d.hold);
}

// Local camera attachment, analytic critically damped response to an impact.
// Offset in degrees, downstream of raw look input and gameplay aim.
struct Mount {
    V offset{},velocity{};
    void strike(V axis,double peak,double frequency=32.){
        if(!(frequency>0&&std::isfinite(peak)))return;
        velocity=velocity+axis.unit()*(std::clamp(peak,0.,2.)*frequency*std::exp(1.));
    }
    void advance(double dt,double frequency=32.,double cap=2.){
        if(!(dt>0&&frequency>0&&cap>0&&std::isfinite(dt)))return;
        V z=velocity+offset*frequency;
        double decay=std::exp(-frequency*dt);
        offset=(offset+z*dt)*decay;
        velocity=(velocity-z*(dt*frequency))*decay;
        if(offset.length()>cap){offset=offset.unit()*cap;velocity={};}
    }
};
} // namespace larpsouls::contact
