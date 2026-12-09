import std;
import cppxls.core;
import cppxls.ole;
import cppxls.xls;
import cppxls.test.fixture;

#include "unit_cases.hpp"

namespace cppxls::test::unit {

auto case_dir_surrogate() -> int {
  cppxls::test::OleSpec spec{default_spec()};
  ByteBuilder bb_name;
  fn_bb_u2(bb_name, 0xD801);
  fn_bb_u2(bb_name, 0xDC02);
  fn_bb_u2(bb_name, 0);
  spec.vec_extra_name = fn_bb_take(bb_name);
  const std::vector<std::byte> vec_ole{
      make_ole(bof_globals(), spec)};
  auto res{cppxls::ole::open_buffer(vec_ole)};
  if (!res) {
    std::println("ole open failed: {}", res.error().str_message);
    return 1;
  }
  for (const cppxls::ole::OleEntry& entry : res->vec_entries) {
    if (entry.str_name == "\xF0\x90\x90\x82") {
      return 0;
    }
  }
  std::print("names:");
  for (const cppxls::ole::OleEntry& entry : res->vec_entries) {
    std::print(" [{}]", entry.str_name);
  }
  std::println("");
  return 1;
}

auto case_masked_error() -> int {
  cppxls::test::OleSpec spec{default_spec()};
  spec.u4_start = 0x00ABCDEF;
  spec.b_size_from_stream = false;
  spec.u8_size = 5000;
  const std::vector<std::byte> vec_ole{make_ole(bof_globals(), spec)};
  auto res_ole{cppxls::ole::open_buffer(vec_ole)};
  if (!res_ole) {
    std::println("ole open failed: {}", res_ole.error().str_message);
    return 1;
  }
  auto res{cppxls::xls::read_workbook_stream(*res_ole)};
  if (res || res.error().e_code != cppxls::core::ErrorCode::kParse) {
    std::println("error code {}",
                 res ? 0 : static_cast<int>(res.error().e_code));
    return 1;
  }
  return 0;
}

auto case_hostile_fat() -> int {
  std::vector<std::byte> vec_ole(512, std::byte{0});
  const std::array<std::uint8_t, 8> karr_sig{0xD0, 0xCF, 0x11, 0xE0,
                                             0xA1, 0xB1, 0x1A, 0xE1};
  for (std::size_t st_i{0}; st_i < karr_sig.size(); ++st_i) {
    vec_ole[st_i] = static_cast<std::byte>(karr_sig[st_i]);
  }
  vec_ole[30] = static_cast<std::byte>(9);
  vec_ole[32] = static_cast<std::byte>(6);
  vec_ole[68] = static_cast<std::byte>(0xFE);
  vec_ole[69] = static_cast<std::byte>(0xFF);
  vec_ole[70] = static_cast<std::byte>(0xFF);
  vec_ole[71] = static_cast<std::byte>(0xFF);
  const std::uint32_t ku4_fat{0x40000000};
  vec_ole[44] = static_cast<std::byte>(ku4_fat);
  vec_ole[45] = static_cast<std::byte>(ku4_fat >> 8);
  vec_ole[46] = static_cast<std::byte>(ku4_fat >> 16);
  vec_ole[47] = static_cast<std::byte>(ku4_fat >> 24);
  auto res{cppxls::ole::open_buffer(vec_ole)};
  if (res || res.error().e_code != cppxls::core::ErrorCode::kParse) {
    std::println("error code {}",
                 res ? 0 : static_cast<int>(res.error().e_code));
    return 1;
  }
  return 0;
}

auto case_cfb_name_validation() -> int {
  ByteBuilder bb_data;
  fn_bb_raw(bb_data, "data");
  const std::vector<std::byte> vec_data{fn_bb_take(bb_data)};
  auto res_long{cppxls::ole::build_cfb(std::string(32, 'X'), vec_data)};
  if (res_long) {
    std::println("32-unit stream name accepted");
    return 1;
  }
  auto res_empty{cppxls::ole::build_cfb("", vec_data)};
  if (res_empty) {
    std::println("empty stream name accepted");
    return 1;
  }
  auto res_ok{cppxls::ole::build_cfb("Workbook", vec_data)};
  if (!res_ok || res_ok->size() != 2560) {
    std::println("valid stream name rejected size {}",
                 res_ok ? res_ok->size() : 0);
    return 1;
  }
  return 0;
}

}
