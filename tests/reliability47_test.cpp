#define HOST_TEST
#include "../source/main.cpp"
#include <cassert>
#include <fstream>
template<class Fn> static void rejected(Fn f){
 try{f();}catch(const std::exception&){return;}assert(false);
}
int main(int argc,char** argv){
 assert(argc==6);
 char path[]="/tmp/sbw-reliability-XXXXXX";assert(mkdtemp(path));root=path;
 auto dir=snapshot("backups");auto id=readArchive(argv[2]);auto file=join(dir,id+".sbw");
 fs::copy_file(argv[2],file);
 assert(snapshotInfo(dir).incomplete);
 rejected([&]{requireHealthySnapshot(dir);});
 ScanResult r;r.complete=true;autoVerify(r,dir,{id},false);
 assert(r.complete&&exists(join(dir,INVENTORY))&&!exists(join(dir,PENDING)));
 requireHealthySnapshot(dir);
 fs::rename(file,file+".away");
 assert(snapshotInfo(dir).invalid&&verifySnapshot(dir).integrityFailed);
 rejected([&]{requireHealthySnapshot(dir);});
 fs::rename(file+".away",file);
 auto damage=[](string p){
  std::fstream f(p,std::ios::binary|std::ios::in|std::ios::out);
  f.seekg(-1,std::ios::end);int v=f.get();assert(v>=0);f.seekp(-1,std::ios::end);f.put(char(v^1));assert(f.good());
 };
 damage(file);rejected([&]{requireHealthySnapshot(dir);});damage(file);
 damage(join(dir,INVENTORY));assert(snapshotInfo(dir).invalid);rejected([&]{requireHealthySnapshot(dir);});
 vector<u8> bytes(SPORTS_BYTES);memcpy(bytes.data(),"RPSP0000",8);
 vector<u8> db(MII_END);auto a=miiRecord(db,5);a[3]='A';a[24]=1;a[31]=2;
 memcpy(bytes.data()+0x60+99*0x455,a+24,8);
 auto players=sportsTable(bytes);assert(players.supported&&players.ids.size()==1);
 bool warn=false;assert(linkReview(players,db,&db,warn).find("1/1")!=string::npos&&!warn);
 auto moved=db;memcpy(miiRecord(moved,7),a,MII_BYTES);memset(miiRecord(moved,5),0,MII_BYTES);
 assert(linkReview(players,moved,&db,warn).find("Moved: 1")!=string::npos&&warn);
 warn=false;miiRecord(moved,7)[31]^=1;
 assert(linkReview(players,moved,&db,warn).find("0/1")!=string::npos&&warn);
 bytes.back()^=1;assert(sportsTable(bytes).crc!=players.crc);
 bytes[0]=0;assert(!sportsTable(bytes).supported);bytes.resize(100);assert(!sportsTable(bytes).supported);
 unsigned calls=0,pauses=0;u8 buf[512]={};
 assert(sbwstorage::probeRead(7,buf,512,[&](u32 lba,u8* b){
  assert(lba==7&&!b[0]);b[0]=42;return ++calls==3;
 },[&]{pauses++;}));
 assert(pauses==2&&calls==3&&buf[0]==42);
 calls=pauses=0;
 assert(!sbwstorage::probeRead(7,buf,512,[&](u32,u8*){calls++;return false;},[&]{pauses++;}));
 assert(calls==3&&pauses==2);
 fs::remove_all(root);
}
