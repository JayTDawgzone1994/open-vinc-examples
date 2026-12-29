import vinc


class Module(vinc.BaseModule, mode=vinc.RunMode.FrameworkLoop):
    def on_name(self, args):
        return "sender"

    def on_start(self, args):
        # Read the committed width once when opening the simulated device.
        params = self.context.param
        self.step = 1
        params.register_param("step", vinc.param.Type.UInt64, 1)
        params.register_param("width", vinc.param.Type.UInt64, 640,
                              restart_hint=vinc.param.RestartHint.Module)
        self.width = params.read_current("width").value
        params.on_change(self.changed)

    def changed(self, values):
        # The live setting follows the local cache. Keep the active width unchanged.
        self.step = self.context.param.update("step", vinc.param.Type.UInt64)
        print(f"changed step={self.step}")

    def module_interface(self, args):
        # Compare the central value, the cached value and the device setting.
        if args != ["status"]:
            return 1
        params = self.context.param
        current = params.read_current("width").value
        cached = params.update("width", vinc.param.Type.UInt64)
        print(f"step={self.step} current={current} cached={cached} active={self.width}")
        return 0
