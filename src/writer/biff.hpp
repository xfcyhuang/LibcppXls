#pragma once

import std;

#include "core/cell.hpp"
#include "core/error.hpp"

namespace cppxls::writer {

struct WriteCell {
  std::uint16_t u2_row{0};
  std::uint16_t u2_col{0};
  std::optional<std::string> opt_str{};
  double fp8_value{0.0};
};

struct WriteSheet {
  std::string str_name{};
  std::vector<WriteCell> vec_cells{};
  std::vector<core::MergeRange> vec_merges{};
};

struct WriteWorkbook {
  std::vector<WriteSheet> vec_sheets{};
};

enum class SaveMode : std::uint8_t {
  eFull,
  eFastWrite,
};

[[nodiscard]] auto write_workbook_bytes(const WriteWorkbook& wb)
    -> core::Result<std::vector<std::byte>>;

[[nodiscard]] auto write_workbook_file(const std::filesystem::path& pth_file,
                                       const WriteWorkbook& wb)
    -> core::Result<void>;

[[nodiscard]] auto write_workbook_bytes(const WriteWorkbook& wb,
                                        SaveMode e_mode)
    -> core::Result<std::vector<std::byte>>;

[[nodiscard]] auto write_workbook_file(const std::filesystem::path& pth_file,
                                       const WriteWorkbook& wb,
                                       SaveMode e_mode) -> core::Result<void>;

}
