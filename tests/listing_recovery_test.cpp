#define HOST_TEST
#include "../source/main.cpp"
#include <cassert>
#include <fstream>
#include <iterator>
static void putfile(const string& p,const string& s){std::ofstream f(p,std::ios::binary);f.write(s.data(),s.size());}
static string getfile(const string& p){std::ifstream f(p,std::ios::binary);return {std::istreambuf_iterator<char>(f),{}};}
static string record(const string& id,u32 uid){
 string r;for(int i=0;i<16;i+=2)r.push_back(static_cast<char>(strtol(id.substr(i,2).c_str(),nullptr,16)));
 for(int i=3;i>=0;i--)r.push_back((uid>>(8*i))&255);return r;
}
template<class F> static void fails(F f){bool bad=false;try{f();}catch(const std::exception& e){printf("Expected rejection: %s\n",e.what());bad=true;}assert(bad);}
static vector<unsigned char> mockTmd(const string& t){
 // Synthetic fixture only; no Nintendo signature, title content, or game data.
 vector<unsigned char>b(TMD_HEADER+TMD_RECORD);b[1]=1;b[3]=1;b[4]=0x42;memcpy(b.data()+0x140,"Root-CA00000001-CP00000004",25);
 for(size_t i=0;i<8;i++)b[0x18c+i]=strtol(t.substr(2*i,2).c_str(),nullptr,16);
 b[0x1df]=1;return b;
}
int main(){
 char path[]="/tmp/sbw-listing-XXXXXX";assert(mkdtemp(path));string d=path;
 nandRoot=d+"/nand";root=d+"/fat";fs::create_directories(nandRoot+"/shared2/menu/FaceLib");
 fs::create_directories(nandRoot+"/sys");fs::create_directories(nandRoot+"/title/00010000");fs::create_directories(root+"/source");
 string source=root+"/source",journal=root+"/journal.txt",uidBytes=record("0000000100000002",0x1000);
 vector<string> ids={"0001000053425731","0001000053425732","0001000053425733","0001000053425734"}; // last title not added by journal
 vector<string> original;
 for(int i=0;i<4;i++)uidBytes+=record(ids[i],0x1050+i);
 putfile(nandRoot+"/sys/uid.sys",uidBytes);putfile(pathFor(DB),"preserve-Mii");
 for(int i=0;i<4;i++){
  string t=ids[i],base=titlePath(t),data=np(base,"data"),content=listingLive(t);
  assert(ISFS_CreateDir(base.c_str(),0,3,3,3)==0);setAttr(base,{0,0,0,3,3,3});
  assert(ISFS_CreateDir(data.c_str(),0,3,3,3)==0);Attr a{u32(0x1050+i),0x3031,0,3,0,0};setAttr(data,a);
  string f=np(data,"save.bin");assert(ISFS_CreateFile(f.c_str(),0,3,3,3)==0);setAttr(f,a);
  original.push_back("fake save "+std::to_string(i));putfile(pathFor(f.c_str()),original.back());
  assert(ISFS_CreateDir(content.c_str(),0,3,3,0)==0);setAttr(content,{0,0,0,3,3,0});
  f=np(content,"title.tmd");assert(ISFS_CreateFile(f.c_str(),0,3,3,0)==0);setAttr(f,{0,0,0,3,3,0});
  auto tmd=mockTmd(t);putfile(pathFor(f.c_str()),string((char*)tmd.data(),tmd.size()));
  backupTitle(t,source);string arc=join(source,t+".sbw");
  captureSaveMeta(arc,loadUidTable());captureDiscMeta(arc,loadUidTable());
 }
 string good="Bulk restore: "+source+"\nSnapshot: "+source+"\n";
 for(int i=0;i<3;i++)good+="BEGIN DISC LISTING "+ids[i]+"\nDISC LISTING ADDED & VERIFIED "+ids[i]+"\n";
 good+="DISC LISTING PRESERVED "+ids[3]+"\nRESTORE SCAN COMPLETE\nDisc listings added: 3\nFailures: 0; saves unfinished: 0\n";
 putfile(journal,good);
 fails([&]{addedListingsInJournal(good,root+"/different");});
 fails([&]{addedListingsInJournal(good+"STOP: fault\n",source);});
 string wrong=good;wrong.replace(wrong.find("Disc listings added: 3"),22,"Disc listings added: 4");
 fails([&]{addedListingsInJournal(wrong,source);});
 fails([&]{addedListingsInJournal(good+"DISC LISTING ADDED & VERIFIED "+ids[3]+"\n",source);});
 canRestore=true;
 auto p=planListingHold(source,journal);assert(p.items.size()==3&&p.installed==3&&p.held==0);
 assert(!nandPresent(LISTING_HOLD));assert(getfile(pathFor(DB))=="preserve-Mii");
 // A currently used save may legitimately have changed since the archive.
 original[0]="changed by game after backup";putfile(pathFor(np(np(titlePath(ids[0]),"data"),"save.bin").c_str()),original[0]);
 // Extra content must block every move, before creating even holding folders.
 string extra=np(listingLive(ids[1]),"keep.app");putfile(pathFor(extra.c_str()),"not touched");
 fails([&]{planListingHold(source,journal);});assert(!nandPresent(LISTING_HOLD));assert(getfile(pathFor(extra.c_str()))=="not touched");fs::remove(pathFor(extra.c_str()));
 // Reproduce hardware failure: a prior run left an empty recovery folder
 // owned by the IOS homebrew service identity, rather than mock root.
 mockCreateDirOwner=0xf;mockCreateDirGroup=0xf;
 assert(ISFS_CreateDir(LISTING_HOLD,0,3,3,0)==0);
 p=planListingHold(source,journal);assert(p.installed==3&&p.held==0);
 assert(p.holdingAttrs=="0000000f/000f flags=00 perms=3/3/0");
 // Do not accept arbitrary owner/group/permissions or modify them.
 setAttr(LISTING_HOLD,{0x1234,0xf,0,3,3,0});
 fails([&]{planListingHold(source,journal);});
 setAttr(LISTING_HOLD,{0xf,0x3031,0,3,3,0});
 fails([&]{planListingHold(source,journal);});
 setAttr(LISTING_HOLD,{0xf,0xf,1,3,3,0});
 fails([&]{planListingHold(source,journal);});
 setAttr(LISTING_HOLD,{0xf,0xf,0,3,3,3});
 fails([&]{planListingHold(source,journal);});
 setAttr(LISTING_HOLD,{0xf,0xf,0,3,3,0});
 // Inject failure before move: original verified, no save touched.
 p=planListingHold(source,journal);failRenameTo=listingHeld(ids[0]);
 auto r=moveVerifiedListings(p,ListingAction::HoldAll);assert(!r.complete&&!canRestore);
 assert(nandPresent(listingLive(ids[0]))&&!nandPresent(listingHeld(ids[0])));
 verifyAttr(listingHoldParent(ids[0]),{0xf,0xf,0,3,3,0});
 // Inject read failure after a successful rename: rollback to prior location.
 canRestore=true;p=planListingHold(source,journal);failReadAfterRenameTo=listingHeld(ids[0]);
 r=moveVerifiedListings(p,ListingAction::HoldAll);assert(!r.complete&&!canRestore);
 assert(nandPresent(listingLive(ids[0]))&&!nandPresent(listingHeld(ids[0])));
 assert(r.summary.find("original metadata location restored")!=string::npos);
 // Inject failure on second move. First verified move persists and can resume.
 canRestore=true;p=planListingHold(source,journal);failRenameTo=listingHeld(ids[1]);
 r=moveVerifiedListings(p,ListingAction::HoldAll);assert(!r.complete&&!canRestore);
 assert(nandPresent(listingHeld(ids[0]))&&!nandPresent(listingLive(ids[0])));
 assert(nandPresent(listingLive(ids[1]))&&!nandPresent(listingHeld(ids[1])));
 // An unrelated empty, correctly attributed holding folder may remain;
 // unrelated nonempty folders must block preflight and be preserved.
 string unexpected=np(LISTING_HOLD,"01234567");
 assert(ISFS_CreateDir(unexpected.c_str(),0,3,3,0)==0);
 assert(planListingHold(source,journal).held==1);
 assert(ISFS_CreateDir(np(unexpected,"content").c_str(),0,3,3,0)==0);
 fails([&]{planListingHold(source,journal);});assert(nandPresent(unexpected));removeTree(unexpected);
 canRestore=true;p=planListingHold(source,journal);assert(p.held==1&&p.installed==2);
 r=moveVerifiedListings(p,ListingAction::HoldAll);assert(r.complete);
 p=planListingHold(source,journal);assert(p.held==3&&p.installed==0);
 for(int i=0;i<3;i++){assert(!nandPresent(listingLive(ids[i])));assert(readDiscTmd(np(listingHeld(ids[i]),"title.tmd"),ids[i])==mockTmd(ids[i]));}
 // Game relaunch could recreate live content. Preserve both, block all moves.
 string duplicate=listingLive(ids[0]);assert(ISFS_CreateDir(duplicate.c_str(),0,3,3,0)==0);
 fails([&]{planListingHold(source,journal);});assert(nandPresent(duplicate)&&nandPresent(listingHeld(ids[0])));removeTree(duplicate);
 // Reverse half then all, verifying the three listings, plus the excluded one.
 r=moveVerifiedListings(p,ListingAction::RestoreHalf);assert(r.complete);
 p=planListingHold(source,journal);assert(p.held==1&&p.installed==2);
 r=moveVerifiedListings(p,ListingAction::RestoreAll);assert(r.complete);
 p=planListingHold(source,journal);assert(p.held==0&&p.installed==3);
 for(int i=0;i<4;i++){
  assert(readDiscTmd(np(listingLive(ids[i]),"title.tmd"),ids[i])==mockTmd(ids[i]));
  assert(getfile(pathFor(np(np(titlePath(ids[i]),"data"),"save.bin").c_str()))==original[i]);
  verifyAttr(listingLive(ids[i]),{0,0,0,3,3,0});
  verifyAttr(np(listingLive(ids[i]),"title.tmd"),{0,0,0,3,3,0});
 }
 assert(getfile(pathFor(DB))=="preserve-Mii"&&getfile(nandRoot+"/sys/uid.sys")==uidBytes);
 fs::remove_all(d);
 puts("PASS listing recovery: strict journal, TMD-only and collision guard, failed rename, post-move rollback, resumable partial hold, half/full reversal, unchanged saves, Miis, UIDs, preexisting listing and attributes.");
}
