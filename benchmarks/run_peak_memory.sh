#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"
OUTPUT="${1:-$ROOT}"
BIN="${2:-build}"
mkdir -p "$OUTPUT/results"
temp="$OUTPUT/results/peak_memory.csv.tmp"
printf 'dataset,structure,n,baseline_rss_kib,baseline_peak_kib,post_build_rss_kib,peak_rss_kib\n' > "$temp"
for data in "$OUTPUT"/results/raw_data/D*.tsv; do
    [[ "$data" == *_queries.tsv ]] && continue
    for structure in trie radix; do
        "$BIN/peak_memory" "$structure" "$data" >> "$temp"
    done
done
mv "$temp" "$OUTPUT/results/peak_memory.csv"
