#!/usr/bin/env python3
"""Generate, validate, and embed the EchoMatrix factory preset catalog.

The script is intentionally dependency-free. It is the authoring source for the
100 factory presets and writes:

  presets/<Category>/*.echomatrix.xml
  EchoMatrix/EchoMatrixFactoryPresets.h

Run from the repository root:

    python scripts/generate-presets.py

Useful modes:

    python scripts/generate-presets.py --check
    python scripts/generate-presets.py --embed-only
"""

from __future__ import annotations

import argparse
import csv
import math
import re
import sys
import xml.etree.ElementTree as ET
from dataclasses import dataclass, field
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
PRESET_ROOT = ROOT / "presets"
HEADER_PATH = ROOT / "EchoMatrix" / "EchoMatrixFactoryPresets.h"
PARAMETERS_CSV = ROOT / "docs" / "parameters.csv"

CATEGORIES = ("Delay", "Chorus", "Rhythmic", "SpecialFX", "All Eight")
EXPECTED_PER_CATEGORY = 25
EXPECTED_TOTAL = EXPECTED_PER_CATEGORY * len(CATEGORIES)
DELAY_UNITS = 6
MATRIX_SIZE = 8
EPS = 0.0005

# Keep in sync with EchoMatrixSync.h. Index 8 is 1/4.
DIVISION_BEATS = (
    0.125, 1.0 / 6.0, 0.25, 1.0 / 3.0, 0.375, 0.5, 2.0 / 3.0,
    0.75, 1.0, 4.0 / 3.0, 1.5, 2.0, 3.0, 4.0,
)
DIVISION_NAMES = (
    "1/32", "1/16T", "1/16", "1/8T", "1/16D", "1/8", "1/4T",
    "1/8D", "1/4", "1/2T", "1/4D", "1/2", "1/2D", "1 bar (4/4)",
)


def output_gain_id() -> str:
    return "/EchoMatrix/Delays/Output_Gain"


def delay_id(unit: int, group: str, prefix: str) -> str:
    return f"/EchoMatrix/Delays/{group}/{prefix}_U{unit}"


def matrix_id(source: int, destination: int) -> str:
    return (
        f"/EchoMatrix/MatrixMixer/Unit_{source}_Out/"
        f"U{source}_to_U{destination}"
    )


def nominal_ms(division: int) -> float:
    return 500.0 * DIVISION_BEATS[division]


@dataclass
class Delay:
    time_ms: float = 0.0
    mod_freq: float = 0.05
    mod_depth: float = 0.0
    mod_wave: float = 0.5
    sync_division: int | None = None


@dataclass
class Preset:
    name: str
    category: str
    output: float = 0.9
    delays: list[Delay] = field(default_factory=lambda: [Delay() for _ in range(DELAY_UNITS)])
    matrix: list[list[float]] = field(
        default_factory=lambda: [[0.0] * MATRIX_SIZE for _ in range(MATRIX_SIZE)]
    )

    def delay(
        self,
        unit: int,
        time_ms: float,
        mod_freq: float = 0.05,
        mod_depth: float = 0.0,
        mod_wave: float = 0.5,
        sync: int | None = None,
    ) -> None:
        self.delays[unit] = Delay(time_ms, mod_freq, mod_depth, mod_wave, sync)

    def edge(self, source: int, destination: int, gain: float) -> None:
        if gain <= 0.0:
            return
        self.matrix[source][destination] = max(0.0, min(1.0, gain))

    def dry(self, left: float, right: float) -> None:
        self.edge(6, 6, left)
        self.edge(7, 7, right)

    def inp(self, unit: int, side: str, gain: float) -> None:
        self.edge(6 if side == "L" else 7, unit, gain)

    def out(self, unit: int, side: str, gain: float) -> None:
        self.edge(unit, 6 if side == "L" else 7, gain)

    def params(self) -> dict[str, float]:
        values: dict[str, float] = {output_gain_id(): self.output}

        for unit, delay in enumerate(self.delays):
            active = delay.time_ms > 0.0 or delay.sync_division is not None
            if not active:
                continue
            values[delay_id(unit, "Delay_Time", "DT")] = delay.time_ms
            values[delay_id(unit, "ModFreq", "MF")] = delay.mod_freq
            values[delay_id(unit, "ModDepth", "MD")] = delay.mod_depth
            values[delay_id(unit, "ModWave", "MW")] = delay.mod_wave

        for source in range(MATRIX_SIZE):
            for destination in range(MATRIX_SIZE):
                gain = self.matrix[source][destination]
                if gain > 0.0:
                    values[matrix_id(source, destination)] = gain

        return values

    def sync_states(self) -> list[int | None]:
        return [delay.sync_division for delay in self.delays]


# ---------------------------------------------------------------------------
# Builder helpers
# ---------------------------------------------------------------------------


def make_pair(
    name: str,
    left_ms: float,
    right_ms: float,
    left_feedback: float = 0.30,
    right_feedback: float = 0.30,
    dry: float = 0.45,
    wet_left: float = 0.55,
    wet_right: float = 0.55,
    output: float = 0.95,
    left_mod: tuple[float, float, float] = (0.05, 0.0, 0.5),
    right_mod: tuple[float, float, float] = (0.05, 0.0, 0.5),
    input_left: float | None = None,
    input_right: float | None = None,
) -> Preset:
    preset = Preset(name, "Delay")
    preset.delay(0, left_ms, *left_mod)
    preset.delay(1, right_ms, *right_mod)
    preset.output = output
    preset.inp(0, "L", min(0.75, 1.0 - left_feedback) if input_left is None else input_left)
    preset.inp(1, "R", min(0.75, 1.0 - right_feedback) if input_right is None else input_right)
    preset.out(0, "L", wet_left)
    preset.out(1, "R", wet_right)
    preset.edge(0, 0, left_feedback)
    preset.edge(1, 1, right_feedback)
    preset.dry(dry, dry)
    return preset


def make_pingpong(
    name: str,
    left_ms: float,
    right_ms: float,
    cross: float = 0.30,
    self_feedback: float = 0.08,
    dry: float = 0.45,
    wet: float = 0.55,
    output: float = 0.95,
    left_mod: tuple[float, float, float] = (0.05, 0.0, 0.5),
    right_mod: tuple[float, float, float] = (0.05, 0.0, 0.5),
) -> Preset:
    preset = Preset(name, "Delay")
    preset.delay(0, left_ms, *left_mod)
    preset.delay(1, right_ms, *right_mod)
    preset.output = output
    input_gain = max(0.0, 1.0 - cross - self_feedback)
    preset.inp(0, "L", input_gain)
    preset.inp(1, "R", input_gain)
    preset.out(0, "L", wet)
    preset.out(1, "R", wet)
    preset.edge(0, 1, cross)
    preset.edge(1, 0, cross)
    preset.edge(0, 0, self_feedback)
    preset.edge(1, 1, self_feedback)
    preset.dry(dry, dry)
    return preset


def make_multi(
    name: str,
    category: str,
    delay_specs: list[tuple[int, float, float, float, float]],
    input_specs: list[tuple[int, str, float]],
    output_specs: list[tuple[int, str, float]],
    feedback_specs: list[tuple[int, int, float]],
    dry_left: float,
    dry_right: float,
    output: float,
    sync_specs: dict[int, int] | None = None,
) -> Preset:
    preset = Preset(name, category)
    for unit, time_ms, freq, depth, wave in delay_specs:
        sync = None if sync_specs is None else sync_specs.get(unit)
        preset.delay(unit, time_ms, freq, depth, wave, sync)
    for unit, side, gain in input_specs:
        preset.inp(unit, side, gain)
    for unit, side, gain in output_specs:
        preset.out(unit, side, gain)
    for source, destination, gain in feedback_specs:
        preset.edge(source, destination, gain)
    preset.dry(dry_left, dry_right)
    preset.output = output
    return preset


def make_chorus(
    name: str,
    taps: list[tuple[int, str, float, float, float, float, float, float]],
    dry: float = 0.45,
    output: float = 0.95,
    feedback: float = 0.08,
) -> Preset:
    """taps: (unit, side, time_ms, freq, depth, wave, input_gain, output_gain)."""
    preset = Preset(name, "Chorus")
    for unit, _side, time_ms, freq, depth, wave, _input_gain, _output_gain in taps:
        preset.delay(unit, time_ms, freq, depth, wave)
    for unit, side, _time, _freq, _depth, _wave, input_gain, _output_gain in taps:
        preset.inp(unit, side, input_gain)
    for unit, side, _time, _freq, _depth, _wave, _input_gain, output_gain in taps:
        preset.out(unit, side, output_gain)
    for unit, _side, _time, _freq, _depth, _wave, _input_gain, _output_gain in taps:
        preset.edge(unit, unit, feedback)
    preset.dry(dry, dry)
    preset.output = output
    return preset


