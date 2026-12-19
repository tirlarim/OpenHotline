"""Put the baked JSON files and the media files that they name into the app bundle."""

import argparse
from concurrent.futures import ThreadPoolExecutor
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import tempfile


def read_json(path):
    return json.loads(path.read_text(encoding="utf-8"))


def media(resources):
    """List the media files that the JSON files name."""
    for sprite in read_json(resources / "sprites.json")["sprites"]:
        for frame in range(sprite["frames"]):
            yield f"sprites/{sprite['name']}_{frame}.png"
    for font in read_json(resources / "fonts.json")["fonts"]:
        yield f"fonts/{font['name']}.png"
    sounds = read_json(resources / "sounds.json")
    for sound in sounds["sounds"]:
        yield f"sounds/{sound['name']}.wav"
    for track in sounds["music"]:
        yield f"music/{track}.ogg"
    rooms = [read_json(path) for path in sorted((resources / "rooms").glob("*.json"))]
    for tileset in sorted({layer["tileset"] for room in rooms for layer in room["tile_layers"] + room["backgrounds"]}):
        yield f"tilesets/{tileset}.png"


def encode(encoder, encoder_key, original, cache):
    """Return the lossless KTX2 file with the pixels of a PNG file."""
    digest = hashlib.sha256(encoder_key + original.read_bytes()).hexdigest()
    cached = cache / f"{digest}.ktx2"
    if not cached.is_file():
        with tempfile.TemporaryDirectory(dir=cache) as temporary:
            pending = Path(temporary) / "texture.ktx2"
            command = [
                str(encoder), "create", "--format", "R8G8B8A8_UNORM",
                # Keep the values of the PNG file. The renderer blends premultiplied colors.
                "--assign-tf", "linear", "--premultiply-alpha", "--zlib", "9",
                str(original), str(pending),
            ]
            subprocess.run(command, check=True)
            pending.replace(cached)
    return cached


def escape(path):
    """Write a path for a depfile."""
    return str(path).replace("$", "$$").replace(" ", "\\ ").replace("#", "\\#")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("resources", type=Path, help="the directory with the JSON and media files")
    parser.add_argument("baked", type=Path, help="the directory with the baked JSON files")
    parser.add_argument("game", type=Path, help="the directory in the app bundle")
    parser.add_argument("--ktx", type=Path, required=True)
    parser.add_argument("--cache", type=Path, required=True)
    parser.add_argument("--stamp", type=Path, required=True)
    parser.add_argument("--depfile", type=Path, required=True)
    args = parser.parse_args()

    files = list(media(args.resources))
    missing = [name for name in files if not (args.resources / name).is_file()]
    if missing:
        raise SystemExit(f"error: {len(missing)} media files are missing in {args.resources}, such as {missing[0]}. "
                         "Run scripts/import_gmx.py.")
    args.cache.mkdir(parents=True, exist_ok=True)
    encoder_key = hashlib.sha256(args.ktx.read_bytes() + Path(__file__).read_bytes()).digest()

    with tempfile.TemporaryDirectory(dir=args.cache.parent) as staging:
        pending = Path(staging) / "Game"
        # Name the files, because the baked directory keeps the output of JSON files that are gone.
        baked = [f"{kind}.bin" for kind in ("sprites", "objects", "fonts", "sounds")]
        baked += [f"rooms/{room.stem}.room" for room in (args.resources / "rooms").glob("*.json")]
        for name in baked:
            (pending / name).parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(args.baked / name, pending / name)

        def stage(name):
            source, output = args.resources / name, pending / name
            if source.suffix == ".png":
                source, output = encode(args.ktx, encoder_key, source, args.cache), output.with_suffix(".ktx2")
            output.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(source, output)

        with ThreadPoolExecutor(max_workers=8) as workers:
            list(workers.map(stage, files))

        # Keep the current bundle intact until everything is ready.
        args.game.parent.mkdir(parents=True, exist_ok=True)
        if args.game.exists():
            args.game.rename(Path(staging) / "PreviousGame")
        pending.rename(args.game)

    args.depfile.write_text(f"{escape(args.stamp)}: " + " ".join(escape(args.resources / name) for name in files) + "\n", encoding="utf-8")
    args.stamp.touch()


if __name__ == "__main__":
    main()
