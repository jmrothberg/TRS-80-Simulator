#include <string.h>
#include "ship.h"
#include "compass.h"

typedef unsigned char byte;
#define WIDTH 30
#define ROWS 17
#define REG(addr) (*(volatile byte *)(addr))
enum { ACCEPT=1, BACK=2, SELECT=4, START=8, UP=16, DOWN=32, LEFT=64, RIGHT=128 };

byte row_buffer[32], draw_y, seed;
unsigned prompt_line;
extern const unsigned executing;
#pragma zpsym ("executing")
extern void frame(void), draw_row(void), play(void), send_oam(void);
extern byte pad(void);
char answer[16];
static char nav_course[sizeof answer];
enum { NO_PLOT, SECTOR_PLOT, CHART_PLOT };
static byte previous, page_plot, bridge_has_plot;
static char warp_limit[4];
static byte limit_len;
static byte pages[ROWS][WIDTH], used, line_len, sector_line, record_line, mute_reply;
static char line[120];
#pragma bss-name (push, "MAPRAM")
static byte sector[64], ship_status[4][WIDTH], chart[10][WIDTH];
#pragma bss-name (pop)
static byte sector_chars, first_char, second_char, status_col, chart_rows;

static void capture_state(byte ch)
{
    byte tile;
    if(executing==9760) {
        sector_chars=status_col=0;
        memset(ship_status,0,sizeof ship_status);
    } else if(executing==9770 && ch>=32 && sector_chars<192) {
        switch(sector_chars%3) {
        case 0: first_char=ch; break;
        case 1: second_char=ch; break;
        default:
            tile='.';
            if(first_char=='<') tile=1;
            else if(first_char=='+') tile=2;
            else if(first_char=='>') tile=3;
            else if(second_char=='*') tile=4;
            sector[sector_chars/3]=tile;
        }
        ++sector_chars;
    } else if(executing>=9780 && executing<=9810) {
        if(ch==13) status_col=0;
        else if(ch>=32 && status_col<WIDTH)
            ship_status[(executing-9780)/10][status_col++]=ch;
    }
}

static const char *const commands[] = {"NAV","SRS","LRS","PHA","TOR","SHE","DAM","COM","HELP","XXX"};
static const char *const descriptions[] = {"Set course and warp","Short range sensors","Long range sensors",
    "Fire phasers","Fire photon torpedo","Set shield energy","Damage control","Library computer",
    "Mission instructions","Resign command"};
static const char *const computer[] = {"Galaxy record","Status report","Torpedo data","Base course",
                                       "Calculator","Region names","Exit computer"};
static const char *const numbers[] = {"1","2","3","4","5","6","7","8","9",".","0",",","DEL","OK","-"};
static const char *const yesno[] = {"YES","NO"};

static void blank(void) { memset(row_buffer,0,sizeof row_buffer); }
static void put(byte x, const char *s, byte accent)
{
    while (*s && x < 31) row_buffer[x++] = *s++ | accent;
}
/* OAM has one shadow page in CPU RAM. Use sprites so neighboring contacts can
   have independent colors within one background palette block. */
struct sprite { byte y, tile, palette, x; };
#define SPRITES ((struct sprite *)0x0200)
static byte sprite_count;
static void flush(byte y)
{
    byte i=0, tile, sy=y*8-1, changed=0;
    while(i<sprite_count) {
        if(SPRITES[i].y!=sy) { ++i; continue; }
        --sprite_count;
        SPRITES[i]=SPRITES[sprite_count];
        SPRITES[sprite_count].y=255;
        changed=1;
    }
    for(i=0;i<32;++i) {
        tile=row_buffer[i];
        if(tile==0 || tile>4 || sprite_count>=64) continue;
        SPRITES[sprite_count].y=sy;
        SPRITES[sprite_count].x=i*8;
        SPRITES[sprite_count].tile=tile;
        SPRITES[sprite_count].palette=tile-1;
        ++sprite_count;
        row_buffer[i]=0;
        changed=1;
    }
    draw_y=y; frame(); draw_row();
    if(changed) send_oam();
}
static void caption(byte y, const char *s, byte accent)
{
    blank(); put(1,s,accent); flush(y);
}
static byte press(void)
{
    byte held, fresh;
    do { frame(); ++seed; held=pad(); fresh=held & ~previous; previous=held; } while (!fresh);
    return fresh;
}
static void wait_accept(void) { while (!(press() & (ACCEPT|START))) {} }

