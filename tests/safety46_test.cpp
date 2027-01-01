#define HOST_TEST
#include "../source/main.cpp"
#include <cassert>
template<class F>void blocked(F f){bool caught=false;try{f();}catch(const std::exception&){caught=true;}assert(caught);}
int main(){
 Payload d;d.file(1);d.file(16385);assert(d.clusters==3);
 Payload p8;p8.file(8*16384);assert(p8.blocks()=="1 block");p8.file(1);assert(p8.blocks()=="2 blocks");
 Payload rounded;for(int i=0;i<9;i++)rounded.file(1);assert(rounded.blocks()=="2 blocks");
 auto art=gxPaths("usb:","covers_path = usb1:/Box/\r\ncovers2d_path = USB1:/My Art/2D/\n");
 assert(art.size()==2&&art[0]=="usb:/My Art/2D"&&art[1]=="usb:/Box");
 assert(gxPaths("sd:","covers_path=usb1:/art\ncovers2d_path=sd:/../oops").empty());
 assert(gxPaths("sd:","covers_path=http://example.org\ncovers2d_path=/art/")[0]=="sd:/art");
 assert(gxPaths("sd:",string(66000,'x')).empty());
 Budget b;b.restore();b.mii();b.game(d,d,true);
 Capacity c{b.fat,b.nand,b.nodes,true,true};b.report(c);
 auto test=c;test.fat--;blocked([&]{b.report(test);});
 test=c;test.nand--;blocked([&]{b.report(test);});
 test=c;test.nodes--;blocked([&]{b.report(test);});
 test=c;test.haveNand=false;blocked([&]{b.report(test);});
 test=c;test.haveFat=false;blocked([&]{b.report(test);});
 vector<u8> raw(iconEnd);memcpy(raw.data(),"WIBN",4);
 raw[iconOffset]=0xfc;raw[iconOffset+32]=0x83;raw[iconOffset+33]=0xe0;
 auto icon=decodeIcon(raw.data(),raw.size());assert(icon[0]==0xff0000&&icon[4]==0x00ff00);
 assert(decodeIcon(raw.data(),raw.size()-1).empty());
 raw[0]=0;assert(decodeIcon(raw.data(),raw.size()).empty());
 vector<u8> db(DB_SIZE),live=db;auto a=miiRecord(db,0);a[24]=1;
 assert(identityStatus(db,0,&live)=="New Mii");live=db;
 assert(identityStatus(db,0,&live)=="Same Mii");miiRecord(live,0)[3]=5;
 assert(identityStatus(db,0,&live)=="Different data");
 memcpy(miiRecord(db,1),a,MII_BYTES);assert(identityStatus(db,0,nullptr)=="Duplicate ID");
 miiRecord(db,1)[24]|=0x80;assert(identityStatus(db,0,nullptr)=="ID conflict");
 char tmp[]="/tmp/sbw-check-XXXXXX";assert(mkdtemp(tmp));root=tmp;
 string id="0001000052535045";assert(backupState(BackupIndex{},id)=="No backup");
 auto base=join(root,"backups");fs::create_directories(join(base,"0001"));fs::create_directories(join(base,"0002"));
 auto file=join(base,"0001/"+id+".sbw");saveText(file,"bad");saveText(join(base,"0002/"+id+".sbw.part"),"partial");
 assert(BackupIndex{}.latest(id)==file);blocked([&]{backupState(BackupIndex{},id);});
 auto path=join(root,"sbw-ui.cfg");saveText(path,Preferences{}.encode());saveText(path,"SBW2110");
 auto p=Preferences::decode(smallText(path));assert(p.icons&&p.lists&&!p.rumble&&p.animations&&p.aspect==0&&p.encode()=="SBW311010");
 p.animations=false;p.aspect=2;
 auto restored=Preferences::decode(p.encode());assert(!restored.animations&&restored.aspect==2&&restored.icons&&restored.lists&&!restored.rumble);
 assert(Preferences::decode("SBW311013").encode()==Preferences{}.encode());
 assert(Preferences::decode("SBW1bad").encode()==Preferences{}.encode());
 ScanResult r;r.complete=true;autoVerify(r,root,{"0001000052535045"},false);assert(!r.complete&&r.warnings);
 // A present but corrupt archive must not pass the automatic scan.
 {FatFile corrupt(join(root,"0001000052535045.sbw"),"wb");corrupt.write("bad",3);corrupt.close();}
 ScanResult invalid;invalid.complete=true;autoVerify(invalid,root,{"0001000052535045"},false);
 assert(!invalid.complete&&invalid.details.find("FAIL:")!=string::npos);
 fs::remove_all(root);
}
