#pragma once
#include "listings.hpp"
#include "photos.hpp"
#include <objidl.h>
#include <gdiplus.h>
#include <vector>
#include <initializer_list>

namespace ks::art {
using namespace Gdiplus;
using Ink=uint32_t;
constexpr Ink sea=0x006958, night=0x103733, muted=0x486761, foam=0xf4f8f3,
    white=0xffffff, lime=0xc3fa8e, orange=0xff9469;
inline Color rgb(Ink value) {return Color(0xff000000|value);}
inline void mark(Graphics& g,int x,int y,int side) {
    const auto saved=g.Save();
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.TranslateTransform(float(x),float(y));
    g.ScaleTransform(side/256.f,side/256.f);
    LinearGradientBrush sky(Point(76,-1),Point(180,257),rgb(0x14b59a),rgb(0x005548));
    g.FillEllipse(&sky,2,2,252,252);
    SolidBrush sun(rgb(0xffbf77)),house(rgb(white)),water(rgb(lime)),key(rgb(sea));
    g.FillEllipse(&sun,152,43,55,55);
    const Point wall[]={{37,127},{128,53},{219,127},{193,127},{193,178},
                        {64,178},{64,127}};
    g.FillPolygon(&house,wall,int(std::size(wall)));
    g.FillEllipse(&key,106,103,44,44);
    const Point lock[]={{119,134},{137,134},{148,179},{108,179}};
    g.FillPolygon(&key,lock,int(std::size(lock)));
    GraphicsPath wave;
    wave.AddBezier(48,201,108,161,142,222,208,186);
    wave.AddBezier(208,186,155,249,101,188,48,201);
    g.FillPath(&water,&wave);
    g.Restore(saved);
}
class Canvas {
    Graphics& g;
    Photos& photos;
public:
    Canvas(Graphics& graphics, Photos& pics):g(graphics),photos(pics) {
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
    }
    void box(int x,int y,int w,int h,Ink ink,int radius=0) {
        SolidBrush b(rgb(ink));
        if(!radius) {g.FillRectangle(&b,x,y,w,h);return;}
        int d=radius*2;
        GraphicsPath p;
        p.AddArc(x,y,d,d,180,90);
        p.AddArc(x+w-d,y,d,d,270,90);
        p.AddArc(x+w-d,y+h-d,d,d,0,90);
        p.AddArc(x,y+h-d,d,d,90,90);
        p.CloseFigure(); g.FillPath(&b,&p);
    }
    void circle(int x,int y,int r,Ink ink) {
        SolidBrush b(rgb(ink));
        g.FillEllipse(&b,x-r,y-r,r*2,r*2);
    }
    void shape(Ink ink,std::initializer_list<Point> points) {
        SolidBrush b(rgb(ink));
        g.FillPolygon(&b,points.begin(),int(points.size()));
    }
    void line(int x,int y,int x1,int y1,float thickness,Ink ink) {
        Pen pen(rgb(ink),thickness); g.DrawLine(&pen,x,y,x1,y1);
    }
    void label(std::string s,int x,int y,int w,int px,Ink ink,bool bold=false,int align=0) {
        std::wstring t(s.begin(),s.end());
        SolidBrush b(rgb(ink));
        FontFamily family(L"Segoe UI");
        StringFormat f;
        f.SetFormatFlags(StringFormatFlagsNoWrap);
        f.SetAlignment(align==1?StringAlignmentCenter:align==2?StringAlignmentFar:StringAlignmentNear);
        f.SetLineAlignment(StringAlignmentCenter);
        const int h=px*2;
        for(int fontSize=px;fontSize>=15;--fontSize) {
            Font font(&family,REAL(fontSize),bold ? FontStyleBold : FontStyleRegular,UnitPixel);
            RectF bounds;
            g.MeasureString(t.c_str(),-1,&font,PointF(0,0),&f,&bounds);
            if(bounds.Width>w && fontSize>15) continue;
            g.DrawString(t.c_str(),-1,&font,RectF(REAL(x),REAL(y-h/2),REAL(w),REAL(h)),&f,&b);
            return;
        }
    }
    void palm(int x,int y,int scale,Ink ink) {
        const auto old=g.Save(); g.TranslateTransform(float(x),float(y));
        g.ScaleTransform(scale*.01f,scale*.01f);
        shape(ink,{{-8,140},{-9,99},{-4,47},{0,0},{5,0},{3,69},{8,140}});
        for(int deg:{-72,-44,-16,12,45,76,102}){
            const auto s=g.Save(); g.RotateTransform(float(deg));
            shape(ink,{{0,0},{-10,-19},{-9,-41},{0,-61},{11,-70},
                       {6,-53},{6,-40},{0,-36},{5,-37},{3,-17}});
            g.Restore(s);
        }
        g.Restore(old);
    }
    // A small original travel-poster illustration. Not a photo of a property.
    void scene(const Place& home,int top,int height) {
        const auto save=g.Save();
        g.SetClip(Rect(0,top,512,height));
        g.TranslateTransform(0,float(top));
        g.ScaleTransform(1.f,height/240.f);
        bool cabin=std::string_view(home.kind)=="Cabin" || std::string_view(home.kind)=="Cottage";
        bool flat=std::string_view(home.kind)=="Apartment";
        bool villa=home.cost>=250000;
        Ink shade=cabin?0x705049:0xca7157;
        Ink sunlit=cabin?0xeaa677:0xffdfbb;
        LinearGradientBrush sky(Point(0,0),Point(0,239),rgb(villa?0x9087cb:0x74cfd2),rgb(villa?0xffaf88:0xffdaae));
        g.FillRectangle(&sky,0,0,512,240);
        circle(375,84,52,0xfff1b0);
        for(int i=0;i<19;++i){
            int h=(i*53)%48+20;
            box(i*29,170-h,26,h,0x6aa5a1);
        }
        box(0,160,512,81,0x238d86);
        for(int i=0;i<18;++i)box(i*79%470,164+17*i%69,35,2,0x8dccc0);
        palm(72,89,80,0x20655b); palm(441,101,72,0x23685c);
        box(62,211,393,11,0xfac39e);
        box(96,137,303,71,sunlit);
        box(99,146,298,9,shade);
        box(105,155,143,55,0x214f51);
        for(int x=107;x<242;x+=28) {
            box(x,158,25,48,0x488184);
            shape(0x85b7a3,{{x,158},{x+25,158},{x,188}});
        }
        box(263,156,44,55,shade);box(268,160,32,51,night);
        circle(293,188,2,orange);
        box(321,159,62,38,0x295b59);
        for(int x=333;x<382;x+=14)box(x,159,3,38,sunlit);
        if(flat || villa){
            int levels=flat ? 2 : 1;
            for(int i=0;i<levels;++i) {
                int y=87-i*54;
                box(146,y,226,58,sunlit);box(160,y+9,197,37,0x2a6267);
                for(int x=171;x<350;x+=31)box(x,y+9,5,37,0x96c6ae);
                box(128,y-5,260,9,0xffead0);
                box(128,y+4,260,4,shade);
                line(142,y+33,375,y+33,3,night);
                for(int x=143;x<375;x+=14) line(x,y+33,x,y+53,2,night);
            }
        } else {
            shape(shade,{{79,143},{143,86},{349,86},{418,143}});
            shape(sunlit,{{91,141},{177,81},{259,141}});
            shape(night,{{72,143},{177,70},{280,143},{262,143},{177,83},{91,143}});
            circle(177,117,11,0x20655b);
        }
        box(78,138,341,8,0xffecd4);
        for(int x:{96,248,305,388}) box(x,144,10,67,0xffefda);
        palm(28,57,136,night);palm(478,48,144,night);
        for(int x=0;x<=512;x+=23) if(x<121 || x>326)
            circle(x,230-x%17,16+x%13,x%2 ? night : 0x155349);
        box(0,229,512,11,night);
        g.Restore(save);
    }
    void button(int y,const std::string& s,bool active) {
        box(27,y,458,71,active?sea:0xe1ece6,18);
        label(s,41,y+34,430,30,active?white:night,true,1);
    }
    void render(const Listings& m) {
        box(0,0,512,1024,foam);
        box(0,0,512,100,night);
        mark(g,22,14,72);
        label("Keyside",102,48,210,42,white,true);
        label("Real Estate",316,53,171,26,lime,false,2);
        if(m.page==Page::Browse){
            label("Homes",24,151,279,55,night,true);
            label(std::to_string(m.count)+" listed",277,158,205,26,muted,false,2);
            box(26,205,460,64,0xdce9e2,24);
            box(m.mine?256:30,209,226,56,sea,21);
            label("For sale",30,235,226,27,m.mine?muted:white,true,1);
            label("My homes",256,235,226,27,m.mine?white:muted,true,1);
            if(!m.count){
                scene(homes[1],315,240);
                label(m.mine?"No deeds yet":"You own every home",21,643,470,38,night,true,1);
                label(m.mine?"Switch left to see listings.":"Switch right to view your deeds.",22,705,468,27,muted,false,1);
            } else {
                size_t start=m.cursor>=4 ? m.cursor-3 : 0;
                for(size_t n=start;n<m.count && n<start+4;++n){
                    int y=293+int(n-start)*144;
                    const auto& h=homes[m.ids[n]];
                    bool on=m.cursor==n;
                    box(22,y,468,132,on?night:white,21);
                    const auto old=g.Save();
                    GraphicsPath mask;
                    mask.AddArc(33,y+11,24,24,180,90);
                    mask.AddArc(145,y+11,24,24,270,90);
                    mask.AddArc(145,y+97,24,24,0,90);
                    mask.AddArc(33,y+97,24,24,90,90);
                    mask.CloseFigure();
                    g.SetClip(&mask);
                    bool pic=photos.draw(g,h,33,y+11,136,110);
                    g.Restore(old);
                    int at=pic?181:37;
                    label(h.name,at,y+31,475-at,31,on?white:night,true);
                    const bool repairs=m.ids[n]==lentoIndex && !m.mine;
                    label(repairs?std::string(h.area)+"  /  Repairs included":h.area,
                          at,y+67,475-at,24,on?0xc3dbd3:muted);
                    label(m.mine?"Owned":dollars(h.cost),at,y+101,475-at,29,on?lime:sea,true);
                }
                if(m.count>4) {
                    box(498,303,5,544,0xd4e1db,2);
                    int bar=int(544*4/m.count);
                    box(498,303+int((544-bar)*start/(m.count-4)),5,bar,sea,2);
                }
            }
            label("BuckMe",25,903,187,28,muted);
            label(dollars(m.balance),195,902,290,31,night,true,2);
        } else {
            const auto& h=homes[m.id()];
            const bool lento=m.id()==lentoIndex;
            if(!photos.draw(g,h,0,100,512,248)) scene(h,100,248);
            label(std::string(h.area)+"  /  "+h.kind,23,380,464,26,sea,true);
            label(h.name,22,441,467,45,night,true);
            if(m.page==Page::Confirm){
                label("Confirm purchase",24,515,464,34,night,true);
                label(lento?"Repairs included":"Price",25,577,245,27,muted);
                label(dollars(h.cost),272,576,210,33,night,true,2);
                label("BuckMe after sale",25,632,245,26,muted);
                label(m.balance<h.cost?"Insufficient funds":dollars(m.balance-h.cost),272,632,212,28,night,true,2);
                button(693,"Cancel",m.choice==0);
                button(778,"Pay "+dollars(h.cost),m.choice==1);
            } else if(m.page==Page::Deed) {
                label("The keys are yours",24,541,465,40,sea,true);
                label(lento?"Visit Key Lento to check the repairs.":"Rest here any time for free.",
                      25,616,464,29,night);
                label("Save your game to keep the deed.",25,670,464,26,muted);
                button(778,"Get directions",true);
            } else {
                label(m.mine?"Owned":dollars(h.cost),22,534,470,52,sea,true);
                const char* benefit=m.mine?"Free rest for 4 or 8 hours":"Includes free rest at home";
                if(lento) benefit=m.mine?"Repairs covered. Rest here for free.":"Includes repairs and free rest";
                label(benefit,23,608,466,28,night);
                label(m.mine?"Choose a rest spot near the house.":"BuckMe   "+dollars(m.balance),23,651,466,26,muted);
                button(693,"Get directions",m.choice==0);
                button(778,m.mine?"Set rest spot here":lento?"Buy & restore":"Buy home",m.choice==1);
            }
            label(m.message,15,902,482,27,sea,true,1);
        }
        box(0,948,512,76,night);
        const char* pad=m.page==Page::Browse?"D-pad    /    A  Select    /    B  Exit":"A  Select    /    B  Back    /    View  Exit";
        label(m.pad?pad:"Arrows    /    Enter    /    Backspace    /    Esc",10,982,492,25,white,true,1);
    }
};
class Screen {
    Photos photos;
    std::vector<uint8_t> pixels,iconPixels;
    uint64_t painted=0;
public:
    void init(const std::wstring& root) { photos.init(root); reset(); }
    void clear() { photos.clear(); iconPixels.clear(); reset(); }
    const uint8_t* icon() {
        if(!iconPixels.empty()) return iconPixels.data();
        std::vector<uint8_t> rgba(256*256*4);
        {
            Bitmap image(256,256,256*4,PixelFormat32bppARGB,rgba.data());
            if(image.GetLastStatus()!=Ok) return nullptr;
            Graphics g(&image);
            if(g.GetLastStatus()!=Ok) return nullptr;
            mark(g,0,0,256);
            if(g.GetLastStatus()!=Ok) return nullptr;
        }
        for(size_t p=0;p<rgba.size();p+=4) std::swap(rgba[p],rgba[p+2]);
        iconPixels.swap(rgba);
        return iconPixels.data();
    }
    const uint8_t* paint(const Listings& model) {
        if(painted==model.revision && !pixels.empty()) return pixels.data();
        pixels.resize(512*1024*4);
        Bitmap image(512,1024,512*4,PixelFormat32bppARGB,pixels.data());
        if(image.GetLastStatus()!=Ok) return nullptr;
        {
            Graphics g(&image);
            if(g.GetLastStatus()!=Ok) return nullptr;
            Canvas(g,photos).render(model);
            if(g.GetLastStatus()!=Ok) return nullptr;
        }
        for(size_t p=0;p<pixels.size();p+=4) std::swap(pixels[p],pixels[p+2]);
        painted=model.revision;
        return pixels.data();
    }
    void reset() { painted=0; }
};
}
