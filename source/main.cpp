#ifndef HOST_TEST
#include <gccore.h>
#include <wiiuse/wpad.h>
#include <ogc/isfs.h>
#include <ogc/es.h>
#include <ogc/usbstorage.h>
#include <ogc/usb.h>
#include <ogc/machine/processor.h>
#include <ogc/lwp_watchdog.h>
#include <sdcard/wiisd_io.h>
#include <fat.h>
#else
#include "../tests/mock_isfs.h"
#endif
#include <unistd.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <ctime>
#include <dirent.h>
#include <malloc.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <strings.h>
#include <cstdint>
#include <cerrno>
#include <algorithm>
#include <array>
#ifdef HOST_TEST
#include <chrono>
#endif
#include <string>
#include <vector>
#include <set>
#include <map>
#include <memory>
#include <stdexcept>
#include "storage_scan.h"
#include "game_names.h"
#ifndef HOST_TEST
#include "wii_gui.h"
#include "cover_art.h"
static sbwgui::WiiUI gui;
static std::string guiNotes,guiTitle;
#endif
#ifndef HOST_TEST
extern "C" {
#include "libpatcher.h"
bool is_dolphin();
}
#endif
#ifdef LISTING_RECOVERY_APP
static bool recoveryLowId(const std::string& s){
 return s.size()==8&&s.find_first_not_of("0123456789abcdef")==std::string::npos;
}
static int listingOnlyCreateDir(const char* path,u8 a,u8 op,u8 gp,u8 xp){
 const std::string p=path,base="/shared2/sbwmenu",prefix=base+"/";
 if(p!=base&&(p.rfind(prefix,0)!=0||!recoveryLowId(p.substr(prefix.size()))))return -102;
 return ISFS_CreateDir(path,a,op,gp,xp);
}
static int listingOnlyRename(const char* from,const char* to){
 const std::string a=from,b=to,live="/title/00010000/",held="/shared2/sbwmenu/",suffix="/content";
 auto allowed=[&](const std::string& x,const std::string& y){
  if(x.rfind(live,0)!=0||x.size()!=live.size()+8+suffix.size())return false;
  auto id=x.substr(live.size(),8);
  return recoveryLowId(id)&&x==live+id+suffix&&y==held+id+suffix;
 };
 if(!allowed(a,b)&&!allowed(b,a))return -102;
 return ISFS_Rename(from,to);
}
#define ISFS_CreateDir(...) listingOnlyCreateDir(__VA_ARGS__)
#define ISFS_Rename(...) listingOnlyRename(__VA_ARGS__)
#define ISFS_CreateFile(...) (-102)
#define ISFS_SetAttr(...) (-102)
#define ISFS_Delete(...) (-102)
#define ISFS_Write(...) (-102)
#endif
#ifdef NAND_INSPECTOR
// Deny persistent NAND mutations even if a future menu accidentally calls a
// restore helper. The app can patch IOS read access in volatile memory only.
#define ISFS_CreateFile(...) (-102)
#define ISFS_CreateDir(...) (-102)
#define ISFS_SetAttr(...) (-102)
#define ISFS_Delete(...) (-102)
#define ISFS_Rename(...) (-102)
#define ISFS_Write(...) (-102)
#endif
using std::string; using std::vector;
static constexpr size_t DB_SIZE=0xbe6c0, DB_CORE=0x1f1e0, DB_CRC=DB_CORE-2, CHUNK=32768;
static constexpr const char* DB="/shared2/menu/FaceLib/RFL_DB.dat";
// Real IOS permits moves, not changes to the last path component.
static constexpr const char* DBTMPDIR="/shared2/menu/FaceLib/sbwnew";
static constexpr const char* DBOLDDIR="/shared2/menu/FaceLib/sbwold";
static constexpr const char* DBTESTDIR="/shared2/menu/FaceLib/sbwtst";
static constexpr const char* DBTMP="/shared2/menu/FaceLib/sbwnew/RFL_DB.dat";
static constexpr const char* DBOLD="/shared2/menu/FaceLib/sbwold/RFL_DB.dat";
static constexpr const char* DBTEST="/shared2/menu/FaceLib/sbwtst/RFL_DB.dat";
static unsigned char io[CHUNK] __attribute__((aligned(32)));
static string root;
static bool canRestore=false;
static bool stagePassed=false;
static volatile bool quit=false;
static void die(const string& s){throw std::runtime_error(s);}
static void ck(int r,const string& s){if(r<0)die(s+" (IOS "+std::to_string(r)+")");}
static void resetcb(u32,void*){quit=true;}
static string errText(int e){return " (errno "+std::to_string(e)+": "+strerror(e)+")";}
static bool exists(const string& p){
 struct stat st{};
 if(!stat(p.c_str(),&st))return true;
 int e=errno;
 if(e==ENOENT||e==ENOTDIR)return false;
 // A failed disk read is NOT proof a file is absent. Do not overwrite.
 die("Cannot inspect "+p+errText(e));return false;
}
static void mk(const string& p){
 struct stat st{};
 if(!stat(p.c_str(),&st)){
  if(!S_ISDIR(st.st_mode))die("Existing path is not a folder: "+p);
  return; // Never call mkdir on an already existing directory.
 }
 int e=errno;
 if(e!=ENOENT)die("Cannot check existing folder "+p+errText(e));
 if(mkdir(p.c_str(),0777)){
  e=errno;
  if(e!=EEXIST)die("Cannot create "+p+errText(e));
 }
 if(stat(p.c_str(),&st))die("Folder verification failed: "+p+errText(errno));
 if(!S_ISDIR(st.st_mode))die("Path is not a folder: "+p);
}
static string join(const string& a,const string& b){return a+"/"+b;}
static string np(const string& a,const string& b){string p=join(a,b);if(p.size()>=ISFS_MAXPATH)die("NAND path too long ("+std::to_string(p.size())+" bytes): "+p);return p;}
static bool validName(const string& n){return !n.empty()&&n.size()<=12&&n!="."&&n!=".."&&n.find('/')==string::npos&&n.find('\\')==string::npos&&n.find('\0')==string::npos;}
static bool hex8(const string& s){return s.size()==8&&s.find_first_not_of("0123456789abcdef")==string::npos;}
struct FatFile{
 FILE* f;
 FatFile(const string& p,const char* mode):f(fopen(p.c_str(),mode)){if(!f)die("Cannot open "+p+errText(errno));}
 ~FatFile(){if(f)fclose(f);}
 void close(){if(f){FILE* old=f;f=nullptr;if(fclose(old))die("SD/USB close failed"+errText(errno));}}
 void read(void* b,size_t n){if(n&&fread(b,1,n,f)!=n)die("Incomplete archive/file");}
 void write(const void* b,size_t n){if(n&&fwrite(b,1,n,f)!=n)die("SD/USB write failed"+errText(errno));}
};
struct NFile{
 s32 fd;
 NFile(const string& p,u8 mode):fd(
#if defined(NAND_INSPECTOR) || defined(LISTING_RECOVERY_APP)
 mode==ISFS_OPEN_READ?ISFS_Open(p.c_str(),mode):-102
#else
 ISFS_Open(p.c_str(),mode)
#endif
 ){ck(fd,"Open "+p);}
 ~NFile(){if(fd>=0)ISFS_Close(fd);}
 void close(){if(fd>=0){int old=fd;fd=-1;ck(ISFS_Close(old),"NAND close");}}
 u32 size(){fstats st __attribute__((aligned(32)))={};ck(ISFS_GetFileStats(fd,&st),"NAND stat");return st.file_length;}
 void read(void* b,u32 n){int r=ISFS_Read(fd,b,n);if(r!=(int)n)die("NAND short read: "+std::to_string(r));}
 void write(const void* b,u32 n){int r=ISFS_Write(fd,b,n);if(r!=(int)n)die("NAND short write: "+std::to_string(r));}
};
struct Attr{u32 owner;u16 group;u8 flags,op,gp,xp;};
static int getAttr(const string& p,Attr& a){return ISFS_GetAttr(p.c_str(),&a.owner,&a.group,&a.flags,&a.op,&a.gp,&a.xp);}
static Attr attrs(const string& p){Attr a{};ck(getAttr(p,a),"Read attributes "+p);return a;}
static void verifyAttr(const string& p,const Attr& a){Attr b=attrs(p);if(a.owner!=b.owner||a.group!=b.group||a.flags!=b.flags||a.op!=b.op||a.gp!=b.gp||a.xp!=b.xp)die("NAND attribute verification failed: "+p);}
static void setAttr(const string& p,const Attr& a){
 Attr b=attrs(p);
 int rc=ISFS_SetAttr(p.c_str(),a.owner,a.group,a.flags,a.op,a.gp,a.xp);
 if(rc<0){
  printf("Attribute change failed: %s\n",p.c_str());
  printf("Current owner/group: %08x/%04x, permissions %u/%u/%u\n",b.owner,b.group,b.op,b.gp,b.xp);
  printf("Required owner/group: %08x/%04x, permissions %u/%u/%u\n",a.owner,a.group,a.op,a.gp,a.xp);
 }
 ck(rc,"Set attributes "+p);verifyAttr(p,a);
}
static void mustAbsent(const string& p){Attr a{};int r=getAttr(p,a);if(r!=-106)die("Expected absent NAND path: "+p+" (IOS "+std::to_string(r)+"). Stop and inspect recovery files.");}
static vector<string> ndir(const string& p){
 u32 n=0;ck(ISFS_ReadDir(p.c_str(),nullptr,&n),"List "+p);if(n>8192)die("Too many NAND entries");
 if(!n)return {};
 size_t bytes=(n*ISFS_MAXPATH+31)&~size_t(31); char* b=(char*)memalign(32,bytes);if(!b)die("Out of memory");
 std::unique_ptr<char,decltype(&free)> guard(b,&free);memset(b,0,bytes);
 u32 count=n;ck(ISFS_ReadDir(p.c_str(),b,&count),"Read directory "+p);if(count>n)die("Directory changed");
 vector<string> v;size_t off=0;for(u32 i=0;i<count;i++){if(off>=bytes)die("Bad directory");size_t l=strnlen(b+off,13);if(l==13||off+l>=bytes)die("Bad directory name");string s(b+off,l);if(!validName(s))die("Invalid NAND name");v.push_back(s);off+=l+1;}std::sort(v.begin(),v.end());return v;
}
static bool isDir(const string& p){u32 n=0;int r=ISFS_ReadDir(p.c_str(),nullptr,&n);if(r>=0)return true;NFile f(p,ISFS_OPEN_READ);return false;}
static void removeTree(const string& p){if(isDir(p))for(auto& n:ndir(p))removeTree(np(p,n));ck(ISFS_Delete(p.c_str()),"Remove recovery path "+p);}
static void ensureWritable(){if(!canRestore)die("NAND write access locked. Check startup IOS patch status; launch from HBC on IOS58 with AHBPROT.");}
static void ensureStagePassed(){ensureWritable();if(!stagePassed)die("Run NAND staging test on this Wii first.");}
static void lockRestores(){canRestore=false;stagePassed=false;}
// Containers live on persistent NAND, not /tmp (which IOS clears at reboot).
// Create only after checking absence; never reuse interrupted recovery paths.
static void createContainer(const string& p,const Attr& owner,bool& created){
 mustAbsent(p);ck(ISFS_CreateDir(p.c_str(),0,3,3,3),"Create staging container "+p);
 created=true;Attr a{owner.owner,owner.group,0,3,3,3};setAttr(p,a);
}
static void clearContainer(const string& p,bool& created){
 if(created){removeTree(p);created=false;}mustAbsent(p);
}
static void clearPair(const string& a,bool& madeA,const string& b,bool& madeB){
 try{clearContainer(a,madeA);clearContainer(b,madeB);}catch(...){lockRestores();die("Staging/rollback cleanup not verified. Keep the backup; stop restoring.");}
}
static void checkMiiPaths(){
 // Also block if any earlier-version recovery file was left behind.
 for(auto p:{DBTMPDIR,DBOLDDIR,DBTESTDIR,
  "/shared2/menu/FaceLib/SBWNEW.dat","/shared2/menu/FaceLib/SBWOLD.dat",
  "/shared2/menu/FaceLib/SBWTST.dat"})mustAbsent(p);
}
// Same CRC polynomials and initial/final values, one table lookup per byte.
static constexpr std::array<u32,256> makeCrc32Table(){
 std::array<u32,256> table{};
 for(u32 b=0;b<256;++b){u32 c=b;for(int i=0;i<8;++i)c=(c>>1)^(0xedb88320U&-(c&1));table[b]=c;}
 return table;
}
static constexpr std::array<u16,256> makeCrc16Table(){
 std::array<u16,256> table{};
 for(unsigned b=0;b<256;++b){u16 c=b<<8;for(int i=0;i<8;++i)c=(c<<1)^((c&0x8000)?0x1021:0);table[b]=c;}
 return table;
}
static constexpr auto CRC32_TABLE=makeCrc32Table();
static constexpr auto CRC16_TABLE=makeCrc16Table();
static uint32_t crc32(uint32_t c,const void* p,size_t n){
 auto b=(const unsigned char*)p;while(n--)c=(c>>8)^CRC32_TABLE[(c^*b++)&255];return c;
}
static uint16_t crc16(uint16_t c,const void* p,size_t n){
 auto b=(const unsigned char*)p;while(n--)c=(c<<8)^CRC16_TABLE[(c>>8)^*b++];return c;
}
static string logPath;
static bool externalIoFault=false;
static void logLine(const string& line){
 if(logPath.empty()||externalIoFault)return;
 try{FatFile f(logPath,"ab");string s=line+"\n";f.write(s.data(),s.size());f.close();}
 catch(const std::exception& e){printf("Log write failed: %s\n",e.what());}
}
static void progress(const string& label){
 printf("%s\n",label.c_str());fflush(stdout);
#ifndef HOST_TEST
 // Keep the latest human-readable messages for information/error pages.
 // Do not redraw on low-level CRC, attribute or filesystem messages.
 if(gui.active()&&guiNotes.size()<24000){guiNotes+=label;guiNotes+="\n";}
#endif
}
static void uiStage(const string& label){
#ifndef HOST_TEST
 gui.stage(label);
#else
 (void)label;
#endif
}
static void uiCounts(unsigned success,unsigned failed,unsigned skipped){
#ifndef HOST_TEST
 gui.counts(success,failed,skipped);
#else
 (void)success;(void)failed;(void)skipped;
#endif
}
#ifndef HOST_TEST
static u64 usbProbeDeadline=0;
static bool usbProbeTrace=false;
static bool usbWritesAllowed=false;
struct UsbProbeWindow{
 explicit UsbProbeWindow(bool usb){
  if(usb){usbProbeDeadline=gettime()+secs_to_ticks(120);usbProbeTrace=true;}
 }
 ~UsbProbeWindow(){usbProbeDeadline=0;usbProbeTrace=false;}
};
#endif
static void storageProbe(const string& device){
#ifndef HOST_TEST
 UsbProbeWindow window(device.rfind("usb",0)==0);
#endif
 progress("TEST 1/5: find an unused test filename");
 string p=join(root,"storage_test.txt");
 // Never overwrite an existing test, so every run proves a new write.
 for(unsigned i=1;exists(p);i++){if(i>9999)die("Too many storage test files");p=join(root,"storage_test_"+std::to_string(i)+".txt");}
 string msg="SaveBridge Wii v0.4.7 storage check\nDevice: "+device+"\nDirectory: "+root+"\n";
 progress("TEST 2/5: open "+p+" for creation");
 {FatFile f(p,"wb");progress("TEST 3/5: write test bytes");f.write(msg.data(),msg.size());progress("TEST 3/5: close/flush test file");f.close();}
 progress("TEST 4/5: reopen and verify bytes");
 {FatFile f(p,"rb");vector<char> b(msg.size());f.read(b.data(),b.size());if(memcmp(b.data(),msg.data(),b.size())||fgetc(f.f)!=EOF||ferror(f.f))die("Storage test readback mismatch");}
 progress("TEST 5/5: verify directory listing");
 DIR* d=opendir(root.c_str());if(!d)die("Cannot list "+root+errText(errno));
 string base=p.substr(p.rfind('/')+1);bool found=false;while(auto* e=readdir(d))if(!strcasecmp(e->d_name,base.c_str())){found=true;break;}closedir(d);if(!found)die("Storage test file missing from directory listing");
 printf("Storage write/read/list: PASS\n%s\n",p.c_str());
 logLine("Storage write/read/list PASS: "+p);
}
// A slot number belongs to the whole directory, including legacy snapshots.
enum class BackupKind { Game, Mii, Full };
static string slotNumber(const string& name,const string& group){
 if(name.size()<4)return {};
 auto digits=name.substr(name.size()-4);
 if(digits.find_first_not_of("0123456789")!=string::npos)return {};
 auto tag=name.substr(0,name.size()-4);
 if(tag.empty())return digits;
 if(group=="rollback"&&!strcasecmp(tag.c_str(),"Rollback_"))return digits;
 if(group=="backups")for(auto prefix:{"Game_Backup_","Mii_Backup_","Full_Backup_"})
  if(!strcasecmp(tag.c_str(),prefix))return digits;
 return {};
}
static constexpr const char* PENDING="backup.pending";
static string snapshot(const string& prefix,BackupKind kind=BackupKind::Game){
 string base=join(root,prefix);mk(base);
 string tag;
 if(prefix=="rollback")tag="Rollback_";
 if(prefix=="backups")tag=kind==BackupKind::Mii?"Mii_Backup_":kind==BackupKind::Full?"Full_Backup_":"Game_Backup_";
 // Scan once per allocation, so newly imported folders also reserve their numbers.
 vector<bool> used(10000);
 DIR* d=opendir(base.c_str());if(!d)die("Cannot list "+base);
 for(;;){
  errno=0;auto e=readdir(d);
  if(!e){int error=errno;closedir(d);if(error)die("Cannot enumerate "+base);break;}
  auto n=slotNumber(e->d_name,prefix);
  if(!n.empty())used[std::atoi(n.c_str())]=true;
 }
 for(unsigned slot=1;slot<=9999;slot++){
  if(used[slot])continue;
  char b[16];snprintf(b,sizeof b,"%04u",slot);string p=join(base,tag+b);
  if(mkdir(p.c_str(),0777)==0){
   struct stat st{};if(stat(p.c_str(),&st)||!S_ISDIR(st.st_mode))die("New snapshot verification failed: "+p);
   if(prefix=="backups"){FatFile marker(join(p,PENDING),"wb");marker.write("SBH1",4);marker.close();}
   if(!tag.empty()){
    auto now=std::time(nullptr);
    if(now>0){
     string value=std::to_string(static_cast<long long>(now));
     FatFile stamp(join(p,"created.txt"),"wb");stamp.write(value.data(),value.size());stamp.close();
    }
   }
   return p;
  }
  if(errno!=EEXIST)die("Cannot create "+p+errText(errno));
 }
 die("No free backup slots");return "";
}
static void copyNandToFat(const string& src,const string& dst){
 NFile a(src,ISFS_OPEN_READ);u32 rem=a.size(),originalSize=rem;FatFile b(dst+".part","wb");uint32_t c=~0u;
 while(rem){u32 n=std::min<u32>(rem,CHUNK);a.read(io,n);b.write(io,n);c=crc32(c,io,n);rem-=n;}a.close();b.close();
 FatFile check(dst+".part","rb");uint32_t d=~0u;size_t n,verifiedSize=0;while((n=fread(io,1,CHUNK,check.f))){d=crc32(d,io,n);verifiedSize+=n;}if(ferror(check.f)||c!=d||verifiedSize!=originalSize)die("Backup verification failed");check.close();
 if(exists(dst)||rename((dst+".part").c_str(),dst.c_str()))die("Cannot finalize backup");
}
// The Wii has a checksummed 0x1F1E0-byte main section, followed by
// parade/other data outside that CRC. Do NOT include the tail in the CRC.
static string hexval(unsigned v,int width){char b[16];snprintf(b,sizeof b,"%0*x",width,v);return b;}
static string headerHex(const vector<unsigned char>& b,size_t o){if(b.size()<o+4)return "(missing)";string out;for(size_t i=o;i<o+4;i++)out+=hexval(b[i],2);return out;}
static vector<unsigned char> readDBRaw(const string& p){
 FatFile f(p,"rb");if(fseek(f.f,0,SEEK_END))die("Cannot determine file length");long sz=ftell(f.f);if(sz<0||sz>4*1024*1024)die("Mii file size is outside diagnostic range");if(fseek(f.f,0,SEEK_SET))die("Cannot rewind Mii file");vector<unsigned char>b((size_t)sz);f.read(b.data(),b.size());if(fgetc(f.f)!=EOF||ferror(f.f))die("Mii file changed during read");return b;
}
static string dbProblem(const vector<unsigned char>& b){
 if(b.size()!=DB_SIZE&&b.size()!=DB_CORE)return "Unsupported database length: "+std::to_string(b.size())+" bytes";
 if(memcmp(b.data(),"RNOD",4))return "RNOD header mismatch: "+headerHex(b,0);
 if(memcmp(b.data()+7424,"RNHD",4))return "RNHD header mismatch: "+headerHex(b,7424);
 unsigned expected=crc16(0,b.data(),DB_CRC),stored=(unsigned(b[DB_CRC])<<8)|b[DB_CRC+1];
 if(expected!=stored)return "Main CRC mismatch (stored "+hexval(stored,4)+", expected "+hexval(expected,4)+")";
 return "";
}
static string dbReport(const vector<unsigned char>& b){
 string r="Length: "+std::to_string(b.size())+" bytes (0x"+hexval(b.size(),1)+")\nRNOD at 0x0000: "+headerHex(b,0)+"\nRNHD at 0x1d00: "+headerHex(b,7424)+"\n";
 if(b.size()>=DB_CORE){
  unsigned stored=(unsigned(b[DB_CRC])<<8)|b[DB_CRC+1];
  r+="Stored CRC16 at 0x1f1de: "+hexval(stored,4)+"\nComputed main CRC16: "+hexval(crc16(0,b.data(),DB_CRC),4)+"\n";
  r+="Full-file CRC16 (diagnostic only): "+hexval(crc16(0,b.data(),b.size()),4)+"\n";
 }
 r+="Full-file CRC32: "+hexval(~crc32(~0u,b.data(),b.size()),8)+"\n";
 auto issue=dbProblem(b);r+="Format validation: "+(issue.empty()?string("PASS"):issue)+"\n";
 return r;
}
static vector<unsigned char> loadDB(const string& p){
 auto b=readDBRaw(p);auto issue=dbProblem(b);if(!issue.empty())die(issue);return b;
}
static string nameOf(const unsigned char* r){string s;for(int j=2;j<22;j+=2){unsigned int x=(r[j]<<8)|r[j+1];if(!x)break;s+=x>=32&&x<=126?(char)x:'?';}return s;}
static vector<unsigned char> loadNandDB(){NFile f(DB,ISFS_OPEN_READ);u32 size=f.size();if(size>4*1024*1024)die("Unexpected installed Mii database length");vector<unsigned char> b(size);for(size_t off=0;off<b.size();){u32 n=std::min<size_t>(CHUNK,b.size()-off);f.read(io,n);memcpy(b.data()+off,io,n);off+=n;}return b;}
static int countMiis(const vector<unsigned char>& b){int n=0;for(int i=0;i<100;i++)if(!nameOf(&b[4+i*74]).empty())n++;return n;}
#include "mii_merge.h"
#include "selected_miis.h"
#include "mii_preview.h"
static MiiRestorePlan previewMii(const string& p,MiiMode mode){auto src=loadDB(p),live=loadNandDB();return makeMiiPlan(src,live,mode);}
static void verifyNandDB(const string& p,const vector<unsigned char>& b){
 NFile a(p,ISFS_OPEN_READ);if(a.size()!=b.size())die("NAND Mii database size mismatch");for(size_t off=0;off<b.size();){u32 n=std::min<size_t>(CHUNK,b.size()-off);a.read(io,n);if(memcmp(io,b.data()+off,n))die("Mii readback mismatch");off+=n;}
}
static void writeNandDB(const string& p,const vector<unsigned char>& b,const Attr& a){
 ck(ISFS_CreateFile(p.c_str(),a.flags,3,3,3),"Create Mii staging file");
 // IOS refuses owner/group changes on populated files (IOS -115).
 // Assign the destination attributes while this new file is still empty.
 printf("Assigning owner/group to empty Mii staging file...\n");fflush(stdout);
 setAttr(p,a);
 printf("Ownership verified; writing temporary Mii database...\n");fflush(stdout);
 {NFile f(p,ISFS_OPEN_WRITE);for(size_t off=0;off<b.size();){u32 n=std::min<size_t>(CHUNK,b.size()-off);memcpy(io,b.data()+off,n);f.write(io,n);off+=n;}f.close();}
 verifyNandDB(p,b);verifyAttr(p,a);
}
static void renameN(const string& a,const string& b){ck(ISFS_Rename(a.c_str(),b.c_str()),"Rename "+a+" -> "+b);}
// The raw copy is always preserved even when the format is unrecognized.
// This is a read-only backup, not a declaration that the database is restorable.
static bool backupMii(const string& p){
 copyNandToFat(DB,p);
 printf("Raw backup saved; copy verified:\n%s\n",p.c_str());logLine("Raw Mii backup saved: "+p);
 try{
  auto b=readDBRaw(p);auto report=dbReport(b);
  printf("%s",report.c_str());logLine(report);
  try{FatFile f(p+".validation.txt","wb");f.write(report.data(),report.size());f.close();}
  catch(const std::exception& e){printf("Warning: could not save diagnostics: %s\n",e.what());}
  auto issue=dbProblem(b);if(!issue.empty()){printf("WARNING: raw backup retained. Do not restore yet.\n");return false;}
  printf("Main database CRC valid; %d named Miis.\n",countMiis(b));return true;
 }catch(const std::exception& e){printf("WARNING: raw backup retained; diagnostic error: %s\n",e.what());return false;}
}
// Test only reserved temporary paths, on the destination Wii. Never swap
// the active database during this probe.
static void probeNand(){
 ensureWritable();stagePassed=false;checkMiiPaths();
 auto original=loadNandDB();auto issue=dbProblem(original);if(!issue.empty())die("Installed database invalid: "+issue);
 Attr at=attrs(DB);printf("Mii file owner: 0x%x; group: 0x%x\n",at.owner,at.group);
 string recovery=join(snapshot("rollback"),"RFL_DB.dat");if(!backupMii(recovery))die("Cannot validate destination backup; NAND untouched");
 verifyNandDB(DB,loadDB(recovery));
 bool madeNew=false,madeTest=false;
 try{
  createContainer(DBTMPDIR,at,madeNew);createContainer(DBTESTDIR,at,madeTest);
  writeNandDB(DBTMP,original,at);
  printf("Moving verified temporary RFL_DB.dat between folders...\n");fflush(stdout);
  renameN(DBTMP,DBTEST);mustAbsent(DBTMP);
  verifyNandDB(DBTEST,original);verifyAttr(DBTEST,at);
  renameN(DBTEST,DBTMP);mustAbsent(DBTEST);
  verifyNandDB(DBTMP,original);verifyAttr(DBTMP,at);
  clearPair(DBTMPDIR,madeNew,DBTESTDIR,madeTest);
  checkMiiPaths();verifyNandDB(DB,original);verifyAttr(DB,at);
 }catch(...){
  bool cleanupOk=true;
  try{clearPair(DBTMPDIR,madeNew,DBTESTDIR,madeTest);checkMiiPaths();}catch(...){cleanupOk=false;}
  try{verifyNandDB(DB,original);verifyAttr(DB,at);}catch(...){lockRestores();die("URGENT: active database verification failed. Keep backup; stop restoring.");}
  printf("Active Mii database unchanged.\n");
  if(!cleanupOk){lockRestores();die("Staging cleanup not verified. Keep rollback backup; stop restoring.");}
  printf("Temporary paths cleared. Restore still locked.\n");
  throw;
 }
 stagePassed=true;
 printf("NAND staging test PASSED. Active Mii database unchanged.\n");logLine("NAND staging test PASS; installed database unchanged; backup "+recovery);
}
static void prepareRestore(){
 ensureWritable();if(externalIoFault)die("Storage I/O fault; restart after checking device");
 // Never restore alongside a previous reversible diagnostic hold.
 for(string hold:{"/shared2/sbwmenu","/shared2/sbwkmne"}){
  Attr a{};int rc=getAttr(hold,a);if(rc==-106)continue;ck(rc,"Inspect recovery hold");
  if(!isDir(hold))die("Unexpected recovery hold: "+hold);
  for(auto& name:ndir(hold)){
   string child=np(hold,name);
   if(hold=="/shared2/sbwkmne"||name.size()!=8||name.find_first_not_of("0123456789abcdef")!=string::npos||!isDir(child)||!ndir(child).empty())
    die("Recovery hold active. Restore held items using the recovery app before ordinary restore.");
  }
 }
 if(!stagePassed){progress("Preparing NAND restore (automatic safety check)...");probeNand();}
}
static bool restoreMii(const string& p,MiiMode mode=MiiMode::Replace,const MiiRestorePlan* approved=nullptr){
 ensureStagePassed();
 auto source=approved&&approved->selective&&mode==MiiMode::Merge&&p.substr(p.find_last_of('/')+1)==MII_SELECTION
  ?readSelection(p,approved->original.size()):loadDB(p);
 Attr a=attrs(DB);checkMiiPaths();
 if(approved&&(approved->mode!=mode||approved->source!=source))die("Source Mii database changed since confirmation");
 auto recovery=snapshot("rollback");string rollback=join(recovery,"RFL_DB.dat");
 if(!backupMii(rollback))die("Current database validation failed. Raw rollback saved; NAND untouched.");
 auto original=loadDB(rollback);
 if(approved&&approved->original!=original)die("Destination Mii database changed since confirmation; no replacement made");
 verifyNandDB(DB,original);verifyAttr(DB,a);
 auto plan=makeMiiPlan(source,original,mode,approved&&approved->selective?&approved->selected:nullptr);
 if(approved&&approved->result!=plan.result)die("Mii plan changed since confirmation");
 const auto& b=plan.result;
 logLine(miiPlanSummary(plan));if(!plan.details.empty())logLine(plan.details);
 if(original==b){printf("Database already identical; no NAND replacement needed.\n");logLine("Mii restore skipped: identical data");return false;}
 logLine("Mii restore start: "+p+"; rollback: "+rollback);
 bool madeNew=false,madeOld=false;
 try{
  createContainer(DBTMPDIR,a,madeNew);createContainer(DBOLDDIR,a,madeOld);
  writeNandDB(DBTMP,b,a);
  verifyNandDB(DB,original);verifyAttr(DB,a);
  renameN(DB,DBOLD);
 }catch(...){
  // Never remove a folder that might now contain the only NAND original.
  try{verifyNandDB(DB,original);verifyAttr(DB,a);if(madeOld)mustAbsent(DBOLD);}
  catch(...){lockRestores();die("URGENT: original move state uncertain. Preserve sbwold/RFL_DB.dat and external backup; do not launch Mii Channel.");}
  clearPair(DBTMPDIR,madeNew,DBOLDDIR,madeOld);throw;
 }
 try{
  mustAbsent(DB);verifyNandDB(DBOLD,original);verifyAttr(DBOLD,a);
 }catch(...){lockRestores();die("URGENT: original move failed verification. Preserve recovery folders; do not launch Mii Channel.");}
 int r=ISFS_Rename(DBTMP,DB);if(r<0){
  try{mustAbsent(DB);renameN(DBOLD,DB);verifyNandDB(DB,original);verifyAttr(DB,a);}
  catch(...){lockRestores();die("URGENT: rollback move failed. Do not launch Mii Channel. Keep sbwold/RFL_DB.dat and external backup.");}
  clearPair(DBTMPDIR,madeNew,DBOLDDIR,madeOld);die("Install failed; old DB restored (IOS "+std::to_string(r)+")");
 }
 try{mustAbsent(DBTMP);verifyNandDB(DB,b);verifyAttr(DB,a);}catch(...){
  try{mustAbsent(DBTMP);renameN(DB,DBTMP);renameN(DBOLD,DB);verifyNandDB(DB,original);verifyAttr(DB,a);}
  catch(...){lockRestores();die("URGENT: Mii rollback failed. Preserve recovery folders; do not open Mii Channel.");}
  clearPair(DBTMPDIR,madeNew,DBOLDDIR,madeOld);throw;
 }
 clearPair(DBTMPDIR,madeNew,DBOLDDIR,madeOld);
 logLine("Mii restore PASS; mode "+string(miiModeName(mode))+"; byte-for-byte verified; source "+p+"; rollback "+rollback);
 if(mode==MiiMode::MatchSlots)progress(miiPlanSummary(plan)+"\nBackup slots and local records verified.");
 else if(mode==MiiMode::Merge)progress(miiPlanSummary(plan)+"\nDestination slots and original Mii IDs preserved.");
 else printf("Restored %d Miis, preserving database order and IDs.\n",countMiis(b));
 return true;
}
// One portable, checksummed archive per title; paths are stored verbatim inside
// the archive (not as FAT names). Format: SBW1, 16-char title, records, end, CRC32.
struct Archive{
 FatFile f;uint32_t crc=~0u;
 Archive(const string& p,const char* m):f(p,m){}
 void put(const void* b,size_t n){f.write(b,n);crc=crc32(crc,b,n);}
 void get(void* b,size_t n){f.read(b,n);crc=crc32(crc,b,n);}
 void byte(u8 v){put(&v,1);}
 u8 byte(){u8 v;get(&v,1);return v;}
 void word(u32 v){u8 b[4]={(u8)(v>>24),(u8)(v>>16),(u8)(v>>8),(u8)v};put(b,4);}
 u32 word(){u8 b[4];get(b,4);return ((u32)b[0]<<24)|((u32)b[1]<<16)|((u32)b[2]<<8)|b[3];}
 void finishWrite(){u32 c=~crc;u8 b[4]={(u8)(c>>24),(u8)(c>>16),(u8)(c>>8),(u8)c};f.write(b,4);f.close();}
 void finishRead(){u8 b[4];f.read(b,4);u32 c=((u32)b[0]<<24)|((u32)b[1]<<16)|((u32)b[2]<<8)|b[3];if(c!=~crc||fgetc(f.f)!=EOF||ferror(f.f))die("Archive checksum/length mismatch");f.close();}
};
static bool allowedTitle(const string& t){return t.size()==16&&hex8(t.substr(0,8))&&hex8(t.substr(8))&&(t.substr(0,8)=="00010000"||t.substr(0,8)=="00010001"||t.substr(0,8)=="00010004");}
static string titlePath(const string& t){if(!allowedTitle(t))die("Unsupported title ID");return "/title/"+t.substr(0,8)+"/"+t.substr(8);}
// Stage beside the title, within its category, rather than inside the
// title itself. A real 63-byte NAND save path must also fit in staging.
// The last component remains "data" so IOS same-basename moves still work.
static string gameStageDir(const string& t,bool old){
 string base=titlePath(t);
 return np(base.substr(0,base.rfind('/')),old?"sbwold":"sbwnew");
}
static void checkSharedGameStages(){
 for(const char* cat:{"00010000","00010001","00010004"}){
  string base=string("/title/")+cat;
  mustAbsent(np(base,"sbwnew"));mustAbsent(np(base,"sbwold"));
 }
}
static void checkGameStagePaths(const string& t){
 string base=titlePath(t);
 // Both old and new locations must be absent. Never reuse recovery data.
 mustAbsent(np(base,"sbwnew"));mustAbsent(np(base,"sbwold"));mustAbsent(np(base,"sbwtmd"));
 checkSharedGameStages();
}
// An optional offline titles.txt can extend the built-in list without
// rebuilding the app. It is never required, downloaded, or used for restore.
[[maybe_unused]] static void loadOptionalTitleDatabase(){
 sbwnames::extraTitles.clear();
 try{
  string file=join(root,"titles.txt");if(!exists(file))return;
  FatFile f(file,"rb");if(fseek(f.f,0,SEEK_END))return;
  long n=ftell(f.f);if(n<=0||n>4*1024*1024||fseek(f.f,0,SEEK_SET))return;
  char line[256];
  while(!externalIoFault&&!quit&&fgets(line,sizeof line,f.f)){
   size_t len=strlen(line);
   if(len&&line[len-1]!='\n'&&!feof(f.f)){
    // Discard overlong lines, including any suffix that looks like an ID.
    int ch;while((ch=fgetc(f.f))!=EOF&&ch!='\n'){}continue;
   }
   sbwnames::addTitleLine(line);
  }
  if(ferror(f.f)||externalIoFault)sbwnames::extraTitles.clear();
 }catch(const std::exception&){sbwnames::extraTitles.clear();}
}
// Names are presentation-only: never use them for paths, ownership, or restore
// identity. A missing/unreadable banner does not make a valid save ineligible.
[[maybe_unused]] static string titleLabel(const string& t){return sbwnames::fullLabel(t);}
static string liveBannerName(const string& t){
 try{
  if(!allowedTitle(t))return {};
  NFile f(np(np(titlePath(t),"data"),"banner.bin"),ISFS_OPEN_READ);
  if(f.size()<0x60)return {};
  unsigned char name[0x60] __attribute__((aligned(32)));
  f.read(name,sizeof name);return sbwnames::bannerName(name,sizeof name);
 }catch(const std::exception&){return {};}
}
static string liveLabel(const string& t){return sbwnames::fullLabel(t,liveBannerName(t));}
struct SaveEvidence{string file,title;u32 crc=0;Attr data{};bool uniform=true;};
template<class Writer> static void putEntry(Writer& a,const string& base,const string& rel,int depth,const Attr* uniform=nullptr,SaveEvidence* evidence=nullptr){
 if(depth>12)die("NAND tree too deep");
 string p=rel.empty()?base:np(base,rel);bool dir=isDir(p);Attr at=attrs(p);
 if(uniform&&(at.owner!=uniform->owner||at.group!=uniform->group))die("Nonuniform source ownership: "+p);
 if(evidence){if(rel.empty())evidence->data=at;else if(at.owner!=evidence->data.owner||at.group!=evidence->data.group)evidence->uniform=false;}
 if(!rel.empty()){a.byte(dir?1:2);a.byte(rel.size());a.put(rel.data(),rel.size());a.byte(at.flags);a.byte(at.op);a.byte(at.gp);a.byte(at.xp);
 if(!dir){NFile f(p,ISFS_OPEN_READ);u32 rem=f.size();a.word(rem);while(rem){u32 n=std::min<u32>(rem,CHUNK);f.read(io,n);a.put(io,n);rem-=n;}return;}}
 if(!dir)die("Missing data directory");
 for(const auto& n:ndir(p))putEntry(a,base,rel.empty()?n:join(rel,n),depth+1,uniform,evidence);
}
static void validateRel(const string& r){if(r.empty()||r.size()>47)die("Invalid archive path");size_t off=0;while(off<r.size()){auto end=r.find('/',off);auto part=r.substr(off,end==string::npos?string::npos:end-off);if(!validName(part))die("Unsafe archive path");if(end==string::npos)return;off=end+1;}die("Invalid trailing slash");}
#include "capacity.h"
struct Entry{string rel;bool dir;Attr a;};
#include "player_links.h"
static string readArchive(const string& file,const string& stage="",const Attr* dest=nullptr,u32* digest=nullptr,Payload* usage=nullptr,PlayerLinks* sports=nullptr){
 Archive a(file,"rb");char hdr[4],title[17]={};a.get(hdr,4);a.get(title,16);string t(title,16);if(memcmp(hdr,"SBW1",4)||!allowedTitle(t))die("Invalid save archive header");
 const string live=np(titlePath(t),"data");
 std::set<string> seen,dirs;dirs.insert("");vector<Entry> directoryAttrs;u32 entries=0;uint64_t total=0;
 while(true){u8 kind=a.byte();if(kind==0)break;if(kind!=1&&kind!=2)die("Invalid archive record");u8 len=a.byte();if(!len||len>47)die("Invalid archive pathname length");char raw[48];a.get(raw,len);string rel(raw,len);validateRel(rel);np(live,rel);if(!seen.insert(rel).second||++entries>8192)die("Duplicate/excessive archive entries");size_t slash=rel.rfind('/');string parent=slash==string::npos?"":rel.substr(0,slash);if(!dirs.count(parent))die("Archive parent missing");
 Attr at{};if(dest){at.owner=dest->owner;at.group=dest->group;}at.flags=a.byte();at.op=a.byte();at.gp=a.byte();at.xp=a.byte();if(at.op>3||at.gp>3||at.xp>3)die("Invalid archive permissions");
 string p=stage.empty()?"":np(stage,rel);
 if(kind==1){if(usage)usage->entries++;dirs.insert(rel);if(dest){ck(ISFS_CreateDir(p.c_str(),at.flags,3,3,3),"Create staging directory");setAttr(p,at);directoryAttrs.push_back({rel,true,at});}continue;}
 u32 rem=a.word();if(usage)usage->file(rem);total+=rem;if(total>512ULL*1024*1024)die("Archive exceeds Wii NAND capacity");u32 fileSize=rem;uint32_t c=~0u;
 if(dest){ck(ISFS_CreateFile(p.c_str(),at.flags,3,3,3),"Create staging file");setAttr(p,at);NFile f(p,ISFS_OPEN_WRITE);while(rem){u32 n=std::min<u32>(CHUNK,rem);a.get(io,n);c=crc32(c,io,n);f.write(io,n);rem-=n;}f.close();verifyAttr(p,at);NFile v(p,ISFS_OPEN_READ);if(v.size()!=fileSize)die("Staged file length mismatch");uint32_t d=~0u;rem=fileSize;while(rem){u32 n=std::min<u32>(CHUNK,rem);v.read(io,n);d=crc32(d,io,n);rem-=n;}if(c!=d)die("Staged file verification failed");}
 else if(sports&&t==SPORTS_US&&rel=="RPSports.dat"&&rem==SPORTS_BYTES){
  *sports=readSports([&](size_t n){a.get(io,n);});
 }
 else while(rem){u32 n=std::min<u32>(CHUNK,rem);a.get(io,n);rem-=n;}
 }
 a.finishRead();if(digest)*digest=~a.crc;if(dest)for(auto i=directoryAttrs.rbegin();i!=directoryAttrs.rend();++i)verifyAttr(np(stage,i->rel),i->a);return t;
}
// Quick, bounded read-only preview: walk SBW1 record headers and seek over
// payloads. Verify the header ID against the expected ID before reading any
// title. This is NOT archive validation; the full CRC/ownership preflight
// remains mandatory before restoring, regardless of this preview.
static string archiveBannerName(const string& file,const string& t,vector<u8>* art=nullptr){
 try{
  if(!allowedTitle(t)||externalIoFault)return {};
  FatFile f(file,"rb");
  if(fseek(f.f,0,SEEK_END))return {};
  long size=ftell(f.f);
  if(size<25||size>long(513UL*1024*1024)||fseek(f.f,0,SEEK_SET))return {};
  char hdr[20];f.read(hdr,sizeof hdr);
  if(memcmp(hdr,"SBW1",4)||memcmp(hdr+4,t.data(),16))return {};
  for(unsigned i=0;i<8192;i++){
   if(quit||externalIoFault)return {};
   long pos=ftell(f.f);if(pos<0||pos>=size-4)return {};
   unsigned char kind=0,len=0;f.read(&kind,1);
   if(kind==0)return {};
   if(kind!=1&&kind!=2)return {};
   f.read(&len,1);if(!len||len>47)return {};
   char raw[48];f.read(raw,len);string rel(raw,len);validateRel(rel);np(np(titlePath(t),"data"),rel);
   unsigned char perms[4];f.read(perms,4);
   if(perms[1]>3||perms[2]>3||perms[3]>3)return {};
   if(kind==1)continue;
   unsigned char count[4];f.read(count,4);
   u32 n=(u32(count[0])<<24)|(u32(count[1])<<16)|(u32(count[2])<<8)|count[3];
   pos=ftell(f.f);if(pos<0||pos>size-5||n>u32(size-5-pos))return {};
   if(rel=="banner.bin"){
    if(art&&n>=0x72a0){vector<u8> frame(0x72a0);f.read(frame.data(),frame.size());art->swap(frame);return {};}
    if(n<0x60)return {};
    unsigned char banner[0x60];f.read(banner,sizeof banner);
    return sbwnames::bannerName(banner,sizeof banner);
   }
   if(fseek(f.f,long(n),SEEK_CUR))return {};
  }
 }catch(const std::exception&){}
 return {};
}
static string archiveLabel(const string& file,const string& t){return sbwnames::fullLabel(t,archiveBannerName(file,t));}
struct NamedGame {string id,path,name,banner;};
static void sortNamedGames(vector<NamedGame>& games){
 std::sort(games.begin(),games.end(),[](const NamedGame& a,const NamedGame& b){
  auto an=sbwnames::fold(a.name),bn=sbwnames::fold(b.name);
  return an==bn?a.id<b.id:an<bn;
 });
}
static vector<string> titles(){
 vector<string> out;
 for(string category:{"00010000","00010001","00010004"}){string p="/title/"+category;Attr at{};int r=getAttr(p,at);if(r==-106)continue;ck(r,"Check "+p);for(auto& n:ndir(p)){if(!hex8(n))continue;string d=np(np(p,n),"data");int rr=getAttr(d,at);if(rr==-106)continue;ck(rr,"Check "+d);if(!isDir(d))continue;if(!ndir(d).empty())out.push_back(category+n);}}
 return out;
}
static SaveEvidence backupTitle(const string& t,const string& where){
 string dest=join(where,t+".sbw");if(exists(dest)||exists(dest+".part"))die("Backup already exists");
 SaveEvidence proof{dest,t};
 {Archive a(dest+".part","wb");a.put("SBW1",4);a.put(t.data(),16);putEntry(a,np(titlePath(t),"data"),"",0,nullptr,&proof);a.byte(0);proof.crc=~a.crc;a.finishWrite();}
 u32 verified=0;if(readArchive(dest+".part","",nullptr,&verified)!=t||verified!=proof.crc)die("Title verification failed");
 if(rename((dest+".part").c_str(),dest.c_str()))die("Cannot finalize verified save");
 printf("Saved %s\n",titleLabel(t).c_str());logLine("Game backup saved: "+dest);
 return proof;
}
// Stream the canonical save encoding directly against the expected archive.
// Compare all bytes, including paths, permissions, data, checksum and EOF.
// A genuine mismatch is not an I/O failure. NAND/FAT read errors still throw.
struct ArchiveDifferent{};
struct CompareArchive{
 FatFile f;vector<unsigned char> buf;u32 crc=~0u;
 explicit CompareArchive(const string& file):f(file,"rb"),buf(CHUNK){}
 void same(const void* p,size_t n){
  if(n>buf.size())die("Comparison chunk too large");
  size_t got=fread(buf.data(),1,n,f.f);
  if(ferror(f.f))die("Archive comparison read failed");
  if(got!=n||memcmp(buf.data(),p,n))throw ArchiveDifferent{};
 }
 void put(const void* p,size_t n){same(p,n);crc=crc32(crc,p,n);}
 void byte(u8 b){put(&b,1);}
 void word(u32 v){u8 b[4]={u8(v>>24),u8(v>>16),u8(v>>8),u8(v)};put(b,4);}
 void finish(){
  u32 v=~crc;u8 b[4]={u8(v>>24),u8(v>>16),u8(v>>8),u8(v)};same(b,4);
  int tail=fgetc(f.f);if(ferror(f.f))die("Archive comparison read failed");if(tail!=EOF)throw ArchiveDifferent{};f.close();
 }
};
static bool nandMatchesArchive(const string& t,const string& file,const Attr* uniform=nullptr){
 try{
  CompareArchive cmp(file);cmp.put("SBW1",4);cmp.put(t.data(),16);
  putEntry(cmp,np(titlePath(t),"data"),"",0,uniform);cmp.byte(0);cmp.finish();return true;
 }catch(const ArchiveDifferent&){return false;}
}
static bool filesEqual(const string& aPath,const string& bPath){
 FatFile a(aPath,"rb"),b(bPath,"rb");vector<unsigned char> other(CHUNK);
 while(true){size_t n=fread(io,1,CHUNK,a.f),m=fread(other.data(),1,CHUNK,b.f);
  if(ferror(a.f)||ferror(b.f))die("Could not compare save archives");
  if(n!=m||memcmp(io,other.data(),n))return false;
  if(!n)return true;
 }
}
// UID registration is deliberately read-only in this release. Never copy
// source-console UIDs or change /sys/uid.sys from the restore path.
using UidTable=std::map<string,u32>;
static UidTable parseUidTable(const vector<unsigned char>& b){
 if(b.empty()||b.size()%12||b.size()>1024*1024)die("Invalid uid.sys length");
 UidTable out;std::set<u32> ids;
 for(size_t i=0;i<b.size();i+=12){
  string t;char hex[3];for(size_t j=0;j<8;j++){snprintf(hex,sizeof(hex),"%02x",b[i+j]);t+=hex;}
  u32 uid=(u32(b[i+8])<<24)|(u32(b[i+9])<<16)|(u32(b[i+10])<<8)|b[i+11];
  if(uid<0x1000||uid>0xffff||!out.emplace(t,uid).second||!ids.insert(uid).second)die("Invalid/duplicate uid.sys entry");
 }
 auto menu=out.find("0000000100000002");
 if(menu==out.end()||menu->second!=0x1000)die("Unrecognized uid.sys System Menu entry");
 return out;
}
static UidTable loadUidTable(){
 NFile f("/sys/uid.sys",ISFS_OPEN_READ);u32 size=f.size();
 if(!size||size>1024*1024||size%12)die("Invalid uid.sys size");
 vector<unsigned char> b(size);for(u32 off=0;off<size;){u32 n=std::min<u32>(CHUNK,size-off);f.read(io,n);memcpy(b.data()+off,io,n);off+=n;}
 f.close();return parseUidTable(b);
}
static u32 titleUid(const UidTable& table,const string& t){auto it=table.find(t);return it==table.end()?0:it->second;}
struct HashWriter {
 u32 crc=~0u;
 void put(const void* b,size_t n){crc=crc32(crc,b,n);}
 void byte(u8 v){put(&v,1);}
 void word(u32 v){u8 bytes[4]={(u8)(v>>24),(u8)(v>>16),(u8)(v>>8),(u8)v};put(bytes,4);}
};
struct SaveMeta{Attr data,base;};
static void writeMetaAttr(Archive& f,const Attr& a){f.word(a.owner);f.word(a.group);f.byte(a.flags);f.byte(a.op);f.byte(a.gp);f.byte(a.xp);}
static Attr readMetaAttr(Archive& f){
 Attr a{};a.owner=f.word();u32 g=f.word();if(g>65535)die("Invalid metadata group");a.group=g;a.flags=f.byte();a.op=f.byte();a.gp=f.byte();a.xp=f.byte();
 if(a.op>3||a.gp>3||a.xp>3)die("Invalid metadata permissions");
 return a;
}
static SaveMeta loadSaveMeta(const string& path,const string& title,u32 crc){
 Archive f(path,"rb");char magic[4],id[16];f.get(magic,4);f.get(id,16);
 if(memcmp(magic,"SBM1",4)||string(id,16)!=title||f.word()!=crc)die("Ownership metadata does not match archive");
 SaveMeta m{readMetaAttr(f),readMetaAttr(f)};f.finishRead();
 if(m.data.owner<0x1000||m.data.owner>0xffff||m.data.op!=3||
    (m.base.owner!=0&&m.base.owner!=m.data.owner))die("Unsupported source owner or permissions");
 return m;
}
// Run on source Wii: metadata only, bound to the existing archive CRC.
// Re-hash actual NAND save tree so mismatching/changed backups are not blessed.
static SaveEvidence captureSaveMeta(const string& file,const UidTable& uids,const SaveEvidence* fresh=nullptr){
 u32 crc=0;string t;
 if(fresh){
  if(fresh->file!=file)die("Backup evidence path mismatch");
  t=fresh->title;crc=fresh->crc;
 }else t=readArchive(file,"",nullptr,&crc);
 string base=titlePath(t),data=np(base,"data");
 u32 uid=titleUid(uids,t);if(!uid)die("Title not registered on this Wii");
 if(!isDir(base)||!isDir(data))die("Source save directory missing");
 SaveMeta m{attrs(data),attrs(base)};
 if(m.data.owner!=uid||m.data.op!=3||(m.base.owner!=0&&m.base.owner!=uid))die("Unsupported source UID or root permissions");
 if(fresh){
  if(!fresh->uniform||fresh->data.owner!=m.data.owner||fresh->data.group!=m.data.group||
     fresh->data.flags!=m.data.flags||fresh->data.op!=m.data.op||fresh->data.gp!=m.data.gp||fresh->data.xp!=m.data.xp)
   die("Source ownership differs or is nonuniform; metadata not captured");
 }else if(!nandMatchesArchive(t,file,&m.data))die("Source save differs from archive; use fresh backup");
 SaveEvidence proof{file,t,crc,m.data,true};
 string p=file+".meta";if(exists(p)){auto old=loadSaveMeta(p,t,crc);
  if(old.data.owner!=m.data.owner||old.data.group!=m.data.group||old.data.flags!=m.data.flags||old.data.op!=m.data.op||old.data.gp!=m.data.gp||old.data.xp!=m.data.xp||
     old.base.owner!=m.base.owner||old.base.group!=m.base.group||old.base.flags!=m.base.flags||old.base.op!=m.base.op||old.base.gp!=m.base.gp||old.base.xp!=m.base.xp)die("Existing metadata differs; preserved");
  return proof;
 }
 if(exists(p+".part"))die("Unfinished metadata exists; preserved");
 {Archive f(p+".part","wb");f.put("SBM1",4);f.put(t.data(),16);f.word(crc);writeMetaAttr(f,m.data);writeMetaAttr(f,m.base);f.finishWrite();}
 loadSaveMeta(p+".part",t,crc);
 if(rename((p+".part").c_str(),p.c_str()))die("Cannot finalize save metadata");
 return proof;
}
// Optional, source-console-only disc TMD capture. This is title metadata,
// not game content or a ticket. CRC binds it to the exact save archive.
// Wii TMD offsets match libogc ogc/es.h. Structural validation is not
// a cryptographic signature check; only use one's own original Wii.
struct DiscMeta{Attr dir,file;vector<unsigned char> tmd;};
static constexpr size_t TMD_HEADER=0x1e4,TMD_RECORD=36,TMD_LIMIT=TMD_HEADER+512*TMD_RECORD;
// Empty RSA signature fields occur in disc metadata written by some Wii setups.
 // The metadata is copied without signing or changing any bytes; this is not
 // a cryptographic signature validation, even for a nonempty signature.
