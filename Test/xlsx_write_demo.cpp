import std;
import cppxls.core;
import cppxls.xlsx;

#include "args.hpp"

auto main(int i4_argc, char** p_argv) -> int {
  if (i4_argc != 2) {
    std::println("usage: xlsx_write_demo <out.xlsx>");
    return 2;
  }
  const std::vector<std::string_view> vec_args{
      cppxls::test::fn_args(i4_argc, p_argv)};
  cppxls::xlsx::WriteWorkbook wwb_out{};
  cppxls::xlsx::WriteSheet sheet_data{};
  sheet_data.str_name = "Data";
  sheet_data.vec_cells = {
      cppxls::xlsx::WriteCell{
          .u4_row = 0, .u4_col = 0, .e_kind = cppxls::xlsx::WriteKind::eText,
          .str_text = std::string{"hello"}},
      cppxls::xlsx::WriteCell{
          .u4_row = 0, .u4_col = 1, .e_kind = cppxls::xlsx::WriteKind::eText,
          .str_text = std::string{"\xE4\xB8\xAD\xE6\x96\x87\xF0\x9F\x98\x80"}},
      cppxls::xlsx::WriteCell{
          .u4_row = 0, .u4_col = 2, .e_kind = cppxls::xlsx::WriteKind::eText,
          .str_text = std::string{"quote\"inside<>&"}},
      cppxls::xlsx::WriteCell{.u4_row = 1, .u4_col = 0, .fp8_value = 3.5},
      cppxls::xlsx::WriteCell{.u4_row = 1, .u4_col = 1, .fp8_value = -7.0},
      cppxls::xlsx::WriteCell{.u4_row = 1, .u4_col = 2, .fp8_value = 1e-9},
      cppxls::xlsx::WriteCell{.u4_row = 1, .u4_col = 3,
                              .fp8_value = 123456789.25},
      cppxls::xlsx::WriteCell{.u4_row = 2, .u4_col = 0,
                              .e_kind = cppxls::xlsx::WriteKind::eBool,
                              .fp8_value = 1.0},
      cppxls::xlsx::WriteCell{.u4_row = 2, .u4_col = 1,
                              .e_kind = cppxls::xlsx::WriteKind::eBool},
      cppxls::xlsx::WriteCell{
          .u4_row = 0, .u4_col = 4, .e_kind = cppxls::xlsx::WriteKind::eText,
          .str_text = std::string{"line1\r\nline2\tend"}},
      cppxls::xlsx::WriteCell{
          .u4_row = 1, .u4_col = 4, .e_kind = cppxls::xlsx::WriteKind::eText,
          .str_text = std::string{"a\rb"}},
      cppxls::xlsx::WriteCell{
          .u4_row = 2, .u4_col = 4, .e_kind = cppxls::xlsx::WriteKind::eText,
          .str_text = std::string{" \r "}},
      cppxls::xlsx::WriteCell{.u4_row = 6, .u4_col = 4,
                              .e_kind = cppxls::xlsx::WriteKind::eError,
                              .e_errcode = cppxls::core::CellErr::kRef}};
  cppxls::xlsx::WriteSheet sheet_hidden{};
  sheet_hidden.str_name = "\xE9\x9A\x90\xE8\x97\x8F\xE8\xA1\xA8";
  sheet_hidden.e_visibility = cppxls::core::SheetVisibility::kHidden;
  sheet_hidden.vec_cells = {
      cppxls::xlsx::WriteCell{
          .u4_row = 0, .u4_col = 0, .e_kind = cppxls::xlsx::WriteKind::eText,
          .str_text = std::string{"x"}},
      cppxls::xlsx::WriteCell{.u4_row = 1, .u4_col = 0, .fp8_value = 42.0}};
  wwb_out.vec_sheets = {std::move(sheet_data), std::move(sheet_hidden)};
  const auto res_write{cppxls::xlsx::write_workbook_file(vec_args[1], wwb_out)};
  if (!res_write) {
    std::println("write failed: {}", res_write.error().str_message);
    return 1;
  }
  return 0;
}
