#include "../source/setattr_patch.h"
#include <cassert>
#include <cstdio>
#include <cstring>
int main() {
 uint8_t b[64]={};
 const uint8_t first[]={0x42,0xab,0xd0,2,0x20,0x66};
 const uint8_t second[]={0x2d,0,0xd0,2,0x20,0x66};
 memcpy(b+2,first,6);memcpy(b+58,second,6);
 auto m=locate_setattr(b,sizeof(b));
 assert(unique_setattr(m)&&m.offset[0]==2&&m.offset[1]==58&&!m.already[0]);
 b[4]=0xe0;m=locate_setattr(b,sizeof(b));assert(unique_setattr(m)&&m.already[0]);
 memcpy(b+20,first,6);m=locate_setattr(b,sizeof(b));assert(!unique_setattr(m)&&m.count[0]==2);
 memset(b+20,0,6);m=locate_setattr(b,sizeof(b)-1);assert(!unique_setattr(m)&&m.count[1]==0);
 puts("PASS: SetAttr unique, already-patched, ambiguous and truncated signatures.");
}
