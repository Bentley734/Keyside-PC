#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <game_ui.hpp>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>

namespace ks {
inline const vise_host_api_v1* host = nullptr;
inline vise_gameui_api_v1 ui{};
struct Vec { float x,y,z; };
struct Ped { uint64_t lo,hi; };
inline void log(const char* msg) {
    if (!host || !host->log) return;
    char line[512];
    snprintf(line,sizeof line,"[Keyside] %s",msg);
    host->log(host->ctx,VISE_LOG_INFO,{line,strlen(line)});
}
inline bool within(Vec a,Vec b,float radius,float height=3.2f) {
    float dx=a.x-b.x, dy=a.y-b.y;
    return dx*dx+dy*dy<=radius*radius && std::abs(a.z-b.z)<=height;
}
struct Place {
    const char *id,*name,*area,*kind;
    int cost;
    Vec door,inside;
};
#include "catalog.inc"
constexpr size_t homeCount=std::size(homes), hotelCount=std::size(hotels);
inline constexpr size_t lentoIndex=[]() constexpr {
    for(size_t i=0;i<homeCount;++i)
        if(std::string_view(homes[i].id)=="key_lento") return i;
    return homeCount;
}();
static_assert(lentoIndex<homeCount,"Missing Key Lento listing");
inline std::string dollars(int64_t value) {
    if (value<0) return "Unavailable";
    auto s=std::to_string(value);
    for(int i=int(s.size())-3;i>0;i-=3) s.insert(i,",");
    return "$"+s;
}
}
