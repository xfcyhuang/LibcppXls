#pragma once

import std;

#include "core/error.hpp"
#include "core/xml.hpp"
#include "xls/reader.hpp"
#include "xlsx/zip.hpp"

namespace cppxls::xlsx {

struct SeqCell {
  std::uint32_t u4_row{0};
  std::uint32_t u4_col{0};
  xls::Record e_id{xls::Record::kBlank};
  double fp8_value{0.0};
  std::string_view str_text{};
  std::string_view str_formula{};
  std::uint8_t u1_errcode{0};
  std::uint16_t u2_xf{0};
  bool b_bool{false};
  bool b_err{false};
  bool b_text{false};
};

struct SeqStream {
  std::vector<std::byte> vec_zip;
  std::vector<std::byte> vec_part;
  std::vector<std::string> vec_sst;
  std::vector<std::string> vec_sheet_names;
  std::vector<std::string> vec_sheet_parts;
  std::vector<xls::FormatInfo> vec_formats;
  std::vector<xls::XfInfo> vec_xfs;
  std::shared_ptr<ZipFile> sp_zf{};
  std::optional<core::XmlCursor> opt_cur;
  std::string str_scratch;
  std::string str_scratch_f;
  std::size_t st_sheet{0};
  std::uint32_t u4_row_cur{0};
  std::uint32_t u4_next_row{0};
  std::uint32_t u4_next_col{0};
  bool b_in_sheet{false};
  bool b_sheet_done{false};
  bool b_root_closed{false};
  bool b_1904{false};
};

[[nodiscard]] auto seq_open_file(const std::filesystem::path& pth_file,
                                 std::string_view str_password)
    -> core::Result<SeqStream>;

[[nodiscard]] auto seq_open_buffer(std::span<const std::byte> sp_data,
                                   std::string_view str_password)
    -> core::Result<SeqStream>;

[[nodiscard]] auto seq_open_owned(std::vector<std::byte> vec_data,
                                 std::string_view str_password)
    -> core::Result<SeqStream>;

[[nodiscard]] auto seq_attach(std::shared_ptr<ZipFile> sp_zf)
    -> core::Result<SeqStream>;

[[nodiscard]] auto seq_sheet_next(SeqStream& stream)
    -> core::Result<std::optional<std::string_view>>;

[[nodiscard]] auto seq_cell_next(SeqStream& stream)
    -> core::Result<std::optional<SeqCell>>;

}
