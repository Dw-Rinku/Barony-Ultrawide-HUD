#include "version.hpp"
#include <GL/gl.h>
#include <algorithm>
#include <cmath>

#define SDL_MAIN_HANDLED
#include <SDL2/SDL.h>
static_assert(sizeof(void*)==8);
namespace {
struct Framebuffer { GLuint id, colour, depth, width, height; };
struct UiData {
    int *width, *height, *virtualWidth, *virtualHeight;
    float *scale;
    Framebuffer *ui;
};
UiData ui{};
using Bind=void (APIENTRY *)(GLenum,GLuint);
Bind normalBind=nullptr;
decltype(&SDL_GL_SetSwapInterval) normalInterval=nullptr;
decltype(&SDL_GL_SwapWindow) normalSwap=nullptr;
decltype(&SDL_PollEvent) normalPoll=nullptr;
decltype(&SDL_WarpMouseInWindow) normalWarp=nullptr;
decltype(&SDL_GetWindowSize) windowSize=nullptr;
decltype(&SDL_GetRelativeMouseMode) relativeMode=nullptr;
constexpr unsigned readTarget=0x8CA8, bothTargets=0x8D40;
bool applied=false, narrowed=false;
int vw=0, vh=0;
struct Region { int left, width; };
Region center(int w,int h){
    const int size=std::min(w,(h*16+4)/9);
    return {(w-size)/2,size};
}
bool active(){
    return applied && *ui.virtualWidth==vw && *ui.virtualHeight==vh &&
        *ui.height>=360 && *ui.width<=32768 && *ui.width*9>*ui.height*16;
}
int toGame(int x, int windowWidth, Region box){
    auto y=std::clamp(x-box.left,0,box.width-1);
    return (int)(((int64_t)y*windowWidth+box.width/2)/box.width);
}
int toWindow(int x, int windowWidth, Region box){
    return box.left+std::clamp((int)(((int64_t)x*box.width+windowWidth/2)/windowWidth),0,box.width-1);
}
void restore(){
    if(narrowed){
        glViewport(0,0,*ui.width,*ui.height);
        narrowed=false;
    }
}
void APIENTRY bindForUI(GLenum target, GLuint id){
    if(narrowed && (target==bothTargets || (target==readTarget && id && id!=ui.ui->id))) restore();
    normalBind(target,id);
    if(target!=readTarget || !id || id!=ui.ui->id || !active()) return;
    if(ui.ui->width!=unsigned(vw)||ui.ui->height!=unsigned(vh)) return;
    Region box=center(*ui.width,*ui.height);
    glViewport(box.left,0,box.width,*ui.height);
    narrowed=true; // also includes the software cursor drawn after Frame::postdraw
}
void SDLCALL swap(SDL_Window* w){
    restore(); // HDR directly on the backbuffer
    normalSwap(w);
}
int SDLCALL interval(int v){
    int result=normalInterval(v);
    if(applied) return result;
    auto glew=GetModuleHandleW(L"glew32.dll");
    auto slot=(Bind*)GetProcAddress(glew,"__glewBindFramebuffer");
    int w=*ui.width, h=*ui.height;
    float s=*ui.scale;
    if(!slot || !*slot || *ui.virtualWidth!=0 || *ui.virtualHeight!=0 ||
        h<360 || h>16384 || w>32768 || w*9<=h*16 || !(s>=0.50f && s<=1.00f)){
        return result;
    }
    vh=int(1440.f-720.f*((s-.5f)/.5f));
    vw=(vh*16+4)/9;
    normalBind=*slot; *slot=bindForUI;
    // Exactly the two dimensions consumed by Frame::guiInit before allocation.
    *ui.virtualWidth=vw; *ui.virtualHeight=vh;
    applied=true;
    return result;
}
int SDLCALL poll(SDL_Event* e){
    const int n=normalPoll(e);
    if(!n || !e || e->type!=SDL_MOUSEMOTION || !active() || relativeMode()) return n;
    const int raw=e->motion.x;
    const auto region=center(*ui.width,*ui.height);
    e->motion.x=toGame(raw,*ui.width,region);
    // Relative deltas, gameplay aiming, buttons and keyboard are never changed.
    return n;
}
void SDLCALL warp(SDL_Window* window,int x,int y){
    if(window && active() && !relativeMode()){
        int w=0,h=0; windowSize(window,&w,&h);
        if(w>0 && h>0) x=toWindow(x,w,center(w,h));
    }
    normalWarp(window,x,y);
}
}
extern "C" __declspec(dllexport) int SDLCALL SDL_DYNAPI_entry(unsigned v,void* table,unsigned len){
    HMODULE sdl=GetModuleHandleW(L"SDL2.dll");
    if(!sdl) return -1;
    auto entry=reinterpret_cast<decltype(&SDL_DYNAPI_entry)>(GetProcAddress(sdl,"SDL_DYNAPI_entry"));
    if(!entry) return -1;
    const int rc=entry(v,table,len);
    if(rc!=0 || v!=1 || len!=6488) return rc;
    HMODULE host=GetModuleHandleW(nullptr);
    HMODULE glew=GetModuleHandleW(L"glew32.dll");
    if(!checkedModule(sdl,sdlSha) || !checkedModule(glew,glewSha)) return rc;
#ifndef UI_UNIT_TEST
    if(!checkedModule(host,gameSha)) return rc;
    const uintptr_t b=(uintptr_t)host;
    ui={(int*)(b+0xc1f080),(int*)(b+0xc1f084),(int*)(b+0x10e097c),
        (int*)(b+0x10e0980),(float*)(b+0xc32324),(Framebuffer*)(b+0xc32390)};
#else
    extern UiData testData();
    ui=testData();
#endif
    void** f=(void**)table;
    // Only for the verified 64-bit SDL 2.0.22 distributed with this game.
    normalInterval=(decltype(normalInterval))f[524]; normalSwap=(decltype(normalSwap))f[526];
    normalPoll=(decltype(normalPoll))f[85]; normalWarp=(decltype(normalWarp))f[211];
    windowSize=(decltype(windowSize))f[487]; relativeMode=(decltype(relativeMode))f[213];
    if(!normalInterval||!normalSwap||!normalPoll||!normalWarp||!windowSize||!relativeMode) return rc;
    f[524]=(void*)interval; f[526]=(void*)swap; f[85]=(void*)poll; f[211]=(void*)warp;
    return rc;
}

