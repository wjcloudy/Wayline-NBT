#!/usr/bin/env bash
# For a local checkout of NBTFoundry/nf-android-auto with its pinned submodule.
# Example: bash tests/receiver_keys.sh /path/to/nf-android-auto
set -euo pipefail
cd "$(dirname "$0")/.."
base="$(realpath "${1:-build/receiver}")"
third="${2:-$base/third_party/nbt-aad}"
receiver="$third/milestone-7/src"
sdk="${NBT_SDK_DIR:-$PWD/deps/sdk}"
[[ -f "$base/tests/controller_feed_test.cpp" && -f "$receiver/car/controller_feed.cpp" ]]
temp="$(mktemp -d)"
trap 'rm -f "$temp/receiver-test" "$temp/wayline-test" "$temp/"*.o; rmdir "$temp"' EXIT
flags=(-std=gnu++11 -O1 -g0 -DNBT_MOST_BRIDGE -DNBT_CONTROLLER_FEED
    -include "$receiver/nbtfoundry_seams.hpp" "-I$receiver" "-I$third/milestone-7/include" "-I$sdk/include")
for file in "$receiver"/{car/controller_feed,car/ccs_input,car/input_activity,most/client,most/bridge,dsi_client}.cpp \
            "$sdk"/src/readers/{most_wire,controller_wire,controller_input}.cpp; do
    g++ "${flags[@]}" -w -c "$file" -o "$temp/$(basename "$file").o"
done
g++ "${flags[@]}" "$base/tests/controller_feed_test.cpp" "$temp/"*.o -ldl -lpthread -o "$temp/receiver-test"
g++ "${flags[@]}" tests/receiver_keys.cpp "$temp/"*.o -ldl -lpthread -o "$temp/wayline-test"
"$temp/receiver-test"
"$temp/wayline-test"
