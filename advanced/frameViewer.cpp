#include "common.hpp"
#include <vinc_messages/GrayFrame.hpp>
#include <memory>
#include <thread>

namespace bus = vinc::message_bus;
using Frame = vinc::GrayFrame;

class FrameViewer final : public vinc::BaseModule<vinc::RunMode::FrameworkLoop> {
    std::optional<bus::Subscriber<Frame>> reader_;
    std::optional<bus::LoanedSubscriber<Frame>> direct_;
    bus::SubscriberOptions options_;
    std::string topic_ = "camera/preview";
    std::uint64_t received_ = 0;
    std::uint64_t last_ = 0;
    unsigned delay_ = 0;
    bool dedicated_ = false;
    bool timed_ = false;
    std::vector<std::pair<std::uint64_t, std::uint64_t>> timings_;

    // Both delivery modes validate the same two markers without copying the array.
    template<class Message>
    void receive(const Message& frame) {
        const auto arrival = lab::now_ns();
        const auto& data = frame.data();
        const auto size = data.pixels.size();
        if (size < 2 || size != std::uint64_t(data.width.get()) * data.height.get()
            || data.pixels[0] != 17 || data.pixels[size - 1] != 231) {
            std::cerr << "invalid frame" << std::endl;
            return;
        }
        ++received_;
        last_ = data.sequence.get();
        if (timed_) {
            if (timings_.size() < 210) {
                timings_.emplace_back(last_, arrival - data.sent_ns.get());
            }
        } else {
            std::cout << "frame=" << last_ << " pixels=" << size << " corners=17,231" << std::endl;
        }
        if (delay_) {
            std::this_thread::sleep_for(std::chrono::milliseconds(delay_));
            std::cout << "released=" << last_ << std::endl;
        }
    }

    vinc::Result<void> attach() {
        if (dedicated_) {
            auto sub = context.subscribe_loaned<Frame>("!frontCamera/image",
                [this](const auto& frame) { receive(frame); });
            if (!sub) {
                return std::unexpected(sub.error());
            }
            direct_.emplace(std::move(*sub));
        } else {
            auto sub = context.subscribe<Frame>(topic_,
                [this](std::unique_ptr<Frame> frame) { receive(*frame); }, options_);
            if (!sub) {
                return std::unexpected(sub.error());
            }
            reader_.emplace(std::move(*sub));
        }
        return {};
    }

    int latest() {
        auto message = reader_->get_last();
        if (!message) {
            return lab::failed(message.error());
        }
        std::cout << "latest=" << (*message)->data().sequence.get() << std::endl;
        return 0;
    }

    lab::Reply status() {
        const auto s = reader_ ? reader_->stats() : direct_->stats();
        std::cout << "received=" << received_ << " last=" << last_
                  << " lost=" << s.lost_messages << " gaps=" << s.overwrite_events
                  << " oversized=" << s.oversized_messages << std::endl;
        return vinc::CommandReply::success({{"received", received_}, {"last", last_}});
    }

public:
    // Register the detector only after its instance name has been approved.
    vinc::Result<std::string> on_name(lab::Args& args) override {
        lab::strip(args, "frameViewer");
        if (!args.empty() && args.front() == "second") {
            args.erase(args.begin());
            return "monitor";
        }
        return "detector";
    }

    vinc::Result<void> on_start(const lab::Args& input) override {
        auto args = input;
        lab::strip(args, "frameViewer");
        for (const auto& arg : args) {
            unsigned n = 0;
            if (arg == "new") {
                options_.start = bus::StartPosition::NewOnly;
            } else if (arg == "direct") {
                dedicated_ = true;
            } else if (arg == "timed") {
                timed_ = true;
            } else if (arg.starts_with("limit=") && lab::number(arg.substr(6), n, 1, 4194304)) {
                options_.max_message_bytes = n;
            } else if (arg.starts_with("delay=") && lab::number(arg.substr(6), n, 0, 1500)) {
                delay_ = n;
            } else if (arg.starts_with("@")) {
                topic_ = arg;
            } else {
                return std::unexpected(lab::invalid());
            }
        }
        if ((dedicated_ && (options_.max_message_bytes || topic_.starts_with("@")))
            || (timed_ && topic_.starts_with("@"))) {
            return std::unexpected(lab::invalid());
        }
        return attach();
    }

    // Pause drops the subscription. Resume registers a new reader.
    lab::Reply module_interface(lab::Args args) override {
        lab::strip(args, get_module_name());
        if (!reader_ && !direct_) {
            if (args != lab::Args{"resume"}) {
                return 1;
            }
            auto result = attach();
            if (!result) {
                return lab::failed(result.error());
            }
            std::cout << "resumed" << std::endl;
            return 0;
        }
        if (args == lab::Args{"pause"}) {
            auto result = reader_ ? reader_->close() : direct_->close();
            if (!result) {
                return lab::failed(result.error());
            }
            reader_.reset();
            direct_.reset();
            std::cout << "paused" << std::endl;
            return 0;
        }
        if (timed_ && args == lab::Args{"timings"}) {
            for (const auto& [sequence, ns] : timings_) {
                std::cout << " " << sequence << "=" << ns;
            }
            std::cout << " end timings" << std::endl;
            return 0;
        }
        if (args == lab::Args{"status"}) {
            return status();
        }
        if (reader_ && args == lab::Args{"last"}) {
            return latest();
        }
        return 1;
    }

    // No callback will run after normal shutdown has drained the pump.
    vinc::Result<void> on_stop() override {
        reader_.reset();
        direct_.reset();
        return {};
    }
};

REGISTER_MODULE(FrameViewer, "frameViewer")
