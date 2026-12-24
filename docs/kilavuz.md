# Ayaz Dil Kılavuzu

Ayaz, anahtar sözcükleri ve hata mesajları Türkçe olan, küçük ve hızlı bir programlama dilidir. Bu kılavuz 0.1.0 sürümünü anlatır.

## İçindekiler

1. [Başlarken](#1-başlarken)
2. [Değişkenler ve türler](#2-değişkenler-ve-türler)
3. [İşleçler](#3-işleçler)
4. [Metinler](#4-metinler)
5. [Koşullar ve döngüler](#5-koşullar-ve-döngüler)
6. [Listeler ve sözlükler](#6-listeler-ve-sözlükler)
7. [İşlevler](#7-işlevler)
8. [Sınıflar](#8-sınıflar)
9. [Hata yönetimi](#9-hata-yönetimi)
10. [Kitaplıklar](#10-kitaplıklar)
11. [C ile eklenti yazmak](#11-c-ile-eklenti-yazmak)
12. [Başvuru](#12-başvuru)

## 1. Başlarken

Ayaz Windows, Linux ve macOS için yazılmıştır; şu ana kadar yalnızca Windows'ta denenmiştir.

Windows'ta derlemek için Visual Studio C++ araçları ve `clang` gerekir. Proje klasöründe:

```powershell
./scripts/derle.ps1
```

Ortaya `bin\ayaz.exe` çıkar. Linux ve macOS'ta bir C derleyicisi (`gcc` ya da `clang`) yeterlidir ve `bin/ayaz` üretilir:

```sh
sh scripts/derle.sh
```

Kullanım biçimleri:

| Komut | Ne yapar |
|---|---|
| `ayaz program.ayaz` | Dosyayı çalıştırır |
| `ayaz -k "yazdır(1 + 2)"` | Verilen kodu çalıştırır |
| `ayaz` | Etkileşimli kipi açar (`çık` ile kapanır) |
| `ayaz denetle program.ayaz` | Çalıştırmadan yazım hatalarını denetler |
| `ayaz paketle program.ayaz` | Tek dosyalık çalıştırılabilir program üretir |
| `ayaz --sürüm` | Sürümü yazar |
| `ayaz --yardım` | Yardımı yazar |

İlk programınızı `merhaba.ayaz` adıyla UTF-8 olarak kaydedin:

```ayaz
yazdır("Merhaba dünya!")
```

Temel yazım kuralları:

- Her deyim kendi satırına yazılır. Aynı satıra birden çok deyim yazmak için `;` kullanılır.
- Bloklar `son` ile kapanır. Girinti zorunlu değildir ama okumayı kolaylaştırır.
- `#` işaretinden satır sonuna kadar olan kısım açıklamadır.
- Adlarda Türkçe harfler kullanılabilir. Büyük ve küçük harf ayrıdır.

### Tek dosyalık program üretmek

```powershell
ayaz paketle program.ayaz -o program.exe
```

Ortaya çıkan dosya, Ayaz kurulu olmayan bir bilgisayarda da çalışır. `kullan` ile yüklenen `.ayaz` modülleri içine konur. C eklentileri içine konmaz; programın yanına kopyalanmalıdır. Kaynak kodunuz dosyanın içinde düz metin olarak durur, gizlenmez.

Başka bir sistem için paketlemek isterseniz o sistemde derlenmiş `ayaz` ikilisini taban olarak verin:

```powershell
ayaz paketle program.ayaz -o program --taban ayaz-linux
```

Linux ya da macOS'a kopyaladıktan sonra `chmod +x program` gerekir. macOS'ta sonuna veri eklenen dosyanın imzası bozulabileceği için ek imzalama istenebilir.

### VS Code eklentisi

```powershell
python scripts/vscode_paketle.py
```

```powershell
code --install-extension bin/ayaz-vscode-0.2.0.vsix
```

Eklenti renklendirme, hazır kod parçacıkları, kaydederken hata denetimi ve çalıştırma düğmesi (`Ctrl+F5`) sağlar. Derlenmiş `ayaz` paketin içine konduğu için ayrıca ayar gerekmez. Ayaz'ı yeniden derlerseniz eklentiyi de yeniden paketleyip kurun.

## 2. Değişkenler ve türler

`değişken` yeni bir ad tanımlar, `sabit` sonradan değiştirilemeyen bir ad tanımlar.

```ayaz
değişken yaş = 30
sabit ÜLKE = "Türkiye"
değişken henüz_yok          # değeri: boş
yaş = yaş + 1
yaş += 1
yazdır(yaş, ÜLKE, henüz_yok)
```

Tanımlanmamış bir ada atama yapmak hatadır. Blok içinde tanımlanan değişken yalnızca o blokta geçerlidir.

| Tür | Örnek | `tür(x)` sonucu |
|---|---|---|
| Sayı | `42`, `3.14`, `1_000_000`, `2e3` | `"sayı"` |
| Metin | `"Ayaz"`, `'Ayaz'` | `"metin"` |
| Mantık | `doğru`, `yanlış` | `"mantık"` |
| Boş | `boş` | `"boş"` |
| Liste | `[1, 2, 3]` | `"liste"` |
| Sözlük | `{"a": 1}` | `"sözlük"` |
| İşlev | `işlev(x) döndür x son` | `"işlev"` |
| Sınıf nesnesi | `Kedi("Pamuk")` | sınıfın adı |

Sayıların tamamı 64 bit kayan noktalıdır. Koşullarda yalnızca `boş` ve `yanlış` olumsuz sayılır; `0` ve `""` olumludur.

Tür dönüştürme:

```ayaz
doğrula(sayı("12.5") == 12.5)
doğrula(sayı("elma") == boş)    # çevrilemezse boş döner
doğrula(metin(12) == "12")
```

## 3. İşleçler

Öncelik sırası (yukarıdan aşağıya artar):

| İşleç | Anlamı |
|---|---|
| `veya` | ya biri ya öteki |
| `ve` | ikisi de |
| `değil` | olumsuzlama |
| `==` `!=` `<` `<=` `>` `>=` `içinde` | karşılaştırma, üyelik |
| `..` | aralık (iki uç da dahil) |
| `+` `-` | toplama, çıkarma |
| `*` `/` `%` | çarpma, bölme, kalan |
| `-x` | eksi |
| `^` | üs (sağdan birleşir) |

Atama işleçleri: `=`, `+=`, `-=`, `*=`, `/=`.

```ayaz
doğrula(2 + 3 * 4 == 14)
doğrula(7 / 2 == 3.5)
doğrula(2 ^ 10 == 1024)
doğrula(-2 ^ 2 == -4)
doğrula((boş veya "varsayılan") == "varsayılan")
doğrula(3 içinde [1, 2, 3])
```

Sıfıra bölmek hatadır. `+` iki sayıyı, iki metni ya da iki listeyi toplar; metinle sayıyı toplamaz.

## 4. Metinler

Çift tırnaklı metinlerde `{ifade}` yerine ifadenin değeri konur. Tek tırnaklı metinlerde süslü parantez olduğu gibi kalır.

```ayaz
değişken ad = "Elif"
yazdır("Merhaba {ad}, 2 + 2 = {2 + 2}")
yazdır('Bu {ad} değişmez')
yazdır("Süslü parantez: \{ }")
```

Kaçış dizileri: `\n` (yeni satır), `\t` (sekme), `\\`, `\"`, `\'`, `\{`.

Uzunluk ve sıra numaraları bayt değil **karakter** sayar. Sıra numarası 0'dan başlar, eksi numara sondan sayar.

```ayaz
değişken s = "çığlık"
doğrula(uzunluk(s) == 6)
doğrula(s[0] == "ç")
doğrula(s[-1] == "k")
doğrula("IŞIK İĞNE".küçük_harf() == "ışık iğne")
doğrula("istanbul".büyük_harf() == "İSTANBUL")
yazdır(["Uşak", "Çorum", "Ceyhan"].sırala())    # ["Ceyhan", "Çorum", "Uşak"]
```

| Yöntem | Sonuç |
|---|---|
| `s.büyük_harf()` / `s.küçük_harf()` | Türkçe kurallarla harf dönüşümü |
| `s.böl(ayraç)` | Parçaların listesi |
| `s.kırp()` | Baştaki ve sondaki boşluklar atılmış metin |
| `s.değiştir(eski, yeni)` | Tüm eşleşmeler değiştirilmiş metin |
| `s.bul(aranan)` | İlk eşleşmenin sırası, yoksa `-1` |
| `s.parça(baş, bitiş)` | `baş` dahil, `bitiş` hariç bölüm |

## 5. Koşullar ve döngüler

`ise` sözcüğü isteğe bağlıdır. `değilse eğer` aynı satıra yazılır ve tüm zincir tek `son` ile kapanır.

```ayaz
değişken puan = 72
eğer puan >= 85 ise
  yazdır("pekiyi")
değilse eğer puan >= 70 ise
  yazdır("iyi")
değilse
  yazdır("geliştirilmeli")
son
```

Döngüler Türkçe cümle dizilişiyle yazılır. `koşul iken`, koşul olumlu olduğu sürece döner:

```ayaz
değişken n = 3
n > 0 iken
  yazdır(n)
  n -= 1
son
```

`... içindeki her ad için` bir aralığın, listenin, metnin ya da sözlüğün (anahtarlarının) üzerinde döner. `kır` döngüden çıkar, `devam` sonraki adıma geçer.

```ayaz
1..10 içindeki her i için
  eğer i % 2 == 0
    devam
  son
  eğer i > 7
    kır
  son
  yaz(i, "")
son
yazdır()

"Ayaz" içindeki her harf için
  yaz(harf, "")
son
yazdır()
```

Aynı döngüler anahtar sözcük başta olacak biçimde de yazılabilir; iki biçim birebir aynı işi yapar:

```ayaz
değişken n = 2
iken n > 0
  n -= 1
son

her i içinde 1..3
  yazdır(i)
son
```

`iken` ve `içindeki` sözcükleri, önlerindeki ifadeyle aynı satırda olmalıdır.

## 6. Listeler ve sözlükler

```ayaz
değişken l = [3, 1, 2]
l.ekle(4)
l[0] = 30
yazdır(l, uzunluk(l), l[-1])

değişken sondaki = l.çıkar()      # son öğeyi çıkarır
değişken ilk = l.çıkar(0)         # verilen sıradakini çıkarır
doğrula(sondaki == 4 ve ilk == 30)
```

| Liste yöntemi | Sonuç |
|---|---|
| `l.ekle(x)` | Sona ekler |
| `l.çıkar()` / `l.çıkar(i)` | Çıkarır ve döndürür |
| `l.sırala()` / `l.sırala(önce_mi)` | Listeyi yerinde sıralar |
| `l.ters()` | Listeyi yerinde ters çevirir |
| `l.birleştir(ayraç)` | Tek metne dönüştürür |
| `l.eşle(f)` | Her öğeye `f` uygulanmış yeni liste |
| `l.süz(f)` | `f` olumlu olan öğelerden yeni liste |
| `l.parça(baş, bitiş)` | Kopya bölüm (`bitiş` hariç) |

`sırala` ve `ters` listenin kendisini değiştirir. Asıl listeyi korumak için önce `l.parça(0, uzunluk(l))` ile kopyalayın.

```ayaz
değişken sayılar = [5, 2, 8, 1]
yazdır(sayılar.eşle(işlev(x) döndür x * x son))
yazdır(sayılar.süz(işlev(x) döndür x > 2 son))
yazdır(sayılar.sırala(işlev(a, b) döndür a > b son))   # büyükten küçüğe
```

Sözlükler anahtarları eklenme sırasıyla saklar:

```ayaz
değişken plaka = {"Ankara": 6, "İzmir": 35}
plaka["Bursa"] = 16
yazdır(plaka["İzmir"], uzunluk(plaka))
yazdır(plaka.al("Van", 0))        # anahtar yoksa verilen değer
doğrula("Bursa" içinde plaka)
plaka.sil("Bursa")
plaka içindeki her şehir için
  yazdır("{şehir}: {plaka[şehir]}")
son
yazdır(plaka.anahtarlar(), plaka.değerler())
```

Olmayan bir anahtarı `[..]` ile okumak hatadır. Listeler ve sözlükler `==` ile içeriklerine göre değil, aynı nesne olup olmadıklarına göre karşılaştırılır.

## 7. İşlevler

```ayaz
işlev alan(en, boy)
  döndür en * boy
son
yazdır(alan(3, 4))
```

`döndür` yazılmazsa işlev `boş` döndürür. Verilen değer sayısı parametre sayısına eşit olmalıdır. İşlevler değer olarak taşınabilir ve dıştaki değişkenleri yakalar:

```ayaz
işlev sayaç()
  değişken s = 0
  döndür işlev()
    s += 1
    döndür s
  son
son

değişken say = sayaç()
say()
doğrula(say() == 2)
```

Bir işlevi çağırırken `(` işlev adıyla aynı satırda olmalıdır.

## 8. Sınıflar

`kur` adlı yöntem nesne oluşturulurken çalışır. `ben` nesnenin kendisidir. Kalıtım `:` ile yazılır, üst sınıfın yöntemlerine `üst` ile erişilir.

```ayaz
sınıf Hayvan
  işlev kur(isim)
    ben.isim = isim
  son

  işlev ses()
    döndür "..."
  son

  işlev tanıt()
    döndür "{ben.isim}: {ben.ses()}"
  son
son

sınıf Kedi : Hayvan
  işlev kur(isim, renk)
    üst.kur(isim)
    ben.renk = renk
  son

  işlev ses()
    döndür "miyav"
  son
son

değişken k = Kedi("Pamuk", "beyaz")
yazdır(k.tanıt())
yazdır(tür(k), k.renk)
```

## 9. Hata yönetimi

`fırlat` herhangi bir değeri hata olarak fırlatır. `dene ... yakala ad ... son` onu yakalar. Çalışma sırasındaki hatalar (sıfıra bölme, sınır dışı erişim gibi) metin olarak yakalanır.

```ayaz
işlev böl(a, b)
  eğer b == 0
    fırlat {"kod": 1, "mesaj": "bölen sıfır olamaz"}
  son
  döndür a / b
son

dene
  böl(1, 0)
yakala h
  yazdır(h["mesaj"])
son

dene
  değişken l = [1]
  yazdır(l[5])
yakala h
  yazdır("yakalandı:", h)
son
```

Yakalanmayan hata, dosya adı ve satır numaralarıyla yazılır ve program 1 koduyla biter.

`doğrula(koşul, açıklama)` koşul olumsuzsa hata fırlatır; testlerde kullanışlıdır.

## 10. Kitaplıklar

`kullan` bir modülü yükler; modülün üyelerine `.` ile erişilir.

```ayaz
kullan matematik
kullan istatistik
yazdır(matematik.karekök(81))
yazdır(istatistik.ortalama([1, 2, 3, 4]))
```

### Kendi kitaplığınız

`.ayaz` dosyasının en dış düzeyinde tanımlanan her ad dışarıya açıktır. Örneğin `selam.ayaz`:

```text
işlev ver(kime)
  döndür "Selam {kime}"
son
```

Aynı klasördeki programdan:

```text
kullan "selam"
yazdır(selam.ver("Ayşe"))

kullan "selam" olarak s
yazdır(s.ver("Ali"))
```

Arama sırası: önce hazır modüller, sonra programın klasörü, sonra `ayaz.exe` yanındaki `..\kitaplik` klasörü. Bir modül program boyunca bir kez çalıştırılır.

### Hazır modüller

**`matematik`**: `karekök(x)`, `mutlak(x)`, `taban(x)`, `tavan(x)`, `yuvarla(x)`, `tamsayı(x)`, `üs(a, b)`, `sin(x)`, `cos(x)`, `tan(x)`, `log(x)`, `log10(x)`, `rastgele()` (0 ile 1 arası), `rastgele_tam(a, b)` (iki uç dahil), `pi`, `sonsuz`

**`dosya`**: `oku(yol)`, `yaz(yol, metin)`, `ekle(yol, metin)`, `var_mı(yol)`, `sil(yol)`

```ayaz
kullan dosya
dosya.yaz("notlar.txt", "birinci\nikinci")
dosya.oku("notlar.txt").böl("\n") içindeki her satır için
  yazdır(satır)
son
dosya.sil("notlar.txt")
```

Dosya yolları programın bulunduğu klasöre göre değil, komutu çalıştırdığınız klasöre göre aranır.

**`zaman`**: `saat()` (süre ölçmek için saniye), `şimdi()` (1970'ten beri saniye), `tarih()` (`GG.AA.YYYY SS:DD:sn`)

**`sistem`**: `argümanlar()` (programa verilen değerler), `çık(kod)`

## 11. C ile eklenti yazmak

Hızın önemli olduğu yerde işlevler C ile yazılıp DLL olarak yüklenebilir. Arayüz [`include/ayaz_eklenti.h`](../include/ayaz_eklenti.h) dosyasındadır.

```c
#include "ayaz_eklenti.h"

static const AyazAPI *ayaz;

static int kare(int argc, AyazDeger *argv, AyazDeger *sonuc) {
  if (!ayaz->sayi_mi(argv[0])) return ayaz->hata("kare bir sayı bekliyor");
  double x = ayaz->sayi_al(argv[0]);
  *sonuc = ayaz->sayi_yap(x * x);
  return 0;
}

AYAZ_EKLENTI(api, modul) {
  ayaz = api;
  api->islev_ekle(modul, "kare", kare, 1);
  return 0;
}
```

Visual Studio komut isteminde derleyin ve Ayaz'dan yükleyin. Adın sonundaki `.eklenti`, Windows'ta `.dll`, Linux'ta `.so`, macOS'ta `.dylib` olarak çözülür:

```powershell
clang -O3 -shared -I include eklentim.c -o eklentim.dll
```

```text
kullan "eklentim.eklenti" olarak e
yazdır(e.kare(12))
```

Eklentiler sayı, metin, mantık, boş, liste ve sözlük alıp verebilir:

| Tür | İşlevler |
|---|---|
| Sayı, metin | `sayi_mi`, `sayi_al`, `sayi_yap`, `metin_mi`, `metin_al`, `metin_yap` |
| Mantık, boş | `mantik_mi`, `mantik_al`, `mantik_yap`, `bos_mu`, `bos_yap` |
| Liste | `liste_mi`, `liste_yap`, `liste_uzunluk`, `liste_al`, `liste_ayarla`, `liste_ekle` |
| Sözlük | `sozluk_mi`, `sozluk_yap`, `sozluk_uzunluk`, `sozluk_al`, `sozluk_ayarla`, `sozluk_sil`, `sozluk_gez` |
| İşlev | `islev_mi`, `cagir` |

Liste alıp toplamını döndüren bir işlev:

```c
static int topla(int argc, AyazDeger *argv, AyazDeger *sonuc) {
  if (!ayaz->liste_mi(argv[0])) return ayaz->hata("topla bir liste bekliyor");
  double t = 0;
  for (int i = 0; i < ayaz->liste_uzunluk(argv[0]); i++)
    t += ayaz->sayi_al(ayaz->liste_al(argv[0], i));   /* sayı olmayan öğe 0 sayılır */
  *sonuc = ayaz->sayi_yap(t);
  return 0;
}
```

Sözlüğün tüm çiftlerini gezmek için:

```c
AyazDeger anahtar, deger;
int imlec = 0;
while (ayaz->sozluk_gez(sozluk, &imlec, &anahtar, &deger)) {
  /* anahtar ve deger ile çalışın */
}
```

### Ayaz işlevini geri çağırmak

Eklenti, kendisine verilen bir Ayaz işlevini `cagir` ile çalıştırabilir:

```c
AyazDeger oge = ayaz->liste_al(argv[0], 0), r;
if (ayaz->cagir(argv[1], 1, &oge, &r)) return -1;   /* hata Ayaz'a iletilir */
```

`cagir` sıfırdan farklı dönerse `hata` çağırmadan hemen `-1` döndürün. Geri çağrılan kod listeyi ya da sözlüğü değiştirebilir; uzunluğu her adımda yeniden okuyun. `sozluk_gez` sürerken sözlük değişirse bazı çiftler atlanabilir ya da yinelenebilir.

### Sürüm ve ömür kuralları

Liste ve sözlük işlevleri arayüzün 2., geri çağırma 3. sürümüyle geldi; eklenti yüklenirken ihtiyaç duyduğu sürümü denetlemeli (`api->surum < 3` ise 1 döndürmeli). Arayüz yalnızca Ayaz'ın çağırdığı iş parçacığından kullanılabilir. `AyazDeger` değerlerini ve `metin_al` ile alınan işaretçiyi çağrı bittikten sonra saklamayın. Eklenti, programınızla aynı yetkilerle çalışır; yalnızca güvendiğiniz DLL dosyalarını yükleyin.

## 12. Başvuru

### Her yerde hazır işlevler

| İşlev | Ne yapar |
|---|---|
| `yazdır(a, b, ...)` | Değerleri boşlukla ayırıp yazar, satır atlar |
| `yaz(a, b, ...)` | Aynısı, satır atlamadan |
| `oku(soru)` | Klavyeden bir satır okur; girdi bittiyse `boş` |
| `uzunluk(x)` | Metin, liste ya da sözlüğün uzunluğu |
| `tür(x)` | Türün adı |
| `metin(x)` | Metne çevirir |
| `sayı(x)` | Sayıya çevirir, olmazsa `boş` |
| `doğrula(koşul, açıklama)` | Koşul olumsuzsa hata verir |

```ayaz
değişken ad = oku("Adınız: ")
yazdır("Merhaba {ad}")
```

### Ayrılmış sözcükler

Bunlar değişken ya da işlev adı olamaz:

`ben` `boş` `değil` `değilse` `değişken` `dene` `devam` `doğru` `döndür` `eğer` `fırlat` `her` `için` `içinde` `içindeki` `iken` `ise` `işlev` `kır` `kullan` `olarak` `sabit` `sınıf` `son` `üst` `ve` `veya` `yakala` `yanlış`

### Bu sürümün sınırları

- Yalnızca Windows'ta denenmiştir; Linux ve macOS derlemesi henüz doğrulanmamıştır.
- Web ve mobil hedefleri yoktur.
- Paket yöneticisi, ağ ve arayüz kitaplıkları yoktur.
- Program makine koduna derlenmez; Ayaz'ın sanal makinesinde çalışır.
- En fazla yaklaşık 8000 iç içe işlev çağrısı yapılabilir.
