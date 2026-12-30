#pragma once

// Errors for operations that can fail in a correct program. Programmer errors assert instead (config.hpp).
//
//   if (!info.is_copyable()) {
//       return make_error(ErrorCode::NotSupported, "component {} cannot be copied", name);
//   }

#include <expected>
#include <format>
#include <string>
#include <string_view>
#include <utility>

namespace bytee::runtime {

enum class ErrorCode {
    InvalidArgument,  // an impossible description
    NotSupported,     // possible in general, but not for this (a prefab with a component that cannot be copied)
    CapacityExceeded, // a fixed capacity is used up (a physics world's bodies)
};

[[nodiscard]] std::string_view to_string(ErrorCode code) noexcept;

struct Error {
    ErrorCode code = ErrorCode::InvalidArgument;
    std::string message;
};

template <class Value_>
using Result = std::expected<Value_, Error>;

// Creates an error with a formatted message: `return make_error(ErrorCode::InvalidArgument, "width {}", width);`
template <class... Args_>
[[nodiscard]] std::unexpected<Error> make_error(ErrorCode code, std::format_string<Args_...> format, Args_&&... args) {
    return std::unexpected<Error>{Error{code, std::format(format, std::forward<Args_>(args)...)}};
}

} // namespace bytee::runtime
