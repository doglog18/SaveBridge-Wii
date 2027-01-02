#pragma once
// Presentation-only UI primitives. Coordinates are in a 640x480 safe-area
// canvas. The Wii adapter maps them to the active XFB; host tests use the
// same renderer. No NAND, FAT, controller or restore dependencies here.
#include <algorithm>
#include <array>
#include <cstdint>
#include <string>
#include <vector>
#include <cstdlib>
#include "ui_nunito.h"

namespace sbwgui {
using std::string;using std::vector;
constexpr int W=640,H=480,LIST_ROWS=7,DETAIL_ROWS=12;
using Color=uint32_t;
constexpr Color bg=0xf3f8fc,panel=0xffffff,panel2=0xdceaf5,fg=0x27394b,muted=0x50687e,
 blue=0x0078af,green=0x087943,amber=0xab5300,red=0xba2443,white=0xffffff;
inline bool wide=false;
inline int motion=0,slide=0;
inline Color mixInk(Color a,Color b,int t){
 unsigned u=256-t;
 return ((((a&0xff00ff)*u+(b&0xff00ff)*t)>>8)&0xff00ff)|((((a&0xff00)*u+(b&0xff00)*t)>>8)&0xff00);
}
struct Rect{int x,y,w,h;bool contains(int px,int py)const{return px>=x&&py>=y&&px<x+w&&py<y+h;}};
inline Rect tile(int i){if(i==8)return {456,25,152,44};return {32+(i%2)*294,108+(i/2)*76,282,66};}
inline Rect row(int i){return {32,108+i*43,576,38};}
constexpr Rect prevButton{32,414,108,29},nextButton{500,414,108,29};
inline int hit(bool dash,int count,int page,int x,int y){
 if(dash){for(int i=0;i<count;i++)if(tile(i).contains(x,y))return i;return -1;}
 for(int r=0;r<LIST_ROWS;r++){int i=page*LIST_ROWS+r;if(i<count&&row(r).contains(x,y))return i;}
 return -1;
}
inline int pages(int count,int size=LIST_ROWS){return std::max(1,(count+size-1)/size);}
inline int moveSelection(int selected,int count,bool dash,int dx,int dy){
 if(count<=0)return -1;
 if(dash){
  if(count==9){
   if(selected==8)return dy>0?1:8;
   if(dy<0&&selected<2)return 8;
   count=8;
  }
  int next=selected+dy*2+dx;if(dx&&next/2!=selected/2)return selected;
  return next>=0&&next<count?next:selected;}
 if(dy)return (selected+dy+count)%count;
 return std::clamp(selected+dx*LIST_ROWS,0,count-1);
}
inline uint32_t packed(Color c){
 int r=(c>>16)&255,g=(c>>8)&255,b=c&255;
 int y=std::clamp(((66*r+129*g+25*b+128)>>8)+16,16,235);
 int cb=std::clamp(((-38*r-74*g+112*b+128)>>8)+128,16,240);
 int cr=std::clamp(((112*r-94*g-18*b+128)>>8)+128,16,240);
 return (uint32_t(y)<<24)|(uint32_t(cb)<<16)|(uint32_t(y)<<8)|uint32_t(cr);
}
struct Surface{
 uint32_t* data;int width,height,stride; // stride measured in YUYV pairs
 void rect(Rect rr,Color c){
  if(!data||rr.w<=0||rr.h<=0||width<2||height<=0||stride<width/2)return;
  if(rr.y>=95&&rr.y<445)rr.y+=slide;
  int x0=std::clamp(rr.x*width/W,0,width),x1=std::clamp((rr.x+rr.w)*width/W,0,width);
  int y0=std::clamp(rr.y*height/H,0,height),y1=std::clamp((rr.y+rr.h)*height/H,0,height);
  if(x0>=x1||y0>=y1)return;
  uint32_t v=packed(c);
  for(int y=y0;y<y1;y++){
   uint32_t* p=data+y*stride;
   int x=x0;
   if(x&1){p[x/2]=(p[x/2]&0xff000000u)|(v&0x00ffffffu);++x;}
   while(x+1<x1){p[x/2]=v;x+=2;}
   if(x<x1)p[x/2]=(p[x/2]&0x0000ff00u)|(v&0xffff00ffu);
  }
 }
 void fill(Color c){rect({0,0,W,H},c);}
 void frame(Rect r,Color c,int n=2){rect({r.x,r.y,r.w,n},c);rect({r.x,r.y+r.h-n,r.w,n},c);rect({r.x,r.y,n,r.h},c);rect({r.x+r.w-n,r.y,n,r.h},c);}
};
inline int fontHeight(int scale){return scale==4?38:scale==3?32:scale==2?23:17;}
inline int fontWidth(int scale){return fontHeight(scale)*(wide?78:100)/100;}
inline const unsigned char* shape(unsigned char ch){return face[(ch>=32&&ch<127?ch:'?')-32];}
inline int advance(unsigned char ch,int scale){return (shape(ch)[0]*fontWidth(scale)+12)/24;}
inline int width(const string& s,int scale=2){int w=0;for(unsigned char ch:s)w+=advance(ch,scale);return w;}
inline string fit(const string& s,int max,int scale=2){
 if(width(s,scale)<=max)return s;
 string out;int used=0,limit=std::max(0,max-width("...",scale));
 for(unsigned char ch:s){int a=advance(ch,scale);if(used+a>limit)break;out+=char(ch);used+=a;}return out+(max>=width("...",scale)?"...":"");
}
inline vector<string> wrap(const string& text,int max=544,int scale=2){
 vector<string> out;size_t pos=0;
 while(pos<text.size()){
  auto end=text.find('\n',pos);if(end==string::npos)end=text.size();
  string s=text.substr(pos,end-pos);pos=end+1;
  while(width(s,scale)>max&&!s.empty()){
   size_t n=0,space=string::npos;int used=0;
   while(n<s.size()&&used+advance((unsigned char)s[n],scale)<=max){if(s[n]==' ')space=n;used+=advance((unsigned char)s[n],scale);++n;}
   if(!n)n=1;
   if(space!=string::npos&&space>0)n=space;
   out.push_back(s.substr(0,n));s.erase(0,n);if(!s.empty()&&s[0]==' ')s.erase(0,1);
  }
  out.push_back(s);
 }
 if(out.empty())out.push_back("");
 return out;
}
inline void text(Surface& s,int x,int y,const string& value,Color c=fg,int scale=2,int max=576){
 const int h=fontHeight(scale),w=fontWidth(scale);
 if(y>=95&&y<445)y+=slide;
 y-=(h-scale*8)/2;
 // Blend glyph coverage into the existing YUYV pair. Each pixel has its own luma.
 uint32_t ink=packed(c);
 for(unsigned char ch:fit(value,max,scale)){
  auto glyph=shape(ch)+1;
  if(ch!=' ')for(int j=0;j<h;j++){
   int row=(j*24+h/2)/h;
   if(row>=24)continue;
   for(int i=0;i<w;i++){
    int col=(i*24+w/2)/w;
    if(col>=24)continue;
    int a=(glyph[row*12+col/2]>>(col%2?0:4))&15;
    if(!a)continue;
    int xx=x+i,yy=y+j;
    if(xx<0||xx>=W||yy<0||yy>=H)continue;
    for(int sy=yy*s.height/H;sy<(yy+1)*s.height/H;sy++)
     for(int sx=xx*s.width/W;sx<(xx+1)*s.width/W;sx++){
      auto& dst=s.data[sy*s.stride+sx/2];
      int shift=(sx&1)?8:24;
      auto blend=[&](int bit,int weight){
       return ((((dst>>bit)&255)*(15-weight)+((ink>>bit)&255)*weight+7)/15)<<bit;
      };
      dst=(dst&(0xff00ff00u^(255u<<shift)))|blend(shift,a)|blend(16,(a+1)/2)|blend(0,(a+1)/2);
     }
   }
  }
  x+=advance(ch,scale);
 }
}
inline Rect grow(Rect r,int n){return {r.x-n,r.y-n,r.w+2*n,r.h+2*n};}
inline void capsule(Surface& s,Rect r,int rad,Color top,Color bottom){
 rad=std::min({rad,r.w/2,r.h/2});
 for(int j=0;j<r.h;j++){
  int d=std::max(0,rad-1-std::min(j,r.h-1-j)),k=0;
  while((rad-k)*(rad-k)+d*d>rad*rad)++k;
  s.rect({r.x+k,r.y+j,r.w-2*k,1},mixInk(top,bottom,256*j/r.h));
 }
}
inline void shell(Surface& s,Rect r,bool focus=false,bool checked=false,bool primary=false){
 int rad=std::min(18,r.h/2);
 if(focus){
  capsule(s,grow(r,3+motion),rad+3,0x92edff,0x82dbff);
  capsule(s,grow(r,1),rad+1,0x00e5ff,0x008ad7);
 }else capsule(s,{r.x,r.y+2,r.w,r.h},rad,0xc7d7e5,0xb5c8d8);
 capsule(s,r,rad,focus?0x00ccff:checked?0x59c7ec:0xb6c6d4,focus?0x009ee4:0x9aafc1);
 capsule(s,grow(r,-2),rad-2,white,white);
 bool lit=checked||focus;
 capsule(s,grow(r,-3),rad-3,primary?0x33dafa:white,primary?0x007bc9:lit?0xa4eaff:0xdee7f1);
 if(r.h>32&&!primary)capsule(s,{r.x+6,r.y+4,r.w-12,r.h/3},rad-5,white,lit?0xe3faff:0xf9fbfd);
}
inline void centered(Surface& s,Rect r,const string& name,Color ink,int scale=2){
 auto v=fit(name,r.w-6,scale);
 text(s,r.x+(r.w-width(v,scale))/2,r.y+(r.h-scale*8)/2,v,ink,scale,r.w-6);
}
inline void button(Surface& s,Rect r,const string& label,Color c=panel2,bool focus=false){
 shell(s,r,focus,false,c==blue);
 centered(s,r,label,c==blue?white:c==panel?0x708497:fg);
}
inline void base(Surface& s,const string& title,const string& sub=""){
 for(int y=0;y<H;y++)s.rect({0,y,W,1},mixInk(y%3?white:0xf2f8fc,0xe6eff8,y/2));
 s.rect({0,89,W,3},0x32c9f2);
 text(s,32,24,title,fg,3,576);
 if(!sub.empty())text(s,32,61,sub,muted,2,576);
}
inline void footer(Surface& s,const string& label){
 for(int x=0;x<W;x+=4){
  int d=(x%320)-160;
  int y=449+d*d/3600;
  s.rect({x,y,4,H-y},0xc3edff);s.rect({x,y+4,4,H-y-4},0xe5f7ff);
 }
 centered(s,{30,452,580,24},label,muted);
}
inline void pointer(Surface& s,int x,int y){
 for(int i=0;i<2;i++){
  Color ink=i?white:0x153e59;
  for(int j=0;j<4;j++){
   Rect finger{x+5*j,y+(j?9+j:0),8,22};
   capsule(s,grow(finger,-i*2),4,ink,ink);
  }
  capsule(s,grow({x-6,y+17,29,16},-i*2),7,ink,ink);
 }
}
inline void icon(Surface& s,int x,int y,int id,Color c){
 auto pill=[&](int a,int b,int w,int h,Color ink,int radius=4){
  capsule(s,{x+a,y+b,w,h},radius,mixInk(ink,white,60),ink);
 };
 if(id<2){
  pill(0,22,38,13,c);pill(5,21,28,7,white);
  pill(14,1,10,21,c);
  for(int j=0;j<11;j++)s.rect({x+7+j,y+(id?11-j:12+j),24-2*j,2},c);
 }else if(id==2){
  pill(0,5,40,26,c,12);pill(0,18,12,17,c,6);pill(28,18,12,17,c,6);
  pill(5,15,13,4,white);pill(10,10,4,14,white);
  pill(24,16,5,5,white);pill(30,10,5,5,white);
 }else if(id==3){
  pill(1,0,36,36,0x8e4927,18);pill(5,7,28,29,0xffb979,14);
  pill(6,5,18,7,0x8e4927);pill(11,16,4,6,fg);pill(23,16,4,6,fg);
  pill(15,26,9,3,0x843d29);pill(13,24,3,3,fg);pill(23,24,3,3,fg);
 }else if(id==4){
  pill(0,3,17,10,c);pill(0,8,37,25,c);pill(3,11,31,14,white);pill(3,15,36,19,0x249bdf);
 }else if(id==5){
  pill(2,1,34,28,c,9);
  for(int j=0;j<10;j++)s.rect({x+4+j,y+25+j,30-2*j,1},c);
  for(int j=0;j<8;j++)pill(8+j,15+j,4,4,white);
  for(int j=0;j<16;j++)pill(15+j,22-j,4,4,white);
 }else if(id==6){
  for(int j=0;j<24;j++)pill(3+j,28-j,8,8,c);
  pill(18,0,20,19,c,9);pill(27,0,11,10,white);pill(5,29,4,4,white);
 }else{
  pill(2,2,26,32,c);pill(6,6,18,24,white);pill(4,3,14,33,0x869fb7);pill(21,15,17,6,c);
  for(int j=0;j<9;j++)s.rect({x+30+j,y+9+j,2,18-2*j},c);
 }
}
struct SourceRow{string title,date,counts;int symbol;};
inline void drawMenu(Surface& s,const string& title,const vector<string>& items,const string& sub,int sel,bool dash,int px=-1,int py=-1,const string& storage="",int usedPct=-1,const vector<SourceRow>* sources=nullptr){
 base(s,dash?"SaveBridge Wii":title,sub);
 if(dash){
  const std::array<Color,8> colors{0x008be9,0x00ac96,0x8252bd,0xf98929,0x218ed3,0x49ac38,0x607a91,0x435875};
  if(items.size()==9)button(s,tile(8),"Settings",panel2,sel==8);
  for(int i=0;i<std::min(8,int(items.size()));i++){
   Rect r=tile(i);shell(s,r,i==sel);
   int id=items.size()==7&&i>=5?i+1:i;
   icon(s,r.x+10,r.y+15,id,colors[id]);
   string label=items[i];
   const int available=r.w-60;
   // Keep "Game Saves" together when a combined action needs two lines.
   auto split=label.find(" & ");
   if(split!=string::npos&&width(label)>available)label[split]='\n';
   auto lines=wrap(label,available,2);
   int y=r.y+(r.h-int(std::min<size_t>(2,lines.size()))*20)/2;
   for(size_t n=0;n<std::min<size_t>(2,lines.size());n++)text(s,r.x+54,y+20*n,lines[n],fg,2,available);
  }
  if(!storage.empty()){
   text(s,32,415,storage,muted,2,390);
   if(usedPct>=0){s.rect({458,418,150,10},panel2);s.rect({458,418,150*std::clamp(usedPct,0,100)/100,10},blue);}
  }
 }else{
  int page=sel/LIST_ROWS;
  for(int r=0;r<LIST_ROWS;r++){
   int i=page*LIST_ROWS+r;if(i>=(int)items.size())break;
   Rect a=row(r);shell(s,a,i==sel);
   if(sources&&i<int(sources->size())){
    const auto& entry=(*sources)[i];
    const Color colors[]={0x0088d7,0x008976,0x7954b8,0xbf6a2e,0x426c98};
    icon(s,a.x+9,a.y+1,entry.symbol,colors[std::clamp(entry.symbol,0,4)]);
    text(s,a.x+56,a.y+2,entry.title,fg,2,253);
    text(s,a.x+56,a.y+21,entry.date,muted,1,253);
    auto counts=fit(entry.counts,250,2);
    text(s,a.x+a.w-15-width(counts,2),a.y+10,counts,blue,2,250);
    continue;
   }
   string name=items[i],id;auto at=name.rfind(" [");
   if(at!=string::npos&&name.back()==']'){id=name.substr(at+1);name.resize(at);}
   int idw=id.empty()?0:std::min(252,width(id,2)+14);
   text(s,a.x+13,a.y+11,name,fg,2,a.w-26-idw);
   if(idw)text(s,a.x+a.w-idw,a.y+11,id,muted,2,idw-8);
  }
  int n=pages(items.size());if(n>1){button(s,prevButton,"< Prev",page?panel2:panel);button(s,nextButton,"Next >",page+1<n?panel2:panel);}
  string counter=std::to_string(sel+1)+" / "+std::to_string(items.size())+(n>1?"   Page "+std::to_string(page+1)+"/"+std::to_string(n):"");
  text(s,320-width(counter,2)/2,419,counter,muted,2,360);
 }
 footer(s,"Point/D-pad   A: Select   B: Back   HOME: Exit");
 if(px>=0&&py>=0)pointer(s,px,py);
}
constexpr int COVER_COLS=4,COVER_ROWS=2,COVER_PER_PAGE=COVER_COLS*COVER_ROWS;
inline Rect coverTile(int i){return {32+(i%COVER_COLS)*146,99+(i/COVER_COLS)*154,138,148};}
inline int coverHit(int count,int page,int x,int y){
 for(int i=0;i<COVER_PER_PAGE;i++){int n=page*COVER_PER_PAGE+i;if(n<count&&coverTile(i).contains(x,y))return n;}
 return -1;
}
constexpr Rect coverPrev{32,407,104,34},coverList{146,407,108,34},coverDone{264,407,224,34},coverNext{500,407,108,34};
enum GridButton { PreviousPage, ListView, TogglePage, ContinueSelection, NextPage, ButtonCount };
constexpr std::array<Rect,ButtonCount> browseControls{coverPrev,coverList,Rect{},coverDone,coverNext};
constexpr std::array<Rect,ButtonCount> selectionControls{{
 {32,407,40,34},{80,407,76,34},{164,407,164,34},{336,407,224,34},{568,407,40,34}
}};
inline const auto& gridControls(bool multi){return multi?selectionControls:browseControls;}
inline bool coverControlEnabled(int control,int page,int count,bool multi,bool anySelected){
 switch(control){
  case PreviousPage:return page>0;
  case ListView:return true;
  case TogglePage:return multi&&count>0;
  case ContinueSelection:return multi&&anySelected;
  case NextPage:return page+1<pages(count,COVER_PER_PAGE);
  default:return false;
 }
}
inline int coverControlHit(int count,int page,int x,int y,bool multi,bool anySelected){
 for(int i=0;i<ButtonCount;i++)if(coverControlEnabled(i,page,count,multi,anySelected)&&gridControls(multi)[i].contains(x,y))return i;
 return -1;
}
inline int coverPageSelection(int selected,int count,int change){
 if(count<=0)return -1;
 int page=selected/COVER_PER_PAGE,newPage=std::clamp(page+change,0,pages(count,COVER_PER_PAGE)-1);
 if(newPage==page)return selected;
 return std::min(count-1,newPage*COVER_PER_PAGE+selected%COVER_PER_PAGE);
}
struct CoverFocus{int selected=0,control=-1;};
inline CoverFocus moveCoverFocus(CoverFocus f,int count,int dx,int dy,bool multi,bool anySelected){
 if(count<=0)return {-1,-1};
 f.selected=std::clamp(f.selected,0,count-1);
 int page=f.selected/COVER_PER_PAGE,first=page*COVER_PER_PAGE,last=std::min(count-1,first+COVER_PER_PAGE-1);
 auto enabled=[&](int c){return coverControlEnabled(c,page,count,multi,anySelected);};
 if(f.control>=0){
  if(dy<0){f.control=-1;return f;}
  if(dx)for(int c=f.control+dx;c>=0&&c<ButtonCount;c+=dx)if(enabled(c)){f.control=c;break;}
  return f;
 }
 int local=f.selected-first,col=local%COVER_COLS;
 if(dx){int nextCol=col+dx;if(nextCol>=0&&nextCol<COVER_COLS&&f.selected+dx<=last)f.selected+=dx;}
 else if(dy<0){if(local>=COVER_COLS)f.selected-=COVER_COLS;}
 else if(dy>0){
  if(local<COVER_COLS&&first+COVER_COLS<=last)f.selected=std::min(last,f.selected+COVER_COLS);
  else{
   // Match the column to the footer; skip controls unavailable on this page.
   auto tile=coverTile(local);
   int best=ListView,distance=W;
   for(int c=0;c<ButtonCount;c++)if(enabled(c)){
    auto button=gridControls(multi)[c];
    int delta=std::abs(button.x+button.w/2-(tile.x+tile.w/2));
    if(delta<distance){best=c;distance=delta;}
   }
   f.control=best;
  }
 }
 return f;
}
template<class Items,class Selected>
inline void togglePage(const Items& items,int first,Selected& chosen){
 int end=std::min<int>(items.size(),first+COVER_PER_PAGE);
 bool clear=true;
 for(int i=first;i<end;i++)if(!chosen.count(items[i].id))clear=false;
 for(int i=first;i<end;i++){
  if(clear)chosen.erase(items[i].id);
  else chosen.insert(items[i].id);
 }
}
enum class Badge { None, Male, Female };
struct CoverCard{string name,id;bool checked=false;int w=0,h=0;vector<uint32_t> rgb;Badge badge=Badge::None;string status{},state{};};
inline void genderIcon(Surface& s,int x,int y,Badge badge){
 bool female=badge==Badge::Female;
 Color c=female?0xde207c:0x007dba;
 int cx=x+(female?10:7),cy=y+(female?6:13);
 for(int j=-6;j<=6;j++)for(int i=-6;i<=6;i++){
  int d=i*i+j*j;
  if(d>=13&&d<=40)s.rect({cx+i,cy+j,1,1},c);
 }
 if(female){
  s.rect({x+9,y+11,3,10},c);s.rect({x+5,y+15,11,3},c);
 }else{
  for(int i=0;i<9;i++)s.rect({x+10+i,y+8-i,3,3},c);
  s.rect({x+11,y,10,3},c);s.rect({x+18,y,3,10},c);
 }
}
inline void drawCoverGrid(Surface& s,const string& title,const vector<CoverCard>& cards,int first,int total,int selected,bool multi,unsigned numSelected,int px=-1,int py=-1,int control=-1){
 int page=first/COVER_PER_PAGE,n=pages(total,COVER_PER_PAGE),focused=selected-first;
 string sub="Page "+std::to_string(page+1)+"/"+std::to_string(n)+" | ";
 if(focused>=0&&focused<(int)cards.size()){
  auto& card=cards[focused];
  if(card.badge==Badge::None&&!card.status.empty())
   sub+=card.status+" | "+card.name;
  else{
   sub+=card.name+" ["+card.id+"]";
   if(!card.status.empty())sub+=" | "+card.status;
  }
 }else sub+=multi?"Choose games":"Choose a game";
 if(multi)sub="Page "+std::to_string(page+1)+" of "+std::to_string(n)+"   |   "+std::to_string(numSelected)+" selected in total"+
  (focused>=0&&focused<int(cards.size())&&cards[focused].badge==Badge::None?"   |   "+cards[focused].status:"");
 base(s,title,sub);
 for(int i=0;i<(int)cards.size()&&i<COVER_PER_PAGE;i++){
  auto r=coverTile(i);auto& c=cards[i];shell(s,r,first+i==selected&&control<0,c.checked);
  // Eight cards fit the 480-line safe area. Downsample cached thumbnails
  // to fit, preserving aspect ratio without stretching the artwork.
  int artW=wide?68:88,artH=88;
  Rect ar{r.x+(r.w-artW)/2,r.y+5,artW,artH};
  if(c.w>0&&c.h>0&&c.w<=114&&c.h<=160&&c.rgb.size()==size_t(c.w)*c.h){
   int dw=artW,dh=std::max(1,c.h*artH/c.w);
   if(dh>artH){dh=artH;dw=std::max(1,c.w*artW/c.h);}
   int x0=ar.x+(ar.w-dw)/2,y0=ar.y+(ar.h-dh)/2;
   for(int y=0;y<dh;y++)for(int x=0;x<dw;x++){
    Color pixel=c.rgb[size_t(y*c.h/dh)*c.w+x*c.w/dw];
    if(c.badge==Badge::None||pixel!=0x25384f)s.rect({x0+x,y0+y,1,1},pixel);
   }
  }else{icon(s,r.x+53,r.y+22,2,muted);text(s,r.x+39,r.y+66,"No art",muted,2,85);}
  bool mii=c.badge!=Badge::None;
  int scale=width(c.name,2)>r.w-10?1:2;
  auto lines=wrap(c.name,r.w-10,scale);
  for(int j=0;j<std::min<int>(2,lines.size());j++)
   centered(s,{r.x+2,r.y+(lines.size()>1?93:100)+j*15,r.w-4,17},lines[j],fg,scale);
  if(!mii&&!c.state.empty()){
   Color ink=c.state=="Saved"?green:c.state=="Changed"?amber:c.state=="Check"?red:muted;
   centered(s,{r.x,r.y+123,r.w,20},c.state,ink,1);
  }else text(s,r.x+8,r.y+124,c.id,muted,2,r.w-(mii?40:16));
  if(mii)genderIcon(s,r.x+r.w-29,r.y+125,c.badge);
  if(multi){
   Rect check{r.x+6,r.y+6,21,21};
   capsule(s,check,11,0x90a6b8,0x597286);
   capsule(s,grow(check,-2),9,c.checked?0x1acfee:white,c.checked?0x007ac6:white);
   if(c.checked)for(int j=0;j<11;j++)s.rect({check.x+5+j,check.y+11-std::abs(4-j),3,3},white);
  }
 }
 const auto& controls=gridControls(multi);
 button(s,controls[PreviousPage],multi?"<":"< Prev",page?panel2:panel,control==PreviousPage);
 button(s,controls[ListView],"List",panel2,control==ListView);
 bool full=!cards.empty()&&std::all_of(cards.begin(),cards.end(),[](const auto& c){return c.checked;});
 if(multi)button(s,controls[TogglePage],full?"Clear page":"Select page",panel2,control==TogglePage);
 button(s,controls[ContinueSelection],multi?"Continue ("+std::to_string(numSelected)+")":std::to_string(page+1)+"/"+std::to_string(n),multi&&numSelected?blue:panel,control==ContinueSelection);
 button(s,controls[NextPage],multi?">":"Next >",page+1<n?panel2:panel,control==NextPage);
 footer(s,multi?"A: Toggle/Select   +/-: Page   B: Cancel":"A: Select   +/-: Page   B: Back");
 if(px>=0&&py>=0)pointer(s,px,py);
}
struct Counts{unsigned success=0,failed=0,skipped=0,notRun=0;string title;};
inline bool parseNumber(const string& line,const string& prefix,unsigned& out){
 auto p=line.find(prefix);if(p==string::npos)return false;p+=prefix.size();
 size_t n=p;while(n<line.size()&&line[n]>='0'&&line[n]<='9')++n;
 if(n==p||n-p>9)return false;
 out=static_cast<unsigned>(std::strtoul(line.substr(p,n-p).c_str(),nullptr,10));return true;
}
inline vector<Counts> parseCounts(const string& summary){
 vector<Counts> groups;size_t p=0;
 while(p<summary.size()){
  auto e=summary.find('\n',p);if(e==string::npos)break;
  string title=summary.substr(p,e-p);p=e+1;
  const string suffix=" results:";
  if(title.size()<=suffix.size()||title.compare(title.size()-suffix.size(),suffix.size(),suffix))continue;
  auto a=summary.find('\n',p);if(a==string::npos)break;auto b=summary.find('\n',a+1);if(b==string::npos)b=summary.size();
  Counts c;c.title=title.substr(0,title.size()-suffix.size());
  string l=summary.substr(p,a-p),m=summary.substr(a+1,b-a-1);
  if(parseNumber(l,"Successful: ",c.success)&&parseNumber(l,"Failed: ",c.failed)&&parseNumber(m,"Skipped: ",c.skipped)&&parseNumber(m,"Not attempted: ",c.notRun))groups.push_back(c);
 }
 return groups;
}
inline void countCard(Surface& s,Rect r,const string& label,unsigned number,Color color){
 shell(s,r);capsule(s,{r.x+6,r.y+10,4,r.h-20},2,color,color);
 text(s,r.x+15,r.y+10,label,muted,2,r.w-28);
 text(s,r.x+15,r.y+39,std::to_string(number),color,4,r.w-28);
}
inline void drawResults(Surface& s,const string& title,const Counts& c,int page,int total,bool complete,bool warnings,bool ready,const string& reportStatus=""){
 base(s,title,"Task results");
 Color status=!complete?red:(warnings?amber:green);
 text(s,32,105,!complete?"STOPPED / INCOMPLETE":warnings?"COMPLETE WITH WARNINGS":"COMPLETE",status,2);
 text(s,32,139,c.title,fg,2,576);
 countCard(s,{32,172,282,91},"Successful",c.success,green);
 countCard(s,{326,172,282,91},"Failed",c.failed,red);
 countCard(s,{32,274,282,91},"Skipped",c.skipped,amber);
 countCard(s,{326,274,282,91},"Not attempted",c.notRun,muted);
 text(s,32,379,reportStatus,muted,2,576);
 if(total>1)text(s,32,405,"Group "+std::to_string(page+1)+"/"+std::to_string(total)+"  (Left / Right)",muted,2);
 footer(s,ready?"A: Details   Left/Right: Groups   B: Menu":"Release all buttons...");
}
inline void drawPage(Surface& s,const string& title,const string& sub,const vector<string>& lines,int page,int count,const string& controls,Color accent=muted){
 base(s,title,sub);
 for(int i=0;i<count&&page*count+i<(int)lines.size();i++)text(s,36,110+i*24,lines[page*count+i],fg,2,568);
 text(s,36,413,"Page "+std::to_string(page+1)+"/"+std::to_string(pages(lines.size(),count)),accent,2);
 footer(s,controls);
}
inline unsigned percent(unsigned done,unsigned total){return total?unsigned(std::min<uint64_t>(100,uint64_t(done)*100/total)):0;}
inline void drawProgress(Surface& s,const string& title,const string& action,const string& item,unsigned done,unsigned total,unsigned success,unsigned failed,unsigned skipped,const string& warning="",const string& units="games"){
 base(s,title,"Please keep your Wii powered on");
 text(s,32,117,action,blue,2);
 auto lines=wrap(item,576,3);
 for(int n=0;n<std::min<int>(2,lines.size());n++)text(s,32,151+n*30,lines[n],fg,3,576);
 if(total){
  unsigned pct=percent(done,total);s.rect({32,227,576,22},panel2);s.rect({32,227,int(576*pct/100),22},blue);
  text(s,32,260,std::to_string(done)+" of "+std::to_string(total)+" "+units,muted,2);
  string p=std::to_string(pct)+"%";text(s,608-width(p,2),260,p,fg,2);
 }else{text(s,32,233,"Working... ",muted,2);s.rect({32,259,576,5},panel2);}
 countCard(s,{32,303,184,91},"Successful",success,green);
 countCard(s,{228,303,184,91},"Failed",failed,red);
 countCard(s,{424,303,184,91},"Skipped",skipped,amber);
 if(!warning.empty())text(s,32,414,warning,amber,2,576);
 footer(s,"Keep power on. Do not remove SD/USB.");
}
}
