/* Nesneler, karma tablolar ve çöp toplayıcı */
#include "ayaz.h"

void *mem_resize(void *p, size_t old, size_t size) {
  vm.bytes += size;
  vm.bytes -= old < vm.bytes ? old : vm.bytes;
  if (size > old && vm.bytes > vm.next_gc) vm.gc_pending = true;
  if (size == 0) { free(p); return NULL; }
  void *r = realloc(p, size);
  if (!r) { fprintf(stderr, "Ayaz: bellek tükendi\n"); exit(70); }
  return r;
}

Obj *obj_alloc(size_t size, ObjType type) {
  Obj *o = mem_resize(NULL, 0, size);
  memset(o, 0, size);
  o->type = (uint8_t)type;
  o->next = vm.objects;
  vm.objects = o;
  return o;
}

/* ---- tablo ---- */
static uint32_t hash_value(Value v) {
  if (IS_STR(v)) return AS_STR(v)->hash;
  v ^= v >> 33;
  v *= 0xff51afd7ed558ccdULL;
  return (uint32_t)(v ^ (v >> 33));
}

/* anahtarın dizindeki yeri (yoksa boş yer) */
static int table_probe(Table *t, Value key) {
  uint32_t i = hash_value(key) & (t->cap - 1);
  for (;;) {
    int e = t->index[i];
    if (e < 0 || t->entries[e].key == key) return (int)i;
    i = (i + 1) & (t->cap - 1);
  }
}

static void table_grow(Table *t) {
  int cap = 8;
  while (cap < (t->live + 1) * 2) cap *= 2;
  Entry *old = t->entries;
  int old_used = t->used, old_cap = t->cap;
  t->entries = mem_resize(NULL, 0, (cap * 3 / 4) * sizeof(Entry));
  t->index = mem_resize(t->index, old_cap * sizeof(int), cap * sizeof(int));
  memset(t->index, 0xff, cap * sizeof(int));
  t->cap = cap;
  t->used = 0;
  for (int i = 0; i < old_used; i++) {
    if (old[i].key == VAL_UNDEF) continue;
    t->index[table_probe(t, old[i].key)] = t->used;
    t->entries[t->used++] = old[i];
  }
  mem_resize(old, (old_cap * 3 / 4) * sizeof(Entry), 0);
}

bool table_get(Table *t, Value key, Value *out) {
  if (!t->live) return false;
  int e = t->index[table_probe(t, key)];
  if (e < 0) return false;
  *out = t->entries[e].val;
  return true;
}

void table_set(Table *t, Value key, Value val) {
  if (t->cap) {
    int e = t->index[table_probe(t, key)];
    if (e >= 0) { t->entries[e].val = val; return; }
  }
  if (t->used + 1 > t->cap * 3 / 4) table_grow(t);
  t->index[table_probe(t, key)] = t->used;
  t->entries[t->used].key = key;
  t->entries[t->used++].val = val;
  t->live++;
}

bool table_delete(Table *t, Value key) {
  if (!t->live) return false;
  int e = t->index[table_probe(t, key)];
  if (e < 0) return false;
  t->entries[e].key = VAL_UNDEF;   /* dizindeki yer mezar taşı olarak kalır */
  t->entries[e].val = VAL_NIL;
  t->live--;
  return true;
}

void table_free(Table *t) {
  mem_resize(t->entries, (t->cap * 3 / 4) * sizeof(Entry), 0);
  mem_resize(t->index, t->cap * sizeof(int), 0);
  memset(t, 0, sizeof *t);
}

/* ---- metinler (hepsi tekil) ---- */
static uint32_t hash_bytes(const char *s, int len) {
  uint32_t h = 2166136261u;
  for (int i = 0; i < len; i++) { h ^= (uint8_t)s[i]; h *= 16777619u; }
  return h;
}

ObjStr *str_copy(const char *s, int len) {
  uint32_t h = hash_bytes(s, len);
  Table *t = &vm.strings;
  if (t->cap) {
    uint32_t i = h & (t->cap - 1);
    for (;;) {
      int e = t->index[i];
      if (e < 0) break;
      if (t->entries[e].key != VAL_UNDEF) {
        ObjStr *k = AS_STR(t->entries[e].key);
        if (k->hash == h && k->len == len && !memcmp(k->chars, s, len)) return k;
      }
      i = (i + 1) & (t->cap - 1);
    }
  }
  ObjStr *str = (ObjStr *)obj_alloc(sizeof(ObjStr) + len + 1, O_STR);
  str->len = len;
  str->hash = h;
  memcpy(str->chars, s, len);
  str->chars[len] = 0;
  for (int i = 0; i < len; i++)
    if (((uint8_t)s[i] & 0xC0) != 0x80) str->cplen++;
  table_set(t, OBJ_VAL(str), VAL_NIL);
  return str;
}

