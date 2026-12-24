#pragma once
#include "input.hpp"

namespace ks {
// Self-contained so the HUD can render its own copy between script ticks.
class Arcade {
    static constexpr float boatY=705.f;
    static constexpr float laneX(int lane) { return 380.f+202.f*(lane-1); }
    struct Gate { float y; int buoy,star; };
    std::array<Gate,4> gates{};
    uint64_t last=0;
    uint32_t seed=1;
    int score=0,best=0,hull=3,streak=0,target=1,passed=0;
    float x=380,scroll=0,flash=0;
    bool playing=false;

    unsigned roll() {
        seed^=seed<<13;
        seed^=seed>>17;
        seed^=seed<<5;
        return seed;
    }
    void shuffle(Gate& gate) {
        gate.buoy=int(roll()%3);
        gate.star=(gate.buoy+1+int(roll()%2))%3;
    }
    void reset(uint64_t time) {
        last=time;
        seed=uint32_t(time)|1u;
        score=streak=passed=0;
        hull=3; target=1; x=laneX(target); scroll=flash=0;
        // First star lines up with the boat. The next buoy teaches steering.
        gates={{{364,0,1},{140,1,2},{-84,2,0},{-308,0,2}}};
    }
public:
    void start(uint64_t time) {
        reset(time);
        playing=false;
    }
    void step(uint64_t time,const Keys& k) {
        // Suspend instead of simulating a backlog after a load or focus loss.
        const float dt=time>last ? float(std::min<uint64_t>(time-last,100))*.001f : 0.f;
        last=time;
        if(!playing) {
            if(k.select) {reset(time);playing=true;}
            return;
        }
        target=std::clamp(target+int(k.right)-int(k.left),0,2);
        const float travel=dt*1600.f;
        x+=std::clamp(laneX(target)-x,-travel,travel);
        const float drift=dt*(216.f+std::min(passed,24)*6.f);
        scroll=std::fmod(scroll+drift,96.f);
        flash=std::max(0.f,flash-dt);
        for(auto& g:gates) {
            const float prev=g.y;
            g.y+=drift;
            // Resolve exactly once at the bow, even if a tick spans the line.
            if(prev<boatY-28 && g.y>=boatY-28) {
                ++passed;
                if(std::abs(x-laneX(g.buoy))<45.f) {
                    flash=.42f;
                    streak=0;
                    g.buoy=-1;
                    if(--hull==0) {playing=false;return;}
                } else {
                    if(std::abs(x-laneX(g.star))<58.f) {
                        streak=std::min(5,streak+1);
                        score+=10*streak;
                        g.star=-1;
                    } else streak=0;
                    ++score;
                    best=std::max(best,score);
                }
            }
            if(g.y>902) {g.y-=896;shuffle(g);}
        }
    }

