#!/bin/sh
# Linux ve macOS için: bin/ayaz (cc: gcc ya da clang)
set -e
kok=$(cd "$(dirname "$0")/.." && pwd)
CC=${CC:-cc}
mkdir -p "$kok/bin"
case "$(uname -s)" in
  Darwin) uzanti=dylib ;;
  *) uzanti=so ;;
esac
"$CC" -O3 -std=gnu11 -fno-strict-aliasing "$kok"/src/*.c -o "$kok/bin/ayaz" -lm -ldl
"$CC" -O3 -shared -fPIC "$kok/ornekler/eklenti/hizli.c" -o "$kok/ornekler/eklenti/hizli.$uzanti"
"$CC" -O3 -shared -fPIC "$kok/kitaplik/cekirdek/tensor_cekirdek.c" -o "$kok/kitaplik/tensor_cekirdek.$uzanti" -lm
echo "Hazır: $kok/bin/ayaz"
