#define HOST_TEST
#include "../source/main.cpp"
#include <cassert>
#include <fstream>
#include <iterator>
static void writeFile(const string& p,const string& s){std::ofstream f(p,std::ios::binary);f.write(s.data(),s.size());}
static string readFile(const string& p){std::ifstream f(p,std::ios::binary);return {std::istreambuf_iterator<char>(f),{}};}
int main(){
 char dir[]="/tmp/sbw-audit-XXXXXX";assert(mkdtemp(dir));root=string(dir)+"/fat";nandRoot=string(dir)+"/nand";
 fs::create_directories(root+"/snapshot");fs::create_directories(nandRoot+"/sys");
 string t="0001000053425731",base=titlePath(t),data=np(base,"data");
 fs::create_directories(pathFor(data.c_str()));string banner=np(data,"banner.bin");
 string good(0x72a0,'\0');good.replace(0,4,"WIBN");writeFile(pathFor(banner.c_str()),good);
 string uids;
 for(auto id:vector<string>{"0000000100000002",t}){
  for(int i=0;i<16;i+=2)uids.push_back(char(strtol(id.substr(i,2).c_str(),nullptr,16)));
  u32 uid=id==t?0x1050:0x1000;for(int i=3;i>=0;--i)uids.push_back(char(uid>>(i*8)));
 }
 writeFile(nandRoot+"/sys/uid.sys",uids);mockAttrs[data]={0x1050,0x3031,0,3,3,3};mockAttrs[banner]=mockAttrs[data];
 auto a=inspectNandForMenu("");assert(a.complete);assert(a.summary.find("Checks flagged: 0")!=string::npos);
 assert(readFile(pathFor(banner.c_str()))==good);
 backupTitle(t,root+"/snapshot");a=inspectNandForMenu(root+"/snapshot");assert(a.complete&&a.summary.find("Archive CRC matches: 1")!=string::npos);
 // A malformed banner is reported and kept intact. A recovery path is
 // reported, not removed. An unexpected category entry is reported.
 string corrupt="bad!";writeFile(pathFor(banner.c_str()),corrupt);
 fs::create_directories(pathFor((base+"/sbwold").c_str()));
 fs::create_directories(nandRoot+"/title/00010000/sbwnew");
 a=inspectNandForMenu(root+"/snapshot");assert(a.complete);
 assert(a.details.find("unexpected banner signature")!=string::npos);
 assert(a.details.find("DIFFERENT")!=string::npos);
 assert(a.details.find("recovery path present: sbwold")!=string::npos);
 assert(a.details.find("Unexpected entry in title category")!=string::npos);
 assert(readFile(pathFor(banner.c_str()))==corrupt);assert(fs::exists(pathFor((base+"/sbwold").c_str())));
 assert(fs::exists(nandRoot+"/title/00010000/sbwnew"));assert(readFile(nandRoot+"/sys/uid.sys")==uids);
 assert(bannerProblem(0xbaa0,(const unsigned char*)"WIBN").empty());
 assert(!bannerProblem(0xbaa1,(const unsigned char*)"WIBN").empty());
 fs::remove_all(dir);puts("PASS read-only audit: valid and malformed banners, archive CRC compare, recovery paths preserved, UID table unchanged.");
}
