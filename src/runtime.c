/* Çağrılar, erişim, dönüştürme ve modül yükleme */
#include <stdarg.h>
#include "vm.h"

int vm_error(const char *fmt, ...) {
  char buf[1024];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(buf, sizeof buf, fmt, ap);
  va_end(ap);
  vm.error = OBJ_VAL(str_cstr(buf));
  vm.has_error = true;
  return -1;
}

const char *type_name(Value v) {
  if (IS_NUM(v)) return "sayı";
  if (IS_BOOL(v)) return "mantık";
  if (!IS_OBJ(v)) return "boş";
  switch (AS_OBJ(v)->type) {
    case O_STR: return "metin";
    case O_LIST: return "liste";
    case O_MAP: return "sözlük";
    case O_CLASS: return "sınıf";
    case O_INSTANCE: return ((ObjInstance *)AS_OBJ(v))->klass->name->chars;
    case O_MODULE: return "modül";
    default: return "işlev";
  }
}

bool values_equal(Value a, Value b) {
  if (IS_NUM(a) && IS_NUM(b)) return AS_NUM(a) == AS_NUM(b);
  return a == b;
}

/* ---- metne dönüştürme ---- */
typedef struct { char *p; int len, cap; } Buf;

static void put(Buf *b, const char *s, int n) {
  if (b->len + n + 1 > b->cap) {
    while (b->len + n + 1 > b->cap) b->cap = b->cap ? b->cap * 2 : 64;
    b->p = realloc(b->p, b->cap);
    if (!b->p) exit(70);
  }
  memcpy(b->p + b->len, s, n);
  b->len += n;
}
static void puts_(Buf *b, const char *s) { put(b, s, (int)strlen(s)); }

static void number_text(double d, char *out, int size) {
  if (d != d) snprintf(out, size, "sayı_değil");
  else if (isinf(d)) snprintf(out, size, d > 0 ? "sonsuz" : "-sonsuz");
  else if (d == floor(d) && fabs(d) < 1e15) snprintf(out, size, "%.0f", d);
  else snprintf(out, size, "%.14g", d);
}

/* tam sayılar için snprintf'ten çok daha hızlı yol */
static ObjStr *integer_str(double d) {
  char tmp[24], *end = tmp + sizeof tmp, *p = end;
  long long n = (long long)d;
  unsigned long long u = n < 0 ? 0ULL - (unsigned long long)n : (unsigned long long)n;
  do { *--p = (char)('0' + u % 10); u /= 10; } while (u);
  if (n < 0) *--p = '-';
  return str_copy(p, (int)(end - p));
}

static void write_value(Buf *b, Value v, bool quoted, int depth) {
  char tmp[64];
  if (IS_NUM(v)) { number_text(AS_NUM(v), tmp, sizeof tmp); puts_(b, tmp); return; }
  if (v == VAL_TRUE) { puts_(b, "doğru"); return; }
  if (v == VAL_FALSE) { puts_(b, "yanlış"); return; }
  if (!IS_OBJ(v)) { puts_(b, "boş"); return; }
  if (depth > 16) { puts_(b, "..."); return; }
  switch (AS_OBJ(v)->type) {
    case O_STR:
      if (quoted) puts_(b, "\"");
      put(b, AS_STR(v)->chars, AS_STR(v)->len);
      if (quoted) puts_(b, "\"");
      break;
    case O_LIST:
      puts_(b, "[");
      for (int i = 0; i < AS_LIST(v)->count; i++) {
        if (i) puts_(b, ", ");
        write_value(b, AS_LIST(v)->items[i], true, depth + 1);
      }
      puts_(b, "]");
      break;
    case O_MAP: {
      Table *t = &AS_MAP(v)->table;
      int n = 0;
      puts_(b, "{");
      for (int i = 0; i < t->used; i++) {
        if (t->entries[i].key == VAL_UNDEF) continue;
        if (n++) puts_(b, ", ");
        write_value(b, t->entries[i].key, true, depth + 1);
        puts_(b, ": ");
        write_value(b, t->entries[i].val, true, depth + 1);
      }
      puts_(b, "}");
      break;
    }
    case O_CLASS:
      puts_(b, "<sınıf ");
      puts_(b, ((ObjClass *)AS_OBJ(v))->name->chars);
      puts_(b, ">");
      break;
    case O_INSTANCE:
      puts_(b, "<");
      puts_(b, ((ObjInstance *)AS_OBJ(v))->klass->name->chars);
      puts_(b, " nesnesi>");
      break;
    case O_MODULE:
      puts_(b, "<modül ");
      puts_(b, ((ObjModule *)AS_OBJ(v))->name->chars);
      puts_(b, ">");
      break;
    default: puts_(b, "<işlev>"); break;
  }
}

