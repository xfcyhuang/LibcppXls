#pragma once

import std;

#include "core/error.hpp"

namespace cppxls::writer {

[[nodiscard]] auto build_cfb(std::string_view str_stream_name,
                             std::span<const std::byte> sp_stream)
    -> core::Result<std::vector<std::byte>>;

}
