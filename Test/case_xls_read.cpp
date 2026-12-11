import std;
import cppxls.core;
import cppxls.xls;
import cppxls.xlsx;
import cppxls.test.fixture;

#include "unit_cases.hpp"
#include "unit_common.hpp"

namespace cppxls::test::unit {

auto case_label_oob() -> int {
  ByteBuilder bb_label{};
  fn_bb_u2(bb_label, 0);
  fn_bb_u2(bb_label, 0);
  fn_bb_u2(bb_label, 0);
  fn_bb_u2(bb_label, 0);
  const std::vector<std::byte> vec_stream{globals_then(
      join({bof_sheet(), rec(kU2RecLabel, fn_bb_take(bb_label))}))};
  auto res_wb{open_wb(make_ole(vec_stream, default_spec()))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb_open{std::move(*res_wb)};
  auto res_parse{cppxls::xls::parse_worksheet(wb_open, 0)};
  if (!res_parse) {
    std::println("parse failed: {}", res_parse.error().str_message);
    return 1;
  }
  const cppxls::core::Cell* p_cell{sheet_cell(*res_parse, 0, 0)};
  if (p_cell == nullptr) {
    std::println("cell (0,0) missing");
    return 1;
  }
  return 0;
}

auto case_font_oob() -> int {
  ByteBuilder bb_font{};
  for (std::size_t st_i{0}; st_i < 7; ++st_i) {
    fn_bb_u2(bb_font, 0);
  }
  fn_bb_u1(bb_font, 100);
  fn_bb_u1(bb_font, 1);
  for (std::size_t st_i{0}; st_i < 100; ++st_i) {
    fn_bb_u1(bb_font, 0);
  }
  const std::vector<std::byte> vec_stream{
      join({bof_globals(), pad_rec(kStPad),
            rec(kU2RecFontAlt, fn_bb_take(bb_font))})};
  auto res_wb{open_wb(make_ole(vec_stream, default_spec()))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb_open{std::move(*res_wb)};
  if (wb_open.vec_fonts.size() != 1 || !wb_open.vec_fonts[0].str_name.empty()) {
    std::println("font count {} name {}", wb_open.vec_fonts.size(),
                 wb_open.vec_fonts.empty() ? "?"
                                           : wb_open.vec_fonts[0].str_name);
    return 1;
  }
  return 0;
}

auto case_boundsheet_oob() -> int {
  ByteBuilder bb_bs{};
  fn_bb_u4(bb_bs, 0);
  fn_bb_u1(bb_bs, 0);
  fn_bb_u1(bb_bs, 0);
  fn_bb_u1(bb_bs, 100);
  fn_bb_u1(bb_bs, 1);
  for (std::size_t st_i{0}; st_i < 100; ++st_i) {
    fn_bb_u1(bb_bs, 0);
  }
  const std::vector<std::byte> vec_stream{
      join({bof_globals(), pad_rec(kStPad),
            rec(kU2RecBoundsheet, fn_bb_take(bb_bs))})};
  auto res_wb{open_wb(make_ole(vec_stream, default_spec()))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb_open{std::move(*res_wb)};
  if (wb_open.vec_sheets.size() != 1 ||
      !wb_open.vec_sheets[0].str_name.empty()) {
    std::println("sheet count {}", wb_open.vec_sheets.size());
    return 1;
  }
  return 0;
}

auto case_format_oob() -> int {
  ByteBuilder bb_fmt{};
  fn_bb_u2(bb_fmt, 0);
  fn_bb_u2(bb_fmt, 100);
  fn_bb_u1(bb_fmt, 1);
  for (std::size_t st_i{0}; st_i < 100; ++st_i) {
    fn_bb_u1(bb_fmt, 0);
  }
  const std::vector<std::byte> vec_stream{join(
      {bof_globals(), pad_rec(kStPad), rec(kU2RecFormat, fn_bb_take(bb_fmt))})};
  auto res_wb{open_wb(make_ole(vec_stream, default_spec()))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb_open{std::move(*res_wb)};
  if (wb_open.vec_formats.size() != 1 ||
      !wb_open.vec_formats[0].str_value.empty()) {
    std::println("format count {}", wb_open.vec_formats.size());
    return 1;
  }
  return 0;
}

auto case_dims_extent() -> int {
  ByteBuilder bb_dims{};
  fn_bb_u4(bb_dims, 0);
  fn_bb_u4(bb_dims, 5);
  fn_bb_u2(bb_dims, 0);
  fn_bb_u2(bb_dims, 3);
  fn_bb_u2(bb_dims, 0);
  ByteBuilder bb_number{};
  fn_bb_u2(bb_number, 0);
  fn_bb_u2(bb_number, 0);
  fn_bb_u2(bb_number, 0);
  fn_bb_f8(bb_number, 1.5);
  const std::vector<std::byte> vec_stream{globals_then(
      join({bof_sheet(), rec(kU2RecDimensions, fn_bb_take(bb_dims)),
            rec(kU2RecNumber, fn_bb_take(bb_number)), eof_rec()}))};
  auto res_wb{open_wb(make_ole(vec_stream, default_spec()))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb_open{std::move(*res_wb)};
  auto res_parse{cppxls::xls::parse_worksheet(wb_open, 0)};
  if (!res_parse) {
    std::println("parse failed: {}", res_parse.error().str_message);
    return 1;
  }
  if (res_parse->vec_rows.size() != 1 || res_parse->u4_maxcol != 0) {
    std::println("rows {} maxcol {}", res_parse->vec_rows.size(),
                 res_parse->u4_maxcol);
    return 1;
  }
  return 0;
}

auto case_grid_sparse() -> int {
  ByteBuilder bb_mul{};
  fn_bb_u2(bb_mul, 99);
  fn_bb_u2(bb_mul, 0);
  for (std::size_t st_i{0}; st_i < 256; ++st_i) {
    fn_bb_u2(bb_mul, 0);
  }
  fn_bb_u2(bb_mul, 255);
  const std::vector<std::byte> vec_stream{globals_then(
      join({bof_sheet(), rec(kU2RecMulBlank, fn_bb_take(bb_mul)), eof_rec()}))};
  auto res_wb{open_wb(make_ole(vec_stream, default_spec()))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb_open{std::move(*res_wb)};
  auto res_parse{cppxls::xls::parse_worksheet(wb_open, 0)};
  if (!res_parse) {
    std::println("parse failed: {}", res_parse.error().str_message);
    return 1;
  }
  if (res_parse->vec_rows.size() != 100 ||
      !res_parse->vec_rows[0].vec_cells.empty() ||
      res_parse->vec_rows[99].vec_cells.size() != 256) {
    std::println("rows {} row0 {} row99 {}", res_parse->vec_rows.size(),
                 res_parse->vec_rows.empty()
                     ? 0
                     : res_parse->vec_rows[0].vec_cells.size(),
                 res_parse->vec_rows.size() > 99
                     ? res_parse->vec_rows[99].vec_cells.size()
                     : 0);
    return 1;
  }
  return 0;
}

auto case_merged_underflow() -> int {
  ByteBuilder bb_anchor{};
  fn_bb_u2(bb_anchor, 2);
  fn_bb_u2(bb_anchor, 0);
  fn_bb_u2(bb_anchor, 0);
  fn_bb_f8(bb_anchor, 1.5);
  ByteBuilder bb_merged{};
  fn_bb_u2(bb_merged, 1);
  fn_bb_u2(bb_merged, 2);
  fn_bb_u2(bb_merged, 0);
  fn_bb_u2(bb_merged, 0);
  fn_bb_u2(bb_merged, 1);
  const std::vector<std::byte> vec_stream{globals_then(
      join({bof_sheet(), rec(kU2RecNumber, fn_bb_take(bb_anchor)),
            rec(kU2RecMergedcells, fn_bb_take(bb_merged)), eof_rec()}))};
  auto res_wb{open_wb(make_ole(vec_stream, default_spec()))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb_open{std::move(*res_wb)};
  auto res_parse{cppxls::xls::parse_worksheet(wb_open, 0)};
  if (!res_parse) {
    std::println("parse failed: {}", res_parse.error().str_message);
    return 1;
  }
  for (const cppxls::core::RowData& row_cur : res_parse->vec_rows) {
    for (const cppxls::core::Cell& cell_cur : row_cur.vec_cells) {
      if (cell_cur.u4_rowspan > 1 || cell_cur.u4_colspan > 1) {
        std::println("span r{} c{} rowspan {} colspan {}", row_cur.u4_index,
                     cell_cur.u4_col, cell_cur.u4_rowspan, cell_cur.u4_colspan);
        return 1;
      }
    }
  }
  return 0;
}

auto case_bof_check() -> int {
  ByteBuilder bb_number{};
  fn_bb_u2(bb_number, 0);
  fn_bb_u2(bb_number, 0);
  fn_bb_u2(bb_number, 0);
  fn_bb_f8(bb_number, 1.5);
  const std::vector<std::byte> vec_stream{globals_then(
      join({rec(kU2RecNumber, fn_bb_take(bb_number)), eof_rec()}))};
  auto res_wb{open_wb(make_ole(vec_stream, default_spec()))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb_open{std::move(*res_wb)};
  auto res_parse{cppxls::xls::parse_worksheet(wb_open, 0)};
  if (res_parse) {
    std::println("parse unexpectedly ok, rows {}", res_parse->vec_rows.size());
    return 1;
  }
  return 0;
}

auto case_datemode() -> int {
  ByteBuilder bb_dm{};
  fn_bb_u2(bb_dm, 1);
  const std::vector<std::byte> vec_stream{
      join({bof_globals(), rec(kU2RecDateMode, fn_bb_take(bb_dm)),
            boundsheet(0), eof_rec(), pad_rec(kStPad)})};
  auto res_wb{open_wb(make_ole(vec_stream, default_spec()))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb_open{std::move(*res_wb)};
  if (!wb_open.b_1904) {
    std::println("b_1904 false");
    return 1;
  }
  return 0;
}

auto case_merge_fullcol() -> int {
  ByteBuilder bb_merged{};
  fn_bb_u2(bb_merged, 1);
  fn_bb_u2(bb_merged, 0);
  fn_bb_u2(bb_merged, 65535);
  fn_bb_u2(bb_merged, 0);
  fn_bb_u2(bb_merged, 0);
  ByteBuilder bb_number{};
  fn_bb_u2(bb_number, 0);
  fn_bb_u2(bb_number, 0);
  fn_bb_u2(bb_number, 0);
  fn_bb_f8(bb_number, 1.5);
  const std::vector<std::byte> vec_stream{globals_then(
      join({bof_sheet(), rec(kU2RecNumber, fn_bb_take(bb_number)),
            rec(kU2RecMergedcells, fn_bb_take(bb_merged)), eof_rec()}))};
  auto res_wb{open_wb(make_ole(vec_stream, default_spec()))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb_open{std::move(*res_wb)};
  auto res_parse{cppxls::xls::parse_worksheet(wb_open, 0)};
  if (!res_parse) {
    std::println("parse failed: {}", res_parse.error().str_message);
    return 1;
  }
  const cppxls::core::Cell* p_cell{sheet_cell(*res_parse, 0, 0)};
  if (res_parse->vec_merges.size() != 1 ||
      res_parse->vec_rows.size() != 65536 || p_cell == nullptr ||
      p_cell->u4_rowspan != 65536 || p_cell->u4_colspan != 1 ||
      !res_parse->vec_rows[100].vec_cells.empty()) {
    std::println("merges {} rows {} rowspan {}", res_parse->vec_merges.size(),
                 res_parse->vec_rows.size(),
                 p_cell == nullptr ? 0 : p_cell->u4_rowspan);
    return 1;
  }
  return 0;
}

auto case_merge_fullrow() -> int {
  ByteBuilder bb_merged{};
  fn_bb_u2(bb_merged, 1);
  fn_bb_u2(bb_merged, 0);
  fn_bb_u2(bb_merged, 0);
  fn_bb_u2(bb_merged, 0);
  fn_bb_u2(bb_merged, 255);
  ByteBuilder bb_number{};
  fn_bb_u2(bb_number, 0);
  fn_bb_u2(bb_number, 0);
  fn_bb_u2(bb_number, 0);
  fn_bb_f8(bb_number, 1.5);
  const std::vector<std::byte> vec_stream{globals_then(
      join({bof_sheet(), rec(kU2RecNumber, fn_bb_take(bb_number)),
            rec(kU2RecMergedcells, fn_bb_take(bb_merged)), eof_rec()}))};
  auto res_wb{open_wb(make_ole(vec_stream, default_spec()))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb_open{std::move(*res_wb)};
  auto res_parse{cppxls::xls::parse_worksheet(wb_open, 0)};
  if (!res_parse) {
    std::println("parse failed: {}", res_parse.error().str_message);
    return 1;
  }
  const cppxls::core::Cell* p_cell{sheet_cell(*res_parse, 0, 0)};
  if (res_parse->vec_merges.size() != 1 || res_parse->vec_rows.size() != 1 ||
      p_cell == nullptr || p_cell->u4_rowspan != 1 ||
      p_cell->u4_colspan != 256 ||
      res_parse->vec_rows[0].vec_cells.size() != 1) {
    std::println("merges {} rows {} colspan {}", res_parse->vec_merges.size(),
                 res_parse->vec_rows.size(),
                 p_cell == nullptr ? 0 : p_cell->u4_colspan);
    return 1;
  }
  return 0;
}

auto case_blank_cell() -> int {
  ByteBuilder bb_blank{};
  fn_bb_u2(bb_blank, 1);
  fn_bb_u2(bb_blank, 2);
  fn_bb_u2(bb_blank, 77);
  const std::vector<std::byte> vec_stream{globals_then(
      join({bof_sheet(), rec(kU2RecBlank, fn_bb_take(bb_blank)), eof_rec()}))};
  auto res_wb{open_wb(make_ole(vec_stream, default_spec()))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb_open{std::move(*res_wb)};
  auto res_parse{cppxls::xls::parse_worksheet(wb_open, 0)};
  if (!res_parse) {
    std::println("parse failed: {}", res_parse.error().str_message);
    return 1;
  }
  const cppxls::core::Cell* p_cell{sheet_cell(*res_parse, 1, 2)};
  if (res_parse->vec_rows.size() != 2 || p_cell == nullptr ||
      p_cell->e_id != cppxls::core::Record::kBlank || p_cell->u2_xf != 77) {
    std::println("rows {} cell {}", res_parse->vec_rows.size(),
                 p_cell == nullptr ? "missing" : "present");
    return 1;
  }
  return 0;
}

auto case_globals_nobof() -> int {
  ByteBuilder bb_number{};
  fn_bb_u2(bb_number, 0);
  fn_bb_u2(bb_number, 0);
  fn_bb_u2(bb_number, 0);
  fn_bb_f8(bb_number, 1.5);
  const std::vector<std::byte> vec_stream{
      join({rec(kU2RecNumber, fn_bb_take(bb_number)), bof_globals(), eof_rec(),
            pad_rec(kStPad)})};
  auto res_open{
      cppxls::xls::open_workbook_buffer(make_ole(vec_stream, default_spec()))};
  if (res_open || res_open.error().e_code != cppxls::core::ErrorCode::kParse) {
    std::println("error code {}",
                 res_open ? 0 : static_cast<int>(res_open.error().e_code));
    return 1;
  }
  return 0;
}

auto case_sheet_type_gate() -> int {
  ByteBuilder bb_bs{};
  fn_bb_u4(bb_bs, 0);
  fn_bb_u1(bb_bs, 0);
  fn_bb_u1(bb_bs, 2);
  fn_bb_u1(bb_bs, 1);
  fn_bb_u1(bb_bs, 0);
  fn_bb_raw(bb_bs, "C");
  const std::vector<std::byte> vec_stream{
      join({bof_globals(), rec(kU2RecBoundsheet, fn_bb_take(bb_bs)), eof_rec(),
            pad_rec(kStPad)})};
  auto res_wb{open_wb(make_ole(vec_stream, default_spec()))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb_open{std::move(*res_wb)};
  auto res_parse{cppxls::xls::parse_worksheet(wb_open, 0)};
  if (res_parse ||
      res_parse.error().e_code != cppxls::core::ErrorCode::kParse) {
    std::println("error code {}",
                 res_parse ? 0 : static_cast<int>(res_parse.error().e_code));
    return 1;
  }
  return 0;
}

auto case_truncated_record() -> int {
  ByteBuilder bb_number{};
  fn_bb_u2(bb_number, 0);
  fn_bb_u2(bb_number, 0);
  fn_bb_u2(bb_number, 0);
  fn_bb_f8(bb_number, 1.5);
  ByteBuilder bb_trunc{};
  fn_bb_u2(bb_trunc, kU2RecNumber);
  fn_bb_u2(bb_trunc, 100);
  for (std::size_t st_i{0}; st_i < 10; ++st_i) {
    fn_bb_u1(bb_trunc, 0);
  }
  const std::vector<std::byte> vec_stream{
      globals_then(join({bof_sheet(), rec(kU2RecNumber, fn_bb_take(bb_number)),
                         fn_bb_take(bb_trunc)}))};
  auto res_wb{open_wb(make_ole(vec_stream, default_spec()))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb_open{std::move(*res_wb)};
  auto res_parse{cppxls::xls::parse_worksheet(wb_open, 0)};
  if (res_parse ||
      res_parse.error().e_code != cppxls::core::ErrorCode::kParse) {
    std::println("parse rc {}",
                 res_parse ? 0 : static_cast<int>(res_parse.error().e_code));
    return 1;
  }
  return 0;
}

auto case_sheet_bof_dt() -> int {
  ByteBuilder bb_wrong_bof{};
  fn_bb_u2(bb_wrong_bof, kU2Biff8);
  fn_bb_u2(bb_wrong_bof, kU2SubGlobals);
  const std::vector<std::byte> vec_stream{globals_then(
      join({rec(kU2RecBof, fn_bb_take(bb_wrong_bof)), eof_rec()}))};
  auto res_wb{open_wb(make_ole(vec_stream, default_spec()))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb_open{std::move(*res_wb)};
  auto res_parse{cppxls::xls::parse_worksheet(wb_open, 0)};
  if (res_parse ||
      res_parse.error().e_code != cppxls::core::ErrorCode::kParse) {
    std::println("parse rc {}",
                 res_parse ? 0 : static_cast<int>(res_parse.error().e_code));
    return 1;
  }
  return 0;
}

auto case_small_stream() -> int {
  ByteBuilder bb_number{};
  fn_bb_u2(bb_number, 0);
  fn_bb_u2(bb_number, 0);
  fn_bb_u2(bb_number, 0);
  fn_bb_f8(bb_number, 42.5);
  const std::uint32_t u4_pos{25};
  const std::vector<std::byte> vec_stream{
      join({bof_globals(), boundsheet(u4_pos), eof_rec(), bof_sheet(),
            rec(kU2RecNumber, fn_bb_take(bb_number)), eof_rec()})};
  const std::vector<std::byte> vec_ole{make_ole(vec_stream, default_spec())};
  auto res_wb{open_wb(vec_ole)};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb_open{std::move(*res_wb)};
  auto res_parse{cppxls::xls::parse_worksheet(wb_open, 0)};
  if (!res_parse) {
    std::println("parse failed: {}", res_parse.error().str_message);
    return 1;
  }
  const cppxls::core::Cell* p_cell{sheet_cell(*res_parse, 0, 0)};
  if (p_cell == nullptr || p_cell->fp8_value != 42.5) {
    std::println("cell value {}", p_cell == nullptr ? -1.0 : p_cell->fp8_value);
    return 1;
  }
  return 0;
}

auto case_bool_err_cell() -> int {
  ByteBuilder bb_b_true{};
  fn_bb_u2(bb_b_true, 0);
  fn_bb_u2(bb_b_true, 0);
  fn_bb_u2(bb_b_true, 0);
  fn_bb_u1(bb_b_true, 1);
  fn_bb_u1(bb_b_true, 0);
  ByteBuilder bb_b_false{};
  fn_bb_u2(bb_b_false, 0);
  fn_bb_u2(bb_b_false, 1);
  fn_bb_u2(bb_b_false, 0);
  fn_bb_u1(bb_b_false, 0);
  fn_bb_u1(bb_b_false, 0);
  ByteBuilder bb_b_err{};
  fn_bb_u2(bb_b_err, 0);
  fn_bb_u2(bb_b_err, 2);
  fn_bb_u2(bb_b_err, 0);
  fn_bb_u1(bb_b_err, 0x07);
  fn_bb_u1(bb_b_err, 1);
  const std::vector<std::byte> vec_stream{globals_then(
      join({bof_sheet(), rec(kU2RecBoolErr, fn_bb_take(bb_b_true)),
            rec(kU2RecBoolErr, fn_bb_take(bb_b_false)),
            rec(kU2RecBoolErr, fn_bb_take(bb_b_err)), eof_rec()}))};
  auto res_wb{open_wb(make_ole(vec_stream, default_spec()))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb_open{std::move(*res_wb)};
  auto res_parse{cppxls::xls::parse_worksheet(wb_open, 0)};
  if (!res_parse) {
    std::println("parse failed: {}", res_parse.error().str_message);
    return 1;
  }
  const cppxls::core::Cell* p_true{sheet_cell(*res_parse, 0, 0)};
  const cppxls::core::Cell* p_false{sheet_cell(*res_parse, 0, 1)};
  const cppxls::core::Cell* p_err{sheet_cell(*res_parse, 0, 2)};
  if (p_true == nullptr || !p_true->b_bool || p_true->fp8_value != 1.0
      || p_false == nullptr || !p_false->b_bool || p_false->fp8_value != 0.0
      || p_err == nullptr || !p_err->b_err
      || p_err->e_errcode != cppxls::core::CellErr::kDiv0) {
    std::println("boolerr cells malformed");
    return 1;
  }
  if (cppxls::core::cell_text(wb_open, *p_true).str_value != "true" ||
      cppxls::core::cell_text(wb_open, *p_err).str_value != "#ERR") {
    std::println("cell_text bool/err mismatch");
    return 1;
  }
  return 0;
}

auto case_rstring_cell() -> int {
  ByteBuilder bb_rstring{};
  fn_bb_u2(bb_rstring, 0);
  fn_bb_u2(bb_rstring, 0);
  fn_bb_u2(bb_rstring, 0);
  fn_bb_u2(bb_rstring, 2);
  fn_bb_u1(bb_rstring, 0);
  fn_bb_raw(bb_rstring, "QQ");
  fn_bb_u2(bb_rstring, 0);
  const std::vector<std::byte> vec_stream{globals_then(join(
      {bof_sheet(), rec(kU2RecRString, fn_bb_take(bb_rstring)), eof_rec()}))};
  auto res_wb{open_wb(make_ole(vec_stream, default_spec()))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb_open{std::move(*res_wb)};
  auto res_parse{cppxls::xls::parse_worksheet(wb_open, 0)};
  if (!res_parse) {
    std::println("parse failed: {}", res_parse.error().str_message);
    return 1;
  }
  const cppxls::core::Cell* p_cell{sheet_cell(*res_parse, 0, 0)};
  if (p_cell == nullptr || !p_cell->opt_str || *p_cell->opt_str != "QQ" ||
      p_cell->e_id != cppxls::core::Record::kLabel) {
    std::println("rstring cell malformed");
    return 1;
  }
  if (!cppxls::core::cell_text(wb_open, *p_cell).b_quoted) {
    std::println("cell_text not quoted");
    return 1;
  }
  return 0;
}

auto case_meta_fields() -> int {
  ByteBuilder bb_window1{};
  for (std::size_t st_i{0}; st_i < 5; ++st_i) {
    fn_bb_u2(bb_window1, 0);
  }
  fn_bb_u2(bb_window1, 3);
  fn_bb_u2(bb_window1, 0);
  fn_bb_u2(bb_window1, 0);
  fn_bb_u2(bb_window1, 0);
  const std::vector<std::byte> vec_window1{
      rec(kU2RecWindow1, fn_bb_take(bb_window1))};
  ByteBuilder bb_defcol{};
  fn_bb_u2(bb_defcol, 9);
  ByteBuilder bb_colinfo{};
  fn_bb_u2(bb_colinfo, 1);
  fn_bb_u2(bb_colinfo, 3);
  fn_bb_u2(bb_colinfo, 2000);
  fn_bb_u2(bb_colinfo, 5);
  fn_bb_u2(bb_colinfo, 1);
  fn_bb_u2(bb_colinfo, 0);
  const std::uint32_t u4_pos{static_cast<std::uint32_t>(
      bof_globals().size() + 13 + vec_window1.size() + 4 + (kStPad + 4))};
  const std::vector<std::byte> vec_stream{
      join({bof_globals(), boundsheet(u4_pos), vec_window1, eof_rec(),
            pad_rec(kStPad), bof_sheet(),
            rec(kU2RecDefColWidth, fn_bb_take(bb_defcol)),
            rec(kU2RecColInfo, fn_bb_take(bb_colinfo)), eof_rec()})};
  auto res_wb{open_wb(make_ole(vec_stream, default_spec()))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb_open{std::move(*res_wb)};
  auto res_parse{cppxls::xls::parse_worksheet(wb_open, 0)};
  if (!res_parse) {
    std::println("parse failed: {}", res_parse.error().str_message);
    return 1;
  }
  if (wb_open.u2_active_sheet != 3 || res_parse->u2_defcolwidth != 9 ||
      res_parse->vec_colinfo.size() != 1 ||
      res_parse->vec_colinfo[0].u2_first != 1 ||
      res_parse->vec_colinfo[0].u2_last != 3 ||
      res_parse->vec_colinfo[0].u2_width != 2000 ||
      res_parse->vec_colinfo[0].u2_xf != 5 ||
      res_parse->vec_colinfo[0].e_flags != cppxls::core::ColFlags::kHidden) {
    std::println("meta fields mismatch active {} defcol {} cols {}",
                 wb_open.u2_active_sheet, res_parse->u2_defcolwidth,
                 res_parse->vec_colinfo.size());
    return 1;
  }
  return 0;
}

auto case_cell_overwrite() -> int {
  ByteBuilder bb_label1{};
  fn_bb_u2(bb_label1, 0);
  fn_bb_u2(bb_label1, 0);
  fn_bb_u2(bb_label1, 0);
  fn_bb_u2(bb_label1, 2);
  fn_bb_u1(bb_label1, 0);
  fn_bb_raw(bb_label1, "AB");
  ByteBuilder bb_num1{};
  fn_bb_u2(bb_num1, 0);
  fn_bb_u2(bb_num1, 0);
  fn_bb_u2(bb_num1, 0);
  fn_bb_f8(bb_num1, 1.5);
  ByteBuilder bb_label2{};
  fn_bb_u2(bb_label2, 0);
  fn_bb_u2(bb_label2, 1);
  fn_bb_u2(bb_label2, 0);
  fn_bb_u2(bb_label2, 2);
  fn_bb_u1(bb_label2, 0);
  fn_bb_raw(bb_label2, "XY");
  ByteBuilder bb_blank2{};
  fn_bb_u2(bb_blank2, 0);
  fn_bb_u2(bb_blank2, 1);
  fn_bb_u2(bb_blank2, 9);
  ByteBuilder bb_num3{};
  fn_bb_u2(bb_num3, 0);
  fn_bb_u2(bb_num3, 2);
  fn_bb_u2(bb_num3, 0);
  fn_bb_f8(bb_num3, 9.5);
  ByteBuilder bb_label3{};
  fn_bb_u2(bb_label3, 0);
  fn_bb_u2(bb_label3, 2);
  fn_bb_u2(bb_label3, 0);
  fn_bb_u2(bb_label3, 2);
  fn_bb_u1(bb_label3, 0);
  fn_bb_raw(bb_label3, "PQ");
  const std::vector<std::byte> vec_stream{
      globals_then(join({bof_sheet(), rec(kU2RecLabel, fn_bb_take(bb_label1)),
                         rec(kU2RecNumber, fn_bb_take(bb_num1)),
                         rec(kU2RecLabel, fn_bb_take(bb_label2)),
                         rec(kU2RecBlank, fn_bb_take(bb_blank2)),
                         rec(kU2RecNumber, fn_bb_take(bb_num3)),
                         rec(kU2RecLabel, fn_bb_take(bb_label3)), eof_rec()}))};
  auto res_wb{open_wb(make_ole(vec_stream, default_spec()))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb_open{std::move(*res_wb)};
  auto res_parse{cppxls::xls::parse_worksheet(wb_open, 0)};
  if (!res_parse) {
    std::println("parse failed: {}", res_parse.error().str_message);
    return 1;
  }
  const cppxls::core::Cell* p_num{sheet_cell(*res_parse, 0, 0)};
  const cppxls::core::Cell* p_blank{sheet_cell(*res_parse, 0, 1)};
  const cppxls::core::Cell* p_label{sheet_cell(*res_parse, 0, 2)};
  if (p_num == nullptr || p_num->e_id != cppxls::core::Record::kNumber ||
      p_num->opt_str || p_num->fp8_value != 1.5 ||
      cppxls::core::cell_text(wb_open, *p_num).str_value != "1.5") {
    std::println("number-after-label stale: {}",
                 p_num == nullptr
                     ? std::string{"<none>"}
                     : cppxls::core::cell_text(wb_open, *p_num).str_value);
    return 1;
  }
  if (p_blank == nullptr || p_blank->e_id != cppxls::core::Record::kBlank
      || p_blank->opt_str
      || !cppxls::core::cell_text(wb_open, *p_blank).str_value.empty()) {
    std::println("blank-after-label stale: {}",
                 p_blank == nullptr
                     ? std::string{"<none>"}
                     : cppxls::core::cell_text(wb_open, *p_blank).str_value);
    return 1;
  }
  if (p_label == nullptr || p_label->e_id != cppxls::core::Record::kLabel
      || !p_label->opt_str || *p_label->opt_str != "PQ"
      || cppxls::core::cell_text(wb_open, *p_label).str_value != "PQ") {
    std::println("label-after-number wrong: {}",
                 p_label == nullptr || !p_label->opt_str
                     ? std::string{"<none>"}
                     : *p_label->opt_str);
    return 1;
  }
  return 0;
}

auto case_boundsheet5_empty_name() -> int {
  ByteBuilder bb_bof5g{};
  fn_bb_u2(bb_bof5g, kU2Biff5);
  fn_bb_u2(bb_bof5g, kU2SubGlobals);
  ByteBuilder bb_bof5s{};
  fn_bb_u2(bb_bof5s, kU2Biff5);
  fn_bb_u2(bb_bof5s, kU2SubSheet);
  ByteBuilder bb_bs{};
  fn_bb_u4(bb_bs, 23);
  fn_bb_u1(bb_bs, 0);
  fn_bb_u1(bb_bs, 0);
  fn_bb_u1(bb_bs, 0);
  ByteBuilder bb_number{};
  fn_bb_u2(bb_number, 0);
  fn_bb_u2(bb_number, 0);
  fn_bb_u2(bb_number, 0);
  fn_bb_f8(bb_number, 1.5);
  const std::vector<std::byte> vec_stream{join(
      {rec(kU2RecBof, fn_bb_take(bb_bof5g)),
       rec(kU2RecBoundsheet, fn_bb_take(bb_bs)), eof_rec(),
       rec(kU2RecBof, fn_bb_take(bb_bof5s)),
       rec(kU2RecNumber, fn_bb_take(bb_number)), eof_rec(), pad_rec(kStPad)})};
  auto res_wb{open_wb(make_ole(vec_stream, default_spec()))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb_open{std::move(*res_wb)};
  if (wb_open.vec_sheets.size() != 1 ||
      !wb_open.vec_sheets[0].str_name.empty()) {
    std::println("sheets {} name {}", wb_open.vec_sheets.size(),
                 wb_open.vec_sheets.empty() ? "?"
                                            : wb_open.vec_sheets[0].str_name);
    return 1;
  }
  auto res_parse{cppxls::xls::parse_worksheet(wb_open, 0)};
  if (!res_parse) {
    std::println("parse failed: {}", res_parse.error().str_message);
    return 1;
  }
  const cppxls::core::Cell* p_cell{sheet_cell(*res_parse, 0, 0)};
  if (p_cell == nullptr || p_cell->fp8_value != 1.5) {
    std::println("cell {}", p_cell == nullptr ? -1.0 : p_cell->fp8_value);
    return 1;
  }
  return 0;
}

auto case_font5_empty_name() -> int {
  ByteBuilder bb_bof5g{};
  fn_bb_u2(bb_bof5g, kU2Biff5);
  fn_bb_u2(bb_bof5g, kU2SubGlobals);
  ByteBuilder bb_font{};
  for (std::size_t st_i{0}; st_i < 7; ++st_i) {
    fn_bb_u2(bb_font, 0);
  }
  fn_bb_u1(bb_font, 0);
  const std::vector<std::byte> vec_stream{
      join({rec(kU2RecBof, fn_bb_take(bb_bof5g)),
            rec(kU2RecFont, fn_bb_take(bb_font)), eof_rec(), pad_rec(kStPad)})};
  auto res_wb{open_wb(make_ole(vec_stream, default_spec()))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb_open{std::move(*res_wb)};
  if (wb_open.vec_fonts.size() != 1 || !wb_open.vec_fonts[0].str_name.empty()) {
    std::println("fonts {} name {}", wb_open.vec_fonts.size(),
                 wb_open.vec_fonts.empty() ? "?"
                                           : wb_open.vec_fonts[0].str_name);
    return 1;
  }
  return 0;
}

auto case_format5_empty_name() -> int {
  ByteBuilder bb_bof5g{};
  fn_bb_u2(bb_bof5g, kU2Biff5);
  fn_bb_u2(bb_bof5g, kU2SubGlobals);
  ByteBuilder bb_fmt{};
  fn_bb_u2(bb_fmt, 0);
  fn_bb_u1(bb_fmt, 0);
  const std::vector<std::byte> vec_stream{join(
      {rec(kU2RecBof, fn_bb_take(bb_bof5g)),
       rec(kU2RecFormat, fn_bb_take(bb_fmt)), eof_rec(), pad_rec(kStPad)})};
  auto res_wb{open_wb(make_ole(vec_stream, default_spec()))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb_open{std::move(*res_wb)};
  if (wb_open.vec_formats.size() != 1 ||
      !wb_open.vec_formats[0].str_value.empty()) {
    std::println(
        "formats {} value {}", wb_open.vec_formats.size(),
        wb_open.vec_formats.empty() ? "?" : wb_open.vec_formats[0].str_value);
    return 1;
  }
  return 0;
}

auto case_fast_open_parity() -> int {
  ByteBuilder bb_font{};
  for (std::size_t st_i{0}; st_i < 7; ++st_i) {
    fn_bb_u2(bb_font, 0);
  }
  fn_bb_u1(bb_font, 5);
  fn_bb_u1(bb_font, 0);
  fn_bb_raw(bb_font, "Arial");
  ByteBuilder bb_format{};
  fn_bb_u2(bb_format, 0);
  fn_bb_u2(bb_format, 4);
  fn_bb_u1(bb_format, 0);
  fn_bb_raw(bb_format, "0.00");
  ByteBuilder bb_xf{};
  fn_bb_u2(bb_xf, 0);
  fn_bb_u2(bb_xf, 1);
  ByteBuilder bb_sst{};
  fn_bb_u4(bb_sst, 2);
  fn_bb_u4(bb_sst, 2);
  fn_bb_u2(bb_sst, 3);
  fn_bb_u1(bb_sst, 0);
  fn_bb_raw(bb_sst, "AAA");
  fn_bb_u2(bb_sst, 2);
  fn_bb_u1(bb_sst, 0);
  fn_bb_raw(bb_sst, "BB");
  ByteBuilder bb_number{};
  fn_bb_u2(bb_number, 0);
  fn_bb_u2(bb_number, 0);
  fn_bb_u2(bb_number, 0);
  fn_bb_f8(bb_number, 1.5);
  ByteBuilder bb_labelsst{};
  fn_bb_u2(bb_labelsst, 0);
  fn_bb_u2(bb_labelsst, 1);
  fn_bb_u2(bb_labelsst, 0);
  fn_bb_u4(bb_labelsst, 0);
  ByteBuilder bb_label{};
  fn_bb_u2(bb_label, 1);
  fn_bb_u2(bb_label, 0);
  fn_bb_u2(bb_label, 0);
  fn_bb_u2(bb_label, 2);
  fn_bb_u1(bb_label, 0);
  fn_bb_raw(bb_label, "PQ");
  ByteBuilder bb_boolerr{};
  fn_bb_u2(bb_boolerr, 3);
  fn_bb_u2(bb_boolerr, 0);
  fn_bb_u2(bb_boolerr, 0);
  fn_bb_u1(bb_boolerr, 1);
  fn_bb_u1(bb_boolerr, 0);
  ByteBuilder bb_rowrec{};
  fn_bb_u2(bb_rowrec, 5);
  ByteBuilder bb_merged{};
  fn_bb_u2(bb_merged, 1);
  fn_bb_u2(bb_merged, 0);
  fn_bb_u2(bb_merged, 1);
  fn_bb_u2(bb_merged, 0);
  fn_bb_u2(bb_merged, 0);
  const std::vector<std::byte> vec_font{
      rec(kU2RecFontAlt, fn_bb_take(bb_font))};
  const std::vector<std::byte> vec_format{
      rec(kU2RecFormat, fn_bb_take(bb_format))};
  const std::vector<std::byte> vec_xf{rec(kU2RecXf, fn_bb_take(bb_xf))};
  const std::vector<std::byte> vec_sst{rec(kU2RecSst, fn_bb_take(bb_sst))};
  const std::uint32_t u4_pos{static_cast<std::uint32_t>(
      bof_globals().size() + 13 + vec_font.size() + vec_format.size()
      + vec_xf.size() + vec_sst.size() + 4 + (kStPad + 4))};
  const std::vector<std::byte> vec_stream{
      join({bof_globals(), boundsheet(u4_pos), vec_font, vec_format, vec_xf,
            vec_sst, eof_rec(), pad_rec(kStPad), bof_sheet(),
            rec(kU2RecNumber, fn_bb_take(bb_number)),
            rec(kU2RecLabelSst, fn_bb_take(bb_labelsst)),
            rec(kU2RecLabel, fn_bb_take(bb_label)),
            rec(kU2RecBoolErr, fn_bb_take(bb_boolerr)),
            rec(kU2RecRow, fn_bb_take(bb_rowrec)),
            rec(kU2RecMergedcells, fn_bb_take(bb_merged)), eof_rec()})};
  const std::vector<std::byte> vec_ole{make_ole(vec_stream, default_spec())};
  auto res_wb_full{open_wb_mode(vec_ole, cppxls::core::OpenMode::kFull)};
  if (!res_wb_full) {
    return 1;
  }
  auto res_wb_fast{open_wb_mode(vec_ole, cppxls::core::OpenMode::kFastRead)};
  if (!res_wb_fast) {
    return 1;
  }
  const cppxls::core::Workbook wb_full{std::move(*res_wb_full)};
  const cppxls::core::Workbook wb_fast{std::move(*res_wb_fast)};
  if (wb_full.vec_fonts.size() != 1 || wb_full.vec_fonts[0].str_name != "Arial"
      || wb_full.vec_formats.size() != 1
      || wb_full.vec_formats[0].str_value != "0.00"
      || wb_full.vec_xfs.size() != 1 || wb_full.vec_xfs[0].u2_format != 1) {
    std::println("full mode styles malformed");
    return 1;
  }
  if (!wb_fast.vec_fonts.empty() || wb_fast.vec_formats.size() != 1
      || wb_fast.vec_formats[0].str_value != "0.00"
      || wb_fast.vec_xfs.size() != 1 || wb_fast.vec_xfs[0].u2_format != 1) {
    std::println("fast mode styles malformed: fonts {} formats {} xfs {}",
                 wb_fast.vec_fonts.size(), wb_fast.vec_formats.size(),
                 wb_fast.vec_xfs.size());
    return 1;
  }
  if (wb_fast.vec_sst != wb_full.vec_sst || wb_fast.vec_sst.size() != 2
      || wb_fast.vec_sheets.size() != wb_full.vec_sheets.size()) {
    std::println("fast meta mismatch sst {} sheets {}",
                 wb_fast.vec_sst.size(), wb_fast.vec_sheets.size());
    return 1;
  }
  if (wb_fast.u2_codepage != wb_full.u2_codepage
      || wb_fast.b_biff5 != wb_full.b_biff5 || wb_fast.b_1904 != wb_full.b_1904
      || wb_fast.u2_active_sheet != wb_full.u2_active_sheet) {
    std::println("fast flags mismatch");
    return 1;
  }
  auto res_full{cppxls::xls::parse_worksheet(wb_full, 0)};
  auto res_fast{cppxls::xls::parse_worksheet(wb_fast, 0)};
  if (!res_full || !res_fast) {
    std::println("parse failed: {}",
                 !res_full ? res_full.error().str_message
                           : res_fast.error().str_message);
    return 1;
  }
  if (!worksheets_equal(*res_full, *res_fast)) {
    std::println("worksheet mismatch full vs fast");
    return 1;
  }
  const cppxls::core::Cell* p_full{sheet_cell(*res_full, 0, 1)};
  const cppxls::core::Cell* p_fast{sheet_cell(*res_fast, 0, 1)};
  if (p_full == nullptr || p_fast == nullptr
      || cppxls::core::cell_text(wb_full, *p_full).str_value
             != cppxls::core::cell_text(wb_fast, *p_fast).str_value
      || cppxls::core::cell_text(wb_fast, *p_fast).str_value != "AAA") {
    std::println("labelsst text mismatch");
    return 1;
  }
  if (res_fast->vec_rows.size() != 6) {
    std::println("fast rows {}", res_fast->vec_rows.size());
    return 1;
  }
  return 0;
}

auto case_fast_sst_intact() -> int {
  ByteBuilder bb_sst{};
  fn_bb_u4(bb_sst, 1);
  fn_bb_u4(bb_sst, 1);
  fn_bb_u2(bb_sst, 2);
  fn_bb_u1(bb_sst, 0);
  fn_bb_raw(bb_sst, "A");
  ByteBuilder bb_c1{};
  fn_bb_u1(bb_c1, 0);
  ByteBuilder bb_c2{};
  fn_bb_u1(bb_c2, 0);
  fn_bb_raw(bb_c2, "B");
  const std::vector<std::byte> vec_stream{
      join({bof_globals(), pad_rec(kStPad), boundsheet(4229),
            rec(kU2RecSst, fn_bb_take(bb_sst)),
            rec(kU2RecContinue, fn_bb_take(bb_c1)),
            rec(kU2RecContinue, fn_bb_take(bb_c2)), eof_rec()})};
  const std::vector<std::byte> vec_ole{make_ole(vec_stream, default_spec())};
  auto res_wb_full{open_wb_mode(vec_ole, cppxls::core::OpenMode::kFull)};
  if (!res_wb_full) {
    return 1;
  }
  auto res_wb_fast{open_wb_mode(vec_ole, cppxls::core::OpenMode::kFastRead)};
  if (!res_wb_fast) {
    return 1;
  }
  const cppxls::core::Workbook wb_full{std::move(*res_wb_full)};
  const cppxls::core::Workbook wb_fast{std::move(*res_wb_fast)};
  if (wb_full.vec_sst.size() != 1 || wb_full.vec_sst[0] != "AB") {
    std::println("full sst size {} [0]={}", wb_full.vec_sst.size(),
                 wb_full.vec_sst.empty() ? "?" : wb_full.vec_sst[0]);
    return 1;
  }
  if (wb_fast.vec_sst != wb_full.vec_sst) {
    std::println("fast sst size {}", wb_fast.vec_sst.size());
    return 1;
  }
  return 0;
}

auto case_fast_truncated() -> int {
  ByteBuilder bb_trunc{};
  fn_bb_u2(bb_trunc, kU2RecNumber);
  fn_bb_u2(bb_trunc, 100);
  for (std::size_t st_i{0}; st_i < 10; ++st_i) {
    fn_bb_u1(bb_trunc, 0);
  }
  const std::vector<std::byte> vec_stream{
      join({bof_globals(), boundsheet(0), fn_bb_take(bb_trunc)})};
  auto res_open{cppxls::xls::open_workbook_buffer(
      make_ole(vec_stream, default_spec()), cppxls::core::OpenMode::kFastRead)};
  if (res_open || res_open.error().e_code != cppxls::core::ErrorCode::kParse) {
    std::println("open rc {}",
                 res_open ? 0 : static_cast<int>(res_open.error().e_code));
    return 1;
  }
  return 0;
}

auto case_empty_sheet() -> int {
  const std::vector<std::byte> vec_stream{
      globals_then(join({bof_sheet(), eof_rec()}))};
  auto res_wb{open_wb(make_ole(vec_stream, default_spec()))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb_open{std::move(*res_wb)};
  auto res_parse{cppxls::xls::parse_worksheet(wb_open, 0)};
  if (!res_parse) {
    std::println("parse failed: {}", res_parse.error().str_message);
    return 1;
  }
  if (!res_parse->b_empty || !res_parse->vec_rows.empty() ||
      cppxls::core::worksheet_row_count(*res_parse) != 0 ||
      cppxls::core::worksheet_col_count(*res_parse) != 0) {
    std::println("rows {} cols {}", res_parse->vec_rows.size(),
                 cppxls::core::worksheet_col_count(*res_parse));
    return 1;
  }
  return 0;
}

auto case_cell_descending_row() -> int {
  std::vector<std::byte> vec_sheet{bof_sheet()};
  for (int i4_col{5}; i4_col >= 0; --i4_col) {
    ByteBuilder bb_num{};
    fn_bb_u2(bb_num, 0);
    fn_bb_u2(bb_num, static_cast<std::uint16_t>(i4_col));
    fn_bb_u2(bb_num, 0);
    fn_bb_f8(bb_num, 100.0 + i4_col);
    const std::vector<std::byte> vec_rec{rec(kU2RecNumber, fn_bb_take(bb_num))};
    vec_sheet.insert(vec_sheet.end(), vec_rec.begin(), vec_rec.end());
  }
  const std::vector<std::byte> vec_eof{eof_rec()};
  vec_sheet.insert(vec_sheet.end(), vec_eof.begin(), vec_eof.end());
  const std::vector<std::byte> vec_stream{globals_then(std::move(vec_sheet))};
  auto res_wb{open_wb(make_ole(vec_stream, default_spec()))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb_open{std::move(*res_wb)};
  auto res_parse{cppxls::xls::parse_worksheet(wb_open, 0)};
  if (!res_parse) {
    std::println("parse failed: {}", res_parse.error().str_message);
    return 1;
  }
  if (res_parse->vec_rows.size() != 1 ||
      res_parse->vec_rows[0].vec_cells.size() != 6 ||
      cppxls::core::worksheet_col_count(*res_parse) != 6) {
    std::println("descending row shape rows {} cells {} cols {}",
                 res_parse->vec_rows.size(),
                 res_parse->vec_rows[0].vec_cells.size(),
                 cppxls::core::worksheet_col_count(*res_parse));
    return 1;
  }
  for (std::uint16_t u2_c{0}; u2_c < 6; ++u2_c) {
    const cppxls::core::Cell& cell_source{
        res_parse->vec_rows[0].vec_cells[u2_c]};
    if (cell_source.u4_col != u2_c) {
      std::println("col {} out of order at index {}", cell_source.u4_col, u2_c);
      return 1;
    }
    const cppxls::core::CellText ctext_value{
        cppxls::core::cell_text(wb_open, cell_source)};
    const std::string str_want{std::format("{}", 100 + u2_c)};
    if (ctext_value.b_quoted || ctext_value.str_value != str_want) {
      std::println("col {} text {} want {}", u2_c, ctext_value.str_value,
                   str_want);
      return 1;
    }
  }
  return 0;
}

auto case_cell_deferred_semantics() -> int {
  ByteBuilder bb_num0{};
  fn_bb_u2(bb_num0, 0);
  fn_bb_u2(bb_num0, 0);
  fn_bb_u2(bb_num0, 0);
  fn_bb_f8(bb_num0, 1.0);
  ByteBuilder bb_num2{};
  fn_bb_u2(bb_num2, 0);
  fn_bb_u2(bb_num2, 2);
  fn_bb_u2(bb_num2, 0);
  fn_bb_f8(bb_num2, 2.0);
  ByteBuilder bb_merge0{};
  fn_bb_u2(bb_merge0, 1);
  fn_bb_u2(bb_merge0, 0);
  fn_bb_u2(bb_merge0, 0);
  fn_bb_u2(bb_merge0, 0);
  fn_bb_u2(bb_merge0, 3);
  ByteBuilder bb_num1a{};
  fn_bb_u2(bb_num1a, 0);
  fn_bb_u2(bb_num1a, 1);
  fn_bb_u2(bb_num1a, 0);
  fn_bb_f8(bb_num1a, 3.0);
  ByteBuilder bb_merge1{};
  fn_bb_u2(bb_merge1, 1);
  fn_bb_u2(bb_merge1, 0);
  fn_bb_u2(bb_merge1, 0);
  fn_bb_u2(bb_merge1, 1);
  fn_bb_u2(bb_merge1, 2);
  ByteBuilder bb_num1b{};
  fn_bb_u2(bb_num1b, 0);
  fn_bb_u2(bb_num1b, 1);
  fn_bb_u2(bb_num1b, 0);
  fn_bb_f8(bb_num1b, 4.0);
  ByteBuilder bb_num5{};
  fn_bb_u2(bb_num5, 0);
  fn_bb_u2(bb_num5, 5);
  fn_bb_u2(bb_num5, 0);
  fn_bb_f8(bb_num5, 5.0);
  ByteBuilder bb_formula{};
  fn_bb_u2(bb_formula, 0);
  fn_bb_u2(bb_formula, 4);
  fn_bb_u2(bb_formula, 0);
  fn_bb_u1(bb_formula, 0);
  fn_bb_u1(bb_formula, 0);
  fn_bb_u1(bb_formula, 0);
  fn_bb_u1(bb_formula, 0);
  fn_bb_u1(bb_formula, 0);
  fn_bb_u1(bb_formula, 0);
  fn_bb_u1(bb_formula, 0xFF);
  fn_bb_u1(bb_formula, 0xFF);
  fn_bb_u2(bb_formula, 0);
  fn_bb_u4(bb_formula, 0);
  fn_bb_u2(bb_formula, 0);
  ByteBuilder bb_str{};
  fn_bb_u2(bb_str, 1);
  fn_bb_u1(bb_str, 1);
  fn_bb_u2(bb_str, 0x44);
  const std::vector<std::byte> vec_stream{
      globals_then(join({bof_sheet(), rec(kU2RecNumber, fn_bb_take(bb_num0)),
                         rec(kU2RecNumber, fn_bb_take(bb_num2)),
                         rec(kU2RecMergedcells, fn_bb_take(bb_merge0)),
                         rec(kU2RecNumber, fn_bb_take(bb_num1a)),
                         rec(kU2RecMergedcells, fn_bb_take(bb_merge1)),
                         rec(kU2RecNumber, fn_bb_take(bb_num1b)),
                         rec(kU2RecNumber, fn_bb_take(bb_num5)),
                         rec(kU2RecFormula, fn_bb_take(bb_formula)),
                         rec(kU2RecString, fn_bb_take(bb_str)), eof_rec()}))};
  auto res_wb{open_wb(make_ole(vec_stream, default_spec()))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb_open{std::move(*res_wb)};
  auto res_parse{cppxls::xls::parse_worksheet(wb_open, 0)};
  if (!res_parse) {
    std::println("parse failed: {}", res_parse.error().str_message);
    return 1;
  }
  if (res_parse->vec_rows[0].vec_cells.size() != 5 ||
      cppxls::core::worksheet_col_count(*res_parse) != 6) {
    std::println("deferred row shape cells {} cols {}",
                 res_parse->vec_rows[0].vec_cells.size(),
                 cppxls::core::worksheet_col_count(*res_parse));
    return 1;
  }
  struct WantCol {
    std::uint32_t u4_col{};
    const char* p_text{};
    bool b_quoted{};
    std::uint32_t u4_rows{};
    std::uint32_t u4_cols{};
  };
  const std::array<WantCol, 5> arr_want{{
      {0, "1", false, 1, 4},
      {1, "4", false, 1, 2},
      {2, "2", false, 0, 0},
      {4, "D", true, 0, 0},
      {5, "5", false, 0, 0},
  }};
  for (const WantCol& wantcol_cur : arr_want) {
    const cppxls::core::Cell* p_cell{
        sheet_cell(*res_parse, 0, wantcol_cur.u4_col)};
    if (p_cell == nullptr) {
      std::println("cell col {} missing", wantcol_cur.u4_col);
      return 1;
    }
    const cppxls::core::CellText ctext_value{
        cppxls::core::cell_text(wb_open, *p_cell)};
    if (ctext_value.str_value != wantcol_cur.p_text ||
        ctext_value.b_quoted != wantcol_cur.b_quoted ||
        p_cell->u4_rowspan != wantcol_cur.u4_rows ||
        p_cell->u4_colspan != wantcol_cur.u4_cols) {
      std::println("col {} text {} quoted {} rowspan {} colspan {}",
                   wantcol_cur.u4_col, ctext_value.str_value,
                   ctext_value.b_quoted, p_cell->u4_rowspan,
                   p_cell->u4_colspan);
      return 1;
    }
  }
  return 0;
}

auto case_deferred_string_wins() -> int {
  ByteBuilder bb_label{};
  fn_bb_u2(bb_label, 0);
  fn_bb_u2(bb_label, 0);
  fn_bb_u2(bb_label, 0x000F);
  fn_bb_u2(bb_label, 3);
  fn_bb_u1(bb_label, 0x01);
  fn_bb_utf16(bb_label, u"AAA");
  ByteBuilder bb_num5{};
  fn_bb_u2(bb_num5, 0);
  fn_bb_u2(bb_num5, 5);
  fn_bb_u2(bb_num5, 0);
  fn_bb_f8(bb_num5, 200.0);
  ByteBuilder bb_num2{};
  fn_bb_u2(bb_num2, 0);
  fn_bb_u2(bb_num2, 2);
  fn_bb_u2(bb_num2, 0);
  fn_bb_f8(bb_num2, 100.0);
  ByteBuilder bb_formula{};
  fn_bb_u2(bb_formula, 0);
  fn_bb_u2(bb_formula, 0);
  fn_bb_u2(bb_formula, 0);
  fn_bb_u1(bb_formula, 0);
  fn_bb_u1(bb_formula, 0);
  fn_bb_u1(bb_formula, 0);
  fn_bb_u1(bb_formula, 0);
  fn_bb_u1(bb_formula, 0);
  fn_bb_u1(bb_formula, 0);
  fn_bb_u1(bb_formula, 0xFF);
  fn_bb_u1(bb_formula, 0xFF);
  fn_bb_u2(bb_formula, 0);
  fn_bb_u4(bb_formula, 0);
  fn_bb_u2(bb_formula, 0);
  ByteBuilder bb_str{};
  fn_bb_u2(bb_str, 1);
  fn_bb_u1(bb_str, 1);
  fn_bb_u2(bb_str, 0x58);
  const std::vector<std::byte> vec_stream{
      globals_then(join({bof_sheet(), rec(kU2RecLabel, fn_bb_take(bb_label)),
                         rec(kU2RecNumber, fn_bb_take(bb_num5)),
                         rec(kU2RecNumber, fn_bb_take(bb_num2)),
                         rec(kU2RecFormula, fn_bb_take(bb_formula)),
                         rec(kU2RecString, fn_bb_take(bb_str)), eof_rec()}))};
  auto res_wb{open_wb(make_ole(vec_stream, default_spec()))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb_open{std::move(*res_wb)};
  auto res_parse{cppxls::xls::parse_worksheet(wb_open, 0)};
  if (!res_parse) {
    std::println("parse failed: {}", res_parse.error().str_message);
    return 1;
  }
  const cppxls::core::Cell* p_cell{sheet_cell(*res_parse, 0, 0)};
  if (p_cell == nullptr || p_cell->e_id != cppxls::core::Record::kFormula) {
    std::println("col0 missing or not formula");
    return 1;
  }
  const cppxls::core::CellText ctext_value{
      cppxls::core::cell_text(wb_open, *p_cell)};
  if (ctext_value.str_value != "X" || !ctext_value.b_quoted) {
    std::println("col0 text [{}] quoted {}", ctext_value.str_value,
                 ctext_value.b_quoted);
    return 1;
  }
  if (res_parse->vec_rows[0].vec_cells.size() != 3 ||
      cppxls::core::worksheet_col_count(*res_parse) != 6) {
    std::println("shape cells {} cols {}",
                 res_parse->vec_rows[0].vec_cells.size(),
                 cppxls::core::worksheet_col_count(*res_parse));
    return 1;
  }
  return 0;
}

auto case_font_attrs() -> int {
  ByteBuilder bb_font{};
  fn_bb_u2(bb_font, 240);
  fn_bb_u2(bb_font, 0x003A);
  fn_bb_u2(bb_font, 10);
  fn_bb_u2(bb_font, 0x02BC);
  fn_bb_u2(bb_font, 1);
  fn_bb_u1(bb_font, 2);
  fn_bb_u1(bb_font, 3);
  fn_bb_u1(bb_font, 134);
  fn_bb_u1(bb_font, 0);
  fn_bb_u1(bb_font, 5);
  fn_bb_u1(bb_font, 0x01);
  fn_bb_utf16(bb_font, u"FontX");
  const std::vector<std::byte> vec_stream{join(
      {bof_globals(), pad_rec(kStPad), rec(kU2RecFont, fn_bb_take(bb_font))})};
  auto res_wb{open_wb(make_ole(vec_stream, default_spec()))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb_open{std::move(*res_wb)};
  if (wb_open.vec_fonts.size() != 1) {
    std::println("font count {}", wb_open.vec_fonts.size());
    return 1;
  }
  const cppxls::core::FontInfo& font_f{wb_open.vec_fonts[0]};
  if (font_f.str_name != "FontX" || font_f.u2_height != 240 ||
      font_f.e_attr != static_cast<cppxls::core::FontAttr>(0x003A) ||
      font_f.u2_color != 10 || font_f.u2_bold != 0x02BC ||
      font_f.e_escapement != cppxls::core::FontEscapement::kSuperscript ||
      font_f.e_underline != cppxls::core::FontUnderline::kDouble ||
      font_f.u1_family != 3 || font_f.u1_charset != 134) {
    std::println("font fields wrong: name {} h {} attr {} col {} bold {} esc {}"
                 " ul {} fam {} cs {}",
                 font_f.str_name, font_f.u2_height,
                 static_cast<std::uint16_t>(font_f.e_attr), font_f.u2_color,
                 font_f.u2_bold,
                 static_cast<std::uint16_t>(font_f.e_escapement),
                 static_cast<std::uint8_t>(font_f.e_underline),
                 font_f.u1_family, font_f.u1_charset);
    return 1;
  }
  return 0;
}

auto case_merge_span_coords() -> int {
  ByteBuilder bb_num5{};
  fn_bb_u2(bb_num5, 0);
  fn_bb_u2(bb_num5, 5);
  fn_bb_u2(bb_num5, 0);
  fn_bb_f8(bb_num5, 5.0);
  ByteBuilder bb_merge{};
  fn_bb_u2(bb_merge, 1);
  fn_bb_u2(bb_merge, 0);
  fn_bb_u2(bb_merge, 0);
  fn_bb_u2(bb_merge, 1);
  fn_bb_u2(bb_merge, 2);
  const std::vector<std::byte> vec_stream{globals_then(
      join({bof_sheet(), rec(kU2RecNumber, fn_bb_take(bb_num5)),
            rec(kU2RecMergedcells, fn_bb_take(bb_merge)), eof_rec()}))};
  auto res_wb{open_wb(make_ole(vec_stream, default_spec()))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb_open{std::move(*res_wb)};
  auto res_parse{cppxls::xls::parse_worksheet(wb_open, 0)};
  if (!res_parse) {
    std::println("parse failed: {}", res_parse.error().str_message);
    return 1;
  }
  const cppxls::core::Cell* p_cell{sheet_cell(*res_parse, 0, 1)};
  if (p_cell == nullptr || p_cell->u4_row != 0 || p_cell->u4_col != 1 ||
      p_cell->u4_rowspan != 1 || p_cell->u4_colspan != 2) {
    std::println("anchor cell row {} col {} rowspan {} colspan {}",
                 p_cell ? p_cell->u4_row : 9999, p_cell ? p_cell->u4_col : 9999,
                 p_cell ? p_cell->u4_rowspan : 0,
                 p_cell ? p_cell->u4_colspan : 0);
    return 1;
  }
  const cppxls::core::Cell* p_cell5{sheet_cell(*res_parse, 0, 5)};
  if (p_cell5 == nullptr || p_cell5->fp8_value != 5.0 || p_cell5->u4_col != 5) {
    std::println("value cell disturbed");
    return 1;
  }
  return 0;
}

auto case_xls_worksheet_bad_idx() -> int {
  const std::vector<std::byte> vec_stream{globals_then(
      join({bof_sheet(), eof_rec()}))};
  auto res_wb{open_wb(make_ole(vec_stream, default_spec()))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb_open{std::move(*res_wb)};
  bool b_ok{wb_open.vec_sheets.size() == 1};
  for (const std::size_t st_idx : std::array<std::size_t, 3>{
           wb_open.vec_sheets.size(), wb_open.vec_sheets.size() + 1, 1000000}) {
    const auto res_cur{cppxls::xls::parse_worksheet(wb_open, st_idx)};
    if (res_cur ||
        res_cur.error().e_code != cppxls::core::ErrorCode::kInvalid ||
        res_cur.error().str_message != "worksheet index out of range") {
      std::println("xls worksheet index {} accepted code {}", st_idx,
                   res_cur ? std::string{"ok"}
                           : std::string{cppxls::core::error_text(
                                 res_cur.error().e_code)});
      b_ok = false;
    }
  }
  const auto res_ok{cppxls::xls::parse_worksheet(wb_open, 0)};
  return b_ok && res_ok ? 0 : 1;
}

auto case_xls_parse_no_dispatch() -> int {
  XlsxSpec spec_out{};
  spec_out.str_sheet1 =
      "<sheetData><row r=\"1\"><c r=\"A1\"><v>7</v></c></row></sheetData>";
  auto res_wb{open_xlsx_wb(make_xlsx(spec_out))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb_open{std::move(*res_wb)};
  const auto res_xls{cppxls::xls::parse_worksheet(wb_open, 0)};
  if (res_xls) {
    const cppxls::core::Cell* p_a1{sheet_cell(*res_xls, 0, 0)};
    std::println("xls entry parsed an xlsx workbook: {}x{} A1={}",
                 cppxls::core::worksheet_row_count(*res_xls),
                 cppxls::core::worksheet_col_count(*res_xls),
                 p_a1 == nullptr ? std::string{"none"}
                                 : std::format("{}", p_a1->fp8_value));
    return 1;
  }
  if (res_xls.error().e_code != cppxls::core::ErrorCode::kParse) {
    std::println("xls entry on an xlsx workbook: {} [{}]",
                 cppxls::core::error_text(res_xls.error().e_code),
                 res_xls.error().str_message);
    return 1;
  }
  const auto res_xlsx{cppxls::xlsx::parse_xlsx_worksheet(wb_open, 0)};
  const cppxls::core::Cell* p_a1{
      res_xlsx ? sheet_cell(*res_xlsx, 0, 0) : nullptr};
  if (!res_xlsx || cppxls::core::worksheet_row_count(*res_xlsx) != 1 ||
      cppxls::core::worksheet_col_count(*res_xlsx) != 1 || p_a1 == nullptr ||
      p_a1->fp8_value != 7.0) {
    std::println("xlsx entry rejected an xlsx workbook: {}",
                 res_xlsx ? std::string{"cell wrong"}
                          : res_xlsx.error().str_message);
    return 1;
  }
  return 0;
}

auto case_xls_dims_mismatch() -> int {
  struct DimsCell {
    std::uint32_t u4_row{0};
    std::uint32_t u4_col{0};
    std::string_view str_want{};
  };
  constexpr std::array<DimsCell, 13> arr_want{{
      {0, 1, "1.5"},
      {2, 0, "alpha"},
      {2, 3, "beta"},
      {2, 4, "\xE4\xB8\xAD\xE6\x96\x87"},
      {3, 1, "7"},
      {4, 0, "1"},
      {4, 1, "1.25"},
      {4, 2, "3"},
      {5, 5, "true"},
      {6, 0, "#ERR"},
      {7, 4, "5"},
      {9, 6, ""},
      {11, 1, ""}}};
  const auto fn_dims{[](std::uint16_t u2_rw_mac, std::uint16_t u2_col_mac,
                        std::size_t st_body) -> std::vector<std::byte> {
    ByteBuilder bb_out{};
    fn_bb_u4(bb_out, 0);
    fn_bb_u4(bb_out, u2_rw_mac);
    fn_bb_u2(bb_out, 0);
    fn_bb_u2(bb_out, u2_col_mac);
    fn_bb_u2(bb_out, 0);
    std::vector<std::byte> vec_body{fn_bb_take(bb_out)};
    vec_body.resize(st_body);
    return rec(kU2RecDimensions, std::move(vec_body));
  }};
  const auto fn_book{[](const std::vector<std::byte>& vec_dims,
                        bool b_dims_first) -> std::vector<std::byte> {
    ByteBuilder bb_sst{};
    fn_bb_u4(bb_sst, 2);
    fn_bb_u4(bb_sst, 2);
    fn_bb_u2(bb_sst, 5);
    fn_bb_u1(bb_sst, 0);
    fn_bb_raw(bb_sst, "alpha");
    fn_bb_u2(bb_sst, 2);
    fn_bb_u1(bb_sst, 1);
    fn_bb_u2(bb_sst, 0x4E2D);
    fn_bb_u2(bb_sst, 0x6587);
    const std::vector<std::byte> vec_sst{rec(kU2RecSst, fn_bb_take(bb_sst))};
    const std::uint32_t u4_pos{static_cast<std::uint32_t>(
        bof_globals().size() + 13 + vec_sst.size() + 4 + (kStPad + 4))};
    ByteBuilder bb_number{};
    fn_bb_u2(bb_number, 0);
    fn_bb_u2(bb_number, 1);
    fn_bb_u2(bb_number, 0);
    fn_bb_f8(bb_number, 1.5);
    ByteBuilder bb_labelsst_a{};
    fn_bb_u2(bb_labelsst_a, 2);
    fn_bb_u2(bb_labelsst_a, 0);
    fn_bb_u2(bb_labelsst_a, 0);
    fn_bb_u4(bb_labelsst_a, 0);
    ByteBuilder bb_label{};
    fn_bb_u2(bb_label, 2);
    fn_bb_u2(bb_label, 3);
    fn_bb_u2(bb_label, 0);
    fn_bb_u2(bb_label, 4);
    fn_bb_u1(bb_label, 0);
    fn_bb_raw(bb_label, "beta");
    ByteBuilder bb_labelsst_b{};
    fn_bb_u2(bb_labelsst_b, 2);
    fn_bb_u2(bb_labelsst_b, 4);
    fn_bb_u2(bb_labelsst_b, 0);
    fn_bb_u4(bb_labelsst_b, 1);
    ByteBuilder bb_rk{};
    fn_bb_u2(bb_rk, 3);
    fn_bb_u2(bb_rk, 1);
    fn_bb_u2(bb_rk, 0);
    fn_bb_u4(bb_rk, 0x1E);
    ByteBuilder bb_mulrk{};
    fn_bb_u2(bb_mulrk, 4);
    fn_bb_u2(bb_mulrk, 0);
    for (const std::uint32_t u4_rk :
         std::array<std::uint32_t, 3>{0x06, 0x3FF40000, 0x0E}) {
      fn_bb_u2(bb_mulrk, 0);
      fn_bb_u4(bb_mulrk, u4_rk);
    }
    fn_bb_u2(bb_mulrk, 2);
    ByteBuilder bb_bool_true{};
    fn_bb_u2(bb_bool_true, 5);
    fn_bb_u2(bb_bool_true, 5);
    fn_bb_u2(bb_bool_true, 0);
    fn_bb_u1(bb_bool_true, 1);
    fn_bb_u1(bb_bool_true, 0);
    ByteBuilder bb_bool_err{};
    fn_bb_u2(bb_bool_err, 6);
    fn_bb_u2(bb_bool_err, 0);
    fn_bb_u2(bb_bool_err, 0);
    fn_bb_u1(bb_bool_err, 0x7F);
    fn_bb_u1(bb_bool_err, 1);
    ByteBuilder bb_formula{};
    fn_bb_u2(bb_formula, 7);
    fn_bb_u2(bb_formula, 4);
    fn_bb_u2(bb_formula, 0);
    fn_bb_f8(bb_formula, 5.0);
    fn_bb_u2(bb_formula, 0);
    fn_bb_u4(bb_formula, 0);
    fn_bb_u2(bb_formula, 3);
    fn_bb_u1(bb_formula, 0x1E);
    fn_bb_u2(bb_formula, 5);
    ByteBuilder bb_blank{};
    fn_bb_u2(bb_blank, 9);
    fn_bb_u2(bb_blank, 6);
    fn_bb_u2(bb_blank, 0);
    ByteBuilder bb_merged{};
    fn_bb_u2(bb_merged, 1);
    fn_bb_u2(bb_merged, 11);
    fn_bb_u2(bb_merged, 12);
    fn_bb_u2(bb_merged, 1);
    fn_bb_u2(bb_merged, 2);
    std::vector<std::vector<std::byte>> vec_sheet{};
    vec_sheet.push_back(bof_sheet());
    if (b_dims_first) {
      vec_sheet.push_back(vec_dims);
    }
    vec_sheet.push_back(rec(kU2RecNumber, fn_bb_take(bb_number)));
    vec_sheet.push_back(rec(kU2RecLabelSst, fn_bb_take(bb_labelsst_a)));
    vec_sheet.push_back(rec(kU2RecLabel, fn_bb_take(bb_label)));
    vec_sheet.push_back(rec(kU2RecLabelSst, fn_bb_take(bb_labelsst_b)));
    vec_sheet.push_back(rec(kU2RecRk, fn_bb_take(bb_rk)));
    vec_sheet.push_back(rec(0x00BD, fn_bb_take(bb_mulrk)));
    vec_sheet.push_back(rec(kU2RecBoolErr, fn_bb_take(bb_bool_true)));
    vec_sheet.push_back(rec(kU2RecBoolErr, fn_bb_take(bb_bool_err)));
    vec_sheet.push_back(rec(kU2RecFormula, fn_bb_take(bb_formula)));
    vec_sheet.push_back(rec(kU2RecBlank, fn_bb_take(bb_blank)));
    vec_sheet.push_back(rec(kU2RecMergedcells, fn_bb_take(bb_merged)));
    if (!b_dims_first) {
      vec_sheet.push_back(vec_dims);
    }
    vec_sheet.push_back(eof_rec());
    return join({bof_globals(), boundsheet(u4_pos), vec_sst, eof_rec(),
                 pad_rec(kStPad), join(std::move(vec_sheet))});
  }};
  const auto fn_check{[&](std::string_view str_label,
                          std::vector<std::byte> vec_dims,
                          bool b_dims_first) -> std::size_t {
    const std::vector<std::byte> vec_ole{
        make_ole(fn_book(vec_dims, b_dims_first), default_spec())};
    auto res_wb_full{open_wb_mode(vec_ole, cppxls::core::OpenMode::kFull)};
    auto res_wb_fast{open_wb_mode(vec_ole, cppxls::core::OpenMode::kFastRead)};
    if (!res_wb_full || !res_wb_fast) {
      std::println("dims {}: open failed", str_label);
      return 1;
    }
    const cppxls::core::Workbook wb_full{std::move(*res_wb_full)};
    const cppxls::core::Workbook wb_fast{std::move(*res_wb_fast)};
    auto res_full{cppxls::xls::parse_worksheet(wb_full, 0)};
    auto res_fast{cppxls::xls::parse_worksheet(wb_fast, 0)};
    if (!res_full || !res_fast) {
      std::println("dims {}: parse failed: {}", str_label,
                   !res_full ? res_full.error().str_message
                             : res_fast.error().str_message);
      return 1;
    }
    std::size_t st_bad{0};
    const cppxls::core::Worksheet& ws_full{*res_full};
    if (!worksheets_equal(*res_full, *res_fast)) {
      std::println("dims {}: fast mode differs from full mode", str_label);
      st_bad += 1;
    }
    const std::size_t st_rows{cppxls::core::worksheet_row_count(ws_full)};
    const std::size_t st_cols{cppxls::core::worksheet_col_count(ws_full)};
    if (st_rows != 13 || st_cols != 7) {
      std::println("dims {}: rows {} cols {} want 13 7", str_label, st_rows,
                   st_cols);
      st_bad += 1;
    }
    std::size_t st_cells{0};
    for (const cppxls::core::RowData& row_data : ws_full.vec_rows) {
      st_cells += row_data.vec_cells.size();
    }
    if (st_cells != arr_want.size()) {
      std::println("dims {}: cells {} want {}", str_label, st_cells,
                   arr_want.size());
      st_bad += 1;
    }
    for (const DimsCell& dcell_want : arr_want) {
      const cppxls::core::Cell* p_cell{
          sheet_cell(ws_full, dcell_want.u4_row, dcell_want.u4_col)};
      if (p_cell == nullptr) {
        std::println("dims {}: cell ({},{}) missing", str_label,
                     dcell_want.u4_row, dcell_want.u4_col);
        st_bad += 1;
        continue;
      }
      const std::string str_got{
          cppxls::core::cell_text(wb_full, *p_cell).str_value};
      if (str_got != dcell_want.str_want) {
        std::println("dims {}: cell ({},{}) got [{}] want [{}]", str_label,
                     dcell_want.u4_row, dcell_want.u4_col, str_got,
                     dcell_want.str_want);
        st_bad += 1;
      }
    }
    const cppxls::core::Cell* p_anchor{sheet_cell(ws_full, 11, 1)};
    if (p_anchor == nullptr || p_anchor->u4_rowspan != 2
        || p_anchor->u4_colspan != 2) {
      std::println("dims {}: merge anchor span wrong", str_label);
      st_bad += 1;
    }
    return st_bad;
  }};
  std::size_t st_bad{0};
  st_bad += fn_check("missing", {}, false);
  st_bad += fn_check("row-low", fn_dims(2, 7, 14), true);
  st_bad += fn_check("col-low", fn_dims(13, 2, 14), true);
  st_bad += fn_check("both-low", fn_dims(1, 1, 14), true);
  st_bad += fn_check("zero", fn_dims(0, 0, 14), true);
  st_bad += fn_check("oversize", fn_dims(40, 30, 14), true);
  st_bad += fn_check("after-cells", fn_dims(13, 7, 14), false);
  st_bad += fn_check("body-empty", fn_dims(13, 7, 0), true);
  st_bad += fn_check("body-short", fn_dims(13, 7, 4), true);
  return st_bad == 0 ? 0 : 1;
}

}
