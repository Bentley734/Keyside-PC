#include "screen.hpp"
#include <cassert>

using namespace ks;
int wmain(int argc,wchar_t** argv) {
    ULONG_PTR token=0;
    Gdiplus::GdiplusStartupInput config;
    assert(Gdiplus::GdiplusStartup(&token,&config,nullptr)==Gdiplus::Ok);
    art::Screen screen;
    if(argc>1) screen.init(argv[1]);
    Listings m;
    Portfolio deeds;
    auto writePng=[](const char* name,const uint8_t* data,int width,int height) {
        assert(data);
        std::vector<BYTE> copy(data,data+width*height*4);
        for(size_t i=0;i<copy.size();i+=4) std::swap(copy[i],copy[i+2]);
        Gdiplus::Bitmap image(width,height,width*4,PixelFormat32bppARGB,copy.data());
        const CLSID png={0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0x00,0x00,0xf8,0x1e,0xf3,0x2e}};
        std::string path=std::string("build/")+name+".png";
        assert(image.Save(std::wstring(path.begin(),path.end()).c_str(),&png)==Gdiplus::Ok);
    };
    auto render=[&](const char* name) {
        ++m.revision;
        writePng(name,screen.paint(m),512,1024);
    };
    writePng("Icon",screen.icon(),256,256);
    m.pad=true;
    m.balance=94300;
    m.list(deeds,false);
    m.cursor=1;
    render("Browse");
    m.page=Page::Detail; m.choice=1; render("Detail");
    m.page=Page::Confirm; m.pad=true; render("Confirm");
    deeds.own[1]=true; m.received(deeds,1); render("Deed");
    m.list(deeds,true); render("Owned");
    deeds.own[1]=false;
    m.list(deeds,false);
    for(size_t n=0;n<m.count;++n) {
        m.cursor=n; m.page=Page::Detail; render(homes[m.id()].id);
    }
    if(argc>1) {
        Photos photos;
        photos.init(argv[1]);
        const int rows=int((homeCount+2)/3);
        Gdiplus::Bitmap sheet(1112,rows*257+30,PixelFormat32bppARGB);
        int loaded=0;
        {
            Gdiplus::Graphics g(&sheet);
            g.Clear(art::rgb(art::foam));
            art::Canvas canvas(g,photos);
            for(int i=0;i<int(homeCount);++i) {
                const int x=24+(i%3)*362, y=25+(i/3)*257;
                if(photos.draw(g,homes[i],x,y,340,189)) ++loaded;
                else canvas.box(x,y,340,189,art::night);
                canvas.label(homes[i].name,x,y+214,335,22,art::night,true);
            }
        }
        printf("Local property photos rendered: %d of %d\n",loaded,int(homeCount));
        const CLSID png={0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0x00,0x00,0xf8,0x1e,0xf3,0x2e}};
        assert(sheet.Save(L"build/All-homes.png",&png)==Gdiplus::Ok);
    }
    const auto composite=[](const wchar_t* output,std::initializer_list<const wchar_t*> shots) {
        Gdiplus::Bitmap preview(16+304*int(shots.size()),616,PixelFormat32bppARGB);
        {
            Gdiplus::Graphics g(&preview);
            g.Clear(Gdiplus::Color(255,218,230,224));
            g.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
            int x=16;
            for(auto name : shots){
                Gdiplus::Bitmap shot(name);
                assert(g.DrawImage(&shot,x,20,288,576)==Gdiplus::Ok);
                x+=304;
            }
        }
        const CLSID png={0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0x00,0x00,0xf8,0x1e,0xf3,0x2e}};
        assert(preview.Save(output,&png)==Gdiplus::Ok);
    };
    composite(L"build/Keyside.png",{L"build/Browse.png",L"build/Detail.png",L"build/Confirm.png"});

    m.balance=5250;
    m.list(deeds,false);
    while(m.cursor<m.count && m.id()!=lentoIndex) ++m.cursor;
    assert(m.cursor<m.count);
    render("Lento-Browse");
    m.page=Page::Detail; m.choice=1; render("Lento-Detail");
    m.page=Page::Confirm; m.choice=0; render("Lento-Confirm");
    deeds.own[lentoIndex]=true;
    m.balance-=homes[lentoIndex].cost;
    m.received(deeds,lentoIndex); render("Lento-Deed");
    composite(L"build/Key-Lento.png",{L"build/Lento-Browse.png",L"build/Lento-Detail.png",
                                      L"build/Lento-Confirm.png",L"build/Lento-Deed.png"});
    screen.clear();
    Gdiplus::GdiplusShutdown(token);
}
