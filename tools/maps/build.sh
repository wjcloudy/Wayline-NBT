#!/usr/bin/env bash
# Input is an ID-sorted Geofabrik UK PBF. No network access, no tile scraping.
set -euo pipefail
cd "$(dirname "$0")/../.."
if [[ $# -ne 3 ]]; then echo 'Usage: bash tools/maps/build.sh source.osm.pbf YYYYMMDD output-folder' >&2; exit 2; fi
mkdir -p build "$3"
g++ -std=c++17 -O3 -Wall -Wextra -Isrc tools/maps/compile.cpp -pthread -lz -o build/map-compiler
build/map-compiler "$1" "$3" "$2"
g++ -std=c++11 -O2 -Isrc -Ideps/sdk/include tests/maps.cpp -o build/maps-test
build/maps-test "$3" uk
