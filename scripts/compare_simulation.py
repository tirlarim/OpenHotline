#!/usr/bin/env python3
"""Check that the game still plays the same after a change of the code.

Builds the code of a commit beside the working tree, plays all tests in both versions and compares every step: the player,
the enemies, the view, the interface, the pictures, the lights, the music of the room and the random numbers. Run it after a
change that must not change the game:

    scripts/compare_simulation.py            # the working tree and the last commit
    scripts/compare_simulation.py master~3   # the working tree and an older commit
    scripts/compare_simulation.py --tests 'ShowdownTest.*'

The tests play four times: as they are, with a moving mouse, with a locked aim and a further look on top, and with a player who
cannot die on top of that. Their own checks do not count here. The comparison does not see the full-screen scenes, the menus and
how the music fades between two rooms: only the tests themselves check them. The exit code is 0 for the same game, 1 for another
one and 2 for an error.

The other version stays in cmake-build-simulation, so the next run builds only what differs. To delete it:
git worktree remove --force cmake-build-simulation/base
"""

import argparse
from concurrent.futures import ThreadPoolExecutor
import os
from pathlib import Path
import shutil
import struct
import subprocess
import sys

REPOSITORY = Path(__file__).resolve().parent.parent
WORKSPACE = REPOSITORY / "cmake-build-simulation"
RECORDER = "tests/SimulationTrace.cpp"
INPUTS = ("as it is", "moving mouse", "locked aim", "invulnerable")
SHOWN = 20


class CompareError(Exception):
    pass


class Trace:
    """The steps of one test. Every step is a row of 64-bit numbers."""

    def __init__(self, data):
        names, rooms, self.rows = data.split(b"\n", 2)
        self.columns = names.decode().split()
        self.rooms = {int(number): name for number, name in (pair.split("=") for pair in rooms.decode().split())}
        self.size = 8 * len(self.columns)
        # A test that was stopped may leave a part of a row.
        self.steps = len(self.rows) // self.size

    def row(self, step):
        return dict(zip(self.columns, struct.unpack_from(f"<{len(self.columns)}Q", self.rows, step * self.size)))

    def room(self, step):
        number = self.row(step)["room"]
        return self.rooms.get(number, f"room {number}")

    def place(self, step):
        return struct.unpack("<ff", struct.pack("<Q", self.row(step)["place"]))


def first_difference(before, after):
    """Return the first step that differs, or None."""
    size = before.size
    low, high = 0, min(before.steps, after.steps)
    if before.rows[:high * size] == after.rows[:high * size]:
        return None
    while high - low > 1:
        middle = (low + high) // 2
        if before.rows[low * size:middle * size] == after.rows[low * size:middle * size]:
            low = middle
        else:
            high = middle
    return low


def describe(before, after, complete=True):
    """Return what differs between two traces in one line, or None. An incomplete trace may end anywhere."""
    if before.columns != after.columns:
        raise CompareError(f"The versions record different things. {RECORDER} has changed between them.")
    step = first_difference(before, after)
    if step is None:
        if before.steps == after.steps or not complete:
            return None
        return f"plays {after.steps} steps instead of {before.steps}"
    old, new = before.row(step), after.row(step)
    changed = [name for name in before.columns if old[name] != new[name]]
    line = f"step {step + 1} of {before.steps} in {before.room(step)}: {', '.join(changed)}"
    if "room" in changed:
        line += f"; now in {after.room(step)}"
    if "place" in changed:
        line += "; the player is at {:.2f}, {:.2f} instead of {:.2f}, {:.2f}".format(*after.place(step), *before.place(step))
    return line


def git(*arguments, directory=REPOSITORY):
    result = subprocess.run(["git", *arguments], cwd=directory, capture_output=True, text=True)
    if result.returncode:
        raise CompareError(result.stderr.strip())
    return result.stdout.strip()


def check_out(commit):
    """Put the files of the commit into a worktree of their own and return its directory."""
    base = WORKSPACE / "base"
    helpers = base / "external/cmake-helpers"
    if not git("ls-tree", "--name-only", commit, RECORDER):
        first = git("log", "--diff-filter=A", "--format=%h", "--", RECORDER).splitlines()
        raise CompareError(f"{commit[:7]} cannot record its steps. The oldest commit that can is {first[-1] if first else 'not there yet'}.")
    if not (base / ".git").exists():
        git("worktree", "prune")
        WORKSPACE.mkdir(exist_ok=True)
        git("worktree", "add", "--detach", str(base), commit)
    else:
        if helpers.is_symlink():
            helpers.unlink()
            helpers.mkdir()
        git("checkout", "--quiet", "--force", "--detach", commit, directory=base)
    # A worktree has no submodules, and this one only describes how to build.
    if not helpers.is_symlink():
        helpers.rmdir()
        helpers.symlink_to(REPOSITORY / "external/cmake-helpers")
    return base


