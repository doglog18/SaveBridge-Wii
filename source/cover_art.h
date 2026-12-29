#pragma once
// Optional user-supplied local PNG covers. No network access or bundled
// artwork. Bound inputs before decoding and keep only a tiny thumbnail.
#include <png.h>
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include <dirent.h>
#include <sys/stat.h>

namespace sbwart {
using std::string;using std::vector;
constexpr int THUMB_W=108,THUMB_H=152;
constexpr size_t MAX_FILE=2*1024*1024,MAX_PIXELS=640*960;
struct Cover{int w=0,h=0;vector<uint32_t> rgb;bool valid()const{return w>0&&h>0&&rgb.size()==size_t(w)*h;}};
inline bool codeChar(char c){return (c>='A'&&c<='Z')||(c>='0'&&c<='9');}
inline string upper(string s){for(char& c:s)if(c>='a'&&c<='z')c=char(c-32);return s;}
inline bool matchingName(const string& raw,const string& code){
 string n=upper(raw);if(code.size()!=4||(n.size()!=8&&n.size()!=10)||n.substr(0,4)!=code||n.substr(n.size()-4)!=".PNG")return false;
 return std::all_of(n.begin(),n.end()-4,codeChar);
}
// Four-character title IDs include region. Match exact ID4 first, then
// an unambiguous same-region ID6. Never guess between different regions.
inline string findIn(const string& dir,const string& code){
 DIR* d=opendir(dir.c_str());if(!d)return {};
 string exact,full;unsigned exactCount=0,fullCount=0,entries=0;
 bool complete=true;
 for(;;){
  auto* e=readdir(d);if(!e)break;
  if(++entries>20000){complete=false;break;}
  string n=e->d_name;if(!matchingName(n,code))continue;
  string path=dir+"/"+n;struct stat st{};
  if(stat(path.c_str(),&st)||!S_ISREG(st.st_mode)||st.st_size<=0||uint64_t(st.st_size)>MAX_FILE)continue;
  if(n.size()==8){exact=path;exactCount++;}else{full=path;fullCount++;}
 }
 closedir(d);
 if(!complete)return {};
 return exactCount==1?exact:exactCount==0&&fullCount==1?full:string();
}
inline Cover decode(const vector<unsigned char>& bytes){
 Cover out;
 if(bytes.size()<33||bytes.size()>MAX_FILE||png_sig_cmp(bytes.data(),0,8))return out;
 // IHDR is required as first chunk; reject oversized dimensions before
 // libpng is allowed to allocate image data.
 if(memcmp(bytes.data()+12,"IHDR",4))return out;
 auto be=[&](unsigned p){return uint32_t(bytes[p])<<24|uint32_t(bytes[p+1])<<16|uint32_t(bytes[p+2])<<8|bytes[p+3];};
 uint32_t w=be(16),h=be(20);
 if(!w||!h||w>1024||h>1024||uint64_t(w)*h>MAX_PIXELS)return out;
 png_image img{};img.version=PNG_IMAGE_VERSION;
 if(!png_image_begin_read_from_memory(&img,bytes.data(),bytes.size())){png_image_free(&img);return out;}
 if(img.width!=w||img.height!=h){png_image_free(&img);return out;}
 img.format=PNG_FORMAT_RGB;png_color background{28,44,67};
 try{
  vector<unsigned char> pixels(size_t(w)*h*3);
  if(!png_image_finish_read(&img,&background,pixels.data(),0,nullptr)){png_image_free(&img);return out;}
  png_image_free(&img);
  out.w=THUMB_W;out.h=std::max(1,int(uint64_t(h)*THUMB_W/w));
  if(out.h>THUMB_H){out.h=THUMB_H;out.w=std::max(1,int(uint64_t(w)*THUMB_H/h));}
  out.rgb.resize(size_t(out.w)*out.h);
  for(int y=0;y<out.h;y++)for(int x=0;x<out.w;x++){
   size_t p=(size_t(y)*h/out.h*w+size_t(x)*w/out.w)*3;
   out.rgb[size_t(y)*out.w+x]=uint32_t(pixels[p])<<16|uint32_t(pixels[p+1])<<8|pixels[p+2];
  }
 }catch(...){png_image_free(&img);return {};}
 return out;
}
inline Cover load(const vector<string>& dirs,const string& code){
 if(code.size()!=4||!std::all_of(code.begin(),code.end(),codeChar))return {};
 for(auto& dir:dirs){
  auto p=findIn(dir,code);if(p.empty())continue;
  FILE* f=fopen(p.c_str(),"rb");if(!f)continue;
  vector<unsigned char> bytes;
  bool ok=false;
  try{
   if(!fseek(f,0,SEEK_END)){long n=ftell(f);if(n>0&&size_t(n)<=MAX_FILE&&!fseek(f,0,SEEK_SET)){bytes.resize(n);ok=fread(bytes.data(),1,bytes.size(),f)==bytes.size()&&fgetc(f)==EOF&&!ferror(f);}}
  }catch(...){}
  fclose(f);
  if(ok){auto art=decode(bytes);if(art.valid())return art;}
 }
 return {};
}
}
