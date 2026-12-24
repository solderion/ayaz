/*
 * Tensör kitaplığının C çekirdeği. Veriler Ayaz'ın düz sayı listeleridir,
 * belleği çöp toplayıcı yönetir; ağır döngüler burada döner.
 */
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "../../include/ayaz_eklenti.h"

static const AyazAPI *ayaz;

/* listeyi C dizisine kopyalar; hata olursa NULL */
static double *oku(AyazDeger l, int *n) {
  if (!ayaz->liste_mi(l)) { ayaz->hata("tensör verisi liste olmalı"); return NULL; }
  *n = ayaz->liste_uzunluk(l);
  double *d = malloc((*n ? *n : 1) * sizeof *d);
  if (!d) { ayaz->hata("bellek yetmedi"); return NULL; }
  for (int i = 0; i < *n; i++) {
    AyazDeger x = ayaz->liste_al(l, i);
    if (!ayaz->sayi_mi(x)) { free(d); ayaz->hata("tensörde yalnızca sayı olabilir"); return NULL; }
    d[i] = ayaz->sayi_al(x);
  }
  return d;
}

static AyazDeger yaz(const double *d, int n) {
  AyazDeger l = ayaz->liste_yap();
  for (int i = 0; i < n; i++) ayaz->liste_ekle(l, ayaz->sayi_yap(d[i]));
  return l;
}

/* ikili(işlem, a, b): b'nin boyu a'nınkini bölmeli (eşit, tek satır ya da tek sayı) */
static int ikili(int argc, AyazDeger *argv, AyazDeger *sonuc) {
  (void)argc;
  const char *islem = ayaz->metin_al(argv[0]);
  if (!islem) return ayaz->hata("ikili: işlem adı bekleniyor");
  int na, nb;
  double *a = oku(argv[1], &na);
  if (!a) return -1;
  double *b = oku(argv[2], &nb);
  if (!b) { free(a); return -1; }
  if (!nb || na % nb) { free(a); free(b); return ayaz->hata("tensör boyutları uyuşmuyor"); }
  for (int i = 0; i < na; i++) {
    double y = b[i % nb];
    switch (islem[0]) {
      case '+': a[i] += y; break;
      case '-': a[i] -= y; break;
      case '*': a[i] *= y; break;
      default: free(a); free(b); return ayaz->hata("ikili: bilinmeyen işlem");
    }
  }
  *sonuc = yaz(a, na);
  free(a); free(b);
  return 0;
}

static int tekli(int argc, AyazDeger *argv, AyazDeger *sonuc) {
  (void)argc;
  const char *islem = ayaz->metin_al(argv[0]);
  if (!islem) return ayaz->hata("tekli: işlem adı bekleniyor");
  int n;
  double *a = oku(argv[1], &n);
  if (!a) return -1;
  for (int i = 0; i < n; i++) {
    if (!strcmp(islem, "relu")) a[i] = a[i] > 0 ? a[i] : 0;
    else if (!strcmp(islem, "relu_türev")) a[i] = a[i] > 0;
    else if (!strcmp(islem, "tanh")) a[i] = tanh(a[i]);
    else if (!strcmp(islem, "sigmoid")) a[i] = 1.0 / (1.0 + exp(-a[i]));
    else { free(a); return ayaz->hata("tekli: bilinmeyen işlem"); }
  }
  *sonuc = yaz(a, n);
  free(a);
  return 0;
}

