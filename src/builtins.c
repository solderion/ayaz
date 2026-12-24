/* Her yerde hazır işlevler ve standart modüller */
#include <time.h>
#include "ayaz.h"

#define NATIVE(name) static int name(int argc, Value *argv, Value *result)

static int need_num(Value v, const char *who) {
  return IS_NUM(v) ? 0 : vm_error("'%s' sayı bekliyor, %s verildi", who, type_name(v));
}
static int need_str(Value v, const char *who) {
  return IS_STR(v) ? 0 : vm_error("'%s' metin bekliyor, %s verildi", who, type_name(v));
}

/* ---- genel ---- */
static void print_args(int argc, Value *argv) {
  for (int i = 0; i < argc; i++) {
    ObjStr *s = value_to_str(argv[i]);
    if (i) putchar(' ');
    fwrite(s->chars, 1, s->len, stdout);
  }
}
NATIVE(n_yazdir) { print_args(argc, argv); putchar('\n'); return 0; }
NATIVE(n_yaz) { print_args(argc, argv); fflush(stdout); return 0; }

NATIVE(n_oku) {
  char buf[4096];
  if (argc > 1) return vm_error("'oku' en fazla 1 değer alır");
  print_args(argc, argv);
  fflush(stdout);
  *result = console_read_line(buf, sizeof buf) ? OBJ_VAL(str_cstr(buf)) : VAL_NIL;
  return 0;
}

NATIVE(n_uzunluk) {
  Value v = argv[0];
  if (IS_STR(v)) *result = NUM_VAL(AS_STR(v)->cplen);
  else if (IS_TYPE(v, O_LIST)) *result = NUM_VAL(AS_LIST(v)->count);
  else if (IS_TYPE(v, O_MAP)) *result = NUM_VAL(AS_MAP(v)->table.live);
  else return vm_error("%s türünün uzunluğu yok", type_name(v));
  return 0;
}
NATIVE(n_tur) { *result = OBJ_VAL(str_cstr(type_name(argv[0]))); return 0; }
NATIVE(n_metin) { *result = OBJ_VAL(value_to_str(argv[0])); return 0; }

NATIVE(n_sayi) {
  if (IS_NUM(argv[0])) { *result = argv[0]; return 0; }
  if (need_str(argv[0], "sayı")) return -1;
  const char *s = AS_CSTR(argv[0]);
  char *end;
  double d = strtod(s, &end);
  while (*end == ' ' || *end == '\t') end++;
  *result = end != s && !*end ? NUM_VAL(d) : VAL_NIL;  /* çevrilemezse boş */
  return 0;
}

NATIVE(n_dogrula) {
  if (argc < 1 || argc > 2) return vm_error("'doğrula' 1 veya 2 değer alır");
  if (FALSY(argv[0]))
    return vm_error("doğrulama başarısız%s%s", argc == 2 ? ": " : "",
                    argc == 2 ? value_to_str(argv[1])->chars : "");
  return 0;
}

/* ---- matematik ---- */
#define MATH1(fn, label, expr) NATIVE(fn) { \
  if (need_num(argv[0], label)) return -1; \
  double x = AS_NUM(argv[0]); *result = NUM_VAL(expr); return 0; }
MATH1(m_karekok, "karekök", sqrt(x))
MATH1(m_mutlak, "mutlak", fabs(x))
MATH1(m_taban, "taban", floor(x))
MATH1(m_tavan, "tavan", ceil(x))
MATH1(m_yuvarla, "yuvarla", round(x))
MATH1(m_tamsayi, "tamsayı", trunc(x))
MATH1(m_sin, "sin", sin(x))
MATH1(m_cos, "cos", cos(x))
MATH1(m_tan, "tan", tan(x))
MATH1(m_log, "log", log(x))
MATH1(m_log10, "log10", log10(x))

NATIVE(m_us) {
  if (need_num(argv[0], "üs") || need_num(argv[1], "üs")) return -1;
  *result = NUM_VAL(pow(AS_NUM(argv[0]), AS_NUM(argv[1])));
  return 0;
}

static uint64_t seed;
static double random_unit(void) {
  seed ^= seed << 13; seed ^= seed >> 7; seed ^= seed << 17;
  return (seed >> 11) * (1.0 / 9007199254740992.0);
}
NATIVE(m_rastgele) { *result = NUM_VAL(random_unit()); return 0; }
NATIVE(m_rastgele_tam) {
  if (need_num(argv[0], "rastgele_tam") || need_num(argv[1], "rastgele_tam")) return -1;
  double a = AS_NUM(argv[0]), b = AS_NUM(argv[1]);
  *result = NUM_VAL(a + floor(random_unit() * (b - a + 1)));
  return 0;
}

/* ---- dosya ---- */
NATIVE(d_oku) {
  if (need_str(argv[0], "dosya.oku")) return -1;
  size_t len;
  char *data = file_read(AS_CSTR(argv[0]), &len);
  if (!data) return vm_error("dosya okunamadı: %s", AS_CSTR(argv[0]));
  *result = OBJ_VAL(str_copy(data, (int)len));
  free(data);
  return 0;
}

