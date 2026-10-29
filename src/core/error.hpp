#pragma once

import std;

namespace cppxls::core {

enum class ErrorCode : std::uint8_t {
  kOk,
  kOpen,
  kRead,
  kParse,
  kOutOfMemory,
  kUnsupportedEncryption,
  kWrongPassword,
  kNullArgument,
  kStreamNotFound,
  kInvalid,
  kWrite,
  kSheetNotFound,
  kBadFormat,
};

struct Error {
  ErrorCode u1_code{ErrorCode::kOk};
  std::string str_message;
};

template <typename T>
using Result = std::expected<T, Error>;

[[nodiscard]] auto fail(ErrorCode e_code, std::string_view str_msg)
    -> std::unexpected<Error>;

[[nodiscard]] auto to_string(ErrorCode e_code) -> std::string_view;

}
