/* Ayaz programlama dili - ortak tipler */
#ifndef AYAZ_H
#define AYAZ_H

#define _CRT_SECURE_NO_WARNINGS
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

/* ---- Değerler (NaN kutulama) ---- */
typedef uint64_t Value;
typedef struct Obj Obj;

#define QNAN      0x7ffc000000000000ULL
#define SIGN_BIT  0x8000000000000000ULL
#define VAL_NIL   (QNAN | 1)
#define VAL_FALSE (QNAN | 2)
#define VAL_TRUE  (QNAN | 3)
#define VAL_UNDEF (QNAN | 4)

#define IS_NUM(v)   (((v) & QNAN) != QNAN)
#define IS_OBJ(v)   (((v) & (QNAN | SIGN_BIT)) == (QNAN | SIGN_BIT))
#define IS_BOOL(v)  ((v) == VAL_TRUE || (v) == VAL_FALSE)
#define AS_OBJ(v)   ((Obj *)(uintptr_t)((v) & ~(QNAN | SIGN_BIT)))
#define OBJ_VAL(o)  ((Value)(SIGN_BIT | QNAN | (uint64_t)(uintptr_t)(o)))
#define BOOL_VAL(b) ((b) ? VAL_TRUE : VAL_FALSE)
#define FALSY(v)    ((v) == VAL_NIL || (v) == VAL_FALSE)

static inline double AS_NUM(Value v) { double d; memcpy(&d, &v, 8); return d; }
static inline Value NUM_VAL(double d) {
  Value v; memcpy(&v, &d, 8);
  if (d != d) v = 0x7ff8000000000000ULL;
  return v;
}

/* ---- Nesneler ---- */
typedef enum {
  O_STR, O_FUNC, O_NATIVE, O_CLOSURE, O_UPVAL, O_CLASS, O_INSTANCE,
  O_BOUND, O_LIST, O_MAP, O_MODULE
} ObjType;

struct Obj { uint8_t type; uint8_t marked; Obj *next; };

typedef struct { Value key, val; } Entry;
typedef struct {
  Entry *entries;       /* ekleme sırasını korur */
  int *index;           /* karma dizini */
  int used, live, cap;  /* cap: dizin boyu (2'nin kuvveti) */
} Table;

typedef struct { Obj obj; int len, cplen; uint32_t hash; char chars[]; } ObjStr;

typedef struct {
  Obj obj;
  Table names;          /* ad -> sıra numarası */
  Value *slots;
  ObjStr **slot_names;
  uint8_t *is_const;
  int count, cap;
  ObjStr *name, *dir;
} ObjModule;

typedef struct {
  Obj obj;
  uint8_t *code; int *lines; int len, cap;
  Value *consts; int nconst, ccap;
  int arity, nupvals, max_stack;
  ObjStr *name;
  ObjModule *module;
} ObjFunc;

typedef int (*NativeFn)(int argc, Value *argv, Value *result);
typedef struct { Obj obj; NativeFn fn; int arity; bool external; ObjStr *name; } ObjNative;
typedef struct ObjUpval { Obj obj; Value *location; Value closed; struct ObjUpval *next; } ObjUpval;
typedef struct { Obj obj; ObjFunc *fn; ObjUpval *upvals[]; } ObjClosure;
typedef struct { Obj obj; ObjStr *name; Table methods; } ObjClass;
typedef struct { Obj obj; ObjClass *klass; Table fields; } ObjInstance;
typedef struct { Obj obj; Value receiver; Value method; } ObjBound;
typedef struct { Obj obj; Value *items; int count, cap; } ObjList;
typedef struct { Obj obj; Table table; } ObjMap;

#define IS_TYPE(v, t) (IS_OBJ(v) && AS_OBJ(v)->type == (t))
#define IS_STR(v)     IS_TYPE(v, O_STR)
#define AS_STR(v)     ((ObjStr *)AS_OBJ(v))
#define AS_CSTR(v)    (AS_STR(v)->chars)
#define AS_LIST(v)    ((ObjList *)AS_OBJ(v))
#define AS_MAP(v)     ((ObjMap *)AS_OBJ(v))

