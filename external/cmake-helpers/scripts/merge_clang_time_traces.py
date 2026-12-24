#!/usr/bin/env python3
from __future__ import annotations

import argparse
import json
import shutil
import subprocess
import sys
import tempfile
from dataclasses import dataclass
from pathlib import Path
from typing import Any


IGNORED_JSON_NAMES = {"CXXDependInfo.json", "CXXModules.json"}
DEFAULT_MAX_IDLE_GAP_SECONDS = 30.0


@dataclass(frozen=True)
class TraceInput:
    path: Path
    label: str
    beginning_us: int
    end_us: int


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(
        description="Merge Clang -ftime-trace JSON files into a chronological Perfetto trace."
    )
    parser.add_argument("input_dir", type=Path, help="Directory containing Clang -ftime-trace JSON files")
    parser.add_argument("--output", "-o", type=Path, required=True, help="Output Chrome JSON trace")
    parser.add_argument(
        "--max-idle-gap-seconds",
        type=float,
        default=DEFAULT_MAX_IDLE_GAP_SECONDS,
        help=(
            "Reject inputs with a larger uncovered compiler gap, which usually means that traces "
            f"from different builds were mixed (default: {DEFAULT_MAX_IDLE_GAP_SECONDS:g})"
        ),
    )
    return parser.parse_args()


def load_json(path: Path) -> dict[str, Any]:
    try:
        document = json.loads(path.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError) as exc:
        raise RuntimeError(f"Cannot read Clang trace '{path}': {exc}") from exc
    if not isinstance(document, dict):
        raise RuntimeError(f"Clang trace root must be an object: {path}")
    return document


def require_integer(value: Any, description: str, path: Path) -> int:
    if isinstance(value, bool) or not isinstance(value, (int, float)):
        raise RuntimeError(f"{description} must be numeric in '{path}'")
    return int(value)


def trace_end_us(document: dict[str, Any], beginning_us: int, path: Path) -> int:
    events = document.get("traceEvents")
    if not isinstance(events, list):
        raise RuntimeError(f"traceEvents must be an array in '{path}'")

    compiler_ends: list[int] = []
    event_ends: list[int] = []
    for event in events:
        if not isinstance(event, dict) or event.get("ph") == "M":
            continue
        timestamp = require_integer(event.get("ts"), "event timestamp", path)
        duration = require_integer(event.get("dur", 0), "event duration", path)
        event_end = timestamp + duration
        event_ends.append(event_end)
        if event.get("name") == "ExecuteCompiler":
            compiler_ends.append(event_end)

    relative_end = max(compiler_ends or event_ends, default=0)
    return beginning_us + relative_end


def discover_inputs(input_dir: Path, output: Path) -> list[TraceInput]:
    output = output.resolve()
    candidates = sorted(
        path
        for path in input_dir.rglob("*.json")
        if path.is_file() and path.name not in IGNORED_JSON_NAMES and path.resolve() != output
    )
    if not candidates:
        raise RuntimeError(f"No Clang -ftime-trace JSON files found below '{input_dir}'")

    inputs: list[TraceInput] = []
    for path in candidates:
        document = load_json(path)
        beginning_us = require_integer(document.get("beginningOfTime"), "beginningOfTime", path)
        label = path.relative_to(input_dir).as_posix().removesuffix(".json")
        inputs.append(
            TraceInput(
                path=path,
                label=label,
                beginning_us=beginning_us,
                end_us=trace_end_us(document, beginning_us, path),
            )
        )

    return sorted(inputs, key=lambda item: (item.beginning_us, item.label))


def validate_single_session(inputs: list[TraceInput], max_idle_gap_seconds: float) -> tuple[int, int]:
    if max_idle_gap_seconds < 0:
        raise RuntimeError("--max-idle-gap-seconds cannot be negative")

    beginning_us = inputs[0].beginning_us
    active_end_us = inputs[0].end_us
    maximum_gap_us = 0
    for item in inputs[1:]:
        gap_us = item.beginning_us - active_end_us
        maximum_gap_us = max(maximum_gap_us, gap_us)
        if gap_us > max_idle_gap_seconds * 1_000_000:
            raise RuntimeError(
                f"Detected an uncovered compiler gap of {gap_us / 1_000_000:.3f}s before "
                f"'{item.label}'. The directory probably contains traces from different builds. "
                "Move the stale JSON files to Trash, perform one clean build, and merge again."
            )
        active_end_us = max(active_end_us, item.end_us)

    return active_end_us - beginning_us, maximum_gap_us


