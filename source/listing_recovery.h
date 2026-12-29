// Reversible test for TMD-only directories created by a completed SaveBridge
// restore. Never move data, tickets, executable content, or system titles.
static constexpr const char* LISTING_HOLD="/shared2/sbwmenu";
static string listingHoldParent(const string& t){
 if(!allowedTitle(t)||t.substr(0,8)!="00010000")die("Not an ordinary disc title");
 return np(LISTING_HOLD,t.substr(8));
}
static string listingLive(const string& t){return np(titlePath(t),"content");}
static string listingHeld(const string& t){return np(listingHoldParent(t),"content");}
static bool nandPresent(const string& p){
 Attr a{};int n=getAttr(p,a);if(n==-106)return false;ck(n,"Inspect "+p);return true;
}
static string readJournalText(const string& file){
 FatFile f(file,"rb");
 if(fseek(f.f,0,SEEK_END))die("Cannot size journal");
 long len=ftell(f.f);
 if(len<=0||len>2*1024*1024)die("Unexpected journal length");
 if(fseek(f.f,0,SEEK_SET))die("Cannot rewind journal");
 string s(size_t(len),'\0');f.read(s.data(),s.size());if(fgetc(f.f)!=EOF||ferror(f.f))die("Journal changed during read");f.close();
 if(s.find('\0')!=string::npos)die("Invalid journal text");
 return s;
}
static vector<string> addedListingsInJournal(const string& journal,const string& source){
 string expected="Bulk restore: "+source,singleExpected="Single disc listing repair: "+source;
 const string prefix="DISC LISTING ADDED & VERIFIED ",countPrefix="Disc listings added: ";
 std::set<string> seen,begun;vector<string> ids;
 bool hasSource=false,complete=false,clean=false,hasCount=false,single=false,completionSingle=false;unsigned recorded=0;
 for(size_t pos=0;pos<journal.size();){
  size_t end=journal.find('\n',pos);if(end==string::npos)end=journal.size();
  string line=journal.substr(pos,end-pos);pos=end+1;if(!line.empty()&&line.back()=='\r')line.pop_back();
  if(line.rfind("Bulk restore: ",0)==0){if(hasSource||line!=expected)die("Restore journal source mismatch");hasSource=true;}
  else if(line.rfind("Single disc listing repair: ",0)==0){if(hasSource||line!=singleExpected)die("Restore journal source mismatch");hasSource=true;single=true;}
  else if(line=="RESTORE SCAN COMPLETE"||line=="LISTING REPAIR COMPLETE"){
   if(complete)die("Duplicate completion record");
   completionSingle=line=="LISTING REPAIR COMPLETE";complete=true;
  }
  else if(line.rfind("RESTORE STOPPED",0)==0||line.rfind("LISTING REPAIR STOPPED",0)==0||line.rfind("STOP:",0)==0)die("Journal describes an interrupted restore");
  else if(line=="Failures: 0; saves unfinished: 0")clean=true;
  else if(line.rfind("Failures: ",0)==0)die("Journal contains failed or unfinished saves");
  else if(line.rfind(countPrefix,0)==0){
   if(hasCount)die("Duplicate listing count");
   string n=line.substr(countPrefix.size());
   if(n.empty()||n.size()>4||n.find_first_not_of("0123456789")!=string::npos)die("Invalid listing count");
   recorded=std::stoul(n);hasCount=true;
  }else if(line.rfind("BEGIN DISC LISTING ",0)==0){
   string t=line.substr(19);
   if(!allowedTitle(t)||t.substr(0,8)!="00010000"||!begun.insert(t).second)die("Invalid or duplicate listing BEGIN");
  }else if(line.rfind(prefix,0)==0){
   string t=line.substr(prefix.size());
   if(!allowedTitle(t)||t.substr(0,8)!="00010000"||!begun.count(t)||!seen.insert(t).second)die("Invalid or unpaired listing addition record");
   ids.push_back(t);
  }
 }
 if(!hasSource||!complete||single!=completionSingle||!clean||!hasCount||ids.empty()||ids.size()!=recorded||begun!=seen||(single&&recorded!=1))
  die("Journal does not prove the exact completed listing additions");
 return ids;
}
struct HoldItem{string title;DiscMeta expected;bool held;u32 uid;};
struct HoldPlan{string source,journal,holdingAttrs;vector<HoldItem> items;unsigned installed=0,held=0;};
static string listingAttrsText(const Attr& a){
 return hexval(a.owner,8)+"/"+hexval(a.group,4)+" flags="+hexval(a.flags,2)+
  " perms="+std::to_string(a.op)+"/"+std::to_string(a.gp)+"/"+std::to_string(a.xp);
}
static Attr checkHoldContainer(const string& p){
 Attr a=attrs(p);
 // IOS may assign the Homebrew Channel's effective UID/GID (0x000f)
 // rather than the root UID modeled in the original host test. Only allow
 // these known service identities and the exact private creation permissions.
 // Contents are separately checked against the journal; never chown a folder.
 bool serviceOwner=a.owner==0||a.owner==0xf;
 bool serviceGroup=a.group==0||a.group==0xf;
 if(!isDir(p)||!serviceOwner||!serviceGroup||a.flags!=0||a.op!=3||a.gp!=3||a.xp!=0)
  die("Unexpected recovery container attributes: "+p+"\nActual: "+listingAttrsText(a)+
   "\nExpected UID/GID 0 or f; flags 00; perms 3/3/0.");
 return a;
}
static void checkHoldRoot(const std::set<string>& allowed){
 if(!nandPresent(LISTING_HOLD))return;
 checkHoldContainer(LISTING_HOLD);
 for(auto n:ndir(LISTING_HOLD)){
  if(n.size()!=8||n.find_first_not_of("0123456789abcdef")!=string::npos)die("Unrecognized recovery entry; preserve it: "+n);
  string parent=np(LISTING_HOLD,n);checkHoldContainer(parent);
  auto children=ndir(parent);
  // Previous completed diagnostic sessions may leave empty verified
  // containers. Never operate across unrelated nonempty holding folders.
  if(!allowed.count("00010000"+n)&&!children.empty())die("Unrelated held listing; restore it using its original journal: "+n);
  if(!children.empty()&&children!=vector<string>{"content"})die("Unexpected recovery files: "+parent);
 }
}
static void verifyListingDirectory(const string& path,const HoldItem& item){
 if(!isDir(path)||ndir(path)!=vector<string>{"title.tmd"})die("Not exactly a TMD-only directory: "+path);
 if(readDiscTmd(np(path,"title.tmd"),item.title)!=item.expected.tmd)die("TMD changed from verified source: "+item.title);
 verifyAttr(path,item.expected.dir);verifyAttr(np(path,"title.tmd"),item.expected.file);
}
static Attr verifyListingSave(const HoldItem& item){
 string data=np(titlePath(item.title),"data");auto a=attrs(data);
 if(a.owner!=item.uid||!isDir(data)||ndir(data).empty())die("Current game save or UID not verified: "+item.title);
 return a;
}
static u32 listingSaveHash(const HoldItem& item,const Attr& a){
 string p=np(titlePath(item.title),"data");verifyAttr(p,a);
 HashWriter h;h.put("SBW1",4);h.put(item.title.data(),16);putEntry(h,p,"",0);h.byte(0);return ~h.crc;
}
static HoldPlan planListingHold(const string& source,const string& journal){
 HoldPlan plan;plan.source=source;plan.journal=journal;
 auto ids=addedListingsInJournal(readJournalText(journal),source);
 std::set<string> idSet(ids.begin(),ids.end());checkHoldRoot(idSet);
 plan.holdingAttrs=nandPresent(LISTING_HOLD)?listingAttrsText(checkHoldContainer(LISTING_HOLD)):"not created";
 auto uids=loadUidTable();
 for(auto t:ids){
  if(quit||externalIoFault)die("Read-only preflight interrupted");
  scanProgress("Verifying listing",plan.items.size()+1,ids.size(),titleLabel(t));
  checkGameStagePaths(t);
  string file=join(source,t+".sbw");u32 crc=0;
  if(readArchive(file,"",nullptr,&crc)!=t)die("Archive title mismatch: "+t);
  auto m=loadSaveMeta(file+".meta",t,crc);
  DiscMeta dm=loadDiscMeta(file+".tmdmeta",t,crc,m.data.owner);
  u32 uid=titleUid(uids,t);if(!uid)die("No destination title UID: "+t);
  if(dm.dir.owner==m.data.owner)dm.dir.owner=uid;
  if(dm.file.owner==m.data.owner)dm.file.owner=uid;
  bool live=nandPresent(listingLive(t)),held=nandPresent(listingHeld(t));
  if(live==held)die("Expected exactly one listing copy (both or neither exists): "+t+"; do not launch games or overwrite anything");
  HoldItem item{t,std::move(dm),held,uid};
  verifyListingSave(item);verifyListingDirectory(held?listingHeld(t):listingLive(t),item);
  if(held)++plan.held;else ++plan.installed;
  plan.items.push_back(std::move(item));
 }
 return plan;
}
static string holdPlanSummary(const HoldPlan& p){
 return "Source: "+p.source+"\nRestore journal: "+p.journal+"\nVerified journal-added listings: "+std::to_string(p.items.size())+
  "\nInstalled: "+std::to_string(p.installed)+"\nTemporarily held: "+std::to_string(p.held)+"\nHolding folder: "+p.holdingAttrs+"\nOnly title.tmd directories are eligible.\n";
}
static Attr ensureHoldContainer(const string& p){
 if(!nandPresent(p)){mustAbsent(p);ck(ISFS_CreateDir(p.c_str(),0,3,3,0),"Create listing-only recovery container "+p);}
 return checkHoldContainer(p);
}
static void copyVerifiedListing(const string& from,const string& out,const HoldItem& item){
 // Copy ONLY the TMD to a separate external recovery report; verify exact bytes,
 // not just a hash. The original archive and sidecar are never changed.
 copyNandToFat(np(from,"title.tmd"),out);
 FatFile f(out,"rb");vector<unsigned char> bytes(item.expected.tmd.size());
 f.read(bytes.data(),bytes.size());if(bytes!=item.expected.tmd||fgetc(f.f)!=EOF||ferror(f.f))die("External TMD copy differs");f.close();
}
enum class ListingAction {HoldAll,RestoreAll,RestoreHalf};
static ScanResult moveVerifiedListings(const HoldPlan& p,ListingAction action){
 ensureWritable();
 ScanResult r;unsigned moved=0,failed=0;
 bool hold=action==ListingAction::HoldAll;
 unsigned target=hold?p.installed:(action==ListingAction::RestoreHalf?(p.held+1)/2:p.held);
 string dir=snapshot("reports"),journal=join(dir,"listing_recovery.txt");
 auto note=[&](const string& line){journalLine(journal,line);r.details+=line+"\n";progress(line);};
 note("Listing-only recovery experiment; NO game save paths written");
 note(holdPlanSummary(p));
 note(hold?"Action: HOLD installed added listings":"Action: RESTORE held listings");
 note("Target moves: "+std::to_string(target));
 try{
  std::set<string> ids;for(auto& i:p.items)ids.insert(i.title);checkHoldRoot(ids);
  auto uids=loadUidTable();
  for(auto& item:p.items){
   if(moved==target)break;
   if(quit||externalIoFault)die("Listing recovery interrupted");
   if(item.held==hold)continue;
   string t=item.title,live=listingLive(t),held=listingHeld(t),from=hold?live:held,to=hold?held:live;
   note("BEGIN "+t+" "+from+" -> "+to);
   checkGameStagePaths(t);
   if(titleUid(uids,t)!=item.uid)die("Destination UID changed");
   verifyListingDirectory(from,item);mustAbsent(to);
   auto a=verifyListingSave(item);u32 before=listingSaveHash(item,a);
   note("Save CRC before: "+hexval(before,8));
   copyVerifiedListing(from,join(dir,t+".tmd"),item);
   note("External TMD copy verified. Directory "+listingAttrsText(item.expected.dir)+"; file "+listingAttrsText(item.expected.file));
   if(hold){
    note("Holding root: "+listingAttrsText(ensureHoldContainer(LISTING_HOLD)));
    note("Holding title parent: "+listingAttrsText(ensureHoldContainer(listingHoldParent(t))));
   }
   if(quit||externalIoFault)die("Interrupted before listing move");
   mustAbsent(to);
   int rr=ISFS_Rename(from.c_str(),to.c_str());
   if(rr<0){
    // A failed IPC request is not proof no rename happened. If the original
    // is still present verify it; otherwise retain both locations for review.
    try{mustAbsent(to);verifyListingDirectory(from,item);}
    catch(...){lockRestores();die("URGENT: move state uncertain; preserve both locations and external TMD copy: "+t);}
    die("Rename failed; original verified (IOS "+std::to_string(rr)+")");
   }
   try{
    mustAbsent(from);verifyListingDirectory(to,item);
    if(listingSaveHash(item,a)!=before)die("Live save checksum changed after metadata move");
   }catch(...){
    // Move back only when we can prove the source is absent and target is
    // the expected metadata; never delete, replace or merge anything.
    try{mustAbsent(from);verifyListingDirectory(to,item);renameN(to,from);mustAbsent(to);verifyListingDirectory(from,item);}
    catch(...){lockRestores();die("URGENT: rollback not verified; preserve both locations and external TMD copy: "+t);}
    die("Move verification failed; original metadata location restored: "+t);
   }
   ++moved;note("MOVED & VERIFIED "+t+"; live save CRC unchanged");
  }
  r.complete=moved==target&&!quit&&!externalIoFault;
 }catch(const std::exception& e){
  ++failed;lockRestores();r.details+="STOP: "+string(e.what())+"\n";
  if(!externalIoFault){try{journalLine(journal,"STOP: "+string(e.what()));}catch(...){}}
  r.summary="Stop: "+string(e.what())+"\n";
 }
 r.summary=string(r.complete?"LISTING TEST COMPLETE":"LISTING TEST STOPPED")+"\n"+r.summary+
  "Verified metadata moves: "+std::to_string(moved)+"/"+std::to_string(target)+
  "\nFailures: "+std::to_string(failed)+"\nNo game-save or Mii files written.\nReport: "+journal+
  "\nDo not launch games while listings are held.\n";
 if(!externalIoFault){try{journalLine(journal,r.summary);}catch(...){r.complete=false;lockRestores();r.summary="Journal finalization failed; stop.\n"+r.summary;}}
 return r;
}
