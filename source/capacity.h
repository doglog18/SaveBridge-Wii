#pragma once
// Estimates never credit space freed by a later rename or deletion.
struct Payload {
 uint64_t bytes=0,clusters=0,entries=0;
 // IOS allocates each file in 16 KiB clusters. Eight clusters form a Wii block.
 string blocks()const{
  auto count=(clusters+7)/8;
  return std::to_string(count)+(count==1?" block":" blocks");
 }
 void file(uint64_t n){bytes+=n;clusters+=(n+16383)/16384;entries++;}
};
static void measureLive(const string& path,Payload& p,unsigned depth=0){
 if(quit||externalIoFault||depth>12||p.entries>=8192)die("Cannot safely measure installed save");
 if(!isDir(path)){NFile file(path,ISFS_OPEN_READ);p.file(file.size());return;}
 if(depth)p.entries++;
 for(auto& name:ndir(path))measureLive(np(path,name),p,depth+1);
}
struct Capacity {
 uint64_t fat=0,nand=0,nodes=0;
 bool haveFat=false,haveNand=false;
};
static Capacity capacity(){
 Capacity c;
 struct statvfs v{};
 if(!statvfs((root+"/").c_str(),&v)){
  uint64_t unit=v.f_frsize?v.f_frsize:v.f_bsize;
  if(unit&&v.f_blocks&&v.f_bavail<=v.f_blocks&&v.f_blocks<=UINT64_MAX/unit){
   c.haveFat=true;c.fat=unit*v.f_bavail;
  }
 }
#ifndef HOST_TEST
 // IOS /dev/fs stats: bytes per cluster, free, used, bad, reserved,
 // free inodes, used inodes. IOS requires aligned output.
 alignas(32) u32 raw[8]={};
 if(ISFS_GetStats(raw)==0&&raw[0]==16384&&raw[1]<=32768&&raw[5]<=65535){
  c.haveNand=true;c.nand=uint64_t(raw[1])*raw[0];c.nodes=raw[5];
 }
#else
 c.haveNand=true;c.nand=512ULL<<20;c.nodes=6143;
#endif
 return c;
}
static string spaceSize(uint64_t n,bool upper=false){
 if(upper)n+=104857;
 return std::to_string(n/1048576)+"."+std::to_string((n%1048576)*10/1048576)+" MiB";
}
struct Budget {
 uint64_t fat=1048576,nand=0,nodes=0;
 void addBackup(const Payload& p){
  // SBW1 framing, sidecars, directory entries, cluster slack and journal.
  fat+=p.bytes+p.entries*64+262144;
 }
 void mii(){fat+=DB_SIZE+196608;nand+=((DB_SIZE+16383)/16384)*16384;nodes+=4;}
 void restore(){
  nand=262144;nodes=16;
  if(!stagePassed)mii(); // the automatic staging probe also keeps a rollback
 }
 void game(const Payload& src,const Payload& live,bool listing){
  nand+=src.clusters*16384;nodes+=src.entries+5;
  if(listing){nand+=32768;nodes+=3;}
  addBackup(live);
 }
 string report(const Capacity& c)const{
  if(!c.haveFat)die("SD/USB free space unavailable. Check the volume and retry.");
  if(c.fat<fat)die("SD/USB needs "+spaceSize(fat,true)+", free "+spaceSize(c.fat)+". Free space and retry.");
  string s="SD/USB: "+spaceSize(fat,true)+" required / "+spaceSize(c.fat)+" free";
  if(nand){
   if(!c.haveNand)die("NAND space unknown. Restore blocked.");
   if(c.nand<nand)die("NAND needs "+spaceSize(nand,true)+", free "+spaceSize(c.nand)+". Restore blocked.");
   if(c.nodes<nodes)die("Not enough free NAND file entries. Restore blocked.");
   s+="\nNAND: "+spaceSize(nand,true)+" required / "+spaceSize(c.nand)+" free";
  }
  return s;
 }
 string check()const{return report(capacity());}
};
static Budget miiBudget(){Budget b;b.restore();b.mii();return b;}
static Budget backupBudget(const vector<string>& games,bool includeMii){
 Budget b;
 if(includeMii){NFile file(DB,ISFS_OPEN_READ);b.fat+=file.size()+196608;}
 for(auto& t:games){Payload p;measureLive(np(titlePath(t),"data"),p);b.addBackup(p);}
 return b;
}
