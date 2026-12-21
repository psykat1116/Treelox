#!/usr/bin/env python3
"""Run every tests/**/*.lox file through the interpreter and check the result.

Each test states what it expects in comments:

    // expect: <line>       one line of stdout, in order
    // error: <line>        one line of stderr, in order
    // exit: <code>         expected exit code (default 0)
    // command: <command>   tokenize, parse, evaluate or run (default run)

Usage: run_tests.py <path-to-lox-binary> [filter]
A filter keeps only the tests whose path contains it.
"""

import pathlib
import re
import subprocess
import sys

DIRECTIVE = re.compile(r"//\s*(expect|error|exit|command):\s?(.*)$")


def load_expectations(path):
    expected = {"expect": [], "error": [], "exit": 0, "command": "run"}
    for line in path.read_text().splitlines():
        match = DIRECTIVE.search(line)
        if not match:
            continue
        key, value = match.groups()
        if key in ("expect", "error"):
            expected[key].append(value)
        elif key == "exit":
            expected["exit"] = int(value)
        else:
            expected["command"] = value.strip()
    return expected


def run_test(binary, path):
    expected = load_expectations(path)
    result = subprocess.run(
        [binary, expected["command"], str(path)],
        capture_output=True, text=True, timeout=30,
    )
    problems = []
    stdout = result.stdout.splitlines()
    stderr = result.stderr.splitlines()
    if stdout != expected["expect"]:
        problems.append(f"stdout\n  expected: {expected['expect']}\n  actual:   {stdout}")
    if stderr != expected["error"]:
        problems.append(f"stderr\n  expected: {expected['error']}\n  actual:   {stderr}")
    if result.returncode != expected["exit"]:
        problems.append(f"exit code: expected {expected['exit']}, got {result.returncode}")
    return problems


def main():
    if len(sys.argv) < 2:
        print(__doc__)
        return 2
    binary = str(pathlib.Path(sys.argv[1]).resolve())
    name_filter = sys.argv[2] if len(sys.argv) > 2 else ""
    root = pathlib.Path(__file__).parent
    tests = sorted(p for p in root.rglob("*.lox") if name_filter in str(p))

    failed = 0
    for path in tests:
        problems = run_test(binary, path)
        if problems:
            failed += 1
            print(f"FAIL {path.relative_to(root)}")
            for problem in problems:
                print("  " + problem.replace("\n", "\n  "))
    print(f"{len(tests) - failed} passed, {failed} failed, {len(tests)} total")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
