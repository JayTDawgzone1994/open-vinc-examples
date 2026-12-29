#include "common.hpp"
#include <vinc_messages/CounterSample.hpp>
#include <memory>
#include <thread>

using namespace std::chrono_literals;

class LoopProbe final : public vinc::BaseModule<vinc::RunMode::Manual> {
    using Clock = std::chrono::steady_clock;
    std::optional<vinc::message_bus::Subscriber<vinc::CounterSample>> reader_;
    std::optional<Clock::time_point> last_;
    bool stale_ = false;
    bool pause_ = false;
    bool done_ = false;

    // Record a transition, not a stream of identical health reports.
    void sample(std::unique_ptr<vinc::CounterSample> message) {
        if (!last_ || stale_) {
            auto report = context.health.report(vinc::Health::Healthy, "receiving");
            if (!report) {
                lab::failed(report.error());
                return;
            }
        }
        last_ = Clock::now();
        stale_ = false;
        std::cout << "sample=" << message->data().sequence.get() << std::endl;
    }

    vinc::Result<void> check_age() {
        if (last_ && !stale_ && Clock::now() - *last_ >= 2s) {
            auto report = context.health.report(vinc::Health::Degraded, "no_sample_2s");
            if (!report) {
                return report;
            }
            stale_ = true;
            std::cout << "stale after 2s" << std::endl;
        }
        return {};
    }

public:
    // Naming runs before Context services are available.
    vinc::Result<std::string> on_name(lab::Args& args) override {
        lab::strip(args, "loopProbe");
        std::cout << "on_name probe" << std::endl;
        return "probe";
    }

    // Fail before acquiring resources when the tutorial requests a bad startup.
    vinc::Result<void> on_start(const lab::Args& args) override {
        std::cout << "on_start mid=" << get_mid() << std::endl;
        if (!args.empty()) {
            std::cerr << "rejected start argument" << std::endl;
            return std::unexpected(lab::invalid());
        }
        auto sub = context.subscribe<vinc::CounterSample>("tutorial/counter",
            [this](auto message) { sample(std::move(message)); });
        if (!sub) {
            return std::unexpected(sub.error());
        }
        reader_.emplace(std::move(*sub));
        return context.health.report(vinc::Health::Healthy, "waiting");
    }

    // The application owns dispatch and wakes periodically to check the sample age.
    vinc::Result<void> main() override {
        std::cout << "main running" << std::endl;
        while (context.living() && !done_) {
            auto batch = context.pumpOnce();
            if (!batch) {
                return std::unexpected(batch.error());
            }
            if (batch->stopped || done_) {
                break;
            }
            if (std::exchange(pause_, false)) {
                std::cout << "paused 1s" << std::endl;
                std::this_thread::sleep_for(1s);
                std::cout << "dispatch resumed" << std::endl;
            }
            auto check = check_age();
            if (!check) {
                return check;
            }
            if (!batch->callbacks && !batch->commands) {
                auto waited = context.waitForWork(Clock::now() + 100ms);
                if (!waited) {
                    return waited;
                }
            }
        }
        return {};
    }

    // The pause is bounded because the same loop must resume to accept commands.
    lab::Reply module_interface(lab::Args args) override {
        lab::strip(args, get_module_name());
        if (args == lab::Args{"pause"}) {
            pause_ = true;
        } else if (args == lab::Args{"finish"}) {
            done_ = true;
        } else {
            return 1;
        }
        std::cout << "command=" << args[0] << std::endl;
        return 0;
    }

    // Normal completion drains dispatch before this hook.
    vinc::Result<void> on_stop() override {
        reader_.reset();
        std::cout << "on_stop probe" << std::endl;
        return {};
    }
};

REGISTER_MODULE(LoopProbe, "loopProbe")
