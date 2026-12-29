#define HOST_TEST
#include "../source/main.cpp"
#include <cassert>
#include <fstream>
#include <iterator>

static vector<unsigned char> makeBanner(const std::u16string& title){
 vector<unsigned char> b(0xa0);memcpy(b.data(),"WIBN",4);
 for(size_t i=0;i<std::min<size_t>(title.size(),32);i++){b[0x20+i*2]=title[i]>>8;b[0x21+i*2]=title[i]&255;}
 return b;
}
static void archiveFile(Archive& a,const string& rel,const vector<unsigned char>& b){
 a.byte(2);a.byte(rel.size());a.put(rel.data(),rel.size());
 a.byte(0);a.byte(3);a.byte(1);a.byte(0);a.word(b.size());a.put(b.data(),b.size());
}
static void writeArchive(const string& path,const string& id,const vector<unsigned char>& b){
 Archive a(path,"wb");a.put("SBW1",4);a.put(id.data(),16);
 archiveFile(a,"other.dat",vector<unsigned char>(65536,0x42));
 archiveFile(a,"banner.bin",b);a.byte(0);a.finishWrite();
}
int main(){
 const string custom="000100005a5a5a45",pal="0001000052535050",usa="0001000052535045",channel="0001000152535045",other="000100005a5a5945";
 auto banner=makeBanner(u"Zelda\u2122: Caf\u00e9");
 assert(sbwnames::bannerName(banner.data(),banner.size())=="Zelda: Cafe");
 auto generic=makeBanner(u"  Save Data  ");
 assert(sbwnames::bannerName(generic.data(),generic.size()).empty());
 auto controls=makeBanner(u"Bad\x001bText");assert(sbwnames::bannerName(controls.data(),controls.size()).empty());
 auto foreign=makeBanner(u"\u65e5\u672c\u8a9e");assert(sbwnames::bannerName(foreign.data(),foreign.size()).empty());
 auto full=makeBanner(u"ABCDEFGHIJKLMNOPQRSTUVWXYZ123456");assert(sbwnames::bannerName(full.data(),full.size()).size()==32);
 assert(sbwnames::bannerName(banner.data(),0x5f).empty());
 auto badMagic=banner;badMagic[0]='X';assert(sbwnames::bannerName(badMagic.data(),badMagic.size()).empty());
 assert(sbwnames::databaseName(pal)=="Wii Sports");
 assert(sbwnames::databaseName(usa)=="Wii Sports");
 assert(sbwnames::databaseName(channel).empty());
 assert(sbwnames::addTitleLine("ZZZE01 = User-defined title\r\n"));
 assert(sbwnames::databaseName(custom)=="User-defined title");
 assert(!sbwnames::addTitleLine("ZZZE01 = bad\x1b name"));
 assert(!sbwnames::addTitleLine("ZZZE01 = " + string(81,'A')));
 sbwnames::extraTitles.clear();
 assert(sbwnames::displayName(custom)=="Unknown game");
 assert(sbwnames::gameCode(custom)=="ZZZE");
 assert(sbwnames::menuLabel(custom).find("ZZZE")!=string::npos);
 assert(sbwnames::fullLabel(custom,"Custom").find(custom)!=string::npos);
 char dir[]="/tmp/sbw-names-XXXXXX";assert(mkdtemp(dir));root=dir;nandRoot=root+"/nand";
 string src=root+"/snapshot";fs::create_directories(src);
 string file=join(src,custom+".sbw");writeArchive(file,custom,banner);
 assert(archiveBannerName(file,custom)=="Zelda: Cafe");
 assert(archiveBannerName(file,other).empty());
 assert(readArchive(file)==custom);
 writeArchive(join(src,usa+".sbw"),usa,generic);
 writeArchive(join(src,other+".sbw"),other,makeBanner(u"apple"));
 writeArchive(join(src,channel+".sbw"),channel,makeBanner(u"Apple"));
 auto games=namedArchiveGames(src);assert(games.size()==4);
 assert(games[0].id==other&&games[1].id==channel&&games[2].id==usa&&games[3].id==custom);
 assert(games[0].path==join(src,other+".sbw")&&games[3].path==file);
 auto discs=namedArchiveGames(src,true);assert(discs.size()==3&&discs[0].id==other);
 // Same snapshot bytes can be browsed without making new backups.
 assert(readArchive(file)==custom);
 // A malformed/truncated preview should fall back without an exception.
 string malformed=root+"/bad.sbw";{std::ifstream in(file,std::ios::binary);std::ofstream out(malformed,std::ios::binary);char h[40];in.read(h,sizeof h);out.write(h,sizeof h);}
 assert(archiveBannerName(malformed,custom).empty());
 // Browsing can still show an unverified banner on a corrupted archive;
 // the unchanged restore validator MUST reject that archive.
 {std::fstream f(file,std::ios::binary|std::ios::in|std::ios::out);f.seekg(-1,std::ios::end);char ch;f.get(ch);f.seekp(-1,std::ios::end);f.put(ch^1);}
 assert(archiveBannerName(file,custom)=="Zelda: Cafe");
 bool rejected=false;try{readArchive(file);}catch(const std::exception&){rejected=true;}assert(rejected);
 // Mock NAND banner (name-only, read-only). Other source still resolves
 // independently when its installed title is absent.
 string base=np(titlePath(custom),"data");fs::create_directories(pathFor(base.c_str()));
 string live=np(base,"banner.bin");{std::ofstream f(pathFor(live.c_str()),std::ios::binary);f.write((char*)banner.data(),banner.size());}
 assert(liveBannerName(custom)=="Zelda: Cafe");assert(liveBannerName(usa).empty());
 auto installed=namedInstalledGames();assert(installed.size()==1&&installed.front().name=="Zelda: Cafe");
 assert(outcomeCounts("Game saves",3,1,2,4).find("Successful: 3  |  Failed: 1\n  Skipped: 2  |  Not attempted: 4")!=string::npos);
 fs::remove_all(root);puts("PASS UTF-16BE banner decoding, fallback, region IDs, safe preview, sorting, ID preservation, CRC validation and outcome formatting.");
}
