#define HOST_TEST
#include "../source/main.cpp"
#include <cassert>
#include <fstream>
template<class Fn> static void rejected(Fn f){
 try{f();}catch(const std::exception&){return;}assert(false);
}
static PlayerLinks sportsTable(const vector<u8>& bytes){
 if(bytes.size()!=SPORTS_BYTES)return {};
 size_t pos=0;
 auto result=readSports([&](size_t n){
  assert(n<=CHUNK&&pos+n<=bytes.size());
  memcpy(io,bytes.data()+pos,n);pos+=n;
 });
 assert(pos==bytes.size());
 if(result.supported)assert(result.crc==~crc32(~0u,bytes.data(),bytes.size()));
 return result;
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
 memcpy(bytes.data()+0x60+5*0x455,a+24,8);
 auto players=sportsTable(bytes);assert(players.supported&&players.records.size()==1);
 assert(players.records[0].first==5);
 auto full=bytes;
 for(unsigned i=0;i<100;++i)memset(full.data()+0x60+i*0x455,i+1,8);
 auto all=sportsTable(full);assert(all.records.size()==100);
 for(unsigned i=0;i<100;++i)assert(all.records[i].first==i&&all.records[i].second==string(8,char(i+1)));
 // Exercise both the archive reader and the installed save reader with identical bytes.
 nandRoot=root+"/nand";auto data=np(titlePath(SPORTS_US),"data");
 fs::create_directories(pathFor(data.c_str()));
 auto live=pathFor(np(data,"RPSports.dat").c_str());
 {std::ofstream f(live,std::ios::binary);f.write((const char*)bytes.data(),bytes.size());assert(f.good());}
 auto arc=join(root,"sports.sbw");
 {Archive a(arc,"wb");a.put("SBW1",4);a.put(SPORTS_US,16);a.byte(2);a.byte(12);
  a.put("RPSports.dat",12);a.word(0);a.word(bytes.size());a.put(bytes.data(),bytes.size());a.byte(0);a.finishWrite();}
 PlayerLinks parsed;assert(readArchive(arc,"",nullptr,nullptr,nullptr,&parsed)==SPORTS_US);
 auto installed=installedSports();
 assert(parsed.supported&&parsed.records==players.records&&installed.crc==parsed.crc&&installed.records==players.records);
 damage(live);assert(installedSports().crc!=parsed.crc);
 bool warn=false;assert(linkReview(players,db,&db,warn).find("1/1")!=string::npos&&!warn);
 auto moved=db;memcpy(miiRecord(moved,7),a,MII_BYTES);memset(miiRecord(moved,5),0,MII_BYTES);
 assert(linkReview(players,moved,&db,warn).find("Moved: 1")!=string::npos&&warn);
 warn=false;
 assert(linkReview(players,moved,&moved,warn).find("Wrong slot: 1")!=string::npos&&warn);
 // Sparse table with a pre-existing wrong slot and a separate missing ID.
 auto sparse=bytes;
 sparse[0x60]=2;sparse[0x60+99*0x455]=3;
 auto three=sportsTable(sparse);
 auto disordered=db;
 auto other=miiRecord(disordered,39);other[3]='B';other[24]=2;
 warn=false;
 auto info=linkReview(three,disordered,nullptr,warn);
 assert(warn&&info.find("1/3")!=string::npos&&info.find("Wrong slot: 1 | Missing: 1")!=string::npos);
 assert(info.find("needs slot 1, Mii in slot 40")!=string::npos);
 auto aligned=disordered;
 memcpy(miiRecord(aligned,0),other,MII_BYTES);
 warn=false;assert(linkReview(three,aligned,nullptr,warn).find("Unclear: 1")!=string::npos&&warn);
 memset(miiRecord(aligned,39),0,MII_BYTES);
 warn=false;assert(linkReview(three,aligned,nullptr,warn).find("2/3")!=string::npos&&warn);
 auto last=miiRecord(aligned,99);last[3]='C';last[24]=3;
 warn=false;assert(linkReview(three,aligned,nullptr,warn).find("3/3")!=string::npos&&!warn);
 three.records[2].second=three.records[0].second;
 assert(linkReview(three,aligned,nullptr,warn).find("Unclear: 2")!=string::npos&&warn);
 warn=false;assert(linkReview(players,{},nullptr,warn).find("could not")!=string::npos&&warn);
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
