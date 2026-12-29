import time

import vinc
from vinc import message_bus as bus


class Module(vinc.BaseModule, mode=vinc.RunMode.FrameworkLoop):
    def on_name(self, args):
        # A second instance lets us measure the cost of two rings.
        if args and args[0] == "second":
            args.pop(0)
            return "backCamera"
        return "frontCamera"

    def on_start(self, args):
        # Omitted sizes are resolved when the Publisher registers.
        options = bus.PublisherOptions()
        topic = "camera/preview"
        for arg in args:
            key, _, value = arg.partition("=")
            if arg == "mismatch":
                topic = "tutorial/counter"
            elif arg == "lazy":
                options.allocation = bus.Allocation.Lazy
            elif arg == "direct":
                topic = "!detector/image"
            elif key == "slots" and 1 <= int(value) <= 32:
                options.slots = int(value)
            elif key == "mib" and 1 <= int(value) <= 4:
                options.max_message_bytes = int(value) * 1024 * 1024
            elif key == "wait" and 0 <= int(value) <= 1000:
                options.reader_wait_timeout_ms = int(value)
            else:
                raise ValueError(arg)
        self.sent = 0
        self.pending = None
        self.publisher = self.context.advertise(vinc.messages.GrayFrame, topic, options)

    def fill(self, frame, side):
        # Resize zero-fills the image. Mark opposite corners so the reader can check it.
        data = frame.data()
        data.width = side
        data.height = side
        data.sequence = self.sent + 1
        data.pixels.resize(side * side)
        data.pixels[0] = 17
        data.pixels[-1] = 231

    def push(self, side, measure):
        frame = vinc.make_message(vinc.messages.GrayFrame)
        self.fill(frame, side)
        if measure:
            usage = frame.usage()
            print(f"pixels={side * side} compact={usage.compact_bytes} allocated={usage.allocated_bytes}")
        frame.data().sent_ns = time.perf_counter_ns()
        result = self.publisher.push(frame)
        if result != bus.PublishStatus.Published:
            print(result)
            return False
        self.sent += 1
        return True

    def prepare(self, side):
        # Keep this loan until a later Shell command commits it.
        loan = self.publisher.get_next()
        if not loan.available():
            print(loan.skip_reason())
            return False
        self.pending = loan
        try:
            self.fill(loan, side)
        except vinc.VincError:
            self.publisher.close()
            self.pending = None
            self.publisher = None
            print("Restart camera after a failed fill")
            raise
        return True

    def commit(self):
        if self.pending is None or not self.pending.available():
            print("No pending loan")
            return False
        self.pending.data().sent_ns = time.perf_counter_ns()
        try:
            self.publisher.commit(self.pending)
        except vinc.VincError:
            if not self.pending.available():
                self.pending = None
            raise
        self.pending = None
        self.sent += 1
        return True

    def stats(self):
        s = self.publisher.stats()
        print(f"slots={s.effective_slots} bytes={s.max_message_bytes} shared={s.shared_bytes} "
              f"readers={self.publisher.subscriber_count()} sent={self.sent} "
              f"collisions={s.collisions} timeouts={s.reader_timeouts} wait_ns={s.total_wait_ns}")

    def module_interface(self, args):
        # Convert recoverable command failures to a nonzero Shell status.
        if not args or self.publisher is None:
            return 1
        try:
            if args == ["stats"]:
                self.stats()
                return 0
            if args == ["commit"]:
                if not self.commit():
                    return 1
                print(f"committed={self.sent}")
                return 0
            side = int(args[1]) if len(args) > 1 else 64
            count = int(args[2]) if len(args) > 2 else 1
            gap = int(args[3]) if len(args) > 3 else 0
            if not (len(args) <= 4 and 2 <= side <= 1536 and 1 <= count <= 1000
                    and 0 <= gap <= 1000 and count * gap <= 3500):
                return 1
            if args[0] == "prepare" and len(args) <= 2:
                if not self.prepare(side):
                    return 1
                print(f"prepared={self.sent + 1}")
                return 0
            if args[0] not in ("push", "loan"):
                return 1
            for i in range(count):
                if not self.context.living():
                    return 1
                if i and gap:
                    time.sleep(gap / 1000)
                if args[0] == "push":
                    if not self.push(side, count == 1):
                        return 1
                elif not self.prepare(side) or not self.commit():
                    return 1
            print(f"published={self.sent}")
            return 0
        except (ValueError, vinc.VincError) as error:
            print(error)
            return 1

    def on_stop(self):
        # Closing the Publisher also revokes a pending loan.
        if self.publisher is not None:
            self.publisher.close()
        self.pending = None
