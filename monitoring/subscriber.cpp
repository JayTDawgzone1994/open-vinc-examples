#include <vinc/vinc.hpp>
#include <vinc_messages/CounterSample.hpp>

#include <cstdint>
#include <iostream>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

class WatchSubscriber final
    : public vinc::BaseModule<vinc::RunMode::FrameworkLoop> {
public:
    WatchSubscriber() : BaseModule("watch") {
        // Set the instance name used by Shell commands.
    }

    vinc::Result<void> on_start(const std::vector<std::string>& args) override {
        // Subscribe locally by default, or use the Topic given at startup.
        const auto first = !args.empty() && args.front() == "watchSubscriber" ? 1u : 0u;
        if (args.size() > first + 1) {
            return std::unexpected(vinc::Error{vinc::module_system::ErrorCode::InvalidArgument,
                                               vinc::module_system::ErrorOperation::StartHook});
        }
        const std::string topic = args.size() > first ? args[first] : "tutorial/counter";
        auto subscriber = context.subscribe<vinc::CounterSample>(
            topic,
            [this](std::unique_ptr<vinc::CounterSample> message) {
                on_message(std::move(message));
            });
        if (!subscriber) {
            return std::unexpected(subscriber.error());
        }
        subscriber_.emplace(std::move(*subscriber));

        // Waiting for the first sample is normal for this receiver.
        return context.health.report(vinc::Health::Healthy, "waiting_for_sample");
    }

    vinc::Result<vinc::CommandReply> module_interface(std::vector<std::string> args) override {
        // Return the count as structured data for the Control API.
        if (!args.empty() && args.front() == get_module_name()) {
            args.erase(args.begin());
        }
        if (args.size() == 1 && args.front() == "status") {
            std::cout << "samples=" << received_ << std::endl;
            return vinc::CommandReply::success({{"samples", received_}});
        }
        return 1;
    }

    vinc::Result<void> on_stop() override {
        // Shutdown hook: called during normal shutdown to clean up this module.
        subscriber_.reset();
        return {};
    }

private:
    void on_message(std::unique_ptr<vinc::CounterSample> message) {
        // Report the transition once, when the first sample arrives.
        ++received_;
        if (received_ == 1) {
            auto result = context.health.report(vinc::Health::Healthy, "first_sample_received");
            if (!result) {
                std::cerr << vinc::error_to_string(result.error()) << std::endl;
            }
        }
        std::cout << "sample sequence=" << message->data().sequence.get() << std::endl;
    }

    std::optional<vinc::message_bus::Subscriber<vinc::CounterSample>> subscriber_;
    std::uint64_t received_ = 0;
};

// Register the type name Shell uses to create this module.
REGISTER_MODULE(WatchSubscriber, "watchSubscriber")
