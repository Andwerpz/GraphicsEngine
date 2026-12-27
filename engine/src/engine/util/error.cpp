#include <engine/util/error.h>
#include <cpptrace/cpptrace.hpp>
#include <stdexcept>
#include <string>
#include <iostream>

namespace engine::util {

[[noreturn]]
void throw_error(
    const std::string& message,
    std::source_location location
) {
    cpptrace::generate_trace().print();
    throw std::runtime_error(
        std::string(location.file_name()) + ":" +
        std::to_string(location.line()) + " : " +
        message
    );
}

}