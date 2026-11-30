"""Строит графики по results/benchmark.csv.

Запуск из любой папки: python benchmarks/plot_results.py
"""
import csv
from collections import defaultdict
from pathlib import Path

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt

ROOT = Path(__file__).resolve().parent.parent
RESULTS = ROOT / "results"

SURFACE = "#fcfcfb"
TEXT = "#0b0b0b"
MUTED = "#52514e"
GRID = "#e4e3df"

# Цвет закреплён за вариантом и одинаков на всех графиках.
VARIANTS = {
    "raw": "#2a78d6",
    "UnqPtr": "#eb6834",
    "ShrdPtr": "#1baf7a",
    "unique_ptr": "#eda100",
    "shared_ptr": "#e87ba4",
}
LABELS = {"raw": "обычный указатель"}

TIME_CHARTS = {
    "create": ("Создание и удаление одного объекта", "time_create.png"),
    "copy": ("Копирование указателя", "time_copy.png"),
    "hold": ("N объектов живут одновременно: создание, чтение, удаление", "time_hold.png"),
}


def load_rows() -> list[dict[str, str]]:
    with open(RESULTS / "benchmark.csv", encoding="utf-8", newline="") as file:
        return list(csv.DictReader(file))


def style(axes: plt.Axes) -> None:
    axes.set_facecolor(SURFACE)
    axes.figure.set_facecolor(SURFACE)
    axes.grid(True, color=GRID, linewidth=0.7)
    axes.set_axisbelow(True)
    axes.tick_params(colors=MUTED, length=0)
    for side in ("top", "right", "left"):
        axes.spines[side].set_visible(False)
    axes.spines["bottom"].set_color(GRID)


def plot_time(rows: list[dict[str, str]], scenario: str, title: str, file_name: str) -> None:
    series = defaultdict(list)
    for row in rows:
        if row["scenario"] == scenario:
            series[row["variant"]].append((int(row["n"]), float(row["ns_per_op"])))

    figure, axes = plt.subplots(figsize=(9, 5), layout="constrained")
    style(axes)
    for variant, color in VARIANTS.items():
        if variant not in series:
            continue
        points = sorted(series[variant])
        axes.plot(
            [n for n, _ in points],
            [ns for _, ns in points],
            color=color,
            linewidth=1.8,
            marker="o",
            markersize=6.5,
            markeredgecolor=SURFACE,
            markeredgewidth=1.5,
            label=LABELS.get(variant, variant),
        )

    axes.set_xscale("log")
    # У копирования значения различаются на порядки, поэтому шкала логарифмическая.
    if scenario == "copy":
        axes.set_yscale("log")
    else:
        axes.set_ylim(bottom=0)
    axes.set_title(title, color=TEXT, loc="left", fontsize=13, pad=12)
    axes.set_xlabel("Количество объектов N", color=MUTED)
    axes.set_ylabel("Время на операцию, нс", color=MUTED)
    legend = axes.legend(frameon=False, loc="upper left", bbox_to_anchor=(1.0, 1.0))
    for text in legend.get_texts():
        text.set_color(TEXT)
    figure.savefig(RESULTS / file_name, dpi=150)
    plt.close(figure)


def plot_memory(rows: list[dict[str, str]]) -> None:
    hold = [row for row in rows if row["scenario"] == "hold"]
    largest = max(int(row["n"]) for row in hold)
    values = {row["variant"]: float(row["bytes_per_object"]) for row in hold if int(row["n"]) == largest}
    variants = [variant for variant in VARIANTS if variant in values]

    figure, axes = plt.subplots(figsize=(9, 3.8), layout="constrained")
    style(axes)
    axes.grid(False, axis="y")
    positions = range(len(variants))
    bars = axes.barh(
        positions,
        [values[variant] for variant in variants],
        height=0.55,
        color=[VARIANTS[variant] for variant in variants],
    )
    axes.bar_label(bars, fmt="%.0f байт", padding=6, color=TEXT)
    axes.set_yticks(list(positions), [LABELS.get(variant, variant) for variant in variants], color=TEXT)
    axes.invert_yaxis()
    axes.margins(x=0.15)
    axes.set_title(f"Память на один объект int при N = {largest:,}".replace(",", " "), color=TEXT, loc="left", fontsize=13, pad=12)
    axes.set_xlabel("Запрошено байт на объект", color=MUTED)
    figure.savefig(RESULTS / "memory_hold.png", dpi=150)
    plt.close(figure)


def main() -> None:
    rows = load_rows()
    for scenario, (title, file_name) in TIME_CHARTS.items():
        plot_time(rows, scenario, title, file_name)
    plot_memory(rows)
    print(f"Графики сохранены в {RESULTS}")


if __name__ == "__main__":
    main()
