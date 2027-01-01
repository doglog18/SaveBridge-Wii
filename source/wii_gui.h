#pragma once
#include <gccore.h>
#include <ogc/conf.h>
#include <wiiuse/wpad.h>
#include <cmath>
#include "gui_layout.h"

// CPU-rendered double-buffered XFB UI. The original console has its own
// framebuffer and is still rendered/logged by existing diagnostics. No
// graphics code calls storage or NAND APIs.
namespace sbwgui {
class WiiUI {
 void* buffers[2]{nullptr,nullptr};
 void* console=nullptr;
 GXRModeObj* mode=nullptr;
 int writeIndex=0;
 bool enabled=false,showing=false;
 int px=-1,py=-1,lastX=-1,lastY=-1;
 bool irValid=false,pointerActive=false,remoteKey=false,irConfigured=false;
 string operationTitle,action,item,warning,units="games";
 unsigned done=0,total=0,success=0,failed=0,skipped=0;
public:
 bool animations=true;
 // Redraw only on navigation, never in storage loops or confirmation handling.
 template<class Draw>void animate(bool entering,bool changed,Draw draw){
  if(animations&&changed&&!pointing()){
   for(int step:{2,1}){
    motion=step;slide=entering?step*step*2:0;
    frame(draw);
   }
   motion=slide=0;
  }
  frame(draw);
 }
 bool active()const{return enabled;}
 bool init(GXRModeObj* m,void* consoleBuffer){
  mode=m;console=consoleBuffer;
  if(!mode||mode->fbWidth<320||mode->fbWidth>720||(mode->fbWidth&1)||mode->xfbHeight<200||mode->xfbHeight>576)return false;
  for(auto& b:buffers){
   void* raw=SYS_AllocateFramebuffer(mode);
   if(!raw){
    for(auto& prior:buffers){if(prior){free(MEM_K1_TO_K0(prior));prior=nullptr;}}
    return false;
   }
   b=MEM_K0_TO_K1(raw);VIDEO_ClearFrameBuffer(mode,b,COLOR_BLACK);
  }
  enabled=true;return true;
 }
 template<class Draw>void frame(Draw draw){
  if(!enabled)return;
  // SYS_AllocateFramebuffer pads the XFB width to 16 pixels.
  Surface s{reinterpret_cast<uint32_t*>(buffers[writeIndex]),mode->fbWidth,mode->xfbHeight,((mode->fbWidth+15)&~15)/2};
  draw(s);VIDEO_SetNextFramebuffer(buffers[writeIndex]);VIDEO_Flush();VIDEO_WaitVSync();
  showing=true;writeIndex^=1;
 }
 void consoleView(){if(enabled&&showing){VIDEO_SetNextFramebuffer(console);VIDEO_Flush();VIDEO_WaitVSync();showing=false;}}
 void begin(const string& title){
  if(!enabled)return;
  operationTitle=title;action="Preparing";units="games";item="";warning.clear();done=total=success=failed=skipped=0;
  renderProgress();
 }
 void stage(const string& label){
  if(!enabled)return;
  action=label;item.clear();renderProgress();
 }
 void scan(const string& a,unsigned index,unsigned n,const string& t,const string& unit="games"){
  if(!enabled)return;
  action=a;item=t;units=unit;total=n;done=index?index-1:0;renderProgress();
 }
 void counts(unsigned good,unsigned bad,unsigned skip){
  if(!enabled)return;
  success=good;failed=bad;skipped=skip;
  done=std::min(total,good+bad+skip);renderProgress();
 }
 void warn(const string& msg){if(enabled){warning=msg;renderProgress();}}
 void renderProgress(){frame([&](Surface& s){drawProgress(s,operationTitle,action,item,done,total,success,failed,skipped,warning,units);});}
 bool pollPointer(){
  if(!enabled)return false;
  // The first remote may connect after initialization or reconnect later.
  // Configure IR only once a remote is connected.
  u32 extension=0;
  if(WPAD_Probe(WPAD_CHAN_0,&extension)!=WPAD_ERR_NONE){
   irConfigured=false;bool changed=irValid;irValid=pointerActive=false;
   px=py=lastX=lastY=-1;return changed;
  }
  if(!irConfigured){
   irConfigured=WPAD_SetDataFormat(WPAD_CHAN_0,WPAD_FMT_BTNS_ACC_IR)==WPAD_ERR_NONE
    &&WPAD_SetVRes(WPAD_CHAN_0,W,H)==WPAD_ERR_NONE;
  }
  ir_t ir{};WPAD_IR(WPAD_CHAN_0,&ir);
  if(!ir.valid||!std::isfinite(ir.x)||!std::isfinite(ir.y)||ir.x<0||ir.x>=W||ir.y<0||ir.y>=H){
   bool changed=irValid;irValid=false;pointerActive=false;px=py=lastX=lastY=-1;return changed;
  }
  int x=std::clamp(int(ir.x),0,W-1),y=std::clamp(int(ir.y),0,H-1);
  bool moved=!irValid||std::abs(x-lastX)+std::abs(y-lastY)>=6;
  irValid=true;px=x;py=y;
  if(moved){lastX=x;lastY=y;pointerActive=true;}
  return moved;
 }
 bool pointing()const{return irValid&&pointerActive;}
 int x()const{return pointing()?px:-1;}int y()const{return pointing()?py:-1;}
 void useButtons(){pointerActive=false;}
 void remote(bool v){remoteKey=v;}
 bool rumbleEnabled=true;
 void feedback(){
  if(!rumbleEnabled)return;
  if(!enabled||!remoteKey)return;
  WPAD_Rumble(WPAD_CHAN_0,1);VIDEO_WaitVSync();VIDEO_WaitVSync();WPAD_Rumble(WPAD_CHAN_0,0);
 }
};
}
