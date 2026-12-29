#include "common.hpp"
#include <vinc_messages/ApplyRequest.hpp>
#include <vinc_messages/ApplyResponse.hpp>

using Client = vinc::rpc::RpcClient<vinc::ApplyRequest, vinc::ApplyResponse>;

class StepClient final : public vinc::BaseModule<vinc::RunMode::FrameworkLoop> {
    Client first_;
    Client second_;

    // A transport error and a rejected operation need different recovery decisions.
    void on_reply(vinc::Result<vinc::rpc::RpcReply<vinc::ApplyResponse>> reply) {
        if (!reply) {
            lab::failed(reply.error());
        } else if (reply->status.code) {
            std::cout << "service error " << reply->status.reason << std::endl;
        } else {
            std::cout << "confirmed=" << reply->response->data().applied.get() << std::endl;
        }
    }

    int submit(Client& client, unsigned id, unsigned delay) {
        auto request = client.make_request();
        request->data().request_id = id;
        request->data().delay_ms = delay;
        auto result = client.call(*request, {.timeout = std::chrono::milliseconds(100)});
        if (!result) {
            return lab::failed(result.error());
        }
        std::cout << "submitted id=" << id << std::endl;
        return 0;
    }

public:
    StepClient() : BaseModule("caller") {
    }

    // Two handles share the service but have independent pending calls.
    vinc::Result<void> on_start(const lab::Args&) override {
        for (auto* target : {&first_, &second_}) {
            auto client = context.rpc_client<vinc::ApplyRequest, vinc::ApplyResponse>(
                "ledger.apply", [this](auto reply) { on_reply(std::move(reply)); });
            if (!client) {
                return std::unexpected(client.error());
            }
            *target = std::move(*client);
        }
        return {};
    }

    lab::Reply module_interface(lab::Args args) override {
        lab::strip(args, get_module_name());
        if (args == lab::Args{"slow"}) {
            if (submit(first_, 1, 600)) {
                return 1;
            }
            submit(first_, 1, 0);
            submit(second_, 1, 0);
            return 0;
        }
        if (args == lab::Args{"retry"}) {
            return submit(first_, 1, 0);
        }
        if (args == lab::Args{"invalid"}) {
            return submit(first_, 3, 0);
        }
        return 1;
    }
};

REGISTER_MODULE(StepClient, "stepClient")
