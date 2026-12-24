/*
 * Arayüz kitaplığının Windows çekirdeği (Win32).
 * Olaylar geri çağrıyla değil bekle() ile sırayla alınır: böylece döngü Ayaz'da
 * döner ve her çağrının belleği hemen serbest kalır.
 */
/* yeni görünümlü Windows denetimleri (comctl32 6) */
#define ISOLATION_AWARE_ENABLED 1
#pragma comment(linker, "\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")
#include <windows.h>
#include <commctrl.h>
#include <string.h>
#include "../../include/ayaz_eklenti.h"

#define ILK_KIMLIK 100
#define EN_COK 128

static const AyazAPI *ayaz;
static HWND pencere_h, ogeler[EN_COK];
static int oge_sayisi, olay_bas, olay_son, olaylar[64], kapandi, dpi = 96;
static HFONT yazi_tipi;
static int tablo_sag = -1, tablo_alt, tablo_no = -1;   /* boyutla büyüyen tablo */

static int olcek(int v) { return MulDiv(v, dpi, 96); }

static int genislet(AyazDeger d, wchar_t *out, int boy) {
  const char *s = ayaz->metin_al(d);
  if (!s) return ayaz->hata("arayüz: metin bekleniyor");
  if (!MultiByteToWideChar(CP_UTF8, 0, s, -1, out, boy)) out[0] = 0;
  return 0;
}
static int tam(AyazDeger d) { return (int)ayaz->sayi_al(d); }

static HWND oge(AyazDeger d) {
  int i = ayaz->sayi_mi(d) ? tam(d) - ILK_KIMLIK : -1;
  if (i >= 0 && i < oge_sayisi) return ogeler[i];
  ayaz->hata("arayüz: böyle bir öğe yok");
  return NULL;
}

static LRESULT CALLBACK isle(HWND h, UINT m, WPARAM w, LPARAM l) {
  if (m == WM_COMMAND && HIWORD(w) == BN_CLICKED && LOWORD(w) >= ILK_KIMLIK) {
    int sonraki = (olay_son + 1) % 64;
    if (sonraki != olay_bas) { olaylar[olay_son] = LOWORD(w); olay_son = sonraki; }
    return 0;
  }
  if (m == WM_SIZE && tablo_no >= 0 && w != SIZE_MINIMIZED) {
    RECT r;
    GetWindowRect(ogeler[tablo_no], &r);
    MapWindowPoints(NULL, h, (POINT *)&r, 2);
    MoveWindow(ogeler[tablo_no], r.left, r.top, LOWORD(l) - r.left - tablo_sag,
               HIWORD(l) - r.top - tablo_alt, TRUE);
  }
  if (m == WM_CLOSE) { kapandi = 1; ShowWindow(h, SW_HIDE); return 0; }
  return DefWindowProcW(h, m, w, l);
}

/* çift tıklanarak açıldıysa boş konsol penceresini gizle */
static void konsolu_gizle(void) {
  DWORD liste[2];
  if (GetConsoleProcessList(liste, 2) == 1) ShowWindow(GetConsoleWindow(), SW_HIDE);
}

/* pencere(başlık, en, boy) */
static int pencere(int argc, AyazDeger *argv, AyazDeger *sonuc) {
  (void)argc; (void)sonuc;
  wchar_t baslik[256];
  if (pencere_h) return ayaz->hata("arayüz: tek pencere açılabilir");
  if (genislet(argv[0], baslik, 256)) return -1;
  SetProcessDPIAware();
  HDC ekran = GetDC(NULL);
  dpi = GetDeviceCaps(ekran, LOGPIXELSX);
  ReleaseDC(NULL, ekran);
  INITCOMMONCONTROLSEX cc = {sizeof cc, ICC_LISTVIEW_CLASSES};
  InitCommonControlsEx(&cc);
  WNDCLASSW s = {0};
  s.lpfnWndProc = isle;
  s.hInstance = GetModuleHandleW(NULL);
  s.lpszClassName = L"AyazPencere";
  s.hCursor = LoadCursorW(NULL, (LPCWSTR)IDC_ARROW);
  s.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
  RegisterClassW(&s);
  RECT r = {0, 0, olcek(tam(argv[1])), olcek(tam(argv[2]))};
  AdjustWindowRect(&r, WS_OVERLAPPEDWINDOW, FALSE);
  pencere_h = CreateWindowW(L"AyazPencere", baslik, WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
                            CW_USEDEFAULT, CW_USEDEFAULT, r.right - r.left, r.bottom - r.top,
                            NULL, NULL, s.hInstance, NULL);
  if (!pencere_h) return ayaz->hata("arayüz: pencere açılamadı");
  yazi_tipi = CreateFontW(-olcek(14), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0,
                          CLEARTYPE_QUALITY, 0, L"Segoe UI");
  konsolu_gizle();
  ShowWindow(pencere_h, SW_SHOWNORMAL);
  return 0;
}

