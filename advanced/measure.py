"""Run each pair in a fresh App. Compare only clocks from the same runtime on one host."""
import argparse
import csv
import math
from pathlib import Path
import re
import sys
import time

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "python/tests"))
from smoke import Shell


def send(shell, line):
    shell.process.stdin.write(line + "\n")
    shell.process.stdin.flush()


def run(args, method, direct, writer):
    app = args.app.resolve()
    runtime = args.python.resolve() if args.python else None
    shell = Shell(app, runtime)
    mode = "direct" if direct else "copy"
    flag = " direct" if direct else ""
    try:
        shell.wait_for("VINC ready", 25)
        shell.command("frameViewer timed" + flag, "Started detector")
        shell.command("frameCamera slots=8 mib=2 wait=50" + flag, "Started frontCamera")
        shell.command("frontCamera stats", "readers=1")
        # Warm up both processes and verify the connection before measuring.
        shell.command(f"frontCamera {method} 512 10 10", "published=10")
        for _ in range(30):
            shell.command("detector status", "oversized=")
            if "received=10 last=10" in shell.transcript:
                break
            time.sleep(.01)
        else:
            raise RuntimeError("Incomplete warmup")
        send(shell, f"frontCamera {method} 512 200 5")
        shell.wait_for("published=210", 15)
        deadline = time.monotonic() + 5
        while True:
            send(shell, "detector status")
            shell.wait_for("oversized=")
            counts = re.findall(r"received=(\d+) last=(\d+) lost=(\d+)", shell.transcript)
            received, last, lost = map(int, counts[-1])
            if last == 210 or time.monotonic() >= deadline:
                break
        shell.command("frontCamera stats", "sent=210")
        shell.command("detector timings", "end timings")
        shell.finish()
        rows = [(int(i), int(ns)) for i, ns in re.findall(r" (\d+)=(\d+)", shell.transcript)]
        ids = [i for i, _ in rows]
        if (ids[:10] != list(range(1, 11)) or len(rows) != received or last != 210
                or received + lost != 210 or sorted(set(ids)) != ids or ids[-1] != last
                or "invalid frame" in shell.transcript or "sent=210 collisions=" not in shell.transcript
                or re.findall(r"timeouts=(\d+)", shell.transcript)[-1:] != ["0"]):
            raise RuntimeError("Frame counters or timing records disagree. Check the run log.")
        rows = rows[10:]
        delays = sorted(ns for _, ns in rows)
        for sequence, ns in rows:
            writer.writerow([method, mode, sequence, ns])
        p50 = delays[math.ceil(len(delays) * .50) - 1] / 1000
        p99 = delays[math.ceil(len(delays) * .99) - 1] / 1000
        wait = re.findall(r"wait_ns=(\d+)", shell.transcript)[-1]
        print(f"{method} {mode}: n={len(rows)} lost={lost} P50={p50:.1f} us P99={p99:.1f} us wait_ns={wait}")
    finally:
        shell.cleanup()
        args.csv.with_suffix(f".{method}-{mode}.log").write_text(shell.transcript, encoding="utf-8")


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("app", type=Path)
    parser.add_argument("csv", type=Path)
    parser.add_argument("--python", type=Path)
    args = parser.parse_args()
    with args.csv.open("w", encoding="utf-8", newline="") as stream:
        writer = csv.writer(stream, lineterminator="\n")
        writer.writerow(["method", "reader", "sequence", "latency_ns"])
        for direct in (False, True):
            for method in ("push", "loan"):
                run(args, method, direct, writer)
