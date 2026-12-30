#include <bytee/runtime/error.hpp>

namespace bytee::runtime {

std::string_view to_string(ErrorCode code) noexcept {
    switch (code) {
    case ErrorCode::InvalidArgument: return "invalid argument";
    case ErrorCode::NotSupported: return "not supported";
    case ErrorCode::CapacityExceeded: return "capacity exceeded";
    }
    return "unknown error";
}

} // namespace bytee::runtime