static int ekle(const wchar_t *sinif, const wchar_t *metin, DWORD stil, DWORD ek,
                AyazDeger *argv, AyazDeger *sonuc) {
  if (!pencere_h) return ayaz->hata("arayüz: önce pencere açın");
  if (oge_sayisi >= EN_COK) return ayaz->hata("arayüz: çok fazla öğe");
  int kimlik = ILK_KIMLIK + oge_sayisi;
  HWND h = CreateWindowExW(ek, sinif, metin, WS_CHILD | WS_VISIBLE | stil, olcek(tam(argv[0])),
                           olcek(tam(argv[1])), olcek(tam(argv[2])), olcek(tam(argv[3])),
                           pencere_h, (HMENU)(INT_PTR)kimlik, GetModuleHandleW(NULL), NULL);
  if (!h) return ayaz->hata("arayüz: öğe oluşturulamadı");
  SendMessageW(h, WM_SETFONT, (WPARAM)yazi_tipi, TRUE);
  ogeler[oge_sayisi++] = h;
  *sonuc = ayaz->sayi_yap(kimlik);
  return 0;
}

static int basit(const wchar_t *sinif, DWORD stil, DWORD ek, AyazDeger *argv, AyazDeger *sonuc) {
  wchar_t m[512];
  if (genislet(argv[4], m, 512)) return -1;
  return ekle(sinif, m, stil, ek, argv, sonuc);
}
static int etiket(int n, AyazDeger *a, AyazDeger *s) {
  (void)n; return basit(L"STATIC", SS_LEFT, 0, a, s);
}
static int giris(int n, AyazDeger *a, AyazDeger *s) {
  (void)n; return basit(L"EDIT", WS_TABSTOP | ES_AUTOHSCROLL, WS_EX_CLIENTEDGE, a, s);
}
static int dugme(int n, AyazDeger *a, AyazDeger *s) {
  (void)n; return basit(L"BUTTON", WS_TABSTOP | BS_PUSHBUTTON, 0, a, s);
}

/* tablo(x, y, en, boy, [[başlık, genişlik], ...]) */
static int tablo(int argc, AyazDeger *argv, AyazDeger *sonuc) {
  (void)argc;
  if (!ayaz->liste_mi(argv[4])) return ayaz->hata("tablo: sütun listesi bekleniyor");
  if (ekle(WC_LISTVIEWW, L"", WS_TABSTOP | LVS_REPORT | LVS_SHOWSELALWAYS, WS_EX_CLIENTEDGE,
           argv, sonuc)) return -1;
  HWND h = ogeler[oge_sayisi - 1];
  ListView_SetExtendedListViewStyle(h, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES | LVS_EX_DOUBLEBUFFER);
  for (int i = 0; i < ayaz->liste_uzunluk(argv[4]); i++) {
    AyazDeger c = ayaz->liste_al(argv[4], i);
    wchar_t ad[128];
    if (!ayaz->liste_mi(c) || ayaz->liste_uzunluk(c) != 2) return ayaz->hata("tablo: sütun [başlık, genişlik] olmalı");
    if (genislet(ayaz->liste_al(c, 0), ad, 128)) return -1;
    LVCOLUMNW s = {0};
    s.mask = LVCF_TEXT | LVCF_WIDTH;
    s.pszText = ad;
    s.cx = olcek(tam(ayaz->liste_al(c, 1)));
    SendMessageW(h, LVM_INSERTCOLUMNW, i, (LPARAM)&s);
  }
  RECT p, r;
  GetClientRect(pencere_h, &p);
  GetWindowRect(h, &r);
  MapWindowPoints(NULL, pencere_h, (POINT *)&r, 2);
  tablo_no = oge_sayisi - 1;
  tablo_sag = p.right - r.right;
  tablo_alt = p.bottom - r.bottom;
  return 0;
}

