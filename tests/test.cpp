#define HOST_TEST
#include "../source/main.cpp"
#include <cassert>
#include <fstream>
#include <iterator>
static void putfile(const string& p,const string& s){std::ofstream f(p,std::ios::binary);f.write(s.data(),s.size());}
static string contents(const string& p){std::ifstream f(p,std::ios::binary);return {std::istreambuf_iterator<char>(f),{}};}
template<class F> static void expectFailure(F f){bool fail=false;try{f();}catch(const std::exception& e){printf("Expected rejection: %s\n",e.what());fail=true;}assert(fail);}
int main(int argc,char** argv){
 assert(argc==2);char tmp[]="/tmp/savebridge-test-XXXXXX";assert(mkdtemp(tmp));string dir=tmp;nandRoot=dir+"/nand";root=dir+"/fat";fs::create_directories(nandRoot+"/shared2/menu/FaceLib");fs::create_directories(root);
 // Existing backup folders must be reused, not recreated or replaced.
 mk(root);mk(root+"/existing");putfile(root+"/existing/keep.dat","keep");
 mk(root+"/existing");assert(contents(root+"/existing/keep.dat")=="keep");
 expectFailure([&]{mk(root+"/existing/keep.dat");});
 assert(contents(root+"/existing/keep.dat")=="keep");
 expectFailure([&]{mk(root+"/missing/child");});
 logPath=root+"/diagnostics_v011.txt";storageProbe("mock:");
 assert(exists(root+"/storage_test.txt"));
 storageProbe("mock:");assert(exists(root+"/storage_test_1.txt"));
 assert(contents(logPath).find("Storage write/read/list PASS")!=string::npos);
 auto orig=loadDB(argv[1]);assert(countMiis(orig)>=32);
 string original((char*)orig.data(),orig.size());
 // Produce a different valid checksum-bearing database to demonstrate replacement.
 auto changed=orig;changed[7]='X';u16 c=crc16(0,changed.data(),DB_CRC);changed[DB_CRC]=c>>8;changed[DB_CRC+1]=c&255;
 // Simulate live nonempty parade data. The legacy whole-file test rejected this.
 changed[DB_CORE+100]^=0x55;
 assert(crc16(0,changed.data(),DB_CORE)==0);assert(crc16(0,changed.data(),changed.size())!=0);assert(dbProblem(changed).empty());
 auto small=orig;small.resize(DB_CORE);assert(dbProblem(small).empty());
 string newer((char*)changed.data(),changed.size());
 putfile(pathFor(DB),original);putfile(root+"/import.dat",newer);canRestore=true;
 const Attr liveAttrs=attrs(DB);
 // Reproduce the real Wii's -115 error on an already populated staging file.
 assert(ISFS_CreateDir(DBTMPDIR,0,3,3,3)==0);
 assert(ISFS_CreateFile(DBTMP,0,3,3,3)==0);
 putfile(pathFor(DBTMP),"nonempty");
 assert(ISFS_SetAttr(DBTMP,liveAttrs.owner,liveAttrs.group,liveAttrs.flags,liveAttrs.op,liveAttrs.gp,liveAttrs.xp)==-115);
 // Model IOS -101 on requests whose last component changes.
 assert(ISFS_Rename(DBTMP,"/shared2/menu/FaceLib/sbwnew/other.dat")==-101);
 assert(ISFS_Delete(DBTMP)==0);assert(ISFS_Delete(DBTMPDIR)==0);
 expectFailure([&]{restoreMii(root+"/import.dat");});assert(contents(pathFor(DB))==original);
 probeNand();assert(stagePassed);assert(contents(pathFor(DB))==original);assert(!fs::exists(pathFor(DBTMPDIR))&&!fs::exists(pathFor(DBTESTDIR)));
 restoreMii(root+"/import.dat");assert(contents(pathFor(DB))==newer);verifyAttr(DB,liveAttrs);
 assert(contents(root+"/rollback/Rollback_0002/RFL_DB.dat")==original);
 putfile(root+"/restore-original.dat",original);failRenameTo=DB;
 expectFailure([&]{restoreMii(root+"/restore-original.dat");});assert(contents(pathFor(DB))==newer);
 failRenameTo=DBTEST;expectFailure([&]{probeNand();});assert(!stagePassed);assert(contents(pathFor(DB))==newer);assert(!fs::exists(pathFor(DBTMP)));probeNand();assert(stagePassed);
 // Reproduce the hardware SetAttr failure and confirm no live DB mutation.
 failSetAttrAt=DBTMP;expectFailure([&]{probeNand();});assert(!stagePassed);
 assert(contents(pathFor(DB))==newer);assert(!fs::exists(pathFor(DBTMP)));
 expectFailure([&]{restoreMii(root+"/restore-original.dat");});
 // A cleanup failure must lock out all further restore attempts.
 failSetAttrAt=DBTMP;failDeleteAt=DBTMP;expectFailure([&]{probeNand();});
 assert(!canRestore&&!stagePassed);assert(contents(pathFor(DB))==newer);
 assert(fs::exists(pathFor(DBTMP)));
 expectFailure([&]{probeNand();});assert(ISFS_Delete(DBTMP)==0);assert(ISFS_Delete(DBTMPDIR)==0);removeTree(DBTESTDIR);
 canRestore=true;probeNand();assert(stagePassed);
 auto bad=original;bad[200]^=1;putfile(root+"/bad.dat",bad);expectFailure([&]{restoreMii(root+"/bad.dat");});assert(contents(pathFor(DB))==newer);
 // Invalid current DB should still get a verified raw backup, but no NAND write.
 putfile(pathFor(DB),bad);mkdir((root+"/raw").c_str(),0777);
 assert(!backupMii(root+"/raw/RFL_DB.dat"));
 assert(contents(root+"/raw/RFL_DB.dat")==bad);
 assert(exists(root+"/raw/RFL_DB.dat.validation.txt"));
 expectFailure([&]{restoreMii(root+"/restore-original.dat");});
 assert(contents(pathFor(DB))==bad);
 putfile(pathFor(DB),newer);
 putfile(root+"/short.dat",string((char*)small.data(),small.size()));
 expectFailure([&]{restoreMii(root+"/short.dat");});assert(contents(pathFor(DB))==newer);
 string t="0001000052535045",data=titlePath(t)+"/data";
 fs::create_directories(pathFor(data.c_str())+"/nested");
 mockAttrs[data]={0x1010,0x5253,0,3,1,0};
 mockAttrs[data+"/nested"]={0x1010,0x5253,0,3,1,0};
 putfile(pathFor(data.c_str())+"/abc.bin","original save");
 putfile(pathFor(data.c_str())+"/nested/data","other bytes");
 putfile(pathFor(data.c_str())+"/zero","");
 mockAttrs[data+"/abc.bin"]={0x1010,0x5253,0,3,1,0};
 mockAttrs[data+"/nested/data"]={0x1010,0x5253,0,3,0,0};
 mockAttrs[data+"/zero"]={0x1010,0x5253,0,3,1,0};
 // Exactly 63 characters at the live path, 70 with the old per-title
 // staging container. The new sibling container makes this fit (61).
 string longDir="abcdefghijkl/mnopqrstuvwx",longRel=longDir+"/1234567";
 assert((data+"/"+longRel).size()==ISFS_MAXPATH-1);
 fs::create_directories(pathFor(data.c_str())+"/"+longDir);
 for(auto& rel:vector<string>{"abcdefghijkl",longDir,longRel})
  mockAttrs[data+"/"+rel]={0x1010,0x5253,0,3,1,0};
 putfile(pathFor(data.c_str())+"/"+longRel,"max path bytes");
 string legacyStage=titlePath(t)+"/sbwnew/data";
 expectFailure([&]{np(legacyStage,longRel);});
 assert(np(np(gameStageDir(t,false),"data"),longRel).size()<ISFS_MAXPATH);
 Attr gameAttrs=attrs(data);
 Attr nestedAttrs=attrs(data+"/nested/data");
 mk(root+"/archives");backupTitle(t,root+"/archives");string arc=root+"/archives/"+t+".sbw";
 assert(readArchive(arc)==t);assert(titles().size()==1);
 putfile(pathFor(data.c_str())+"/abc.bin","changed");putfile(pathFor(data.c_str())+"/extra","stale");
 restoreTitle(arc);assert(contents(pathFor(data.c_str())+"/"+longRel)=="max path bytes");assert(contents(pathFor(data.c_str())+"/nested/data")=="other bytes");assert(!fs::exists(pathFor(data.c_str())+"/extra"));verifyAttr(data,gameAttrs);verifyAttr(data+"/nested/data",nestedAttrs);
 restoreTitle(arc);assert(contents(pathFor(data.c_str())+"/abc.bin")=="original save");
 preflightSnapshot(root+"/archives");
 putfile(pathFor(data.c_str())+"/abc.bin","keep me");failRenameTo=data;
 expectFailure([&]{restoreTitle(arc);});assert(contents(pathFor(data.c_str())+"/abc.bin")=="keep me");
 assert(contents(pathFor(data.c_str())+"/"+longRel)=="max path bytes");
 // An interrupted shared stage blocks any later operation rather than
 // clearing a possibly unique original. Legacy recovery remains protected.
 auto uids=UidTable{{t,gameAttrs.owner}};
 auto oldStage=gameStageDir(t,true);assert(ISFS_CreateDir(oldStage.c_str(),0,3,3,3)==0);
 expectFailure([&]{planSave(arc,&uids);});expectFailure([&]{restoreTitle(arc);});
 assert(fs::exists(pathFor(oldStage.c_str())));removeTree(oldStage);
 string legacy=titlePath(t)+"/sbwnew";assert(ISFS_CreateDir(legacy.c_str(),0,3,3,3)==0);
 expectFailure([&]{planSave(arc,&uids);});assert(fs::exists(pathFor(legacy.c_str())));removeTree(legacy);
 // A long archive works for missing title creation too, using remapped UID.
 fs::create_directories(nandRoot+"/sys");
 string uidBytes;for(auto id:vector<string>{"0000000100000002",t}){
  for(int i=0;i<16;i+=2)uidBytes.push_back(char(strtol(id.substr(i,2).c_str(),nullptr,16)));
  u32 uid=id==t?gameAttrs.owner:0x1000;
  for(int i=3;i>=0;--i)uidBytes.push_back(char(uid>>(8*i)));
 }
 putfile(nandRoot+"/sys/uid.sys",uidBytes);
 // Base ownership must be system or source game UID for metadata capture.
 mockAttrs[titlePath(t)]={0,0,0,3,3,3};
 putfile(pathFor(data.c_str())+"/abc.bin","original save");
 captureSaveMeta(arc,loadUidTable());removeTree(titlePath(t));
 failRenameTo=data;expectFailure([&]{createMissingSave(arc);});
 assert(!fs::exists(pathFor(titlePath(t).c_str())));
 createMissingSave(arc);assert(contents(pathFor(data.c_str())+"/"+longRel)=="max path bytes");
 checkGameStagePaths(t);
 // A fabricated archive whose destination path would be 64 bytes must
 // fail even read-only preflight, before creating a staging directory.
 string overlong=root+"/overlong.sbw";
 {Archive a(overlong,"wb");a.put("SBW1",4);a.put(t.data(),16);
  for(auto rel:vector<string>{"abcdefghijkl",longDir,longRel+"8"}){
   a.byte(1);a.byte(rel.size());a.put(rel.data(),rel.size());
   a.byte(0);a.byte(3);a.byte(1);a.byte(0);
  }
  a.byte(0);a.finishWrite();}
 expectFailure([&]{readArchive(overlong);});
 expectFailure([&]{planSave(overlong,&uids);});
 checkGameStagePaths(t);
 putfile(pathFor(data.c_str())+"/abc.bin","keep me");
 auto corrupted=contents(arc);corrupted.back()^=1;putfile(root+"/bad.sbw",corrupted);expectFailure([&]{restoreTitle(root+"/bad.sbw");});assert(contents(pathFor(data.c_str())+"/abc.bin")=="keep me");
 fs::remove_all(dir);puts("PASS: IOS -101 same-basename moves, IOS -115 empty-before-ownership ordering, original database, corrupt DB rejection, exact Mii restore and rollback, nested/empty game files, stale save removal, archive corruption rejection, maximum-length save creation/replacement/rollback, impossible path rejection and stale stage protection.");
}
