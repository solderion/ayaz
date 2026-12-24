# Ayaz'a kitaplık yazmak ve katkı vermek

Ayaz'da Türkçe bilmek avantajdır: adlar, hata mesajları ve belgeler Türkçe yazılır; `türkçe` gibi kitaplıklar da dilin kurallarını bilen biriyle gelişir.

## Kitaplık yapısı

| Kitaplık | Ne yapar | Nasıl yazıldı |
|---|---|---|
| [`istatistik`](../kitaplik/istatistik.ayaz) | Ortalama, ortanca, sapma | Yalnızca Ayaz |
| [`türkçe`](../kitaplik/türkçe.ayaz) | Heceleme, ünlü uyumu, ekler, sayıyı yazıya çevirme | Yalnızca Ayaz |
| [`grafik`](../kitaplik/grafik.ayaz) | Çizgi, dağılım, sütun, pasta grafikleri (SVG) | Yalnızca Ayaz |
| [`arayüz`](../kitaplik/arayüz.ayaz) | Pencere, düğme, tablo (yalnızca Windows) | Ayaz + [C çekirdeği](../kitaplik/cekirdek/arayuz.c) |
| [`ağ`](../kitaplik/ağ.ayaz) | Yerel ağ taraması (yalnızca Windows) | Ayaz + [C çekirdeği](../kitaplik/cekirdek/ag.c) |
| [`tensör`](../kitaplik/tensör.ayaz) | Matrisler ve otomatik türev | Ayaz + [C çekirdeği](../kitaplik/cekirdek/tensor_cekirdek.c) |
| [`sinir`](../kitaplik/sinir.ayaz) | Sinir ağı katmanları, SGD | `tensör` üzerine Ayaz |

`kitaplik/` içindeki her `.ayaz` dosyası her programdan `kullan "ad"` ile yüklenir.

## Üç adımda yeni kitaplık

1. **Ayaz ile yazın.** `kitaplik/adınız.ayaz` oluşturun. En dış düzeydeki her ad dışarıya açıktır.
2. **Yalnızca yavaş kalan döngüleri C'ye taşıyın.** PyTorch gibi kitaplıklar da böyledir: kullanıcı yüksek düzeyli dilde yazar, ağır hesap alttaki C/C++ kodunda döner. Kaynağı `kitaplik/cekirdek/` altına koyun, derleme komutunu `scripts/derle.ps1` ve `scripts/derle.sh` dosyalarına ekleyin, `kullan "çekirdek_adı.eklenti"` ile yükleyin. Arayüz: [kılavuz, 11. bölüm](kilavuz.md#11-c-ile-eklenti-yazmak).
3. **Test yazın.** `tests/adınız_testi.ayaz` hatasızsa `TAMAM` yazsın; `.github/workflows/derle.yml` dosyasına ekleyin.

Adlandırma: işlev ve sınıf adları Türkçe (`ortalama`, `Doğrusal`), C dosya adları ASCII olsun. Hata mesajları Türkçe ve neyin yanlış olduğunu söyleyen türden olsun.

## Sinir ağı örneği

```ayaz
kullan "tensör" olarak t
kullan "sinir"

değişken X = t.matris([[0, 0], [0, 1], [1, 0], [1, 1]])
değişken Y = t.matris([[0], [1], [1], [0]])
değişken model = sinir.Sıralı([sinir.Doğrusal(2, 8), sinir.Tanh(), sinir.Doğrusal(8, 1), sinir.Sigmoid()])
değişken eniyileyici = sinir.SGD(model.parametreler(), 1.0)

her devir içinde 1..2000
  eniyileyici.sıfırla()
  sinir.ortalama_kare_hata(model.ileri(X), Y).geri()
  eniyileyici.adım()
son
model.ileri(X).yazdır_tablo()
```

Yeni katman için `sinir.Katman` sınıfından türetip `ileri(x)` ve öğrenilecek ağırlık varsa `parametreler()` yazmak yeter.

## Sınırlar

`tensör` bir başlangıçtır, PyTorch'un yerini tutmaz: yalnızca iki boyut, yalnızca işlemci (GPU yok), tek iş parçacığı; veriler Ayaz listesi olarak durduğu için her işlem kopyalama yapar. Küçük ağlar ve öğrenme amaçlı kullanım içindir.

`türkçe` içindeki ek işlevleri özel adlar içindir (kesme işaretli). Alıntı sözcüklerdeki uyum istisnaları (`saat'e` gibi) ele alınmaz.

`ayaz paketle` C çekirdeklerini programın içine koymaz; `tensör` kullanan bir programın yanına `tensor_cekirdek.dll` (`.so`, `.dylib`) kopyalanmalıdır.

## Yapılacaklar (katkıya açık)

- [ ] Paket yöneticisi: `ayaz kur <depo adresi>`
- [ ] `tensör`: Adam eniyileyici, softmax ve çapraz entropi, modeli kaydetme/yükleme
- [ ] `tensör`: veriyi C'de tutacak nesne desteği (eklenti arayüzüne eklenmeli), ardından GPU
- [ ] `türkçe`: ünsüz yumuşaması, ek çözümleme (kök bulma), alıntı sözcük istisnaları
- [ ] `grafik`: koyu tema, PNG çıktısı, yığılmış ve gruplu sütun, histogram
- [ ] Yeni kitaplıklar: ağ (HTTP), JSON, CSV, tarih, arayüz

## Katkı göndermek

1. Depoyu kendi hesabınıza kopyalayın (fork) ve yeni bir dal açın.
2. Derleyin ve testleri çalıştırın.
3. Çekme isteği (pull request) açın; ne eklediğinizi Türkçe anlatın.
