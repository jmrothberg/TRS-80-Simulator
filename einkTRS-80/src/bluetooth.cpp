// SPDX-License-Identifier: GPL-2.0-only
#include <Arduino.h>
#include <NimBLEDevice.h>
#include <atomic>
#include "bluetooth.h"
#include "hid_input_report.h"
#include "trs_input.h"

namespace {
SemaphoreHandle_t mutex;
QueueHandle_t commands, reports;
PairingView view{};
enum Action { Scan, Connect };
struct Request { Action action; NimBLEAddress address; };
struct Peer { NimBLEAddress address; char name[40]; };
Peer peers[12];
int count, selected;

struct Report { bool keyboard; uint8_t data[8]; int dx,dy; };
uint8_t previous[6]{};
Trackpad trackpad;
// Written and consumed on the interpreter task. The BLE callbacks only enqueue reports.
int events[64];
unsigned head,tail;
void emitEvent(int key) {
    if (key>=0 && head-tail<64) events[head++ % 64]=key;
}
bool mousePressed;
unsigned pointerMoves, pointerClicks, keyPresses;
std::atomic<unsigned> pointerPackets{0}, shortPackets{0};
std::atomic<bool> releaseKeys{false}, releaseMouse{false};
NimBLEClient *clients[2]{};
std::atomic<NimBLEClient*> keyboards{nullptr}, mice{nullptr};

void message(const char *s) {
    xSemaphoreTake(mutex,portMAX_DELAY);
    snprintf(view.status,sizeof(view.status),"%s",s);
    xSemaphoreGive(mutex);
    Serial.printf("Bluetooth: %s\n",s);

}

class Callbacks : public NimBLEClientCallbacks {
    uint32_t onPassKeyDisplay(NimBLEConnInfo&) override {
        uint32_t pin=esp_random()%1000000;
        char msg[60];
        snprintf(msg,sizeof(msg),"Type %06lu on the keyboard, then Return.",(unsigned long)pin);
        message(msg);
        return pin;
    }
    void onDisconnect(NimBLEClient *client,int reason) override {
        Serial.printf("BLE disconnect peer=%s reason=%d\n",client->getPeerAddress().toString().c_str(),reason);
        auto *expected=client;
        if (keyboards.compare_exchange_strong(expected,nullptr)) releaseKeys=true;
        expected=client;
        if (mice.compare_exchange_strong(expected,nullptr)) releaseMouse=true;
        message("Disconnected");
    }
} callbacks;

void notify(NimBLERemoteCharacteristic *ch,uint8_t *data,size_t len,bool) {
    Report r{};
    r.keyboard=ch->getUUID()==NimBLEUUID((uint16_t)0x2a22);
    if (!r.keyboard) ++pointerPackets;
    if ((r.keyboard && len!=8) || (!r.keyboard && len<3)) return;
    memcpy(r.data,data,r.keyboard ? 8 : 3);
    if (!r.keyboard) { r.dx=int8_t(data[1]); r.dy=int8_t(data[2]); }
    if (!xQueueSend(reports,&r,0)) {
        if (r.keyboard) releaseKeys=true;
        else releaseMouse=true;
    }
}

// NimBLE can return success without enabling notifications when a CCCD is absent.
bool subscribeInput(NimBLERemoteCharacteristic *ch, NimBLERemoteCharacteristic::notify_callback callback) {
    return ch && ch->canNotify() && ch->getDescriptor(NimBLEUUID((uint16_t)0x2902)) &&
           ch->subscribe(true,callback);
}

void findPeers() {
    message("Searching for keyboards and mice...");
    auto scan=NimBLEDevice::getScan();
    auto results=scan->getResults(4000);
    xSemaphoreTake(mutex,portMAX_DELAY);
    count=selected=0;
    for (int i=0;i<results.getCount() && count<12;++i) {
        auto device=results.getDevice(i);
        if (!device->isConnectable() || (!device->isAdvertisingService(NimBLEUUID((uint16_t)0x1812)) &&
            (device->getAppearance()>>6)!=15)) continue;
        auto &peer=peers[count++];
        peer.address=device->getAddress();
        auto name=device->getName();
        snprintf(peer.name,sizeof(peer.name),"%s",name.empty()?peer.address.toString().c_str():name.c_str());
    }
    xSemaphoreGive(mutex);
    scan->clearResults();
    message(count?"Choose a device":"No HID devices found. Select to scan again.");
}

void connectPeer(const NimBLEAddress &addr,bool reconnect) {
    for (auto *c:clients) {
        if (c && c->isConnected() && (c->getPeerAddress()==addr || c->getConnInfo().getIdAddress()==addr)) return;
    }
    NimBLEClient *client=nullptr;
    for (auto &c:clients) {
        if (c && c->isConnected()) continue;
        if (!c) c=NimBLEDevice::createClient();
        client=c;
        break;
    }
    if (!client) { if (!reconnect) message("Two devices are already connected"); return; }
    client->setClientCallbacks(&callbacks,false);
    client->setConnectTimeout(2200);
    if (!reconnect) message("Connecting...");
    if (!client->connect(addr)) { if (!reconnect) message("Connection failed. Try pairing mode again."); return; }
    if (!client->secureConnection()) {
        client->disconnect();
        message("Pairing failed. Check the peripheral.");
        return;
    }
    auto hid=client->getService(NimBLEUUID((uint16_t)0x1812));
    // Refresh once before keeping characteristic pointers. Refreshing later
    // deletes those objects, including the protocol used by boot fallback.
    if (hid) hid->getCharacteristics(true);
    auto protocol=hid?hid->getCharacteristic(NimBLEUUID((uint16_t)0x2a4e)):nullptr;
    bool k=false,m=false;
    if (hid && (!keyboards || !mice)) {
        uint8_t reportMode=1;
        if (protocol) protocol->writeValue(&reportMode,1,protocol->canWrite());
        auto desc=hid->getCharacteristic(NimBLEUUID((uint16_t)0x2a4b));
        auto map=desc?desc->readValue():NimBLEAttValue{};
        Serial.printf("HID map %u bytes\n",unsigned(map.size()));

        for(auto *ch:hid->getCharacteristics(false)) {
            if (ch->getUUID()!=NimBLEUUID((uint16_t)0x2a4d) || !ch->canNotify()) continue;
            auto ref=ch->getDescriptor(NimBLEUUID((uint16_t)0x2908));
            if (!ref) continue;
            auto spec=ref->readValue();
            if (spec.size()!=2 || spec[1]!=1) continue;
            HidInputReport layout;
            if (!layout.parse(map.data(),map.size(),spec[0])) continue;
            if (!mice && layout.hasPointer()) {
                auto pointerInput=[layout](NimBLERemoteCharacteristic*,uint8_t *data,size_t len,bool) {
                    ++pointerPackets;
                    const unsigned needed=std::max({layout.x.bit+layout.x.width,layout.y.bit+layout.y.width,
                                                    layout.button.bit+layout.button.width});
                    if (len<(needed+7)/8) { ++shortPackets; return; }
                    Report r{};
                    r.dx=layout.x.read(data,true);
                    r.dy=layout.y.read(data,true);
                    r.data[0]=layout.button.read(data,false)!=0;
                    if (!xQueueSend(reports,&r,0)) releaseMouse=true;
                };
                if (subscribeInput(ch,pointerInput)) {
                    mice=client;
                    m=true;
                    Serial.printf("Subscribed to pointer report %u\n",spec[0]);
                }
            }
            if (keyboards || !layout.n) continue;
            auto receive=[layout](NimBLERemoteCharacteristic*,uint8_t *data,size_t len,bool) {
                Report r{};
                r.keyboard=true;
                if (layout.decode(data,len,r.data) && !xQueueSend(reports,&r,0)) releaseKeys=true;
            };
            if (subscribeInput(ch,receive)) {
                keyboards=client;
                k=true;
                Serial.printf("Subscribed to keyboard report %u\n",spec[0]);
            }
        }
    }
    if (!k && !m) {
        uint8_t boot=0;
        bool bootSet=protocol && protocol->writeValue(&boot,1,protocol->canWrite());
        if (bootSet) {
            auto kb=hid->getCharacteristic(NimBLEUUID((uint16_t)0x2a22));
            auto ms=hid->getCharacteristic(NimBLEUUID((uint16_t)0x2a33));
            if (kb && !keyboards && subscribeInput(kb,notify)) { keyboards=client; k=true; }
            if (ms && !mice && subscribeInput(ms,notify)) { mice=client; m=true; }
        }
    }
    if (!k && !m) {
        client->disconnect();
        message("No supported keyboard or mouse input");
    } else message(keyboards && mice?"Keyboard and mouse connected":k?"Keyboard connected":"Mouse connected");
}

void worker(void*) {
    if (!NimBLEDevice::init("einkTRS-80")) {
        message("Bluetooth initialization failed");
        vTaskDelete(nullptr);
        return;
    }
    NimBLEDevice::setSecurityAuth(true,false,true);
    NimBLEDevice::setSecurityIOCap(BLE_HS_IO_DISPLAY_ONLY);
    auto scan=NimBLEDevice::getScan();
    scan->setActiveScan(true);
    scan->setMaxResults(48);
    uint32_t lastRetry=millis()-20000;
    for (;;) {
        Request request;
        if (xQueueReceive(commands,&request,pdMS_TO_TICKS(250))) {
            if (request.action==Scan) findPeers();
            else connectPeer(request.address,false);
        } else if (millis()-lastRetry>=20000 && !pairing_view().visible && (!keyboards || !mice)) {
            lastRetry=millis();
            for (int i=0;i<NimBLEDevice::getNumBonds();++i)
                connectPeer(NimBLEDevice::getBondedAddress(i),true);
        }
    }
}

void request(Action action,NimBLEAddress address={}) {
    Request r{action,address};
    if (!xQueueSend(commands,&r,0)) message("Bluetooth is busy");
}

void updateKeys(const uint8_t *d) {
    for (int i=2;i<8;++i) if (d[i]>=1 && d[i]<=3) return;
    for (int i=2;i<8;++i) {
        if (!d[i] || memchr(previous,d[i],sizeof(previous))) continue;
        int key=trs_key(d[i],d[0]);
        if (key>=0) {emitEvent(key); ++keyPresses;}
    }
    memcpy(previous,d+2,sizeof(previous));
}
} // namespace

