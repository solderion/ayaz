"""Logo ve LinkedIn görselini SVG olarak üretir, Edge ya da Chrome ile PNG'ye çevirir.
Çalıştırma:  python docs/marka/uret.py
"""
import glob, html, io, os, pathlib, shutil, subprocess, tempfile

klasor = os.path.dirname(os.path.abspath(__file__))
YAZI = "font-family='Segoe UI, system-ui, sans-serif'"
KOD = "font-family='Cascadia Mono, Consolas, monospace'"


def simge(x, y, boyut):
    """Altı kollu buz kristali, ortasında A harfi."""
    kol = ("<path d='M256 256V92 M256 138L218 102 M256 138L294 102'/>")
    kollar = "".join("<g transform='rotate(%d 256 256)'>%s</g>" % (a, kol) for a in range(0, 360, 60))
    return (
        "<g transform='translate(%s %s) scale(%s)'>" % (x, y, boyut / 512)
        + "<rect width='512' height='512' rx='112' fill='url(#gece)'/>"
        + "<g fill='none' stroke='url(#buz)' stroke-width='22' stroke-linecap='round' stroke-linejoin='round'>"
        + kollar + "</g>"
        + "<path d='M256 166L334 211V301L256 346L178 301V211Z' fill='#ffffff' stroke='#ffffff' stroke-width='10' stroke-linejoin='round'/>"
        + "<path d='M222 298L256 214L290 298 M235 272H277' fill='none' stroke='#0e2544' stroke-width='19' stroke-linecap='round' stroke-linejoin='round'/></g>"
    )


def svg(en, boy, icerik):
    return (
        "<svg xmlns='http://www.w3.org/2000/svg' width='%d' height='%d' viewBox='0 0 %d %d'>" % (en, boy, en, boy)
        + "<defs><linearGradient id='gece' x1='0' y1='0' x2='1' y2='1'>"
        + "<stop offset='0' stop-color='#14335c'/><stop offset='1' stop-color='#081426'/></linearGradient>"
        + "<linearGradient id='buz' gradientUnits='userSpaceOnUse' x1='110' y1='90' x2='400' y2='420'>"
        + "<stop offset='0' stop-color='#dff6ff'/><stop offset='1' stop-color='#4fb3f6'/></linearGradient></defs>"
        + icerik + "</svg>\n"
    )


def yazi(x, y, metin, boyut, renk, ek=""):
    return "<text x='%s' y='%s' font-size='%s' fill='%s' %s %s>%s</text>" % (
        x, y, boyut, renk, YAZI, ek, html.escape(metin))


# renkler: a anahtar sözcük, m metin, s sayı, y açıklama, d düz
RENK = {"a": "#7cc7ff", "m": "#a8e6a1", "s": "#ffc777", "y": "#7a8ca8", "d": "#e8eef8"}
SATIRLAR = [
    [("a", "kullan "), ("m", '"türkçe"')],
    [("a", "kullan "), ("m", '"grafik"')],
    [],
    [("d", "["), ("m", '"Ankara"'), ("d", ", "), ("m", '"İzmir"'), ("d", "] "), ("a", "içindeki her "), ("d", "ş "), ("a", "için")],
    [("d", "  yazdır(türkçe.yönelme(ş))  "), ("y", "# Ankara'ya")],
    [("a", "son")],
    [],
    [("a", "değişken "), ("d", "g = grafik.Grafik("), ("m", '"Satışlar"'), ("d", ")")],
    [("d", "g.sütun(["), ("m", '"Ocak"'), ("d", ", "), ("m", '"Şubat"'), ("d", "], ["), ("s", "12"), ("d", ", "), ("s", "19"), ("d", "])")],
    [("d", "g.kaydet("), ("m", '"satis.svg"'), ("d", ")")],
]


def linkedin():
    p = ["<rect width='1200' height='1200' fill='url(#gece)'/>"]
    p.append(simge(80, 72, 168).replace("url(#gece)", "#0b1d38"))
    p.append(yazi(284, 172, "Ayaz", 112, "#ffffff", "font-weight='700'"))
    p.append(yazi(290, 226, "Türkçe programlama dili", 36, "#9fd8ff"))
    p.append(yazi(80, 326, "Kodunu kendi dilinde yaz.", 54, "#ffffff", "font-weight='600'"))
    p.append("<rect x='80' y='366' width='1040' height='568' rx='24' fill='#050d1a' stroke='#1f3b63' stroke-width='2'/>")
    for i, renk in enumerate(("#ff6b6b", "#ffc04d", "#4fd18b")):
        p.append("<circle cx='%d' cy='402' r='8' fill='%s'/>" % (114 + i * 28, renk))
    for i, satir in enumerate(SATIRLAR):
        parcalar = "".join("<tspan fill='%s'>%s</tspan>" % (RENK[t], html.escape(m)) for t, m in satir)
        p.append("<text x='120' y='%d' font-size='31' xml:space='preserve' %s>%s</text>" % (466 + i * 48, KOD, parcalar))
    etiketler = [("Türkçe dil kuralları", 80, 340), ("Grafik çizimi", 440, 250), ("Küçük sinir ağları", 710, 320)]
    for metin, x, en in etiketler:
        p.append("<rect x='%d' y='972' width='%d' height='64' rx='32' fill='#12305a'/>" % (x, en))
        p.append(yazi(x + en / 2, 1014, metin, 28, "#dff6ff", "text-anchor='middle'"))
    p.append(yazi(600, 1094, "Açık kaynak · MIT · Windows, Linux, macOS", 28, "#8fa6c6", "text-anchor='middle'"))
    p.append(yazi(600, 1148, "github.com/solderion/ayaz", 36, "#ffffff", "text-anchor='middle' font-weight='600'"))
    return svg(1200, 1200, "".join(p))


def tarayici():
    adaylar = [shutil.which(a) for a in ("msedge", "chrome", "chromium", "google-chrome")]
    for kok in (os.environ.get("ProgramFiles", ""), os.environ.get("ProgramFiles(x86)", "")):
        adaylar += glob.glob(kok + "/Microsoft/Edge/Application/msedge.exe")
        adaylar += glob.glob(kok + "/Google/Chrome/Application/chrome.exe")
    for a in adaylar:
        if a:
            return a
    raise SystemExit("PNG için Edge ya da Chrome bulunamadı")


def png(ad, en, boy):
    hedef = os.path.join(klasor, ad + ".png")
    kaynak = pathlib.Path(klasor, ad + ".svg").as_uri()
    profil = tempfile.mkdtemp()
    subprocess.run([tarayici(), "--headless=new", "--disable-gpu", "--hide-scrollbars", "--user-data-dir=" + profil,
                    "--default-background-color=00000000", "--window-size=%d,%d" % (en, boy),
                    "--screenshot=" + hedef, kaynak], check=True, capture_output=True, timeout=120)
    shutil.rmtree(profil, ignore_errors=True)


def yaz(ad, icerik):
    io.open(os.path.join(klasor, ad + ".svg"), "w", encoding="utf-8", newline="\n").write(icerik)


yaz("logo", svg(512, 512, simge(0, 0, 512)))
yaz("linkedin", linkedin())
png("logo", 512, 512)
png("linkedin", 1200, 1200)
print("Hazır:", klasor)
