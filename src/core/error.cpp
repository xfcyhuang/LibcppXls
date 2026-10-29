import std;

#include "core/error.hpp"

namespace cppxls::core {

auto fail(ErrorCode e_code, std::string_view str_msg)
    -> std::unexpected<Error> {
  return std::unexpected<Error>{Error{e_code, std::string{str_msg}}};
}

auto to_string(ErrorCode e_code) -> std::string_view {
  using enum ErrorCode;
  switch (e_code) {
    case kOk: return "no error";
    case kOpen: return "unable to open file";
    case kRead: return "unable to read from file";
    case kParse: return "unable to parse file";
    case kOutOfMemory: return "out of memory";
    case kUnsupportedEncryption: return "unsupported encryption scheme";
    case kWrongPassword: return "wrong password";
    case kNullArgument: return "null argument";
    case kStreamNotFound: return "ole stream not found";
    case kInvalid: return "invalid argument";
    case kWrite: return "unable to write file";
    case kSheetNotFound: return "worksheet not found";
    case kBadFormat: return "cannot detect workbook format";
  }
  std::unreachable();
}

}
