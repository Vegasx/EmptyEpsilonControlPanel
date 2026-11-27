#ifndef UNICODE
#define UNICODE
#endif
#define _UNICODE
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <windowsx.h>
#include <d2d1.h>
#include <dwrite_3.h>
#include <wincodec.h>
#include <wrl/client.h>
#include <shellapi.h>
#include <filesystem>
#include <fstream>
#include <memory>
#include <sstream>
#include "model.h"
#include "transport.h"
#include "frame-clock.h"
using Microsoft::WRL::ComPtr;
using namespace tactical;
namespace fs=std::filesystem;
constexpr UINT FrameReady=WM_APP+1,NetworkChanged=WM_APP+2;
static void check(HRESULT h){if(FAILED(h))throw std::runtime_error("Windows error "+std::to_string(static_cast<unsigned long>(h)));}
static double now(){return std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count();}
static std::string readFile(const fs::path& p){std::ifstream f(p,std::ios::binary);if(!f)throw std::runtime_error("Cannot open "+epsilon::narrow(p.wstring()));std::string s((std::istreambuf_iterator<char>(f)),{});if(s.size()>1048576)throw std::runtime_error("File exceeds 1 MiB");return s;}
static void writeFile(const fs::path& p,const std::string& s){if(!p.parent_path().empty())fs::create_directories(p.parent_path());std::ofstream f(p);if(!(f<<s))throw std::runtime_error("Cannot write report");}
static D2D1_RECT_F box(float x,float y,float w,float h){return D2D1::RectF(x,y,x+w,y+h);}
static bool inside(D2D1_RECT_F r,float x,float y){return x>=r.left&&x<=r.right&&y>=r.top&&y<=r.bottom;}
static bool intersects(D2D1_RECT_F a,D2D1_RECT_F b){return a.left<b.right&&a.right>b.left&&a.top<b.bottom&&a.bottom>b.top;}
static D2D1_COLOR_F col(unsigned rgb,float a=1){return D2D1::ColorF(rgb,a);}
static unsigned blend(unsigned a,unsigned b,double t){unsigned out=0;for(int shift:{0,8,16})out|=unsigned(std::round(((a>>shift)&255)*(1-t)+((b>>shift)&255)*t))<<shift;return out;}
struct Options {fs::path config,screenshot,verify;std::wstring endpoint;bool windowed=false,reduced=false;};
class Panel {
    Options options;
    Model model;
    HWND hwnd=nullptr;
    ComPtr<ID2D1Factory> factory;
    ComPtr<IDWriteFactory5> dw;
    ComPtr<IDWriteInMemoryFontFileLoader> loader;
    ComPtr<IDWriteFontCollection1> fonts;
    ComPtr<IWICImagingFactory> wic;
    ComPtr<ID2D1HwndRenderTarget> target;
    ComPtr<ID2D1Bitmap> backdrop;
    ComPtr<ID2D1SolidColorBrush> brush;
    std::array<ComPtr<ID2D1PathGeometry>,4> arrows;
    ID2D1RenderTarget* cacheOwner=nullptr;
    std::map<std::wstring,ComPtr<IDWriteTextLayout>> layouts;
    std::unique_ptr<FrameClock> clock;
    std::unique_ptr<Sender> sender;
    std::array<Motion,7> motions{};
    std::array<Motion,20> depth{};
    std::array<GuardSlide,4> guards{};
    static constexpr float designWidth=1280,designHeight=720;
    static constexpr float raisedCoverHeight=44,guardTravel=raisedCoverHeight;
    static constexpr float shieldX=132,shieldY=575,targetX=295,targetY=575;
    std::array<D2D1_RECT_F,20> controls{};
    std::array<D2D1_RECT_F,12> zones{};
    using Visual=std::array<std::string,12>;
    std::optional<Visual> last;
    float dpi=96,width=designWidth,height=designHeight,scale=1,ox=0,oy=0;
    bool reduced=false,fullscreen=false,showFocus=false,forceFull=true;
    int focused=0,pressed=-1,draggingGuard=-1;
    UINT32 pointer=0;bool mouse=false;
    RECT saved{};
    uint64_t sequence=0,draws=0,partials=0,backgroundBuilds=0;
    uint64_t reportedFailures=0;
    std::string session=std::to_string(GetCurrentProcessId())+"-"+std::to_string(GetTickCount64());
    void geometry(){
        scale=std::min(width/designWidth,height/designHeight);ox=(width-designWidth*scale)/2;oy=(height-designHeight*scale)/2;
        for(int i=0;i<6;++i){controls[i]=box(50,148+i*61,300,55);zones[i]=box(45,143+i*61,310,66);}
        controls[6]=box(50,515,164,152);zones[6]=box(42,507,180,170);
        controls[7]=box(235,526,120,141);zones[7]=box(230,521,130,156);
        for(int i=0;i<3;++i){float x=400+i*285.f;controls[8+i*3]=box(x+15,335,230,58);controls[9+i*3]=box(x+15,405,230,58);controls[10+i*3]=box(x+15,205,230,70);zones[8+i]=box(x-3,141,266,353);}
        controls[17]=box(646,605,210,64);controls[18]=box(418,605,210,64);controls[19]=box(874,605,340,64);zones[11]=box(395,532,840,159);
    }
    D2D1_MATRIX_3X2_F transform()const{return D2D1::Matrix3x2F::Scale(scale,scale)*D2D1::Matrix3x2F::Translation(ox,oy);}
    D2D1_RECT_F screen(D2D1_RECT_F r)const{return D2D1::RectF(ox+r.left*scale,oy+r.top*scale,ox+r.right*scale,oy+r.bottom*scale);}
    RECT physical(D2D1_RECT_F r)const {r=screen(r);return {LONG(std::floor(r.left*dpi/96)),LONG(std::floor(r.top*dpi/96)),LONG(std::ceil(r.right*dpi/96)),LONG(std::ceil(r.bottom*dpi/96))};}
    void ink(ID2D1RenderTarget* rt,D2D1_COLOR_F c){if(!brush)check(rt->CreateSolidColorBrush(c,&brush));else brush->SetColor(c);}
    void fill(ID2D1RenderTarget* rt,D2D1_RECT_F r,unsigned c,float a=1){ink(rt,col(c,a));rt->FillRectangle(r,brush.Get());}
    void round(ID2D1RenderTarget* rt,D2D1_RECT_F r,unsigned c,float radius=7){ink(rt,col(c));rt->FillRoundedRectangle(D2D1::RoundedRect(r,radius,radius),brush.Get());}
    static D2D1_RECT_F offset(D2D1_RECT_F r,float x,float y){r.left+=x;r.right+=x;r.top+=y;r.bottom+=y;return r;}
    D2D1_RECT_F cover(int bay,double t)const{float u=float(guards[bay].sample(t));auto r=controls[10+bay*3];float h=r.bottom-r.top;r=offset(r,0,-guardTravel*u);r.bottom=r.top+std::lerp(h,raisedCoverHeight,u);return r;}
    D2D1_RECT_F coverHit(int bay,double t)const{auto r=cover(bay,t);r.top-=5;r.bottom+=5;return r;}
    void line(ID2D1RenderTarget* rt,float x,float y,float xx,float yy,unsigned c,float thick=1){ink(rt,col(c));rt->DrawLine({x,y},{xx,yy},brush.Get(),thick);}
    void text(ID2D1RenderTarget* rt,const std::wstring& s,float size,D2D1_RECT_F r,unsigned c,bool center=false){
        auto key=s+L"|"+std::to_wstring(size)+L"|"+std::to_wstring(r.right-r.left)+L"|"+std::to_wstring(r.bottom-r.top)+(center?L"c":L"l");
        auto found=layouts.find(key);ComPtr<IDWriteTextLayout> layout;
        if(found!=layouts.end())layout=found->second;
        else{ComPtr<IDWriteTextFormat> f;check(dw->CreateTextFormat(L"Russo One",fonts.Get(),DWRITE_FONT_WEIGHT_NORMAL,DWRITE_FONT_STYLE_NORMAL,DWRITE_FONT_STRETCH_NORMAL,size,L"en-US",&f));f->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);f->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);if(center)f->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);check(dw->CreateTextLayout(s.c_str(),static_cast<UINT32>(s.size()),f.Get(),r.right-r.left,r.bottom-r.top,&layout));if(layouts.size()>=256)layouts.clear();layouts.emplace(key,layout);}
        ink(rt,col(c));rt->DrawTextLayout({r.left,r.top},layout.Get(),brush.Get(),D2D1_DRAW_TEXT_OPTIONS_CLIP);
    }
    void triangle(ID2D1RenderTarget* rt,D2D1_RECT_F r,int direction,unsigned c){
        auto& path=arrows[direction];
        if(!path){check(factory->CreatePathGeometry(&path));ComPtr<ID2D1GeometrySink> sink;check(path->Open(&sink));
            if(direction<2){bool up=direction==1;sink->BeginFigure({.5f,up?0.f:1.f},D2D1_FIGURE_BEGIN_FILLED);sink->AddLine({0,up?1.f:0.f});sink->AddLine({1,up?1.f:0.f});}
            else{bool left=direction==2;sink->BeginFigure({left?0.f:1.f,.5f},D2D1_FIGURE_BEGIN_FILLED);sink->AddLine({left?1.f:0.f,0});sink->AddLine({left?1.f:0.f,1});}
            sink->EndFigure(D2D1_FIGURE_END_CLOSED);check(sink->Close());}
        D2D1_MATRIX_3X2_F original;rt->GetTransform(&original);rt->SetTransform(D2D1::Matrix3x2F::Scale(r.right-r.left,r.bottom-r.top)*D2D1::Matrix3x2F::Translation(r.left,r.top)*original);ink(rt,col(c));rt->FillGeometry(path.Get(),brush.Get());rt->SetTransform(original);
    }
    void button(ID2D1RenderTarget* rt,int id,const std::wstring& label,unsigned c,bool enabled,double t){
        auto housing=controls[id];float d=float(depth[id].sample(t));auto r=offset(housing,0,3.5f*d);r.left+=1.5f*d;r.right-=1.5f*d;
        round(rt,box(housing.left,housing.top,housing.right-housing.left,housing.bottom-housing.top+4),0x252b2d);unsigned base=enabled?c:(id>=8&&id<=19&&(id-8)%3==2)?0x805549:0x555c5b;round(rt,r,blend(base,0x27302e,.2*d));
        fill(rt,box(r.left+7,r.top+5,r.right-r.left-14,2),0xffffff,.18f*(1-d));
        if(id>=8&&id<=19&&(id-8)%3<2){int a=(id-8)%3;triangle(rt,box(r.left+13,r.top+14,32,r.bottom-r.top-28),id>=17?(a==0?3:2):(a==0?1:0),enabled?0x172b26:0x353b3a);auto labelBox=r;labelBox.left+=40;text(rt,label,20,labelBox,enabled?0x102825:0xb3b9b5,true);}
        else text(rt,label,id==19?22:20,r,enabled?0xfff5db:0xc1c4bc,true);
        if(showFocus&&focused==id){ink(rt,col(0x173c52));auto ring=r;ring.left-=3;ring.right+=3;ring.top-=3;ring.bottom+=3;rt->DrawRoundedRectangle(D2D1::RoundedRect(ring,9,9),brush.Get(),3);}
    }
    void drawCover(ID2D1RenderTarget* rt,int bay,double t){
        auto r=cover(bay,t);float u=float(guards[bay].sample(t));
        // A raised lid is an empty translucent shell. Its entire moving
        // rectangle remains grabbable, including its visible lower pull rail.
        ink(rt,col(0x954631,1-.93f*u));rt->FillRoundedRectangle(D2D1::RoundedRect(r,7,7),brush.Get());
        ink(rt,col(0x743d2f,.95f-.3f*u));rt->DrawRoundedRectangle(D2D1::RoundedRect(r,7,7),brush.Get(),3);
        auto inner=r;inner.left+=6;inner.right-=6;inner.top+=6;inner.bottom-=6;
        ink(rt,col(0xffe6bb,.32f+.12f*u));rt->DrawRoundedRectangle(D2D1::RoundedRect(inner,3,3),brush.Get(),1.5f);
        float cx=(r.left+r.right)/2;for(int j=0;j<3;++j)line(rt,cx-23,r.bottom-13-j*5,cx+23,r.bottom-13-j*5,0x703a2b,2);
        // Glass reflections stay inside the shell; the middle is empty.
        ink(rt,col(0xffffff,.18f));rt->DrawLine({r.left+15,r.top+12},{r.left+35,r.bottom-(30-18*u)},brush.Get(),5);
        ink(rt,col(0xfff5dc,.12f));rt->DrawLine({r.left+28,r.top+12},{r.left+48,r.bottom-(30-18*u)},brush.Get(),2);
        // The raised shell meets the fixed hinge axis at FIRE's top edge.
        // Small barrels straddle the seam, visibly joining lid and housing.
        auto fire=controls[10+bay*3];
        for(float x:{fire.left+20,fire.right-48}){
            round(rt,box(x,fire.top-3,28,7),0x593c2e,2);
            line(rt,x+3,fire.top-1,x+25,fire.top-1,0xc5a57d,1);
            line(rt,x+9,fire.top-2,x+9,fire.top+3,0x875c40,1);
            line(rt,x+19,fire.top-2,x+19,fire.top+3,0x875c40,1);
        }
    }
    void staticDraw(ID2D1RenderTarget* rt){
        rt->SetTransform(D2D1::Matrix3x2F::Identity());rt->Clear(col(0x171e22));rt->SetTransform(transform());
        round(rt,box(18,17,1244,686),0xc9b18a,11);round(rt,box(30,29,1220,662),0xe5cba1,5);
        // Fine engraved rules and mounting screws are baked into the backdrop.
        for(int y=33;y<691;y+=6)fill(rt,box(32,float(y),1216,1),0x483b2c,.018f);
        for(float x:{32.f,1248.f})for(float y:{31.f,689.f}){ink(rt,col(0x36403f));rt->FillEllipse(D2D1::Ellipse({x,y},8,8),brush.Get());line(rt,x-3,y+3,x+3,y-3,0x151c1e,2);}
        text(rt,L"TACTICAL",53,box(50,54,530,58),0x4b3928);
        line(rt,50,115,1230,115,0x9e825e);
        text(rt,L"ORDNANCE",18,box(50,118,300,26),0x6e563c);
        text(rt,L"FORWARD BAYS",25,box(400,116,830,28),0x5e4832);
        line(rt,375,136,375,675,0xb39670);
        for(int i=0;i<3;++i){float x=400+i*285.f;round(rt,box(x,145,260,345),0xc7ac82,8);text(rt,L"0"+std::to_wstring(i+1)+L"  /  FORWARD",16,box(x+15,465,230,23),0x70573b,true);}
        text(rt,L"AFT BAY  /  04",24,box(400,499,830,30),0x5e4832);
        round(rt,box(400,537,830,148),0xc7ac82,8);
    }
    Visual visual(double t){
        Visual v{};for(int i=0;i<6;++i)v[i]=std::to_string(model.ammo[i])+":"+std::to_string(motions[i].sample(t));
        v[6]=std::to_string(motions[6].sample(t))+":"+std::to_string(model.shields);
        for(int i=0;i<4;++i){auto& b=model.bays[i];double p=b.due?std::clamp((t-b.start)/(b.due-b.start),0.0,1.0):0;v[8+i]=std::to_string(int(b.phase))+":"+std::to_string(b.weapon)+":"+std::to_string(b.guard)+":"+std::to_string(guards[i].sample(t))+":"+std::to_string(p)+":"+std::to_string(model.ammo[model.selected]>0);}
        for(int i=0;i<20;++i)v[zoneFor(i)]+="|"+std::to_string(depth[i].sample(t));
        if(showFocus)v[zoneFor(focused)]+="focus"+std::to_string(focused);
        return v;
    }
    static int zoneFor(int id){return id<8?id:8+(id-8)/3;}
    void dynamicDraw(ID2D1RenderTarget* rt,int zone,double t){
        if(zone<6){int i=zone;auto housing=controls[i];float d=float(depth[i].sample(t));auto r=offset(housing,0,3*d);r.left+=d;r.right-=d;double a=motions[i].sample(t);round(rt,box(housing.left,housing.top,housing.right-housing.left,housing.bottom-housing.top+3),0x594c38);round(rt,r,blend(blend(0xbfa47c,0x375a54,a),0x24322c,.17*d));fill(rt,box(r.left+8,r.top+10,8,38),blend(0xeee6d2,0x50dbc0,a));text(rt,epsilon::wide(model.config.labels[i]),i==5?18:23,box(r.left+30,r.top+3,202,29),blend(0x58432e,0xfff3d9,a));text(rt,model.external?L"STOCK --":L"STOCK  "+std::to_wstring(model.ammo[i]),11,box(r.left+31,r.top+32,200,20),blend(0x7c6244,0xcbe1cc,a));}
        else if(zone==6){
            auto r=controls[6];double a=motions[6].sample(t);float d=float(depth[6].sample(t)),cy=shieldY+3.5f*d;
            ink(rt,col(0x303a3d));rt->FillEllipse(D2D1::Ellipse({shieldX,shieldY},58,58),brush.Get());
            ink(rt,col(blend(blend(0x385d72,0x1687d2,a),0x183c57,.22*d)));rt->FillEllipse(D2D1::Ellipse({shieldX,cy},49-1.5f*d,49-1.5f*d),brush.Get());
            ink(rt,col(blend(0x92cbe0,0x376480,d)));rt->DrawEllipse(D2D1::Ellipse({shieldX,cy},43-1.5f*d,43-1.5f*d),brush.Get(),2);
            text(rt,L"SHIELDS",18,box(r.left,641,164,25),0x57412e,true);text(rt,model.shields?L"ON":L"OFF",18,box(shieldX-57,shieldY-23+3.5f*d,114,45),0xe5f8f5,true);
        }
        else if(zone==7){
            float d=float(depth[7].sample(t));ink(rt,col(0x5f3c31));rt->FillEllipse(D2D1::Ellipse({targetX,targetY},40,40),brush.Get());
            ink(rt,col(blend(0xb84436,0x602921,.2*d)));rt->FillEllipse(D2D1::Ellipse({targetX,targetY-3+4*d},33-d,33-d),brush.Get());
            text(rt,L"NEXT",15,box(targetX-37,targetY-25+4*d,74,44),0xffead0,true);text(rt,L"TARGET",17,box(235,641,120,25),0x57412e,true);
        }
        else {int i=zone-8;auto& b=model.bays[i];bool ready=b.phase==Phase::Ready,empty=b.phase==Phase::Empty;int id=8+i*3;
            auto status=i<3?box(controls[id].left,278,230,29):box(418,547,420,25);
            std::wstring label=model.external?L"--":empty?L"EMPTY":b.phase==Phase::Loading?L"LOADING":b.phase==Phase::Unloading?L"UNLOADING":L"READY";
            text(rt,label,16,status,ready?0x275e4f:0x6a5238,i<3);
            auto weapon=i<3?box(controls[id].left,306,230,22):box(418,574,420,23);
            if(b.weapon>=0)text(rt,epsilon::wide(model.config.labels[b.weapon]),12,weapon,0x5a4934,i<3);
            button(rt,id,L"LOAD",0x60b99c,model.external||(empty&&model.ammo[model.selected]>0),t);
            button(rt,id+1,L"UNLOAD",0xe1ca55,model.external||ready,t);
            button(rt,id+2,L"FIRE",0xe05438,model.external||ready,t);
            drawCover(rt,i,t);
            if(b.due){float p=float(std::clamp((t-b.start)/(b.due-b.start),0.0,1.0));auto r=i<3?box(controls[id].left,329,230,4):box(418,677,796,4);fill(rt,r,0xa88d68);r.right=r.left+(r.right-r.left)*p;fill(rt,r,0x367f6b);}
        }
        if(showFocus&&zone==zoneFor(focused)&&focused<8){ink(rt,col(0x255d70));if(focused==6||focused==7){float x=focused==6?shieldX:targetX,y=focused==6?shieldY:targetY,radius=focused==6?62.f:44.f;rt->DrawEllipse(D2D1::Ellipse({x,y},radius,radius),brush.Get(),2);}else{auto r=controls[focused];r.left-=3;r.top-=3;r.right+=3;r.bottom+=3;rt->DrawRectangle(r,brush.Get(),2);}}
    }
    void clearCaches(){backdrop.Reset();brush.Reset();cacheOwner=nullptr;last.reset();forceFull=true;}
    void ensureBackdrop(ID2D1RenderTarget* rt){
        if(cacheOwner!=rt){clearCaches();cacheOwner=rt;}
        if(backdrop)return;
        ComPtr<ID2D1BitmapRenderTarget> canvas;auto px=D2D1::SizeU(UINT(std::ceil(width*dpi/96)),UINT(std::ceil(height*dpi/96)));check(rt->CreateCompatibleRenderTarget(nullptr,&px,nullptr,D2D1_COMPATIBLE_RENDER_TARGET_OPTIONS_NONE,&canvas));
        canvas->BeginDraw();staticDraw(canvas.Get());check(canvas->EndDraw());check(canvas->GetBitmap(&backdrop));++backgroundBuilds;
    }
    void region(ID2D1RenderTarget* rt,D2D1_RECT_F clip,double t){
        rt->SetTransform(D2D1::Matrix3x2F::Identity());rt->PushAxisAlignedClip(clip,D2D1_ANTIALIAS_MODE_ALIASED);rt->DrawBitmap(backdrop.Get(),clip,1,D2D1_BITMAP_INTERPOLATION_MODE_NEAREST_NEIGHBOR,clip);
        rt->SetTransform(transform());for(int z=0;z<12;++z)if(intersects(clip,screen(zones[z])))dynamicDraw(rt,z,t);
        rt->SetTransform(D2D1::Matrix3x2F::Identity());rt->PopAxisAlignedClip();
    }
    std::vector<int> changes(const Visual& v)const {std::vector<int> out;if(forceFull||!last)return {-1};for(int i=0;i<12;++i)if(v[i]!=(*last)[i])out.push_back(i);return out;}
    void advance(double t){model.tick(t);for(int i=0;i<4;++i)model.bays[i].guard=guards[i].open(t);}
    bool active(double t)const{if(model.active(t))return true;for(auto& m:motions)if(m.active(t))return true;for(auto& m:depth)if(m.active(t))return true;for(auto& g:guards)if(g.active(t))return true;return false;}
    void request(){if(!clock){InvalidateRect(hwnd,nullptr,FALSE);return;}double t=now();advance(t);clock->active(!IsIconic(hwnd)&&(active(t)||!changes(visual(t)).empty()));}
    void refresh(){clock->consumed();if(IsIconic(hwnd)){clock->active(false);return;}advance(now());for(int z:changes(visual(now()))){if(z<0)InvalidateRect(hwnd,nullptr,FALSE);else{auto r=physical(zones[z]);InvalidateRect(hwnd,&r,FALSE);}}request();}
    std::vector<RECT> updates(){std::vector<RECT> out;HRGN r=CreateRectRgn(0,0,0,0);if(GetUpdateRgn(hwnd,r,FALSE)!=ERROR){DWORD n=GetRegionData(r,0,nullptr);if(n){std::vector<BYTE> b(n);auto d=reinterpret_cast<RGNDATA*>(b.data());if(GetRegionData(r,n,d)){auto p=reinterpret_cast<RECT*>(d->Buffer);out.assign(p,p+d->rdh.nCount);}}}DeleteObject(r);return out;}
    void paint(const std::vector<RECT>& dirty){
        if(width<=0||height<=0)return;
        if(!target){RECT r{};GetClientRect(hwnd,&r);auto props=D2D1::RenderTargetProperties();props.dpiX=props.dpiY=dpi;check(factory->CreateHwndRenderTarget(props,D2D1::HwndRenderTargetProperties(hwnd,D2D1::SizeU(r.right,r.bottom),D2D1_PRESENT_OPTIONS(D2D1_PRESENT_OPTIONS_RETAIN_CONTENTS|D2D1_PRESENT_OPTIONS_IMMEDIATELY)),&target));}
        ensureBackdrop(target.Get());double t=now();advance(t);auto v=visual(t);target->BeginDraw();
        if(forceFull||dirty.empty())region(target.Get(),box(0,0,width,height),t);else{++partials;for(auto r:dirty)region(target.Get(),D2D1::RectF(r.left*96.f/dpi,r.top*96.f/dpi,r.right*96.f/dpi,r.bottom*96.f/dpi),t);}
        HRESULT hr=target->EndDraw();if(hr==D2DERR_RECREATE_TARGET){target.Reset();clearCaches();request();return;}check(hr);forceFull=false;last=v;++draws;request();
    }
    void activate(int id){
        advance(now());auto before=model;auto result=model.activate(id,now());
        if(result.command && sender && !sender->submit(model.payload(*result.command,++sequence,session))){model=before;MessageBoxW(hwnd,L"The command could not be queued. The adapter is paused or its queue is full.",L"Tactical delivery error",MB_ICONERROR);request();return;}
        for(int i=0;i<6;++i)motions[i].set(model.selected==i?1:0,now(),reduced);motions[6].set(model.shields?1:0,now(),reduced);request();
    }
    int hit(float x,float y)const{x=(x-ox)/scale;y=(y-oy)/scale;for(int i=0;i<4;++i)if(inside(coverHit(i,now()),x,y))return 10+i*3;for(int i=0;i<20;++i)if(inside(controls[i],x,y))return i;return -1;}
    bool onCover(int bay,float x,float y)const{return inside(coverHit(bay,now()),(x-ox)/scale,(y-oy)/scale);}
    void setDepth(int id,bool down){depth[id].set(down?1:0,now(),reduced);}
    void begin(float x,float y,bool isMouse,UINT32 id=0){
        if(pressed>=0||draggingGuard>=0)return;int h=hit(x,y);if(h<0)return;SetFocus(hwnd);focused=h;showFocus=false;pointer=id;mouse=isMouse;if(mouse)SetCapture(hwnd);
        if(h>=10&&(h-10)%3==0){int bay=(h-10)/3;if(onCover(bay,x,y)||!guards[bay].open(now())){draggingGuard=bay;guards[bay].begin((y-oy)/scale,now());model.bays[bay].guard=false;request();return;}}
        pressed=h;setDepth(h,true);request();
    }
    void move(float x,float y){
        if(draggingGuard>=0){guards[draggingGuard].move((y-oy)/scale,guardTravel,now());model.bays[draggingGuard].guard=false;}
        else if(pressed>=0)setDepth(pressed,hit(x,y)==pressed);
        request();
    }
    void finish(bool commit=false,float x=-1,float y=-1){
        int p=pressed,g=draggingGuard;
        if(commit)move(x,y);
        pressed=-1;draggingGuard=-1;mouse=false;pointer=0;
        if(p>=0)setDepth(p,false);
        if(g>=0)guards[g].finish(commit,now(),reduced);
        if(GetCapture()==hwnd)ReleaseCapture();
        // A cover gesture never falls through to the fire button beneath it.
        if(g<0&&commit&&p>=0&&hit(x,y)==p)activate(p);request();
    }
    void closeGuards(){finish();for(auto& g:guards)g.set(false,now(),reduced);request();}
    void preference(){BOOL b=TRUE;SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION,0,&b,0);reduced=options.reduced||model.config.reduced||!b;}
    void resize(){if(pressed>=0||draggingGuard>=0)finish();RECT r{};GetClientRect(hwnd,&r);width=r.right*96.f/dpi;height=r.bottom*96.f/dpi;geometry();clearCaches();layouts.clear();if(target&&r.right>0&&r.bottom>0){target->SetDpi(dpi,dpi);if(FAILED(target->Resize(D2D1::SizeU(r.right,r.bottom))))target.Reset();}request();}
    void toggleFullscreen(){finish();if(!fullscreen){GetWindowRect(hwnd,&saved);SetWindowLongPtrW(hwnd,GWL_STYLE,WS_POPUP|WS_VISIBLE);MONITORINFO m{};m.cbSize=sizeof(m);GetMonitorInfoW(MonitorFromWindow(hwnd,MONITOR_DEFAULTTONEAREST),&m);auto r=m.rcMonitor;SetWindowPos(hwnd,nullptr,r.left,r.top,r.right-r.left,r.bottom-r.top,SWP_NOZORDER|SWP_FRAMECHANGED);}else{SetWindowLongPtrW(hwnd,GWL_STYLE,WS_OVERLAPPEDWINDOW|WS_VISIBLE);SetWindowPos(hwnd,nullptr,saved.left,saved.top,saved.right-saved.left,saved.bottom-saved.top,SWP_NOZORDER|SWP_FRAMECHANGED);}fullscreen=!fullscreen;request();}
    void pump(double ms){double end=now()+ms;while(now()<end){MSG m{};while(PeekMessageW(&m,nullptr,0,0,PM_REMOVE)){if(m.message==WM_QUIT)throw std::runtime_error("Window closed during checks");TranslateMessage(&m);DispatchMessageW(&m);}MsgWaitForMultipleObjects(0,nullptr,FALSE,5,QS_ALLINPUT);}}
    struct Surface{ComPtr<IWICBitmap> pixels;ComPtr<ID2D1RenderTarget> rt;};
    Surface surface(){Surface s;check(wic->CreateBitmap(UINT(std::round(width*dpi/96)),UINT(std::round(height*dpi/96)),GUID_WICPixelFormat32bppPBGRA,WICBitmapCacheOnLoad,&s.pixels));auto p=D2D1::RenderTargetProperties();p.dpiX=p.dpiY=dpi;check(factory->CreateWicBitmapRenderTarget(s.pixels.Get(),p,&s.rt));s.rt->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);return s;}
    std::vector<BYTE> pixels(IWICBitmap* p){UINT w,h;check(p->GetSize(&w,&h));std::vector<BYTE>b(size_t(w)*h*4);check(p->CopyPixels(nullptr,w*4,UINT(b.size()),b.data()));return b;}
    void screenshot(const fs::path& path){clearCaches();auto s=surface();ensureBackdrop(s.rt.Get());s.rt->BeginDraw();region(s.rt.Get(),box(0,0,width,height),now());check(s.rt->EndDraw());if(!path.parent_path().empty())fs::create_directories(path.parent_path());ComPtr<IWICStream> stream;check(wic->CreateStream(&stream));check(stream->InitializeFromFilename(path.c_str(),GENERIC_WRITE));ComPtr<IWICBitmapEncoder> encoder;check(wic->CreateEncoder(GUID_ContainerFormatPng,nullptr,&encoder));check(encoder->Initialize(stream.Get(),WICBitmapEncoderNoCache));ComPtr<IWICBitmapFrameEncode> frame;check(encoder->CreateNewFrame(&frame,nullptr));check(frame->Initialize(nullptr));UINT w,h;check(s.pixels->GetSize(&w,&h));check(frame->SetSize(w,h));WICPixelFormatGUID fmt=GUID_WICPixelFormat32bppBGRA;check(frame->SetPixelFormat(&fmt));check(frame->WriteSource(s.pixels.Get(),nullptr));check(frame->Commit());check(encoder->Commit());clearCaches();}
    void verify();
    LRESULT message(UINT msg,WPARAM wp,LPARAM lp){
        switch(msg){
        case WM_PAINT:{auto dirty=updates();PAINTSTRUCT ps;BeginPaint(hwnd,&ps);try{paint(dirty);}catch(...){EndPaint(hwnd,&ps);throw;}EndPaint(hwnd,&ps);return 0;}
        case WM_ERASEBKGND:return 1;
        case WM_SIZE:resize();if(wp==SIZE_MINIMIZED&&clock)clock->active(false);return 0;
        case WM_MOVE:if(clock)clock->selectMonitor();return 0;
        case WM_DISPLAYCHANGE:if(clock)clock->selectMonitor(true);clearCaches();request();return 0;
        case WM_DPICHANGED:{dpi=float(HIWORD(wp));auto r=reinterpret_cast<RECT*>(lp);SetWindowPos(hwnd,nullptr,r->left,r->top,r->right-r->left,r->bottom-r->top,SWP_NOZORDER|SWP_NOACTIVATE);resize();if(clock)clock->selectMonitor();return 0;}
        case WM_GETMINMAXINFO:{auto m=reinterpret_cast<MINMAXINFO*>(lp);m->ptMinTrackSize={LONG(1056*dpi/96),LONG(650*dpi/96)};return 0;}
        case WM_LBUTTONDOWN:if((GetMessageExtraInfo()&0xffffff00)!=0xff515700)begin(GET_X_LPARAM(lp)*96.f/dpi,GET_Y_LPARAM(lp)*96.f/dpi,true);return 0;
        case WM_MOUSEMOVE:if(mouse)move(GET_X_LPARAM(lp)*96.f/dpi,GET_Y_LPARAM(lp)*96.f/dpi);return 0;
        case WM_LBUTTONUP:if(mouse)finish(true,GET_X_LPARAM(lp)*96.f/dpi,GET_Y_LPARAM(lp)*96.f/dpi);return 0;
        case WM_POINTERDOWN:case WM_POINTERUPDATE:case WM_POINTERUP:{UINT32 id=GET_POINTERID_WPARAM(wp);POINTER_INFO info{};if(!GetPointerInfo(id,&info)||info.pointerType==PT_MOUSE)break;POINT p=info.ptPixelLocation;ScreenToClient(hwnd,&p);float x=p.x*96.f/dpi,y=p.y*96.f/dpi;if(msg==WM_POINTERDOWN)begin(x,y,false,id);else if(pointer==id){if(info.pointerFlags&POINTER_FLAG_CANCELED)finish();else if(msg==WM_POINTERUP)finish(true,x,y);else move(x,y);}return 0;}
        case WM_CAPTURECHANGED:if(mouse)finish();return 0;
        case WM_POINTERCAPTURECHANGED:if(pointer==GET_POINTERID_WPARAM(wp))finish();return 0;
        case WM_CANCELMODE:finish();return 0;
        case WM_KILLFOCUS:finish();for(auto& d:depth)d.set(0,now(),reduced);showFocus=false;request();return 0;
        case WM_KEYDOWN:
            if(wp==VK_F11)toggleFullscreen();
            else if(wp==VK_ESCAPE)closeGuards();
            else if(wp==VK_TAB){finish();for(auto& d:depth)d.set(0,now(),reduced);focused=(focused+(GetKeyState(VK_SHIFT)<0?19:1))%20;showFocus=true;request();}
            else if((wp==VK_UP||wp==VK_DOWN)&&focused>=10&&(focused-10)%3==0){finish();guards[(focused-10)/3].set(wp==VK_UP,now(),reduced);request();}
            else if((wp==VK_SPACE||wp==VK_RETURN)&&!(lp&(1LL<<30))&&pressed<0&&draggingGuard<0){setDepth(focused,true);activate(focused);}
            else if(wp>='1'&&wp<='6'&&!(lp&(1LL<<30)))activate(int(wp-'1'));return 0;
        case WM_KEYUP:if(wp==VK_SPACE||wp==VK_RETURN){for(auto& d:depth)d.set(0,now(),reduced);request();}return 0;
        case WM_SETTINGCHANGE:preference();request();return 0;
        case FrameReady:refresh();return 0;
        case NetworkChanged:if(sender&&sender->failed>reportedFailures){reportedFailures=sender->failed;MessageBoxW(hwnd,L"Command delivery is uncertain. The adapter is paused; commands will not be replayed automatically.",L"Tactical delivery error",MB_ICONERROR);}return 0;
        case WM_TIMER:if(wp==1){KillTimer(hwnd,1);if(!options.verify.empty())verify();if(!options.screenshot.empty())screenshot(options.screenshot);DestroyWindow(hwnd);}return 0;
        case WM_CLOSE:if(sender&&sender->pending()&&MessageBoxW(hwnd,L"Commands are pending or paused. Closing cancels queued commands; an in-flight command may already have executed. Close?",L"Close Tactical",MB_YESNO|MB_ICONQUESTION)!=IDYES)return 0;DestroyWindow(hwnd);return 0;
        case WM_DESTROY:if(clock)clock->stop();if(sender)sender->stop();PostQuitMessage(0);return 0;
        }return DefWindowProcW(hwnd,msg,wp,lp);
    }
    static LRESULT CALLBACK procedure(HWND h,UINT m,WPARAM w,LPARAM l){auto p=reinterpret_cast<Panel*>(GetWindowLongPtrW(h,GWLP_USERDATA));if(m==WM_NCCREATE){p=reinterpret_cast<Panel*>(reinterpret_cast<CREATESTRUCTW*>(l)->lpCreateParams);p->hwnd=h;SetWindowLongPtrW(h,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(p));}if(!p)return DefWindowProcW(h,m,w,l);try{return p->message(m,w,l);}catch(const std::exception& e){try{if(!p->options.verify.empty())writeFile(p->options.verify,"{\"passed\":false,\"error\":"+quote(e.what())+"}");else MessageBoxW(h,epsilon::wide(e.what()).c_str(),L"Tactical error",MB_ICONERROR);}catch(...){}DestroyWindow(h);PostQuitMessage(1);return 0;}}
