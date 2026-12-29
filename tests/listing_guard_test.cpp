#define HOST_TEST
#define LISTING_RECOVERY_APP
#include "../source/main.cpp"
#include <cassert>
#include <fstream>
int main(){
 char p[]="/tmp/sbw-guard-XXXXXX";assert(mkdtemp(p));nandRoot=p;
 string t="0001000053425731",base=titlePath(t),data=np(base,"data");
 fs::create_directories(pathFor(data.c_str()));fs::create_directories(pathFor(listingLive(t).c_str()));
 fs::create_directories(nandRoot+"/shared2");
 string f=np(data,"save.bin");std::ofstream(pathFor(f.c_str()))<<"must keep";
 assert(ISFS_CreateDir("/title/00010000/53534232",0,3,3,0)==-102);
 assert(ISFS_CreateDir("/shared2/sbwmenu/../../sys",0,3,3,0)==-102);
 assert(ISFS_CreateFile(f.c_str(),0,3,3,0)==-102);
 assert(ISFS_Delete(f.c_str())==-102);
 assert(ISFS_SetAttr(f.c_str(),0,0,0,3,3,0)==-102);
 bool denied=false;try{NFile n(f,ISFS_OPEN_WRITE);}catch(...){denied=true;}assert(denied);
 assert(ISFS_CreateDir(LISTING_HOLD,0,3,3,0)==0);
 assert(ISFS_CreateDir(listingHoldParent(t).c_str(),0,3,3,0)==0);
 assert(ISFS_Rename(data.c_str(),listingHeld(t).c_str())==-102);
 assert(ISFS_Rename(listingLive(t).c_str(),"/shared2/sbwmenu/53534232/content")==-102);
 assert(ISFS_Rename(listingLive(t).c_str(),listingHeld(t).c_str())==0);
 assert(ISFS_Rename(listingHeld(t).c_str(),listingLive(t).c_str())==0);
 assert(fs::exists(pathFor(f.c_str())));assert(fs::exists(pathFor(listingLive(t).c_str())));
 fs::remove_all(p);puts("PASS compiled listing-only guards: save writes, deletes, chown, unrelated directories and wrong-title moves denied; allowed reversible metadata pair works.");
}
