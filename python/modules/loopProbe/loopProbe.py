import time

import vinc


class Module(vinc.BaseModule, mode=vinc.RunMode.Manual):
    def on_name(self, args):
        # Naming runs before Context services are available.
        print("on_name probe")
        return "probe"

    def on_start(self, args):
        # Reject a bad argument before acquiring resources.
        print(f"on_start mid={self.get_mid()}")
        if args:
            raise ValueError("rejected start argument")
        self.last = None
        self.stale = self.pause = self.done = False
        self.reader = self.context.subscribe(
            vinc.messages.CounterSample, "tutorial/counter", self.sample
        )
        self.context.health.report(vinc.Health.Healthy, "waiting")

    def sample(self, message):
        if self.last is None or self.stale:
            self.context.health.report(vinc.Health.Healthy, "receiving")
        self.last = time.monotonic()
        self.stale = False
        print(f"sample={message.data().sequence}")

    def check_age(self):
        if self.last is not None and not self.stale and time.monotonic() - self.last >= 2:
            self.context.health.report(vinc.Health.Degraded, "no_sample_2s")
            self.stale = True
            print("stale after 2s")

    def main(self):
        # Waiting does not dispatch. The next pumpOnce runs the callbacks.
        print("main running")
        while self.context.living() and not self.done:
            batch = self.context.pumpOnce()
            if self.done or not self.context.living():
                break
            if self.pause:
                self.pause = False
                print("paused 1s")
                time.sleep(1)
                print("dispatch resumed")
            self.check_age()
            if not batch.callbacks and not batch.commands:
                self.context.waitForWork(0.1)

    def module_interface(self, args):
        # Use a bounded pause so the loop can still accept commands.
        if args == ["pause"]:
            self.pause = True
        elif args == ["finish"]:
            self.done = True
        else:
            return 1
        print(f"command={args[0]}")
        return 0

    def on_stop(self):
        # Normal completion drains dispatch before this hook.
        if hasattr(self, "reader"):
            self.reader.close()
        print("on_stop probe")