ObjStr *value_to_str(Value v) {
  if (IS_STR(v)) return AS_STR(v);
  if (IS_NUM(v)) {
    double d = AS_NUM(v);
    if (d == floor(d) && fabs(d) < 1e15) return integer_str(d);
  }
  Buf b = {0};
  write_value(&b, v, false, 0);
  ObjStr *s = str_copy(b.p ? b.p : "", b.len);
  free(b.p);
  return s;
}

/* ---- çağrılar ---- */
static bool call_closure(ObjClosure *c, int argc) {
  if (argc != c->fn->arity) {
    vm_error("'%s' %d değer bekliyor, %d verildi",
             c->fn->name ? c->fn->name->chars : "işlev", c->fn->arity, argc);
    return false;
  }
  if (vm.frame_count >= FRAMES_MAX || vm.sp - vm.stack > STACK_MAX - 1024) {
    vm_error("yığın taştı (çok derin özyineleme)");
    return false;
  }
  Frame *f = &vm.frames[vm.frame_count++];
  f->closure = c;
  f->ip = c->fn->code;
  f->slots = vm.sp - argc - 1;
  return true;
}

static bool call_native(ObjNative *n, int argc) {
  if (n->arity >= 0 && argc != n->arity) {
    vm_error("'%s' %d değer bekliyor, %d verildi", n->name->chars, n->arity, argc);
    return false;
  }
  Value *args = vm.sp - argc, result = VAL_NIL;
  if (n->external) vm.ext_depth++;
  int status = n->fn(argc, args, &result);
  /* en dıştaki eklenti çağrısı bitince korunan nesneler serbest kalır */
  if (n->external && --vm.ext_depth == 0 && vm.pins.cap) table_free(&vm.pins);
  if (status != 0 || vm.has_error) return false;
  vm.sp = args - 1;
  *vm.sp++ = result;
  return true;
}

/* yığın: [çağrılan][arg1..argN] */
bool call_value(Value callee, int argc) {
  if (IS_OBJ(callee)) {
    switch (AS_OBJ(callee)->type) {
      case O_CLOSURE: return call_closure((ObjClosure *)AS_OBJ(callee), argc);
      case O_NATIVE: return call_native((ObjNative *)AS_OBJ(callee), argc);
      case O_BOUND: {
        ObjBound *b = (ObjBound *)AS_OBJ(callee);
        vm.sp[-argc - 1] = b->receiver;
        return call_value(b->method, argc);
      }
      case O_CLASS: {
        ObjClass *k = (ObjClass *)AS_OBJ(callee);
        ObjInstance *o = (ObjInstance *)obj_alloc(sizeof *o, O_INSTANCE);
        o->klass = k;
        vm.sp[-argc - 1] = OBJ_VAL(o);
        Value init;
        if (table_get(&k->methods, OBJ_VAL(vm.s_init), &init)) return call_value(init, argc);
        if (argc) { vm_error("'%s' sınıfının 'kur' yöntemi yok, değer verilemez", k->name->chars); return false; }
        return true;
      }
      default: break;
    }
  }
  vm_error("bu değer çağrılamaz (türü: %s)", type_name(callee));
  return false;
}

static Table *methods_of(Value v) {
  if (IS_STR(v)) return &vm.str_methods;
  if (IS_TYPE(v, O_LIST)) return &vm.list_methods;
  if (IS_TYPE(v, O_MAP)) return &vm.map_methods;
  return NULL;
}

bool invoke(ObjStr *name, int argc) {
  Value recv = vm.sp[-argc - 1], m;
  if (IS_TYPE(recv, O_INSTANCE)) {
    ObjInstance *o = (ObjInstance *)AS_OBJ(recv);
    if (table_get(&o->fields, OBJ_VAL(name), &m)) {
      vm.sp[-argc - 1] = m;
      return call_value(m, argc);
    }
    if (table_get(&o->klass->methods, OBJ_VAL(name), &m)) return call_value(m, argc);
  } else if (IS_TYPE(recv, O_MODULE)) {
    if (!get_property(recv, name, &m)) return false;
    vm.sp[-argc - 1] = m;
    return call_value(m, argc);
  } else {
    Table *t = methods_of(recv);
    if (t && table_get(t, OBJ_VAL(name), &m)) return call_value(m, argc);
  }
  vm_error("'%s' türünün '%s' adlı yöntemi yok", type_name(recv), name->chars);
  return false;
}

