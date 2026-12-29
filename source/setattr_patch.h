#pragma once
#include <stdint.h>
#include <stddef.h>
/*
 * The two Thumb branch signatures are credited to megazig (2014),
 * documented in libruntimeiospatch:
 * https://github.com/wiidev/usbloadergx/blob/enhanced/source/libs/libruntimeiospatch/runtimeiospatch.c
 * Original scanner/validation logic for SaveBridge Wii.
 * Require unique matches for BOTH before permitting any patch.
 */
typedef struct {
    size_t offset[2];
    unsigned count[2];
    int already[2];
} SetAttrMatches;

static inline SetAttrMatches locate_setattr(const uint8_t *buf, size_t size) {
    SetAttrMatches m = {{0,0},{0,0},{0,0}};
    for (size_t i=0; i+6<=size; i+=2) {
        if ((buf[i+2]!=0xd0 && buf[i+2]!=0xe0) ||
            buf[i+3]!=2 || buf[i+4]!=0x20 || buf[i+5]!=0x66) continue;
        int part = -1;
        if (buf[i]==0x42 && buf[i+1]==0xab) part=0;
        if (buf[i]==0x2d && buf[i+1]==0x00) part=1;
        if (part<0) continue;
        m.count[part]++;
        m.offset[part]=i;
        m.already[part]=buf[i+2]==0xe0;
    }
    return m;
}

static inline int unique_setattr(SetAttrMatches m) {
    return m.count[0]==1 && m.count[1]==1;
}
