#pragma once
#include "arcade.hpp"
#include <cassert>

inline void testArcade() {
    ks::Arcade run;
    uint64_t time=1000;
    run.start(time);
    std::string captions;
    vise_draw_api_v1 canvas{};
    canvas.size=sizeof canvas;
    canvas.ctx=&captions;
    canvas.viewport_width=1280;canvas.viewport_height=720;
    canvas.draw_rect=[](void*,float x,float y,float w,float h,float,float,float,float a,float) {
        assert(x>=0 && y>=0 && w>0 && h>0 && x+w<=1280.01f && y+h<=720.01f && a>=0 && a<=1);
    };
    canvas.draw_text=[](void* ctx,float,float,vise_str_view_t s,float,float,float,float,float,int32_t) {
        static_cast<std::string*>(ctx)->append(s.data,s.len).push_back('\n');
    };
    auto has=[&](const char* text) {
        captions.clear();
        const auto snapshot=run;
        snapshot.draw(canvas);
        return captions.find(text)!=std::string::npos;
    };
    auto frames=[&](int n,ks::Keys k={}) {
        for(int i=0;i<n;++i) { time+=50;run.step(time,k); }
    };
    assert(has("Start"));
    ks::Keys playKey{},rightKey{};
    playKey.select=true;rightKey.right=true;
    frames(1,playKey);frames(30);
    assert(has("STAR  x1"));
    frames(1,rightKey);frames(21);
    assert(has("STAR  x2"));
    frames(1000);
    assert(has("WIPED OUT") && has("Race again"));
    frames(1,playKey);
    assert(!has("WIPED OUT") && has("SCORE\n0\n"));
}
