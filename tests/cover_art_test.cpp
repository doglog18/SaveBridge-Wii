#include "../source/cover_art.h"
#include "../source/gui_layout.h"
#include <cassert>
#include <fstream>
#include <filesystem>
#include <iostream>
namespace fs=std::filesystem;
using namespace sbwart;
static void write(const string& path,const vector<unsigned char>& bytes){std::ofstream f(path,std::ios::binary);f.write((const char*)bytes.data(),bytes.size());assert(f.good());}
int main(){
 // Generate original synthetic color blocks in memory; no game art.
 png_image img{};img.version=PNG_IMAGE_VERSION;img.width=40;img.height=60;img.format=PNG_FORMAT_RGB;
 vector<unsigned char> rgb(img.width*img.height*3);
 for(size_t i=0;i<rgb.size();i+=3){rgb[i]=40;rgb[i+1]=110;rgb[i+2]=210;}
 png_alloc_size_t n=0;assert(png_image_write_to_memory(&img,nullptr,&n,0,rgb.data(),0,nullptr));
 vector<unsigned char> bytes(n);assert(png_image_write_to_memory(&img,bytes.data(),&n,0,rgb.data(),0,nullptr));bytes.resize(n);
 auto art=decode(bytes);assert(art.valid()&&art.h<=THUMB_H&&art.w<=THUMB_W);
 assert(art.rgb[0]==0x286ed2);
 auto bad=bytes;bad[16]=0x7f;assert(!decode(bad).valid());bad=bytes;bad.resize(33);assert(!decode(bad).valid());
 assert(matchingName("RMCE01.png","RMCE")&&matchingName("rmce.PNG","RMCE")&&!matchingName("RMCP01.png","RMCE")&&!matchingName("../RMCE.png","RMCE"));
 char pattern[]="/tmp/sbw-cover-XXXXXX";assert(mkdtemp(pattern));string dir=pattern;
 write(dir+"/RMCE01.png",bytes);write(dir+"/RMCP01.png",bytes);
 assert(findIn(dir,"RMCE")==dir+"/RMCE01.png");assert(load({dir},"RMCE").valid());
 write(dir+"/RMCE02.png",bytes);assert(findIn(dir,"RMCE").empty());
 write(dir+"/RMCE.png",bytes);assert(findIn(dir,"RMCE")==dir+"/RMCE.png");assert(load({dir},"RMCE").valid());
 assert(!load({dir},"ZZZZ").valid());
 using namespace sbwgui;
 constexpr uint32_t guard=0xabcdef01;std::vector<uint32_t> fb(640*480/2+32,guard);
 Surface sf{fb.data()+16,640,480,320};
 vector<CoverCard> cards={{"Synthetic Cover","RMCE",true,art.w,art.h,art.rgb},{"Missing cover","RMCP",false,0,0,{}}};
 drawCoverGrid(sf,"Choose games",cards,0,2,0,true,1,64,150);
 assert(fb[15]==guard&&fb[fb.size()-16]==guard);
 assert(coverHit(2,0,40,120)==0&&coverHit(2,0,180,120)==1&&coverHit(2,0,330,120)==-1);
 for(unsigned i=0;i<6;i++)cards.push_back({"Synthetic cover "+std::to_string(i),"TEST",false,art.w,art.h,art.rgb});
 drawCoverGrid(sf,"Eight games",cards,0,10,7,true,1,coverTile(7).x+3,coverTile(7).y+3);
 assert(coverHit(10,0,coverTile(7).x+3,coverTile(7).y+3)==7);
 assert(coverHit(10,1,coverTile(2).x+3,coverTile(2).y+3)==-1);
 assert(fb[15]==guard&&fb[fb.size()-16]==guard);
 fs::remove_all(dir);std::cout<<"Cover matching, bounded PNG decoding, missing/ambiguous fallback, grid render and hit testing PASS\n";
}
