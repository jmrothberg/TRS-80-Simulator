#include "src/trs_input.h"
#include <cassert>

int main() {
    assert(trs_key(14,0)=='K');
    assert(trs_key(30,2)=='!');
    assert(trs_key(52,2)=='"');
    assert(trs_key(40,0)=='\r');
    assert(trs_key(6,1)==3);
    assert(trs_key(79,0)==Right);
    Trackpad pad;
    assert(pad.motion(1,0,1000)==-1);
    assert(pad.motion(4,1,1010)==Right);
    assert(pad.motion(0,-8,1020)==-1);
    assert(pad.motion(0,-4,1100)==Up);
    assert(pad.motion(-8,0,1400)==Left);
    assert(pad.motion(0,8,1500)==Down);
}