ObjStr *str_cstr(const char *s) { return str_copy(s, (int)strlen(s)); }

/* ---- diğer nesneler ---- */
ObjList *list_new(void) { return (ObjList *)obj_alloc(sizeof(ObjList), O_LIST); }
ObjMap *map_new(void) { return (ObjMap *)obj_alloc(sizeof(ObjMap), O_MAP); }

void list_push(ObjList *l, Value v) {
  if (l->count >= l->cap) {
    int cap = l->cap ? l->cap * 2 : 8;
    l->items = mem_resize(l->items, l->cap * sizeof(Value), cap * sizeof(Value));
    l->cap = cap;
  }
  l->items[l->count++] = v;
}

ObjModule *module_new(const char *name, const char *dir) {
  ObjModule *m = (ObjModule *)obj_alloc(sizeof(ObjModule), O_MODULE);
  m->name = str_cstr(name);
  m->dir = str_cstr(dir);
  return m;
}

/* genel değişken yuvası; ilk kullanımda oluşturulur */
int module_slot(ObjModule *m, ObjStr *name) {
  Value v;
  if (table_get(&m->names, OBJ_VAL(name), &v)) return (int)AS_NUM(v);
  if (m->count >= m->cap) {
    int cap = m->cap ? m->cap * 2 : 32;
    m->slots = mem_resize(m->slots, m->cap * sizeof(Value), cap * sizeof(Value));
    m->slot_names = mem_resize(m->slot_names, m->cap * sizeof(ObjStr *), cap * sizeof(ObjStr *));
    m->is_const = mem_resize(m->is_const, m->cap, cap);
    m->cap = cap;
  }
  if (m->count >= 0xffff) { fprintf(stderr, "Ayaz: çok fazla genel ad\n"); exit(65); }
  if (!table_get(&vm.builtins, OBJ_VAL(name), &v)) v = VAL_UNDEF;
  m->slots[m->count] = v;
  m->slot_names[m->count] = name;
  m->is_const[m->count] = 0;
  table_set(&m->names, OBJ_VAL(name), NUM_VAL(m->count));
  return m->count++;
}

void module_define(ObjModule *m, const char *name, Value v) {
  int i = module_slot(m, str_cstr(name));
  m->slots[i] = v;
}

ObjFunc *func_new(ObjModule *m) {
  ObjFunc *f = (ObjFunc *)obj_alloc(sizeof(ObjFunc), O_FUNC);
  f->module = m;
  return f;
}

void native_add(Table *t, const char *name, NativeFn fn, int arity) {
  ObjNative *n = (ObjNative *)obj_alloc(sizeof(ObjNative), O_NATIVE);
  n->fn = fn;
  n->arity = arity;
  n->name = str_cstr(name);
  table_set(t, OBJ_VAL(n->name), OBJ_VAL(n));
}

/* ---- çöp toplayıcı (işaretle-süpür) ---- */
static Obj **gray;
static int gray_count, gray_cap;

static void mark(Obj *o) {
  if (!o || o->marked) return;
  o->marked = 1;
  if (gray_count >= gray_cap) {
    gray_cap = gray_cap ? gray_cap * 2 : 256;
    gray = realloc(gray, gray_cap * sizeof *gray);
    if (!gray) exit(70);
  }
  gray[gray_count++] = o;
}

static void mark_value(Value v) { if (IS_OBJ(v)) mark(AS_OBJ(v)); }

static void mark_table(Table *t) {
  for (int i = 0; i < t->used; i++) {
    if (t->entries[i].key == VAL_UNDEF) continue;
    mark_value(t->entries[i].key);
    mark_value(t->entries[i].val);
  }
}

