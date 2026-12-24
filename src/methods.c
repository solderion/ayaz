/* Metin, liste ve sözlük yöntemleri; argv[-1] yöntemin sahibidir */
#include "vm.h"

#define NATIVE(name) static int name(int argc, Value *argv, Value *result)
#define SELF argv[-1]

static int need_str(Value v) {
  return IS_STR(v) ? 0 : vm_error("metin bekleniyordu, %s verildi", type_name(v));
}

/* ---- metin ---- */
/* Türkçe büyük/küçük harf: i<->İ, ı<->I */
static const char *LOWER[] = { "i", "ı", "ç", "ğ", "ö", "ş", "ü" };
static const char *UPPER[] = { "İ", "I", "Ç", "Ğ", "Ö", "Ş", "Ü" };

static int change_case(Value self, Value *result, bool up) {
  ObjStr *s = AS_STR(self);
  char *out = malloc((size_t)s->len * 2 + 1);
  if (!out) return vm_error("bellek tükendi");
  int n = 0;
  for (int i = 0; i < s->len;) {
    int w = utf8_len(s->chars + i), k;
    const char **from = up ? LOWER : UPPER, **to = up ? UPPER : LOWER;
    for (k = 0; k < 7; k++)
      if ((int)strlen(from[k]) == w && !memcmp(from[k], s->chars + i, w)) break;
    if (k < 7) {
      int m = (int)strlen(to[k]);
      memcpy(out + n, to[k], m);
      n += m;
    } else {
      char c = s->chars[i];
      if (w == 1 && up && c >= 'a' && c <= 'z') out[n++] = c - 32;
      else if (w == 1 && !up && c >= 'A' && c <= 'Z') out[n++] = c + 32;
      else { memcpy(out + n, s->chars + i, w); n += w; }
    }
    i += w;
  }
  *result = OBJ_VAL(str_copy(out, n));
  free(out);
  return 0;
}
NATIVE(s_buyuk) { return change_case(SELF, result, true); }
NATIVE(s_kucuk) { return change_case(SELF, result, false); }

NATIVE(s_bol) {
  if (need_str(argv[0])) return -1;
  ObjStr *s = AS_STR(SELF), *sep = AS_STR(argv[0]);
  ObjList *l = list_new();
  const char *p = s->chars, *end = p + s->len;
  if (!sep->len) {
    while (p < end) { int w = utf8_len(p); list_push(l, OBJ_VAL(str_copy(p, w))); p += w; }
  } else {
    const char *q;
    while ((q = strstr(p, sep->chars))) {
      list_push(l, OBJ_VAL(str_copy(p, (int)(q - p))));
      p = q + sep->len;
    }
    list_push(l, OBJ_VAL(str_copy(p, (int)(end - p))));
  }
  *result = OBJ_VAL(l);
  return 0;
}

NATIVE(s_kirp) {
  ObjStr *s = AS_STR(SELF);
  int a = 0, b = s->len;
  while (a < b && strchr(" \t\r\n", s->chars[a])) a++;
  while (b > a && strchr(" \t\r\n", s->chars[b - 1])) b--;
  *result = OBJ_VAL(str_copy(s->chars + a, b - a));
  return 0;
}

NATIVE(s_degistir) {
  if (need_str(argv[0]) || need_str(argv[1])) return -1;
  ObjStr *s = AS_STR(SELF), *old = AS_STR(argv[0]), *new = AS_STR(argv[1]);
  if (!old->len) { *result = SELF; return 0; }
  size_t cap = (size_t)s->len + ((size_t)s->len / old->len) * new->len + 1;
  char *out = malloc(cap);
  if (!out) return vm_error("bellek tükendi");
  size_t n = 0;
  const char *p = s->chars, *q;
  while ((q = strstr(p, old->chars))) {
    memcpy(out + n, p, q - p); n += q - p;
    memcpy(out + n, new->chars, new->len); n += new->len;
    p = q + old->len;
  }
  size_t rest = s->chars + s->len - p;
  memcpy(out + n, p, rest); n += rest;
  *result = OBJ_VAL(str_copy(out, (int)n));
  free(out);
  return 0;
}

NATIVE(s_bul) {
  if (need_str(argv[0])) return -1;
  const char *s = AS_CSTR(SELF), *q = strstr(s, AS_CSTR(argv[0]));
  int index = -1;
  if (q) {
    index = 0;
    for (const char *p = s; p < q; p++)
      if (((uint8_t)*p & 0xC0) != 0x80) index++;
  }
  *result = NUM_VAL(index);
  return 0;
}