static bool emptyDiscSignature(const vector<unsigned char>& b){
 return b.size()>=260&&std::all_of(b.begin()+4,b.begin()+260,[](unsigned char v){return v==0;});
}
static void validateDiscTmd(const vector<unsigned char>& b,const string& title){
 if(!allowedTitle(title)||title.substr(0,8)!="00010000"||b.size()<TMD_HEADER||b.size()>TMD_LIMIT)die("Unsupported disc TMD size/type");
 if(b[0]!=0||b[1]!=1||b[2]!=0||b[3]!=1||b[0x183]!=0)die("Unsupported disc TMD signature format/platform");
 string tid;for(unsigned i=0x18c;i<0x194;i++)tid+=hexval(b[i],2);
 if(tid!=title)die("Disc TMD title ID mismatch");
 if(memcmp(b.data()+0x140,"Root-CA",7))die("Unrecognized TMD issuer");
 unsigned n=(unsigned(b[0x1de])<<8)|b[0x1df];
 if(!n||n>512||b.size()!=TMD_HEADER+n*TMD_RECORD)die("Disc TMD content count/length mismatch");
}
static bool sameAttr(const Attr& a,const Attr& b){
 return a.owner==b.owner&&a.group==b.group&&a.flags==b.flags&&a.op==b.op&&a.gp==b.gp&&a.xp==b.xp;
}
static vector<unsigned char> readDiscTmd(const string& path,const string& t){
 NFile f(path,ISFS_OPEN_READ);u32 n=f.size();
 if(n<TMD_HEADER||n>TMD_LIMIT)die("Disc TMD size rejected");
 vector<unsigned char> b(n);f.read(io,n);memcpy(b.data(),io,n);f.close();validateDiscTmd(b,t);return b;
}
static DiscMeta loadDiscMeta(const string& p,const string& t,u32 crc,u32 sourceUid){
 Archive f(p,"rb");char magic[4],id[16];f.get(magic,4);f.get(id,16);
 if(memcmp(magic,"SBT1",4)||string(id,16)!=t||f.word()!=crc)die("Disc metadata does not match archive");
 DiscMeta m{readMetaAttr(f),readMetaAttr(f),{}};u32 size=f.word();
 if(size<TMD_HEADER||size>TMD_LIMIT)die("Disc metadata length rejected");
 m.tmd.resize(size);f.get(m.tmd.data(),size);f.finishRead();validateDiscTmd(m.tmd,t);
 if((m.dir.owner!=0&&m.dir.owner!=sourceUid)||(m.file.owner!=0&&m.file.owner!=sourceUid))die("Unsupported disc metadata ownership");
 return m;
}
static bool captureDiscMeta(const string& file,const UidTable& uids,const SaveEvidence* prior=nullptr){
 SaveEvidence proof=prior?*prior:captureSaveMeta(file,uids);
 if(proof.file!=file||!proof.uniform)die("Ownership evidence mismatch");
 u32 crc=proof.crc;string t=proof.title;
 if(t.substr(0,8)!="00010000")die("Not an ordinary disc title");
 u32 uid=titleUid(uids,t);auto ownership=loadSaveMeta(file+".meta",t,crc);
 if(!uid||ownership.data.owner!=uid)die("Source UID mismatch");
 string dir=np(titlePath(t),"content"),path=np(dir,"title.tmd");
 auto names=ndir(dir);if(names.size()!=1||names[0]!="title.tmd")die("Source content is not a TMD-only disc directory");
 DiscMeta original{attrs(dir),attrs(path),readDiscTmd(path,t)};
 bool emptySignature=emptyDiscSignature(original.tmd);
 // The freshly captured ownership proof already verifies the source bytes.
 if((original.dir.owner!=0&&original.dir.owner!=uid)||(original.file.owner!=0&&original.file.owner!=uid))die("Unsupported disc metadata owner");
 string p=file+".tmdmeta";
 if(exists(p)){auto old=loadDiscMeta(p,t,crc,uid);
  if(!sameAttr(old.dir,original.dir)||!sameAttr(old.file,original.file)||old.tmd!=original.tmd)die("Existing disc metadata differs; preserved");
  return emptySignature;
 }
 if(exists(p+".part"))die("Unfinished disc metadata exists; preserved");
 {Archive f(p+".part","wb");f.put("SBT1",4);f.put(t.data(),16);f.word(crc);writeMetaAttr(f,original.dir);writeMetaAttr(f,original.file);f.word(original.tmd.size());f.put(original.tmd.data(),original.tmd.size());f.finishWrite();}
 auto verified=loadDiscMeta(p+".part",t,crc,uid);
 if(verified.tmd!=original.tmd||!sameAttr(verified.dir,original.dir)||!sameAttr(verified.file,original.file))die("Disc metadata readback mismatch");
 if(rename((p+".part").c_str(),p.c_str()))die("Cannot finalize disc metadata");
 return emptySignature;
}
// Physically tested with Mario Party 9 on v0.2.0. Never overwrite a content directory, TMD,
// game binary, ticket or any global system database. Content must be absent.
static void listingStatus(const string& title){
#ifndef HOST_TEST
 u64 id=strtoull(title.c_str(),nullptr,16);u32 size=0,count=0;
 int rc=ES_GetStoredTMDSize(id,&size);
 string tmd="ES stored TMD status: "+std::to_string(rc)+(rc>=0?", bytes "+std::to_string(size):"");
 progress(tmd);logLine(tmd);
 rc=ES_GetNumTitles(&count);
 if(rc>=0&&count&&count<=8192){
  std::unique_ptr<u64,decltype(&free)> arr((u64*)memalign(32,(size_t(count)*sizeof(u64)+31)&~size_t(31)),&free);
  if(arr){rc=ES_GetTitles(arr.get(),count);if(rc>=0){bool found=false;for(u32 i=0;i<count;i++)if(arr.get()[i]==id)found=true;
   string msg="ES title enumeration: "+string(found?"present":"not present");progress(msg);logLine(msg);return;}}
 }
 logLine("ES title enumeration unavailable: "+std::to_string(rc));
#else
 (void)title;
#endif
}
// Only a just-installed, byte-verified TMD-only listing may be reconciled.
// Dolphin can rebuild the destination with default permissions on rename.
static string listingAttrs(const Attr& a){
 char buf[100];
 snprintf(buf,sizeof(buf),"uid=%08x gid=%04x flags=%02x modes=%u/%u/%u",
          (unsigned)a.owner,(unsigned)a.group,(unsigned)a.flags,
          (unsigned)a.op,(unsigned)a.gp,(unsigned)a.xp);
 return buf;
}
static void checkMovedListingAttr(const string& path,const Attr& expected){
 const Attr actual=attrs(path);
 if(sameAttr(actual,expected))return;
 const string detail=path+" expected "+listingAttrs(expected)+" actual "+listingAttrs(actual);
 logLine("Disc listing attribute mismatch: "+detail);
#ifdef HOST_TEST
 const bool dolphin=mockListingDolphin;
#else
 const bool dolphin=is_dolphin();
#endif
 // Never change ownership, flags or broaden access. Other failures roll back.
 if(!dolphin || actual.owner!=expected.owner || actual.group!=expected.group ||
    actual.flags!=expected.flags || actual.op!=3 || actual.gp!=3 || actual.xp!=3 ||
    expected.op!=3 || expected.gp!=3 || expected.xp!=0)
  die("NAND attribute verification failed: "+detail);
 setAttr(path,expected);
 logLine("Disc listing attributes restored and verified: "+path);
}
static void repairDiscListing(const string& archive,bool requireArchiveMatch=true){
 ensureStagePassed();u32 crc=0;string t=readArchive(archive,"",nullptr,&crc);
 if(t!=archive.substr(archive.rfind('/')+1,16))die("Archive title/filename mismatch");
 if(t.substr(0,8)!="00010000")die("Only ordinary disc games supported");
 auto meta=loadSaveMeta(archive+".meta",t,crc);
 auto dm=loadDiscMeta(archive+".tmdmeta",t,crc,meta.data.owner);
 auto uids=loadUidTable();u32 uid=titleUid(uids,t);if(!uid)die("No destination UID");
 string base=titlePath(t),data=np(base,"data"),content=np(base,"content"),container=np(base,"sbwtmd"),tmp=np(container,"content"),file=np(tmp,"title.tmd");
 Attr a{};int saveStatus=getAttr(data,a);if(saveStatus==-106)die("Save is not installed. Restore the game save first.");ck(saveStatus,"Inspect destination save");
 if(a.owner!=uid||!isDir(data)||ndir(data).empty())die("No verified destination save");
 // Automatic restore must match the source archive. A manual listing-only
 // repair may preserve newer local progress instead; verify the live save
 // against its own rollback archive, not the old source save.
 // The verified rollback archive below supplies the complete live-save
 // evidence, avoiding a duplicate NAND traversal before saving it.
 mustAbsent(content);checkGameStagePaths(t);
 if(emptyDiscSignature(dm.tmd)){
  progress("Source TMD has empty signature; copying exact original bytes.");
  logLine("Empty-signature original TMD: "+t);
 }
 if(!requireArchiveMatch){progress("Before TMD repair:");listingStatus(t);}
 if(dm.dir.owner==meta.data.owner)dm.dir.owner=uid;
 if(dm.file.owner==meta.data.owner)dm.file.owner=uid;
 string recovery=snapshot("rollback");
 // Preserve the exact save first as well as the absent state of content.
 auto backup=backupTitle(t,recovery);
 string liveBackup=backup.file;
 if(!backup.uniform||!sameAttr(backup.data,a))die("Current save backup verification failed");
 if(requireArchiveMatch&&(backup.crc!=crc||!filesEqual(archive,liveBackup)))die("Destination save differs from archive; repair not attempted");
 if(!requireArchiveMatch&&backup.crc!=crc)progress("Current save differs from original backup; preserving local progress.");
 {FatFile f(join(recovery,"tmd_repair.txt"),"wb");string note="Previously absent: "+content+"\nSource: "+archive+".tmdmeta\n";f.write(note.data(),note.size());f.close();}
 bool made=false;
 try{
  createContainer(container,a,made);
  ck(ISFS_CreateDir(tmp.c_str(),dm.dir.flags,3,3,3),"Create temporary content directory");setAttr(tmp,dm.dir);
  ck(ISFS_CreateFile(file.c_str(),dm.file.flags,3,3,3),"Create temporary title.tmd");setAttr(file,dm.file);
  {NFile f(file,ISFS_OPEN_WRITE);memcpy(io,dm.tmd.data(),dm.tmd.size());f.write(io,dm.tmd.size());f.close();}
  if(readDiscTmd(file,t)!=dm.tmd)die("Staged TMD differs");
  verifyAttr(file,dm.file);verifyAttr(tmp,dm.dir);mustAbsent(content);renameN(tmp,content);
 }catch(...){
  try{mustAbsent(content);clearContainer(container,made);}catch(...){lockRestores();die("TMD staging cleanup uncertain; stop and preserve recovery");}
  throw;
 }
 try{
  mustAbsent(tmp);
  const string installed=np(content,"title.tmd");
  const vector<string> onlyTmd{"title.tmd"};
  if(ndir(content)!=onlyTmd||readDiscTmd(installed,t)!=dm.tmd)die("Installed TMD differs");
  checkMovedListingAttr(content,dm.dir);
  checkMovedListingAttr(installed,dm.file);
  if(ndir(content)!=onlyTmd||readDiscTmd(installed,t)!=dm.tmd)die("Installed TMD changed after attribute check");
  verifyAttr(content,dm.dir);verifyAttr(installed,dm.file);
  // Verify saves remain untouched, including byte-for-byte external archive.
  if(!nandMatchesArchive(t,liveBackup,&a))die("Save verification after TMD move failed");
  verifyAttr(data,a);
 }catch(...){
  try{mustAbsent(tmp);renameN(content,tmp);clearContainer(container,made);}catch(...){lockRestores();die("TMD recovery uncertain; stop and preserve recovery");}
  throw;
 }
 try{clearContainer(container,made);}catch(...){lockRestores();die("TMD installed but staging cleanup failed");}
 if(!requireArchiveMatch){progress("After TMD repair:");listingStatus(t);}
 logLine("Disc TMD repair PASS "+t+"; verify Wii Data Management before launching game");
 progress("Disc TMD copied and verified. Check Data Management BEFORE launching game.");
}
enum class SaveState{Existing,Empty,MissingData,MissingTitle,NeedsUID,NeedsMeta,NeedsTitleInstall};
struct SavePlan{SaveState state;Attr data{},base{};string title;u32 archiveCrc=0;};
static SavePlan planSave(const string& file,const UidTable* uids,Payload* usage=nullptr){
 u32 crc=0;string t=readArchive(file,"",nullptr,&crc,usage),base=titlePath(t),data=np(base,"data");
 checkGameStagePaths(t);
 Attr at{};int r=getAttr(data,at);
 if(r>=0){
  if(!isDir(data))die("Target data is not a directory");
  if(!ndir(data).empty())return {SaveState::Existing,at,{},t,crc};
  u32 uid=uids?titleUid(*uids,t):0;
  if(!uid)return {SaveState::NeedsUID,{},{},t,crc};
  if(at.owner!=uid||at.op!=3)die("Empty data folder does not match registered owner");
  return {SaveState::Empty,at,{},t,crc};
 }
 if(r!=-106)ck(r,"Inspect destination save");
 u32 uid=uids?titleUid(*uids,t):0;
 if(!uid)return {SaveState::NeedsUID,{},{},t,crc};
 Attr ba{};r=getAttr(base,ba);
 bool missingBase=r==-106;
 if(!missingBase){ck(r,"Inspect destination title");if(!isDir(base))die("Destination title is not a directory");
 }else{
  // Only ordinary disc games can get a missing title directory in this build.
  // Never create a channel, ticket or content directory.
  if(t.substr(0,8)!="00010000")return {SaveState::NeedsTitleInstall,{},{},t,crc};
  if(!isDir("/title/"+t.substr(0,8)))die("Missing title category; creation disabled");
 }
 if(!exists(file+".meta"))return {SaveState::NeedsMeta,{},{},t,crc};
 auto m=loadSaveMeta(file+".meta",t,crc);
 u32 oldUid=m.data.owner;m.data.owner=uid;if(m.base.owner==oldUid)m.base.owner=uid;
 return {missingBase?SaveState::MissingTitle:SaveState::MissingData,m.data,m.base,t,crc};
}
static const char* planLabel(SaveState s){
 switch(s){case SaveState::Existing:return "Existing save";case SaveState::Empty:return "Empty folder - can restore";
 case SaveState::MissingData:return "Missing save - can create";case SaveState::MissingTitle:return "Missing disc title - can create";
 case SaveState::NeedsUID:return "Title UID absent/unavailable";case SaveState::NeedsMeta:return "Needs source ownership metadata";
 case SaveState::NeedsTitleInstall:return "Install channel first";}return "Unknown";
}
static bool eligible(SaveState s){return s==SaveState::Existing||s==SaveState::Empty||s==SaveState::MissingData||s==SaveState::MissingTitle;}
enum class ListingState {NotApplicable,Preserve,Ready,ReadyUnsigned,NeedsMeta,NeedsUID,OwnerMismatch};
static bool listingWillAdd(ListingState state){return state==ListingState::Ready||state==ListingState::ReadyUnsigned;}
static const char* listingLabel(ListingState state){
 switch(state){
  case ListingState::NotApplicable:return "Not applicable";
  case ListingState::Preserve:return "Existing disc content preserved";
  case ListingState::Ready:return "Missing disc TMD - can add";
  case ListingState::ReadyUnsigned:return "Missing disc TMD - can add (empty signature)";
  case ListingState::NeedsMeta:return "Listing skipped - source sidecar missing";
  case ListingState::NeedsUID:return "Listing skipped - destination UID unavailable";
  case ListingState::OwnerMismatch:return "Listing skipped - destination owner differs";
 }
 return "Unknown listing state";
}
static ListingState planListing(const string& file,const SavePlan& plan,const UidTable* uids){
 if(!eligible(plan.state)||plan.title.substr(0,8)!="00010000")return ListingState::NotApplicable;
 string content=np(titlePath(plan.title),"content");Attr a{};int r=getAttr(content,a);
 // Any existing object at the content path is preserved, even if incomplete.
 if(r>=0)return ListingState::Preserve;
 if(r!=-106)ck(r,"Inspect disc content");
 u32 destUid=uids?titleUid(*uids,plan.title):0;
 if(!destUid)return ListingState::NeedsUID;
 if(plan.data.owner!=destUid)return ListingState::OwnerMismatch;
 if(!exists(file+".meta")||!exists(file+".tmdmeta"))return ListingState::NeedsMeta;
 // Validate sidecars before any NAND writes. A damaged sidecar is not treated
 // as absent. This preserves bulk preflight's stop-on-corruption behavior.
 auto ownership=loadSaveMeta(file+".meta",plan.title,plan.archiveCrc);
 auto dm=loadDiscMeta(file+".tmdmeta",plan.title,plan.archiveCrc,ownership.data.owner);
 return emptyDiscSignature(dm.tmd)?ListingState::ReadyUnsigned:ListingState::Ready;
}
struct GameRestorePlan{SavePlan save;ListingState listing;Payload incoming;};
static GameRestorePlan planGameRestore(const string& file,const UidTable* uids){
 Payload incoming;auto plan=planSave(file,uids,&incoming);
 if(plan.title!=file.substr(file.rfind('/')+1,16))die("Title/filename mismatch: "+file);
 return {plan,planListing(file,plan,uids),incoming};
}
struct Difference{string title,installed,backup,status;};
static Difference compareGame(Budget& budget,const GameRestorePlan& gp,const string& file,const string& label){
 auto& p=gp.save;
 auto cut=label.rfind(" / "+p.title+"]");
 string compact=cut==string::npos?label:label.substr(0,cut)+"]";
 if(!eligible(p.state))return {compact,"Unavailable",spaceSize(gp.incoming.bytes),planLabel(p.state)};
 Payload live;bool existing=p.state==SaveState::Existing;
 if(existing)measureLive(np(titlePath(p.title),"data"),live);
 bool same=existing&&nandMatchesArchive(p.title,file);
 budget.game(gp.incoming,live,listingWillAdd(gp.listing));
 auto describe=[](const Payload& d){return d.blocks()+" / "+std::to_string((d.bytes+1023)/1024)+" KiB";};
 return {compact,existing?describe(live):"No save data",describe(gp.incoming),same?"Identical - no replacement":existing?"Different - replace":"New save"};
}
// Called only after the selected save was verified (or found identical).
// Reuse the exact physical Wii-tested listing transaction, without replacing
// any existing content directory. A failed listing transaction stops the
// migration; the already verified save is retained.
static void applyListing(const string& file,ListingState state,bool requireArchiveMatch=true){
 if(listingWillAdd(state)){
  try{
   ensureStagePassed();
   repairDiscListing(file,requireArchiveMatch);
  }catch(const std::exception& e){
   lockRestores();die(string("Game save verified; disc listing repair failed: ")+e.what());
  }
 }else if(state!=ListingState::NotApplicable){
  progress(listingLabel(state));logLine(listingLabel(state));
 }
}
static void createMissingSave(const string& file,const SavePlan* verified=nullptr){
 ensureStagePassed();SavePlan plan;
 if(verified)plan=*verified;else{auto uids=loadUidTable();plan=planSave(file,&uids);}
 if(plan.state!=SaveState::MissingData&&plan.state!=SaveState::MissingTitle)die("Missing-save creation blocked: "+string(planLabel(plan.state)));
 string t=plan.title,base=titlePath(t),data=np(base,"data"),container=gameStageDir(t,false),tmp=np(container,"data");
 string recovery=snapshot("rollback");logLine("CREATE missing save "+t+" destination UID "+std::to_string(plan.data.owner)+" source "+file);
 // Record the prior absent state before any NAND writes.
 {FatFile f(join(recovery,"creation.txt"),"wb");string note="Previously absent: "+data+"\nStaging: "+tmp+"\nSource archive: "+file+"\n";f.write(note.data(),note.size());f.close();}
 bool madeBase=false,madeContainer=false;
 try{
  if(plan.state==SaveState::MissingTitle){
   mustAbsent(base);ck(ISFS_CreateDir(base.c_str(),plan.base.flags,3,3,3),"Create disc title directory");madeBase=true;setAttr(base,plan.base);
  }
  mustAbsent(data);checkGameStagePaths(t);
  createContainer(container,plan.data,madeContainer);
  ck(ISFS_CreateDir(tmp.c_str(),plan.data.flags,3,3,3),"Create empty save staging directory");setAttr(tmp,plan.data);
  u32 stagedCrc=0;if(readArchive(file,tmp,&plan.data,&stagedCrc)!=t||stagedCrc!=plan.archiveCrc)die("Archive changed since validation");
  verifyAttr(tmp,plan.data);mustAbsent(data);
  renameN(tmp,data);
 }catch(...){
  // Never remove a live path after an uncertain move.
  try{mustAbsent(data);clearContainer(container,madeContainer);if(madeBase){ck(ISFS_Delete(base.c_str()),"Remove newly created empty title");mustAbsent(base);}}
  catch(...){lockRestores();die("Creation cleanup uncertain; preserve recovery folders and stop.");}
  throw;
 }
 try{
  mustAbsent(tmp);verifyAttr(data,plan.data);
  if(!nandMatchesArchive(t,file,&plan.data))die("New save verification failed");
 }catch(...){
  try{mustAbsent(tmp);renameN(data,tmp);clearContainer(container,madeContainer);if(madeBase){ck(ISFS_Delete(base.c_str()),"Remove newly created empty title");mustAbsent(base);}}
  catch(...){lockRestores();die("Creation rollback uncertain; preserve recovery folders and stop.");}
  throw;
 }
 try{clearContainer(container,madeContainer);}catch(...){lockRestores();die("Save verified but staging cleanup failed.");}
 printf("Created and verified missing save for %s.\n",titleLabel(t).c_str());logLine("CREATE PASS "+t);
}
static bool restoreTitle(const string& file,const SavePlan* verified=nullptr){
 ensureStagePassed();u32 expectedCrc=0;string t;
 if(verified){
  if(verified->state!=SaveState::Existing&&verified->state!=SaveState::Empty)die("Unexpected restore plan");
  t=verified->title;expectedCrc=verified->archiveCrc;
 }else t=readArchive(file,"",nullptr,&expectedCrc);
 string base=titlePath(t),data=np(base,"data");
 string newDir=gameStageDir(t,false),oldDir=gameStageDir(t,true),tmp=np(newDir,"data"),old=np(oldDir,"data");
 Attr at=attrs(data);if(verified&&!sameAttr(at,verified->data))die("Destination ownership changed since validation");if(!isDir(data))die("Destination save is not a directory");
 if(ndir(data).empty()){
  auto uids=loadUidTable();if(titleUid(uids,t)!=at.owner||at.owner<0x1000||at.op!=3)die("Empty save directory ownership not verified");
 }
 checkGameStagePaths(t);
 if(nandMatchesArchive(t,file)){printf("Save is already identical; no NAND replacement needed.\n");logLine("Game restore skipped: identical archive "+t);return false;}
 string recovery=snapshot("rollback");auto original=backupTitle(t,recovery);
 string rollback=original.file;
 logLine("Game restore start: "+t+"; source "+file+"; rollback "+rollback+"; NAND staging "+tmp+"; NAND rollback "+old);
 bool madeNew=false,madeOld=false;
 try{
  createContainer(newDir,at,madeNew);createContainer(oldDir,at,madeOld);
  ck(ISFS_CreateDir(tmp.c_str(),at.flags,3,3,3),"Create save stage");setAttr(tmp,at);
  u32 stagedCrc=0;if(readArchive(file,tmp,&at,&stagedCrc)!=t||stagedCrc!=expectedCrc)die("Archive changed since validation");
  verifyAttr(tmp,at);renameN(data,old);
 }catch(...){
  try{verifyAttr(data,at);if(madeOld)mustAbsent(old);}
  catch(...){lockRestores();die("URGENT: save move state uncertain. Keep "+old+" and backup; do not launch game.");}
  clearPair(newDir,madeNew,oldDir,madeOld);throw;
 }
 try{mustAbsent(data);verifyAttr(old,at);}
 catch(...){lockRestores();die("URGENT: original save move not verified. Preserve recovery folders.");}
 int r=ISFS_Rename(tmp.c_str(),data.c_str());
 if(r<0){
  try{mustAbsent(data);renameN(old,data);verifyAttr(data,at);}
  catch(...){lockRestores();die("URGENT: save rollback failed. Backup saved; inspect "+old);}
  clearPair(newDir,madeNew,oldDir,madeOld);die("Install failed; original restored (IOS "+std::to_string(r)+")");
 }
 // Re-export and compare the installed save, including contents, paths and
 // permissions, before removing the old NAND directory.
 try{
  mustAbsent(tmp);verifyAttr(data,at);
  if(!nandMatchesArchive(t,file,&at))die("Installed archive does not match source");
  printf("Installed save verified byte-for-byte.\n");
 }catch(...){
  try{mustAbsent(tmp);renameN(data,tmp);renameN(old,data);verifyAttr(data,at);}
  catch(...){lockRestores();die("URGENT: game rollback failed. Keep backup; do not launch game.");}
  clearPair(newDir,madeNew,oldDir,madeOld);throw;
 }
 clearPair(newDir,madeNew,oldDir,madeOld);
 logLine("Game restore PASS: "+t+"; source "+file+"; rollback "+rollback);printf("Restored %s\n",titleLabel(t).c_str());return true;
}
[[maybe_unused]] static vector<string> fatArchives(const string& p){
 vector<string> a;DIR* d=opendir(p.c_str());if(!d)die("Cannot open "+p+errText(errno));
 int e=0;for(;;){errno=0;auto* entry=readdir(d);if(!entry){e=errno;break;}string n=entry->d_name;if(n.size()==20&&n.substr(16)==".sbw"&&allowedTitle(n.substr(0,16)))a.push_back(n);}
 closedir(d);if(e)die("Archive directory read failed"+errText(e));std::sort(a.begin(),a.end());return a;
}
static vector<NamedGame> namedInstalledGames(){
 vector<NamedGame> out;
 for(auto& t:titles()){
  auto banner=liveBannerName(t);out.push_back({t,"",sbwnames::displayName(t,banner),banner});
 }
 sortNamedGames(out);return out;
}
static vector<NamedGame> namedArchiveGames(const string& src,bool discOnly=false){
 vector<NamedGame> out;
 for(auto& f:fatArchives(src)){
  if(discOnly&&f.substr(0,8)!="00010000")continue;
  if(quit||externalIoFault)die("Backup browsing interrupted");
  string t=f.substr(0,16),path=join(src,f),banner=archiveBannerName(path,t);
  out.push_back({t,path,sbwnames::displayName(t,banner),banner});
 }
 if(quit||externalIoFault)die("Backup browsing interrupted");
 sortNamedGames(out);return out;
}
static std::set<string> allGameIds(const vector<NamedGame>& games){
 std::set<string> ids;
 for(const auto& g:games)if(!ids.insert(g.id).second)die("Duplicate game archive");
 return ids;
}
// Keep the summary independent of screen scrolling and keep the full report
// in a new directory. Never replace an old report or an archive.
static uint64_t nowMs(){
#ifdef HOST_TEST
 return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
#else
 return ticks_to_millisecs(gettime());
#endif
}
struct ScanTimer{
 uint64_t start=nowMs();
 string summary(const string& label="Elapsed")const{
  auto ms=nowMs()-start;
  char b[48];snprintf(b,sizeof b,"%llu:%02llu.%01llu",static_cast<unsigned long long>(ms/60000),static_cast<unsigned long long>((ms/1000)%60),static_cast<unsigned long long>((ms/100)%10));
  return label+": "+b+"\n";
 }
};
struct ScanResult {
 string summary,details;
 bool complete=false;
 bool warnings=false;
 bool integrityFailed=false;
};
// Count item outcomes separately from errors in optional metadata, journaling, or staging.
static string outcomeCounts(const string& kind,unsigned success,unsigned failures,unsigned skipped,unsigned notRun){
 return kind+" results:\n  Successful: "+std::to_string(success)+"  |  Failed: "+std::to_string(failures)+"\n  Skipped: "+std::to_string(skipped)+"  |  Not attempted: "+std::to_string(notRun)+"\n";
}
static void scanProgress(const string& action,unsigned index,unsigned total,const string& title,const string& units="games"){
 progress(action+" "+std::to_string(index)+"/"+std::to_string(total)+": "+title);
#ifndef HOST_TEST
 // Drain queued button events between archives; completion requires a fresh B.
 WPAD_ScanPads();PAD_ScanPads();gui.scan(action,index,total,title,units);
#else
 (void)units;
#endif
}
static string saveScanReport(const ScanResult& r,const string& filename){
 if(externalIoFault)return "Report not saved: storage I/O error.";
 try{
  string path=join(snapshot("reports"),filename);
  string contents=r.summary+"\n"+r.details;
  {FatFile f(path,"wb");f.write(contents.data(),contents.size());f.close();}
  {FatFile f(path,"rb");vector<char> b(contents.size());f.read(b.data(),b.size());
   if(memcmp(b.data(),contents.data(),b.size())||fgetc(f.f)!=EOF||ferror(f.f))die("Report readback mismatch");}
  return "Report: "+path;
 }catch(const std::exception& e){return string("Report not verified: ")+e.what();}
}
static ScanResult verifySnapshot(const string&,bool finishing=false);
static void requireHealthySnapshot(const string&);
static ScanResult preflightSnapshot(const string& src){
 requireHealthySnapshot(src);
 if(hasSelection(src)){
  ScanResult r;
  try{
   auto live=loadNandDB();auto source=readSelection(miiInput(src),live.size());
   auto plan=makeMiiPlan(source,live,MiiMode::Merge);
   r.summary=outcomeCounts("Selected Mii records",plan.incoming,0,0,0)+miiBudget().check()+"\n"+miiPlanSummary(plan)+"\nUse Mii Manager > Restore selected Miis.\n";
   r.complete=true;r.warnings=plan.conflicts!=0;
  }catch(const std::exception& e){r.summary=string("Selected Mii preflight blocked: ")+e.what()+"\n";r.warnings=true;}
  return r;
 }
 Budget required;required.restore();if(exists(join(src,"RFL_DB.dat")))required.mii();
 ScanTimer timer;ScanResult result;
 string heading="Snapshot: "+src+"\n";
 progress(heading);logLine("Preflight snapshot "+src);
 string db=join(src,"RFL_DB.dat"),mii,registry;
 if(exists(db)){
  try{auto b=loadDB(db),live=loadNandDB();auto problem=dbProblem(live);if(!problem.empty())die("Installed database: "+problem);if(b.size()!=live.size())die("Database sizes differ");mii="Mii database: READY ("+std::to_string(countMiis(b))+" Miis)";
   try{auto merge=makeMiiPlan(b,live,MiiMode::Merge);mii+="\n"+miiPlanSummary(merge);}
   catch(const std::exception& e){mii+="\nMerge unavailable: "+string(e.what());}
  }
  catch(const std::exception& e){mii=string("Mii database BLOCKED: ")+e.what();}
 }else{mii="Mii database: not included";}
 progress(mii);logLine(mii);
 auto files=fatArchives(src);int ready=0,create=0,uid=0,meta=0,install=0,errors=0;
 unsigned listingReady=0,listingUnsigned=0,listingPreserved=0,listingSkipped=0;
 unsigned checked=0;
 UidTable uids;bool uidReadable=false;
 try{uids=loadUidTable();uidReadable=true;registry="UID registry: "+std::to_string(uids.size())+" entries (read only)";}
 catch(const std::exception& e){registry="UID registry unavailable; new saves locked.";logLine(e.what());}
 progress(registry);logLine(registry);
 for(auto& f:files){
  if(quit||externalIoFault)break;
  string label=archiveLabel(join(src,f),f.substr(0,16));
  if(quit||externalIoFault)break;
  scanProgress("Checking",checked+1,files.size(),label);
  string line;
  try{
   auto gp=planGameRestore(join(src,f),uidReadable?&uids:nullptr);
   auto plan=gp.save;
   compareGame(required,gp,join(src,f),label);
   if(listingWillAdd(gp.listing)){listingReady++;if(gp.listing==ListingState::ReadyUnsigned)listingUnsigned++;}else if(gp.listing==ListingState::Preserve)listingPreserved++;else if(gp.listing!=ListingState::NotApplicable)listingSkipped++;
   switch(plan.state){
    case SaveState::Existing:ready++;break;
    case SaveState::Empty:case SaveState::MissingData:case SaveState::MissingTitle:create++;break;
    case SaveState::NeedsUID:uid++;break;
    case SaveState::NeedsMeta:meta++;break;
    case SaveState::NeedsTitleInstall:install++;break;
   }
   line=string(planLabel(plan.state))+": "+label;
   if(gp.listing!=ListingState::NotApplicable)line+=" | "+string(listingLabel(gp.listing));
  }catch(const std::exception& e){errors++;line="BLOCKED: "+label+": "+e.what();}
  checked++;progress(line);logLine(line);result.details+=line+"\n";uiCounts(ready+create,errors,uid+meta+install);
 }
 result.complete=checked==files.size()&&!externalIoFault&&!quit;
 result.warnings=errors||uid||meta||install||listingSkipped||mii.find("BLOCKED")!=string::npos||mii.find("Merge unavailable")!=string::npos;
 try{heading+=required.check()+"\n";}catch(const std::exception& e){result.complete=false;result.warnings=true;heading="SPACE BLOCKED: "+string(e.what())+"\n"+heading;}
 result.summary=string(result.complete?"PREFLIGHT COMPLETE":"PREFLIGHT INCOMPLETE")+"\n"+
  outcomeCounts("Game archive checks (ready = success)",ready+create,errors,uid+meta+install,files.size()-checked)+heading+mii+"\n"+registry+"\n"+
  "Game archives checked: "+std::to_string(checked)+"/"+std::to_string(files.size())+"\n"+
  "Existing saves ready: "+std::to_string(ready)+"\n"+
  "Can create/restore empty: "+std::to_string(create)+"\n"+
  "Need title UID: "+std::to_string(uid)+"\n"+
  "Need source metadata: "+std::to_string(meta)+"\n"+
  "Need channel install: "+std::to_string(install)+"\n"+
  "Blocked/invalid: "+std::to_string(errors)+"\n"+
  "Disc listings to add: "+std::to_string(listingReady)+"\n"+
  "Empty-signature source listings: "+std::to_string(listingUnsigned)+"\n"+
  "Disc content preserved: "+std::to_string(listingPreserved)+"\n"+
  "Disc listing skips: "+std::to_string(listingSkipped)+"\n"+timer.summary()+"No NAND writes were made.\n";
 logLine(result.summary);
 return result;
}
[[maybe_unused]] static ScanResult captureSnapshotMeta(const string& src){
 ScanTimer timer;ScanResult result;
 auto uids=loadUidTable();auto files=fatArchives(src);int ok=0,bad=0,tmdOk=0,tmdBad=0,tmdUnsigned=0,tmdBlocked=0;
 unsigned discTotal=std::count_if(files.begin(),files.end(),[](const string& n){return n.substr(0,8)=="00010000";});
 unsigned checked=0;
 for(auto& n:files){
  if(quit||externalIoFault)break;
  string label=archiveLabel(join(src,n),n.substr(0,16));
  if(quit||externalIoFault)break;
  scanProgress("Capturing",checked+1,files.size(),label);
  string line;SaveEvidence proof;
  try{proof=captureSaveMeta(join(src,n),uids);ok++;line="Ownership metadata saved/verified: "+label;}
  catch(const std::exception& e){bad++;line="Ownership metadata skipped: "+label+": "+e.what();}
  checked++;progress(line);logLine(line);result.details+=line+"\n";
  if(n.substr(0,8)=="00010000"&&line.rfind("Ownership metadata saved/verified:",0)==0&&!externalIoFault){
   string extra;
   try{bool empty=captureDiscMeta(join(src,n),uids,&proof);tmdOk++;if(empty)tmdUnsigned++;extra="Disc listing metadata saved/verified: "+label+(empty?" (empty signature; original bytes)":"");}
   catch(const std::exception& e){tmdBad++;extra="Disc listing metadata skipped: "+label+": "+e.what();}
   progress(extra);logLine(extra);result.details+=extra+"\n";
  }else if(n.substr(0,8)=="00010000"&&!externalIoFault)++tmdBlocked;
  uiCounts(ok,bad,0);
 }
 result.complete=checked==files.size()&&!externalIoFault&&!quit;
 result.warnings=bad||tmdBad||tmdBlocked;
 result.summary=string(result.complete?"OWNERSHIP SCAN COMPLETE":"OWNERSHIP SCAN INCOMPLETE")+"\n"+
  outcomeCounts("Ownership records",ok,bad,0,files.size()-checked)+outcomeCounts("Disc metadata",tmdOk,tmdBad,tmdBlocked,discTotal-tmdOk-tmdBad-tmdBlocked)+"Snapshot: "+src+"\n"+
  "Game archives checked: "+std::to_string(checked)+"/"+std::to_string(files.size())+"\n"+
  "Metadata ready: "+std::to_string(ok)+"\nOwnership skipped: "+std::to_string(bad)+"\n"+
  "Disc TMD ready: "+std::to_string(tmdOk)+"; skipped: "+std::to_string(tmdBad)+"\n"+
  "Empty-signature originals: "+std::to_string(tmdUnsigned)+"\n"+
  timer.summary()+"Existing archives unchanged. No NAND writes.\n";
 logLine(result.summary);
 return result;
}
// Bulk operations use the exact single-title transactional restore functions.
// The only non-fatal skips are known unsupported states identified in preflight.
// Never proceed past a newly encountered restore/verification failure.
struct BatchItem {string name;SaveState state;ListingState listing;u32 archiveCrc;string label;};
struct BatchPlan {PlayerLinks players;bool incomingSports=false,linkWarning=false;string links;Budget budget;vector<Difference> changes;string space;string source;bool hasMii=false;MiiRestorePlan miiPlan;unsigned ready=0,create=0,skip=0,listingReady=0,listingUnsigned=0,listingPreserved=0,listingSkipped=0;vector<BatchItem> items;string details;};

