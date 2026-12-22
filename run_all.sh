#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "$0")" && pwd)"
cd "$ROOT"
REPEATS="${1:-5}"
i=1
mkdir -p "$ROOT/output"
while ! mkdir "$ROOT/output/experiment_$i" 2>/dev/null; do
    [[ -d "$ROOT/output/experiment_$i" ]] || exit 1
    i=$((i+1))
done
OUTPUT="$ROOT/output/experiment_$i"
mkdir -p "$OUTPUT/results"
"${PYTHON:-python3}" datasets/verify_inputs.py
bash run_tests.sh
BIN=build
if ! ([[ "${USE_CMAKE:-0}" != 1 ]] && command -v make >/dev/null 2>&1 && command -v "${CXX:-c++}" >/dev/null 2>&1); then
    BIN=build/cmake
    if grep -q '^CMAKE_CONFIGURATION_TYPES:[^=]*=.' "$BIN/CMakeCache.txt"; then BIN="$BIN/Release"; fi
fi
"$BIN/phase2_experiment" --mode all --input results --root "$OUTPUT" --repeats "$REPEATS"
"$BIN/sibling_benchmark" "$OUTPUT"
"$BIN/sibling_rank_validation" "$OUTPUT/results/sibling_rank_validation.csv"
if [[ "$(uname -s)" == Linux ]]; then
    bash benchmarks/run_peak_memory.sh "$OUTPUT" "$BIN"
fi
"$BIN/phase2_real_data" --mode wordlist --input datasets/real/hunspell/en_US.dic --repeats "$REPEATS" --root "$OUTPUT"
MPLBACKEND=Agg "${PYTHON:-python3}" visualization/plot_results.py --root "$OUTPUT"
echo "Complete. Results: $OUTPUT/results"
