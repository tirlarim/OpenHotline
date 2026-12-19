"""Stage the files collected by the GMX loaders and encode portable textures."""

import argparse
from concurrent.futures import ThreadPoolExecutor
import hashlib
from pathlib import Path
import shutil
import struct
import subprocess
import tempfile


def relative_asset_path(value):
    path = Path(value)
    if path.is_absolute() or ".." in path.parts or not path.parts:
        raise ValueError(f"Invalid asset path: {value}")
    return path


def can_encode(source):
    if source.suffix != ".png":
        return False
    with source.open("rb") as image:
        header = image.read(26)
    if len(header) != 26 or header[:16] != b"\x89PNG\r\n\x1a\n\x00\x00\x00\x0dIHDR":
        raise ValueError(f"Invalid PNG header: {source}")
    width, height, depth, channels = struct.unpack(">IIBB", header[16:])
    return width > 0 and height > 0 and width % 4 == 0 and height % 4 == 0 and depth == 8 and channels == 6


def stage_asset(source, destination, relative, keep_exact, encoder, cache, encoder_key):
    original = source / relative
    if keep_exact or not encoder or not can_encode(original):
        output = destination / relative
        output.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(original, output)
        return relative

    relative_output = relative.with_suffix(".ktx2")
    output = destination / relative_output
    digest = hashlib.sha256(encoder_key + original.read_bytes()).hexdigest()
    cached = cache / f"{digest}.ktx2"
    if not cached.is_file():
        with tempfile.TemporaryDirectory(dir=cache) as temp:
            pending = Path(temp) / output.name
            command = [
                str(encoder), "create", "--format", "R8G8B8A8_UNORM",
                # Match the renderer's existing BGRA8Unorm sampling and premultiplied blend.
                "--assign-tf", "linear", "--premultiply-alpha",
                "--encode", "uastc", "--uastc-quality", "4", "--zstd", "9",
                "--threads", "1", str(original), str(pending),
            ]
            subprocess.run(command, check=True)
            pending.replace(cached)
    output.parent.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(cached, output)
    return relative_output


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("selection", type=Path)
    parser.add_argument("manifest", type=Path)
    parser.add_argument("--ktx", type=Path)
    args = parser.parse_args()

    references = args.selection.read_text(encoding="utf-8").splitlines()
    destination = args.manifest.parent
    cache = args.selection.with_suffix(".texture-cache")
    encoder_key = b""
    if args.ktx:
        cache.mkdir(parents=True, exist_ok=True)
        encoder_key = hashlib.sha256(args.ktx.read_bytes() + Path(__file__).read_bytes()).digest()

    with tempfile.TemporaryDirectory(dir=args.selection.parent) as staging:
        staging = Path(staging)
        pending = staging / "Game"
        pending.mkdir()

        def stage(entry):
            usage, name = entry.split("\t", 1)
            return stage_asset(args.source, pending, relative_asset_path(name), usage == "exact", args.ktx, cache, encoder_key)

        with ThreadPoolExecutor(max_workers=8) as workers:
            staged = sorted(workers.map(stage, references))
        (pending / args.manifest.name).write_text("".join(f"{path.as_posix()}\n" for path in staged), encoding="utf-8")

        # Keep the current bundle intact until all the inputs have been staged successfully.
        destination.parent.mkdir(parents=True, exist_ok=True)
        previous = staging / "PreviousGame"
        if destination.exists():
            destination.rename(previous)
        try:
            pending.rename(destination)
        except OSError:
            if previous.exists():
                previous.rename(destination)
            raise


if __name__ == "__main__":
    main()