def make_sync_pair(
    name: str,
    left_division: int,
    right_division: int,
    cross: float = 0.28,
    self_feedback: float = 0.08,
    dry: float = 0.45,
    wet: float = 0.55,
    output: float = 0.92,
    left_mod: tuple[float, float, float] = (0.05, 0.0, 0.5),
    right_mod: tuple[float, float, float] = (0.05, 0.0, 0.5),
) -> Preset:
    preset = Preset(name, "Rhythmic")
    preset.delay(0, nominal_ms(left_division), *left_mod, sync=left_division)
    preset.delay(1, nominal_ms(right_division), *right_mod, sync=right_division)
    preset.output = output
    input_gain = max(0.0, 1.0 - cross - self_feedback)
    preset.inp(0, "L", input_gain)
    preset.inp(1, "R", input_gain)
    preset.out(0, "L", wet)
    preset.out(1, "R", wet)
    preset.edge(0, 1, cross)
    preset.edge(1, 0, cross)
    preset.edge(0, 0, self_feedback)
    preset.edge(1, 1, self_feedback)
    preset.dry(dry, dry)
    return preset


def make_sync_multi(
    name: str,
    specs: list[tuple[int, str, int, float, float, float]],
    dry: float,
    output: float,
    feedback: float = 0.20,
    input_gain: float = 0.55,
    output_gain: float = 0.30,
) -> Preset:
    """specs: (unit, side, division, freq, depth, wave)."""
    preset = Preset(name, "Rhythmic")
    for unit, _side, division, freq, depth, wave in specs:
        preset.delay(unit, nominal_ms(division), freq, depth, wave, sync=division)

    for unit, side, _division, _freq, _depth, _wave in specs:
        preset.inp(unit, side, input_gain)
        preset.out(unit, side, output_gain)
        preset.edge(unit, unit, feedback)

    preset.dry(dry, dry)
    preset.output = output
    return preset


# ---------------------------------------------------------------------------
# Catalog
# ---------------------------------------------------------------------------


def build_delays() -> list[Preset]:
    presets: list[Preset] = []

    # Two-tap stereo delays.
    spec = [
        ("Simple Stereo Delay", 250, 300, 0.35, 0.30, 0.95),
        ("Slapback Stereo", 85, 115, 0.05, 0.08, 1.00),
        ("Short Room Echo", 140, 190, 0.25, 0.20, 0.95),
        ("Quarter Echo Wide", 500, 515, 0.35, 0.32, 0.92),
        ("Dotted Stereo", 375, 500, 0.30, 0.28, 0.95),
        ("Half Note Echo Wide", 1000, 1030, 0.40, 0.35, 0.90),
        ("Long Trails Wide", 900, 1100, 0.50, 0.45, 0.88),
        ("Stereo Doubler", 35, 47, 0.05, 0.05, 1.00),
        ("Soft Trails", 600, 750, 0.30, 0.28, 0.92),
        ("Offset Eighths", 250, 375, 0.32, 0.30, 0.95),
        ("Wide Repeat", 480, 620, 0.35, 0.33, 0.92),
        ("Short Stereo Echo", 60, 90, 0.10, 0.12, 0.98),
        ("Long Feedback Echo", 800, 1050, 0.55, 0.50, 0.85),
        ("Velvet Trails", 700, 950, 0.45, 0.42, 0.88),
        ("Parallel Echoes", 320, 460, 0.38, 0.34, 0.92),
    ]
    for name, dl, dr, fl, fr, out in spec:
        presets.append(make_pair(name, dl, dr, fl, fr, output=out))

    # Subtle modulation on two-tap echoes.
    presets.append(make_pair(
        "Tape-ish Drift", 350, 470, 0.30, 0.28, output=0.93,
        left_mod=(0.15, 0.020, 0.5), right_mod=(0.12, 0.018, 0.5)))
    presets.append(make_pair(
        "Slow Drift Echo", 520, 680, 0.35, 0.32, output=0.90,
        left_mod=(0.08, 0.015, 0.5), right_mod=(0.10, 0.012, 0.5)))
    presets.append(make_pair(
        "Wandering Echo", 420, 560, 0.32, 0.30, output=0.92,
        left_mod=(0.22, 0.010, 0.5), right_mod=(0.17, 0.014, 0.5)))

    # Ping-pong and cross-feedback.
    presets.append(make_pingpong("Ping Pong Delay", 250, 375))
    presets.append(make_pingpong("Echo Bounce", 220, 330, cross=0.35, self_feedback=0.05))
    presets.append(make_pingpong("Long Cross", 1200, 1500, cross=0.22, self_feedback=0.10, output=0.86))

    # Series/parallel networks.
    presets.append(make_multi(
        "Series Echo", "Delay",
        [(0, 200, 0.05, 0.0, 0.5), (1, 400, 0.05, 0.0, 0.5), (2, 600, 0.05, 0.0, 0.5)],
        [(0, "L", 0.65), (1, "R", 0.55)],
        [(2, "L", 0.35), (2, "R", 0.35)],
        [(0, 0, 0.25), (1, 1, 0.25), (2, 2, 0.20), (0, 1, 0.20), (1, 2, 0.20)],
        dry_left=0.45, dry_right=0.45, output=0.92))
    presets.append(make_multi(
        "Three Tap Stereo", "Delay",
        [(0, 160, 0.05, 0.0, 0.5), (1, 280, 0.05, 0.0, 0.5), (2, 420, 0.05, 0.0, 0.5)],
        [(0, "L", 0.55), (1, "R", 0.55), (2, "L", 0.25), (2, "R", 0.25)],
        [(0, "L", 0.30), (1, "R", 0.30), (2, "L", 0.20), (2, "R", 0.20)],
        [(0, 0, 0.25), (1, 1, 0.25), (2, 2, 0.20)],
        dry_left=0.40, dry_right=0.40, output=0.92))
    presets.append(make_multi(
        "Four Tap Stereo", "Delay",
        [(0, 125, 0.05, 0.0, 0.5), (1, 250, 0.05, 0.0, 0.5),
         (2, 375, 0.05, 0.0, 0.5), (3, 500, 0.05, 0.0, 0.5)],
        [(0, "L", 0.45), (1, "R", 0.45), (2, "L", 0.25), (3, "R", 0.25)],
        [(0, "L", 0.25), (1, "R", 0.25), (2, "L", 0.20), (3, "R", 0.20)],
        [(0, 0, 0.20), (1, 1, 0.20), (2, 2, 0.18), (3, 3, 0.18)],
        dry_left=0.40, dry_right=0.40, output=0.92))
    presets.append(make_multi(
        "Crossfeed Wash", "Delay",
        [(0, 300, 0.08, 0.010, 0.5), (1, 420, 0.07, 0.012, 0.5)],
        [(0, "L", 0.55), (1, "R", 0.55)],
        [(0, "L", 0.35), (1, "R", 0.35)],
        [(0, 1, 0.22), (1, 0, 0.22), (0, 0, 0.12), (1, 1, 0.12)],
        dry_left=0.40, dry_right=0.40, output=0.92))

    return presets


