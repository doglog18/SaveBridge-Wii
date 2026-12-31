#pragma once
#include <cstdint>
#include <string>
#include <filesystem>
#include <map>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include <cstring>
#include <cerrno>
using u32=uint32_t;using u16=uint16_t;using u8=uint8_t;using s32=int32_t;
#define ISFS_MAXPATH 64
#define ISFS_OPEN_READ 1
#define ISFS_OPEN_WRITE 2
struct fstats{u32 file_length;u32 file_pos;};
namespace fs=std::filesystem;
static std::string nandRoot;
static bool mockListingDolphin=false;
static std::string resetListingOnMove;
static std::string failRenameTo;
static std::string failReadAfterRenameTo;
static std::string failOpenOnce;
static std::string failReadAfterRenameLeaf="title.tmd";
static std::string failSetAttrAt;
static std::string failDeleteAt;
static std::string pathFor(const char* p){return nandRoot+p;}
static int code(){return errno==ENOENT?-106:-101;}
static int ISFS_Open(const char* p,int m){if(failOpenOnce==p){failOpenOnce.clear();return -114;}if(strlen(p)>=ISFS_MAXPATH)return -101;int r=open(pathFor(p).c_str(),m==1?O_RDONLY:O_WRONLY);return r<0?code():r;}
static int ISFS_Close(int f){return close(f);}
static int ISFS_GetFileStats(int f,fstats* s){struct stat st;if(fstat(f,&st))return -101;s->file_length=st.st_size;s->file_pos=lseek(f,0,SEEK_CUR);return 0;}
static int ISFS_Read(int f,void* p,u32 n){return read(f,p,n);}
static int ISFS_Write(int f,const void* p,u32 n){return write(f,p,n);}
static int ISFS_ReadDir(const char* p,char* b,u32* n){if(strlen(p)>=ISFS_MAXPATH)return -101;auto f=pathFor(p);if(!fs::is_directory(f))return fs::exists(f)?-101:-106;u32 c=0;for(auto& e:fs::directory_iterator(f)){if(b){auto s=e.path().filename().string();memcpy(b,s.c_str(),s.size()+1);b+=s.size()+1;}c++;}*n=c;return 0;}
struct MockAttr{u32 o;u16 g;u8 a,p,q,r;};
static std::map<std::string,MockAttr> mockAttrs;
static u32 mockCreateDirOwner=0;
static u16 mockCreateDirGroup=0x000f;
static int ISFS_GetAttr(const char* p,u32* o,u16* g,u8* a,u8* q,u8* r,u8* s){if(strlen(p)>=ISFS_MAXPATH)return -101;if(!fs::exists(pathFor(p)))return -106;MockAttr m{0x1008,0x3031,0,3,3,3};if(mockAttrs.count(p))m=mockAttrs[p];*o=m.o;*g=m.g;*a=m.a;*q=m.p;*r=m.q;*s=m.r;return 0;}
static int ISFS_SetAttr(const char* p,u32 o,u16 g,u8 a,u8 q,u8 r,u8 s){if(strlen(p)>=ISFS_MAXPATH)return -101;if(!fs::exists(pathFor(p)))return -106;if(failSetAttrAt==p){failSetAttrAt.clear();return -102;}// Model IOS -115: owner/group changes must precede writing data or adding children.
 u32 oldOwner;u16 oldGroup;u8 x,y,z,w;
 ISFS_GetAttr(p,&oldOwner,&oldGroup,&x,&y,&z,&w);
 if((o!=oldOwner||g!=oldGroup)&&!fs::is_empty(pathFor(p)))return -115;
 mockAttrs[p]={o,g,a,q,r,s};return 0;}
static int ISFS_CreateFile(const char* p,u8 a,u8 q,u8 r,u8 s){if(strlen(p)>=ISFS_MAXPATH)return -101;int fd=open(pathFor(p).c_str(),O_CREAT|O_EXCL|O_WRONLY,0600);if(fd<0)return code();close(fd);mockAttrs[p]={0,0x000f,a,q,r,s};return 0;}
static int ISFS_CreateDir(const char* p,u8 a,u8 q,u8 r,u8 s){if(strlen(p)>=ISFS_MAXPATH)return -101;if(mkdir(pathFor(p).c_str(),0700))return code();mockAttrs[p]={mockCreateDirOwner,mockCreateDirGroup,a,q,r,s};return 0;}
static int ISFS_Delete(const char* p){if(strlen(p)>=ISFS_MAXPATH)return -101;if(failDeleteAt==p){failDeleteAt.clear();return -102;}mockAttrs.erase(p);return fs::remove(pathFor(p))?0:-106;}
static int ISFS_Rename(const char* a,const char* b){if(strlen(a)>=ISFS_MAXPATH||strlen(b)>=ISFS_MAXPATH)return -101;if(fs::path(a).filename()!=fs::path(b).filename())return -101;if(failRenameTo==b){failRenameTo.clear();return -101;}if(fs::exists(pathFor(b)))return -101;std::error_code ec;fs::rename(pathFor(a),pathFor(b),ec);if(ec)return -101;std::map<std::string,MockAttr> moved;std::string old=a;for(auto it=mockAttrs.begin();it!=mockAttrs.end();){if(it->first==old||it->first.rfind(old+"/",0)==0){moved[std::string(b)+it->first.substr(old.size())]=it->second;it=mockAttrs.erase(it);}else ++it;}mockAttrs.insert(moved.begin(),moved.end());if(resetListingOnMove==b){
 mockAttrs[b].r=3;
 mockAttrs[std::string(b)+"/title.tmd"].r=3;
 resetListingOnMove.clear();
}
if(failReadAfterRenameTo==b){failReadAfterRenameTo.clear();failOpenOnce=std::string(b)+"/"+failReadAfterRenameLeaf;}return 0;}
