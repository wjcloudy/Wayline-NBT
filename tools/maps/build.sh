#!/usr/bin/env bash
# Input is an ID-sorted Geofabrik PBF. No network access, no tile scraping.
set -euo pipefail
cd "$(dirname "$0")/../.."
if [[ $# -lt 3 || $# -gt 4 ]]; then echo 'Usage: bash tools/maps/build.sh source.osm.pbf YYYYMMDD|auto output-folder [region]' >&2; exit 2; fi
mkdir -p build "$3"
g++ -std=c++17 -O3 -Wall -Wextra -Isrc tools/maps/compile.cpp -pthread -lz -o build/map-compiler
build/map-compiler "$1" "$3" "$2" "${4:-UK}"
g++ -std=c++11 -O2 -Isrc -Ideps/sdk/include tests/maps.cpp -o build/maps-test
build/maps-test "$3" "${4:-UK}"
