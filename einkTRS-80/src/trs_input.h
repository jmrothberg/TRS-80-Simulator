// SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include <stdint.h>
#include <stdlib.h>

enum GameInput { Up=256, Down, Left, Right, Fire };

inline int trs_key(unsigned usage, uint8_t modifiers) {
    bool shift=modifiers & 0x22;
    if (usage>=4 && usage<=29) {
        if ((modifiers & 0x11) && usage==6) return 3; // Ctrl-C
        return 'A'+usage-4;
    }
    if (usage>=30 && usage<=39) return (shift ? "!@#$%^&*()" : "1234567890")[usage-30];
    static const char plain[]="\r\x1b\b\t -=[]\\#;'\x60,./";
    static const char upper[]="\r\x1b\b\t _+{}|~:\"~<>?";
    if (usage>=40 && usage<=56) return (shift ? upper : plain)[usage-40];
    if (usage==88) return '\r'; // keypad Enter
    if (usage==76) return '\b';
    static const int arrows[]={Right, Left, Down, Up};
    return (usage>=79 && usage<=82) ? arrows[usage-79] : -1;
}

struct Trackpad {
    int x=0, y=0;
    uint32_t last=0, emitted=0;
    int motion(int dx,int dy,uint32_t now) {
        if (!dx && !dy) return -1;
        if (now-last>180) x=y=0;
        x+=dx; y+=dy; last=now;
        if (now-emitted<55 || (abs(x)<4 && abs(y)<4)) return -1;
        int direction=abs(x)>abs(y) ? (x<0 ? Left : Right) : (y<0 ? Up : Down);
        x=y=0; emitted=now;
        return direction;
    }
};
