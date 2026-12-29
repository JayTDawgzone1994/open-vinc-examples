#include "common.hpp"
#include <vinc_messages/CounterSample.hpp>
#include <vinc_messages/GrayFrame.hpp>
#include <memory>
#include <mutex>
#include <thread>

using namespace std::chrono_literals;
class PairProbe final : public vinc::BaseModule<vinc::RunMode::Manual> {
    std::optional<vinc::message_bus::Subscriber<vinc::GrayFrame>> images_;
    std::optional<vinc::message_bus::Subscriber<vinc::CounterSample>> ticks_;
    unsigned workers_ = 0;
    std::mutex mutex_;
    unsigned active_ = 0;

    // Protect only shared bookkeeping. Simulate slow I/O outside the lock.
    void process(const char* name, std::chrono::milliseconds delay) {
        {
            std::lock_guard lock(mutex_);
            ++active_;
            std::cout << "begin " << name << " active=" << active_ << " ns=" << lab::now_ns() << std::endl;
        }
        std::this_thread::sleep_for(delay);
        std::lock_guard lock(mutex_);
        --active_;
        std::cout << "end " << name << " active=" << active_ << " ns=" << lab::now_ns() << std::endl;
    }

public:
    PairProbe() : BaseModule("pair") {
    }

    // Two subscriptions on different topics use the same Context.
    vinc::Result<void> on_start(const lab::Args& input) override {
        auto args = input;
        lab::strip(args, "pairProbe");
        if (args.size() != 1 || !lab::number(args[0], workers_, 0, 2)) {
            return std::unexpected(lab::invalid());
        }
        auto images = context.subscribe<vinc::GrayFrame>("camera/preview",
            [this](auto) { process("image", 750ms); });
        if (!images) {
            return std::unexpected(images.error());
        }
        images_.emplace(std::move(*images));
        auto ticks = context.subscribe<vinc::CounterSample>("tutorial/counter",
            [this](auto) { process("tick", 20ms); });
        if (!ticks) {
            return std::unexpected(ticks.error());
        }
        ticks_.emplace(std::move(*ticks));
        return {};
    }

    // Manual mode lets the startup argument choose the worker count.
    vinc::Result<void> main() override {
        return context.pumpLoop({.topic_workers = workers_});
    }

    lab::Reply module_interface(lab::Args) override {
        std::lock_guard lock(mutex_);
        std::cout << "active=" << active_ << std::endl;
        return 0;
    }

    vinc::Result<void> on_stop() override {
        ticks_.reset();
        images_.reset();
        return {};
    }
};

REGISTER_MODULE(PairProbe, "pairProbe")