static void blacken(Obj *o) {
  switch (o->type) {
    case O_FUNC: {
      ObjFunc *f = (ObjFunc *)o;
      mark((Obj *)f->name);
      mark((Obj *)f->module);
      for (int i = 0; i < f->nconst; i++) mark_value(f->consts[i]);
      break;
    }
    case O_NATIVE: mark((Obj *)((ObjNative *)o)->name); break;
    case O_CLOSURE: {
      ObjClosure *c = (ObjClosure *)o;
      mark((Obj *)c->fn);
      for (int i = 0; i < c->fn->nupvals; i++) mark((Obj *)c->upvals[i]);
      break;
    }
    case O_UPVAL: mark_value(*((ObjUpval *)o)->location); break;
    case O_CLASS: mark((Obj *)((ObjClass *)o)->name); mark_table(&((ObjClass *)o)->methods); break;
    case O_INSTANCE:
      mark((Obj *)((ObjInstance *)o)->klass);
      mark_table(&((ObjInstance *)o)->fields);
      break;
    case O_BOUND: mark_value(((ObjBound *)o)->receiver); mark_value(((ObjBound *)o)->method); break;
    case O_LIST: {
      ObjList *l = (ObjList *)o;
      for (int i = 0; i < l->count; i++) mark_value(l->items[i]);
      break;
    }
    case O_MAP: mark_table(&((ObjMap *)o)->table); break;
    case O_MODULE: {
      ObjModule *m = (ObjModule *)o;
      mark((Obj *)m->name);
      mark((Obj *)m->dir);
      mark_table(&m->names);
      for (int i = 0; i < m->count; i++) mark_value(m->slots[i]);
      break;
    }
    default: break;
  }
}

static void free_object(Obj *o) {
  size_t size = 0;
  switch (o->type) {
    case O_STR: size = sizeof(ObjStr) + ((ObjStr *)o)->len + 1; break;
    case O_FUNC: {
      ObjFunc *f = (ObjFunc *)o;
      mem_resize(f->code, f->cap, 0);
      mem_resize(f->lines, f->cap * sizeof(int), 0);
      mem_resize(f->consts, f->ccap * sizeof(Value), 0);
      size = sizeof *f;
      break;
    }
    case O_NATIVE: size = sizeof(ObjNative); break;
    case O_CLOSURE: size = sizeof(ObjClosure); break;
    case O_UPVAL: size = sizeof(ObjUpval); break;
    case O_CLASS: table_free(&((ObjClass *)o)->methods); size = sizeof(ObjClass); break;
    case O_INSTANCE: table_free(&((ObjInstance *)o)->fields); size = sizeof(ObjInstance); break;
    case O_BOUND: size = sizeof(ObjBound); break;
    case O_LIST: {
      ObjList *l = (ObjList *)o;
      mem_resize(l->items, l->cap * sizeof(Value), 0);
      size = sizeof *l;
      break;
    }
    case O_MAP: table_free(&((ObjMap *)o)->table); size = sizeof(ObjMap); break;
    case O_MODULE: {
      ObjModule *m = (ObjModule *)o;
      table_free(&m->names);
      mem_resize(m->slots, m->cap * sizeof(Value), 0);
      mem_resize(m->slot_names, m->cap * sizeof(ObjStr *), 0);
      mem_resize(m->is_const, m->cap, 0);
      size = sizeof *m;
      break;
    }
  }
  mem_resize(o, size, 0);
}

void gc_collect(void) {
  vm.gc_pending = false;
  for (Value *v = vm.stack; v < vm.sp; v++) mark_value(*v);
  for (int i = 0; i < vm.frame_count; i++) mark((Obj *)vm.frames[i].closure);
  for (ObjUpval *u = vm.open_upvals; u; u = u->next) mark((Obj *)u);
  mark_table(&vm.modules);
  mark_table(&vm.builtins);
  mark_table(&vm.str_methods);
  mark_table(&vm.list_methods);
  mark_table(&vm.map_methods);
  mark_table(&vm.pins);
  mark((Obj *)vm.s_init);
  mark_value(vm.error);
  while (gray_count) blacken(gray[--gray_count]);

  /* kullanılmayan metinleri tekil tablodan çıkar */
  for (int i = 0; i < vm.strings.used; i++) {
    Value k = vm.strings.entries[i].key;
    if (k != VAL_UNDEF && !AS_OBJ(k)->marked) table_delete(&vm.strings, k);
  }
  Obj **p = &vm.objects;
  while (*p) {
    Obj *o = *p;
    if (o->marked) { o->marked = 0; p = &o->next; }
    else { *p = o->next; free_object(o); }
  }
  vm.next_gc = vm.bytes * 2 > (32u << 20) ? vm.bytes * 2 : (32u << 20);
}
