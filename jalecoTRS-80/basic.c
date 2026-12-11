#include <string.h>
#include <stdlib.h>
#include "hello.h"

typedef unsigned char byte;
#define WIDTH 28
#define HISTORY 9
#define MAX_INPUT 56
#define MAX_LINES 8

static char history[HISTORY][WIDTH + 1];
static byte next_row;
static char input[MAX_INPUT + 1];
static byte length;
struct line { unsigned number; char body[MAX_INPUT + 1]; };
static struct line program[MAX_LINES];
static byte count;
static byte dirty[30], key_x, key_y;
static const char *const keys[] = {"1234567890", "QWERTYUIOP", "ASDFGHJKL\"", "ZXCVBNM?.!"};
static const char *const actions[] = {"SPACE", "LIST", "RUN", "ENTER"};
byte row_buffer[32], draw_y;
extern void frame(void), draw_row(void);
extern byte pad(void);

static void log_text(const char *s)
{
    byte n;
    do {
        n = 0;
        while (*s && n < WIDTH) history[next_row][n++] = *s++;
        history[next_row][n] = 0;
        if (++next_row == HISTORY) next_row = 0;
    } while (*s);
    memset(dirty + 4, 1, HISTORY);
}

static const char *spaces(const char *s)
{
    while (*s == ' ') ++s;
    return s;
}

static byte digit(char c) { return c >= '0' && c <= '9'; }

static const char *keyword(const char *s, const char *word)
{
    while (*word && *word == *s) { ++s; ++word; }
    if (*word || (*s && *s != ' ' && *s != '"')) return 0;
    return spaces(s);
}

static byte statement(const char *s)
{
    const char *text;
    byte n;
    char value[MAX_INPUT + 1];
    if (keyword(s, "REM")) return 1;
    text = *s == '?' ? spaces(s + 1) : keyword(s, "PRINT");
    if (text) {
        n = 0;
        if (*text == '"') {
            ++text;
            while (*text && *text != '"') value[n++] = *text++;
            if (*text++ != '"') goto syntax;
        } else {
            while (digit(*text)) value[n++] = *text++;
        }
        if (*spaces(text)) goto syntax;
        value[n] = 0;
        log_text(value);
        return 1;
    }
syntax:
    log_text("?SYNTAX ERROR");
    return 0;
}

static void run_program(void)
{
    byte i;
    for (i = 0; i < count; ++i)
        if (!statement(program[i].body)) break;
    log_text("READY");
}

static void list_program(void)
{
    byte i;
    char line[MAX_INPUT + 8];
    for (i = 0; i < count; ++i) {
        utoa(program[i].number, line, 10);
        strcat(line, " ");
        strcat(line, program[i].body);
        log_text(line);
    }
}

static void store_line(const char *s)
{
    unsigned number = 0;
    byte i = 0, j;
    while (digit(*s)) {
        if (number > 6553 || (number == 6553 && *s > '5')) {
            log_text("?LINE NUMBER");
            return;
        }
        number = number * 10 + (*s++ - '0');
    }
    s = spaces(s);
    while (i < count && program[i].number < number) ++i;
    if (i < count && program[i].number == number) {
        if (!*s) {
            --count;
            for (j = i; j < count; ++j) program[j] = program[j+1];
            return;
        }
    } else {
        if (!*s) return;
        if (count == MAX_LINES) { log_text("?PROGRAM FULL"); return; }
        for (j = count; j > i; --j) program[j] = program[j-1];
        ++count;
    }
    program[i].number = number;
    strcpy(program[i].body, s);
}

static void submit(void)
{
    const char *s = spaces(input);
    if (!*s) return;
    log_text(input);
    if (digit(*s)) store_line(s);
    else if (!strcmp(s, "LIST")) list_program();
    else if (!strcmp(s, "RUN")) run_program();
    else if (!strcmp(s, "NEW")) { count = 0; log_text("READY"); }
    else statement(s);
    length = 0;
    input[0] = 0;
    dirty[14] = dirty[15] = 1;
}

static void type_char(char c)
{
    if (length == MAX_INPUT) { log_text("?LINE FULL"); return; }
    input[length++] = c;
    input[length] = 0;
    dirty[14] = dirty[15] = 1;
}

static byte keyboard_row(void) { return 17 + key_y * 2; }

static void handle(byte buttons)
{
    byte old_y = key_y;
    if (buttons & 16) key_y = key_y ? key_y - 1 : 4;
    if (buttons & 32) key_y = key_y == 4 ? 0 : key_y + 1;
    if (old_y != 4 && key_y == 4) key_x = key_x * 4 / 10;
    if (old_y == 4 && key_y != 4) key_x = key_x * 10 / 4;
    {
        byte last = key_y == 4 ? 3 : 9;
        if (buttons & 64) key_x = key_x ? key_x - 1 : last;
        if (buttons & 128) key_x = key_x == last ? 0 : key_x + 1;
    }
    dirty[17 + old_y * 2] = dirty[keyboard_row()] = 1;
    if (buttons & 8) submit();
    else if (buttons & 2) {
        if (length) input[--length] = 0;
        dirty[14] = dirty[15] = 1;
    } else if (buttons & 4) type_char(' ');
    else if (buttons & 1) {
        if (key_y < 4) type_char(keys[key_y][key_x]);
        else if (key_x == 0) type_char(' ');
        else if (key_x == 1) list_program();
        else if (key_x == 2) run_program();
        else submit();
    }
}

static void label(byte x, const char *s, byte invert)
{
    while (*s) row_buffer[x++] = (byte)*s++ | invert;
}

static void compose(byte y)
{
    byte i, start, col, selected;
    char c;
    memset(row_buffer, ' ', 32);
    if (y == 2) label(2, "TRS-80 BASIC", 0);
    else if (y >= 4 && y < 4 + HISTORY)
        label(2, history[(next_row + y - 4) % HISTORY], 0);
    else if (y == 14 || y == 15) {
        start = y == 14 ? 0 : WIDTH;
        if (y == 14) row_buffer[1] = '>';
        for (i = 0; i < WIDTH; ++i) {
            col = start + i;
            c = col < length ? input[col] : ' ';
            row_buffer[2+i] = col == length ? '_' : c;
        }
    } else if (y >= 17 && y <= 23 && (y & 1)) {
        start = (y - 17) / 2;
        for (i = 0; i < 10; ++i) {
            selected = start == key_y && i == key_x ? 128 : 0;
            row_buffer[2 + i * 3] = keys[start][i] | selected;
        }
    } else if (y == 25) {
        for (i = 0; i < 4; ++i)
            label(2 + i * 7, actions[i], key_y == 4 && key_x == i ? 128 : 0);
    } else if (y == 27) label(2, "A TYPE  B ERASE  START ENTER", 0);
}

int main(void)
{
    byte i, held, pressed, previous = 0;
    for (i = 0; i < sizeof(hello) / sizeof(hello[0]); ++i) store_line(hello[i]);
    run_program();
    memset(dirty, 1, sizeof(dirty));
    for (;;) {
        for (draw_y = 0; draw_y < 30 && !dirty[draw_y]; ++draw_y) {}
        if (draw_y < 30) compose(draw_y);
        frame();
        if (draw_y < 30) { draw_row(); dirty[draw_y] = 0; }
        held = pad();
        pressed = held & ~previous;
        previous = held;
        if (pressed) handle(pressed);
    }
    return 0;
}