/* satır_ekle(tablo, [hücre metinleri]) */
static int satir_ekle(int argc, AyazDeger *argv, AyazDeger *sonuc) {
  (void)argc; (void)sonuc;
  HWND h = oge(argv[0]);
  if (!h) return -1;
  if (!ayaz->liste_mi(argv[1])) return ayaz->hata("satır_ekle: liste bekleniyor");
  int satir = ListView_GetItemCount(h);
  for (int i = 0; i < ayaz->liste_uzunluk(argv[1]); i++) {
    wchar_t m[512];
    if (genislet(ayaz->liste_al(argv[1], i), m, 512)) return -1;
    LVITEMW o = {0};
    o.mask = LVIF_TEXT;
    o.iItem = satir;
    o.iSubItem = i;
    o.pszText = m;
    SendMessageW(h, i ? LVM_SETITEMW : LVM_INSERTITEMW, 0, (LPARAM)&o);
  }
  return 0;
}

static int temizle(int argc, AyazDeger *argv, AyazDeger *sonuc) {
  (void)argc; (void)sonuc;
  HWND h = oge(argv[0]);
  if (!h) return -1;
  ListView_DeleteAllItems(h);
  return 0;
}

static int metin_oku(int argc, AyazDeger *argv, AyazDeger *sonuc) {
  (void)argc;
  HWND h = oge(argv[0]);
  if (!h) return -1;
  wchar_t w[512];
  char m[1600];
  GetWindowTextW(h, w, 512);
  if (!WideCharToMultiByte(CP_UTF8, 0, w, -1, m, sizeof m, NULL, NULL)) m[0] = 0;
  *sonuc = ayaz->metin_yap(m);
  return 0;
}

static int metin_yaz(int argc, AyazDeger *argv, AyazDeger *sonuc) {
  (void)argc; (void)sonuc;
  HWND h = oge(argv[0]);
  wchar_t m[512];
  if (!h || genislet(argv[1], m, 512)) return -1;
  SetWindowTextW(h, m);
  InvalidateRect(pencere_h, NULL, TRUE);
  return 0;
}

static int etkin(int argc, AyazDeger *argv, AyazDeger *sonuc) {
  (void)argc; (void)sonuc;
  HWND h = oge(argv[0]);
  if (!h) return -1;
  EnableWindow(h, ayaz->mantik_al(argv[1]));
  return 0;
}

/* bekle(ms): tıklanan öğenin kimliği, süre dolarsa 0, pencere kapandıysa boş */
static int bekle(int argc, AyazDeger *argv, AyazDeger *sonuc) {
  (void)argc;
  if (!pencere_h) return ayaz->hata("arayüz: önce pencere açın");
  ULONGLONG bitis = GetTickCount64() + (ULONGLONG)(ayaz->sayi_mi(argv[0]) ? tam(argv[0]) : 0);
  for (;;) {
    MSG m;
    while (PeekMessageW(&m, NULL, 0, 0, PM_REMOVE)) {
      if (!IsDialogMessageW(pencere_h, &m)) { TranslateMessage(&m); DispatchMessageW(&m); }
      if (olay_bas != olay_son || kapandi) break;
    }
    if (kapandi) { *sonuc = ayaz->bos_yap(); return 0; }
    if (olay_bas != olay_son) {
      *sonuc = ayaz->sayi_yap(olaylar[olay_bas]);
      olay_bas = (olay_bas + 1) % 64;
      return 0;
    }
    ULONGLONG simdi = GetTickCount64();
    if (simdi >= bitis) { *sonuc = ayaz->sayi_yap(0); return 0; }
    MsgWaitForMultipleObjects(0, NULL, FALSE, (DWORD)(bitis - simdi), QS_ALLINPUT);
  }
}

AYAZ_EKLENTI(api, modul) {
  if (api->surum < 2) return 1;
  ayaz = api;
  api->islev_ekle(modul, "pencere", pencere, 3);
  api->islev_ekle(modul, "etiket", etiket, 5);
  api->islev_ekle(modul, "giriş", giris, 5);
  api->islev_ekle(modul, "düğme", dugme, 5);
  api->islev_ekle(modul, "tablo", tablo, 5);
  api->islev_ekle(modul, "satır_ekle", satir_ekle, 2);
  api->islev_ekle(modul, "temizle", temizle, 1);
  api->islev_ekle(modul, "metin_oku", metin_oku, 1);
  api->islev_ekle(modul, "metin_yaz", metin_yaz, 2);
  api->islev_ekle(modul, "etkin", etkin, 2);
  api->islev_ekle(modul, "bekle", bekle, 1);
  return 0;
}
