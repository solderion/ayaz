/*
 * Tek dosyalık programlar: ayaz ikilisinin sonuna kaynak kodlar eklenir.
 * Biçim: [modüller][bağlar][u64 veri boyu]["AYAZPKT1"]
 * Veri sistemden bağımsızdır; --taban ile başka sistemin ayaz'ı kullanılabilir.
 */
#include "ayaz.h"
#include "lexer.h"

#define MAGIC "AYAZPKT1"
#define MAX_MODULES 256
#define MAX_LINKS 1024

typedef struct { char *name, *source; char key[16]; char path[1024]; } Module;
typedef struct { int from, to; char *path; } Link;

static Module modules[MAX_MODULES];
static Link links[MAX_LINKS];
static int nmodules, nlinks;

static void put_u32(FILE *f, uint32_t v) {
  for (int i = 0; i < 4; i++) fputc((v >> (8 * i)) & 0xff, f);
}
static void put_text(FILE *f, const char *s) {
  uint32_t n = (uint32_t)strlen(s);
  put_u32(f, n);
  fwrite(s, 1, n, f);
}

static bool get_u32(const unsigned char **p, const unsigned char *end, uint32_t *out) {
  if (end - *p < 4) return false;
  *out = 0;
  for (int i = 0; i < 4; i++) *out |= (uint32_t)(*p)[i] << (8 * i);
  *p += 4;
  return true;
}
static char *get_text(const unsigned char **p, const unsigned char *end) {
  uint32_t n;
  if (!get_u32(p, end, &n) || (size_t)(end - *p) < n) return NULL;
  char *s = malloc((size_t)n + 1);
  if (!s) return NULL;
  memcpy(s, *p, n);
  s[n] = 0;
  *p += n;
  return s;
}

/* dosyadaki veri bölümünün boyu (sondaki 16 bayt dahil); yoksa 0 */
static size_t payload_size(const unsigned char *data, size_t len) {
  if (len < 16 || memcmp(data + len - 8, MAGIC, 8)) return 0;
  uint64_t n = 0;
  for (int i = 0; i < 8; i++) n |= (uint64_t)data[len - 16 + i] << (8 * i);
  return n <= len - 16 ? (size_t)n + 16 : 0;
}

bool package_open(void) {
  char path[1024];
  exe_path(path, sizeof path);
  FILE *f = file_open(path, "rb");
  if (!f) return false;
  char tail[8];
  bool marked = !fseek(f, -8, SEEK_END) && fread(tail, 1, 8, f) == 8 && !memcmp(tail, MAGIC, 8);
  fclose(f);
  if (!marked) return false;

  size_t len;
  unsigned char *data = (unsigned char *)file_read(path, &len);
  size_t size = data ? payload_size(data, len) : 0;
  if (!size) { free(data); return false; }
  const unsigned char *p = data + len - size, *end = data + len - 16;
  uint32_t n, from, to;
  bool ok = get_u32(&p, end, &n) && n > 0 && n <= MAX_MODULES;
  for (uint32_t i = 0; ok && i < n; i++) {
    Module *m = &modules[nmodules];
    m->name = get_text(&p, end);
    m->source = m->name ? get_text(&p, end) : NULL;
    snprintf(m->key, sizeof m->key, "@%d", nmodules);
    ok = m->source != NULL;
    if (ok) nmodules++;
  }
  ok = ok && get_u32(&p, end, &n) && n <= MAX_LINKS;
  for (uint32_t i = 0; ok && i < n; i++) {
    ok = get_u32(&p, end, &from) && get_u32(&p, end, &to) && to < (uint32_t)nmodules;
    if (!ok) break;
    links[nlinks] = (Link){ (int)from, (int)to, get_text(&p, end) };
    ok = links[nlinks].path != NULL;
    if (ok) nlinks++;
  }
  free(data);
  if (!ok) { fprintf(stderr, "Ayaz: paket bozuk\n"); exit(66); }
  return true;
}

bool package_find(const char *from, const char *path, const char **key, const char **source) {
  int index = atoi(from + 1);
  for (int i = 0; i < nlinks; i++)
    if (links[i].from == index && !strcmp(links[i].path, path)) {
      *key = modules[links[i].to].key;
      *source = modules[links[i].to].source;
      return true;
    }
  return false;
}

int package_run(void) {
  ObjModule *m = module_new(modules[0].name, modules[0].key);
  table_set(&vm.modules, OBJ_VAL(str_cstr(modules[0].key)), OBJ_VAL(m));
  ObjFunc *fn = compile(modules[0].source, m, NULL);
  return fn ? vm_interpret(fn) : 65;
}

/* ---- paketleme ---- */
static const char *base_name(const char *path) {
  const char *name = path;
  for (const char *p = path; *p; p++)
    if (*p == '/' || *p == '\\') name = p + 1;
  return name;
}

