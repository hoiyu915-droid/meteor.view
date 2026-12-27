#!/bin/bash
set -euo pipefail
export LC_ALL=en_US.UTF-8
cd "$(dirname "$0")/.."
src=$PWD
out=$(mktemp -d "${TMPDIR%/}/MV-Test.XXXXXX")
printf '測試資料夾  %s\n' "$out"
VIEWER_TEST=1 ./build.sh "$out/app"
exe="$out/app/Meteor View.app/Contents/MacOS/MeteorView"
xcrun clang++ -std=c++17 -O2 -Wall -Wextra -Werror Tests/Geometry.cpp -framework CoreGraphics -o "$out/geometry"
"$out/geometry"
python3 Tests/Compatibility.py "$exe" --worker
python3 Tests/Books.py "$exe" "$out" "$out/app/Kindle/libmobi-0.12/tests/samples"
if [[ ${MEDIA:-0} == 1 ]]; then
    (cd "$out" && python3 "$src/Tests/MakeMedia.py" && python3 "$src/Tests/Media.py" "$exe" --worker)
fi
if [[ ${LARGE:-0} == 1 ]]; then
    mkdir "$out/layers"
    xcrun clang++ -std=c++17 -O3 -Wall -Wextra -Werror Tests/Fixture.cpp -o "$out/fixture"
    for i in 0 1 2 3;do "$out/fixture" "$out/layers/Wave-$i.svg" 300 "$i";done
    python3 Tests/Stress.py "$exe" "$out/layers"
fi
"$exe" --run-tests "$out/ui" "$out"
printf '測試完成。輸出位於 %s\n' "$out"
