import std;
import cppxls.core;

#include "unit_cases.hpp"

namespace cppxls::test::unit {

auto case_fs_atomic_write() -> int {
  const std::filesystem::path pth_tmp{"fs_atomic_case.tmp"};
  std::error_code ec_remove{};
  std::filesystem::remove(pth_tmp, ec_remove);
  const std::vector<std::byte> vec_a{std::byte{1}, std::byte{2}};
  auto res_a{cppxls::core::write_file_bytes(pth_tmp, vec_a)};
  if (!res_a) {
    std::println("first write failed: {}", res_a.error().str_message);
    return 1;
  }
  const std::vector<std::byte> vec_b{std::byte{9}};
  auto res_b{cppxls::core::write_file_bytes(pth_tmp, vec_b)};
  if (!res_b) {
    std::println("overwrite failed: {}", res_b.error().str_message);
    return 1;
  }
  const auto res_read{cppxls::core::read_file_bytes(pth_tmp)};
  if (!res_read || *res_read != vec_b) {
    std::println("replaced content wrong");
    return 1;
  }
  std::filesystem::remove(pth_tmp, ec_remove);
  std::filesystem::directory_iterator it_dir{"."};
  for (const auto& dentry_cur : it_dir) {
    const std::string str_name{dentry_cur.path().filename().string()};
    if (str_name.starts_with("fs_atomic_case.") && str_name.ends_with(".tmp")) {
      std::println("temp file left behind: {}", str_name);
      return 1;
    }
  }
  return 0;
}

auto case_utf8_valid() -> int {
  constexpr std::array<std::pair<std::string_view, bool>, 44> arr_cases{
      {{"", true},
       {"a", true},
       {"\x7F", true},
       {"ab", true},
       {"\x80", false},
       {"\xBF", false},
       {"a\x80", false},
       {"\xC0\x80", false},
       {"\xC0\xAF", false},
       {"\xC1\xBF", false},
       {"\xC2\x80", true},
       {"\xC2\xBF", true},
       {"\xDF\xBF", true},
       {"\xC2", false},
       {"\xC2x", false},
       {"\xE0\x80\x80", false},
       {"\xE0\x9F\xBF", false},
       {"\xE0\xA0\x80", true},
       {"\xED\x9F\xBF", true},
       {"\xED\xA0\x80", false},
       {"\xED\xBF\xBF", false},
       {"\xEE\x80\x80", true},
       {"\xEF\xBF\xBD", true},
       {"\xEF\xBF\xBF", true},
       {"\xE4\xB8", false},
       {"\xE4\xB8\xAD", true},
       {"\xF0\x80\x80\x80", false},
       {"\xF0\x8F\xBF\xBF", false},
       {"\xF0\x90\x80\x80", true},
       {"\xF4\x8F\xBF\xBF", true},
       {"\xF4\x90\x80\x80", false},
       {"\xF5\x80\x80\x80", false},
       {"\xF8\x88\x80\x80\x80", false},
       {"\xFE", false},
       {"\xFF", false},
       {"\xE4\xB8\xAD\xE6\x96\x87", true},
       {"\xF0\x9F\x98\x80", true},
       {"tab\tlf\ncr\r", true},
       {"\xEF\xBF\xBD" "bad\xC3", false},
       {"a\xF0\x9F\x98\x80\xE4\xB8\xADz", true},
       {"\xF4\x8F\xBF\xBE", true},
       {"\xEF\xB7\x90", true},
       {"\xC2\x80\xC2\x80\xDF\xBF", true},
       {"\xE4\xB8\xAD\x80", false}}};
  for (std::size_t st_i{0}; st_i < arr_cases.size(); ++st_i) {
    const auto& [str_sample, b_want] = arr_cases[st_i];
    if (cppxls::core::utf8_valid(str_sample) != b_want) {
      std::println("utf8_valid disagrees on sample {}", st_i);
      return 1;
    }
  }
  constexpr std::array<std::string_view, 12> arr_units{
      "\xC2\x80",     "\xC2\xBF",     "\xDF\xBF",     "\xE0\xA0\x80",
      "\xED\x9F\xBF", "\xEE\x80\x80", "\xEF\xB7\x90", "\xEF\xBF\xBD",
      "\xEF\xBF\xBF", "\xF0\x90\x80\x80", "\xF4\x8F\xBF\xBE",
      "\xF4\x8F\xBF\xBF"};
  for (std::size_t st_i{0}; st_i < arr_units.size(); ++st_i) {
    for (std::size_t st_len{1}; st_len < arr_units[st_i].size(); ++st_len) {
      if (cppxls::core::utf8_valid(arr_units[st_i].substr(0, st_len))) {
        std::println("utf8_valid accepts prefix {} of unit sample {}", st_len,
                     st_i);
        return 1;
      }
    }
  }
  std::string str_s{};
  str_s.resize(4);
  std::u16string str16_scratch{};
  std::size_t st_checked{0};
  const auto fn_mismatch{[&](std::size_t st_len) -> bool {
    const std::string_view str_view{str_s.data(), st_len};
    if (str_view.find("\xEF\xBF\xBD") != std::string_view::npos) {
      return false;
    }
    st_checked += 1;
    str16_scratch.clear();
    cppxls::core::encode_utf16_to(str16_scratch, str_view);
    const bool b_ref{str16_scratch.find(u'\uFFFD') == std::u16string::npos};
    if (cppxls::core::utf8_valid(str_view) == b_ref) {
      return false;
    }
    std::string str_hex{};
    for (const char ch_in : str_view) {
      str_hex += std::format("{:02X} ", static_cast<std::uint8_t>(ch_in));
    }
    std::println("utf8_valid disagrees with encode_utf16 on [{}]", str_hex);
    return true;
  }};
  constexpr std::array<std::uint8_t, 4> arr_tail{0x7F, 0x80, 0xBF, 0xC0};
  for (std::uint32_t u4_a{0}; u4_a <= 0xFF; ++u4_a) {
    str_s[0] = static_cast<char>(u4_a);
    if (fn_mismatch(1)) {
      return 1;
    }
    for (std::uint32_t u4_b{0}; u4_b <= 0xFF; ++u4_b) {
      str_s[1] = static_cast<char>(u4_b);
      if (fn_mismatch(2)) {
        return 1;
      }
      for (const std::uint8_t u1_c : arr_tail) {
        str_s[2] = static_cast<char>(u1_c);
        if (fn_mismatch(3)) {
          return 1;
        }
        for (const std::uint8_t u1_d : arr_tail) {
          str_s[3] = static_cast<char>(u1_d);
          if (fn_mismatch(4)) {
            return 1;
          }
        }
      }
    }
  }
  constexpr std::array<std::uint8_t, 16> arr_alpha{
      0x00, 0x41, 0x7F, 0x80, 0xBF, 0xC0, 0xC2, 0xDF,
      0xE0, 0xE4, 0xED, 0xEF, 0xF0, 0xF4, 0xF5, 0xFF};
  for (const std::uint8_t u1_a : arr_alpha) {
    str_s[0] = static_cast<char>(u1_a);
    if (fn_mismatch(1)) {
      return 1;
    }
    for (const std::uint8_t u1_b : arr_alpha) {
      str_s[1] = static_cast<char>(u1_b);
      if (fn_mismatch(2)) {
        return 1;
      }
      for (const std::uint8_t u1_c : arr_alpha) {
        str_s[2] = static_cast<char>(u1_c);
        if (fn_mismatch(3)) {
          return 1;
        }
      }
    }
  }
  const std::size_t st_expect{
      0x100 + 0x100 * 0x100 * (1 + arr_tail.size() * (1 + arr_tail.size())) +
      arr_alpha.size() * (1 + arr_alpha.size() * (1 + arr_alpha.size()))};
  if (st_checked != st_expect) {
    std::println("differential sweep checked {} want {}", st_checked,
                 st_expect);
    return 1;
  }
  return 0;
}

}