public:
    Panel(Config c,Options o):options(std::move(o)),model(std::move(c)){
        for(auto& d:depth)d.duration=70;
        model.external=!options.endpoint.empty();check(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED,factory.GetAddressOf()));check(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED,__uuidof(IDWriteFactory5),reinterpret_cast<IUnknown**>(dw.GetAddressOf())));
        check(dw->CreateInMemoryFontFileLoader(&loader));check(dw->RegisterFontFileLoader(loader.Get()));auto r=FindResourceW(nullptr,MAKEINTRESOURCEW(102),RT_RCDATA);if(!r)throw std::runtime_error("Embedded font missing");auto mem=LoadResource(nullptr,r);ComPtr<IDWriteFontFile> file;check(loader->CreateInMemoryFontFileReference(dw.Get(),LockResource(mem),SizeofResource(nullptr,r),nullptr,&file));ComPtr<IDWriteFontSetBuilder1> builder;check(dw->CreateFontSetBuilder(&builder));check(builder->AddFontFile(file.Get()));ComPtr<IDWriteFontSet> set;check(builder->CreateFontSet(&set));check(dw->CreateFontCollectionFromFontSet(set.Get(),&fonts));check(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&wic)));preference();geometry();motions[0].from=motions[0].to=1;
    }
    ~Panel(){if(clock)clock->stop();if(sender)sender->stop();if(loader)dw->UnregisterFontFileLoader(loader.Get());}
    int run(HINSTANCE instance){
        WNDCLASSW cls{};cls.hInstance=instance;cls.lpfnWndProc=procedure;cls.lpszClassName=L"EpsilonTacticalNativeCpp";cls.hCursor=LoadCursorW(nullptr,IDC_ARROW);if(!RegisterClassW(&cls))throw std::runtime_error("Window registration failed");UINT d=GetDpiForSystem();RECT r{0,0,LONG(designWidth*d/96),LONG(designHeight*d/96)};AdjustWindowRectExForDpi(&r,WS_OVERLAPPEDWINDOW,FALSE,0,d);hwnd=CreateWindowExW(0,cls.lpszClassName,L"Epsilon Tactical - Native C++",WS_OVERLAPPEDWINDOW,40,20,r.right-r.left,r.bottom-r.top,nullptr,nullptr,instance,this);if(!hwnd)throw std::runtime_error("Window creation failed");dpi=float(GetDpiForWindow(hwnd));sender=std::make_unique<Sender>(options.endpoint,[this]{PostMessageW(hwnd,NetworkChanged,0,0);});clock=std::make_unique<FrameClock>(hwnd,FrameReady);clock->selectMonitor();resize();ShowWindow(hwnd,SW_SHOW);UpdateWindow(hwnd);bool diagnostic=!options.verify.empty()||!options.screenshot.empty();if(!options.windowed&&!diagnostic)toggleFullscreen();if(diagnostic)SetTimer(hwnd,1,150,nullptr);MSG m{};int result;while((result=GetMessageW(&m,nullptr,0,0))>0){TranslateMessage(&m);DispatchMessageW(&m);}return result==-1?1:int(m.wParam);
    }
};

