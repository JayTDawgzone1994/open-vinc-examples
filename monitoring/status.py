from vinc_pytools import connect


with connect("counter-example") as app:
    watch = app.module("watch")
    report = watch.health()
    print(report["health"], report["reason"])

    # Wait for the command to finish before reading its data.
    reply = watch.command("status").wait()
    if reply.state != "succeeded" or reply.data is None:
        raise RuntimeError(reply.result)
    print("samples =", reply.data["samples"])