static BatchPlan planBatch(const string& src,MiiMode mode=MiiMode::Replace,const std::set<string>* selected=nullptr,bool includeMii=true){
 if(includeMii&&hasSelection(src))die("Use Mii Manager > Restore selected Miis for this backup.");
 requireHealthySnapshot(src);
 BatchPlan p;p.budget.restore();p.source=src;checkSharedGameStages();
 string db=join(src,"RFL_DB.dat");
 if(includeMii&&exists(db)){
  p.miiPlan=previewMii(db,mode);
  p.hasMii=true;p.budget.mii();
  p.changes.push_back({"Mii database",std::to_string(countMiis(p.miiPlan.original))+" Miis",std::to_string(countMiis(p.miiPlan.source))+" Miis",p.miiPlan.original==p.miiPlan.result?"Unchanged":"Result: "+std::to_string(countMiis(p.miiPlan.result))+" Miis"});
  p.details=miiPlanSummary(p.miiPlan)+"\n";
 }else p.details=includeMii?"No Mii database in snapshot; Miis will not change.\n":"Games only. Miis will not change.\n";
 auto files=fatArchives(src);
 if(selected){
  files.erase(std::remove_if(files.begin(),files.end(),[&](const string& f){return !selected->count(f.substr(0,16));}),files.end());
  if(files.size()!=selected->size())die("Selected archive missing; no restore started");
 }
 if(files.empty()&&!p.hasMii)die("No supported backup files selected");
 // The UID table may be unavailable on some machines. In that case only
 // existing nonempty saves remain eligible, as in single-save restore.
 UidTable uids;bool readable=false;try{uids=loadUidTable();readable=true;}catch(const std::exception& e){logLine(e.what());}
 unsigned done=0;
 for(auto& n:files){
  if(quit||externalIoFault)die("Preflight interrupted; no restore started");
  string label=archiveLabel(join(src,n),n.substr(0,16));
  if(quit||externalIoFault)die("Preflight interrupted; no restore started");
  scanProgress("Preflight",++done,files.size(),label);
  auto gp=planGameRestore(join(src,n),readable?&uids:nullptr);auto plan=gp.save;
  p.changes.push_back(compareGame(p.budget,gp,join(src,n),label));
  if(eligible(plan.state)&&plan.title==SPORTS_US){
   p.incomingSports=true;u32 sum=0;
   readArchive(join(src,n),"",nullptr,&sum,nullptr,&p.players);
   if(sum!=plan.archiveCrc)die("Wii Sports archive changed during review");
  }
  p.items.push_back({n,plan.state,gp.listing,plan.archiveCrc,label});
  if(listingWillAdd(gp.listing)){p.listingReady++;if(gp.listing==ListingState::ReadyUnsigned)p.listingUnsigned++;}else if(gp.listing==ListingState::Preserve)p.listingPreserved++;else if(gp.listing!=ListingState::NotApplicable)p.listingSkipped++;
  if(plan.state==SaveState::Existing)p.ready++;else if(eligible(plan.state))p.create++;else p.skip++;
  string line=string(planLabel(plan.state))+": "+label;
  if(gp.listing!=ListingState::NotApplicable)line+=" | "+string(listingLabel(gp.listing));
  p.details+=line+"\n";logLine(line);uiCounts(p.ready+p.create,0,p.skip);
 }
 if(quit||externalIoFault)die("Preflight interrupted; no restore started");
 if(p.hasMii&&!p.incomingSports)p.players=optionalSports();
 if(p.players.supported||p.incomingSports){
  try{
   auto db=p.hasMii?p.miiPlan.result:loadNandDB();
   if(!dbProblem(db).empty())die("Invalid Mii database");
   p.links=linkReview(p.players,db,p.hasMii?(p.incomingSports?&p.miiPlan.source:&p.miiPlan.original):nullptr,p.linkWarning);
  }catch(const std::exception&){p.linkWarning=true;p.links="Wii Sports: Mii link check unavailable.\n";}
  p.details+=p.links;
 }
 p.space=p.budget.check();return p;
}
static string batchPreview(const BatchPlan& p){
 return p.space+"\n"+p.links+"Snapshot: "+p.source+"\nMii database: "+(p.hasMii?miiPlanSummary(p.miiPlan):string("not included"))+"\nExisting saves: "+std::to_string(p.ready)+"\nCreate/restore empty: "+std::to_string(p.create)+"\nUnsupported - skip: "+std::to_string(p.skip)+"\nDisc listings to add: "+std::to_string(p.listingReady)+"\nEmpty-signature source listings: "+std::to_string(p.listingUnsigned)+"\nDisc content preserved: "+std::to_string(p.listingPreserved)+"\nDisc listing skips: "+std::to_string(p.listingSkipped)+"\n";
}
static void journalLine(const string& journal,const string& text){
 if(externalIoFault)die("Storage I/O fault");
 FatFile f(journal,"ab");string line=text+"\n";f.write(line.data(),line.size());f.close();
 if(externalIoFault)die("Storage I/O fault");
}
static ScanResult journalOneListing(const string& src,const string& file,ListingState state,bool requireArchiveMatch=true){
 if(!listingWillAdd(state))die("Listing is not eligible for repair");
 ScanResult r;string journal=join(snapshot("reports"),"restore_journal.txt");
 string t=file.substr(file.rfind('/')+1,16),label=archiveLabel(file,t);
 try{
  journalLine(journal,"Single disc listing repair: "+src);
  journalLine(journal,"Game: "+label);
  journalLine(journal,"BEGIN DISC LISTING "+t);
  if(state==ListingState::ReadyUnsigned)journalLine(journal,"EMPTY-SIGNATURE SOURCE TMD "+t);
  applyListing(file,state,requireArchiveMatch);
  journalLine(journal,"DISC LISTING ADDED & VERIFIED "+t);
  journalLine(journal,"LISTING REPAIR COMPLETE\nDisc listings added: 1\nFailures: 0; saves unfinished: 0");
  r.complete=true;r.summary="LISTING REPAIR COMPLETE\n"+outcomeCounts("Disc listings",1,0,0,0)+"Game: "+label+"\nDisc listings added: 1\n";
 }catch(const std::exception& e){
  lockRestores();r.summary="LISTING REPAIR STOPPED\n"+outcomeCounts("Disc listings (not fully verified)",0,1,0,0)+"Game: "+label+"\nSTOP: "+string(e.what())+"\n";
  if(!externalIoFault){try{journalLine(journal,r.summary);}catch(...){}}
 }
 r.summary+="Journal: "+journal+"\n";
 logLine(r.summary);return r;
}
static void autoVerify(ScanResult&,const string&,const vector<string>&,bool);
static ScanResult backupEverything(const std::set<string>* selected=nullptr,bool includeMii=true){
 auto games=titles();
 if(selected){
  games.erase(std::remove_if(games.begin(),games.end(),[&](const string& t){return !selected->count(t);}),games.end());
  if(games.size()!=selected->size())die("Selected installed save missing; no backup started");
 }
 if(games.empty()&&!includeMii)die("No games selected");
 backupBudget(games,includeMii).check();
 ScanTimer timer;ScanResult r;string dest=snapshot("backups",includeMii?(games.empty()?BackupKind::Mii:BackupKind::Full):BackupKind::Game);string journal=join(dest,"backup_log.txt");
 unsigned saved=0,metadata=0,metaSkipped=0,tmd=0,tmdSkipped=0,tmdUnsigned=0,failed=0,gameFailed=0;
 bool gameActive=false;
 string mii=includeMii?"not attempted":"not included",error;
 unsigned discTotal=std::count_if(games.begin(),games.end(),[](const string& t){return t.substr(0,8)=="00010000";});UidTable uids;bool hasUids=false;
 try{uids=loadUidTable();hasUids=true;}catch(const std::exception& e){logLine(e.what());}
 auto note=[&](const string& line){progress(line);r.details+=line+"\n";journalLine(journal,line);};
 try{
  note(string(includeMii?"Back up Miis & Game Saves: ":"Back up selected games: ")+dest);
  if(quit||externalIoFault)die("Backup interrupted");
  if(includeMii){
   mii="started; not verified";uiStage("Backing up Mii database");
   mii=backupMii(join(dest,"RFL_DB.dat"))?"verified":"raw copied; validation failed";
   note("Mii database: "+mii);
  }
  for(auto& t:games){
   if(quit||externalIoFault)die("Backup interrupted");
   string label=liveLabel(t);
   scanProgress("Backing up",saved+1,games.size(),label);
   note("Game: "+label);note("BEGIN "+t);gameActive=true;auto fresh=backupTitle(t,dest);++saved;gameActive=false;note("SAVE VERIFIED "+t);
   string file=join(dest,t+".sbw");
   if(hasUids){
    bool ok=false;string why;SaveEvidence proof;
    try{proof=captureSaveMeta(file,uids,&fresh);ok=true;}catch(const std::exception& e){why=e.what();}
    if(ok){++metadata;note("Ownership saved "+t);}
    else{++metaSkipped;note("Ownership unavailable "+t+": "+why);}
    if(ok&&t.substr(0,8)=="00010000"){
     bool good=false,empty=false;string reason;
     try{empty=captureDiscMeta(file,uids,&proof);good=true;}catch(const std::exception& e){reason=e.what();}
     if(good){++tmd;if(empty)++tmdUnsigned;note("Disc listing metadata saved "+t+(empty?" (empty signature; original bytes)":""));}
     else{++tmdSkipped;note("Disc listing metadata unavailable "+t+": "+reason);}
    }
   }else{++metaSkipped;note("Ownership unavailable: source UID registry unavailable");}
   uiCounts(saved,0,0);
  }
  r.complete=!quit&&!externalIoFault&&saved==games.size();
 }catch(const std::exception& e){error=e.what();failed++;if(gameActive)gameFailed++;logLine("Backup stopped: "+error);r.details+="STOP: "+error+"\n";}
 unsigned miiOk=mii=="verified",miiNotRun=mii=="not attempted",miiSkip=!includeMii,miiFailed=1-miiOk-miiNotRun-miiSkip;
 r.warnings=miiFailed||metaSkipped||tmdSkipped;
 r.summary=string(r.complete?(r.warnings?"BACKUP COMPLETE WITH WARNINGS":"BACKUP SCAN COMPLETE"):"BACKUP STOPPED")+"\n"+
  outcomeCounts("Game archives",saved,gameFailed,0,games.size()-saved-gameFailed)+
  outcomeCounts("Mii database",miiOk,miiFailed,miiSkip,miiNotRun)+
  outcomeCounts("Ownership metadata",metadata,0,metaSkipped,games.size()-metadata-metaSkipped)+
  outcomeCounts("Disc metadata",tmd,tmdSkipped,0,discTotal-tmd-tmdSkipped)+"Snapshot: "+dest+"\nMiis: "+mii+"\n"+
  "Game archives saved: "+std::to_string(saved)+"/"+std::to_string(games.size())+"\nOwnership ready: "+std::to_string(metadata)+"; skipped: "+std::to_string(metaSkipped)+"\n"+
  "Disc TMD ready: "+std::to_string(tmd)+"; skipped: "+std::to_string(tmdSkipped)+"\nEmpty-signature originals: "+std::to_string(tmdUnsigned)+"\nFailures: "+std::to_string(failed)+"\n";
 if(!error.empty())r.summary+="Stop: "+error+"\n";
 r.summary+=timer.summary()+"No NAND writes were made.\n";
 autoVerify(r,dest,games,includeMii);
 if(!externalIoFault){try{journalLine(journal,r.summary);}catch(...){r.complete=false;r.summary="WARNING: journal not finalized.\n"+r.summary;}}
 logLine(r.summary);return r;
}
static ScanResult restoreBatch(const BatchPlan& p){
 p.budget.check();
 ScanTimer timer;ScanResult r;unsigned restored=0,created=0,identical=0,skipped=0,failed=0,attempted=0,listingAdded=0,listingUnsignedAdded=0,listingPreserved=0,listingSkipped=0,listingFailed=0,gameFailed=0;
 bool activeSave=false;
 string mii=p.hasMii?"not attempted":"not included",error;
 string journal=join(snapshot("reports"),"restore_journal.txt");
 auto note=[&](const string& line){progress(line);r.details+=line+"\n";journalLine(journal,line);};
 try{
  note("Bulk restore: "+p.source);note(batchPreview(p));
  if(quit||externalIoFault)die("Restore interrupted before NAND writes");
  if(p.hasMii||p.ready||p.create){
   uiStage("Checking NAND staging");prepareRestore();note("Automatic NAND staging check PASS");
  }
  if(p.hasMii){
   if(quit||externalIoFault)die("Restore interrupted");
   miiBudget().check();note("BEGIN Mii database");mii="started; result not verified";uiStage("Restoring Mii database");
   bool changed=restoreMii(join(p.source,"RFL_DB.dat"),p.miiPlan.mode,&p.miiPlan);
   if(p.miiPlan.mode!=MiiMode::Replace){mii=changed?"merged and verified":"no missing Miis; destination unchanged";mii+=" (added "+std::to_string(p.miiPlan.added)+", conflicts kept "+std::to_string(p.miiPlan.conflicts)+")";note(miiPlanSummary(p.miiPlan));if(!p.miiPlan.details.empty())note(p.miiPlan.details);}
   else mii=changed?"restored and verified":"already identical";
   note("Miis: "+mii);
  }
  for(auto& item:p.items){
   if(quit||externalIoFault)die("Restore interrupted");
   // A locked NAND must never permit subsequent write operations.
   if((p.ready||p.create)&&!stagePassed)die("NAND restore locked");
   string t=item.name.substr(0,16),file=join(p.source,item.name);
   scanProgress("Restoring",++attempted,p.items.size(),item.label);note("Game: "+item.label);
   if(!eligible(item.state)){++skipped;note("SKIP "+t+": "+planLabel(item.state));uiCounts(restored+created+identical,0,skipped);continue;}
   activeSave=true;
   // Revalidate current state; do not act on stale preflight information.
   UidTable uids;bool readable=false;try{uids=loadUidTable();readable=true;}catch(const std::exception& e){logLine(e.what());}
   auto gp=planGameRestore(file,readable?&uids:nullptr);auto plan=gp.save;
   if(plan.title!=t||plan.state!=item.state||gp.listing!=item.listing||plan.archiveCrc!=item.archiveCrc)die("Title state changed since preflight: "+t);
   Budget next;next.restore();
   Payload before;
   if(plan.state==SaveState::Existing)measureLive(np(titlePath(t),"data"),before);
   next.game(gp.incoming,before,listingWillAdd(gp.listing));next.check();
   note("BEGIN "+t+": "+planLabel(plan.state));
   if(plan.state==SaveState::MissingData||plan.state==SaveState::MissingTitle){createMissingSave(file,&plan);++created;activeSave=false;note("CREATED AND VERIFIED "+t);}
   else if(restoreTitle(file,&plan)){++restored;activeSave=false;note("RESTORED AND VERIFIED "+t);}
   else{++identical;activeSave=false;note("IDENTICAL "+t);}
   if(listingWillAdd(gp.listing)){
    if(quit||externalIoFault)die("Save verified; interrupted before disc listing repair");
    note("BEGIN DISC LISTING "+t);
    if(gp.listing==ListingState::ReadyUnsigned)note("EMPTY-SIGNATURE SOURCE TMD "+t);
    try{applyListing(file,gp.listing);}catch(...){listingFailed++;throw;}
    ++listingAdded;if(gp.listing==ListingState::ReadyUnsigned)++listingUnsignedAdded;note("DISC LISTING ADDED & VERIFIED "+t);
   }else if(gp.listing==ListingState::Preserve){++listingPreserved;note("DISC LISTING PRESERVED "+t);}
   else if(gp.listing!=ListingState::NotApplicable){++listingSkipped;note("DISC LISTING SKIPPED "+t+": "+listingLabel(gp.listing));}
   uiCounts(restored+created+identical,0,skipped);
  }
  r.complete=!quit&&!externalIoFault&&attempted==p.items.size();
 }catch(const std::exception& e){error=e.what();failed++;if(activeSave)gameFailed++;lockRestores();logLine("Bulk restore stopped: "+error);r.details+="STOP: "+error+"\n";}
 unsigned accounted=restored+created+identical+skipped;
 unsigned miiSkip=!p.hasMii,miiNotRun=p.hasMii&&mii=="not attempted",miiFailed=mii=="started; result not verified",miiOk=1-miiSkip-miiNotRun-miiFailed;
 r.warnings=skipped||listingSkipped||listingFailed||miiFailed||p.linkWarning;
 string links;
 if(r.complete&&p.players.supported){
  try{
   auto now=installedSports();
   if(!now.supported||now.crc!=p.players.crc)die("Player file changed");
   auto db=loadNandDB();if(!dbProblem(db).empty())die("Invalid Mii database");
   links="Wii Sports player file CRC matched. "+linkReview(now,db,p.hasMii?(p.incomingSports?&p.miiPlan.source:&p.miiPlan.original):nullptr,r.warnings);
  }catch(const std::exception&){r.warnings=true;links="WARNING: Wii Sports record preservation could not be verified.\n";}
 }else if(p.incomingSports)links="Wii Sports player links not verified.\n";
 r.summary=string(r.complete?"RESTORE SCAN COMPLETE":"RESTORE STOPPED")+"\n"+
  outcomeCounts("Game saves (incl. identical)",restored+created+identical,gameFailed,skipped,p.items.size()-accounted-gameFailed)+
  outcomeCounts("Mii database",miiOk,miiFailed,miiSkip,miiNotRun)+
  outcomeCounts("Disc listings",listingAdded+listingPreserved,listingFailed,listingSkipped,p.listingReady+p.listingPreserved+p.listingSkipped-listingAdded-listingPreserved-listingSkipped-listingFailed)+"Snapshot: "+p.source+"\nMiis: "+mii+"\n"+
  "Existing/empty restored: "+std::to_string(restored)+"\nNew saves created: "+std::to_string(created)+"\nAlready identical: "+std::to_string(identical)+"\nUnsupported skipped: "+std::to_string(skipped)+"\n"+
  "Disc listings added: "+std::to_string(listingAdded)+"\nEmpty-signature originals added: "+std::to_string(listingUnsignedAdded)+"\nDisc content preserved: "+std::to_string(listingPreserved)+"\nDisc listing skips: "+std::to_string(listingSkipped)+"; failed: "+std::to_string(listingFailed)+"\n"+
  "Failures: "+std::to_string(failed)+"; saves unfinished: "+std::to_string(p.items.size()-accounted)+"\n"+
  "Journal: "+journal+"\n";
 if(!error.empty())r.summary+="STOP: "+error+"\n";
 r.summary+=links;
 r.summary+=timer.summary()+"Saves without listing metadata may need first launch.\n";
 if(!externalIoFault){try{journalLine(journal,r.summary);}catch(...){r.complete=false;r.summary="WARNING: restore journal not finalized. Stop and keep backups.\n"+r.summary;lockRestores();}}
 logLine(r.summary);return r;
}
#include "backup_manager.h"
#include "snapshot_extras.h"
#include "game_status.h"
#if defined(NAND_INSPECTOR) || defined(HOST_TEST)
#include "nand_audit.h"
#endif
#if defined(LISTING_RECOVERY_APP) || defined(HOST_TEST)
#include "listing_recovery.h"
#endif
#ifndef HOST_TEST
static void clear(){printf("\x1b[2J\x1b[1;1H");fflush(stdout);}
enum Key{NONE,UP,DOWN,A,B,HOME,LEFT,RIGHT,PLUS,MINUS,POINTER};
static Key key(bool navRepeat=false,bool pointerEvents=false){
 unsigned heldFrames=0;
 while(!quit){
  WPAD_ScanPads();PAD_ScanPads();u32 w=WPAD_ButtonsDown(0);u16 g=PAD_ButtonsDown(0);
  bool moved=pointerEvents&&gui.pollPointer();
  gui.remote(w!=0);
  if((w&WPAD_BUTTON_HOME)||(g&PAD_BUTTON_START))return HOME;
  if((w&WPAD_BUTTON_UP)||(g&PAD_BUTTON_UP)){gui.useButtons();return UP;}
  if((w&WPAD_BUTTON_DOWN)||(g&PAD_BUTTON_DOWN)){gui.useButtons();return DOWN;}
  if((w&WPAD_BUTTON_LEFT)||(g&PAD_BUTTON_LEFT)){gui.useButtons();return LEFT;}
  if((w&WPAD_BUTTON_RIGHT)||(g&PAD_BUTTON_RIGHT)){gui.useButtons();return RIGHT;}
  if((w&WPAD_BUTTON_B)||(g&PAD_BUTTON_B))return B;
  if((w&WPAD_BUTTON_A)||(g&PAD_BUTTON_A)){if(!w)gui.useButtons();return A;}
  if((w&WPAD_BUTTON_PLUS)||(g&PAD_TRIGGER_R))return PLUS;
  if(w&WPAD_BUTTON_MINUS)return MINUS;
  if(navRepeat){
   u32 wh=WPAD_ButtonsHeld(0);u16 gh=PAD_ButtonsHeld(0);
   Key direction=NONE;
   if((wh&WPAD_BUTTON_UP)||(gh&PAD_BUTTON_UP))direction=UP;
   else if((wh&WPAD_BUTTON_DOWN)||(gh&PAD_BUTTON_DOWN))direction=DOWN;
   else if((wh&WPAD_BUTTON_LEFT)||(gh&PAD_BUTTON_LEFT))direction=LEFT;
   else if((wh&WPAD_BUTTON_RIGHT)||(gh&PAD_BUTTON_RIGHT)){direction=RIGHT;}
   if(direction==NONE)heldFrames=0;
   else if(++heldFrames>=12){gui.useButtons();return direction;}
  }
  if(moved)return POINTER;
  VIDEO_WaitVSync();
 }
 return HOME;
}
static void header(const string& s){clear();guiTitle=s;guiNotes.clear();gui.begin(s);
#ifdef NAND_INSPECTOR
 printf(" SaveBridge Inspector 0.2.3  |  %s\n",s.c_str());
#elif defined(LISTING_RECOVERY_APP)
 printf(" SaveBridge Listing Test 0.3.1  |  %s\n",s.c_str());
#else
 printf(" SaveBridge Wii 0.4.7  |  %s\n",s.c_str());
#endif
 printf(" --------------------------------------------------------\n\n");}
