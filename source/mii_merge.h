// Included after the existing RFL database readers and checksum helpers.
// Merge only the 100 local 74-byte records. Preserve the destination's
// non-slot data (including hidden/Parade data) and recompute its core CRC.
// Never rewrite a CreateID, modify an occupied slot, or guess that a
// nonzero unnamed record is free.
static constexpr unsigned MII_SLOTS=100,MII_BYTES=74,MII_START=4,MII_END=MII_START+MII_SLOTS*MII_BYTES;
enum class MiiMode { Replace, Merge };
static const char* miiModeName(MiiMode mode){return mode==MiiMode::Replace?"Replace":"Merge";}
static const unsigned char* miiRecord(const vector<unsigned char>& b,unsigned i){return b.data()+MII_START+i*MII_BYTES;}
static unsigned char* miiRecord(vector<unsigned char>& b,unsigned i){return b.data()+MII_START+i*MII_BYTES;}
static bool emptyMiiRecord(const unsigned char* r){return std::all_of(r,r+MII_BYTES,[](unsigned char b){return b==0;});}
// CreateID includes the four-byte Mii ID and four-byte creator/system ID.
// Use exact raw IDs; also conservatively reserve possible flag variants
// with the same remaining 28 bits and same system ID. Never rewrite flags.
static string miiCollisionKey(const unsigned char* r){
 string key(reinterpret_cast<const char*>(r+24),8);key[0]=char(static_cast<unsigned char>(key[0])&0x0f);return key;
}
struct MiiRestorePlan{
 MiiMode mode=MiiMode::Replace;
 vector<unsigned char> source,original,result;
 bool selective=false;std::set<unsigned> selected;
 unsigned installed=0,incoming=0,added=0,identical=0,conflicts=0,moved=0,finalCount=0;
 string details;
};
struct MiiIndex{
 std::map<string,unsigned> slots;
 vector<unsigned> free;
};
static MiiIndex indexMiis(const vector<unsigned char>& b,const string& label){
 MiiIndex idx;
 for(unsigned i=0;i<MII_SLOTS;i++){
  auto r=miiRecord(b,i);
  if(emptyMiiRecord(r)){idx.free.push_back(i);continue;}
  if(nameOf(r).empty())die(label+" slot "+std::to_string(i+1)+" is nonempty but unnamed; merge blocked");
  if(std::all_of(r+24,r+28,[](unsigned char v){return v==0;}))die(label+" slot "+std::to_string(i+1)+" has an empty Mii ID; merge blocked");
  if(!idx.slots.emplace(miiCollisionKey(r),i).second)die(label+" contains duplicate or potentially conflicting Mii IDs; merge blocked");
 }
 return idx;
}
static MiiRestorePlan makeMiiPlan(const vector<unsigned char>& source,const vector<unsigned char>& original,MiiMode mode,const std::set<unsigned>* selection=nullptr){
 auto issue=dbProblem(source);if(!issue.empty())die("Source Mii database: "+issue);
 issue=dbProblem(original);if(!issue.empty())die("Installed Mii database: "+issue);
 if(source.size()!=original.size())die("Source and installed database sizes differ. NAND untouched.");
 MiiRestorePlan p;p.mode=mode;p.source=source;p.original=original;
 p.installed=countMiis(original);p.incoming=countMiis(source);
 if(selection){
  if(mode!=MiiMode::Merge||selection->empty())die("Select at least one Mii; selected imports are merge-only");
  for(unsigned i:*selection)if(i>=MII_SLOTS||emptyMiiRecord(miiRecord(source,i))||nameOf(miiRecord(source,i)).empty())die("Selected Mii slot unavailable");
  p.selective=true;p.selected=*selection;p.incoming=selection->size();
 }
 if(mode==MiiMode::Replace){p.result=source;p.finalCount=p.incoming;return p;}
 (void)indexMiis(source,"Source");auto dst=indexMiis(original,"Destination");
 p.result=original;
 vector<unsigned> missing;
 for(unsigned i=0;i<MII_SLOTS;i++){
  auto r=miiRecord(source,i);if(emptyMiiRecord(r)||(p.selective&&!p.selected.count(i)))continue;
  auto it=dst.slots.find(miiCollisionKey(r));
  if(it==dst.slots.end()){missing.push_back(i);continue;}
  unsigned j=it->second;bool same=!memcmp(r,miiRecord(original,j),MII_BYTES);
  if(same)p.identical++;else p.conflicts++;
  p.details+=string(same?"Already present":"ID conflict - kept destination")+" | Source slot "+std::to_string(i+1)+" -> destination "+std::to_string(j+1)+"\n";
 }
 if(missing.size()>dst.free.size())die("Not enough empty Mii slots. Need "+std::to_string(missing.size())+", have "+std::to_string(dst.free.size())+". Merge cancelled; no partial import.");
 std::array<int,MII_SLOTS> assignment;assignment.fill(-1);
 std::set<unsigned> available(dst.free.begin(),dst.free.end());
 // Reserve all available original positions first. Then place colliding
 // imports in the lowest remaining empty slots, in source file order.
 for(unsigned i:missing)if(available.erase(i))assignment[i]=i;
 for(unsigned i:missing)if(assignment[i]<0){assignment[i]=*available.begin();available.erase(available.begin());}
 for(unsigned i:missing){
  unsigned j=assignment[i];auto target=miiRecord(p.result,j);
  if(!emptyMiiRecord(target))die("Internal slot collision; merge blocked");
  memcpy(target,miiRecord(source,i),MII_BYTES);
  p.added++;if(i!=j)p.moved++;
  p.details+="Imported | Source slot "+std::to_string(i+1)+" -> destination "+std::to_string(j+1)+"\n";
 }
 if(p.added){
  u16 crc=crc16(0,p.result.data(),DB_CRC);p.result[DB_CRC]=crc>>8;p.result[DB_CRC+1]=crc&255;
 }
 p.finalCount=countMiis(p.result);
 // Only empty slots may change, regardless of future changes to the planner.
 for(unsigned i=0;i<MII_SLOTS;i++)if(!emptyMiiRecord(miiRecord(original,i))&&memcmp(miiRecord(original,i),miiRecord(p.result,i),MII_BYTES))die("Occupied Mii slot changed; merge blocked");
 if(!std::equal(original.begin(),original.begin()+MII_START,p.result.begin())||
    !std::equal(original.begin()+MII_END,original.begin()+DB_CRC,p.result.begin()+MII_END)||
    !std::equal(original.begin()+DB_CORE,original.end(),p.result.begin()+DB_CORE))
  die("Non-slot Mii database data changed; merge blocked");
 if(p.finalCount!=p.installed+p.added||p.incoming!=p.added+p.identical+p.conflicts||
    !dbProblem(p.result).empty()||indexMiis(p.result,"Merged").slots.size()!=p.finalCount)
  die("Merged database verification failed");
 return p;
}
static string miiPlanSummary(const MiiRestorePlan& p){
 if(p.mode==MiiMode::Replace)return "Replace: "+std::to_string(p.installed)+" installed -> "+std::to_string(p.incoming)+" source Miis (destination-only removed)";
 return string(p.selective?"Selected Miis ("+std::to_string(p.incoming)+"): ":"")+"Merge: keep "+std::to_string(p.installed)+", add "+std::to_string(p.added)+", total "+std::to_string(p.finalCount)+
  "\nAlready present: "+std::to_string(p.identical)+"; ID conflicts kept: "+std::to_string(p.conflicts)+
  "\nNew Miis changing slots: "+std::to_string(p.moved);
}
