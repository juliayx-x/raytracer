#!/bin/bash
# renders a small image on 1 thread, then with every schedule and thread count,
# and checks they're all byte-identical. usage: scripts/check.sh [path/to/raytracer]
bin=${1:-./build/raytracer}
args="--width 200 --spp 10"
tmp=$(mktemp -d)

$bin $args --threads 1 > "$tmp/ref.ppm" 2>/dev/null
fail=0
for s in static interleaved dynamic tiles pool; do
    for n in 2 4 10; do
        $bin $args --schedule $s --threads $n > "$tmp/out.ppm" 2>/dev/null
        if cmp -s "$tmp/ref.ppm" "$tmp/out.ppm"; then
            echo "ok    $s threads=$n"
        else
            echo "FAIL  $s threads=$n"
            fail=1
        fi
    done
done

rm -r "$tmp"
exit $fail
