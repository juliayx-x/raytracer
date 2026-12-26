#!/bin/bash
# builds scalar / simd, each with and without NATIVE_CPU, and times them, median of 5 runs.
# also checks the four renders are byte-identical.
# usage: scripts/bench_simd.sh /scratch/dir > bench/simd.csv   (the dir only holds build trees)
work=${1:?usage: bench_simd.sh scratch-dir}
src=$(cd "$(dirname "$0")/.." && pwd)
runs=5

median_time() {
    local bin=$1; shift
    for ((r = 0; r < runs; r++)); do
        $bin "$@" 2>&1 >/dev/null | tr '\r' '\n' | grep "Done in" | awk '{print $3}'
    done | sort -n | sed -n "$(( (runs + 1) / 2 ))p"
}

mkdir -p "$work"
names=(scalar scalar_native simd simd_native)
flags=("-DSIMD=OFF" "-DSIMD=OFF -DNATIVE_CPU=ON" "-DSIMD=ON" "-DSIMD=ON -DNATIVE_CPU=ON")

for i in 0 1 2 3; do
    cmake -S "$src" -B "$work/${names[$i]}" -DCMAKE_BUILD_TYPE=Release ${flags[$i]} > /dev/null
    cmake --build "$work/${names[$i]}" --target raytracer > /dev/null
done

# same pixels whichever way the box test is compiled
fail=0
for i in 1 2 3; do
    for a in "--width 200 --spp 10" "--scene cornell --width 200 --spp 10"; do
        "$work/scalar/raytracer" $a > "$work/a.ppm" 2>/dev/null
        "$work/${names[$i]}/raytracer" $a > "$work/b.ppm" 2>/dev/null
        cmp -s "$work/a.ppm" "$work/b.ppm" || { echo "DIFF ${names[$i]}: $a" >&2; fail=1; }
    done
done

echo "config,final_1_thread,final_10_threads,cornell_10_threads"
for i in 0 1 2 3; do
    b="$work/${names[$i]}/raytracer"
    echo "${names[$i]},$(median_time $b --width 400 --spp 50 --threads 1),$(median_time $b --width 400 --spp 50 --threads 10),$(median_time $b --scene cornell --width 300 --spp 64 --threads 10)"
done
exit $fail