static void waitReturn(){
 // Preserve the original console for hardware diagnostics and any legacy
 // screen whose text was printed directly rather than via progress().
 bool info=gui.active()&&!guiNotes.empty()&&
  (guiTitle.find("details")!=string::npos||guiTitle.find("failed")!=string::npos||guiTitle=="Storage I/O stopped"||guiTitle=="Backup game archives"||guiTitle=="Installed save titles");
 if(info){
  auto lines=sbwgui::wrap(guiNotes);int page=0,n=sbwgui::pages(lines.size(),sbwgui::DETAIL_ROWS);
  for(;;){
   gui.frame([&](sbwgui::Surface& sf){sbwgui::drawPage(sf,guiTitle,"Information",lines,page,sbwgui::DETAIL_ROWS,"D-pad: Pages   A/B: Back   +: Console");});
   auto k=key(true);if(k==HOME){quit=true;return;}if(k==A||k==B)return;
   if(k==PLUS)break;
   if(k==UP||k==LEFT||k==MINUS)page=std::max(0,page-1);
   if(k==DOWN||k==RIGHT)page=std::min(n-1,page+1);
  }
 }
 gui.consoleView();printf("\nA/B: return   HOME: exit\n");
 for(;;){auto k=key();if(k==HOME){quit=true;return;}if(k==A||k==B)return;}
}
// Long scans can leave queued remote presses. Display the final result on a
// clean screen, ignore A, and require B after a stable neutral interval.
static void consoleSize(int& cols,int& rows){
 cols=72;rows=26;CON_GetMetrics(&cols,&rows);cols=std::max(32,cols-2);rows=std::max(14,rows-1);
}
static string fitLine(const string& s,int width){
 return int(s.size())<=width?s:s.substr(0,std::max(0,width-3))+"...";
}
// Wrap paths and summaries so all counts/errors stay accessible on 480i.
static vector<string> wrapLines(const string& text,int width){
 vector<string> lines;
 for(size_t p=0;p<text.size();){
  size_t end=text.find('\n',p);if(end==string::npos)end=text.size();
  string line=text.substr(p,end-p);p=end+1;
  while(line.size()>size_t(width)){
   size_t split=line.rfind(' ',width);
   if(split==string::npos||!split)split=width;
   lines.push_back(line.substr(0,split));line.erase(0,split);
   if(!line.empty()&&line[0]==' ')line.erase(0,1);
  }
  lines.push_back(line);
 }
 if(lines.empty())lines.push_back("");
 return lines;
}
static void waitScanResult(const string& title,const ScanResult& result,const string& filename){
 string report=saveScanReport(result,filename);
 if(gui.active()){
  auto groups=sbwgui::parseCounts(result.summary);
  auto detail=sbwgui::wrap(result.summary+"\n"+report+(result.details.empty()?"":"\n\nDetails:\n"+result.details));
  int group=0,page=0,dp=sbwgui::pages(detail.size(),sbwgui::DETAIL_ROWS);
  bool showingDetails=groups.empty(),ready=false;
  bool reportSaved=report.rfind("Report: ",0)==0;
  auto draw=[&](){
   gui.frame([&](sbwgui::Surface& sf){
    if(showingDetails)sbwgui::drawPage(sf,title,"Detailed report",detail,page,sbwgui::DETAIL_ROWS,ready?"A: Summary   D-pad: Pages   B: Menu":"Release all buttons...");
    else{
     string message=result.summary.find("SPACE BLOCKED:")!=string::npos?"Insufficient or unknown space. A: Details":!result.complete?"Review details before retrying.":!reportSaved?"Report not saved; view details.":result.warnings?"Review skipped or failed items in details.":"Full report saved to SD/USB.";
     sbwgui::drawResults(sf,title,groups[group],group,groups.size(),result.complete,result.warnings||!reportSaved,ready,message);
    }
   });
  };
  draw();unsigned neutral=0;
  while(!quit&&neutral<60){
   WPAD_ScanPads();PAD_ScanPads();
   if(WPAD_ButtonsHeld(0)||PAD_ButtonsHeld(0)||WPAD_ButtonsDown(0)||PAD_ButtonsDown(0))neutral=0;else neutral++;
   VIDEO_WaitVSync();
  }
  if(quit)return;
  ready=true;
  for(;;){
   draw();auto k=key(true);
   if(k==HOME){quit=true;return;}if(k==B){logLine("Scan results dismissed by B");return;}
   if(k==A&&!groups.empty()){showingDetails=!showingDetails;gui.feedback();continue;}
   int& pos=showingDetails?page:group;int max=showingDetails?dp-1:int(groups.size())-1;
   if(k==LEFT||k==UP||k==MINUS)pos=std::max(0,pos-1);
   if(k==RIGHT||k==DOWN||k==PLUS)pos=std::min(max,pos+1);
  }
 }
 int cols,rows;consoleSize(cols,rows);int pageSize=std::max(6,rows-8);
 auto lines=wrapLines(result.summary+"\n"+report+(result.details.empty()?"":"\n\nDetails:\n"+result.details),cols-2);
 int pages=(lines.size()+pageSize-1)/pageSize,page=0;
 auto draw=[&](bool ready){
  header(title);gui.consoleView();printf(" %s  |  Page %d/%d\n\n",result.complete?(result.warnings?"COMPLETE WITH WARNINGS":"COMPLETE"):"STOPPED / INCOMPLETE",page+1,pages);
  for(int i=page*pageSize;i<std::min<int>((page+1)*pageSize,lines.size());++i)printf(" %s\n",lines[i].c_str());
  printf("\n %s\n",ready?"D-pad: pages   B: menu   HOME: exit":"Release all buttons...");fflush(stdout);
 };
 draw(false);
 unsigned neutral=0;
 while(!quit&&neutral<60){
  WPAD_ScanPads();PAD_ScanPads();
  if(WPAD_ButtonsHeld(0)||PAD_ButtonsHeld(0)||WPAD_ButtonsDown(0)||PAD_ButtonsDown(0))neutral=0;
  else neutral++;
  VIDEO_WaitVSync();
 }
 if(quit)return;
 for(;;){
  draw(true);Key k=key(true);if(k==HOME){quit=true;return;}if(k==B){logLine("Scan results dismissed by B");return;}
  if(k==LEFT||k==UP)page=std::max(0,page-1);
  if(k==RIGHT||k==DOWN)page=std::min(pages-1,page+1);
 }
}
static string dashboardSpace;static int dashboardUsage=-1;
static int menu(const string& h,const vector<string>& items,const string& sub="",int initial=0,const vector<sbwgui::SourceRow>* sources=nullptr){
 if(items.empty())die("No entries found");
 if(gui.active()){
  const bool dashboard=h=="Main menu"&&(items.size()>=7&&items.size()<=9);
  int sel=std::clamp(initial,0,int(items.size())-1);
  int previous=-1;
  // Don't carry pointer selection across menus until fresh IR movement.
  gui.useButtons();
  for(;;){
   gui.animate(previous<0,sel!=previous,[&](sbwgui::Surface& sf){sbwgui::drawMenu(sf,h,items,sub,sel,dashboard,gui.x(),gui.y(),dashboardSpace,dashboardUsage,sources);});previous=sel;
   auto k=key(true,true);
   int page=sel/sbwgui::LIST_ROWS;
   int hit=gui.pointing()?sbwgui::hit(dashboard,items.size(),page,gui.x(),gui.y()):-1;
   if(k==POINTER){if(hit>=0)sel=hit;continue;}
   if(k==HOME){quit=true;return -1;}if(k==B)return -1;
   if(k==A){
    if(gui.pointing()){
     if(hit>=0){gui.feedback();return hit;}
     if(!dashboard&&sbwgui::prevButton.contains(gui.x(),gui.y())&&page>0){sel=std::max(0,sel-sbwgui::LIST_ROWS);continue;}
     if(!dashboard&&sbwgui::nextButton.contains(gui.x(),gui.y())&&page+1<sbwgui::pages(items.size())){sel=std::min(int(items.size())-1,sel+sbwgui::LIST_ROWS);continue;}
     continue; // A over empty space never activates another selection.
    }
    gui.feedback();return sel;
   }
   if(k==UP)sel=sbwgui::moveSelection(sel,items.size(),dashboard,0,-1);
   if(k==DOWN)sel=sbwgui::moveSelection(sel,items.size(),dashboard,0,1);
   if(k==LEFT||k==MINUS)sel=sbwgui::moveSelection(sel,items.size(),dashboard,-1,0);
   if(k==RIGHT||k==PLUS)sel=sbwgui::moveSelection(sel,items.size(),dashboard,1,0);
  }
 }
 int cols,rows;consoleSize(cols,rows);
 int pageSize=std::max(5,std::min(15,rows-9));
 int pages=(items.size()+pageSize-1)/pageSize;
 int sel=std::max(0,std::min<int>(initial,items.size()-1));
 for(;;){
  header(h);gui.consoleView();if(!sub.empty())printf(" %s\n\n",fitLine(sub,cols-2).c_str());
  int start=(sel/pageSize)*pageSize,end=std::min<int>(start+pageSize,items.size());
  for(int i=start;i<end;i++)printf(" %s  %s\n",i==sel?">":" ",fitLine(items[i],cols-5).c_str());
  printf("\n %d/%d",sel+1,(int)items.size());
  if(pages>1)printf("  |  Page %d/%d (Left/Right)",sel/pageSize+1,pages);
  printf("\n D-pad: move   A: select   B: back   HOME: exit\n");fflush(stdout);
  auto k=key(true);if(k==HOME){quit=true;return -1;}if(k==B)return -1;if(k==A)return sel;
  if(k==UP)sel=(sel+items.size()-1)%items.size();
  if(k==DOWN)sel=(sel+1)%items.size();
  if(k==LEFT)sel=std::max(0,sel-pageSize);
  if(k==RIGHT)sel=std::min<int>(items.size()-1,sel+pageSize);
 }
}
static void waitNeutral(){
 unsigned neutral=0;
 while(!quit&&neutral<30){
  WPAD_ScanPads();PAD_ScanPads();
  if(WPAD_ButtonsHeld(0)||PAD_ButtonsHeld(0)||WPAD_ButtonsDown(0)||PAD_ButtonsDown(0))neutral=0;
  else neutral++;
  VIDEO_WaitVSync();
 }
}
[[maybe_unused]] static bool confirm(const string& msg,bool needsFullBackup=false){
 int cols,rows;consoleSize(cols,rows);
 string message=msg+"\n\nExisting data will be backed up first.\nKeep power on; do not remove SD/USB.\nBootMii NAND backup strongly recommended.";
 if(needsFullBackup)message+="\nExperimental restore option: continue ONLY with a verified full destination NAND backup and working recovery method. PLUS confirms you have both.";
 if(gui.active()){
  auto lines=sbwgui::wrap(message);int n=sbwgui::pages(lines.size(),sbwgui::DETAIL_ROWS),page=0;
  auto draw=[&](bool ready){gui.frame([&](sbwgui::Surface& sf){
   sbwgui::drawPage(sf,"Confirm NAND restore","WARNING: Wii NAND will be modified",lines,page,sbwgui::DETAIL_ROWS,
    !ready?"Release all buttons...":page+1<n?"D-pad: Pages   B: Cancel":"PLUS (GC R): Confirm   B: Cancel",sbwgui::amber);
  });};
  draw(false);waitNeutral();if(quit)return false;
  for(;;){
   draw(true);auto k=key(true);if(k==PLUS&&page==n-1)return true;
   if(k==B)return false;
   if(k==HOME){quit=true;return false;}
   if(k==LEFT||k==UP||k==MINUS)page=std::max(0,page-1);
   if(k==RIGHT||k==DOWN)page=std::min(n-1,page+1);
  }
 }
 auto lines=wrapLines(message,cols-2);
 int pageSize=std::max(5,rows-8),pages=(lines.size()+pageSize-1)/pageSize,page=0;
 auto draw=[&](bool ready){
  header("Confirm NAND restore");gui.consoleView();printf(" Page %d/%d\n",page+1,pages);
  for(int i=page*pageSize;i<std::min<int>((page+1)*pageSize,lines.size());++i)printf(" %s\n",lines[i].c_str());
  printf("\n %s\n",!ready?"Release all buttons...":page+1<pages?"D-pad: pages   B: cancel (review all pages)":"D-pad: pages   B: cancel   PLUS (GC R): continue");
  fflush(stdout);
 };
 draw(false);waitNeutral();if(quit)return false;
 for(;;){draw(true);auto k=key(true);if(k==PLUS&&page==pages-1)return true;if(k==B)return false;if(k==HOME){quit=true;return false;}if(k==LEFT||k==UP)page=std::max(0,page-1);if(k==RIGHT||k==DOWN)page=std::min(pages-1,page+1);}
}

