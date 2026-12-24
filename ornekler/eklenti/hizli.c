/* Örnek Ayaz eklentisi: ağır hesabı C ile yapmak */
#include "../../include/ayaz_eklenti.h"

static const AyazAPI *ayaz;

static int asal_say(int argc, AyazDeger *argv, AyazDeger *sonuc) {
  (void)argc;
  if (!ayaz->sayi_mi(argv[0])) return ayaz->hata("asal_say bir sayı bekliyor");
  int sinir = (int)ayaz->sayi_al(argv[0]), adet = 0;
  for (int n = 2; n <= sinir; n++) {
    int asal = 1;
    for (int b = 2; b * b <= n; b++)
      if (n % b == 0) { asal = 0; break; }
    adet += asal;
  }
  *sonuc = ayaz->sayi_yap(adet);
  return 0;
}

/* liste alır, sayı döndürür */
static int topla(int argc, AyazDeger *argv, AyazDeger *sonuc) {
  (void)argc;
  if (!ayaz->liste_mi(argv[0])) return ayaz->hata("topla bir liste bekliyor");
  double t = 0;
  int n = ayaz->liste_uzunluk(argv[0]);
  for (int i = 0; i < n; i++) {
    AyazDeger d = ayaz->liste_al(argv[0], i);
    if (!ayaz->sayi_mi(d)) return ayaz->hata("topla: listede sayı olmayan öğe var");
    t += ayaz->sayi_al(d);
  }
  *sonuc = ayaz->sayi_yap(t);
  return 0;
}

/* liste alır, sözlük döndürür: her öğe kaç kez geçiyor */
static int sayim(int argc, AyazDeger *argv, AyazDeger *sonuc) {
  (void)argc;
  if (!ayaz->liste_mi(argv[0])) return ayaz->hata("sayım bir liste bekliyor");
  AyazDeger s = ayaz->sozluk_yap();
  int n = ayaz->liste_uzunluk(argv[0]);
  for (int i = 0; i < n; i++) {
    AyazDeger oge = ayaz->liste_al(argv[0], i), onceki;
    double adet = ayaz->sozluk_al(s, oge, &onceki) ? ayaz->sayi_al(onceki) : 0;
    ayaz->sozluk_ayarla(s, oge, ayaz->sayi_yap(adet + 1));
  }
  *sonuc = s;
  return 0;
}

/* sözlük alır, [anahtar, değer] çiftlerinden liste döndürür */
static int ciftler(int argc, AyazDeger *argv, AyazDeger *sonuc) {
  (void)argc;
  if (!ayaz->sozluk_mi(argv[0])) return ayaz->hata("çiftler bir sözlük bekliyor");
  AyazDeger liste = ayaz->liste_yap(), anahtar, deger;
  int imlec = 0;
  while (ayaz->sozluk_gez(argv[0], &imlec, &anahtar, &deger)) {
    AyazDeger cift = ayaz->liste_yap();
    ayaz->liste_ekle(cift, anahtar);
    ayaz->liste_ekle(cift, deger);
    ayaz->liste_ekle(liste, cift);
  }
  *sonuc = liste;
  return 0;
}

/* dönüştür(liste, f): her öğe için Ayaz işlevini çağırır */
static int donustur(int argc, AyazDeger *argv, AyazDeger *sonuc) {
  (void)argc;
  if (!ayaz->liste_mi(argv[0]) || !ayaz->islev_mi(argv[1]))
    return ayaz->hata("dönüştür bir liste ve bir işlev bekliyor");
  AyazDeger yeni = ayaz->liste_yap();
  for (int i = 0; i < ayaz->liste_uzunluk(argv[0]); i++) {
    AyazDeger oge = ayaz->liste_al(argv[0], i), r;
    if (ayaz->cagir(argv[1], 1, &oge, &r)) return -1;
    ayaz->liste_ekle(yeni, r);
  }
  *sonuc = yeni;
  return 0;
}

/* en_iyi(liste, önce_mi): karşılaştırıcıya göre ilk sırada gelen öğe */
static int en_iyi(int argc, AyazDeger *argv, AyazDeger *sonuc) {
  (void)argc;
  if (!ayaz->liste_mi(argv[0]) || !ayaz->islev_mi(argv[1]))
    return ayaz->hata("en_iyi bir liste ve bir işlev bekliyor");
  AyazDeger iyi = ayaz->liste_al(argv[0], 0);
  for (int i = 1; i < ayaz->liste_uzunluk(argv[0]); i++) {
    AyazDeger cift[2] = { ayaz->liste_al(argv[0], i), iyi }, r;
    if (ayaz->cagir(argv[1], 2, cift, &r)) return -1;
    if (ayaz->mantik_al(r)) iyi = cift[0];
  }
  *sonuc = iyi;
  return 0;
}

AYAZ_EKLENTI(api, modul) {
  if (api->surum < 3) return 1;   /* geri çağırma sürüm 3 ile geldi */
  ayaz = api;
  api->islev_ekle(modul, "asal_say", asal_say, 1);
  api->islev_ekle(modul, "topla", topla, 1);
  api->islev_ekle(modul, "sayım", sayim, 1);
  api->islev_ekle(modul, "çiftler", ciftler, 1);
  api->islev_ekle(modul, "dönüştür", donustur, 2);
  api->islev_ekle(modul, "en_iyi", en_iyi, 2);
  return 0;
}
