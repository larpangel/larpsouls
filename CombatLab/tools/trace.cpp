#include "larpsouls/presets.hpp"
#include <fstream>
#include <iostream>

using namespace larpsouls::combat;
const char* label(EventKind k) {
    switch(k) {
        case EventKind::Started: return "windup started";
        case EventKind::ActiveOpened: return "active opened";
        case EventKind::ActiveClosed: return "active closed";
        case EventKind::Finished: return "recovery finished";
        case EventKind::Buffered: return "input buffered";
        case EventKind::BufferExpired: return "buffer cleared";
        case EventKind::BufferRejected: return "buffer rejected";
        case EventKind::Cancelled: return "cancelled";
    }
    return "unknown";
}
int main(int argc,char** argv) {
    if(argc!=3) {
        std::cerr<<"usage: trace techniques.csv preset_name\n";
        return 2;
    }
    std::ifstream file(argv[1]);
    const auto presets=read_presets(file);
    if(!presets.error.empty()){std::cerr<<presets.error<<'\n';return 1;}
    const auto it=presets.values.find(argv[2]);
    if(it==presets.values.end()){std::cerr<<"Unknown preset\n";return 1;}
    Timeline t;
    const auto& technique=it->second;
    if(t.request(technique)!=RequestResult::Started)return 1;
    t.advance(technique.windup_ms+technique.active_ms+technique.recovery_ms);
    std::cout<<"time_ms,event,action\n";
    for(const auto& event:t.take_events())
        std::cout<<event.at<<','<<label(event.kind)<<','<<event.action<<'\n';
    std::cout<<"# Stamina remaining: "<<t.stamina()/1000.0<<"/100\n";
    return 0;
}