def build_choruses() -> list[Preset]:
    presets: list[Preset] = []

    def add(name: str, taps, dry=0.45, out=0.95, feedback=0.08):
        presets.append(make_chorus(name, taps, dry, out, feedback))

    add("Wide Ensemble", [
        (0, "L", 12.0, 0.31, 0.14, 0.5, 0.50, 0.30),
        (1, "R", 17.0, 0.43, 0.14, 0.5, 0.50, 0.35),
        (2, "L", 23.0, 0.27, 0.10, 0.5, 0.30, 0.18),
    ])
    add("Slow Dimension", [
        (0, "L", 18.0, 0.10, 0.12, 0.5, 0.50, 0.35),
        (1, "R", 23.0, 0.13, 0.12, 0.5, 0.50, 0.35),
    ])
    add("Fast Rotary", [
        (0, "L", 8.0, 2.40, 0.18, 0.5, 0.50, 0.35),
        (1, "R", 11.0, 2.90, 0.18, 0.5, 0.50, 0.35),
    ])
    add("Flanged Doubler", [
        (0, "L", 4.0, 0.20, 0.28, 0.5, 0.50, 0.35),
        (1, "R", 6.0, 0.25, 0.28, 0.5, 0.50, 0.35),
    ], dry=0.40, feedback=0.12)
    add("Triple Drift", [
        (0, "L", 10.0, 0.50, 0.15, 0.5, 0.45, 0.28),
        (1, "R", 14.0, 0.70, 0.15, 0.5, 0.45, 0.30),
        (2, "L", 21.0, 0.90, 0.12, 0.5, 0.25, 0.18),
    ])
    add("Quad Ensemble", [
        (0, "L", 9.0, 0.30, 0.12, 0.5, 0.40, 0.22),
        (1, "R", 12.0, 0.40, 0.12, 0.5, 0.40, 0.22),
        (2, "L", 16.0, 0.50, 0.10, 0.5, 0.30, 0.18),
        (3, "R", 22.0, 0.60, 0.10, 0.5, 0.30, 0.18),
    ], dry=0.45)
    add("Gentle Widen", [
        (0, "L", 15.0, 0.20, 0.08, 0.5, 0.50, 0.32),
        (1, "R", 19.0, 0.25, 0.08, 0.5, 0.50, 0.32),
    ])
    add("Deep Swirl", [
        (0, "L", 20.0, 0.12, 0.25, 0.5, 0.50, 0.35),
        (1, "R", 28.0, 0.16, 0.25, 0.5, 0.50, 0.35),
    ], dry=0.40)
    add("Stereo Vibrato", [
        (0, "L", 5.0, 4.50, 0.35, 0.5, 0.45, 0.30),
        (1, "R", 7.0, 5.30, 0.35, 0.5, 0.45, 0.30),
    ], dry=0.25, out=0.85)
    add("Slow Ensemble", [
        (0, "L", 14.0, 0.08, 0.10, 0.5, 0.45, 0.28),
        (1, "R", 18.0, 0.11, 0.10, 0.5, 0.45, 0.30),
        (2, "L", 26.0, 0.14, 0.08, 0.5, 0.25, 0.18),
    ])
    add("Fast Ensemble", [
        (0, "L", 7.0, 1.80, 0.14, 0.5, 0.45, 0.28),
        (1, "R", 9.0, 2.20, 0.14, 0.5, 0.45, 0.30),
        (2, "L", 12.0, 2.70, 0.12, 0.5, 0.25, 0.18),
    ])
    add("Wide Chorus", [
        (0, "L", 13.0, 0.30, 0.15, 0.5, 0.50, 0.35),
        (1, "R", 18.0, 0.40, 0.15, 0.5, 0.50, 0.35),
    ])
    add("Rotary Swirl", [
        (0, "L", 9.0, 1.20, 0.20, 0.5, 0.50, 0.35),
        (1, "R", 13.0, 1.70, 0.20, 0.5, 0.50, 0.35),
    ])
    add("Tape Chorus", [
        (0, "L", 11.0, 0.20, 0.13, 0.5, 0.45, 0.28),
        (1, "R", 16.0, 0.30, 0.13, 0.5, 0.45, 0.30),
        (2, "L", 23.0, 0.40, 0.10, 0.5, 0.25, 0.18),
    ])
    add("Stereo Flanger", [
        (0, "L", 3.0, 0.15, 0.30, 0.5, 0.50, 0.35),
        (1, "R", 5.0, 0.20, 0.30, 0.5, 0.50, 0.35),
    ], dry=0.35, feedback=0.15)
    add("Wide Halo", [
        (0, "L", 18.0, 0.15, 0.12, 0.5, 0.45, 0.28),
        (1, "R", 24.0, 0.20, 0.12, 0.5, 0.45, 0.30),
        (2, "L", 31.0, 0.25, 0.10, 0.5, 0.25, 0.18),
    ])
    add("Slow Sweep", [
        (0, "L", 25.0, 0.07, 0.20, 0.5, 0.50, 0.35),
        (1, "R", 32.0, 0.09, 0.20, 0.5, 0.50, 0.35),
    ], dry=0.40)
    add("Fast Sparkle", [
        (0, "L", 6.0, 3.00, 0.12, 0.5, 0.45, 0.28),
        (1, "R", 8.0, 3.50, 0.12, 0.5, 0.45, 0.30),
        (2, "L", 10.0, 4.00, 0.10, 0.5, 0.25, 0.18),
    ])
    add("Detune Drift", [
        (0, "L", 15.0, 0.25, 0.18, 0.5, 0.50, 0.35),
        (1, "R", 17.0, 0.27, 0.18, 0.5, 0.50, 0.35),
    ])
    add("Stereo Ensemble", [
        (0, "L", 12.0, 0.40, 0.10, 0.5, 0.40, 0.22),
        (1, "R", 15.0, 0.50, 0.10, 0.5, 0.40, 0.22),
        (2, "L", 19.0, 0.60, 0.08, 0.5, 0.30, 0.18),
        (3, "R", 24.0, 0.70, 0.08, 0.5, 0.30, 0.18),
    ], dry=0.45)
    add("Chorus Wide", [
        (0, "L", 20.0, 0.35, 0.16, 0.5, 0.50, 0.35),
        (1, "R", 26.0, 0.45, 0.16, 0.5, 0.50, 0.35),
    ])
    add("Rotary Gentle", [
        (0, "L", 10.0, 1.00, 0.12, 0.5, 0.50, 0.35),
        (1, "R", 15.0, 1.40, 0.12, 0.5, 0.50, 0.35),
    ])
    add("Thick Chorus", [
        (0, "L", 8.0, 0.60, 0.20, 0.5, 0.45, 0.28),
        (1, "R", 13.0, 0.80, 0.20, 0.5, 0.45, 0.30),
        (2, "L", 19.0, 1.00, 0.16, 0.5, 0.25, 0.18),
    ], dry=0.40)
    add("Subtle Widen", [
        (0, "L", 16.0, 0.18, 0.06, 0.5, 0.50, 0.32),
        (1, "R", 21.0, 0.22, 0.06, 0.5, 0.50, 0.32),
    ], dry=0.50)
    add("Chorus Into Delay", [
        (0, "L", 22.0, 0.40, 0.18, 0.5, 0.40, 0.22),
        (1, "R", 27.0, 0.50, 0.18, 0.5, 0.40, 0.22),
        (2, "L", 250.0, 0.05, 0.02, 0.5, 0.30, 0.22),
        (3, "R", 320.0, 0.05, 0.02, 0.5, 0.30, 0.22),
    ], dry=0.40, feedback=0.10)

    return presets


def build_rhythmics() -> list[Preset]:
    presets: list[Preset] = [
        make_sync_pair("1/8 Ping-Pong", 5, 7),
        make_sync_pair("Dotted Echo", 7, 10),
        make_sync_pair("Quarter Bounce", 8, 11),
        make_sync_pair("Half Note Wide", 11, 13),
        make_sync_pair("Triplet Ping-Pong", 3, 6),
        make_sync_pair("Offbeat Eighths", 5, 7, cross=0.32),
        make_sync_pair("Staccato 16th", 2, 4, cross=0.34, self_feedback=0.04),
        make_sync_pair("16th Ping-Pong", 2, 4, cross=0.30),
        make_sync_pair("1/32 Flutter", 0, 2, cross=0.25, output=0.86),
        make_sync_pair("Polyrhythm 3:5", 3, 5, cross=0.26),
        make_sync_pair("Polyrhythm 2:3", 5, 6, cross=0.26),
        make_sync_pair("1 Bar Trail", 13, 11, cross=0.22, self_feedback=0.10, output=0.85),
        make_sync_pair("Swing Eighths", 5, 7, cross=0.30, self_feedback=0.04,
                       dry=0.48, wet=0.50, output=0.92),
    ]

    presets.append(make_sync_multi("Dotted 3-Tap Wide", [
        (0, "L", 7, 0.05, 0.0, 0.5),
        (1, "R", 10, 0.05, 0.0, 0.5),
        (2, "L", 13, 0.05, 0.0, 0.5),
    ], dry=0.38, output=0.90))
    presets.append(make_sync_multi("Triplet Cascade", [
        (0, "L", 1, 0.05, 0.0, 0.5),
        (1, "R", 3, 0.05, 0.0, 0.5),
        (2, "L", 6, 0.05, 0.0, 0.5),
    ], dry=0.40, output=0.90))
    presets.append(make_sync_multi("Cross Rhythm 3:4", [
        (0, "L", 2, 0.05, 0.0, 0.5),
        (1, "R", 3, 0.05, 0.0, 0.5),
        (2, "L", 5, 0.05, 0.0, 0.5),
    ], dry=0.40, output=0.90))
    presets.append(make_sync_multi("5-Tap Rhythm", [
        (0, "L", 2, 0.05, 0.0, 0.5),
        (1, "R", 4, 0.05, 0.0, 0.5),
        (2, "L", 5, 0.05, 0.0, 0.5),
        (3, "R", 7, 0.05, 0.0, 0.5),
        (4, "L", 8, 0.05, 0.0, 0.5),
    ], dry=0.34, output=0.88, feedback=0.18, output_gain=0.20))
    presets.append(make_sync_multi("6-Tap Pattern", [
        (0, "L", 2, 0.05, 0.0, 0.5),
        (1, "R", 3, 0.05, 0.0, 0.5),
        (2, "L", 5, 0.05, 0.0, 0.5),
        (3, "R", 7, 0.05, 0.0, 0.5),
        (4, "L", 8, 0.05, 0.0, 0.5),
        (5, "R", 10, 0.05, 0.0, 0.5),
    ], dry=0.30, output=0.86, feedback=0.16, output_gain=0.20))
    presets.append(make_sync_multi("Dotted Triplets", [
        (0, "L", 1, 0.05, 0.0, 0.5),
        (1, "R", 3, 0.05, 0.0, 0.5),
        (2, "L", 6, 0.05, 0.0, 0.5),
        (3, "R", 9, 0.05, 0.0, 0.5),
    ], dry=0.38, output=0.88))
    presets.append(make_sync_multi("1/16 Cascade", [
        (0, "L", 2, 0.05, 0.0, 0.5),
        (1, "R", 4, 0.05, 0.0, 0.5),
        (2, "L", 5, 0.05, 0.0, 0.5),
    ], dry=0.40, output=0.90))
    presets.append(make_sync_multi("1/8 Cascade", [
        (0, "L", 5, 0.05, 0.0, 0.5),
        (1, "R", 7, 0.05, 0.0, 0.5),
        (2, "L", 8, 0.05, 0.0, 0.5),
    ], dry=0.40, output=0.90))
    presets.append(make_sync_multi("1/4 Cascade", [
        (0, "L", 8, 0.05, 0.0, 0.5),
        (1, "R", 10, 0.05, 0.0, 0.5),
        (2, "L", 11, 0.05, 0.0, 0.5),
    ], dry=0.40, output=0.90))
    presets.append(make_sync_multi("Dotted 4-Tap", [
        (0, "L", 4, 0.05, 0.0, 0.5),
        (1, "R", 7, 0.05, 0.0, 0.5),
        (2, "L", 10, 0.05, 0.0, 0.5),
        (3, "R", 12, 0.05, 0.0, 0.5),
    ], dry=0.36, output=0.88))
    presets.append(make_sync_multi("Triplet 4-Tap", [
        (0, "L", 1, 0.05, 0.0, 0.5),
        (1, "R", 3, 0.05, 0.0, 0.5),
        (2, "L", 6, 0.05, 0.0, 0.5),
        (3, "R", 9, 0.05, 0.0, 0.5),
    ], dry=0.36, output=0.88))
    presets.append(make_sync_multi("Staggered 16ths", [
        (0, "L", 2, 0.05, 0.0, 0.5),
        (1, "R", 4, 0.05, 0.0, 0.5),
        (2, "L", 5, 0.05, 0.0, 0.5),
        (3, "R", 7, 0.05, 0.0, 0.5),
    ], dry=0.36, output=0.88))

    return presets


