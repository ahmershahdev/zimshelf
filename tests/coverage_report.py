# SPDX-License-Identifier: GPL-3.0-or-later
import json
from pathlib import Path
import subprocess
import sys


def primary_sources(root, build):
    expected = set((root / "src").glob("*.cpp"))
    for notes in sorted(build.rglob("*.cpp.gcno")):
        if notes.parent.name != "src":
            continue
        result = subprocess.run(
            ["gcov", "--json-format", "--stdout", "--branch-probabilities", str(notes)],
            check=True, capture_output=True, text=True
        )
        report = json.loads(result.stdout)
        for entry in report["files"]:
            path = (Path(report["current_working_directory"]) / entry["file"]).resolve()
            if path in expected:
                expected.remove(path)
                yield path.relative_to(root), entry["lines"]
    if expected:
        raise ValueError(f"Missing coverage instrumentation for {', '.join(sorted(p.name for p in expected))}")


def ratio(count, total):
    return f"{count}/{total} ({count * 100 / total:.1f}%)" if total else "n/a"


if __name__ == "__main__":
    root, build = (Path(arg).resolve() for arg in sys.argv[1:])
    hit_lines = total_lines = hit_branches = total_branches = 0
    for path, lines in primary_sources(root, build):
        branches = [branch for line in lines for branch in line["branches"]]
        line_hits = sum(line["count"] > 0 for line in lines)
        branch_hits = sum(branch["count"] > 0 for branch in branches)
        print(f"{path} lines {ratio(line_hits, len(lines))}, branches {ratio(branch_hits, len(branches))}")
        hit_lines += line_hits
        total_lines += len(lines)
        hit_branches += branch_hits
        total_branches += len(branches)
    print(f"Total lines {ratio(hit_lines, total_lines)}, branches {ratio(hit_branches, total_branches)}")
