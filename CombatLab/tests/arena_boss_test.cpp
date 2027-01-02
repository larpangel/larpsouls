#include "larpsouls/arena_boss.hpp"
#include "larpsouls/armed_enemy.hpp"
#include <cassert>
#include <cstdio>
using namespace larpsouls::enemy::boss;
int main(){
    Cycle c;
    for(int rep=0;rep<100;++rep)for(unsigned i=0;i<5;++i){
        assert(c.peek()==static_cast<Move>(i));auto p=profile(c.peek());assert(p.duration>=.5&&p.duration<=3&&p.cooldown>=0&&p.damage>0);
        c.started();assert(c.current==static_cast<Move>(i));c.finished(false,true);
    }
    for(bool perfect:{false,true}){
        Cycle x;x.started();x.started();x.started();assert(x.current==Move::ComboA);x.finished(perfect,false);assert(x.peek()==Move::Skill);
    }
    Cycle x;x.started();x.started();x.started();x.finished(true,true);assert(x.peek()==Move::Skill);
    assert(profile(Move::Heavy).medium&&profile(Move::Heavy).duration>profile(Move::Normal).duration);
    assert(profile(Move::ComboA).cooldown<profile(Move::ComboB).cooldown&&profile(Move::ComboB).alternate);
    assert(profile(Move::Skill).charge&&profile(Move::Skill).medium&&charge_seconds>.5);
    assert(medium_open>0&&medium_close>medium_open&&medium_close<1);
    larpsouls::enemy::Duel d;larpsouls::enemy::Rules r;
    assert(d.begin(0,medium_open,medium_close));assert(!d.accept(d.serial,medium_open-.001,100,215,true,true));
    assert(d.accept(d.serial,medium_open+.001,100,215,true,true));assert(!d.accept(d.serial,medium_open+.002,100,215,true,true));
    r.stagger=2;d.finish(r,1,true);assert(d.stage(2.99)==larpsouls::enemy::Stage::Stagger&&d.stage(3)==larpsouls::enemy::Stage::Ready);
    std::puts("ARENA_BOSS_TEST_PASS");
}
