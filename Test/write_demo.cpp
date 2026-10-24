import std;

#include "core/cell.hpp"
#include "writer/biff.hpp"

namespace {

auto fixture() -> cppxls::writer::WriteWorkbook {
  cppxls::writer::WriteWorkbook wb;
  cppxls::writer::WriteSheet sheet_data;
  sheet_data.str_name = "Data";
  sheet_data.vec_cells = {
      cppxls::writer::WriteCell{
          .u2_row = 0, .u2_col = 0,
          .opt_str = std::string{"\xE6\xA0\x87\xE9\xA2\x98" "A1"}},
      cppxls::writer::WriteCell{.u2_row = 0, .u2_col = 1, .fp8_value = 1.5},
      cppxls::writer::WriteCell{
          .u2_row = 1, .u2_col = 0,
          .opt_str = std::string{"\xE4\xB8\xAD\xE6\x96\x87\xF0\x9F\x98\x80"}},
      cppxls::writer::WriteCell{.u2_row = 1, .u2_col = 2, .fp8_value = -2.25},
  };
  sheet_data.vec_merges = {cppxls::core::MergeRange{0, 0, 0, 1},
                           cppxls::core::MergeRange{1, 2, 2, 3}};
  wb.vec_sheets.push_back(std::move(sheet_data));

  cppxls::writer::WriteSheet sheet_merges;
  sheet_merges.str_name = "Merges";
  for (std::uint16_t u2_i{0}; u2_i < 1100; ++u2_i) {
    sheet_merges.vec_merges.push_back(
        cppxls::core::MergeRange{u2_i, u2_i, 0, 1});
  }
  wb.vec_sheets.push_back(std::move(sheet_merges));

  cppxls::writer::WriteSheet sheet_empty;
  sheet_empty.str_name = "Sparse";
  sheet_empty.vec_merges = {cppxls::core::MergeRange{0, 2, 0, 2}};
  wb.vec_sheets.push_back(std::move(sheet_empty));
  return wb;
}

}

auto main(int argc, char** argv) -> int {
  if (argc < 2 || argc > 4) {
    std::println("usage: xls_write_demo <out.xls> [mini-out.xls]"
                 " [fast-out.xls]");
    return 2;
  }
  const auto res{cppxls::writer::write_workbook_file(argv[1], fixture())};
  if (!res) {
    std::println("error: {} ({})", res.error().str_message,
                 cppxls::core::to_string(res.error().u1_code));
    return 1;
  }
  if (argc >= 3) {
    cppxls::writer::WriteWorkbook wb_mini;
    cppxls::writer::WriteSheet sheet_mini;
    sheet_mini.str_name = "Mini";
    sheet_mini.vec_cells = {cppxls::writer::WriteCell{.u2_row = 0, .u2_col = 0,
                                                     .fp8_value = 9.0}};
    wb_mini.vec_sheets.push_back(std::move(sheet_mini));
    const auto res_mini{
        cppxls::writer::write_workbook_file(argv[2], std::move(wb_mini))};
    if (!res_mini) {
      std::println("error: {} ({})", res_mini.error().str_message,
                   cppxls::core::to_string(res_mini.error().u1_code));
      return 1;
    }
  }
  if (argc == 4) {
    const auto res_fast{cppxls::writer::write_workbook_file(
        argv[3], fixture(), cppxls::writer::SaveMode::eFastWrite)};
    if (!res_fast) {
      std::println("error: {} ({})", res_fast.error().str_message,
                   cppxls::core::to_string(res_fast.error().u1_code));
      return 1;
    }
  }
  std::println("ok");
  return 0;
}
