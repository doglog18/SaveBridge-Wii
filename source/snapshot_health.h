#pragma once
// SBH1 binds the expected payload names and sizes. Each archive still needs
// its own full integrity check. Never treat a matching inventory as verified.
static constexpr const char* INVENTORY="backup.sbh";
static bool corePayload(const string& n){
 return n=="RFL_DB.dat"||n=="RFL_DB.dat.validation.txt"||n==MII_SELECTION||endsWith(n,".sbw");
}
static void checkInventory(const string& dir,const vector<SnapshotFile>& files,bool finishing=false){
 std::map<string,uint64_t> actual;
 bool pending=false,manifest=false;
 for(const auto& f:files){
  if(f.name==PENDING)pending=true;
  if(f.name==INVENTORY)manifest=true;
  if(corePayload(f.name))actual.emplace(f.name,f.size);
 }
 if(pending&&!finishing)die("Incomplete backup: final verification did not finish");
 if(!manifest)return;
 Archive a(join(dir,INVENTORY),"rb");
 char magic[4];a.get(magic,4);u32 count=a.word();
 if(memcmp(magic,"SBH1",4)||!count||count>32768)die("Invalid backup inventory");
 for(u32 i=0;i<count;i++){
  unsigned len=a.byte();if(!len||len>48)die("Invalid inventory entry");
  string name(len,' ');a.get(&name[0],len);
  auto it=actual.find(name);
  if(it==actual.end())die("Missing or duplicate backup file in inventory");
  if(it->second!=a.word())die("Backup file size changed: "+name);
  actual.erase(it);
 }
 a.finishRead();
 if(!actual.empty())
  die("Unexpected backup payload: "+actual.begin()->first);
}
static void finishInventory(const string& dir){
 auto files=snapshotFiles(dir);
 if(!exists(join(dir,PENDING))||exists(join(dir,INVENTORY)))die("Invalid backup completion state");
 Archive a(join(dir,INVENTORY),"wb");a.put("SBH1",4);
 a.word(std::count_if(files.begin(),files.end(),[](const SnapshotFile& f){return corePayload(f.name);}));
 for(const auto& f:files)if(corePayload(f.name)){
  if(f.name.size()>48||f.size>UINT32_MAX)die("Invalid backup payload size");
  a.byte(f.name.size());a.put(f.name.data(),f.name.size());a.word(f.size);
 }
 a.finishWrite();
 if(!exists(join(dir,INVENTORY)))die("Inventory missing after write");
 checkInventory(dir,snapshotFiles(dir),true);
 if(externalIoFault||quit||std::remove(join(dir,PENDING).c_str()))die("Cannot finalize backup inventory");
}
static void requireHealthySnapshot(const string& dir){
 auto check=verifySnapshot(dir);
 if(!check.complete||check.integrityFailed||externalIoFault||quit)
  die("Backup verification failed or interrupted. Use Verify Backups for details. No restore started.");
}
