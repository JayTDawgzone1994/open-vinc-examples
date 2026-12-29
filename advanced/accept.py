"""Check an already running tutorial App with --control. No automatic replay."""
from argparse import ArgumentParser
from contextlib import ExitStack
import time

from vinc_pytools import Unconfirmed, connect


def confirm(app, operation, timeout=5):
    try:
        result = operation.wait(timeout=timeout)
    except Unconfirmed as error:
        # Recover the original operation on this same App instance.
        print("checking", error.operation_id)
        result = app.operation(error.operation_id).wait()
    if result.state != "succeeded":
        raise RuntimeError(result.result)
    return result


def start(app, cleanup, name, timeout=5):
    result = confirm(app, app.start(name), timeout)
    if result.mid is None:
        raise RuntimeError("Missing MID")
    instance, = app.modules(mid=result.mid)
    cleanup.callback(stop, app, instance)
    if not instance.ready:
        raise RuntimeError(instance.info)
    return instance


def stop(app, instance):
    # Stop only the MID obtained from our own successful start.
    confirm(app, instance.stop())
    print("stopped", instance.mid)


def check(app):
    available = {entry["name"] for entry in app.types() if entry["startable"]}
    if not {"watchSubscriber", "counterPublisher"} <= available:
        raise RuntimeError(sorted(available))
    with ExitStack() as cleanup:
        watch = start(app, cleanup, "watchSubscriber", timeout=0.000001)
        sender = start(app, cleanup, "counterPublisher")
        confirm(app, sender.command("send"))
        deadline = time.monotonic() + 5
        while time.monotonic() < deadline:
            reply = confirm(app, watch.command("status"))
            report = watch.health()
            if (reply.data and int(reply.data["samples"]) == 1
                    and report["health"] == "healthy" and report["reason"] == "first_sample_received"):
                return
            time.sleep(.05)
        raise RuntimeError((reply.data, report))


if __name__ == "__main__":
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("name")
    with connect(parser.parse_args().name) as app:
        check(app)
    print("PASS samples=1 healthy")
