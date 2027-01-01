#pragma once
// GX paths are read-only hints. Keep lookups on the selected FAT volume.
static string trimGX(const string& s){
 auto a=s.find_first_not_of(" \t\r\n");
 return a==string::npos?"":s.substr(a,s.find_last_not_of(" \t\r\n")-a+1);
}
static vector<string> gxPaths(const string& device,const string& config){
 string flat,box;
 if(config.size()>65536||config.find('\0')!=string::npos)return {};
 for(size_t pos=0;pos<config.size();){
  auto end=config.find('\n',pos);
  auto line=config.substr(pos,end-pos);pos=end==string::npos?config.size():end+1;
  auto eq=line.find('=');if(eq==string::npos)continue;
  auto key=trimGX(line.substr(0,eq)),path=trimGX(line.substr(eq+1));
  for(auto& c:key)if(c>='A'&&c<='Z')c+=32;
  if(key!="covers2d_path"&&key!="covers_path")continue;
  auto colon=path.find(':');
  if(colon!=string::npos){
   auto drive=path.substr(0,colon+1);
   for(auto& c:drive)if(c>='A'&&c<='Z')c+=32;
   if(drive=="usb1:")drive="usb:";
   if(drive!=device)continue;
   path.erase(0,colon+1);
  }
  while(!path.empty()&&path.back()=='/')path.pop_back();
  if(path.empty()||path[0]!='/'||path.size()>220||path.find_first_of(":\\")!=string::npos||
     path.find("//")!=string::npos||path.find("/.")!=string::npos||
     std::any_of(path.begin(),path.end(),[](unsigned char c){return c<32;}))continue;
  (key=="covers2d_path"?flat:box)=device+path;
 }
 vector<string> out;if(!flat.empty())out.push_back(flat);
 if(!box.empty()&&box!=flat)out.push_back(box);
 return out;
}
static vector<string> coverDirectories(){
 string device=root.substr(0,root.find(':')+1);
 vector<string> out{join(root,"covers")};
 auto add=[&](const string& path){if(std::find(out.begin(),out.end(),path)==out.end())out.push_back(path);};
 for(auto rel:{"/apps/usbloader_gx/GXGlobal.cfg","/config/GXGlobal.cfg","/apps/usbloader_gx/config/GXGlobal.cfg"}){
  FILE* f=fopen((device+rel).c_str(),"rb");if(!f)continue;
  string buf(65537,'\0');size_t n=fread(&buf[0],1,buf.size(),f);
  bool ok=!ferror(f);fclose(f);if(!ok)continue;
  buf.resize(n);for(auto& path:gxPaths(device,buf))add(path);
 }
 for(auto rel:{"/images","/images/2D","/images/3D","/covers","/config/images","/config/images/2D",
               "/apps/usbloader_gx/images","/apps/usbloader_gx/images/2D","/apps/usbloader_gx/covers"})add(device+rel);
 return out;
}
// A later partial backup can omit the game. A reused slot can have a lower number.
struct BackupIndex{
 vector<string> dirs;
 bool readable=true;
 BackupIndex(){
  string path=join(root,"backups");DIR* d=opendir(path.c_str());
  if(!d){readable=errno==ENOENT;return;}
  for(;;){
   errno=0;auto entry=readdir(d);if(!entry){if(errno)readable=false;break;}
   string name=entry->d_name;
   if(!slotNumber(name,"backups").empty())dirs.push_back(join(path,name));
  }
  closedir(d);
 }
 string latest(const string& id)const{
  if(!readable)die("Cannot read backup folders");
  string best,bestNumber;time_t newest=0;
  for(auto& dir:dirs){
   auto file=join(dir,id+".sbw");struct stat st{};
   if(stat(file.c_str(),&st)){if(errno==ENOENT)continue;die("Cannot check backup");}
   string number=dir.substr(dir.size()-4);
   if(best.empty()||st.st_mtime>newest||(st.st_mtime==newest&&number>bestNumber)){
    best=file;newest=st.st_mtime;bestNumber=number;
   }
  }
  return best;
 }
};
static string backupState(const BackupIndex& index,const string& id){
 auto file=index.latest(id);if(file.empty())return "No backup";
 if(readArchive(file)!=id)return "Check";
 return nandMatchesArchive(id,file)?"Saved":"Changed";
}
