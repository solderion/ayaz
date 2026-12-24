/*
 * Ayaz eklenti arayüzü: C/C++ ile hızlı kitaplık yazmak için.
 *
 *   AYAZ_EKLENTI(api, modul) {
 *     api->islev_ekle(modul, "iki_kati", iki_kati, 1);
 *     return 0;
 *   }
 *
 * DLL olarak derleyip Ayaz'dan:  kullan "eklentim.dll" olarak e
 *
 * Değerler (AyazDeger) yalnızca işlev çağrısı boyunca geçerlidir; çağrı
 * bittikten sonra saklamayın. Ayaz yalnızca tek iş parçacığından çağrılabilir.
 */
#ifndef AYAZ_EKLENTI_H
#define AYAZ_EKLENTI_H
#include <stdint.h>

#define AYAZ_API_SURUMU 3

typedef uint64_t AyazDeger;
typedef void *AyazModul;
/* 0: başarılı, başka değer: hata (önce api->hata çağrılmalı) */
typedef int (*AyazIslev)(int argc, AyazDeger *argv, AyazDeger *sonuc);

typedef struct {
  int surum;
  void (*islev_ekle)(AyazModul modul, const char *ad, AyazIslev islev, int parametre_sayisi);
  int (*sayi_mi)(AyazDeger d);
  int (*metin_mi)(AyazDeger d);
  double (*sayi_al)(AyazDeger d);
  const char *(*metin_al)(AyazDeger d);   /* UTF-8; metin değilse NULL */
  AyazDeger (*sayi_yap)(double s);
  AyazDeger (*metin_yap)(const char *utf8);
  int (*hata)(const char *mesaj);         /* her zaman -1 döndürür */

  /* ---- sürüm 2 (yeni alanlar hep sona eklenir) ---- */
  int (*bos_mu)(AyazDeger d);
  AyazDeger (*bos_yap)(void);
  int (*mantik_mi)(AyazDeger d);
  int (*mantik_al)(AyazDeger d);          /* doğru ise 1 */
  AyazDeger (*mantik_yap)(int m);

  /* Listeler. Sıra 0'dan başlar. Yazma işlevleri hata durumunda -1 döndürür. */
  int (*liste_mi)(AyazDeger d);
  AyazDeger (*liste_yap)(void);
  int (*liste_uzunluk)(AyazDeger l);                     /* liste değilse 0 */
  AyazDeger (*liste_al)(AyazDeger l, int sira);          /* sınır dışıysa boş */
  int (*liste_ayarla)(AyazDeger l, int sira, AyazDeger d);
  int (*liste_ekle)(AyazDeger l, AyazDeger d);

  /* Sözlükler */
  int (*sozluk_mi)(AyazDeger d);
  AyazDeger (*sozluk_yap)(void);
  int (*sozluk_uzunluk)(AyazDeger s);                    /* sözlük değilse 0 */
  /* bulunduysa 1 döndürür ve *deger'i doldurur */
  int (*sozluk_al)(AyazDeger s, AyazDeger anahtar, AyazDeger *deger);
  int (*sozluk_ayarla)(AyazDeger s, AyazDeger anahtar, AyazDeger deger);
  int (*sozluk_sil)(AyazDeger s, AyazDeger anahtar);     /* silindiyse 1 */
  /* Tüm çiftleri ekleme sırasıyla gezer. *imlec 0 ile başlar; bitince 0 döner.
     Gezerken sözlüğe yeni anahtar eklemeyin. */
  int (*sozluk_gez)(AyazDeger s, int *imlec, AyazDeger *anahtar, AyazDeger *deger);

  /* ---- sürüm 3: Ayaz işlevlerini geri çağırma ---- */
  int (*islev_mi)(AyazDeger d);           /* çağrılabilir mi? (işlev ya da sınıf) */
  /* 0: başarılı. Sıfırdan farklıysa Ayaz'da hata oluşmuştur: api->hata
     çağırmadan hemen -1 döndürün; hata Ayaz koduna iletilir.
     sonuc NULL olabilir. */
  int (*cagir)(AyazDeger islev, int argc, const AyazDeger *argv, AyazDeger *sonuc);
} AyazAPI;

#ifdef _WIN32
#define AYAZ_DISA __declspec(dllexport)
#else
#define AYAZ_DISA
#endif

#define AYAZ_EKLENTI(api, modul) AYAZ_DISA int ayaz_yukle(const AyazAPI *api, AyazModul modul)

#endif
