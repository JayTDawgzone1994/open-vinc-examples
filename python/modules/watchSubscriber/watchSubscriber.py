import vinc


class Module(vinc.BaseModule, mode=vinc.RunMode.FrameworkLoop):
    def on_name(self, args):
        # Naming hook: return the instance name used to address this module in Shell.
        return "watch"

    def on_start(self, args):
        # Subscribe locally by default, or use the Topic given at startup.
        if len(args) > 1:
            raise ValueError("Usage: watchSubscriber [topic]")
        topic = args[0] if args else "tutorial/counter"
        self.received = 0
        self.subscriber = self.context.subscribe(
            vinc.messages.CounterSample, topic, self.on_message
        )

        # Waiting for the first sample is normal for this receiver.
        self.context.health.report(vinc.Health.Healthy, "waiting_for_sample")

    def module_interface(self, args):
        # Return the count as structured data for the Control API.
        if args == ["status"]:
            print(f"samples={self.received}")
            return {"samples": self.received}
        return 1

    def on_message(self, message):
        # Report the transition once, when the first sample arrives.
        self.received += 1
        if self.received == 1:
            try:
                self.context.health.report(vinc.Health.Healthy, "first_sample_received")
            except vinc.VincError as error:
                print(error)
        print(f"sample sequence={message.data().sequence}")

    def on_stop(self):
        # Shutdown hook: called during normal shutdown to clean up this module.
        self.subscriber.close()
