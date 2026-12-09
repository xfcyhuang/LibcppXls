import std;
import cppxls.core;
import cppxls.xls;
import cppxls.xlsx;
import cppxls.test.fixture;

#include "unit_cases.hpp"
#include "unit_common.hpp"

namespace cppxls::test::unit {

auto case_label_oob() -> int {
  ByteBuilder bb_label;
  fn_bb_u2(bb_label, 0);
  fn_bb_u2(bb_label, 0);
  fn_bb_u2(bb_label, 0);
  fn_bb_u2(bb_label, 0);
  const std::vector<std::byte> vec_stream{
      globals_then(join({bof_sheet(), rec(0x0204, fn_bb_take(bb_label))}))};
  auto res_wb{open_wb(make_ole(vec_stream, default_spec()))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb{std::move(*res_wb)};
  auto res{cppxls::xls::parse_worksheet(wb, 0)};
  if (!res) {
    std::println("parse failed: {}", res.error().str_message);
    return 1;
  }
  const cppxls::core::Cell* p{sheet_cell(*res, 0, 0)};
  if (p == nullptr) {
    std::println("cell (0,0) missing");
    return 1;
  }
  return 0;
}

auto case_font_oob() -> int {
  ByteBuilder font;
  for (std::size_t st_i{0}; st_i < 7; ++st_i) {
    fn_bb_u2(font, 0);
  }
  fn_bb_u1(font, 100);
  fn_bb_u1(font, 1);
  for (std::size_t st_i{0}; st_i < 100; ++st_i) {
    fn_bb_u1(font, 0);
  }
  const std::vector<std::byte> vec_stream{
      join({bof_globals(), pad_rec(kStPad), rec(0x0231, fn_bb_take(font))})};
  auto res_wb{open_wb(make_ole(vec_stream, default_spec()))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb{std::move(*res_wb)};
  if (wb.vec_fonts.size() != 1 || !wb.vec_fonts[0].str_name.empty()) {
    std::println("font count {} name {}", wb.vec_fonts.size(),
                 wb.vec_fonts.empty() ? "?" : wb.vec_fonts[0].str_name);
    return 1;
  }
  return 0;
}

auto case_boundsheet_oob() -> int {
  ByteBuilder bs;
  fn_bb_u4(bs, 0);
  fn_bb_u1(bs, 0);
  fn_bb_u1(bs, 0);
  fn_bb_u1(bs, 100);
  fn_bb_u1(bs, 1);
  for (std::size_t st_i{0}; st_i < 100; ++st_i) {
    fn_bb_u1(bs, 0);
  }
  const std::vector<std::byte> vec_stream{
      join({bof_globals(), pad_rec(kStPad), rec(0x0085, fn_bb_take(bs))})};
  auto res_wb{open_wb(make_ole(vec_stream, default_spec()))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb{std::move(*res_wb)};
  if (wb.vec_sheets.size() != 1 || !wb.vec_sheets[0].str_name.empty()) {
    std::println("sheet count {}", wb.vec_sheets.size());
    return 1;
  }
  return 0;
}

auto case_format_oob() -> int {
  ByteBuilder fmt;
  fn_bb_u2(fmt, 0);
  fn_bb_u2(fmt, 100);
  fn_bb_u1(fmt, 1);
  for (std::size_t st_i{0}; st_i < 100; ++st_i) {
    fn_bb_u1(fmt, 0);
  }
  const std::vector<std::byte> vec_stream{
      join({bof_globals(), pad_rec(kStPad), rec(0x041E, fn_bb_take(fmt))})};
  auto res_wb{open_wb(make_ole(vec_stream, default_spec()))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb{std::move(*res_wb)};
  if (wb.vec_formats.size() != 1 || !wb.vec_formats[0].str_value.empty()) {
    std::println("format count {}", wb.vec_formats.size());
    return 1;
  }
  return 0;
}

auto case_dims_extent() -> int {
  ByteBuilder dims;
  fn_bb_u4(dims, 0);
  fn_bb_u4(dims, 5);
  fn_bb_u2(dims, 0);
  fn_bb_u2(dims, 3);
  fn_bb_u2(dims, 0);
  ByteBuilder number;
  fn_bb_u2(number, 0);
  fn_bb_u2(number, 0);
  fn_bb_u2(number, 0);
  fn_bb_f8(number, 1.5);
  const std::vector<std::byte> vec_stream{globals_then(join(
      {bof_sheet(), rec(0x0200, fn_bb_take(dims)),
       rec(0x0203, fn_bb_take(number)), eof_rec()}))};
  auto res_wb{open_wb(make_ole(vec_stream, default_spec()))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb{std::move(*res_wb)};
  auto res{cppxls::xls::parse_worksheet(wb, 0)};
  if (!res) {
    std::println("parse failed: {}", res.error().str_message);
    return 1;
  }
  if (res->vec_rows.size() != 1 || res->u4_maxcol != 0) {
    std::println("rows {} maxcol {}", res->vec_rows.size(), res->u4_maxcol);
    return 1;
  }
  return 0;
}

auto case_grid_sparse() -> int {
  ByteBuilder mul;
  fn_bb_u2(mul, 99);
  fn_bb_u2(mul, 0);
  for (std::size_t st_i{0}; st_i < 256; ++st_i) {
    fn_bb_u2(mul, 0);
  }
  fn_bb_u2(mul, 255);
  const std::vector<std::byte> vec_stream{globals_then(join(
      {bof_sheet(), rec(0x00BE, fn_bb_take(mul)), eof_rec()}))};
  auto res_wb{open_wb(make_ole(vec_stream, default_spec()))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb{std::move(*res_wb)};
  auto res{cppxls::xls::parse_worksheet(wb, 0)};
  if (!res) {
    std::println("parse failed: {}", res.error().str_message);
    return 1;
  }
  if (res->vec_rows.size() != 100 || !res->vec_rows[0].vec_cells.empty()
      || res->vec_rows[99].vec_cells.size() != 256) {
    std::println("rows {} row0 {} row99 {}", res->vec_rows.size(),
                 res->vec_rows.empty() ? 0 : res->vec_rows[0].vec_cells.size(),
                 res->vec_rows.size() > 99 ? res->vec_rows[99].vec_cells.size()
                                           : 0);
    return 1;
  }
  return 0;
}

auto case_merged_underflow() -> int {
  ByteBuilder anchor;
  fn_bb_u2(anchor, 2);
  fn_bb_u2(anchor, 0);
  fn_bb_u2(anchor, 0);
  fn_bb_f8(anchor, 1.5);
  ByteBuilder merged;
  fn_bb_u2(merged, 1);
  fn_bb_u2(merged, 2);
  fn_bb_u2(merged, 0);
  fn_bb_u2(merged, 0);
  fn_bb_u2(merged, 1);
  const std::vector<std::byte> vec_stream{globals_then(join(
      {bof_sheet(), rec(0x0203, fn_bb_take(anchor)),
       rec(0x00E5, fn_bb_take(merged)), eof_rec()}))};
  auto res_wb{open_wb(make_ole(vec_stream, default_spec()))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb{std::move(*res_wb)};
  auto res{cppxls::xls::parse_worksheet(wb, 0)};
  if (!res) {
    std::println("parse failed: {}", res.error().str_message);
    return 1;
  }
  for (const cppxls::core::RowData& row : res->vec_rows) {
    for (const cppxls::core::Cell& cell : row.vec_cells) {
      if (cell.u4_rowspan > 1 || cell.u4_colspan > 1) {
        std::println("span r{} c{} rowspan {} colspan {}", row.u4_index,
                     cell.u4_col, cell.u4_rowspan, cell.u4_colspan);
        return 1;
      }
    }
  }
  return 0;
}

auto case_bof_check() -> int {
  ByteBuilder number;
  fn_bb_u2(number, 0);
  fn_bb_u2(number, 0);
  fn_bb_u2(number, 0);
  fn_bb_f8(number, 1.5);
  const std::vector<std::byte> vec_stream{globals_then(
      join({rec(0x0203, fn_bb_take(number)), eof_rec()}))};
  auto res_wb{open_wb(make_ole(vec_stream, default_spec()))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb{std::move(*res_wb)};
  auto res{cppxls::xls::parse_worksheet(wb, 0)};
  if (res) {
    std::println("parse unexpectedly ok, rows {}", res->vec_rows.size());
    return 1;
  }
  return 0;
}

auto case_datemode() -> int {
  ByteBuilder dm;
  fn_bb_u2(dm, 1);
  const std::vector<std::byte> vec_stream{join(
      {bof_globals(), rec(0x0022, fn_bb_take(dm)), boundsheet(0), eof_rec(),
       pad_rec(kStPad)})};
  auto res_wb{open_wb(make_ole(vec_stream, default_spec()))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb{std::move(*res_wb)};
  if (!wb.b_1904) {
    std::println("b_1904 false");
    return 1;
  }
  return 0;
}

auto case_merge_fullcol() -> int {
  ByteBuilder merged;
  fn_bb_u2(merged, 1);
  fn_bb_u2(merged, 0);
  fn_bb_u2(merged, 65535);
  fn_bb_u2(merged, 0);
  fn_bb_u2(merged, 0);
  ByteBuilder number;
  fn_bb_u2(number, 0);
  fn_bb_u2(number, 0);
  fn_bb_u2(number, 0);
  fn_bb_f8(number, 1.5);
  const std::vector<std::byte> vec_stream{globals_then(join(
      {bof_sheet(), rec(0x0203, fn_bb_take(number)),
       rec(0x00E5, fn_bb_take(merged)), eof_rec()}))};
  auto res_wb{open_wb(make_ole(vec_stream, default_spec()))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb{std::move(*res_wb)};
  auto res{cppxls::xls::parse_worksheet(wb, 0)};
  if (!res) {
    std::println("parse failed: {}", res.error().str_message);
    return 1;
  }
  const cppxls::core::Cell* p{sheet_cell(*res, 0, 0)};
  if (res->vec_merges.size() != 1 || res->vec_rows.size() != 65536
      || p == nullptr || p->u4_rowspan != 65536 || p->u4_colspan != 1
      || !res->vec_rows[100].vec_cells.empty()) {
    std::println("merges {} rows {} rowspan {}", res->vec_merges.size(),
                 res->vec_rows.size(), p == nullptr ? 0 : p->u4_rowspan);
    return 1;
  }
  return 0;
}

auto case_merge_fullrow() -> int {
  ByteBuilder merged;
  fn_bb_u2(merged, 1);
  fn_bb_u2(merged, 0);
  fn_bb_u2(merged, 0);
  fn_bb_u2(merged, 0);
  fn_bb_u2(merged, 255);
  ByteBuilder number;
  fn_bb_u2(number, 0);
  fn_bb_u2(number, 0);
  fn_bb_u2(number, 0);
  fn_bb_f8(number, 1.5);
  const std::vector<std::byte> vec_stream{globals_then(join(
      {bof_sheet(), rec(0x0203, fn_bb_take(number)),
       rec(0x00E5, fn_bb_take(merged)), eof_rec()}))};
  auto res_wb{open_wb(make_ole(vec_stream, default_spec()))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb{std::move(*res_wb)};
  auto res{cppxls::xls::parse_worksheet(wb, 0)};
  if (!res) {
    std::println("parse failed: {}", res.error().str_message);
    return 1;
  }
  const cppxls::core::Cell* p{sheet_cell(*res, 0, 0)};
  if (res->vec_merges.size() != 1 || res->vec_rows.size() != 1
      || p == nullptr || p->u4_rowspan != 1 || p->u4_colspan != 256
      || res->vec_rows[0].vec_cells.size() != 1) {
    std::println("merges {} rows {} colspan {}", res->vec_merges.size(),
                 res->vec_rows.size(), p == nullptr ? 0 : p->u4_colspan);
    return 1;
  }
  return 0;
}

auto case_blank_cell() -> int {
  ByteBuilder blank;
  fn_bb_u2(blank, 1);
  fn_bb_u2(blank, 2);
  fn_bb_u2(blank, 77);
  const std::vector<std::byte> vec_stream{globals_then(join(
      {bof_sheet(), rec(0x0201, fn_bb_take(blank)), eof_rec()}))};
  auto res_wb{open_wb(make_ole(vec_stream, default_spec()))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb{std::move(*res_wb)};
  auto res{cppxls::xls::parse_worksheet(wb, 0)};
  if (!res) {
    std::println("parse failed: {}", res.error().str_message);
    return 1;
  }
  const cppxls::core::Cell* p{sheet_cell(*res, 1, 2)};
  if (res->vec_rows.size() != 2 || p == nullptr
      || p->e_id != cppxls::core::Record::kBlank || p->u2_xf != 77) {
    std::println("rows {} cell {}", res->vec_rows.size(),
                 p == nullptr ? "missing" : "present");
    return 1;
  }
  return 0;
}

auto case_globals_nobof() -> int {
  ByteBuilder number;
  fn_bb_u2(number, 0);
  fn_bb_u2(number, 0);
  fn_bb_u2(number, 0);
  fn_bb_f8(number, 1.5);
  const std::vector<std::byte> vec_stream{join(
      {rec(0x0203, fn_bb_take(number)), bof_globals(), eof_rec(),
       pad_rec(kStPad)})};
  auto res{cppxls::xls::open_workbook_buffer(
      make_ole(vec_stream, default_spec()))};
  if (res || res.error().e_code != cppxls::core::ErrorCode::kParse) {
    std::println("error code {}",
                 res ? 0 : static_cast<int>(res.error().e_code));
    return 1;
  }
  return 0;
}

auto case_sheet_type_gate() -> int {
  ByteBuilder bs;
  fn_bb_u4(bs, 0);
  fn_bb_u1(bs, 0);
  fn_bb_u1(bs, 2);
  fn_bb_u1(bs, 1);
  fn_bb_u1(bs, 0);
  fn_bb_raw(bs, "C");
  const std::vector<std::byte> vec_stream{join(
      {bof_globals(), rec(0x0085, fn_bb_take(bs)), eof_rec(),
       pad_rec(kStPad)})};
  auto res_wb{open_wb(make_ole(vec_stream, default_spec()))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb{std::move(*res_wb)};
  auto res{cppxls::xls::parse_worksheet(wb, 0)};
  if (res || res.error().e_code != cppxls::core::ErrorCode::kParse) {
    std::println("error code {}",
                 res ? 0 : static_cast<int>(res.error().e_code));
    return 1;
  }
  return 0;
}

auto case_truncated_record() -> int {
  ByteBuilder number;
  fn_bb_u2(number, 0);
  fn_bb_u2(number, 0);
  fn_bb_u2(number, 0);
  fn_bb_f8(number, 1.5);
  ByteBuilder trunc;
  fn_bb_u2(trunc, 0x0203);
  fn_bb_u2(trunc, 100);
  for (std::size_t st_i{0}; st_i < 10; ++st_i) {
    fn_bb_u1(trunc, 0);
  }
  const std::vector<std::byte> vec_stream{globals_then(
      join({bof_sheet(), rec(0x0203, fn_bb_take(number)), fn_bb_take(trunc)}))};
  auto res_wb{open_wb(make_ole(vec_stream, default_spec()))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb{std::move(*res_wb)};
  auto res{cppxls::xls::parse_worksheet(wb, 0)};
  if (res || res.error().e_code != cppxls::core::ErrorCode::kParse) {
    std::println("parse rc {}", res ? 0 : static_cast<int>(res.error().e_code));
    return 1;
  }
  return 0;
}

auto case_sheet_bof_dt() -> int {
  ByteBuilder wrong_bof;
  fn_bb_u2(wrong_bof, 0x0600);
  fn_bb_u2(wrong_bof, 0x0005);
  const std::vector<std::byte> vec_stream{
      globals_then(join({rec(0x0809, fn_bb_take(wrong_bof)), eof_rec()}))};
  auto res_wb{open_wb(make_ole(vec_stream, default_spec()))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb{std::move(*res_wb)};
  auto res{cppxls::xls::parse_worksheet(wb, 0)};
  if (res || res.error().e_code != cppxls::core::ErrorCode::kParse) {
    std::println("parse rc {}", res ? 0 : static_cast<int>(res.error().e_code));
    return 1;
  }
  return 0;
}

auto case_small_stream() -> int {
  ByteBuilder number;
  fn_bb_u2(number, 0);
  fn_bb_u2(number, 0);
  fn_bb_u2(number, 0);
  fn_bb_f8(number, 42.5);
  const std::uint32_t ku4_pos{25};
  const std::vector<std::byte> vec_stream{
      join({bof_globals(), boundsheet(ku4_pos), eof_rec(), bof_sheet(),
            rec(0x0203, fn_bb_take(number)), eof_rec()})};
  const std::vector<std::byte> vec_ole{make_ole(vec_stream, default_spec())};
  auto res_wb{open_wb(vec_ole)};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb{std::move(*res_wb)};
  auto res{cppxls::xls::parse_worksheet(wb, 0)};
  if (!res) {
    std::println("parse failed: {}", res.error().str_message);
    return 1;
  }
  const cppxls::core::Cell* p{sheet_cell(*res, 0, 0)};
  if (p == nullptr || p->fp8_value != 42.5) {
    std::println("cell value {}", p == nullptr ? -1.0 : p->fp8_value);
    return 1;
  }
  return 0;
}

auto case_bool_err_cell() -> int {
  ByteBuilder b_true;
  fn_bb_u2(b_true, 0);
  fn_bb_u2(b_true, 0);
  fn_bb_u2(b_true, 0);
  fn_bb_u1(b_true, 1);
  fn_bb_u1(b_true, 0);
  ByteBuilder b_false;
  fn_bb_u2(b_false, 0);
  fn_bb_u2(b_false, 1);
  fn_bb_u2(b_false, 0);
  fn_bb_u1(b_false, 0);
  fn_bb_u1(b_false, 0);
  ByteBuilder b_err;
  fn_bb_u2(b_err, 0);
  fn_bb_u2(b_err, 2);
  fn_bb_u2(b_err, 0);
  fn_bb_u1(b_err, 0x07);
  fn_bb_u1(b_err, 1);
  const std::vector<std::byte> vec_stream{globals_then(join(
      {bof_sheet(), rec(0x0205, fn_bb_take(b_true)),
       rec(0x0205, fn_bb_take(b_false)), rec(0x0205, fn_bb_take(b_err)),
       eof_rec()}))};
  auto res_wb{open_wb(make_ole(vec_stream, default_spec()))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb{std::move(*res_wb)};
  auto res{cppxls::xls::parse_worksheet(wb, 0)};
  if (!res) {
    std::println("parse failed: {}", res.error().str_message);
    return 1;
  }
  const cppxls::core::Cell* p_true{sheet_cell(*res, 0, 0)};
  const cppxls::core::Cell* p_false{sheet_cell(*res, 0, 1)};
  const cppxls::core::Cell* p_err{sheet_cell(*res, 0, 2)};
  if (p_true == nullptr || !p_true->b_bool || p_true->fp8_value != 1.0
      || p_false == nullptr || !p_false->b_bool || p_false->fp8_value != 0.0
      || p_err == nullptr || !p_err->b_err
      || p_err->e_errcode != cppxls::core::CellErr::kDiv0) {
    std::println("boolerr cells malformed");
    return 1;
  }
  if (cppxls::core::cell_text(wb, *p_true).str_value != "true"
      || cppxls::core::cell_text(wb, *p_err).str_value != "#ERR") {
    std::println("cell_text bool/err mismatch");
    return 1;
  }
  return 0;
}

auto case_rstring_cell() -> int {
  ByteBuilder rstring;
  fn_bb_u2(rstring, 0);
  fn_bb_u2(rstring, 0);
  fn_bb_u2(rstring, 0);
  fn_bb_u2(rstring, 2);
  fn_bb_u1(rstring, 0);
  fn_bb_raw(rstring, "QQ");
  fn_bb_u2(rstring, 0);
  const std::vector<std::byte> vec_stream{globals_then(join(
      {bof_sheet(), rec(0x00D6, fn_bb_take(rstring)), eof_rec()}))};
  auto res_wb{open_wb(make_ole(vec_stream, default_spec()))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb{std::move(*res_wb)};
  auto res{cppxls::xls::parse_worksheet(wb, 0)};
  if (!res) {
    std::println("parse failed: {}", res.error().str_message);
    return 1;
  }
  const cppxls::core::Cell* p{sheet_cell(*res, 0, 0)};
  if (p == nullptr || !p->opt_str || *p->opt_str != "QQ"
      || p->e_id != cppxls::core::Record::kLabel) {
    std::println("rstring cell malformed");
    return 1;
  }
  if (!cppxls::core::cell_text(wb, *p).b_quoted) {
    std::println("cell_text not quoted");
    return 1;
  }
  return 0;
}

auto case_meta_fields() -> int {
  ByteBuilder window1;
  for (std::size_t st_i{0}; st_i < 5; ++st_i) {
    fn_bb_u2(window1, 0);
  }
  fn_bb_u2(window1, 3);
  fn_bb_u2(window1, 0);
  fn_bb_u2(window1, 0);
  fn_bb_u2(window1, 0);
  const std::vector<std::byte> vec_window1{rec(0x003D, fn_bb_take(window1))};
  ByteBuilder defcol;
  fn_bb_u2(defcol, 9);
  ByteBuilder colinfo;
  fn_bb_u2(colinfo, 1);
  fn_bb_u2(colinfo, 3);
  fn_bb_u2(colinfo, 2000);
  fn_bb_u2(colinfo, 5);
  fn_bb_u2(colinfo, 1);
  fn_bb_u2(colinfo, 0);
  const std::uint32_t ku4_pos{static_cast<std::uint32_t>(
      bof_globals().size() + 13 + vec_window1.size() + 4 + (kStPad + 4))};
  const std::vector<std::byte> vec_stream{
      join({bof_globals(), boundsheet(ku4_pos), vec_window1, eof_rec(),
            pad_rec(kStPad), bof_sheet(), rec(0x0055, fn_bb_take(defcol)),
            rec(0x007D, fn_bb_take(colinfo)), eof_rec()})};
  auto res_wb{open_wb(make_ole(vec_stream, default_spec()))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb{std::move(*res_wb)};
  auto res{cppxls::xls::parse_worksheet(wb, 0)};
  if (!res) {
    std::println("parse failed: {}", res.error().str_message);
    return 1;
  }
  if (wb.u2_active_sheet != 3 || res->u2_defcolwidth != 9
      || res->vec_colinfo.size() != 1 || res->vec_colinfo[0].u2_first != 1
      || res->vec_colinfo[0].u2_last != 3
      || res->vec_colinfo[0].u2_width != 2000
      || res->vec_colinfo[0].u2_xf != 5
      || res->vec_colinfo[0].e_flags
             != cppxls::core::ColFlags::kHidden) {
    std::println("meta fields mismatch active {} defcol {} cols {}",
                 wb.u2_active_sheet, res->u2_defcolwidth,
                 res->vec_colinfo.size());
    return 1;
  }
  return 0;
}

auto case_cell_overwrite() -> int {
  ByteBuilder label1;
  fn_bb_u2(label1, 0);
  fn_bb_u2(label1, 0);
  fn_bb_u2(label1, 0);
  fn_bb_u2(label1, 2);
  fn_bb_u1(label1, 0);
  fn_bb_raw(label1, "AB");
  ByteBuilder num1;
  fn_bb_u2(num1, 0);
  fn_bb_u2(num1, 0);
  fn_bb_u2(num1, 0);
  fn_bb_f8(num1, 1.5);
  ByteBuilder label2;
  fn_bb_u2(label2, 0);
  fn_bb_u2(label2, 1);
  fn_bb_u2(label2, 0);
  fn_bb_u2(label2, 2);
  fn_bb_u1(label2, 0);
  fn_bb_raw(label2, "XY");
  ByteBuilder blank2;
  fn_bb_u2(blank2, 0);
  fn_bb_u2(blank2, 1);
  fn_bb_u2(blank2, 9);
  ByteBuilder num3;
  fn_bb_u2(num3, 0);
  fn_bb_u2(num3, 2);
  fn_bb_u2(num3, 0);
  fn_bb_f8(num3, 9.5);
  ByteBuilder label3;
  fn_bb_u2(label3, 0);
  fn_bb_u2(label3, 2);
  fn_bb_u2(label3, 0);
  fn_bb_u2(label3, 2);
  fn_bb_u1(label3, 0);
  fn_bb_raw(label3, "PQ");
  const std::vector<std::byte> vec_stream{globals_then(join(
      {bof_sheet(), rec(0x0204, fn_bb_take(label1)),
       rec(0x0203, fn_bb_take(num1)), rec(0x0204, fn_bb_take(label2)),
       rec(0x0201, fn_bb_take(blank2)), rec(0x0203, fn_bb_take(num3)),
       rec(0x0204, fn_bb_take(label3)), eof_rec()}))};
  auto res_wb{open_wb(make_ole(vec_stream, default_spec()))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb{std::move(*res_wb)};
  auto res{cppxls::xls::parse_worksheet(wb, 0)};
  if (!res) {
    std::println("parse failed: {}", res.error().str_message);
    return 1;
  }
  const cppxls::core::Cell* p_num{sheet_cell(*res, 0, 0)};
  const cppxls::core::Cell* p_blank{sheet_cell(*res, 0, 1)};
  const cppxls::core::Cell* p_label{sheet_cell(*res, 0, 2)};
  if (p_num == nullptr || p_num->e_id != cppxls::core::Record::kNumber
      || p_num->opt_str || p_num->fp8_value != 1.5
      || cppxls::core::cell_text(wb, *p_num).str_value != "1.5") {
    std::println("number-after-label stale: {}",
                 p_num == nullptr
                     ? std::string{"<none>"}
                     : cppxls::core::cell_text(wb, *p_num).str_value);
    return 1;
  }
  if (p_blank == nullptr || p_blank->e_id != cppxls::core::Record::kBlank
      || p_blank->opt_str
      || !cppxls::core::cell_text(wb, *p_blank).str_value.empty()) {
    std::println("blank-after-label stale: {}",
                 p_blank == nullptr
                     ? std::string{"<none>"}
                     : cppxls::core::cell_text(wb, *p_blank).str_value);
    return 1;
  }
  if (p_label == nullptr || p_label->e_id != cppxls::core::Record::kLabel
      || !p_label->opt_str || *p_label->opt_str != "PQ"
      || cppxls::core::cell_text(wb, *p_label).str_value != "PQ") {
    std::println("label-after-number wrong: {}",
                 p_label == nullptr || !p_label->opt_str
                     ? std::string{"<none>"}
                     : *p_label->opt_str);
    return 1;
  }
  return 0;
}

auto case_boundsheet5_empty_name() -> int {
  ByteBuilder bof5g;
  fn_bb_u2(bof5g, 0x0500);
  fn_bb_u2(bof5g, 0x0005);
  ByteBuilder bof5s;
  fn_bb_u2(bof5s, 0x0500);
  fn_bb_u2(bof5s, 0x0010);
  ByteBuilder bs;
  fn_bb_u4(bs, 23);
  fn_bb_u1(bs, 0);
  fn_bb_u1(bs, 0);
  fn_bb_u1(bs, 0);
  ByteBuilder number;
  fn_bb_u2(number, 0);
  fn_bb_u2(number, 0);
  fn_bb_u2(number, 0);
  fn_bb_f8(number, 1.5);
  const std::vector<std::byte> vec_stream{join(
      {rec(0x0809, fn_bb_take(bof5g)), rec(0x0085, fn_bb_take(bs)), eof_rec(),
       rec(0x0809, fn_bb_take(bof5s)), rec(0x0203, fn_bb_take(number)),
       eof_rec(), pad_rec(kStPad)})};
  auto res_wb{open_wb(make_ole(vec_stream, default_spec()))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb{std::move(*res_wb)};
  if (wb.vec_sheets.size() != 1 || !wb.vec_sheets[0].str_name.empty()) {
    std::println("sheets {} name {}", wb.vec_sheets.size(),
                 wb.vec_sheets.empty() ? "?" : wb.vec_sheets[0].str_name);
    return 1;
  }
  auto res{cppxls::xls::parse_worksheet(wb, 0)};
  if (!res) {
    std::println("parse failed: {}", res.error().str_message);
    return 1;
  }
  const cppxls::core::Cell* p{sheet_cell(*res, 0, 0)};
  if (p == nullptr || p->fp8_value != 1.5) {
    std::println("cell {}", p == nullptr ? -1.0 : p->fp8_value);
    return 1;
  }
  return 0;
}

auto case_font5_empty_name() -> int {
  ByteBuilder bof5g;
  fn_bb_u2(bof5g, 0x0500);
  fn_bb_u2(bof5g, 0x0005);
  ByteBuilder font;
  for (std::size_t st_i{0}; st_i < 7; ++st_i) {
    fn_bb_u2(font, 0);
  }
  fn_bb_u1(font, 0);
  const std::vector<std::byte> vec_stream{join(
      {rec(0x0809, fn_bb_take(bof5g)), rec(0x0031, fn_bb_take(font)), eof_rec(),
       pad_rec(kStPad)})};
  auto res_wb{open_wb(make_ole(vec_stream, default_spec()))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb{std::move(*res_wb)};
  if (wb.vec_fonts.size() != 1 || !wb.vec_fonts[0].str_name.empty()) {
    std::println("fonts {} name {}", wb.vec_fonts.size(),
                 wb.vec_fonts.empty() ? "?" : wb.vec_fonts[0].str_name);
    return 1;
  }
  return 0;
}

auto case_format5_empty_name() -> int {
  ByteBuilder bof5g;
  fn_bb_u2(bof5g, 0x0500);
  fn_bb_u2(bof5g, 0x0005);
  ByteBuilder fmt;
  fn_bb_u2(fmt, 0);
  fn_bb_u1(fmt, 0);
  const std::vector<std::byte> vec_stream{join(
      {rec(0x0809, fn_bb_take(bof5g)), rec(0x041E, fn_bb_take(fmt)), eof_rec(),
       pad_rec(kStPad)})};
  auto res_wb{open_wb(make_ole(vec_stream, default_spec()))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb{std::move(*res_wb)};
  if (wb.vec_formats.size() != 1 || !wb.vec_formats[0].str_value.empty()) {
    std::println("formats {} value {}", wb.vec_formats.size(),
                 wb.vec_formats.empty() ? "?" : wb.vec_formats[0].str_value);
    return 1;
  }
  return 0;
}

auto case_fast_open_parity() -> int {
  ByteBuilder font;
  for (std::size_t st_i{0}; st_i < 7; ++st_i) {
    fn_bb_u2(font, 0);
  }
  fn_bb_u1(font, 5);
  fn_bb_u1(font, 0);
  fn_bb_raw(font, "Arial");
  ByteBuilder format;
  fn_bb_u2(format, 0);
  fn_bb_u2(format, 4);
  fn_bb_u1(format, 0);
  fn_bb_raw(format, "0.00");
  ByteBuilder xf;
  fn_bb_u2(xf, 0);
  fn_bb_u2(xf, 1);
  ByteBuilder sst;
  fn_bb_u4(sst, 2);
  fn_bb_u4(sst, 2);
  fn_bb_u2(sst, 3);
  fn_bb_u1(sst, 0);
  fn_bb_raw(sst, "AAA");
  fn_bb_u2(sst, 2);
  fn_bb_u1(sst, 0);
  fn_bb_raw(sst, "BB");
  ByteBuilder number;
  fn_bb_u2(number, 0);
  fn_bb_u2(number, 0);
  fn_bb_u2(number, 0);
  fn_bb_f8(number, 1.5);
  ByteBuilder labelsst;
  fn_bb_u2(labelsst, 0);
  fn_bb_u2(labelsst, 1);
  fn_bb_u2(labelsst, 0);
  fn_bb_u4(labelsst, 0);
  ByteBuilder label;
  fn_bb_u2(label, 1);
  fn_bb_u2(label, 0);
  fn_bb_u2(label, 0);
  fn_bb_u2(label, 2);
  fn_bb_u1(label, 0);
  fn_bb_raw(label, "PQ");
  ByteBuilder boolerr;
  fn_bb_u2(boolerr, 3);
  fn_bb_u2(boolerr, 0);
  fn_bb_u2(boolerr, 0);
  fn_bb_u1(boolerr, 1);
  fn_bb_u1(boolerr, 0);
  ByteBuilder rowrec;
  fn_bb_u2(rowrec, 5);
  ByteBuilder merged;
  fn_bb_u2(merged, 1);
  fn_bb_u2(merged, 0);
  fn_bb_u2(merged, 1);
  fn_bb_u2(merged, 0);
  fn_bb_u2(merged, 0);
  const std::vector<std::byte> vec_font{rec(0x0231, fn_bb_take(font))};
  const std::vector<std::byte> vec_format{rec(0x041E, fn_bb_take(format))};
  const std::vector<std::byte> vec_xf{rec(0x00E0, fn_bb_take(xf))};
  const std::vector<std::byte> vec_sst{rec(0x00FC, fn_bb_take(sst))};
  const std::uint32_t ku4_pos{static_cast<std::uint32_t>(
      bof_globals().size() + 13 + vec_font.size() + vec_format.size()
      + vec_xf.size() + vec_sst.size() + 4 + (kStPad + 4))};
  const std::vector<std::byte> vec_stream{
      join({bof_globals(), boundsheet(ku4_pos), vec_font, vec_format, vec_xf,
            vec_sst, eof_rec(), pad_rec(kStPad), bof_sheet(),
            rec(0x0203, fn_bb_take(number)), rec(0x00FD, fn_bb_take(labelsst)),
            rec(0x0204, fn_bb_take(label)), rec(0x0205, fn_bb_take(boolerr)),
            rec(0x0208, fn_bb_take(rowrec)), rec(0x00E5, fn_bb_take(merged)),
            eof_rec()})};
  const std::vector<std::byte> vec_ole{make_ole(vec_stream, default_spec())};
  auto res_wb_full{open_wb_mode(vec_ole, cppxls::core::OpenMode::eFull)};
  if (!res_wb_full) {
    return 1;
  }
  auto res_wb_fast{open_wb_mode(vec_ole, cppxls::core::OpenMode::eFastRead)};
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
  ByteBuilder sst;
  fn_bb_u4(sst, 1);
  fn_bb_u4(sst, 1);
  fn_bb_u2(sst, 2);
  fn_bb_u1(sst, 0);
  fn_bb_raw(sst, "A");
  ByteBuilder c1;
  fn_bb_u1(c1, 0);
  ByteBuilder c2;
  fn_bb_u1(c2, 0);
  fn_bb_raw(c2, "B");
  const std::vector<std::byte> vec_stream{join(
      {bof_globals(), pad_rec(kStPad), boundsheet(4229),
       rec(0x00FC, fn_bb_take(sst)), rec(0x003C, fn_bb_take(c1)),
       rec(0x003C, fn_bb_take(c2)), eof_rec()})};
  const std::vector<std::byte> vec_ole{make_ole(vec_stream, default_spec())};
  auto res_wb_full{open_wb_mode(vec_ole, cppxls::core::OpenMode::eFull)};
  if (!res_wb_full) {
    return 1;
  }
  auto res_wb_fast{open_wb_mode(vec_ole, cppxls::core::OpenMode::eFastRead)};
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
  ByteBuilder trunc;
  fn_bb_u2(trunc, 0x0203);
  fn_bb_u2(trunc, 100);
  for (std::size_t st_i{0}; st_i < 10; ++st_i) {
    fn_bb_u1(trunc, 0);
  }
  const std::vector<std::byte> vec_stream{
      join({bof_globals(), boundsheet(0), fn_bb_take(trunc)})};
  auto res{cppxls::xls::open_workbook_buffer(
      make_ole(vec_stream, default_spec()),
      cppxls::core::OpenMode::eFastRead)};
  if (res || res.error().e_code != cppxls::core::ErrorCode::kParse) {
    std::println("open rc {}", res ? 0 : static_cast<int>(res.error().e_code));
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
  const cppxls::core::Workbook wb{std::move(*res_wb)};
  auto res{cppxls::xls::parse_worksheet(wb, 0)};
  if (!res) {
    std::println("parse failed: {}", res.error().str_message);
    return 1;
  }
  if (!res->b_empty || !res->vec_rows.empty()
      || cppxls::core::worksheet_row_count(*res) != 0
      || cppxls::core::worksheet_col_count(*res) != 0) {
    std::println("rows {} cols {}", res->vec_rows.size(),
                 cppxls::core::worksheet_col_count(*res));
    return 1;
  }
  return 0;
}

auto case_cell_descending_row() -> int {
  std::vector<std::byte> vec_sheet{bof_sheet()};
  for (int int4_col{5}; int4_col >= 0; --int4_col) {
    ByteBuilder num;
    fn_bb_u2(num, 0);
    fn_bb_u2(num, static_cast<std::uint16_t>(int4_col));
    fn_bb_u2(num, 0);
    fn_bb_f8(num, 100.0 + int4_col);
    const std::vector<std::byte> vec_rec{rec(0x0203, fn_bb_take(num))};
    vec_sheet.insert(vec_sheet.end(), vec_rec.begin(), vec_rec.end());
  }
  const std::vector<std::byte> vec_eof{eof_rec()};
  vec_sheet.insert(vec_sheet.end(), vec_eof.begin(), vec_eof.end());
  const std::vector<std::byte> vec_stream{globals_then(std::move(vec_sheet))};
  auto res_wb{open_wb(make_ole(vec_stream, default_spec()))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb{std::move(*res_wb)};
  auto res{cppxls::xls::parse_worksheet(wb, 0)};
  if (!res) {
    std::println("parse failed: {}", res.error().str_message);
    return 1;
  }
  if (res->vec_rows.size() != 1 || res->vec_rows[0].vec_cells.size() != 6
      || cppxls::core::worksheet_col_count(*res) != 6) {
    std::println("descending row shape rows {} cells {} cols {}",
                 res->vec_rows.size(), res->vec_rows[0].vec_cells.size(),
                 cppxls::core::worksheet_col_count(*res));
    return 1;
  }
  for (std::uint16_t u2_c{0}; u2_c < 6; ++u2_c) {
    const cppxls::core::Cell& cell{res->vec_rows[0].vec_cells[u2_c]};
    if (cell.u4_col != u2_c) {
      std::println("col {} out of order at index {}", cell.u4_col, u2_c);
      return 1;
    }
    const cppxls::core::CellText txt{cppxls::core::cell_text(wb, cell)};
    const std::string str_want{std::format("{}", 100 + u2_c)};
    if (txt.b_quoted || txt.str_value != str_want) {
      std::println("col {} text {} want {}", u2_c, txt.str_value, str_want);
      return 1;
    }
  }
  return 0;
}

auto case_cell_deferred_semantics() -> int {
  ByteBuilder num0;
  fn_bb_u2(num0, 0);
  fn_bb_u2(num0, 0);
  fn_bb_u2(num0, 0);
  fn_bb_f8(num0, 1.0);
  ByteBuilder num2;
  fn_bb_u2(num2, 0);
  fn_bb_u2(num2, 2);
  fn_bb_u2(num2, 0);
  fn_bb_f8(num2, 2.0);
  ByteBuilder merge0;
  fn_bb_u2(merge0, 1);
  fn_bb_u2(merge0, 0);
  fn_bb_u2(merge0, 0);
  fn_bb_u2(merge0, 0);
  fn_bb_u2(merge0, 3);
  ByteBuilder num1a;
  fn_bb_u2(num1a, 0);
  fn_bb_u2(num1a, 1);
  fn_bb_u2(num1a, 0);
  fn_bb_f8(num1a, 3.0);
  ByteBuilder merge1;
  fn_bb_u2(merge1, 1);
  fn_bb_u2(merge1, 0);
  fn_bb_u2(merge1, 0);
  fn_bb_u2(merge1, 1);
  fn_bb_u2(merge1, 2);
  ByteBuilder num1b;
  fn_bb_u2(num1b, 0);
  fn_bb_u2(num1b, 1);
  fn_bb_u2(num1b, 0);
  fn_bb_f8(num1b, 4.0);
  ByteBuilder num5;
  fn_bb_u2(num5, 0);
  fn_bb_u2(num5, 5);
  fn_bb_u2(num5, 0);
  fn_bb_f8(num5, 5.0);
  ByteBuilder formula;
  fn_bb_u2(formula, 0);
  fn_bb_u2(formula, 4);
  fn_bb_u2(formula, 0);
  fn_bb_u1(formula, 0);
  fn_bb_u1(formula, 0);
  fn_bb_u1(formula, 0);
  fn_bb_u1(formula, 0);
  fn_bb_u1(formula, 0);
  fn_bb_u1(formula, 0);
  fn_bb_u1(formula, 0xFF);
  fn_bb_u1(formula, 0xFF);
  fn_bb_u2(formula, 0);
  fn_bb_u4(formula, 0);
  fn_bb_u2(formula, 0);
  ByteBuilder str;
  fn_bb_u2(str, 1);
  fn_bb_u1(str, 1);
  fn_bb_u2(str, 0x44);
  const std::vector<std::byte> vec_stream{globals_then(join(
      {bof_sheet(), rec(0x0203, fn_bb_take(num0)),
       rec(0x0203, fn_bb_take(num2)), rec(0x00E5, fn_bb_take(merge0)),
       rec(0x0203, fn_bb_take(num1a)), rec(0x00E5, fn_bb_take(merge1)),
       rec(0x0203, fn_bb_take(num1b)), rec(0x0203, fn_bb_take(num5)),
       rec(0x0006, fn_bb_take(formula)), rec(0x0207, fn_bb_take(str)),
       eof_rec()}))};
  auto res_wb{open_wb(make_ole(vec_stream, default_spec()))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb{std::move(*res_wb)};
  auto res{cppxls::xls::parse_worksheet(wb, 0)};
  if (!res) {
    std::println("parse failed: {}", res.error().str_message);
    return 1;
  }
  if (res->vec_rows[0].vec_cells.size() != 5
      || cppxls::core::worksheet_col_count(*res) != 6) {
    std::println("deferred row shape cells {} cols {}",
                 res->vec_rows[0].vec_cells.size(),
                 cppxls::core::worksheet_col_count(*res));
    return 1;
  }
  struct WantCol {
    std::uint32_t u4_col;
    const char* ch_text;
    bool b_quoted;
    std::uint32_t u4_rows;
    std::uint32_t u4_cols;
  };
  const std::array<WantCol, 5> karr_want{{
      {0, "1", false, 1, 4},
      {1, "4", false, 1, 2},
      {2, "2", false, 0, 0},
      {4, "D", true, 0, 0},
      {5, "5", false, 0, 0},
  }};
  for (const WantCol& want : karr_want) {
    const cppxls::core::Cell* p{sheet_cell(*res, 0, want.u4_col)};
    if (p == nullptr) {
      std::println("cell col {} missing", want.u4_col);
      return 1;
    }
    const cppxls::core::CellText txt{cppxls::core::cell_text(wb, *p)};
    if (txt.str_value != want.ch_text || txt.b_quoted != want.b_quoted
        || p->u4_rowspan != want.u4_rows || p->u4_colspan != want.u4_cols) {
      std::println("col {} text {} quoted {} rowspan {} colspan {}",
                   want.u4_col, txt.str_value, txt.b_quoted, p->u4_rowspan,
                   p->u4_colspan);
      return 1;
    }
  }
  return 0;
}

auto case_deferred_string_wins() -> int {
  ByteBuilder label;
  fn_bb_u2(label, 0);
  fn_bb_u2(label, 0);
  fn_bb_u2(label, 0x000F);
  fn_bb_u2(label, 3);
  fn_bb_u1(label, 0x01);
  fn_bb_utf16(label, u"AAA");
  ByteBuilder num5;
  fn_bb_u2(num5, 0);
  fn_bb_u2(num5, 5);
  fn_bb_u2(num5, 0);
  fn_bb_f8(num5, 200.0);
  ByteBuilder num2;
  fn_bb_u2(num2, 0);
  fn_bb_u2(num2, 2);
  fn_bb_u2(num2, 0);
  fn_bb_f8(num2, 100.0);
  ByteBuilder formula;
  fn_bb_u2(formula, 0);
  fn_bb_u2(formula, 0);
  fn_bb_u2(formula, 0);
  fn_bb_u1(formula, 0);
  fn_bb_u1(formula, 0);
  fn_bb_u1(formula, 0);
  fn_bb_u1(formula, 0);
  fn_bb_u1(formula, 0);
  fn_bb_u1(formula, 0);
  fn_bb_u1(formula, 0xFF);
  fn_bb_u1(formula, 0xFF);
  fn_bb_u2(formula, 0);
  fn_bb_u4(formula, 0);
  fn_bb_u2(formula, 0);
  ByteBuilder str;
  fn_bb_u2(str, 1);
  fn_bb_u1(str, 1);
  fn_bb_u2(str, 0x58);
  const std::vector<std::byte> vec_stream{globals_then(join(
      {bof_sheet(), rec(0x0204, fn_bb_take(label)),
       rec(0x0203, fn_bb_take(num5)), rec(0x0203, fn_bb_take(num2)),
       rec(0x0006, fn_bb_take(formula)), rec(0x0207, fn_bb_take(str)),
       eof_rec()}))};
  auto res_wb{open_wb(make_ole(vec_stream, default_spec()))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb{std::move(*res_wb)};
  auto res{cppxls::xls::parse_worksheet(wb, 0)};
  if (!res) {
    std::println("parse failed: {}", res.error().str_message);
    return 1;
  }
  const cppxls::core::Cell* p{sheet_cell(*res, 0, 0)};
  if (p == nullptr || p->e_id != cppxls::core::Record::kFormula) {
    std::println("col0 missing or not formula");
    return 1;
  }
  const cppxls::core::CellText txt{cppxls::core::cell_text(wb, *p)};
  if (txt.str_value != "X" || !txt.b_quoted) {
    std::println("col0 text [{}] quoted {}", txt.str_value, txt.b_quoted);
    return 1;
  }
  if (res->vec_rows[0].vec_cells.size() != 3
      || cppxls::core::worksheet_col_count(*res) != 6) {
    std::println("shape cells {} cols {}", res->vec_rows[0].vec_cells.size(),
                 cppxls::core::worksheet_col_count(*res));
    return 1;
  }
  return 0;
}

auto case_font_attrs() -> int {
  ByteBuilder font;
  fn_bb_u2(font, 240);
  fn_bb_u2(font, 0x003A);
  fn_bb_u2(font, 10);
  fn_bb_u2(font, 0x02BC);
  fn_bb_u2(font, 1);
  fn_bb_u1(font, 2);
  fn_bb_u1(font, 3);
  fn_bb_u1(font, 134);
  fn_bb_u1(font, 0);
  fn_bb_u1(font, 5);
  fn_bb_u1(font, 0x01);
  fn_bb_utf16(font, u"FontX");
  const std::vector<std::byte> vec_stream{
      join({bof_globals(), pad_rec(kStPad), rec(0x0031, fn_bb_take(font))})};
  auto res_wb{open_wb(make_ole(vec_stream, default_spec()))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb{std::move(*res_wb)};
  if (wb.vec_fonts.size() != 1) {
    std::println("font count {}", wb.vec_fonts.size());
    return 1;
  }
  const cppxls::core::FontInfo& f{wb.vec_fonts[0]};
  if (f.str_name != "FontX" || f.u2_height != 240 ||
      f.e_attr != static_cast<cppxls::core::FontAttr>(0x003A) ||
      f.u2_color != 10 || f.u2_bold != 0x02BC ||
      f.e_escapement != cppxls::core::FontEscapement::kSuperscript ||
      f.e_underline != cppxls::core::FontUnderline::kDouble ||
      f.u1_family != 3 || f.u1_charset != 134) {
    std::println("font fields wrong: name {} h {} attr {} col {} bold {} esc {}"
                 " ul {} fam {} cs {}",
                 f.str_name, f.u2_height,
                 static_cast<std::uint16_t>(f.e_attr), f.u2_color, f.u2_bold,
                 static_cast<std::uint16_t>(f.e_escapement),
                 static_cast<std::uint8_t>(f.e_underline), f.u1_family,
                 f.u1_charset);
    return 1;
  }
  return 0;
}

auto case_merge_span_coords() -> int {
  ByteBuilder num5;
  fn_bb_u2(num5, 0);
  fn_bb_u2(num5, 5);
  fn_bb_u2(num5, 0);
  fn_bb_f8(num5, 5.0);
  ByteBuilder merge;
  fn_bb_u2(merge, 1);
  fn_bb_u2(merge, 0);
  fn_bb_u2(merge, 0);
  fn_bb_u2(merge, 1);
  fn_bb_u2(merge, 2);
  const std::vector<std::byte> vec_stream{globals_then(join(
      {bof_sheet(), rec(0x0203, fn_bb_take(num5)),
       rec(0x00E5, fn_bb_take(merge)), eof_rec()}))};
  auto res_wb{open_wb(make_ole(vec_stream, default_spec()))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb{std::move(*res_wb)};
  auto res{cppxls::xls::parse_worksheet(wb, 0)};
  if (!res) {
    std::println("parse failed: {}", res.error().str_message);
    return 1;
  }
  const cppxls::core::Cell* p{sheet_cell(*res, 0, 1)};
  if (p == nullptr || p->u4_row != 0 || p->u4_col != 1 ||
      p->u4_rowspan != 1 || p->u4_colspan != 2) {
    std::println("anchor cell row {} col {} rowspan {} colspan {}",
                 p ? p->u4_row : 9999, p ? p->u4_col : 9999,
                 p ? p->u4_rowspan : 0, p ? p->u4_colspan : 0);
    return 1;
  }
  const cppxls::core::Cell* p5{sheet_cell(*res, 0, 5)};
  if (p5 == nullptr || p5->fp8_value != 5.0 || p5->u4_col != 5) {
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
  const cppxls::core::Workbook wb{std::move(*res_wb)};
  bool b_ok{wb.vec_sheets.size() == 1};
  for (const std::size_t kst_idx : std::array<std::size_t, 3>{
           wb.vec_sheets.size(), wb.vec_sheets.size() + 1, 1000000}) {
    const auto res{cppxls::xls::parse_worksheet(wb, kst_idx)};
    if (res || res.error().e_code != cppxls::core::ErrorCode::kInvalid ||
        res.error().str_message != "worksheet index out of range") {
      std::println(
          "xls worksheet index {} accepted code {}", kst_idx,
          res ? std::string{"ok"}
              : std::string{cppxls::core::error_text(res.error().e_code)});
      b_ok = false;
    }
  }
  const auto res_ok{cppxls::xls::parse_worksheet(wb, 0)};
  return b_ok && res_ok ? 0 : 1;
}

auto case_xls_parse_no_dispatch() -> int {
  XlsxSpec spec;
  spec.str_sheet1 =
      "<sheetData><row r=\"1\"><c r=\"A1\"><v>7</v></c></row></sheetData>";
  auto res_wb{open_xlsx_wb(make_xlsx(spec))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb{std::move(*res_wb)};
  const auto res_xls{cppxls::xls::parse_worksheet(wb, 0)};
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
  const auto res_xlsx{cppxls::xlsx::parse_xlsx_worksheet(wb, 0)};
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
  constexpr std::array<DimsCell, 13> karr_want{{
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
    ByteBuilder bb;
    fn_bb_u4(bb, 0);
    fn_bb_u4(bb, u2_rw_mac);
    fn_bb_u2(bb, 0);
    fn_bb_u2(bb, u2_col_mac);
    fn_bb_u2(bb, 0);
    std::vector<std::byte> vec_body{fn_bb_take(bb)};
    vec_body.resize(st_body);
    return rec(0x0200, std::move(vec_body));
  }};
  const auto fn_book{[](const std::vector<std::byte>& vec_dims,
                         bool b_dims_first) -> std::vector<std::byte> {
    ByteBuilder bb_sst;
    fn_bb_u4(bb_sst, 2);
    fn_bb_u4(bb_sst, 2);
    fn_bb_u2(bb_sst, 5);
    fn_bb_u1(bb_sst, 0);
    fn_bb_raw(bb_sst, "alpha");
    fn_bb_u2(bb_sst, 2);
    fn_bb_u1(bb_sst, 1);
    fn_bb_u2(bb_sst, 0x4E2D);
    fn_bb_u2(bb_sst, 0x6587);
    const std::vector<std::byte> vec_sst{rec(0x00FC, fn_bb_take(bb_sst))};
    const std::uint32_t ku4_pos{static_cast<std::uint32_t>(
        bof_globals().size() + 13 + vec_sst.size() + 4 + (kStPad + 4))};
    ByteBuilder bb_number;
    fn_bb_u2(bb_number, 0);
    fn_bb_u2(bb_number, 1);
    fn_bb_u2(bb_number, 0);
    fn_bb_f8(bb_number, 1.5);
    ByteBuilder bb_labelsst_a;
    fn_bb_u2(bb_labelsst_a, 2);
    fn_bb_u2(bb_labelsst_a, 0);
    fn_bb_u2(bb_labelsst_a, 0);
    fn_bb_u4(bb_labelsst_a, 0);
    ByteBuilder bb_label;
    fn_bb_u2(bb_label, 2);
    fn_bb_u2(bb_label, 3);
    fn_bb_u2(bb_label, 0);
    fn_bb_u2(bb_label, 4);
    fn_bb_u1(bb_label, 0);
    fn_bb_raw(bb_label, "beta");
    ByteBuilder bb_labelsst_b;
    fn_bb_u2(bb_labelsst_b, 2);
    fn_bb_u2(bb_labelsst_b, 4);
    fn_bb_u2(bb_labelsst_b, 0);
    fn_bb_u4(bb_labelsst_b, 1);
    ByteBuilder bb_rk;
    fn_bb_u2(bb_rk, 3);
    fn_bb_u2(bb_rk, 1);
    fn_bb_u2(bb_rk, 0);
    fn_bb_u4(bb_rk, 0x1E);
    ByteBuilder bb_mulrk;
    fn_bb_u2(bb_mulrk, 4);
    fn_bb_u2(bb_mulrk, 0);
    for (const std::uint32_t ku4_rk :
         std::array<std::uint32_t, 3>{0x06, 0x3FF40000, 0x0E}) {
      fn_bb_u2(bb_mulrk, 0);
      fn_bb_u4(bb_mulrk, ku4_rk);
    }
    fn_bb_u2(bb_mulrk, 2);
    ByteBuilder bb_bool_true;
    fn_bb_u2(bb_bool_true, 5);
    fn_bb_u2(bb_bool_true, 5);
    fn_bb_u2(bb_bool_true, 0);
    fn_bb_u1(bb_bool_true, 1);
    fn_bb_u1(bb_bool_true, 0);
    ByteBuilder bb_bool_err;
    fn_bb_u2(bb_bool_err, 6);
    fn_bb_u2(bb_bool_err, 0);
    fn_bb_u2(bb_bool_err, 0);
    fn_bb_u1(bb_bool_err, 0x7F);
    fn_bb_u1(bb_bool_err, 1);
    ByteBuilder bb_formula;
    fn_bb_u2(bb_formula, 7);
    fn_bb_u2(bb_formula, 4);
    fn_bb_u2(bb_formula, 0);
    fn_bb_f8(bb_formula, 5.0);
    fn_bb_u2(bb_formula, 0);
    fn_bb_u4(bb_formula, 0);
    fn_bb_u2(bb_formula, 3);
    fn_bb_u1(bb_formula, 0x1E);
    fn_bb_u2(bb_formula, 5);
    ByteBuilder bb_blank;
    fn_bb_u2(bb_blank, 9);
    fn_bb_u2(bb_blank, 6);
    fn_bb_u2(bb_blank, 0);
    ByteBuilder bb_merged;
    fn_bb_u2(bb_merged, 1);
    fn_bb_u2(bb_merged, 11);
    fn_bb_u2(bb_merged, 12);
    fn_bb_u2(bb_merged, 1);
    fn_bb_u2(bb_merged, 2);
    std::vector<std::vector<std::byte>> vec_sheet;
    vec_sheet.push_back(bof_sheet());
    if (b_dims_first) {
      vec_sheet.push_back(vec_dims);
    }
    vec_sheet.push_back(rec(0x0203, fn_bb_take(bb_number)));
    vec_sheet.push_back(rec(0x00FD, fn_bb_take(bb_labelsst_a)));
    vec_sheet.push_back(rec(0x0204, fn_bb_take(bb_label)));
    vec_sheet.push_back(rec(0x00FD, fn_bb_take(bb_labelsst_b)));
    vec_sheet.push_back(rec(0x027E, fn_bb_take(bb_rk)));
    vec_sheet.push_back(rec(0x00BD, fn_bb_take(bb_mulrk)));
    vec_sheet.push_back(rec(0x0205, fn_bb_take(bb_bool_true)));
    vec_sheet.push_back(rec(0x0205, fn_bb_take(bb_bool_err)));
    vec_sheet.push_back(rec(0x0006, fn_bb_take(bb_formula)));
    vec_sheet.push_back(rec(0x0201, fn_bb_take(bb_blank)));
    vec_sheet.push_back(rec(0x00E5, fn_bb_take(bb_merged)));
    if (!b_dims_first) {
      vec_sheet.push_back(vec_dims);
    }
    vec_sheet.push_back(eof_rec());
    return join({bof_globals(), boundsheet(ku4_pos), vec_sst, eof_rec(),
                 pad_rec(kStPad), join(std::move(vec_sheet))});
  }};
  const auto fn_check{[&](std::string_view str_label,
                          std::vector<std::byte> vec_dims,
                          bool b_dims_first) -> std::size_t {
    const std::vector<std::byte> vec_ole{
        make_ole(fn_book(vec_dims, b_dims_first), default_spec())};
    auto res_wb_full{open_wb_mode(vec_ole, cppxls::core::OpenMode::eFull)};
    auto res_wb_fast{open_wb_mode(vec_ole, cppxls::core::OpenMode::eFastRead)};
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
    const std::size_t kst_rows{
        cppxls::core::worksheet_row_count(ws_full)};
    const std::size_t kst_cols{
        cppxls::core::worksheet_col_count(ws_full)};
    if (kst_rows != 13 || kst_cols != 7) {
      std::println("dims {}: rows {} cols {} want 13 7", str_label, kst_rows,
                   kst_cols);
      st_bad += 1;
    }
    std::size_t st_cells{0};
    for (const cppxls::core::RowData& row_data : ws_full.vec_rows) {
      st_cells += row_data.vec_cells.size();
    }
    if (st_cells != karr_want.size()) {
      std::println("dims {}: cells {} want {}", str_label, st_cells,
                   karr_want.size());
      st_bad += 1;
    }
    for (const DimsCell& cell_want : karr_want) {
      const cppxls::core::Cell* p_cell{
          sheet_cell(ws_full, cell_want.u4_row, cell_want.u4_col)};
      if (p_cell == nullptr) {
        std::println("dims {}: cell ({},{}) missing", str_label,
                     cell_want.u4_row, cell_want.u4_col);
        st_bad += 1;
        continue;
      }
      const std::string str_got{
          cppxls::core::cell_text(wb_full, *p_cell).str_value};
      if (str_got != cell_want.str_want) {
        std::println("dims {}: cell ({},{}) got [{}] want [{}]", str_label,
                     cell_want.u4_row, cell_want.u4_col, str_got,
                     cell_want.str_want);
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
