#pragma once
#include <string>
#include <cstring>
#include <cstddef>
#include <cstdint>
#include <algorithm>
#include <map>

namespace sbwnames {
// Wii save banners begin with WIBN, followed by a 32-unit UTF-16BE title
// at offset 0x20. Only the title (not the subtitle or image) is displayed.
// Reference: https://wiibrew.org/wiki/Savegame_Files (banner-relative offsets).
inline std::string fold(std::string s) {
 for(char& c:s)if(c>='A'&&c<='Z')c=char(c-'A'+'a');
 return s;
}
inline std::string bannerName(const unsigned char* p,size_t size) {
 if(size<0x60||std::memcmp(p,"WIBN",4))return {};
 std::string s;
 // The stock Wii text console uses an ASCII font. Keep printable ASCII,
 // fold common Latin accents, and reject unsupported script rather than
 // presenting a misleading string of replacement glyphs.
 for(size_t i=0x20;i<0x60;i+=2){
  unsigned c=(unsigned(p[i])<<8)|p[i+1];
  if(!c)break;
  if(c==9||c==10||c==13||c==0xa0)c=' ';
  if(c>=0xff01&&c<=0xff5e)c-=0xfee0;
  if(c==0x2018||c==0x2019)c='\'';
  if(c==0x2013||c==0x2014)c='-';
  if(c==0x2122||c==0xae||c==0xa9)continue;
  if(c>=0xc0&&c<=0xc5)c='A';else if(c>=0xe0&&c<=0xe5)c='a';
  else if(c==0xc7)c='C';else if(c==0xe7)c='c';
  else if(c>=0xc8&&c<=0xcb)c='E';else if(c>=0xe8&&c<=0xeb)c='e';
  else if(c>=0xcc&&c<=0xcf)c='I';else if(c>=0xec&&c<=0xef)c='i';
  else if(c==0xd1)c='N';else if(c==0xf1)c='n';
  else if(c>=0xd2&&c<=0xd6)c='O';else if(c>=0xf2&&c<=0xf6)c='o';
  else if(c>=0xd9&&c<=0xdc)c='U';else if(c>=0xf9&&c<=0xfc)c='u';
  else if(c==0xdd)c='Y';else if(c==0xfd||c==0xff)c='y';
  if(c<32||c>126)return {};
  if(c==' '&&(s.empty()||s.back()==' '))continue;
  s+=char(c);
 }
 if(!s.empty()&&s.back()==' ')s.pop_back();
 auto lower=fold(s);
 if(s.empty()||lower=="save data"||lower=="saved data"||lower=="game save"||lower=="savegame"||
    lower=="game data"||lower=="save file"||lower=="data"||lower=="save"||lower=="wii save data")return {};
 if(s.find_first_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789")==std::string::npos)return {};
 return s;
}
inline std::string gameCode(const std::string& t) {
 if(t.size()!=16)return {};
 std::string code;
 for(size_t i=8;i<16;i+=2){
  auto digit=[](char c)->int{if(c>='0'&&c<='9')return c-'0';if(c>='a'&&c<='f')return c-'a'+10;return -1;};
  int hi=digit(t[i]),lo=digit(t[i+1]);if(hi<0||lo<0)return {};
  unsigned c=unsigned((hi<<4)|lo);
  if(!((c>='A'&&c<='Z')||(c>='0'&&c<='9')))return {};
  code+=char(c);
 }
 return code;
}
// Optional GameTDB-style title list supplied by the user, e.g.
// RMCE01 = Mario Kart Wii. Only bounded printable names are accepted.
inline std::map<std::string,std::string> extraTitles;
inline bool addTitleLine(std::string line){
 auto eq=line.find('=');if(eq==std::string::npos)return false;
 auto strip=[](std::string v){auto a=v.find_first_not_of(" \t\r\n");if(a==std::string::npos)return std::string{};return v.substr(a,v.find_last_not_of(" \t\r\n")-a+1);};
 auto id=strip(line.substr(0,eq)),name=strip(line.substr(eq+1));
 if((id.size()!=4&&id.size()!=6)||id.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789")!=std::string::npos||name.empty()||name.size()>80)return false;
 for(unsigned char c:name)if(c<32||c>126)return false;
 if(extraTitles.size()>=5000)return false;
 extraTitles.emplace(id.substr(0,4),name);return true;
}
// Curated offline fallback for common disc titles. Three-character disc
// families are shared across regional editions; never use for WiiWare/VC.
inline std::string databaseName(const std::string& t) {
 if(t.size()!=16||t.substr(0,8)!="00010000")return {};
 auto code=gameCode(t);
 if(code.size()!=4)return {};
 auto custom=extraTitles.find(code);if(custom!=extraTitles.end())return custom->second;
 if(std::string("EPJKDFISU").find(code[3])==std::string::npos)return {};
 struct Row{const char* id;const char* name;};
 static constexpr Row games[]={
  {"RSP","Wii Sports"},{"RZT","Wii Sports Resort"},{"RHA","Wii Play"},{"RZP","Link's Crossbow Training"},
  {"RMC","Mario Kart Wii"},{"SMN","New Super Mario Bros. Wii"},{"SSQ","Mario Party 9"},
  {"SJO","Just Dance 2014"},{"RM8","Mario Party 8"},{"RMG","Super Mario Galaxy"},{"SB4","Super Mario Galaxy 2"},
  {"RSB","Super Smash Bros. Brawl"},{"RZD","The Legend of Zelda: Twilight Princess"},
  {"SOU","The Legend of Zelda: Skyward Sword"},{"R64","Wii Music"},{"RFN","Wii Fit"},
  {"SF8","Donkey Kong Country Returns"},{"RK5","Kirby's Epic Yarn"},{"SUK","Kirby's Return to Dream Land"},
  {"R3M","Metroid Prime Trilogy"},{"RM3","Metroid Prime 3: Corruption"},
  {"SLS","The Last Story"},{"R7P","Punch-Out!!"},{"SDN","Just Dance"},{"SD2","Just Dance 2"},
  {"SJD","Just Dance 3"},{"SJX","Just Dance 4"},{"SJ6","Just Dance Disney Party"},
  {"SDZ","Just Dance Kids"},{"SJZ","Just Dance Kids 2"},{"S72","Kirby's Dream Collection"}
 };
 // Keep the database conservative: prefer a readable actual save banner.
 for(auto& row:games)if(code.compare(0,3,row.id)==0)return row.name;
 return {};
}
inline std::string displayName(const std::string& t,const std::string& banner={}) {
 if(!banner.empty())return banner;
 auto fallback=databaseName(t);return fallback.empty()?"Unknown game":fallback;
}
inline std::string menuLabel(const std::string& t,const std::string& banner={}) {
 auto code=gameCode(t);
 return displayName(t,banner)+"  ["+(code.empty()?t:code)+"]";
}
inline std::string fullLabel(const std::string& t,const std::string& banner={}) {
 auto code=gameCode(t);
 return displayName(t,banner)+" ["+(code.empty()?t:code+" / "+t)+"]";
}
}