    void draw(const vise_draw_api_v1& d) const {
        if(!d.draw_rect || !d.draw_text || d.viewport_width<100 || d.viewport_height<100) return;
        const float s=std::min(d.viewport_width/820.f,d.viewport_height/1000.f);
        const float ox=d.viewport_width*.5f-380*s,oy=d.viewport_height*.5f-472*s;
        constexpr unsigned ink=0x101a3b,ice=0xe7fffb,mint=0x61f5cd,gold=0xffda52,red=0xff5366;
        auto ch=[](unsigned c,int i){return float((c>>i)&255u)/255.f;};
        auto box=[&](float l,float t,float w,float h,unsigned c,float r=0.f,float a=1.f) {
            d.draw_rect(d.ctx,ox+l*s,oy+t*s,w*s,h*s,ch(c,16),ch(c,8),ch(c,0),a,r*s);
        };
        auto label=[&](float l,float t,const std::string& value,float px,unsigned c) {
            const vise_str_view_t v{value.c_str(),value.size()};
            const float r=ch(c,16),g=ch(c,8),b=ch(c,0);
            if(d.size>=offsetof(vise_draw_api_v1,measure_text_px)+sizeof d.measure_text_px && d.draw_text_px)
                d.draw_text_px(d.ctx,ox+l*s,oy+t*s,v,px*s,VISE_TEXT_WEIGHT_BOLD,r,g,b,1,VISE_TEXT_ALIGN_CENTER);
            else d.draw_text(d.ctx,ox+l*s,oy+t*s,v,px*s/18.f,r,g,b,1,VISE_TEXT_ALIGN_CENTER);
        };
        auto star=[&](float cx,float cy) {
            box(cx-31,cy-31,62,62,gold,31,.18f);
            box(cx-5,cy-23,10,40,gold,3);
            box(cx-10,cy-14,20,30,gold,2);
            box(cx-23,cy-8,46,10,gold,2);
            box(cx-16,cy,32,12,gold);
            for(float sign:{-1.f,1.f}) box(cx+sign*12-5,cy+9,10,12,gold,2);
            box(cx-6,cy-9,9,8,ice,2);
        };
        auto buoy=[&](float cx,float cy) {
            box(cx-31,cy+9,62,15,ink,8,.55f);
            box(cx-15,cy-18,30,37,red,6);
            box(cx-15,cy-6,30,11,ice);
            box(cx-23,cy+10,46,10,red,4);
            box(cx-6,cy-26,12,10,gold,3);
        };
        d.draw_rect(d.ctx,0,0,d.viewport_width,d.viewport_height,.015f,.025f,.07f,.83f,0);
        box(-5,-5,770,954,mint,26);
        box(0,0,760,944,ink,22);
        // Deep water, scrolling channel markers and foam.
        box(20,112,720,734,0x0b6484);
        box(68,112,624,734,0x0a4367);
        box(279,112,202,734,0x0a4e72);
        for(float y=119+scroll;y<828;y+=96) {
            for(float edge:{46.f,714.f}) box(edge-6,y,12,18,mint,4);
            for(float edge:{279.f,481.f}) box(edge-2,y,4,18,ice,2,.38f);
        }
        for(int i=0;i<27;++i) {
            const float y=118+std::fmod(i*79.f+scroll*7.5f,720.f);
            box(80.f+float(i*137%575),y,13.f+float(i%4)*6,4,mint,2,.24f);
        }
        for(const auto& g:gates) if(g.y>=82 && g.y<877) {
            if(g.star>=0) star(laneX(g.star),g.y);
            if(g.buoy>=0) buoy(laneX(g.buoy),g.y);
        }
        // Stepped speedboat hull, split windshield and twin wakes.
        for(int i=0;i<6;++i) {
            const float offset=21+5.f*i, y=boatY+33+14.f*i+std::fmod(scroll,12.f);
            for(float sign:{-1.f,1.f}) box(x+sign*offset-7,y,14,9,ice,3,.85f-.12f*i);
        }
        box(x-26,boatY-20,58,76,ink,16,.7f);
        box(x-11,boatY-48,22,32,ice,9);
        box(x-21,boatY-35,42,68,ice,12);
        box(x-26,boatY-13,52,55,ice,7);
        box(x-15,boatY-28,30,66,flash>0?red:gold,4);
        box(x-17,boatY-6,34,18,ink,4);
        box(x-12,boatY-3,9,7,mint,2);
        box(x-10,boatY+28,20,20,ink,3);
        if(flash>0) box(20,112,720,734,red,0,flash*.5f);
        if(playing && streak) label(380,795,"STAR  x"+std::to_string(streak),28,gold);
        box(12,35,736,77,ink);
        box(12,846,736,70,ink);
        label(139,29,"TIDE RUN",47,red);
        label(136,25,"TIDE RUN",47,gold);
        label(341,17,"SCORE",22,mint); label(341,45,std::to_string(score),36,ice);
        label(499,17,"BEST",22,mint);  label(499,45,std::to_string(best),36,ice);
        label(653,17,"HULL",22,mint);
        for(int i=0;i<3;++i) box(596+40.f*i,56,34,20,i<hull?red:0x344563,5);
        label(380,877,"D-pad / Arrow keys   Steer          B / Esc   Exit",26,ice);
        if(!playing) {
            const bool over=hull==0;
            box(72,253,616,374,ink,24,.97f);
            label(380,282,over?"WIPED OUT":"RACE THE CHANNEL",48,over?red:ice);
            if(over) {
                label(380,370,"Score   "+std::to_string(score),42,gold);
                label(380,438,"Best   "+std::to_string(best),30,ice);
            } else {
                star(164,393); buoy(164,465);
                label(412,374,"Chain stars for up to 5x points",28,gold);
                label(412,446,"Dodge the red buoys",28,ice);
            }
            box(126,522,508,74,mint,14);
            label(380,539,over?"A / Enter     Race again":"A / Enter     Start",32,ink);
        }
    }
};
}
