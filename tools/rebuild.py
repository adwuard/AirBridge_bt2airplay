"""Rebuild AB-04 geometry in isolation and compare it with the files in Git."""
import argparse
from pathlib import Path
from shutil import copytree, ignore_patterns
from subprocess import run
import sys
from tempfile import TemporaryDirectory
from zipfile import ZipFile

ROOT = Path(__file__).resolve().parents[1]
GENERATORS = (
    "case/model.py", "case/jig.py", "case/colors.py", "case/detail.py",
    "case/eva_template.py", "case/markings.py", "case/export.py",
    "pcb/board.py", "pcb/template.py", "preview/pack.py",
)
CHECKS = (
    ("pcb/check.py",), ("pcb/check_jlc.py",),
    ("bambu/build.py", "--verify-only"), ("bambu/solder.py", "--verify-only"),
)
EXTRA = (
    "hardware/pcb/HMI-04.kicad_pcb", "hardware/pcb/wiring.csv",
    "hardware/preview/AB04-gaps.csv", "production/assembly/AB04-3D.html",
    "production/assembly/EVA-fit.svg", "production/assembly/SMA-fit.svg",
    "production/pcb/AB-04-1to1.svg",
)


def build(base):
    for script in GENERATORS:
        run([sys.executable, base / "hardware" / script], cwd=base, check=True)


def matches(a, b):
    if not a.is_file() or not b.is_file():
        return False
    if a.suffix == ".3mf":
        # Repacking the faceplate changes ZIP member timestamps.
        with ZipFile(a) as left, ZipFile(b) as right:
            return (left.namelist() == right.namelist() and
                    all(left.read(p) == right.read(p) for p in left.namelist()))
    return a.read_bytes() == b.read_bytes()


def check(base):
    copytree(ROOT / "hardware", base / "hardware",
             ignore=ignore_patterns("__pycache__", "parts", "*.glb", ".DS_Store"))
    copytree(ROOT / "production", base / "production")
    for name in EXTRA:
        (base / name).unlink(missing_ok=True)
    build(base)
    for script, *args in CHECKS:
        run([sys.executable, base / "hardware" / script, *args], cwd=base, check=True)
    outputs = {Path(p) for p in EXTRA}
    for tree in (base, ROOT):
        outputs.update(p.relative_to(tree) for p in (tree / "hardware/parts").rglob("*")
                       if p.suffix in (".svg", ".stl", ".3mf"))
    different = [str(p) for p in sorted(outputs) if not matches(base / p, ROOT / p)]
    if different:
        raise SystemExit("Review rebuilt files\n" + "\n".join(different))
    print(f"Verified {len(outputs)} regenerated files against the working tree")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--write", action="store_true",
                        help="overwrite generated CAD, templates and viewer in this checkout")
    if not __debug__:
        parser.error("Checks require Python assertions. Run without -O.")
    if parser.parse_args().write:
        build(ROOT)
    else:
        with TemporaryDirectory(prefix="ab04-") as temp:
            check(Path(temp))
