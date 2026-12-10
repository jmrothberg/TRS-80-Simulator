#pragma once
#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
#ifdef __cplusplus
extern "C" {
#endif
uint32_t reader_ms(void);
uint32_t reader_random(void);
void reader_idle(void);
int reader_rx(void);
bool reader_classic(void);
void reader_bluetooth(int action,char *status,char *selection);
void reader_tx(const char *p, size_t n);
int reader_touch(void);
void reader_console(const char *text, size_t length, const uint8_t *pixels, int cursor);
void reader_desktop(int page,int total);
void reader_icon(int x,int y,int w,int h,const char *name);
void reader_button(int x,int y,int w,int h,const char *label,bool selected);
void reader_present(void);
bool reader_card(void);
bool reader_exists(const char *name);
bool reader_remove(const char *name);
int reader_size(const char *name);
bool reader_read(const char *name, char *data, size_t length);
bool reader_write(const char *name, const char *data, size_t length);
bool reader_list(void (*add)(void *,const char *), void *ctx);
void reader_start_vm(void *heap,size_t size,const char *basic,const char *board);
#ifdef __cplusplus
}
#endif
