import time

import vinc
from vinc import message_bus as bus


class Module(vinc.BaseModule, mode=vinc.RunMode.FrameworkLoop):
    def on_name(self, args):
        if args and args[0] == "second":
            args.pop(0)
            return "monitor"
        return "detector"

    def on_start(self, args):
        # The same viewer can read a copy, a remote preview or a local loan.
        self.topic = "camera/preview"
        self.options = bus.SubscriberOptions()
        self.direct = False
        self.timed = False
        self.timings = []
        self.delay = 0
        self.received = 0
        self.last = 0
        for arg in args:
            key, _, value = arg.partition("=")
            if arg == "new":
                self.options.start = bus.StartPosition.NewOnly
            elif arg == "direct":
                self.direct = True
            elif arg == "timed":
                self.timed = True
            elif key == "limit" and 1 <= int(value) <= 4194304:
                self.options.max_message_bytes = int(value)
            elif key == "delay" and 0 <= int(value) <= 1500:
                self.delay = int(value)
            elif arg.startswith("@"):
                self.topic = arg
            else:
                raise ValueError(arg)
        if self.direct and self.options.max_message_bytes:
            raise ValueError("Use limit on an ordinary subscription")
        if self.topic.startswith("@") and (self.direct or self.timed):
            raise ValueError("Remote previews use copies and separate clocks")
        self.attach()

    def attach(self):
        if self.direct:
            self.reader = self.context.subscribe_loaned(
                vinc.messages.GrayFrame, "!frontCamera/image", self.receive
            )
        else:
            self.reader = self.context.subscribe(
                vinc.messages.GrayFrame, self.topic, self.receive, self.options
            )

    def receive(self, frame):
        # A borrowed image is valid only during this callback.
        arrival = time.perf_counter_ns()
        data = frame.data()
        size = len(data.pixels)
        if (size < 2 or size != data.width * data.height
                or data.pixels[0] != 17 or data.pixels[-1] != 231):
            print("invalid frame")
            return
        self.received += 1
        self.last = data.sequence
        if self.timed:
            if len(self.timings) < 210:
                self.timings.append((self.last, arrival - data.sent_ns))
        else:
            print(f"frame={self.last} pixels={size} corners=17,231")
        if self.delay:
            time.sleep(self.delay / 1000)
            print(f"released={self.last}")

    def latest(self):
        message = self.reader.get_last()
        print(f"latest={message.data().sequence}")

    def status(self):
        s = self.reader.stats()
        print(f"received={self.received} last={self.last} lost={s.lost_messages} "
              f"gaps={s.overwrite_events} oversized={s.oversized_messages}")
        return {"received": self.received, "last": self.last}

    def module_interface(self, args):
        # Pause drops the subscription. Resume registers a new reader.
        try:
            if self.reader is None:
                if args != ["resume"]:
                    return 1
                self.attach()
                print("resumed")
            elif args == ["pause"]:
                self.reader.close()
                self.reader = None
                print("paused")
            elif args == ["last"] and not self.direct:
                self.latest()
            elif args == ["timings"] and self.timed:
                print("".join(f" {i}={ns}" for i, ns in self.timings), "end timings")
            elif args == ["status"]:
                return self.status()
            else:
                return 1
            return 0
        except vinc.VincError as error:
            print(error)
            return 1

    def on_stop(self):
        if self.reader is not None:
            self.reader.close()
