#pragma once

import std;

namespace cppxls::test {

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunsafe-buffer-usage"
#endif
[[nodiscard]] auto fn_args(int i_argc, char** pp_argv)
    -> std::vector<std::string_view> {
  std::vector<std::string_view> vec_args;
  for (int i{0}; i < i_argc; ++i) {
    vec_args.emplace_back(pp_argv[i]);
  }
  return vec_args;
}
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

[[nodiscard]] auto fn_arg_int(std::string_view str_arg) -> int {
  int i_v{0};
  std::from_chars(str_arg.data(), std::to_address(str_arg.end()), i_v);
  return i_v;
}

}
