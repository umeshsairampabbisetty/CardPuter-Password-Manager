#include <initializer_list>
#include <Services/BleReconnect.h>
#include <cassert>
#include <cstdio>
int main(){
    BleReconnect r;
    using S=BleReconnect::Step;
    for(uint32_t t:{1000u,0xffffff00u}){
        assert(r.tick(t,false,true,true)==S::Idle);
        assert(r.tick(t,true,false,true)==S::Idle);
        assert(r.tick(t+649,true,false,true)==S::Idle);
        assert(r.tick(t+650,true,false,true)==S::Advertise);
        assert(r.tick(t+1250,true,false,true)==S::Idle);
        assert(r.tick(t+89999,false,false,true)==S::Idle);
        assert(r.tick(t+90000,false,false,true)==S::Stop);
        assert(r.tick(t,true,false,true)==S::Idle);
        assert(r.tick(t+651,true,false,true)==S::Advertise);
        assert(r.tick(t+700,false,true,true)==S::Idle);
        assert(r.tick(t+91000,false,true,true)==S::Idle);
        assert(r.tick(t+92000,true,false,false)==S::Stop);
    }
    puts("PASS single reconnect window, timeout, recovery, rejection and timer wrap");
}