def build_special_fx() -> list[Preset]:
    presets: list[Preset] = []

    presets.append(make_multi(
        "Infinite Cloud", "SpecialFX",
        [(0, 900, 0.05, 0.030, 0.5), (1, 1300, 0.06, 0.028, 0.5),
         (2, 1700, 0.04, 0.025, 0.5)],
        [(0, "L", 0.40), (1, "R", 0.40), (2, "L", 0.20)],
        [(0, "L", 0.35), (1, "R", 0.35), (2, "L", 0.20)],
        [(0, 0, 0.55), (1, 1, 0.55), (2, 2, 0.40)],
        dry_left=0.25, dry_right=0.25, output=0.80))
    presets.append(make_multi(
        "Metal Comb", "SpecialFX",
        [(0, 7, 1.50, 0.100, 0.5), (1, 11, 2.00, 0.100, 0.5)],
        [(0, "L", 0.25), (1, "R", 0.25)],
        [(0, "L", 0.35), (1, "R", 0.35)],
        [(0, 0, 0.50), (1, 1, 0.50), (0, 1, 0.20), (1, 0, 0.20)],
        dry_left=0.30, dry_right=0.30, output=0.82))
    presets.append(make_multi(
        "Doppler Drift", "SpecialFX",
        [(0, 220, 0.07, 0.300, 0.5), (1, 300, 0.10, 0.300, 0.5)],
        [(0, "L", 0.55), (1, "R", 0.55)],
        [(0, "L", 0.35), (1, "R", 0.35)],
        [(0, 0, 0.25), (1, 1, 0.25)],
        dry_left=0.40, dry_right=0.40, output=0.90))
    presets.append(make_multi(
        "Broken Machine", "SpecialFX",
        [(0, 40, 3.50, 0.250, 0.5), (1, 75, 4.50, 0.250, 0.5),
         (2, 130, 2.50, 0.200, 0.5)],
        [(0, "L", 0.45), (1, "R", 0.45), (2, "L", 0.25)],
        [(0, "L", 0.30), (1, "R", 0.30), (2, "L", 0.20)],
        [(0, 0, 0.30), (1, 1, 0.30), (2, 2, 0.25), (0, 1, 0.15), (1, 2, 0.15)],
        dry_left=0.35, dry_right=0.35, output=0.85))
    presets.append(make_multi(
        "Stereo Wormhole", "SpecialFX",
        [(0, 180, 0.10, 0.040, 0.5), (1, 260, 0.12, 0.040, 0.5),
         (2, 370, 0.08, 0.030, 0.5), (3, 510, 0.09, 0.030, 0.5)],
        [(0, "L", 0.40), (1, "R", 0.40), (2, "L", 0.20), (3, "R", 0.20)],
        [(0, "L", 0.25), (1, "R", 0.25), (2, "L", 0.20), (3, "R", 0.20)],
        [(0, 2, 0.30), (1, 3, 0.30), (2, 0, 0.20), (3, 1, 0.20)],
        dry_left=0.30, dry_right=0.30, output=0.86))
    presets.append(make_multi(
        "Endless Cloud", "SpecialFX",
        [(0, 800, 0.04, 0.040, 0.5), (1, 1100, 0.05, 0.035, 0.5),
         (2, 1400, 0.06, 0.030, 0.5), (3, 1600, 0.07, 0.025, 0.5)],
        [(0, "L", 0.35), (1, "R", 0.35), (2, "L", 0.15), (3, "R", 0.15)],
        [(0, "L", 0.30), (1, "R", 0.30), (2, "L", 0.18), (3, "R", 0.18)],
        [(0, 0, 0.60), (1, 1, 0.60), (2, 2, 0.40), (3, 3, 0.40)],
        dry_left=0.20, dry_right=0.20, output=0.75))
    presets.append(make_multi(
        "Ghost Taps", "SpecialFX",
        [(0, 250, 0.20, 0.020, 0.5), (1, 500, 0.15, 0.020, 0.5),
         (2, 1000, 0.10, 0.015, 0.5)],
        [(0, "L", 0.45), (1, "R", 0.45), (2, "L", 0.20)],
        [(0, "L", 0.30), (1, "R", 0.30), (2, "L", 0.18)],
        [(0, 0, 0.45), (1, 1, 0.45), (2, 2, 0.35)],
        dry_left=0.30, dry_right=0.30, output=0.84))
    presets.append(make_multi(
        "Elastic Space", "SpecialFX",
        [(0, 150, 0.20, 0.350, 0.5), (1, 210, 0.30, 0.350, 0.5)],
        [(0, "L", 0.55), (1, "R", 0.55)],
        [(0, "L", 0.35), (1, "R", 0.35)],
        [(0, 0, 0.30), (1, 1, 0.30)],
        dry_left=0.35, dry_right=0.35, output=0.88))
    presets.append(make_multi(
        "Orbit", "SpecialFX",
        [(0, 300, 0.08, 0.060, 0.5), (1, 450, 0.11, 0.060, 0.5),
         (2, 700, 0.06, 0.040, 0.5)],
        [(0, "L", 0.45), (1, "R", 0.45), (2, "L", 0.20)],
        [(0, "L", 0.30), (1, "R", 0.30), (2, "L", 0.18)],
        [(0, 1, 0.25), (1, 2, 0.25), (2, 0, 0.25)],
        dry_left=0.30, dry_right=0.30, output=0.86))
    presets.append(make_multi(
        "Pulse Field", "SpecialFX",
        [(0, 80, 2.00, 0.250, 0.5), (1, 160, 3.00, 0.250, 0.5),
         (2, 240, 4.00, 0.200, 0.5), (3, 320, 5.00, 0.200, 0.5)],
        [(0, "L", 0.40), (1, "R", 0.40), (2, "L", 0.20), (3, "R", 0.20)],
        [(0, "L", 0.25), (1, "R", 0.25), (2, "L", 0.18), (3, "R", 0.18)],
        [(0, 0, 0.30), (1, 1, 0.30), (2, 2, 0.25), (3, 3, 0.25)],
        dry_left=0.30, dry_right=0.30, output=0.84))
    presets.append(make_multi(
        "Resonant Web", "SpecialFX",
        [(0, 12, 0.80, 0.120, 0.5), (1, 19, 1.10, 0.120, 0.5),
         (2, 29, 0.60, 0.100, 0.5)],
        [(0, "L", 0.40), (1, "R", 0.45), (2, "L", 0.20)],
        [(0, "L", 0.30), (1, "R", 0.30), (2, "L", 0.18)],
        [(0, 0, 0.45), (1, 1, 0.45), (2, 2, 0.35), (0, 2, 0.15), (1, 0, 0.15)],
        dry_left=0.30, dry_right=0.30, output=0.82))
    presets.append(make_multi(
        "Drone Machine", "SpecialFX",
        [(0, 1200, 0.05, 0.020, 0.5), (1, 1800, 0.04, 0.020, 0.5)],
        [(0, "L", 0.45), (1, "R", 0.45)],
        [(0, "L", 0.35), (1, "R", 0.35)],
        [(0, 0, 0.55), (1, 1, 0.55)],
        dry_left=0.20, dry_right=0.20, output=0.78))
    presets.append(make_multi(
        "Warped Echo", "SpecialFX",
        [(0, 350, 0.40, 0.200, 0.5), (1, 520, 0.50, 0.200, 0.5)],
        [(0, "L", 0.55), (1, "R", 0.55)],
        [(0, "L", 0.35), (1, "R", 0.35)],
        [(0, 0, 0.40), (1, 1, 0.40)],
        dry_left=0.30, dry_right=0.30, output=0.86))
    presets.append(make_multi(
        "Stereo Tunnel", "SpecialFX",
        [(0, 100, 0.30, 0.080, 0.5), (1, 200, 0.25, 0.080, 0.5),
         (2, 400, 0.20, 0.060, 0.5)],
        [(0, "L", 0.45), (1, "R", 0.45), (2, "L", 0.20)],
        [(0, "L", 0.30), (1, "R", 0.30), (2, "L", 0.18)],
        [(0, 1, 0.30), (1, 2, 0.30), (2, 0, 0.30)],
        dry_left=0.30, dry_right=0.30, output=0.86))
    presets.append(make_multi(
        "Falling Stars", "SpecialFX",
        [(0, 600, 0.12, 0.050, 0.5), (1, 900, 0.15, 0.050, 0.5),
         (2, 1400, 0.10, 0.040, 0.5)],
        [(0, "L", 0.40), (1, "R", 0.40), (2, "L", 0.20)],
        [(0, "L", 0.30), (1, "R", 0.30), (2, "L", 0.18)],
        [(0, 0, 0.50), (1, 1, 0.50), (2, 2, 0.40)],
        dry_left=0.25, dry_right=0.25, output=0.82))
    presets.append(make_multi(
        "Rubber Room", "SpecialFX",
        [(0, 25, 1.00, 0.350, 0.5), (1, 40, 1.30, 0.350, 0.5)],
        [(0, "L", 0.50), (1, "R", 0.50)],
        [(0, "L", 0.35), (1, "R", 0.35)],
        [(0, 0, 0.40), (1, 1, 0.40)],
        dry_left=0.30, dry_right=0.30, output=0.84))
    presets.append(make_multi(
        "Slow Motion", "SpecialFX",
        [(0, 700, 0.05, 0.150, 0.5), (1, 1100, 0.07, 0.150, 0.5)],
        [(0, "L", 0.45), (1, "R", 0.45)],
        [(0, "L", 0.35), (1, "R", 0.35)],
        [(0, 0, 0.50), (1, 1, 0.50)],
        dry_left=0.25, dry_right=0.25, output=0.82))
    presets.append(make_multi(
        "Fast Chaos", "SpecialFX",
        [(0, 45, 4.00, 0.300, 0.5), (1, 70, 5.00, 0.300, 0.5),
         (2, 110, 6.00, 0.250, 0.5), (3, 160, 7.00, 0.250, 0.5)],
        [(0, "L", 0.40), (1, "R", 0.40), (2, "L", 0.20), (3, "R", 0.20)],
        [(0, "L", 0.25), (1, "R", 0.25), (2, "L", 0.18), (3, "R", 0.18)],
        [(0, 0, 0.30), (1, 1, 0.30), (2, 2, 0.25), (3, 3, 0.25)],
        dry_left=0.30, dry_right=0.30, output=0.82))
    presets.append(make_multi(
        "Celestial", "SpecialFX",
        [(0, 500, 0.08, 0.080, 0.5), (1, 800, 0.10, 0.080, 0.5),
         (2, 1100, 0.12, 0.060, 0.5), (3, 1500, 0.06, 0.040, 0.5)],
        [(0, "L", 0.35), (1, "R", 0.35), (2, "L", 0.15), (3, "R", 0.15)],
        [(0, "L", 0.28), (1, "R", 0.28), (2, "L", 0.18), (3, "R", 0.18)],
        [(0, 0, 0.50), (1, 1, 0.50), (2, 2, 0.40), (3, 3, 0.40)],
        dry_left=0.25, dry_right=0.25, output=0.80))
    presets.append(make_multi(
        "Broken Radio", "SpecialFX",
        [(0, 15, 6.00, 0.400, 1.0), (1, 28, 8.00, 0.400, 0.0)],
        [(0, "L", 0.50), (1, "R", 0.50)],
        [(0, "L", 0.35), (1, "R", 0.35)],
        [(0, 0, 0.30), (1, 1, 0.30), (0, 1, 0.10), (1, 0, 0.10)],
        dry_left=0.30, dry_right=0.30, output=0.82))
    presets.append(make_multi(
        "Deep Space", "SpecialFX",
        [(0, 1000, 0.04, 0.040, 0.5), (1, 1400, 0.05, 0.040, 0.5),
         (2, 1900, 0.06, 0.030, 0.5)],
        [(0, "L", 0.35), (1, "R", 0.35), (2, "L", 0.15)],
        [(0, "L", 0.30), (1, "R", 0.30), (2, "L", 0.18)],
        [(0, 0, 0.55), (1, 1, 0.55), (2, 2, 0.45)],
        dry_left=0.20, dry_right=0.20, output=0.76))
    presets.append(make_multi(
        "Phase Web", "SpecialFX",
        [(0, 8, 1.20, 0.150, 0.5), (1, 13, 1.60, 0.150, 0.5),
         (2, 21, 0.90, 0.120, 0.5)],
        [(0, "L", 0.45), (1, "R", 0.45), (2, "L", 0.20)],
        [(0, "L", 0.30), (1, "R", 0.30), (2, "L", 0.18)],
        [(0, 0, 0.35), (1, 1, 0.35), (2, 2, 0.30), (0, 2, 0.15), (1, 0, 0.15)],
        dry_left=0.32, dry_right=0.32, output=0.84))
    presets.append(make_multi(
        "Infinite Regression", "SpecialFX",
        [(0, 400, 0.10, 0.050, 0.5), (1, 600, 0.12, 0.050, 0.5),
         (2, 900, 0.08, 0.040, 0.5)],
        [(0, "L", 0.40), (1, "R", 0.40), (2, "L", 0.20)],
        [(0, "L", 0.30), (1, "R", 0.30), (2, "L", 0.18)],
        [(0, 1, 0.35), (1, 2, 0.35), (2, 0, 0.35)],
        dry_left=0.25, dry_right=0.25, output=0.80))
    presets.append(make_multi(
        "Stereo Mirage", "SpecialFX",
        [(0, 350, 0.15, 0.100, 0.5), (1, 475, 0.20, 0.100, 0.5),
         (2, 650, 0.12, 0.080, 0.5)],
        [(0, "L", 0.45), (1, "R", 0.45), (2, "L", 0.20)],
        [(0, "L", 0.30), (1, "R", 0.30), (2, "L", 0.18)],
        [(0, 0, 0.45), (1, 1, 0.45), (2, 2, 0.35), (0, 2, 0.10), (1, 0, 0.10)],
        dry_left=0.28, dry_right=0.28, output=0.84))
    presets.append(make_multi(
        "Event Horizon", "SpecialFX",
        [(0, 200, 0.08, 0.060, 0.5), (1, 400, 0.10, 0.060, 0.5),
         (2, 800, 0.06, 0.050, 0.5), (3, 1600, 0.05, 0.040, 0.5)],
        [(0, "L", 0.35), (1, "R", 0.35), (2, "L", 0.15), (3, "R", 0.15)],
        [(0, "L", 0.28), (1, "R", 0.28), (2, "L", 0.18), (3, "R", 0.18)],
        [(0, 0, 0.55), (1, 1, 0.55), (2, 2, 0.45), (3, 3, 0.45)],
        dry_left=0.22, dry_right=0.22, output=0.78))

    return presets


