#include "larpsouls/technique.hpp"
#include "larpsouls/presets.hpp"
#include <sstream>
#include <fstream>
#include <cstdlib>
#include <iostream>
#include <random>
#include <string_view>

using namespace larpsouls::combat;
static int checks = 0;
void check(bool ok, std::string_view msg) {
    ++checks;
    if (!ok) { std::cerr << "FAIL: " << msg << '\n'; std::exit(1); }
}
bool same(const std::vector<Event>& a, const std::vector<Event>& b) {
    if (a.size()!=b.size()) return false;
    for (std::size_t i=0;i<a.size();++i)
        if (a[i].at!=b[i].at || a[i].kind!=b[i].kind || a[i].action!=b[i].action)
            return false;
    return true;
}

int main() {
    Technique basic{};
    Timeline t;
    check(t.request(basic)==RequestResult::Started,"attack begins");
    check(t.stamina()==stamina_points(82),"cost charged exactly once");
    check(!t.accept_hit(1),"windup cannot hit");
    check(t.advance(279) && t.phase()==Phase::Windup,"windup boundary before");
    check(t.advance(1) && t.phase()==Phase::Active,"active starts at 280");
    check(t.accept_hit(1) && !t.accept_hit(1) && t.accept_hit(2) && !t.accept_hit(0),"one valid hit per target");
    check(t.advance(100) && t.phase()==Phase::Recovery && !t.accept_hit(3),"active closes exactly");
    check(t.request(basic)==RequestResult::Busy,"buffer disabled");
    check(t.advance(330) && t.phase()==Phase::Ready,"recovery completes");
    check(t.stamina()==stamina_points(82),"no regeneration during attack");
    check(t.advance(500) && t.stamina()==stamina_points(92),"ready regeneration deterministic");
    check(t.advance(1000) && t.stamina()==stamina_points(100),"regen cap");
    auto e=t.take_events();
    check(e.size()==4 && e[0].kind==EventKind::Started && e[0].at==0 &&
          e[1].kind==EventKind::ActiveOpened && e[1].at==280 &&
          e[2].kind==EventKind::ActiveClosed && e[2].at==380 &&
          e[3].kind==EventKind::Finished && e[3].at==710,"all phase event times");
    check(t.take_events().empty(),"event draining");

    Technique buffer=basic; buffer.buffer_window_ms=100;
    Timeline b;
    check(b.request(buffer)==RequestResult::Started,"start buffer-enabled technique");
    check(b.advance(609) && b.request(basic)==RequestResult::Busy,"early buffer rejected");
    check(b.advance(1) && b.request(basic)==RequestResult::Buffered,"buffer at exact boundary");
    check(b.buffer_pending() && b.request(basic)==RequestResult::Busy,"one-entry queue");
    check(b.advance(100) && b.phase()==Phase::Windup && b.action()==2,"buffer starts exactly after recovery");
    check(b.stamina()==stamina_points(64),"buffer cost charged at start");
    check(b.advance(280) && b.accept_hit(1),"new attack clears hit memory");

    Timeline limited(Rules{stamina_points(30),0,0});
    check(limited.request(buffer)==RequestResult::Started,"low stamina starts valid attack");
    check(limited.advance(610) && limited.request(basic)==RequestResult::Buffered,"buffer defers affordability");
    check(limited.advance(100) && limited.phase()==Phase::Ready && !limited.buffer_pending(),"exhausted queue discarded");
    check(limited.request(basic)==RequestResult::Exhausted && limited.stamina()==stamina_points(12),"no double charge");
    auto le=limited.take_events();
    check(le.back().kind==EventKind::BufferRejected,"buffer rejection event");

    Timeline interrupt;
    check(interrupt.request(buffer)==RequestResult::Started && interrupt.advance(280),"interrupt setup");
    check(interrupt.cancel() && interrupt.phase()==Phase::Ready && !interrupt.accept_hit(4),"cancel shuts hitbox");
    check(!interrupt.cancel(),"ready cancellation does nothing");
    check(interrupt.stamina()==stamina_points(82),"no stamina refund");
    check(interrupt.advance(20) && interrupt.stamina()==stamina_points(82),"regen delay boundary");
    check(interrupt.advance(1) && interrupt.stamina()==stamina_points(82)+20,"regen begins after delay");
    Timeline queued;
    queued.request(buffer); queued.advance(610); queued.request(basic);
    check(queued.cancel() && !queued.buffer_pending() && queued.advance(1000) && queued.action()==1,"interrupt clears queue");

    Timeline bad_rules(Rules{0,20,300});
    check(!bad_rules.configured() && bad_rules.request(basic)==RequestResult::Invalid && !bad_rules.advance(100) && bad_rules.stamina()==0,"invalid rules fail closed");
    Technique invalid=basic; invalid.active_ms=0;
    check(t.request(invalid)==RequestResult::Invalid,"zero active invalid");
    invalid=basic; invalid.cost=-1;
    check(t.request(invalid)==RequestResult::Invalid,"negative cost invalid");
    invalid=basic; invalid.buffer_window_ms=999;
    check(t.request(invalid)==RequestResult::Invalid,"buffer beyond recovery invalid");
    check(!t.advance(-1) && !t.advance(60001),"invalid time rejected");
    check(t.phase()==Phase::Ready && t.stamina()==stamina_points(100),"invalid inputs no mutation");

    // A frame hitch that spans the entire attack still records every boundary.
    Timeline hitch;
    check(hitch.request(basic)==RequestResult::Started && hitch.advance(1000),"large update crosses all boundaries");
    check(hitch.phase()==Phase::Ready && !hitch.accept_hit(1),"hitch cannot grant a retroactive hit");
    check(hitch.take_events().size()==4,"no lost boundary events");

    // Editable presets share the same validated technique model.
    std::ifstream preset_file("techniques.csv");
    auto presets=read_presets(preset_file);
    check(presets.error.empty() && presets.values.size()==3,"three creative profiles parse");
    check(presets.values.at("Glasswake_Measured").windup_ms==280,"editable values match");
    const std::string header="name,windup_ms,active_ms,recovery_ms,cost_points,buffer_window_ms\n";
    for(const auto& malformed : {
        "X,280,0,330,18,100\n", "X,280,100,330,-1,100\n",
        "X,280,100,330,101,100\n", "X,280,100,330,18,400\n",
        "X,280,100,330,18,100,extra\n","X,280,100,330,18\n",
        "X,280,100,330,18,100oops\n","X,280,100,330,18,100\nX,280,100,330,18,100\n",
        "X,280,100,330,2147483648,100\n","X,280,100,330,18,\n"}) {
        std::istringstream bad(header+malformed);
        auto rejected=read_presets(bad);
        check(!rejected.error.empty() && rejected.values.empty(),"invalid file rejected atomically");
    }
    std::istringstream crlf(header+"X,280,100,330,18,100\r\n");
    check(read_presets(crlf).values.size()==1,"Windows CRLF compatible");

    // Compare every run to a single tick over the same elapsed time.
    std::mt19937 rng(0xCAFE);
    for (int i=0;i<1000;++i) {
        Technique randomised{
            1+static_cast<Millis>(rng()%800),
            1+static_cast<Millis>(rng()%250),
            1+static_cast<Millis>(rng()%900),
            stamina_points(1+static_cast<int>(rng()%70)), 0};
        const Millis elapsed = 1+static_cast<Millis>(rng()%4000);
        Timeline whole, chunked;
        whole.request(randomised); chunked.request(randomised);
        whole.advance(elapsed);
        Millis remaining=elapsed;
        while (remaining>0) {
            const auto chunk=std::min<Millis>(remaining,1+rng()%80);
            chunked.advance(chunk); remaining-=chunk;
        }
        check(whole.phase()==chunked.phase() && whole.phase_remaining()==chunked.phase_remaining() &&
              whole.now()==chunked.now() && whole.stamina()==chunked.stamina() &&
              same(whole.take_events(),chunked.take_events()),"frame partition invariance");
    }
    std::cout << "PASS: " << checks << " checks including 1000 deterministic randomized timing comparisons\n";
}
