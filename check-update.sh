#!/bin/bash
# Compare the installed app's recorded signing requirement with the candidate.
# Read-only: no installation, re-signing, preference change or privacy reset.
set -euo pipefail
export LC_ALL=en_US.UTF-8
if [[ $# -lt 1 || $# -gt 2 ]];then
    echo "用法：$0 新版.app [已安裝的版本.app]" >&2
    exit 2
fi
candidate=$1
installed=${2:-"$HOME/Applications/Meteor View.app"}
for app in "$installed" "$candidate";do
    if [[ ! -f "$app/Contents/Info.plist" ]] ||
        [[ "$(/usr/bin/plutil -extract CFBundleIdentifier raw "$app/Contents/Info.plist")" != local.meteor.MeteorView ]];then
        echo "找不到 Meteor View 或識別碼不符。$app" >&2
        exit 2
    fi
    /usr/bin/codesign --verify --all-architectures --deep --strict "$app" || exit 2
done
requirement=$(/usr/bin/codesign -d -r- "$installed" 2>&1 | /usr/bin/sed -n 's/^\(# \)\{0,1\}designated => //p')
if [[ -z "$requirement" || "$requirement" == *$'\n'* ]];then
    echo "無法確認已安裝版本的簽署要求。" >&2
    exit 2
fi
if ! /usr/bin/codesign --verify --all-architectures --strict -R="$requirement" "$candidate";then
    echo "新版不符合已安裝版本的簽署要求。更新後 macOS 可能重新詢問檔案取用權限。" >&2
    exit 3
fi
echo "新版符合已安裝版本的簽署要求。這項檢查不會讀取或更改私隱設定。"
