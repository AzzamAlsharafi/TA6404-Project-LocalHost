# Trie-Based Query Auto-Completion

Group Local Host · Phase 2

C++17 implementation and experimental comparison of Standard Trie and Radix Tree with ordered sibling navigation.

## Run the terminal application

Requires a C++17 compiler. The interactive application works offline; Python is not required.

- Windows: double-click `START_WINDOWS.bat` or run it in Command Prompt. A compiler such as MinGW-w64 or MSVC must be available.
- Linux/macOS: open a terminal in this directory and run `bash START_LINUX_MAC.sh` (GNU Make or CMake 3.20+ required).

| Menu | Operation |
|---|---|
| 1 | Standard Trie: insert, delete, query and inspect |
| 2 | Radix Tree: insert, delete, query and inspect |
| 3 | Compare both structures side by side |
| 4 | Validate best, average and worst lookup complexity |
| 5 | Select dataset, size, index and benchmark rounds |
| 6 | Benchmark the bundled English vocabulary |
| 7 | Run all 24 synthetic datasets |
| 0 | Exit |

The operation menu displays match counts and up to 10 ranked suggestions, tree structure, node counts, estimated memory and operation counters. Benchmark menus display measured durations and save CSV files under `output/` in numbered directories.

## Tests and full experiment

Linux/macOS:

```sh
bash run_tests.sh
python3 -m pip install -r requirements.txt
bash run_all.sh 5
```

Windows PowerShell (CMake 3.20+ and Python required for the full experiment):

```powershell
python -m pip install -r requirements.txt
.\run_all.ps1 -Repeats 5
```

The full experiment validates six test groups, runs paired synthetic benchmarks and sibling-rank sweeps, evaluates the bundled vocabulary, and produces plots. Independent peak RSS measurement requires Linux. Set `USE_CMAKE=1` on Linux/macOS to select CMake explicitly; the scripts support single- and multi-configuration Release builds.

## Project contents

- `app/`: interactive terminal application
- `include/`, `src/`: index implementations and benchmark logic
- `tests/`, `benchmarks/`, `examples/`: tests, complexity experiments and individual operations
- `datasets/`: vocabulary and workload descriptions
- `results/`: measurements, raw inputs, queries and figures
- `visualization/`: graph generation
- `docs/`: implementation notes and source information
- `report/`: technical report

Both the terminal benchmarks and full experiment use the bundled TSV dictionaries and queries. The C++ loader verifies the dataset manifest and all 48 TSV files against embedded SHA-256 fingerprints before parsing them. Direct binary invocation performs the same check; use `phase2_experiment --mode verify-input --input results` to validate without benchmarking. Full scripts additionally verify all 50 listed inputs (including the English vocabulary). The `--seed N` option of `phase2_experiment` explicitly generates alternative inputs; standard-library distributions and shuffling may differ across toolchains.

The report measurements use Linux x86-64, GCC 16.2.1 and C++17. For identical inputs, node counts and query symbol-attempt/sibling counters are deterministic. Estimated bytes depend on node layout and string SSO/heap capacity; durations and process RSS depend on the host. Windows can run the same inputs but need not reproduce those memory or timing values. The bounded deletion benchmark removes the first max(1, min(floor(n/10), 1000)) keys per sample. The interactive key input is limited to 128 symbols; automated tests exercise 1000-symbol keys, but no unbounded recursion-depth guarantee is made.
