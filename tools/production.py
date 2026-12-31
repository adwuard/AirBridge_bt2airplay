"""Build the offline AB-04 manufacturing handoff, or validate it without writing."""
import argparse
import hashlib
import io
import posixpath
import re
import stat
from html.parser import HTMLParser
from pathlib import Path
from tempfile import NamedTemporaryFile
from urllib.parse import unquote, urlsplit
from zipfile import BadZipFile, ZipFile, ZipInfo

ROOT = Path(__file__).resolve().parents[1]
OUTPUT = ROOT / "outputs/AB04-production.zip"
FILES = (
    "README.md", "BOM.xlsx", "BOM.html",
    "pcb/HMI-04-JLC-Gerber.zip", "pcb/AB-04-1to1.svg",
    "print/AB04-P2S-AMS-White.3mf", "print/AB04-P2S.3mf", "print/AB04-Solder.3mf",
    "assembly/AB04-3D.html", "assembly/AB04-Solder.html",
    "assembly/jig-load.png", "assembly/jig-flip.png", "assembly/jig-top.png",
    "assembly/EVA-fit.svg", "assembly/SMA-fit.svg", "assembly/AB04-section.png",
)


def check_link(source, link, external=False):
    url = urlsplit(link)
    if url.scheme == "data" or (external and url.scheme in ("http", "https")):
        return
    path = unquote(url.path)
    target = posixpath.normpath(posixpath.join(posixpath.dirname(source), path))
    if url.scheme or url.netloc or (path and target not in FILES):
        raise ValueError(f"{source}: unavailable offline link {link}")


class Assets(HTMLParser):
    def __init__(self, source):
        super().__init__()
        self.source = source

    def handle_starttag(self, tag, attrs):
        for key, value in attrs:
            if value and key in ("src", "href", "xlink:href", "poster", "data"):
                check_link(self.source, value, external=tag == "a")


def inspect_zip(archive):
    names = archive.namelist()
    if not names or len(names) != len(set(names)):
        raise ValueError("Empty ZIP or duplicate entry")
    for entry in archive.infolist():
        name = entry.filename
        if (stat.S_ISLNK(entry.external_attr >> 16) or name.startswith("/") or
                ".." in name.split("/") or "\\" in name or ":" in name):
            raise ValueError(f"Unsafe ZIP entry: {name}")
    bad = archive.testzip()
    if bad:
        raise ValueError(f"CRC error in {bad}")


def inputs():
    files = {}
    for name in FILES:
        path = ROOT / "production" / name
        if any(p.is_symlink() for p in (path, path.parent, ROOT / "production")):
            raise ValueError(f"Symlink in production path: {name}")
        if not path.is_file() or not path.stat().st_size:
            raise ValueError(f"Missing or empty: {name}")
        data = files[name] = path.read_bytes()
        if path.suffix in (".zip", ".3mf", ".xlsx"):
            with ZipFile(io.BytesIO(data)) as archive:
                inspect_zip(archive)
        elif path.suffix in (".html", ".svg", ".md"):
            text = data.decode("utf-8")
            parser = Assets(name)
            parser.feed(text)
            parser.close()
            if name == "README.md":
                for img, link in re.findall(r"(!?)\[[^\]]*\]\(<?([^\s)>]+)", text):
                    check_link(name, link, external=not img)
    files["SHA256SUMS"] = "".join(
        f"{hashlib.sha256(data).hexdigest()}  {name}\n" for name, data in files.items()
    ).encode()
    return files


def verify(path, files):
    with ZipFile(path) as archive:
        inspect_zip(archive)
        if archive.namelist() != ["AB04/" + name for name in files]:
            raise ValueError("Unexpected archive contents")
        for name, data in files.items():
            if archive.read("AB04/" + name) != data:
                raise ValueError(f"Outdated or modified archive entry: {name}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true", help="check sources and any existing ZIP")
    args = parser.parse_args()
    if OUTPUT.parent.is_symlink() or OUTPUT.is_symlink():
        raise ValueError("Output must not be a symlink")
    files = inputs()
    if args.check:
        if OUTPUT.exists():
            verify(OUTPUT, files)
    else:
        OUTPUT.parent.mkdir(exist_ok=True)
        with NamedTemporaryFile(dir=OUTPUT.parent, delete=False) as tmp:
            path = Path(tmp.name)
        try:
            with ZipFile(path, "w") as archive:
                for name, data in files.items():
                    # Stored bytes and a fixed DOS epoch avoid host-specific metadata.
                    entry = ZipInfo("AB04/" + name, (1980, 1, 1, 0, 0, 0))
                    entry.create_system = 3
                    entry.external_attr = 0o100644 << 16
                    archive.writestr(entry, data)
            verify(path, files)
            path.replace(OUTPUT)
        finally:
            path.unlink(missing_ok=True)
    print(f"Verified {len(FILES)} files" + (f" and {OUTPUT.name}" if OUTPUT.exists() else ""))


if __name__ == "__main__":
    try:
        main()
    except (BadZipFile, ValueError, OSError) as error:
        raise SystemExit(str(error))
