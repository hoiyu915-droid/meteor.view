#!/bin/bash
# Source this file from a build script. The local config contains one public
# certificate fingerprint. Do not evaluate it or export private key material.
meteor_signing_identity() {
    local config="$HOME/Library/Application Support/Meteor/CodeSigning/identity.sha1"
    local selected
    if [[ $# -gt 0 ]]; then
        selected=$1
    elif [[ -d "${config%/*}" || -e "$config" ]]; then
        [[ -f "$config" && -r "$config" ]] || { echo "無法讀取本機簽署設定。" >&2; return 2; }
        selected=$(cat "$config") || return 2
    else
        printf '%s\n' -
        return
    fi
    # A specifically selected self-signed leaf can sign local builds without
    # making it a trusted CA. Never pick a different identity on failure.
    if [[ ! "$selected" =~ ^[a-fA-F0-9]{40}$ ]] ||
        ! /usr/bin/security find-identity -p codesigning |
            /usr/bin/awk -v id="$selected" 'toupper($2)==toupper(id) && ($0 !~ /\(CSSMERR_/ || $NF=="(CSSMERR_TP_NOT_TRUSTED)") {found=1} END{exit !found}'; then
        echo "找不到指定的程式碼簽署身分。請檢查憑證指紋及登入鑰匙圈。" >&2
        return 2
    fi
    printf '%s\n' "$selected"
}
meteor_sign_code() (
    set -euo pipefail
    local code=$1 selected=$2 identifier=$3
    /usr/bin/codesign --force --sign "$selected" --timestamp=none "$code"
    /usr/bin/codesign --verify --all-architectures --deep --strict --verbose=2 "$code"
    if [[ "$selected" != - ]]; then
        /usr/bin/codesign --verify --all-architectures --strict \
            -R="identifier \"$identifier\" and certificate leaf = H\"$selected\"" "$code"
        local scratch
        scratch=$(mktemp -d "${TMPDIR%/}/meteor-certificate.XXXXXX")
        trap 'rm -rf "$scratch"' EXIT
        /usr/bin/codesign -d --extract-certificates="$scratch/cert" "$code" 2>/dev/null
        /usr/bin/openssl x509 -in "$scratch/cert0" -inform DER -checkend 0 -noout >/dev/null ||
            { echo "簽署憑證已過期或無法驗證。" >&2; exit 2; }
    fi
)
