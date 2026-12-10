// SPDX-License-Identifier: GPL-2.0-only
#include <Arduino.h>
#include <BoardConfig.h>
#include <EInkDisplay.h>
#include <InputManager.h>
#include <SDCardManager.h>
#include <XteinkDetect.h>
#include <mbedtls/sha256.h>
#include "board.h"
#include "bluetooth.h"
#include "assets.h"
#include "program_icons.h"

static EInkDisplay display(-1,-1,-1,-1,-1,-1);
static InputManager input;
static uint8_t *work, *latest;
static SemaphoreHandle_t frameLock;
static TaskHandle_t panelTask;
static bool fast, revision02;
static const size_t frameBytes=800*480/8;
static bool sdInitialized;
static int64_t lastYield;

uint32_t reader_ms() { return millis(); }
uint32_t reader_random() { return esp_random(); }
void reader_idle() { delay(1); }
int reader_rx() { return Serial.available() ? Serial.read() : bluetooth_read(); }
bool reader_classic() {return BoardConfig::isX4Classic();}
void reader_bluetooth(int action,char *status,char *selection) {
    if (action==1 && !pairing_view().visible) bluetooth_toggle();
    if (action==2) bluetooth_next();
    if (action==3) bluetooth_select();
    if (action==4) bluetooth_scan();
    if (action==5 && pairing_view().visible) bluetooth_toggle();
    if (action==6) bluetooth_counts();
    auto v=pairing_view();
    strlcpy(status,v.status,72);
    strlcpy(selection,v.selected,48);
}
void reader_tx(const char *data,size_t len) {
    if(Serial && Serial.availableForWrite()>=(int)len) Serial.write((const uint8_t*)data,len);
}
int reader_touch() {
    if(esp_timer_get_time()-lastYield>30000) {delay(1); lastYield=esp_timer_get_time();}
    input.update();
#if FREEINK_DEVICE_X4CLASSIC
    // Negative values below -1 distinguish button levels from Pro touch coordinates.
    unsigned mask=0;
    for(unsigned i=0;i<6;++i) if(input.isPressed(i)) mask|=1U<<i;
    return -2-int(mask);
#else
    float x,y;
    if(!input.isTouchHeldAt(x,y)) return -1;
    return constrain(int(y*479),0,479)*800+constrain(int(x*799),0,799);
#endif
}
static void rect(int x,int y,int w,int h,bool black=true) {
    for(int yy=max(0,y);yy<min(480,y+h);++yy) {
        uint8_t *row=work+100*yy;
        for(int xx=max(0,x);xx<min(800,x+w);++xx) {
            uint8_t mask=128>>(xx%8);
            if(black) row[xx/8]&=~mask; else row[xx/8]|=mask;
        }
    }
}
static void glyph(int x,int y,unsigned c) {
    if(c<33 || c>126) return;
    for(int col=0;col<5;++col) {
        unsigned bits=glyphs[c-32][col];
        for(int r=0;r<8;++r) if(bits&(1<<r)) rect(x+col*2,y+r*2,2,2);
    }
}
static void label(int x,int y,const char *s) {
    for(;*s;++s,x+=12) glyph(x,y,(uint8_t)*s);
}
void reader_console(const char *s,size_t length,const uint8_t *pixels,int cursor) {
    memset(work,255,frameBytes);
    label(16,12,"TRS-80  /  LEVEL II BASIC");
    rect(0,39,800,1);
    for(int i=0;i<6144;++i) if(pixels[i/8]&(1<<(i%8))) {
        int row=i/128;
        rect(16+(i%128)*6,42+row*16/3,6,(row+1)*16/3-row*16/3);
    }
    size_t pos=0;
    for(int i=0;i<1024 && pos<length;++i) {
        unsigned ch=(uint8_t)s[pos++];
        // MicroPython UTF-8 strings can contain BASIC semigraphic characters.
        if(ch>=0xc0 && pos<length) {
            unsigned lead=ch;
            ch &= lead>=0xf0 ? 7 : lead>=0xe0 ? 15 : 31;
            while(pos<length && ((uint8_t)s[pos]&0xc0)==0x80) ch=(ch<<6)|((uint8_t)s[pos++]&63);
        }
        int x=16+(i%64)*12,y=42+(i/64)*16;
        if(ch>=128 && ch<192) {
            for(int b=0;b<6;++b) if(ch&(1<<b))
                rect(x+b%2*6,y+b/2*16/3,6,(b/2+1)*16/3-b/2*16/3);
        } else glyph(x,y,ch);
    }
    if(cursor>=0 && cursor<1024) rect(16+cursor%64*12,56+cursor/64*16,10,2);
}
void reader_desktop(int page,int count) {
    memset(work,255,frameBytes);
    label(16,12,"TRS-80  /  LEVEL II BASIC");
    rect(0,39,800,1);
    // Classic Macintosh window stripes, inset border and two-pixel drop shadow.
    rect(12,48,779,430);
    rect(9,45,780,430);
    rect(11,47,776,426,false);
    for(int y=54;y<78;y+=4) rect(19,y,760,1);
    char title[48];
    snprintf(title,sizeof(title),"Programs  %d / %d",page,max(1,(count+11)/12));
    int width=int(strlen(title))*12+20;
    rect((800-width)/2,50,width,30,false);
    label((800-width)/2+10,58,title);
    rect(11,84,776,1);
    if(!count) label(196,214,"No BASIC programs in /TRS80");
}