static string chooseSource(const string& only="",SourceFor use=SourceFor::Any){
 struct Entry{string path,number;time_t when;sbwgui::SourceRow row;};
 vector<Entry> entries;
 header("Reading backup contents");
 for(string group:{"backups","rollback","import"}){
  if(!only.empty()&&group!=only)continue;
  bool rollback=group=="rollback",imported=group=="import";
  string base=join(root,group);
  vector<string> slots;
  if(imported)slots.push_back("");
  else{
   DIR* d=opendir(base.c_str());
   if(!d){if(errno==ENOENT)continue;die("Cannot list "+base);}
   for(;;){
    errno=0;auto e=readdir(d);
    if(!e){int error=errno;closedir(d);if(error)die("Cannot enumerate "+base);break;}
    if(!slotNumber(e->d_name,group).empty())slots.emplace_back(e->d_name);
   }
  }
  for(auto& n:slots){
   if(quit||externalIoFault)return {};
   string path=imported?base:join(base,n);struct stat st{};
   if(stat(path.c_str(),&st)||!S_ISDIR(st.st_mode))continue;
   auto info=snapshotInfo(path);
   if((imported&&!info.files)||!compatibleSource(info,use))continue;
   string number=slotNumber(n,group);
   string title=imported?"Import folder":(rollback?string("Rollback"):snapshotKind(info))+" #"+number;
   auto created=createdTime(path);
   time_t when=created?created:(info.modified?info.modified:st.st_mtime);
   string date=info.incomplete?"INCOMPLETE - check files":info.invalid?"INVALID - verify backup":string(created?"Created  ":"Modified  ")+dateLabel(when);
   int icon=imported?4:rollback?1:info.games?(info.hasMii?0:2):info.hasMii?3:4;
   entries.push_back({path,number,when,{title,date,inventoryLabel(info),icon}});
  }
 }
 if(entries.empty()){header("No matching backups");progress("No compatible saves found on this device.");waitReturn();return {};}
 std::sort(entries.begin(),entries.end(),[](const Entry& a,const Entry& b){
  if(a.when!=b.when)return a.when>b.when;
  if(a.number!=b.number)return a.number>b.number;
  return a.path>b.path;
 });
 vector<sbwgui::SourceRow> rows;vector<string> labels;
 for(auto& e:entries){
  rows.push_back(e.row);
  labels.push_back(e.row.title+" | "+e.row.counts+" | "+e.row.date);
 }
 string title=only=="rollback"?"Select rollback snapshot":use==SourceFor::Games?"Select game backup":
  use==SourceFor::MiiDatabase||use==SourceFor::MiiMerge?"Select Mii backup":"Select backup source";
 int i=menu(title,labels,use==SourceFor::Any?"Newest first  |  Choose a snapshot":"Compatible backups  |  Newest first",0,&rows);
 return i<0?"":entries[i].path;
}
// The current libfat compatibility mount does not enumerate partitions. Use
// the installed DVM API to discover them and verify the mounted root before
// offering a volume. All startup discovery is read-only.
struct StorageVolume { string name, label; };
static string detectionLog;
static string iosStartupReport;
static void detectLine(const string& line){
 detectionLog+=line+"\n";printf("%s\n",line.c_str());fflush(stdout);
}
static void unmountVolumes(vector<StorageVolume>& volumes){
 for(auto& v:volumes)fatUnmount((v.name+":").c_str());
 volumes.clear();
}
static bool mountCandidate(DvmDisc* disc, const string& base, sec_t start,
                           vector<StorageVolume>& volumes, unsigned& found){
 string name=base+(found?std::to_string(found+1):"");
 if(!dvmMountVolume(name.c_str(),disc,start,"vfat")){
  detectLine(base+" LBA "+std::to_string(start)+": mount failed");return false;
 }
 string dir=name+":/";
 DIR* d=opendir(dir.c_str());
 if(!d){
  detectLine(base+" LBA "+std::to_string(start)+": root unreadable (errno "+std::to_string(errno)+")");
  fatUnmount((name+":").c_str());return false;
 }
 closedir(d);
 struct stat ast{};
 bool app=stat((dir+"apps/savebridge_wii/boot.dol").c_str(),&ast)==0;
 if(!app&&errno!=ENOENT&&errno!=ENOTDIR)
  detectLine(name+": app file check error "+std::to_string(errno));
 string label=dir+" (FAT; LBA "+std::to_string(start)+")"+(app?" [app]":"");
 volumes.push_back({name,label});found++;
 detectLine("Mounted "+label);
 return true;
}
// A guarded USB filesystem transport with a READ-ONLY cache. All media
// writes are synchronous write-through, within the validated FAT32 partition.
// No delayed dirty pages, no retries of failed writes.
struct UsbStats{
 unsigned readCalls=0,writeCalls=0,readRetries=0,readErrors=0,writeErrors=0,cacheHits=0;
 u32 lastRead=0,lastWrite=0,failedLba=0,failedCount=0;
 const char* failedOp="none";
};
static UsbStats usbStats;
static constexpr unsigned USB_PAGE_SECTORS=32,USB_CACHE_PAGES=4;
static unsigned char usbBounce[USB_PAGE_SECTORS*4096] __attribute__((aligned(32)));
struct UsbPage{uint64_t first=0;u32 size=0;bool valid=false;};
struct GuardedUsbDisc: DvmDisc{
 DvmDisc* inner=nullptr;
 uint64_t start=0,end=0;
 bool writeLocked=false,readAhead=true;
 unsigned char* cache=nullptr;
 UsbPage page[USB_CACHE_PAGES]{};
 unsigned nextPage=0;
};
static bool usbIoFail(GuardedUsbDisc* g,const char* op,u32 lba,u32 count,bool write){
 usbStats.failedOp=op;usbStats.failedLba=lba;usbStats.failedCount=count;
 if(write)usbStats.writeErrors++;else usbStats.readErrors++;
 g->writeLocked=true;externalIoFault=true;lockRestores();return false;
}
static bool usbRange(const GuardedUsbDisc* g,u32 lba,u32 count){
 return count&&uint64_t(lba)>=g->start&&uint64_t(lba)+count<=g->end;
}
static void usbGuardDestroy(DvmDisc* d){
 auto* g=static_cast<GuardedUsbDisc*>(d);
 free(g->cache);dvmDiscRemoveUser(g->inner);delete g;
}
static bool usbProbeExpired(){
 // Check between commands only. Never interrupt an in-flight write.
 return usbProbeDeadline&&gettime()>=usbProbeDeadline;
}
static bool usbRawRead(GuardedUsbDisc* g,void* buffer,u32 lba,u32 count){
 if(usbProbeExpired())return usbIoFail(g,"TEST READ TIMEOUT",lba,count,false);
 usbStats.readCalls++;usbStats.lastRead=lba;
 if(usbProbeTrace&&(usbStats.readCalls%64==0))
  progress("USB reading LBA "+std::to_string(lba)+" ("+std::to_string(usbStats.readCalls)+" reads)");
 return dvmDiscReadSectors(g->inner,buffer,lba,count);
}
static bool usbGuardRead(DvmDisc* d,void* buffer,sec_t lba,sec_t count){
 auto* g=static_cast<GuardedUsbDisc*>(d);
 if(!usbRange(g,lba,count))return usbIoFail(g,"READ RANGE",lba,count,false);
 const size_t ss=size_t(1)<<d->sector_shift;
 auto* out=static_cast<unsigned char*>(buffer);
 while(count){
  if(usbProbeExpired())return usbIoFail(g,"TEST READ TIMEOUT",lba,count,false);
  // For small metadata reads, reuse 32-sector aligned pages. A disk that
  // rejects a multi-sector prefetch falls back to exact single-sector reads.
  if(g->cache){
   unsigned pageSize=g->readAhead?USB_PAGE_SECTORS:1;
   uint64_t first=g->start+((uint64_t(lba)-g->start)/pageSize)*pageSize;
   unsigned slot=USB_CACHE_PAGES;
   for(unsigned i=0;i<USB_CACHE_PAGES;i++)
    if(g->page[i].valid&&g->page[i].first==first){slot=i;usbStats.cacheHits++;break;}
   if(slot==USB_CACHE_PAGES){
    slot=g->nextPage++%USB_CACHE_PAGES;
    auto& p=g->page[slot];p.valid=false;
    u32 n=std::min<uint64_t>(pageSize,g->end-first);
    unsigned char* dst=g->cache+size_t(slot)*USB_PAGE_SECTORS*ss;
    if(usbRawRead(g,dst,u32(first),n)){p.first=first;p.size=n;p.valid=true;}
    else{
     if(externalIoFault)return false;
     if(!g->readAhead)return usbIoFail(g,"READ",lba,1,false);
     g->readAhead=false;usbStats.readRetries++;
     for(auto& page:g->page)page.valid=false;
     if(usbProbeTrace)progress("USB read-ahead rejected; using cached single-sector reads");
     continue;
    }
   }
   auto& p=g->page[slot];u32 off=uint64_t(lba)-p.first;
   u32 n=std::min<u32>(count,p.size-off);
   memcpy(out,g->cache+(size_t(slot)*USB_PAGE_SECTORS+off)*ss,size_t(n)*ss);
   out+=size_t(n)*ss;lba+=n;count-=n;continue;
  }
  if(!usbRawRead(g,usbBounce,lba,1)){
   if(externalIoFault)return false;
   return usbIoFail(g,"READ",lba,1,false);
  }
  memcpy(out,usbBounce,ss);out+=ss;lba++;count--;
 }
 return true;
}
static bool usbGuardWrite(DvmDisc* d,const void* buffer,sec_t lba,sec_t count){
 auto* g=static_cast<GuardedUsbDisc*>(d);
 if(g->writeLocked)return false;
 if(!usbWritesAllowed)return usbIoFail(g,"READ-ONLY BLOCK",lba,count,true);
 if(!usbRange(g,lba,count))return usbIoFail(g,"WRITE RANGE",lba,count,true);
 const size_t ss=size_t(1)<<d->sector_shift;
 auto* in=static_cast<const unsigned char*>(buffer);
 while(count){
  if(usbProbeExpired())return usbIoFail(g,"TEST WRITE TIMEOUT",lba,count,true);
  // Keep metadata writes small; move larger data in bounded chunks.
  u32 n=std::min<u32>(count,8);
  // Invalidate overlapping cached reads BEFORE any disk write.
  for(auto& p:g->page)
   if(p.valid&&uint64_t(lba)<p.first+p.size&&p.first<uint64_t(lba)+n)p.valid=false;
  memcpy(usbBounce,in,size_t(n)*ss);usbStats.writeCalls++;usbStats.lastWrite=lba;
  if(usbProbeTrace&&(usbStats.writeCalls<=24||usbStats.writeCalls%64==0))
   progress("USB WRITE LBA "+std::to_string(lba)+" ("+std::to_string(n)+" sector(s))");
  if(!dvmDiscWriteSectors(g->inner,usbBounce,lba,n))
   return usbIoFail(g,"WRITE",lba,n,true);
  in+=size_t(n)*ss;lba+=n;count-=n;
 }
 return true;
}
static void usbGuardFlush(DvmDisc* d){dvmDiscFlush(static_cast<GuardedUsbDisc*>(d)->inner);}
static const DvmDiscIface usbGuardIface={usbGuardDestroy,usbGuardRead,usbGuardWrite,usbGuardFlush};
static DvmDisc* usbGuard(DvmDisc* inner,const sbwstorage::Candidate& part){
 auto* g=new GuardedUsbDisc;
 static_cast<DvmDisc&>(*g)=*inner;g->vt=&usbGuardIface;g->num_users=0;
 g->inner=inner;g->start=part.start;g->end=uint64_t(part.start)+part.sectors;
 g->num_sectors=g->end>UINT32_MAX?UINT32_MAX:sec_t(g->end);
 size_t bytes=size_t(USB_PAGE_SECTORS)*USB_CACHE_PAGES*(size_t(1)<<g->sector_shift);
 g->cache=static_cast<unsigned char*>(memalign(32,bytes));g->readAhead=g->cache!=nullptr;
 dvmDiscAddUser(inner);return g;
}
static void printUsbStats(){
 printf("USB calls: read %u, write %u, read retries %u\n",usbStats.readCalls,usbStats.writeCalls,usbStats.readRetries);
 printf("USB errors: read %u, write %u, cache hits %u\n",usbStats.readErrors,usbStats.writeErrors,usbStats.cacheHits);
 if(usbStats.readErrors||usbStats.writeErrors)
  printf("USB fault: %s at LBA %u (count %u)\n",usbStats.failedOp,usbStats.failedLba,usbStats.failedCount);
 else printf("Last read LBA %u / write LBA %u\n",usbStats.lastRead,usbStats.lastWrite);
 fflush(stdout);
}
static bool scanDevice(const char* name,const DISC_INTERFACE* iface,vector<StorageVolume>& volumes){
 string base=name;
 // dvmDiscCreate calls both startup and isInserted; failure means we have
 // not yet reached filesystem/partition probing.
 DvmDisc* raw=dvmDiscCreate(iface);
 if(!raw){
  detectLine(base+": device initialization/detection failed");
  if(base=="usb"){
   int rc=USB_Initialize();
   if(rc<0)detectLine("USB subsystem error: "+std::to_string(rc));
   else{
    usb_device_entry devices[8] __attribute__((aligned(32)))={};
    u8 count=0;
    rc=USB_GetDeviceList(devices,8,8,&count); // mass storage interface class
    detectLine("USB mass storage enumeration: "+std::to_string(rc)+", devices: "+std::to_string(count));
   }
  }
  return false;
 }
 dvmDiscAddUser(raw);
 detectLine(base+": device detected, sector size "+std::to_string(1u<<raw->sector_shift));
 if(base=="usb"){
  // Read individual sectors with the actual USB interface. No DVM partition
  // scan (which can reject the entire disk) and no guessed LBA fallback.
  // The FAT32 boot-sector probe uses single reads; mounting uses the
  // guarded read-only cache above.
  const unsigned ss=1u<<raw->sector_shift;
  auto result=sbwstorage::scan(ss,[&](u32 lba,u8* dst){
   return sbwstorage::probeRead(lba,dst,ss,[&](u32 sector,u8* buffer){
    return !quit&&dvmDiscReadSectors(raw,buffer,sector,1);
   },[&](){++usbStats.readRetries;usleep(100000);});
  });
  for(auto& line:result.log)detectLine(line);
  if(usbStats.readRetries)detectLine("USB partition read retries: "+std::to_string(usbStats.readRetries));
  unsigned found=0;
  for(auto& part:result.volumes){
   DvmDisc* guarded=usbGuard(raw,part);
   dvmDiscAddUser(guarded);
   mountCandidate(guarded,base,part.start,volumes,found);
   dvmDiscRemoveUser(guarded);
  }
  detectLine("USB FAT32 volumes mounted: "+std::to_string(found));
  dvmDiscRemoveUser(raw);
  return found!=0;
 }
 DvmPartInfo parts[16]{};
 unsigned n=dvmReadPartitionTable(raw,parts,16,DVM_IDENT_FSTYPE);
 n=std::min(n,16u);
 detectLine(base+": "+std::to_string(n)+" partition(s) reported");
 // Own a reference across all candidate mounts; each successful mount owns
 // its own reference, released by unmount. Use a single cache per device.
 DvmDisc* disc=dvmDiscCacheCreate(raw,8,16);
 dvmDiscAddUser(disc);
 dvmDiscRemoveUser(raw);
 unsigned found=0;
 std::set<sec_t> tried;
 bool recognizedNonFat=false;
 for(unsigned i=0;i<n;i++){
  auto& p=parts[i];
  string type=p.fstype?p.fstype:"unknown";
  detectLine(base+" part "+std::to_string(i+1)+": "+type+" @ "+std::to_string(p.start_sector));
  if(type=="vfat"&&tried.insert(p.start_sector).second)
   mountCandidate(disc,base,p.start_sector,volumes,found);
  else if(type!="vfat"&&type!="unknown")recognizedNonFat=true;
 }
 // Preserve compatibility with superfloppy media and FAT filesystems that
 // the partition identifier did not recognize. Don't try a known non-FAT
 // disk with no FAT candidates.
 if(!found&&!recognizedNonFat&&tried.insert(0).second)
  mountCandidate(disc,base,0,volumes,found);
 dvmDiscRemoveUser(disc);
 return found!=0;
}
static void discoverStorage(vector<StorageVolume>& volumes){
 detectionLog.clear();usbStats={};externalIoFault=false;usbWritesAllowed=false;header("Storage detection");
 detectLine(iosStartupReport);
 detectLine("IOS "+std::to_string(IOS_GetVersion())+" | read-only scan");
 // The IOS preparation/reload is COMPLETE before this function is called.
 // Retry USB detection to allow slower enclosures time to become ready.
 for(unsigned i=1;i<=4&&!quit;i++){
  if(i>1){header("Storage detection");printf("IOS %d | read-only scan\n",IOS_GetVersion());}
  usbStats={};externalIoFault=false;
  detectLine("USB attempt "+std::to_string(i)+"/4");
  if(scanDevice("usb",&__io_usbstorage,volumes))break;
  if(i<4&&!quit)sleep(i);
 }
 if(volumes.empty()&&!quit)detectLine("USB unavailable. Check power, USB port and FAT32. Choose Rescan to retry.");
 if(!quit)scanDevice("sd",&__io_wiisd,volumes);
}
// Normal startup only mounts and opens ISFS. Output folders and diagnostic
// log are created lazily after an operation is selected. No synthetic USB
// writes or screen pauses on the normal launch path.
static bool outputReady=false;
static void prepareOutput(const string& device){
 if(externalIoFault)die("Storage I/O fault; exit and preserve backups");
 if(outputReady)return;
 if(device.rfind("usb",0)==0)usbWritesAllowed=true;
 for(auto& folder:vector<string>{root,join(root,"import"),join(root,"backups"),join(root,"rollback")})mk(folder);
 logPath=join(root,"diagnostics_v0404.txt");
 logLine("---- SaveBridge 0.4.7 session ----");logLine(detectionLog);
 logLine("Mounted device "+device+"; root "+root+"; IOS "+std::to_string(IOS_GetVersion())+"; NAND access "+(canRestore?"enabled":"not enabled"));
 if(externalIoFault)die("Storage initialization failed");
 outputReady=true;
}
#include "review_ui.h"
static bool confirmBackup(const string& msg){
 if(gui.active()){
  auto lines=sbwgui::wrap(msg+"\n\nKeep power on; do not remove SD/USB.\nNo NAND changes will be made.");
  int n=sbwgui::pages(lines.size(),sbwgui::DETAIL_ROWS),page=0;
  auto draw=[&](bool ready){gui.frame([&](sbwgui::Surface& sf){
   sbwgui::drawPage(sf,"Confirm backup","Read-only NAND operation",lines,page,sbwgui::DETAIL_ROWS,
    !ready?"Release all buttons...":page+1<n?"D-pad: Pages   B: Cancel":"A: Continue   B: Cancel");
  });};
  draw(false);waitNeutral();if(quit)return false;
  for(;;){draw(true);auto k=key(true);if(k==A&&page==n-1)return true;if(k==B)return false;
   if(k==HOME){quit=true;return false;}
   if(k==LEFT||k==UP||k==MINUS)page=std::max(0,page-1);
   if(k==RIGHT||k==DOWN)page=std::min(n-1,page+1);
  }
 }
 header("Confirm operation");gui.consoleView();printf("%s\n\nKeep power on; do not remove the SD/USB device.\nNo NAND changes will be made.\nRelease buttons...\n",msg.c_str());fflush(stdout);
 waitNeutral();if(quit)return false;printf("\nA: continue   B: cancel   HOME: exit\n");fflush(stdout);
 for(;;){auto k=key();if(k==A)return true;if(k==B)return false;if(k==HOME){quit=true;return false;}}
}
static vector<string> gameMenuLabels(const vector<NamedGame>& games){
 int cols,rows;consoleSize(cols,rows);vector<string> labels;
 if(gui.active()){for(auto& g:games){auto code=sbwnames::gameCode(g.id);if(code.empty()||g.id.substr(0,8)!="00010000")code=g.id;labels.push_back(g.name+" ["+code+"]");}return labels;}
 for(auto& g:games){auto code=sbwnames::gameCode(g.id);if(code.empty()||g.id.substr(0,8)!="00010000")code=g.id;string suffix=" ["+code+"]";labels.push_back(fitLine(g.name,std::max(4,cols-5-int(suffix.size())))+suffix);}
 return labels;
}
// Keep the original item ID across pages and views. Artwork is display-only.
template<class Item,class Id,class Factory>
static int cardPicker(const string& title,const vector<Item>& games,int& cursor,std::set<Id>* selected,Factory makeCard){
 if(games.empty())return -1;
 sbwgui::CoverFocus focus{std::clamp(cursor,0,int(games.size())-1),-1};
 int loadedPage=-1,prevItem=-1,prevButton=-1,prevCount=-1;
 vector<sbwgui::CoverCard> cards;gui.useButtons();
 bool multi=selected!=nullptr;
 for(;;){
  cursor=focus.selected;
  int page=focus.selected/sbwgui::COVER_PER_PAGE,first=page*sbwgui::COVER_PER_PAGE;
  if(page!=loadedPage){
   cards.clear();
   for(int i=first;i<std::min<int>(games.size(),first+sbwgui::COVER_PER_PAGE);i++){
    if(quit||externalIoFault)break;
    cards.push_back(makeCard(games[i],i));
   }
   loadedPage=page;
  }
  if(externalIoFault)die("Storage I/O fault while reading covers");
  if(quit)return -1;
  if(selected)for(unsigned j=0;j<cards.size();j++)cards[j].checked=selected->count(games[first+j].id);
  unsigned picked=multi?selected->size():0;
  bool entering=prevItem<0||prevItem/sbwgui::COVER_PER_PAGE!=page;
  gui.animate(entering,prevItem!=focus.selected||prevButton!=focus.control||prevCount!=int(picked),[&](sbwgui::Surface& sf){sbwgui::drawCoverGrid(sf,title,cards,first,games.size(),focus.selected,multi,picked,gui.x(),gui.y(),focus.control);});prevItem=focus.selected;prevButton=focus.control;prevCount=picked;
  auto k=key(true,true);
  int hit=gui.pointing()?sbwgui::coverHit(games.size(),page,gui.x(),gui.y()):-1;
  int ctrl=gui.pointing()?sbwgui::coverControlHit(games.size(),page,gui.x(),gui.y(),multi,picked!=0):-1;
  if(k==POINTER){if(hit>=0){focus={hit,-1};}else if(ctrl>=0)focus.control=ctrl;continue;}
  if(k==HOME){quit=true;return -1;}
  if(k==B)return -1;
  if(k==A){
   if(gui.pointing()){
    if(hit>=0)focus={hit,-1};
    else if(ctrl>=0)focus.control=ctrl;
    else continue; // No selection over the gaps or disabled buttons.
   }
   if(focus.control>=0){
    if(!sbwgui::coverControlEnabled(focus.control,page,games.size(),multi,picked!=0))continue;
    gui.feedback();
    if(focus.control==sbwgui::ListView){cursor=focus.selected;return -2;}
    if(focus.control==sbwgui::TogglePage&&selected){
     sbwgui::togglePage(games,first,*selected);
     continue;
    }
    if(focus.control==sbwgui::ContinueSelection){cursor=focus.selected;return -3;}
    focus.selected=sbwgui::coverPageSelection(focus.selected,games.size(),focus.control==0?-1:1);
    focus.control=-1;continue;
   }
   gui.feedback();cursor=focus.selected;if(!multi)return focus.selected;
   auto& id=games[focus.selected].id;if(!selected->erase(id))selected->insert(id);
   continue;
  }
  if(k==MINUS||k==PLUS){
   gui.useButtons();focus.selected=sbwgui::coverPageSelection(focus.selected,games.size(),k==MINUS?-1:1);focus.control=-1;continue;
  }
  if(k==LEFT||k==RIGHT||k==UP||k==DOWN)
   focus=sbwgui::moveCoverFocus(focus,games.size(),k==LEFT?-1:k==RIGHT?1:0,k==UP?-1:k==DOWN?1:0,multi,picked!=0);
 }
}
static sbwart::Cover nativeIcon(const NamedGame& g){
 try{
  vector<u8> b;
  if(!g.path.empty())archiveBannerName(g.path,g.id,&b);
  else{
   NFile file(np(np(titlePath(g.id),"data"),"banner.bin"),ISFS_OPEN_READ);
   if(file.size()<iconEnd)return {};
   file.read(io,iconEnd);b.assign(io,io+iconEnd);
  }
  auto rgb=decodeIcon(b.data(),b.size());
  if(!rgb.empty())return {48,48,std::move(rgb)};
 }catch(const std::exception&){}
 return {};
}
static int coverGamePicker(const string& title,const vector<NamedGame>& games,int& cursor,std::set<string>* selected=nullptr){
 sbwart::PageCovers covers(coverDirectories());
 std::unique_ptr<BackupIndex> index;
 return cardPicker(title,games,cursor,selected,[&](const NamedGame& g,int i){
  if(i%sbwgui::COVER_PER_PAGE==0){
   covers.reset();
   for(int j=i;j<std::min<int>(games.size(),i+sbwgui::COVER_PER_PAGE);++j)
    if(games[j].id.compare(0,8,"00010000")==0) covers.wanted.insert(sbwnames::gameCode(games[j].id));
  }
  auto code=sbwnames::gameCode(g.id);
  sbwart::Cover art;
  if(prefs.icons)art=nativeIcon(g);
  if(!art.valid()&&g.id.compare(0,8,"00010000")==0)art=covers.load(code);
  if(!art.valid()&&!prefs.icons)art=nativeIcon(g);
  auto card=sbwgui::CoverCard{g.name,code.empty()||g.id.substr(0,8)!="00010000"?g.id:code,false,art.w,art.h,std::move(art.rgb)};
  try{
   Payload p;
   if(g.path.empty()){
    measureLive(np(titlePath(g.id),"data"),p);card.status=p.blocks();
    if(!index)index=std::make_unique<BackupIndex>();
    card.state=backupState(*index,g.id);
   }else{
    if(readArchive(g.path,"",nullptr,nullptr,&p)!=g.id)die("Wrong title");
    card.status=p.blocks();card.state=card.status;
   }
  }catch(const std::exception&){card.state="Check";}
  return card;
 });
}
static int chooseGame(const string& title,const vector<NamedGame>& games,int* remembered=nullptr){
 if(games.empty())die("No matching games");
 int cursor=remembered?std::clamp(*remembered,0,int(games.size())-1):0;
 if(!gui.active()){
  int n=menu(title,gameMenuLabels(games),"",cursor);if(n>=0&&remembered)*remembered=n;return n;
 }
 // Graphical mode always starts on the cover grid. List is optional and
 // preserves the focused title, without any change to archive selection.
 bool grid=!prefs.lists;
 for(;;){
  if(grid){
   int k=coverGamePicker(title,games,cursor);
   if(k>=0){if(remembered)*remembered=k;return k;}
   if(k!=-2||quit)return -1;
   grid=false;
  }else{
   auto labels=gameMenuLabels(games);labels.insert(labels.begin(),"Cover grid");
   int k=menu(title,labels,"Select by name or return to cover grid",cursor+1);
   if(k<0)return -1;
   if(k>0){if(remembered)*remembered=k-1;return k-1;}
   grid=true;
  }
 }
}
static std::set<string> chooseGames(const string& title,const vector<NamedGame>& games){
 if(games.empty())die("No matching games");
 std::set<string> selected;int cursor=0,initial=gui.active()?3:2;auto labels=gameMenuLabels(games);bool grid=gui.active()&&!prefs.lists;
 for(;;){
  if(grid){
   int result=coverGamePicker(title,games,cursor,&selected);
   if(quit||result==-1)return {};
   if(result==-3&&!selected.empty())return selected;
   if(result!=-2)return {};
   grid=false;initial=cursor+3;
  }
  vector<string> choices={"Continue ("+std::to_string(selected.size())+" selected)",selected.size()==games.size()?"Clear all pages":"Select all pages"};
  if(gui.active())choices.push_back("Cover grid");
  int offset=choices.size();
  for(unsigned i=0;i<games.size();i++)choices.push_back(string(selected.count(games[i].id)?"[X] ":"[ ] ")+labels[i]);
  initial=std::clamp(initial,0,int(choices.size())-1);
  int k=menu(title,choices,"A: toggle | Choose Continue when ready",initial);
  if(k<0)return {};
  initial=k;
  if(k==0){if(!selected.empty())return selected;continue;}
  if(k==1){if(selected.size()==games.size())selected.clear();else for(auto& g:games)selected.insert(g.id);continue;}
  if(gui.active()&&k==2){grid=true;continue;}
  cursor=k-offset;const auto& id=games[cursor].id;if(!selected.erase(id))selected.insert(id);
 }
}
static string chooseArchive(const string& src,const string& title,bool discOnly=false){
 header("Reading backup game names");
 auto games=namedArchiveGames(src,discOnly);if(games.empty())die("No matching game archives");
 int sel=chooseGame(title,games);return sel<0?"":games[sel].path;
}
static void showTitles(){
 header("Reading installed game names");auto games=namedInstalledGames();
 if(games.empty()){header("Installed save titles");progress("No initialized game saves found.");waitReturn();}
 else{int sel=chooseGame("Installed save titles",games);if(sel>=0){header("Installed game details");auto& g=games[sel];Payload p;measureLive(np(titlePath(g.id),"data"),p);
  progress(sbwnames::fullLabel(g.id,g.banner)+" | "+p.blocks()+" | "+backupState(BackupIndex{},g.id));waitReturn();}}
}
static void browseSnapshotGames(const string& src);
static void gameMenu(const string& device){
 while(!quit&&!externalIoFault){
  int x=menu("Game Save Manager",{"Back up all games","Back up selected games","Restore all games","Restore selected games","View installed games","View backup games","Back"},"Game saves only. Miis stay unchanged.");
  if(x<0||x==6)return;
  bool all=x==0||x==2;
  if(x==0||x==1){
   header("Reading installed game names");auto games=namedInstalledGames();
   if(games.empty()){header("Game backup");progress("No initialized game saves found.");waitReturn();continue;}
   auto chosen=all?allGameIds(games):chooseGames("Select games to back up",games);
   if(chosen.empty())continue;
   string prompt=string(all?"Back up all installed game saves (":"Back up selected game saves (")+std::to_string(chosen.size())+")?";
   if(chosen.size()==1)for(auto& g:games)if(chosen.count(g.id))prompt+="\n"+sbwnames::fullLabel(g.id,g.banner);
   if(confirmBackup(prompt+"\nMiis will not be included.")){
    header(all?"Back up all games":"Back up selected games");prepareOutput(device);auto r=backupEverything(&chosen,false);waitScanResult("Game backup results",r,all?"all_game_backup.txt":"selected_game_backup.txt");
   }
   continue;
  }
  if(x==2||x==3){
   ensureWritable();string src=chooseSource("",SourceFor::Games);if(src.empty())continue;
   header("Reading backup game names");auto games=namedArchiveGames(src);
   if(games.empty()){header("Game restore");progress("No game saves in this backup. Choose another backup.");waitReturn();continue;}
   auto chosen=all?allGameIds(games):chooseGames("Select games to restore",games);
   if(chosen.empty())continue;
   header(all?"All games preflight":"Selected games preflight");prepareOutput(device);auto p=planBatch(src,MiiMode::Replace,&chosen,false);
   if(!p.ready&&!p.create){header("Restore blocked");progress("No selected game is eligible.");progress(batchPreview(p));waitReturn();continue;}
   string list;for(auto& item:p.items)list+=item.label+" - "+planLabel(item.state)+"\n";
   string prompt=all?"Restore all eligible games from this backup? Miis and games outside the backup will not change.":"Restore selected games ("+std::to_string(chosen.size())+")? Miis and unselected saves will not change.";
   if(reviewChanges(p.changes,p.budget)&&confirm(batchPreview(p)+prompt+"\n"+list,p.listingUnsigned>0)){
    header(all?"Restore all games":"Restore selected games");auto r=restoreBatch(p);waitScanResult("Game restore results",r,all?"all_game_restore.txt":"selected_game_restore.txt");
   }
   continue;
  }
  if(x==4)showTitles();
  if(x==5){string src=chooseSource("",SourceFor::Games);if(!src.empty())browseSnapshotGames(src);}
 }
}
static bool chooseMiiMode(MiiMode& mode,bool bulk){
 int selected=menu("Mii restore mode",{"Replace - copy original database","Merge - keep local slots","Match backup slots - keep all Miis","Back"},
  bulk?"Choose how the combined restore handles Miis":"Choose how to restore Miis",bulk?2:1);
 if(selected<0||selected>=3)return false;
 mode=selected==0?MiiMode::Replace:selected==1?MiiMode::Merge:MiiMode::MatchSlots;return true;
}
struct MiiItem { unsigned id; string name; };
static string miiLabel(const unsigned char* r,const MiiItem& item){
 char id[22];
 snprintf(id,sizeof id,"%02x%02x%02x%02x/%02x%02x%02x%02x",r[24],r[25],r[26],r[27],r[28],r[29],r[30],r[31]);
 return std::to_string(item.id+1)+". "+item.name+"   "+id;
}
// Both entry points validate the DB before enumerating physical slots.
static std::set<unsigned> miiPicker(const vector<unsigned char>& b,const string& title,bool multi){
 vector<MiiItem> items;
 vector<u8> live;
 bool backingUp=title=="Back up selected Miis";
 bool installed=backingUp||title=="Installed Miis";
 if(!installed){try{live=loadNandDB();if(!dbProblem(live).empty())live.clear();}catch(const std::exception&){live.clear();}}
 auto status=[&](unsigned slot){
  auto s=identityStatus(b,slot,live.empty()?nullptr:&live);
  return !installed&&live.empty()&&s=="Unique ID"?string("No comparison"):s;
 };
 for(unsigned i=0;i<MII_SLOTS;i++){
  auto name=nameOf(miiRecord(b,i));
  if(!name.empty())items.push_back({i,name});
 }
 if(items.empty()){
  if(multi)die("No named Miis in snapshot");
  menu(title,{"(empty database)"},"Main database CRC valid; A/B to leave.");
  return {};
 }
 std::set<unsigned> chosen;
 int cursor=0,last=multi?2:0;
 bool grid=gui.active()&&!prefs.lists;
 while(!quit){
  if(grid){
   int k=cardPicker(title,items,cursor,multi?&chosen:nullptr,[&](const MiiItem& item,int){
    constexpr int size=sbwpreview::side;
    return sbwgui::CoverCard{item.name,"Slot "+std::to_string(item.id+1),false,size,size,
     sbwpreview::portrait(miiRecord(b,item.id),MII_BYTES),
     sbwpreview::female(miiRecord(b,item.id))?sbwgui::Badge::Female:sbwgui::Badge::Male,status(item.id)};
   });
   if(k==-3&&multi)return chosen;
   if(k==-2){grid=false;last=cursor+(multi?3:1);continue;}
   if(k<0)return {};
   auto& item=items[k];
   miiProfile(b,item.id,status(item.id));
   continue;
  }
  vector<string> labels;
  if(multi)labels={"Continue ("+std::to_string(chosen.size())+" selected)",chosen.size()==items.size()?"Clear all pages":"Select all pages"};
  if(gui.active())labels.push_back("Portrait grid");
  int start=labels.size();
  for(auto& item:items){
   if(multi)labels.push_back(string(chosen.count(item.id)?"[X] ":"[ ] ")+item.name+" | Slot "+std::to_string(item.id+1));
   else labels.push_back(miiLabel(miiRecord(b,item.id),item)+" | "+status(item.id));
  }
  int k=menu(title,labels,multi?(backingUp?"A: toggle | Continue to back up":"Merge only | A: toggle | Continue when ready"):"Physical slots | Main database CRC valid",last);
  if(k<0)return {};
  last=k;
  if(gui.active()&&k==start-1){grid=true;continue;}
  if(!multi){if(!gui.active())return {};cursor=k-start;miiProfile(b,items[cursor].id,status(items[cursor].id));continue;}
  if(k==0){if(!chosen.empty())return chosen;continue;}
  if(k==1){
   if(chosen.size()==items.size())chosen.clear();
   else for(auto& item:items)chosen.insert(item.id);
   continue;
  }
  cursor=k-start;
  unsigned i=items[cursor].id;
  if(!chosen.erase(i))chosen.insert(i);
 }
 return {};
}
static void inspectMiis(const vector<unsigned char>& b,const string& title="Backed-up Miis"){
 logLine(dbReport(b));
 if(!dbProblem(b).empty()){
  header("Mii diagnostics");printf("%s\nRaw backup recommended; restore blocked.\n",dbReport(b).c_str());waitReturn();return;
 }
 miiPicker(b,title,false);
}
static std::set<unsigned> chooseMiiSlots(const vector<unsigned char>& b){
 if(!dbProblem(b).empty())die("Invalid Mii database");
 return miiPicker(b,"Choose individual Miis",true);
}
static void backupSelectedMiis(const string& device){
 auto db=loadNandDB();auto problem=dbProblem(db);if(!problem.empty())die(problem);
 auto slots=miiPicker(db,"Back up selected Miis",true);if(slots.empty())return;
 auto bytes=packMiis(db,slots);
 string names;for(unsigned i:slots)names+=nameOf(miiRecord(db,i))+" (slot "+std::to_string(i+1)+")\n";
 string prompt="Back up "+std::to_string(slots.size())+(slots.size()==1?" Mii?":" Miis?");
 if(!confirmBackup(prompt+"\n"+names+"Only checked Miis. Restore by merge."))return;
 header("Back up selected Miis");prepareOutput(device);ScanResult r;
 try{
  Budget space;space.fat+=bytes.size()+65536;space.check();
  if(loadNandDB()!=db)die("Installed Miis changed. Select again.");
  auto dir=snapshot("backups",BackupKind::Mii);uiStage("Saving selected Miis");
  writeSelection(join(dir,MII_SELECTION),bytes);
  r.complete=true;r.summary=outcomeCounts("Selected Miis",slots.size(),0,0,0)+"Snapshot: "+dir+"\nMii Manager > Restore selected Miis\n"+names;
  autoVerify(r,dir,{},false);
 }catch(const std::exception& e){r.complete=false;r.summary=string("Selected backup stopped: ")+e.what()+"\n";}
 waitScanResult("Selected Mii backup",r,"selected_mii_backup.txt");
}
static void restoreSelectedMiis(const string& device){
 ensureWritable();string src=chooseSource("",SourceFor::MiiMerge);if(src.empty())return;requireHealthySnapshot(src);string file=miiInput(src);
 auto source=file==join(src,MII_SELECTION)?readSelection(file,loadNandDB().size()):loadDB(file);auto selected=chooseMiiSlots(source);if(selected.empty())return;
 auto plan=makeMiiPlan(source,loadNandDB(),MiiMode::Merge,&selected);
 string names;for(unsigned i:selected)names+=nameOf(miiRecord(source,i))+" (slot "+std::to_string(i+1)+")\n";
 auto players=optionalSports();bool warn=false;
 if(!confirm(miiBudget().check()+"\n"+reviewInstalledLinks(plan,false,warn,players)+miiPlanSummary(plan)+"\nImport only these selected Miis? Existing destination slots and IDs remain unchanged; conflicts keep destination.\n"+names+"\nSource: "+file,true))return;
 header("Restore selected Miis");prepareOutput(device);uiStage("Importing selected Miis");ScanResult r;
 try{
  miiBudget().check();prepareRestore();bool changed=restoreMii(file,MiiMode::Merge,&plan);r.complete=true;r.warnings=plan.conflicts!=0;
  r.summary=outcomeCounts("Selected Miis",plan.added+plan.identical,0,plan.conflicts,0)+outcomeCounts("Mii database",1,0,0,0)+miiPlanSummary(plan)+"\n"+(changed?"Database verified after selected import.":"Database unchanged.")+"\n";
  r.summary+=reviewInstalledLinks(plan,true,r.warnings,players);
  r.details="Selected Miis:\n"+names+plan.details;
 }catch(const std::exception& e){r.summary=outcomeCounts("Mii database",0,1,0,0)+string("STOP: ")+e.what()+"\nNo selected imports claimed verified.\n";}
 logLine(r.summary);waitScanResult("Selected Mii results",r,"selected_mii_restore.txt");
}
static void miiMenu(const string& device){
 while(!quit&&!externalIoFault){
  int x=menu("Mii Manager",{"Back up all Miis","Back up selected Miis","Restore all Miis","Restore selected Miis","View installed Miis","View backup Miis","Back"});
  if(x<0||x==6)return;
  if(x==1){backupSelectedMiis(device);continue;}
  if(x==3){restoreSelectedMiis(device);continue;}
  if(x==4)inspectMiis(loadNandDB(),"Installed Miis");
  else if(x==5){string src=chooseSource("",SourceFor::MiiMerge);if(!src.empty())inspectMiis(browseMiis(src));}
  else if(x==0){if(confirmBackup("Back up the complete Mii database?")){header("Mii backup");prepareOutput(device);backupBudget({},true).check();string dest=snapshot("backups",BackupKind::Mii);ScanResult r;uiStage("Backing up Mii database");
   try{bool valid=backupMii(join(dest,"RFL_DB.dat"));r.complete=true;r.warnings=!valid;r.summary=outcomeCounts("Mii database",valid?1:0,valid?0:1,0,0)+(valid?"Database copied and validated.":"Raw copy retained; validation failed. Do not restore.");}
   catch(const std::exception& e){r.summary=outcomeCounts("Mii database",0,1,0,0)+string("STOP: ")+e.what();}
   r.summary+="\nSnapshot: "+dest+"\n";autoVerify(r,dest,{},true);waitScanResult("Mii backup results",r,"mii_backup.txt");}}
  else if(x==2){
   ensureWritable();string src=chooseSource("",SourceFor::MiiDatabase);if(src.empty())continue;string db=join(src,"RFL_DB.dat");
   requireHealthySnapshot(src);
   if(hasSelection(src))die("Use Restore selected Miis. Selection backups are merge only.");
   MiiMode mode;if(!chooseMiiMode(mode,false))continue;
   auto plan=previewMii(db,mode);
   string warning=mode==MiiMode::Replace?"Destination-only Miis will be replaced.":mode==MiiMode::MatchSlots?"Use backup slots for linked games. Keep local edits and all local Miis.":"Existing slots and IDs stay unchanged. ID conflicts keep the destination Mii. No Parade merge.";
   auto players=optionalSports();bool warn=false;
   if(confirm(miiBudget().check()+"\n"+reviewInstalledLinks(plan,false,warn,players)+miiPlanSummary(plan)+"\n"+warning+"\nSource: "+db,mode!=MiiMode::Replace)){
    header("Mii restore");prepareOutput(device);ScanResult r;uiStage("Restoring Mii database");
    try{miiBudget().check();prepareRestore();bool changed=restoreMii(db,mode,&plan);r.complete=true;r.summary=outcomeCounts("Mii database",1,0,0,0)+miiPlanSummary(plan)+"\n"+(changed?"Database installed and verified.":"Database unchanged.")+"\n";r.summary+=reviewInstalledLinks(plan,true,r.warnings,players);r.details=plan.details;}
    catch(const std::exception& e){r.summary=outcomeCounts("Mii database",0,1,0,0)+string("STOP: ")+e.what()+"\n";}
    waitScanResult("Mii restore results",r,"mii_restore.txt");
   }
  }
 }
}
static void diagnosticsMenu(const string& device){
 while(!quit&&!externalIoFault){
  int x=menu("Diagnostics",{"Test storage","Test NAND staging","USB I/O details","Storage detection details","Back"});
  if(x<0||x==4)return;
  if(x==0){if(confirmBackup("Run the optional write/read/list storage test?")){header("Storage diagnostic");prepareOutput(device);storageProbe(device);printUsbStats();ScanResult r;r.complete=true;r.summary=outcomeCounts("Storage test",1,0,0,0)+"Write, readback and directory listing verified.\n";waitScanResult("Storage test results",r,"storage_test.txt");}}
  else if(x==1){if(confirm("Run the temporary NAND staging test? The active Mii database will not be replaced.")){header("NAND staging test");prepareOutput(device);probeNand();ScanResult r;r.complete=true;r.summary=outcomeCounts("NAND staging test",1,0,0,0)+"Temporary staging and cleanup verified.\n";waitScanResult("Staging test results",r,"staging_test.txt");}}
  else if(x==2){header("USB I/O details");printUsbStats();waitReturn();}
  else if(x==3){
   int cols,rows;consoleSize(cols,rows);
   auto lines=wrapLines(detectionLog,cols-8);
   if(!lines.empty())menu("Storage detection details",lines);
  }
 }
}
static void verifySource(const string& device,const string& src){
 header("Verify backup integrity");prepareOutput(device);auto r=verifySnapshot(src);
 waitScanResult("Backup integrity results",r,"integrity.txt");
}
static void browseSnapshotGames(const string& src){
 header("Reading backup game names");auto games=namedArchiveGames(src);
 if(games.empty()){header("Backup details");progress("No game archives in this snapshot.");waitReturn();return;}
 int last=0;
 for(;;){
  int i=chooseGame("Browse backup games",games,&last);
  if(i<0)return;
  auto& g=games[i];header("Backup game details");progress(sbwnames::fullLabel(g.id,g.banner));
  progress("Archive: "+g.path);struct stat st{};if(!stat(g.path.c_str(),&st)){progress("Size: "+sizeLabel(st.st_size));progress("Modified: "+dateLabel(st.st_mtime));}
  progress("Name source: "+string(g.banner.empty()?(sbwnames::databaseName(g.id).empty()?"ID fallback":"Offline database"):"Save banner"));
  progress("Preview only; use Verify Backups for integrity checks.");waitReturn();if(quit||externalIoFault)return;
 }
}
static void rollbackManager(const string& device){
 string src=chooseSource("rollback");if(src.empty())return;
 for(;;){
  auto info=snapshotInfo(src);int k=menu("Rollback Manager",{"Verify rollback snapshot","Restore one game save","Restore Mii database","Snapshot details","Back"},snapshotContents(info));
  if(k<0||k==4)return;
  if(k==0){verifySource(device,src);continue;}
  if(k==3){header("Rollback snapshot details");progress(snapshotDescription(info));progress("Snapshot: "+src);progress("Save/Mii rollback only: no title or listing removal.");waitReturn();continue;}
  ensureWritable();requireHealthySnapshot(src);
  if(k==1){
   header("Reading rollback archives");auto games=namedArchiveGames(src);int i=chooseGame("Choose rollback game",games);if(i<0)continue;
   auto& g=games[i];auto approved=planRollbackGame(g.path,g.id);
   Budget rollback;rollback.restore();Payload incoming;readArchive(g.path,"",nullptr,nullptr,&incoming);
   auto diff=compareGame(rollback,{approved,ListingState::NotApplicable,incoming},g.path,g.name);
   if(!reviewChanges({diff},rollback))return;
   if(!confirm("Restore verified older save for "+sbwnames::fullLabel(g.id,g.banner)+"?\nSource: "+g.path+"\nCurrent progress will be backed up first. This does not remove or repair disc listings, or create missing titles.",true))continue;
   header("Rollback game save");prepareOutput(device);ScanResult r;scanProgress("Restoring rollback",1,1,g.name);
   try{rollback.check();prepareRestore();bool changed=executeRollbackGame(g.path,approved);r.complete=true;r.summary=outcomeCounts("Game saves",1,0,0,0)+(changed?"Rollback installed and verified.":"Save already identical.\n");}
   catch(const std::exception& e){lockRestores();r.summary=outcomeCounts("Game saves",0,1,0,0)+string("STOP: ")+e.what();}
   r.summary+="\nSource: "+g.path+"\nNo disc listing changes requested.\n";waitScanResult("Game rollback results",r,"game_rollback.txt");
  }else if(k==2){
   string db=join(src,"RFL_DB.dat");if(!verifyMiiFile(db))die("Rollback Mii database has no original full-file CRC report; use ordinary Mii restore only after reviewing the backup");
   auto plan=previewMii(db,MiiMode::Replace);
   miiBudget().check();if(!confirm("Replace current Mii database with verified rollback?\n"+miiPlanSummary(plan)+"\nSource: "+db+"\nCurrent database will be backed up first. Destination-only Miis will be removed.",true))continue;
   header("Rollback Mii database");prepareOutput(device);ScanResult r;uiStage("Restoring verified Mii database");
   try{if(!verifyMiiFile(db))die("Rollback verification report unavailable");miiBudget().check();prepareRestore();bool changed=restoreMii(db,MiiMode::Replace,&plan);r.complete=true;r.summary=outcomeCounts("Mii database",1,0,0,0)+(changed?"Rollback installed and verified.":"Database already identical.");}
   catch(const std::exception& e){lockRestores();r.summary=outcomeCounts("Mii database",0,1,0,0)+string("STOP: ")+e.what();}
   r.summary+="\nSource: "+db+"\n";waitScanResult("Mii rollback results",r,"mii_rollback.txt");
  }
  if(quit||externalIoFault)return;
 }
}
static void browseBackups(const string& device){
 int action=menu("Manage Backups",{"Browse snapshots","Rollback Manager","Storage information","Back"});
 if(action<0||action==3)return;
 if(action==1){rollbackManager(device);return;}
 if(action==2){
  auto v=volumeSpace(device+"/");header("Storage details");progress("Device: "+device);
  if(v.known){progress("Capacity: "+sizeLabel(v.total));progress("Used: "+sizeLabel(v.total-v.free));progress("Available: "+sizeLabel(v.free));}
  else progress("Space information unavailable");
  progress("Selected storage only; NAND not included.");waitReturn();return;
 }
 string src=chooseSource();if(src.empty())return;
 header("Checking backup");
 auto health=verifySnapshot(src);
 if(quit||externalIoFault)return;
 string status=!health.complete?"Check stopped":health.integrityFailed?"Invalid or incomplete":health.warnings?"Review warnings":"Verified";
 for(;;){
  auto info=snapshotInfo(src);int k=menu("Backup snapshot",{"Browse game saves","Browse Miis","Verify backup","Snapshot details","Back"},status+" | "+snapshotContents(info));
  if(k<0||k==4)return;
  if(k==0)browseSnapshotGames(src);
  else if(k==1){if(info.hasMii)inspectMiis(browseMiis(src));else{header("Backup details");progress("No Mii database in this snapshot.");waitReturn();}}
  else if(k==2)verifySource(device,src);
  else if(k==3){header("Backup snapshot details");progress(snapshotDescription(info));progress("Snapshot: "+src);progress("Size includes top-level snapshots and metadata; dates reflect file modification times.");progress(status+"\n"+health.summary);waitReturn();}
  if(quit||externalIoFault)return;
 }
}
static void advancedMenu(const string& device){
 while(!quit&&!externalIoFault){
  int x=menu("Tools",{"Check backup (preflight)","Capture source metadata","Repair a game listing","Diagnostics","Settings","Back"});
  if(x<0||x==5)return;
  if(x==4){settingsMenu(device);continue;}
  if(x==0){string src=chooseSource();if(!src.empty()){header("Preflight");prepareOutput(device);auto r=preflightSnapshot(src);waitScanResult("Preflight results",r,"preflight.txt");}}
  else if(x==1){string src=chooseSource("",SourceFor::Games);if(!src.empty()&&confirmBackup("ORIGINAL Wii only: capture ownership and disc listing metadata for "+src+"?")){
   header("Capture source metadata");prepareOutput(device);auto r=captureSnapshotMeta(src);waitScanResult("Ownership capture results",r,"ownership.txt");}}
  else if(x==2){ensureWritable();string src=chooseSource("",SourceFor::Games);if(src.empty())continue;
   string file=chooseArchive(src,"Choose one disc game for listing repair",true);if(file.empty())continue;
   if(!exists(file+".tmdmeta"))die("Missing .tmdmeta. Capture source metadata on the original Wii first.");
   auto uids=loadUidTable();auto gp=planGameRestore(file,&uids);
   if(gp.save.state!=SaveState::Existing||!listingWillAdd(gp.listing))die("Listing repair requires an installed save and absent content: "+string(listingLabel(gp.listing)));
   if(confirm("Copy ONLY the original disc title metadata for "+archiveLabel(file,gp.save.title)+"?\n"+listingLabel(gp.listing)+"\nNo overwrite of an existing content folder. Check Data Management BEFORE launching the game.",gp.listing==ListingState::ReadyUnsigned)){
    header("Disc listing repair");prepareOutput(device);Budget listingSpace;listingSpace.restore();listingSpace.game({},{},true);listingSpace.check();prepareRestore();
    auto check=planGameRestore(file,&uids);
    if(check.save.archiveCrc!=gp.save.archiveCrc||check.save.title!=gp.save.title||check.save.state!=gp.save.state||check.listing!=gp.listing)die("Listing changed since preflight");
    auto r=journalOneListing(src,file,gp.listing,false);waitScanResult("Disc listing repair results",r,"listing_repair.txt");
   }
  }
  else if(x==3)diagnosticsMenu(device);
 }
}
#ifdef LISTING_RECOVERY_APP
static string chooseListingJournal(){
 string base=join(root,"reports");DIR* d=opendir(base.c_str());if(!d)die("Could not open reports folder");
 vector<string> slots;
 while(auto e=readdir(d)){string n=e->d_name;if(n.size()==4&&n.find_first_not_of("0123456789")==string::npos)slots.push_back(n);}
 closedir(d);std::sort(slots.rbegin(),slots.rend());vector<string> paths,labels;
 for(auto n:slots){string p=join(join(base,n),"restore_journal.txt");if(exists(p)){paths.push_back(p);labels.push_back("reports / "+n);}}
 if(paths.empty())die("No restore journals found");
 int i=menu("Select completed restore journal",labels,"Use the journal from the completed bulk restore.");
 return i<0?string():paths[i];
}
static bool confirmListingAction(const string& message){
 header("NAND RECOVERY CONFIRMATION");
 printf("%s\n\n Only continue with a verified full NAND backup AND a working recovery method.\n Keep the original backup and journal. Do not start games while listings are held.\n No Mii or game-save file will be modified.\n Release buttons...\n",message.c_str());fflush(stdout);
 waitNeutral();if(quit)return false;
 printf("\n B: cancel     PLUS: I have backup + recovery\n");fflush(stdout);
 for(;;){auto k=key();if(k==B)return false;if(k==HOME){quit=true;return false;}if(k==PLUS)return true;}
}
static void listingRecoveryMenu(const string& device){
 while(!quit&&!externalIoFault){
  int i=menu("Listing-only recovery test",{"Verify journal and listing status (read only)","Temporarily hold newly added listings","Restore all held listings","Restore half of held listings","Exit"},
             "Full NAND backup + recovery required for moves.");
  if(i<0||i==4)break;
  try{
   string journal=chooseListingJournal();if(journal.empty())continue;
   string src=chooseSource();if(src.empty())continue;
   header("Read-only listing preflight");
   auto plan=planListingHold(src,journal);
   if(i==0){header("Preflight verified");progress(holdPlanSummary(plan));progress("No NAND changes made.");waitReturn();continue;}
   ensureWritable();
   auto action=i==1?ListingAction::HoldAll:(i==2?ListingAction::RestoreAll:ListingAction::RestoreHalf);
   unsigned count=i==1?plan.installed:(i==2?plan.held:(plan.held+1)/2);
   if(!count){header("Nothing to move");progress(holdPlanSummary(plan));waitReturn();continue;}
   if(!confirmListingAction(holdPlanSummary(plan)+"Move "+std::to_string(count)+" verified listing directories?"))continue;
   if(device.rfind("usb",0)==0)usbWritesAllowed=true;
   mk(root);
   header("Listing-only move");
   auto r=moveVerifiedListings(plan,action);
   header("Listing test results");progress(r.summary);waitReturn();
  }catch(const std::exception& e){header("Listing test blocked");progress(e.what());waitReturn();}
 }
}
#endif
int main(int argc,char** argv){
 VIDEO_Init();GXRModeObj* mode=VIDEO_GetPreferredMode(nullptr);void* fb=MEM_K0_TO_K1(SYS_AllocateFramebuffer(mode));console_init(fb,20,20,mode->fbWidth,mode->xfbHeight,mode->fbWidth*VI_DISPLAY_PIX_SZ);VIDEO_Configure(mode);VIDEO_SetNextFramebuffer(fb);VIDEO_SetBlack(false);VIDEO_Flush();VIDEO_WaitVSync();if(mode->viTVMode&VI_NON_INTERLACE)VIDEO_WaitVSync();
#ifdef NAND_INSPECTOR
 printf("SaveBridge Inspector 0.2.3 - READ-ONLY NAND\n");
#elif defined(LISTING_RECOVERY_APP)
 printf("SaveBridge Listing Test 0.3.1 - TMD-only recovery\n");
#else
 printf("SaveBridge Wii 0.4.7 - initializing IOS access...\n");
#endif
 fflush(stdout);
 // IMPORTANT: patch_ahbprot_reset() calls IOS_ReloadIOS(). Any live USB
 // storage/SD/ISFS descriptors from before a reload become invalid.
 // This MUST precede controller initialization, USB/SD mounting, and ISFS.
 // Do not reload IOS anywhere after this startup block.
 bool iosPermissionsReady=false;
 if(is_dolphin()){
  iosPermissionsReady=true;
  iosStartupReport="Dolphin: IOS reload not required";
 }else if(IOS_GetVersion()==58&&read32(0x0d800064)==0xffffffff){
  if(patch_ahbprot_reset()){
   bool fsAccess=patch_isfs_permissions();
#ifdef NAND_INSPECTOR
   iosPermissionsReady=fsAccess;
   iosStartupReport="Inspector: IOS58 read access "+string(fsAccess?"OK":"FAIL")+"; NAND writes disabled";
#elif defined(LISTING_RECOVERY_APP)
   iosPermissionsReady=fsAccess;
   iosStartupReport="Listing test: IOS58 ISFS access "+string(fsAccess?"OK":"FAIL")+"; only listing moves permitted";
#else
   unsigned first=0,second=0;
   bool attrAccess=fsAccess&&patch_isfs_setattr(&first,&second);
   iosPermissionsReady=fsAccess&&attrAccess;
   iosStartupReport="IOS58 prepared before storage; ISFS access: "+string(fsAccess?"OK":"FAIL")+
    "; SetAttr matches: "+std::to_string(first)+"/"+std::to_string(second)+
    (attrAccess?" OK":" FAIL; NAND writes locked");
#endif
  }else iosStartupReport="IOS preparation failed; NAND writes locked";
 }else iosStartupReport="IOS58/AHBPROT unavailable; NAND writes locked";
 progress(iosStartupReport);
 WPAD_Init();PAD_Init();SYS_SetResetCallback(resetcb);
#if !defined(NAND_INSPECTOR) && !defined(LISTING_RECOVERY_APP)
 bool textUI=false;
 for(int i=1;argv&&i<argc;i++)if(argv[i]&&string(argv[i])=="--text-ui")textUI=true;
 if(!textUI&&gui.init(mode,fb)){
  gui.begin("Starting SaveBridge Wii");
 }
#endif
 vector<StorageVolume> volumes;vector<string> dev,labels;
 int d=-1;
 while(!quit){
  discoverStorage(volumes);
  if(quit)break;
  if(volumes.empty()){
   gui.consoleView();printf("\nNo readable FAT SD/USB volume found.\nA: retry   PLUS: details   B/HOME: exit\n");fflush(stdout);
   Key answer;
   do{answer=key();}while(answer!=A&&answer!=B&&answer!=HOME&&answer!=PLUS);
   if(answer==PLUS){
    vector<string> lines;
    for(size_t pos=0;pos<detectionLog.size();){
     size_t end=detectionLog.find('\n',pos);if(end==string::npos)end=detectionLog.size();
     lines.push_back(detectionLog.substr(pos,end-pos));pos=end+1;
    }
    menu("Storage detection details",lines,"D-pad to scroll; B to rescan.");
    if(!quit)continue;
   }
   if(answer==A)continue;
   break;
  }
  dev.clear();labels.clear();
  for(auto& v:volumes){dev.push_back(v.name+":");labels.push_back(v.label);}
  // Keep rescan reachable when only SD was detected during USB spin-up.
  labels.push_back("Rescan SD / USB");
  labels.push_back("Storage detection details");
  int initial=0;
  if(argc>0&&argv&&argv[0]){
   string launch=argv[0];
   for(unsigned i=0;i<dev.size();i++)if(launch.rfind(dev[i]+"/",0)==0){initial=i;break;}
  }
  for(;;){
   d=menu("Choose storage device",labels,"Select the partition holding your backups.",initial);
   if(d!=(int)dev.size()+1)break;
   vector<string> lines;
   for(size_t pos=0;pos<detectionLog.size();){
    size_t end=detectionLog.find('\n',pos);
    if(end==string::npos)end=detectionLog.size();
    lines.push_back(detectionLog.substr(pos,end-pos));pos=end+1;
   }
   menu("Storage detection details",lines,"D-pad to scroll; B to return.");
   if(quit){d=-1;break;}
  }
  if(d==(int)dev.size()){unmountVolumes(volumes);continue;}
  break;
 }
 if(d<0||quit){unmountVolumes(volumes);gui.consoleView();WPAD_Rumble(WPAD_CHAN_0,0);WPAD_Shutdown();return 0;}
 bool isfsReady=false;
 if(d>=0){
  root=dev[d]+"/savebridge";
  try{
   // Read-only mount and IOS initialization. No USB write probe or mandatory
   // staging step at startup. IOS reload remains before the mount.
   if(externalIoFault)die("Storage read fault during detection");
   int init=ISFS_Initialize();if(init<0)die("ISFS initialization failed "+std::to_string(init));
   isfsReady=true;
   loadOptionalTitleDatabase();
   if(externalIoFault)die("Storage I/O fault while reading optional titles");
#ifdef NAND_INSPECTOR
   canRestore=false;stagePassed=false;
   while(!quit&&!externalIoFault){
    int i=menu("Read-only NAND menu",{"Inspect and compare with backup","Inspect installed saves only","Exit"},"NAND files will not be modified.");
    if(i<0||i==2)break;
    try{
     string src;
     if(i==0){src=chooseSource();if(src.empty())continue;}
     if(!confirmBackup("Read NAND and write only a text report to SD/USB?"))continue;
     if(dev[d].rfind("usb",0)==0)usbWritesAllowed=true;
     mk(root);header("Inspecting NAND");auto r=inspectNandForMenu(src);
     header("Inspector results");progress(r.summary);waitReturn();
    }catch(const std::exception& e){header("Inspector stopped");progress(e.what());waitReturn();}
   }
#elif defined(LISTING_RECOVERY_APP)
   canRestore=iosPermissionsReady&&!externalIoFault;stagePassed=false;
   listingRecoveryMenu(dev[d]);
#else
   canRestore=iosPermissionsReady&&!externalIoFault;
   try{applyPreferences(Preferences::decode(smallText(join(root,"sbw-ui.cfg"))));}catch(const std::exception&){applyPreferences({});}
   int last=0;
   vector<string> options={"Back Up All Miis & Game Saves","Restore All Miis & Game Saves","Game Save Manager","Mii Manager","Manage Backups","Verify Backups","Tools & Diagnostics","Exit","Settings"};
   while(!quit&&!externalIoFault){
    auto sp=volumeSpace(dev[d]+"/");
    dashboardSpace=sp.known?sizeLabel(sp.free)+" free / "+sizeLabel(sp.total):"Storage space unavailable";
    dashboardUsage=sp.known&&sp.total?int((sp.total-sp.free)*100.0/sp.total):-1;
    string status="v0.4.7 Beta | "+dev[d]+(canRestore?" Ready | Restore enabled":" Ready | Restore locked");
    if(!gui.active())status+=" | "+dashboardSpace;
    int i=menu("Main menu",options,status,last);
    if(i<0||i==7)break;
    last=i;
    try{
     if(i==0){
      if(confirmBackup("Back up all saved games, Miis and available ownership/disc metadata to a new snapshot?")){
       header("Back Up All Miis & Game Saves");prepareOutput(dev[d]);auto r=backupEverything();waitScanResult("Backup results",r,"backup.txt");
      }
     }else if(i==1){
      ensureWritable();string src=chooseSource("",SourceFor::Combined);if(src.empty())continue;
      MiiMode mode=MiiMode::Replace;
      if(exists(join(src,"RFL_DB.dat"))&&!chooseMiiMode(mode,true))continue;
      header("Restore preflight");prepareOutput(dev[d]);auto plan=planBatch(src,mode);
      if(!plan.hasMii&&!plan.ready&&!plan.create){printf("No eligible files.\n%s",batchPreview(plan).c_str());waitReturn();continue;}
      if(reviewChanges(plan.changes,plan.budget)&&confirm(batchPreview(plan)+"Restore all eligible saves and add validated missing disc listings? Existing saves may be replaced; unsupported titles are skipped.",plan.listingUnsigned>0||(plan.hasMii&&mode!=MiiMode::Replace))){
       header("Restore All Miis & Game Saves");auto r=restoreBatch(plan);waitScanResult("Restore results",r,"restore.txt");
      }
     }else if(i==2)gameMenu(dev[d]);
     else if(i==3)miiMenu(dev[d]);
     else if(i==4)browseBackups(dev[d]);
     else if(i==5){string src=chooseSource();if(!src.empty())verifySource(dev[d],src);}
     else if(i==6)advancedMenu(dev[d]);else if(i==8)settingsMenu(dev[d]);
    }catch(const std::exception& e){logLine(string("ERROR: ")+e.what());header("Operation failed");progress("Task stopped: 1 error. Review details before retrying.");progress(e.what());waitReturn();}
   }
 #endif
   if(externalIoFault){lockRestores();header("Storage I/O stopped");printUsbStats();progress("Exit and preserve your backups. No further restores.");waitReturn();}
  }catch(const std::exception& e){
   header("Startup failed");progress(e.what());lockRestores();waitReturn();
  }
 }
 unmountVolumes(volumes);
 if(isfsReady)ISFS_Deinitialize();
 gui.consoleView();WPAD_Rumble(WPAD_CHAN_0,0);WPAD_Shutdown();return 0;
}

#endif