static void show_text(void)
{
    byte r;
    for (r=0;r<ROWS;++r) {
        blank();
        if (r<used) memcpy(row_buffer+1,pages[r],WIDTH);
        flush(4+r);
    }
}

static void clear_controls(void)
{
    byte row;
    for(row=21;row<29;++row) caption(row,"",0);
}

/* Keep the last navigation chart the player actually requested. The local
   plot is regenerated from BASIC's Q$ for each new bridge command. */
static void remember_chart_row(const byte *s, byte n)
{
    if(executing==6770 || executing==6720) { chart_rows=0; return; }
    if(executing==4030) {
        if(n>=4 && !memcmp(s,"LONG",4)) chart_rows=0;
    } else if(executing==7550 || executing==7552) {
        chart_rows=0;
        if(executing==7552) {
            memset(chart[0],0,WIDTH);
            memcpy(chart[chart_rows++],"GALACTIC RECORD",15);
        }
    } else if(executing==4230) {
        if(!n || s[0]!=':') return;
    } else if(executing!=7850 || !n) return;
    if(chart_rows<10) {
        memset(chart[chart_rows],0,WIDTH);
        memcpy(chart[chart_rows++],s,n);
    }
}

static void tactical_row(byte row)
{
    byte col;
    blank();
    if(row==0) put(1,"     1 2 3 4 5 6 7 8",0);
    else {
        row_buffer[2]='0'+row;
        for(col=0;col<8;++col) row_buffer[6+2*col]=sector[(row-1)*8+col];
    }
    flush(3+row);
}

static void show_plot(byte navigation)
{
    byte i,y=3,first=0;
    byte plot_rows=(navigation && chart_rows)?chart_rows:(sector_chars==192?9:1);
    byte available=21-y-plot_rows-4;
    if(used>available) {
        caption(3,"",0); show_text(); clear_controls();
        caption(24,"A / START   Continue",128); wait_accept();
        first=used-available;
    }
    if(navigation && chart_rows) {
        for(i=0;i<chart_rows;++i) {
            blank(); memcpy(row_buffer+1,chart[i],WIDTH); flush(y++);
        }
    } else if(sector_chars==192) {
        for(i=0;i<9;++i) tactical_row(i);
        y+=9;
    } else caption(y++,"SHORT RANGE SENSORS OUT",0);
    for(i=0;i<4;++i) {
        blank(); memcpy(row_buffer+1,ship_status[i],WIDTH); flush(y++);
    }
    for(i=first;y<21;++i) {
        blank();
        if(i<used) memcpy(row_buffer+1,pages[i],WIDTH);
        flush(y++);
    }
}

static void add_row(const byte *s, byte n)
{
    remember_chart_row(s,n);
    if (!n && !used) return;
    if (used==ROWS) {
        show_text(); clear_controls(); caption(24,"A / START   Continue",128);
        wait_accept(); used=page_plot=0;
    }
    /* These headings mark the start of the map on this page of BASIC output. */
    if(executing==6770) page_plot=SECTOR_PLOT;
    else if(executing==4030 || executing==7552) page_plot=CHART_PLOT;
    memset(pages[used],0,WIDTH);
    memcpy(pages[used++],s,n);
}

static void finish_line(void)
{
    byte start=0, end, cut, i=0, out=0;
    while (i<line_len) {
        char *p=line+i;
        if (sector_line && i+2<line_len) {
            byte tile=0;
            if (!strncmp(p,"<*>",3)) tile=1;
            else if (!strncmp(p,"+K+",3)) tile=2;
            else if (!strncmp(p,">!<",3)) tile=3;
            else if (!strncmp(p," * ",3)) tile=4;
            /* 5-column row label, then fixed three-character cells + separator. */
            else if (!strncmp(p,"   ",3) && i>=5 && (i-5)%4==0) tile='.';
            if (tile) { line[out++]=tile; i+=3; continue; }
        }
        line[out++]=line[i++];
    }
    if(record_line && out>=27) {
        for(i=3;i<27;++i)
            if(((i-3)/3)%2) line[i]=(byte)line[i]|128;
    }
    while(out && line[out-1]==' ') --out;
    if (!out) add_row((const byte *)"",0);
    while(start<out) {
        end=start+WIDTH;
        if(end>=out) end=out;
        else if(line[end]!=' ') {
            cut=end;
            while(cut>start && line[cut]!=' ') --cut;
            if(cut>start) end=cut;
        }
        add_row((const byte *)line+start,end-start);
        start=end;
        while(start<out && line[start]==' ') ++start;
    }
    line_len=sector_line=record_line=0;
}