def build_all_eight() -> list[Preset]:
    presets: list[Preset] = []

    def add(
        name: str,
        specs: list[tuple[int, float, float, float, float]],
        inputs: list[tuple[int, str, float]],
        outputs: list[tuple[int, str, float]],
        feedback: list[tuple[int, int, float]],
        dry: float,
        output: float,
        sync: dict[int, int] | None = None,
    ) -> None:
        presets.append(
            make_multi(name, "All Eight", specs, inputs, outputs, feedback, dry, dry, output, sync)
        )

    parallel_inputs = [(unit, "L" if unit % 2 == 0 else "R", 0.45) for unit in range(6)]
    parallel_outputs = [(unit, "L" if unit % 2 == 0 else "R", 0.18) for unit in range(6)]
    self_feedback = [(unit, unit, 0.25) for unit in range(6)]

    add(
        "Six Tap Stereo",
        [(0, 125, 0.05, 0.0, 0.5), (1, 250, 0.05, 0.0, 0.5),
         (2, 375, 0.05, 0.0, 0.5), (3, 500, 0.05, 0.0, 0.5),
         (4, 750, 0.05, 0.0, 0.5), (5, 1000, 0.05, 0.0, 0.5)],
        parallel_inputs, parallel_outputs, self_feedback, 0.40, 0.95)
    add(
        "Six Tap Wide",
        [(0, 180, 0.05, 0.0, 0.5), (1, 320, 0.05, 0.0, 0.5),
         (2, 470, 0.05, 0.0, 0.5), (3, 680, 0.05, 0.0, 0.5),
         (4, 920, 0.05, 0.0, 0.5), (5, 1250, 0.05, 0.0, 0.5)],
        parallel_inputs, [(u, s, 0.19) for u, s, _g in parallel_outputs],
        [(u, u, 0.28) for u in range(6)], 0.38, 0.95)
    add(
        "Six Tap Short",
        [(0, 35, 0.05, 0.0, 0.5), (1, 55, 0.05, 0.0, 0.5),
         (2, 80, 0.05, 0.0, 0.5), (3, 110, 0.05, 0.0, 0.5),
         (4, 150, 0.05, 0.0, 0.5), (5, 220, 0.05, 0.0, 0.5)],
        parallel_inputs, [(u, s, 0.20) for u, s, _g in parallel_outputs],
        [(u, u, 0.10) for u in range(6)], 0.35, 0.98)
    add(
        "Six Tap Long",
        [(0, 600, 0.05, 0.0, 0.5), (1, 800, 0.05, 0.0, 0.5),
         (2, 1000, 0.05, 0.0, 0.5), (3, 1250, 0.05, 0.0, 0.5),
         (4, 1500, 0.05, 0.0, 0.5), (5, 1800, 0.05, 0.0, 0.5)],
        parallel_inputs, parallel_outputs,
        [(u, u, 0.35) for u in range(6)], 0.30, 0.92)

    chorus_specs = [
        (0, 8, 0.25, 0.12, 0.5), (1, 11, 0.32, 0.12, 0.5),
        (2, 14, 0.41, 0.12, 0.5), (3, 18, 0.52, 0.12, 0.5),
        (4, 23, 0.63, 0.12, 0.5), (5, 29, 0.74, 0.12, 0.5),
    ]
    add("Six Voice Chorus", chorus_specs,
        [(u, "L" if u % 2 == 0 else "R", 0.40) for u in range(6)],
        parallel_outputs, [(u, u, 0.05) for u in range(6)], 0.45, 0.95)

    slow_chorus = [
        (0, 12, 0.07, 0.10, 0.5), (1, 16, 0.09, 0.10, 0.5),
        (2, 20, 0.11, 0.10, 0.5), (3, 25, 0.13, 0.10, 0.5),
        (4, 31, 0.15, 0.10, 0.5), (5, 38, 0.17, 0.10, 0.5),
    ]
    add("Six Voice Slow Chorus", slow_chorus,
        [(u, "L" if u % 2 == 0 else "R", 0.40) for u in range(6)],
        parallel_outputs, [(u, u, 0.05) for u in range(6)], 0.45, 0.95)

    fast_chorus = [
        (0, 6, 1.8, 0.14, 0.5), (1, 8, 2.1, 0.14, 0.5),
        (2, 10, 2.4, 0.14, 0.5), (3, 13, 2.7, 0.14, 0.5),
        (4, 17, 3.0, 0.14, 0.5), (5, 22, 3.3, 0.14, 0.5),
    ]
    add("Six Voice Fast Chorus", fast_chorus,
        [(u, "L" if u % 2 == 0 else "R", 0.40) for u in range(6)],
        parallel_outputs, [(u, u, 0.05) for u in range(6)], 0.45, 0.95)

    cascade_specs = [
        (0, 100, 0.05, 0.0, 0.5), (1, 150, 0.05, 0.0, 0.5),
        (2, 225, 0.05, 0.0, 0.5), (3, 340, 0.05, 0.0, 0.5),
        (4, 510, 0.05, 0.0, 0.5), (5, 765, 0.05, 0.0, 0.5),
    ]
    cascade_feedback = [(0, 1, 0.30), (1, 2, 0.30), (2, 3, 0.30),
                        (3, 4, 0.30), (4, 5, 0.30), (5, 0, 0.30)]
    add("Six Stage Cascade", cascade_specs,
        [(0, "L", 0.70), (1, "R", 0.70)], parallel_outputs, cascade_feedback, 0.40, 0.95)

    reverse_specs = [
        (0, 110, 0.05, 0.0, 0.5), (1, 170, 0.05, 0.0, 0.5),
        (2, 260, 0.05, 0.0, 0.5), (3, 390, 0.05, 0.0, 0.5),
        (4, 580, 0.05, 0.0, 0.5), (5, 860, 0.05, 0.0, 0.5),
    ]
    reverse_feedback = [(5, 4, 0.30), (4, 3, 0.30), (3, 2, 0.30),
                        (2, 1, 0.30), (1, 0, 0.30), (0, 5, 0.30)]
    add("Six Stage Reverse", reverse_specs,
        [(5, "L", 0.70), (4, "R", 0.70)], parallel_outputs, reverse_feedback, 0.40, 0.95)

    ring_feedback = [(0, 1, 0.20), (1, 2, 0.20), (2, 3, 0.20),
                     (3, 4, 0.20), (4, 5, 0.20), (5, 0, 0.20)]
    add(
        "Six Tap Ring",
        [(0, 140, 0.05, 0.0, 0.5), (1, 210, 0.05, 0.0, 0.5),
         (2, 310, 0.05, 0.0, 0.5), (3, 450, 0.05, 0.0, 0.5),
         (4, 640, 0.05, 0.0, 0.5), (5, 900, 0.05, 0.0, 0.5)],
        [(0, "L", 0.50), (1, "R", 0.50), (2, "L", 0.20),
         (3, "R", 0.20), (4, "L", 0.10), (5, "R", 0.10)],
        parallel_outputs, ring_feedback, 0.40, 0.95)

    cross_feedback = [(0, 3, 0.20), (1, 2, 0.20), (2, 4, 0.20),
                      (3, 5, 0.20), (4, 1, 0.20), (5, 0, 0.20)] + \
                     [(u, u, 0.10) for u in range(6)]
    add(
        "Six Tap Cross Web",
        [(0, 220, 0.05, 0.0, 0.5), (1, 330, 0.05, 0.0, 0.5),
         (2, 450, 0.05, 0.0, 0.5), (3, 600, 0.05, 0.0, 0.5),
         (4, 800, 0.05, 0.0, 0.5), (5, 1050, 0.05, 0.0, 0.5)],
        [(0, "L", 0.45), (1, "R", 0.45), (2, "L", 0.25),
         (3, "R", 0.25), (4, "L", 0.10), (5, "R", 0.10)],
        parallel_outputs, cross_feedback, 0.40, 0.95)

    pingpong_feedback = [(0, 1, 0.20), (1, 0, 0.20), (2, 3, 0.20),
                         (3, 2, 0.20), (4, 5, 0.20), (5, 4, 0.20)] + \
                        [(u, u, 0.15) for u in range(6)]
    add(
        "Six Tap Ping-Pong",
        [(0, 125, 0.05, 0.0, 0.5), (1, 250, 0.05, 0.0, 0.5),
         (2, 375, 0.05, 0.0, 0.5), (3, 500, 0.05, 0.0, 0.5),
         (4, 750, 0.05, 0.0, 0.5), (5, 1000, 0.05, 0.0, 0.5)],
        parallel_inputs, parallel_outputs, pingpong_feedback, 0.40, 0.95)

    add(
        "Six Tap Drift",
        [(0, 200, 0.12, 0.02, 0.5), (1, 300, 0.15, 0.02, 0.5),
         (2, 450, 0.18, 0.02, 0.5), (3, 650, 0.21, 0.02, 0.5),
         (4, 900, 0.24, 0.02, 0.5), (5, 1200, 0.27, 0.02, 0.5)],
        parallel_inputs, parallel_outputs,
        [(u, u, 0.28) for u in range(6)], 0.35, 0.93)
    add(
        "Six Tap Warp",
        [(0, 120, 0.30, 0.20, 0.5), (1, 180, 0.40, 0.20, 0.5),
         (2, 260, 0.50, 0.20, 0.5), (3, 360, 0.60, 0.20, 0.5),
         (4, 500, 0.70, 0.20, 0.5), (5, 700, 0.80, 0.20, 0.5)],
        parallel_inputs, parallel_outputs,
        [(u, u, 0.20) for u in range(6)], 0.35, 0.92)
    add(
        "Six Tap Doppler",
        [(0, 180, 0.08, 0.30, 0.5), (1, 240, 0.10, 0.30, 0.5),
         (2, 320, 0.12, 0.30, 0.5), (3, 420, 0.14, 0.30, 0.5),
         (4, 560, 0.16, 0.30, 0.5), (5, 740, 0.18, 0.30, 0.5)],
        parallel_inputs, parallel_outputs,
        [(u, u, 0.20) for u in range(6)], 0.35, 0.92)

    add(
        "Six Tap Comb",
        [(0, 7, 0.50, 0.05, 0.5), (1, 11, 0.60, 0.05, 0.5),
         (2, 17, 0.70, 0.05, 0.5), (3, 23, 0.80, 0.05, 0.5),
         (4, 31, 0.90, 0.05, 0.5), (5, 41, 1.00, 0.05, 0.5)],
        [(u, "L" if u % 2 == 0 else "R", 0.35) for u in range(6)],
        parallel_outputs, [(u, u, 0.35) for u in range(6)], 0.35, 0.92)
    add(
        "Six Tap Metal",
        [(0, 9, 0.80, 0.12, 0.5), (1, 13, 1.00, 0.12, 0.5),
         (2, 19, 1.20, 0.12, 0.5), (3, 29, 1.40, 0.12, 0.5),
         (4, 43, 1.60, 0.12, 0.5), (5, 61, 1.80, 0.12, 0.5)],
        [(u, "L" if u % 2 == 0 else "R", 0.30) for u in range(6)],
        parallel_outputs, [(u, u, 0.45) for u in range(6)], 0.30, 0.88)

    add(
        "Six Tap Ambient",
        [(0, 700, 0.04, 0.03, 0.5), (1, 900, 0.05, 0.03, 0.5),
         (2, 1100, 0.06, 0.03, 0.5), (3, 1300, 0.07, 0.03, 0.5),
         (4, 1500, 0.08, 0.03, 0.5), (5, 1800, 0.10, 0.03, 0.5)],
        [(u, "L" if u % 2 == 0 else "R", 0.30) for u in range(6)],
        parallel_outputs, [(u, u, 0.45) for u in range(6)], 0.25, 0.85)
    add(
        "Six Tap Infinite",
        [(0, 500, 0.03, 0.05, 0.5), (1, 700, 0.04, 0.05, 0.5),
         (2, 900, 0.05, 0.05, 0.5), (3, 1200, 0.06, 0.05, 0.5),
         (4, 1500, 0.07, 0.05, 0.5), (5, 1800, 0.08, 0.05, 0.5)],
        [(u, "L" if u % 2 == 0 else "R", 0.25) for u in range(6)],
        parallel_outputs, [(u, u, 0.55) for u in range(6)], 0.20, 0.82)

    web_feedback = [(u, (u + 1) % 6, 0.15) for u in range(6)] + \
                   [(u, u, 0.35) for u in range(6)]
    add(
        "Six Tap Feedback Web",
        [(0, 250, 0.05, 0.0, 0.5), (1, 350, 0.05, 0.0, 0.5),
         (2, 450, 0.05, 0.0, 0.5), (3, 600, 0.05, 0.0, 0.5),
         (4, 800, 0.05, 0.0, 0.5), (5, 1000, 0.05, 0.0, 0.5)],
        [(u, "L" if u % 2 == 0 else "R", 0.30) for u in range(6)],
        parallel_outputs, web_feedback, 0.30, 0.88)

    sync_16ths = {0: 2, 1: 4, 2: 5, 3: 7, 4: 8, 5: 10}
    add(
        "Six Tap 16ths",
        [(u, nominal_ms(div), 0.05, 0.0, 0.5) for u, div in sync_16ths.items()],
        parallel_inputs, parallel_outputs,
        [(u, u, 0.10) for u in range(6)], 0.40, 0.95, sync_16ths)

    sync_triplets = {0: 1, 1: 3, 2: 6, 3: 9, 4: 11, 5: 13}
    add(
        "Six Tap Triplets",
        [(u, nominal_ms(div), 0.05, 0.0, 0.5) for u, div in sync_triplets.items()],
        parallel_inputs, parallel_outputs,
        [(u, u, 0.10) for u in range(6)], 0.40, 0.95, sync_triplets)

    sync_poly = {0: 2, 1: 3, 2: 5, 3: 6, 4: 8, 5: 10}
    add(
        "Six Tap Polyrhythm",
        [(u, nominal_ms(div), 0.05, 0.0, 0.5) for u, div in sync_poly.items()],
        parallel_inputs, parallel_outputs,
        [(u, u, 0.12) for u in range(6)], 0.38, 0.93, sync_poly)

    sync_dotted = {0: 4, 1: 7, 2: 10, 3: 12, 4: 13, 5: 11}
    add(
        "Six Tap Dotted",
        [(u, nominal_ms(div), 0.05, 0.0, 0.5) for u, div in sync_dotted.items()],
        parallel_inputs, parallel_outputs,
        [(u, u, 0.12) for u in range(6)], 0.38, 0.93, sync_dotted)

    add(
        "Six Tap Event Horizon",
        [(0, 200, 0.04, 0.04, 0.5), (1, 400, 0.05, 0.04, 0.5),
         (2, 800, 0.06, 0.04, 0.5), (3, 1200, 0.07, 0.04, 0.5),
         (4, 1600, 0.08, 0.04, 0.5), (5, 1900, 0.09, 0.04, 0.5)],
        [(u, "L" if u % 2 == 0 else "R", 0.30) for u in range(6)],
        parallel_outputs, [(u, u, 0.50) for u in range(6)], 0.20, 0.80)

    return presets