static int add_module(const char *full) {
  for (int i = 0; i < nmodules; i++)
    if (!strcmp(modules[i].path, full)) return i;
  if (nmodules >= MAX_MODULES) { fprintf(stderr, "paketle: çok fazla modül\n"); return -1; }
  Module *m = &modules[nmodules];
  snprintf(m->path, sizeof m->path, "%s", full);
  m->source = file_read(full, NULL);
  if (!m->source) { fprintf(stderr, "paketle: dosya açılamadı: %s\n", full); return -1; }
  m->name = (char *)base_name(m->path);
  return nmodules++;
}

/* modüldeki "kullan" satırlarını bulup gerekenleri ekler */
static bool scan(int index) {
  Module *m = &modules[index];
  if (!compile(m->source, module_new(m->name, "."), NULL)) return false;
  char dir[1024];
  snprintf(dir, sizeof dir, "%.*s", (int)(base_name(m->path) - m->path), m->path);
  if (!dir[0]) snprintf(dir, sizeof dir, ".");
  Lexer lexer;
  lexer_init(&lexer, m->source, 1);
  for (Token t = lexer_next(&lexer); t.type != T_EOF; t = lexer_next(&lexer)) {
    if (t.type != T_KULLAN) continue;
    t = lexer_next(&lexer);
    if (t.type == T_STRING) { t.start++; t.len -= 2; }
    else if (t.type != T_NAME) continue;
    char path[1024], full[1024];
    snprintf(path, sizeof path, "%.*s", t.len, t.start);
    if (stdlib_load(module_new(path, "."), path)) continue;
    size_t n = strlen(path);
    const char *ext = n > 8 ? path + n - 8 : "";
    if (!strcmp(ext, ".eklenti") || (n > 4 && !strcmp(path + n - 4, ".dll"))) {
      printf("not: '%s' eklentisi pakete girmez; programın yanına kopyalayın\n", path);
      continue;
    }
    if (!module_resolve(path, dir, full, sizeof full)) {
      fprintf(stderr, "paketle: modül bulunamadı: %s\n", path);
      return false;
    }
    int to = add_module(full);
    if (to < 0) return false;
    if (nlinks >= MAX_LINKS) { fprintf(stderr, "paketle: çok fazla 'kullan'\n"); return false; }
    char *copy = malloc(strlen(path) + 1);
    if (!copy) return false;
    strcpy(copy, path);
    links[nlinks++] = (Link){ index, to, copy };
  }
  return true;
}

int package_build(const char *source, const char *output, const char *stub) {
  char full[1024], self[1024], out[1024];
  full_path(source, full, sizeof full);
  if (add_module(full) < 0) return 66;
  for (int i = 0; i < nmodules; i++)       /* liste gezilirken büyür */
    if (!scan(i)) return 65;

  if (!stub) { exe_path(self, sizeof self); stub = self; }
  size_t len;
  unsigned char *base = (unsigned char *)file_read(stub, &len);
  if (!base) { fprintf(stderr, "paketle: taban ikili okunamadı: %s\n", stub); return 66; }
  len -= payload_size(base, len);

  if (!output) {
    const char *name = base_name(source), *dot = strrchr(name, '.');
    int n = dot ? (int)(dot - name) : (int)strlen(name);
#ifdef _WIN32
    snprintf(out, sizeof out, "%.*s.exe", n, name);
#else
    snprintf(out, sizeof out, "%.*s", n, name);
#endif
    output = out;
  }
  char target[1024];
  full_path(output, target, sizeof target);
  if (!strcmp(target, full)) { fprintf(stderr, "paketle: çıktı kaynak dosyayla aynı olamaz\n"); return 64; }
  FILE *f = file_open(output, "wb");
  if (!f) { fprintf(stderr, "paketle: yazılamadı: %s\n", output); return 73; }
  fwrite(base, 1, len, f);
  free(base);
  long start = ftell(f);
  put_u32(f, (uint32_t)nmodules);
  for (int i = 0; i < nmodules; i++) {
    put_text(f, modules[i].name);
    put_text(f, modules[i].source);
  }
  put_u32(f, (uint32_t)nlinks);
  for (int i = 0; i < nlinks; i++) {
    put_u32(f, (uint32_t)links[i].from);
    put_u32(f, (uint32_t)links[i].to);
    put_text(f, links[i].path);
  }
  uint64_t size = (uint64_t)(ftell(f) - start);
  for (int i = 0; i < 8; i++) fputc((int)((size >> (8 * i)) & 0xff), f);
  fwrite(MAGIC, 1, 8, f);
  bool failed = ferror(f) != 0;
  if (fclose(f) || failed) { fprintf(stderr, "paketle: yazılamadı: %s\n", output); return 73; }
  make_executable(output);
  printf("Hazır: %s (%d modül)\n", output, nmodules);
  return 0;
}
