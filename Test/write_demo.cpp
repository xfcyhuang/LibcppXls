import std;
import cppxls.core;
import cppxls.xls;

#include "args.hpp"

namespace {

auto fixture() -> cppxls::xls::WriteWorkbook {
  cppxls::xls::WriteWorkbook wb;
  cppxls::xls::WriteFont font_body;
  font_body.str_name = "Arial";
  font_body.u2_height = 220;
  cppxls::xls::WriteFont font_title;
  font_title.str_name = "\xE5\xAE\x8B\xE4\xBD\x93";
  font_title.u2_height = 280;
  font_title.e_attr = cppxls::core::FontAttr::kItalic;
  font_title.u2_bold = 0x02BC;
  font_title.u1_charset = 134;
  font_title.u1_family = 3;
  cppxls::xls::WriteFont font_note;
  font_note.str_name = "Calibri";
  font_note.e_attr = static_cast<cppxls::core::FontAttr>(0x0008);
  font_note.e_underline = cppxls::core::FontUnderline::kSingle;
  wb.vec_fonts = {std::move(font_body), std::move(font_title),
                  std::move(font_note)};
  cppxls::xls::WriteSheet sheet_data;
  sheet_data.str_name = "Data";
  cppxls::xls::WriteCell cell_cn{
      .u4_row = 1, .u4_col = 0, .u2_font = 2,
      .opt_str = std::string{"\xE4\xB8\xAD\xE6\x96\x87\xF0\x9F\x98\x80"}};
  cppxls::xls::WriteCell cell_neg{.u4_row = 1, .u4_col = 2,
                                     .fp8_value = -2.25};
  cppxls::xls::WriteCell cell_sum{
      .u4_row = 2, .u4_col = 1, .opt_formula = std::string{"=SUM(B1:B2)*2"},
      .fp8_value = 3.0};
  cppxls::xls::WriteCell cell_round{
      .u4_row = 2, .u4_col = 2, .opt_formula = std::string{"=ROUND(C2,1)"},
      .fp8_value = -2.3};
  cppxls::xls::WriteCell cell_pow{
      .u4_row = 3, .u4_col = 0, .opt_formula = std::string{"=B1+C2^2"},
      .fp8_value = 6.5625};
  sheet_data.vec_cells = {
      cppxls::xls::WriteCell{
          .u4_row = 0, .u4_col = 0, .u2_font = 1,
          .opt_str = std::string{"\xE6\xA0\x87\xE9\xA2\x98" "A1"}},
      cppxls::xls::WriteCell{.u4_row = 0, .u4_col = 1, .u2_font = 0,
                                .fp8_value = 1.5},
      std::move(cell_cn), std::move(cell_neg), std::move(cell_sum),
      std::move(cell_round), std::move(cell_pow),
  };
  sheet_data.vec_merges = {cppxls::core::MergeRange{0, 0, 0, 1},
                           cppxls::core::MergeRange{1, 2, 2, 3}};
  wb.vec_sheets.push_back(std::move(sheet_data));

  cppxls::xls::WriteSheet sheet_merges;
  sheet_merges.str_name = "Merges";
  for (std::uint16_t u2_i{0}; u2_i < 1100; ++u2_i) {
    sheet_merges.vec_merges.push_back(
        cppxls::core::MergeRange{u2_i, u2_i, 0, 1});
  }
  wb.vec_sheets.push_back(std::move(sheet_merges));

  cppxls::xls::WriteSheet sheet_empty;
  sheet_empty.str_name = "Sparse";
  sheet_empty.vec_merges = {cppxls::core::MergeRange{0, 2, 0, 2}};
  wb.vec_sheets.push_back(std::move(sheet_empty));
  return wb;
}

}

auto main(int argc, char** argv) -> int {
  if (argc < 2 || argc > 5) {
    std::println("usage: xls_write_demo <out.xls> [mini-out.xls]"
                 " [fast-out.xls] [encrypted-out.xls]");
    return 2;
  }
  const std::vector<std::string_view> vec_args{
      cppxls::test::fn_args(argc, argv)};
  const auto res{cppxls::xls::write_workbook_file(vec_args[1], fixture())};
  if (!res) {
    std::println("error: {} ({})", res.error().str_message,
                 cppxls::core::error_text(res.error().u1_code));
    return 1;
  }
  if (argc >= 3) {
    cppxls::xls::WriteWorkbook wb_mini;
    cppxls::xls::WriteSheet sheet_mini;
    sheet_mini.str_name = "Mini";
    sheet_mini.vec_cells = {cppxls::xls::WriteCell{.u4_row = 0, .u4_col = 0,
                                                     .fp8_value = 9.0}};
    wb_mini.vec_sheets.push_back(std::move(sheet_mini));
    const auto res_mini{
        cppxls::xls::write_workbook_file(vec_args[2], std::move(wb_mini))};
    if (!res_mini) {
      std::println("error: {} ({})", res_mini.error().str_message,
                   cppxls::core::error_text(res_mini.error().u1_code));
      return 1;
    }
  }
  if (argc >= 4) {
    const auto res_fast{cppxls::xls::write_workbook_file(
        vec_args[3], fixture(), cppxls::xls::SaveMode::eFastWrite)};
    if (!res_fast) {
      std::println("error: {} ({})", res_fast.error().str_message,
                   cppxls::core::error_text(res_fast.error().u1_code));
      return 1;
    }
  }
  if (argc >= 5) {
    const auto res_enc{cppxls::xls::write_workbook_file(
        vec_args[4], fixture(), "Password1234_")};
    if (!res_enc) {
      std::println("error: {} ({})", res_enc.error().str_message,
                   cppxls::core::error_text(res_enc.error().u1_code));
      return 1;
    }
  }
  std::println("ok");
  return 0;
}
