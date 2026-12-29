"""End-to-end checks for both App builds, driven by observed Shell events."""
from contextlib import contextmanager
from pathlib import Path
import re
import sys
from tempfile import TemporaryDirectory
import time

from smoke import EXAMPLE_ROOT, Shell


@contextmanager
def session(name, cwd=EXAMPLE_ROOT):
    shell = Shell(app, interpreter, working_directory=cwd)
    try:
        shell.wait_for("VINC ready", 25)
        yield shell
        shell.finish()
        if "invalid frame" in shell.transcript:
            raise AssertionError(shell.transcript)
        print(name, "ok", flush=True)
    finally:
        shell.cleanup()
        (logs / f"{name}.log").write_text(shell.transcript, encoding="utf-8")


def until(shell, command, end, marker):
    deadline = time.monotonic() + 6
    while time.monotonic() < deadline:
        start = len(shell.transcript)
        shell.command(command, end)
        if marker in shell.transcript[start:]:
            return
        time.sleep(.05)
    raise AssertionError(shell.transcript)


def camera(shell, options=""):
    shell.command("frameCamera " + options, "Started frontCamera")


def viewer(shell, options=""):
    shell.command("frameViewer " + options, "Started detector")


def status(shell, expected):
    until(shell, "detector status", "oversized=", expected)


def images():
    with session("capacity") as s:
        camera(s)
        s.command("frontCamera push 1024", "frontCamera returned 1")
        s.command("frontCamera stats", "sent=0")
        s.command("frameCamera second mib=2", "Started backCamera")
        viewer(s, "limit=1024")
        s.command("backCamera push 1024", "published=1")
        status(s, "oversized=1")
        s.command("detector last", "detector returned 1")

    for slots in (2, 8):
        with session(f"retained-{slots}") as s:
            camera(s, f"slots={slots}")
            s.command("frontCamera push 64 10", "published=10")
            viewer(s)
            status(s, f"received={slots} last=10 lost={10-slots} gaps=1")
            if [int(n) for n in re.findall(r"frame=(\d+)", s.transcript)] != list(range(11-slots, 11)):
                raise AssertionError(s.transcript)

    with session("new") as s:
        camera(s)
        s.command("frontCamera push 64 10", "published=10")
        viewer(s, "new")
        for _ in range(2):
            s.command("detector last", "latest=10")
        status(s, "received=0")
        s.command("frontCamera push", "frame=11")
        status(s, "received=1 last=11")

    with session("gap") as s:
        camera(s)
        viewer(s)
        s.command("detector pause", "paused")
        s.command("frontCamera push 64 100", "published=100")
        s.command("detector resume", "resumed")
        status(s, "received=2 last=100 lost=98 gaps=1")

    with session("oversized-gap") as s:
        camera(s)
        viewer(s, "limit=1024")
        s.command("detector pause", "paused")
        s.command("frontCamera push 64 100", "published=100")
        s.command("detector resume", "resumed")
        status(s, "received=0 last=0 lost=98 gaps=1 oversized=2")

    with session("budget") as s:
        s.command("param set vinc.message_bus_max_shared_bytes 3145728", "Parameter committed")
        camera(s)
        viewer(s)
        s.command("frameViewer second", "Started monitor")
        s.command("frontCamera stats", "readers=2")
        s.command("frameCamera second", "shell -e")
        s.command("param set vinc.pub_default_slots 8", "Parameter committed")
        s.command("frontCamera stats", "slots=2")
        s.command("param set vinc.message_bus_max_shared_bytes 33554432", "Parameter committed")
        s.command("frameCamera second", "Started backCamera")
        s.command("backCamera stats", "slots=8")

    with session("lazy") as s:
        camera(s, "lazy")
        s.command("frontCamera stats", "shared=0 readers=0")
        s.command("frontCamera push", "NoSubscribers")
        viewer(s)
        until(s, "frontCamera stats", "wait_ns=", "readers=1")
        s.command("frontCamera push", "frame=1")
        s.command("detector pause", "paused")
        until(s, "frontCamera stats", "wait_ns=", "shared=0 readers=0")
        s.command("frontCamera loan", "NoSubscribers")
        s.command("detector resume", "resumed")
        until(s, "frontCamera stats", "wait_ns=", "readers=1")
        s.command("frontCamera push", "frame=2")
        status(s, "received=2 last=2")

    with session("commit") as s:
        viewer(s)
        camera(s)
        s.command("frontCamera push", "frame=1")
        s.command("frontCamera prepare", "prepared=2")
        s.command("frontCamera prepare", "frontCamera returned 1")
        status(s, "received=1 last=1")
        s.command("frontCamera commit", "committed=2")
        status(s, "received=2 last=2")
        if "frame=2 pixels=4096 corners=17,231" not in s.transcript:
            raise AssertionError(s.transcript)
        s.command("frontCamera stats", "sent=2")

    with session("dedicated") as s:
        camera(s, "direct")
        s.command("frontCamera push", "published=1")
        viewer(s, "direct")
        until(s, "frontCamera stats", "wait_ns=", "readers=1")
        status(s, "received=0")
        s.command("frontCamera loan", "frame=2")
        s.command("detector pause", "paused")
        until(s, "frontCamera stats", "wait_ns=", "readers=0")
        s.command("frontCamera push", "published=3")
        s.command("detector resume", "resumed")
        until(s, "frontCamera stats", "wait_ns=", "readers=1")
        s.command("frontCamera push", "frame=4")
        status(s, "received=2 last=4")

    for wait in (0, 5):
        with session(f"wait-{wait}") as s:
            camera(s, f"direct slots=2 wait={wait}")
            viewer(s, "direct delay=750")
            until(s, "frontCamera stats", "wait_ns=", "readers=1")
            s.command("frontCamera push", "frame=1")
            s.command("frontCamera push 64 2", "ReaderTimeout")
            s.command("frontCamera stats", "sent=2 collisions=1 timeouts=1")
            s.wait_for("released=2")


