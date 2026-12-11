import std;
import cppxls.core;
import cppxls.xls;
import cppxls.xlsx;

#include "args.hpp"

namespace {

auto quoted_text(std::string_view str_v) -> std::string {
  std::string str_out{'"'};
  for (const char ch_in : str_v) {
    switch (ch_in) {
      case '"': str_out += "\"\""; break;
      case '\\': str_out += "\\\\"; break;
      case '\n': str_out += "\\n"; break;
      case '\r': str_out += "\\r"; break;
      case '\t': str_out += "\\t"; break;
      default: str_out.push_back(ch_in);
    }
  }
  str_out += '"';
  return str_out;
}

auto cell_field(const cppxls::core::Workbook& wb_source,
                const cppxls::core::Cell& cell_source) -> std::string {
  const cppxls::core::CellText ctext_value{
      cppxls::core::cell_text(wb_source, cell_source)};
  if (!ctext_value.b_quoted) {
    return ctext_value.str_value;
  }
  return quoted_text(ctext_value.str_value);
}

auto merge_field(const cppxls::core::Worksheet& ws_source) -> std::string {
  std::string str_out{};
  for (const cppxls::core::MergeRange& range_source : ws_source.vec_merges) {
    if (!str_out.empty()) {
      str_out += ';';
    }
    str_out +=
        std::format("{},{},{},{}", range_source.u4_r1, range_source.u4_r2,
                    range_source.u4_c1, range_source.u4_c2);
  }
  return str_out;
}

}

auto main(int i4_argc, char** p_argv) -> int {
  const std::vector<std::string_view> vec_args{
      cppxls::test::fn_args(i4_argc, p_argv)};
  bool b_fast{false};
  std::string_view str_path{};
  std::string_view str_password{};
  for (int i4_i{1}; i4_i < i4_argc; ++i4_i) {
    const std::string_view str_arg{vec_args[i4_i]};
    if (str_arg == "--fast") {
      b_fast = true;
    } else if (str_arg.starts_with("--password=")) {
      str_password = str_arg.substr(11);
    } else if (!str_arg.empty()) {
      str_path = str_arg;
    }
  }
  if (str_path.empty()) {
    std::println(
        "usage: xls_csv_dump <file.xls|xlsx> [--fast] [--password=PW]");
    return 1;
  }
  const cppxls::core::OpenMode e_mode{
      b_fast ? cppxls::core::OpenMode::eFastRead
             : cppxls::core::OpenMode::eFull};
  auto res_data{cppxls::core::read_file_bytes(str_path)};
  if (!res_data) {
    std::println("error: {} ({})", res_data.error().str_message,
                 cppxls::core::error_text(res_data.error().e_code));
    return 1;
  }
  const auto res_wb{
      cppxls::xlsx::looks_like_xlsx(*res_data)
          ? cppxls::xlsx::open_xlsx_owned(std::move(*res_data), e_mode,
                                          str_password)
          : cppxls::xls::open_workbook_owned(std::move(*res_data), e_mode,
                                             str_password)};
  if (!res_wb) {
    std::println("error: {} ({})", res_wb.error().str_message,
                 cppxls::core::error_text(res_wb.error().e_code));
    return 1;
  }
  const cppxls::core::Workbook& wb_open{*res_wb};
  std::println("sheets: {} xlsx: {} biff5: {} codepage: {} active: {}",
               wb_open.vec_sheets.size(), wb_open.b_xlsx, wb_open.b_biff5,
               wb_open.u2_codepage, wb_open.u2_active_sheet);
  for (std::size_t st_i{0}; st_i < wb_open.vec_sheets.size(); ++st_i) {
    if (wb_open.vec_sheets[st_i].e_type !=
        cppxls::core::SheetKind::kWorksheet) {
      continue;
    }
    const auto res_ws{wb_open.b_xlsx
                          ? cppxls::xlsx::parse_xlsx_worksheet(wb_open, st_i)
                          : cppxls::xls::parse_worksheet(wb_open, st_i)};
    if (!res_ws) {
      std::println("=== {} (parse failed: {})",
                   wb_open.vec_sheets[st_i].str_name,
                   res_ws.error().str_message);
      continue;
    }
    std::println("=== {}", wb_open.vec_sheets[st_i].str_name);
    std::println("#merges {}", merge_field(*res_ws));
    const std::size_t st_cols{cppxls::core::worksheet_col_count(*res_ws)};
    for (const cppxls::core::RowData& row_cur : res_ws->vec_rows) {
      std::string str_line{};
      std::size_t st_c{0};
      for (const cppxls::core::Cell& cell_cur : row_cur.vec_cells) {
        while (st_c < cell_cur.u4_col) {
          if (st_c > 0) {
            str_line += ';';
          }
          ++st_c;
        }
        if (st_c > 0) {
          str_line += ';';
        }
        str_line += cell_field(wb_open, cell_cur);
        ++st_c;
      }
      while (st_c < st_cols) {
        if (st_c > 0) {
          str_line += ';';
        }
        ++st_c;
      }
      std::println("{}", str_line);
    }
  }
  return 0;
}
