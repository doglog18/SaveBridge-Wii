#define HOST_TEST
#include "../source/main.cpp"
#include <cassert>
#include <fstream>
static void finish(vector<unsigned char>& b){u16 c=crc16(0,b.data(),DB_CRC);b[DB_CRC]=c>>8;b[DB_CRC+1]=c;}
static vector<unsigned char> blank(size_t size=DB_SIZE,unsigned char marker=0){
 vector<unsigned char> b(size);memcpy(b.data(),"RNOD",4);memcpy(b.data()+7424,"RNHD",4);
 b[8000]=marker;if(size>DB_CORE)b[DB_CORE+10]=marker;finish(b);return b;
}
static void putMii(vector<unsigned char>& b,unsigned slot,const char* name,u32 id,u32 system=0x12345678){
 auto r=miiRecord(b,slot);memset(r,0,MII_BYTES);
 for(unsigned i=0;i<10&&name[i];++i)r[3+i*2]=name[i];
 for(int i=0;i<4;i++){r[24+i]=(id>>(24-8*i))&255;r[28+i]=(system>>(24-8*i))&255;}
}
static void save(const string& p,const vector<unsigned char>& b){std::ofstream f(p,std::ios::binary);f.write(reinterpret_cast<const char*>(b.data()),b.size());assert(f.good());}
template<class F> static void fails(F f){bool bad=false;try{f();}catch(const std::exception& e){printf("Expected rejection: %s\n",e.what());bad=true;}assert(bad);}
static void sameSlot(const vector<unsigned char>& a,unsigned i,const vector<unsigned char>& b,unsigned j){assert(!memcmp(miiRecord(a,i),miiRecord(b,j),MII_BYTES));}
int main(int argc,char** argv){
 auto dst=blank(DB_SIZE,0x11),src=blank(DB_SIZE,0x22);
 putMii(dst,0,"Local",0x80000001);putMii(dst,2,"Edited",0x80000002);putMii(dst,5,"Same",0x80000003);
 putMii(src,0,"Remote",0x80000004);putMii(src,1,"New",0x80000005);putMii(src,4,"SourceEdit",0x80000002);
 putMii(src,5,"Same",0x80000003); // possible flag variant is conservatively blocked by destination identity
 putMii(src,6,"Flag",0xa0000001);putMii(src,7,"Local",0x80000006);
 finish(dst);finish(src);
 auto replace=makeMiiPlan(src,dst,MiiMode::Replace);assert(replace.result==src&&replace.finalCount==6);
 auto merge=makeMiiPlan(src,dst,MiiMode::Merge);assert(merge.installed==3&&merge.incoming==6&&merge.added==3&&merge.identical==1&&merge.conflicts==2&&merge.moved==1&&merge.finalCount==6);
 for(unsigned i:{0,2,5})sameSlot(dst,i,merge.result,i);
 sameSlot(src,0,merge.result,3);sameSlot(src,1,merge.result,1);sameSlot(src,7,merge.result,7);
 assert(merge.result[8000]==0x11&&merge.result[DB_CORE+10]==0x11&&dbProblem(merge.result).empty());
 std::set<unsigned> selected{0,4,5};auto subset=makeMiiPlan(src,dst,MiiMode::Merge,&selected);
 assert(subset.selective&&subset.incoming==3&&subset.added==1&&subset.identical==1&&subset.conflicts==1&&subset.finalCount==4);
 assert(subset.result[8000]==dst[8000]);sameSlot(src,0,subset.result,1);
 assert(emptyMiiRecord(miiRecord(subset.result,7)));
 std::set<unsigned> invalid{100};fails([&]{makeMiiPlan(src,dst,MiiMode::Merge,&invalid);});
 invalid={3};fails([&]{makeMiiPlan(src,dst,MiiMode::Merge,&invalid);});
 fails([&]{makeMiiPlan(src,dst,MiiMode::Replace,&selected);});
 auto repeat=makeMiiPlan(src,merge.result,MiiMode::Merge);assert(!repeat.added&&repeat.result==merge.result&&repeat.identical==4&&repeat.conflicts==2);
 auto full=blank();for(unsigned i=0;i<100;++i)putMii(full,i,"Full",0x80000100+i);finish(full);
 // Wii Sports binds the player to a slot as well as a CreateID.
 auto roster=blank(),local=blank(DB_SIZE,42);
 for(unsigned i=0;i<39;++i)putMii(roster,i,"Player",0x80001000+i);
 putMii(local,0,"Local",0x80002000);finish(roster);finish(local);
 auto old=makeMiiPlan(roster,local,MiiMode::Merge);
 assert(old.moved==1);sameSlot(roster,0,old.result,39);
 auto fresh=makeMiiPlan(roster,local,MiiMode::MatchSlots);
 assert(fresh.added==39&&fresh.relocated==1&&fresh.finalCount==40);
 for(unsigned i=0;i<39;++i)sameSlot(roster,i,fresh.result,i);
 sameSlot(local,0,fresh.result,39);assert(fresh.result[8000]==42);
 auto repair=makeMiiPlan(roster,old.result,MiiMode::MatchSlots);
 assert(!repair.added&&repair.relocated==2&&repair.result==fresh.result);
 auto again=makeMiiPlan(roster,repair.result,MiiMode::MatchSlots);
 assert(!again.relocated&&!again.added&&again.result==repair.result);
 auto cycle=full;
 for(unsigned i=0;i<3;++i)putMii(cycle,i,"Edited",0x80000100+(i+1)%3);
 finish(cycle);auto rotate=makeMiiPlan(full,cycle,MiiMode::MatchSlots);
 assert(rotate.relocated==3&&rotate.conflicts==3&&rotate.finalCount==100);
 for(unsigned i=0;i<3;++i)sameSlot(cycle,i,rotate.result,(i+1)%3);
 fails([&]{makeMiiPlan(roster,full,MiiMode::MatchSlots);});
 fails([&]{makeMiiPlan(src,dst,MiiMode::MatchSlots);}); // ambiguous flags
 fails([&]{makeMiiPlan(roster,local,MiiMode::MatchSlots,&selected);});
 fails([&]{makeMiiPlan(src,full,MiiMode::Merge);});assert(countMiis(full)==100);
 auto bad=dst;miiRecord(bad,9)[73]=1;finish(bad);fails([&]{makeMiiPlan(src,bad,MiiMode::Merge);});
 bad=src;putMii(bad,8,"Dup",0x80000004);finish(bad);fails([&]{makeMiiPlan(bad,dst,MiiMode::Merge);});
 bad=src;putMii(bad,8,"Zero",0);finish(bad);fails([&]{makeMiiPlan(bad,dst,MiiMode::Merge);});
 bad=src;bad[100]^=1;fails([&]{makeMiiPlan(bad,dst,MiiMode::Merge);});
 fails([&]{makeMiiPlan(blank(DB_CORE),dst,MiiMode::Merge);});
 auto mini=makeMiiPlan(blank(DB_CORE),blank(DB_CORE),MiiMode::Merge);assert(!mini.added&&mini.result==mini.original);
 char dir[]="/tmp/sbw-mii-XXXXXX";assert(mkdtemp(dir));string d=dir;
 nandRoot=d+"/nand";root=d+"/fat";fs::create_directories(nandRoot+"/shared2/menu/FaceLib");
 fs::create_directories(root+"/import");fs::create_directories(nandRoot+"/sys");save(pathFor(DB),dst);string db=root+"/import/RFL_DB.dat";save(db,src);
 canRestore=true;stagePassed=true;Attr a=attrs(DB);
 auto approved=previewMii(db,MiiMode::Merge);failRenameTo=DB;
 fails([&]{restoreMii(db,MiiMode::Merge,&approved);});assert(loadNandDB()==dst);verifyAttr(DB,a);checkMiiPaths();
 assert(restoreMii(db,MiiMode::Merge,&approved));assert(loadNandDB()==merge.result&&loadDB(db)==src);verifyAttr(DB,a);checkMiiPaths();
 approved=previewMii(db,MiiMode::Merge);bad=merge.result;bad[8000]^=1;finish(bad);save(pathFor(DB),bad);
 fails([&]{restoreMii(db,MiiMode::Merge,&approved);});assert(loadNandDB()==bad);
 save(pathFor(DB),dst);auto plan=planBatch(root+"/import",MiiMode::Merge);assert(plan.hasMii&&plan.miiPlan.added==3);
 auto r=restoreBatch(plan);assert(r.complete&&loadNandDB()==merge.result&&loadDB(db)==src);
 plan=planBatch(root+"/import",MiiMode::Merge);assert(!plan.miiPlan.added);r=restoreBatch(plan);assert(r.complete&&loadNandDB()==merge.result);
 assert(loadDB(root+"/rollback/Rollback_0001/RFL_DB.dat")==dst);
 save(pathFor(DB),dst);
 auto selectedPlan=makeMiiPlan(src,dst,MiiMode::Merge,&selected);
 assert(restoreMii(db,MiiMode::Merge,&selectedPlan));assert(loadNandDB()==subset.result&&loadDB(db)==src);
 save(pathFor(DB),old.result);save(db,roster);
 auto aligned=planBatch(root+"/import",MiiMode::MatchSlots);
 assert(aligned.miiPlan.relocated==2);
 r=restoreBatch(aligned);assert(r.complete&&loadNandDB()==fresh.result&&loadDB(db)==roster);
 // The selection archive has no hidden records, unselected slots or DB tail.
 auto single=packMiis(src,{1});assert(single.size()==84);
 auto sparse=unpackMiis(single);assert(countMiis(sparse)==1&&sparse[8000]==0&&sparse[DB_CORE+10]==0);
 sameSlot(src,1,sparse,1);assert(unpackMiis(single,DB_CORE).size()==DB_CORE);
 fails([&]{packMiis(src,{});});fails([&]{packMiis(src,{100});});fails([&]{packMiis(src,{99});});
 auto pair=packMiis(src,{1,5});assert(countMiis(unpackMiis(pair))==2);
 pair[80]=pair[5];fails([&]{unpackMiis(pair);});
 auto broken=single;broken[22]^=1;fails([&]{unpackMiis(broken);});
 broken.pop_back();fails([&]{unpackMiis(broken);});
 auto folder=snapshot("backups",BackupKind::Mii),file=join(folder,MII_SELECTION);
 assert(snapshotInfo(folder).incomplete&&verifySnapshot(folder).integrityFailed);
 writeSelection(file,single);ScanResult finished;finished.complete=true;autoVerify(finished,folder,{},false);
 assert(finished.complete&&!snapshotInfo(folder).incomplete);fails([&]{writeSelection(file,single);});
 assert(snapshotInfo(folder).miis==1&&browseMiis(folder)==sparse);
 assert(!verifySnapshot(folder).integrityFailed);
 save(pathFor(DB),dst);assert(preflightSnapshot(folder).complete);
 fails([&]{planBatch(folder);});fails([&]{restoreMii(file,MiiMode::Replace);});
 std::set<unsigned> one{1};auto only=makeMiiPlan(sparse,dst,MiiMode::Merge,&one);
 save(file,broken);assert(verifySnapshot(folder).integrityFailed);
 fails([&]{restoreMii(file,MiiMode::Merge,&only);});assert(loadNandDB()==dst);
 save(file,single);assert(restoreMii(file,MiiMode::Merge,&only));
 auto actual=loadNandDB();assert(actual==only.result&&only.added==1);sameSlot(src,1,actual,1);
 auto repeatOne=makeMiiPlan(sparse,actual,MiiMode::Merge,&one);assert(repeatOne.identical==1&&!restoreMii(file,MiiMode::Merge,&repeatOne));
 save(join(folder,"RFL_DB.dat"),dst);fails([&]{miiInput(folder);});
 assert(verifySnapshot(folder).integrityFailed);
 fs::remove_all(d);
 if(argc==3){
  auto first=loadDB(argv[1]),second=loadDB(argv[2]);auto p=makeMiiPlan(first,second,MiiMode::Merge);
  assert(dbProblem(p.result).empty()&&p.finalCount==p.installed+p.added);
  for(unsigned i=0;i<MII_SLOTS;i++)if(!emptyMiiRecord(miiRecord(second,i)))sameSlot(second,i,p.result,i);
  printf("Private fixture merge: %u source, %u destination; %u added, %u identical, %u conflicts.\n",p.incoming,p.installed,p.added,p.identical,p.conflicts);
 }
 puts("Mii merge tests PASS");
}
