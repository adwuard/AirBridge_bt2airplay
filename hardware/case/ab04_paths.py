"""Shared locations for the enclosure, print projects and offline assembly guide."""
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
PARTS = ROOT / "hardware/parts"
MODELS = ROOT / ".work/ab04/models"
PRINT = ROOT / "production/print"
ASSEMBLY = ROOT / "production/assembly"
RENDERS = ROOT / "docs/images/hardware"


def part_dir(number):
    if number in (0, 15, 16, 18, 19, 20, 21, 22):
        return PARTS / "fit"
    if number in (13, 14, 17, 24, 25, 26, 27):
        return PARTS / "options"
    if number in (30, 31):
        return PARTS / "jig"
    return PARTS


def print_project(name):
    folder = PRINT
    if name in ("AB04-P2S-AMS", "AB04-OLED-29"):
        folder = ROOT / "hardware/bambu/options"
    return folder / (name + ".3mf")
