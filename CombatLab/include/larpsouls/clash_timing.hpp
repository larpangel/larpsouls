#pragma once
#include <algorithm>
#include <cmath>
namespace larpsouls::combat {
inline double clash_open(double open,double duration,int lead_ms) noexcept
{
    if(!std::isfinite(open)||!std::isfinite(duration)||open<0.||open>1.||duration<=0.)return open;
    return std::max(0.,open-std::clamp(lead_ms,0,250)/(1000.*duration));
}
}
