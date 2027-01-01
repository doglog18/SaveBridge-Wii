#pragma once
static void applyPreferences(Preferences p){
 prefs=p;gui.rumbleEnabled=p.rumble;gui.animations=p.animations;
 sbwgui::wide=p.aspect==2||(p.aspect==0&&CONF_GetAspectRatio()==CONF_ASPECT_16_9);
}
static void settingsMenu(const string& device){
 int pos=0;
 while(!quit){
  pos=menu("Settings",{
   string("Game artwork  [")+(prefs.icons?"Save icons]":"Covers]"),
   string("Default view  [")+(prefs.lists?"List]":"Grid]"),
   string("Remote vibration  [")+(prefs.rumble?"On]":"Off]"),
   string("Animations  [")+(prefs.animations?"On]":"Off]"),
   string("Screen format  [")+(prefs.aspect==2?"16:9]":prefs.aspect==1?"4:3]":"System]"),
   "Reset preferences","Back"},"A: Change and save to "+device+"   B: Back",pos);
  if(pos<0||pos==6)return;
  auto p=prefs;
  if(pos==0)p.icons=!p.icons;
  if(pos==1)p.lists=!p.lists;
  if(pos==2)p.rumble=!p.rumble;
  if(pos==3)p.animations=!p.animations;
  if(pos==4)p.aspect=(p.aspect+1)%3;
  if(pos==5)p={};
  prepareOutput(device);saveText(join(root,"sbw-ui.cfg"),p.encode());applyPreferences(p);
 }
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
