#!/usr/bin/env bash
# Convert the engine intro master to the versions the importer adds to the packages: H.264 for the
# Vita's hardware decoder and MPEG-1, which the other games decode with pl_mpeg.
# Usage: tools/encode-engine-intro.sh [MASTER] [OUTPUT_DIR]. The finished versions in vita-ui/engine-intro were made
# separately, so the default output is build/engine-intro: compare before copying anything over them.
set -euo pipefail

root=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd -P)
master=${1:-$root/vita-ui/light-engine-master.mp4}
out=${2:-$root/build/engine-intro}
command -v ffmpeg >/dev/null || { printf 'encode-engine-intro.sh: ffmpeg is required\n' >&2; exit 1; }
[[ -f $master ]] || { printf 'encode-engine-intro.sh: no master at %s\n' "$master" >&2; exit 1; }
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
mkdir -p "$out"

# pl_mpeg converts with BT.601, whatever the size.
encode() {
    local name=$1 size=$2 fps=$3 rate=$4 pass
    for pass in 1 2; do
        ffmpeg -hide_banner -loglevel error -y -i "$master" -map 0:v:0 -map 0:a:0 -map_metadata -1 \
            -vf "scale=$size:flags=lanczos:in_color_matrix=bt709:out_color_matrix=bt601:out_range=tv,fps=$fps,format=yuv420p" \
            -c:v mpeg1video -b:v "${rate}k" -maxrate "$((rate * 2))k" -bufsize 8000k -g 15 -bf 2 -trellis 2 -mbd rd \
            -cmp satd -subcmp satd -pass "$pass" -passlogfile "$work/$name" \
            -c:a mp2 -b:a 224k -ar 48000 -ac 2 -f mpeg "$work/$name"
    done
    mv -f -- "$work/$name" "$out/$name"
}
encode_vita() {
    local name=$1 size=$2 fps=$3 rate=$4 pass
    for pass in 1 2; do
        ffmpeg -hide_banner -loglevel error -y -i "$master" -map 0:v:0 -map 0:a:0 -map_metadata -1 \
            -vf "scale=$size:flags=lanczos:in_color_matrix=bt709:out_color_matrix=bt709:out_range=tv,fps=$fps,format=yuv420p" \
            -c:v libx264 -preset veryslow -profile:v main -level:v 3.1 -refs 2 -bf 2 -g 30 \
            -b:v "${rate}k" -maxrate "$((rate * 2))k" -bufsize "$((rate * 2))k" \
            -colorspace bt709 -color_primaries bt709 -color_trc bt709 -color_range tv \
            -pass "$pass" -passlogfile "$work/$name" \
            -c:a aac -b:a 160k -ar 48000 -ac 2 -movflags +faststart "$work/$name"
    done
    mv -f -- "$work/$name" "$out/$name"
}
encode_vita engine-intro.mp4 960:544 30 1700
encode engine-intro.mpg 960:544 30 3000
encode engine-intro-hq.mpg 1920:1080 60 13000
ls -l "$out"
