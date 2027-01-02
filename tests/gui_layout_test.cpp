#include "../source/gui_layout.h"
#include <cassert>
#include <set>
#include <fstream>
#include <iostream>
using namespace sbwgui;

static void dump(const std::string& path,const std::vector<uint32_t>& fb,int w,int h,int stride){
 std::ofstream out(path,std::ios::binary);out<<"P6\n"<<w<<" "<<h<<"\n255\n";
 for(int y=0;y<h;y++)for(int x=0;x<w;x++){
  uint32_t v=fb[y*stride+x/2];int yy=(x&1)?((v>>8)&255):((v>>24)&255);
  int u=int((v>>16)&255)-128,vr=int(v&255)-128,c=yy-16;
  unsigned char rgb[3]={(unsigned char)std::clamp((298*c+409*vr+128)>>8,0,255),(unsigned char)std::clamp((298*c-100*u-208*vr+128)>>8,0,255),(unsigned char)std::clamp((298*c+516*u+128)>>8,0,255)};
  out.write((char*)rgb,3);
 }
}
int main(int argc,char** argv){
 assert(hit(true,9,0,480,36)==8);
 assert(moveSelection(0,9,true,0,-1)==8&&moveSelection(8,9,true,0,1)==1);
 assert(moveSelection(6,9,true,0,1)==6);
 struct Item{unsigned id;};
 vector<Item> records;for(unsigned i=0;i<39;i++)records.push_back({i*2});
 std::set<unsigned> picks{0,20};
 togglePage(records,0,picks);assert(picks.size()==9&&picks.count(20));
 togglePage(records,32,picks);assert(picks.size()==16&&picks.count(76));
 togglePage(records,0,picks);assert(picks.size()==8&&picks.count(76)&&!picks.count(0));
 togglePage(records,32,picks);assert(picks.size()==1&&picks.count(20));
 assert(tile(0).contains(32,108)&&!tile(0).contains(314,108));
 for(int i=0;i<8;i++){auto r=tile(i);assert(hit(true,8,0,r.x+5,r.y+5)==i);}
 assert(hit(true,7,0,630,400)==-1);
 for(int i=0;i<15;i++){auto r=row(i%LIST_ROWS);assert(hit(false,15,i/LIST_ROWS,r.x+5,r.y+5)==i);}
 assert(hit(false,15,2,row(1).x,row(1).y)==-1);
 assert(moveSelection(0,7,true,1,0)==1);
 assert(moveSelection(1,7,true,1,0)==1);
 assert(moveSelection(4,7,true,0,1)==6);
 assert(moveSelection(5,7,true,0,1)==5);
 assert(moveSelection(5,8,true,0,1)==7);
 assert(moveSelection(0,15,false,0,-1)==14);
 assert(moveSelection(0,15,false,1,0)==7);
 assert(COVER_PER_PAGE==8&&pages(17,COVER_PER_PAGE)==3);
 for(int i=0;i<8;i++){
  auto r=coverTile(i);assert(coverHit(17,0,r.x+4,r.y+4)==i&&coverHit(17,1,r.x+4,r.y+4)==i+8);
  assert(r.x>=32&&r.y>=90&&r.x+r.w<=608&&r.y+r.h<=coverPrev.y);
 }
 assert(coverHit(17,2,coverTile(0).x+4,coverTile(0).y+4)==16);
 assert(coverHit(17,2,coverTile(1).x+4,coverTile(1).y+4)==-1);
 assert(coverHit(8,0,coverTile(0).x+coverTile(0).w+2,coverTile(0).y+3)==-1);
 assert(coverPageSelection(2,10,1)==9&&coverPageSelection(9,10,1)==9);
 assert(coverPageSelection(6,17,1)==14&&coverPageSelection(14,17,1)==16);
 assert(coverPageSelection(16,17,-1)==8&&coverPageSelection(0,17,-1)==0);
 auto focus=moveCoverFocus({1,-1},17,0,1,true,true);assert(focus.selected==5&&focus.control==-1);
 focus=moveCoverFocus(focus,17,0,1,true,true);assert(focus.control==TogglePage); // second column reaches Select page
 focus=moveCoverFocus(focus,17,1,0,true,true);assert(focus.control==ContinueSelection); // Continue
 focus=moveCoverFocus(focus,17,0,-1,true,true);assert(focus.selected==5&&focus.control==-1);
 focus=moveCoverFocus({6,-1},8,0,1,true,false);assert(focus.control==TogglePage); // no selection, Continue disabled
 focus=moveCoverFocus({9,-1},10,0,1,false,false);assert(focus.control==1); // partial page, List reachable
 focus=moveCoverFocus({3,-1},8,1,0,false,false);assert(focus.selected==3); // no row wrap
 assert(coverControlHit(8,0,coverPrev.x+2,coverPrev.y+2,true,true)==-1);
 auto all=selectionControls[TogglePage],done=selectionControls[ContinueSelection];
 assert(coverControlHit(8,0,done.x+2,done.y+2,true,false)==-1);
 assert(coverControlHit(39,4,all.x+2,all.y+2,true,false)==TogglePage);
 assert(coverControlHit(39,4,done.x+2,done.y+2,true,true)==ContinueSelection);
 assert(!coverControlEnabled(TogglePage,0,8,false,false));
 assert(width("Select page",2)<=all.w-12&&width("Clear page",2)<=all.w-12);
 assert(moveCoverFocus({0,-1},1,0,1,true,false).control==ListView);
 assert(moveCoverFocus({0,ListView},1,1,0,true,false).control==TogglePage);
 assert(moveCoverFocus({0,TogglePage},1,1,0,true,false).control==TogglePage);
 assert(coverControlHit(9,0,coverNext.x+2,coverNext.y+2,false,false)==NextPage);
 assert(pages(0)==1&&pages(15)==3&&percent(16,25)==64&&percent(100,25)==100&&percent(1,0)==0);
 auto counts=parseCounts("BACKUP COMPLETE\nGame archives results:\n  Successful: 12  |  Failed: 3\n  Skipped: 4  |  Not attempted: 5\nMii database results:\n  Successful: 1  |  Failed: 0\n  Skipped: 0  |  Not attempted: 0\n");
 assert(counts.size()==2&&counts[0].title=="Game archives"&&counts[0].success==12&&counts[0].failed==3&&counts[0].skipped==4&&counts[0].notRun==5&&counts[1].success==1);
 assert(parseCounts("Fake results:\nSuccessful: -1\nFailed: a\n").empty());
 for(auto& line:wrap("A deliberately long verification warning with many words and paths. "+std::string(200,'Z')))assert(width(line,2)<=544);
 const std::vector<string> items={"Back Up All Miis & Game Saves","Restore All Miis & Game Saves","Game Save Manager","Mii Manager","Manage Backups","Verify Backups","Tools & Diagnostics","Exit"};
 for(int h:{480,576,240}){
  int w=640,stride=w/2;constexpr uint32_t guard=0xabcdef01;std::vector<uint32_t> fb(stride*h+32,guard);
  Surface sf{fb.data()+16,w,h,stride};
  drawMenu(sf,"Main menu",items,"v0.4.4 Beta | usb: Ready | Restore enabled",1,true,345,158,"24.8 GiB free / 32.0 GiB",22);
  assert(fb.front()==guard&&fb[15]==guard&&fb[fb.size()-16]==guard);
  sf.rect({-100,-100,120,120},white);sf.rect({630,470,100,100},red);
  assert(fb[15]==guard&&fb[fb.size()-16]==guard);
  if(h==480&&argc>1){
   // PPM render from the exact Wii framebuffer renderer. Host inspection only.
   std::vector<uint32_t> plain(fb.begin()+16,fb.end()-16);
   drawMenu(sf,"Main menu",items,"v0.4.4 Beta | usb: Ready | Restore enabled",0,true,-1,-1,"24.8 GiB free / 32.0 GiB",22);
   plain.assign(fb.begin()+16,fb.end()-16);dump(string(argv[1])+"/dashboard.ppm",plain,w,h,stride);
   drawMenu(sf,"Browse backup games",{"Snapshot details","Animal Crossing: City Folk [RUUE]","Mario Kart Wii [RMCE]","New Super Mario Bros. Wii [SMNE]","Super Mario Galaxy 2 [SB4E]","Wii Sports [RSPE]","Wii Sports Resort [RZTE]","Zelda [RZDE]"},"8 game archives | Miis: 25",2,false,300,206);
   plain.assign(fb.begin()+16,fb.end()-16);dump(string(argv[1])+"/browser.ppm",plain,w,h,stride);
   vector<CoverCard> cards={{"Mario Kart Wii","RMCE",true,0,0,{}},{"Wii Sports","RSPE",false,0,0,{}},{"Wii Sports Resort","RZTE",true,0,0,{}},{"Animal Crossing: City Folk","RUUE",false,0,0,{}},{"New Super Mario Bros. Wii","SMNE",false,0,0,{}},{"Super Mario Galaxy 2","SB4E",false,0,0,{}},{"Wii Play","RHAE",false,0,0,{}},{"The Legend of Zelda: Twilight Princess","RZDE",false,0,0,{}}};
   // Synthetic color blocks to exercise real image rendering without copyrighted artwork.
   cards[0].w=108;cards[0].h=152;cards[0].rgb.assign(108*152,0x286ed2);
   drawCoverGrid(sf,"Select games to restore",cards,0,17,0,true,2,80,160);
   plain.assign(fb.begin()+16,fb.end()-16);dump(string(argv[1])+"/covers.ppm",plain,w,h,stride);
   drawProgress(sf,"Back Up All Miis & Game Saves","Backing up","Mario Kart Wii [RMCE]",16,25,16,0,0);
   plain.assign(fb.begin()+16,fb.end()-16);dump(string(argv[1])+"/progress.ppm",plain,w,h,stride);
   drawResults(sf,"Restore results",counts[0],0,2,true,true,true,"Review skipped or failed items in details.");
   plain.assign(fb.begin()+16,fb.end()-16);dump(string(argv[1])+"/results.ppm",plain,w,h,stride);
   auto warning=wrap("Restore all eligible saves and add validated missing disc listings? Existing saves may be replaced; unsupported titles are skipped.\n\nExisting data will be backed up first.\nKeep power on; do not remove SD/USB.\nBootMii NAND backup strongly recommended.");
   drawPage(sf,"Confirm NAND restore","WARNING: Wii NAND will be modified",warning,0,DETAIL_ROWS,"PLUS (GC R): Confirm   B: Cancel",amber);
   plain.assign(fb.begin()+16,fb.end()-16);dump(string(argv[1])+"/confirm.ppm",plain,w,h,stride);
  }
 }
 std::cout<<"PASS graphical layout, pointer hit-testing, grid/list navigation, count parsing, text wrapping, progress arithmetic and framebuffer guards.\n";
}
