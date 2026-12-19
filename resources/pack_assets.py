"""Stage the files collected by the GMX loaders and pack the images as lossless KTX2 textures."""

import argparse
from concurrent.futures import ThreadPoolExecutor
import hashlib
from pathlib import Path
import shutil
import subprocess
import tempfile


def relative_asset_path(value):
    path = Path(value)
    if path.is_absolute() or ".." in path.parts or not path.parts:
        raise ValueError(f"Invalid asset path: {value}")
    return path


def stage_asset(source, destination, relative, encoder, cache, encoder_key):
    original = source / relative
    if relative.suffix != ".png":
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
                # Keep the values of the PNG file. The renderer blends premultiplied colors.
                "--assign-tf", "linear", "--premultiply-alpha", "--zlib", "9",
                str(original), str(pending),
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
    parser.add_argument("catalog", type=Path)
    parser.add_argument("manifest", type=Path)
    parser.add_argument("ktx", type=Path)
    args = parser.parse_args()

    references = args.selection.read_text(encoding="utf-8").splitlines()
    destination = args.manifest.parent
    cache = args.selection.with_suffix(".texture-cache")
    cache.mkdir(parents=True, exist_ok=True)
    encoder_key = hashlib.sha256(args.ktx.read_bytes() + Path(__file__).read_bytes()).digest()

    with tempfile.TemporaryDirectory(dir=args.selection.parent) as staging:
        staging = Path(staging)
        pending = staging / "Game"
        pending.mkdir()

        def stage(name):
            return stage_asset(args.source, pending, relative_asset_path(name), args.ktx, cache, encoder_key)

        with ThreadPoolExecutor(max_workers=8) as workers:
            staged = sorted(workers.map(stage, references))
        shutil.copyfile(args.catalog, pending / args.catalog.name)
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
