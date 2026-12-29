import time

import vinc


class Module(vinc.BaseModule, mode=vinc.RunMode.FrameworkLoop):
    def on_name(self, args):
        return "ledger"

    def on_start(self, args):
        # Limit this service to one slot so a second client can test admission.
        self.applied = 0
        options = vinc.rpc.ServiceOptions()
        options.slots = 1
        self.context.register_rpc(
            vinc.messages.ApplyRequest, vinc.messages.ApplyResponse, "apply", self.apply, options
        )

    def apply(self, request, response):
        # A single ordered caller can retry its last ID without repeating the change.
        data = request.data()
        if (not data.request_id or data.delay_ms > 1000
                or data.request_id not in (self.applied, self.applied + 1)):
            return vinc.rpc.RpcStatus.failure(1, "unexpected request")
        if data.request_id != self.applied:
            time.sleep(data.delay_ms / 1000)
            self.applied += 1
        response.data().applied = self.applied
        print(f"ledger applied={self.applied}")
        return vinc.rpc.RpcStatus.success()

    def module_interface(self, args):
        # Inspect the side effect independently of any RPC reply.
        if args != ["status"]:
            return 1
        print(f"total={self.applied}")
        return 0
