#include <Services/OutputLight.h>
#include <cassert>
#include <cstdio>
using namespace OutputLight;
int main(){
    for (uint32_t t=0;t<3000;++t) {
        assert(color(Mode::Usb,t)==0x000c00);
        assert(color(Mode::Offline,t)==0x180000);
        assert(color(Mode::Ready,t)==0x00001c);
        assert(color(Mode::Typing,t)==((t/120)%2 ? 0x000032 : 0));
        assert(color(Mode::Reconnecting,t)==((t/500)%2 ? 0 : 0x1c0800));
        assert(color(Mode::Pairing,t)==((t/500)%2 ? 0 : 0x001414));
    }
    for (auto mode : {Mode::Usb,Mode::Offline,Mode::Ready,Mode::Typing,Mode::Reconnecting,Mode::Pairing}) {
        for (uint32_t t=0;t<3000;++t) {
            const auto base=color(mode,t);
            assert(scale(base,0)==0 && scale(base,1)==base);
            for (unsigned step=0;step<=4;++step) {
                const auto result=scale(base,step);
                for (unsigned shift : {0,8,16})
                    assert(((result>>shift)&255)==((base>>shift)&255)*step);
            }
        }
    }
    puts("PASS all six patterns at five levels, per-channel scaling and Off");
}
