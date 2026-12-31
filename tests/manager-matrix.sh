#!/usr/bin/env bash
# Build just the upstream local package verifiers, without contacting the car.
set -euo pipefail
cd "$(dirname "$0")/.."
root=$PWD
checks="$root/build/manager-matrix"
mkdir -p "$checks"
checkout() {
    local project=$1 ref=$2 path=$3
    if [[ ! -d "$path/.git" ]]; then
        git init -q "$path"
        git -C "$path" remote add origin "https://github.com/NBTFoundry/$project.git"
    fi
    [[ "$(git -C "$path" remote get-url origin)" == "https://github.com/NBTFoundry/$project.git" ]]
    if ! git -C "$path" cat-file -e "$ref^{commit}" 2>/dev/null; then
        if [[ "$ref" == v* ]]; then
            git -C "$path" fetch -q --depth=1 origin "refs/tags/$ref:refs/tags/$ref"
        else
            git -C "$path" fetch -q --depth=1 origin "$ref"
        fi
    fi
    git -C "$path" checkout -q --detach "$ref"
    git -C "$path" diff --quiet
}
for version in v0.60.6 v0.57.4 v0.43.0; do
    mgr="$checks/$version/manager"
    sdk="$checks/$version/sdk"
    checkout manager "$version" "$mgr"
    rev=$(tr -d '[:space:]' < "$mgr/sdk.ref")
    if [[ "$version" == v0.60.6 ]]; then
        test "$rev" = eacb0088501d7a9792f8f5a72b4c65ac287cda1c
    elif [[ "$version" == v0.57.4 ]]; then
        test "$rev" = cc79fbdf0afd2ec16b7bcc3ea38d1556feef0e24
    else
        test "$rev" = 1f5d80e9dbb338fc4f04b935178fa97714adef05
    fi
    if [[ -d deps/sdk/.git && "$(git -C deps/sdk rev-parse HEAD)" == "$rev" ]]; then
        sdk="$root/deps/sdk"
    else
        checkout sdk "$rev" "$sdk"
    fi
    echo "$version $(git -C "$mgr" rev-parse HEAD) sdk $rev"
    git -C "$mgr" -c url.https://github.com/.insteadOf=git@github.com: submodule update --init --depth=1 third_party/zstd
    if [[ "$version" == v0.43.0 ]]; then
        git -C "$sdk" -c url.https://github.com/.insteadOf=git@github.com: submodule update --init --depth=1 third_party/lvgl
    fi
    make -s -j4 -C "$mgr" NBT_SDK_DIR="$sdk" "$mgr/build/nbt-verify"
    bash tests/manager.sh "$mgr" release
done
echo 'Checked the single Wayline build against all three Manager tags'
