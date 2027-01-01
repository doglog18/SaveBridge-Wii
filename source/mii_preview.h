#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace sbwpreview {
using Color=uint32_t;
constexpr int side=88;
inline bool female(const unsigned char* record){return (record[0]&0x40)!=0;}

// Two samples per axis, only while constructing a thumbnail. The page cache
// holds the same 88x88 RGB arrays as the game grid.
struct Canvas {
 static constexpr int n=2*side;
 std::vector<Color> p=std::vector<Color>(n*n,0x25384f);
 static Color mix(Color a,Color b,int t){
  int u=256-t;
  return ((((a&0xff00ff)*u+(b&0xff00ff)*t)>>8)&0xff00ff)
       | ((((a&0x00ff00)*u+(b&0x00ff00)*t)>>8)&0x00ff00);
 }
 static Color lit(Color c,int amount){
  return mix(c,amount<0?0:0xffffff,std::min(180,std::abs(amount)));
 }
 void dot(int x,int y,Color c){if(unsigned(x)<n&&unsigned(y)<n)p[y*n+x]=c;}
 void oval(int x,int y,int w,int h,Color c,int rim=0,bool light=false){
  if(w<1||h<1)return;
  for(int j=-h;j<=h;j++){
   int r=int(w*std::sqrt(1.f-float(j*j)/(h*h)));
   int inner=0;
   if(rim&&h>rim&&std::abs(j)<h-rim)
    inner=int((w-rim)*std::sqrt(1.f-float(j*j)/((h-rim)*(h-rim))));
   for(int i=-r;i<=r;i++)if(std::abs(i)>=inner)
    dot(x+i,y+j,light?lit(c,17-23*j/h-36*i*i/(w*w)-24*j*j/(h*h)):c);
  }
 }
 void arc(int x,int y,int w,int rise,int slope,int thickness,Color c){
  for(int i=-w;i<=w;i++)oval(x+i,y+rise*i*i/(w*w)+slope*i/w,thickness,thickness,c);
 }
 std::vector<Color> finish() const {
  std::vector<Color> out(side*side);
  for(int y=0;y<side;y++)for(int x=0;x<side;x++){
   const auto* q=&p[2*y*n+2*x];
   out[y*side+x]=mix(mix(q[0],q[1],128),mix(q[n],q[n+1],128),128);
  }
  return out;
 }
};

// Wii record layout https://wiibrew.org/wiki/Mii_data
// Style numbers are non-sequential. These are original approximate silhouettes.
enum Cut { Crop,Part,Bob,Long,Fringe,Spikes,Curls,Buzz,Bald,Tails,Bun,Receding };
inline Cut haircut(int id){
 constexpr Cut styles[]={
  Bob,Part,Crop,Part,Fringe,Bob,Part,Bun, Crop,Part,Bob,Part,Long,Crop,Long,Long,
  Part,Long,Fringe,Bob,Bun,Long,Tails,Crop, Long,Part,Long,Long,Fringe,Bob,Bald,Spikes,
  Long,Part,Long,Curls,Bun,Part,Bob,Receding, Fringe,Part,Buzz,Part,Fringe,Buzz,Long,Curls,
  Crop,Spikes,Part,Long,Fringe,Crop,Curls,Receding, Part,Crop,Long,Tails,Part,Fringe,Part,Bun,
  Bob,Curls,Crop,Part,Buzz,Tails,Curls,Long
 };
 static_assert(sizeof(styles)/sizeof(*styles)==72);
 return unsigned(id)<72?styles[id]:Crop;
}

