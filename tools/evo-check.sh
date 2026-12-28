#!/usr/bin/env bash
# An offline layout check. Never execute software inside a backup or source
# the QNX environment here. Authoritative checks are in nbt-sim setup.
set -eu
if (( $# < 1 || $# > 2 )); then
    echo 'Usage: bash tools/evo-check.sh /path/to/evo-backup [~/qnx650]' >&2
    exit 2
fi
tree=$1
qnx=${2:-"$HOME/qnx650"}
rc=0
check() {
    local kind=$1 path=$2
    if { [[ $kind == dir && -d $path ]] || [[ $kind == file && -f $path && -r $path && -s $path ]]; }; then
        printf '  OK       %s\n' "$path"
    else
        printf '  Missing, empty or inaccessible  %s\n' "$path" >&2
        rc=1
    fi
}
printf 'NBT EVO firmware tree\n'
check file "$tree/opt/hmi/ID5/bin/HmiMain3D"
check dir  "$tree/opt/sys"
check file "$tree/etc/someip/someip.conf"
printf 'QNX SDP for Linux\n'
if [[ -f "$qnx/env.sh" ]]; then
    check file "$qnx/env.sh"
else
    check file "$qnx/host/linux/x86/usr/bin/qcc"
    check dir  "$qnx/target/qnx6"
fi
if (( rc )); then
    echo 'Check both parent paths. For EVO you need complete opt and etc trees from one unit.' >&2
    exit 1
fi
echo 'Layout found. This does not establish completeness, software version, licensing or compiler support.'
echo 'From a trusted NBTFoundry/simulator checkout, run'
printf '  ./setup.sh --qnx %q --firmware %q --units evo\n' "$(realpath -- "$qnx")" "$(realpath -- "$tree")"
