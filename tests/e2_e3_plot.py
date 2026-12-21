# Draws the E2 and E3 charts from the CSV files written by e2_e3_traversal.sh.
# Usage: python tests/e2_e3_plot.py   (needs matplotlib)
import csv
import os

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt

DOC = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "doc")


def read_csv(name):
    with open(os.path.join(DOC, name), newline="") as f:
        return list(csv.DictReader(f))


def plot_e2():
    rows = read_csv("e2_results_mean.csv")
    by_files = sorted((r for r in rows if r["series"] == "files"), key=lambda r: int(r["files"]))
    by_depth = sorted((r for r in rows if r["series"] == "depth"), key=lambda r: int(r["depth"]))

    fig, (left, right) = plt.subplots(1, 2, figsize=(11, 4.2))

    x = [int(r["files"]) for r in by_files]
    y = [float(r["time_s"]) * 1000 for r in by_files]
    left.plot(x, y, marker="o")
    for xi, yi in zip(x, y):
        left.annotate(f"{yi:.1f}", (xi, yi), textcoords="offset points", xytext=(0, 7), ha="center", fontsize=8)
    left.set_title("(a) Number of files (depth 5, 51 directories)")
    left.set_xlabel("Number of files")
    left.set_ylabel("Traversal time (ms, mean of 3 runs)")
    left.grid(True, alpha=0.3)

    x = [int(r["depth"]) for r in by_depth]
    y = [float(r["time_s"]) * 1000 for r in by_depth]
    right.plot(x, y, marker="o", color="tab:red")
    for r, xi, yi in zip(by_depth, x, y):
        label = f"{yi:.1f}"
        if int(r["errors"]) > 0:
            label += f"\n{r['errors']} errors"
        right.annotate(label, (xi, yi), textcoords="offset points", xytext=(0, 7), ha="center", fontsize=8)
    right.set_xscale("log")
    right.set_yscale("log")
    right.set_ylim(top=max(y) * 3)
    left.set_ylim(top=max(float(r["time_s"]) * 1000 for r in by_files) * 1.15)
    right.set_title("(b) Directory depth (25 000 files, 10 chains)")
    right.set_xlabel("Depth (levels, log scale)")
    right.set_ylabel("Traversal time (ms, log scale)")
    right.grid(True, which="both", alpha=0.3)

    fig.tight_layout()
    fig.savefig(os.path.join(DOC, "e2_traversal.png"), dpi=150)


def plot_e3():
    rows = read_csv("e3_results.csv")
    labels = [r["case"].replace(" (", "\n(").replace(" with ", "\nwith ") for r in rows]
    expected = [int(r["expected_bytes"]) / 1024 / 1024 for r in rows]
    on = [int(r["mydu_bytes"]) / 1024 / 1024 for r in rows]
    off = [int(r["mydu_n_bytes"]) / 1024 / 1024 for r in rows]

    fig, ax = plt.subplots(figsize=(10, 4.5))
    pos = range(len(rows))
    width = 0.27
    ax.bar([p - width for p in pos], expected, width, label="Expected (unique inodes)")
    ax.bar(list(pos), on, width, label="mydu (tracking on)")
    bars = ax.bar([p + width for p in pos], off, width, label="mydu -n (tracking off)")
    for b, r in zip(bars, rows):
        ax.annotate(f"+{float(r['deviation_pct']):.0f}%", (b.get_x() + b.get_width() / 2, b.get_height()),
                    textcoords="offset points", xytext=(0, 3), ha="center", fontsize=8)
    ax.set_xticks(list(pos))
    ax.set_xticklabels(labels, fontsize=8)
    ax.set_ylabel("Total logical size (MiB)")
    ax.set_title("E3: computed total size with hard-link tracking on and off (1000 files of 4 KiB)")
    ax.legend(fontsize=8)
    ax.grid(True, axis="y", alpha=0.3)
    fig.tight_layout()
    fig.savefig(os.path.join(DOC, "e3_hardlinks.png"), dpi=150)


if __name__ == "__main__":
    plot_e2()
    plot_e3()
    print("wrote doc/e2_traversal.png and doc/e3_hardlinks.png")
