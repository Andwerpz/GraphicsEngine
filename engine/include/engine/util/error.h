#pragma once
#include <source_location>
#include <string>

namespace engine::util {

[[noreturn]] void throw_error(
    const std::string& message,
    std::source_location location = std::source_location::current()
);

}