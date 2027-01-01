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
#include "ui_font8x8.h"

namespace sbwgui {
using std::string;using std::vector;
constexpr int W=640,H=480,LIST_ROWS=7,DETAIL_ROWS=12;
using Color=uint32_t;
constexpr Color bg=0x101b2e,panel=0x1c2c43,panel2=0x253a55,fg=0xf1f6fd,muted=0xb4c7dc,
 blue=0x60b9ff,green=0x79e4b2,amber=0xffcc73,red=0xff9292,white=0xffffff;
struct Rect{int x,y,w,h;bool contains(int px,int py)const{return px>=x&&py>=y&&px<x+w&&py<y+h;}};
inline Rect tile(int i){return {32+(i%2)*294,108+(i/2)*76,282,66};}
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
 if(dash){int next=selected+dy*2+dx;if(dx&&next/2!=selected/2)return selected;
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
inline unsigned glyph(unsigned char ch){return ch>=32&&ch<127?ch:'?';}
inline void bounds(unsigned ch,int& lo,int& hi){
 lo=8;hi=-1;for(int y=0;y<8;y++)for(int x=0;x<8;x++)if(font8x8_basic[ch][y]&(1u<<x)){lo=std::min(lo,x);hi=std::max(hi,x);}
 if(hi<lo){lo=0;hi=2;}
}
inline int advance(unsigned char ch,int scale){
 if(ch==' ')return 4*scale;
 int lo,hi;bounds(glyph(ch),lo,hi);return (hi-lo+2)*scale;
}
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
 string v=fit(value,max,scale);
 for(unsigned char ch:v){
  if(ch==' '){x+=4*scale;continue;}
  unsigned g=glyph(ch);int lo,hi;bounds(g,lo,hi);
  for(int r=0;r<8;r++)for(int col=lo;col<=hi;col++)if(font8x8_basic[g][r]&(1u<<col))s.rect({x+(col-lo)*scale,y+r*scale,scale,scale},c);
  x+=(hi-lo+2)*scale;
 }
}
inline void button(Surface& s,Rect r,const string& label,Color c=panel2){
 s.rect(r,c);text(s,r.x+(r.w-std::min(r.w-12,width(label,2)))/2,r.y+(r.h-16)/2,label,fg,2,r.w-12);
}
inline void base(Surface& s,const string& title,const string& sub=""){
 s.fill(bg);s.rect({0,0,W,90},0x15253a);s.rect({32,88,576,2},0x365573);
 text(s,32,25,title,fg,3,576);
 if(!sub.empty())text(s,32,61,sub,muted,2,576);
}
inline void footer(Surface& s,const string& label){
 s.rect({0,449,W,31},0x101b2e);text(s,32,453,label,muted,2,576);
}
inline void pointer(Surface& s,int x,int y){
 // High-contrast crosshair visible on both dark background and selected tile.
 s.rect({x-7,y-1,15,3},bg);s.rect({x-1,y-7,3,15},bg);
 s.rect({x-6,y,13,1},white);s.rect({x,y-6,1,13},white);
 s.frame({x-4,y-4,9,9},white,1);
}
inline void icon(Surface& s,int x,int y,int id,Color c){
 // Original geometric icons; all strokes are thick enough for 480i.
 switch(id){
  case 0:case 1:
   s.frame({x,y+18,29,12},c,3);s.rect({x+13,y+2,3,18},c);
   if(id==0){s.rect({x+7,y+11,15,3},c);s.rect({x+10,y+14,9,3},c);}
   else{s.rect({x+7,y+10,15,3},c);s.rect({x+10,y+7,9,3},c);}
   break;
  case 2:s.frame({x,y+5,32,22},c,3);s.rect({x+5,y+14,12,3},c);s.rect({x+10,y+9,3,13},c);s.rect({x+23,y+11,4,4},c);s.rect({x+26,y+19,4,4},c);break;
  case 3:s.rect({x+10,y+3,12,11},c);s.frame({x+4,y+17,24,12},c,3);break;
  case 4:s.frame({x,y+8,31,20},c,3);s.rect({x+3,y+4,13,5},c);break;
  case 8:s.frame({x+3,y+2,27,28},c,3);s.rect({x+9,y+15,4,8},c);s.rect({x+13,y+19,5,4},c);s.rect({x+17,y+11,4,9},c);s.rect({x+21,y+7,4,6},c);break;
  case 5:s.frame({x+6,y+6,20,20},c,4);s.rect({x+12,y,8,6},c);s.rect({x+12,y+26,8,6},c);s.rect({x,y+12,6,8},c);s.rect({x+26,y+12,6,8},c);break;
  default:s.frame({x+1,y+3,21,26},c,3);s.rect({x+12,y+14,20,3},c);s.rect({x+25,y+10,4,11},c);break;
 }
}
inline void drawMenu(Surface& s,const string& title,const vector<string>& items,const string& sub,int sel,bool dash,int px=-1,int py=-1,const string& storage="",int usedPct=-1){
 base(s,dash?"SaveBridge Wii":title,sub);
 if(dash){
  const std::array<Color,8> colors{0x214b76,0x19534d,0x45396b,0x684321,0x254969,0x26564a,0x354358,0x3e4353};
  for(int i=0;i<(int)items.size();i++){
   Rect r=tile(i);s.rect(r,colors[items.size()==7&&i>=5?i+1:std::min(i,7)]);if(i==sel)s.frame(r,blue,3);
   icon(s,r.x+13,r.y+17,items.size()==8&&i==5?8:items.size()==8&&i>5?i-1:i,i==sel?white:muted);
   string label=items[i];auto lines=wrap(label,r.w-64,2);
   int y=r.y+(r.h-int(std::min<size_t>(2,lines.size()))*20)/2;
   for(size_t n=0;n<std::min<size_t>(2,lines.size());n++)text(s,r.x+56,y+20*n,lines[n],fg,2,r.w-64);
  }
  if(!storage.empty()){
   text(s,32,415,storage,muted,2,390);
   if(usedPct>=0){s.rect({458,418,150,10},panel2);s.rect({458,418,150*std::clamp(usedPct,0,100)/100,10},blue);}
  }
 }else{
  int page=sel/LIST_ROWS;
  for(int r=0;r<LIST_ROWS;r++){
   int i=page*LIST_ROWS+r;if(i>=(int)items.size())break;
   Rect a=row(r);s.rect(a,i==sel?panel2:panel);if(i==sel){s.rect({a.x,a.y,5,a.h},blue);s.frame(a,blue,2);}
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
enum GridButton { PreviousPage, ListView, ToggleAll, ContinueSelection, NextPage, ButtonCount };
constexpr std::array<Rect,ButtonCount> browseControls{coverPrev,coverList,Rect{},coverDone,coverNext};
constexpr std::array<Rect,ButtonCount> selectionControls{{
 {32,407,40,34},{80,407,76,34},{164,407,164,34},{336,407,224,34},{568,407,40,34}
}};
inline const auto& gridControls(bool multi){return multi?selectionControls:browseControls;}
inline bool coverControlEnabled(int control,int page,int count,bool multi,bool anySelected){
 switch(control){
  case PreviousPage:return page>0;
  case ListView:return true;
  case ToggleAll:return multi&&count>0;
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
enum class Badge { None, Male, Female };
struct CoverCard{string name,id;bool checked=false;int w=0,h=0;vector<uint32_t> rgb;Badge badge=Badge::None;string status{},state{};};
inline void genderIcon(Surface& s,int x,int y,Badge badge){
 bool female=badge==Badge::Female;
 Color c=female?0xff9fcd:0x70d5ff;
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
  // Pagination is already in the footer. Keep the block count visible even for long titles.
  if(card.badge==Badge::None&&!card.status.empty())
   sub=card.status+" | "+card.id+" | "+card.name;
  else{
   sub+=card.name+" ["+card.id+"]";
   if(!card.status.empty())sub+=" | "+card.status;
  }
 }else sub+=multi?"Choose games":"Choose a game";
 base(s,title,sub);
 for(int i=0;i<(int)cards.size()&&i<COVER_PER_PAGE;i++){
  auto r=coverTile(i);auto& c=cards[i];s.rect(r,c.checked?0x203b36:panel);
  if(first+i==selected&&control<0)s.frame(r,blue,3);
  // Eight cards fit the 480-line safe area. Downsample cached thumbnails
  // to fit, preserving aspect ratio without stretching the artwork.
  constexpr int artW=88,artH=88;
  Rect ar{r.x+(r.w-artW)/2,r.y+5,artW,artH};s.rect(ar,panel2);
  if(c.w>0&&c.h>0&&c.w<=114&&c.h<=160&&c.rgb.size()==size_t(c.w)*c.h){
   int dw=artW,dh=std::max(1,c.h*dw/c.w);
   if(dh>artH){dh=artH;dw=std::max(1,c.w*dh/c.h);}
   int x0=ar.x+(ar.w-dw)/2,y0=ar.y+(ar.h-dh)/2;
   for(int y=0;y<dh;y++)for(int x=0;x<dw;x++)s.rect({x0+x,y0+y,1,1},c.rgb[size_t(y*c.h/dh)*c.w+x*c.w/dw]);
  }else{icon(s,r.x+53,r.y+22,2,muted);text(s,r.x+39,r.y+66,"No art",muted,2,85);}
  auto lines=wrap(c.name,r.w-16,2);
  for(int j=0;j<std::min<int>(2,lines.size());j++){
   string label=lines[j];if(j==1&&lines.size()>2)label+="...";
   text(s,r.x+8,r.y+96+j*17,label,fg,2,r.w-16);
  }
  bool mii=c.badge!=Badge::None;
  if(!mii&&!c.state.empty()){
   Color ink=c.state=="Saved"?green:c.state=="Changed"?0xffcf64:c.state=="Check"?0xff8888:muted;
   text(s,r.x+8,r.y+128,c.state,ink,2,r.w-16);
  }else text(s,r.x+8,r.y+130,c.id,muted,2,r.w-(mii?40:16));
  if(mii)genderIcon(s,r.x+r.w-29,r.y+125,c.badge);
  if(multi){
   Rect check{r.x+7,r.y+7,17,17};s.rect(check,c.checked?green:panel2);s.frame(check,c.checked?green:muted,2);
   if(c.checked){s.rect({check.x+4,check.y+8,3,5},bg);s.rect({check.x+7,check.y+11,4,3},bg);s.rect({check.x+10,check.y+5,3,8},bg);}
  }
 }
 const auto& controls=gridControls(multi);
 button(s,controls[PreviousPage],multi?"<":"< Prev",page?panel2:panel);
 button(s,controls[ListView],"List");
 if(multi)button(s,controls[ToggleAll],numSelected==unsigned(total)?"Clear all":"Select all",0x284971);
 button(s,controls[ContinueSelection],multi?"Continue ("+std::to_string(numSelected)+")":std::to_string(page+1)+"/"+std::to_string(n),multi&&numSelected?0x19534d:panel);
 button(s,controls[NextPage],multi?">":"Next >",page+1<n?panel2:panel);
 if(coverControlEnabled(control,page,total,multi,numSelected!=0))s.frame(controls[control],blue,3);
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
 s.rect(r,panel);s.rect({r.x,r.y,5,r.h},color);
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
