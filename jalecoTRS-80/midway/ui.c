#include <string.h>
#pragma rodata-name("UI_TEXT")
typedef unsigned char byte;
#define REG(a) (*(volatile byte *)(a))
#define A 1
#define B 2
#define START 8
#define UP 16
#define DOWN 32
#define LEFT 64
#define RIGHT 128
#define CANCEL 255
#define HISTORY 21
#define COLS 30

byte row_buffer[32], draw_y, seed;
unsigned prompt_line;
extern const unsigned executing;
#pragma zpsym ("executing")
extern void frame(void), draw_row(void), play(void);
extern byte pad(void);
char answer[16];

typedef struct { byte x,y,seen,lo,hi,reserved; } Force;
typedef struct {
    byte day,hour,minute,reserved;
    Force force[6];
    byte damage[9],padding[3],deck[4][8],range[3][2];
} Board;
/* display.bas publishes the first 90 bytes at $7D00; the log follows. */
#pragma bss-name(push,"MAPRAM")
static struct { Board board; char log[HISTORY][COLS+1]; } mem;
#pragma bss-name(pop)
#define board mem.board
static byte previous,head,count,unread,length,carrier,task,order;
static char pending[COLS+1];
static const char *const ships[]={"AKAGI","KAGA","SORYU","HIRYU","ENTERPRISE","HORNET","YORKTOWN","MIDWAY","ZUIHO"};
static const char *const short_ship[]={"ENT","HOR","YOR","MID"};
static const char *const groups[]={"CARRIERS","TRANSPORTS","CRUISERS"};
static const char *const kinds[]={"CV","TT","CA"};
static const char *const orders[]={"Course","Arm","Launch","CAP","Clear","Wait hrs","One tick","Help","Reports","Damage"};
static const char *const deck_titles[]={"","ARM STRIKE FROM","LAUNCH STRIKE FROM","SET CAP FOR","CLEAR FLIGHT DECK ON"};
static const char *const codes[]={"T","A","L","CA","CL"};
static const char *const tasks[]={"TF 16","TF 17"};
static const char *const keypad[]={"1","2","3","4","5","6","7","8","9","DEL","0","OK"};
static const char *const compass[]={"315","000","045","270"," * ","090","225","180","135"};
static const char *const degrees[]={"315","0","45","270","","90","225","180","135"};

static void clearrow(void) { memset(row_buffer,0,32); }
static void put(byte x,const char *s,byte color) {
    while(*s && x<=COLS) {
        byte ch=*s++;
        if(color && ch>='a' && ch<='z') ch-=32;
        if(color==1) {
            if(ch>='A' && ch<='Z') ch=128+ch-'A';
            else if(ch>='0' && ch<='9') ch=10+ch-'0';
            else if(ch=='?') ch=20;
        } else ch|=color;
        row_buffer[x++]=ch;
    }
}
static void flush(byte y) { draw_y=y; frame(); draw_row(); clearrow(); }
static void label(byte y,const char *s,byte color) { clearrow();put(1,s,color);flush(y); }
static void clearrows(byte from,byte to) { while(from<=to) label(from++,"",0); }
static byte digits(char *s,unsigned n) {
    byte l=0,j; char tmp;
    do { s[l++]='0'+n%10; n/=10; } while(n);
    for(j=0;j<l/2;++j) {tmp=s[j];s[j]=s[l-1-j];s[l-1-j]=tmp;}
    s[l]=0;return l;
}
static void number(byte x,unsigned n) { char buf[6];digits(buf,n);put(x,buf,0); }
static byte key(void) {
    byte k,f;
    do {frame();++seed;k=pad();f=k&~previous;previous=k;} while(!f);
    return f;
}