/* parça(başlangıç, bitiş): bitiş hariç */
NATIVE(any_parca) {
  if (!IS_NUM(argv[0]) || !IS_NUM(argv[1])) return vm_error("'parça' iki sayı bekliyor");
  int total = IS_STR(SELF) ? AS_STR(SELF)->cplen : AS_LIST(SELF)->count;
  double a = AS_NUM(argv[0]), b = AS_NUM(argv[1]);
  if (a < 0) a += total;
  if (b < 0) b += total;
  a = a < 0 ? 0 : a > total ? total : a;
  b = b < a ? a : b > total ? total : b;
  if (IS_STR(SELF)) {
    ObjStr *s = AS_STR(SELF);
    int from = str_offset(s, (int)a), to = str_offset(s, (int)b);
    *result = OBJ_VAL(str_copy(s->chars + from, to - from));
  } else {
    ObjList *l = list_new();
    for (int i = (int)a; i < (int)b; i++) list_push(l, AS_LIST(SELF)->items[i]);
    *result = OBJ_VAL(l);
  }
  return 0;
}

/* ---- liste ---- */
NATIVE(l_ekle) { list_push(AS_LIST(SELF), argv[0]); return 0; }

NATIVE(l_cikar) {
  ObjList *l = AS_LIST(SELF);
  if (argc > 1) return vm_error("'çıkar' en fazla 1 değer alır");
  if (!l->count) return vm_error("boş listeden öğe çıkarılamaz");
  int i = l->count - 1;
  if (argc == 1) {
    if (!IS_NUM(argv[0])) return vm_error("'çıkar' sıra numarası bekliyor");
    double d = AS_NUM(argv[0]);
    if (d < 0) d += l->count;
    if (d < 0 || d >= l->count) return vm_error("sıra numarası sınır dışı");
    i = (int)d;
  }
  *result = l->items[i];
  memmove(l->items + i, l->items + i + 1, (l->count - i - 1) * sizeof(Value));
  l->count--;
  return 0;
}

NATIVE(l_birlestir) {
  if (need_str(argv[0])) return -1;
  ObjList *l = AS_LIST(SELF);
  ObjStr *sep = AS_STR(argv[0]);
  size_t n = 0, cap = 64;
  char *out = malloc(cap);
  for (int i = 0; out && i < l->count; i++) {
    ObjStr *s = value_to_str(l->items[i]);
    size_t need = n + s->len + sep->len + 1;
    if (need > cap) { cap = need * 2; out = realloc(out, cap); if (!out) break; }
    if (i) { memcpy(out + n, sep->chars, sep->len); n += sep->len; }
    memcpy(out + n, s->chars, s->len);
    n += s->len;
  }
  if (!out) return vm_error("bellek tükendi");
  *result = OBJ_VAL(str_copy(out, (int)n));
  free(out);
  return 0;
}

NATIVE(l_ters) {
  ObjList *l = AS_LIST(SELF);
  for (int i = 0, j = l->count - 1; i < j; i++, j--) {
    Value t = l->items[i];
    l->items[i] = l->items[j];
    l->items[j] = t;
  }
  *result = SELF;
  return 0;
}

/* a, b'den önce mi gelmeli? karşılaştırıcı: işlev(a, b) -> a önce ise doğru */
static int before(Value a, Value b, Value cmp) {
  if (cmp != VAL_NIL) {
    Value args[2] = { a, b }, r;
    if (!vm_call(cmp, 2, args, &r)) return -1;
    return !FALSY(r);
  }
  if (IS_NUM(a) && IS_NUM(b)) return AS_NUM(a) < AS_NUM(b);
  if (IS_STR(a) && IS_STR(b)) return str_compare(AS_STR(a), AS_STR(b)) < 0;
  vm_error("%s ile %s sıralanamaz", type_name(a), type_name(b));
  return -1;
}

