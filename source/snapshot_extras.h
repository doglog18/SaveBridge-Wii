#pragma once
// Only user-initiated backups get a second, independent scan. Rollback creation has
// its own readback checks and must never enter a UI or start another backup.
static void autoVerify(ScanResult& r,const string& dir,const vector<string>& games,bool miis){
 if(!r.complete)return;
 try{
  uiStage("Verifying finished snapshot");
  for(auto& id:games)if(!exists(join(dir,id+".sbw")))die("Missing expected archive "+id);
  if(miis&&!verifyMiiFile(join(dir,"RFL_DB.dat")))die("Missing Mii verification report");
  auto checked=verifySnapshot(dir,true);
  r.details+="\nAutomatic verification\n"+checked.summary+checked.details;
  if(!checked.complete||checked.integrityFailed||externalIoFault)die("Integrity scan failed or interrupted");
  if(!miis&&games.empty()&&!hasSelection(dir))die("Missing selected Mii file");
  finishInventory(dir);
  r.warnings|=checked.warnings;
  r.summary=outcomeCounts("Auto verification",1,0,0,0)+r.summary;
 }catch(const std::exception& e){
  r.complete=false;r.warnings=true;
  if(r.summary.rfind("BACKUP",0)==0)r.summary.erase(0,r.summary.find('\n')+1);
  r.summary=outcomeCounts("Auto verification",0,1,0,0)+"BACKUP NOT VERIFIED: "+e.what()+"\n"+r.summary;
 }
}
static string smallText(const string& path){
 if(!exists(path))return {};
 auto read=[](const string& p){
  char buf[65];FatFile f(p,"rb");size_t n=fread(buf,1,sizeof buf,f.f);
  if(ferror(f.f))die("Cannot read "+p);
  return n==sizeof buf?string():string(buf,n);
 };
 return read(path);
}
static void saveText(const string& path,const string& value){
 if(value.empty()||value.size()>64||externalIoFault)die("Invalid preference or storage unavailable");
 string tmp=path+".new",old=path+".old";
 if(exists(tmp)||exists(old))die("Unfinished settings update. Check "+path);
 {FatFile f(tmp,"wb");f.write(value.data(),value.size());f.close();}
 if(smallText(tmp)!=value)die("Could not verify "+tmp);
 bool present=exists(path);
 if(present&&rename(path.c_str(),old.c_str()))die("Cannot preserve previous setting");
 if(rename(tmp.c_str(),path.c_str())){
  if(present)rename(old.c_str(),path.c_str());
  die("Could not save "+path);
 }
 if(present&&remove(old.c_str()))die("Old settings retained at "+old);
}
struct Preferences{
 bool icons=false,lists=false,rumble=true,animations=true;
 unsigned aspect=0; // system, 4:3, 16:9
 string encode()const{return string("SBW3")+(icons?'1':'0')+(lists?'1':'0')+(rumble?'1':'0')+(animations?'1':'0')+char('0'+aspect);}
 static Preferences decode(const string& s){
  if(s.size()==7&&s.substr(0,4)=="SBW2"&&s.find_first_not_of("01",4)==string::npos)
   return {s[4]=='1',s[5]=='1',s[6]=='1'};
  if(s.size()!=9||s.substr(0,4)!="SBW3"||s.substr(4,4).find_first_not_of("01")!=string::npos||s[8]<'0'||s[8]>'2')return {};
  return {s[4]=='1',s[5]=='1',s[6]=='1',s[7]=='1',unsigned(s[8]-'0')};
 }
};
static Preferences prefs;
static string identityStatus(const vector<u8>& db,unsigned slot,const vector<u8>* live){
 auto r=miiRecord(db,slot);
 if(std::all_of(r+24,r+28,[](u8 b){return !b;}))return "Invalid ID";
 auto match=[&](const vector<u8>& other,int skip){
  int found=-1;
  for(unsigned i=0;i<MII_SLOTS;i++){
   auto item=miiRecord(other,i);
   if(int(i)==skip||emptyMiiRecord(item)||miiCollisionKey(item)!=miiCollisionKey(r))continue;
   if(found!=-1||memcmp(item+24,r+24,8))return -2;
   found=int(i);
  }
  return found;
 };
 int same=match(db,int(slot));
 if(same==-2)return "ID conflict";
 if(same>=0)return "Duplicate ID";
 if(!live)return "Unique ID";
 int index=match(*live,-1);
 if(index==-2)return "ID conflict";
 if(index<0)return "New Mii";
 return memcmp(miiRecord(*live,index),r,MII_BYTES)?"Different data":"Same Mii";
}
// WIBN: 0xa0-byte header, 192x64 banner, then one to eight 48x48
// RGB5A3 icon frames. Decode only frame zero, in 4x4 tile order.
constexpr unsigned iconOffset=0xa0+192*64*2,iconEnd=iconOffset+48*48*2;
static vector<uint32_t> decodeIcon(const u8* b,size_t len){
 if(len<iconEnd||memcmp(b,"WIBN",4))return {};
 vector<uint32_t> out(48*48);
 for(int y=0;y<48;y++)for(int x=0;x<48;x++){
  unsigned i=iconOffset+2*((y/4*12+x/4)*16+(y%4)*4+x%4);
  unsigned v=(b[i]<<8)|b[i+1],alpha=(v&0x8000)?7:v>>12;
  unsigned rgb=0;
  for(unsigned c=0;c<3;c++){
   unsigned channel=(v&0x8000)?((v>>(c*5))&31)*255/31:((v>>(c*4))&15)*17;
   unsigned bg=(0x253a55>>(c*8))&255;
   rgb|=((channel*alpha+bg*(7-alpha))/7)<<(c*8);
  }
  out[y*48+x]=rgb;
 }
 return out;
}
