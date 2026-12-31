#!/usr/bin/env bash
# A disposable key checks the archive structure without granting CI the ability
# to publish an update signed by the owner.
set -euo pipefail
scratch=$(mktemp -d)
trap 'rm -rf -- "$scratch"' EXIT
umask 077
openssl genpkey -algorithm RSA -pkeyopt rsa_keygen_bits:3072 -out "$scratch/test.key" 2>/dev/null
openssl pkey -in "$scratch/test.key" -pubout -out "$scratch/public.pem"
sha256sum build/wayline.so build/resources/wayline.bin
ver=$(awk '/^VER :=/{print $3}' Makefile)
seq=$(awk '/^SEQ :=/{print $3}' Makefile)
python3 deps/manager/tools/package.py @release/package.args --key "$scratch/test.key" \
  --assets build/resources --output "$scratch/smoke.nbt" --version "$ver" --sequence "$seq" build/wayline.so
deps/manager/build/nbt-verify "$scratch/smoke.nbt" "$scratch/public.pem" wayline nbt_6.5_armv7
size=$(stat -c %s "$scratch/smoke.nbt")
printf 'NBT archive %s bytes\n' "$size"
test "$size" -le $((64*1024*1024))
