#!/usr/bin/env python3
# Copyright (c) 2026 Daniel Joppi (https://github.com/swarm-routing)
# SPDX-License-Identifier: MIT OR GPL-2.0-only
"""The core microbenchmarks of a PR head against its base (#170).

Reads Google Benchmark JSON files (``--benchmark_out_format=json``) written by
the base build and by the head build on the same runner, takes the lowest CPU
time per benchmark over every repetition of every file of a side (other work on
the runner only ever adds time, so the median flagged the same program against
itself: swarm-routing/swarm-adapter-ns3#174), and prints the delta table as
Markdown. A benchmark more than ``--threshold`` percent
slower on the head gets a GitHub ``::warning::`` line (on stdout, which the
runner turns into an annotation). Report-only: the exit status is 0 whatever
the numbers, because shared runners are noisy; it is non-zero only when the
input cannot be read.

    bench_compare.py compare --base base-*.json --head head-*.json \\
        [--threshold 15] [--markdown delta.md] [--title TEXT] [--note TEXT]
    bench_compare.py --self-test

A benchmark only one side has is listed as ``new`` or ``removed``; its row
has no delta. One that failed (``SkipWithError``) is listed as failed, with a
warning, and is not compared. The ``bench`` job builds both sides with the
head's ``core/bench/``, so that a PR which only adds benchmarks compares equal
programs; when that does not compile on the base, each side has its own, and
``--note`` says so above the table.
"""

import argparse
import contextlib
import io
import json
import sys
import tempfile
from pathlib import Path

UNIT_NS = {"ns": 1.0, "us": 1e3, "ms": 1e6, "s": 1e9}


def load(paths):
    """The times, {benchmark name: [cpu ns, ...]} over every repetition of every
    file, and the failures, {benchmark name: message}. A benchmark that failed
    once (SkipWithError; the program still exits 0) has no time."""
    times, failed = {}, {}
    for path in paths:
        try:
            data = json.loads(Path(path).read_text())
        except (OSError, ValueError) as e:
            sys.exit(f"bench_compare: cannot read {path}: {e}")
        for b in data.get("benchmarks", []):
            name = b.get("run_name", b.get("name"))
            if b.get("error_occurred"):
                failed[name] = b.get("error_message", "no message")
                continue
            if b.get("run_type", "iteration") != "iteration":
                continue
            scale = UNIT_NS.get(b.get("time_unit", "ns"))
            if name is None or scale is None or "cpu_time" not in b:
                sys.exit(f"bench_compare: {path}: unreadable entry {b!r}")
            times.setdefault(name, []).append(float(b["cpu_time"]) * scale)
    return {n: t for n, t in times.items() if n not in failed}, failed


def fmt_ns(ns):
    if ns >= 1e6:
        return f"{ns / 1e6:.2f} ms"
    if ns >= 1e3:
        return f"{ns / 1e3:.2f} us"
    return f"{ns:.1f} ns"


def compare(base, head, threshold):
    """Rows (name, base ns|None, head ns|None, delta %|None, slower?) in name order."""
    rows = []
    for name in sorted(set(base) | set(head)):
        b = min(base[name]) if name in base else None
        h = min(head[name]) if name in head else None
        delta = (h / b - 1.0) * 100.0 if b and h is not None else None
        rows.append((name, b, h, delta, delta is not None and delta > threshold))
    return rows


def markdown(rows, threshold, title, nbase, nhead, failed=(), note=""):
    """`failed`: (side, name, message) of each benchmark that gave no time."""
    slower = [r[0] for r in rows if r[4]]
    out = [f"## {title}", ""]
    out.append(
        f"Lowest CPU time per operation over {nbase} base and {nhead} head sample(s) "
        f"per benchmark, same runner. Report-only; more than +{threshold:g} % is flagged."
    )
    out.append("")
    if note:
        out += [note, ""]
    if slower:
        out.append(
            f"**{len(slower)} slower than +{threshold:g} %:** "
            + ", ".join(f"`{n}`" for n in slower)
        )
    else:
        out.append(f"Nothing slower than +{threshold:g} %.")
    if failed:
        out += ["", f"**{len(failed)} failed, not compared:**", ""]
        out += [f"- `{name}` ({side}): {message}" for side, name, message in failed]
    out += ["", "| benchmark | base | head | delta | |", "|---|---:|---:|---:|---|"]
    for name, b, h, delta, flag in rows:
        if b is None:
            out.append(f"| `{name}` | | {fmt_ns(h)} | | new |")
        elif h is not None and delta is None:  # a zero base: no ratio
            out.append(f"| `{name}` | {fmt_ns(b)} | {fmt_ns(h)} | n/a | |")
        elif h is None:
            out.append(f"| `{name}` | {fmt_ns(b)} | | | removed |")
        else:
            out.append(
                f"| `{name}` | {fmt_ns(b)} | {fmt_ns(h)} | {delta:+.1f} % | {'slower' if flag else ''} |"
            )
    return "\n".join(out) + "\n"