static Value bind(Value recv, Value method) {
  ObjBound *b = (ObjBound *)obj_alloc(sizeof *b, O_BOUND);
  b->receiver = recv;
  b->method = method;
  return OBJ_VAL(b);
}

bool get_property(Value obj, ObjStr *name, Value *out) {
  Value m;
  if (IS_TYPE(obj, O_INSTANCE)) {
    ObjInstance *o = (ObjInstance *)AS_OBJ(obj);
    if (table_get(&o->fields, OBJ_VAL(name), out)) return true;
    if (table_get(&o->klass->methods, OBJ_VAL(name), &m)) { *out = bind(obj, m); return true; }
  } else if (IS_TYPE(obj, O_MODULE)) {
    ObjModule *mod = (ObjModule *)AS_OBJ(obj);
    if (table_get(&mod->names, OBJ_VAL(name), &m)) {
      *out = mod->slots[(int)AS_NUM(m)];
      if (*out != VAL_UNDEF) return true;
    }
    vm_error("'%s' modülünde '%s' yok", mod->name->chars, name->chars);
    return false;
  } else {
    Table *t = methods_of(obj);
    if (t && table_get(t, OBJ_VAL(name), &m)) { *out = bind(obj, m); return true; }
  }
  vm_error("'%s' türünün '%s' adlı özelliği yok", type_name(obj), name->chars);
  return false;
}

int utf8_len(const char *s) {
  unsigned char c = (unsigned char)*s;
  return c < 0x80 ? 1 : (c >> 5) == 6 ? 2 : (c >> 4) == 14 ? 3 : (c >> 3) == 30 ? 4 : 1;
}

/* karakter sırasını bayt konumuna çevirir */
int str_offset(ObjStr *s, int index) {
  if (s->len == s->cplen) return index;
  int i = 0;
  while (i < s->len && index > 0) {
    i++;
    while (i < s->len && ((uint8_t)s->chars[i] & 0xC0) == 0x80) i++;
    index--;
  }
  return i;
}

static bool to_index(Value key, int count, int *out) {
  if (!IS_NUM(key) || AS_NUM(key) != floor(AS_NUM(key))) {
    vm_error("sıra numarası tam sayı olmalı");
    return false;
  }
  double d = AS_NUM(key);
  if (d < 0) d += count;          /* -1 = son öğe */
  if (d < 0 || d >= count) {
    vm_error("sıra numarası sınır dışı: %.0f (uzunluk %d)", AS_NUM(key), count);
    return false;
  }
  *out = (int)d;
  return true;
}

bool get_index(Value obj, Value key, Value *out) {
  int i;
  if (IS_TYPE(obj, O_LIST)) {
    if (!to_index(key, AS_LIST(obj)->count, &i)) return false;
    *out = AS_LIST(obj)->items[i];
    return true;
  }
  if (IS_TYPE(obj, O_MAP)) {
    if (table_get(&AS_MAP(obj)->table, key, out)) return true;
    vm_error("sözlükte anahtar yok: %s", value_to_str(key)->chars);
    return false;
  }
  if (IS_STR(obj)) {
    ObjStr *s = AS_STR(obj);
    if (!to_index(key, s->cplen, &i)) return false;
    int off = str_offset(s, i);
    *out = OBJ_VAL(str_copy(s->chars + off, utf8_len(s->chars + off)));
    return true;
  }
  vm_error("'%s' türünde [..] kullanılamaz", type_name(obj));
  return false;
}

bool set_index(Value obj, Value key, Value val) {
  int i;
  if (IS_TYPE(obj, O_LIST)) {
    if (!to_index(key, AS_LIST(obj)->count, &i)) return false;
    AS_LIST(obj)->items[i] = val;
    return true;
  }
  if (IS_TYPE(obj, O_MAP)) {
    if (IS_NUM(key) && AS_NUM(key) == 0) key = NUM_VAL(0);
    table_set(&AS_MAP(obj)->table, key, val);
    return true;
  }
  vm_error("'%s' türünde öğe değiştirilemez", type_name(obj));
  return false;
}

