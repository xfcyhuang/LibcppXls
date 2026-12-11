import std;
import cppxls.core;
import cppxls.xlsx;
import cppxls.test.fixture;

#include "unit_cases.hpp"

namespace cppxls::test::unit {

auto case_zip_eocd_truncated() -> int {
  std::vector<std::byte> vec_junk(16, std::byte{0x41});
  const auto res_zip{cppxls::xlsx::zip_open_owned(std::move(vec_junk))};
  if (res_zip) {
    std::println("expected failure");
    return 1;
  }
  return res_zip.error().e_code == cppxls::core::ErrorCode::kParse ? 0 : 1;
}

auto case_zip_bad_method() -> int {
  const std::vector<std::byte> vec_zip{make_zip({ZipSpec{"a.txt", "x", 0}})};
  std::vector<std::byte> vec_mut{vec_zip};
  for (std::size_t st_i{0}; st_i + 4 <= vec_mut.size(); ++st_i) {
    if (vec_mut[st_i] == std::byte{0x50} &&
        vec_mut[st_i + 1] == std::byte{0x4B} &&
        vec_mut[st_i + 2] == std::byte{0x03} &&
        vec_mut[st_i + 3] == std::byte{0x04}) {
      vec_mut[st_i + 8] = std::byte{99};
      vec_mut[st_i + 9] = std::byte{0};
    }
    if (vec_mut[st_i] == std::byte{0x50} &&
        vec_mut[st_i + 1] == std::byte{0x4B} &&
        vec_mut[st_i + 2] == std::byte{0x01} &&
        vec_mut[st_i + 3] == std::byte{0x02}) {
      vec_mut[st_i + 10] = std::byte{99};
      vec_mut[st_i + 11] = std::byte{0};
    }
  }
  const auto res_zip{cppxls::xlsx::zip_open_owned(std::move(vec_mut))};
  if (!res_zip) {
    std::println("open failed: {}", res_zip.error().str_message);
    return 1;
  }
  const auto res_read{cppxls::xlsx::zip_read_named(*res_zip, "a.txt")};
  return res_read && res_read->size() == 1 && (*res_read)[0] == std::byte{'x'}
             ? 0
             : (res_read ? (std::println("method 99 accepted"), 1)
                         : (std::println("read err {}",
                                         res_read.error().str_message),
                            res_read.error().e_code ==
                                    cppxls::core::ErrorCode::kParse
                                ? 0
                                : 1));
}

auto case_zip_crc_fail() -> int {
  const std::vector<std::byte> vec_zip{
      make_zip({ZipSpec{"a.txt", "hello", 0xDEADBEEF}})};
  const auto res_zip{
      cppxls::xlsx::zip_open_owned(std::vector<std::byte>{vec_zip})};
  if (!res_zip) {
    return 1;
  }
  const auto res_read{cppxls::xlsx::zip_read_named(*res_zip, "a.txt")};
  return !res_read && res_read.error().e_code == cppxls::core::ErrorCode::kParse
             ? 0
             : 1;
}

auto case_zip_missing_entry() -> int {
  const std::vector<std::byte> vec_zip{make_zip({ZipSpec{"a.txt", "x", 0}})};
  const auto res_zip{
      cppxls::xlsx::zip_open_owned(std::vector<std::byte>{vec_zip})};
  if (!res_zip) {
    return 1;
  }
  const auto res_read{cppxls::xlsx::zip_read_named(*res_zip, "nope.xml")};
  return !res_read && res_read.error().e_code ==
                          cppxls::core::ErrorCode::kStreamNotFound
             ? 0
             : 1;
}

}
