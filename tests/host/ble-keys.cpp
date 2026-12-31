// Compile with -std=c++17 -Isrc -Itests/host/fakes and KeyboardLayout_en_US.cpp
#include <Services/BleKeys.h>
#include <cassert>
#include <cstdio>
extern const uint8_t KeyboardLayout_en_US[128];
int main() {
    constexpr uint8_t sample[]={0x85,5,0x9d,29,0x86,6,0x90,16,0xa2,34,0x9f,0xa0,0xb4,0xb8};
    const std::string line="BbZzCcMm%5@#\"?";
    int events=0;
    assert(BleKeys::type(line,KeyboardLayout_en_US,[&](int mod,int k){
        const int code=events%2 ? 0 : sample[events/2];
        ++events;
        return mod==(code&128 ? 2 : 0) && k==(code&127);
    }));
    assert(events==28);
    for(int failure=-1;failure<30;++failure) {
        int enters=0;
        events=0;
        const bool sent=BleKeys::type(line,KeyboardLayout_en_US,[&](int mod,int k){
            if(k==40) {
                assert(events==28 && mod==0);
                ++enters;
            }
            if(events==29) assert(!mod && !k);
            return events++!=failure;
        },true);
        assert(sent==(failure<0));
        assert(enters==(failure<0 || failure>=28 ? 1 : 0));
        if(sent) assert(events==30);
    }
    assert(!BleKeys::type("a\n",KeyboardLayout_en_US,[](int,int){assert(false);return true;},true));
    puts("PASS BLE optional Enter, release and interruption boundaries");
    for(int i=0;i<256;++i) {
        events=0;
        const bool valid=BleKeys::type(std::string("prefix")+char(i),KeyboardLayout_en_US,
            [&](int,int){ ++events; return true; });
        assert(valid==(i>=32 && i<=126));
        assert(events==(valid ? 14 : 0));
    }
    for(int i=0;i<28;++i) {
        events=0;
        assert(!BleKeys::type(line,KeyboardLayout_en_US,[&](int mod,int k){
            if(events>i) assert(!mod && !k);
            return events++!=i;
        }));
        assert(events<=i+2);
    }
    for(int len:{0,128,129}){
        events=0;
        assert(BleKeys::type(std::string(len,'a'),KeyboardLayout_en_US,
            [&](int,int){++events;return true;})==(len==128));
        assert(events==(len==128 ? 256 : 0));
    }
    puts("PASS BLE sample, 256 byte values, 28 failures, length limits");
}
