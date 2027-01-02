#pragma once
// Read-only partition scanner. No writes, no partition repair, no guessed
// offsets mounted. Intended to bypass DVM's MBR-only partition prober.
#include <array>
#include <cstdint>
#include <cstring>
#include <limits>
#include <set>
#include <string>
#include <vector>
namespace sbwstorage {
using std::string;
using std::vector;
using U64=uint64_t;
using U32=uint32_t;
using U16=uint16_t;
using U8=uint8_t;
inline U16 le16(const U8* p){return U16(p[0])|U16(U16(p[1])<<8);}
inline U32 le32(const U8* p){return U32(p[0])|(U32(p[1])<<8)|(U32(p[2])<<16)|(U32(p[3])<<24);}
inline U64 le64(const U8* p){return U64(le32(p))|(U64(le32(p+4))<<32);}
inline U32 crc(const U8* p,size_t n){
 U32 c=~0u;while(n--){c^=*p++;for(int i=0;i<8;i++)c=(c>>1)^(0xedb88320U&-(c&1));}return ~c;
}
inline bool signature(const U8* p){return p[510]==0x55&&p[511]==0xaa;}
inline bool power2(U32 v){return v&&!(v&(v-1));}
inline bool addressable(U64 start,U64 count){return count&&start<=UINT32_MAX&&count<=U64(UINT32_MAX)+1-start;}
inline string hex(U32 v,unsigned width){
 static const char chars[]="0123456789ABCDEF";
 string s(width,'0');while(width){s[--width]=chars[v&15];v>>=4;}return s;
}
struct Fat32 { bool valid=false; U32 sectors=0; };
inline Fat32 fat32(const U8* p,unsigned ss,U64 bound){
 if(!signature(p)||!(p[0]==0xeb||p[0]==0xe9)||le16(p+11)!=ss)
  return {};
 U32 spc=p[13],reserved=le16(p+14),nfats=p[16],
     total=le32(p+32),fatsz=le32(p+36),root=le32(p+44);
 if(!power2(spc)||spc>128||!reserved||nfats<1||nfats>2||
    le16(p+17)!=0||le16(p+19)!=0||le16(p+22)!=0||
    !total||!fatsz||root<2||total>bound)
  return {};
 U64 overhead=U64(reserved)+U64(nfats)*fatsz;
 if(overhead>=total)return {};
 U64 clusters=(total-overhead)/spc;
 if(clusters<65525||clusters>=0x0ffffff5ULL||root>=clusters+2||
    U64(fatsz)*ss/4<clusters+2)
  return {};
 return {true,total};
}
struct Candidate { U32 start,sectors; };
struct Result { vector<Candidate> volumes; vector<string> log; };
// Only retry read-only partition discovery. A failed read may dirty the buffer.
template<class Reader,class Pause>
bool probeRead(U32 lba,U8* dst,unsigned ss,Reader read,Pause pause){
 for(unsigned i=0;i<3;++i){
  std::memset(dst,0,ss);
  if(read(lba,dst))return true;
  if(i<2)pause();
 }
 return false;
}
// Reader receives the sector number and an aligned buffer at least ss bytes.
template<class Reader>
Result scan(unsigned ss,Reader read){
 Result out;
 auto say=[&](const string& s){out.log.push_back(s);};
 if(ss<512||ss>4096||!power2(ss)){say("Unsupported logical sector size");return out;}
 alignas(32) std::array<U8,4096> b{},mbr{};
 auto get=[&](U32 lba,U8* dst){std::memset(dst,0,ss);return read(lba,dst);};
 if(!get(0,mbr.data())){say("LBA 0 raw read: FAILED");return out;}
 say("LBA 0 read OK, signature "+hex((U32(mbr[510])<<8)|mbr[511],4)+", CRC "+hex(crc(mbr.data(),ss),8));
 std::set<U32> attempted;
 auto candidate=[&](U64 start,U64 count){
  if(!addressable(start,count)){say("Skipped out-of-range partition");return;}
  U32 lba=U32(start);
  if(!attempted.insert(lba).second)return;
  if(!get(lba,b.data())){say("LBA "+std::to_string(lba)+" boot read FAILED");return;}
  Fat32 f=fat32(b.data(),ss,count);
  if(f.valid&&addressable(lba,f.sectors)){
   out.volumes.push_back({lba,f.sectors});
   say("LBA "+std::to_string(lba)+": FAT32 boot sector valid");
  }else{
   string fs="not valid FAT32";
   if(!std::memcmp(b.data()+3,"NTFS    ",8))fs="NTFS";
   if(!std::memcmp(b.data()+3,"EXFAT   ",8))fs="exFAT";
   say("LBA "+std::to_string(lba)+": "+fs+" (sig "+hex((U32(b[510])<<8)|b[511],4)+")");
  }
 };
 // An unpartitioned volume can be mounted directly only if its BPB is valid.
 auto super=fat32(mbr.data(),ss,U64(UINT32_MAX)+1);
 if(super.valid){say("FAT32 directly at LBA 0 (no MBR)");out.volumes.push_back({0,super.sectors});return out;}
 if(!signature(mbr.data())){say("No valid MBR signature; refusing guessed offsets");return out;}
 bool protective=false;
 for(unsigned i=0;i<4;i++)if(mbr[446+16*i+4]==0xee)protective=true;
 if(protective){
  say("GPT protective MBR detected");
  if(!get(1,b.data())||std::memcmp(b.data(),"EFI PART",8)){say("GPT header unreadable or invalid");return out;}
  U32 hsz=le32(b.data()+12),hcrc=le32(b.data()+16);
  U64 current=le64(b.data()+24), first=le64(b.data()+40), last=le64(b.data()+48), table=le64(b.data()+72);
  U32 n=le32(b.data()+80), sz=le32(b.data()+84), ecrc=le32(b.data()+88);
  if(hsz<92||hsz>ss||current!=1||first>last||first<2||!n||n>1024||sz<128||sz>1024||sz%8){
   say("GPT header fields invalid/unsupported");return out;
  }
  std::memset(b.data()+16,0,4);
  if(crc(b.data(),hsz)!=hcrc){say("GPT header CRC mismatch");return out;}
  U64 bytes=U64(n)*sz, blocks=(bytes+ss-1)/ss;
  if(!addressable(table,blocks)||table<2||table+blocks>first||bytes>1024*1024){
   say("GPT entry table out of range");return out;
  }
  vector<U8> entries(size_t(blocks)*ss);
  for(U64 j=0;j<blocks;j++){
   if(!get(U32(table+j),b.data())){say("GPT entry sector read failed");return out;}
   std::memcpy(entries.data()+size_t(j)*ss,b.data(),ss);
  }
  if(crc(entries.data(),size_t(bytes))!=ecrc){say("GPT entry table CRC mismatch");return out;}
  say("GPT header + entries CRC OK");
  const U8 basic[16]={0xa2,0xa0,0xd0,0xeb,0xe5,0xb9,0x33,0x44,0x87,0xc0,0x68,0xb6,0xb7,0x26,0x99,0xc7};
  const U8 zero[16]={};
  for(U32 i=0;i<n;i++){
   const U8* e=entries.data()+size_t(i)*sz;
   if(!std::memcmp(e,zero,16))continue;
   U64 a=le64(e+32),z=le64(e+40);
   say("GPT entry "+std::to_string(i+1)+" start "+std::to_string(a));
   // Never offer EFI/recovery or unknown system partitions.
   if(std::memcmp(e,basic,16)){say("  Not a basic data partition; skipped");continue;}
   if(a<first||z>last||a>z||z>UINT32_MAX){say("  GPT entry outside addressable range");continue;}
   candidate(a,z-a+1);
  }
  return out;
 }
 say("MBR layout detected");
 auto extended=[](U8 type){return type==5||type==0x0f||type==0x85;};
 for(unsigned i=0;i<4;i++){
  const U8* e=mbr.data()+446+16*i;
  U8 type=e[4];U32 a=le32(e+8),n=le32(e+12);
  if(!type||!n)continue;
  say("MBR "+std::to_string(i+1)+": type "+hex(type,2)+" start "+std::to_string(a));
  if((e[0]!=0&&e[0]!=0x80)||!a||!addressable(a,n)){say("  invalid MBR entry, skipped");continue;}
  if(!extended(type)){candidate(a,n);continue;}
  // Walk an extended partition (at most 16 logical partitions).
  U64 base=a,end=base+n,ebr=base;
  std::set<U64> visited;
  for(unsigned j=0;j<16&&ebr>=base&&ebr<end&&visited.insert(ebr).second;j++){
   if(!get(U32(ebr),b.data())||!signature(b.data())){say("EBR unreadable/invalid");break;}
   // Save both entries before candidate() reuses b.
   U8 logical[16],next[16];std::memcpy(logical,b.data()+446,16);std::memcpy(next,b.data()+462,16);
   U64 rel=le32(logical+8),cnt=le32(logical+12),start=ebr+rel;
   if(logical[4]&&!extended(logical[4])&&rel&&cnt&&start<end&&cnt<=end-start&&
      (logical[0]==0||logical[0]==0x80))candidate(start,cnt);
   else say("Invalid logical partition, skipped");
   U32 off=le32(next+8);
   if(!extended(next[4])||!off)break;
   ebr=base+off;
  }
 }
 return out;
}
}
