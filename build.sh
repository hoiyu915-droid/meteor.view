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
cp -R "Resources/範例圖庫" "$app/Contents/Resources/"
cp "Resources/潮汐.svg" "$app/Contents/Resources/範例圖庫/01 潮汐.svg"
chflags -R nohidden "$app/Contents/Resources/範例圖庫"
xcrun clang -Wall -Wextra -Werror -O2 -fobjc-arc Icon.m -framework Cocoa -o "$out/icon"
"$out/icon" Resources/Icon.svg "$out/MeteorView.iconset"
iconutil -c icns "$out/MeteorView.iconset" -o "$app/Contents/Resources/MeteorView.icns"
sdk=$(xcrun --show-sdk-path)
arch=(-arch arm64 -arch x86_64)
sources=(Main.mm App.mm Browser.mm Page.mm Canvas.mm Printing.mm Defaults.mm Worker.mm)
if [[ ${VIEWER_TEST:-0} == 1 ]]; then
    arch=(-DVIEWER_TEST)
    sources+=(Tests/Window.mm)
fi
xcrun clang++ -O3 -std=c++17 -fobjc-arc -Wall -Wextra -Werror -Wno-unused-parameter -mmacosx-version-min=12.0 "${arch[@]}" \
    -I"$sdk/usr/include/libxml2" "${sources[@]}" -framework Cocoa -framework QuartzCore -framework ImageIO \
    -framework UniformTypeIdentifiers -framework PDFKit -lxml2 -lz -o "$app/Contents/MacOS/MeteorView"
meteor_sign_code "$app" "$identity" local.meteor.MeteorView
installed="$HOME/Applications/Meteor View.app"
if [[ ${VIEWER_TEST:-0} != 1 && -d "$installed" ]];then
    if ! ./check-update.sh "$app" "$installed" >&2;then
        echo "已保留新建的 App，未替換目前安裝。更新前請核對簽署身分。" >&2
    fi
fi
printf '%s\n' "$app"