static void reports(byte newest) {
    byte start=newest && count>18?count-18:0, i,k,idx;
    for(;;) {
        label(1,"CAMPAIGN REPORTS",128);label(2,"",0);
        for(i=0;i<18;++i) {
            idx=(head+HISTORY-count+start+i)%HISTORY;
            label(3+i,start+i<count?mem.log[idx]:"",0);
        }
        clearrows(21,27);label(27,"L/R pages    A/B return",128);
        k=key();
        if(k&(A|B|START)) return;
        if(k&LEFT) start=start>18?start-18:0;
        if((k&RIGHT) && start+18<count) start+=18;
    }
}
static void store_line(byte n) {
    if(!n) return;
    if(unread==18) {reports(1);label(27,"Resolving campaign...",128);unread=0;}
    memcpy(mem.log[head],pending,n);mem.log[head][n]=0;
    head=(head+1)%HISTORY;if(count<HISTORY) ++count;
    ++unread;
}
void __fastcall__ output(byte ch) {
    byte cut,rest;
    /* BASIC INPUT echoes the answer. Orders and their labels are drawn by C. */
    if(executing==300 || executing==501 || executing==601 || executing==620 ||
       executing==730 || executing==910 || executing==1050) return;
    if(ch==13) {store_line(length);length=0;return;}
    if(ch<32 || ch>126) return;
    if(length==COLS) {
        cut=length;
        if(ch!=' ') while(cut && pending[cut-1]!=' ') --cut;
        if(!cut) cut=length;
        store_line(cut);rest=length-cut;memmove(pending,pending+cut,rest);length=rest;
    }
    if(ch!=' ' || length) pending[length++]=ch;
}
static byte mark(byte f,byte contact) {return f<3?4+contact:f-2;}
static void chart(void) {
    byte y,x,i,n,t,pos,known[6],marks[6],list[6];
    Force *f;
    clearrow();put(1,"MIDWAY",128);put(9,"JUN",0);number(13,board.day);
    row_buffer[17]='0'+board.hour/10;row_buffer[18]='0'+board.hour%10;row_buffer[19]=':';
    row_buffer[20]='0'+board.minute/10;row_buffer[21]='0'+board.minute%10;
    put(24,board.hour<4 || board.hour>19 || (board.hour==19 && board.minute)?"NIGHT":"DAY",128);flush(1);
    put(4,"ABCDEFGHIJKL",128);put(18,"UNIT HDG POS",128);flush(2);
    n=0;
    for(i=0;i<6;++i) {
        known[i]=(i>=3 || board.force[i].seen);marks[i]=mark(i,n);
        if(i<3 && known[i]) list[3+n++]=i;
    }
    list[0]=3;list[1]=4;list[2]=5;
    for(y=0;y<10;++y) {
        if(!y) put(1,"10",0);
        else row_buffer[2]='0'+10-y;
        for(x=1;x<=12;++x) row_buffer[3+x]=8;
        for(i=0;i<6;++i) {
            f=&board.force[i];
            if(known[i] && f->y==10-y && f->x>=1 && f->x<=12) {
                pos=3+f->x;row_buffer[pos]=row_buffer[pos]==8?marks[i]:7;
            }
        }
        if(y<3+n) {
            i=list[y];f=&board.force[i];row_buffer[17]=marks[i];
            put(18,i==3?"TF16":i==4?"TF17":i==5?"MID":f->seen<2?"??":(char *)kinds[i],i<3?1:0);
            if(i!=5) number(23,f->lo+256u*f->hi);
            if(f->x) {row_buffer[27]='A'+f->x-1;number(28,f->y);} else put(27,"OUT",0);
            if(i>=3 && i<5 && f->seen==2) row_buffer[30]='!';
        } else if(y==7) put(17,"! spotted",0);
        else if(y==8) put(17,"+ overlap",0);
        else if(y==9) put(17,"1-3 contacts",0);
        flush(3+y);
    }
    label(13,"NORTH UP    1 square = 100 nm",128);
    label(14,"DECK   CAP  F4F SBD TBD STATE",128);
    for(i=0;i<4;++i) {
        const byte *d=board.deck[i];
        t=board.damage[4+i];put(1,short_ship[i],0);number(8,d[6]);number(13,d[3]);
        number(17,d[4]);number(21,d[5]);
        put(26,t>=100?"LOST":t>=60?"DOWN":d[7]?"ARM":(d[4]+d[5])?"READY":"-",128);
        flush(15+i);
    }
    for(i=0;i<2;++i) {
        pos=(head+HISTORY-2+i)%HISTORY;
        label(19+i,count+i>=2?mem.log[pos]:"",0);
    }
}
static byte move(byte pos,byte k,byte cols,byte size) {
    if((k&UP) && pos>=cols) return pos-cols;
    if((k&DOWN) && pos+cols<size) return pos+cols;
    if((k&LEFT) && pos%cols) return pos-1;
    if((k&RIGHT) && pos%cols<cols-1 && pos+1<size) return pos+1;
    return pos;
}
static void choices(const char *const *items,byte size,byte cols,byte pos,byte top) {
    byte i,w=30/cols,x;
    for(i=0;i<size;++i) {
        x=1+(i%cols)*w;
        if(i==pos) row_buffer[x]='>'|128;
        put(x+1,items[i],i==pos?128:0);
        if(i%cols==cols-1 || i+1==size) flush(top+i/cols);
    }
}
static byte pick(const char *title,const char *const *items,byte size,byte cols) {
    byte pos=0,k,old=255;
    clearrows(21,28);label(21,title,128);label(27,"D-pad choose   A set   B back",0);
    for(;;) {
        if(pos!=old) {choices(items,size,cols,pos,22);old=pos;}
        k=key();if(k&B) return CANCEL;
        pos=move(pos,k,cols,size);if(k&(A|START)) return pos;
    }
}
static void pool(void) {
    const byte *d=board.deck[carrier];
    clearrow();put(1,short_ship[carrier],128);put(5,"POOL F",0);number(11,d[0]);
    put(15,"S",0);number(16,d[1]);put(21,"T",0);number(22,d[2]);flush(20);
}
/* B erases a digit, or goes back when the field is empty. */
static int amount(const char *title,unsigned max) {
    byte pos=0,old=255,k;unsigned v=0;byte len=0;
    clearrows(21,28);label(27,"A digit  B erase  Start enter",128);
    for(;;) {
        if(pos!=old) {
            clearrow();put(1,title,128);if(len) number(24,v);flush(21);
            choices(keypad,12,3,pos,22);old=pos;
        }
        k=key();pos=move(pos,k,3,12);
        if((k&START) || ((k&A) && pos==11)) {if(len) return v;}
        else if((k&B) || ((k&A) && pos==9)) {
            if(!len && (k&B)) return -1;
            if(len) {v/=10;--len;} old=255;
        } else if((k&A) && len<3) {
            unsigned next=v*10+(keypad[pos][0]-'0');
            if(next<=max) {v=next;++len;} else label(26,"Above allowed maximum",0);
            old=255;
        }
    }
}
static int course(void) {
    byte pos=4,old=255,k;
    clearrows(21,28);label(21,task?"TF17 COURSE IN DEGREES":"TF16 COURSE IN DEGREES",128);
    label(26,"D-pad steer   A/Start confirm",0);label(27,"B exact degrees (0-360)",0);
    for(;;) {
        if(old!=pos) {choices(compass,9,3,pos,22);old=pos;}
        k=key();pos=move(pos,k,3,9);
        if(k&B) return amount("COURSE 0-360",360);
        if((k&(A|START)) && pos!=4) {strcpy(answer,degrees[pos]);return 0;}
    }
}