def merge_events(inputs: list[TraceInput]) -> tuple[list[dict[str, Any]], int, int]:
    beginning_us = inputs[0].beginning_us
    metadata_events: list[dict[str, Any]] = []
    timed_events: list[tuple[int, int, int, dict[str, Any]]] = []
    removed_metadata = 0
    removed_totals = 0

    for sort_index, item in enumerate(inputs, start=1):
        offset_us = item.beginning_us - beginning_us
        process_name = f"{sort_index:04d} {item.label}"
        metadata_events.extend(
            [
                {
                    "pid": sort_index,
                    "tid": 1,
                    "ts": 0,
                    "ph": "M",
                    "name": "process_name",
                    "args": {"name": process_name},
                },
                {
                    "pid": sort_index,
                    "ts": 0,
                    "ph": "M",
                    "name": "process_sort_index",
                    "args": {"sort_index": sort_index},
                },
                {
                    "pid": sort_index,
                    "tid": 1,
                    "ts": 0,
                    "ph": "M",
                    "name": "thread_name",
                    "args": {"name": "clang frontend"},
                },
                {
                    "pid": sort_index,
                    "tid": 1,
                    "ts": 0,
                    "ph": "M",
                    "name": "thread_sort_index",
                    "args": {"sort_index": 0},
                },
            ]
        )

        document = load_json(item.path)
        events = document["traceEvents"]
        for source_order, source_event in enumerate(events):
            if not isinstance(source_event, dict):
                raise RuntimeError(f"traceEvents contains a non-object in '{item.path}'")
            if source_event.get("ph") == "M":
                removed_metadata += 1
                continue
            name = source_event.get("name")
            if isinstance(name, str) and name.startswith("Total "):
                removed_totals += 1
                continue

            timestamp_us = require_integer(source_event.get("ts"), "event timestamp", item.path) + offset_us
            event = dict(source_event)
            event["pid"] = sort_index
            event["tid"] = 1
            event["ts"] = timestamp_us
            timed_events.append((timestamp_us, sort_index, source_order, event))

    timed_events.sort(key=lambda item: (item[0], item[1], item[2]))
    return metadata_events + [item[3] for item in timed_events], removed_metadata, removed_totals


def trash_file(path: Path) -> None:
    trash = shutil.which("trash")
    if trash is None:
        raise RuntimeError(f"Cannot replace '{path}': the trash CLI is not installed")
    subprocess.run([trash, str(path)], check=True)


def write_trace(output: Path, trace_events: list[dict[str, Any]]) -> None:
    output.parent.mkdir(parents=True, exist_ok=True)
    temporary_path: Path | None = None
    try:
        with tempfile.NamedTemporaryFile(
            mode="w",
            encoding="utf-8",
            dir=output.parent,
            prefix=f".{output.stem}.",
            suffix=".tmp",
            delete=False,
        ) as temporary:
            temporary_path = Path(temporary.name)
            json.dump(
                {"traceEvents": trace_events, "displayTimeUnit": "ms"},
                temporary,
                ensure_ascii=False,
                separators=(",", ":"),
            )
            temporary.write("\n")

        temporary_path.chmod(0o644)
        if output.exists():
            trash_file(output)
        temporary_path.replace(output)
        temporary_path = None
    finally:
        if temporary_path is not None and temporary_path.exists():
            trash_file(temporary_path)


def main() -> int:
    args = parse_args()
    input_dir = args.input_dir.resolve()
    output = args.output.resolve()
    if not input_dir.is_dir():
        raise RuntimeError(f"Input directory does not exist: {input_dir}")

    inputs = discover_inputs(input_dir, output)
    duration_us, maximum_gap_us = validate_single_session(inputs, args.max_idle_gap_seconds)
    trace_events, removed_metadata, removed_totals = merge_events(inputs)
    write_trace(output, trace_events)

    print(f"Translation units : {len(inputs)}")
    print(f"Timeline          : {duration_us / 1_000_000:.3f}s")
    print(f"Maximum idle gap  : {maximum_gap_us / 1_000_000:.3f}s")
    print(f"Removed metadata  : {removed_metadata}")
    print(f"Removed totals    : {removed_totals}")
    print(f"Output            : {output}")
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (RuntimeError, subprocess.CalledProcessError) as exc:
        print(f"merge_clang_time_traces failed: {exc}", file=sys.stderr)
        raise SystemExit(1)
