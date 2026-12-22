# Datasets

Synthetic benchmarks use the fixed bundled inputs. The paired input and query files, sizes and generator parameters are in `results/raw_data/` and `results/dataset_manifest.csv`.

| Family | Workload |
|---|---|
| D0 | Random words |
| D2 | Shared stem |
| D3 | Early branching |
| D4 | Nested terminal prefixes |
| M | Single unbranched key |

*(Family identifiers `D0, D2, D3, D4, M` follow the fixed SHA-256 manifest; there is no `D1` family in the final 24-dataset benchmark matrix.)*

The C++ synthetic loader directly checks 49 files (manifest and 48 TSVs) against embedded SHA-256 fingerprints. The full experiment scripts also verify the vocabulary and synthetic inputs using `datasets/verify_inputs.py` (50 files). Explicit regeneration with `--seed` is optional and is not guaranteed byte-identical across standard libraries.

The bundled English vocabulary at `real/hunspell/en_US.dic` contains Hunspell headwords and flags. The associated copyright and permission notices are in `real/hunspell/COPYRIGHT.txt`.
