#!/bin/bash
# times every schedule at several thread counts, median of 3 runs each.
# render time only (the program times itself, file writing isn't included).
# usage: scripts/bench.sh [path/to/release/raytracer] > bench/results.csv
bin=${1:-./build/raytracer}
args="--width 400 --spp 50"   # final scene, smaller: ~12 s on one core
runs=3

# prints the median "Done in X s" time of $runs runs
median_time() {
    for ((r = 0; r < runs; r++)); do
        $bin $args "$@" 2>&1 >/dev/null | tr '\r' '\n' | grep "Done in" | awk '{print $3}'
    done | sort -n | sed -n "$(( (runs + 1) / 2 ))p"
}

echo "schedule,threads,seconds"
one=$(median_time --threads 1)   # 1 thread is the same work for every schedule
for s in static interleaved dynamic tiles pool; do
    echo "$s,1,$one"
    for n in 2 4 6 8 10; do
        echo "$s,$n,$(median_time --schedule $s --threads $n)"
    done
done