#include "verify.inc"
int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,PWSTR,int){
    fs::path report;
    try{check(CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED));struct Scope{~Scope(){CoUninitialize();}}scope;wchar_t exe[32768];DWORD n=GetModuleFileNameW(nullptr,exe,32768);if(!n||n>=32768)throw std::runtime_error("Cannot locate executable");Options o;o.config=fs::path(exe).parent_path()/L"config.json";int argc=0;auto argv=CommandLineToArgvW(GetCommandLineW(),&argc);if(!argv)throw std::runtime_error("Cannot read arguments");std::vector<std::wstring> args(argv+1,argv+argc);LocalFree(argv);
        for(size_t i=0;i<args.size();++i){auto a=args[i];auto next=[&](){if(++i>=args.size())throw std::runtime_error("Missing option value");return args[i];};if(a==L"--windowed")o.windowed=true;else if(a==L"--reduced-motion")o.reduced=true;else if(a==L"--config")o.config=fs::absolute(next());else if(a==L"--endpoint")o.endpoint=next();else if(a==L"--screenshot")o.screenshot=fs::absolute(next());else if(a==L"--verify"){o.verify=fs::absolute(next());report=o.verify;}else throw std::runtime_error("Unknown option: "+epsilon::narrow(a));}
        auto config=Config::parse(readFile(o.config));if(!o.verify.empty()||!o.screenshot.empty())o.endpoint.clear();Panel panel(std::move(config),std::move(o));return panel.run(instance);
    }catch(const std::exception& e){if(!report.empty()){try{writeFile(report,"{\"passed\":false,\"error\":"+quote(e.what())+"}");}catch(...){}}else MessageBoxW(nullptr,epsilon::wide(e.what()).c_str(),L"Epsilon Tactical startup error",MB_ICONERROR);return 1;}
}