def build_catalog() -> list[Preset]:
    presets: list[Preset] = []
    presets.extend(build_delays())
    presets.extend(build_choruses())
    presets.extend(build_rhythmics())
    presets.extend(build_special_fx())
    presets.extend(build_all_eight())

    seen: set[str] = set()
    for preset in presets:
        if preset.name in seen:
            raise ValueError(f"duplicate preset name: {preset.name}")
        seen.add(preset.name)

    return presets


# ---------------------------------------------------------------------------
# Validation
# ---------------------------------------------------------------------------


def load_parameter_ranges() -> dict[str, tuple[float, float, float]]:
    ranges: dict[str, tuple[float, float, float]] = {}
    with PARAMETERS_CSV.open(newline="", encoding="utf-8") as handle:
        for row in csv.DictReader(handle):
            ranges[row["parameter_id"]] = (
                float(row["min"]),
                float(row["max"]),
                float(row["default"]),
            )
    return ranges


def build_values(preset: Preset, ranges: dict[str, tuple[float, float, float]]) -> dict[str, float]:
    values = {param_id: spec[2] for param_id, spec in ranges.items()}
    values.update(preset.params())
    return values


def is_audible(matrix: list[list[float]]) -> bool:
    from_input = [False] * MATRIX_SIZE
    to_output = [False] * MATRIX_SIZE
    from_input[6] = from_input[7] = True
    to_output[6] = to_output[7] = True

    for _ in range(MATRIX_SIZE):
        for source in range(MATRIX_SIZE):
            for destination in range(MATRIX_SIZE):
                if matrix[source][destination] <= EPS:
                    continue
                if from_input[source]:
                    from_input[destination] = True
                if to_output[destination]:
                    to_output[source] = True

    return any(from_input[unit] and to_output[unit] for unit in range(6))


