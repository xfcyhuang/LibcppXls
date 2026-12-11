#pragma once

import std;
import cppxls.core;
import cppxls.xls;

namespace cppxls::test::unit {

inline namespace detail {

constexpr std::size_t kStPad{4200};

auto globals_then(std::vector<std::byte> vec_tail) -> std::vector<std::byte>;

auto open_wb(const std::vector<std::byte>& vec_ole)
    -> cppxls::core::Result<cppxls::core::Workbook>;

auto sheet_cell(const cppxls::core::Worksheet& ws_source, std::uint32_t u4_row,
                std::uint32_t u4_col) -> const cppxls::core::Cell*;

auto open_wb_mode(const std::vector<std::byte>& vec_ole,
                  cppxls::core::OpenMode e_mode)
    -> cppxls::core::Result<cppxls::core::Workbook>;

auto worksheets_equal(const cppxls::core::Worksheet& ws_a,
                      const cppxls::core::Worksheet& ws_b) -> bool;

auto write_ok(const cppxls::xls::WriteWorkbook& wwb_source)
    -> cppxls::core::Result<std::vector<std::byte>>;

auto open_xlsx_wb(const std::vector<std::byte>& vec_zip)
    -> cppxls::core::Result<cppxls::core::Workbook>;

auto fn_xl_hex(const std::string& str_v) -> std::string;

auto t_hex(std::string_view str_hex) -> std::vector<std::byte>;

auto t_agile_ole(std::span<const std::byte> sp_zip, std::string_view str_pw,
                 std::uint32_t u4_spin,
                 std::size_t st_secret_units = 32)
    -> std::vector<std::byte>;

auto t_std_ole(std::span<const std::byte> sp_zip, std::string_view str_pw)
    -> cppxls::core::Result<std::vector<std::byte>>;

[[nodiscard]] auto fn_scan_trace_esc(std::string_view str_in) -> std::string;

}

}
