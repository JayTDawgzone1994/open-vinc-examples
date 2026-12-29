#include <vinc/vinc.hpp>
#include <vinc_messages/CounterSample.hpp>
#include <vinc_messages/GetCountRequest.hpp>
#include <vinc_messages/GetCountResponse.hpp>

#include <cstdint>
#include <iostream>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

class LogPublisher final
    : public vinc::BaseModule<vinc::RunMode::FrameworkLoop> {
public:
    LogPublisher() : BaseModule("sender") {
        // Set the instance name used by Shell commands.
    }

    vinc::Result<void> on_start(const std::vector<std::string>&) override {
        // Startup hook: the framework calls this after the instance name is approved.
        // Set up this module here; returning {} means initialization succeeded.
        auto publisher = context.advertise<vinc::CounterSample>("tutorial/counter");
        if (!publisher) {
            return std::unexpected(publisher.error());
        }

        publisher_.emplace(std::move(*publisher));
        write_log(vinc::log::Level::Info, "sender started");
        std::cout << "ready sender" << std::endl;
        return {};
    }

    vinc::Result<vinc::CommandReply> module_interface(std::vector<std::string> args) override {
        // Command hook: called when Shell addresses this instance.
        // Return 0 for success or 1 to report a command error.
        if (!args.empty() && args.front() == get_module_name()) {
            args.erase(args.begin());
        }

        if (args.size() == 1 && args.front() == "send") {
            return send_message();
        }

        if ((args.size() == 1 || args.size() == 2) && args.front() == "count") {
            return request_count(args.size() == 2 ? args[1] : "receiver");
        }

        if (args.size() == 1 && args.front() == "trace") {
            const bool enabled = context.log.enabled(vinc::log::Level::Debug);
            write_log(vinc::log::Level::Debug, "trace detail");
            std::cout << "trace debug_enabled=" << enabled << std::endl;
            return 0;
        }

        write_log(vinc::log::Level::Warn, "unknown sender command");
        std::cout << "Usage: sender [send|count [target]|trace]" << std::endl;
        return 1;
    }

    vinc::Result<void> on_stop() override {
        // Shutdown hook: called during normal shutdown to clean up this module.
        client_.close();
        publisher_.reset();
        write_log(vinc::log::Level::Info, "sender stopped");
        std::cout << "stopped sender" << std::endl;
        return {};
    }

private:
    void write_log(vinc::log::Level level, std::string_view text) {
        // Write one log entry; report rejected logs without stopping the module.
        auto logged = context.log.write(level, text);
        if (!logged) {
            std::cerr << "Log rejected: " << vinc::error_to_string(logged.error()) << std::endl;
        }
    }

    std::int32_t request_count(const std::string& target) {
        // Submit an asynchronous RPC; on_count_reply handles the result later.
        if (target != target_) {
            auto client = context.rpc_client<vinc::GetCountRequest, vinc::GetCountResponse>(
                target + ".get_count",
                [this](auto reply) {
                    on_count_reply(std::move(reply));
                });
            if (!client) {
                write_log(vinc::log::Level::Error,
                          "RPC request failed: " + vinc::error_to_string(client.error()));
                return 1;
            }
            client_ = std::move(*client);
            target_ = target;
        }
        auto request = client_.make_request();
        auto submitted = client_.call(*request);
        if (!submitted) {
            write_log(vinc::log::Level::Error,
                      "RPC request failed: " + vinc::error_to_string(submitted.error()));
            std::cerr << "RPC failed: " << vinc::error_to_string(submitted.error()) << std::endl;
            return 1;
        }

        return 0;
    }

    void on_count_reply(vinc::Result<vinc::rpc::RpcReply<vinc::GetCountResponse>> reply) {
        // RPC completion callback: called later when the request finishes.
        // Check framework errors and the service status before using the response.
        if (!reply) {
            write_log(vinc::log::Level::Error,
                      "RPC request failed: " + vinc::error_to_string(reply.error()));
            std::cerr << "RPC failed: " << vinc::error_to_string(reply.error()) << std::endl;
            return;
        }

        if (reply->status.code != 0) {
            write_log(vinc::log::Level::Error, "RPC rejected: " + reply->status.reason);
            std::cerr << "RPC rejected: " << reply->status.reason << std::endl;
            return;
        }

        write_log(vinc::log::Level::Info,
                  "RPC count=" + std::to_string(reply->response->data().received.get()));
        std::cout << "RPC received=" << reply->response->data().received.get() << std::endl;
    }

    std::int32_t send_message() {
        // Publish one counter sample; advance the sequence after a successful push.
        write_log(vinc::log::Level::Debug, "sending sequence=" + std::to_string(next_sequence_));
        auto message = vinc::make_message<vinc::CounterSample>();
        message->data().sequence = next_sequence_;
        auto published = publisher_->push(*message);
        if (!published) {
            std::cerr << vinc::error_to_string(published.error()) << std::endl;
            return 1;
        }

        ++next_sequence_;
        return 0;
    }

    std::optional<vinc::message_bus::Publisher<vinc::CounterSample>> publisher_;
    vinc::rpc::RpcClient<vinc::GetCountRequest, vinc::GetCountResponse> client_;
    std::string target_;
    std::uint64_t next_sequence_ = 1;
};

// Register the type name Shell uses to create this module.
REGISTER_MODULE(LogPublisher, "logPublisher")