void reader_icon(int x,int y,int w,int h,const char *name) {
    using namespace program_icons;
    Kind k=kind(name);
    int left=x+(w-48)/2, top=y+6;
    for(int r=0;r<16;++r)
        for(int c=0;c<16;++c)
            if(pixels[k][r]&(0x8000u>>c)) rect(left+c*3,top+r*3,3,3);
    if(k==Document) {
        char initials[3]={};
        for(int i=0;i<2 && name[i];++i) initials[i]=toupper((unsigned char)name[i]);
        label(left+12,top+20,initials);
    }
    // All shipped stems fit on two lines. Longer personal names elide the middle.
    char caption[31]={};
    if(strlen(name) < sizeof(caption)) strlcpy(caption,name,sizeof(caption));
    else snprintf(caption,sizeof(caption),"%.14s..%.14s",name,name+strlen(name)-14);
    size_t len=strlen(caption), split=min(len,size_t(15));
    if(len>15) {
        // Prefer a word boundary when both caption lines can still fit.
        for(size_t i=split;i>0 && len-i<=15;--i) {
            if(caption[i-1]=='_' || caption[i-1]==' ') {split=i;break;}
        }
    }
    char first[16]={};
    memcpy(first,caption,split);
    label(x+(w-int(split)*12)/2,y+h-46,first);
    if(len>split) label(x+(w-int(len-split)*12)/2,y+h-26,caption+split);
}

