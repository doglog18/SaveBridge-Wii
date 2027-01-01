#include "../source/mii_preview.h"
#include <array>
#include <cassert>
int main(){
 using namespace sbwpreview;
 std::array<unsigned char,74> data{};
 auto render=[&]{return portrait(data.data(),data.size());};
 assert(portrait(nullptr,74).empty());
 assert(portrait(data.data(),73).empty());
 data[41]=12;data[42]=8;data[47]=13;
 const auto original=data;
 const auto image=render();
 assert(image.size()==side*side&&render()==image&&data==original);
 // Check whites on both sides of both irises, away from the catchlight.
 for(int style:{2,4,20,43,44,0}){
  data=original;data[40]=style<<2;data[41]=(4<<5)|12;data[42]=0xa8; // neutral lid rotation
  auto face=render();
  for(int x:{71,105})for(int sign:{-1,1}){
   auto color=face[43*side+(x+sign*9)/2];
   assert((color>>16)>245&&((color>>8)&255)>245&&(color&255)>245);
  }
 }
 for(int field:{1,32,34,41,48,50,52}){
  data=original;
  data[field]^=field==1?2:field==41?4:field==34?60:128;
  assert(render()!=image);
 }
 for(int i=0;i<256;i++){
  data=original;
  data[0]=i;
  assert(female(data.data())==bool(i&64));
 }
 assert(render()==image);
 data=original;
 data[2]=data[24]=data[54]=255;
 assert(render()==image);
 for(int i=0;i<256;i++){
  data.fill(i);
  auto before=data;
  auto pixels=render();
  assert(data==before&&pixels.size()==side*side);
  for(auto color:pixels)assert(color<=0xffffff);
 }
}