/* ---- Bayt kodu ---- */
#define OPCODES(X) \
  X(CONST) X(NIL) X(TRUE) X(FALSE) X(POP) X(DUP) X(DUP2) X(ECHO) \
  X(GETL) X(SETL) X(GETG) X(SETG) X(DEFG) X(GETU) X(SETU) \
  X(GETPROP) X(SETPROP) X(GETIDX) X(SETIDX) \
  X(EQ) X(NE) X(LT) X(LE) X(GT) X(GE) X(ADD) X(SUB) X(MUL) X(DIV) X(MOD) X(POW) \
  X(ADDK) X(SUBK) X(NEG) X(NOT) X(IN) \
  X(JMP) X(JF) X(JF_KEEP) X(JT_KEEP) X(LOOP) X(CALL) X(INVOKE) X(SUPER_INVOKE) \
  X(CLOSURE) X(CLOSE) X(RET) X(CLASS) X(INHERIT) X(METHOD) \
  X(LIST) X(MAP) X(RANGE) X(TOSTR) X(FORRANGE) X(FORITER) \
  X(TRY) X(ENDTRY) X(THROW) X(IMPORT)

typedef enum {
#define X(n) OP_##n,
  OPCODES(X)
#undef X
} OpCode;

/* ---- Sanal makine ---- */
#define STACK_MAX  (1 << 18)
#define FRAMES_MAX 8000
#define TRY_MAX    512

typedef struct { ObjClosure *closure; uint8_t *ip; Value *slots; } Frame;
typedef struct { int frame_count; uint8_t *ip; Value *sp; } Handler;

typedef struct {
  Value *stack, *sp;
  Frame frames[FRAMES_MAX]; int frame_count;
  Handler handlers[TRY_MAX]; int handler_count;
  ObjUpval *open_upvals;
  Table strings, modules, builtins;
  Table str_methods, list_methods, map_methods;
  Table pins;        /* eklentinin elindeki nesneler: toplanmasınlar */
  int ext_depth;     /* iç içe çalışan eklenti işlevi sayısı */
  ObjStr *s_init;
  Value error; bool has_error; char trace[2048];
  Obj *objects;
  size_t bytes, next_gc; bool gc_pending;
  int argc; char **argv;
  bool repl;
} VM;

extern VM vm;

/* object.c */
void *mem_resize(void *p, size_t old, size_t size);
ObjStr *str_copy(const char *s, int len);
ObjStr *str_cstr(const char *s);
Obj *obj_alloc(size_t size, ObjType type);
ObjList *list_new(void);
void list_push(ObjList *l, Value v);
ObjMap *map_new(void);
ObjModule *module_new(const char *name, const char *dir);
int module_slot(ObjModule *m, ObjStr *name);
void module_define(ObjModule *m, const char *name, Value v);
ObjFunc *func_new(ObjModule *m);
void native_add(Table *t, const char *name, NativeFn fn, int arity);
bool table_get(Table *t, Value key, Value *out);
void table_set(Table *t, Value key, Value val);
bool table_delete(Table *t, Value key);
void table_free(Table *t);
void gc_collect(void);

/* vm.c / runtime.c */
void vm_init(void);
int vm_interpret(ObjFunc *fn);
bool vm_call(Value callee, int argc, Value *argv, Value *result);
int vm_error(const char *fmt, ...);
bool vm_import(ObjStr *path, ObjModule *from, Value *result);
void vm_report(void);
ObjStr *value_to_str(Value v);
const char *type_name(Value v);
bool values_equal(Value a, Value b);

/* modules.c */
bool module_resolve(const char *path, const char *dir, char *out, int size);

/* package.c: tek dosyalık programlar */
bool package_open(void);
bool package_find(const char *from, const char *path, const char **key, const char **source);
int package_run(void);
int package_build(const char *source, const char *output, const char *stub);

/* compiler.c */
ObjFunc *compile(const char *source, ObjModule *module, bool *incomplete);

/* kitaplıklar */
void builtins_init(void);
void methods_init(void);
bool stdlib_load(ObjModule *m, const char *name);
bool extension_load(ObjModule *m, const char *path);

/* platform.c */
void platform_init(int *argc, char ***argv);
FILE *file_open(const char *path, const char *mode);
char *file_read(const char *path, size_t *len);
bool console_read_line(char *buf, int size);
double clock_seconds(void);
void full_path(const char *path, char *out, int size);
void exe_dir(char *out, int size);
void exe_path(char *out, int size);
void make_executable(const char *path);
void *library_open(const char *path);
void *library_symbol(void *lib, const char *name);
bool file_remove(const char *path);

#endif
