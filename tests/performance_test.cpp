#define HOST_TEST
#include "../source/main.cpp"
#include <cassert>
#include <fstream>
#include <chrono>
static u32 slow32(u32 c,const void* ptr,size_t n){auto p=(const u8*)ptr;while(n--){c^=*p++;for(int i=0;i<8;i++)c=(c>>1)^(0xedb88320U&-(c&1));}return c;}
static u16 slow16(u16 c,const void* ptr,size_t n){auto p=(const u8*)ptr;while(n--){c^=u16(*p++)<<8;for(int i=0;i<8;i++)c=(c<<1)^((c&0x8000)?0x1021:0);}return c;}
static void putfile(const string& p,const string& s){std::ofstream f(p,std::ios::binary);f.write(s.data(),s.size());}
template<class F>static void fails(F f){bool bad=false;try{f();}catch(const std::exception&){bad=true;}assert(bad);}
int main(){
 assert(~crc32(~0u,"123456789",9)==0xcbf43926u);
 assert(crc16(0,"123456789",9)==0x31c3);
 vector<u8> bytes(8*1024*1024);u32 x=0x12345678;
 for(auto& b:bytes){x=x*1664525+1013904223;b=x>>24;}
 auto start=std::chrono::steady_clock::now();
 volatile u32 baseline=slow32(~0u,bytes.data(),bytes.size());
 auto mid=std::chrono::steady_clock::now();
 volatile u32 optimized=crc32(~0u,bytes.data(),bytes.size());
 auto end=std::chrono::steady_clock::now();
 assert(baseline==optimized);
 printf("CRC32 8 MiB host: old %.2f ms, table %.2f ms\n",std::chrono::duration<double,std::milli>(mid-start).count(),std::chrono::duration<double,std::milli>(end-mid).count());
 assert(slow16(0,bytes.data(),bytes.size())==crc16(0,bytes.data(),bytes.size()));
 assert(crc32(crc32(~0u,bytes.data(),37),bytes.data()+37,bytes.size()-37)==optimized);
 char temp[]="/tmp/sbw-perf-XXXXXX";assert(mkdtemp(temp));string d=temp;root=d+"/fat";nandRoot=d+"/nand";
 string t="0001000052535045",base=titlePath(t),data=np(base,"data"),path=np(data,"play.dat");
 fs::create_directories(root+"/backups/0001");fs::create_directories(root+"/backups/0003");
 putfile(root+"/backups/0001/keep","preserved");
 assert(snapshot("backups")==root+"/backups/Game_Backup_0002");
 assert(snapshot("backups",BackupKind::Mii)==root+"/backups/Mii_Backup_0004");
 assert(snapshot("backups",BackupKind::Full)==root+"/backups/Full_Backup_0005");
 assert(slotNumber("0001","backups")=="0001"&&slotNumber("game_backup_0002","backups")=="0002");
 assert(slotNumber("Mii_Backup_0001.part","backups").empty()&&slotNumber("Rollback_0001","backups").empty());
 assert(slotNumber("Rollback_0001","rollback")=="0001"&&slotNumber("0002","rollback")=="0002");
 assert(fs::exists(root+"/backups/0001/keep"));
 fs::create_directories(pathFor(data.c_str())); mockAttrs[base]={0,0,0,3,3,3};mockAttrs[data]={0x1050,0x3031,0,3,1,0};mockAttrs[path]=mockAttrs[data];
 putfile(pathFor(path.c_str()),string((char*)bytes.data(),65539));
 auto out=snapshot("backups");auto proof=backupTitle(t,out);
 UidTable uids{{t,0x1050}};auto verified=captureSaveMeta(proof.file,uids,&proof);assert(verified.crc==proof.crc);
 assert(nandMatchesArchive(t,proof.file));canRestore=true;stagePassed=true;
 assert(!restoreTitle(proof.file));assert(!fs::exists(root+"/rollback"));
 // No-op leaves old snapshot untouched. Changed save still makes rollback.
 putfile(pathFor(path.c_str()),"new progress");assert(!nandMatchesArchive(t,proof.file));
 fails([&]{captureSaveMeta(proof.file,uids);});
 assert(restoreTitle(proof.file));assert(nandMatchesArchive(t,proof.file));
 assert(fs::exists(root+"/rollback/Rollback_0001/"+t+".sbw"));
 assert(!fs::exists(root+"/rollback/Rollback_0001/verify"));
 // Permission differences must not be misclassified as identical.
 mockAttrs[path].r=1;assert(!nandMatchesArchive(t,proof.file));
 // Failed NAND read is not interpreted as a harmless mismatch.
 mockAttrs[path].r=0;failOpenOnce=path;fails([&]{nandMatchesArchive(t,proof.file);});
 // Non-uniform ownership cannot produce sidecars even with a fresh backup.
 mockAttrs[path].o=0x1051;auto mixed=backupTitle(t,snapshot("backups"));
 assert(!mixed.uniform);fails([&]{captureSaveMeta(mixed.file,uids,&mixed);});
 assert(!fs::exists(mixed.file+".meta"));
 fs::remove_all(d);puts("PASS table CRC parity, slot collision protection, exact no-op, changed-save rollback, direct verification, permissions, I/O errors, ownership evidence.");
}
