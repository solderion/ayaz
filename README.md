<p align="center"><img src="docs/marka/logo.png" width="140" alt="Ayaz logosu"></p>

# Ayaz

**Türkçe programlama dili.** Anahtar sözcükleri, hata mesajları ve döngülerinin cümle dizilişi Türkçe.

[![derle](https://github.com/solderion/ayaz/actions/workflows/derle.yml/badge.svg)](https://github.com/solderion/ayaz/actions/workflows/derle.yml)

```ayaz
sınıf Şehir
  işlev kur(ad, plaka)
    ben.ad = ad
    ben.plaka = plaka
  son
son

değişken şehirler = [Şehir("İzmir", 35), Şehir("Ankara", 6), Şehir("Çorum", 19)]
şehirler.sırala(işlev(a, b) döndür a.plaka < b.plaka son)

şehirler içindeki her ş için
  yazdır("{ş.plaka}: {ş.ad.büyük_harf()}")
son
```

## Türkçe bilmek burada avantaj

```ayaz
kullan "türkçe"
yazdır(türkçe.yönelme("Ankara"))            # Ankara'ya
yazdır(türkçe.hecele("programlama"))        # ["prog", "ram", "la", "ma"]
yazdır(türkçe.yazıyla(2026))                # iki bin yirmi altı
```

Kitaplıklar: `türkçe` (dil kuralları), `grafik` (çizgi, dağılım, sütun ve pasta grafikleri), `tensör` ve `sinir` (otomatik türevli küçük sinir ağları), `istatistik`. Kendi kitaplığınızı eklemek için: [kitaplık yazma ve katkı rehberi](docs/kitaplik_yazma.md).

## Grafik çizmek

```ayaz
kullan "grafik"
değişken g = grafik.Grafik("En kalabalık beş il (milyon, 2023)")
g.sütun(["İstanbul", "Ankara", "İzmir", "Bursa", "Antalya"], [15.66, 5.8, 4.48, 3.21, 2.7])
g.kaydet("nufus.svg")
```

![Sütun grafiği](docs/gorseller/nufus.svg)

Ayaz ile eğitilen bir sinir ağının kaybı ([örneğin tamamı](ornekler/grafik_ornegi.ayaz)):

![Çizgi grafiği](docs/gorseller/egitim.svg)

## Windows uygulaması: LAN tarayıcı

`arayüz` ve `ağ` kitaplıklarıyla (yalnızca Windows) yazılmış, yerel ağınızdaki cihazları listeleyen pencereli bir program: [ornekler/lan_tarayici](ornekler/lan_tarayici/) (yapısı ve açıklaması klasörün içinde).

![LAN Tarayıcı (örnek verilerle)](ornekler/lan_tarayici/ekran.png)

```powershell
./bin/ayaz.exe ornekler/lan_tarayici/tarayici.ayaz
```

Yalnızca kendi ağınızı ya da tarama izniniz olan ağları tarayın.

## Özellikler

- Değişken, sabit, işlev, kapanış, sınıf, kalıtım, liste, sözlük, hata yakalama
- Türkçeye uygun büyük/küçük harf dönüşümü (`i`↔`İ`, `ı`↔`I`) ve alfabe sıralaması
- Türkçe dizilişli döngüler: `koşul iken`, `liste içindeki her x için`
- C ile yazılmış bayt kodu sanal makinesi
- C eklentileriyle kitaplık geliştirme (liste, sözlük ve geri çağırma desteği)
- `ayaz paketle` ile tek dosyalık program üretme
- VS Code eklentisi: renklendirme, parçacıklar, hata denetimi, çalıştırma

## Kurulum

Kaynaktan derlenir. Testler her değişiklikte Windows, Linux (x64 ve ARM) ve macOS üzerinde otomatik çalışır.

**Windows** (Visual Studio C++ araçları ve `clang` gerekir):

```powershell
git clone https://github.com/solderion/ayaz.git
cd ayaz
./scripts/derle.ps1
./bin/ayaz.exe ornekler/tanitim.ayaz
```

**Linux ve macOS** (`gcc` ya da `clang` yeterli):

```sh
git clone https://github.com/solderion/ayaz.git
cd ayaz
sh scripts/derle.sh
./bin/ayaz ornekler/tanitim.ayaz
```

**VS Code eklentisi** (derledikten sonra, Python 3 gerekir):

```sh
python scripts/vscode_paketle.py
code --install-extension bin/ayaz-vscode-0.2.0.vsix
```

## Belgeler

- [Dil kılavuzu](docs/kilavuz.md)
- [Kitaplık yazma ve katkı rehberi](docs/kitaplik_yazma.md)
- [Örnekler](ornekler/)
- [C eklenti arayüzü](include/ayaz_eklenti.h)

## Durum

Ayaz henüz genç bir deney projesidir (sürüm 0.2.0). Söz dizimi değişebilir. Paket yöneticisi, ağ ve arayüz kitaplıkları, web ve mobil hedefleri yoktur.

## Katkı

Hata bildirimi ve öneriler için [issue açın](https://github.com/solderion/ayaz/issues). Testler:

```sh
./bin/ayaz tests/dil_testi.ayaz
./bin/ayaz tests/tensor_testi.ayaz
./bin/ayaz tests/turkce_testi.ayaz
./bin/ayaz tests/grafik_testi.ayaz
```

## Lisans

[MIT](LICENSE)
