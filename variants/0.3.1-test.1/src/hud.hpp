#pragma once
#include "host.hpp"
#include "arcade.hpp"
#include <mutex>
#include <atomic>
#include <optional>

namespace ks {
struct Panel {
    std::string hint,title,kicker,footer;
    std::array<std::string,4> rows;
    int count=0,choice=0;
    float fade=0;
    bool hotel=true;
    std::optional<Arcade> arcade;
};
// The VISE HUD runs on the render thread. Only pass it a copy of display
// state, never entity handles, native calls or references to live gameplay.
class Hud {
    std::mutex mutex;
    Panel display;
    uint64_t published=0;
public:
    std::atomic<uint64_t> lastFrame{0}, lastBlack{0};
    void publish(const Panel& p,uint64_t now) {
        std::lock_guard<std::mutex> guard(mutex);
        display=p;
        published=now;
    }
    bool ready(uint64_t now) const {
        auto frame=lastFrame.load();
        return frame && frame+650>=now;
    }
    void draw(const vise_draw_api_v1& d) {
        if(!d.draw_rect || !d.draw_text || d.viewport_height<100 || d.viewport_width<100) return;
        const auto time=GetTickCount64();
        lastFrame=time;
        Panel p;
        {
            std::lock_guard<std::mutex> guard(mutex);
            if(time>published+850) return;
            p=display;
        }
        if(p.arcade) {p.arcade->draw(d);return;}
        if(p.fade>0) {
            d.draw_rect(d.ctx,0,0,d.viewport_width,d.viewport_height,0,0,0,p.fade,0);
            if(p.fade>=1) lastBlack=time;
            return;
        }
        if(!p.count && p.hint.empty()) return;
        float s=std::min(d.viewport_height/1080.f,d.viewport_width/1280.f);
        const float x=d.viewport_width*.053f;
        const float y=d.viewport_height*.163f;
        const uint32_t accent=p.hotel?0xffd559:0xa1f3cc;
        auto channel=[](unsigned c,int shift){return float((c>>shift)&255)/255.f;};
        auto rect=[&](float dx,float dy,float w,float h,unsigned color,float alpha=1.f) {
            d.draw_rect(d.ctx,x+dx*s,y+dy*s,w*s,h*s,channel(color,16),channel(color,8),
                        channel(color,0),alpha,8*s);
        };
        auto text=[&](float dx,float dy,const std::string& value,float size,unsigned color,bool strong=false) {
            vise_str_view_t str{value.c_str(),value.size()};
            float r=channel(color,16),g=channel(color,8),b=channel(color,0);
            if(d.size>=offsetof(vise_draw_api_v1,measure_text_px)+sizeof d.measure_text_px && d.draw_text_px)
                d.draw_text_px(d.ctx,x+dx*s,y+dy*s,str,size*s,strong?2:0,r,g,b,1,0);
            else d.draw_text(d.ctx,x+dx*s,y+dy*s,str,size*s/18.f,r,g,b,1,0);
        };
        constexpr uint32_t ink=0x112727;
        if(!p.count) {
            rect(0,0,530,61,ink,.94f);
            rect(0,0,6,61,accent);
            text(22,15,p.hint,23,0xffffff,true);
            return;
        }
        rect(0,0,508,180+59.f*p.count,ink,.965f);
        text(24,18,p.kicker,20,accent,true);
        text(22,47,p.title,34,0xffffff,true);
        for(int i=0;i<p.count;++i) {
            bool selected=p.choice==i;
            float row=105.f+i*59.f;
            rect(15,row,478,52,selected?accent:0x254140);
            text(28,row+10,p.rows[i],24,selected?ink:0xffffff,selected);
        }
        text(22,120+59.f*p.count,p.footer,20,0xd2e5dd);
    }
};
}
