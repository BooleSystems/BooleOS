#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
# booleos/tools/verify_release.sh
# Checks a published release against CLAUDE.md's release checklist:
#   tools/verify_release.sh vX.Y.Z
# tag annotated and on `stable`, Release exists and is not a draft, the zip
# asset is attached and holds exactly iso + clean disk + README, the title and
# the body follow the format. Read-only (gh api, a download into a temp dir).
set -euo pipefail
TAG="${1:?usage: verify_release.sh vX.Y.Z}"
REPO="${REPO:-BooleSystems/BooleOS}"
VER="${TAG#v}"
fail=0
bad() { echo "FAIL  $*"; fail=1; }
ok()  { echo "ok    $*"; }

TT="$(gh api "repos/$REPO/git/ref/tags/$TAG" --jq .object.type 2>/dev/null || echo missing)"
[ "$TT" = tag ] && ok "tag $TAG is annotated" || bad "tag $TAG is $TT (want an annotated tag)"
SHA="$(gh api "repos/$REPO/commits/$TAG" --jq .sha)"
gh api "repos/$REPO/compare/$SHA...stable" --jq .status | grep -Eq 'identical|ahead' \
    && ok "tag commit is on stable" || bad "tag commit ${SHA:0:7} is not an ancestor of stable"

# REST only (gh api), so the script also runs where GitHub's GraphQL API, and
# with it `gh release view`/`gh release download`, is not available.
J="$(gh api "repos/$REPO/releases/tags/$TAG")"
[ "$(echo "$J" | jq -r .draft)" = false ] && ok "not a draft" || bad "release is a draft"
echo "$J" | jq -r .name | grep -q "^BooleOS $VER - " && ok "title: $(echo "$J" | jq -r .name)" || bad "title is not 'BooleOS $VER - <name>'"
BODY="$(echo "$J" | jq -r .body)"
echo "$BODY" | head -n 1 | grep -Eq "^\*\*BooleOS $VER - (Phase [0-9]+|Patch): " && ok "body first line" || bad "body first line is not '**BooleOS $VER - Phase N: <name>**' (or 'Patch: <name>')"
echo "$BODY" | grep -q "Don't want to compile" && ok "body has the 'Don't want to compile?' paragraph" || bad "body lacks the 'Don't want to compile?' paragraph"
echo "$BODY" | grep -q '^## Changes' && ok "body has '## Changes'" || bad "body lacks '## Changes'"
echo "$BODY" | grep -q 'CHANGELOG' && ok "body links the CHANGELOG" || bad "body does not link the CHANGELOG"
echo "$J" | jq -e --arg n "booleos-$VER.zip" '.assets[]|select(.name==$n)' >/dev/null \
    && ok "asset booleos-$VER.zip attached" || bad "asset booleos-$VER.zip missing"

D="$(mktemp -d)"
trap 'rm -rf "$D"' EXIT
AID="$(echo "$J" | jq -r --arg n "booleos-$VER.zip" '.assets[]|select(.name==$n)|.id')"
{ [ -n "$AID" ] && gh api -H "Accept: application/octet-stream" "repos/$REPO/releases/assets/$AID" > "$D/booleos-$VER.zip"; } \
    || { rm -f "$D/booleos-$VER.zip"; bad "could not download the zip"; }
if [ -f "$D/booleos-$VER.zip" ]; then
    [ "$(unzip -Z1 "$D/booleos-$VER.zip" | LC_ALL=C sort | tr '\n' ' ')" = "README.txt booleos.iso disk.img " ] \
        && ok "zip holds README.txt, booleos.iso, disk.img" || bad "zip content differs"
    unzip -q "$D/booleos-$VER.zip" -d "$D/z"
    [ "$(mdir -b -i "$D/z/disk.img" :: | tr -d '\r' | tr 'A-Z' 'a-z' | tr '\n' ' ')" = "::/readme.txt " ] \
        && ok "disk.img holds only readme.txt" || bad "disk.img is not blank"
    xorriso -indev "$D/z/booleos.iso" -report_el_torito plain 2>&1 | grep -q UEFI \
        && ok "ISO has a UEFI boot entry" || bad "ISO has no UEFI entry"
    grep -q -- '-display\|-no-reboot' "$D/z/README.txt" && bad "README.txt command has -display/-no-reboot" || ok "README.txt command is clean"
fi
exit $fail
