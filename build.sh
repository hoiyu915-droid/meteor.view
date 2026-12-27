#!/bin/bash
set -euo pipefail
export LC_ALL=en_US.UTF-8
cd "$(dirname "$0")"
source ./sign-code.sh
if [[ ${VIEWER_TEST:-0} == 1 ]]; then
    identity=-
elif [[ -n ${METEOR_VIEW_SIGN_IDENTITY+x} ]]; then
    identity=$(meteor_signing_identity "$METEOR_VIEW_SIGN_IDENTITY")
else
    identity=$(meteor_signing_identity)
fi
out=${1:-$(mktemp -d "${TMPDIR%/}/MeteorView.XXXXXX")}
mkdir -p "$out"
out=$(cd "$out" && pwd)
app="$out/Meteor View.app"
if [[ -e "$app" ]]; then echo "請使用新的建置目錄，以保留上一版。" >&2;exit 1;fi
mkdir -p "$app/Contents/MacOS" "$app/Contents/Resources" "$out/MeteorView.iconset"
cp Info.plist "$app/Contents/"
plutil -lint "$app/Contents/Info.plist"
cp "Resources/潮汐.svg" "Resources/使用說明.txt" "$app/Contents/Resources/"
python3 make-sample-book.py "$app/Contents/Resources/電子書/海岸來信.epub"
cp -R "Resources/範例圖庫" "$app/Contents/Resources/"
cp "Resources/潮汐.svg" "$app/Contents/Resources/範例圖庫/01 潮汐.svg"
chflags -R nohidden "$app/Contents/Resources/範例圖庫"
xcrun clang -Wall -Wextra -Werror -O2 -fobjc-arc Icon.m -framework Cocoa -o "$out/icon"
"$out/icon" Resources/Icon.svg "$out/MeteorView.iconset"
iconutil -c icns "$out/MeteorView.iconset" -o "$app/Contents/Resources/MeteorView.icns"
sdk=$(xcrun --show-sdk-path)
arch=(-arch arm64 -arch x86_64)
library_arch=("${arch[@]}")
sources=(Main.mm App.mm Browser.mm Page.mm Canvas.mm Printing.mm Defaults.mm Worker.mm)
if [[ ${VIEWER_TEST:-0} == 1 ]]; then
    arch=(-DVIEWER_TEST)
    library_arch=(-arch "$(uname -m)")
    sources+=(Tests/Window.mm)
fi
frameworks="$app/Contents/Frameworks"
./build-kindle.sh "$out/Kindle" "$frameworks" "${library_arch[@]}"
/usr/bin/codesign --sign "$identity" --identifier local.meteor.MeteorView.libmobi --force --timestamp=none "$frameworks/libmobi.dylib"
/usr/bin/codesign --verify --all-architectures --strict "$frameworks/libmobi.dylib"
xcrun clang++ -O3 -std=c++17 -fobjc-arc -Wall -Wextra -Werror -Wno-unused-parameter -mmacosx-version-min=12.0 "${arch[@]}" \
    -I"$sdk/usr/include/libxml2" -I"$out/Kindle/libmobi-0.12/src" "${sources[@]}" -framework Cocoa -framework QuartzCore -framework ImageIO \
    -framework UniformTypeIdentifiers -framework PDFKit -framework CoreText -lxml2 -lz -larchive "$frameworks/libmobi.dylib" -o "$app/Contents/MacOS/MeteorView"
meteor_sign_code "$app" "$identity" local.meteor.MeteorView
installed="$HOME/Applications/Meteor View.app"
if [[ ${VIEWER_TEST:-0} != 1 && -d "$installed" ]];then
    if ! ./check-update.sh "$app" "$installed" >&2;then
        echo "已保留新建的 App，未替換目前安裝。更新前請核對簽署身分。" >&2
    fi
fi
printf '%s\n' "$app"
