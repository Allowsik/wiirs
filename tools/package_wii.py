import argparse
from pathlib import Path, PurePosixPath
import re
import shutil
import struct
import tempfile
import xml.etree.ElementTree as ET
import zipfile


def check_dol(path):
    size = path.stat().st_size
    with path.open("rb") as source:
        header = source.read(256)
    if len(header) != 256:
        raise ValueError("boot.dol has an incomplete header")
    words = struct.unpack_from(">57I", header)
    sections = list(zip(words[:18], words[18:36], words[36:54]))
    for offset, _, length in sections:
        if length and (offset < 256 or offset + length > size):
            raise ValueError("boot.dol contains a section outside the file")
    entry = words[56]
    if not any(address <= entry < address + length for _, address, length in sections[:7]):
        raise ValueError("boot.dol entry point lies outside its executable sections")


def app_files(app, includes):
    names = {"boot.dol"}
    names.update(name for name in ("meta.xml", "icon.png") if (app / name).is_file())
    for name in includes:
        path = PurePosixPath(name)
        if path.is_absolute() or ".." in path.parts or ":" in name or "\\" in name:
            raise ValueError(f"Expected a relative ZIP path, got {name!r}")
        names.add(path.as_posix())
    result = {}
    seen = set()
    for name in sorted(names):
        source = (app / name).resolve(strict=True)
        if not source.is_relative_to(app) or not source.is_file():
            raise ValueError(f"Expected a file inside the app folder, got {name!r}")
        if name.casefold() in seen:
            raise ValueError(f"Conflicting file name on FAT: {name!r}")
        seen.add(name.casefold())
        result[name] = source
    if "meta.xml" in result and ET.parse(result["meta.xml"]).getroot().tag != "app":
        raise ValueError("meta.xml must have an <app> root element")
    check_dol(result["boot.dol"])
    return result


def main():
    parser = argparse.ArgumentParser(description="Build a Wii Homebrew Channel ZIP.")
    parser.add_argument("app", type=Path, help="directory containing boot.dol")
    parser.add_argument("output", type=Path)
    parser.add_argument("--include", action="append", default=[], metavar="RELATIVE_FILE")
    parser.add_argument("--overwrite", action="store_true")
    args = parser.parse_args()
    temporary = None
    try:
        if not re.fullmatch(r"[a-z0-9][a-z0-9_-]*", args.app.name, re.IGNORECASE | re.ASCII):
            raise ValueError("Choose an app folder name such as my-app")
        if args.output.suffix.lower() != ".zip":
            raise ValueError("Output must be a .zip file")
        if args.output.exists() and not args.overwrite:
            raise FileExistsError(f"{args.output} already exists. Use --overwrite to replace it.")
        files = app_files(args.app.resolve(), args.include)
        if args.output.resolve() in files.values():
            raise ValueError("Output would overwrite an input file")
        with tempfile.NamedTemporaryFile(dir=args.output.parent, suffix=".zip", delete=False) as handle:
            temporary = Path(handle.name)
            with zipfile.ZipFile(handle, "w", zipfile.ZIP_DEFLATED) as archive:
                for name, source in files.items():
                    archive.write(source, f"apps/{args.app.name}/{name}")
        with zipfile.ZipFile(temporary) as archive:
            corrupt = archive.testzip()
            if corrupt:
                raise ValueError(f"Invalid ZIP entry: {corrupt}")
        if args.overwrite:
            temporary.replace(args.output)
        else:
            with args.output.open("xb") as target, temporary.open("rb") as source:
                shutil.copyfileobj(source, target)
        print(args.output)
    except (OSError, ValueError, ET.ParseError, zipfile.BadZipFile) as error:
        parser.exit(1, f"{error}\n")
    finally:
        if temporary is not None:
            temporary.unlink(missing_ok=True)


if __name__ == "__main__":
    main()