/* kararlı birleştirmeli sıralama */
static int merge_sort(Value *a, Value *tmp, int n, Value cmp) {
  if (n < 2) return 0;
  int mid = n / 2;
  if (merge_sort(a, tmp, mid, cmp) || merge_sort(a + mid, tmp + mid, n - mid, cmp)) return -1;
  int i = 0, j = mid, k = 0;
  while (i < mid && j < n) {
    int r = before(a[j], a[i], cmp);
    if (r < 0) return -1;
    tmp[k++] = r ? a[j++] : a[i++];
  }
  while (i < mid) tmp[k++] = a[i++];
  while (j < n) tmp[k++] = a[j++];
  memcpy(a, tmp, n * sizeof(Value));
  return 0;
}

NATIVE(l_sirala) {
  if (argc > 1) return vm_error("'sırala' en fazla 1 değer alır");
  ObjList *l = AS_LIST(SELF), *work = list_new(), *tmp = list_new();
  /* kopyalar yığında durur ki çöp toplayıcı silmesin */
  *vm.sp++ = OBJ_VAL(work);
  *vm.sp++ = OBJ_VAL(tmp);
  for (int i = 0; i < l->count; i++) { list_push(work, l->items[i]); list_push(tmp, l->items[i]); }
  int r = merge_sort(work->items, tmp->items, work->count, argc ? argv[0] : VAL_NIL);
  vm.sp -= 2;
  if (r) return -1;
  if (work->count != l->count) return vm_error("sıralama sırasında liste değiştirildi");
  if (l->count) memcpy(l->items, work->items, l->count * sizeof(Value));
  *result = SELF;
  return 0;
}

static int map_filter(Value *argv, Value *result, bool filter) {
  ObjList *l = AS_LIST(SELF), *out = list_new();
  *vm.sp++ = OBJ_VAL(out);
  for (int i = 0; i < l->count; i++) {
    Value item = l->items[i], r;
    *vm.sp++ = item;
    bool ok = vm_call(argv[0], 1, &item, &r);
    vm.sp--;
    if (!ok) { vm.sp--; return -1; }
    if (!filter) list_push(out, r);
    else if (!FALSY(r)) list_push(out, item);
    if (vm.gc_pending) { *vm.sp++ = r; gc_collect(); vm.sp--; }
  }
  vm.sp--;
  *result = OBJ_VAL(out);
  return 0;
}
NATIVE(l_esle) { return map_filter(argv, result, false); }
NATIVE(l_suz) { return map_filter(argv, result, true); }

/* ---- sözlük ---- */
static int entries(Value self, Value *result, bool values) {
  Table *t = &AS_MAP(self)->table;
  ObjList *l = list_new();
  for (int i = 0; i < t->used; i++)
    if (t->entries[i].key != VAL_UNDEF)
      list_push(l, values ? t->entries[i].val : t->entries[i].key);
  *result = OBJ_VAL(l);
  return 0;
}
NATIVE(m_anahtarlar) { return entries(SELF, result, false); }
NATIVE(m_degerler) { return entries(SELF, result, true); }
NATIVE(m_sil) { *result = BOOL_VAL(table_delete(&AS_MAP(SELF)->table, argv[0])); return 0; }
NATIVE(m_al) {
  if (argc < 1 || argc > 2) return vm_error("'al' 1 veya 2 değer alır");
  if (!table_get(&AS_MAP(SELF)->table, argv[0], result)) *result = argc == 2 ? argv[1] : VAL_NIL;
  return 0;
}

void methods_init(void) {
  Table *s = &vm.str_methods, *l = &vm.list_methods, *m = &vm.map_methods;
  native_add(s, "büyük_harf", s_buyuk, 0);
  native_add(s, "küçük_harf", s_kucuk, 0);
  native_add(s, "böl", s_bol, 1);
  native_add(s, "kırp", s_kirp, 0);
  native_add(s, "değiştir", s_degistir, 2);
  native_add(s, "bul", s_bul, 1);
  native_add(s, "parça", any_parca, 2);
  native_add(l, "parça", any_parca, 2);
  native_add(l, "ekle", l_ekle, 1);
  native_add(l, "çıkar", l_cikar, -1);
  native_add(l, "birleştir", l_birlestir, 1);
  native_add(l, "ters", l_ters, 0);
  native_add(l, "sırala", l_sirala, -1);
  native_add(l, "eşle", l_esle, 1);
  native_add(l, "süz", l_suz, 1);
  native_add(m, "anahtarlar", m_anahtarlar, 0);
  native_add(m, "değerler", m_degerler, 0);
  native_add(m, "sil", m_sil, 1);
  native_add(m, "al", m_al, -1);
}
