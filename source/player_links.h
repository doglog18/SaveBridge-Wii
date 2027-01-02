#pragma once
// Read-only Wii Sports US (RSPE, RPSP0000) check. The player table index
// is NOT necessarily the Mii slot. Match all eight raw CreateID bytes.
static constexpr const char* SPORTS_US="0001000052535045";
static constexpr size_t SPORTS_BYTES=0x20000;
struct PlayerLinks{
 bool supported=false;
 u32 crc=0;
 vector<string> ids;
};
// Both sources stream the entire file, even for unrecognized headers:
// the enclosing archive must still consume and verify every byte.
template<class ReadChunk>
static PlayerLinks readSports(ReadChunk readChunk){
 PlayerLinks table;
 u32 crc=~0u;
 size_t next=0x60;
 u8 id[8];
 for(size_t pos=0;pos<SPORTS_BYTES;){
  const size_t n=std::min(CHUNK,SPORTS_BYTES-pos);
  readChunk(n);
  if(!pos)table.supported=!memcmp(io,"RPSP0000",8);
  if(table.supported){
   crc=crc32(crc,io,n);
   while(next<0x60+100*0x455 && next<pos+n){
    // Carry a partial ID across chunk boundaries.
    size_t start=std::max(pos,next),end=std::min(next+sizeof id,pos+n);
    memcpy(id+(start-next),io+(start-pos),end-start);
    if(end<next+sizeof id)break;
    if(std::any_of(id,id+sizeof id,[](u8 b){return b!=0;}))
     table.ids.emplace_back(reinterpret_cast<const char*>(id),sizeof id);
    next+=0x455;
   }
  }
  pos+=n;
 }
 if(table.supported)table.crc=~crc;
 return table;
}
static PlayerLinks installedSports(){
 string path=np(np(titlePath(SPORTS_US),"data"),"RPSports.dat");
 Attr attr{};if(getAttr(path,attr)==-106)return {};
 NFile file(path,ISFS_OPEN_READ);
 if(file.size()!=SPORTS_BYTES)return {};
 return readSports([&](size_t n){file.read(io,n);});
}
static int exactMiiSlot(const vector<u8>& db,const string& id){
 if(db.size()<MII_END||id.size()!=8)return -1;
 int slot=-1;
 for(unsigned i=0;i<MII_SLOTS;i++){
  auto r=miiRecord(db,i);
  if(memcmp(r+24,id.data(),8))continue;
  if(slot>=0||nameOf(r).empty())return -1;
  slot=int(i);
 }
 return slot;
}
static string linkReview(const PlayerLinks& players,const vector<u8>& db,const vector<u8>* reference,bool& warning){
 if(!players.supported)return "Wii Sports: unsupported player data. Links not checked.\n";
 unsigned matched=0,moved=0;
 for(const auto& id:players.ids){
  int slot=exactMiiSlot(db,id);
  if(slot<0||std::count(players.ids.begin(),players.ids.end(),id)!=1)continue;
  ++matched;
  int before=reference?exactMiiSlot(*reference,id):-1;
  if(before>=0&&before!=slot)++moved;
 }
 warning|=matched!=players.ids.size()||moved!=0;
 return "Wii Sports US: "+std::to_string(matched)+"/"+std::to_string(players.ids.size())+
  " player IDs matched. "+(reference?"Moved: "+std::to_string(moved)+". ":"")+
  (matched!=players.ids.size()||moved?"WARNING: check Mii links before playing. ":"")+
  "Check progress in-game.\n";
}
static string reviewInstalledLinks(const MiiRestorePlan& plan,bool after,bool& warn,const PlayerLinks& before){
 if(!before.supported)return {};
 try{
  if(!after)return linkReview(before,plan.result,&plan.original,warn);
  auto now=installedSports();
  if(!now.supported||now.crc!=before.crc){warn=true;return "WARNING: Wii Sports player file changed or unavailable.\n";}
  auto db=loadNandDB();if(!dbProblem(db).empty())die("Invalid Mii database");
  return "Wii Sports player file unchanged. "+linkReview(now,db,&plan.original,warn);
 }catch(const std::exception&){warn=true;return "WARNING: Wii Sports links could not be checked.\n";}
}
static PlayerLinks optionalSports(){
 try{return installedSports();}catch(const std::exception&){logLine("Wii Sports player file unreadable; link check unavailable.");return {};}
}
