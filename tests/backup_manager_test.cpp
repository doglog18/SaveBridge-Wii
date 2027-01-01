#define HOST_TEST
#include "../source/main.cpp"
#include <cassert>
#include <fstream>
static void writeBytes(const string& p,const void* b,size_t n){std::ofstream f(p,std::ios::binary);f.write((const char*)b,n);assert(f.good());}
static void writeStr(const string& p,const string& s){writeBytes(p,s.data(),s.size());}
static string readStr(const string& p){std::ifstream f(p,std::ios::binary);return {std::istreambuf_iterator<char>(f),{}};}
template<class F>static void fails(F f){bool failed=false;try{f();}catch(const std::exception& e){failed=true;printf("Expected blocked: %s\n",e.what());}assert(failed);}
int main(int argc,char** argv){
 assert(argc==6);char tmp[]="/tmp/sbw-manager-XXXXXX";assert(mkdtemp(tmp));string top=tmp;
 root=top+"/fat";nandRoot=top+"/nand";fs::create_directories(root+"/import");fs::create_directories(nandRoot+"/shared2/menu/FaceLib");fs::create_directories(nandRoot+"/title/00010000");fs::create_directories(nandRoot+"/sys");
 auto db=loadDB(argv[1]);writeBytes(pathFor(DB),db.data(),db.size());
 string src=root+"/import";
 vector<string> ids;for(int i=2;i<argc;i++){string t=readArchive(argv[i]);ids.push_back(t);fs::copy_file(argv[i],join(src,t+".sbw"));}
 writeBytes(join(src,"RFL_DB.dat"),db.data(),db.size());
 writeStr(join(src,"RFL_DB.dat.validation.txt"),dbReport(db));
 auto inventory=snapshotInfo(src);assert(inventory.games==4&&inventory.hasMii&&inventory.miis==countMiis(db)&&inventory.files==6&&inventory.bytes>db.size());
 assert(volumeSpace(root).known&&sizeLabel(1024)=="1.0 KiB"&&sizeLabel(1024*1024)=="1.0 MiB");
 auto check=verifySnapshot(src);assert(check.complete&&check.warnings); // missing optional sidecars
 assert(check.summary.find(outcomeCounts("Game archives",4,0,0,0))!=string::npos);
 assert(check.summary.find(outcomeCounts("Mii database",1,0,0,0))!=string::npos);
 assert(check.summary.find(outcomeCounts("Ownership metadata",0,0,4,0))!=string::npos);
 assert(loadNandDB()==db);
 auto arc=join(src,ids[0]+".sbw");auto orig=readStr(arc);auto broken=orig;broken.back()^=1;writeStr(arc,broken);
 writeStr(join(src,"leftover.part"),"unfinished");
 auto changed=db;changed[DB_CORE+1]^=1;writeBytes(join(src,"RFL_DB.dat"),changed.data(),changed.size());
 check=verifySnapshot(src);assert(check.complete&&check.warnings);
 assert(check.summary.find(outcomeCounts("Game archives",3,1,0,0))!=string::npos);
 assert(check.summary.find(outcomeCounts("Mii database",0,1,0,0))!=string::npos);
 assert(check.summary.find(outcomeCounts("Incomplete files",0,1,0,0))!=string::npos);
 writeStr(arc,orig);writeBytes(join(src,"RFL_DB.dat"),db.data(),db.size());fs::remove(join(src,"leftover.part"));
 fs::remove(join(src,"RFL_DB.dat.validation.txt"));check=verifySnapshot(src);assert(check.summary.find("full-file checksum not available")!=string::npos);
 // No destination preflight is involved in archive verification. Create
 // synthetic existing saves and ensure selection never changes other games/Miis.
 Attr owner{0x1010,0x3031,0,3,1,0};
 for(unsigned i=0;i<2;i++){
  auto base=titlePath(ids[i]),data=np(base,"data");assert(ISFS_CreateDir(base.c_str(),0,3,3,3)==0);setAttr(base,{0,0,0,3,3,3});
  assert(ISFS_CreateDir(data.c_str(),0,3,3,3)==0);setAttr(data,owner);readArchive(join(src,ids[i]+".sbw"),data,&owner);
 }
 std::set<string> picked{ids[0],ids[1]};
 auto installed=allGameIds(namedInstalledGames());assert(installed==picked);
 auto archives=allGameIds(namedArchiveGames(src));assert(archives.size()==4);
 auto gamesOnly=planBatch(src,MiiMode::Replace,&archives,false);
 assert(!gamesOnly.hasMii&&gamesOnly.items.size()==4&&loadNandDB()==db);
 auto result=backupEverything(&installed,false);assert(result.complete&&result.summary.find(outcomeCounts("Game archives",2,0,0,0))!=string::npos);
 assert(result.summary.find(outcomeCounts("Mii database",0,0,1,0))!=string::npos);
 string dest=root+"/backups/Game_Backup_0001";assert(fatArchives(dest).size()==2&&!exists(join(dest,"RFL_DB.dat")));
 assert(createdTime(dest)>0);
 auto gamesInfo=snapshotInfo(dest);
 assert(snapshotKind(gamesInfo)=="Game Backup"&&inventoryLabel(gamesInfo)=="2 games");
 assert(compatibleSource(gamesInfo,SourceFor::Games)&&!compatibleSource(gamesInfo,SourceFor::MiiMerge));
 assert(snapshotKind(inventory)=="Full Backup"&&compatibleSource(inventory,SourceFor::MiiDatabase));
 assert(BackupIndex{}.latest(ids[0])==join(dest,ids[0]+".sbw"));
 SnapshotInfo subset;subset.selection=subset.hasMii=true;subset.miis=1;
 assert(snapshotKind(subset)=="Mii Backup"&&inventoryLabel(subset)=="1 Mii (selected)");
 assert(!compatibleSource(subset,SourceFor::Games)&&compatibleSource(subset,SourceFor::MiiMerge));
 assert(!compatibleSource(subset,SourceFor::MiiDatabase)&&!compatibleSource(subset,SourceFor::Combined));
 subset.miis=-1;assert(!compatibleSource(subset,SourceFor::MiiMerge));
 auto plan=planBatch(src,MiiMode::Replace,&picked,false);assert(!plan.hasMii&&plan.items.size()==2&&plan.ready==2);
 canRestore=true;stagePassed=true;
 result=restoreBatch(plan);assert(result.complete&&loadNandDB()==db);
 std::set<string> nonexistent{ids[3]};fails([&]{backupEverything(&nonexistent,false);});
 std::set<string> badId{"0001000041414141"};fails([&]{planBatch(src,MiiMode::Replace,&badId,false);});
 // Restore only one verified existing save, no disc listing changes.
 string local=np(np(titlePath(ids[0]),"data"),"local.bin");
 assert(ISFS_CreateFile(local.c_str(),0,3,3,0)==0);setAttr(local,owner);writeStr(pathFor(local.c_str()),"local");
 auto approved=planRollbackGame(join(dest,ids[0]+".sbw"),ids[0]);
 assert(executeRollbackGame(join(dest,ids[0]+".sbw"),approved));assert(!fs::exists(pathFor(local.c_str())));
 fails([&]{planRollbackGame(join(src,ids[2]+".sbw"),ids[2]);});
 fails([&]{planRollbackGame(join(src,ids[1]+".sbw"),ids[0]);});
 assert(loadNandDB()==db);
 // Invalid optional metadata must be reported rather than treated as absent.
 writeStr(join(src,ids[0]+".sbw.meta"),"bad");
 check=verifySnapshot(src);assert(check.summary.find(outcomeCounts("Ownership metadata",0,1,3,0))!=string::npos);
 fs::remove_all(top);puts("Snapshot integrity, sizes, selected backup/restore and rollback tests PASS");
}
