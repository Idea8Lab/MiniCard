#!/usr/bin/env bash
set -euo pipefail

build_dir="${1:-build}"
output="${2:-solar-system-demo.mp4}"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT

"$build_dir/src/app/minicad" --record "$work/cad.mp4" --demo solar
"$build_dir/demos/solar_system/minicad_solar" --record "$work/solar.mp4"

poster_at=21
ffmpeg -loglevel error -y -ss "$poster_at" -i "$work/solar.mp4" -frames:v 1 "$work/poster.png"
ffmpeg -loglevel error -y -ss "$poster_at" -t 2 -i "$work/solar.mp4" -c:v libx264 -crf 14 -pix_fmt yuv420p "$work/intro.mp4"

ffmpeg -loglevel error -y -i "$work/intro.mp4" -i "$work/cad.mp4" -i "$work/solar.mp4" -i "$work/poster.png" \
  -filter_complex "[0:v][1:v][2:v]concat=n=3:v=1[v]" \
  -map "[v]" -map 3 -c:v:0 libx264 -preset slow -crf 24 -pix_fmt yuv420p \
  -c:v:1 png -disposition:v:1 attached_pic -movflags +faststart "$output"

ffprobe -v error -show_entries format=duration -of default=nw=1:nk=1 "$output" | xargs printf 'Wrote %s (%.0f s)\n' "$output"