def validate_preset(
    preset: Preset,
    ranges: dict[str, tuple[float, float, float]],
) -> list[str]:
    errors: list[str] = []
    values = build_values(preset, ranges)

    for param_id, value in values.items():
        if param_id not in ranges:
            errors.append(f"unknown parameter id: {param_id}")
            continue
        low, high, _default = ranges[param_id]
        if not (low - 1e-6 <= value <= high + 1e-6):
            errors.append(f"{param_id}={value} outside [{low}, {high}]")

    matrix = [[float(values[matrix_id(s, d)]) for d in range(MATRIX_SIZE)] for s in range(MATRIX_SIZE)]

    # Stability: the 6x6 delay-output -> delay-input feedback submatrix.
    for destination in range(6):
        total = sum(matrix[source][destination] for source in range(6))
        if total > 0.85 + 1e-6:
            errors.append(f"feedback column {destination} sum {total:.4f} > 0.85")

    # Headroom convention: every destination column stays at or below 1.0.
    for destination in range(MATRIX_SIZE):
        total = sum(matrix[source][destination] for source in range(MATRIX_SIZE))
        if total > 1.0 + 1e-6:
            errors.append(f"destination column {destination} sum {total:.4f} > 1.0")

    if not is_audible(matrix):
        errors.append("no input -> delay -> output path")

    left_vector = [matrix[source][6] for source in range(MATRIX_SIZE)]
    right_vector = [matrix[source][7] for source in range(MATRIX_SIZE)]
    if sum(left_vector) <= EPS:
        errors.append("left output is silent")
    if sum(right_vector) <= EPS:
        errors.append("right output is silent")

    input_left = sum(matrix[6])
    input_right = sum(matrix[7])
    if input_left <= EPS:
        errors.append("left input is unused")
    if input_right <= EPS:
        errors.append("right input is unused")

    difference = sum(abs(a - b) for a, b in zip(left_vector, right_vector))
    if difference <= 0.01:
        errors.append("left/right output gain vectors are effectively identical")

    active_units = [
        unit for unit in range(6)
        if preset.delays[unit].time_ms > 0.0 or preset.delays[unit].sync_division is not None
    ]
    if len(active_units) < 2:
        errors.append("fewer than two active delay units")

    signatures = {
        (
            round(preset.delays[unit].time_ms, 4),
            round(preset.delays[unit].mod_freq, 4),
            round(preset.delays[unit].mod_depth, 4),
            round(preset.delays[unit].mod_wave, 4),
            preset.delays[unit].sync_division,
        )
        for unit in active_units
    }
    if len(signatures) < 2:
        errors.append("active delay units have identical settings")

    for unit in active_units:
        division = preset.delays[unit].sync_division
        if division is not None and not (0 <= division < len(DIVISION_BEATS)):
            errors.append(f"delay U{unit} has invalid sync division {division}")

    if preset.category == "Rhythmic":
        if not any(delay.sync_division is not None for delay in preset.delays):
            errors.append("Rhythmic preset has no tempo sync")

    if preset.category == "All Eight":
        if len(active_units) != 6:
            errors.append(f"All Eight preset uses {len(active_units)} delays, expected all 6")

        from_input = [False] * MATRIX_SIZE
        to_output = [False] * MATRIX_SIZE
        from_input[6] = from_input[7] = True
        to_output[6] = to_output[7] = True

        for _ in range(MATRIX_SIZE):
            for source in range(MATRIX_SIZE):
                for destination in range(MATRIX_SIZE):
                    if matrix[source][destination] <= EPS:
                        continue
                    if from_input[source]:
                        from_input[destination] = True
                    if to_output[destination]:
                        to_output[source] = True

        for unit in range(6):
            if not from_input[unit]:
                errors.append(f"delay U{unit} is not reachable from an input")
            if not to_output[unit]:
                errors.append(f"delay U{unit} cannot reach an output")
            if sum(matrix[unit]) <= EPS:
                errors.append(f"delay U{unit} has no outgoing routing")
            if sum(matrix[source][unit] for source in range(MATRIX_SIZE)) <= EPS:
                errors.append(f"delay U{unit} has no incoming routing")

    return errors


