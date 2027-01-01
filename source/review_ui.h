#pragma once
static void applyPreferences(Preferences p){
 prefs=p;gui.rumbleEnabled=p.rumble;
 sbwgui::blue=p.contrast?0xffda70:0x60b9ff;
 sbwgui::muted=p.contrast?0xffffff:0xb4c7dc;
 sbwgui::bg=p.contrast?0x04090f:0x101b2e;
}
static void settingsMenu(const string& device){
 int pos=0;
 while(!quit){
  pos=menu("Settings",{
   string("Game artwork  [")+(prefs.icons?"Save icons]":"Covers]"),
   string("Default view  [")+(prefs.lists?"List]":"Grid]"),
   string("Theme  [")+(prefs.contrast?"High contrast]":"Midnight]"),
   string("Remote vibration  [")+(prefs.rumble?"On]":"Off]"),
   "Reset preferences","Back"},"A: Change and save to "+device+"   B: Back",pos);
  if(pos<0||pos==5)return;
  auto p=prefs;
  if(pos==0)p.icons=!p.icons;
  if(pos==1)p.lists=!p.lists;
  if(pos==2)p.contrast=!p.contrast;
  if(pos==3)p.rumble=!p.rumble;
  if(pos==4)p={};
  prepareOutput(device);saveText(join(root,"sbw-ui.cfg"),p.encode());applyPreferences(p);
 }
}
static void renameBackup(const string& device,const string& src,string label){
 int choice=menu("Name this backup",{"BEFORE RESTORE","WII SPORTS","FAMILY","MIGRATION","Custom name","Back"},"Only the label changes. Files stay in place.");
 if(choice<0||choice==5)return;
 if(choice<4){const char* names[]={"BEFORE RESTORE","WII SPORTS","FAMILY","MIGRATION"};label=names[choice];}
 else{
  label.resize(18,' ');int cursor=0;
  while(!quit){
   header("Custom name");
   if(gui.active())gui.frame([&](sbwgui::Surface& sf){
    using namespace sbwgui;
    base(sf,"Name this backup","Up/down: Letter    Left/right: Move");
    for(int i=0;i<18;i++){
     Rect r{34+32*i,190,28,54};sf.rect(r,panel);
     if(i==cursor)sf.frame(r,blue,3);
     text(sf,r.x+6,r.y+16,label.substr(i,1),fg,2,22);
    }
    footer(sf,"A: Save    B: Cancel    -: Clear letter");
   });else printf("%s\n%*s^\nUp/down: letter Left/right: move A: save B: cancel\n",label.c_str(),cursor,"");
   auto k=key(true);
   if(k==HOME){quit=true;return;}if(k==B)return;
   if(k==A)break;
   if(k==LEFT||k==RIGHT)cursor=(cursor+(k==LEFT?17:1))%18;
   if(k==MINUS)label[cursor]=' ';
   if(k==UP||k==DOWN)label[cursor]=alphabet[(alphabet.find(label[cursor])+(k==UP?1:alphabet.size()-1))%alphabet.size()];
  }
  label.erase(label.find_last_not_of(' ')+1);
  if(quit||label.empty())return;
 }
 prepareOutput(device);saveText(join(src,"sbw-name.txt"),label);
}
static bool reviewChanges(const vector<Difference>& rows,const Budget& budget){
 string space=budget.check();
 if(!gui.active()){
  vector<string> lines;
  for(auto& row:rows)lines.push_back(row.title+" | "+row.installed+" -> "+row.backup+" | "+row.status);
  return menu("Compare saves",lines,"Installed -> Backup. A: review, B: cancel")>=0;
 }
 int page=0,total=sbwgui::pages(rows.size(),3);
 gui.useButtons();
 while(!quit){
  gui.frame([&](sbwgui::Surface& sf){
   using namespace sbwgui;
   base(sf,"Compare before restore",space.substr(0,space.find('\n')));
   text(sf,34,98,space.substr(space.find('\n')+1),muted,2);
   text(sf,46,128,"Installed",blue);text(sf,338,128,"Backup",green);
   for(int j=0;j<3&&page*3+j<int(rows.size());j++){
    auto& d=rows[page*3+j];int y=154+84*j;
    sf.rect({32,y,576,78},panel);sf.rect({318,y+31,2,39},panel2);
    text(sf,44,y+7,d.title,fg,2,550);
    text(sf,44,y+31,d.installed,muted,2,268);text(sf,336,y+31,d.backup,muted,2,258);
    text(sf,44,y+54,d.status,d.status=="Unchanged"||d.status.find("Identical")==0?green:amber,2,546);
   }
   text(sf,34,413,"Page "+std::to_string(page+1)+"/"+std::to_string(total),muted);
   footer(sf,"Left/right: Page    A: Review    B: Cancel");
  });
  auto k=key(true);
  if(k==B)return false;
  if(k==HOME){quit=true;return false;}
  if(k==A&&page==total-1)return true;
  if(k==A||k==RIGHT||k==PLUS||k==DOWN)page=std::min(total-1,page+1);
  if(k==LEFT||k==MINUS||k==UP)page=std::max(0,page-1);
 }
 return false;
}
static void miiProfile(const vector<u8>& db,unsigned slot,const string& status){
 auto r=miiRecord(db,slot);auto pixels=sbwpreview::portrait(r,MII_BYTES);
 char id[20];snprintf(id,sizeof id,"%s/%s",headerHex(db,MII_START+slot*MII_BYTES+24).c_str(),headerHex(db,MII_START+slot*MII_BYTES+28).c_str());
 gui.frame([&](sbwgui::Surface& sf){
  using namespace sbwgui;
  base(sf,"Mii profile","Identity check | Original database slot");
  sf.rect({32,121,576,256},panel);
  for(int y=0;y<88;y++)for(int x=0;x<88;x++)sf.rect({57+x*2,155+y*2,2,2},pixels[y*88+x]);
  text(sf,264,150,nameOf(r),fg,3,330);
  genderIcon(sf,264,195,sbwpreview::female(r)?Badge::Female:Badge::Male);
  text(sf,298,199,"Slot "+std::to_string(slot+1),muted);
  text(sf,264,247,status,status=="Same Mii"||status=="Unique ID"?green:amber);
  text(sf,264,299,"Create ID",muted);text(sf,264,328,id,fg);
  footer(sf,"A / B: Back to Miis");
 });
 while(!quit){auto k=key();if(k==A||k==B)return;if(k==HOME)quit=true;}
}
