"""VS Code eklentisini .vsix olarak paketler (derlenmiş ayaz varsa içine koyar)."""
import io, json, os, sys, zipfile

kok = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
kaynak = os.path.join(kok, "editor", "vscode")
bilgi = json.load(io.open(os.path.join(kaynak, "package.json"), encoding="utf-8"))
hedef_sistem = {"win32": "win32-x64", "linux": "linux-x64", "darwin": "darwin-arm64"}.get(sys.platform)
ikili = os.path.join(kok, "bin", "ayaz.exe" if sys.platform == "win32" else "ayaz")
gomulu = os.path.exists(ikili)

manifest = """<?xml version="1.0" encoding="utf-8"?>
<PackageManifest Version="2.0.0" xmlns="http://schemas.microsoft.com/developer/vsx-schema/2011">
  <Metadata>
    <Identity Language="en-US" Id="{name}" Version="{version}" Publisher="{publisher}"{platform}/>
    <DisplayName>{displayName}</DisplayName>
    <Description xml:space="preserve">{description}</Description>
    <Categories>Programming Languages</Categories>
    <Icon>extension/icon.png</Icon>
  </Metadata>
  <Installation><InstallationTarget Id="Microsoft.VisualStudio.Code"/></Installation>
  <Dependencies/>
  <Assets><Asset Type="Microsoft.VisualStudio.Code.Manifest" Path="extension/package.json" Addressable="true"/></Assets>
</PackageManifest>
""".format(platform=' TargetPlatform="%s"' % hedef_sistem if gomulu and hedef_sistem else "", **bilgi)

turler = """<?xml version="1.0" encoding="utf-8"?>
<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">
<Default Extension="json" ContentType="application/json"/><Default Extension="js" ContentType="application/javascript"/>
<Default Extension="vsixmanifest" ContentType="text/xml"/><Default Extension="ayaz" ContentType="text/plain"/>
<Default Extension="png" ContentType="image/png"/>
<Default Extension="exe" ContentType="application/octet-stream"/>
<Default Extension="dll" ContentType="application/octet-stream"/><Default Extension="so" ContentType="application/octet-stream"/>
<Default Extension="dylib" ContentType="application/octet-stream"/>
</Types>
"""

os.makedirs(os.path.join(kok, "bin"), exist_ok=True)
cikti = os.path.join(kok, "bin", "ayaz-vscode-%s.vsix" % bilgi["version"])
with zipfile.ZipFile(cikti, "w", zipfile.ZIP_DEFLATED) as z:
    z.writestr("[Content_Types].xml", turler)
    z.writestr("extension.vsixmanifest", manifest)
    for klasor, _, dosyalar in os.walk(kaynak):
        for d in dosyalar:
            tam = os.path.join(klasor, d)
            z.write(tam, "extension/" + os.path.relpath(tam, kaynak).replace(os.sep, "/"))
    if gomulu:
        z.write(ikili, "extension/bin/" + os.path.basename(ikili))
        kitaplik = os.path.join(kok, "kitaplik")
        for d in os.listdir(kitaplik):
            tam = os.path.join(kitaplik, d)
            if os.path.isfile(tam):   # çekirdek/ kaynakları pakete girmez
                z.write(tam, "extension/kitaplik/" + d)
print("Hazır:", cikti, "(ayaz dahil)" if gomulu else "(ayaz hariç)")
