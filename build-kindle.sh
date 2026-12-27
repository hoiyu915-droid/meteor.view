#!/bin/bash
# Invoked by build.sh. Compile only the local reader. No DRM, network or
# conversion tools are included. Verify the release before extracting any file.
set -euo pipefail
out=$1
frameworks=$2
shift 2
sha=9a6fb2c56b916f8fa8b15e0c71008d908109508c944ea1d297881d4e277bf7e7
release=libmobi-0.12.tar.gz
url="https://github.com/bfabiszewski/libmobi/releases/download/v0.12/$release"
cache="$HOME/Library/Caches/MeteorView/Build"
archive="${METEOR_LIBMOBI_ARCHIVE:-$cache/$release}"
mkdir -p "$out" "$frameworks"
if [[ ! -f "$archive" && -z ${METEOR_LIBMOBI_ARCHIVE+x} ]]; then
    mkdir -p "$cache"
    incoming=$(mktemp "$cache/.download.XXXXXX")
    trap 'rm -f "$incoming"' EXIT
    /usr/bin/curl -q --fail --silent --show-error --location --proto '=https' --proto-redir '=https' \
        --connect-timeout 20 --max-time 150 --retry 2 --output "$incoming" "$url"
    [[ "$(/usr/bin/shasum -a 256 < "$incoming" | awk '{print $1}')" == "$sha" ]] ||
        { echo "libmobi 下載檔案的 SHA-256 不符。" >&2; exit 1; }
    mv "$incoming" "$archive"
fi
[[ -f "$archive" && "$(/usr/bin/shasum -a 256 < "$archive" | awk '{print $1}')" == "$sha" ]] ||
    { echo "請提供指定版本的 libmobi 0.12 原始碼壓縮檔。" >&2; exit 1; }
/usr/bin/tar -xzf "$archive" -C "$out" libmobi-0.12/src libmobi-0.12/COPYING libmobi-0.12/tests/samples
cd "$out/libmobi-0.12/src"
xcrun clang -O2 -dynamiclib -fvisibility=hidden -DHAVE_STRDUP=1 -DUSE_ZLIB=1 '-DPACKAGE_VERSION="0.12"' \
    -DMOBI_INLINE=inline -mmacosx-version-min=12.0 "$@" -install_name '@executable_path/../Frameworks/libmobi.dylib' \
    buffer.c compression.c debug.c index.c memory.c meta.c parse_rawml.c read.c structure.c util.c write.c \
    -lz -o "$frameworks/libmobi.dylib"
cp ../COPYING "$frameworks/../Resources/libmobi-LGPL-3.0.txt"
