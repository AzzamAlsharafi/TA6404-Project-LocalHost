#!/usr/bin/env python3
"""Render figures from CSV files produced by the C++17 experiment pipeline.

This script intentionally performs no dataset generation, benchmarking,
aggregation, statistical fitting, or complexity analysis. It only visualises
results already computed and exported by phase2_experiment.
"""
from __future__ import annotations
import argparse
import csv
from collections import defaultdict
from pathlib import Path


def read_csv(path: Path):
    with path.open(encoding="utf-8", newline="") as handle:
        return list(csv.DictReader(handle))


def dataset_sort_key(name: str):
    prefix, _, suffix = name.partition("_")
    return (prefix, int(suffix) if suffix.isdigit() else 0)


def make_figures(root: Path):
    try:
        import matplotlib.pyplot as plt
    except ImportError as exc:
        raise SystemExit("matplotlib is required only for plotting; install it with: python3 -m pip install matplotlib") from exc

    results = root / "results"
    figures = results / "figures"
    figures.mkdir(parents=True, exist_ok=True)
    rows = read_csv(results / "cpp_benchmarks.csv")
    if not rows:
        raise SystemExit("No C++ benchmark rows found. Run ./run_all.sh first.")

    grouped = defaultdict(dict)
    for row in rows:
        grouped[row["dataset"]][row["structure"]] = row
    selected = [(key, pair) for key, pair in sorted(grouped.items(), key=lambda kv: dataset_sort_key(kv[0]))
                if set(pair) == {"trie", "radix"}]
    if not selected:
        raise SystemExit("No paired Standard Trie/Radix Tree results found.")

    labels = [key for key, _ in selected]
    x = list(range(len(labels)))
    width = 0.38

    # Figure 1: explicit nodes.
    fig, ax = plt.subplots(figsize=(12, 5))
    ax.bar([i-width/2 for i in x], [int(p["trie"]["node_count"]) for _, p in selected], width, label="Standard Trie")
    ax.bar([i+width/2 for i in x], [int(p["radix"]["node_count"]) for _, p in selected], width, label="Radix Tree")
    ax.set_yscale("log"); ax.set_ylabel("Explicit non-root nodes (log scale)")
    ax.set_xticks(x); ax.set_xticklabels(labels, rotation=55, ha="right", fontsize=8)
    ax.set_title("Explicit node count by dataset"); ax.legend(); ax.grid(axis="y", alpha=.25)
    fig.tight_layout(); fig.savefig(figures / "fig1_node_count.png", dpi=180); plt.close(fig)

    # Figure 2: structural memory estimate.
    fig, ax = plt.subplots(figsize=(12, 5))
    ax.bar([i-width/2 for i in x], [int(p["trie"]["estimated_bytes"])/1024 for _, p in selected], width, label="Standard Trie")
    ax.bar([i+width/2 for i in x], [int(p["radix"]["estimated_bytes"])/1024 for _, p in selected], width, label="Radix Tree")
    ax.set_yscale("log"); ax.set_ylabel("Estimated structural memory (KiB, log scale)")
    ax.set_xticks(x); ax.set_xticklabels(labels, rotation=55, ha="right", fontsize=8)
    ax.set_title("Estimated index memory by dataset"); ax.legend(); ax.grid(axis="y", alpha=.25)
    fig.tight_layout(); fig.savefig(figures / "fig2_estimated_memory.png", dpi=180); plt.close(fig)

    # Figures 3 and 4: build-time scaling.
    for dist, title, filename in [
        ("random-average", "Build-time scaling: random-average keys", "fig3_build_scaling_average.png"),
        ("shared-stem-high-compression", "Build-time scaling: shared-stem keys", "fig4_build_scaling_shared_stem.png"),
    ]:
        fig, ax = plt.subplots(figsize=(7, 5))
        for structure, label in [("trie", "Standard Trie"), ("radix", "Radix Tree")]:
            points = []
            for _, pair in selected:
                row = pair[structure]
                if row["distribution"] == dist:
                    points.append((int(row["n"]), float(row["build_median_ms"])))
            points.sort()
            ax.plot([p[0] for p in points], [p[1] for p in points], marker="o", label=label)
        ax.set_xscale("log"); ax.set_yscale("log")
        ax.set_xlabel("Number of keys n"); ax.set_ylabel("Median build time (ms)")
        ax.set_title(title); ax.legend(); ax.grid(True, which="both", alpha=.25)
        fig.tight_layout(); fig.savefig(figures / filename, dpi=180); plt.close(fig)

    # Figure 5: explicit-node ratio.
    fig, ax = plt.subplots(figsize=(7, 5))
    for dist, label in [("random-average", "Random average"), ("shared-stem-high-compression", "Shared stem")]:
        points = []
        for _, pair in selected:
            sample = pair["trie"]
            if sample["distribution"] == dist:
                tn = int(pair["trie"]["node_count"])
                rn = int(pair["radix"]["node_count"])
                points.append((int(sample["n"]), rn / tn if tn else 0.0))
        points.sort()
        ax.plot([p[0] for p in points], [p[1] for p in points], marker="o", label=label)
    ax.set_xscale("log"); ax.set_xlabel("Number of keys n")
    ax.set_ylabel("Radix / Standard explicit-node ratio")
    ax.set_title("Node compression ratio by input distribution")
    ax.legend(); ax.grid(True, which="both", alpha=.25)
    fig.tight_layout(); fig.savefig(figures / "fig5_node_ratio.png", dpi=180); plt.close(fig)

    # Figure 6: average sibling inspections per successful query (normalised by batch size).
    manifest_counts = {}
    manifest_path = results / "dataset_manifest.csv"
    if manifest_path.exists():
        for mrow in read_csv(manifest_path):
            manifest_counts[mrow["dataset"]] = max(1, int(mrow["query_count"]) // 6)
    fig, axes = plt.subplots(1, 2, figsize=(10, 4), sharey=True)
    for ax, dist, title in zip(axes, ["random-average", "shared-stem-high-compression"], ["Random", "Shared stem"]):
        for structure, label in [("trie", "Standard Trie"), ("radix", "Radix Tree")]:
            points = sorted(
                (int(row["n"]),
                 int(row["hit_sibling_inspections"]) / manifest_counts.get(row["dataset"], min(int(row["n"]), 250)))
                for row in rows if row["distribution"] == dist and row["structure"] == structure
            )
            ax.plot([p[0] for p in points], [p[1] for p in points], marker="o", label=label)
        ax.set_xscale("log"); ax.set_xlabel("Number of keys"); ax.set_title(title); ax.grid(alpha=.25)
    axes[0].set_ylabel("Avg. sibling inspections per successful query")
    axes[0].legend(fontsize=9)
    fig.tight_layout(); fig.savefig(figures / "fig6_query_operations.png", dpi=180); plt.close(fig)

    # Figure 7: query-length sweep (symbol comparisons and sibling scans).
    fig, ax = plt.subplots(figsize=(7, 5))
    styles = {
        "trie": ("o-", 6.5, "Standard Trie"),
        "radix": ("s--", 4.5, "Radix Tree"),
    }
    for structure, (fmt, msize, label) in styles.items():
        comp_pts, scan_pts = [], []
        for _, pair in selected:
            row = pair[structure]
            if row["distribution"] == "query-length-sweep":
                m = int(row["dataset"].split("_")[1])
                comp_pts.append((m, int(row["exact_hit_char_comparisons"])))
                scan_pts.append((m, int(row["hit_sibling_inspections"])))
        comp_pts.sort(); scan_pts.sort()
        ax.plot([p[0] for p in comp_pts], [p[1] for p in comp_pts], fmt, markersize=msize,
                label=f"{label}: symbol comparisons")
        ax.plot([p[0] for p in scan_pts], [p[1] for p in scan_pts], ":" if structure == "trie" else "-.",
                marker="^" if structure == "trie" else "D", markersize=4.5,
                label=f"{label}: sibling scans")
    ax.set_xscale("log"); ax.set_yscale("log"); ax.set_xlabel("Query length m")
    ax.set_ylabel("Operations (log scale)")
    ax.set_title("Query-length sweep: symbol comparisons vs. sibling scans")
    ax.legend(); ax.grid(True, which="both", alpha=.25)
    fig.tight_layout(); fig.savefig(figures / "fig7_query_length_scaling.png", dpi=180); plt.close(fig)

    rendered = 7
    rank_path = results / "sibling_rank_scaling.csv"
    if rank_path.exists():
        rank = read_csv(rank_path)
        fig, axes = plt.subplots(1, 2, figsize=(10, 4))
        r = [v for v in rank if v["structure"] == "trie" and v["depth"] == "1"]
        for col, label in [("best_inspections", "Best"), ("uniform_mean_inspections", "Uniform mean"), ("worst_inspections", "Worst")]:
            axes[0].plot([int(v["degree"]) for v in r], [float(v[col]) for v in r], marker="o", label=label)
        axes[0].set(xlabel="Sibling count d", ylabel="Sibling inspections", title="Rank sweep (both structures coincide)")
        axes[0].legend()
        for depth in [4, 8, 16, 32]:
            r = [v for v in rank if v["structure"] == "radix" and int(v["depth"]) == depth]
            axes[1].plot([int(v["degree"]) for v in r], [int(v["worst_inspections"]) for v in r], marker="o", label=f"m={depth}")
        axes[1].set(xlabel="Sibling count d", ylabel="Worst-path inspections", title="Depth × degree (both structures coincide)")
        axes[1].legend()
        for ax in axes: ax.grid(alpha=.25)
        fig.tight_layout(); fig.savefig(figures / "fig8_sibling_rank.png", dpi=180); plt.close(fig)
        rendered += 1

    # Optional real-world QAC workload figures. All values are read from C++ CSV output.
    qac_path = results / "real_qac_summary.csv"
    if qac_path.exists():
        qac_rows = read_csv(qac_path)
        qac_rows = [r for r in qac_rows if r.get("structure") in ("trie", "radix")]
        if len(qac_rows) >= 2:
            qac = {r["structure"]: r for r in qac_rows}
            names = ["Standard Trie", "Radix Tree"]
            structures = ["trie", "radix"]
            xq = list(range(2)); wq = 0.36

            fig, ax = plt.subplots(figsize=(7, 5))
            ax.bar([i-wq/2 for i in xq], [float(qac[k]["build_median_ms"]) for k in structures], wq)
            ax.set_xticks(xq); ax.set_xticklabels(names)
            ax.set_ylabel("Median build time (ms)"); ax.set_title("Real QAC corpus: index build time")
            ax.grid(axis="y", alpha=.25); fig.tight_layout()
            fig.savefig(figures / "fig9_real_qac_build_time.png", dpi=180); plt.close(fig)

            fig, ax = plt.subplots(figsize=(7, 5))
            ax.bar(xq, [float(qac[k]["top10_avg_us"]) for k in structures])
            ax.set_xticks(xq); ax.set_xticklabels(names)
            ax.set_ylabel("Average Top-10 time per unique prefix (µs)")
            ax.set_title("Real QAC corpus: Top-10 lookup latency")
            ax.grid(axis="y", alpha=.25); fig.tight_layout()
            fig.savefig(figures / "fig10_real_qac_top10_latency.png", dpi=180); plt.close(fig)

            fig, ax = plt.subplots(figsize=(7, 5))
            metric_names = ["Hit@1", "Hit@5", "Hit@10", "MRR"]
            metric_keys = ["hit_at_1", "hit_at_5", "hit_at_10", "mrr_all"]
            vals = [float(qac["trie"][k]) for k in metric_keys]
            ax.bar(metric_names, vals)
            ax.set_ylim(0, 1); ax.set_ylabel("Score")
            ax.set_title("Real QAC corpus: popularity baseline quality")
            ax.grid(axis="y", alpha=.25); fig.tight_layout()
            fig.savefig(figures / "fig11_real_qac_quality.png", dpi=180); plt.close(fig)

            fig, ax = plt.subplots(figsize=(7, 5))
            ax.bar(xq, [int(qac[k]["estimated_bytes"])/1024 for k in structures])
            ax.set_xticks(xq); ax.set_xticklabels(names)
            ax.set_ylabel("Estimated structural memory (KiB)")
            ax.set_title("Real QAC corpus: index memory estimate")
            ax.grid(axis="y", alpha=.25); fig.tight_layout()
            fig.savefig(figures / "fig12_real_qac_memory.png", dpi=180); plt.close(fig)
            rendered += 4

    # Optional SCOWL vocabulary workload figures.
    word_path = results / "real_wordlist_summary.csv"
    if word_path.exists():
        word_rows = read_csv(word_path)
        word_rows = [r for r in word_rows if r.get("structure") in ("trie", "radix")]
        if len(word_rows) >= 2:
            word = {r["structure"]: r for r in word_rows}
            structures = ["trie", "radix"]
            names = ["Standard Trie", "Radix Tree"]
            xw = list(range(2))
            dataset_label = word_rows[0]["dataset"]
            for metric, filename, title, ylabel, scale in [
                ("build_median_ms", "fig13_vocabulary_build_time.png", "Real vocabulary: build time", "Median build time (ms)", 1.0),
                ("prefix_lookup_avg_us", "fig14_vocabulary_prefix_latency.png", "Real vocabulary: prefix lookup", "Average prefix lookup (µs)", 1.0),
                ("estimated_bytes", "fig15_vocabulary_memory.png", "Real vocabulary: memory estimate", "Estimated structural memory (KiB)", 1024.0),
            ]:
                fig, ax = plt.subplots(figsize=(7, 5))
                ax.bar(xw, [float(word[k][metric])/scale for k in structures])
                ax.set_xticks(xw); ax.set_xticklabels(names)
                ax.set_ylabel(ylabel); ax.set_title(title + " (" + dataset_label + ")")
                ax.grid(axis="y", alpha=.25); fig.tight_layout()
                fig.savefig(figures / filename, dpi=180); plt.close(fig)
            rendered += 3

    print(f"Rendered {rendered} figures from C++ result CSV files into {figures}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=Path, default=Path(__file__).resolve().parents[1])
    args = parser.parse_args()
    make_figures(args.root.resolve())


if __name__ == "__main__":
    main()