void bluetooth_begin() {
    mutex=xSemaphoreCreateMutex();
    reports=xQueueCreate(64,sizeof(Report));
    commands=xQueueCreate(2,sizeof(Request));
    if (mutex && reports && commands)
        xTaskCreate(worker,"ble-input",8192,nullptr,1,nullptr);
}
PairingView pairing_view() {
    if (!mutex) return {};
    xSemaphoreTake(mutex,portMAX_DELAY);
    PairingView v=view;
    if (count) snprintf(v.selected,sizeof(v.selected),"%d/%d %.34s",selected+1,count,peers[selected].name);
    xSemaphoreGive(mutex);
    return v;
}
void bluetooth_toggle() {
    if (!mutex || !commands) return;
    xSemaphoreTake(mutex,portMAX_DELAY);
    bool opening=view.visible=!view.visible;
    xSemaphoreGive(mutex);
    if (opening) bluetooth_scan();
}
void bluetooth_scan() {
    if (!mutex || !commands) return;
    xSemaphoreTake(mutex,portMAX_DELAY);
    count=selected=0;
    xSemaphoreGive(mutex);
    message("Searching for keyboards and mice...");
    request(Scan);
}
void bluetooth_next() {
    if (!mutex) return;
    xSemaphoreTake(mutex,portMAX_DELAY);
    if (count) selected=(selected+1)%count;
    xSemaphoreGive(mutex);

}
void bluetooth_select() {
    if (!mutex || !commands) return;
    xSemaphoreTake(mutex,portMAX_DELAY);
    bool found=count>0;
    NimBLEAddress addr=found?peers[selected].address:NimBLEAddress{};
    xSemaphoreGive(mutex);
    request(found?Connect:Scan,addr);
}
void bluetooth_tick() {
    if (!reports) return;
    Report r;
    for (int i=0;i<64 && xQueueReceive(reports,&r,0);++i) {
        if (r.keyboard) updateKeys(r.data);
        else {
            if (r.dx || r.dy) ++pointerMoves;
            if (!mousePressed && (r.data[0]&1)) { ++pointerClicks; emitEvent(Fire); }
            mousePressed=(r.data[0]&1)!=0;
            emitEvent(trackpad.motion(r.dx,r.dy,millis()));
        }
    }
    if (releaseKeys.exchange(false)) { uint8_t empty[8]{}; updateKeys(empty); }
    if (releaseMouse.exchange(false)) {mousePressed=false; trackpad={};}
}

int bluetooth_read() {
    bluetooth_tick();
    return head==tail ? -1 : events[tail++ % 64];
}
void bluetooth_counts() {
    Serial.printf("BLE keyboard=%d pointer=%d keys=%u moves=%u clicks=%u\n",
                  keyboards.load()!=nullptr,mice.load()!=nullptr,keyPresses,pointerMoves,pointerClicks);
}
