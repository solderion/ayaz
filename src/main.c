/* Ayaz komut satırı: dosya çalıştırma, -k ve etkileşimli kip */
#include "ayaz.h"

#define VERSION "0.2.0"

static int run_source(const char *src, ObjModule *m) {
  ObjFunc *fn = compile(src, m, NULL);
  return fn ? vm_interpret(fn) : 65;
}

static void repl(void) {
  vm.repl = true;
  ObjModule *m = module_new("kabuk", ".");
  table_set(&vm.modules, OBJ_VAL(str_cstr("<kabuk>")), OBJ_VAL(m));
  printf("Ayaz " VERSION "  (çıkmak için 'çık' yazın)\n");
  char line[4096];
  static char src[1 << 16];
  size_t n = 0;
  for (;;) {
    printf(n ? "... " : "ayaz> ");
    fflush(stdout);
    if (!console_read_line(line, sizeof line)) break;
    if (!n && !strcmp(line, "çık")) break;
    size_t len = strlen(line);
    if (n + len + 2 > sizeof src) { fprintf(stderr, "girdi çok uzun\n"); n = 0; continue; }
    memcpy(src + n, line, len);
    n += len;
    src[n++] = '\n';
    src[n] = 0;
    bool incomplete = false;
    ObjFunc *fn = compile(src, m, &incomplete);
    if (!fn && incomplete && len) continue;   /* blok henüz bitmedi */
    if (!fn && incomplete) fprintf(stderr, "sözdizimi hatası: blok kapatılmadı\n");
    if (fn) vm_interpret(fn);
    n = 0;
  }
}

int main(int argc, char **argv) {
  platform_init(&argc, &argv);
  vm_init();
  if (package_open()) {                 /* paketlenmiş program: her şey ona ait */
    vm.argc = argc - 1;
    vm.argv = argv + 1;
    return package_run();
  }
  if (argc < 2) { repl(); return 0; }
  if (!strcmp(argv[1], "--sürüm") || !strcmp(argv[1], "-v")) {
    printf("Ayaz " VERSION "\n");
    return 0;
  }
  if (!strcmp(argv[1], "--yardım") || !strcmp(argv[1], "-h")) {
    printf("Kullanım:\n  ayaz                 etkileşimli kip\n"
           "  ayaz dosya.ayaz ...  programı çalıştır\n"
           "  ayaz -k \"kod\"        kodu çalıştır\n"
           "  ayaz denetle dosya.ayaz   çalıştırmadan hata denetimi\n"
           "  ayaz paketle dosya.ayaz [-o çıktı] [--taban ayaz_ikilisi]\n"
           "                       tek dosyalık program üret\n  ayaz --sürüm\n");
    return 0;
  }
  if (!strcmp(argv[1], "denetle")) {
    if (argc != 3) { fprintf(stderr, "Kullanım: ayaz denetle dosya.ayaz\n"); return 64; }
    char *code = file_read(argv[2], NULL);
    if (!code) { fprintf(stderr, "Ayaz: dosya açılamadı: %s\n", argv[2]); return 66; }
    ObjFunc *fn = compile(code, module_new(argv[2], "."), NULL);
    free(code);
    return fn ? 0 : 65;
  }
  if (!strcmp(argv[1], "paketle")) {
    const char *source = NULL, *output = NULL, *stub = NULL;
    for (int i = 2; i < argc; i++) {
      if (!strcmp(argv[i], "-o") && i + 1 < argc) output = argv[++i];
      else if (!strcmp(argv[i], "--taban") && i + 1 < argc) stub = argv[++i];
      else if (!source) source = argv[i];
      else { source = NULL; break; }
    }
    if (!source) {
      fprintf(stderr, "Kullanım: ayaz paketle dosya.ayaz [-o çıktı] [--taban ayaz_ikilisi]\n");
      return 64;
    }
    return package_build(source, output, stub);
  }
  if (!strcmp(argv[1], "-k")) {
    if (argc < 3) { fprintf(stderr, "-k sonrasında kod bekleniyor\n"); return 64; }
    vm.argc = argc - 3;
    vm.argv = argv + 3;
    return run_source(argv[2], module_new("komut", "."));
  }
  vm.argc = argc - 2;
  vm.argv = argv + 2;
  char full[1024], dir[1024];
  full_path(argv[1], full, sizeof full);
  char *src = file_read(full, NULL);
  if (!src) { fprintf(stderr, "Ayaz: dosya açılamadı: %s\n", argv[1]); return 66; }
  snprintf(dir, sizeof dir, "%s", full);
  char *slash = strrchr(dir, '\\'), *fwd = strrchr(dir, '/');
  if (fwd > slash) slash = fwd;
  if (slash) *slash = 0;
  const char *name = slash ? full + (slash - dir) + 1 : full;
  ObjModule *m = module_new(name, dir);
  table_set(&vm.modules, OBJ_VAL(str_cstr(full)), OBJ_VAL(m));
  int code = run_source(src, m);
  free(src);
  return code;
}
