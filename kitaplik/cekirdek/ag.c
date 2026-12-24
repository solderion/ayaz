/*
 * Ağ kitaplığının Windows çekirdeği: yerel bağdaştırıcılar ve ARP taraması.
 * Tarama iş parçacıklarında yürür; Ayaz sonuçları tara_durum() ile toplar.
 * ARP yalnızca bilgisayarın bağlı olduğu yerel ağda yanıt alır.
 */
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <iphlpapi.h>
#include <icmpapi.h>
#include <stdio.h>
#include <stdlib.h>
#include "../../include/ayaz_eklenti.h"

#define EN_COK 1024
#define ISCI 64

static const AyazAPI *ayaz;
typedef struct { DWORD ip; unsigned char mac[6]; char ad[256]; int ms; } Cihaz;
static Cihaz bulunan[EN_COK];
static int bulunan_sayisi, okunan;
static volatile LONG sira, biten, dur, calisan;
static DWORD ilk_ip;
static int toplam;
static CRITICAL_SECTION kilit;

static int ip_coz(AyazDeger d, DWORD *ip) {
  const char *s = ayaz->metin_al(d);
  struct in_addr a;
  if (!s || inet_pton(AF_INET, s, &a) != 1) return 0;
  *ip = ntohl(a.s_addr);
  return 1;
}
static void ip_yaz(DWORD ip, char *out) {
  snprintf(out, 16, "%lu.%lu.%lu.%lu", ip >> 24, (ip >> 16) & 255, (ip >> 8) & 255, ip & 255);
}

static DWORD WINAPI isci(LPVOID yok) {
  (void)yok;
  HANDLE icmp = IcmpCreateFile();
  for (;;) {
    int i = InterlockedIncrement(&sira) - 1;
    if (i >= toplam || dur) break;
    DWORD ip = ilk_ip + i, hedef = htonl(ip);
    ULONG mac[2], boy = 6;
    if (SendARP(hedef, 0, mac, &boy) == NO_ERROR && boy == 6) {
      Cihaz c = {0};
      c.ip = ip;
      c.ms = -1;
      memcpy(c.mac, mac, 6);
      char veri[8] = "ayaz", yanit[sizeof(ICMP_ECHO_REPLY) + 16];
      if (icmp != INVALID_HANDLE_VALUE &&
          IcmpSendEcho(icmp, hedef, veri, sizeof veri, NULL, yanit, sizeof yanit, 800)) {
        ICMP_ECHO_REPLY *r = (ICMP_ECHO_REPLY *)yanit;
        if (r->Status == IP_SUCCESS) c.ms = (int)r->RoundTripTime;
      }
      struct sockaddr_in sa = {0};
      sa.sin_family = AF_INET;
      sa.sin_addr.s_addr = hedef;
      wchar_t w[256];
      if (!GetNameInfoW((struct sockaddr *)&sa, sizeof sa, w, 256, NULL, 0, NI_NAMEREQD))
        WideCharToMultiByte(CP_UTF8, 0, w, -1, c.ad, sizeof c.ad - 1, NULL, NULL);
      EnterCriticalSection(&kilit);
      if (bulunan_sayisi < EN_COK) bulunan[bulunan_sayisi++] = c;
      LeaveCriticalSection(&kilit);
    }
    InterlockedIncrement(&biten);
  }
  if (icmp != INVALID_HANDLE_VALUE) IcmpCloseHandle(icmp);
  InterlockedDecrement(&calisan);
  return 0;
}

/* tara_başlat(ilk_ip, adet) */
static int tara_baslat(int argc, AyazDeger *argv, AyazDeger *sonuc) {
  (void)argc; (void)sonuc;
  DWORD ip;
  int adet = ayaz->sayi_mi(argv[1]) ? (int)ayaz->sayi_al(argv[1]) : 0;
  if (!ip_coz(argv[0], &ip)) return ayaz->hata("tara_başlat: geçersiz IP adresi");
  if (adet < 1 || adet > EN_COK) return ayaz->hata("tara_başlat: 1 ile 1024 arası adres taranabilir");
  if (calisan) return ayaz->hata("tara_başlat: önceki tarama henüz bitmedi");
  ilk_ip = ip;
  toplam = adet;
  sira = biten = dur = 0;
  bulunan_sayisi = okunan = 0;
  for (int i = 0; i < ISCI && i < adet; i++) {
    InterlockedIncrement(&calisan);
    HANDLE t = CreateThread(NULL, 0, isci, NULL, 0, NULL);
    if (t) CloseHandle(t);
    else InterlockedDecrement(&calisan);
  }
  return 0;
}

static void koy(AyazDeger s, const char *anahtar, AyazDeger deger) {
  ayaz->sozluk_ayarla(s, ayaz->metin_yap(anahtar), deger);
}

