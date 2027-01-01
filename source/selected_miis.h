#pragma once
// SBM1 | count | repeated (zero-based slot, 74 original bytes) | CRC32 BE.
// A selection is never a database on disk. Only merge may consume it.
static constexpr const char* MII_SELECTION="selected.sbm";
static vector<u8> packMiis(const vector<u8>& db,const std::set<unsigned>& slots){
 auto problem=dbProblem(db);if(!problem.empty())die(problem);
 if(slots.empty()||slots.size()>MII_SLOTS)die("Select at least one Mii");
 vector<u8> bytes{'S','B','M','1',u8(slots.size())};
 std::set<string> ids;
 for(unsigned slot:slots){
  if(slot>=MII_SLOTS)die("Invalid Mii slot");
  auto r=miiRecord(db,slot);
  if(nameOf(r).empty()||std::all_of(r+24,r+28,[](u8 v){return v==0;})||
     !ids.insert(miiCollisionKey(r)).second)die("Missing or conflicting selected Mii identity");
  bytes.push_back(u8(slot));bytes.insert(bytes.end(),r,r+MII_BYTES);
 }
 auto sum=~crc32(~0u,bytes.data(),bytes.size());
 for(int shift=24;shift>=0;shift-=8)bytes.push_back(u8(sum>>shift));
 return bytes;
}
static vector<u8> unpackMiis(const vector<u8>& bytes,size_t size=DB_SIZE){
 if((size!=DB_SIZE&&size!=DB_CORE)||bytes.size()<9||memcmp(bytes.data(),"SBM1",4)||
    !bytes[4]||bytes[4]>MII_SLOTS||bytes.size()!=9+bytes[4]*(1+MII_BYTES))die("Invalid selected Mii backup");
 // Temporary sparse source for the existing preview and merge planner only.
 vector<u8> db(size);memcpy(db.data(),"RNOD",4);memcpy(db.data()+7424,"RNHD",4);
 std::set<unsigned> slots;
 for(size_t pos=5;pos<bytes.size()-4;pos+=1+MII_BYTES){
  unsigned slot=bytes[pos];
  if(slot>=MII_SLOTS||!slots.insert(slot).second)die("Invalid or repeated Mii slot");
  memcpy(miiRecord(db,slot),bytes.data()+pos+1,MII_BYTES);
 }
 auto crc=crc16(0,db.data(),DB_CRC);db[DB_CRC]=crc>>8;db[DB_CRC+1]=u8(crc);
 // Canonical re-encoding checks order, identities and the entire file CRC.
 if(packMiis(db,slots)!=bytes)die("Selected Mii checksum or order mismatch");
 return db;
}
static vector<u8> readSelection(const string& path,size_t size=DB_SIZE){
 struct stat st{};
 if(stat(path.c_str(),&st)||!S_ISREG(st.st_mode)||st.st_size<9||st.st_size>7509)die("Invalid selected Mii file");
 return unpackMiis(readDBRaw(path),size);
}
static bool hasSelection(const string& folder){return exists(join(folder,MII_SELECTION));}
static string miiInput(const string& folder){
 auto db=join(folder,"RFL_DB.dat");
 if(!hasSelection(folder))return db;
 if(exists(db))die("Mixed Mii backup types. Use separate folders.");
 return join(folder,MII_SELECTION);
}
static vector<u8> browseMiis(const string& folder){
 auto file=miiInput(folder);
 return file==join(folder,MII_SELECTION)?readSelection(file):readDBRaw(file);
}
static void writeSelection(const string& file,const vector<u8>& bytes){
 string tmp=file+".part";
 if(exists(file)||exists(tmp))die("Mii selection file already exists");
 {FatFile f(tmp,"wb");f.write(bytes.data(),bytes.size());f.close();}
 if(readDBRaw(tmp)!=bytes)die("Selected Mii readback failed");
 readSelection(tmp);
 if(externalIoFault||quit||exists(file)||rename(tmp.c_str(),file.c_str()))die("Cannot finalize Mii selection");
 if(readDBRaw(file)!=bytes)die("Final selected Mii readback failed");
}
