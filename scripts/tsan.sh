#!/bin/bash
# builds with ThreadSanitizer and runs every schedule on a tiny image.
# any data race gets reported as "WARNING: ThreadSanitizer"
set -e
cmake -S . -B cmake-build-tsan -DCMAKE_BUILD_TYPE=RelWithDebInfo -DENABLE_TSAN=ON > /dev/null
cmake --build cmake-build-tsan > /dev/null

fail=0
for s in static interleaved dynamic tiles pool; do
    races=$(./cmake-build-tsan/raytracer --width 200 --spp 4 --schedule $s 2>&1 >/dev/null \
            | grep -c "WARNING: ThreadSanitizer" || true)
    echo "$s: $races races"
    [ "$races" -eq 0 ] || fail=1
done
exit $fail