/* One idea per page, kept within the 30-column safe area. */
static const char *const guide[][9]={
 {"FIRST ORDERS","June 1942. Defend Midway.","TF16: Enterprise and Hornet.","TF17: Yorktown. Midway has","its own air wing.","Try CAP on Enterprise, arm a","strike, then choose One tick.","Time waits while you plan.",0},
 {"1. ARM YOUR STRIKE","Orders > Arm > Enterprise.","Try 5 F4F, 20 SBD, 6 TBD.","A types each digit. Press","Start after each plane count.","Take at least one bomber.","CAP stays home on defense.","Choose One tick. Look for","READY on the ENT deck row."},
 {"2. CLOSE TO LAUNCH RANGE","Find a red contact on the map.","CV means enemy carriers.","Each square spans 100 nm.","If far away, choose Course.","For Enterprise, steer TF16","toward the contact. Use One","tick to move and scout again.","Launch range is 200 nm."},
 {"3. LAUNCH AT A CONTACT","Orders > Launch > Enterprise.","Use the same deck you armed.","With several contacts, pick","one within 200 nm. Press A.","With one contact, the game","selects it for you. Look for","ENTERPRISE STRIKE LAUNCHED!","The planes are now airborne."},
 {"4. WATCH THE ATTACK","Choose One tick until you see","the attack in Reports. Crews","find the target and attack","automatically. Another tick","can bring the survivors home.","Watch for STRIKE LANDING ON","ENTERPRISE. Returning planes","go back into the pool."},
 {"WHEN LAUNCH IS REFUSED","NO TARGETS: let scouts search","in daylight. NO STRIKE READY:","arm bombers and take One tick.","OUT OF RANGE: steer closer.","Attacks must arrive between","04:00 and 19:00. Carriers need","daylight to recover aircraft.","Midway can land them later."},
 {"READ THE CHART","North is up. Each square spans","100 nautical miles. Match each","mark to its ID and position","on the right. A plus means","forces share that square.","! means scouts found your TF.","HDG is course in degrees.",0},
 {"FIND THE ENEMY","Red 1-3 are current targets.","?? is an unidentified contact.","CV carriers / TT transports","CA cruisers. A contact number","can change after a scout pass.","Scouts work 04:00-19:00.","N 0 / E 90 / S 180 / W 270.",0},
 {"READ THE DECK BOARD","CAP fighters defend overhead.","F4F fighters escort a strike.","SBD dive bombers attack ships.","TBDs carry torpedoes.","Deck numbers are planes armed.","POOL shows planes available.","DOWN at 60%, LOST at 100%.",0},
 {"FLIGHT DECK TACTICS","Try 5 CAP fighters per deck.","SBDs score hits more often","than US torpedo bombers.","Armed planes can explode if","their flight deck takes a hit.","Scout, close the range, then","launch while daylight lasts.",0},
 {"WIN THE CAMPAIGN","Protect the island and disable","the enemy carriers. Steaming","east past the withdrawal line","can also end the campaign once","strikes are home. Damage and","aircraft losses affect points.","Read Reports for the verdict.",0}
};
static void help(void) {
    byte p=0,i,k;
    for(;;) {
        clearrows(1,28);label(3,guide[p][0],128);
        for(i=1;i<9 && guide[p][i];++i) label(4+i*2,guide[p][i],0);
        put(1,"FIELD GUIDE",128);number(14,p+1);put(17,"/",0);number(19,sizeof guide / sizeof guide[0]);flush(1);
        label(26,"Left/Right pages   B return",128);label(27,"A next",0);
        k=key();if(k&B) return;
        if((k&LEFT) && p) --p;
        if(k&(RIGHT|A|START)) {if(++p==sizeof guide / sizeof guide[0]) return;}
    }
}
static void damage(void) {
    byte i,d;
    clearrows(1,28);label(1,"DAMAGE REPORT",128);label(3,"SHIP / AIRFIELD     DAMAGE",0);
    for(i=0;i<9;++i) {
        d=board.damage[i];put(1,ships[i],i<4 || i==8?1:0);number(15,d);put(18,"%",0);
        put(21,d>=100?(i==7?"DESTROYED":"SUNK"):d>=60?"HEAVY":d?"LIGHT":"NONE",128);flush(5+i*2);
    }
    label(26,"60% disabled    100% lost",0);label(27,"A/B return",128);
    while(!(key()&(A|B|START))) {}
}
static void command(void) {
    byte n;
    if(unread>2) reports(1);
    unread=0;
    for(;;) {
        chart();
        n=pick("ORDERS",orders,10,3);
        if(n==CANCEL) continue;
        if(n<5) {order=n;strcpy(answer,codes[n]);return;}
        if(n==5) {
            int v=amount("WAIT HOURS 1-9",9);
            if(v>0) {digits(answer,v);break;}
        } else if(n==6) {strcpy(answer,"0");break;}
        else if(n==7) help();
        else if(n==8) reports(1);
        else damage();
    }
    clearrows(21,28);label(22,"Time advancing...",128);
}
static void arm(void) {
    const byte *d=board.deck[carrier];
    static const char *const titles[]={"F4F ESCORT","SBD BOMBERS","TBD BOMBERS"};
    byte i,n=0;int v;
    for(i=0;i<3;++i) {
        pool();v=amount(titles[i],d[i]);
        if(v<0) {strcpy(answer,"-1,0,0");return;}
        if(i) answer[n++]=',';
        n+=digits(answer+n,v);
    }
}
static void target(void) {
    const char *names[3];char labels[3][26];
    byte i,n=0,p;
    for(i=0;i<3;++i) if(board.force[i].seen) {
        labels[n][0]='1'+n;labels[n][1]=' ';strcpy(labels[n]+2,board.force[i].seen<2?"UNKNOWN":(char *)groups[i]);
        strcat(labels[n],"  ");
        digits(labels[n]+strlen(labels[n]),board.range[i][0]+256u*board.range[i][1]);
        strcat(labels[n]," nm");
        names[n]=labels[n];++n;
    }
    p=pick("LAUNCH AT CONTACT",names,n,1);digits(answer,p==CANCEL?0:p+1);
}
void choose(void) {
    byte p;int v;
    answer[0]=0;
    switch(prompt_line) {
    case 300: command();break;
    case 501:
        p=pick(deck_titles[order],ships+4,4,2);
        if(p==CANCEL) strcpy(answer,"X");
        else {carrier=p;answer[0]="EHYM"[p];answer[1]=0;pool();}
        break;
    case 601:
        p=pick("CHANGE COURSE",tasks,2,2);
        if(p==CANCEL) strcpy(answer,"X");else {task=p;strcpy(answer,p?"17":"16");}
        break;
    case 620:
        v=course();if(!answer[0]) {if(v<0) strcpy(answer,"-1");else digits(answer,v);}break;
    case 730: arm();break;
    case 910:
        pool();v=amount("CAP FIGHTERS",255);
        if(v<0) strcpy(answer,"-1");else digits(answer,v);break;
    case 1050: target();break;
    }
}
void finish(void) {
    if(length) {store_line(length);length=0;}
    unread=0;
    for(;;) {
        reports(1);clearrows(21,28);
        label(24,"Start new campaign?",128);label(26,"Start new    B review score",0);
        if(key()&START) return;
    }
}
int main(void) {
    byte i,j,k;
    static const byte colors[]={0x0f,0x2a,0x2c,0x26};
    memset(&mem,0,sizeof mem);
    frame();REG(0x2001)=0;REG(0x2006)=0x3f;REG(0x2006)=0;
    for(i=0;i<4;++i) REG(0x2007)=colors[i];
    REG(0x2005)=0;REG(0x2005)=0;REG(0x2001)=0x0a;
    for(;;) {
        clearrows(1,28);label(3,"PACIFIC OCEAN    JUNE 1942",128);label(6,"MIDWAY CAMPAIGN",0);
        for(i=0;i<3;++i) {
            for(j=0;j<10;++j) row_buffer[10+j]=224+i*10+j;
            flush(9+i);
        }
        label(15,"Command the US carrier forces.",0);label(17,"Defend Midway Island.",0);
        label(22,"A / Start   Begin campaign",128);label(24,"B           Field guide",0);
        k=key();if(k&(A|START)) break;if(k&B) help();
    }
    clearrows(1,28);label(12,"Plotting initial positions...",128);
    play();return 0;
}