/* mçarp(a, b, n, k, m): (n×k) @ (k×m) */
static int mcarp(int argc, AyazDeger *argv, AyazDeger *sonuc) {
  (void)argc;
  for (int i = 2; i < 5; i++)
    if (!ayaz->sayi_mi(argv[i])) return ayaz->hata("mçarp: boyutlar sayı olmalı");
  int n = (int)ayaz->sayi_al(argv[2]), k = (int)ayaz->sayi_al(argv[3]), m = (int)ayaz->sayi_al(argv[4]);
  int na, nb;
  double *a = oku(argv[0], &na);
  if (!a) return -1;
  double *b = oku(argv[1], &nb);
  if (!b) { free(a); return -1; }
  double *c = NULL;
  if (n > 0 && k > 0 && m > 0 && (long long)n * k == na && (long long)k * m == nb)
    c = calloc((size_t)n * m, sizeof *c);
  if (!c) { free(a); free(b); return ayaz->hata("mçarp: boyutlar uyuşmuyor"); }
  for (int i = 0; i < n; i++)
    for (int p = 0; p < k; p++) {
      double x = a[i * k + p];
      for (int j = 0; j < m; j++) c[i * m + j] += x * b[p * m + j];
    }
  *sonuc = yaz(c, n * m);
  free(a); free(b); free(c);
  return 0;
}

/* devrik(a, satır, sütun) */
static int devrik(int argc, AyazDeger *argv, AyazDeger *sonuc) {
  (void)argc;
  if (!ayaz->sayi_mi(argv[1]) || !ayaz->sayi_mi(argv[2]))
    return ayaz->hata("devrik: boyutlar sayı olmalı");
  int n = (int)ayaz->sayi_al(argv[1]), m = (int)ayaz->sayi_al(argv[2]), na;
  double *a = oku(argv[0], &na);
  if (!a) return -1;
  double *t = n > 0 && m > 0 && (long long)n * m == na ? malloc(na * sizeof *t) : NULL;
  if (!t) { free(a); return ayaz->hata("devrik: boyutlar uyuşmuyor"); }
  for (int i = 0; i < n; i++)
    for (int j = 0; j < m; j++) t[j * n + i] = a[i * m + j];
  *sonuc = yaz(t, na);
  free(a); free(t);
  return 0;
}

/* indirge(a, boy): yayınlanan boyutun türevini geri toplar */
static int indirge(int argc, AyazDeger *argv, AyazDeger *sonuc) {
  (void)argc;
  int na, boy = ayaz->sayi_mi(argv[1]) ? (int)ayaz->sayi_al(argv[1]) : 0;
  double *a = oku(argv[0], &na);
  if (!a) return -1;
  double *t = boy > 0 && na % boy == 0 ? calloc(boy, sizeof *t) : NULL;
  if (!t) { free(a); return ayaz->hata("indirge: boyutlar uyuşmuyor"); }
  for (int i = 0; i < na; i++) t[i % boy] += a[i];
  *sonuc = yaz(t, boy);
  free(a); free(t);
  return 0;
}

/* adım(değerler, türev, hız): değerleri yerinde günceller */
static int adim(int argc, AyazDeger *argv, AyazDeger *sonuc) {
  (void)argc;
  if (!ayaz->sayi_mi(argv[2])) return ayaz->hata("adım: hız sayı olmalı");
  double hiz = ayaz->sayi_al(argv[2]);
  int n, ng;
  double *v = oku(argv[0], &n);
  if (!v) return -1;
  double *g = oku(argv[1], &ng);
  if (!g) { free(v); return -1; }
  if (n != ng) { free(v); free(g); return ayaz->hata("adım: boyutlar uyuşmuyor"); }
  for (int i = 0; i < n; i++)
    ayaz->liste_ayarla(argv[0], i, ayaz->sayi_yap(v[i] - hiz * g[i]));
  free(v); free(g);
  *sonuc = ayaz->bos_yap();
  return 0;
}

AYAZ_EKLENTI(api, modul) {
  if (api->surum < 2) return 1;
  ayaz = api;
  api->islev_ekle(modul, "ikili", ikili, 3);
  api->islev_ekle(modul, "tekli", tekli, 2);
  api->islev_ekle(modul, "mçarp", mcarp, 5);
  api->islev_ekle(modul, "devrik", devrik, 3);
  api->islev_ekle(modul, "indirge", indirge, 2);
  api->islev_ekle(modul, "adım", adim, 3);
  return 0;
}