/* tara_durum(): {"biten", "toplam", "sürüyor", "yeni": [cihazlar]} */
static int tara_durum(int argc, AyazDeger *argv, AyazDeger *sonuc) {
  (void)argc; (void)argv;
  int suruyor = calisan > 0;   /* sonuçlardan önce okunur: son cihaz kaçmasın */
  AyazDeger s = ayaz->sozluk_yap(), yeni = ayaz->liste_yap();
  EnterCriticalSection(&kilit);
  for (; okunan < bulunan_sayisi; okunan++) {
    Cihaz *c = &bulunan[okunan];
    char ip[16], mac[18];
    ip_yaz(c->ip, ip);
    snprintf(mac, sizeof mac, "%02X:%02X:%02X:%02X:%02X:%02X", c->mac[0], c->mac[1], c->mac[2],
             c->mac[3], c->mac[4], c->mac[5]);
    AyazDeger d = ayaz->sozluk_yap();
    koy(d, "ip", ayaz->metin_yap(ip));
    koy(d, "mac", ayaz->metin_yap(mac));
    koy(d, "ad", ayaz->metin_yap(c->ad));
    koy(d, "ms", c->ms < 0 ? ayaz->bos_yap() : ayaz->sayi_yap(c->ms));
    ayaz->liste_ekle(yeni, d);
  }
  LeaveCriticalSection(&kilit);
  koy(s, "biten", ayaz->sayi_yap(biten));
  koy(s, "toplam", ayaz->sayi_yap(toplam));
  koy(s, "sürüyor", ayaz->mantik_yap(suruyor));
  koy(s, "yeni", yeni);
  *sonuc = s;
  return 0;
}

static int tara_durdur(int argc, AyazDeger *argv, AyazDeger *sonuc) {
  (void)argc; (void)argv; (void)sonuc;
  dur = 1;
  return 0;
}

/* bağdaştırıcılar(): açık IPv4 bağlantıları; ağ geçidi olanlar önce */
static int bagdastiricilar(int argc, AyazDeger *argv, AyazDeger *sonuc) {
  (void)argc; (void)argv;
  ULONG boy = 32768, durum;
  IP_ADAPTER_ADDRESSES *liste = NULL;
  do {
    free(liste);
    liste = malloc(boy);
    if (!liste) return ayaz->hata("bellek yetmedi");
    durum = GetAdaptersAddresses(AF_INET, GAA_FLAG_INCLUDE_GATEWAYS | GAA_FLAG_SKIP_ANYCAST |
                                 GAA_FLAG_SKIP_MULTICAST | GAA_FLAG_SKIP_DNS_SERVER, NULL, liste, &boy);
  } while (durum == ERROR_BUFFER_OVERFLOW);
  AyazDeger l = ayaz->liste_yap();
  for (int gecitli = 1; gecitli >= 0 && durum == NO_ERROR; gecitli--)
    for (IP_ADAPTER_ADDRESSES *a = liste; a; a = a->Next) {
      if (a->OperStatus != IfOperStatusUp || a->IfType == IF_TYPE_SOFTWARE_LOOPBACK) continue;
      if ((a->FirstGatewayAddress != NULL) != gecitli) continue;
      for (IP_ADAPTER_UNICAST_ADDRESS *u = a->FirstUnicastAddress; u; u = u->Next) {
        struct sockaddr_in *sa = (struct sockaddr_in *)u->Address.lpSockaddr;
        if (sa->sin_family != AF_INET) continue;
        char ip[16], gecit[16] = "", ad[256] = "";
        ip_yaz(ntohl(sa->sin_addr.s_addr), ip);
        if (a->FirstGatewayAddress)
          ip_yaz(ntohl(((struct sockaddr_in *)a->FirstGatewayAddress->Address.lpSockaddr)->sin_addr.s_addr), gecit);
        WideCharToMultiByte(CP_UTF8, 0, a->FriendlyName, -1, ad, sizeof ad - 1, NULL, NULL);
        AyazDeger d = ayaz->sozluk_yap();
        koy(d, "ad", ayaz->metin_yap(ad));
        koy(d, "ip", ayaz->metin_yap(ip));
        koy(d, "önek", ayaz->sayi_yap(u->OnLinkPrefixLength));
        koy(d, "geçit", ayaz->metin_yap(gecit));
        ayaz->liste_ekle(l, d);
      }
    }
  free(liste);
  *sonuc = l;
  return 0;
}

AYAZ_EKLENTI(api, modul) {
  if (api->surum < 2) return 1;
  ayaz = api;
  WSADATA w;
  if (WSAStartup(MAKEWORD(2, 2), &w)) return 1;
  InitializeCriticalSection(&kilit);
  api->islev_ekle(modul, "bağdaştırıcılar", bagdastiricilar, 0);
  api->islev_ekle(modul, "tara_başlat", tara_baslat, 2);
  api->islev_ekle(modul, "tara_durum", tara_durum, 0);
  api->islev_ekle(modul, "tara_durdur", tara_durdur, 0);
  return 0;
}
