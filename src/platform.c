/* Windows'a (ve diğer sistemlere) özgü kısımlar; her şey UTF-8 */
#include "ayaz.h"

#ifdef _WIN32
#include <windows.h>
#include <shellapi.h>

static void widen(const char *s, wchar_t *out, int size) {
  if (!MultiByteToWideChar(CP_UTF8, 0, s, -1, out, size)) out[0] = 0;
}
static void narrow(const wchar_t *s, char *out, int size) {
  if (!WideCharToMultiByte(CP_UTF8, 0, s, -1, out, size, NULL, NULL)) out[0] = 0;
}

void platform_init(int *argc, char ***argv) {
  SetConsoleOutputCP(CP_UTF8);
  SetConsoleCP(CP_UTF8);
  int n;
  wchar_t **w = CommandLineToArgvW(GetCommandLineW(), &n);
  if (!w) return;
  char **a = malloc((n + 1) * sizeof *a);
  for (int i = 0; i < n; i++) {
    int size = (int)wcslen(w[i]) * 3 + 1;
    a[i] = malloc(size);
    narrow(w[i], a[i], size);
  }
  a[n] = NULL;
  LocalFree(w);
  *argc = n;
  *argv = a;
}

FILE *file_open(const char *path, const char *mode) {
  wchar_t wp[1024], wm[8];
  widen(path, wp, 1024);
  widen(mode, wm, 8);
  return _wfopen(wp, wm);
}

bool console_read_line(char *buf, int size) {
  HANDLE in = GetStdHandle(STD_INPUT_HANDLE);
  DWORD mode, n = 0;
  if (GetConsoleMode(in, &mode)) {   /* klavyeden Türkçe karakter için */
    static wchar_t w[2048];
    if (!ReadConsoleW(in, w, 2047, &n, NULL) || !n || w[0] == 26) return false;
    w[n] = 0;
    narrow(w, buf, size);
  } else if (!fgets(buf, size, stdin)) {
    return false;
  }
  buf[strcspn(buf, "\r\n")] = 0;
  return true;
}

double clock_seconds(void) {
  LARGE_INTEGER f, c;
  QueryPerformanceFrequency(&f);
  QueryPerformanceCounter(&c);
  return (double)c.QuadPart / (double)f.QuadPart;
}

void full_path(const char *path, char *out, int size) {
  wchar_t wp[1024], full[1024];
  widen(path, wp, 1024);
  if (GetFullPathNameW(wp, 1024, full, NULL)) narrow(full, out, size);
  else snprintf(out, size, "%s", path);
}

void exe_path(char *out, int size) {
  wchar_t w[1024];
  GetModuleFileNameW(NULL, w, 1024);
  narrow(w, out, size);
}
void make_executable(const char *path) { (void)path; }
void exe_dir(char *out, int size) {
  exe_path(out, size);
  char *slash = strrchr(out, '\\');
  if (slash) *slash = 0;
}

void *library_open(const char *path) {
  wchar_t w[1024];
  widen(path, w, 1024);
  return (void *)LoadLibraryW(w);
}
void *library_symbol(void *lib, const char *name) {
  return (void *)GetProcAddress((HMODULE)lib, name);
}
bool file_remove(const char *path) {
  wchar_t w[1024];
  widen(path, w, 1024);
  return _wremove(w) == 0;
}

#else
#include <time.h>
#include <unistd.h>
#include <dlfcn.h>
#include <sys/stat.h>
#ifdef __APPLE__
#include <mach-o/dyld.h>
#endif

void platform_init(int *argc, char ***argv) { (void)argc; (void)argv; }
FILE *file_open(const char *path, const char *mode) { return fopen(path, mode); }
bool console_read_line(char *buf, int size) {
  if (!fgets(buf, size, stdin)) return false;
  buf[strcspn(buf, "\r\n")] = 0;
  return true;
}
double clock_seconds(void) {
  struct timespec t;
  clock_gettime(CLOCK_MONOTONIC, &t);
  return t.tv_sec + t.tv_nsec * 1e-9;
}
void full_path(const char *path, char *out, int size) {
  char *r = realpath(path, NULL);
  snprintf(out, size, "%s", r ? r : path);
  free(r);
}
void exe_path(char *out, int size) {
#ifdef __APPLE__
  uint32_t n = (uint32_t)size;
  if (_NSGetExecutablePath(out, &n) != 0) out[0] = 0;
#else
  ssize_t n = readlink("/proc/self/exe", out, size - 1);
  out[n > 0 ? n : 0] = 0;
#endif
}
void make_executable(const char *path) { chmod(path, 0755); }
void exe_dir(char *out, int size) {
  exe_path(out, size);
  char *slash = strrchr(out, '/');
  if (slash) *slash = 0;
}
void *library_open(const char *path) { return dlopen(path, RTLD_NOW); }
void *library_symbol(void *lib, const char *name) { return dlsym(lib, name); }
bool file_remove(const char *path) { return remove(path) == 0; }
#endif

char *file_read(const char *path, size_t *len) {
  FILE *f = file_open(path, "rb");
  if (!f) return NULL;
  size_t n = 0, cap = 4096, got;
  char *buf = malloc(cap);
  while (buf && (got = fread(buf + n, 1, cap - n - 1, f)) > 0) {
    n += got;
    if (n + 1 >= cap) buf = realloc(buf, cap *= 2);
  }
  fclose(f);
  if (!buf) return NULL;
  buf[n] = 0;
  if (len) *len = n;
  return buf;
}
