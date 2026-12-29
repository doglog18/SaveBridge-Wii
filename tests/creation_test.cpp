#define HOST_TEST
#include "../source/main.cpp"
#include <cassert>
#include <fstream>
#include <iterator>
static void putfile(const string& p,const string& s){std::ofstream f(p,std::ios::binary);f.write(s.data(),s.size());}
static string getfile(const string& p){std::ifstream f(p,std::ios::binary);return {std::istreambuf_iterator<char>(f),{}};}
static string record(const string& id,u32 uid){
 string r;for(int i=0;i<16;i+=2)r.push_back(static_cast<char>(strtol(id.substr(i,2).c_str(),nullptr,16)));
 for(int i=3;i>=0;i--)r.push_back((uid>>(i*8))&255);return r;
}
template<class F> static void fails(F f){bool bad=false;try{f();}catch(const std::exception& e){printf("Expected rejection: %s\n",e.what());bad=true;}assert(bad);}
int main(int argc,char** argv){
 assert(argc>=2);char folder[]="/tmp/sbw-create-XXXXXX";assert(mkdtemp(folder));string d=folder;
 nandRoot=d+"/nand";root=d+"/fat";fs::create_directories(nandRoot+"/sys");fs::create_directories(nandRoot+"/title/00010000");fs::create_directories(root+"/archives");
 canRestore=true;stagePassed=true;
 int idx=0;for(int arg=1;arg<argc;arg++){
  string name=fs::path(argv[arg]).filename().string(),arc=root+"/archives/"+name;
  fs::copy_file(argv[arg],arc);string t=readArchive(arc),base=titlePath(t),data=base+"/data";
  u32 srcUid=0x1010+idx,dstUid=0x1050+idx;u16 group=0x3031;
  string menu=record("0000000100000002",0x1000);
  string src=menu+record(t,srcUid),dst=menu+record(t,dstUid);
  putfile(nandRoot+"/sys/uid.sys",src);
  // Reconstitute a mock source using the actual provided files, with known
  // simulated source owner/group. No physical-console UID/group is assumed.
  assert(ISFS_CreateDir(base.c_str(),0,3,3,3)==0);assert(ISFS_SetAttr(base.c_str(),0,0,0,3,3,3)==0);
  assert(ISFS_CreateDir(data.c_str(),0,3,3,3)==0);Attr a{srcUid,group,0,3,1,0};setAttr(data,a);
  assert(readArchive(arc,data,&a)==t);
  if(idx==0){
   auto result=captureSnapshotMeta(root+"/archives");
   assert(result.complete&&result.summary.find("Metadata ready: 1")!=string::npos);
   string report=saveScanReport(result,"ownership.txt");
   assert(report=="Report: "+root+"/reports/0001/ownership.txt");
   assert(getfile(root+"/reports/0001/ownership.txt").find("OWNERSHIP SCAN COMPLETE")!=string::npos);
  }else captureSaveMeta(arc,loadUidTable());
  assert(exists(arc+".meta"));captureSaveMeta(arc,loadUidTable());
  removeTree(base);
  // No registered UID: no NAND title directories created.
  putfile(nandRoot+"/sys/uid.sys",menu);
  auto u=loadUidTable();assert(planSave(arc,&u).state==SaveState::NeedsUID);
  fails([&]{createMissingSave(arc);});assert(!fs::exists(pathFor(base.c_str())));
  assert(getfile(nandRoot+"/sys/uid.sys")==menu);
  // Missing UID registry / corrupt registry also blocks creation.
  putfile(nandRoot+"/sys/uid.sys",menu+record(t,0x1000));
  fails([&]{loadUidTable();});fails([&]{createMissingSave(arc);});
  // Metadata is required to create a previously missing data directory.
  putfile(nandRoot+"/sys/uid.sys",dst);u=loadUidTable();
  fs::rename(arc+".meta",arc+".hold");assert(planSave(arc,&u).state==SaveState::NeedsMeta);
  fails([&]{createMissingSave(arc);});fs::rename(arc+".hold",arc+".meta");
  // Verify actual sample archives can be created with a different UID.
  assert(planSave(arc,&u).state==SaveState::MissingTitle);
  if(idx==0){
   auto result=preflightSnapshot(root+"/archives");
   assert(result.complete&&result.summary.find("Game archives checked: 1/1")!=string::npos);
   assert(result.summary.find("Can create/restore empty: 1")!=string::npos);
   assert(result.summary.find("Need source metadata: 0")!=string::npos);
   assert(saveScanReport(result,"preflight.txt")=="Report: "+root+"/reports/0002/preflight.txt");
   assert(getfile(root+"/reports/0002/preflight.txt").find("PREFLIGHT COMPLETE")!=string::npos);
   assert(getfile(root+"/reports/0002/preflight.txt").find("Missing disc title - can create")!=string::npos);
   assert(getfile(nandRoot+"/sys/uid.sys")==dst);
  }
  failRenameTo=data;fails([&]{createMissingSave(arc);});
  assert(!fs::exists(pathFor(base.c_str())));assert(getfile(nandRoot+"/sys/uid.sys")==dst);
  createMissingSave(arc);Attr mapped=a;mapped.owner=dstUid;verifyAttr(data,mapped);
  auto files=ndir(data);assert(!files.empty());for(auto& n:files){auto at=attrs(data+"/"+n);assert(at.owner==dstUid&&at.group==group);}
  assert(getfile(nandRoot+"/sys/uid.sys")==dst);
  // Verify empty initialized folder can be restored without metadata.
  removeTree(data);assert(ISFS_CreateDir(data.c_str(),mapped.flags,3,3,3)==0);setAttr(data,mapped);
  assert(planSave(arc,&u).state==SaveState::Empty);restoreTitle(arc);verifyAttr(data,mapped);
  // A metadata file associated with the wrong archive is blocked.
  removeTree(data);string bad=getfile(arc+".meta");bad[20]^=1;putfile(arc+".meta",bad);
  fails([&]{createMissingSave(arc);});assert(!fs::exists(pathFor(data.c_str())));
  assert(getfile(nandRoot+"/sys/uid.sys")==dst);removeTree(base);++idx;
 }
 fs::remove_all(d);puts("PASS: actual user-provided archive fixtures; source metadata matching, UID remap, missing UID blocked, metadata missing/corrupt blocked, empty save restore, missing-title creation, move failure rollback, uid.sys unchanged.");
}
