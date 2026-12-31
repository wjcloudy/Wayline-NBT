#!/usr/bin/env bash
# Workstation tool. Input is ID-sorted OSM XML or PBF. The runtime never
# needs RoutingKit, libosmium, or the original extract.
set -euo pipefail
cd "$(dirname "$0")/../.."
if [[ $# -lt 3 || $# -gt 4 ]]; then
    echo 'Usage: ROUTINGKIT=/path/to/RoutingKit bash tools/maps/build-routes.sh source.osm.pbf YYYYMMDD output.wlg [region]' >&2
    exit 2
fi
rk=${ROUTINGKIT:-deps/RoutingKit}
[[ -f "$rk/lib/libroutingkit.a" ]] || { echo 'Build lib/libroutingkit.a in ROUTINGKIT first' >&2; exit 1; }
mkdir -p build "$(dirname "$3")"
g++ -std=c++17 -Wall -Wextra -O3 -isystem "$rk/include" tools/maps/route_graph.cpp \
    "$rk/lib/libroutingkit.a" -fopenmp -pthread -lexpat -lz -o build/route-compiler
tmp=$(mktemp "$3.XXXXXX")
trap 'rm -f -- "$tmp"' EXIT
build/route-compiler "$1" "$2" "$tmp" "${4:-UK}"
mv -f -- "$tmp" "$3"
trap - EXIT
sha256sum "$3"
