#define HOST_TEST
#include "../source/main.cpp"
#include <cassert>
#include <fstream>
#include <iterator>
static void putfile(const string& p,const string& s){std::ofstream f(p,std::ios::binary);f.write(s.data(),s.size());}
static string getfile(const string& p){std::ifstream f(p,std::ios::binary);return {std::istreambuf_iterator<char>(f),{}};}
static string record(const string& id,u32 uid){
 string r;for(int i=0;i<16;i+=2)r.push_back(static_cast<char>(strtol(id.substr(i,2).c_str(),nullptr,16)));
 for(int i=3;i>=0;i--)r.push_back((uid>>(8*i))&255);
 return r;
}
template<class F> static void fails(F f){bool bad=false;try{f();}catch(const std::exception& e){printf("Expected rejection: %s\n",e.what());bad=true;}assert(bad);}
static vector<unsigned char> mockTmd(const string& t){
 // Synthetic structural fixture, NOT a valid Nintendo signature or real title metadata.
 vector<unsigned char>b(TMD_HEADER+TMD_RECORD);b[1]=1;b[3]=1;if(t!="0001000052535045")b[4]=0x42;memcpy(b.data()+0x140,"Root-CA00000001-CP00000004",25);
 for(size_t i=0;i<8;i++)b[0x18c+i]=strtol(t.substr(2*i,2).c_str(),nullptr,16);
 b[0x1df]=1;return b;
}
int main(int argc,char** argv){
 assert(argc==6);char dir[]="/tmp/sbw-bulk-XXXXXX";assert(mkdtemp(dir));string d=dir;
 nandRoot=d+"/nand";root=d+"/fat";fs::create_directories(nandRoot+"/shared2/menu/FaceLib");fs::create_directories(nandRoot+"/sys");fs::create_directories(nandRoot+"/title/00010000");fs::create_directories(root);
 auto b=loadDB(argv[1]);string original((char*)b.data(),b.size());putfile(pathFor(DB),original);
 string menu=record("0000000100000002",0x1000),srcUids=menu,dstUids=menu;
 vector<string> ids,files;vector<Attr> srcAttrs,dstAttrs;
 for(int i=2;i<argc;i++){
  string arc=argv[i],t=readArchive(arc),base=titlePath(t),data=np(base,"data"),content=np(base,"content");
  u32 srcUid=0x1010+i,dstUid=0x1050+i;u16 group=0x3031;ids.push_back(t);files.push_back(arc);
  srcUids+=record(t,srcUid);if(i!=4)dstUids+=record(t,dstUid); // one unregistered title
  Attr a{srcUid,group,0,3,1,0},mapped=a;mapped.owner=dstUid;srcAttrs.push_back(a);dstAttrs.push_back(mapped);
  assert(ISFS_CreateDir(base.c_str(),0,3,3,3)==0);setAttr(base,{0,0,0,3,3,3});
  assert(ISFS_CreateDir(data.c_str(),0,3,3,3)==0);setAttr(data,a);assert(readArchive(arc,data,&a)==t);
  assert(ISFS_CreateDir(content.c_str(),0,3,3,3)==0);setAttr(content,{0,0,0,3,3,0});
  string p=np(content,"title.tmd");assert(ISFS_CreateFile(p.c_str(),0,3,3,3)==0);setAttr(p,{0,0,0,3,3,0});
  auto tmd=mockTmd(t);putfile(pathFor(p.c_str()),string((char*)tmd.data(),tmd.size()));
 }
 putfile(nandRoot+"/sys/uid.sys",srcUids);
 auto backup=backupEverything();assert(backup.complete);assert(backup.summary.find("Game archives saved: 4/4")!=string::npos);
 assert(backup.summary.find("Game archives results:\n  Successful: 4  |  Failed: 0\n  Skipped: 0  |  Not attempted: 0")!=string::npos);
 assert(backup.summary.find("Ownership ready: 4")!=string::npos);assert(backup.summary.find("Disc TMD ready: 4")!=string::npos);
 assert(backup.summary.find("Empty-signature originals: 1")!=string::npos);
 assert(emptyDiscSignature(mockTmd(ids[0])));
 auto bad=mockTmd(ids[0]);bad[0x1df]=2;fails([&]{validateDiscTmd(bad,ids[0]);});
 bad=mockTmd(ids[0]);bad[0x193]^=1;fails([&]{validateDiscTmd(bad,ids[0]);});
 bad=mockTmd(ids[0]);bad[3]=2;fails([&]{validateDiscTmd(bad,ids[0]);});
 string snapshot=root+"/backups/Full_Backup_0001";
 auto integrity=verifySnapshot(snapshot);assert(integrity.complete&&!integrity.warnings);
 assert(integrity.summary.find(outcomeCounts("Game archives",4,0,0,0))!=string::npos);
 assert(integrity.summary.find(outcomeCounts("Ownership metadata",4,0,0,0))!=string::npos);
 assert(integrity.summary.find(outcomeCounts("Disc metadata",4,0,0,0))!=string::npos);
 for(auto& t:ids){
  string arc=join(snapshot,t+".sbw");assert(exists(arc+".meta")&&exists(arc+".tmdmeta"));removeTree(titlePath(t));
 }
 assert(getfile(nandRoot+"/sys/uid.sys")==srcUids);
 // Destination: one existing identical archive, two missing, one unregistered.
 putfile(nandRoot+"/sys/uid.sys",dstUids);
 string base=titlePath(ids[0]),data=np(base,"data");
 assert(ISFS_CreateDir(base.c_str(),0,3,3,3)==0);setAttr(base,{0,0,0,3,3,3});assert(ISFS_CreateDir(data.c_str(),0,3,3,3)==0);setAttr(data,dstAttrs[0]);readArchive(files[0],data,&dstAttrs[0]);
 auto changed=b;changed[7]='X';u16 c=crc16(0,changed.data(),DB_CRC);changed[DB_CRC]=c>>8;changed[DB_CRC+1]=c&255;
 putfile(pathFor(DB),string((char*)changed.data(),changed.size()));
 canRestore=true;stagePassed=false;
 auto p=planBatch(snapshot);assert(p.ready==1&&p.create==2&&p.skip==1&&p.hasMii);
 assert(p.listingReady==3&&p.listingUnsigned==1&&p.listingPreserved==0&&p.listingSkipped==0);
 mockListingDolphin=true;
 resetListingOnMove=np(titlePath(ids[1]),"content");
 auto r=restoreBatch(p);assert(r.complete&&stagePassed);
 assert(resetListingOnMove.empty());
 verifyAttr(np(titlePath(ids[1]),"content"),{0,0,0,3,3,0});
 verifyAttr(np(np(titlePath(ids[1]),"content"),"title.tmd"),{0,0,0,3,3,0});
 mockListingDolphin=false;assert(r.summary.find("New saves created: 2")!=string::npos);
 assert(r.summary.find("Game saves (incl. identical) results:\n  Successful: 3  |  Failed: 0\n  Skipped: 1  |  Not attempted: 0")!=string::npos);
 assert(r.summary.find("Already identical: 1")!=string::npos);assert(r.summary.find("Unsupported skipped: 1")!=string::npos);
 assert(r.summary.find("Disc listings added: 3")!=string::npos);assert(r.summary.find("Empty-signature originals added: 1")!=string::npos);
 assert(getfile(pathFor(DB))==original);assert(!fs::exists(pathFor(titlePath(ids[2]).c_str())));
 assert(getfile(nandRoot+"/sys/uid.sys")==dstUids);
 assert(getfile(root+"/reports/0001/restore_journal.txt").find("DISC LISTING ADDED & VERIFIED")!=string::npos);
 for(int i:{0,1,3})assert(readDiscTmd(np(np(titlePath(ids[i]),"content"),"title.tmd"),ids[i])==mockTmd(ids[i]));
 // Rerunning restore must preserve existing content and not rewrite even
 // a directory with content in addition to its TMD.
 string arc=join(snapshot,ids[1]+".sbw"),target=titlePath(ids[1]),content=np(target,"content"),tmdPath=np(content,"title.tmd");
 putfile(pathFor(np(content,"keep.bin").c_str()),"untouched");
 p=planBatch(snapshot);assert(p.listingReady==0&&p.listingPreserved==3);
 r=restoreBatch(p);assert(r.complete&&r.summary.find("Disc content preserved: 3")!=string::npos);
 assert(getfile(pathFor(np(content,"keep.bin").c_str()))=="untouched");
 assert(readDiscTmd(tmdPath,ids[1])==mockTmd(ids[1]));
 verifyAttr(np(target,"data"),dstAttrs[1]);fails([&]{repairDiscListing(arc);});
 // Individual unsigned listing journal can be used to hold and restore it;
 // no changes to the actual game save.
 string unsignedArc=join(snapshot,ids[0]+".sbw"),unsignedContent=np(titlePath(ids[0]),"content");
 removeTree(unsignedContent);
 resetListingOnMove=unsignedContent;
 fails([&]{repairDiscListing(unsignedArc);});mustAbsent(unsignedContent);
 assert(resetListingOnMove.empty());
 mockListingDolphin=true;
 resetListingOnMove=unsignedContent;
 failSetAttrAt=np(unsignedContent,"title.tmd");
 fails([&]{repairDiscListing(unsignedArc);});mustAbsent(unsignedContent);
 assert(failSetAttrAt.empty()&&canRestore);
 mockListingDolphin=false;
 auto uu=loadUidTable();auto up=planGameRestore(unsignedArc,&uu);
 assert(up.listing==ListingState::ReadyUnsigned);
 // New local progress is deliberately different from the old source archive.
 string local=np(np(titlePath(ids[0]),"data"),"local.bin");
 assert(ISFS_CreateFile(local.c_str(),0,3,3,0)==0);
 setAttr(local,dstAttrs[0]);putfile(pathFor(local.c_str()),"new local progress");
 fails([&]{repairDiscListing(unsignedArc);});mustAbsent(unsignedContent);
 auto singleResult=journalOneListing(snapshot,unsignedArc,up.listing,false);
 assert(getfile(pathFor(local.c_str()))=="new local progress");
 assert(singleResult.complete);
 auto jp=singleResult.summary.find("Journal: ");assert(jp!=string::npos);
 string journal=singleResult.summary.substr(jp+9);journal.resize(journal.find('\n'));
 auto hold=planListingHold(snapshot,journal);assert(hold.installed==1&&hold.items[0].title==ids[0]);
 auto held=moveVerifiedListings(hold,ListingAction::HoldAll);assert(held.complete);mustAbsent(unsignedContent);
 fails([&]{prepareRestore();});
 hold=planListingHold(snapshot,journal);assert(hold.held==1);
 auto returned=moveVerifiedListings(hold,ListingAction::RestoreAll);assert(returned.complete);
 prepareRestore();assert(readDiscTmd(np(unsignedContent,"title.tmd"),ids[0])==mockTmd(ids[0]));
 assert(getfile(pathFor(local.c_str()))=="new local progress");
 // Restore the fixture to the original save for remaining bulk tests.
 assert(ISFS_Delete(local.c_str())==0);
 // Missing sidecar skips only listing repair; archive remains restored.
 string other=join(snapshot,ids[3]+".sbw"),otherBase=titlePath(ids[3]),otherContent=np(otherBase,"content");
 removeTree(otherContent);string good=getfile(other+".tmdmeta");fs::remove(other+".tmdmeta");
 p=planBatch(snapshot);assert(p.listingSkipped==1);r=restoreBatch(p);
 assert(r.complete&&r.summary.find("Disc listing skips: 1")!=string::npos);mustAbsent(otherContent);
 verifyAttr(np(otherBase,"data"),dstAttrs[3]);
 // Wrong sidecar blocks preflight before any NAND changes.
 putfile(other+".tmdmeta",getfile(arc+".tmdmeta"));fails([&]{planBatch(snapshot);});mustAbsent(otherContent);
 // Inject a failure in automatic listing move: saves must remain valid,
 // restoration stops and the new content directory is not present.
 putfile(other+".tmdmeta",good);p=planBatch(snapshot);assert(p.listingReady==1);
 failRenameTo=otherContent;r=restoreBatch(p);assert(!r.complete&&!canRestore&&!stagePassed);
 assert(r.summary.find("Disc listing skips: 0; failed: 1")!=string::npos);
 assert(r.summary.find("Disc listings results:\n  Successful: 2  |  Failed: 1")!=string::npos);
 mustAbsent(otherContent);mustAbsent(np(otherBase,"sbwtmd"));verifyAttr(np(otherBase,"data"),dstAttrs[3]);
 mk(root+"/verify_test");backupTitle(ids[3],root+"/verify_test");
 assert(filesEqual(other,root+"/verify_test/"+ids[3]+".sbw"));
 assert(getfile(nandRoot+"/sys/uid.sys")==dstUids);
 // Restore again after removing missing titles; induced failure must stop
 // at first missing title and not create later games.
 removeTree(target);removeTree(otherBase);canRestore=true;stagePassed=false;
 p=planBatch(snapshot);failRenameTo=np(target,"data");
 r=restoreBatch(p);assert(!r.complete&&!stagePassed&&!canRestore);
 assert(!fs::exists(pathFor(target.c_str())));assert(!fs::exists(pathFor(otherBase.c_str())));
 assert(r.summary.find("Failures: 1")!=string::npos);
 assert(r.summary.find("Game saves (incl. identical) results:\n  Successful: 1  |  Failed: 1\n  Skipped: 0  |  Not attempted: 2")!=string::npos);
 assert(getfile(nandRoot+"/sys/uid.sys")==dstUids);
 // Exercise the shared individual plan, automatic preparation, save
 // creation and listing repair as a single operation, before launching game.
 canRestore=true;stagePassed=false;auto uids=loadUidTable();
 auto single=planGameRestore(arc,&uids);assert(single.save.state==SaveState::MissingTitle&&single.listing==ListingState::Ready);
 prepareRestore();createMissingSave(arc);applyListing(arc,single.listing);
 assert(readDiscTmd(tmdPath,ids[1])==mockTmd(ids[1]));
 assert(getfile(nandRoot+"/sys/uid.sys")==dstUids);
 // Preflight refuses corruption before any NAND modifications.
 string corrupted=getfile(other);corrupted.back()^=1;putfile(other,corrupted);fails([&]{planBatch(snapshot);});
 assert(!fs::exists(pathFor(otherBase.c_str())));
 fs::remove_all(d);puts("PASS bulk backup + metadata, automatic staging, Mii restore, identical skip, missing creation, unregistered skip, durable journal, automatic disc listing repair, preserve existing content, missing metadata skip, invalid metadata block, listing failure retains save, individual restore, bulk stop-on-error and corrupt preflight.");
}