[[gnu::noinline]] inline std::vector<Color> portrait(const unsigned char* r,size_t len){
 if(!r||len<74)return {};
 auto word=[&](int i){return int(r[i])*256+r[i+1];};
 const int face=word(32),hair=word(34),brow=word(38),eyes=word(42),
           nose=word(44),mouth=word(46),spec=word(48),beard=word(50),mole=word(52);
 constexpr Color shirts[]={0xe62824,0xff821a,0xffd527,0x89cb22,0x00a04c,0x165ad4,
  0x28b6ee,0xff79ac,0x903dbe,0x844321,0xf8fafc,0x303237};
 constexpr Color skin[]={0xffdbb4,0xffc38b,0xe9a471,0xc78252,0x975335,0x663923};
 constexpr Color hairColors[]={0x211d1b,0x392119,0x63361e,0x872e19,0x878381,0x88512c,0xbd7836,0xf3c65e};
 constexpr Color iris[]={0x18191a,0x6a7379,0x74402c,0x466c8c,0x305cb1,0x238257};
 constexpr Color frames[]={0x1b191a,0x783f22,0xba2029,0x354ba0,0xb6872c,0x858585};
 const int fav=(r[1]>>1)&15,style=hair>>9,shape=face>>13;
 Color shirt=fav<12?shirts[fav]:0x8392a2,base=skin[std::min(5,(face>>10)&7)],
       locks=hairColors[(hair>>6)&7],stubble=hairColors[(beard>>9)&7],ink=0x241916;
 Canvas a;
 constexpr int widths[]={47,48,54,46,53,50,49,49},heights[]={62,60,57,64,58,60,62,63};
 int w=widths[shape],h=heights[shape],part=(hair&32)?-1:1;
 const Cut cut=haircut(style);
 a.oval(88,88,87,87,0x9ebacb);
 a.oval(88,88,84,84,0xe1f2fa,0,true);
 if(cut==Long||cut==Bob||cut==Tails){
  for(int d:{-1,1})a.oval(88+d*(cut==Tails?56:31),cut==Long?94:78,
    cut==Tails?18:31,cut==Long?68:51,locks,0,true);
 }
 if(cut==Bun)a.oval(88,20,23,20,locks,0,true);
 a.oval(88,189,43+r[23]/12,49,shirt,0,true);
 a.oval(88,141,15,12,Canvas::lit(base,-52));
 for(int d:{-1,1}){
  a.oval(88+d*w,87,11,15,base,0,true);
  a.oval(88+d*(w+3),88,4,7,Canvas::lit(base,-48));
 }
 // A rounded jaw for the broader face types, tapered cheeks for the rest.
 for(int j=-h;j<=h;j++){
  float t=float(j)/h;
  int span=int(w*std::sqrt(std::max(0.f,1.f-t*t)));
  if(j>0){
   if(shape==2||shape==4||shape==7)span=int(span*(1.f+.22f*t*t));
   if(shape==1||shape==3||shape==6)span-=j/9;
  }
  for(int i=-span;i<=span;i++){
   int light=18-45*i*i/(w*w)-30*j*j/(h*h)-j/4-i/5;
   bool jaw=(beard&0x3000)&&j>25&&j>h-13-i*i/82;
   a.dot(88+i,80+j,Canvas::lit(jaw?stubble:base,light));
  }
 }
 if(cut!=Bald){
  int hw=w+(cut==Buzz?2:9);
  for(int i=-hw;i<=hw;i++){
   int x=part*i,edge=std::abs(i),top=68-int((cut==Buzz?51:62)*std::sqrt(1.f-float(i*i)/(hw*hw)));
   int bottom=42+edge*edge/160;
   switch(cut){
    case Part:case Long:case Bob:
     bottom=31+std::abs(x+18)/2+edge*edge/260;
     if(style==14||style==71||style==19)bottom=49+edge*edge/250-(x+80)%19/3;
     break;
    case Fringe:bottom=52+(x+80)%20/3;break;
    case Spikes:top=std::max(1,top+5-std::abs((x+90)%21-10));bottom+=((x+90)%16)/2;break;
    case Buzz:bottom=35+edge*edge/120;break;
    case Receding:bottom=15+edge*edge/50;break;
    default:break;
   }
   if(edge>w-9)bottom+=std::min(29,(edge-w+9)*3);
   bottom=std::min(84,bottom);
   for(int y=top;y<=bottom;y++){
    int sheen=std::max(0,26-2*std::abs(y-top-12));
    a.dot(88+i,y,Canvas::lit(locks,sheen-35*i*i/(hw*hw)-i/5-(y>bottom-5?24:0)));
   }
  }
  if(cut==Curls)for(int i=-3;i<=3;i++)a.oval(88+i*15,22+3*i*i,16,18,locks,0,true);
 }
 const int eye=r[40]>>2,eyeY=62+2*(r[41]&31),gap=17+2*((eyes>>5)&15),size=(eyes>>9)&7;
 int browType=r[36]>>3;
 for(int d:{-1,1}){
  int x=88+d*gap,by=47+2*((brow>>4)&31),bx=88+d*(17+2*(brow&15));
  int tilt=((word(36)>>6)&15)-6;
  if(browType!=6){
   int thick=(browType==0||browType==19)?2:3;
   a.arc(bx,by,8+((brow>>9)&15),browType==19?5:browType==1?0:3,d*tilt,thick,hairColors[brow>>13]);
  }
  int tiltEye=d*((r[41]>>5)-4);
  Color eyeColor=iris[std::min(5,eyes>>13)];
  int radius=3+size;
  bool lashes=eye==20||eye==30||eye==35||eye==37||eye==38||eye==40;
  if(eye==11||eye==12||eye==36){
   a.arc(x,eyeY,5+size,eye==11?4:-3,tiltEye,2,ink);
  }else{
   // Leave at least two output pixels of white on either side of the iris.
   bool round=eye==43||eye==44||eye==2||eye==20||eye==4;
   int tall=(eye==17||eye==18||eye==32)?std::max(3,radius-2):radius+(round?1:2);
   int wide=radius+(round?4:6);
   a.oval(x,eyeY,wide,tall+1,0xfffdfa);
   a.oval(x,eyeY,radius,tall,eyeColor);
   a.oval(x,eyeY,std::max(2,radius-3),std::max(2,tall-3),0x151418);
   if(!round)a.arc(x,eyeY-tall,4+size,3,tiltEye,2,ink);
   int light=radius>=5?2:1;
   a.oval(x-light,eyeY-light,light,light,0xffffff);
  }
  if(lashes){
   a.arc(x,eyeY-radius,radius+1,3,tiltEye,2,ink);
   for(int k=0;k<6;k++)a.oval(x+d*(radius+k),eyeY-radius+2-k,2,1,ink);
  }
  int feature=(face>>6)&15;
  if(feature==5||feature==6)for(int k=0;k<3;k++)
   a.oval(x+d*(4+k*4),eyeY+13+(k==1?3:0),1,2,Canvas::lit(base,-97));
  if(feature==9)a.oval(x+d*6,eyeY+15,9,4,Canvas::mix(base,0xe96953,105));
 }
 int ny=83+2*((nose>>3)&31),ns=3+((nose>>8)&15),nt=nose>>12;
 if(nt==1||nt==10){
  for(int k=0;k<=ns;k++)a.oval(88-k/2,ny-ns+k,1,2,ink);
  a.arc(88,ny+1,ns/2,0,1,1,ink);
 }else if(nt==2||nt==5||nt==7){
  a.oval(88,ny,ns+2,ns,Canvas::lit(base,-42),0,true);
  for(int d:{-1,1})a.oval(88+d*ns/2,ny+2,2,2,ink);
 }else a.arc(88,ny,ns,-3,0,2,Canvas::lit(base,-140));
 int lip=7+((mouth>>5)&15),type=mouth>>11,my=91+2*(mouth&31);
 Color lipInk=(mouth&0x600)?0xaa3336:ink;
 if(type==6||type==12||type==13||type==15||type==20){
  a.oval(88,my,lip+2,7,lipInk);a.oval(88,my-1,lip,4,0xfffdf8);
 }else if(type==8||type==14||type==23){
  a.oval(88,my,lip/2+1,6,lipInk);a.oval(88,my,lip/2-1,3,0x602623);
 }else{
  int curve=(type==1||type==19||type==22)?-4:(type==17||type==3)?4:0;
  if(type==21||type==22)a.oval(88,my,lip,4,(mouth&0x600)?0xdd6564:0xb56b52);
  a.arc(88,my+1,lip,curve,0,2,lipInk);
 }
 if(beard>>14)for(int d:{-1,1}){
  int extent=6+((beard>>5)&15);
  a.arc(88+d*extent,90+2*(beard&31),extent,2,d*3,2+(beard>>14),stubble);
 }
 if(mole>>15)a.oval(56+4*((mole>>1)&31),62+2*((mole>>6)&31),2+((mole>>11)&15)/3,3,ink);
 int glasses=spec>>12;
 if(glasses){
  int y=66+2*(spec&31),rad=14+((spec>>5)&7);
  Color color=frames[std::min(5,(spec>>9)&7)];
  a.arc(88,y-2,5,1,0,2,color);
  for(int d:{-1,1}){
   int x=88+d*(rad+3);
   bool square=glasses==1||glasses==3||glasses==5||glasses==7;
   int height=square?rad-6:rad-2;
   for(int j=-height;j<=height;j++){
    int half=square?rad-std::max(0,std::abs(j)-height+4):int(rad*std::sqrt(1.f-float(j*j)/(height*height)));
    for(int i=-half;i<=half;i++){
     if(std::abs(i)>half-3||std::abs(j)>height-3)a.dot(x+i,y+j,color);
     else if(glasses>=7)a.dot(x+i,y+j,Canvas::lit(color,-j*3));
    }
   }
   a.arc(x+d*(rad+3),y-4,4,0,-d,2,color);
  }
 }
 return a.finish();
}
}
