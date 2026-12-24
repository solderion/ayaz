/* "kullan": modül bulma ve yükleme */
#include "ayaz.h"

static bool file_exists(const char *path) {
  FILE *f = file_open(path, "rb");
  if (f) fclose(f);
  return f != NULL;
}

/* "ad.eklenti" her sistemde o sistemin kitaplık uzantısına çevrilir */
#if defined(_WIN32)
#define NATIVE_SUFFIX ".dll"
#elif defined(__APPLE__)
#define NATIVE_SUFFIX ".dylib"
#else
#define NATIVE_SUFFIX ".so"
#endif

static bool ends_with(const char *s, const char *suffix) {
  size_t n = strlen(s), m = strlen(suffix);
  if (n < m) return false;
  for (size_t i = 0; i < m; i++) {
    char c = s[n - m + i];
    if (c >= 'A' && c <= 'Z') c += 32;
    if (c != suffix[i]) return false;
  }
  return true;
}

/* arama sırası: modülün klasörü, sonra ayaz yanındaki ../kitaplik */
bool module_resolve(const char *path, const char *dir, char *out, int size) {
  char base[1024], exe[1024];
  const char *ext = strrchr(path, '.');
  const char *suffix = ext && !strchr(ext, '/') && !strchr(ext, '\\') ? "" : ".ayaz";
  bool absolute = path[0] == '/' || path[0] == '\\' || (path[0] && path[1] == ':');
  char native[1024];
  if (ends_with(path, ".eklenti")) {
    snprintf(native, sizeof native, "%.*s%s", (int)(strlen(path) - 8), path, NATIVE_SUFFIX);
    path = native;
    suffix = "";
  }
  exe_dir(exe, sizeof exe);
  for (int i = 0; i < 2; i++) {
    if (absolute) snprintf(base, sizeof base, "%s%s", path, suffix);
    else if (i == 0) snprintf(base, sizeof base, "%s/%s%s", dir, path, suffix);
    else snprintf(base, sizeof base, "%s/../kitaplik/%s%s", exe, path, suffix);
    if (file_exists(base)) { full_path(base, out, size); return true; }
  }
  return false;
}

static bool run_module(ObjModule *m, const char *src, ObjStr *path) {
  bool repl = vm.repl;
  vm.repl = false;
  ObjFunc *fn = compile(src, m, NULL);
  vm.repl = repl;
  if (!fn) { vm_error("modül derlenemedi: %s", path->chars); return false; }
  ObjClosure *c = (ObjClosure *)obj_alloc(sizeof *c, O_CLOSURE);
  c->fn = fn;
  Value ignored;
  return vm_call(OBJ_VAL(c), 0, NULL, &ignored);
}

bool vm_import(ObjStr *path, ObjModule *from, Value *result) {
  Value cached;
  char full[1024], dir[1024];
  if (table_get(&vm.modules, OBJ_VAL(path), &cached)) { *result = cached; return true; }
  ObjModule *m = module_new(path->chars, from->dir->chars);
  if (stdlib_load(m, path->chars)) {
    table_set(&vm.modules, OBJ_VAL(path), OBJ_VAL(m));
    *result = OBJ_VAL(m);
    return true;
  }
  const char *base = from->dir->chars;
  char own[1024];
  if (base[0] == '@') {                 /* paketlenmiş program */
    const char *src = NULL, *key_name = NULL;
    if (package_find(base, path->chars, &key_name, &src)) {
      ObjStr *k = str_cstr(key_name);
      if (table_get(&vm.modules, OBJ_VAL(k), &cached)) { *result = cached; return true; }
      m->dir = k;
      table_set(&vm.modules, OBJ_VAL(k), OBJ_VAL(m));
      *result = OBJ_VAL(m);
      if (run_module(m, src, path)) return true;
      table_delete(&vm.modules, OBJ_VAL(k));
      return false;
    }
    exe_dir(own, sizeof own);           /* eklentiler programın yanında aranır */
    base = own;
  }
  if (!module_resolve(path->chars, base, full, sizeof full)) {
    vm_error("modül bulunamadı: %s", path->chars);
    return false;
  }
  ObjStr *key = str_cstr(full);
  if (table_get(&vm.modules, OBJ_VAL(key), &cached)) { *result = cached; return true; }
  snprintf(dir, sizeof dir, "%s", full);
  char *slash = strrchr(dir, '\\'), *fwd = strrchr(dir, '/');
  if (fwd > slash) slash = fwd;
  if (slash) *slash = 0;
  m->dir = str_cstr(dir);
  table_set(&vm.modules, OBJ_VAL(key), OBJ_VAL(m));
  *result = OBJ_VAL(m);

  if (ends_with(full, NATIVE_SUFFIX)) {
    if (extension_load(m, full)) return true;
  } else {
    char *src = file_read(full, NULL);
    if (!src) vm_error("modül okunamadı: %s", full);
    else {
      bool ok = run_module(m, src, path);
      free(src);
      if (ok) return true;
    }
  }
  table_delete(&vm.modules, OBJ_VAL(key));
  return false;
}
