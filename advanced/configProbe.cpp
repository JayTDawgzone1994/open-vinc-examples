#include "common.hpp"

class ConfigProbe final : public vinc::BaseModule<vinc::RunMode::FrameworkLoop> {
    using Value = std::uint64_t;
    Value step_ = 1;
    Value width_ = 640;

    // The live setting follows the local cache. Keep the active width unchanged.
    void changed() {
        auto update = context.param.update("step", step_);
        if (!update) {
            lab::failed(update.error());
            return;
        }
        std::cout << "changed step=" << step_ << std::endl;
    }

public:
    ConfigProbe() : BaseModule("sender") {
    }

    // Read the committed width once when opening the simulated device.
    vinc::Result<void> on_start(const lab::Args&) override {
        auto step = context.param.register_param<Value>("step", 1);
        if (!step) {
            return std::unexpected(step.error());
        }
        auto width = context.param.register_param<Value>("width", 640,
            {.restart_hint = vinc::param::RestartHint::Module});
        if (!width) {
            return std::unexpected(width.error());
        }
        auto current = context.param.read_current("width");
        if (!current) {
            return std::unexpected(current.error());
        }
        auto value = current->get<Value>();
        if (!value) {
            return std::unexpected(value.error());
        }
        width_ = *value;
        return context.param.on_change([this](const vinc::param::ParamMap&) { changed(); });
    }

    // Compare the central value, the cached value and the device setting.
    lab::Reply module_interface(lab::Args args) override {
        lab::strip(args, get_module_name());
        if (args != lab::Args{"status"}) {
            return 1;
        }
        auto entry = context.param.read_current("width");
        if (!entry) {
            return lab::failed(entry.error());
        }
        auto current = entry->get<Value>();
        if (!current) {
            return lab::failed(current.error());
        }
        Value cached = 0;
        auto result = context.param.update("width", cached);
        if (!result) {
            return lab::failed(result.error());
        }
        std::cout << "step=" << step_ << " current=" << *current
                  << " cached=" << cached << " active=" << width_ << std::endl;
        return 0;
    }
};

REGISTER_MODULE(ConfigProbe, "configProbe")
