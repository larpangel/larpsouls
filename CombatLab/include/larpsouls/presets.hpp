#pragma once
#include "larpsouls/technique.hpp"
#include <array>
#include <charconv>
#include <istream>
#include <string>
#include <string_view>
#include <unordered_map>

namespace larpsouls::combat {
using Presets = std::unordered_map<std::string, Technique>;
struct PresetResult { Presets values; std::string error; };

inline PresetResult read_presets(std::istream& in) {
    PresetResult result;
    const auto fail = [](std::string message) { return PresetResult{{},std::move(message)}; };
    std::string line;
    auto normalize=[](std::string& s){if(!s.empty() && s.back()=='\r')s.pop_back();};
    if(!std::getline(in,line)) return fail("Missing preset header");
    normalize(line);
    if(line!="name,windup_ms,active_ms,recovery_ms,cost_points,buffer_window_ms")
        return fail("Incorrect preset header");
    std::size_t row=1;
    while(std::getline(in,line)) {
        ++row;
        normalize(line);
        if(line.empty()) continue;
        if(line.size()>256 || result.values.size()>=100) return fail("Oversized preset table");
        std::array<std::string_view,6> fields;
        std::string_view view(line);
        for(std::size_t i=0;i<fields.size();++i){
            const auto comma=view.find(',');
            if(i<fields.size()-1 && comma==std::string_view::npos)
                return fail("Missing field at row "+std::to_string(row));
            if(i==fields.size()-1 && comma!=std::string_view::npos)
                return fail("Extra field at row "+std::to_string(row));
            fields[i]=view.substr(0,comma);
            if(comma!=std::string_view::npos) view.remove_prefix(comma+1);
        }
        const auto name=fields[0];
        if(name.empty() || name.size()>64 ||
           name.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_")!=std::string_view::npos)
            return fail("Invalid name at row "+std::to_string(row));
        std::array<int,5> numbers{};
        for(std::size_t i=0;i<numbers.size();++i) {
            const auto field=fields[i+1];
            if(field.empty()) return fail("Missing value at row "+std::to_string(row));
            const auto parsed=std::from_chars(field.data(),field.data()+field.size(),numbers[i]);
            if(parsed.ec!=std::errc{} || parsed.ptr!=field.data()+field.size())
                return fail("Invalid integer at row "+std::to_string(row));
        }
        Technique t{numbers[0],numbers[1],numbers[2],stamina_points(numbers[3]),numbers[4]};
        if(!valid(t) || t.cost>Rules{}.capacity) return fail("Out-of-range value at row "+std::to_string(row));
        if(!result.values.emplace(std::string(name),t).second) return fail("Duplicate name at row "+std::to_string(row));
    }
    if(!in.eof())return fail("Preset input read failed");
    if(result.values.empty())return fail("No techniques defined");
    return result;
}
} // namespace larpsouls::combat
