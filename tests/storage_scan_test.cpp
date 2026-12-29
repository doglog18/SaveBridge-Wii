#include "../source/storage_scan.h"
#include <cassert>
#include <cstdio>
#include <map>
using namespace sbwstorage;
using Sector=std::array<U8,512>;
using Disk=std::map<U32,Sector>;
static void w16(U8* p,U16 n){p[0]=n;p[1]=n>>8;}
static void w32(U8* p,U32 n){for(int i=0;i<4;i++)p[i]=n>>(8*i);}
static void w64(U8* p,U64 n){for(int i=0;i<8;i++)p[i]=n>>(8*i);}
static void sig(Sector& s){s[510]=0x55;s[511]=0xaa;}
static Sector vbr(U32 total=4000000){
 Sector s={};s[0]=0xeb;s[1]=0x58;s[2]=0x90;
 w16(s.data()+11,512);s[13]=32;w16(s.data()+14,32);s[16]=2;
 w32(s.data()+32,total);w32(s.data()+36,1000);w32(s.data()+44,2);
 std::memcpy(s.data()+82,"FAT32   ",8);sig(s);return s;
}
static void entry(Sector& m,int idx,U8 type,U32 start,U32 len,U8 boot=0){
 auto p=m.data()+446+idx*16;p[0]=boot;p[4]=type;w32(p+8,start);w32(p+12,len);sig(m);
}
static Result run(const Disk& d){
 return scan(512,[&](U32 a,U8* dst){auto i=d.find(a);if(i==d.end())return false;std::memcpy(dst,i->second.data(),512);return true;});
}
static Disk gpt(){
 Disk d;
 entry(d[0],0,0xee,1,5000000);
 auto& e=d[2];
 const U8 basic[]={0xa2,0xa0,0xd0,0xeb,0xe5,0xb9,0x33,0x44,0x87,0xc0,0x68,0xb6,0xb7,0x26,0x99,0xc7};
 std::memcpy(e.data(),basic,16);
 e[16]=1;w64(e.data()+32,2048);w64(e.data()+40,4002047);
 auto& h=d[1];std::memcpy(h.data(),"EFI PART",8);
 w32(h.data()+8,0x10000);w32(h.data()+12,92);w64(h.data()+24,1);w64(h.data()+32,4999999);
 w64(h.data()+40,34);w64(h.data()+48,4999966);w64(h.data()+72,2);
 w32(h.data()+80,4);w32(h.data()+84,128);w32(h.data()+88,crc(e.data(),512));
 w32(h.data()+16,crc(h.data(),92));
 d[2048]=vbr();return d;
}
int main(){
 Disk d;entry(d[0],0,0x0c,2048,4000000);d[2048]=vbr();
 auto r=run(d);assert(r.volumes.size()==1&&r.volumes[0].start==2048);
 // A malformed unrelated entry must not reject the valid first partition.
 entry(d[0],1,0x07,4003000,1024,0x7f);assert(run(d).volumes.size()==1);
 // A partition length shorter than the FAT BPB must never be mounted.
 entry(d[0],0,0x0c,2048,3000000);assert(run(d).volumes.empty());
 // Readable hardware with no partition table, but a valid FAT32 superfloppy.
 d.clear();d[0]=vbr();assert(run(d).volumes[0].start==0);
 // Broken sector signature and an otherwise valid-looking VBR at a guessed LBA.
 d.clear();d[0]={};d[2048]=vbr();assert(run(d).volumes.empty());
 // Read failure must be reported separately from an invalid signature.
 d.clear();r=run(d);assert(r.volumes.empty()&&r.log[0]=="LBA 0 raw read: FAILED");
 // GPT header & array CRC checked; a known basic data volume is found.
 d=gpt();r=run(d);assert(r.volumes.size()==1&&r.volumes[0].start==2048);
 d[2][0]^=1;assert(run(d).volumes.empty());
 d=gpt();d[1][12]^=1;assert(run(d).volumes.empty());
 // Logical drive in an extended MBR partition.
 d.clear();entry(d[0],0,0x0f,2048,4004096);entry(d[2048],0,0x0c,2048,4000000);
 d[4096]=vbr();r=run(d);assert(r.volumes.size()==1&&r.volumes[0].start==4096);
 // Detect an NTFS boot sector, but never mount it.
 d.clear();entry(d[0],0,0x07,2048,4000000);sig(d[2048]);std::memcpy(d[2048].data()+3,"NTFS    ",8);
 r=run(d);assert(r.volumes.empty()&&r.log.back().find("NTFS")!=std::string::npos);
 std::puts("PASS: MBR, GPT, EBR, superfloppy, CRC failures, bounds checks, read failure, NTFS rejection, and no guessed partitions.");
}
