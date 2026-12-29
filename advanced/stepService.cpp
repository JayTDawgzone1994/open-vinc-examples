#include "common.hpp"
#include <vinc_messages/ApplyRequest.hpp>
#include <vinc_messages/ApplyResponse.hpp>
#include <thread>

class StepService final : public vinc::BaseModule<vinc::RunMode::FrameworkLoop> {
    std::uint64_t applied_ = 0;

    // A single ordered caller can retry its last ID without repeating the change.
    vinc::rpc::RpcStatus apply(const vinc::ApplyRequest& request, vinc::ApplyResponse& response) {
        const auto id = request.data().request_id.get();
        const auto delay = request.data().delay_ms.get();
        if (!id || delay > 1000 || (id != applied_ && id != applied_ + 1)) {
            return vinc::rpc::RpcStatus::failure(1, "unexpected request");
        }
        if (id != applied_) {
            std::this_thread::sleep_for(std::chrono::milliseconds(delay));
            ++applied_;
        }
        response.data().applied = applied_;
        std::cout << "ledger applied=" << applied_ << std::endl;
        return vinc::rpc::RpcStatus::success();
    }

public:
    StepService() : BaseModule("ledger") {
    }

    // Limit this service to one slot so a second client can test admission.
    vinc::Result<void> on_start(const lab::Args&) override {
        return context.register_rpc<vinc::ApplyRequest, vinc::ApplyResponse>("apply",
            [this](const auto& request, auto& response) { return apply(request, response); },
            {.slots = 1});
    }
    // Inspect the side effect independently of any RPC reply.
    lab::Reply module_interface(lab::Args args) override {
        lab::strip(args, get_module_name());
        if (args != lab::Args{"status"}) {
            return 1;
        }
        std::cout << "total=" << applied_ << std::endl;
        return 0;
    }
};

REGISTER_MODULE(StepService, "stepService")
