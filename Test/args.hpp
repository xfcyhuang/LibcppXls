#pragma once

import std;

namespace cppxls::test {

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunsafe-buffer-usage"
#endif
[[nodiscard]] auto fn_args(int i4_argc, char** p_argv)
    -> std::vector<std::string_view> {
  std::vector<std::string_view> vec_args{};
  for (int i4_i{0}; i4_i < i4_argc; ++i4_i) {
    vec_args.emplace_back(p_argv[i4_i]);
  }
  return vec_args;
}
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

[[nodiscard]] auto fn_arg_int(std::string_view str_arg) -> int {
  int i4_v{0};
  std::from_chars(str_arg.data(), std::to_address(str_arg.end()), i4_v);
  return i4_v;
}

}