void reader_button(int x,int y,int w,int h,const char *s,bool selected) {
    rect(x,y,w,h,false);
    rect(x,y,w,1); rect(x,y,1,h); rect(x+w-1,y,1,h); rect(x,y+h-1,w,1);
    if(selected) {
        rect(x+2,y+2,w-4,3); rect(x+2,y+h-5,w-4,3);
        rect(x+2,y+2,3,h-4); rect(x+w-5,y+2,3,h-4);
    }
    label(x+max(2,(w-int(strlen(s))*12)/2),y+(h-16)/2,s);
}
void reader_present() {
    xSemaphoreTake(frameLock,portMAX_DELAY);
    bool changed=memcmp(work,latest,frameBytes)!=0;
    if(changed) memcpy(latest,work,frameBytes);
    xSemaphoreGive(frameLock);
    if(changed) xTaskNotifyGive(panelTask);
}
static void render(void *) {
    bool first=true;
    int64_t cleanAt=0;
    for(;;) {
        ulTaskNotifyTake(pdTRUE,portMAX_DELAY);
        xSemaphoreTake(frameLock,portMAX_DELAY);
        memcpy(display.getFrameBuffer(),latest,frameBytes);
        xSemaphoreGive(frameLock);
        bool clean=fast && !revision02 && esp_timer_get_time()>=cleanAt;
        display.displayBuffer(first ? EInkDisplay::FULL_REFRESH :
                              clean ? EInkDisplay::HALF_REFRESH : EInkDisplay::FAST_REFRESH);
        if(first || clean) cleanAt=esp_timer_get_time()+60000000;
        if(first) Serial.println("TRS-80 first panel refresh completed");
        first=false;
    }
}
static String path(const char *name) { return String("/TRS80/")+name; }
static bool publish(const String &dest,const void *data,size_t n) {
    if(!SdMan.recoverWrittenFile(dest.c_str())) return false;
    String tmp=dest+".tmp";
    auto f=SdMan.open(tmp.c_str(),O_CREAT|O_WRONLY|O_TRUNC);
    if(!f) return false;
    bool ok=f.write(data,n)==n && f.sync();
    bool closed=f.close();
    return ok && closed && SdMan.replaceFile(tmp.c_str(),dest.c_str()) && SdMan.syncFilesystem();
}
// Upgrade a stock listing in place only if it still matches the previous release.
static bool matchesPrevious(const String &dest,const unsigned char *digest,bool &matches) {
    matches=false;
    auto f=SdMan.open(dest.c_str());
    if(!f) return false;
    unsigned char buf[1024], hash[32];
    mbedtls_sha256_context ctx;
    mbedtls_sha256_init(&ctx);
    int err=mbedtls_sha256_starts(&ctx,0), n=0;
    while(!err && (n=f.read(buf,sizeof(buf)))>0)
        err=mbedtls_sha256_update(&ctx,buf,n);
    if(!err && n==0) err=mbedtls_sha256_finish(&ctx,hash);
    mbedtls_sha256_free(&ctx);
    if(err || n<0) return false;
    matches=memcmp(hash,digest,sizeof(hash))==0;
    return true;
}
bool reader_card() {
    if(sdInitialized) return true;
    if(!SdMan.begin() || !SdMan.ensureDirectoryExists("/TRS80")) return false;
    String marker=path(".library-v2");
    if(!SdMan.exists(marker.c_str())) {
        size_t added=0, updated=0;
        for(const auto &s:seeds) {
            String dest=path(s.name);
            if(!SdMan.recoverWrittenFile(dest.c_str())) return false;
            const bool exists=SdMan.exists(dest.c_str());
            bool install=!exists;
            if(!install && s.previous && !matchesPrevious(dest,s.previous,install)) return false;
            if(install) {
                if(!publish(dest,s.data,s.len)) return false;
                if(exists) ++updated; else ++added;
            }
        }
        if(!publish(marker,"1",1)) return false;
        Serial.printf("TRS-80 SD library: %u added, %u updated\n",unsigned(added),unsigned(updated));
    }
    sdInitialized=true;
    return true;
}
bool reader_exists(const char *name) {
    String dest=path(name);
    return reader_card() && SdMan.recoverWrittenFile(dest.c_str()) && SdMan.exists(dest.c_str());
}
int reader_size(const char *name) {
    if(!reader_exists(name)) return -1;
    auto f=SdMan.open(path(name).c_str());
    return f && f.isFile() && f.fileSize()<=INT_MAX ? int(f.fileSize()) : -1;
}
bool reader_read(const char *name,char *buf,size_t len) {
    auto f=SdMan.open(path(name).c_str());
    return f && f.read(buf,len)==(int)len;
}
bool reader_write(const char *name,const char *buf,size_t len) {
    return reader_card() && publish(path(name),buf,len);
}
bool reader_remove(const char *name) {
    return reader_exists(name) && SdMan.remove(path(name).c_str()) && SdMan.syncFilesystem();
}
bool reader_list(void (*add)(void *,const char *),void *ctx) {
    if(!reader_card()) return false;
    auto dir=SdMan.open("/TRS80");
    if(!dir) return false;
    for(auto f=dir.openNextFile();f;f=dir.openNextFile()) {
        char name[256];
        if(f.isFile() && f.getName(name,sizeof(name)) && name[0]!='.' &&
           !String(name).endsWith(".tmp") && !String(name).endsWith(".bak")) add(ctx,name);
    }
    return true;
}
static void interpreter(void *) {
    void *heap=heap_caps_malloc(5*1024*1024,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    if(heap) reader_start_vm(heap,5*1024*1024,basic_source,board_source);
    Serial.println("TRS-80 interpreter stopped");
    vTaskDelete(nullptr);
}
void setup() {
    BoardConfig::holdPowerRails();
    Serial.begin(115200);
    freeink::applyXteinkDisplayController();
    auto &b=BoardConfig::ACTIVE;
    bool uc=b.displayController==BoardConfig::DisplayController::UC8279;
    revision02=uc && b.displayControllerVariant==2;
    fast=revision02 || (uc && b.displayControllerVariant==0x68);
    display.begin();
    input.begin();
    display.clearScreen();
    if(fast) {
        display.setFastRefreshDiffWindow(true);
        display.setFastRefreshDuScale(40);
        display.setDisplaySpiHz(20000000);
        display.setFastRefreshTuning(0,0x0f);
    }
    bluetooth_begin();
    frameLock=xSemaphoreCreateMutex();
    work=(uint8_t*)ps_malloc(frameBytes);
    latest=(uint8_t*)ps_calloc(1,frameBytes);
    const char *controller=display.getControllerName();
    Serial.printf("TRS-80 %s panel=%s revision=%02x fast=%d\n",b.name,
                  uc ? "UC8279" : (controller ? controller : "default"),b.displayControllerVariant,fast);
    if(!work || !latest || !frameLock || !display.getFrameBuffer() ||
       xTaskCreatePinnedToCore(render,"epaper",8192,nullptr,1,&panelTask,0)!=pdPASS ||
       xTaskCreatePinnedToCore(interpreter,"basic",65536,nullptr,1,nullptr,1)!=pdPASS)
        Serial.println("X4 initialization failed");
}
void loop() {delay(1000);}
