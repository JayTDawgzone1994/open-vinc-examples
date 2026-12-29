#include "common.hpp"
#include <vinc_messages/GrayFrame.hpp>
#include <memory>
#include <thread>

namespace bus = vinc::message_bus;
using Frame = vinc::GrayFrame;

class FrameCamera final : public vinc::BaseModule<vinc::RunMode::FrameworkLoop> {
    std::optional<bus::Publisher<Frame>> publisher_;
    std::optional<bus::WriteLoan<Frame>> pending_;
    std::uint64_t sent_ = 0;

    // Resize zero-fills the image. Mark opposite corners so the reader can check it.
    vinc::Result<void> fill(Frame& frame, unsigned side) {
        auto& data = frame.data();
        data.width = side;
        data.height = side;
        data.sequence = sent_ + 1;
        auto resized = data.pixels.resize(side * side);
        if (!resized) {
            return std::unexpected(resized.error());
        }
        data.pixels[0] = 17;
        data.pixels[side * side - 1] = 231;
        return {};
    }

    int skipped(bus::PublishStatus reason) {
        if (reason == bus::PublishStatus::NoSubscribers) {
            std::cout << "NoSubscribers" << std::endl;
        } else if (reason == bus::PublishStatus::NotReady) {
            std::cout << "NotReady" << std::endl;
        } else {
            std::cout << "ReaderTimeout" << std::endl;
        }
        return 1;
    }

    int push(unsigned side, bool measure) {
        auto frame = vinc::make_message<Frame>();
        auto filled = fill(*frame, side);
        if (!filled) {
            return lab::failed(filled.error());
        }
        if (measure) {
            auto usage = frame->usage();
            if (!usage) {
                return lab::failed(usage.error());
            }
            std::cout << "pixels=" << side * side << " compact=" << usage->compact_bytes
                      << " allocated=" << usage->allocated_bytes << std::endl;
        }
        frame->data().sent_ns = lab::now_ns();
        auto result = publisher_->push(*frame);
        if (!result) {
            return lab::failed(result.error());
        }
        if (*result != bus::PublishStatus::Published) {
            return skipped(*result);
        }
        ++sent_;
        return 0;
    }

    // Keep the loan alive across Shell commands. A second reservation must fail.
    int prepare(unsigned side) {
        auto next = publisher_->get_next();
        if (!next) {
            return lab::failed(next.error());
        }
        if (!next->available()) {
            return skipped(*next->skip_reason());
        }
        pending_.emplace(std::move(*next));
        auto filled = fill(**pending_, side);
        if (!filled) {
            // Dropping a live loan alone would leave this Publisher blocked.
            pending_.reset();
            publisher_.reset();
            std::cerr << "Restart camera after a failed fill" << std::endl;
            return lab::failed(filled.error());
        }
        return 0;
    }

    int commit() {
        if (!pending_ || !pending_->available()) {
            std::cerr << "No pending loan" << std::endl;
            return 1;
        }
        (*pending_)->data().sent_ns = lab::now_ns();
        auto result = publisher_->commit(*pending_);
        if (!result) {
            if (!pending_->available()) {
                pending_.reset();
            }
            return lab::failed(result.error());
        }
        pending_.reset();
        ++sent_;
        return 0;
    }

    void stats() {
        const auto s = publisher_->stats();
        std::cout << "slots=" << s.effective_slots << " bytes=" << s.max_message_bytes
                  << " shared=" << s.shared_bytes << " readers=" << publisher_->subscriber_count()
                  << " sent=" << sent_ << " collisions=" << s.collisions
                  << " timeouts=" << s.reader_timeouts << " wait_ns=" << s.total_wait_ns << std::endl;
    }

public:
    // Choose a second instance for the shared-budget experiment.
    vinc::Result<std::string> on_name(lab::Args& args) override {
        lab::strip(args, "frameCamera");
        if (!args.empty() && args[0] == "second") {
            args.erase(args.begin());
            return "backCamera";
        }
        return "frontCamera";
    }

    // Each Publisher owns its ring. Omitted sizes use the App defaults.
    vinc::Result<void> on_start(const lab::Args& args) override {
        bus::PublisherOptions options;
        std::string topic = "camera/preview";
        for (const auto& arg : args) {
            unsigned n = 0;
            if (arg == "mismatch") {
                topic = "tutorial/counter";
            } else if (arg == "lazy") {
                options.allocation = bus::Allocation::Lazy;
            } else if (arg == "direct") {
                topic = "!detector/image";
            } else if (arg.starts_with("slots=") && lab::number(arg.substr(6), n, 1, 32)) {
                options.slots = n;
            } else if (arg.starts_with("mib=") && lab::number(arg.substr(4), n, 1, 4)) {
                options.max_message_bytes = n * 1024 * 1024;
            } else if (arg.starts_with("wait=") && lab::number(arg.substr(5), n, 0, 1000)) {
                options.reader_wait_timeout = std::chrono::milliseconds(n);
            } else {
                return std::unexpected(lab::invalid());
            }
        }
        auto pub = context.advertise<Frame>(topic, options);
        if (!pub) {
            return std::unexpected(pub.error());
        }
        publisher_.emplace(std::move(*pub));
        return {};
    }

    // push/loan [side] [count] [gap_ms], or split one loan into prepare and commit.
    lab::Reply module_interface(lab::Args args) override {
        lab::strip(args, get_module_name());
        if (!publisher_ || args.empty()) {
            return 1;
        }
        if (args == lab::Args{"stats"}) {
            stats();
            return 0;
        }
        if (args == lab::Args{"commit"}) {
            if (commit()) {
                return 1;
            }
            std::cout << "committed=" << sent_ << std::endl;
            return 0;
        }
        unsigned side = 64;
        unsigned count = 1;
        unsigned gap = 0;
        if (args.size() > 4 || (args.size() > 1 && !lab::number(args[1], side, 2, 1536))
            || (args.size() > 2 && !lab::number(args[2], count, 1, 1000))
            || (args.size() > 3 && !lab::number(args[3], gap, 0, 1000)) || count * gap > 3500) {
            return 1;
        }
        if (args[0] == "prepare" && args.size() <= 2) {
            if (prepare(side)) {
                return 1;
            }
            std::cout << "prepared=" << sent_ + 1 << std::endl;
            return 0;
        }
        if (args[0] != "push" && args[0] != "loan") {
            return 1;
        }
        for (unsigned i = 0; i < count && context.living(); ++i) {
            if (i && gap) {
                std::this_thread::sleep_for(std::chrono::milliseconds(gap));
            }
            if (args[0] == "push") {
                if (push(side, count == 1)) {
                    return 1;
                }
            } else if (prepare(side) || commit()) {
                return 1;
            }
        }
        std::cout << "published=" << sent_ << std::endl;
        return 0;
    }

    // Retire the ring even if the user exits before commit.
    vinc::Result<void> on_stop() override {
        pending_.reset();
        publisher_.reset();
        return {};
    }
};

REGISTER_MODULE(FrameCamera, "frameCamera")
