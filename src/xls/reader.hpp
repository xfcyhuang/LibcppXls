#pragma once

import std;

#include "core/error.hpp"
#include "core/model.hpp"
#include "ole/ole.hpp"

namespace cppxls::xls {

[[nodiscard]] auto read_workbook_stream(const ole::OleFile& ole_file)
    -> core::Result<std::vector<std::byte>>;

[[nodiscard]] auto open_workbook_file(const std::filesystem::path& pth_file)
    -> core::Result<core::Workbook>;

[[nodiscard]] auto open_workbook_buffer(std::span<const std::byte> sp_data)
    -> core::Result<core::Workbook>;

[[nodiscard]] auto open_workbook_owned(std::vector<std::byte> vec_data)
    -> core::Result<core::Workbook>;

[[nodiscard]] auto open_workbook_file(const std::filesystem::path& pth_file,
                                      core::OpenMode e_mode)
    -> core::Result<core::Workbook>;

[[nodiscard]] auto open_workbook_buffer(std::span<const std::byte> sp_data,
                                        core::OpenMode e_mode)
    -> core::Result<core::Workbook>;

[[nodiscard]] auto open_workbook_owned(std::vector<std::byte> vec_data,
                                       core::OpenMode e_mode)
    -> core::Result<core::Workbook>;

[[nodiscard]] auto open_workbook_file(const std::filesystem::path& pth_file,
                                      std::string_view str_password)
    -> core::Result<core::Workbook>;

[[nodiscard]] auto open_workbook_buffer(std::span<const std::byte> sp_data,
                                        std::string_view str_password)
    -> core::Result<core::Workbook>;

[[nodiscard]] auto open_workbook_owned(std::vector<std::byte> vec_data,
                                       std::string_view str_password)
    -> core::Result<core::Workbook>;

[[nodiscard]] auto open_workbook_file(const std::filesystem::path& pth_file,
                                      core::OpenMode e_mode,
                                      std::string_view str_password)
    -> core::Result<core::Workbook>;

[[nodiscard]] auto open_workbook_buffer(std::span<const std::byte> sp_data,
                                        core::OpenMode e_mode,
                                        std::string_view str_password)
    -> core::Result<core::Workbook>;

[[nodiscard]] auto open_workbook_owned(std::vector<std::byte> vec_data,
                                       core::OpenMode e_mode,
                                       std::string_view str_password)
    -> core::Result<core::Workbook>;

[[nodiscard]] auto parse_worksheet(const core::Workbook& wb, std::size_t st_idx)
    -> core::Result<core::Worksheet>;

}
