#if defined(K132_BLE_TEST) || defined(K132_BLE_PREVIEW)
#include <Inputs/CardputerInput.h>
#include <esp_bt_main.h>
#include <BLEDevice.h>
#include <BLEHIDDevice.h>
#include <BLE2902.h>
#include <atomic>
#include <array>
#include <algorithm>

#include <Services/BleOutput.h>
#include <Services/BleKeys.h>
#include <Services/BleReconnect.h>
#include <mbedtls/platform_util.h>
#ifdef K132_BLE_PREVIEW
#include <Views/CardputerView.h>
#include <Services/LedService.h>
#include <Services/OutputLight.h>
#endif
namespace {
esp_bd_addr_t peer{};
std::atomic<bool> disconnected{false}, dropping{false};
std::atomic<bool> connected{false}, authenticated{false}, subscribed{false}, ended{false};
std::atomic<bool> pinRequested{false};
#ifdef K132_BLE_TEST
inputs::CardputerInput keys;
#else
BleReconnect retry;
using OutputLight::Mode;
bool pairing=false;
void light(Mode mode){
    static Mode previous=Mode::Usb;
    static uint32_t since=0;
    const uint32_t now=millis();
    if(previous!=mode){ previous=mode; since=now; }
    LedService::setRgb(OutputLight::scale(OutputLight::color(mode,now-since), OutputLight::level));
}
std::atomic<uint32_t> generation{0};
std::atomic<bool> approved{false};
esp_bd_addr_t trusted{};
bool wireless=false, initialized=false, attempted=false;
std::atomic<esp_gatt_if_t> iface{ESP_GATT_IF_NONE};
std::atomic<uint16_t> connection{0};
void gatts(esp_gatts_cb_event_t event, esp_gatt_if_t id, esp_ble_gatts_cb_param_t* p) {
    if(event==ESP_GATTS_CONNECT_EVT && connected && !ended &&
       !memcmp(peer,p->connect.remote_bda,6)) {
        connection=p->connect.conn_id;
        iface=id;
    }
}
#endif
BLECharacteristic* report;
BLEServer* server;
#ifdef K132_BLE_TEST
constexpr char name[]="K132 BLE Test";
#else
constexpr char name[]="K132 Vault";
#endif
constexpr char sample[]="BbZzCcMm%5@#\"?";
uint8_t mapBytes[]={
  0x05,1,0x09,6,0xa1,1,0x85,1,0x05,7,0x19,0xe0,0x29,0xe7,
  0x15,0,0x25,1,0x75,1,0x95,8,0x81,2,0x95,1,0x75,8,0x81,1,
  0x95,5,0x75,1,0x05,8,0x19,1,0x29,5,0x91,2,0x95,1,0x75,3,0x91,1,
  0x95,6,0x75,8,0x15,0,0x25,0x65,0x05,7,0x19,0,0x29,0x65,0x81,0,0xc0
};
void screen(const char* title,const char* detail,const char* hint) {
#ifdef K132_BLE_PREVIEW
    views::CardputerView::bluetoothPrompt(title,detail,hint);
#else
    auto& d=M5Cardputer.Display;
    d.fillScreen(0x0884);
    d.setTextSize(1);
    d.setTextColor(0xfd20);
    d.setCursor(10,10); d.print("K132  /  BLE KEYBOARD");
    d.drawFastHLine(10,26,220,0x4208);
    d.setTextSize(2);
    d.setTextColor(0xffff);
    d.setCursor(10,39); d.print(title);
    d.setCursor(10,72); d.setTextColor(0x77f4); d.print(detail);
    d.setTextSize(1); d.setCursor(10,113); d.setTextColor(0xffff); d.print(hint);
#endif
}
struct Link : BLEServerCallbacks {
    void onConnect(BLEServer*,esp_ble_gatts_cb_param_t* p) override {
#ifdef K132_BLE_PREVIEW
        if (approved && memcmp(trusted,p->connect.remote_bda,6)!=0) {
            ended=true;
            esp_ble_gap_disconnect(p->connect.remote_bda);
            return;
        }
#endif
        if (connected || ended || disconnected) {
            ended=true;
            esp_ble_gap_disconnect(p->connect.remote_bda);
            return;
        }
        authenticated=false;
        subscribed=false;
        pinRequested=false;
        memcpy(peer,p->connect.remote_bda,6);
        connected=true;
    }
    void onDisconnect(BLEServer*) override {
        disconnected=true;
#ifdef K132_BLE_PREVIEW
        ++generation;
        iface=ESP_GATT_IF_NONE;
#endif
        connected=false;
        authenticated=false;
        subscribed=false;
        pinRequested=false;
    }
} linkEvents;
struct Subscription : BLEDescriptorCallbacks {
    void onWrite(BLEDescriptor* d) override {
        subscribed=static_cast<BLE2902*>(d)->getNotifications();
    }
} subscription;
void gap(esp_gap_ble_cb_event_t ev,esp_ble_gap_cb_param_t* p) {
    if(!connected || ended) return;
    if(ev==ESP_GAP_BLE_PASSKEY_REQ_EVT && !memcmp(peer,p->ble_security.ble_req.bd_addr,6))
    {
#ifdef K132_BLE_PREVIEW
        // An automatic return must reuse the bond, never start passkey entry.
        if (approved) {
            ended=true;
            esp_ble_passkey_reply(peer,false,0);
            return;
        }
#endif
        pinRequested=true;
    }
    if(ev==ESP_GAP_BLE_AUTH_CMPL_EVT) {
        auto& a=p->ble_security.auth_cmpl;
        const auto required=ESP_LE_AUTH_REQ_SC_MITM;
        if(a.success && !memcmp(peer,a.bd_addr,6) && (a.auth_mode & required)==required)
            authenticated=true;
        else ended=true;
    }
}
bool ready(){ return !ended && !dropping && !disconnected && connected && authenticated && subscribed; }
void stage(const char* name) {
#ifdef K132_BLE_PREVIEW
    if (name[0]=='1') screen("Starting Bluetooth", "K132 Vault", "Please wait");
    return;
#endif
    screen("Starting BLE", name, "Please wait");
    delay(400);
}
bool start() {
    stage("1 Radio");
    BLEDevice::init(name);
    if (esp_bluedroid_get_status()!=ESP_BLUEDROID_STATUS_ENABLED) return false;
    stage("2 Security");
    BLEDevice::setCustomGapHandler(gap);
#ifdef K132_BLE_PREVIEW
    BLEDevice::setCustomGattsHandler(gatts);
#endif
    BLEDevice::setEncryptionLevel(ESP_BLE_SEC_ENCRYPT_MITM);
    BLESecurity security;
    security.setAuthenticationMode(ESP_LE_AUTH_REQ_SC_MITM_BOND);
    security.setCapability(ESP_IO_CAP_IN);
    security.setKeySize(16);
    security.setInitEncryptionKey(ESP_BLE_ENC_KEY_MASK|ESP_BLE_ID_KEY_MASK);
    security.setRespEncryptionKey(ESP_BLE_ENC_KEY_MASK|ESP_BLE_ID_KEY_MASK);
    stage("3 Server");
    server=BLEDevice::createServer();
    if (!server) return false;
    server->setCallbacks(&linkEvents);
    stage("4 HID reports");
    auto hid=new BLEHIDDevice(server);
    report=hid->inputReport(1);
    if (!report) return false;
    auto ccc=report->getDescriptorByUUID(BLEUUID((uint16_t)0x2902));
    if (!ccc) return false;
    ccc->setCallbacks(&subscription);
    hid->outputReport(1);
    stage("5 Device info");
    // In Arduino ESP32 2.0.17 the no-argument overload creates 0x2A29.
    auto maker=hid->manufacturer();
    if (!maker) return false;
    maker->setValue(std::string("CardPuter"));
    hid->hidInfo(0,2);
    hid->reportMap(mapBytes,sizeof mapBytes);
    stage("6 Services");
    hid->startServices();
    stage("7 Advertising");
    auto adv=server->getAdvertising();
    if (!adv) return false;
    adv->setAppearance(0x03c1);
    adv->addServiceUUID(hid->hidService()->getUUID());
    adv->setScanResponse(true);
#ifdef K132_BLE_TEST
    adv->start();
#endif
    return true;
}
}
#ifdef K132_BLE_TEST
namespace {
bool sendSample() {
    // US HID usages, high bit denotes left Shift. No Enter or arbitrary text.
    constexpr uint8_t usage[]={0x85,5,0x9d,29,0x86,6,0x90,16,0xa2,34,0x9f,0xa0,0xb4,0xb8};
    static_assert(sizeof usage==sizeof sample-1);
    uint8_t neutral[8]{};
    for(auto key:usage) {
        if(!ready()) return false;
        uint8_t down[8]={uint8_t(key & 128 ? 2 : 0),0,uint8_t(key&127)};
        report->setValue(down,8); report->notify(); delay(45);
        report->setValue(neutral,8);
        if(!ready()) return false;
        report->notify(); delay(45);
    }
    return ready();
}
}
void setup() {
    auto cfg=M5.config();
    M5Cardputer.begin(cfg,true);
    M5Cardputer.Display.setRotation(1);
    screen("BLE test","Radio off","OK start pairing  /  US layout");
    while(keys.handler()!=KEY_OK) delay(8);
    if (!start()) {
        auto& display=M5Cardputer.Display;
        display.fillRect(0,105,240,30,0x0884);
        display.setCursor(10,113);
        display.print("STOP - note step / G0 restart");
        while(keys.handler()!=KEY_ESC_CUSTOM) delay(10);
        ESP.restart();
        return;
    }
    const auto since=millis();
    int last=-1, count=0;
    bool reconnecting=false;
    uint32_t dropTime=0;
    uint32_t pin=0;
    while(!ended && millis()-since<120000) {
        // Only this task restarts advertising, never during a keystroke.
        if(disconnected.exchange(false)) {
            pin=0; count=0; last=-1;
            dropping=false;
            reconnecting=true;
            screen("Disconnected","No replay","Waiting for reconnect");
            delay(650);
            if(ended || connected) break;
            uint8_t neutral[8]{};
            report->setValue(neutral,8);
            server->startAdvertising();
            continue;
        }
        if(dropping) {
            if(keys.handler()==KEY_ESC_CUSTOM || millis()-dropTime>5000) break;
            delay(10);
            continue;
        }
        const int state=pinRequested?1:ready()?2:authenticated?3:connected?4:0;
        if(state!=last) {
            last=state;
            if(state==0) screen(reconnecting?"Reconnect to":"Pair with",name,"Select in Bluetooth settings");
            if(state==1) screen("Host passkey","______","Enter 6 digits then OK  /  G0 exit");
            if(state==2) screen(reconnecting?"Back - US":"Ready - US",sample,"OK send  D disconnect  G0 exit");
            if(state==3) screen("Encrypted","Waiting for HID","G0 exit");
            if(state==4) screen("Connected","Pairing...","G0 exit");
            keys.handler(); // discard any pending transition key
            continue;
        }
        const auto k=keys.handler();
        if(k==KEY_ESC_CUSTOM) break;
        if((k=='d' || k=='D') && connected && authenticated) {
            dropping=true;
            dropTime=millis();
            screen("Disconnecting","Please wait","G0 exits test");
            server->disconnect(server->getConnId());
            continue;
        }
        if(state==1) {
            if(k>='0' && k<='9' && count<6) { pin=pin*10+k-'0'; ++count; }
            else if(k==KEY_DEL && count) { pin/=10; --count; }
            else if(k==KEY_OK && count==6) {
                pinRequested=false;
                if(esp_ble_passkey_reply(peer,true,pin)!=ESP_OK) ended=true;
                pin=0; count=0; continue;
            } else continue;
            screen("Host passkey",(std::string(count,'*')+std::string(6-count,'_')).c_str(),"OK confirm  /  DEL edit  /  G0 exit");
        } else if(state==2 && k==KEY_OK && ready()) {
            bool done=sendSample();
            screen(done?"Check host":"Interrupted",sample,"OK repeat  D disconnect  G0 exit");
        }
        delay(5);
    }
    ended=true;
    BLEDevice::deinit(false);
    screen("BLE stopped","Radio off","OK restart test");
    while(keys.handler()!=KEY_OK) delay(10);
    ESP.restart();
}
void loop(){}
#else
namespace BleOutput {
uint32_t epoch(){return generation.load();}
bool selected(){return wireless;}
bool online(){return ready() && iface!=ESP_GATT_IF_NONE;}
std::string host(){
    const auto* addr=wireless ? trusted : peer;
    char buf[18];
    snprintf(buf,sizeof buf,"Host %02X:%02X:%02X",addr[3],addr[4],addr[5]);
    return buf;
}
static bool init(){
    if (!attempted) {
        attempted=true;
        ended=true;
        initialized=start();
    }
    return initialized;
}
using Address=std::array<uint8_t,6>;
static bool bonds(std::vector<Address>& out){
    out.clear();
    const int count=esp_ble_get_bond_device_num();
    if(count<0 || count>32) return false;
    if(!count) return true;
    int n=count;
    std::vector<esp_ble_bond_dev_t> data(count);
    const bool ok=esp_ble_get_bond_device_list(&n,data.data())==ESP_OK && n==count;
    if(ok) for(const auto& dev:data){
        Address addr{};
        memcpy(addr.data(),dev.bd_addr,6);
        out.push_back(addr);
    }
    mbedtls_platform_zeroize(data.data(),count*sizeof(data[0]));
    return ok;
}
static std::string label(const Address& a){
    char buf[18];
    snprintf(buf,sizeof buf,"%02X:%02X:%02X:%02X:%02X:%02X",a[0],a[1],a[2],a[3],a[4],a[5]);
    return buf;
}
bool devices(std::vector<std::string>& names){
    names.clear();
    std::vector<Address> list;
    if(wireless || connected || !init() || !bonds(list)) return false;
    for(auto& a:list) names.push_back(label(a));
    return true;
}
bool forget(const std::string& address){
    std::vector<Address> list;
    if(wireless || connected || !initialized || !bonds(list)) return false;
    for(auto a:list) if(label(a)==address){
        if(esp_ble_remove_bond_device(a.data())!=ESP_OK) return false;
        for(int i=0;i<40;i++){
            delay(50);
            std::vector<Address> remaining;
            if(bonds(remaining) && std::find(remaining.begin(),remaining.end(),a)==remaining.end())
                return true;
        }
        return false;
    }
    return false;
}
static void stopLink(){
    ended=true;
    approved=false;
    retry.reset();
    if (!initialized) return;
    server->getAdvertising()->stop();
    if (connected) esp_ble_gap_disconnect(peer);
}
void useUsb(){
    pairing=false;
    wireless=false;
    stopLink();
    light(Mode::Usb);
}
void poll(){
    if(!wireless){
        light(pairing ? Mode::Pairing : Mode::Usb);
        return;
    }
    if(approved){
        const auto step=retry.tick(millis(),disconnected,online(),!ended);
        if(step==BleReconnect::Advertise){
            std::vector<Address> list;
            Address expected{};
            memcpy(expected.data(),trusted,6);
            if(!bonds(list) || std::find(list.begin(),list.end(),expected)==list.end()){
                stopLink();
            }else{
                disconnected=false;
                server->startAdvertising();
            }
        }else if(step==BleReconnect::Stop) stopLink();
    }
    light(online() ? Mode::Ready : ended ? Mode::Offline : Mode::Reconnecting);
}
bool pair(IInput& keys){
    if (connected || !init()) return false;
    pairing=true;
    light(Mode::Pairing);
    disconnected=false;
    pinRequested=false;
    authenticated=false;
    subscribed=false;
    iface=ESP_GATT_IF_NONE;
    ended=false;
    server->startAdvertising();
    const auto since=millis();
    int last=-1, count=0;
    uint32_t pin=0;
    while(!ended && !disconnected && millis()-since<120000) {
        const int state=pinRequested?1:ready()?2:authenticated?3:connected?4:0;
        if(state!=last) {
            last=state;
            if(state==0) screen("Pair with",name,"Select on host    G0 cancel");
            if(state==1) screen("Host passkey","______","Enter 6 digits then OK  /  G0 exit");
            if(state==2) screen("English (US)",host().c_str(),"OK use this host    G0 cancel");
            if(state==3) screen("Encrypted","Waiting for HID","G0 exit");
            if(state==4) screen("Connected","Pairing...","G0 exit");
            keys.handler(); // discard any pending transition key
            continue;
        }
        const auto k=keys.handler();
        if(k==KEY_ESC_CUSTOM) break;
        if(state==1) {
            if(k>='0' && k<='9' && count<6) { pin=pin*10+k-'0'; ++count; }
            else if(k==KEY_DEL && count) { pin/=10; --count; }
            else if(k==KEY_OK && count==6) {
                pinRequested=false;
                if(esp_ble_passkey_reply(peer,true,pin)!=ESP_OK) ended=true;
                pin=0; count=0; continue;
            } else continue;
            screen("Host passkey",(std::string(count,'*')+std::string(6-count,'_')).c_str(),"OK confirm  /  DEL edit  /  G0 exit");
        } else if(state==2 && k==KEY_OK && online()) {
            memcpy(trusted,peer,6);
            approved=true;
            pairing=false;
            wireless=true;
            poll();
            return true;
        }
        delay(5);
    }
    useUsb();
    return false;
}
bool send(const std::string& text,const uint8_t* layout,bool appendEnter,uint32_t approved){
    const auto valid = [approved] { return wireless && online() && epoch() == approved; };
    if (!valid()) return false;
    // Address just the approved connection. Never store a key in the readable report.
    const auto id=iface.load();
    const auto conn=connection.load();
    const bool ok=BleKeys::type(text,layout,[=](uint8_t mod,uint8_t usage){
        if(!valid()) return false;
        light(Mode::Typing);
        uint8_t bytes[8]={mod,0,usage};
        const auto rc=esp_ble_gatts_send_indicate(id,conn,report->getHandle(),8,bytes,false);
        delay(45);
        return rc==ESP_OK && valid();
    },appendEnter);
    if(!ok && valid()) {
        uint8_t up[8]{};
        esp_ble_gatts_send_indicate(id,conn,report->getHandle(),8,up,false);
    }
    poll();
    return ok && valid();
}
}
#endif
#endif