static int write_file(Value *argv, const char *mode) {
  if (need_str(argv[0], "dosya.yaz")) return -1;
  ObjStr *s = value_to_str(argv[1]);
  FILE *f = file_open(AS_CSTR(argv[0]), mode);
  if (!f) return vm_error("dosya açılamadı: %s", AS_CSTR(argv[0]));
  bool ok = fwrite(s->chars, 1, s->len, f) == (size_t)s->len;
  if (fclose(f) || !ok) return vm_error("dosyaya yazılamadı: %s", AS_CSTR(argv[0]));
  return 0;
}
NATIVE(d_yaz) { return write_file(argv, "wb"); }
NATIVE(d_ekle) { return write_file(argv, "ab"); }
NATIVE(d_var) {
  if (need_str(argv[0], "dosya.var_mı")) return -1;
  FILE *f = file_open(AS_CSTR(argv[0]), "rb");
  if (f) fclose(f);
  *result = BOOL_VAL(f != NULL);
  return 0;
}
NATIVE(d_sil) {
  if (need_str(argv[0], "dosya.sil")) return -1;
  *result = BOOL_VAL(file_remove(AS_CSTR(argv[0])));
  return 0;
}

/* ---- zaman ve sistem ---- */
NATIVE(z_saat) { *result = NUM_VAL(clock_seconds()); return 0; }
NATIVE(z_simdi) { *result = NUM_VAL((double)time(NULL)); return 0; }
NATIVE(z_tarih) {
  char buf[64];
  time_t t = time(NULL);
  strftime(buf, sizeof buf, "%d.%m.%Y %H:%M:%S", localtime(&t));
  *result = OBJ_VAL(str_cstr(buf));
  return 0;
}
NATIVE(s_argumanlar) {
  ObjList *l = list_new();
  for (int i = 0; i < vm.argc; i++) list_push(l, OBJ_VAL(str_cstr(vm.argv[i])));
  *result = OBJ_VAL(l);
  return 0;
}
NATIVE(s_cik) {
  int code = argc > 0 && IS_NUM(argv[0]) ? (int)AS_NUM(argv[0]) : 0;
  fflush(stdout);
  exit(code);
}

typedef struct { const char *name; NativeFn fn; int arity; } Def;

static const Def MATH[] = {
  {"karekök", m_karekok, 1}, {"mutlak", m_mutlak, 1}, {"taban", m_taban, 1},
  {"tavan", m_tavan, 1}, {"yuvarla", m_yuvarla, 1}, {"tamsayı", m_tamsayi, 1},
  {"sin", m_sin, 1}, {"cos", m_cos, 1}, {"tan", m_tan, 1}, {"log", m_log, 1},
  {"log10", m_log10, 1}, {"üs", m_us, 2}, {"rastgele", m_rastgele, 0},
  {"rastgele_tam", m_rastgele_tam, 2}, {0},
};
static const Def FILES[] = {
  {"oku", d_oku, 1}, {"yaz", d_yaz, 2}, {"ekle", d_ekle, 2}, {"var_mı", d_var, 1},
  {"sil", d_sil, 1}, {0},
};
static const Def TIME[] = { {"saat", z_saat, 0}, {"şimdi", z_simdi, 0}, {"tarih", z_tarih, 0}, {0} };
static const Def SYSTEM[] = { {"argümanlar", s_argumanlar, 0}, {"çık", s_cik, -1}, {0} };

bool stdlib_load(ObjModule *m, const char *name) {
  const Def *d = !strcmp(name, "matematik") ? MATH : !strcmp(name, "dosya") ? FILES
               : !strcmp(name, "zaman") ? TIME : !strcmp(name, "sistem") ? SYSTEM : NULL;
  if (!d) return false;
  Table t = {0};
  for (; d->name; d++) {
    native_add(&t, d->name, d->fn, d->arity);
    Value v;
    table_get(&t, OBJ_VAL(str_cstr(d->name)), &v);
    module_define(m, d->name, v);
  }
  if (!strcmp(name, "matematik")) {
    module_define(m, "pi", NUM_VAL(3.14159265358979323846));
    module_define(m, "sonsuz", NUM_VAL(HUGE_VAL));
  }
  mem_resize(t.entries, (t.cap * 3 / 4) * sizeof(Entry), 0);
  mem_resize(t.index, t.cap * sizeof(int), 0);
  return true;
}

void builtins_init(void) {
  seed = (uint64_t)time(NULL) * 2654435761u + 0x9E3779B97F4A7C15ULL;
  Table *b = &vm.builtins;
  native_add(b, "yazdır", n_yazdir, -1);
  native_add(b, "yaz", n_yaz, -1);
  native_add(b, "oku", n_oku, -1);
  native_add(b, "uzunluk", n_uzunluk, 1);
  native_add(b, "tür", n_tur, 1);
  native_add(b, "metin", n_metin, 1);
  native_add(b, "sayı", n_sayi, 1);
  native_add(b, "doğrula", n_dogrula, -1);
}
