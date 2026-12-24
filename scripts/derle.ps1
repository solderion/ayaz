# Ayaz'ı derler: bin\ayaz.exe (Visual Studio C++ araçları ve clang gerekir; clang yoksa cl çalışmaz)
$ErrorActionPreference = 'Stop'
$kok = Split-Path $PSScriptRoot -Parent
$vs = Get-ChildItem "$env:ProgramFiles\Microsoft Visual Studio\*\*\VC\Auxiliary\Build\vcvars64.bat" -ErrorAction SilentlyContinue | Select-Object -First 1
if (-not $vs) { throw "Visual Studio C++ araçları bulunamadı." }
if (-not (Get-Command clang -ErrorAction SilentlyContinue)) { throw "clang bulunamadı (PATH'te olmalı)." }
New-Item -ItemType Directory -Force "$kok\bin" | Out-Null

$ortam = cmd /c "`"$($vs.FullName)`" >nul 2>&1 && set"
foreach ($satir in $ortam) {
  if ($satir -match '^([^=]+)=(.*)$') { Set-Item -Path "env:$($Matches[1])" -Value $Matches[2] }
}

$kaynaklar = (Get-ChildItem "$kok\src\*.c").FullName
clang -O3 -Wall -Wno-deprecated-declarations -fno-strict-aliasing $kaynaklar -o "$kok\bin\ayaz.exe" -lshell32 "-Wl,/STACK:16777216"
if ($LASTEXITCODE -ne 0) { throw "derleme başarısız" }

# örnek C eklentisi
clang -O3 -shared "$kok\ornekler\eklenti\hizli.c" -o "$kok\ornekler\eklenti\hizli.dll"
if ($LASTEXITCODE -ne 0) { throw "eklenti derlenemedi" }
Remove-Item "$kok\ornekler\eklenti\hizli.lib", "$kok\ornekler\eklenti\hizli.exp" -ErrorAction SilentlyContinue
# tensör kitaplığının C çekirdeği
clang -O3 -shared "$kok\kitaplik\cekirdek\tensor_cekirdek.c" -o "$kok\kitaplik\tensor_cekirdek.dll"
if ($LASTEXITCODE -ne 0) { throw "tensör çekirdeği derlenemedi" }
Remove-Item "$kok\kitaplik\tensor_cekirdek.lib", "$kok\kitaplik\tensor_cekirdek.exp" -ErrorAction SilentlyContinue
# arayüz ve ağ kitaplıkları (yalnızca Windows)
foreach ($c in @(@('arayuz', '-luser32', '-lgdi32', '-lcomctl32', '-Wl,/MANIFEST:EMBED,/MANIFESTUAC:NO'), @('ag', '-liphlpapi', '-lws2_32'))) {
  $ad = $c[0]; $baglar = $c[1..($c.Length - 1)]
  clang -O2 -Wno-deprecated-declarations -shared "$kok\kitaplik\cekirdek\$ad.c" -o "$kok\kitaplik\${ad}_cekirdek.dll" $baglar
  if ($LASTEXITCODE -ne 0) { throw "$ad çekirdeği derlenemedi" }
  Remove-Item "$kok\kitaplik\${ad}_cekirdek.lib", "$kok\kitaplik\${ad}_cekirdek.exp" -ErrorAction SilentlyContinue
}
Write-Host "Hazır: $kok\bin\ayaz.exe"
