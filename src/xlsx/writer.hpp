#pragma once

import std;

#include "core/error.hpp"

namespace cppxls::xlsx {

enum class WriteKind : std::uint8_t {
  eNumber,
  eText,
  eBool,
  eError,
};

struct WriteCell {
  std::uint32_t u4_row{0};
  std::uint32_t u4_col{0};
  WriteKind e_kind{WriteKind::eNumber};
  double fp8_value{0.0};
  std::string str_text{};
  std::uint8_t u1_errcode{0};
};

struct WriteSheet {
  std::string str_name{};
  std::uint8_t u1_visibility{0};
  std::vector<WriteCell> vec_cells{};
};

struct WriteWorkbook {
  std::vector<WriteSheet> vec_sheets{};
  bool b_1904{false};
};

[[nodiscard]] auto write_workbook_bytes(const WriteWorkbook& wb)
    -> core::Result<std::vector<std::byte>>;

[[nodiscard]] auto write_workbook_file(const std::filesystem::path& pth_file,
                                       const WriteWorkbook& wb)
    -> core::Result<void>;

namespace detail {

struct ZipItem {
  std::string str_name{};
  std::string str_data{};
};

[[nodiscard]] auto zip_pack(std::vector<ZipItem> vec_items,
                            std::uint64_t u8_field_max)
    -> core::Result<std::vector<std::byte>>;

}

}
