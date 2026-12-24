/* DLL eklentilerini yükleme */
#include "ayaz.h"
#include "../include/ayaz_eklenti.h"

/* Eklentiye verilen her nesne, eklenti çağrısı bitene kadar korunur:
   geri çağrılan Ayaz kodu çöp toplayıcıyı çalıştırabilir. */
static Value pin(Value v) {
  if (IS_OBJ(v) && vm.ext_depth) table_set(&vm.pins, v, VAL_NIL);
  return v;
}

static void add(AyazModul m, const char *name, AyazIslev fn, int arity) {
  Table t = {0};
  Value v;
  native_add(&t, name, (NativeFn)fn, arity);
  table_get(&t, OBJ_VAL(str_cstr(name)), &v);
  ((ObjNative *)AS_OBJ(v))->external = true;
  module_define((ObjModule *)m, name, v);
  table_free(&t);
}
static int is_num(AyazDeger d) { return IS_NUM(d); }
static int is_str(AyazDeger d) { return IS_STR(d); }
static double get_num(AyazDeger d) { return IS_NUM(d) ? AS_NUM(d) : 0; }
static const char *get_str(AyazDeger d) { return IS_STR(d) ? AS_CSTR(d) : NULL; }
static AyazDeger make_num(double d) { return NUM_VAL(d); }
static AyazDeger make_str(const char *s) { return pin(OBJ_VAL(str_cstr(s))); }
static int fail(const char *msg) { return vm_error("%s", msg); }

static int is_nil(AyazDeger d) { return d == VAL_NIL; }
static AyazDeger make_nil(void) { return VAL_NIL; }
static int is_bool(AyazDeger d) { return IS_BOOL(d); }
static int get_bool(AyazDeger d) { return d == VAL_TRUE; }
static AyazDeger make_bool(int b) { return BOOL_VAL(b); }

/* ---- listeler ---- */
static int is_list(AyazDeger d) { return IS_TYPE(d, O_LIST); }
static AyazDeger make_list(void) { return pin(OBJ_VAL(list_new())); }
static int list_length(AyazDeger l) { return is_list(l) ? AS_LIST(l)->count : 0; }
static AyazDeger list_get(AyazDeger l, int i) {
  return i >= 0 && i < list_length(l) ? pin(AS_LIST(l)->items[i]) : VAL_NIL;
}
static int list_set(AyazDeger l, int i, AyazDeger v) {
  if (!is_list(l)) return vm_error("liste bekleniyordu, %s verildi", type_name(l));
  if (i < 0 || i >= AS_LIST(l)->count) return vm_error("sıra numarası sınır dışı: %d", i);
  AS_LIST(l)->items[i] = v;
  return 0;
}
static int list_append(AyazDeger l, AyazDeger v) {
  if (!is_list(l)) return vm_error("liste bekleniyordu, %s verildi", type_name(l));
  list_push(AS_LIST(l), v);
  return 0;
}

/* ---- sözlükler ---- */
static int is_map(AyazDeger d) { return IS_TYPE(d, O_MAP); }
static AyazDeger make_map(void) { return pin(OBJ_VAL(map_new())); }
static int map_length(AyazDeger m) { return is_map(m) ? AS_MAP(m)->table.live : 0; }
/* -0 ile 0 aynı anahtardır */
static Value map_key(Value k) { return IS_NUM(k) && AS_NUM(k) == 0 ? NUM_VAL(0) : k; }
static int map_get(AyazDeger m, AyazDeger k, AyazDeger *out) {
  if (!is_map(m) || !table_get(&AS_MAP(m)->table, map_key(k), out)) return 0;
  pin(*out);
  return 1;
}
static int map_set(AyazDeger m, AyazDeger k, AyazDeger v) {
  if (!is_map(m)) return vm_error("sözlük bekleniyordu, %s verildi", type_name(m));
  table_set(&AS_MAP(m)->table, map_key(k), v);
  return 0;
}
static int map_remove(AyazDeger m, AyazDeger k) {
  return is_map(m) && table_delete(&AS_MAP(m)->table, map_key(k));
}
static int map_next(AyazDeger m, int *cursor, AyazDeger *k, AyazDeger *v) {
  if (!is_map(m) || *cursor < 0) return 0;
  Table *t = &AS_MAP(m)->table;
  while (*cursor < t->used) {
    Entry *e = &t->entries[(*cursor)++];
    if (e->key == VAL_UNDEF) continue;
    *k = pin(e->key);
    *v = pin(e->val);
    return 1;
  }
  return 0;
}

/* ---- Ayaz işlevlerini geri çağırma ---- */
static int is_callable(AyazDeger d) {
  return IS_TYPE(d, O_CLOSURE) || IS_TYPE(d, O_NATIVE) || IS_TYPE(d, O_BOUND) || IS_TYPE(d, O_CLASS);
}
static int call(AyazDeger fn, int argc, const AyazDeger *argv, AyazDeger *out) {
  if (out) *out = VAL_NIL;
  if (vm.has_error) return -1;      /* önceki hata henüz iletilmedi */
  if (argc < 0 || argc > 255) return vm_error("geri çağrıda geçersiz değer sayısı: %d", argc);
  Value result;
  if (!vm_call(fn, argc, (Value *)argv, &result)) return -1;
  pin(result);
  if (out) *out = result;
  return 0;
}

static const AyazAPI API = {
  AYAZ_API_SURUMU, add, is_num, is_str, get_num, get_str, make_num, make_str, fail,
  is_nil, make_nil, is_bool, get_bool, make_bool,
  is_list, make_list, list_length, list_get, list_set, list_append,
  is_map, make_map, map_length, map_get, map_set, map_remove, map_next,
  is_callable, call,
};

bool extension_load(ObjModule *m, const char *path) {
  void *lib = library_open(path);
  if (!lib) { vm_error("eklenti yüklenemedi: %s", path); return false; }
  int (*load)(const AyazAPI *, AyazModul) =
      (int (*)(const AyazAPI *, AyazModul))library_symbol(lib, "ayaz_yukle");
  if (!load) { vm_error("eklentide 'ayaz_yukle' yok: %s", path); return false; }
  if (load(&API, m) != 0) {
    if (!vm.has_error) vm_error("eklenti başlatılamadı: %s", path);
    return false;
  }
  return true;
}