def configure(base, preset):
    """Prepare the first build of the other version. It uses the libraries of the working tree and installs none."""
    if (base / f"cmake-build-{preset}/build.ninja").exists():
        return
    libraries = base / "vcpkg_installed"
    if not libraries.is_symlink():
        shutil.rmtree(libraries, ignore_errors=True)
        libraries.symlink_to(REPOSITORY / "vcpkg_installed")
    result = subprocess.run(["cmake", "--fresh", "--preset", preset, "-DVCPKG_MANIFEST_INSTALL=OFF"], cwd=base, capture_output=True, text=True)
    if result.returncode:
        raise CompareError(f"CMake cannot configure {base}.\n{result.stderr}")


def build(directory, preset):
    """Build everything, because some tests need the shaders, and return the program with the tests."""
    result = subprocess.run([directory / "scripts/build.sh", preset], cwd=directory, capture_output=True, text=True)
    if result.returncode:
        raise CompareError(f"{directory} does not build.\n{result.stdout}{result.stderr}")
    return directory / f"cmake-build-{preset}/metro_walk_test"


def list_tests(program, pattern):
    output = subprocess.run([program, "--gtest_list_tests", f"--gtest_filter={pattern}"], capture_output=True, text=True, check=True).stdout
    tests, suite = [], ""
    for line in output.splitlines():
        if line.startswith("  "):
            tests.append(suite + line.split()[0])
        elif line.split("#")[0].strip().endswith("."):
            suite = line.split()[0]
    return tests


def trace_path(directory, test, number):
    return directory / f"{test.replace('/', '_')}-{number}"


def record(program, tests, directory, limit):
    """Play the tests in all ways and return the runs that took too long."""
    shutil.rmtree(directory, ignore_errors=True)
    directory.mkdir(parents=True)

    def play(run):
        test, number = run
        environment = os.environ | {"OPENHOTLINE_TRACE": str(trace_path(directory, test, number)), "OPENHOTLINE_TRACE_INPUT": str(number)}
        try:
            # A test may fail or even crash with another input. Its steps until then still count.
            subprocess.run([program, f"--gtest_filter={test}"], env=environment, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=limit)
        except subprocess.TimeoutExpired:
            return run
        return None

    with ThreadPoolExecutor(os.cpu_count()) as pool:
        return {run for run in pool.map(play, [(test, number) for test in tests for number in range(len(INPUTS))]) if run}


def compare(before, after, tests, stopped):
    """Print the differences and return their number and the number of compared steps."""
    differences = steps = 0
    for test in tests:
        for number, name in enumerate(INPUTS):
            old, new = (Trace(trace_path(directory, test, number).read_bytes()) for directory in (before, after))
            steps += min(old.steps, new.steps)
            line = describe(old, new, (test, number) not in stopped)
            if not line:
                continue
            differences += 1
            if differences <= SHOWN:
                print(f"{test} ({name}): {line}")
    if differences > SHOWN:
        print(f"... and {differences - SHOWN} more")
    return differences, steps


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("commit", nargs="?", default="HEAD", help="the version that plays right, HEAD by default")
    parser.add_argument("--tests", default="*", metavar="FILTER", help="only these tests, as in --gtest_filter")
    parser.add_argument("--preset", default="release-arm64-apple", help="the CMake preset of both builds")
    parser.add_argument("--limit", type=float, default=60, metavar="SECONDS", help="stop a test after this time and compare what it has played")
    args = parser.parse_args()
    try:
        try:
            commit = git("rev-parse", "--verify", f"{args.commit}^{{commit}}")
        except CompareError:
            raise CompareError(f"There is no commit {args.commit}") from None
        base = check_out(commit)
        if (base / RECORDER).read_bytes() != (REPOSITORY / RECORDER).read_bytes():
            print(f"note: {RECORDER} differs between the versions, so a difference may come from it")
        if (base / "vcpkg.json").read_bytes() != (REPOSITORY / "vcpkg.json").read_bytes():
            print("note: the versions ask for different libraries, and both get those of the working tree")
        print(f"Building {commit[:7]} and the working tree", flush=True)
        configure(base, args.preset)
        programs = build(base, args.preset), build(REPOSITORY, args.preset)
        before, after = (list_tests(program, args.tests) for program in programs)
        tests = [test for test in after if test in set(before)]
        if not tests:
            raise CompareError(f"No test of both versions fits {args.tests}")
        if alone := set(before) ^ set(after):
            print(f"note: {len(alone)} tests exist only in one version: {', '.join(sorted(alone)[:5])}{' ...' if len(alone) > 5 else ''}")
        print(f"Playing {len(tests)} tests in {len(INPUTS)} ways", flush=True)
        traces = WORKSPACE / "traces/before", WORKSPACE / "traces/after"
        stopped = set().union(*(record(program, tests, directory, args.limit) for program, directory in zip(programs, traces)))
        differences, steps = compare(*traces, tests, stopped)
        if not steps:
            raise CompareError("The tests have not made a single step. Are the game resources there?")
    except CompareError as error:
        print(f"error: {error}", file=sys.stderr)
        sys.exit(2)
    if stopped:
        print(f"note: {len(stopped)} runs were stopped after {args.limit:g} seconds and compared until then")
    if differences:
        print(f"DIFFERENT: {differences} of {len(tests) * len(INPUTS)} runs, {steps:,} steps compared")
        sys.exit(1)
    print(f"SAME: {steps:,} steps")


if __name__ == "__main__":
    main()