def recording():
    for name, selection in (("selected", "--topic camera/preview"), ("all", "--all")):
        with TemporaryDirectory() as folder, session(name, Path(folder)) as s:
            camera(s, "lazy")
            s.command("frameCamera second direct", "Started backCamera")
            s.command("recorder record sample " + selection, "bag: recording")
            until(s, "frontCamera stats", "wait_ns=", "readers=1")
            s.command("backCamera stats", "readers=0")
            s.command("frontCamera push", "published=1")
            until(s, "recorder status", "failed=", "written=1")
            s.process.stdin.write("recorder finish\n")
            s.process.stdin.flush()
            until(s, "recorder status", "failed=", "finished=1 written=1")
            s.command("recorder info sample", "camera/preview type=GrayFrame")
            s.wait_for("publisher=frontCamera")
            if not (Path(folder) / "sample/recording.sqlite").is_file():
                raise AssertionError("Recording missing")


def modules():
    with session("loop") as s:
        s.command("loopProbe fail", "Module hook failed")
        s.command("loopProbe", "Started probe")
        s.command("counterPublisher", "Started sender")
        s.command("shell health probe", 'reason="waiting"')
        s.command("probe pause", "paused 1s")
        s.command("sender send", "dispatch resumed")
        s.wait_for("sample=1")
        s.wait_for("stale after 2s")
        s.command("shell health probe", "no_sample_2s")
        s.command("sender send", "sample=2")
        s.command("shell health probe", 'reason="receiving"')
        s.command("probe finish", "on_stop probe")

    for workers in range(3):
        with session(f"workers-{workers}") as s:
            s.command(f"pairProbe {workers}", "Started pair")
            s.command("counterPublisher", "Started sender")
            camera(s)
            s.command("frontCamera push", "begin image active=1")
            s.command("sender send", "begin tick active=" + ("2" if workers == 2 else "1"))
            s.wait_for("active=0")

    with session("rpc") as s:
        s.command("rpcSubscriber", "Started receiver")
        s.command("countClient", "Started query")
        s.command("query async", "count=0")
        s.command("query sync", "count=0")
        s.command("query guard", "pump thread")
        s.command("stepService", "Started ledger")
        s.command("stepClient", "Started caller")
        s.command("caller slow", "ledger applied=1")
        for expected in ("outstanding call", "queue is full", "TimeoutOutcomeUnknown"):
            if expected not in s.transcript:
                raise AssertionError(s.transcript)
        s.command("caller retry", "confirmed=1")
        s.command("caller invalid", "service error unexpected request")
        s.command("ledger status", "total=1")

    with session("config") as s:
        s.command("configProbe", "Started sender")
        mid = re.search(r"Started sender \(MID=(\d+)", s.transcript)[1]
        s.command("param set sender.step 5", "changed step=5")
        s.command("param set sender.width 800", "Restart hint")
        until(s, "sender status", "active=", "step=5 current=800 cached=800 active=640")
        s.command("debug stop " + mid, "Module stopped")
        s.command("configProbe", "Started sender")
        s.command("sender status", "current=800 cached=800 active=800")

    for mode, marker in (("ok", "Script completed"), ("fail", "receiver still running"),
                         ("uncaught", "Module name already exists"), ("cancel", "Script canceled")):
        with session(f"script-{mode}") as s:
            s.command("srun scripts/advanced.tcl " + mode, marker)
            if mode == "fail":
                s.wait_for("Script completed")
            s.command("receiver status", "received=0")
            if mode == "ok":
                s.command("sender send", "received sequence=1")


if __name__ == "__main__":
    app = Path(sys.argv[1]).resolve()
    interpreter = None if sys.argv[2] == "-" else Path(sys.argv[2]).resolve()
    logs = Path(sys.argv[3])
    logs.mkdir(parents=True, exist_ok=True)
    images()
    recording()
    modules()
