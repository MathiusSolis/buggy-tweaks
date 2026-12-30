#!/bin/sh
# Extracts the audio tracks of a CD image (cue/bin) as Ogg Vorbis files named by CD track number
# (Track02.ogg, Track03.ogg, ...), for BuggyTweaks' music without the CD (the game's Music folder).
#
#   tools/extract-music.sh <image.cue> <output folder>
#
# Each file starts at the track's INDEX 01 and ends where the next track's pregap (INDEX 00, or INDEX 01 without one)
# begins in the same file, or with the file. Raw sectors are 2352 bytes: 16-bit stereo PCM, 44.1 kHz, little-endian.
# The image is only read. Needs ffmpeg.
set -eu

[ $# -eq 2 ] || { echo "usage: $0 <image.cue> <output folder>" >&2; exit 2; }
cue=$1
out=$2
[ -f "$cue" ] || { echo "no such cue file: $cue" >&2; exit 1; }
command -v ffmpeg >/dev/null || { echo "ffmpeg is needed" >&2; exit 1; }
dir=$(dirname -- "$cue")
mkdir -p -- "$out"

# one line per track: number, type, first sector, sector after the last (-1: end of the file), file
tracks=$(tr -d '\r' < "$cue" | awk '
    function sector(t,   p) { split(t, p, ":"); return (p[1] * 60 + p[2]) * 75 + p[3] }
    /^[ \t]*FILE/   { match($0, /".*"/); file = substr($0, RSTART + 1, RLENGTH - 2) }
    /^[ \t]*TRACK/  { n++; num[n] = $2 + 0; type[n] = $3; name[n] = file; pre[n] = -1; start[n] = -1 }
    /^[ \t]*INDEX/  { if ($2 + 0 == 0) pre[n] = sector($3); else if ($2 + 0 == 1) start[n] = sector($3) }
    END {
        for (i = 1; i <= n; i++) {
            end = -1
            if (i < n && name[i + 1] == name[i]) end = pre[i + 1] >= 0 ? pre[i + 1] : start[i + 1]
            printf "%d\t%s\t%d\t%d\t%s\n", num[i], type[i], start[i], end, name[i]
        }
    }')

count=0
tab=$(printf '\t')
while IFS=$tab read -r num type start end file; do
    [ "$type" = AUDIO ] || continue
    bin=$dir/$file
    [ -f "$bin" ] || { echo "missing: $bin" >&2; exit 1; }
    [ "$start" -ge 0 ] || { echo "track $num has no INDEX 01" >&2; exit 1; }
    [ "$end" -ge 0 ] || end=$(($(wc -c < "$bin") / 2352))
    ogg=$out/$(printf 'Track%02d.ogg' "$num")
    echo "$ogg: $(((end - start) / 75)) s"
    tail -c +$((start * 2352 + 1)) -- "$bin" | head -c $(((end - start) * 2352)) |
        ffmpeg -nostdin -loglevel error -y -f s16le -ar 44100 -ac 2 -i pipe:0 -c:a libvorbis -q:a 5 -f ogg "$ogg.part"
    mv -f -- "$ogg.part" "$ogg"
    count=$((count + 1))
done <<LIST
$tracks
LIST
[ "$count" -gt 0 ] || { echo "no audio tracks in $cue" >&2; exit 1; }
echo "$count tracks written to $out"
