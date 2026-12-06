#pragma once

import std;

#include "core/error.hpp"
#include "core/model.hpp"
#include "xlsx/zip.hpp"

namespace cppxls::xlsx {

[[nodiscard]] auto looks_like_zip(std::span<const std::byte> sp_data) -> bool;

[[nodiscard]] auto looks_like_xlsx(std::span<const std::byte> sp_data) -> bool;

[[nodiscard]] auto load_xlsx(std::vector<std::byte> vec_zip,
                             core::OpenMode e_mode)
    -> core::Result<core::Workbook>;

[[nodiscard]] auto open_xlsx_file(
    const std::filesystem::path& pth_file,
    core::OpenMode e_mode = core::OpenMode::eFull,
    std::string_view str_password = {}) -> core::Result<core::Workbook>;

[[nodiscard]] auto open_xlsx_buffer(
    std::span<const std::byte> sp_data,
    core::OpenMode e_mode = core::OpenMode::eFull,
    std::string_view str_password = {}) -> core::Result<core::Workbook>;

[[nodiscard]] auto open_xlsx_owned(
    std::vector<std::byte> vec_data,
    core::OpenMode e_mode = core::OpenMode::eFull,
    std::string_view str_password = {}) -> core::Result<core::Workbook>;

[[nodiscard]] auto parse_xlsx_worksheet(const core::Workbook& wb,
                                        std::size_t st_idx)
    -> core::Result<core::Worksheet>;

[[nodiscard]] auto load_styles_numfmt(
    const ZipFile& zf, std::string_view str_part,
    std::vector<core::FormatInfo>& vec_formats,
    std::vector<core::XfInfo>& vec_xfs) -> core::Result<void>;

[[nodiscard]] auto xlsx_container_to_zip(std::vector<std::byte> vec_data,
                                         std::string_view str_password)
    -> core::Result<std::vector<std::byte>>;

}
