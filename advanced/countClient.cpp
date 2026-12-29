#include "common.hpp"
#include <vinc_messages/GetCountRequest.hpp>
#include <vinc_messages/GetCountResponse.hpp>
#include <atomic>
#include <thread>

using Request = vinc::GetCountRequest;
using Response = vinc::GetCountResponse;
class CountClient final : public vinc::BaseModule<vinc::RunMode::FrameworkLoop> {
    vinc::rpc::RpcClient<Request, Response> client_;
    std::jthread worker_;
    std::atomic<bool> running_{false};

    void show(const vinc::rpc::RpcStatus& status, const Response& response) {
        if (status.code != 0) {
            std::cerr << "service error " << status.reason << std::endl;
            return;
        }
        std::cout << "count=" << response.data().received.get() << std::endl;
    }

    // Wait only on the worker. The same call in the command hook is rejected.
    void query() {
        auto pair = vinc::make_rpc_messages<Request, Response>();
        auto result = context.call_rpc("receiver.get_count", pair);
        if (!result) {
            lab::failed(result.error());
            return;
        }
        show(*result, pair.response());
    }

    void on_reply(vinc::Result<vinc::rpc::RpcReply<Response>> reply) {
        if (!reply) {
            lab::failed(reply.error());
            return;
        }
        show(reply->status, *reply->response);
    }

public:
    CountClient() : BaseModule("query") {
    }

    // One reusable async client for this instance.
    vinc::Result<void> on_start(const lab::Args&) override {
        auto client = context.rpc_client<Request, Response>("receiver.get_count",
            [this](auto reply) { on_reply(std::move(reply)); });
        if (!client) {
            return std::unexpected(client.error());
        }
        client_ = std::move(*client);
        return {};
    }

    lab::Reply module_interface(lab::Args args) override {
        lab::strip(args, get_module_name());
        if (args == lab::Args{"async"}) {
            auto request = client_.make_request();
            auto result = client_.call(*request);
            if (!result) {
                return lab::failed(result.error());
            }
            std::cout << "submitted" << std::endl;
            return 0;
        }
        if (args == lab::Args{"sync"} && !running_.exchange(true)) {
            worker_ = std::jthread([this] {
                query();
                running_ = false;
            });
            return 0;
        }
        if (args == lab::Args{"guard"}) {
            query();
            return 1;
        }
        return 1;
    }

    // Do not let the worker outlive the Context.
    vinc::Result<void> on_stop() override {
        if (worker_.joinable()) {
            worker_.join();
        }
        client_.close();
        return {};
    }
};

REGISTER_MODULE(CountClient, "countClient")
