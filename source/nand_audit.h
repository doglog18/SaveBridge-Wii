// Read-only diagnostic routines. Included after SaveBridge's archive helpers.
// For the Wii banner dimensions see https://wiibrew.org/wiki/Savegame_Files.
// For FS stats see https://wiibrew.org/wiki//dev/fs.
static string auditAttr(const Attr& a){
 return hexval(a.owner,8)+"/"+hexval(a.group,4)+" flags="+hexval(a.flags,2)+
  " perms="+std::to_string(a.op)+"/"+std::to_string(a.gp)+"/"+std::to_string(a.xp);
}
static string bannerProblem(u32 size,const unsigned char* magic){
 if(size<4||memcmp(magic,"WIBN",4))return "unexpected banner signature";
 if(size<0x72a0||size>0xf0a0||(size-0x72a0)%0x1200)return "unusual banner size";
 return "";
}
static ScanResult inspectNandForMenu(const string& source){
 ScanResult r;
 string file=join(snapshot("reports"),"nand_menu_audit.txt");
 unsigned saves=0,found=0,flags=0,errors=0,matched=0,different=0,sidecars=0;
 auto note=[&](const string& line){journalLine(file,line);r.details+=line+"\n";progress(line);};
 auto warning=[&](const string& line){++flags;note("CHECK: "+line);};
 note("SaveBridge Inspector 0.2.3 | read-only NAND audit");
 note("Source comparison: "+(source.empty()?string("none"):source));
#ifndef HOST_TEST
 // /dev/fs GetStats returns seven u32 values; allocate an aligned 32-byte buffer.
 alignas(32) u32 stats[8]={};int st=ISFS_GetStats(stats);
 note("ISFS_GetStats: "+std::to_string(st));
 if(st>=0){
  note("Cluster size: "+std::to_string(stats[0])+"; free clusters: "+std::to_string(stats[1])+
       "; used: "+std::to_string(stats[2])+"; bad: "+std::to_string(stats[3])+
       "; reserved: "+std::to_string(stats[4])+"; free inodes: "+std::to_string(stats[5])+
       "; used inodes: "+std::to_string(stats[6]));
  if(stats[1]<64||stats[5]<32)warning("Very low reported NAND capacity");
 }
 std::set<string> esTitles;u32 count=0;int er=ES_GetNumTitles(&count);bool esReadable=false;
 note("ES_GetNumTitles: "+std::to_string(er)+" count="+std::to_string(count));
 if(er>=0&&count&&count<=8192){
  std::unique_ptr<u64,decltype(&free)> ids((u64*)memalign(32,(size_t(count)*8+31)&~size_t(31)),&free);
  if(ids){
   er=ES_GetTitles(ids.get(),count);note("ES_GetTitles: "+std::to_string(er));
   if(er>=0){esReadable=true;for(u32 i=0;i<count;i++){u64 id=ids.get()[i];esTitles.insert(hexval(id>>32,8)+hexval(u32(id),8));}}
  }
 }
#endif
 UidTable uids;
 try{uids=loadUidTable();note("UID registry entries: "+std::to_string(uids.size()));}
 catch(const std::exception& e){warning(string("UID registry: ")+e.what());}
 vector<string> all;
 for(string cat:{"00010000","00010001","00010004"}){
  string base="/title/"+cat;Attr a{};int rc=getAttr(base,a);
  if(rc==-106)continue;
  if(rc<0){++errors;warning("Cannot inspect category "+base+": "+std::to_string(rc));continue;}
  try{
   for(auto n:ndir(base)){
    if(hex8(n))all.push_back(cat+n);
    else warning("Unexpected entry in title category: "+join(base,n));
   }
  }catch(const std::exception& e){++errors;warning(e.what());}
 }
 for(const auto& t:all){
  if(quit||externalIoFault)break;
  ++found;scanProgress("Inspecting",found,all.size(),titleLabel(t));
  note("BEGIN "+t);
  try{
   string base=titlePath(t),data=np(base,"data"),content=np(base,"content"),tmd=np(content,"title.tmd");
   Attr a{};int rc=getAttr(data,a);bool hasData=false;
   if(rc==-106)note("No data directory");
   else {ck(rc,"Inspect "+data);if(!isDir(data))die("Data path not a directory");
    hasData=!ndir(data).empty();note("Data: "+auditAttr(a)+(hasData?" nonempty":" empty"));}
   for(auto name:{"sbwnew","sbwold","sbwtmd"}){
    Attr tmp{};int status=getAttr(np(base,name),tmp);
    if(status>=0)warning(t+" recovery path present: "+name);
    else if(status!=-106)warning(t+" recovery path check failed: "+name+" "+std::to_string(status));
   }
   u32 uid=titleUid(uids,t);note("Registered UID: "+(uid?hexval(uid,8):string("unavailable")));
   if(hasData){
    ++saves;
    if(uid&&a.owner!=uid)warning(t+" data owner differs from registered UID");
#ifndef HOST_TEST
    alignas(32) u32 clusters=0,inodes=0;int ur=ISFS_GetUsage(data.c_str(),&clusters,&inodes);
    note("Save usage status="+std::to_string(ur)+" clusters="+std::to_string(clusters)+" inodes="+std::to_string(inodes));
    if(ur<0)warning(t+" save usage query failed");
#endif
    string banner=np(data,"banner.bin");Attr ba{};int br=getAttr(banner,ba);
    if(br==-106)warning(t+" banner.bin absent (may be legitimate)");
    else{
     ck(br,"Inspect "+banner);NFile b(banner,ISFS_OPEN_READ);u32 n=b.size(),remaining=n,c=~0u;
     unsigned char magic[4]={};
     // A normal banner is small. Do not read a wildly oversized file merely for diagnosis.
     if(n<=1024*1024){
      bool first=true;
      while(remaining){u32 take=std::min<u32>(remaining,CHUNK);b.read(io,take);
       if(first){memcpy(magic,io,std::min<u32>(take,4));first=false;}c=crc32(c,io,take);remaining-=take;}
      b.close();note("Banner bytes="+std::to_string(n)+" CRC32="+hexval(~c,8)+" "+auditAttr(ba));
      string problem=bannerProblem(n,magic);if(!problem.empty())warning(t+" "+problem);
     }else{b.close();warning(t+" banner unusually large: "+std::to_string(n));}
     if(uid&&ba.owner!=uid)warning(t+" banner owner differs from title UID");
    }
   }
   Attr ca{};int cr=getAttr(content,ca);bool tmdOnly=false;vector<unsigned char> tmdBytes;
   if(cr==-106)note("Content absent");
   else{
    ck(cr,"Inspect "+content);if(!isDir(content))die("Content path not a directory");
    auto names=ndir(content);tmdOnly=names.size()==1&&names[0]=="title.tmd";
    note("Content: "+auditAttr(ca)+" entries="+std::to_string(names.size())+(tmdOnly?" TMD-only":""));
    Attr ta{};int tr=getAttr(tmd,ta);
    if(tr==-106){if(hasData)warning(t+" content present but title.tmd absent");}
    else{
     ck(tr,"Inspect "+tmd);NFile f(tmd,ISFS_OPEN_READ);u32 n=f.size();f.close();
     note("TMD bytes="+std::to_string(n)+" "+auditAttr(ta));
     if(t.substr(0,8)=="00010000"&&tmdOnly){
      try{tmdBytes=readDiscTmd(tmd,t);note("Disc TMD structure: PASS CRC32="+hexval(~crc32(~0u,tmdBytes.data(),tmdBytes.size()),8));note(string("Disc TMD signature field: ")+(emptyDiscSignature(tmdBytes)?"empty":"nonempty")+" (not cryptographically verified)");}
      catch(const std::exception& e){warning(t+" disc TMD structure: "+e.what());}
     }
    }
   }
#ifndef HOST_TEST
   if(hasData||tmdOnly){
    u32 ts=0;int tr=ES_GetStoredTMDSize(strtoull(t.c_str(),nullptr,16),&ts);
    note("ES stored TMD status="+std::to_string(tr)+" bytes="+std::to_string(ts)+
       (esReadable?string(" enumerated=")+(esTitles.count(t)?"yes":"no"):string(" enumeration unavailable")));
    if(tmdOnly&&tr<0)warning(t+" TMD-only directory not recognized by ES");
    if(!tmdBytes.empty()&&tr>=0&&ts!=tmdBytes.size())warning(t+" reported TMD size differs from actual");
   }
#endif
   if(!source.empty()&&hasData){
    string arc=join(source,t+".sbw");
    if(exists(arc)){
     u32 sourceCrc=0;readArchive(arc,"",nullptr,&sourceCrc);
     HashWriter h;h.put("SBW1",4);h.put(t.data(),16);putEntry(h,data,"",0);h.byte(0);
     bool equal=sourceCrc==~h.crc;note(string("Archive CRC comparison: ")+(equal?"MATCH":"DIFFERENT (may reflect game use)"));
     if(equal)++matched;else ++different;
     if(tmdOnly&&!tmdBytes.empty()&&exists(arc+".meta")&&exists(arc+".tmdmeta")){
      auto m=loadSaveMeta(arc+".meta",t,sourceCrc);
      auto dm=loadDiscMeta(arc+".tmdmeta",t,sourceCrc,m.data.owner);
      bool match=tmdBytes==dm.tmd;note(string("Disc sidecar TMD bytes: ")+(match?"MATCH":"DIFFERENT"));
      if(match)++sidecars;else warning(t+" TMD differs from source sidecar (may predate restore)");
      if(uid){if(dm.dir.owner==m.data.owner)dm.dir.owner=uid;if(dm.file.owner==m.data.owner)dm.file.owner=uid;
       note(string("Disc sidecar attributes: ")+(sameAttr(ca,dm.dir)&&sameAttr(attrs(tmd),dm.file)?"MATCH":"DIFFERENT"));}
     }
    }else note("No archive in selected snapshot");
   }
   note("END "+t);
  }catch(const std::exception& e){++errors;warning(t+" inspection failed: "+e.what());}
 }
 r.complete=found==all.size()&&!quit&&!externalIoFault;
 r.summary=string(r.complete?"READ-ONLY AUDIT COMPLETE":"AUDIT INCOMPLETE")+
  "\nTitle directories checked: "+std::to_string(found)+"/"+std::to_string(all.size())+
  "\nNonempty saves: "+std::to_string(saves)+
  "\nArchive CRC matches: "+std::to_string(matched)+"; differences: "+std::to_string(different)+
  "\nTMD sidecar matches: "+std::to_string(sidecars)+
  "\nChecks flagged: "+std::to_string(flags)+"; inspection errors: "+std::to_string(errors)+
  "\nFlags are diagnostic, not proof of corruption.\nNo NAND files were modified.\nReport: "+file+"\n";
 journalLine(file,r.summary);return r;
}
