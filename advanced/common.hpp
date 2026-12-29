#pragma once

#include <vinc/vinc.hpp>
#include <charconv>
#include <chrono>
#include <cstdint>
#include <iostream>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace lab {
using Args = std::vector<std::string>;
using Reply = vinc::Result<vinc::CommandReply>;

inline vinc::Error invalid() {
    return {vinc::module_system::ErrorCode::InvalidArgument,
            vinc::module_system::ErrorOperation::StartHook};
}

// Shell passes the target name first in C++. Python already strips it.
inline void strip(Args& args, std::string_view target) {
    if (!args.empty() && args.front() == target) {
        args.erase(args.begin());
    }
}

inline bool number(std::string_view text, unsigned& out, unsigned low, unsigned high) {
    const auto end = text.data() + text.size();
    const auto parsed = std::from_chars(text.data(), end, out);
    return parsed.ec == std::errc{} && parsed.ptr == end && out >= low && out <= high;
}

inline std::uint64_t now_ns() {
    using namespace std::chrono;
    return duration_cast<nanoseconds>(steady_clock::now().time_since_epoch()).count();
}

inline int failed(const vinc::Error& error) {
    std::cerr << vinc::error_to_string(error) << std::endl;
    return 1;
}
}
