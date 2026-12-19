"""Export editable JSON from source rooms without replacing existing edits."""

import argparse
import json
from pathlib import Path
import subprocess
import tempfile


def export_room(args, name):
    output = args.output / f"{name}.json"
    if output.exists():
        return
    with tempfile.TemporaryDirectory(dir=args.output) as temporary:
        temporary = Path(temporary)
        binary = temporary / f"{name}.room"
        subprocess.run([args.importer, args.source / "rooms" / f"{name}.room.gmx", binary], check=True)
        subprocess.run([args.flatc, "--json", "--strict-json", "-o", temporary, args.schema, "--", binary], check=True)
        document = json.loads((temporary / output.name).read_text(encoding="utf-8"))
        document = {"version": 1, **document}
        staged = temporary / "editable.json"
        staged.write_text(json.dumps(document, indent=2, ensure_ascii=False, allow_nan=False) + "\n", encoding="utf-8")
        try:
            output.hardlink_to(staged)
        except FileExistsError:
            pass


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("importer", type=Path)
    parser.add_argument("flatc", type=Path)
    parser.add_argument("schema", type=Path)
    parser.add_argument("source", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("rooms", nargs="+")
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    for name in args.rooms:
        export_room(args, name)


if __name__ == "__main__":
    main()