void __fastcall__ output(byte ch)
{
    if(executing>=9760 && executing<=9810) { capture_state(ch); return; }
    if (mute_reply) {
        if (ch==13) mute_reply=0;
        return;
    }
    if(executing==2355) {
        if(ch>=32 && limit_len<sizeof warp_limit-1) {
            warp_limit[limit_len++]=ch; warp_limit[limit_len]=0;
        }
        return;
    }
    if(ch==13) { finish_line(); return; }
    if(ch<32 || ch>=127) return;
    if(line_len==sizeof(line)-1) finish_line();
    if(executing==6820 || (executing>=9490 && executing<=9520)) sector_line=1;
    if(executing==7630 || executing==7700) record_line=1;
    line[line_len++]=ch;
}

static byte picker(const char *const *items, byte count, byte cols, byte width, byte mode)
{
    byte selected=0,old=255,last_len=255,len=0,r,c,i,key,rows=(count+cols-1)/cols;
    for (;;) {
        if (selected!=old || len!=last_len) {
            if (mode==1) caption(21,descriptions[selected],128);
            if (mode==2) {
                byte warp = prompt_line==2360;
                blank();
                put(1,warp?"WARP DISTANCE >":"INPUT >",128);
                put(warp?17:10,answer,0);
                flush(21);
            }
            for(r=0;r<rows;++r) {
                if(old!=255 && selected/cols!=r && old/cols!=r) continue;
                blank();
                for(c=0;c<cols;++c) {
                    i=r*cols+c;
                    if(i>=count) break;
                    if(i==selected) row_buffer[1+c*width]='>'|128;
                    put(2+c*width,items[i],i==selected?128:0);
                }
                flush(22+r);
            }
            old=selected; last_len=len;
        }
        key=press();
        if(key&UP) selected=selected>=cols ? selected-cols : selected;
        if(key&DOWN) selected=selected+cols<count ? selected+cols : selected;
        if(key&LEFT) selected=selected ? selected-1 : count-1;
        if(key&RIGHT) selected=selected+1==count ? 0 : selected+1;
        if(mode!=2) { if(key&(ACCEPT|START)) return selected; continue; }
        if((key&START) || ((key&ACCEPT) && selected==13)) {
            if(len) return 0;
        } else if((key&BACK) || ((key&ACCEPT) && selected==12)) {
            if(len) answer[--len]=0;
        } else if(key&ACCEPT && len<sizeof(answer)-2) {
            answer[len++]=items[selected][0]; answer[len]=0;
        }
    }
}

static void number_pad(void)
{
    if(prompt_line==2360) {
        blank();
        put(1,"Course",128);
        put(8,nav_course,0);
        put(23,"Max",0); put(27,warp_limit,128);
        flush(28);
    }
    caption(27,"A type   B erase   START send",0);
    picker(numbers,15,3,9,2);
}

/* headings[] is read from BASIC's own long-range scan diagram at build time. */
static void compass_row(byte row, byte selected)
{
    byte col, cell, x;
    blank();
    for(col=0;col<3;++col) {
        cell=row*3+col;
        x=12+col*3;
        row_buffer[x]=headings[cell] | (selected==cell?128:0);
        if(selected==cell) { row_buffer[x-1]='['|128; row_buffer[x+1]=']'|128; }
    }
    flush(22+row);
}

static void compass(void)
{
    byte x=1,y=1,key,old=255,cell;
    caption(21,prompt_line==2301?"NAV course":"Torpedo course",128);
    caption(26,"A select    B number pad",0);
    for (;;) {
        cell=y*3+x;
        if(cell!=old) {
            if(old==255) { compass_row(0,cell); compass_row(1,cell); compass_row(2,cell); }
            else {
                if(old/3!=y) compass_row(old/3,cell);
                compass_row(y,cell);
            }
            old=cell;
        }
        key=press();
        if(key&BACK) { clear_controls(); number_pad(); return; }
        if((key&UP) && y) --y;
        if((key&DOWN) && y<2) ++y;
        if((key&LEFT) && x) --x;
        if((key&RIGHT) && x<2) ++x;
        cell=y*3+x;
        if((key&(ACCEPT|START)) && cell!=4) {
            answer[0]=headings[cell]; answer[1]=0; return;
        }
    }
}