def validate_catalog(presets: list[Preset], ranges: dict[str, tuple[float, float, float]]) -> None:
    errors: list[str] = []

    if len(presets) != EXPECTED_TOTAL:
        errors.append(f"expected {EXPECTED_TOTAL} presets, found {len(presets)}")

    for category in CATEGORIES:
        count = sum(1 for preset in presets if preset.category == category)
        if count != EXPECTED_PER_CATEGORY:
            errors.append(f"{category}: expected {EXPECTED_PER_CATEGORY} presets, found {count}")

    for preset in presets:
        if preset.category not in CATEGORIES:
            errors.append(f"{preset.name}: invalid category {preset.category}")
            continue
        for message in validate_preset(preset, ranges):
            errors.append(f"{preset.name}: {message}")

    if errors:
        print("Preset validation failed:")
        for message in errors:
            print(f"  - {message}")
        raise SystemExit(1)

    print(f"Validated {len(presets)} presets (25 per category, strict stereo).")


# ---------------------------------------------------------------------------
# Output
# ---------------------------------------------------------------------------


def safe_file_name(name: str) -> str:
    safe = re.sub(r"[^A-Za-z0-9 _-]", "", name).strip().replace(" ", "_")
    return safe or "User_Preset"


def write_preset_xml(preset: Preset, folder: Path) -> Path:
    folder.mkdir(parents=True, exist_ok=True)
    path = folder / f"{safe_file_name(preset.name)}.echomatrix.xml"

    root = ET.Element(
        "EchoMatrixPreset",
        {
            "name": preset.name,
            "version": "2",
            "category": preset.category,
        },
    )

    for param_id, value in sorted(preset.params().items()):
        ET.SubElement(root, "PARAM", {"id": param_id, "value": format(value, ".4f").rstrip("0").rstrip(".")})

    sync = preset.sync_states()
    if any(division is not None for division in sync):
        for unit, division in enumerate(sync):
            enabled = division is not None
            ET.SubElement(
                root,
                "SYNC",
                {
                    "unit": str(unit),
                    "enabled": "1" if enabled else "0",
                    "division": str(division if division is not None else 8),
                },
            )

    tree = ET.ElementTree(root)
    ET.indent(tree, space="  ")
    tree.write(path, encoding="utf-8", xml_declaration=True)
    return path


def write_all_xml(presets: list[Preset]) -> list[Path]:
    paths: list[Path] = []
    if PRESET_ROOT.exists():
        for old in PRESET_ROOT.rglob("*.echomatrix.xml"):
            old.unlink()

    for preset in presets:
        paths.append(write_preset_xml(preset, PRESET_ROOT / preset.category))

    return paths


def read_xml_presets() -> list[tuple[Path, str, str]]:
    entries: list[tuple[Path, str, str]] = []
    for path in sorted(PRESET_ROOT.rglob("*.echomatrix.xml")):
        tree = ET.parse(path)
        root = tree.getroot()
        if root.tag != "EchoMatrixPreset":
            raise ValueError(f"{path}: expected EchoMatrixPreset root")
        name = root.get("name", path.stem)
        category = root.get("category", path.parent.name)
        entries.append((path, name, category))
    return entries


def preset_from_xml(path: Path, ranges: dict[str, tuple[float, float, float]]) -> Preset:
    root = ET.parse(path).getroot()
    if root.tag != "EchoMatrixPreset":
        raise ValueError(f"{path}: expected EchoMatrixPreset root")

    category = root.get("category", path.parent.name)
    if category not in CATEGORIES:
        raise ValueError(f"{path}: invalid category {category!r}")

    preset = Preset(root.get("name", path.stem), category)
    values = {
        param_id: spec[2]
        for param_id, spec in ranges.items()
    }

    sync_by_unit: dict[int, int] = {}
    for child in root:
        if child.tag == "PARAM":
            param_id = child.get("id", "")
            if param_id:
                values[param_id] = float(child.get("value", "0"))
        elif child.tag == "SYNC":
            unit = int(child.get("unit", "-1"))
            if 0 <= unit < DELAY_UNITS and child.get("enabled", "0") in ("1", "true", "True"):
                sync_by_unit[unit] = int(child.get("division", "8"))

    preset.output = float(values[output_gain_id()])

    for unit in range(DELAY_UNITS):
        preset.delay(
            unit,
            float(values[delay_id(unit, "Delay_Time", "DT")]),
            float(values[delay_id(unit, "ModFreq", "MF")]),
            float(values[delay_id(unit, "ModDepth", "MD")]),
            float(values[delay_id(unit, "ModWave", "MW")]),
            sync_by_unit.get(unit),
        )

    for source in range(MATRIX_SIZE):
        for destination in range(MATRIX_SIZE):
            preset.matrix[source][destination] = float(
                values[matrix_id(source, destination)]
            )

    return preset


def validate_xml_catalog(ranges: dict[str, tuple[float, float, float]]) -> None:
    entries = read_xml_presets()
    presets = [preset_from_xml(path, ranges) for path, _name, _category in entries]
    validate_catalog(presets, ranges)
    print(f"Validated {len(presets)} XML preset files.")


def write_embedded_header() -> None:
    entries = read_xml_presets()
    entries.sort(key=lambda item: (CATEGORIES.index(item[2]) if item[2] in CATEGORIES else 99, item[1].lower()))

    lines = [
        "#pragma once",
        "",
        "// Generated by scripts/generate-presets.py. Do not edit by hand.",
        "",
        "namespace EchoMatrixFactoryPresets",
        "{",
        "    inline const char* const xml[] = {",
    ]

    for path, _name, _category in entries:
        text = path.read_text(encoding="utf-8")
        if ")EMPRESET\"" in text:
            raise ValueError(f"{path}: XML contains the raw-string terminator")
        lines.append(f'        R"EMPRESET({text})EMPRESET",')

    lines += [
        "    };",
        "",
        "    inline constexpr int count = (int) (sizeof (xml) / sizeof (xml[0]));",
        "}",
        "",
    ]

    HEADER_PATH.write_text("\n".join(lines), encoding="utf-8")
    print(f"Wrote {HEADER_PATH.relative_to(ROOT)} ({len(entries)} presets).")


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true", help="validate the generated catalog without writing")
    parser.add_argument("--embed-only", action="store_true", help="re-embed the existing XML files without regenerating")
    args = parser.parse_args()

    ranges = load_parameter_ranges()

    if args.embed_only:
        validate_xml_catalog(ranges)
        write_embedded_header()
        return

    presets = build_catalog()
    validate_catalog(presets, ranges)

    if args.check:
        if any(PRESET_ROOT.rglob("*.echomatrix.xml")):
            validate_xml_catalog(ranges)
        return

    paths = write_all_xml(presets)
    print(f"Wrote {len(paths)} preset XML files under {PRESET_ROOT.relative_to(ROOT)}.")
    validate_xml_catalog(ranges)
    write_embedded_header()


if __name__ == "__main__":
    main()
