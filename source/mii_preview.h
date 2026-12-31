#pragma once
#include <cstdint>
#include <vector>
#include <algorithm>

namespace sbwpreview {
using Color=uint32_t;
constexpr int side=88;

// Read the Wii's big-endian appearance fields directly, independent of host
// bitfield layout (https://wiibrew.org/wiki/Mii_data). These small, original
// silhouettes group related features into approximate styles.
[[gnu::noinline]] inline std::vector<Color> portrait(const unsigned char* r,size_t len){
 if(!r||len<74)return {};
 auto word=[&](int i){return int(r[i])*256+r[i+1];};
 const int face=word(32),hair=word(34),brow=word(38),eyes=word(42),
           nose=word(44),mouth=word(46),spec=word(48),beard=word(50),mole=word(52);
 constexpr Color shirts[]={0xec5056,0xff852e,0xffcf39,0x93cf42,0x10a559,0x2465d7,
  0x4dc4ed,0xf583b1,0x994ccc,0x885230,0xf8fafc,0x30343d};
 constexpr Color skin[]={0xffdbb3,0xfac398,0xf2ac79,0xd68a54,0xa9613e,0x73442f};
 constexpr Color hairColors[]={0x221e21,0x442c23,0x75432b,0xa25430,0x838084,0x916337,0xc68e49,0xf2cf75};
 constexpr Color iris[]={0x252333,0x647382,0x76452e,0x356b92,0x426bac,0x398260};
 constexpr Color frames[]={0x282732,0x815039,0xb33239,0x4058a0,0xb2832f,0x73787e};
 const int fav=(r[1]>>1)&15,style=hair>>9,shape=face>>13;
 Color shirt=fav<12?shirts[fav]:0x8392a2,base=skin[std::min(5,(face>>10)&7)],
       locks=hairColors[(hair>>6)&7],stubble=hairColors[(beard>>9)&7],ink=0x33242a;
 auto shade=[](Color c){return c-((c&0xfcfcfc)>>2);};
 std::vector<Color> pixels(side*side,0x20374e);
 auto oval=[&](int x,int y,int w,int h,Color c,int rim=0) __attribute__((noinline)) {
  for(int j=std::max(0,y-h);j<=std::min(side-1,y+h);j++)
   for(int i=std::max(0,x-w);i<=std::min(side-1,x+w);i++){
    int dx=i-x,dy=j-y;
    if(dx*dx*h*h+dy*dy*w*w>w*w*h*h)continue;
    int a=w-rim,b=h-rim;
    if(rim&&dx*dx*b*b+dy*dy*a*a<a*a*b*b)continue;
    pixels[j*side+i]=c;
   }
 };
 oval(44,46,42,42,0x335574);
 oval(44,50,39,39,0x416784);
 int w=23+shape%4,h=29-shape/4*2,part=(hair&32)?-1:1;
 bool longHair=style==12||style==14||style==15||style==17||style==21||style==24||style==32||style==34||style==40||style==51;
 if(longHair)for(int d:{-1,1})oval(44+d*21,45,11,30,locks);
 oval(44,91,25,20,shade(shirt));oval(44,92,22,20,shirt);
 oval(44,71,9,7,shade(base));
 for(int d:{-1,1})oval(44+d*w,45,5,7,base);
 oval(44,42,w+1,h+1,shade(base));oval(44,41,w,h,base);
 if((beard>>12)&3){
  oval(44,51,w-3,20,stubble);oval(44,45,w-3,19,base);
 }
 if(style!=30){
  oval(44,26,w+3,19,locks);
  oval(44,42,w-2,19,base);
  int cut=style%6;
  if(cut==0||cut==3)oval(44+part*9,20,17,10,locks);
  if(cut==1||cut==4)for(int i=-2;i<=2;i++)oval(44+9*i,20,8,10+(i&1)*3,locks);
  if(cut==2)oval(44,22,23,8,locks);
  if(cut>=3)for(int d:{-1,1})oval(44+d*(w-2),32,4,10,locks);
 }
 int eyeY=31+(r[41]&31),gap=8+((eyes>>5)&15),size=2+((eyes>>9)&7)/2;
 for(int d:{-1,1}){
  int x=44+d*gap,by=25+((brow>>4)&31),bx=44+d*(8+(brow&15));
  int slope=((word(36)>>6)&15)-6;
  if((r[36]>>3)!=6)for(int i=-5;i<=5;i++)
   oval(bx+d*i,by+i*slope/8,1+((brow>>9)&15)/4,1,hairColors[brow>>13]);
  int tall=size+1-(r[40]>>2)%3;
  oval(x,eyeY,size+1,tall+1,0xfffdf7);
  oval(x,eyeY,size-1,tall,iris[std::min(5,eyes>>13)]);
  oval(x,eyeY,1,std::max(1,tall-1),ink);oval(x-1,eyeY-1,1,1,0xffffff);
  if(spec>>12){
   Color frame=frames[std::min(5,(spec>>9)&7)];
   int y=33+(spec&31),rad=7+((spec>>5)&7)/2;
   oval(44,y,3,1,frame);oval(44+d*(rad+1),y,rad,rad-2,frame,2);
  }
 }
 oval(44,42+((nose>>3)&31),1+((nose>>8)&15)/3,2,shade(base));
 int lip=5+((mouth>>5)&15)/2,curve=(mouth>>11)%3;
 for(int i=-lip;i<=lip;i++)
  oval(44+i,46+(mouth&31)+(curve-1)*i*i*3/(lip*lip),1,1,((mouth>>9)&3)?0xa33e41:ink);
 if(beard>>14)for(int d:{-1,1})oval(44+d*5,45+(beard&31),4+((beard>>5)&15)/2,beard>>14,stubble);
 if(mole>>15)oval(28+2*((mole>>1)&31),31+((mole>>6)&31),1+((mole>>11)&15)/5,2,ink);
 return pixels;
}
}
