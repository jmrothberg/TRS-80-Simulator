#include "board.h"
#include "py/runtime.h"
#include "py/stackctrl.h"
#include "py/objmodule.h"
#include "port/micropython_embed.h"
#include <string.h>

static mp_obj_t ticks(void) {return mp_obj_new_int_from_uint(reader_ms() & 0x3fffffff);}
static mp_obj_t elapsed(mp_obj_t a,mp_obj_t b) {
    unsigned delta = mp_obj_get_int(a) - mp_obj_get_int(b);
    return mp_obj_new_int((int)((delta + 0x20000000u) & 0x3fffffff) - 0x20000000);
}
static mp_obj_t idle(void) {reader_idle(); return mp_const_none;}
static mp_obj_t rx(void) {return MP_OBJ_NEW_SMALL_INT(reader_rx());}
static mp_obj_t tx(mp_obj_t o) {
    size_t n;
    const char *s=mp_obj_str_get_data(o,&n);
    reader_tx(s,n);
    return mp_const_none;
}
static mp_obj_t touch(void) {return mp_obj_new_int(reader_touch());}
static mp_obj_t console(mp_obj_t text,mp_obj_t pixels,mp_obj_t cur) {
    size_t n;
    const char *s=mp_obj_str_get_data(text,&n);
    mp_buffer_info_t buf;
    mp_get_buffer_raise(pixels,&buf,MP_BUFFER_READ);
    if (buf.len != 768) mp_raise_ValueError(MP_ERROR_TEXT("graphics size"));
    reader_console(s,n,buf.buf,mp_obj_get_int(cur));
    return mp_const_none;
}
static mp_obj_t desktop(mp_obj_t page,mp_obj_t total) {
    reader_desktop(mp_obj_get_int(page),mp_obj_get_int(total));
    return mp_const_none;
}
static mp_obj_t icon(size_t n,const mp_obj_t *a) {
    reader_icon(mp_obj_get_int(a[0]),mp_obj_get_int(a[1]),mp_obj_get_int(a[2]),
                mp_obj_get_int(a[3]),mp_obj_str_get_str(a[4]));
    return mp_const_none;
}
static mp_obj_t button(size_t n,const mp_obj_t *a) {
    reader_button(mp_obj_get_int(a[0]),mp_obj_get_int(a[1]),mp_obj_get_int(a[2]),
                  mp_obj_get_int(a[3]),mp_obj_str_get_str(a[4]),mp_obj_is_true(a[5]));
    return mp_const_none;
}
static mp_obj_t present(void) {reader_present(); return mp_const_none;}
static mp_obj_t classic(void) {return mp_obj_new_bool(reader_classic());}
static mp_obj_t bluetooth(mp_obj_t action) {
    char status[72],selection[48];
    reader_bluetooth(mp_obj_get_int(action),status,selection);
    mp_obj_t fields[]={mp_obj_new_str(status,strlen(status)),mp_obj_new_str(selection,strlen(selection))};
    return mp_obj_new_tuple(2,fields);
}
static mp_obj_t card(void) {return mp_obj_new_bool(reader_card());}
static void sd_error(void) {mp_raise_ValueError(MP_ERROR_TEXT("SD unavailable or file operation failed"));}
static mp_obj_t exists(mp_obj_t a) {
    if(!reader_card()) sd_error();
    return mp_obj_new_bool(reader_exists(mp_obj_str_get_str(a)));
}
static mp_obj_t remove_file(mp_obj_t a) {
    if(!reader_remove(mp_obj_str_get_str(a))) sd_error();
    return mp_const_none;
}
static mp_obj_t read_file(mp_obj_t a) {
    const char *name=mp_obj_str_get_str(a);
    int n=reader_size(name);
    if(n<0) sd_error();
    vstr_t v;
    vstr_init_len(&v,n);
    if(!reader_read(name,v.buf,n)) {vstr_clear(&v); sd_error();}
    return mp_obj_new_str_from_vstr(&v);
}
static mp_obj_t write_file(mp_obj_t a,mp_obj_t b) {
    size_t n;
    const char *p=mp_obj_str_get_data(b,&n);
    if(!reader_write(mp_obj_str_get_str(a),p,n)) sd_error();
    return mp_const_none;
}
static void add_file(void *list,const char *name) {
    mp_obj_list_append(list,mp_obj_new_str(name,strlen(name)));
}
static mp_obj_t files(void) {
    mp_obj_t list=mp_obj_new_list(0,NULL);
    if(!reader_list(add_file,list)) sd_error();
    return list;
}
static mp_obj_t rand_unit(void) {return mp_obj_new_float(reader_random()/4294967296.0);}
static mp_obj_t randint(mp_obj_t a,mp_obj_t b) {
    int64_t low=mp_obj_get_int(a), span=(int64_t)mp_obj_get_int(b)-low+1;
    if(span<=0) mp_raise_ValueError(MP_ERROR_TEXT("random range"));
    return mp_obj_new_int_from_ll(low+(reader_random()%span));
}
static mp_obj_t seed(void) {return mp_const_none;}
#define FN0(f) static MP_DEFINE_CONST_FUN_OBJ_0(f##_obj,f)
#define FN1(f) static MP_DEFINE_CONST_FUN_OBJ_1(f##_obj,f)
#define FN2(f) static MP_DEFINE_CONST_FUN_OBJ_2(f##_obj,f)
FN0(ticks); FN2(elapsed); FN0(idle); FN0(rx); FN1(tx); FN0(touch);
static MP_DEFINE_CONST_FUN_OBJ_3(console_obj,console);
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(button_obj,6,6,button);
FN2(desktop);
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(icon_obj,5,5,icon);
FN0(present); FN0(card); FN1(exists); FN1(remove_file); FN1(read_file); FN2(write_file);
FN0(classic); FN1(bluetooth); FN0(files); FN0(rand_unit); FN2(randint); FN0(seed);

static void enter_module(const char *name) {
    mp_obj_module_t *m=MP_OBJ_TO_PTR(mp_obj_new_module(qstr_from_str(name)));
    mp_globals_set(m->globals);
    mp_locals_set(m->globals);
}
#define BIND(key, f) mp_store_global(qstr_from_str(key),MP_OBJ_FROM_PTR(&f##_obj))
void reader_start_vm(void *heap,size_t size,const char *basic,const char *board) {
    volatile uintptr_t stack_top=0;
    mp_embed_init(heap,size,(void *)&stack_top);
    mp_stack_set_limit(54*1024);
    enter_module("time"); BIND("ticks_ms",ticks); BIND("ticks_diff",elapsed);
    enter_module("random"); BIND("random",rand_unit); BIND("randint",randint); BIND("seed",seed);
    enter_module("os");
    enter_module("_reader");
    BIND("ticks_ms",ticks); BIND("elapsed",elapsed); BIND("idle",idle);
    BIND("classic",classic); BIND("bluetooth",bluetooth);
    BIND("rx",rx); BIND("tx",tx); BIND("touch",touch); BIND("console",console);
    BIND("desktop",desktop); BIND("icon",icon);
    BIND("button",button); BIND("present",present); BIND("card",card); BIND("exists",exists);
    BIND("read",read_file); BIND("write",write_file); BIND("remove",remove_file); BIND("files",files);
    enter_module("basic"); mp_embed_exec_str(basic);
    enter_module("microtrs_hw"); mp_embed_exec_str(board);
    mp_embed_exec_str("start()");
    mp_embed_deinit();
}