def run_compare(args):
    base, base_failed = load(args.base)
    head, head_failed = load(args.head)
    if not head and not head_failed:
        sys.exit("bench_compare: no head benchmarks")
    failed = [("base", n, m) for n, m in sorted(base_failed.items())]
    failed += [("head", n, m) for n, m in sorted(head_failed.items())]
    # No row for a benchmark that failed on a side: it is neither new nor removed.
    skip = {n for _, n, _ in failed}
    rows = [r for r in compare(base, head, args.threshold) if r[0] not in skip]
    nbase = max((len(v) for v in base.values()), default=0)
    nhead = max((len(v) for v in head.values()), default=0)
    md = markdown(rows, args.threshold, args.title, nbase, nhead, failed, args.note)
    if args.markdown:
        Path(args.markdown).write_text(md)
    else:
        print(md, end="")
    for side, name, message in failed:
        print(f"::warning title=core benchmark failed::{name} ({side}): {message}")
    for name, b, h, delta, flag in rows:
        if flag:
            print(
                f"::warning title=core benchmark slower::{name}: {fmt_ns(b)} -> {fmt_ns(h)} "
                f"({delta:+.1f} %, threshold +{args.threshold:g} %)"
            )
    return 0


def self_test():
    def entry(name, cpu, unit="ns", rep=0, run_type="iteration"):
        return {
            "name": name,
            "run_name": name,
            "run_type": run_type,
            "repetition_index": rep,
            "cpu_time": cpu,
            "real_time": cpu,
            "time_unit": unit,
        }

    with tempfile.TemporaryDirectory() as d:
        dd = Path(d)

        def write(fname, entries):
            p = dd / fname
            p.write_text(json.dumps({"context": {}, "benchmarks": entries}))
            return str(p)

        base = [
            write(
                "base-1.json",
                [
                    entry("BM_A", 100),
                    entry("BM_A", 102, rep=1),
                    entry("BM_B", 1.0, "us"),
                    entry("BM_Gone", 5),
                    entry("BM_A_median", 1, run_type="aggregate"),
                ],
            ),
            write("base-2.json", [entry("BM_A", 98), entry("BM_B", 1000), entry("BM_Gone", 5)]),
        ]
        head = [
            write(
                "head-1.json",
                [
                    entry("BM_A", 120),
                    entry("BM_A", 121, rep=1),
                    entry("BM_B", 1100),
                    entry("BM_New", 7),
                ],
            ),
            write(
                "head-2.json", [entry("BM_A", 119), entry("BM_B", 1.1, "us"), entry("BM_New", 7)]
            ),
        ]
        (b, no_b), (h, no_h) = load(base), load(head)
        assert not no_b and not no_h, (no_b, no_h)
        assert sorted(b) == ["BM_A", "BM_B", "BM_Gone"], b
        assert b["BM_A"] == [100, 102, 98], "aggregates are skipped, every repetition kept"
        assert b["BM_B"] == [1000.0, 1000.0], "us is scaled to ns"
        rows = {r[0]: r for r in compare(b, h, 15.0)}
        assert rows["BM_A"][1] == 98 and rows["BM_A"][2] == 119, "the lowest of each side"
        assert abs(rows["BM_A"][3] - 2100 / 98) < 1e-9 and rows["BM_A"][4], "21 % is flagged"
        assert abs(rows["BM_B"][3] - 10.0) < 1e-6 and not rows["BM_B"][4], "10 % is under +15 %"
        assert rows["BM_New"][1] is None and rows["BM_New"][3] is None and not rows["BM_New"][4]
        assert rows["BM_Gone"][2] is None and not rows["BM_Gone"][4]
        md = markdown(list(rows.values()), 15.0, "T", 3, 3)
        assert "| `BM_A` | 98.0 ns | 119.0 ns | +21.4 % | slower |" in md, md
        assert "| `BM_B` | 1.00 us | 1.10 us | +10.0 % |  |" in md, md
        assert (
            "| `BM_New` | | 7.0 ns | | new |" in md and "| `BM_Gone` | 5.0 ns | | | removed |" in md
        )
        assert "**1 slower than +15 %:** `BM_A`" in md, md
        assert "Nothing slower" in markdown([rows["BM_B"]], 15.0, "T", 1, 1)
        # Noise on the runner: most of the head's samples are slow, its lowest is not.
        noisy = compare({"BM_N": [100, 101, 102]}, {"BM_N": [101, 180, 190]}, 15.0)
        assert not noisy[0][4], noisy
        assert "\n\nN.\n\nNothing slower" in markdown(noisy, 15.0, "T", 3, 3, note="N.")
        # The command end to end: the warning line, the Markdown file.
        out = dd / "delta.md"
        ns = argparse.Namespace(base=base, head=head, threshold=15.0, markdown=str(out), title="T", note="")
        buf = io.StringIO()
        with contextlib.redirect_stdout(buf):
            assert run_compare(ns) == 0
        warn = buf.getvalue().splitlines()
        assert warn == [
            "::warning title=core benchmark slower::BM_A: 98.0 ns -> 119.0 ns "
            "(+21.4 %, threshold +15 %)"
        ], warn
        assert out.read_text().startswith("## T\n"), out.read_text()
        # A benchmark that fails on the head (one repetition is enough) is a
        # failure, not `removed`; one that fails on both sides still shows.
        error = {"error_occurred": True, "error_message": "bad size"}
        ns.base = [write("fail-base.json", [entry("BM_A", 100), entry("BM_X", 5) | error])]
        ns.head = [
            write(
                "fail-head.json",
                [entry("BM_A", 90), entry("BM_A", 0, rep=1) | error, entry("BM_X", 5) | error],
            )
        ]
        buf = io.StringIO()
        with contextlib.redirect_stdout(buf):
            assert run_compare(ns) == 0
        assert buf.getvalue().splitlines() == [
            "::warning title=core benchmark failed::BM_X (base): bad size",
            "::warning title=core benchmark failed::BM_A (head): bad size",
            "::warning title=core benchmark failed::BM_X (head): bad size",
        ], buf.getvalue()
        md = out.read_text()
        assert "**3 failed, not compared:**" in md and "- `BM_A` (head): bad size" in md, md
        assert "| `BM_A`" not in md and "removed" not in md, md
        # A zero base time has no ratio: the row says n/a and is not flagged.
        zero = compare({"BM_Z": [0.0]}, {"BM_Z": [1.0]}, 15.0)
        assert zero[0][3] is None and not zero[0][4], zero
        assert "| `BM_Z` | 0.0 ns | 1.0 ns | n/a | |" in markdown(zero, 15.0, "T", 1, 1)
        # No base at all (the base predates core/bench): every row is new.
        rows = compare({}, h, 15.0)
        assert all(r[1] is None and not r[4] for r in rows)
    print("bench_compare self-test: OK")
    return 0


def main(argv=None):
    p = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    p.add_argument("--self-test", action="store_true", help="check this script on fixtures")
    sub = p.add_subparsers(dest="cmd")
    c = sub.add_parser("compare", help="the head against the base")
    c.add_argument("--base", nargs="*", default=[], help="the base build's JSON files")
    c.add_argument("--head", nargs="+", required=True, help="the head build's JSON files")
    c.add_argument(
        "--threshold", type=float, default=15.0, help="flag a slowdown above this %% (15)"
    )
    c.add_argument("--markdown", help="write the table here instead of stdout")
    c.add_argument("--note", default="", help="a line to print above the table")
    c.add_argument("--title", default="Core microbenchmarks: this PR against its base")
    args = p.parse_args(argv)
    if args.self_test:
        return self_test()
    if args.cmd == "compare":
        return run_compare(args)
    p.print_help()
    return 2


if __name__ == "__main__":
    sys.exit(main())
