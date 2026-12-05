#pragma once

import std;

#include "core/error.hpp"
#include "xls/reader.hpp"
#include "xlsx/zip.hpp"

namespace cppxls::xlsx {

using xls::Record;
using xls::kU4SstNone;
using xls::Cell;
using xls::SheetInfo;
using xls::RowData;
using xls::MergeRange;
using xls::ColInfoRec;
using xls::Worksheet;
using xls::Workbook;
using xls::FontInfo;
using xls::FormatInfo;
using xls::XfInfo;
using xls::OpenMode;
[[nodiscard]] auto looks_like_zip(std::span<const std::byte> sp_data) -> bool;

[[nodiscard]] auto looks_like_xlsx(std::span<const std::byte> sp_data) -> bool;

[[nodiscard]] auto load_xlsx(std::vector<std::byte> vec_zip, OpenMode e_mode)
    -> core::Result<Workbook>;

[[nodiscard]] auto open_xlsx_file(const std::filesystem::path& pth_file,
                                  OpenMode e_mode = OpenMode::eFull,
                                  std::string_view str_password = {})
    -> core::Result<Workbook>;

[[nodiscard]] auto open_xlsx_buffer(std::span<const std::byte> sp_data,
                                    OpenMode e_mode = OpenMode::eFull,
                                    std::string_view str_password = {})
    -> core::Result<Workbook>;

[[nodiscard]] auto open_xlsx_owned(std::vector<std::byte> vec_data,
                                   OpenMode e_mode = OpenMode::eFull,
                                   std::string_view str_password = {})
    -> core::Result<Workbook>;

[[nodiscard]] auto parse_xlsx_worksheet(const Workbook& wb, std::size_t st_idx)
    -> core::Result<Worksheet>;

[[nodiscard]] auto load_styles_numfmt(const ZipFile& zf,
                                      std::string_view str_part,
                                      std::vector<FormatInfo>& vec_formats,
                                      std::vector<XfInfo>& vec_xfs)
    -> core::Result<void>;

[[nodiscard]] auto xlsx_container_to_zip(std::vector<std::byte> vec_data,
                                         std::string_view str_password)
    -> core::Result<std::vector<std::byte>>;

}
