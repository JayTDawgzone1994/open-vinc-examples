import vinc


class Module(vinc.BaseModule, mode=vinc.RunMode.FrameworkLoop):
    def on_name(self, args):
        return "caller"

    def on_start(self, args):
        # Two handles share the service but have independent pending calls.
        self.first = self.new_client()
        self.second = self.new_client()

    def new_client(self):
        return self.context.rpc_client(
            vinc.messages.ApplyRequest, vinc.messages.ApplyResponse,
            "ledger.apply", self.on_reply
        )

    def on_reply(self, reply, error):
        # A transport error and a rejected operation need different recovery decisions.
        if error is not None:
            print(error)
            return
        status, response = reply
        if status.code:
            print("service error", status.reason)
        else:
            print(f"confirmed={response.data().applied}")

    def submit(self, client, request_id, delay):
        request = client.make_request()
        request.data().request_id = request_id
        request.data().delay_ms = delay
        options = vinc.rpc.CallOptions()
        options.timeout_ms = 100
        try:
            client.call(request, options)
        except vinc.VincError as error:
            print(error)
            return 1
        print(f"submitted id={request_id}")
        return 0

    def module_interface(self, args):
        if args == ["slow"]:
            if self.submit(self.first, 1, 600):
                return 1
            self.submit(self.first, 1, 0)
            self.submit(self.second, 1, 0)
            return 0
        if args == ["retry"]:
            return self.submit(self.first, 1, 0)
        if args == ["invalid"]:
            return self.submit(self.first, 3, 0)
        return 1
