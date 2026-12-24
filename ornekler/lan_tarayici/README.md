# LAN Tarayıcı

Ayaz ile yazılmış örnek bir Windows uygulaması: yerel ağınızdaki cihazları IP, MAC, ad ve gecikme bilgisiyle listeler.

![LAN Tarayıcı penceresi (örnek verilerle)](ekran.png)

*Görüntüdeki adresler örnektir.*

## Çalıştırma

Depo kökünde:

```powershell
./scripts/derle.ps1
./bin/ayaz.exe ornekler/lan_tarayici/tarayici.ayaz
```

## Tek klasörlük program üretme

```powershell
New-Item -ItemType Directory -Force bin/lan_tarayici
./bin/ayaz.exe paketle ornekler/lan_tarayici/tarayici.ayaz -o bin/lan_tarayici/LanTarayici.exe
Copy-Item kitaplik/arayuz_cekirdek.dll, kitaplik/ag_cekirdek.dll bin/lan_tarayici/
```

## Yapısı

| Dosya | Görevi | Dil |
|---|---|---|
| [`tarayici.ayaz`](tarayici.ayaz) | Uygulamanın kendisi: pencere düzeni, olay döngüsü, CSV kaydı | Ayaz |
| [`kitaplik/arayüz.ayaz`](../../kitaplik/arayüz.ayaz) | Pencere, düğme, giriş kutusu, tablo | Ayaz |
| [`kitaplik/ağ.ayaz`](../../kitaplik/ağ.ayaz) | IP hesapları ve tarama işlevleri | Ayaz |
| [`kitaplik/cekirdek/arayuz.c`](../../kitaplik/cekirdek/arayuz.c) | Win32 pencere ve denetimleri | C |
| [`kitaplik/cekirdek/ag.c`](../../kitaplik/cekirdek/ag.c) | ARP ve ping taraması (64 iş parçacığı) | C |

Akış: `arayüz.bekle(150)` bir düğme tıklamasını ya da süre dolumunu döndürür. "Tara" tıklanınca `ağ.tara_başlat` taramayı arka planda başlatır; döngü her turda `ağ.tara_durum()` ile yeni bulunan cihazları alıp tabloya ekler. Pencere bu sırada donmaz.

## Sınırlar

Yalnızca Windows'ta ve bilgisayarın bağlı olduğu yerel ağda çalışır; en fazla 1024 adres tarar, port taraması yapmaz. Yalnızca kendi ağınızı ya da tarama izniniz olan ağları tarayın.
