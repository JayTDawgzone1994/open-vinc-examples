import threading

import vinc
from vinc.messages import GetCountRequest, GetCountResponse


class Module(vinc.BaseModule, mode=vinc.RunMode.FrameworkLoop):
    def on_name(self, args):
        return "query"

    def on_start(self, args):
        # One reusable async client for this instance.
        self.worker = None
        self.client = self.context.rpc_client(
            GetCountRequest, GetCountResponse, "receiver.get_count", self.on_reply
        )

    def show(self, status, response):
        if status.code:
            print("service error", status.reason)
            return
        print(f"count={response.data().received}")

    def query(self):
        # Keep each request/response pair local to its caller.
        pair = vinc.make_rpc_messages(GetCountRequest, GetCountResponse)
        try:
            status = self.context.call_rpc("receiver.get_count", pair)
        except vinc.VincError as error:
            print(error)
            return
        self.show(status, pair.response())

    def on_reply(self, reply, error):
        if error is not None:
            print(error)
            return
        self.show(*reply)

    def module_interface(self, args):
        if args == ["async"]:
            try:
                self.client.call(self.client.make_request())
            except vinc.VincError as error:
                print(error)
                return 1
            print("submitted")
            return 0
        if args == ["sync"] and not (self.worker and self.worker.is_alive()):
            self.worker = threading.Thread(target=self.query)
            self.worker.start()
            return 0
        if args == ["guard"]:
            self.query()
        return 1

    def on_stop(self):
        # Do not let the worker outlive the Context.
        if self.worker:
            self.worker.join()
        if hasattr(self, "client"):
            self.client.close()
