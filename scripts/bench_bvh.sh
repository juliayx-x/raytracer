#!/bin/bash
# times the plain list against the bvh as the scene grows, median of 3 runs each.
# usage: scripts/bench_bvh.sh [path/to/release/raytracer] > bench/bvh.csv
bin=${1:-./build/raytracer}
args="--width 200 --spp 100 --threads 10"   # long enough that the 20 ms progress poll is noise
runs=3

# prints the median "Done in X s" time of $runs runs
median_time() {
    for ((r = 0; r < runs; r++)); do
        $bin $args "$@" 2>&1 >/dev/null | tr '\r' '\n' | grep "Done in" | awk '{print $3}'
    done | sort -n | sed -n "$(( (runs + 1) / 2 ))p"
}

echo "grid,spheres,list_seconds,bvh_seconds"
for g in 2 5 11 22 44; do
    spheres=$($bin $args --grid $g --width 8 --spp 1 2>&1 >/dev/null | tr '\r' '\n' | grep Spheres | awk '{print $2}')
    echo "$g,$spheres,$(median_time --grid $g --bvh 0),$(median_time --grid $g --bvh 1)"
done
