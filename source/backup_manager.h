#pragma once
// Snapshot inventory and local integrity checks. Included after archive, Mii,
// metadata and result helpers. This module does not call ISFS or restore APIs.
struct SnapshotFile{string name;uint64_t size;time_t modified;};
static bool endsWith(const string& name,const string& suffix){
 return name.size()>=suffix.size()&&name.compare(name.size()-suffix.size(),suffix.size(),suffix)==0;
}
static vector<SnapshotFile> snapshotFiles(const string& path){
 vector<SnapshotFile> out;
 DIR* raw=opendir(path.c_str());if(!raw)die("Cannot open snapshot "+path+errText(errno));
 auto closeDir=[](DIR* d){closedir(d);};
 std::unique_ptr<DIR,decltype(closeDir)> dir(raw,closeDir);
 for(;;){
  if(quit||externalIoFault)die("Snapshot reading interrupted");
  errno=0;auto* e=readdir(dir.get());if(!e){if(errno)die("Snapshot listing failed"+errText(errno));break;}
  string n=e->d_name;if(n=="."||n=="..")continue;
  if(n.empty()||n.find('/')!=string::npos||n.find('\\')!=string::npos)die("Invalid snapshot filename");
  struct stat st{};if(stat(join(path,n).c_str(),&st))die("Cannot read snapshot file info"+errText(errno));
  if(!S_ISREG(st.st_mode))continue; // SBW snapshots are flat.
  if(st.st_size<0||out.size()>=32768)die("Snapshot inventory exceeds limit");
  out.push_back({n,uint64_t(st.st_size),st.st_mtime});
 }
 std::sort(out.begin(),out.end(),[](const SnapshotFile& a,const SnapshotFile& b){return a.name<b.name;});
 return out;
}
static string sizeLabel(uint64_t n){
 if(n<1024)return std::to_string(n)+" B";
 const char* units[]={"KiB","MiB","GiB","TiB"};
 uint64_t scale=1024;unsigned u=0;
 while(u<3&&n/scale>=1024){scale*=1024;u++;}
 return std::to_string(n/scale)+"."+std::to_string((n%scale)*10/scale)+" "+units[u];
}
static string dateLabel(time_t t){
 if(t<=0)return "Date unavailable";
 struct tm tm{};if(!localtime_r(&t,&tm)||tm.tm_year<80||tm.tm_year>200)return "Date unavailable";
 char buf[24];if(!strftime(buf,sizeof buf,"%Y-%m-%d %H:%M",&tm))return "Date unavailable";
 return buf;
}
#include "snapshot_health.h"
struct SnapshotInfo{bool incomplete=false,invalid=false;uint64_t bytes=0;unsigned games=0,partial=0,files=0;int miis=-1;time_t modified=0;bool hasMii=false,selection=false;};
static SnapshotInfo snapshotInfo(const string& path){
 SnapshotInfo s;auto files=snapshotFiles(path);s.files=files.size();
 for(auto& f:files){
  if(f.size>UINT64_MAX-s.bytes)die("Snapshot size overflow");
  s.bytes+=f.size;s.modified=std::max(s.modified,f.modified);
  if(f.name.size()==20&&endsWith(f.name,".sbw")&&allowedTitle(f.name.substr(0,16)))s.games++;
  if(endsWith(f.name,".part"))s.partial++;
  if(f.name=="RFL_DB.dat"||f.name==MII_SELECTION){
   s.hasMii=true;s.selection|=f.name==MII_SELECTION;
   try{s.miis=countMiis(s.selection?readSelection(miiInput(path)):loadDB(miiInput(path)));}
   catch(const std::exception&){s.miis=-1;}
  }
 }
 s.incomplete=s.partial||exists(join(path,PENDING));
 s.invalid=s.hasMii&&s.miis<0;
 if(!s.incomplete)try{checkInventory(path,files);}catch(const std::exception&){s.invalid=true;}
 if(externalIoFault)die("Storage I/O fault while inspecting snapshot");
 return s;
}
enum class SourceFor { Any, Games, MiiMerge, MiiDatabase, Combined };
static bool compatibleSource(const SnapshotInfo& s,SourceFor use){
 bool mii=s.hasMii&&s.miis>=0;
 switch(use){
  case SourceFor::Games:return s.games>0;
  case SourceFor::MiiMerge:return mii&&s.miis>0;
  case SourceFor::MiiDatabase:return mii&&!s.selection;
  case SourceFor::Combined:return !s.selection&&(s.hasMii?mii:s.games>0);
  default:return true;
 }
}
static string inventoryLabel(const SnapshotInfo& s){
 string out;
 if(s.games)out=std::to_string(s.games)+(s.games==1?" game":" games");
 if(s.hasMii){
  if(!out.empty())out+=", ";
  out+=s.miis<0?"Invalid Mii data":std::to_string(s.miis)+(s.miis==1?" Mii":" Miis")+(s.selection?" (selected)":"");
 }
 if(out.empty())out="No saves";
 if(s.partial)out+=" / Unfinished";
 return out;
}
static string snapshotKind(const SnapshotInfo& s){
 if(s.games)return s.hasMii?"Full Backup":"Game Backup";
 return s.hasMii?"Mii Backup":"Snapshot";
}
static time_t createdTime(const string& path){
 string p=join(path,"created.txt");struct stat st{};
 if(stat(p.c_str(),&st)||!S_ISREG(st.st_mode)||st.st_size<1||st.st_size>11)return 0;
 char text[12]={};FatFile f(p,"rb");size_t n=size_t(st.st_size);
 if(fread(text,1,n,f.f)!=n||string(text,n).find_first_not_of("0123456789")!=string::npos)return 0;
 auto raw=std::strtoll(text,nullptr,10);time_t t=time_t(raw);
 return static_cast<long long>(t)==raw&&dateLabel(t)!="Date unavailable"?t:0;
}
static string snapshotContents(const SnapshotInfo& s){
 return std::to_string(s.games)+" games | "+(s.hasMii?(s.miis>=0?std::to_string(s.miis)+(s.miis==1?" Mii":" Miis")+(s.selection?" selected":""):"Mii DB invalid"):"No Miis")+" | "+sizeLabel(s.bytes);
}
static string snapshotDescription(const SnapshotInfo& s){
 return "Modified: "+dateLabel(s.modified)+"\n"+snapshotContents(s)+"\nFiles: "+std::to_string(s.files)+"\n"+(s.partial?"Unfinished .part files: "+std::to_string(s.partial)+"\n":"");
}
struct VolumeSpace{uint64_t total=0,free=0;bool known=false;};
static VolumeSpace volumeSpace(const string& path){
 struct statvfs v{};if(statvfs(path.c_str(),&v)||!v.f_blocks)return {};
 uint64_t unit=v.f_frsize?v.f_frsize:v.f_bsize;
 if(!unit||uint64_t(v.f_blocks)>UINT64_MAX/unit||v.f_bavail>v.f_blocks)return {};
 return {uint64_t(v.f_blocks)*unit,uint64_t(v.f_bavail)*unit,true};
}
// A full-file CRC in the original backup's validation report protects the
// unchecksummed Mii tail as well. Old imports without the report get a
// clearly labelled core-only check rather than a false full-file PASS.
static bool verifyMiiFile(const string& path){
 auto b=loadDB(path);string report=path+".validation.txt";
 if(!exists(report))return false;
 struct stat st{};if(stat(report.c_str(),&st)||!S_ISREG(st.st_mode)||st.st_size<0||st.st_size>8192)die("Invalid Mii validation report");
 string text(size_t(st.st_size),'\0');FatFile f(report,"rb");f.read(text.data(),text.size());
 if(fgetc(f.f)!=EOF||ferror(f.f))die("Mii validation report changed");
 const string tag="Full-file CRC32: ";size_t at=text.find(tag);
 if(at==string::npos||(at&&text[at-1]!='\n'))die("Mii validation report missing full CRC32");
 at+=tag.size();string recorded=text.substr(at,8);
 if(!hex8(recorded)||at+8>=text.size()||(text[at+8]!='\r'&&text[at+8]!='\n'))die("Invalid recorded Mii CRC32");
 if(recorded!=hexval(~crc32(~0u,b.data(),b.size()),8))die("Mii full-file CRC32 differs from backup report");
 return true;
}
struct CheckCount{unsigned good=0,bad=0,skip=0,notRun=0;};
static ScanResult verifySnapshot(const string& dir,bool finishing){
 ScanResult r;ScanTimer timer;auto all=snapshotFiles(dir);
 try{checkInventory(dir,all,finishing);}catch(const std::exception& e){
  r.integrityFailed=true;r.warnings=true;r.complete=true;
  r.summary=outcomeCounts("Snapshot inventory",0,1,0,0)+"Backup incomplete or invalid: "+e.what()+"\n";
  r.details=r.summary;return r;
 }
 enum Kind{Game,Mii,Owner,Disc,Incomplete};
 struct Task{Kind kind;string name;};
 vector<Task> tasks;std::set<string> names;
 for(auto& f:all)names.insert(f.name);
 for(auto& f:all)if(endsWith(f.name,".sbw"))tasks.push_back({Game,f.name});
 if(names.count(MII_SELECTION))tasks.push_back({Mii,MII_SELECTION});
 if(names.count("RFL_DB.dat"))tasks.push_back({Mii,"RFL_DB.dat"});
 for(auto& f:all){
  if(endsWith(f.name,".sbw.meta"))tasks.push_back({Owner,f.name});
  else if(endsWith(f.name,".sbw.tmdmeta"))tasks.push_back({Disc,f.name});
  else if(endsWith(f.name,".part"))tasks.push_back({Incomplete,f.name});
 }
 // Missing optional sidecars are skips, not corrupt archives.
 for(auto& f:all)if(f.name.size()==20&&endsWith(f.name,".sbw")&&allowedTitle(f.name.substr(0,16))){
  if(!names.count(f.name+".meta"))tasks.push_back({Owner,f.name+".meta"});
  if(f.name.substr(0,8)=="00010000"&&!names.count(f.name+".tmdmeta"))tasks.push_back({Disc,f.name+".tmdmeta"});
 }
 if(tasks.empty())die("No backup files found");
 std::array<CheckCount,5> counts{};for(auto& task:tasks)counts[task.kind].notRun++;
 std::map<string,u32> verified;std::map<string,u32> owners;
 unsigned done=0,good=0,bad=0,skip=0;bool coreOnly=false;
 for(auto& task:tasks){
  if(quit||externalIoFault)break;
  auto& c=counts[task.kind];string path=join(dir,task.name),detail;
  string label=task.kind==Game&&task.name.size()==20&&allowedTitle(task.name.substr(0,16))?archiveLabel(path,task.name.substr(0,16)):task.name;
  scanProgress("Verifying",done+1,tasks.size(),label,"files");
  try{
   if(task.kind==Game){
    if(task.name.size()!=20||!allowedTitle(task.name.substr(0,16)))die("Invalid archive filename");
    u32 sum=0;auto id=readArchive(path,"",nullptr,&sum);if(id!=task.name.substr(0,16))die("Archive ID differs from filename");
    verified[task.name]=sum;
   }else if(task.kind==Mii){
    if(task.name==MII_SELECTION){
     auto b=readSelection(miiInput(dir));
     detail=" (selected records: "+std::to_string(countMiis(b))+")";
    }else if(!verifyMiiFile(path)){coreOnly=true;detail=" (main CRC only; no full-file report)";}
   }else if(task.kind==Incomplete)die("Unfinished temporary file retained; do not restore");
   else{
    if(!names.count(task.name)){c.skip++;skip++;detail="SKIP: optional sidecar missing: "+task.name;r.details+=detail+"\n";c.notRun--;done++;uiCounts(good,bad,skip);continue;}
    string arc=task.name.substr(0,20);if(!verified.count(arc))die("Sidecar has no verified matching archive");
    string id=arc.substr(0,16);
    if(task.kind==Owner){auto meta=loadSaveMeta(path,id,verified.at(arc));owners[arc]=meta.data.owner;}
    else{
     // The ownership sidecar might appear later alphabetically. Read it
     // directly and verify its binding rather than trusting file ordering.
     auto owner=owners.count(arc)?owners.at(arc):loadSaveMeta(join(dir,arc+".meta"),id,verified.at(arc)).data.owner;
     loadDiscMeta(path,id,verified.at(arc),owner);
    }
   }
   c.good++;good++;detail="PASS: "+task.name+detail;
  }catch(const std::exception& e){c.bad++;bad++;detail="FAIL: "+task.name+": "+e.what();}
  c.notRun--;done++;r.details+=detail+"\n";uiCounts(good,bad,skip);
 }
 r.complete=done==tasks.size()&&!quit&&!externalIoFault;
 r.integrityFailed=bad!=0;r.warnings=bad||skip||coreOnly;
 r.summary=string(r.complete?"INTEGRITY SCAN COMPLETE":"INTEGRITY SCAN STOPPED")+"\nSnapshot: "+dir+"\n";
 const char* labels[]={"Game archives",names.count(MII_SELECTION)?"Mii selection":"Mii database","Ownership metadata","Disc metadata","Incomplete files"};
 for(unsigned i=0;i<counts.size();i++){auto& c=counts[i];if(c.good+c.bad+c.skip+c.notRun)r.summary+=outcomeCounts(labels[i],c.good,c.bad,c.skip,c.notRun);}
 if(coreOnly)r.summary+="Mii main CRC valid; full-file checksum not available.\n";
 r.summary+="CRC/structure checks only, not signature or destination eligibility checks.\nNo NAND writes were made.\n"+timer.summary();
 return r;
}
// Restrict rollback UI to existing destination saves; it never creates a
// missing title or changes disc listings. Exact archive ID and CRC rechecked.
static SavePlan planRollbackGame(const string& file,const string& expectedId){
 UidTable uids;bool readable=false;try{uids=loadUidTable();readable=true;}catch(const std::exception&){}
 auto p=planSave(file,readable?&uids:nullptr);
 if(p.title!=expectedId||p.state!=SaveState::Existing)die("Rollback requires an existing initialized matching save");
 return p;
}
static bool executeRollbackGame(const string& file,const SavePlan& approved){
 auto check=planRollbackGame(file,approved.title);
 if(check.archiveCrc!=approved.archiveCrc||!sameAttr(check.data,approved.data))die("Rollback source or destination changed; no restore started");
 return restoreTitle(file,&check);
}
