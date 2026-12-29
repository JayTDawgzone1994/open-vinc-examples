import threading
import time

import vinc


class Module(vinc.BaseModule, mode=vinc.RunMode.Manual):
    def on_name(self, args):
        return "pair"

    def on_start(self, args):
        # Two subscriptions on different topics use the same Context.
        if len(args) != 1 or args[0] not in ("0", "1", "2"):
            raise ValueError("pairProbe 0|1|2")
        self.workers = int(args[0])
        self.lock = threading.Lock()
        self.active = 0
        self.images = self.context.subscribe(vinc.messages.GrayFrame, "camera/preview", self.image)
        self.ticks = self.context.subscribe(vinc.messages.CounterSample, "tutorial/counter", self.tick)

    def main(self):
        # Manual mode lets the startup argument choose the worker count.
        self.context.pumpLoop(vinc.PumpOptions(topic_workers=self.workers))

    def image(self, message):
        self.process("image", 0.750)

    def tick(self, message):
        self.process("tick", 0.020)

    def process(self, name, delay):
        # Release the lock and the GIL while waiting for simulated I/O.
        with self.lock:
            self.active += 1
            print(f"begin {name} active={self.active} ns={time.perf_counter_ns()}")
        time.sleep(delay)
        with self.lock:
            self.active -= 1
            print(f"end {name} active={self.active} ns={time.perf_counter_ns()}")

    def module_interface(self, args):
        with self.lock:
            print(f"active={self.active}")
        return 0

    def on_stop(self):
        if hasattr(self, "ticks"):
            self.ticks.close()
        if hasattr(self, "images"):
            self.images.close()
