import csv
from collections import defaultdict
from pathlib import Path

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
import numpy as np


path = Path("report")
samples = defaultdict(list)
files = sorted((path/"raw").glob("r*_p*_t*.csv"))
assert len(files) == 42
for f in files:
    with f.open() as src:
        rows = list(csv.DictReader(src))
    assert len(rows) == len({(r["task"], r["m"], r["trial"]) for r in rows}) == 18
    for r in rows:
        name = r["task"]
        p, t, m, n = [int(r[k]) for k in ("p", "t", "m", "n")]
        key = name, m, n, p, t
        assert f.stem.endswith(f"_p{p}_t{t}")
        wall, cpu, mpi = [float(r[k]) for k in ("wall", "cpu", "mpi")]
        assert wall > 0 and cpu >= 0 and 0 <= mpi <= wall*p
        assert float(r["residual"]) < 1.01e-10 and float(r["error"]) < 1e-9
        samples[key].append([1000*wall/int(r["repeat"]), cpu, mpi, wall,
                             int(r["steps"]), float(r["residual"]), float(r["error"])])
stats = {}
for key, data in samples.items():
    assert len(data) == 9
    a = np.array(data)
    p, t = key[-2:]
    q1, med, q3 = np.percentile(a[:, 0], [25, 50, 75])
    cpu, mpi, elapsed = a[:, 1:4].sum(axis=0)
    assert a[:, 4].min() == a[:, 4].max()
    stats[key] = [med, q1, q3, 100*cpu/(elapsed*p*t), 100*mpi/(elapsed*p),
                  int(a[0, 4]), a[:, 5].max(), a[:, 6].max()]

with (path/"summary.csv").open("w", newline="") as out:
    table = csv.writer(out)
    table.writerow("task m n p t ms q25 q75 cpu_pct mpi_pct steps residual error speedup efficiency".split())
    for k in sorted(stats):
        name, m, n, p, t = k
        speed = stats[name, m, n, 1, 1][0]/stats[k][0]
        stats[k].extend([speed, speed/(p*t)])
        table.writerow([*k, *stats[k]])


def save(fig, axes, title, filename, top):
    fig.suptitle(title, fontsize=15, weight="bold", y=.99)
    fig.legend(*axes.flat[0].get_legend_handles_labels(), loc="upper center",
               ncol=4, frameon=False, bbox_to_anchor=(.5, .95 if top > .85 else .91))
    for ax in axes.flat:
        ax.spines[["right", "top"]].set_visible(False)
        ax.grid(axis="y", alpha=.2)
        if ax.get_yscale() == "linear":
            ax.set_ylim(bottom=0)
    fig.tight_layout(rect=(0, 0, 1, top))
    fig.savefig(path/filename, dpi=160)
    plt.close(fig)


sizes = [512, 2048, 4096]
colors = ["#24528e", "#c85420", "#00816d"]
workers = [1, 2, 4, 8, 12]
for task, title in [("ax", "Умножение матрицы на вектор"), ("cg", "Решение системы методом сопряжённых градиентов")]:
    fig, axes = plt.subplots(3, 3, figsize=(12.4, 9.2))
    for col, size in enumerate(sizes):
        m, n = (size, size) if task == "cg" else (size*2, size//2)
        axes[0, col].set_title(f"{m} × {n}")
        if col == 0:
            axes[0, col].set_yscale("log")
        for idx, (label, parts) in enumerate([
            ("Чистый MPI", [(c, 1) for c in workers]),
            ("Один процесс", [(1, c) for c in workers]),
            ("Два процесса", [(2, c//2) for c in workers[1:]])
        ]):
            x = [p*t for p, t in parts]
            values = np.array([stats[task, m, n, p, t] for p, t in parts])
            for row, metric in enumerate([0, 8, 9]):
                ax = axes[row, col]
                ax.plot(x, values[:, metric], color=colors[idx], marker="os^"[idx],
                        label=label, lw=2, markersize=5)
                ax.set_xticks(workers)
                if col == 0:
                    ax.set_ylabel(["Время, мс", "Ускорение", "Эффективность"][row])
                if row == 2:
                    ax.set_xlabel("Всего потоков (p × t)")
                if row == 0:
                    ax.fill_between(x, values[:, 1], values[:, 2], alpha=.10, color=colors[idx])
    save(fig, axes, title, task+".png", .90)

configs = [(1, 8), (2, 4), (4, 2), (8, 1), (1, 12), (2, 6), (4, 3), (12, 1)]
fig, axes = plt.subplots(1, 2, figsize=(13.5, 5))
for ax, index, title in zip(axes, [3, 4], ["Загрузка выделенных потоков, %", "Время в операциях MPI, %"]):
    x = np.arange(len(configs))
    for i, n in enumerate(sizes):
        ax.bar(x+(i-1)*.25, [stats["cg", n, n, p, t][index] for p, t in configs],
               .24, label=f"N = {n}", color=colors[i])
    ax.set_xticks(x, [f"{p}×{t}" for p, t in configs])
    ax.set_xlabel("Процессы × потоки")
    ax.set_title(title)
save(fig, axes, "Загрузка CPU и обмены при решении системы", "cpu.png", .83)