bool contains(Value item, Value coll, bool *out) {
  Value tmp;
  if (IS_TYPE(coll, O_MAP)) { *out = table_get(&AS_MAP(coll)->table, item, &tmp); return true; }
  if (IS_TYPE(coll, O_LIST)) {
    *out = false;
    for (int i = 0; i < AS_LIST(coll)->count && !*out; i++)
      *out = values_equal(item, AS_LIST(coll)->items[i]);
    return true;
  }
  if (IS_STR(coll) && IS_STR(item)) { *out = strstr(AS_CSTR(coll), AS_CSTR(item)) != NULL; return true; }
  vm_error("'içinde' %s türüyle kullanılamaz", type_name(coll));
  return false;
}

/* imleç: listede sıra, metinde bayt konumu, sözlükte girdi sırası */
bool iterate(Value coll, Value *cursor, Value *item, bool *done) {
  int i = (int)AS_NUM(*cursor);
  *done = false;
  if (IS_TYPE(coll, O_LIST)) {
    if (i >= AS_LIST(coll)->count) *done = true;
    else { *item = AS_LIST(coll)->items[i]; *cursor = NUM_VAL(i + 1); }
  } else if (IS_STR(coll)) {
    ObjStr *s = AS_STR(coll);
    if (i >= s->len) *done = true;
    else {
      int n = utf8_len(s->chars + i);
      *item = OBJ_VAL(str_copy(s->chars + i, n));
      *cursor = NUM_VAL(i + n);
    }
  } else if (IS_TYPE(coll, O_MAP)) {
    Table *t = &AS_MAP(coll)->table;
    while (i < t->used && t->entries[i].key == VAL_UNDEF) i++;
    if (i >= t->used) *done = true;
    else { *item = t->entries[i].key; *cursor = NUM_VAL(i + 1); }
  } else {
    vm_error("'%s' türü üzerinde döngü kurulamaz", type_name(coll));
    return false;
  }
  return true;
}

ObjUpval *capture_upval(Value *local) {
  ObjUpval **p = &vm.open_upvals;
  while (*p && (*p)->location > local) p = &(*p)->next;
  if (*p && (*p)->location == local) return *p;
  ObjUpval *u = (ObjUpval *)obj_alloc(sizeof *u, O_UPVAL);
  u->location = local;
  u->next = *p;
  *p = u;
  return u;
}

void close_upvals(Value *last) {
  while (vm.open_upvals && vm.open_upvals->location >= last) {
    ObjUpval *u = vm.open_upvals;
    u->closed = *u->location;
    u->location = &u->closed;
    vm.open_upvals = u->next;
  }
}

/* ---- Türk alfabesine göre sıralama ---- */
static int next_code(const unsigned char **p) {
  int n = utf8_len((const char *)*p);
  int c = n == 1 ? **p : **p & (0xFF >> (n + 1));
  for (int i = 1; i < n && (*p)[i]; i++) c = (c << 6) | ((*p)[i] & 0x3F);
  for (int i = 0; i < n && **p; i++) (*p)++;
  return c;
}

/* harfin alfabedeki yeri (büyük/küçük aynı); harf değilse kendi kodu */
static int letter_key(int c) {
  /* a b c ç d e f g ğ h ı i j k l m n o ö p q r s ş t u ü v w x y z */
  static const int lower[] = { 'a','b','c',0xE7,'d','e','f','g',0x11F,'h',0x131,'i','j','k','l','m',
    'n','o',0xF6,'p','q','r','s',0x15F,'t','u',0xFC,'v','w','x','y','z' };
  static const int upper[] = { 'A','B','C',0xC7,'D','E','F','G',0x11E,'H','I',0x130,'J','K','L','M',
    'N','O',0xD6,'P','Q','R','S',0x15E,'T','U',0xDC,'V','W','X','Y','Z' };
  for (int i = 0; i < 32; i++)
    if (c == lower[i] || c == upper[i]) return 0x80 + i;
  return c < 0x80 ? c : c + 0x100;
}

int str_compare(ObjStr *a, ObjStr *b) {
  const unsigned char *p = (const unsigned char *)a->chars, *q = (const unsigned char *)b->chars;
  int tie = 0;
  while (*p && *q) {
    int x = next_code(&p), y = next_code(&q);
    int kx = letter_key(x), ky = letter_key(y);
    if (kx != ky) return kx < ky ? -1 : 1;
    if (!tie && x != y) tie = x < y ? -1 : 1;
  }
  if (*p) return 1;
  if (*q) return -1;
  return tie;
}
