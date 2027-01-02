#include "larpsouls/armed_enemy.hpp"
#include <cstdio>
#include <cstdlib>

using namespace larpsouls::enemy;
static int checks = 0;
static void expect(bool ok, int line) {
    ++checks;
    if (!ok) {
        std::fprintf(stderr, "Armed enemy check failed on line %d\n", line);
        std::exit(1);
    }
}
#define CHECK(condition) expect((condition), __LINE__)

int main() {
    Rules r;
    Duel d;
    CHECK(r.valid());
    CHECK(d.stage(0) == Stage::Ready);
    CHECK(d.decide(r,0,1601,1,true) == Plan::Wait);
    CHECK(d.decide(r,0,149,1,true) == Plan::Pursue);
    CHECK(d.decide(r,0,100,1,false) == Plan::Pursue);
    CHECK(d.decide(r,0,100,.1,true) == Plan::Face);
    CHECK(d.decide(r,0,148,.85,true) == Plan::Strike);
    CHECK(!d.begin(0,.4,.2));
    CHECK(d.begin(0,.21,.36));
    CHECK(!d.begin(0,.21,.36));
    CHECK(d.stage(0) == Stage::Windup);
    CHECK(d.decide(r,0,100,1,true) == Plan::Wait);
    d.previous = .21;
    CHECK(d.stage(.21) == Stage::Active);
    CHECK(!d.accept(1,.209,110,215,true,true));
    CHECK(!d.accept(1,.36,110,215,true,true));
    CHECK(!d.accept(1,.21,110,215,true,false));
    CHECK(!d.accept(1,.21,110,215,false,true));
    CHECK(!d.accept(1,.21,216,215,true,true));
    CHECK(!d.accept(0,.21,110,215,true,true));
    CHECK(d.accept(1,.21,215,215,true,true));
    CHECK(!d.accept(1,.24,110,215,true,true));
    d.finish(r,1,true);
    CHECK(d.stage(1.84) == Stage::Stagger);
    CHECK(d.decide(r,1.8,120,1,true) == Plan::Wait);
    CHECK(!d.begin(1.84,.19,.32));
    CHECK(d.begin(1.85,.19,.32));
    CHECK(!d.accept(1,.2,110,215,true,true));
    d.previous = .32;
    CHECK(d.stage(2.3) == Stage::Recovery);
    d.finish(r,3,false);
    CHECK(d.decide(r,3.1,80,1,true) == Plan::Separate);
    CHECK(d.decide(r,3.1,130,1,true) == Plan::Face);
    CHECK(d.decide(r,3.3,130,1,true) == Plan::Strike);
    CHECK(!d.accept(2,.2,110,215,true,true));
    r.commit = r.limit+1;
    CHECK(!r.valid());
    r.commit = 148;
    for (int i=0; i<=1000; ++i) {
        const double t=i/1000.0;
        for (int j=0; j<2; ++j) {
            const double a=j==0?.21:.19;
            const double b=j==0?.36:.32;
            Duel x;
            CHECK(x.begin(0,a,b));
            x.previous=t;
            CHECK((x.stage(t)==Stage::Active)==(t>=a && t<b));
            CHECK(x.accept(1,t,120,215,true,true)==(t>=a && t<b));
            CHECK(!x.accept(1,t,120,215,true,true));
        }
    }
    for (int fps=15;fps<=240;++fps) {
        Duel x;
        CHECK(x.begin(0,.21,.36));
        int hits=0;
        for (int frame=1;frame<=fps;++frame) {
            const double t=double(frame)/fps;
            const auto section=larpsouls::combat::blade::clip(x.previous,t,x.open,x.close);
            if (section) {
                const double u=(section->begin+section->end)*.5;
                const double pos=x.previous+(t-x.previous)*u;
                if (x.accept(1,pos,140,215,true,true)) ++hits;
            }
            x.previous=t;
        }
        CHECK(hits==1);
    }
    std::printf("Armed enemy: %d checks passed\n",checks);
}