void choose(void)
{
    byte pick;
    answer[0]=0;
    /* INPUT adds "? " before calling us. The controller labels these prompts. */
    if(prompt_line==2061 || prompt_line==2301 || prompt_line==2360 || prompt_line==4761) {
        if(line[0]=='?' && (line_len==1 || (line_len==2 && line[1]==' '))) line_len=0;
    }
    if(line_len) finish_line();
    if(prompt_line==2061) {
        /* LRS and the galactic record are already captured in chart[]. */
        if(page_plot==CHART_PLOT && chart_rows) used=0;
        bridge_has_plot=(used<=4 || page_plot!=NO_PLOT);
        if(used<=4) show_plot(1);
        else { caption(3,"",0); show_text(); }
    } else if(prompt_line==4371 || prompt_line==4761 || prompt_line==5562) show_plot(0);
    else if(prompt_line==8172 || prompt_line==8201 || (prompt_line==2301 && !bridge_has_plot)) show_plot(1);
    /* NAV retains the upper panel from the bridge through warp entry. */
    else if(prompt_line!=2301 && prompt_line!=2360) { caption(3,"",0); show_text(); }
    clear_controls();
    switch (prompt_line) {
    case 2061:
        blank(); row_buffer[1]=1; put(3,"Enterprise",0);
        row_buffer[17]=2; put(19,"Klingon",0); flush(25);
        blank(); row_buffer[1]=3; put(3,"Starbase",0);
        row_buffer[17]=4; put(19,"Star",0); flush(26);
        caption(27,"D-pad choose   A give order",0);
        pick=picker(commands,10,5,6,1); strcpy(answer,commands[pick]); break;
    case 2301: case 4761:
        compass();
        if(prompt_line==2301) { strcpy(nav_course,answer); limit_len=0; warp_limit[0]=0; }
        break;
    case 7321:
        caption(21,"LIBRARY COMPUTER",128);
        pick=picker(computer,7,2,15,0);
        if(pick==6) strcpy(answer,"-1");
        else { answer[0]='0'+pick; answer[1]=0; }
        break;
    case 5841: case 6331:
        pick=picker(yesno,2,2,12,0);
        strcpy(answer,pick?"N":(prompt_line==6331?"AYE":"Y")); break;
    case 1290: case 9360: case 9450: case 9560: case 9660: case 9740:
        caption(24,"A / START   Continue",128); wait_accept();
        strcpy(answer,"OK"); break;
    default:
        number_pad(); break;
    }
    used=page_plot=0;
    mute_reply=1;
}

void finish(void)
{
    if(line_len) finish_line();
    show_text(); clear_controls(); caption(24,"A / START   New mission",128); wait_accept();
}

int main(void)
{
    byte i;
    static const byte colors[]={0x28,0x16,0x2c,0x30};
    /* Green phosphor text, pale green highlights and amber tactical contacts. */
    frame(); REG(0x2001)=0; REG(0x2006)=0x3f; REG(0x2006)=0;
    REG(0x2007)=0x0f; REG(0x2007)=0x2a; REG(0x2007)=0x39; REG(0x2007)=0x28;
    REG(0x2006)=0x3f; REG(0x2006)=0x10;
    for(i=0;i<4;++i) {
        REG(0x2007)=0x0f; REG(0x2007)=colors[i]; REG(0x2007)=colors[i]; REG(0x2007)=colors[i];
    }
    for(i=0;i<64;++i) SPRITES[i].y=255;
    send_oam();
    REG(0x2005)=0; REG(0x2005)=0; REG(0x2000)=0; REG(0x2001)=0x1e;
    caption(2,"NCC-1701  /  STARFLEET",128);
    caption(6,"S U P E R   S T A R   T R E K",0);
    for (i=0;i<sizeof(ship)/sizeof(ship[0]);++i) {
        blank(); memcpy(row_buffer,ship[i],strlen(ship[i])); flush(10+i);
    }
    caption(16," THE USS ENTERPRISE / NCC-1701",128);
    caption(19,"TRS-80   /   MAY 1978",0);
    caption(22,"A / START   Begin mission",128);
    wait_accept(); clear_controls();
    play();
    return 0;
}
