import std;
import cppxls.core;
import cppxls.formula;
import cppxls.ole;
import cppxls.xls;
import cppxls.xlsx;
import cppxls.test.corpus;
import cppxls.test.fixture;

#include "args.hpp"
#include "xml_fixtures.hpp"

namespace {

using cppxls::test::ByteBuilder;
using cppxls::test::bof_globals;
using cppxls::test::bof_sheet;
using cppxls::test::boundsheet;
using cppxls::test::default_spec;
using cppxls::test::eof_rec;
using cppxls::test::fn_bb_f8;
using cppxls::test::fn_bb_raw;
using cppxls::test::fn_bb_take;
using cppxls::test::fn_bb_u1;
using cppxls::test::fn_bb_u2;
using cppxls::test::fn_bb_u4;
using cppxls::test::fn_bb_utf16;
using cppxls::test::join;
using cppxls::test::make_ole;
using cppxls::test::rec;
using cppxls::test::utf16le_bytes;

using cppxls::test::pad_rec;
using cppxls::test::make_ole2;
using cppxls::test::make_zip;
using cppxls::test::make_xlsx;
using cppxls::test::XlsxSpec;
using cppxls::test::ZipSpec;

using cppxls::test::ScanLookup;
using cppxls::test::ScanNameCp;
using cppxls::test::ScanRow;
using cppxls::test::fn_scan_utf8;
using cppxls::test::karr_gate_rows;
using cppxls::test::karr_scan_attr_rows;
using cppxls::test::karr_scan_cdata_bad;
using cppxls::test::karr_scan_name_bad;
using cppxls::test::karr_scan_name_cp;
using cppxls::test::karr_scan_name_rows;
using cppxls::test::karr_scan_text_rows;
using cppxls::test::karr_surface_attr_rows;
using cppxls::test::karr_surface_attr_syntax_rows;
using cppxls::test::karr_surface_bad_utf8;
using cppxls::test::karr_surface_comment_rows;
using cppxls::test::karr_surface_decl_rows;
using cppxls::test::karr_surface_lookup_rows;
using cppxls::test::karr_surface_misc_rows;
using cppxls::test::karr_surface_name_len;
using cppxls::test::karr_surface_name_rows;
using cppxls::test::karr_surface_pi_rows;
using cppxls::test::karr_surface_ref_rows;
using cppxls::test::karr_surface_text_rows;
using cppxls::test::kst_surface_name_over;
using cppxls::test::kstr_conf_sheet;
using cppxls::test::kstr_conf_sst;
using cppxls::test::kstr_conf_styles;
using cppxls::test::kstr_gate_eol;

constexpr std::size_t kStPad{4200};

auto globals_then(std::vector<std::byte> vec_tail) -> std::vector<std::byte> {
  const std::uint32_t ku4_pos{static_cast<std::uint32_t>(
      bof_globals().size() + 13 + 4 + (kStPad + 4))};
  return join({bof_globals(), boundsheet(ku4_pos), eof_rec(), pad_rec(kStPad),
               std::move(vec_tail)});
}

auto open_wb(const std::vector<std::byte>& vec_ole)
    -> cppxls::core::Result<cppxls::core::Workbook> {
  auto res{cppxls::xls::open_workbook_buffer(vec_ole)};
  if (!res) {
    std::println("open_workbook_buffer failed: {}", res.error().str_message);
  }
  return res;
}

auto sheet_cell(const cppxls::core::Worksheet& ws, std::uint32_t u4_row,
                std::uint32_t u4_col) -> const cppxls::core::Cell* {
  if (u4_row >= ws.vec_rows.size()) {
    return nullptr;
  }
  for (const cppxls::core::Cell& cell : ws.vec_rows[u4_row].vec_cells) {
    if (cell.u4_col == u4_col) {
      return &cell;
    }
    if (cell.u4_col > u4_col) {
      return nullptr;
    }
  }
  return nullptr;
}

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

auto case_sst_cont_flag() -> int {
  ByteBuilder sst;
  fn_bb_u4(sst, 1);
  fn_bb_u4(sst, 1);
  fn_bb_u2(sst, 8);
  fn_bb_u1(sst, 0);
  fn_bb_raw(sst, "ABCD");
  ByteBuilder cont;
  fn_bb_u1(cont, 0x08);
  fn_bb_raw(cont, "EFGH");
  const std::vector<std::byte> vec_stream{join(
      {bof_globals(), pad_rec(kStPad), boundsheet(4229),
       rec(0x00FC, fn_bb_take(sst)), rec(0x003C, fn_bb_take(cont)),
       eof_rec()})};
  auto res_wb{open_wb(make_ole(vec_stream, default_spec()))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb{std::move(*res_wb)};
  if (wb.vec_sst.size() != 1 || wb.vec_sst[0] != "ABCDEFGH") {
    std::println("sst size {} [0]={}", wb.vec_sst.size(),
                 wb.vec_sst.empty() ? "?" : wb.vec_sst[0]);
    return 1;
  }
  return 0;
}

auto case_dir_surrogate() -> int {
  cppxls::test::OleSpec spec{default_spec()};
  ByteBuilder bb_name;
  fn_bb_u2(bb_name, 0xD801);
  fn_bb_u2(bb_name, 0xDC02);
  fn_bb_u2(bb_name, 0);
  spec.vec_extra_name = fn_bb_take(bb_name);
  const std::vector<std::byte> vec_ole{
      make_ole(bof_globals(), spec)};
  auto res{cppxls::ole::open_buffer(vec_ole)};
  if (!res) {
    std::println("ole open failed: {}", res.error().str_message);
    return 1;
  }
  for (const cppxls::ole::OleEntry& entry : res->vec_entries) {
    if (entry.str_name == "\xF0\x90\x90\x82") {
      return 0;
    }
  }
  std::print("names:");
  for (const cppxls::ole::OleEntry& entry : res->vec_entries) {
    std::print(" [{}]", entry.str_name);
  }
  std::println("");
  return 1;
}

auto case_formula_nan() -> int {
  const double kFpNan{
      std::bit_cast<double>(std::uint64_t{0xFFFF8000DEADBEEFULL})};
  ByteBuilder formula;
  fn_bb_u2(formula, 0);
  fn_bb_u2(formula, 0);
  fn_bb_u2(formula, 0);
  fn_bb_f8(formula, kFpNan);
  fn_bb_u2(formula, 0);
  fn_bb_u4(formula, 0);
  fn_bb_u2(formula, 0);
  const std::vector<std::byte> vec_stream{globals_then(join(
      {bof_sheet(), rec(0x0006, fn_bb_take(formula)), eof_rec()}))};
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
  if (p == nullptr || !p->b_err
      || p->e_errcode != static_cast<cppxls::core::CellErr>(0xBE)) {
    std::println("cell err={} code={}", p == nullptr ? -1 : p->b_err,
                 p == nullptr ? 0 : static_cast<int>(p->e_errcode));
    return 1;
  }
  return 0;
}

auto case_masked_error() -> int {
  cppxls::test::OleSpec spec{default_spec()};
  spec.u4_start = 0x00ABCDEF;
  spec.b_size_from_stream = false;
  spec.u8_size = 5000;
  const std::vector<std::byte> vec_ole{make_ole(bof_globals(), spec)};
  auto res_ole{cppxls::ole::open_buffer(vec_ole)};
  if (!res_ole) {
    std::println("ole open failed: {}", res_ole.error().str_message);
    return 1;
  }
  auto res{cppxls::xls::read_workbook_stream(*res_ole)};
  if (res || res.error().u1_code != cppxls::core::ErrorCode::kParse) {
    std::println("error code {}", res ? 0 : static_cast<int>(res.error().u1_code));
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

auto case_sst_continue_oob() -> int {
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
      {bof_globals(), boundsheet(0), rec(0x00FC, fn_bb_take(sst)),
       rec(0x003C, fn_bb_take(c1)), rec(0x003C, fn_bb_take(c2)), eof_rec(),
       pad_rec(kStPad)})};
  auto res_wb{open_wb(make_ole(vec_stream, default_spec()))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb{std::move(*res_wb)};
  if (wb.vec_sst.size() != 1 || wb.vec_sst[0] != "AB") {
    std::println("sst size {} [0]={}", wb.vec_sst.size(),
                 wb.vec_sst.empty() ? "?" : wb.vec_sst[0]);
    return 1;
  }
  return 0;
}

auto case_sst_richrun_continue() -> int {
  ByteBuilder sst;
  fn_bb_u4(sst, 2);
  fn_bb_u4(sst, 2);
  fn_bb_u2(sst, 3);
  fn_bb_u1(sst, 0x08);
  fn_bb_u2(sst, 2);
  fn_bb_raw(sst, "AAA");
  fn_bb_u2(sst, 0);
  fn_bb_u2(sst, 0);
  ByteBuilder cont;
  fn_bb_u2(cont, 1);
  fn_bb_u2(cont, 1);
  fn_bb_u2(cont, 2);
  fn_bb_u1(cont, 0);
  fn_bb_raw(cont, "BB");
  const std::vector<std::byte> vec_stream{join(
      {bof_globals(), boundsheet(0), rec(0x00FC, fn_bb_take(sst)),
       rec(0x003C, fn_bb_take(cont)), eof_rec(), pad_rec(kStPad)})};
  auto res_wb{open_wb(make_ole(vec_stream, default_spec()))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb{std::move(*res_wb)};
  if (wb.vec_sst.size() != 2 || wb.vec_sst[0] != "AAA" || wb.vec_sst[1] != "BB") {
    std::println("sst size {} [0]={} [1]={}", wb.vec_sst.size(),
                 wb.vec_sst.size() > 0 ? wb.vec_sst[0] : std::string{"?"},
                 wb.vec_sst.size() > 1 ? wb.vec_sst[1] : std::string{"?"});
    return 1;
  }
  return 0;
}

auto case_sst_phonetic_continue() -> int {
  ByteBuilder sst;
  fn_bb_u4(sst, 2);
  fn_bb_u4(sst, 2);
  fn_bb_u2(sst, 3);
  fn_bb_u1(sst, 0x04);
  fn_bb_u4(sst, 8);
  fn_bb_raw(sst, "AAA");
  fn_bb_u1(sst, 0x11);
  fn_bb_u1(sst, 0x22);
  ByteBuilder cont;
  fn_bb_u1(cont, 0x33);
  fn_bb_u1(cont, 0x44);
  fn_bb_u1(cont, 0x55);
  fn_bb_u1(cont, 0x66);
  fn_bb_u1(cont, 0x77);
  fn_bb_u1(cont, 0x88);
  fn_bb_u2(cont, 2);
  fn_bb_u1(cont, 0);
  fn_bb_raw(cont, "CC");
  const std::vector<std::byte> vec_stream{join(
      {bof_globals(), boundsheet(0), rec(0x00FC, fn_bb_take(sst)),
       rec(0x003C, fn_bb_take(cont)), eof_rec(), pad_rec(kStPad)})};
  auto res_wb{open_wb(make_ole(vec_stream, default_spec()))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb{std::move(*res_wb)};
  if (wb.vec_sst.size() != 2 || wb.vec_sst[0] != "AAA" || wb.vec_sst[1] != "CC") {
    std::println("sst size {} [0]={} [1]={}", wb.vec_sst.size(),
                 wb.vec_sst.size() > 0 ? wb.vec_sst[0] : std::string{"?"},
                 wb.vec_sst.size() > 1 ? wb.vec_sst[1] : std::string{"?"});
    return 1;
  }
  return 0;
}

auto case_sst_astral() -> int {
  ByteBuilder sst;
  fn_bb_u4(sst, 2);
  fn_bb_u4(sst, 2);
  fn_bb_u2(sst, 2);
  fn_bb_u1(sst, 0x01);
  fn_bb_u2(sst, 0xD83D);
  fn_bb_u2(sst, 0xDE00);
  fn_bb_u2(sst, 2);
  fn_bb_u1(sst, 0);
  fn_bb_raw(sst, "BB");
  const std::vector<std::byte> vec_stream{join(
      {bof_globals(), boundsheet(0), rec(0x00FC, fn_bb_take(sst)), eof_rec(),
       pad_rec(kStPad)})};
  auto res_wb{open_wb(make_ole(vec_stream, default_spec()))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb{std::move(*res_wb)};
  if (wb.vec_sst.size() != 2 || wb.vec_sst[0] != "\xF0\x9F\x98\x80"
      || wb.vec_sst[1] != "BB") {
    std::println("sst size {} [0]={} [1]={}", wb.vec_sst.size(),
                 wb.vec_sst.size() > 0 ? wb.vec_sst[0] : std::string{"?"},
                 wb.vec_sst.size() > 1 ? wb.vec_sst[1] : std::string{"?"});
    return 1;
  }
  return 0;
}

auto case_biff5_formula_string() -> int {
  ByteBuilder bof5g;
  fn_bb_u2(bof5g, 0x0500);
  fn_bb_u2(bof5g, 0x0005);
  ByteBuilder bof5s;
  fn_bb_u2(bof5s, 0x0500);
  fn_bb_u2(bof5s, 0x0010);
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
  fn_bb_u2(str, 2);
  fn_bb_raw(str, "AB");
  const std::uint32_t ku4_pos{25};
  const std::vector<std::byte> vec_stream{join(
      {rec(0x0809, fn_bb_take(bof5g)), boundsheet(ku4_pos), eof_rec(),
       rec(0x0809, fn_bb_take(bof5s)), rec(0x0006, fn_bb_take(formula)),
       rec(0x0207, fn_bb_take(str)), eof_rec(), pad_rec(kStPad)})};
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
  if (p == nullptr || !p->opt_str || *p->opt_str != "AB") {
    std::println("cell string {}",
                 p != nullptr && p->opt_str ? *p->opt_str
                                            : std::string{"<none>"});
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
  if (res || res.error().u1_code != cppxls::core::ErrorCode::kParse) {
    std::println("error code {}", res ? 0 : static_cast<int>(res.error().u1_code));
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
  if (res || res.error().u1_code != cppxls::core::ErrorCode::kParse) {
    std::println("error code {}", res ? 0 : static_cast<int>(res.error().u1_code));
    return 1;
  }
  return 0;
}

auto case_hostile_fat() -> int {
  std::vector<std::byte> vec_ole(512, std::byte{0});
  const std::array<std::uint8_t, 8> karr_sig{0xD0, 0xCF, 0x11, 0xE0,
                                             0xA1, 0xB1, 0x1A, 0xE1};
  for (std::size_t st_i{0}; st_i < karr_sig.size(); ++st_i) {
    vec_ole[st_i] = static_cast<std::byte>(karr_sig[st_i]);
  }
  vec_ole[30] = static_cast<std::byte>(9);
  vec_ole[32] = static_cast<std::byte>(6);
  vec_ole[68] = static_cast<std::byte>(0xFE);
  vec_ole[69] = static_cast<std::byte>(0xFF);
  vec_ole[70] = static_cast<std::byte>(0xFF);
  vec_ole[71] = static_cast<std::byte>(0xFF);
  const std::uint32_t ku4_fat{0x40000000};
  vec_ole[44] = static_cast<std::byte>(ku4_fat);
  vec_ole[45] = static_cast<std::byte>(ku4_fat >> 8);
  vec_ole[46] = static_cast<std::byte>(ku4_fat >> 16);
  vec_ole[47] = static_cast<std::byte>(ku4_fat >> 24);
  auto res{cppxls::ole::open_buffer(vec_ole)};
  if (res || res.error().u1_code != cppxls::core::ErrorCode::kParse) {
    std::println("error code {}", res ? 0 : static_cast<int>(res.error().u1_code));
    return 1;
  }
  return 0;
}

auto case_sst_flag_only_cont() -> int {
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
  auto res_wb{open_wb(make_ole(vec_stream, default_spec()))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb{std::move(*res_wb)};
  if (wb.vec_sst.size() != 1 || wb.vec_sst[0] != "AB") {
    std::println("sst size {} [0]={}", wb.vec_sst.size(),
                 wb.vec_sst.empty() ? "?" : wb.vec_sst[0]);
    return 1;
  }
  return 0;
}

auto case_sst_lone_hi_surrogate() -> int {
  ByteBuilder sst;
  fn_bb_u4(sst, 2);
  fn_bb_u4(sst, 2);
  fn_bb_u2(sst, 1);
  fn_bb_u1(sst, 0x01);
  fn_bb_u2(sst, 0xD83D);
  fn_bb_u2(sst, 2);
  fn_bb_u1(sst, 0);
  fn_bb_raw(sst, "XY");
  const std::vector<std::byte> vec_stream{join(
      {bof_globals(), pad_rec(kStPad), boundsheet(4229),
       rec(0x00FC, fn_bb_take(sst)), eof_rec()})};
  auto res_wb{open_wb(make_ole(vec_stream, default_spec()))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb{std::move(*res_wb)};
  if (wb.vec_sst.size() != 2 || wb.vec_sst[0] != "\xEF\xBF\xBD"
      || wb.vec_sst[1] != "XY") {
    std::println("sst size {} [0]={} [1]={}", wb.vec_sst.size(),
                 wb.vec_sst.size() > 0 ? wb.vec_sst[0] : std::string{"?"},
                 wb.vec_sst.size() > 1 ? wb.vec_sst[1] : std::string{"?"});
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
  if (res || res.error().u1_code != cppxls::core::ErrorCode::kParse) {
    std::println("parse rc {}", res ? 0 : static_cast<int>(res.error().u1_code));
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
  if (res || res.error().u1_code != cppxls::core::ErrorCode::kParse) {
    std::println("parse rc {}", res ? 0 : static_cast<int>(res.error().u1_code));
    return 1;
  }
  return 0;
}

auto case_sst_count_mismatch() -> int {
  ByteBuilder sst;
  fn_bb_u4(sst, 2);
  fn_bb_u4(sst, 2);
  fn_bb_u2(sst, 1);
  fn_bb_u1(sst, 0);
  fn_bb_raw(sst, "Q");
  const std::vector<std::byte> vec_stream{join(
      {bof_globals(), pad_rec(kStPad), boundsheet(4229),
       rec(0x00FC, fn_bb_take(sst)), eof_rec()})};
  auto res{cppxls::xls::open_workbook_buffer(
      make_ole(vec_stream, default_spec()))};
  if (res || res.error().u1_code != cppxls::core::ErrorCode::kParse) {
    std::println("open rc {}", res ? 0 : static_cast<int>(res.error().u1_code));
    return 1;
  }
  return 0;
}

auto case_biff5_cp1252() -> int {
  ByteBuilder bof5g;
  fn_bb_u2(bof5g, 0x0500);
  fn_bb_u2(bof5g, 0x0005);
  ByteBuilder bof5s;
  fn_bb_u2(bof5s, 0x0500);
  fn_bb_u2(bof5s, 0x0010);
  ByteBuilder cp;
  fn_bb_u2(cp, 1252);
  ByteBuilder label;
  fn_bb_u2(label, 0);
  fn_bb_u2(label, 0);
  fn_bb_u2(label, 0);
  fn_bb_u2(label, 3);
  fn_bb_u1(label, 0x93);
  fn_bb_raw(label, "A");
  fn_bb_u1(label, 0x80);
  ByteBuilder sheet5;
  fn_bb_u4(sheet5, 30);
  fn_bb_u1(sheet5, 0);
  fn_bb_u1(sheet5, 0);
  fn_bb_u1(sheet5, 1);
  fn_bb_raw(sheet5, "S");
  const std::vector<std::byte> vec_stream{
      join({rec(0x0809, fn_bb_take(bof5g)), rec(0x0085, fn_bb_take(sheet5)),
            rec(0x0042, fn_bb_take(cp)), eof_rec(),
            rec(0x0809, fn_bb_take(bof5s)), rec(0x0204, fn_bb_take(label)),
            eof_rec()})};
  auto res_wb{open_wb(make_ole(vec_stream, default_spec()))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb{std::move(*res_wb)};
  if (wb.vec_sheets.size() != 1 || wb.vec_sheets[0].str_name != "S") {
    std::println("sheet name mismatch");
    return 1;
  }
  auto res{cppxls::xls::parse_worksheet(wb, 0)};
  if (!res) {
    std::println("parse failed: {}", res.error().str_message);
    return 1;
  }
  const cppxls::core::Cell* p{sheet_cell(*res, 0, 0)};
  if (p == nullptr || !p->opt_str
      || *p->opt_str != "\xE2\x80\x9C" "A" "\xE2\x82\xAC") {
    std::println("cell string {}",
                 p != nullptr && p->opt_str ? *p->opt_str
                                            : std::string{"<none>"});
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

auto case_biff8_formula_string() -> int {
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
  fn_bb_u2(str, 2);
  fn_bb_u1(str, 1);
  fn_bb_u2(str, 0x41);
  fn_bb_u2(str, 0x42);
  const std::vector<std::byte> vec_stream{globals_then(join(
      {bof_sheet(), rec(0x0006, fn_bb_take(formula)),
       rec(0x0207, fn_bb_take(str)), eof_rec()}))};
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
  if (p == nullptr || !p->opt_str || *p->opt_str != "AB"
      || p->e_id != cppxls::core::Record::kFormula) {
    std::println("formula string cell malformed");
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

auto open_wb_mode(const std::vector<std::byte>& vec_ole,
                  cppxls::core::OpenMode e_mode)
    -> cppxls::core::Result<cppxls::core::Workbook> {
  auto res{cppxls::xls::open_workbook_buffer(vec_ole, e_mode)};
  if (!res) {
    std::println("open_workbook_buffer failed: {}", res.error().str_message);
  }
  return res;
}

auto cells_equal(const cppxls::core::Cell& cell_a,
                 const cppxls::core::Cell& cell_b) -> bool {
  return cell_a.e_id == cell_b.e_id && cell_a.u4_row == cell_b.u4_row
         && cell_a.u4_col == cell_b.u4_col && cell_a.u2_xf == cell_b.u2_xf
         && cell_a.opt_str == cell_b.opt_str
         && cell_a.u4_sst == cell_b.u4_sst
         && cell_a.fp8_value == cell_b.fp8_value
         && cell_a.u4_colspan == cell_b.u4_colspan
         && cell_a.u4_rowspan == cell_b.u4_rowspan
         && cell_a.b_bool == cell_b.b_bool && cell_a.b_err == cell_b.b_err
         && cell_a.e_errcode == cell_b.e_errcode;
}

auto worksheets_equal(const cppxls::core::Worksheet& ws_a,
                      const cppxls::core::Worksheet& ws_b) -> bool {
  if (ws_a.u4_maxcol != ws_b.u4_maxcol
      || ws_a.u2_defcolwidth != ws_b.u2_defcolwidth
      || ws_a.vec_merges.size() != ws_b.vec_merges.size()
      || ws_a.vec_colinfo.size() != ws_b.vec_colinfo.size()
      || ws_a.vec_rows.size() != ws_b.vec_rows.size()) {
    return false;
  }
  for (std::size_t st_i{0}; st_i < ws_a.vec_merges.size(); ++st_i) {
    const cppxls::core::MergeRange& ra{ws_a.vec_merges[st_i]};
    const cppxls::core::MergeRange& rb{ws_b.vec_merges[st_i]};
    if (ra.u4_r1 != rb.u4_r1 || ra.u4_r2 != rb.u4_r2
        || ra.u4_c1 != rb.u4_c1 || ra.u4_c2 != rb.u4_c2) {
      return false;
    }
  }
  for (std::size_t st_i{0}; st_i < ws_a.vec_colinfo.size(); ++st_i) {
    const cppxls::core::ColInfoRec& ca{ws_a.vec_colinfo[st_i]};
    const cppxls::core::ColInfoRec& cb{ws_b.vec_colinfo[st_i]};
    if (ca.u2_first != cb.u2_first || ca.u2_last != cb.u2_last
        || ca.u2_width != cb.u2_width || ca.u2_xf != cb.u2_xf
        || ca.e_flags != cb.e_flags) {
      return false;
    }
  }
  for (std::size_t st_r{0}; st_r < ws_a.vec_rows.size(); ++st_r) {
    const cppxls::core::RowData& row_a{ws_a.vec_rows[st_r]};
    const cppxls::core::RowData& row_b{ws_b.vec_rows[st_r]};
    if (row_a.u4_index != row_b.u4_index
        || row_a.vec_cells.size() != row_b.vec_cells.size()) {
      return false;
    }
    for (std::size_t st_c{0}; st_c < row_a.vec_cells.size(); ++st_c) {
      if (!cells_equal(row_a.vec_cells[st_c], row_b.vec_cells[st_c])) {
        return false;
      }
    }
  }
  return true;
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
  if (res || res.error().u1_code != cppxls::core::ErrorCode::kParse) {
    std::println("open rc {}", res ? 0 : static_cast<int>(res.error().u1_code));
    return 1;
  }
  return 0;
}

auto case_biff8_latin1_compressed() -> int {
  ByteBuilder bs;
  fn_bb_u4(bs, 0);
  fn_bb_u1(bs, 0);
  fn_bb_u1(bs, 0);
  fn_bb_u1(bs, 1);
  fn_bb_u1(bs, 0);
  fn_bb_u1(bs, 0x80);
  ByteBuilder sst;
  fn_bb_u4(sst, 1);
  fn_bb_u4(sst, 1);
  fn_bb_u2(sst, 3);
  fn_bb_u1(sst, 0);
  fn_bb_u1(sst, 0x27);
  fn_bb_u1(sst, 0x92);
  fn_bb_u1(sst, 0x27);
  const std::vector<std::byte> vec_stream{join(
      {bof_globals(), rec(0x0085, fn_bb_take(bs)), rec(0x00FC, fn_bb_take(sst)),
       eof_rec(), pad_rec(kStPad)})};
  auto res_wb{open_wb(make_ole(vec_stream, default_spec()))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb{std::move(*res_wb)};
  if (wb.vec_sheets.size() != 1
      || wb.vec_sheets[0].str_name != "\xC2\x80") {
    std::println("sheet name {}",
                 wb.vec_sheets.empty() ? std::string{"?"}
                                       : wb.vec_sheets[0].str_name);
    return 1;
  }
  if (wb.vec_sst.size() != 1 || wb.vec_sst[0] != "'\xC2\x92'") {
    std::println("sst size {} [0]={}", wb.vec_sst.size(),
                 wb.vec_sst.empty() ? "?" : wb.vec_sst[0]);
    return 1;
  }
  return 0;
}

auto case_biff5_nocodepage_latin1() -> int {
  ByteBuilder bof5g;
  fn_bb_u2(bof5g, 0x0500);
  fn_bb_u2(bof5g, 0x0005);
  ByteBuilder sheet5;
  fn_bb_u4(sheet5, 30);
  fn_bb_u1(sheet5, 0);
  fn_bb_u1(sheet5, 0);
  fn_bb_u1(sheet5, 2);
  fn_bb_u1(sheet5, 0x27);
  fn_bb_u1(sheet5, 0x92);
  const std::vector<std::byte> vec_stream{
      join({rec(0x0809, fn_bb_take(bof5g)), rec(0x0085, fn_bb_take(sheet5)),
            eof_rec(), rec(0x0809, fn_bb_take(bof5g)), eof_rec()})};
  auto res_wb{open_wb(make_ole(vec_stream, default_spec()))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb{std::move(*res_wb)};
  if (wb.u2_codepage != 0 || wb.vec_sheets.size() != 1
      || wb.vec_sheets[0].str_name != "'\xC2\x92") {
    std::println("codepage {} name {}", wb.u2_codepage,
                 wb.vec_sheets.empty() ? std::string{"?"}
                                       : wb.vec_sheets[0].str_name);
    return 1;
  }
  return 0;
}

auto case_formula_string_missing() -> int {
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
  const std::vector<std::byte> vec_stream{globals_then(join(
      {bof_sheet(), rec(0x0006, fn_bb_take(formula)), eof_rec()}))};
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
    std::println("cell missing");
    return 1;
  }
  const cppxls::core::CellText text{cppxls::core::cell_text(wb, *p)};
  if (!p->opt_str || !text.str_value.empty() || !text.b_quoted
      || p->e_id != cppxls::core::Record::kFormula) {
    std::println("cell text {} quoted {}", text.str_value, text.b_quoted);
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

auto case_formula_string_interleave() -> int {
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
  ByteBuilder blank;
  fn_bb_u2(blank, 0);
  fn_bb_u2(blank, 0);
  fn_bb_u2(blank, 9);
  ByteBuilder str;
  fn_bb_u2(str, 1);
  fn_bb_u1(str, 0);
  fn_bb_raw(str, "X");
  const std::vector<std::byte> vec_stream{globals_then(join(
      {bof_sheet(), rec(0x0006, fn_bb_take(formula)),
       rec(0x0201, fn_bb_take(blank)), rec(0x0207, fn_bb_take(str)),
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
  if (p == nullptr || p->e_id != cppxls::core::Record::kBlank || p->opt_str
      || !cppxls::core::cell_text(wb, *p).str_value.empty()) {
    std::println("cell id {} str {}",
                 p == nullptr ? -1 : static_cast<int>(p->e_id),
                 p != nullptr && p->opt_str ? *p->opt_str
                                            : std::string{"<none>"});
    return 1;
  }
  return 0;
}

auto write_ok(const cppxls::xls::WriteWorkbook& wb)
    -> cppxls::core::Result<std::vector<std::byte>> {
  auto res{cppxls::xls::write_workbook_bytes(wb)};
  if (!res) {
    std::println("write failed: {}", res.error().str_message);
  }
  return res;
}

auto merge_is(const cppxls::core::MergeRange& range, std::uint32_t u4_r1,
              std::uint32_t u4_r2, std::uint32_t u4_c1, std::uint32_t u4_c2)
    -> bool {
  return range.u4_r1 == u4_r1 && range.u4_r2 == u4_r2 &&
         range.u4_c1 == u4_c1 && range.u4_c2 == u4_c2;
}

auto case_write_merge_roundtrip() -> int {
  cppxls::xls::WriteWorkbook wb;
  cppxls::xls::WriteSheet sheet1;
  sheet1.str_name = "Data";
  sheet1.vec_cells = {
      cppxls::xls::WriteCell{.u4_row = 0, .u4_col = 0,
                                .opt_str = std::string{"\xE6\xA0\x87\xE9\xA2\x98"}},
      cppxls::xls::WriteCell{.u4_row = 0, .u4_col = 1, .fp8_value = 1.5},
      cppxls::xls::WriteCell{.u4_row = 1, .u4_col = 0,
                                .opt_str = std::string{"B"}},
  };
  sheet1.vec_merges = {cppxls::core::MergeRange{0, 0, 0, 1},
                       cppxls::core::MergeRange{1, 1, 0, 2}};
  cppxls::xls::WriteSheet sheet2;
  sheet2.str_name = "\xE6\xB1\x87\xE6\x80\xBB\xC2\xB7\xE8\xA1\xA8";
  sheet2.vec_merges = {cppxls::core::MergeRange{0, 0, 0, 255},
                       cppxls::core::MergeRange{2, 4, 1, 2}};
  wb.vec_sheets = {std::move(sheet1), std::move(sheet2)};

  auto res_vec_file{write_ok(wb)};
  if (!res_vec_file) {
    return 1;
  }
  const std::vector<std::byte> vec_file{std::move(*res_vec_file)};
  auto res_wb2{open_wb(vec_file)};
  if (!res_wb2) {
    return 1;
  }
  const cppxls::core::Workbook wb2{std::move(*res_wb2)};
  if (wb2.b_biff5 || wb2.vec_sheets.size() != 2 ||
      wb2.vec_sheets[0].str_name != "Data" ||
      wb2.vec_sheets[1].str_name != "\xE6\xB1\x87\xE6\x80\xBB\xC2\xB7\xE8\xA1\xA8") {
    std::println("sheet meta wrong: {} {}",
                 wb2.vec_sheets.size(),
                 wb2.vec_sheets.empty() ? "?" : wb2.vec_sheets[0].str_name);
    return 1;
  }
  auto res0{cppxls::xls::parse_worksheet(wb2, 0)};
  if (!res0) {
    std::println("sheet0 parse failed: {}", res0.error().str_message);
    return 1;
  }
  if (res0->vec_merges.size() != 2 ||
      !merge_is(res0->vec_merges[0], 0, 0, 0, 1) ||
      !merge_is(res0->vec_merges[1], 1, 1, 0, 2)) {
    std::println("sheet0 merges {}", res0->vec_merges.size());
    return 1;
  }
  const cppxls::core::Cell* p_anchor{sheet_cell(*res0, 0, 0)};
  if (p_anchor == nullptr || p_anchor->u4_rowspan != 1 ||
      p_anchor->u4_colspan != 2 ||
      cppxls::core::cell_text(wb2, *p_anchor).str_value !=
          "\xE6\xA0\x87\xE9\xA2\x98") {
    std::println("sheet0 anchor wrong");
    return 1;
  }
  const cppxls::core::Cell* p_num{sheet_cell(*res0, 0, 1)};
  if (p_num == nullptr || p_num->fp8_value != 1.5 ||
      cppxls::core::cell_text(wb2, *p_num).str_value != "1.5") {
    std::println("sheet0 number wrong");
    return 1;
  }
  auto res1{cppxls::xls::parse_worksheet(wb2, 1)};
  if (!res1) {
    std::println("sheet1 parse failed: {}", res1.error().str_message);
    return 1;
  }
  if (res1->b_empty || res1->vec_merges.size() != 2 ||
      !merge_is(res1->vec_merges[0], 0, 0, 0, 255) ||
      !merge_is(res1->vec_merges[1], 2, 4, 1, 2)) {
    std::println("sheet1 merges {} empty {}", res1->vec_merges.size(),
                 res1->b_empty);
    return 1;
  }
  if (cppxls::core::worksheet_row_count(*res1) != 5 ||
      cppxls::core::worksheet_col_count(*res1) != 256) {
    std::println("sheet1 extent {} {}",
                 cppxls::core::worksheet_row_count(*res1),
                 cppxls::core::worksheet_col_count(*res1));
    return 1;
  }
  const auto res_fast{
      cppxls::xls::open_workbook_buffer(vec_file,
                                            cppxls::core::OpenMode::eFastRead)};
  if (!res_fast) {
    std::println("fast open failed: {}", res_fast.error().str_message);
    return 1;
  }
  auto res_fast_ws{cppxls::xls::parse_worksheet(*res_fast, 1)};
  if (!res_fast_ws || res_fast_ws->vec_merges.size() != 2) {
    std::println("fast mode merges differ");
    return 1;
  }
  return 0;
}

auto case_write_merge_split() -> int {
  cppxls::xls::WriteWorkbook wb;
  cppxls::xls::WriteSheet sheet;
  sheet.str_name = "S";
  for (std::uint16_t u2_i{0}; u2_i < 1032; ++u2_i) {
    sheet.vec_merges.push_back(cppxls::core::MergeRange{u2_i, u2_i, 0, 1});
  }
  wb.vec_sheets = {std::move(sheet)};
  auto res_vec_file{write_ok(wb)};
  if (!res_vec_file) {
    return 1;
  }
  auto res_wb2{open_wb(*res_vec_file)};
  if (!res_wb2) {
    return 1;
  }
  const cppxls::core::Workbook wb2{std::move(*res_wb2)};
  auto res{cppxls::xls::parse_worksheet(wb2, 0)};
  if (!res) {
    std::println("parse failed: {}", res.error().str_message);
    return 1;
  }
  if (res->vec_merges.size() != 1032 ||
      !merge_is(res->vec_merges[0], 0, 0, 0, 1) ||
      !merge_is(res->vec_merges[1026], 1026, 1026, 0, 1) ||
      !merge_is(res->vec_merges[1027], 1027, 1027, 0, 1) ||
      !merge_is(res->vec_merges[1031], 1031, 1031, 0, 1)) {
    std::println("merge count {}", res->vec_merges.size());
    return 1;
  }
  return 0;
}

auto case_write_merge_inverted() -> int {
  cppxls::xls::WriteWorkbook wb;
  cppxls::xls::WriteSheet sheet;
  sheet.str_name = "S";
  sheet.vec_merges = {cppxls::core::MergeRange{3, 2, 0, 0}};
  wb.vec_sheets = {sheet};
  const auto res_row{cppxls::xls::write_workbook_bytes(wb)};
  wb.vec_sheets[0].vec_merges = {cppxls::core::MergeRange{0, 0, 5, 4}};
  const auto res_col{cppxls::xls::write_workbook_bytes(wb)};
  if (res_row || res_col) {
    std::println("inverted merge not rejected");
    return 1;
  }
  if (res_row.error().u1_code != cppxls::core::ErrorCode::kInvalid ||
      res_col.error().u1_code != cppxls::core::ErrorCode::kInvalid) {
    std::println("inverted merge wrong error code");
    return 1;
  }
  return 0;
}

auto case_write_validation() -> int {
  const auto fn_rejects{[](const cppxls::xls::WriteWorkbook& wb,
                           std::string_view str_what) -> bool {
    const auto res{cppxls::xls::write_workbook_bytes(wb)};
    if (res) {
      std::println("{} accepted", str_what);
      return false;
    }
    if (res.error().u1_code != cppxls::core::ErrorCode::kInvalid) {
      std::println("{} wrong code", str_what);
      return false;
    }
    return true;
  }};
  cppxls::xls::WriteWorkbook wb_bad_col;
  cppxls::xls::WriteSheet sheet;
  sheet.str_name = "S";
  sheet.vec_cells = {cppxls::xls::WriteCell{.u4_row = 0, .u4_col = 256,
                                               .fp8_value = 1.0}};
  wb_bad_col.vec_sheets = {sheet};

  cppxls::xls::WriteWorkbook wb_bad_merge;
  sheet.vec_cells.clear();
  sheet.vec_merges = {cppxls::core::MergeRange{0, 0, 0, 300}};
  wb_bad_merge.vec_sheets = {sheet};

  cppxls::xls::WriteWorkbook wb_empty_name;
  sheet.vec_merges.clear();
  sheet.str_name.clear();
  wb_empty_name.vec_sheets = {sheet};

  cppxls::xls::WriteWorkbook wb_long_name;
  sheet.str_name = std::string(32, 'x');
  wb_long_name.vec_sheets = {sheet};

  cppxls::xls::WriteWorkbook wb_no_sheets;

  cppxls::xls::WriteWorkbook wb_long_label;
  sheet.str_name = "S";
  sheet.vec_cells = {cppxls::xls::WriteCell{
      .u4_row = 0, .u4_col = 0, .opt_str = std::string(4108, 'A')}};
  wb_long_label.vec_sheets = {sheet};

  cppxls::xls::WriteWorkbook wb_bad_char;
  sheet.vec_cells.clear();
  sheet.str_name = "a/b";
  wb_bad_char.vec_sheets = {sheet};

  cppxls::xls::WriteWorkbook wb_dup_name;
  sheet.str_name = "S";
  cppxls::xls::WriteSheet sheet_dup{sheet};
  wb_dup_name.vec_sheets = {sheet, sheet_dup};

  cppxls::xls::WriteWorkbook wb_too_many;
  for (std::size_t st_i{0}; st_i < 256; ++st_i) {
    cppxls::xls::WriteSheet sheet_n;
    sheet_n.str_name =
        "S" + cppxls::test::corpus_u32_text(static_cast<std::uint32_t>(st_i));
    wb_too_many.vec_sheets.push_back(std::move(sheet_n));
  }

  if (!fn_rejects(wb_bad_col, "cell col") ||
      !fn_rejects(wb_bad_merge, "merge col") ||
      !fn_rejects(wb_empty_name, "empty name") ||
      !fn_rejects(wb_long_name, "long name") ||
      !fn_rejects(wb_no_sheets, "no sheets") ||
      !fn_rejects(wb_long_label, "long label") ||
      !fn_rejects(wb_bad_char, "illegal name char") ||
      !fn_rejects(wb_dup_name, "duplicate name") ||
      !fn_rejects(wb_too_many, "too many sheets")) {
    return 1;
  }
  return 0;
}

auto case_write_container_paths() -> int {
  cppxls::xls::WriteWorkbook wb_small;
  cppxls::xls::WriteSheet sheet_small;
  sheet_small.str_name = "S";
  sheet_small.vec_cells = {cppxls::xls::WriteCell{.u4_row = 0, .u4_col = 0,
                                                     .opt_str = std::string{"x"}}};
  sheet_small.vec_merges = {cppxls::core::MergeRange{0, 1, 0, 1}};
  wb_small.vec_sheets = {sheet_small};
  auto res_vec_small{write_ok(wb_small)};
  if (!res_vec_small) {
    return 1;
  }
  const std::vector<std::byte> vec_small{std::move(*res_vec_small)};
  auto res_wb1{open_wb(vec_small)};
  if (!res_wb1) {
    return 1;
  }
  const cppxls::core::Workbook wb1{std::move(*res_wb1)};
  auto res1{cppxls::xls::parse_worksheet(wb1, 0)};
  if (!res1 || res1->vec_merges.size() != 1) {
    std::println("ministream roundtrip failed");
    return 1;
  }

  cppxls::xls::WriteWorkbook wb_medium;
  cppxls::xls::WriteSheet sheet_medium;
  sheet_medium.str_name = "M";
  sheet_medium.vec_cells = {cppxls::xls::WriteCell{
      .u4_row = 0, .u4_col = 0, .opt_str = std::string(4000, 'B')}};
  sheet_medium.vec_merges = {cppxls::core::MergeRange{0, 0, 0, 2}};
  wb_medium.vec_sheets = {sheet_medium};
  auto res_vec_file{write_ok(wb_medium)};
  if (!res_vec_file) {
    return 1;
  }
  auto res_wb2{open_wb(*res_vec_file)};
  if (!res_wb2) {
    return 1;
  }
  const cppxls::core::Workbook wb2{std::move(*res_wb2)};
  auto res2{cppxls::xls::parse_worksheet(wb2, 0)};
  if (!res2 || res2->vec_merges.size() != 1 ||
      cppxls::core::cell_text(wb2, *sheet_cell(*res2, 0, 0)).str_value !=
          std::string(4000, 'B')) {
    std::println("regular fat roundtrip failed");
    return 1;
  }

  cppxls::xls::WriteWorkbook wb_large;
  cppxls::xls::WriteSheet sheet_large;
  sheet_large.str_name = "L";
  for (std::uint16_t u2_r{0}; u2_r < 2000; ++u2_r) {
    sheet_large.vec_cells.push_back(cppxls::xls::WriteCell{
        .u4_row = u2_r, .u4_col = 0, .opt_str = std::string(3600, 'C')});
  }
  sheet_large.vec_merges = {cppxls::core::MergeRange{0, 0, 0, 1}};
  wb_large.vec_sheets = {sheet_large};
  auto res_vec_large{write_ok(wb_large)};
  if (!res_vec_large) {
    return 1;
  }
  const std::vector<std::byte> vec_large{std::move(*res_vec_large)};
  if (vec_large.size() < 8 * 1024 * 1024) {
    std::println("large file unexpectedly small: {}", vec_large.size());
    return 1;
  }
  auto res_wb3{open_wb(vec_large)};
  if (!res_wb3) {
    return 1;
  }
  const cppxls::core::Workbook wb3{std::move(*res_wb3)};
  auto res3{cppxls::xls::parse_worksheet(wb3, 0)};
  if (!res3 || res3->vec_merges.size() != 1 ||
      res3->vec_rows.size() != 2000) {
    std::println("difat roundtrip failed");
    return 1;
  }
  return 0;
}

auto case_write_cfb_minifat_count() -> int {
  cppxls::xls::WriteWorkbook wb;
  cppxls::xls::WriteSheet sheet;
  sheet.str_name = "S";
  sheet.vec_cells = {cppxls::xls::WriteCell{.u4_row = 0, .u4_col = 0,
                                               .fp8_value = 1.0}};
  wb.vec_sheets = {sheet};
  auto res_vec_file{write_ok(wb)};
  if (!res_vec_file) {
    return 1;
  }
  const std::vector<std::byte> vec_file{std::move(*res_vec_file)};
  const auto fn_u4_at{[&](std::size_t st_off) -> std::uint32_t {
    return static_cast<std::uint32_t>(std::to_integer<unsigned>(vec_file[st_off])) |
           (static_cast<std::uint32_t>(
                std::to_integer<unsigned>(vec_file[st_off + 1]))
            << 8) |
           (static_cast<std::uint32_t>(
                std::to_integer<unsigned>(vec_file[st_off + 2]))
            << 16) |
           (static_cast<std::uint32_t>(
                std::to_integer<unsigned>(vec_file[st_off + 3]))
            << 24);
  }};
  if (fn_u4_at(60) == 0xFFFFFFFE || fn_u4_at(64) != 1) {
    std::println("minifat header wrong: start {:x} count {}",
                 fn_u4_at(60), fn_u4_at(64));
    return 1;
  }
  auto res_wb2{open_wb(vec_file)};
  if (!res_wb2) {
    return 1;
  }
  const cppxls::core::Workbook wb2{std::move(*res_wb2)};
  auto res{cppxls::xls::parse_worksheet(wb2, 0)};
  if (!res || sheet_cell(*res, 0, 0) == nullptr ||
      cppxls::core::cell_text(wb2, *sheet_cell(*res, 0, 0)).str_value !=
          "1") {
    std::println("mini path roundtrip wrong");
    return 1;
  }
  return 0;
}

auto case_write_window_records() -> int {
  cppxls::xls::WriteWorkbook wb;
  cppxls::xls::WriteSheet sheet;
  sheet.str_name = "S";
  sheet.vec_cells = {cppxls::xls::WriteCell{.u4_row = 0, .u4_col = 0,
                                               .fp8_value = 1.0}};
  wb.vec_sheets = {sheet};
  auto res_vec_file{write_ok(wb)};
  if (!res_vec_file) {
    return 1;
  }
  const std::vector<std::byte> vec_file{std::move(*res_vec_file)};
  const auto fn_byte{[&](std::size_t st_off) -> unsigned {
    return std::to_integer<unsigned>(vec_file[st_off]);
  }};
  const auto fn_find{[&](unsigned u1_a, unsigned u1_b, unsigned u1_c,
                         unsigned u1_d) -> std::size_t {
    for (std::size_t st_i{0}; st_i + 4 <= vec_file.size(); ++st_i) {
      if (fn_byte(st_i) == u1_a && fn_byte(st_i + 1) == u1_b &&
          fn_byte(st_i + 2) == u1_c && fn_byte(st_i + 3) == u1_d) {
        return st_i;
      }
    }
    return vec_file.size();
  }};
  const std::size_t kst_w1{fn_find(0x3D, 0x00, 0x12, 0x00)};
  if (kst_w1 + 22 > vec_file.size() || fn_byte(kst_w1 + 14) != 0 ||
      fn_byte(kst_w1 + 15) != 0 || fn_byte(kst_w1 + 18) != 1 ||
      fn_byte(kst_w1 + 19) != 0 || fn_byte(kst_w1 + 20) != 0x58 ||
      fn_byte(kst_w1 + 21) != 0x02) {
    std::println("window1 layout wrong at {}", kst_w1);
    return 1;
  }
  const std::size_t kst_w2{fn_find(0x3E, 0x02, 0x12, 0x00)};
  if (kst_w2 + 22 > vec_file.size() || fn_byte(kst_w2 + 10) != 0x40 ||
      fn_byte(kst_w2 + 11) != 0) {
    std::println("window2 layout wrong at {}", kst_w2);
    return 1;
  }
  return 0;
}

auto case_write_cell_last_wins() -> int {
  cppxls::xls::WriteWorkbook wb;
  cppxls::xls::WriteSheet sheet;
  sheet.str_name = "S";
  sheet.vec_cells = {
      cppxls::xls::WriteCell{.u4_row = 0, .u4_col = 0,
                                .opt_str = std::string{"A"}},
      cppxls::xls::WriteCell{.u4_row = 0, .u4_col = 0, .fp8_value = 7.0},
      cppxls::xls::WriteCell{.u4_row = 1, .u4_col = 1, .fp8_value = 5.0},
      cppxls::xls::WriteCell{.u4_row = 1, .u4_col = 1,
                                .opt_str = std::string{"Z"}},
  };
  wb.vec_sheets = {sheet};
  auto res_vec_file{write_ok(wb)};
  if (!res_vec_file) {
    return 1;
  }
  auto res_wb2{open_wb(*res_vec_file)};
  if (!res_wb2) {
    return 1;
  }
  const cppxls::core::Workbook wb2{std::move(*res_wb2)};
  auto res{cppxls::xls::parse_worksheet(wb2, 0)};
  if (!res) {
    std::println("parse failed: {}", res.error().str_message);
    return 1;
  }
  const cppxls::core::Cell* p_num{sheet_cell(*res, 0, 0)};
  const cppxls::core::Cell* p_txt{sheet_cell(*res, 1, 1)};
  if (p_num == nullptr || p_num->opt_str || p_num->fp8_value != 7.0 ||
      p_txt == nullptr || !p_txt->opt_str || *p_txt->opt_str != "Z") {
    std::println("overwrite semantics wrong");
    return 1;
  }
  return 0;
}

auto case_write_sheet_offsets() -> int {
  cppxls::xls::WriteWorkbook wb;
  for (const char ch_name : std::string_view{"ABC"}) {
    cppxls::xls::WriteSheet sheet;
    sheet.str_name = std::string{ch_name};
    sheet.vec_cells = {cppxls::xls::WriteCell{
        .u4_row = 0, .u4_col = 0, .opt_str = std::string{ch_name}}};
    sheet.vec_merges = {cppxls::core::MergeRange{0, 0, 0, 1}};
    wb.vec_sheets.push_back(std::move(sheet));
  }
  auto res_vec_file{write_ok(wb)};
  if (!res_vec_file) {
    return 1;
  }
  auto res_wb2{open_wb(*res_vec_file)};
  if (!res_wb2) {
    return 1;
  }
  const cppxls::core::Workbook wb2{std::move(*res_wb2)};
  for (std::size_t st_i{0}; st_i < 3; ++st_i) {
    const std::string str_expect{static_cast<char>('A' + st_i)};
    if (wb2.vec_sheets[st_i].str_name != str_expect) {
      std::println("sheet {} name {}", st_i, wb2.vec_sheets[st_i].str_name);
      return 1;
    }
    auto res{cppxls::xls::parse_worksheet(wb2, st_i)};
    if (!res || res->vec_merges.size() != 1 ||
        cppxls::core::cell_text(wb2, *sheet_cell(*res, 0, 0)).str_value !=
            str_expect) {
      std::println("sheet {} content wrong", st_i);
      return 1;
    }
  }
  return 0;
}

auto case_write_utf16_content() -> int {
  cppxls::xls::WriteWorkbook wb;
  cppxls::xls::WriteSheet sheet;
  sheet.str_name = "\xE8\xA1\xA8" "1\xC2\xB7\xF0\x9F\x98\x80";
  sheet.vec_cells = {
      cppxls::xls::WriteCell{
          .u4_row = 0, .u4_col = 0,
          .opt_str = std::string{
              "\xE4\xB8\xAD\xE6\x96\x87 \xE2\x82\xAC \xE2\x80\x9Cq\xE2\x80\x9D "
              "\xF0\x9F\x98\x80"}},
      cppxls::xls::WriteCell{.u4_row = 1, .u4_col = 0,
                                .opt_str = std::string{}},
  };
  sheet.vec_merges = {cppxls::core::MergeRange{0, 1, 0, 1}};
  wb.vec_sheets = {sheet};
  auto res_vec_file{write_ok(wb)};
  if (!res_vec_file) {
    return 1;
  }
  auto res_wb2{open_wb(*res_vec_file)};
  if (!res_wb2) {
    return 1;
  }
  const cppxls::core::Workbook wb2{std::move(*res_wb2)};
  if (wb2.vec_sheets[0].str_name !=
      "\xE8\xA1\xA8" "1\xC2\xB7\xF0\x9F\x98\x80") {
    std::println("unicode name wrong: {}", wb2.vec_sheets[0].str_name);
    return 1;
  }
  auto res{cppxls::xls::parse_worksheet(wb2, 0)};
  if (!res) {
    std::println("parse failed: {}", res.error().str_message);
    return 1;
  }
  const cppxls::core::CellText text0{
      cppxls::core::cell_text(wb2, *sheet_cell(*res, 0, 0))};
  const cppxls::core::CellText text1{
      cppxls::core::cell_text(wb2, *sheet_cell(*res, 1, 0))};
  if (!text0.b_quoted ||
      text0.str_value !=
          "\xE4\xB8\xAD\xE6\x96\x87 \xE2\x82\xAC \xE2\x80\x9Cq\xE2\x80\x9D "
          "\xF0\x9F\x98\x80" ||
      !text1.b_quoted || !text1.str_value.empty()) {
    std::println("unicode labels wrong: [{}] [{}]", text0.str_value,
                 text1.str_value);
    return 1;
  }
  return 0;
}

auto case_cfb_name_validation() -> int {
  ByteBuilder bb_data;
  fn_bb_raw(bb_data, "data");
  const std::vector<std::byte> vec_data{fn_bb_take(bb_data)};
  auto res_long{cppxls::ole::build_cfb(std::string(32, 'X'), vec_data)};
  if (res_long) {
    std::println("32-unit stream name accepted");
    return 1;
  }
  auto res_empty{cppxls::ole::build_cfb("", vec_data)};
  if (res_empty) {
    std::println("empty stream name accepted");
    return 1;
  }
  auto res_ok{cppxls::ole::build_cfb("Workbook", vec_data)};
  if (!res_ok || res_ok->size() != 2560) {
    std::println("valid stream name rejected size {}",
                 res_ok ? res_ok->size() : 0);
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

auto case_write_fast_parity() -> int {
  const auto fn_build{[]() -> cppxls::xls::WriteWorkbook {
    cppxls::xls::WriteWorkbook wb;
    cppxls::xls::WriteSheet sheet1;
    sheet1.str_name = "\xE6\x95\xB0\xE6\x8D\xAE";
    sheet1.vec_cells = {
        cppxls::xls::WriteCell{.u4_row = 0, .u4_col = 0,
                                  .opt_str = std::string{"\xE6\xA0\x87\xE9\xA2\x98"}},
        cppxls::xls::WriteCell{.u4_row = 0, .u4_col = 1, .fp8_value = 1.5},
        cppxls::xls::WriteCell{.u4_row = 0, .u4_col = 1, .fp8_value = 2.5},
        cppxls::xls::WriteCell{.u4_row = 1, .u4_col = 0,
                                  .opt_str = std::string{"B"}},
    };
    sheet1.vec_merges = {cppxls::core::MergeRange{0, 0, 0, 1},
                         cppxls::core::MergeRange{1, 1, 0, 2}};
    cppxls::xls::WriteSheet sheet2;
    sheet2.str_name = "Merges";
    for (std::uint16_t u2_i{0}; u2_i < 1032; ++u2_i) {
      sheet2.vec_merges.push_back(
          cppxls::core::MergeRange{u2_i, u2_i, 0, 1});
    }
    cppxls::xls::WriteSheet sheet3;
    sheet3.str_name = "Sparse";
    sheet3.vec_merges = {cppxls::core::MergeRange{0, 2, 0, 2}};
    wb.vec_sheets = {std::move(sheet1), std::move(sheet2), std::move(sheet3)};
    return wb;
  }};
  const cppxls::xls::WriteWorkbook wb{fn_build()};
  const auto res_full{cppxls::xls::write_workbook_bytes(wb)};
  const auto res_fast{cppxls::xls::write_workbook_bytes(
      wb, cppxls::xls::SaveMode::eFastWrite)};
  if (!res_full || !res_fast) {
    std::println("write failed: {} / {}",
                 res_full ? std::string{"ok"} : res_full.error().str_message,
                 res_fast ? std::string{"ok"} : res_fast.error().str_message);
    return 1;
  }
  if (*res_full != *res_fast) {
    std::println("fast bytes differ: {} vs {}", res_full->size(),
                 res_fast->size());
    return 1;
  }
  auto res_wb2{open_wb(*res_fast)};
  if (!res_wb2) {
    return 1;
  }
  const cppxls::core::Workbook wb2{std::move(*res_wb2)};
  auto res1{cppxls::xls::parse_worksheet(wb2, 0)};
  if (!res1 || res1->vec_merges.size() != 2) {
    std::println("sheet0 wrong");
    return 1;
  }
  const cppxls::core::Cell* p{sheet_cell(*res1, 0, 1)};
  if (p == nullptr || p->fp8_value != 2.5) {
    std::println("dup col not last-wins");
    return 1;
  }
  auto res2{cppxls::xls::parse_worksheet(wb2, 1)};
  if (!res2 || res2->vec_merges.size() != 1032) {
    std::println("sheet1 merges {}", res2 ? res2->vec_merges.size() : 0);
    return 1;
  }
  return 0;
}

auto case_write_fast_unsorted() -> int {
  cppxls::xls::WriteWorkbook wb;
  cppxls::xls::WriteSheet sheet;
  sheet.str_name = "S";
  sheet.vec_cells = {
      cppxls::xls::WriteCell{.u4_row = 1, .u4_col = 0, .fp8_value = 1.0},
      cppxls::xls::WriteCell{.u4_row = 0, .u4_col = 0, .fp8_value = 2.0},
  };
  wb.vec_sheets = {sheet};
  const auto res_fast{cppxls::xls::write_workbook_bytes(
      wb, cppxls::xls::SaveMode::eFastWrite)};
  if (res_fast ||
      res_fast.error().u1_code != cppxls::core::ErrorCode::kInvalid) {
    std::println("unsorted accepted by fast mode");
    return 1;
  }
  const auto res_full{cppxls::xls::write_workbook_bytes(wb)};
  if (!res_full) {
    std::println("full mode rejected unsorted: {}",
                 res_full.error().str_message);
    return 1;
  }
  std::ranges::sort(sheet.vec_cells, {}, [](const cppxls::xls::WriteCell& c) {
    return std::pair{c.u4_row, c.u4_col};
  });
  wb.vec_sheets = {sheet};
  const auto res_fast_sorted{cppxls::xls::write_workbook_bytes(
      wb, cppxls::xls::SaveMode::eFastWrite)};
  if (!res_fast_sorted || *res_fast_sorted != *res_full) {
    std::println("sorted fast bytes differ from full");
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

auto font_case_workbook() -> cppxls::xls::WriteWorkbook {
  cppxls::xls::WriteWorkbook wb;
  cppxls::xls::WriteFont font0;
  font0.str_name = "Arial";
  font0.u2_height = 220;
  font0.u2_color = 0x7FFF;
  cppxls::xls::WriteFont font1;
  font1.str_name = "\xE5\xAE\x8B\xE4\xBD\x93";
  font1.u2_height = 240;
  font1.e_attr = cppxls::core::FontAttr::kItalic;
  font1.u2_color = 10;
  font1.u2_bold = 0x02BC;
  font1.u1_charset = 134;
  font1.u1_family = 3;
  cppxls::xls::WriteFont font2;
  font2.str_name = "Calibri";
  font2.e_attr = static_cast<cppxls::core::FontAttr>(0x0008);
  font2.e_underline = cppxls::core::FontUnderline::kSingle;
  wb.vec_fonts = {std::move(font0), std::move(font1), std::move(font2)};
  cppxls::xls::WriteSheet sheet;
  sheet.str_name = "S";
  sheet.vec_cells = {
      cppxls::xls::WriteCell{.u4_row = 0, .u4_col = 0, .u2_font = 0,
                                .opt_str = std::string{"a"}},
      cppxls::xls::WriteCell{.u4_row = 0, .u4_col = 1, .u2_font = 1,
                                .fp8_value = 1.5},
      cppxls::xls::WriteCell{.u4_row = 1, .u4_col = 0, .u2_font = 2,
                                .opt_str = std::string{"b"}},
      cppxls::xls::WriteCell{.u4_row = 1, .u4_col = 1, .fp8_value = 2.5},
  };
  wb.vec_sheets = {std::move(sheet)};
  return wb;
}

auto case_write_font_roundtrip() -> int {
  auto res_vec_file{write_ok(font_case_workbook())};
  if (!res_vec_file) {
    return 1;
  }
  const std::vector<std::byte> vec_file{std::move(*res_vec_file)};
  auto res_wb2{open_wb(vec_file)};
  if (!res_wb2) {
    return 1;
  }
  const cppxls::core::Workbook wb2{std::move(*res_wb2)};
  if (wb2.vec_fonts.size() != 3) {
    std::println("font count {}", wb2.vec_fonts.size());
    return 1;
  }
  const cppxls::core::FontInfo& f0{wb2.vec_fonts[0]};
  const cppxls::core::FontInfo& f1{wb2.vec_fonts[1]};
  const cppxls::core::FontInfo& f2{wb2.vec_fonts[2]};
  if (f0.str_name != "Arial" || f0.u2_height != 220 || f0.u2_color != 0x7FFF ||
      f0.u2_bold != 0x0190 || f0.e_attr != cppxls::core::FontAttr::kNone ||
      f0.e_underline != cppxls::core::FontUnderline::kNone ||
      f0.u1_family != 0 || f0.u1_charset != 0) {
    std::println("font0 wrong: {} {} {} {}", f0.str_name, f0.u2_height,
                 f0.u2_color, f0.u2_bold);
    return 1;
  }
  if (f1.str_name != "\xE5\xAE\x8B\xE4\xBD\x93" || f1.u2_height != 240 ||
      f1.e_attr != cppxls::core::FontAttr::kItalic || f1.u2_color != 10 ||
      f1.u2_bold != 0x02BC || f1.u1_charset != 134 || f1.u1_family != 3) {
    std::println("font1 wrong: {} {} {} {} {} {} {}", f1.str_name,
                 f1.u2_height, static_cast<std::uint16_t>(f1.e_attr),
                 f1.u2_color, f1.u2_bold,
                 f1.u1_charset, f1.u1_family);
    return 1;
  }
  if (f2.str_name != "Calibri" ||
      f2.e_attr != static_cast<cppxls::core::FontAttr>(0x0008) ||
      f2.e_underline != cppxls::core::FontUnderline::kSingle ||
      f2.u2_bold != 0x0190) {
    std::println("font2 wrong: {} {} {} {}", f2.str_name,
                 static_cast<std::uint16_t>(f2.e_attr),
                 static_cast<std::uint8_t>(f2.e_underline), f2.u2_bold);
    return 1;
  }
  if (wb2.vec_xfs.size() != 16 || wb2.vec_xfs[0].u2_font != 0 ||
      wb2.vec_xfs[1].u2_font != 1 || wb2.vec_xfs[2].u2_font != 2 ||
      wb2.vec_xfs[15].u2_font != 2) {
    std::println("xf fonts wrong: count {}", wb2.vec_xfs.size());
    return 1;
  }
  auto res{cppxls::xls::parse_worksheet(wb2, 0)};
  if (!res) {
    std::println("parse failed: {}", res.error().str_message);
    return 1;
  }
  const cppxls::core::Cell* p0{sheet_cell(*res, 0, 0)};
  const cppxls::core::Cell* p1{sheet_cell(*res, 0, 1)};
  const cppxls::core::Cell* p2{sheet_cell(*res, 1, 0)};
  const cppxls::core::Cell* p3{sheet_cell(*res, 1, 1)};
  if (p0 == nullptr || p0->u2_xf != 0 || p1 == nullptr || p1->u2_xf != 1 ||
      p2 == nullptr || p2->u2_xf != 2 || p3 == nullptr || p3->u2_xf != 0) {
    std::println("cell xf wrong: {} {} {} {}", p0 ? p0->u2_xf : 999,
                 p1 ? p1->u2_xf : 999, p2 ? p2->u2_xf : 999,
                 p3 ? p3->u2_xf : 999);
    return 1;
  }
  const cppxls::core::FontInfo* pf0{cppxls::core::cell_font(wb2, *p0)};
  const cppxls::core::FontInfo* pf1{cppxls::core::cell_font(wb2, *p1)};
  const cppxls::core::FontInfo* pf2{cppxls::core::cell_font(wb2, *p2)};
  if (pf0 == nullptr || pf0->str_name != "Arial" || pf1 == nullptr ||
      pf1->str_name != "\xE5\xAE\x8B\xE4\xBD\x93" || pf1->u2_bold != 0x02BC ||
      pf2 == nullptr || pf2->str_name != "Calibri" ||
      pf2->e_underline != cppxls::core::FontUnderline::kSingle) {
    std::println("cell_font wrong: {} {} {}",
                 pf0 ? pf0->str_name : "?", pf1 ? pf1->str_name : "?",
                 pf2 ? pf2->str_name : "?");
    return 1;
  }
  const auto res_fast{
      cppxls::xls::open_workbook_buffer(vec_file,
                                            cppxls::core::OpenMode::eFastRead)};
  if (!res_fast) {
    std::println("fast open failed: {}", res_fast.error().str_message);
    return 1;
  }
  auto res_fast_ws{cppxls::xls::parse_worksheet(*res_fast, 0)};
  if (!res_fast_ws) {
    std::println("parse failed: {}", res_fast_ws.error().str_message);
    return 1;
  }
  const cppxls::core::Cell* pf_cell{sheet_cell(*res_fast_ws, 0, 1)};
  if (pf_cell == nullptr ||
      cppxls::core::cell_font(*res_fast, *pf_cell) != nullptr) {
    std::println("fast mode font not skipped");
    return 1;
  }
  return 0;
}

auto case_write_font_default() -> int {
  cppxls::xls::WriteWorkbook wb;
  cppxls::xls::WriteSheet sheet;
  sheet.str_name = "S";
  sheet.vec_cells = {cppxls::xls::WriteCell{.u4_row = 0, .u4_col = 0,
                                               .opt_str = std::string{"x"}}};
  wb.vec_sheets = {std::move(sheet)};
  auto res_vec_file{write_ok(wb)};
  if (!res_vec_file) {
    return 1;
  }
  const std::vector<std::byte> vec_file{std::move(*res_vec_file)};
  auto res_wb2{open_wb(vec_file)};
  if (!res_wb2) {
    return 1;
  }
  const cppxls::core::Workbook wb2{std::move(*res_wb2)};
  if (wb2.vec_fonts.size() != 1 || wb2.vec_fonts[0].str_name != "Arial" ||
      wb2.vec_fonts[0].u2_height != 200 || wb2.vec_fonts[0].u2_bold != 0x0190 ||
      wb2.vec_fonts[0].u1_charset != 1) {
    std::println("default font wrong: {}",
                 wb2.vec_fonts.empty() ? "?" : wb2.vec_fonts[0].str_name);
    return 1;
  }
  auto res{cppxls::xls::parse_worksheet(wb2, 0)};
  if (!res) {
    std::println("parse failed: {}", res.error().str_message);
    return 1;
  }
  const cppxls::core::Cell* p{sheet_cell(*res, 0, 0)};
  if (p == nullptr || p->u2_xf != 0x000F) {
    std::println("default cell xf wrong: {}",
                 p ? p->u2_xf : 999);
    return 1;
  }
  const cppxls::core::FontInfo* pf{cppxls::core::cell_font(wb2, *p)};
  if (pf == nullptr || pf->str_name != "Arial") {
    std::println("default cell_font wrong");
    return 1;
  }
  return 0;
}

auto case_write_font_validation() -> int {
  cppxls::xls::WriteWorkbook wb_bad_idx{font_case_workbook()};
  wb_bad_idx.vec_sheets[0].vec_cells.push_back(
      cppxls::xls::WriteCell{.u4_row = 2, .u4_col = 0, .u2_font = 3,
                                .fp8_value = 1.0});
  const auto res_idx{cppxls::xls::write_workbook_bytes(wb_bad_idx)};
  if (res_idx ||
      res_idx.error().u1_code != cppxls::core::ErrorCode::kInvalid) {
    std::println("font index out of range not rejected");
    return 1;
  }

  cppxls::xls::WriteWorkbook wb_bad_name{font_case_workbook()};
  cppxls::xls::WriteFont font_long;
  font_long.str_name = std::string(256, 'A');
  wb_bad_name.vec_fonts.push_back(std::move(font_long));
  const auto res_name{cppxls::xls::write_workbook_bytes(wb_bad_name)};
  if (res_name ||
      res_name.error().u1_code != cppxls::core::ErrorCode::kInvalid) {
    std::println("long font name not rejected");
    return 1;
  }

  cppxls::xls::WriteWorkbook wb_too_many{font_case_workbook()};
  for (std::size_t st_i{0}; st_i < 4094; ++st_i) {
    cppxls::xls::WriteFont font;
    font.str_name =
        "F" + cppxls::test::corpus_u32_text(static_cast<std::uint32_t>(st_i));
    wb_too_many.vec_fonts.push_back(std::move(font));
  }
  const auto res_count{cppxls::xls::write_workbook_bytes(wb_too_many)};
  if (res_count ||
      res_count.error().u1_code != cppxls::core::ErrorCode::kInvalid) {
    std::println("too many fonts not rejected");
    return 1;
  }
  return 0;
}

auto case_write_font_fast_clamp() -> int {
  cppxls::xls::WriteWorkbook wb{font_case_workbook()};
  wb.vec_sheets[0].vec_cells.push_back(
      cppxls::xls::WriteCell{.u4_row = 2, .u4_col = 0, .u2_font = 5,
                                .fp8_value = 1.0});
  const auto res{
      cppxls::xls::write_workbook_bytes(
          wb, cppxls::xls::SaveMode::eFastWrite)};
  if (!res) {
    std::println("fast mode rejected font index: {}",
                 res.error().str_message);
    return 1;
  }
  auto res_wb2{open_wb(*res)};
  if (!res_wb2) {
    return 1;
  }
  const cppxls::core::Workbook wb2{std::move(*res_wb2)};
  if (wb2.vec_fonts.size() != 3 || wb2.vec_xfs.size() != 16) {
    std::println("fast clamp fonts {} xfs {}", wb2.vec_fonts.size(),
                 wb2.vec_xfs.size());
    return 1;
  }
  auto res_ws{cppxls::xls::parse_worksheet(wb2, 0)};
  if (!res_ws) {
    std::println("parse failed: {}", res_ws.error().str_message);
    return 1;
  }
  const cppxls::core::Cell* p{sheet_cell(*res_ws, 2, 0)};
  if (p == nullptr || p->u2_xf != 2) {
    std::println("fast clamp xf wrong: {}", p ? p->u2_xf : 999);
    return 1;
  }
  const cppxls::core::FontInfo* pf{cppxls::core::cell_font(wb2, *p)};
  if (pf == nullptr || pf->str_name != "Calibri") {
    std::println("fast clamp font wrong: {}", pf ? pf->str_name : "?");
    return 1;
  }
  return 0;
}

auto case_write_font_many() -> int {
  cppxls::xls::WriteWorkbook wb;
  for (std::size_t st_i{0}; st_i < 20; ++st_i) {
    cppxls::xls::WriteFont font;
    font.str_name =
        "F" + cppxls::test::corpus_u32_text(static_cast<std::uint32_t>(st_i));
    wb.vec_fonts.push_back(std::move(font));
  }
  cppxls::xls::WriteSheet sheet;
  sheet.str_name = "S";
  sheet.vec_cells = {
      cppxls::xls::WriteCell{.u4_row = 0, .u4_col = 0, .u2_font = 17,
                                .opt_str = std::string{"x"}},
      cppxls::xls::WriteCell{.u4_row = 0, .u4_col = 1, .u2_font = 19,
                                .fp8_value = 1.0},
  };
  wb.vec_sheets = {std::move(sheet)};
  auto res_vec_file{write_ok(wb)};
  if (!res_vec_file) {
    return 1;
  }
  const std::vector<std::byte> vec_file{std::move(*res_vec_file)};
  auto res_wb2{open_wb(vec_file)};
  if (!res_wb2) {
    return 1;
  }
  const cppxls::core::Workbook wb2{std::move(*res_wb2)};
  if (wb2.vec_fonts.size() != 20 || wb2.vec_xfs.size() != 20) {
    std::println("many fonts {} xfs {}", wb2.vec_fonts.size(),
                 wb2.vec_xfs.size());
    return 1;
  }
  if (wb2.vec_xfs[15].u2_font != 15 || wb2.vec_xfs[17].u2_font != 17 ||
      wb2.vec_xfs[19].u2_font != 19) {
    std::println("xf font mapping wrong");
    return 1;
  }
  auto res{cppxls::xls::parse_worksheet(wb2, 0)};
  if (!res) {
    std::println("parse failed: {}", res.error().str_message);
    return 1;
  }
  const cppxls::core::Cell* p17{sheet_cell(*res, 0, 0)};
  const cppxls::core::Cell* p19{sheet_cell(*res, 0, 1)};
  if (p17 == nullptr || p17->u2_xf != 17 || p19 == nullptr ||
      p19->u2_xf != 19) {
    std::println("many font cell xf wrong: {} {}",
                 p17 ? p17->u2_xf : 999, p19 ? p19->u2_xf : 999);
    return 1;
  }
  const cppxls::core::FontInfo* pf17{cppxls::core::cell_font(wb2, *p17)};
  if (pf17 == nullptr || pf17->str_name != "F17") {
    std::println("many font cell_font wrong: {}",
                 pf17 ? pf17->str_name : "?");
    return 1;
  }
  return 0;
}

auto case_write_fast_no_validate() -> int {
  cppxls::xls::WriteWorkbook wb;
  cppxls::xls::WriteSheet sheet;
  sheet.str_name = "S";
  sheet.vec_merges = {cppxls::core::MergeRange{3, 2, 0, 0}};
  wb.vec_sheets = {sheet};
  const auto res_full{cppxls::xls::write_workbook_bytes(wb)};
  if (res_full ||
      res_full.error().u1_code != cppxls::core::ErrorCode::kInvalid) {
    std::println("full mode accepted inverted merge");
    return 1;
  }
  const auto res_fast{cppxls::xls::write_workbook_bytes(
      wb, cppxls::xls::SaveMode::eFastWrite)};
  if (!res_fast) {
    std::println("fast mode rejected: {}", res_fast.error().str_message);
    return 1;
  }
  auto res_wb2{open_wb(*res_fast)};
  if (!res_wb2) {
    return 1;
  }
  const cppxls::core::Workbook wb2{std::move(*res_wb2)};
  auto res{cppxls::xls::parse_worksheet(wb2, 0)};
  if (!res) {
    std::println("parse failed: {}", res.error().str_message);
    return 1;
  }
  if (!res->vec_merges.empty()) {
    std::println("inverted merge not skipped by reader");
    return 1;
  }
  return 0;
}

auto formula_rec(std::uint32_t u4_row, std::uint32_t u4_col, double fp8_cached,
                 std::vector<std::byte> vec_rgce) -> std::vector<std::byte> {
  ByteBuilder body;
  fn_bb_u2(body, u4_row);
  fn_bb_u2(body, u4_col);
  fn_bb_u2(body, 0);
  fn_bb_f8(body, fp8_cached);
  fn_bb_u2(body, 0x0003);
  fn_bb_u4(body, 0);
  fn_bb_u2(body, static_cast<std::uint16_t>(vec_rgce.size()));
  std::vector<std::byte> vec_body{fn_bb_take(body)};
  vec_body.insert(vec_body.end(), vec_rgce.begin(), vec_rgce.end());
  return rec(0x0006, std::move(vec_body));
}

auto case_formula_rpn_roundtrip() -> int {
  const std::array<std::pair<std::string_view, std::string_view>, 14> karr{
      {{"=1+2*3", "1+2*3"},
       {"=(1+2)*3", "(1+2)*3"},
       {"A1+$B$2", "A1+$B$2"},
       {"SUM(A1:B2,3)-LEN(\"ab\")", "SUM(A1:B2,3)-LEN(\"ab\")"},
       {"IF(A1>=B2,\"y\",\"n\")", "IF(A1>=B2,\"y\",\"n\")"},
       {"5%+1", "5%+1"},
       {"-A1^2", "-A1^2"},
       {"TRUE", "TRUE"},
       {"NOT(FALSE)", "NOT(FALSE)"},
       {"#DIV/0!+1", "#DIV/0!+1"},
       {"A1&B1&\"x\"", "A1&B1&\"x\""},
       {"MAX(A1:A3,B1:B2,7)", "MAX(A1:A3,B1:B2,7)"},
       {"ROUND(2.5,0)>=3", "ROUND(2.5,0)>=3"},
       {"(A1,B2)", "(A1,B2)"}}};
  for (const auto& [kstr_in, kstr_want] : karr) {
    const auto res_enc{cppxls::formula::encode_rpn(kstr_in)};
    if (!res_enc) {
      std::println("encode failed: {} ({})", kstr_in,
                   res_enc.error().str_message);
      return 1;
    }
    const auto o_dec{cppxls::formula::decode_rpn(*res_enc, 4, 4, false)};
    if (!o_dec) {
      std::println("decode failed: {}", kstr_in);
      return 1;
    }
    if (o_dec->str_formula != kstr_want) {
      std::println("roundtrip {}: got {}", kstr_in, o_dec->str_formula);
      return 1;
    }
    const auto res_enc2{cppxls::formula::encode_rpn(o_dec->str_formula)};
    if (!res_enc2 || *res_enc2 != *res_enc) {
      std::println("re-encode differs: {}", kstr_in);
      return 1;
    }
  }
  return 0;
}

auto case_formula_encode_invalid() -> int {
  for (const std::string_view kstr_bad :
       {"SUM(", "1+", "FOO(1)", "A1:B", "IW1", "B2:A1", "", "=", "\"abc",
        "SUM(1,2))", "3..5", "A1 5"}) {
    const auto res{cppxls::formula::encode_rpn(kstr_bad)};
    if (res || res.error().u1_code != cppxls::core::ErrorCode::kInvalid) {
      std::println("accepted invalid: {}", kstr_bad);
      return 1;
    }
  }
  if (cppxls::formula::encode_rpn("SUM(A1:A200000)")) {
    std::println("accepted row overflow range");
    return 1;
  }
  if (!cppxls::formula::encode_rpn("IV65536")) {
    std::println("rejected IV65536");
    return 1;
  }
  const auto res_row{cppxls::formula::encode_rpn("A65537")};
  if (res_row) {
    std::println("accepted row overflow");
    return 1;
  }
  return 0;
}

auto case_formula_depth_limit() -> int {
  const auto res_deep{cppxls::formula::encode_rpn(std::string(200, '(') +
                                                  "1" + std::string(200, ')'))};
  if (res_deep || res_deep.error().u1_code != cppxls::core::ErrorCode::kInvalid) {
    std::println("accepted deep parens");
    return 1;
  }
  const auto res_unary{cppxls::formula::encode_rpn(std::string(300, '-') + "1")};
  if (res_unary || res_unary.error().u1_code != cppxls::core::ErrorCode::kInvalid) {
    std::println("accepted deep unary");
    return 1;
  }
  const auto res_ok{cppxls::formula::encode_rpn(std::string(50, '(') + "1" +
                                                std::string(50, ')'))};
  if (!res_ok) {
    std::println("rejected moderate parens: {}", res_ok.error().str_message);
    return 1;
  }
  return 0;
}

auto case_formula_mem_token() -> int {
  std::vector<std::byte> vec_mem_area{std::byte{0x26}};
  vec_mem_area.insert(vec_mem_area.end(), 6, std::byte{0});
  vec_mem_area.insert(vec_mem_area.end(),
                      {std::byte{0x1E}, std::byte{1}, std::byte{0},
                       std::byte{0x1E}, std::byte{2}, std::byte{0},
                       std::byte{0x03}});
  const auto o_area{cppxls::formula::decode_rpn(vec_mem_area, 0, 0, false)};
  if (!o_area || o_area->str_formula != "1+2") {
    std::println("mem_area decode {}",
                 o_area ? o_area->str_formula : std::string{"failed"});
    return 1;
  }
  std::vector<std::byte> vec_mem_func{std::byte{0x29}};
  vec_mem_func.insert(vec_mem_func.end(), 2, std::byte{0});
  vec_mem_func.insert(vec_mem_func.end(),
                      {std::byte{0x1E}, std::byte{1}, std::byte{0},
                       std::byte{0x1E}, std::byte{2}, std::byte{0},
                       std::byte{0x03}});
  const auto o_func{cppxls::formula::decode_rpn(vec_mem_func, 0, 0, false)};
  if (!o_func || o_func->str_formula != "1+2") {
    std::println("mem_func decode {}",
                 o_func ? o_func->str_formula : std::string{"failed"});
    return 1;
  }
  return 0;
}

auto case_formula_read_basic() -> int {
  ByteBuilder rgce0;
  fn_bb_u1(rgce0, 0x1E);
  fn_bb_u2(rgce0, 1);
  fn_bb_u1(rgce0, 0x1E);
  fn_bb_u2(rgce0, 2);
  fn_bb_u1(rgce0, 0x1E);
  fn_bb_u2(rgce0, 3);
  fn_bb_u1(rgce0, 0x05);
  fn_bb_u1(rgce0, 0x03);
  ByteBuilder rgce2;
  fn_bb_u1(rgce2, 0x17);
  fn_bb_u1(rgce2, 1);
  fn_bb_u1(rgce2, 0x01);
  fn_bb_u2(rgce2, 'a');
  fn_bb_u1(rgce2, 0x17);
  fn_bb_u1(rgce2, 1);
  fn_bb_u1(rgce2, 0x01);
  fn_bb_u2(rgce2, 'b');
  fn_bb_u1(rgce2, 0x08);
  ByteBuilder bare;
  fn_bb_u2(bare, 1);
  fn_bb_u2(bare, 0);
  fn_bb_u2(bare, 0);
  fn_bb_f8(bare, 0.0);
  fn_bb_u2(bare, 0);
  fn_bb_u4(bare, 0);
  const std::vector<std::byte> vec_stream{globals_then(join(
      {bof_sheet(), formula_rec(0, 0, 7.0, fn_bb_take(rgce0)),
       rec(0x0006, fn_bb_take(bare)), formula_rec(2, 0, 0.0, fn_bb_take(rgce2)),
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
  const cppxls::core::Cell* p0{sheet_cell(*res, 0, 0)};
  if (p0 == nullptr || !p0->opt_formula || *p0->opt_formula != "1+2*3" ||
      p0->fp8_value != 7.0) {
    std::println("cell0 formula {} value {}",
                 p0 && p0->opt_formula ? *p0->opt_formula : "?",
                 p0 ? p0->fp8_value : -1.0);
    return 1;
  }
  const cppxls::core::Cell* p1{sheet_cell(*res, 1, 0)};
  if (p1 == nullptr || p1->opt_formula) {
    std::println("cell1 formula unexpected");
    return 1;
  }
  const cppxls::core::Cell* p2{sheet_cell(*res, 2, 0)};
  if (p2 == nullptr || !p2->opt_formula ||
      *p2->opt_formula != "\"a\"&\"b\"") {
    std::println("cell2 formula {}",
                 p2 && p2->opt_formula ? *p2->opt_formula : "?");
    return 1;
  }
  return 0;
}

auto case_formula_read_shared() -> int {
  ByteBuilder rgce_master;
  fn_bb_u1(rgce_master, 0x24);
  fn_bb_u2(rgce_master, 0);
  fn_bb_u2(rgce_master, 0xC000);
  fn_bb_u1(rgce_master, 0x1E);
  fn_bb_u2(rgce_master, 1);
  fn_bb_u1(rgce_master, 0x03);
  const std::vector<std::byte> vec_rgce_master{fn_bb_take(rgce_master)};
  ByteBuilder shf;
  fn_bb_u2(shf, 0);
  fn_bb_u2(shf, 1);
  fn_bb_u1(shf, 0);
  fn_bb_u1(shf, 0);
  fn_bb_u1(shf, 0);
  fn_bb_u1(shf, 2);
  fn_bb_u2(shf, static_cast<std::uint16_t>(vec_rgce_master.size()));
  std::vector<std::byte> vec_shf_body{fn_bb_take(shf)};
  vec_shf_body.insert(vec_shf_body.end(), vec_rgce_master.begin(),
                      vec_rgce_master.end());
  ByteBuilder rgce_follower;
  fn_bb_u1(rgce_follower, 0x01);
  fn_bb_u2(rgce_follower, 0);
  fn_bb_u2(rgce_follower, 0);
  const std::vector<std::byte> vec_stream{
      globals_then(join({bof_sheet(),
                         formula_rec(0, 0, 2.0, vec_rgce_master),
                         rec(0x04BC, std::move(vec_shf_body)),
                         formula_rec(1, 0, 3.0, fn_bb_take(rgce_follower)),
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
  const cppxls::core::Cell* p0{sheet_cell(*res, 0, 0)};
  const cppxls::core::Cell* p1{sheet_cell(*res, 1, 0)};
  if (p0 == nullptr || !p0->opt_formula || *p0->opt_formula != "A1+1") {
    std::println("master formula {}",
                 p0 && p0->opt_formula ? *p0->opt_formula : "?");
    return 1;
  }
  if (p1 == nullptr || !p1->opt_formula || *p1->opt_formula != "A2+1") {
    std::println("follower formula {}",
                 p1 && p1->opt_formula ? *p1->opt_formula : "?");
    return 1;
  }
  if (p1->fp8_value != 3.0) {
    std::println("follower cached {}", p1->fp8_value);
    return 1;
  }
  return 0;
}

auto case_shrfmla_member_shift() -> int {
  ByteBuilder rgce_tmpl;
  fn_bb_u1(rgce_tmpl, 0x24);
  fn_bb_u2(rgce_tmpl, 0);
  fn_bb_u2(rgce_tmpl, 0xC001);
  fn_bb_u1(rgce_tmpl, 0x1E);
  fn_bb_u2(rgce_tmpl, 2);
  fn_bb_u1(rgce_tmpl, 0x05);
  const std::vector<std::byte> vec_rgce{fn_bb_take(rgce_tmpl)};
  ByteBuilder shf;
  fn_bb_u2(shf, 0);
  fn_bb_u2(shf, 4);
  fn_bb_u1(shf, 0);
  fn_bb_u1(shf, 0);
  fn_bb_u1(shf, 0);
  fn_bb_u1(shf, 5);
  fn_bb_u2(shf, static_cast<std::uint16_t>(vec_rgce.size()));
  std::vector<std::byte> vec_shf_body{fn_bb_take(shf)};
  vec_shf_body.insert(vec_shf_body.end(), vec_rgce.begin(), vec_rgce.end());
  ByteBuilder rgce_exp;
  fn_bb_u1(rgce_exp, 0x01);
  fn_bb_u2(rgce_exp, 0);
  fn_bb_u2(rgce_exp, 0);
  const std::vector<std::byte> vec_exp{fn_bb_take(rgce_exp)};
  const std::vector<std::byte> vec_stream{globals_then(join(
      {bof_sheet(), formula_rec(0, 0, 2.0, vec_exp),
       rec(0x04BC, std::move(vec_shf_body)),
       formula_rec(1, 0, 4.0, vec_exp),
       formula_rec(2, 0, 6.0, vec_exp),
       formula_rec(3, 0, 8.0, vec_exp),
       formula_rec(4, 0, 10.0, vec_exp), eof_rec()}))};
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
  const std::array<std::pair<std::uint16_t, std::string_view>, 5> karr{
      {{0, "B1*2"}, {1, "B2*2"}, {2, "B3*2"}, {3, "B4*2"}, {4, "B5*2"}}};
  for (const auto& [u4_row, str_expect] : karr) {
    const cppxls::core::Cell* p{sheet_cell(*res, u4_row, 0)};
    if (p == nullptr || !p->opt_formula ||
        *p->opt_formula != str_expect) {
      std::println("row {} formula {}",
                   u4_row,
                   p && p->opt_formula ? *p->opt_formula : std::string{"?"});
      return 1;
    }
  }
  return 0;
}

auto case_biff5_ref_tokens() -> int {
  ByteBuilder bof5g;
  fn_bb_u2(bof5g, 0x0500);
  fn_bb_u2(bof5g, 0x0005);
  ByteBuilder bof5s;
  fn_bb_u2(bof5s, 0x0500);
  fn_bb_u2(bof5s, 0x0010);
  ByteBuilder rgce_abs;
  fn_bb_u1(rgce_abs, 0x24);
  fn_bb_u2(rgce_abs, 0);
  fn_bb_u1(rgce_abs, 3);
  fn_bb_u1(rgce_abs, 0x1E);
  fn_bb_u2(rgce_abs, 1);
  fn_bb_u1(rgce_abs, 0x03);
  ByteBuilder rgce_rel;
  fn_bb_u1(rgce_rel, 0x24);
  fn_bb_u2(rgce_rel, 0xC001);
  fn_bb_u1(rgce_rel, 2);
  ByteBuilder rgce_refn;
  fn_bb_u1(rgce_refn, 0x2C);
  fn_bb_u2(rgce_refn, 0xC001);
  fn_bb_u1(rgce_refn, 1);
  ByteBuilder rgce_area;
  fn_bb_u1(rgce_area, 0x25);
  fn_bb_u2(rgce_area, 1);
  fn_bb_u2(rgce_area, 2);
  fn_bb_u1(rgce_area, 1);
  fn_bb_u1(rgce_area, 2);
  ByteBuilder sheet5;
  fn_bb_u4(sheet5, 24);
  fn_bb_u1(sheet5, 0);
  fn_bb_u1(sheet5, 0);
  fn_bb_u1(sheet5, 1);
  fn_bb_raw(sheet5, "S");
  const std::vector<std::byte> vec_stream{
      join({rec(0x0809, fn_bb_take(bof5g)), rec(0x0085, fn_bb_take(sheet5)),
            eof_rec(), rec(0x0809, fn_bb_take(bof5s)),
            formula_rec(0, 0, 4.0, fn_bb_take(rgce_abs)),
            formula_rec(1, 0, 3.0, fn_bb_take(rgce_rel)),
            formula_rec(2, 0, 4.0, fn_bb_take(rgce_refn)),
            formula_rec(3, 0, 2.0, fn_bb_take(rgce_area)), eof_rec()})};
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
  const std::array<std::pair<std::uint16_t, std::string_view>, 4> karr{
      {{0, "$D$1+1"}, {1, "C2"}, {2, "B4"}, {3, "$B$2:$C$3"}}};
  for (const auto& [u4_row, str_expect] : karr) {
    const cppxls::core::Cell* p{sheet_cell(*res, u4_row, 0)};
    if (p == nullptr || !p->opt_formula ||
        *p->opt_formula != str_expect) {
      std::println("row {} formula {}",
                   u4_row,
                   p && p->opt_formula ? *p->opt_formula : std::string{"?"});
      return 1;
    }
  }
  return 0;
}

auto case_biff5_ptgstr_codepage() -> int {
  ByteBuilder bof5g;
  fn_bb_u2(bof5g, 0x0500);
  fn_bb_u2(bof5g, 0x0005);
  ByteBuilder bof5s;
  fn_bb_u2(bof5s, 0x0500);
  fn_bb_u2(bof5s, 0x0010);
  ByteBuilder cp;
  fn_bb_u2(cp, 1252);
  ByteBuilder rgce_str;
  fn_bb_u1(rgce_str, 0x17);
  fn_bb_u1(rgce_str, 1);
  fn_bb_u1(rgce_str, 0x80);
  ByteBuilder sheet5;
  fn_bb_u4(sheet5, 30);
  fn_bb_u1(sheet5, 0);
  fn_bb_u1(sheet5, 0);
  fn_bb_u1(sheet5, 1);
  fn_bb_raw(sheet5, "S");
  const std::vector<std::byte> vec_stream{
      join({rec(0x0809, fn_bb_take(bof5g)), rec(0x0085, fn_bb_take(sheet5)),
            rec(0x0042, fn_bb_take(cp)), eof_rec(),
            rec(0x0809, fn_bb_take(bof5s)),
            formula_rec(0, 0, 1.0, fn_bb_take(rgce_str)), eof_rec()})};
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
  if (p == nullptr || !p->opt_formula ||
      *p->opt_formula != "\"\xE2\x82\xAC\"") {
    std::println("cell formula {}",
                 p && p->opt_formula ? *p->opt_formula : std::string{"?"});
    return 1;
  }
  return 0;
}

auto fn_biff5_book(std::uint16_t u2_codepage, std::string_view str_sheet,
                   std::vector<std::byte> vec_globals_extra,
                   std::vector<std::byte> vec_sheet) -> std::vector<std::byte> {
  const auto fn_bof5{[](std::uint16_t u2_dt) -> std::vector<std::byte> {
    ByteBuilder bb;
    fn_bb_u2(bb, 0x0500);
    fn_bb_u2(bb, u2_dt);
    return rec(0x0809, fn_bb_take(bb));
  }};
  const auto fn_boundsheet{[str_sheet](std::uint32_t u4_pos)
                               -> std::vector<std::byte> {
    ByteBuilder bs;
    fn_bb_u4(bs, u4_pos);
    fn_bb_u1(bs, 0);
    fn_bb_u1(bs, 0);
    fn_bb_u1(bs, static_cast<std::uint8_t>(str_sheet.size()));
    fn_bb_raw(bs, str_sheet);
    return rec(0x0085, fn_bb_take(bs));
  }};
  ByteBuilder cp;
  fn_bb_u2(cp, u2_codepage);
  const std::vector<std::byte> vec_cp{rec(0x0042, fn_bb_take(cp))};
  const std::size_t kst_sheet_pos{
      fn_bof5(0x0005).size() + fn_boundsheet(0).size() + vec_cp.size()
      + vec_globals_extra.size() + eof_rec().size()};
  return make_ole(
      join({fn_bof5(0x0005),
            fn_boundsheet(static_cast<std::uint32_t>(kst_sheet_pos)), vec_cp,
            std::move(vec_globals_extra), eof_rec(), fn_bof5(0x0010),
            std::move(vec_sheet), eof_rec()}),
      default_spec());
}

auto case_biff5_codepage() -> int {
  const auto fn_label5{[](std::uint16_t u2_row,
                          std::string_view str_raw) -> std::vector<std::byte> {
    ByteBuilder bb;
    fn_bb_u2(bb, u2_row);
    fn_bb_u2(bb, 0);
    fn_bb_u2(bb, 0);
    fn_bb_u2(bb, static_cast<std::uint16_t>(str_raw.size()));
    fn_bb_raw(bb, str_raw);
    return rec(0x0204, fn_bb_take(bb));
  }};
  const auto fn_formula5{[](std::uint16_t u2_row, std::string_view str_rgce,
                            bool b_string) -> std::vector<std::byte> {
    ByteBuilder bb;
    fn_bb_u2(bb, u2_row);
    fn_bb_u2(bb, 1);
    fn_bb_u2(bb, 0);
    if (b_string) {
      for (std::size_t st_i{0}; st_i < 6; ++st_i) {
        fn_bb_u1(bb, 0);
      }
      fn_bb_u1(bb, 0xFF);
      fn_bb_u1(bb, 0xFF);
    } else {
      fn_bb_f8(bb, 1.0);
    }
    fn_bb_u2(bb, 0x0003);
    fn_bb_u4(bb, 0);
    fn_bb_u2(bb, static_cast<std::uint16_t>(str_rgce.size()));
    fn_bb_raw(bb, str_rgce);
    return rec(0x0006, fn_bb_take(bb));
  }};
  const auto fn_cell{[](const cppxls::core::Worksheet& ws, std::uint32_t u4_row,
                        std::uint32_t u4_col) -> std::string {
    const cppxls::core::Cell* p{sheet_cell(ws, u4_row, u4_col)};
    return p != nullptr && p->opt_str ? *p->opt_str : std::string{"<none>"};
  }};
  const auto fn_formula{[](const cppxls::core::Worksheet& ws,
                           std::uint32_t u4_row) -> std::string {
    const cppxls::core::Cell* p{sheet_cell(ws, u4_row, 1)};
    return p != nullptr && p->opt_formula ? *p->opt_formula
                                          : std::string{"<none>"};
  }};
  const auto fn_parse{[](const cppxls::core::Workbook& wb)
                          -> cppxls::core::Result<cppxls::core::Worksheet> {
    auto res{cppxls::xls::parse_worksheet(wb, 0)};
    if (!res) {
      std::println("parse failed: {}", res.error().str_message);
    }
    return res;
  }};
  std::size_t st_bad{0};
  const auto fn_expect{[&](std::string_view str_what, std::string_view str_got,
                          std::string_view str_want) -> void {
    if (str_got != str_want) {
      std::println("{}: got [{}] want [{}]", str_what, str_got, str_want);
      st_bad += 1;
    }
  }};
  const std::array<std::pair<std::string_view, std::string_view>, 9> karr_936{{
      {"\xD6\xD0\xCE\xC4", "\xE4\xB8\xAD\xE6\x96\x87"},
      {"\xBC\xF2\xCC\xE5\xD6\xD0\xCE\xC4\xB2\xE2\xCA\xD4",
       "\xE7\xAE\x80\xE4\xBD\x93" "\xE4\xB8\xAD\xE6\x96\x87"
       "\xE6\xB5\x8B\xE8\xAF\x95"},
      {"\xD6\xD0\xCE\xC4" "abc123", "\xE4\xB8\xAD\xE6\x96\x87" "abc123"},
      {"\xD6\x20" "AB", "\xEF\xBF\xBD" " AB"},
      {"AB\xD6", "AB\xEF\xBF\xBD"},
      {"\xD6\xD6\xD0", "\xE7\xA7\x8D" "\xEF\xBF\xBD"},
      {"\x81\x20\xD6\xD0" "C", "\xEF\xBF\xBD" " \xE4\xB8\xAD" "C"},
      {"\xD6", "\xEF\xBF\xBD"},
      {"\xD6\xD0\x81", "\xE4\xB8\xAD" "\xEF\xBF\xBD"}}};
  const std::array<std::pair<std::string_view, std::string_view>, 3>
      karr_936_formula{{
          {"\x17\x04\xD6\xD0\xCE\xC4", "\"\xE4\xB8\xAD\xE6\x96\x87\""},
          {"\x17\x04\xB2\xE2\xCA\xD4\x17\x04\xCE\xC4\xB1\xBE\x08",
           "\"\xE6\xB5\x8B\xE8\xAF\x95\"&\"\xE6\x96\x87\xE6\x9C\xAC\""},
          {"\x17\x03\xD6\x20\x41", "\"\xEF\xBF\xBD A\""}}};
  std::vector<std::vector<std::byte>> vec_records;
  for (std::size_t st_i{0}; st_i < karr_936.size(); ++st_i) {
    vec_records.push_back(
        fn_label5(static_cast<std::uint16_t>(st_i), karr_936[st_i].first));
  }
  for (std::size_t st_i{0}; st_i < karr_936_formula.size(); ++st_i) {
    vec_records.push_back(fn_formula5(
        static_cast<std::uint16_t>(20 + st_i), karr_936_formula[st_i].first,
        false));
  }
  ByteBuilder label_cut;
  fn_bb_u2(label_cut, 30);
  fn_bb_u2(label_cut, 0);
  fn_bb_u2(label_cut, 0);
  fn_bb_u2(label_cut, 3);
  fn_bb_raw(label_cut, "\xD6");
  ByteBuilder cont_text;
  fn_bb_raw(cont_text, "\xD0" "A");
  ByteBuilder label_cut_bad;
  fn_bb_u2(label_cut_bad, 31);
  fn_bb_u2(label_cut_bad, 0);
  fn_bb_u2(label_cut_bad, 0);
  fn_bb_u2(label_cut_bad, 2);
  fn_bb_raw(label_cut_bad, "\xD6");
  ByteBuilder cont_space;
  fn_bb_raw(cont_space, "\x20");
  ByteBuilder str_cut;
  fn_bb_u2(str_cut, 3);
  fn_bb_raw(str_cut, "\xCE");
  ByteBuilder cont_text2;
  fn_bb_raw(cont_text2, "\xC4" "B");
  vec_records.push_back(rec(0x0204, fn_bb_take(label_cut)));
  vec_records.push_back(rec(0x003C, fn_bb_take(cont_text)));
  vec_records.push_back(rec(0x0204, fn_bb_take(label_cut_bad)));
  vec_records.push_back(rec(0x003C, fn_bb_take(cont_space)));
  vec_records.push_back(fn_formula5(32, "\x17\x02" "AB", true));
  vec_records.push_back(rec(0x0207, fn_bb_take(str_cut)));
  vec_records.push_back(rec(0x003C, fn_bb_take(cont_text2)));
  ByteBuilder font5;
  fn_bb_u2(font5, 200);
  fn_bb_u2(font5, 0);
  fn_bb_u2(font5, 0x7FFF);
  fn_bb_u2(font5, 400);
  fn_bb_u2(font5, 0);
  fn_bb_u1(font5, 0);
  fn_bb_u1(font5, 0);
  fn_bb_u1(font5, 0);
  fn_bb_u1(font5, 0);
  fn_bb_u1(font5, 4);
  fn_bb_raw(font5, "\xCB\xCE\xCC\xE5");
  ByteBuilder format5;
  fn_bb_u2(format5, 164);
  fn_bb_u1(format5, 4);
  fn_bb_raw(format5, "\xB8\xF1\xCA\xBD");
  const std::vector<std::byte> vec_ole936{fn_biff5_book(
      936, "\xD6\xD0\xCE\xC4\xB1\xED",
      join({rec(0x0031, fn_bb_take(font5)), rec(0x041E, fn_bb_take(format5))}),
      join(std::move(vec_records)))};
  auto res_wb936{open_wb_mode(vec_ole936, cppxls::core::OpenMode::eFull)};
  if (!res_wb936) {
    return 1;
  }
  auto res_wb936_fast{
      open_wb_mode(vec_ole936, cppxls::core::OpenMode::eFastRead)};
  if (!res_wb936_fast) {
    return 1;
  }
  const cppxls::core::Workbook wb936{std::move(*res_wb936)};
  const cppxls::core::Workbook wb936_fast{std::move(*res_wb936_fast)};
  if (wb936.vec_sheets.empty() || wb936_fast.vec_sheets.empty()) {
    std::println("cp936 sheet missing");
    return 1;
  }
  fn_expect("cp936 sheet name", wb936.vec_sheets[0].str_name,
            "\xE4\xB8\xAD\xE6\x96\x87\xE8\xA1\xA8");
  fn_expect("cp936 fast sheet name", wb936_fast.vec_sheets[0].str_name,
            "\xE4\xB8\xAD\xE6\x96\x87\xE8\xA1\xA8");
  fn_expect("cp936 font name",
            wb936.vec_fonts.size() == 1 ? wb936.vec_fonts[0].str_name
                                        : std::string{"<none>"},
            "\xE5\xAE\x8B\xE4\xBD\x93");
  fn_expect("cp936 format",
            wb936.vec_formats.size() == 1 ? wb936.vec_formats[0].str_value
                                          : std::string{"<none>"},
            "\xE6\xA0\xBC\xE5\xBC\x8F");
  auto res_ws936{fn_parse(wb936)};
  if (!res_ws936) {
    return 1;
  }
  auto res_ws936_fast{fn_parse(wb936_fast)};
  if (!res_ws936_fast) {
    return 1;
  }
  const cppxls::core::Worksheet ws936{std::move(*res_ws936)};
  const cppxls::core::Worksheet ws936_fast{std::move(*res_ws936_fast)};
  for (std::size_t st_i{0}; st_i < karr_936.size(); ++st_i) {
    fn_expect(std::format("cp936 label {}", st_i), fn_cell(ws936, st_i, 0),
              karr_936[st_i].second);
    fn_expect(std::format("cp936 fast label {}", st_i),
              fn_cell(ws936_fast, st_i, 0), karr_936[st_i].second);
  }
  for (std::size_t st_i{0}; st_i < karr_936_formula.size(); ++st_i) {
    fn_expect(std::format("cp936 formula {}", st_i),
              fn_formula(ws936, static_cast<std::uint32_t>(20 + st_i)),
              karr_936_formula[st_i].second);
    fn_expect(std::format("cp936 fast formula {}", st_i),
              fn_formula(ws936_fast, static_cast<std::uint32_t>(20 + st_i)),
              karr_936_formula[st_i].second);
  }
  fn_expect("cp936 label across continue", fn_cell(ws936, 30, 0),
            "\xE4\xB8\xAD" "A");
  fn_expect("cp936 fast label across continue", fn_cell(ws936_fast, 30, 0),
            "\xE4\xB8\xAD" "A");
  fn_expect("cp936 bad lead across continue", fn_cell(ws936, 31, 0),
            "\xEF\xBF\xBD" " ");
  fn_expect("cp936 string result across continue", fn_cell(ws936, 32, 1),
            "\xE6\x96\x87" "B");
  fn_expect("cp936 fast string result across continue",
            fn_cell(ws936_fast, 32, 1), "\xE6\x96\x87" "B");
  if (!worksheets_equal(ws936, ws936_fast)) {
    std::println("cp936 fast mode differs from full mode");
    st_bad += 1;
  }
  const std::vector<std::byte> vec_ole1251{fn_biff5_book(
      1251, "S", {},
      join({fn_label5(0, "\xCF\xF0\xE8\xE2\xE5\xF2"),
            fn_label5(1, "A\xCF\xF0" "B"),
            fn_formula5(2, "\x17\x06\xCF\xF0\xE8\xE2\xE5\xF2", false)}))};
  auto res_wb1251{open_wb_mode(vec_ole1251, cppxls::core::OpenMode::eFull)};
  if (!res_wb1251) {
    return 1;
  }
  const cppxls::core::Workbook wb1251{std::move(*res_wb1251)};
  auto res_ws1251{fn_parse(wb1251)};
  if (!res_ws1251) {
    return 1;
  }
  const cppxls::core::Worksheet ws1251{std::move(*res_ws1251)};
  fn_expect("cp1251 label", fn_cell(ws1251, 0, 0),
            "\xD0\x9F\xD1\x80\xD0\xB8\xD0\xB2\xD0\xB5\xD1\x82");
  fn_expect("cp1251 mixed label", fn_cell(ws1251, 1, 0),
            "A\xD0\x9F\xD1\x80" "B");
  fn_expect("cp1251 formula literal", fn_formula(ws1251, 2),
            "\"\xD0\x9F\xD1\x80\xD0\xB8\xD0\xB2\xD0\xB5\xD1\x82\"");
  std::string str_all;
  for (std::uint32_t u4_b{0}; u4_b < 256; ++u4_b) {
    str_all.push_back(static_cast<char>(u4_b));
  }
  const std::vector<std::byte> vec_ole1252{fn_biff5_book(
      1252, "S", {},
      join({fn_label5(0, "\x80"), fn_label5(1, "\x93"),
            fn_label5(2, "\x94"), fn_label5(3, str_all)}))};
  auto res_wb1252{open_wb_mode(vec_ole1252, cppxls::core::OpenMode::eFull)};
  if (!res_wb1252) {
    return 1;
  }
  const cppxls::core::Workbook wb1252{std::move(*res_wb1252)};
  auto res_ws1252{fn_parse(wb1252)};
  if (!res_ws1252) {
    return 1;
  }
  const cppxls::core::Worksheet ws1252{std::move(*res_ws1252)};
  fn_expect("cp1252 byte 0x80", fn_cell(ws1252, 0, 0), "\xE2\x82\xAC");
  fn_expect("cp1252 byte 0x93", fn_cell(ws1252, 1, 0), "\xE2\x80\x9C");
  fn_expect("cp1252 byte 0x94", fn_cell(ws1252, 2, 0), "\xE2\x80\x9D");
  constexpr std::array<std::uint16_t, 32> karr_cp1252{
      0x20AC, 0x0081, 0x201A, 0x0192, 0x201E, 0x2026, 0x2020, 0x2021,
      0x02C6, 0x2030, 0x0160, 0x2039, 0x0152, 0x008D, 0x017D, 0x008F,
      0x0090, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014,
      0x02DC, 0x2122, 0x0161, 0x203A, 0x0153, 0x009D, 0x017E, 0x0178};
  std::string str_want;
  for (std::uint32_t u4_b{0}; u4_b < 256; ++u4_b) {
    const std::uint16_t ku2_cp{
        u4_b < 0x80 || u4_b > 0x9F
            ? static_cast<std::uint16_t>(u4_b)
            : karr_cp1252[u4_b - 0x80]};
    cppxls::core::utf8_push(str_want, ku2_cp);
  }
  const std::string str_got{fn_cell(ws1252, 3, 0)};
  if (str_got != str_want) {
    const std::size_t kst_diff{static_cast<std::size_t>(
        std::mismatch(str_got.begin(), str_got.end(), str_want.begin(),
                      str_want.end())
            .first
        - str_got.begin())};
    std::println("cp1252 all bytes: size {} want {} first diff at {}",
                 str_got.size(), str_want.size(), kst_diff);
    st_bad += 1;
  }
  for (const std::uint16_t ku2_cp : std::array<std::uint16_t, 2>{9999, 1}) {
    const std::vector<std::byte> vec_ole{fn_biff5_book(
        ku2_cp, "S", {}, join({fn_label5(0, "\xD6\xD0" "A")}))};
    auto res_wb{open_wb_mode(vec_ole, cppxls::core::OpenMode::eFull)};
    if (!res_wb) {
      return 1;
    }
    const cppxls::core::Workbook wb{std::move(*res_wb)};
    auto res_ws{fn_parse(wb)};
    if (!res_ws) {
      return 1;
    }
    const cppxls::core::Worksheet ws{std::move(*res_ws)};
    fn_expect(std::format("codepage {} latin1 fallback", ku2_cp),
              fn_cell(ws, 0, 0), "\xC3\x96\xC3\x90" "A");
  }
  return st_bad == 0 ? 0 : 1;
}

auto case_formula_continue_rgce() -> int {
  ByteBuilder rgce_full;
  fn_bb_u1(rgce_full, 0x1E);
  fn_bb_u2(rgce_full, 1);
  fn_bb_u1(rgce_full, 0x1E);
  fn_bb_u2(rgce_full, 2);
  fn_bb_u1(rgce_full, 0x03);
  const std::vector<std::byte> vec_rgce{fn_bb_take(rgce_full)};
  ByteBuilder head;
  fn_bb_u2(head, 0);
  fn_bb_u2(head, 0);
  fn_bb_u2(head, 0);
  fn_bb_f8(head, 3.0);
  fn_bb_u2(head, 0x0003);
  fn_bb_u4(head, 0);
  fn_bb_u2(head, static_cast<std::uint16_t>(vec_rgce.size()));
  std::vector<std::byte> vec_head{fn_bb_take(head)};
  vec_head.insert(vec_head.end(), vec_rgce.begin(), vec_rgce.begin() + 3);
  std::vector<std::byte> vec_rest{vec_rgce.begin() + 3, vec_rgce.end()};
  const std::vector<std::byte> vec_stream{globals_then(join(
      {bof_sheet(), rec(0x0006, std::move(vec_head)),
       rec(0x003C, std::move(vec_rest)), eof_rec()}))};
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
  if (p == nullptr || !p->opt_formula || *p->opt_formula != "1+2") {
    std::println("cell formula {}",
                 p && p->opt_formula ? *p->opt_formula : std::string{"?"});
    return 1;
  }
  return 0;
}

auto case_sheet_name_bad_chars() -> int {
  const auto fn_try{[](std::string str_name) -> bool {
    cppxls::xls::WriteWorkbook wb;
    cppxls::xls::WriteSheet sheet;
    sheet.str_name = std::move(str_name);
    sheet.vec_cells = {
        cppxls::xls::WriteCell{.u4_row = 0, .u4_col = 0, .fp8_value = 1.0}};
    wb.vec_sheets = {std::move(sheet)};
    return cppxls::xls::write_workbook_bytes(wb).has_value();
  }};
  if (fn_try(std::string{'A', '\0', 'B'}) ||
      fn_try(std::string{'S', '\x03', 'T'}) ||
      fn_try(std::string{"'q'"}) || fn_try(std::string{"q'"})) {
    std::println("bad sheet name accepted");
    return 1;
  }
  if (!fn_try(std::string{"q'x"})) {
    std::println("interior apostrophe rejected");
    return 1;
  }
  return 0;
}

auto case_row_reserved3_flag() -> int {
  cppxls::xls::WriteWorkbook wb;
  cppxls::xls::WriteSheet sheet;
  sheet.str_name = "S";
  sheet.vec_cells = {
      cppxls::xls::WriteCell{.u4_row = 0, .u4_col = 0, .fp8_value = 1.0}};
  wb.vec_sheets = {std::move(sheet)};
  const auto res_bytes{cppxls::xls::write_workbook_bytes(wb)};
  if (!res_bytes) {
    std::println("write failed: {}", res_bytes.error().str_message);
    return 1;
  }
  std::size_t st_found{0};
  for (std::size_t st_i{0}; st_i + 20 <= res_bytes->size(); ++st_i) {
    if ((*res_bytes)[st_i] != std::byte{0x08} ||
        (*res_bytes)[st_i + 1] != std::byte{0x02} ||
        (*res_bytes)[st_i + 2] != std::byte{0x10} ||
        (*res_bytes)[st_i + 3] != std::byte{0x00}) {
      continue;
    }
    if ((*res_bytes)[st_i + 4 + 6] != std::byte{0xF0} ||
        (*res_bytes)[st_i + 4 + 7] != std::byte{0x00} ||
        (*res_bytes)[st_i + 4 + 14] != std::byte{0x0F} ||
        (*res_bytes)[st_i + 4 + 15] != std::byte{0x00}) {
      continue;
    }
    if ((*res_bytes)[st_i + 4 + 13] != std::byte{1}) {
      std::println("row reserved3 not 1 at {}", st_i);
      return 1;
    }
    st_found += 1;
  }
  if (st_found == 0) {
    std::println("no row record found");
    return 1;
  }
  return 0;
}

auto case_formula_shared_overwrite() -> int {
  ByteBuilder rgce_master;
  fn_bb_u1(rgce_master, 0x24);
  fn_bb_u2(rgce_master, 0);
  fn_bb_u2(rgce_master, 0xC000);
  fn_bb_u1(rgce_master, 0x1E);
  fn_bb_u2(rgce_master, 1);
  fn_bb_u1(rgce_master, 0x03);
  const std::vector<std::byte> vec_rgce_master{fn_bb_take(rgce_master)};
  ByteBuilder shf;
  fn_bb_u2(shf, 0);
  fn_bb_u2(shf, 1);
  fn_bb_u1(shf, 0);
  fn_bb_u1(shf, 0);
  fn_bb_u1(shf, 0);
  fn_bb_u1(shf, 2);
  fn_bb_u2(shf, static_cast<std::uint16_t>(vec_rgce_master.size()));
  std::vector<std::byte> vec_shf_body{fn_bb_take(shf)};
  vec_shf_body.insert(vec_shf_body.end(), vec_rgce_master.begin(),
                      vec_rgce_master.end());
  ByteBuilder rgce_follower;
  fn_bb_u1(rgce_follower, 0x01);
  fn_bb_u2(rgce_follower, 0);
  fn_bb_u2(rgce_follower, 0);
  ByteBuilder rgce_real;
  fn_bb_u1(rgce_real, 0x1E);
  fn_bb_u2(rgce_real, 7);
  const std::vector<std::byte> vec_stream{
      globals_then(join({bof_sheet(),
                         formula_rec(0, 0, 2.0, vec_rgce_master),
                         rec(0x04BC, std::move(vec_shf_body)),
                         formula_rec(1, 0, 3.0, fn_bb_take(rgce_follower)),
                         formula_rec(1, 0, 7.0, fn_bb_take(rgce_real)),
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
  const cppxls::core::Cell* p1{sheet_cell(*res, 1, 0)};
  if (p1 == nullptr || !p1->opt_formula || *p1->opt_formula != "7" ||
      p1->fp8_value != 7.0) {
    std::println("overwritten cell formula {}",
                 p1 && p1->opt_formula ? *p1->opt_formula : std::string{"?"});
    return 1;
  }
  return 0;
}

auto case_formula_read_array() -> int {  ByteBuilder rgce_arr;
  fn_bb_u1(rgce_arr, 0x25);
  fn_bb_u2(rgce_arr, 0);
  fn_bb_u2(rgce_arr, 0);
  fn_bb_u2(rgce_arr, 0xC000);
  fn_bb_u2(rgce_arr, 0xC000 | 1);
  fn_bb_u1(rgce_arr, 0x42);
  fn_bb_u1(rgce_arr, 1);
  fn_bb_u2(rgce_arr, 4);
  ByteBuilder arr;
  fn_bb_u2(arr, 0);
  fn_bb_u2(arr, 0);
  fn_bb_u1(arr, 0);
  fn_bb_u1(arr, 1);
  fn_bb_u2(arr, 0);
  fn_bb_u4(arr, 0);
  fn_bb_u2(arr, static_cast<std::uint16_t>(rgce_arr.vec.size()));
  std::vector<std::byte> vec_arr_body{fn_bb_take(arr)};
  const std::vector<std::byte> vec_rgce{fn_bb_take(rgce_arr)};
  vec_arr_body.insert(vec_arr_body.end(), vec_rgce.begin(), vec_rgce.end());
  ByteBuilder rgce_m1;
  fn_bb_u1(rgce_m1, 0x02);
  fn_bb_u2(rgce_m1, 0);
  fn_bb_u2(rgce_m1, 0);
  ByteBuilder rgce_m2;
  fn_bb_u1(rgce_m2, 0x02);
  fn_bb_u2(rgce_m2, 0);
  fn_bb_u2(rgce_m2, 0);
  const std::vector<std::byte> vec_stream{globals_then(join(
      {bof_sheet(), rec(0x0221, std::move(vec_arr_body)),
       formula_rec(0, 0, 9.0, fn_bb_take(rgce_m1)),
       formula_rec(0, 1, 9.0, fn_bb_take(rgce_m2)), eof_rec()}))};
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
  const cppxls::core::Cell* p0{sheet_cell(*res, 0, 0)};
  const cppxls::core::Cell* p1{sheet_cell(*res, 0, 1)};
  if (p0 == nullptr || !p0->opt_formula || *p0->opt_formula != "SUM(A1:B1)") {
    std::println("array master {}",
                 p0 && p0->opt_formula ? *p0->opt_formula : "?");
    return 1;
  }
  if (p1 == nullptr || !p1->opt_formula || *p1->opt_formula != "SUM(A1:B1)") {
    std::println("array member {}",
                 p1 && p1->opt_formula ? *p1->opt_formula : "?");
    return 1;
  }
  return 0;
}

auto case_formula_write_read() -> int {
  cppxls::xls::WriteWorkbook wb;
  cppxls::xls::WriteSheet sheet;
  sheet.str_name = "S";
  sheet.vec_cells = {
      cppxls::xls::WriteCell{.u4_row = 0, .u4_col = 0, .fp8_value = 1.0},
      cppxls::xls::WriteCell{.u4_row = 0, .u4_col = 1, .fp8_value = 2.0},
      cppxls::xls::WriteCell{.u4_row = 1, .u4_col = 0,
                                .opt_formula = std::string{"=SUM(A1:B1)"},
                                .fp8_value = 3.0},
      cppxls::xls::WriteCell{
          .u4_row = 1, .u4_col = 1,
          .opt_formula = std::string{"IF(A1>B1,\"big\",\"small\")&\"-ok\""},
          .fp8_value = 0.0},
      cppxls::xls::WriteCell{
          .u4_row = 2, .u4_col = 0,
          .opt_formula = std::string{"A1*2+ROUND(B1,0)"},
          .fp8_value = 4.0},
  };
  wb.vec_sheets = {std::move(sheet)};
  auto res_vec_file{write_ok(wb)};
  if (!res_vec_file) {
    return 1;
  }
  const std::vector<std::byte> vec_file{std::move(*res_vec_file)};
  const auto res_fast{cppxls::xls::write_workbook_bytes(
      wb, cppxls::xls::SaveMode::eFastWrite)};
  if (!res_fast || *res_fast != vec_file) {
    std::println("fast mode formula bytes differ");
    return 1;
  }
  auto res_wb2{open_wb(vec_file)};
  if (!res_wb2) {
    return 1;
  }
  const cppxls::core::Workbook wb2{std::move(*res_wb2)};
  auto res{cppxls::xls::parse_worksheet(wb2, 0)};
  if (!res) {
    std::println("parse failed: {}", res.error().str_message);
    return 1;
  }
  const std::array<std::pair<std::pair<std::uint16_t, std::uint16_t>,
                             std::pair<std::string, double>>, 3>
      karr{{{{1, 0}, {"SUM(A1:B1)", 3.0}},
            {{1, 1}, {"IF(A1>B1,\"big\",\"small\")&\"-ok\"", 0.0}},
            {{2, 0}, {"A1*2+ROUND(B1,0)", 4.0}}}};
  for (const auto& [kcoords, kwant] : karr) {
    const cppxls::core::Cell* p{sheet_cell(*res, kcoords.first,
                                             kcoords.second)};
    if (p == nullptr || !p->opt_formula || *p->opt_formula != kwant.first ||
        p->fp8_value != kwant.second ||
        p->e_id != cppxls::core::Record::kFormula) {
      std::println("cell ({},{}) formula {} value {}",
                   kcoords.first, kcoords.second,
                   p && p->opt_formula ? *p->opt_formula : "?",
                   p ? p->fp8_value : -1.0);
      return 1;
    }
  }
  return 0;
}

auto case_formula_write_invalid() -> int {
  cppxls::xls::WriteWorkbook wb;
  cppxls::xls::WriteSheet sheet;
  sheet.str_name = "S";
  sheet.vec_cells = {
      cppxls::xls::WriteCell{.u4_row = 0, .u4_col = 0,
                                .opt_str = std::string{"x"},
                                .opt_formula = std::string{"1+1"}},
      cppxls::xls::WriteCell{.u4_row = 1, .u4_col = 0,
                                .opt_formula = std::string{"FOO(1)"}},
  };
  wb.vec_sheets = {std::move(sheet)};
  const auto res_both{cppxls::xls::write_workbook_bytes(wb)};
  if (res_both ||
      res_both.error().u1_code != cppxls::core::ErrorCode::kInvalid) {
    std::println("accepted string+formula cell");
    return 1;
  }
  wb.vec_sheets[0].vec_cells[0].opt_str.reset();
  const auto res_fn{cppxls::xls::write_workbook_bytes(wb)};
  if (res_fn || res_fn.error().u1_code != cppxls::core::ErrorCode::kInvalid) {
    std::println("accepted unknown function");
    return 1;
  }
  wb.vec_sheets[0].vec_cells[1].opt_formula = std::string{"=SUM(A1:A1)"};
  const auto res_ok{cppxls::xls::write_workbook_bytes(wb)};
  if (!res_ok) {
    std::println("valid formula rejected: {}", res_ok.error().str_message);
    return 1;
  }
  return 0;
}

constexpr std::array<std::string_view, 188> karr_cases{
    "label_oob", "font_oob", "boundsheet_oob", "format_oob", "sst_cont_flag",
    "dir_surrogate", "formula_nan", "masked_error", "dims_extent",
    "grid_sparse", "merged_underflow", "bof_check", "hostile_fat",
    "sst_continue_oob", "biff5_formula_string", "datemode",
    "sst_richrun_continue", "sst_phonetic_continue", "sst_astral",
    "merge_fullcol", "merge_fullrow", "blank_cell", "globals_nobof",
    "sheet_type_gate", "sst_flag_only_cont", "sst_lone_hi_surrogate",
    "truncated_record", "sheet_bof_dt", "sst_count_mismatch", "biff5_cp1252",
    "small_stream", "bool_err_cell", "rstring_cell", "biff8_formula_string",
    "meta_fields", "cell_overwrite", "boundsheet5_empty_name", "font5_empty_name",
    "format5_empty_name", "fast_open_parity", "fast_sst_intact",
    "fast_truncated", "biff8_latin1_compressed", "empty_sheet",
    "formula_string_interleave", "biff5_nocodepage_latin1",
    "formula_string_missing",
    "write_merge_roundtrip", "write_merge_split", "write_merge_inverted",
    "write_validation", "write_container_paths", "write_cell_last_wins",
    "write_sheet_offsets", "write_utf16_content", "write_cfb_minifat_count",
    "write_window_records",
    "cfb_name_validation", "cell_descending_row",
    "cell_deferred_semantics", "deferred_string_wins",
    "write_fast_parity", "write_fast_unsorted", "write_fast_no_validate",
    "font_attrs", "write_font_roundtrip", "write_font_default",
    "write_font_validation", "write_font_fast_clamp", "write_font_many",
    "formula_rpn_roundtrip", "formula_encode_invalid", "formula_read_basic",
    "formula_read_shared", "formula_read_array", "formula_write_read",
    "formula_write_invalid",
    "formula_depth_limit", "formula_mem_token",
    "formula_shared_overwrite",
    "crypt_vectors", "crypt_roundtrip", "crypt_errors",
    "xor_even_password", "rc4_salt_clamp", "formula_long_chain",
    "formula_rel_flags", "merge_span_coords", "write_formula_nan",
    "label_continue", "string_continue", "fs_atomic_write",
    "formula_attr_choose", "formula_ptg_space", "formula_array_const",
    "formula_roundtrip_gaps", "formula_nonfinite", "crypt_idempotent",
     "write_merge_overlap",
     "shrfmla_member_shift", "biff5_ref_tokens", "biff5_ptgstr_codepage",
     "formula_continue_rgce", "sheet_name_bad_chars", "row_reserved3_flag",
    "zip_eocd_truncated",
    "zip_bad_method",
    "zip_crc_fail",
    "zip_missing_entry",
    "xlsx_minimal",
    "xlsx_sst_shared",
    "xlsx_sst_rich",
    "xlsx_inline",
    "xlsx_bool_err",
    "xlsx_formula_text",
    "xlsx_formula_shared",
    "xlsx_merge_span",
    "xlsx_sparse",
    "xlsx_row_1m",
    "xlsx_col_xfd",
    "xlsx_hidden",
    "xlsx_active_tab",
    "xlsx_date1904",
    "xlsx_fonts",
    "xlsx_empty",
    "xlsx_bad_xml",
    "xlsx_password_unsupported",
    "xlsx_relup",
    "xlsx_sniff"
,
    "xlsx_agile_kat",
    "xlsx_std_kat",
    "xlsx_agile_roundtrip",
    "xlsx_agile_wrong_pw",
    "xlsx_agile_no_pw",
    "xlsx_std_roundtrip",
    "xlsx_enc_bad_version"
,
    "xlsx_seq_basic",
    "xlsx_seq_types",
    "xlsx_seq_multisheet",
    "xlsx_seq_encrypted",
    "xlsx_seq_bad"
,
    "xlsx_dup_lastwins"
,
    "seq_value_long",
    "xlsx_agile_bad_fields",
    "xlsx_agile_long_secret",
    "xlsx_col_width_edge",
    "xlsx_worksheet_bad_idx",
    "write_fast_long_label"
,
    "xlsx_write_roundtrip"
,
    "xlsx_write_types",
    "xlsx_write_structure",
    "xlsx_write_invalid",
    "xlsx_write_crossfmt",
    "xlsx_write_file",
    "bench_corpus",
    "xml_scan_gates",
    "xlsx_unsorted_grid",
    "xls_sst_mixed_ascii",
    "write_row_limit",
    "write_utf8_gates",
    "utf8_valid",
    "write_sheet_name_case_dup",
    "crypt_pw_length_codes",
    "write_font_empty_index",
    "write_col_limit",
    "write_formula_utf8",
    "crypt_read_pw_utf8",
    "xlsx_open_entries",
    "xlsx_open_pw_utf8",
    "xml_depth_limit",
    "xml_scan_conformance",
    "xml_scan_surface",
    "xlsx_read_semantics",
    "biff5_codepage",
    "xls_sst_compressed_batch",
    "xls_dims_mismatch", "formula_percent_depth", "xlsx_write_zip_overflow",
    "xlsx_write_eol_roundtrip", "xlsx_seq_part_missing",
    "formula_deep_syntax_error", "xlsx_write_xml_char", "xlsx_workbook_move",
    "xls_parse_no_dispatch", "xls_worksheet_bad_idx", "xlsx_empty_part_name",
    "xlsx_percent_part", "xlsx_err_table"
};

auto case_crypt_vectors() -> int {
  using cppxls::core::CryptInfo;
  using cppxls::core::CryptKind;
  const std::u16string str16_pw{u"password1"};
  std::vector<std::byte> vec_pw;
  for (const char16_t ch16 : str16_pw) {
    vec_pw.push_back(static_cast<std::byte>(ch16 & 0xFF));
    vec_pw.push_back(static_cast<std::byte>(ch16 >> 8));
  }
  const std::array<std::byte, 16> karr_salt{
      std::byte{0xE8}, std::byte{0x77}, std::byte{0x2C}, std::byte{0x1D},
      std::byte{0x91}, std::byte{0xC5}, std::byte{0x6A}, std::byte{0x37},
      std::byte{0x96}, std::byte{0x47}, std::byte{0x61}, std::byte{0xB2},
      std::byte{0x80}, std::byte{0x18}, std::byte{0x32}, std::byte{0x17}};
  const std::array<std::byte, 16> karr_key{
      std::byte{0x20}, std::byte{0xBF}, std::byte{0x32}, std::byte{0xDD},
      std::byte{0xF5}, std::byte{0x40}, std::byte{0x85}, std::byte{0x8C},
      std::byte{0x51}, std::byte{0x37}, std::byte{0x44}, std::byte{0xAF},
      std::byte{0x0F}, std::byte{0x24}, std::byte{0xE0}, std::byte{0x3C}};
  const std::array<std::byte, 16> karr_key0{
      cppxls::core::rc4_block_key(vec_pw, karr_salt, 0)};
  if (karr_key0 != karr_key) {
    std::println("rc4 block key mismatch");
    return 1;
  }
  CryptInfo info;
  info.e_kind = CryptKind::eRc4;
  info.arr_salt = karr_salt;
  const std::array<std::byte, 16> karr_ev{
      std::byte{0xC9}, std::byte{0xE9}, std::byte{0x97}, std::byte{0xD4},
      std::byte{0x54}, std::byte{0x97}, std::byte{0x3D}, std::byte{0x31},
      std::byte{0x0B}, std::byte{0xB1}, std::byte{0xBA}, std::byte{0x70},
      std::byte{0x14}, std::byte{0x26}, std::byte{0x83}, std::byte{0x7E}};
  const std::array<std::byte, 16> karr_eh{
      std::byte{0xB1}, std::byte{0xDE}, std::byte{0x17}, std::byte{0x8F},
      std::byte{0x07}, std::byte{0xE9}, std::byte{0x89}, std::byte{0xC4},
      std::byte{0x4D}, std::byte{0xAE}, std::byte{0x5E}, std::byte{0x4C},
      std::byte{0xF9}, std::byte{0x6A}, std::byte{0xC4}, std::byte{0x07}};
  info.arr_enc_verifier = karr_ev;
  std::copy(karr_eh.begin(), karr_eh.end(), info.arr_enc_verifier_hash.begin());
  if (!cppxls::core::verify_password(info, str16_pw)) {
    std::println("rc4 verifier rejected correct password");
    return 1;
  }
  if (cppxls::core::verify_password(info, u"password2")) {
    std::println("rc4 verifier accepted wrong password");
    return 1;
  }
  if ((cppxls::core::xor_verify_word(u"VelvetSweatshop") ^ 0xCE4B) !=
      0x9A0A) {
    std::println("xor verify word mismatch");
    return 1;
  }
  const auto res_rec{cppxls::core::make_file_pass_record(u"secret")};
  if (!res_rec) {
    std::println("make_file_pass_record failed: {}", res_rec.error().str_message);
    return 1;
  }
  const std::span<const std::byte> sp_body{
      std::span<const std::byte>{*res_rec}.subspan(4)};
  auto res_info{cppxls::core::parse_file_pass(sp_body)};
  if (!res_info) {
    std::println("parse_file_pass failed: {}", res_info.error().str_message);
    return 1;
  }
  if (!cppxls::core::verify_password(*res_info, u"secret")) {
    std::println("generated filepass rejected own password");
    return 1;
  }
  if (cppxls::core::verify_password(*res_info, u"Secret")) {
    std::println("generated filepass accepted wrong password");
    return 1;
  }
  return 0;
}

auto crypt_fixture() -> cppxls::xls::WriteWorkbook {
  cppxls::xls::WriteWorkbook wb;
  cppxls::xls::WriteSheet sheet;
  sheet.str_name = "Data";
  sheet.vec_cells = {
      cppxls::xls::WriteCell{
          .u4_row = 0, .u4_col = 0,
          .opt_str = std::string{"\xE4\xB8\xAD\xE6\x96\x87\xF0\x9F\x98\x80"}},
      cppxls::xls::WriteCell{.u4_row = 0, .u4_col = 1, .fp8_value = 1.5},
      cppxls::xls::WriteCell{.u4_row = 1, .u4_col = 0,
                                .opt_formula = std::string{"=B1*4"},
                                .fp8_value = 6.0},
  };
  sheet.vec_merges = {cppxls::core::MergeRange{0, 1, 0, 1}};
  wb.vec_sheets.push_back(std::move(sheet));
  cppxls::xls::WriteSheet sheet_big;
  sheet_big.str_name = "Big";
  std::string str_pad{"pad"};
  for (std::size_t st_i{0}; st_i < 10; ++st_i) {
    str_pad += "0123456789ABCDEFG";
  }
  for (std::uint16_t u2_r{0}; u2_r < 40; ++u2_r) {
    sheet_big.vec_cells.push_back(
        cppxls::xls::WriteCell{.u4_row = u2_r, .u4_col = 0,
                               .opt_str = str_pad +
                                          cppxls::test::corpus_u32_text(u2_r)});
    sheet_big.vec_cells.push_back(
        cppxls::xls::WriteCell{.u4_row = u2_r, .u4_col = 1,
                                  .fp8_value = static_cast<double>(u2_r)});
  }
  wb.vec_sheets.push_back(std::move(sheet_big));
  return wb;
}

auto crypt_dump_cells(const cppxls::core::Workbook& wb) -> std::string {
  std::string str_out;
  for (std::size_t st_s{0}; st_s < wb.vec_sheets.size(); ++st_s) {
    auto res_ws{cppxls::xls::parse_worksheet(wb, st_s)};
    if (!res_ws) {
      return "parse failed";
    }
    str_out += wb.vec_sheets[st_s].str_name + ";";
    str_out += std::format("{}x{};", res_ws->vec_rows.size(),
                           cppxls::core::worksheet_col_count(*res_ws));
    str_out += std::format("merges{};", res_ws->vec_merges.size());
    for (const cppxls::core::RowData& row : res_ws->vec_rows) {
      for (const cppxls::core::Cell& cell : row.vec_cells) {
        const cppxls::core::CellText text{
            cppxls::core::cell_text(wb, cell)};
        str_out += std::format("{}:{}:{},", cell.u4_row, cell.u4_col,
                               text.str_value);
        if (cell.opt_formula) {
          str_out += *cell.opt_formula + ",";
        }
      }
    }
    str_out += "\n";
  }
  return str_out;
}

auto case_crypt_roundtrip() -> int {
  const cppxls::xls::WriteWorkbook wb{crypt_fixture()};
  const char kchr_pw[]{"pw \xE6\xB5\x8B\xE8\xAF\x95"};
  auto res_plain{cppxls::xls::write_workbook_bytes(wb)};
  if (!res_plain) {
    std::println("plain write failed: {}", res_plain.error().str_message);
    return 1;
  }
  const auto res_wb_plain{
      cppxls::xls::open_workbook_buffer(*res_plain)};
  if (!res_wb_plain) {
    std::println("plain open failed");
    return 1;
  }
  const std::string str_plain{crypt_dump_cells(*res_wb_plain)};
  for (const cppxls::xls::SaveMode e_mode :
       {cppxls::xls::SaveMode::eFull, cppxls::xls::SaveMode::eFastWrite}) {
    auto res_enc{cppxls::xls::write_workbook_bytes(wb, e_mode, kchr_pw)};
    if (!res_enc) {
      std::println("encrypted write failed: {}",
                   res_enc.error().str_message);
      return 1;
    }
    if (*res_enc == *res_plain) {
      std::println("encrypted bytes identical to plain");
      return 1;
    }
    for (const cppxls::core::OpenMode e_open :
         {cppxls::core::OpenMode::eFull, cppxls::core::OpenMode::eFastRead}) {
      const auto res_wb{
          cppxls::xls::open_workbook_buffer(*res_enc, e_open, kchr_pw)};
      if (!res_wb) {
        std::println("encrypted open failed: {}",
                     res_wb.error().str_message);
        return 1;
      }
      if (e_open == cppxls::core::OpenMode::eFull &&
          crypt_dump_cells(*res_wb) != str_plain) {
        std::println("encrypted roundtrip cells differ (save mode {})",
                     e_mode == cppxls::xls::SaveMode::eFull ? 0 : 1);
        return 1;
      }
    }
  }
  const auto res_owned{
      cppxls::xls::open_workbook_owned(
          *res_plain, cppxls::core::OpenMode::eFull, kchr_pw)};
  if (!res_owned) {
    std::println("password on unencrypted buffer failed");
    return 1;
  }
  return 0;
}

auto case_crypt_errors() -> int {
  const cppxls::xls::WriteWorkbook wb{crypt_fixture()};
  auto res_enc{
      cppxls::xls::write_workbook_bytes(wb, "secret")};
  if (!res_enc) {
    std::println("encrypted write failed: {}", res_enc.error().str_message);
    return 1;
  }
  const auto res_no_pw{cppxls::xls::open_workbook_buffer(*res_enc)};
  if (res_no_pw ||
      res_no_pw.error().u1_code !=
          cppxls::core::ErrorCode::kUnsupportedEncryption) {
    std::println("missing password not rejected");
    return 1;
  }
  const auto res_bad_pw{
      cppxls::xls::open_workbook_buffer(*res_enc, cppxls::core::OpenMode::eFull,
                                        "wrong")};
  if (res_bad_pw ||
      res_bad_pw.error().u1_code != cppxls::core::ErrorCode::kWrongPassword) {
    std::println("wrong password not rejected");
    return 1;
  }
  auto res_empty_pw{cppxls::xls::write_workbook_bytes(wb, "")};
  if (res_empty_pw ||
      res_empty_pw.error().u1_code != cppxls::core::ErrorCode::kInvalid) {
    std::println("empty write password not rejected (ok={} code={})",
                 res_empty_pw.has_value(),
                 res_empty_pw.has_value()
                     ? std::string{"?"}
                     : std::string{cppxls::core::error_text(
                           res_empty_pw.error().u1_code)});
    return 1;
  }
  const std::string str_long(256, 'x');
  auto res_long_pw{cppxls::xls::write_workbook_bytes(wb, str_long)};
  if (res_long_pw ||
      res_long_pw.error().u1_code != cppxls::core::ErrorCode::kInvalid) {
    std::println("overlong write password not rejected");
    return 1;
  }
  auto res_short_pw{
      cppxls::xls::write_workbook_bytes(wb, std::string(255, 'x'))};
  if (!res_short_pw) {
    std::println("255-char password rejected: {}",
                 res_short_pw.error().str_message);
    return 1;
  }
  ByteBuilder xor_stream;
  fn_bb_u2(xor_stream, 0x0809);
  fn_bb_u2(xor_stream, 4);
  fn_bb_u2(xor_stream, 0x0600);
  fn_bb_u2(xor_stream, 0x0005);
  fn_bb_u2(xor_stream, 0x002F);
  fn_bb_u2(xor_stream, 6);
  fn_bb_u2(xor_stream, 0x0000);
  fn_bb_u2(xor_stream, 0x0000);
  fn_bb_u2(xor_stream, 0xCE4B);
  fn_bb_u2(xor_stream, 0x0203);
  fn_bb_u2(xor_stream, 14);
  fn_bb_u2(xor_stream, 0);
  fn_bb_u2(xor_stream, 0);
  fn_bb_u2(xor_stream, 0);
  fn_bb_f8(xor_stream, 1.0);
  fn_bb_u2(xor_stream, 0x000A);
  fn_bb_u2(xor_stream, 0);
  std::vector<std::byte> vec_xor{xor_stream.vec};
  const auto res_xor_empty{cppxls::core::decrypt_workbook_stream(
      vec_xor, std::optional<std::u16string_view>{std::u16string_view{}})};
  if (res_xor_empty ||
      res_xor_empty.error().u1_code != cppxls::core::ErrorCode::kInvalid) {
    std::println("empty xor password not rejected as invalid (ok={})",
                 res_xor_empty.has_value());
    return 1;
  }
  const auto res_xor_save{cppxls::core::encrypt_workbook_stream(
      vec_xor, u"pw")};
  if (res_xor_save ||
      res_xor_save.error().u1_code !=
          cppxls::core::ErrorCode::kUnsupportedEncryption) {
    std::println("xor save not rejected (ok={})", res_xor_save.has_value());
    return 1;
  }
  return 0;
}

auto case_xor_even_password() -> int {
  const std::u16string str16_pw{u"pw"};
  ByteBuilder xor_stream;
  fn_bb_u2(xor_stream, 0x0809);
  fn_bb_u2(xor_stream, 4);
  fn_bb_u2(xor_stream, 0x0600);
  fn_bb_u2(xor_stream, 0x0005);
  const std::uint16_t ku2_verify{static_cast<std::uint16_t>(
      cppxls::core::xor_verify_word(str16_pw) ^ 0xCE4B)};
  fn_bb_u2(xor_stream, 0x002F);
  fn_bb_u2(xor_stream, 6);
  fn_bb_u2(xor_stream, 0x0000);
  fn_bb_u2(xor_stream, 0x0000);
  fn_bb_u2(xor_stream, ku2_verify);
  fn_bb_u2(xor_stream, 0x0203);
  fn_bb_u2(xor_stream, 14);
  fn_bb_u2(xor_stream, 0);
  fn_bb_u2(xor_stream, 0);
  fn_bb_u2(xor_stream, 0);
  fn_bb_f8(xor_stream, 1.0);
  fn_bb_u2(xor_stream, 0x000A);
  fn_bb_u2(xor_stream, 0);
  std::vector<std::byte> vec_xor{xor_stream.vec};
  const auto res_dec{cppxls::core::decrypt_workbook_stream(
      vec_xor, std::optional<std::u16string_view>{std::u16string_view{str16_pw}})};
  if (!res_dec) {
    std::println("even xor password rejected: {}",
                 res_dec.error().str_message);
    return 1;
  }
  return 0;
}

auto case_rc4_salt_clamp() -> int {
  std::vector<std::byte> vec_pw;
  for (const char16_t ch16 : std::u16string{u"salt"}) {
    vec_pw.push_back(static_cast<std::byte>(ch16 & 0xFF));
    vec_pw.push_back(static_cast<std::byte>(ch16 >> 8));
  }
  std::vector<std::byte> vec_salt16(16, std::byte{0xAB});
  std::vector<std::byte> vec_salt17{vec_salt16};
  vec_salt17.push_back(std::byte{0xCD});
  const std::array<std::byte, 16> karr_a{
      cppxls::core::rc4_block_key(vec_pw, vec_salt16, 3)};
  const std::array<std::byte, 16> karr_b{
      cppxls::core::rc4_block_key(vec_pw, vec_salt17, 3)};
  if (karr_a != karr_b) {
    std::println("oversized salt not clamped");
    return 1;
  }
  return 0;
}

auto case_formula_long_chain() -> int {
  std::string str_deep;
  for (std::size_t st_i{0}; st_i < 5000; ++st_i) {
    str_deep += "1+";
  }
  str_deep += "1";
  const auto res_deep{cppxls::formula::encode_rpn(str_deep)};
  if (res_deep || res_deep.error().u1_code != cppxls::core::ErrorCode::kInvalid) {
    std::println("accepted overlong chain (ok={})", res_deep.has_value());
    return 1;
  }
  std::string str_wide;
  for (std::size_t st_i{0}; st_i < 4095; ++st_i) {
    str_wide += "1+";
  }
  str_wide += "1";
  const auto res_wide{cppxls::formula::encode_rpn(str_wide)};
  if (res_wide || res_wide.error().u1_code != cppxls::core::ErrorCode::kInvalid) {
    std::println("accepted oversized rgce (ok={})", res_wide.has_value());
    return 1;
  }
  std::string str_ok;
  for (std::size_t st_i{0}; st_i < 2000; ++st_i) {
    str_ok += "1+";
  }
  str_ok += "1";
  const auto res_ok{cppxls::formula::encode_rpn(str_ok)};
  if (!res_ok) {
    std::println("rejected wide chain: {}", res_ok.error().str_message);
    return 1;
  }
  struct ChainForm {
    std::string_view str_name{};
    std::string_view str_head{};
    std::string_view str_unit{};
    std::string_view str_tail{};
  };
  constexpr std::array<ChainForm, 7> karr_chain{{
      {"concat", "", "1&", "1"},
      {"product", "", "1*", "1"},
      {"power", "", "1^", "1"},
      {"equal", "", "1=", "1"},
      {"union", "(", "1,", "1)"},
      {"range", "A1", ":A1", ""},
      {"divide", "", "1/", "1"}}};
  for (const auto& [kstr_name, kstr_head, kstr_unit, kstr_tail] : karr_chain) {
    const std::size_t kst_count{
        (8191 - kstr_head.size() - kstr_tail.size()) / kstr_unit.size()};
    std::string str_f{kstr_head};
    for (std::size_t st_i{0}; st_i < kst_count; ++st_i) {
      str_f += kstr_unit;
    }
    str_f += kstr_tail;
    const auto res{cppxls::formula::encode_rpn(str_f)};
    if (res ||
        res.error().u1_code != cppxls::core::ErrorCode::kInvalid ||
        res.error().str_message != "formula rgce too long") {
      std::println("{} chain ({} terms): {}", kstr_name, kst_count + 1,
                   res ? std::string{"accepted"} : res.error().str_message);
      return 1;
    }
  }
  return 0;
}

auto case_formula_percent_depth() -> int {
  const auto fn_pct{[](std::size_t st_n) { return std::string(st_n, '%'); }};
  const auto fn_accept{
      [](std::string_view str_tag, std::string_view str_f) -> bool {
        const auto res{cppxls::formula::encode_rpn(str_f)};
        if (!res) {
          std::println("{}: rejected: {}", str_tag, res.error().str_message);
          return false;
        }
        return true;
      }};
  const auto fn_reject{
      [](std::string_view str_tag, std::string_view str_f) -> bool {
        const auto res{cppxls::formula::encode_rpn(str_f)};
        if (res || res.error().u1_code != cppxls::core::ErrorCode::kInvalid ||
            res.error().str_message != "formula nesting too deep") {
          std::println("{}: percent chain not stopped by depth guard ({})",
                       str_tag,
                       res ? std::string{"accepted"}
                           : res.error().str_message);
          return false;
        }
        return true;
      }};
  const auto fn_roundtrip{
      [](std::string_view str_tag, std::string_view str_f) -> bool {
        const auto res{cppxls::formula::encode_rpn(str_f)};
        if (!res) {
          std::println("{}: rejected: {}", str_tag, res.error().str_message);
          return false;
        }
        const auto o_dec{cppxls::formula::decode_rpn(*res, 0, 0, false)};
        if (!o_dec || o_dec->str_formula != str_f) {
          std::println("{}: roundtrip wrong: {}", str_tag,
                       o_dec ? o_dec->str_formula : std::string{"failed"});
          return false;
        }
        const auto res_enc2{cppxls::formula::encode_rpn(o_dec->str_formula)};
        if (!res_enc2 || *res_enc2 != *res) {
          std::println("{}: re-encode differs", str_tag);
          return false;
        }
        return true;
      }};
  const auto fn_nested{
      [](std::size_t st_paren, std::size_t st_inner, std::size_t st_outer) {
        return std::string(st_paren, '(') + "1" +
               std::string(st_inner, '%') + std::string(st_paren, ')') +
               std::string(st_outer, '%');
      }};
  const auto fn_amplified{[](std::size_t st_paren) {
    std::string str_f{std::string(st_paren, '(') + "1"};
    std::size_t st_len{st_paren + 1};
    for (std::size_t st_i{st_paren}; st_i-- > 0;) {
      const std::size_t kst_chain{124 - 2 * st_i};
      str_f += std::string(kst_chain, '%');
      str_f += ")";
      st_len += kst_chain + 1;
    }
    std::string str_adds;
    for (std::size_t st_left{8191 - st_len}; st_left >= 2; st_left -= 2) {
      str_adds += "+1";
    }
    str_f.insert(st_paren + 1, str_adds);
    return str_f;
  }};
  bool b_ok{true};
  b_ok = fn_reject("entry limit", "1" + fn_pct(8191)) && b_ok;
  const std::string str_limit{"1" + fn_pct(126)};
  b_ok = fn_roundtrip("top limit", str_limit) && b_ok;
  const auto res_limit{cppxls::formula::encode_rpn(str_limit)};
  if (!res_limit || res_limit->size() != 129) {
    std::println("top limit bytes {} want 129",
                 res_limit ? res_limit->size() : 0);
    b_ok = false;
  }
  b_ok = fn_reject("top over", "1" + fn_pct(127)) && b_ok;
  b_ok = fn_roundtrip("nested share", fn_nested(10, 106, 10)) && b_ok;
  b_ok = fn_reject("nested share over", fn_nested(10, 106, 11)) && b_ok;
  b_ok = fn_reject("nested inner over", fn_nested(10, 107, 0)) && b_ok;
  std::string str_spread;
  for (std::size_t st_i{0}; st_i < 200; ++st_i) {
    str_spread += "A1%+";
  }
  str_spread += "A1%";
  b_ok = fn_roundtrip("spread percent", str_spread) && b_ok;
  constexpr std::array<std::pair<std::string_view, std::size_t>, 19> karr_host{{
      {"1", 126},
      {"(1)", 125},
      {"((1))", 124},
      {"((1%))", 123},
      {"(-1)", 124},
      {"(+1)", 124},
      {"(1+1%)", 124},
      {"(1-1%)", 124},
      {"(1*1%)", 124},
      {"(1/1%)", 124},
      {"(1^1%)", 124},
      {"(1&1%)", 124},
      {"(1=1%)", 124},
      {"(1<1%)", 124},
      {"(1,1%)", 124},
      {"(1%+1)", 124},
      {"SUM(1%)", 124},
      {"TRUE()", 125},
      {"A1:B2:C3", 126}}};
  for (const auto& [kstr_host, kst_max] : karr_host) {
    b_ok = fn_accept(kstr_host,
                     std::string{kstr_host} + std::string(kst_max, '%')) &&
           b_ok;
    b_ok = fn_reject(
               kstr_host,
               std::string{kstr_host} + std::string(kst_max + 1, '%')) &&
           b_ok;
  }
  std::string str_deepest{str_limit};
  for (std::size_t st_i{0}; st_i < 4030; ++st_i) {
    str_deepest += "+1";
  }
  const auto res_deepest{cppxls::formula::encode_rpn(str_deepest)};
  if (res_deepest ||
      res_deepest.error().u1_code != cppxls::core::ErrorCode::kInvalid ||
      res_deepest.error().str_message != "formula rgce too long") {
    std::println("deepest legal chain: {}",
                 res_deepest ? std::string{"accepted"}
                             : res_deepest.error().str_message);
    b_ok = false;
  }
  b_ok = fn_reject("amplified nest", fn_amplified(20)) && b_ok;
  const auto fn_deep{[](std::size_t st_paren, std::size_t st_adds,
                        std::size_t st_pct) {
    std::string str_f{std::string(st_paren, '(') + "1"};
    for (std::size_t st_i{0}; st_i < st_adds; ++st_i) {
      str_f += "+1";
    }
    str_f += std::string(st_pct, '%');
    str_f += std::string(st_paren, ')');
    return str_f;
  }};
  b_ok = fn_reject("deep paren cap", fn_deep(63, 4000, 1)) && b_ok;
  b_ok = fn_reject("deep paren over", fn_deep(38, 2000, 51)) && b_ok;
  b_ok = fn_roundtrip("deep paren ok", fn_deep(38, 2000, 50)) && b_ok;
  const auto fn_wb{[](std::string str_formula) -> cppxls::xls::WriteWorkbook {
    cppxls::xls::WriteWorkbook wb_one{};
    cppxls::xls::WriteSheet sheet_one{};
    sheet_one.str_name = "S";
    sheet_one.vec_cells = {cppxls::xls::WriteCell{
        .u4_row = 0, .u4_col = 0, .opt_formula = std::move(str_formula),
        .fp8_value = 0.0}};
    wb_one.vec_sheets = {std::move(sheet_one)};
    return wb_one;
  }};
  constexpr std::array<std::string_view, 2> karr_mode_names{"full", "fast"};
  for (std::size_t st_m{0}; st_m < karr_mode_names.size(); ++st_m) {
    const cppxls::xls::SaveMode e_mode{
        st_m == 0 ? cppxls::xls::SaveMode::eFull
                  : cppxls::xls::SaveMode::eFastWrite};
    const std::string_view str_mode{karr_mode_names[st_m]};
    const auto res_over{cppxls::xls::write_workbook_bytes(
        fn_wb("=1" + fn_pct(127)), e_mode)};
    if (res_over ||
        res_over.error().u1_code != cppxls::core::ErrorCode::kInvalid ||
        res_over.error().str_message != "formula nesting too deep") {
      std::println("mode {}: over-limit percent chain not stopped ({})",
                   str_mode,
                   res_over ? std::string{"accepted"}
                            : res_over.error().str_message);
      b_ok = false;
    }
    const auto res_ok{cppxls::xls::write_workbook_bytes(
        fn_wb("=" + str_limit), e_mode)};
    if (!res_ok) {
      std::println("mode {}: limit percent chain rejected: {}", str_mode,
                   res_ok.error().str_message);
      b_ok = false;
      continue;
    }
    auto res_wb_back{open_wb(*res_ok)};
    if (!res_wb_back) {
      return 1;
    }
    const cppxls::core::Workbook wb_back{std::move(*res_wb_back)};
    auto res_ws{cppxls::xls::parse_worksheet(wb_back, 0)};
    const cppxls::core::Cell* p_cell{
        res_ws ? sheet_cell(*res_ws, 0, 0) : nullptr};
    if (p_cell == nullptr || !p_cell->opt_formula ||
        *p_cell->opt_formula != str_limit) {
      std::println("mode {}: limit percent chain roundtrip wrong: {}",
                   str_mode,
                   p_cell && p_cell->opt_formula ? p_cell->opt_formula->size()
                                                 : std::size_t{0});
      b_ok = false;
    }
  }
  return b_ok ? 0 : 1;
}

auto case_formula_deep_syntax_error() -> int {
  const auto fn_fill{
      [](std::size_t st_paren, std::string_view str_mid,
         std::string_view str_tail) {
    std::string str_f{std::string(st_paren, '(') + "1"};
    const std::size_t kst_room{
        8191 - st_paren - 1 - str_mid.size() - str_tail.size()};
    for (std::size_t st_i{0}; st_i < kst_room / 2; ++st_i) {
      str_f += "+1";
    }
    str_f += str_mid;
    str_f += str_tail;
    return str_f;
  }};
  const auto fn_expect{
      [](std::string_view str_tag, std::string_view str_f,
         std::string_view str_msg) -> bool {
    const auto res{cppxls::formula::encode_rpn(str_f)};
    if (res || res.error().u1_code != cppxls::core::ErrorCode::kInvalid ||
        res.error().str_message != str_msg) {
      std::println("{} (len {}): {} (want {})", str_tag, str_f.size(),
                   res ? std::string{"accepted"} : res.error().str_message,
                   str_msg);
      return false;
    }
    return true;
  }};
  constexpr std::string_view kstr_deep{"formula nesting too deep"};
  constexpr std::string_view kstr_rgce{"formula rgce too long"};
  constexpr std::size_t kst_guard{64};
  bool b_ok{true};
  for (const std::size_t kst_paren : std::array<std::size_t, 13>{
           1, 16, 17, 18, 19, 30, 50, 61, 62, 63, 64, 100, 4000}) {
    b_ok = fn_expect("unclosed", fn_fill(kst_paren, "", ""),
                     kst_paren >= kst_guard
                         ? kstr_deep
                         : std::string_view{"formula right paren missing"}) &&
           b_ok;
  }
  for (const std::size_t kst_paren : std::array<std::size_t, 14>{
           0, 1, 16, 17, 18, 19, 30, 50, 61, 62, 63, 64, 100, 4000}) {
    const bool b_guard{kst_paren >= kst_guard};
    b_ok = fn_expect("dangling operator", fn_fill(kst_paren, "", "+"),
                     b_guard ? kstr_deep
                             : std::string_view{"formula token unexpected"}) &&
           b_ok;
    b_ok = fn_expect("closed",
                     fn_fill(kst_paren, "", std::string(kst_paren, ')')),
                     b_guard ? kstr_deep : kstr_rgce) &&
           b_ok;
  }
  constexpr std::array<std::pair<std::string_view, std::string_view>, 7>
      karr_tail{{
          {"+FOO(1)", "formula function unknown: FOO"},
          {"+foo", "formula identifier unknown: FOO"},
          {"+B2:A1", "formula range inverted"},
          {"+SUM(1", "formula call right paren missing"},
          {"+LEN()", "formula function arg count: LEN"},
          {"+A65537", "formula identifier unknown: A65537"},
          {"+ROUND(1)", "formula function arg count: ROUND"}}};
  for (const std::size_t kst_paren : std::array<std::size_t, 10>{
           1, 16, 17, 18, 30, 50, 58, 60, 61, 62}) {
    for (const auto& [kstr_mid, kstr_msg] : karr_tail) {
      b_ok = fn_expect(kstr_mid, fn_fill(kst_paren, kstr_mid, ""), kstr_msg) &&
             b_ok;
    }
    b_ok = fn_expect("trailing paren",
                     fn_fill(kst_paren, "", std::string(kst_paren + 1, ')')),
                     "formula trailing input") &&
           b_ok;
    b_ok = fn_expect("percent cap deferred",
                     fn_fill(kst_paren, "+1%%%", std::string(kst_paren, ')')),
                     kst_paren >= 62 ? kstr_deep : kstr_rgce) &&
           b_ok;
  }
  for (const auto& [kstr_mid, kstr_msg] : karr_tail) {
    if (kstr_mid == "+SUM(1" || kstr_mid == "+ROUND(1)") {
      continue;
    }
    b_ok = fn_expect(kstr_mid, fn_fill(63, kstr_mid, ""), kstr_msg) && b_ok;
  }
  for (const std::size_t kst_paren : std::array<std::size_t, 11>{
           0, 17, 18, 30, 50, 58, 59, 60, 61, 62, 63}) {
    const std::size_t kst_over{kst_guard - kst_paren};
    b_ok = fn_expect("guard after chain",
                     fn_fill(kst_paren,
                             "+" + std::string(kst_over, '(') + "1", ""),
                     kstr_deep) &&
           b_ok;
    const std::size_t kst_fit{kst_over - 1};
    b_ok = fn_expect("full nesting after chain",
                     fn_fill(kst_paren,
                             "+" + std::string(kst_fit, '(') + "1" +
                                 std::string(kst_fit, ')'),
                             std::string(kst_paren, ')')),
                     kstr_rgce) &&
           b_ok;
  }
  const auto res_ok{cppxls::formula::encode_rpn(std::string(63, '(') + "1+1" +
                                                std::string(63, ')'))};
  if (!res_ok) {
    std::println("valid deep formula rejected: {}",
                 res_ok.error().str_message);
    b_ok = false;
  }
  return b_ok ? 0 : 1;
}

auto case_formula_rel_flags() -> int {
  ByteBuilder ref_mixed;
  fn_bb_u1(ref_mixed, 0x2C);
  fn_bb_u2(ref_mixed, 3);
  fn_bb_u2(ref_mixed, 0x8002);
  const auto o_mixed{
      cppxls::formula::decode_rpn(fn_bb_take(ref_mixed), 10, 10, false)};
  if (!o_mixed || o_mixed->str_formula != "$C14") {
    std::println("ref mixed [{}]",
                 o_mixed ? o_mixed->str_formula : std::string{"failed"});
    return 1;
  }
  ByteBuilder ref_abs;
  fn_bb_u1(ref_abs, 0x2C);
  fn_bb_u2(ref_abs, 3);
  fn_bb_u2(ref_abs, 0x0002);
  const auto o_abs{
      cppxls::formula::decode_rpn(fn_bb_take(ref_abs), 10, 10, false)};
  if (!o_abs || o_abs->str_formula != "$C$4") {
    std::println("ref abs [{}]",
                 o_abs ? o_abs->str_formula : std::string{"failed"});
    return 1;
  }
  ByteBuilder ref_rel;
  fn_bb_u1(ref_rel, 0x2C);
  fn_bb_u2(ref_rel, 3);
  fn_bb_u2(ref_rel, 0xC002);
  const auto o_rel{
      cppxls::formula::decode_rpn(fn_bb_take(ref_rel), 10, 10, false)};
  if (!o_rel || o_rel->str_formula != "M14") {
    std::println("ref rel [{}]",
                 o_rel ? o_rel->str_formula : std::string{"failed"});
    return 1;
  }
  ByteBuilder ref_wrap;
  fn_bb_u1(ref_wrap, 0x2C);
  fn_bb_u2(ref_wrap, 0xFFFF);
  fn_bb_u2(ref_wrap, 0xC000);
  const auto o_wrap{
      cppxls::formula::decode_rpn(fn_bb_take(ref_wrap), 0, 0, false)};
  if (!o_wrap || o_wrap->str_formula != "A65536") {
    std::println("ref wrap [{}]",
                 o_wrap ? o_wrap->str_formula : std::string{"failed"});
    return 1;
  }
  ByteBuilder area_mixed;
  fn_bb_u1(area_mixed, 0x2D);
  fn_bb_u2(area_mixed, 0);
  fn_bb_u2(area_mixed, 2);
  fn_bb_u2(area_mixed, 0x8002);
  fn_bb_u2(area_mixed, 0xC004);
  const auto o_area{
      cppxls::formula::decode_rpn(fn_bb_take(area_mixed), 10, 10, false)};
  if (!o_area || o_area->str_formula != "$C11:O13") {
    std::println("area mixed [{}]",
                 o_area ? o_area->str_formula : std::string{"failed"});
    return 1;
  }
  const auto res_enc{cppxls::formula::encode_rpn("$C14")};
  if (!res_enc) {
    std::println("encode $C14 failed: {}", res_enc.error().str_message);
    return 1;
  }
  const auto o_rt{cppxls::formula::decode_rpn(*res_enc, 5, 5, false)};
  if (!o_rt || o_rt->str_formula != "$C14") {
    std::println("ref roundtrip [{}]",
                 o_rt ? o_rt->str_formula : std::string{"failed"});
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

auto case_write_formula_nan() -> int {
  const double kfp8_nan{
      std::bit_cast<double>(std::uint64_t{0xFFFF000000000001})};
  cppxls::xls::WriteWorkbook wb;
  cppxls::xls::WriteSheet sheet;
  sheet.str_name = "S";
  sheet.vec_cells.push_back(cppxls::xls::WriteCell{
      .u4_row = 0, .u4_col = 0, .opt_formula = std::string{"=1"},
      .fp8_value = kfp8_nan});
  wb.vec_sheets.push_back(std::move(sheet));
  auto res{cppxls::xls::write_workbook_bytes(wb)};
  if (!res) {
    std::println("write failed: {}", res.error().str_message);
    return 1;
  }
  const auto res_wb{cppxls::xls::open_workbook_buffer(*res)};
  if (!res_wb) {
    std::println("open failed: {}", res_wb.error().str_message);
    return 1;
  }
  auto res_ws{cppxls::xls::parse_worksheet(*res_wb, 0)};
  if (!res_ws) {
    std::println("parse failed: {}", res_ws.error().str_message);
    return 1;
  }
  const cppxls::core::Cell* p{sheet_cell(*res_ws, 0, 0)};
  if (p == nullptr || p->e_id != cppxls::core::Record::kFormula ||
      p->opt_str || p->b_bool || p->b_err || !std::isnan(p->fp8_value)) {
    std::println("nan formula roundtrip lost");
    return 1;
  }
  return 0;
}

auto case_label_continue() -> int {
  ByteBuilder label;
  fn_bb_u2(label, 0);
  fn_bb_u2(label, 0);
  fn_bb_u2(label, 0x000F);
  fn_bb_u2(label, 6);
  fn_bb_u1(label, 0x01);
  fn_bb_utf16(label, u"ABC");
  ByteBuilder cont;
  fn_bb_u1(cont, 0x01);
  fn_bb_utf16(cont, u"DEF");
  const std::vector<std::byte> vec_stream{globals_then(join(
      {bof_sheet(), rec(0x0204, fn_bb_take(label)),
       rec(0x003C, fn_bb_take(cont)), eof_rec()}))};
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
  if (p == nullptr || !p->opt_str || *p->opt_str != "ABCDEF") {
    std::println("label continue [{}]",
                 p && p->opt_str ? *p->opt_str : std::string{"missing"});
    return 1;
  }
  return 0;
}

auto case_string_continue() -> int {
  const auto fn_formula{[]() -> std::vector<std::byte> {
    ByteBuilder f;
    fn_bb_u2(f, 0);
    fn_bb_u2(f, 0);
    fn_bb_u2(f, 0);
    fn_bb_u1(f, 0);
    fn_bb_u1(f, 0);
    fn_bb_u1(f, 0);
    fn_bb_u1(f, 0);
    fn_bb_u1(f, 0);
    fn_bb_u1(f, 0);
    fn_bb_u1(f, 0xFF);
    fn_bb_u1(f, 0xFF);
    fn_bb_u2(f, 0);
    fn_bb_u4(f, 0);
    fn_bb_u2(f, 0);
    return fn_bb_take(f);
  }};
  ByteBuilder str8;
  fn_bb_u2(str8, 6);
  fn_bb_u1(str8, 0x01);
  fn_bb_utf16(str8, u"ABC");
  ByteBuilder cont8;
  fn_bb_u1(cont8, 0x01);
  fn_bb_utf16(cont8, u"DEF");
  const std::vector<std::byte> vec_stream8{globals_then(join(
      {bof_sheet(), rec(0x0006, fn_formula()), rec(0x0207, fn_bb_take(str8)),
       rec(0x003C, fn_bb_take(cont8)), eof_rec()}))};
  auto res_wb8{open_wb(make_ole(vec_stream8, default_spec()))};
  if (!res_wb8) {
    return 1;
  }
  const cppxls::core::Workbook wb8{std::move(*res_wb8)};
  auto res8{cppxls::xls::parse_worksheet(wb8, 0)};
  if (!res8) {
    std::println("parse failed: {}", res8.error().str_message);
    return 1;
  }
  const cppxls::core::Cell* p8{sheet_cell(*res8, 0, 0)};
  if (p8 == nullptr || !p8->opt_str || *p8->opt_str != "ABCDEF") {
    std::println("string continue [{}]",
                 p8 && p8->opt_str ? *p8->opt_str : std::string{"missing"});
    return 1;
  }
  ByteBuilder str_cut;
  fn_bb_u2(str_cut, 6);
  fn_bb_u1(str_cut, 0x01);
  fn_bb_utf16(str_cut, u"ABC");
  const std::vector<std::byte> vec_stream_cut{globals_then(join(
      {bof_sheet(), rec(0x0006, fn_formula()),
       rec(0x0207, fn_bb_take(str_cut)), eof_rec()}))};
  auto res_wb_cut{open_wb(make_ole(vec_stream_cut, default_spec()))};
  if (!res_wb_cut) {
    return 1;
  }
  const cppxls::core::Workbook wb_cut{std::move(*res_wb_cut)};
  auto res_cut{cppxls::xls::parse_worksheet(wb_cut, 0)};
  if (!res_cut) {
    std::println("parse cut failed: {}", res_cut.error().str_message);
    return 1;
  }
  const cppxls::core::Cell* p_cut{sheet_cell(*res_cut, 0, 0)};
  if (p_cut == nullptr || !p_cut->opt_str || !p_cut->opt_str->empty()) {
    std::println("string cut [{}]",
                 p_cut && p_cut->opt_str ? *p_cut->opt_str
                                         : std::string{"missing"});
    return 1;
  }
  ByteBuilder bof5g;
  fn_bb_u2(bof5g, 0x0500);
  fn_bb_u2(bof5g, 0x0005);
  ByteBuilder bof5s;
  fn_bb_u2(bof5s, 0x0500);
  fn_bb_u2(bof5s, 0x0010);
  ByteBuilder str5;
  fn_bb_u2(str5, 4);
  fn_bb_raw(str5, "AB");
  ByteBuilder cont5;
  fn_bb_raw(cont5, "CD");
  const std::uint32_t ku4_pos{25};
  const std::vector<std::byte> vec_stream5{join(
      {rec(0x0809, fn_bb_take(bof5g)), boundsheet(ku4_pos), eof_rec(),
       rec(0x0809, fn_bb_take(bof5s)), rec(0x0006, fn_formula()),
       rec(0x0207, fn_bb_take(str5)), rec(0x003C, fn_bb_take(cont5)), eof_rec(),
       pad_rec(kStPad)})};
  auto res_wb5{open_wb(make_ole(vec_stream5, default_spec()))};
  if (!res_wb5) {
    return 1;
  }
  const cppxls::core::Workbook wb5{std::move(*res_wb5)};
  auto res5{cppxls::xls::parse_worksheet(wb5, 0)};
  if (!res5) {
    std::println("parse biff5 failed: {}", res5.error().str_message);
    return 1;
  }
  const cppxls::core::Cell* p5{sheet_cell(*res5, 0, 0)};
  if (p5 == nullptr || !p5->opt_str || *p5->opt_str != "ABCD") {
    std::println("string continue biff5 [{}]",
                 p5 && p5->opt_str ? *p5->opt_str : std::string{"missing"});
    return 1;
  }
  return 0;
}

auto case_fs_atomic_write() -> int {
  const std::filesystem::path pth{"fs_atomic_case.tmp"};
  std::error_code ec_remove{};
  std::filesystem::remove(pth, ec_remove);
  const std::vector<std::byte> vec_a{std::byte{1}, std::byte{2}};
  auto res_a{cppxls::core::write_file_bytes(pth, vec_a)};
  if (!res_a) {
    std::println("first write failed: {}", res_a.error().str_message);
    return 1;
  }
  const std::vector<std::byte> vec_b{std::byte{9}};
  auto res_b{cppxls::core::write_file_bytes(pth, vec_b)};
  if (!res_b) {
    std::println("overwrite failed: {}", res_b.error().str_message);
    return 1;
  }
  const auto res_read{cppxls::core::read_file_bytes(pth)};
  if (!res_read || *res_read != vec_b) {
    std::println("replaced content wrong");
    return 1;
  }
  std::filesystem::remove(pth, ec_remove);
  std::filesystem::directory_iterator it_dir{"."};
  for (const auto& entry : it_dir) {
    const std::string str_name{entry.path().filename().string()};
    if (str_name.starts_with("fs_atomic_case.") && str_name.ends_with(".tmp")) {
      std::println("temp file left behind: {}", str_name);
      return 1;
    }
  }
  return 0;
}

auto case_formula_attr_choose() -> int {
  ByteBuilder rgce;
  fn_bb_u1(rgce, 0x1E);
  fn_bb_u2(rgce, 1);
  fn_bb_u1(rgce, 0x19);
  fn_bb_u1(rgce, 0x04);
  fn_bb_u2(rgce, 2);
  fn_bb_u2(rgce, 13);
  fn_bb_u2(rgce, 23);
  fn_bb_u2(rgce, 33);
  fn_bb_u1(rgce, 0x44);
  fn_bb_u2(rgce, 0);
  fn_bb_u2(rgce, 0xC000);
  fn_bb_u1(rgce, 0x44);
  fn_bb_u2(rgce, 1);
  fn_bb_u2(rgce, 0xC001);
  fn_bb_u1(rgce, 0x42);
  fn_bb_u1(rgce, 3);
  fn_bb_u2(rgce, 100);
  const std::vector<std::byte> vec_full{rgce.vec};
  const auto o_dec{cppxls::formula::decode_rpn(fn_bb_take(rgce), 4, 4, false)};
  if (!o_dec || o_dec->str_formula != "CHOOSE(1,A1,B2)") {
    std::println("choose decode [{}]",
                 o_dec ? o_dec->str_formula : std::string{"failed"});
    return 1;
  }
  std::vector<std::byte> vec_cut{vec_full};
  vec_cut.resize(vec_cut.size() - 2);
  if (cppxls::formula::decode_rpn(vec_cut, 4, 4, false)) {
    std::println("truncated choose accepted");
    return 1;
  }
  return 0;
}

auto case_formula_ptg_space() -> int {
  ByteBuilder rgce_sum;
  fn_bb_u1(rgce_sum, 0x18);
  fn_bb_u1(rgce_sum, 0x28);
  fn_bb_u1(rgce_sum, 1);
  fn_bb_u1(rgce_sum, 0x1E);
  fn_bb_u2(rgce_sum, 1);
  fn_bb_u1(rgce_sum, 0x42);
  fn_bb_u1(rgce_sum, 1);
  fn_bb_u2(rgce_sum, 4);
  const auto o_sum{
      cppxls::formula::decode_rpn(fn_bb_take(rgce_sum), 0, 0, false)};
  if (!o_sum || o_sum->str_formula != "SUM(1)") {
    std::println("space sum [{}]",
                 o_sum ? o_sum->str_formula : std::string{"failed"});
    return 1;
  }
  ByteBuilder rgce_add;
  fn_bb_u1(rgce_add, 0x1E);
  fn_bb_u2(rgce_add, 1);
  fn_bb_u1(rgce_add, 0x18);
  fn_bb_u1(rgce_add, 0x21);
  fn_bb_u1(rgce_add, 1);
  fn_bb_u1(rgce_add, 0x1E);
  fn_bb_u2(rgce_add, 2);
  fn_bb_u1(rgce_add, 0x03);
  const auto o_add{
      cppxls::formula::decode_rpn(fn_bb_take(rgce_add), 0, 0, false)};
  if (!o_add || o_add->str_formula != "1+2") {
    std::println("space add [{}]",
                 o_add ? o_add->str_formula : std::string{"failed"});
    return 1;
  }
  return 0;
}

auto case_formula_array_const() -> int {
  ByteBuilder rgce;
  fn_bb_u1(rgce, 0x40);
  for (int i{0}; i < 7; ++i) {
    fn_bb_u1(rgce, 0);
  }
  ByteBuilder extra;
  fn_bb_u1(extra, 1);
  fn_bb_u2(extra, 1);
  fn_bb_u1(extra, 0x01);
  fn_bb_f8(extra, 1.0);
  fn_bb_u1(extra, 0x01);
  fn_bb_f8(extra, 2.5);
  fn_bb_u1(extra, 0x04);
  fn_bb_u1(extra, 1);
  fn_bb_u1(extra, 0);
  fn_bb_u1(extra, 0);
  fn_bb_u1(extra, 0);
  fn_bb_u1(extra, 0);
  fn_bb_u1(extra, 0);
  fn_bb_u1(extra, 0);
  fn_bb_u1(extra, 0);
  fn_bb_u1(extra, 0x10);
  fn_bb_u2(extra, 7);
  fn_bb_u1(extra, 0);
  fn_bb_u1(extra, 0);
  fn_bb_u1(extra, 0);
  fn_bb_u1(extra, 0);
  fn_bb_u1(extra, 0);
  fn_bb_u1(extra, 0);
  const auto o_arr{cppxls::formula::decode_rpn(fn_bb_take(rgce), 0, 0, false,
                                               fn_bb_take(extra))};
  if (!o_arr || o_arr->str_formula != "{1,2.5;TRUE,#DIV/0!}") {
    std::println("array decode [{}]",
                 o_arr ? o_arr->str_formula : std::string{"failed"});
    return 1;
  }
  ByteBuilder rgce2;
  fn_bb_u1(rgce2, 0x40);
  for (int i{0}; i < 7; ++i) {
    fn_bb_u1(rgce2, 0);
  }
  ByteBuilder extra2;
  fn_bb_u1(extra2, 1);
  fn_bb_u2(extra2, 0);
  fn_bb_u1(extra2, 0x00);
  fn_bb_u1(extra2, 0);
  fn_bb_u1(extra2, 0);
  fn_bb_u1(extra2, 0);
  fn_bb_u1(extra2, 0);
  fn_bb_u1(extra2, 0);
  fn_bb_u1(extra2, 0);
  fn_bb_u1(extra2, 0);
  fn_bb_u1(extra2, 0);
  fn_bb_u1(extra2, 0x02);
  fn_bb_u2(extra2, 1);
  fn_bb_u1(extra2, 0x00);
  fn_bb_u1(extra2, 'a');
  const auto o_arr2{cppxls::formula::decode_rpn(fn_bb_take(rgce2), 0, 0, false,
                                                fn_bb_take(extra2))};
  if (!o_arr2 || o_arr2->str_formula != "{,\"a\"}") {
    std::println("array decode 2 [{}]",
                 o_arr2 ? o_arr2->str_formula : std::string{"failed"});
    return 1;
  }
  ByteBuilder rgce3;
  fn_bb_u1(rgce3, 0x40);
  for (int i{0}; i < 7; ++i) {
    fn_bb_u1(rgce3, 0);
  }
  if (cppxls::formula::decode_rpn(fn_bb_take(rgce3), 0, 0, false)) {
    std::println("array without extra accepted");
    return 1;
  }
  return 0;
}

auto case_formula_roundtrip_gaps() -> int {
  for (const std::string_view kstr :
       {"IF(A1,,B2)", "IF(A1,)", "IF(,A1)", "A1:B2:C3",
        "SUM(A1:B2:C3,,5)"}) {
    const auto res_enc{cppxls::formula::encode_rpn(kstr)};
    if (!res_enc) {
      std::println("encode failed: {} ({})", kstr,
                   res_enc.error().str_message);
      return 1;
    }
    const auto o_dec{cppxls::formula::decode_rpn(*res_enc, 0, 0, false)};
    if (!o_dec || o_dec->str_formula != kstr) {
      std::println("decode {}: got {}", kstr,
                   o_dec ? o_dec->str_formula : std::string{"failed"});
      return 1;
    }
    const auto res_enc2{cppxls::formula::encode_rpn(o_dec->str_formula)};
    if (!res_enc2 || *res_enc2 != *res_enc) {
      std::println("re-encode differs: {}", kstr);
      return 1;
    }
  }
  return 0;
}

auto case_formula_nonfinite() -> int {
  ByteBuilder rgce_nan;
  fn_bb_u1(rgce_nan, 0x1F);
  fn_bb_f8(rgce_nan, std::numeric_limits<double>::quiet_NaN());
  if (cppxls::formula::decode_rpn(fn_bb_take(rgce_nan), 0, 0, false)) {
    std::println("nan ptgNum accepted");
    return 1;
  }
  ByteBuilder rgce_inf;
  fn_bb_u1(rgce_inf, 0x1F);
  fn_bb_f8(rgce_inf, std::numeric_limits<double>::infinity());
  if (cppxls::formula::decode_rpn(fn_bb_take(rgce_inf), 0, 0, false)) {
    std::println("inf ptgNum accepted");
    return 1;
  }
  ByteBuilder rgce_ok;
  fn_bb_u1(rgce_ok, 0x1F);
  fn_bb_f8(rgce_ok, 1.5);
  const auto o_ok{
      cppxls::formula::decode_rpn(fn_bb_take(rgce_ok), 0, 0, false)};
  if (!o_ok || o_ok->str_formula != "1.5") {
    std::println("finite ptgNum [{}]",
                 o_ok ? o_ok->str_formula : std::string{"failed"});
    return 1;
  }
  return 0;
}

auto case_crypt_idempotent() -> int {
  const std::u16string str16_pw{u"pw"};
  ByteBuilder xor_stream;
  fn_bb_u2(xor_stream, 0x0809);
  fn_bb_u2(xor_stream, 4);
  fn_bb_u2(xor_stream, 0x0600);
  fn_bb_u2(xor_stream, 0x0005);
  const std::uint16_t ku2_verify{static_cast<std::uint16_t>(
      cppxls::core::xor_verify_word(str16_pw) ^ 0xCE4B)};
  fn_bb_u2(xor_stream, 0x002F);
  fn_bb_u2(xor_stream, 6);
  fn_bb_u2(xor_stream, 0x0000);
  fn_bb_u2(xor_stream, 0x0000);
  fn_bb_u2(xor_stream, ku2_verify);
  fn_bb_u2(xor_stream, 0x0203);
  fn_bb_u2(xor_stream, 14);
  fn_bb_u2(xor_stream, 0);
  fn_bb_u2(xor_stream, 0);
  fn_bb_u2(xor_stream, 0);
  fn_bb_f8(xor_stream, 1.0);
  fn_bb_u2(xor_stream, 0x000A);
  fn_bb_u2(xor_stream, 0);
  std::vector<std::byte> vec_xor{xor_stream.vec};
  const auto res_dec{cppxls::core::decrypt_workbook_stream(
      vec_xor, std::optional<std::u16string_view>{
                   std::u16string_view{str16_pw}})};
  if (!res_dec) {
    std::println("first decrypt failed: {}", res_dec.error().str_message);
    return 1;
  }
  const std::vector<std::byte> vec_snapshot{vec_xor};
  const auto res_dec2{cppxls::core::decrypt_workbook_stream(
      vec_xor, std::optional<std::u16string_view>{
                   std::u16string_view{str16_pw}})};
  if (!res_dec2) {
    std::println("second decrypt failed: {}", res_dec2.error().str_message);
    return 1;
  }
  if (vec_xor != vec_snapshot) {
    std::println("second decrypt mutated stream");
    return 1;
  }
  return 0;
}

auto case_write_merge_overlap() -> int {
  const auto fn_wb{[](std::vector<cppxls::core::MergeRange> vec_merges) {
    cppxls::xls::WriteWorkbook wb;
    cppxls::xls::WriteSheet sheet;
    sheet.str_name = "S";
    sheet.vec_cells = {
        cppxls::xls::WriteCell{.u4_row = 0, .u4_col = 0, .fp8_value = 1.0}};
    sheet.vec_merges = std::move(vec_merges);
    wb.vec_sheets = {std::move(sheet)};
    return wb;
  }};
  const auto res_overlap{cppxls::xls::write_workbook_bytes(fn_wb(
      {cppxls::core::MergeRange{0, 1, 0, 1},
       cppxls::core::MergeRange{1, 2, 0, 1}}))};
  if (res_overlap ||
      res_overlap.error().u1_code != cppxls::core::ErrorCode::kInvalid) {
    std::println("overlap merges not rejected");
    return 1;
  }
  const auto res_dup{cppxls::xls::write_workbook_bytes(fn_wb(
      {cppxls::core::MergeRange{0, 1, 0, 1},
       cppxls::core::MergeRange{0, 1, 0, 1}}))};
  if (res_dup || res_dup.error().u1_code != cppxls::core::ErrorCode::kInvalid) {
    std::println("duplicate merges not rejected");
    return 1;
  }
  const auto res_ok{cppxls::xls::write_workbook_bytes(fn_wb(
      {cppxls::core::MergeRange{0, 1, 0, 1},
       cppxls::core::MergeRange{0, 1, 3, 4}}))};
  if (!res_ok) {
    std::println("disjoint merges rejected: {}", res_ok.error().str_message);
    return 1;
  }
  std::vector<cppxls::core::MergeRange> vec_many;
  for (std::size_t st_r{0}; st_r <= 4096; ++st_r) {
    vec_many.push_back(
        cppxls::core::MergeRange{static_cast<std::uint16_t>(st_r),
                                 static_cast<std::uint16_t>(st_r), 0, 0});
  }
  const auto res_many{
      cppxls::xls::write_workbook_bytes(fn_wb(std::move(vec_many)))};
  if (res_many ||
      res_many.error().u1_code != cppxls::core::ErrorCode::kInvalid) {
    std::println("too many merges not rejected");
    return 1;
  }
  return 0;
}


auto open_xlsx_wb(const std::vector<std::byte>& vec_zip)
    -> cppxls::core::Result<cppxls::core::Workbook> {
  auto res{cppxls::xlsx::open_xlsx_owned(
      std::vector<std::byte>{vec_zip}, cppxls::core::OpenMode::eFull, {})};
  if (!res) {
    std::println("open_xlsx_owned failed: {}", res.error().str_message);
  }
  return res;
}

auto case_zip_eocd_truncated() -> int {
  std::vector<std::byte> vec_junk(16, std::byte{0x41});
  const auto res{cppxls::xlsx::zip_open_owned(std::move(vec_junk))};
  if (res) {
    std::println("expected failure");
    return 1;
  }
  return res.error().u1_code == cppxls::core::ErrorCode::kParse ? 0 : 1;
}

auto case_zip_bad_method() -> int {
  const std::vector<std::byte> vec_zip{make_zip({ZipSpec{"a.txt", "x", 0}})};
  std::vector<std::byte> vec_mut{vec_zip};
  for (std::size_t st_i{0}; st_i + 4 <= vec_mut.size(); ++st_i) {
    if (vec_mut[st_i] == std::byte{0x50} && vec_mut[st_i + 1] == std::byte{0x4B} &&
        vec_mut[st_i + 2] == std::byte{0x03} && vec_mut[st_i + 3] == std::byte{0x04}) {
      vec_mut[st_i + 8] = std::byte{99};
      vec_mut[st_i + 9] = std::byte{0};
    }
    if (vec_mut[st_i] == std::byte{0x50} && vec_mut[st_i + 1] == std::byte{0x4B} &&
        vec_mut[st_i + 2] == std::byte{0x01} && vec_mut[st_i + 3] == std::byte{0x02}) {
      vec_mut[st_i + 10] = std::byte{99};
      vec_mut[st_i + 11] = std::byte{0};
    }
  }
  const auto res{cppxls::xlsx::zip_open_owned(std::move(vec_mut))};
  if (!res) {
    std::println("open failed: {}", res.error().str_message);
    return 1;
  }
  const auto res_read{cppxls::xlsx::zip_read_named(*res, "a.txt")};
  return res_read && res_read->size() == 1 && (*res_read)[0] == std::byte{'x'}
             ? 0
             : (res_read ? (std::println("method 99 accepted"), 1)
                         : (std::println("read err {}",
                                         res_read.error().str_message),
                            res_read.error().u1_code ==
                                    cppxls::core::ErrorCode::kParse
                                ? 0
                                : 1));
}

auto case_zip_crc_fail() -> int {
  const std::vector<std::byte> vec_zip{
      make_zip({ZipSpec{"a.txt", "hello", 0xDEADBEEF}})};
  const auto res{cppxls::xlsx::zip_open_owned(
      std::vector<std::byte>{vec_zip})};
  if (!res) {
    return 1;
  }
  const auto res_read{cppxls::xlsx::zip_read_named(*res, "a.txt")};
  return !res_read && res_read.error().u1_code == cppxls::core::ErrorCode::kParse
             ? 0
             : 1;
}

auto case_zip_missing_entry() -> int {
  const std::vector<std::byte> vec_zip{make_zip({ZipSpec{"a.txt", "x", 0}})};
  const auto res{cppxls::xlsx::zip_open_owned(
      std::vector<std::byte>{vec_zip})};
  if (!res) {
    return 1;
  }
  const auto res_read{cppxls::xlsx::zip_read_named(*res, "nope.xml")};
  return !res_read &&
                 res_read.error().u1_code ==
                     cppxls::core::ErrorCode::kStreamNotFound
             ? 0
             : 1;
}

auto case_xlsx_minimal() -> int {
  XlsxSpec spec;
  spec.str_sheet1 =
      "<sheetData><row r=\"1\"><c r=\"A1\"><v>42.5</v></c>"
      "<c r=\"B1\"><v>-3</v></c></row>"
      "<row r=\"2\"><c r=\"A2\"><v>0</v></c></row></sheetData>";
  auto res_wb{open_xlsx_wb(make_xlsx(spec))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb{std::move(*res_wb)};
  if (!wb.b_xlsx || wb.vec_sheets.size() != 1 ||
      wb.vec_sheets[0].str_name != "Sheet1") {
    std::println("globals wrong");
    return 1;
  }
  const auto res{cppxls::xlsx::parse_xlsx_worksheet(wb, 0)};
  if (!res) {
    std::println("parse failed: {}", res.error().str_message);
    return 1;
  }
  if (cppxls::core::worksheet_row_count(*res) != 2 ||
      cppxls::core::worksheet_col_count(*res) != 2) {
    std::println("dims wrong: {}x{}",
                 cppxls::core::worksheet_row_count(*res),
                 cppxls::core::worksheet_col_count(*res));
    return 1;
  }
  const cppxls::core::Cell* p_a1{sheet_cell(*res, 0, 0)};
  const cppxls::core::Cell* p_b1{sheet_cell(*res, 0, 1)};
  const cppxls::core::Cell* p_a2{sheet_cell(*res, 1, 0)};
  if (p_a1 == nullptr || p_b1 == nullptr || p_a2 == nullptr) {
    return 1;
  }
  if (p_a1->e_id != cppxls::core::Record::kNumber || p_a1->fp8_value != 42.5 ||
      p_b1->fp8_value != -3.0 || p_a2->fp8_value != 0.0 ||
      res->b_empty || res->u4_maxcol != 1) {
    std::println("cell values wrong");
    return 1;
  }
  return 0;
}

auto case_xlsx_sst_shared() -> int {
  XlsxSpec spec;
  spec.str_sst =
      "<si><t>alpha</t></si><si><t>beta</t></si>";
  spec.str_sheet1 =
      "<sheetData><row r=\"1\"><c r=\"A1\" t=\"s\"><v>0</v></c>"
      "<c r=\"B1\" t=\"s\"><v>1</v></c></row></sheetData>";
  auto res_wb{open_xlsx_wb(make_xlsx(spec))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb{std::move(*res_wb)};
  if (wb.vec_sst.size() != 2 || wb.vec_sst[1] != "beta") {
    std::println("sst wrong");
    return 1;
  }
  const auto res{cppxls::xlsx::parse_xlsx_worksheet(wb, 0)};
  if (!res) {
    std::println("parse failed: {}", res.error().str_message);
    return 1;
  }
  const cppxls::core::Cell* p_a1{sheet_cell(*res, 0, 0)};
  const cppxls::core::Cell* p_b1{sheet_cell(*res, 0, 1)};
  if (p_a1 == nullptr || p_b1 == nullptr ||
      p_a1->e_id != cppxls::core::Record::kLabelSst || p_a1->u4_sst != 0 ||
      p_b1->u4_sst != 1) {
    return 1;
  }
  return cppxls::core::cell_text(wb, *p_b1).str_value == "beta" ? 0 : 1;
}

auto case_xlsx_sst_rich() -> int {
  XlsxSpec spec;
  spec.str_sst =
      "<si><r><rPr b=\"1\"/><t>AB</t></r><r><t>C&amp;D</t></r></si>"
      "<si><t>plain</t></si>";
  spec.str_sheet1 =
      "<sheetData><row r=\"1\"><c r=\"A1\" t=\"s\"><v>0</v></c></row>"
      "</sheetData>";
  auto res_wb{open_xlsx_wb(make_xlsx(spec))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb{std::move(*res_wb)};
  if (wb.vec_sst.size() != 2 || wb.vec_sst[0] != "ABC&D") {
    std::println("rich sst wrong: [{}]",
                 wb.vec_sst.empty() ? "" : wb.vec_sst[0]);
    return 1;
  }
  return 0;
}

auto case_xml_scan_gates() -> int {
  const auto fn_drain = [](std::string_view str_xml) {
    std::vector<std::byte> vec_part;
    for (const char ch : str_xml) {
      vec_part.push_back(static_cast<std::byte>(ch));
    }
    auto res_cur{cppxls::core::xml_open(vec_part)};
    if (!res_cur) {
      return std::optional<cppxls::core::XmlKind>{};
    }
    while (true) {
      const auto res_kind{cppxls::core::xml_next(*res_cur)};
      if (!res_kind) {
        return std::optional<cppxls::core::XmlKind>{};
      }
      if (*res_kind == cppxls::core::XmlKind::eEnd) {
        return std::optional{*res_kind};
      }
    }
  };
  for (const ScanRow& row : karr_gate_rows) {
    const std::optional<cppxls::core::XmlKind> o_end{fn_drain(row.str_xml)};
    if (row.b_accept != o_end.has_value()) {
      std::println("gate {} accept={} got-end={}", row.str_label, row.b_accept,
                   o_end.has_value());
      return 1;
    }
  }
  {
    const std::string str_xml{kstr_gate_eol};
    std::vector<std::byte> vec_part;
    for (const char ch : str_xml) {
      vec_part.push_back(static_cast<std::byte>(ch));
    }
    auto res_cur{cppxls::core::xml_open(vec_part)};
    if (!res_cur) {
      return 1;
    }
    const auto res_kind{cppxls::core::xml_next(*res_cur)};
    if (!res_kind || *res_kind != cppxls::core::XmlKind::eElem) {
      return 1;
    }
    const auto opt_t{cppxls::core::xml_attr_view(*res_cur, "t")};
    if (!opt_t || *opt_t != "x y") {
      std::println("attr ws fold wrong: [{}]", opt_t ? *opt_t : "?");
      return 1;
    }
    const auto res_text{cppxls::core::xml_next(*res_cur)};
    if (!res_text || *res_text != cppxls::core::XmlKind::eText ||
        cppxls::core::xml_value(*res_cur) != "a\nb\nc") {
      std::println("text eol norm wrong: [{}]",
                   std::string{cppxls::core::xml_value(*res_cur)});
      return 1;
    }
  }
  return 0;
}

auto case_xlsx_unsorted_grid() -> int {
  XlsxSpec spec;
  spec.str_sheet1 =
      "<sheetData>"
      "<row r=\"2\"><c r=\"C2\" t=\"inlineStr\"><is><t>late</t></is></c>"
      "<c r=\"A2\"><v>2.5</v></c></row>"
      "<row r=\"1\"><c r=\"B1\"><v>1.5</v></c></row>"
      "<row r=\"2\"><c r=\"A2\"><v>9</v></c></row>"
      "<row r=\"1\"><c r=\"A1\"><v>1</v></c>"
      "<c r=\"B1\"><v>7.5</v></c></row>"
      "</sheetData>";
  auto res_wb{open_xlsx_wb(make_xlsx(spec))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb{std::move(*res_wb)};
  const auto res{cppxls::xlsx::parse_xlsx_worksheet(wb, 0)};
  if (!res) {
    std::println("parse failed: {}", res.error().str_message);
    return 1;
  }
  if (res->vec_rows.size() != 2 || res->vec_rows[0].vec_cells.size() != 2 ||
      res->vec_rows[1].vec_cells.size() != 2) {
    std::println("rows {} row0 {} row1 {}", res->vec_rows.size(),
                 res->vec_rows[0].vec_cells.size(),
                 res->vec_rows[1].vec_cells.size());
    return 1;
  }
  const cppxls::core::Cell* p_a1{sheet_cell(*res, 0, 0)};
  const cppxls::core::Cell* p_b1{sheet_cell(*res, 0, 1)};
  const cppxls::core::Cell* p_a2{sheet_cell(*res, 1, 0)};
  const cppxls::core::Cell* p_c2{sheet_cell(*res, 1, 2)};
  if (p_a1 == nullptr || p_a1->fp8_value != 1.0) {
    std::println("A1 wrong");
    return 1;
  }
  if (p_b1 == nullptr || p_b1->fp8_value != 7.5) {
    std::println("B1 last-wins wrong: {}", p_b1 ? p_b1->fp8_value : -1);
    return 1;
  }
  if (p_a2 == nullptr || p_a2->fp8_value != 9.0) {
    std::println("A2 last-wins wrong: {}", p_a2 ? p_a2->fp8_value : -1);
    return 1;
  }
  if (p_c2 == nullptr || p_c2->e_id != cppxls::core::Record::kLabel ||
      !p_c2->opt_str || *p_c2->opt_str != "late") {
    std::println("C2 wrong");
    return 1;
  }
  return 0;
}

constexpr std::size_t kStNoCut{static_cast<std::size_t>(-1)};
constexpr std::size_t kStSstRecMax{8224};

struct XlSeg {
  std::size_t st_chars{0};
  bool b_wide{false};
  bool b_flag_only{false};
};

struct XlEntry {
  std::vector<std::byte> vec_raw{};
  bool b_wide_head{false};
  std::vector<XlSeg> vec_segs{};
  std::size_t st_runs{0};
  std::size_t st_ext{0};
  std::size_t st_tail_cut{kStNoCut};
};

auto fn_str_bytes(std::string_view str_raw) -> std::vector<std::byte> {
  std::vector<std::byte> vec_out;
  for (const char ch : str_raw) {
    vec_out.push_back(static_cast<std::byte>(ch));
  }
  return vec_out;
}

auto fn_xl_put_chars(ByteBuilder& bb_out, std::span<const std::byte> sp_raw,
                     bool b_wide) -> void {
  for (const std::byte byte_ch : sp_raw) {
    if (b_wide) {
      fn_bb_u2(bb_out, static_cast<std::uint16_t>(byte_ch));
    } else {
      fn_bb_u1(bb_out, static_cast<std::uint8_t>(byte_ch));
    }
  }
}

auto fn_xl_sst_chain(const std::vector<XlEntry>& vec_entries)
    -> std::vector<std::vector<std::byte>> {
  std::vector<std::vector<std::byte>> vec_bodies;
  ByteBuilder bb_cur;
  fn_bb_u4(bb_cur, static_cast<std::uint32_t>(vec_entries.size()));
  fn_bb_u4(bb_cur, static_cast<std::uint32_t>(vec_entries.size()));
  for (const XlEntry& entry_in : vec_entries) {
    std::size_t st_rest{0};
    for (const XlSeg& seg_in : entry_in.vec_segs) {
      st_rest += seg_in.st_chars;
    }
    const std::size_t kst_head{entry_in.vec_raw.size() - st_rest};
    const std::size_t kst_head_bytes{
        kst_head * (entry_in.b_wide_head ? 2 : 1) + 9};
    if (bb_cur.vec.size() + kst_head_bytes > kStSstRecMax) {
      vec_bodies.push_back(fn_bb_take(bb_cur));
      bb_cur = ByteBuilder{};
    }
    fn_bb_u2(bb_cur, static_cast<std::uint16_t>(entry_in.vec_raw.size()));
    fn_bb_u1(bb_cur,
             static_cast<std::uint8_t>(entry_in.b_wide_head ? 0x01 : 0x00) |
                 static_cast<std::uint8_t>(entry_in.st_runs > 0 ? 0x08 : 0x00) |
                 static_cast<std::uint8_t>(entry_in.st_ext > 0 ? 0x04 : 0x00));
    if (entry_in.st_runs > 0) {
      fn_bb_u2(bb_cur, static_cast<std::uint16_t>(entry_in.st_runs));
    }
    if (entry_in.st_ext > 0) {
      fn_bb_u4(bb_cur, static_cast<std::uint32_t>(entry_in.st_ext));
    }
    fn_xl_put_chars(bb_cur, std::span{entry_in.vec_raw}.first(kst_head),
                    entry_in.b_wide_head);
    std::size_t st_off{kst_head};
    for (const XlSeg& seg_in : entry_in.vec_segs) {
      if (!bb_cur.vec.empty()) {
        vec_bodies.push_back(fn_bb_take(bb_cur));
        bb_cur = ByteBuilder{};
      }
      fn_bb_u1(bb_cur, seg_in.b_wide ? 0x01 : 0x00);
      if (!seg_in.b_flag_only) {
        fn_xl_put_chars(
            bb_cur, std::span{entry_in.vec_raw}.subspan(st_off, seg_in.st_chars),
            seg_in.b_wide);
        st_off += seg_in.st_chars;
      }
    }
    ByteBuilder bb_tail;
    if (entry_in.st_runs > 0) {
      const std::size_t kst_run_len{entry_in.vec_raw.size() / entry_in.st_runs};
      for (std::size_t st_r{0}; st_r < entry_in.st_runs; ++st_r) {
        fn_bb_u2(bb_tail, static_cast<std::uint16_t>(st_r * kst_run_len));
        fn_bb_u2(bb_tail, 1);
      }
    }
    for (std::size_t st_i{0}; st_i < entry_in.st_ext; ++st_i) {
      fn_bb_u1(bb_tail, static_cast<std::uint8_t>(0x5A + st_i));
    }
    const std::size_t kst_keep{
        entry_in.st_tail_cut == kStNoCut
            ? bb_tail.vec.size()
            : std::min(entry_in.st_tail_cut, bb_tail.vec.size())};
    bb_cur.vec.insert(bb_cur.vec.end(), bb_tail.vec.begin(),
                      bb_tail.vec.begin() + kst_keep);
    if (kst_keep < bb_tail.vec.size()) {
      vec_bodies.push_back(fn_bb_take(bb_cur));
      bb_cur = ByteBuilder{};
      bb_cur.vec.assign(bb_tail.vec.begin() + kst_keep, bb_tail.vec.end());
    }
  }
  vec_bodies.push_back(fn_bb_take(bb_cur));
  std::vector<std::vector<std::byte>> vec_recs;
  vec_recs.push_back(rec(0x00FC, std::move(vec_bodies.front())));
  for (std::size_t st_i{1}; st_i < vec_bodies.size(); ++st_i) {
    vec_recs.push_back(rec(0x003C, std::move(vec_bodies[st_i])));
  }
  return vec_recs;
}

auto fn_xl_open_sst(const std::vector<XlEntry>& vec_entries)
    -> std::optional<std::vector<std::string>> {
  std::vector<std::vector<std::byte>> vec_parts;
  vec_parts.push_back(bof_globals());
  vec_parts.push_back(boundsheet(0));
  for (const std::vector<std::byte>& vec_r : fn_xl_sst_chain(vec_entries)) {
    vec_parts.push_back(vec_r);
  }
  vec_parts.push_back(eof_rec());
  auto res{cppxls::xls::open_workbook_buffer(
      make_ole(join(std::move(vec_parts)), default_spec()))};
  if (!res) {
    std::println("compressed sst open failed: {}", res.error().str_message);
    return std::nullopt;
  }
  return std::move(res->vec_sst);
}

auto fn_xl_hex(const std::string& str_v) -> std::string {
  constexpr std::string_view kstr_digits{"0123456789ABCDEF"};
  std::string str_out;
  for (const char ch : str_v) {
    const std::uint8_t ku1_b{static_cast<std::uint8_t>(ch)};
    str_out += kstr_digits[ku1_b >> 4];
    str_out += kstr_digits[ku1_b & 0x0F];
  }
  return str_out;
}

auto fn_xl_sst_read_back(std::string_view str_tag,
                         const std::vector<XlEntry>& vec_entries)
    -> std::optional<std::vector<std::string>> {
  std::optional<std::vector<std::string>> opt_got{
      fn_xl_open_sst(vec_entries)};
  if (!opt_got || opt_got->size() != vec_entries.size()) {
    std::println("compressed sst {}: size {} want {}", str_tag,
                 opt_got ? opt_got->size() : std::size_t{0},
                 vec_entries.size());
    return std::nullopt;
  }
  for (std::size_t st_i{0}; st_i < vec_entries.size(); ++st_i) {
    const std::string str_want{
        cppxls::core::decode_latin1_span(vec_entries[st_i].vec_raw)};
    if ((*opt_got)[st_i] != str_want) {
      std::println("compressed sst {}: entry {} got [{}] want [{}]", str_tag,
                   st_i, fn_xl_hex((*opt_got)[st_i]), fn_xl_hex(str_want));
      return std::nullopt;
    }
  }
  return opt_got;
}

auto case_xls_sst_compressed_batch() -> int {
  const auto fn_segs = [](std::initializer_list<std::string_view> vec_parts,
                          std::initializer_list<bool> vec_wide) {
    XlEntry entry_out;
    std::size_t st_i{0};
    for (const auto& [str_p, b_wide] : std::views::zip(vec_parts, vec_wide)) {
      const std::vector<std::byte> vec_p{fn_str_bytes(str_p)};
      if (st_i == 0) {
        entry_out.b_wide_head = b_wide;
      } else {
        XlSeg seg_out;
        seg_out.st_chars = vec_p.size();
        seg_out.b_wide = b_wide;
        entry_out.vec_segs.push_back(seg_out);
      }
      entry_out.vec_raw.insert(entry_out.vec_raw.end(), vec_p.begin(),
                               vec_p.end());
      ++st_i;
    }
    return entry_out;
  };

  std::string str_all;
  for (std::uint32_t u4_b{0}; u4_b < 256; ++u4_b) {
    str_all.push_back(static_cast<char>(u4_b));
  }
  std::string str_long(4096, 'x');
  str_long += "\xE9";
  str_long.append(4096, 'y');
  const std::string str_latin(4096, static_cast<char>(0xA5));
  const std::array<std::string, 22> karr_raw{
      std::string{""},
      std::string{"A"},
      std::string{"Hello, world!"},
      std::string{"\xE9" "abc"},
      std::string{"abc\xE9"},
      std::string{"a\x7F" "b"},
      std::string{"\x80" "abc"},
      std::string{"abc\x80"},
      std::string{"\xFF"},
      std::string{"abc\xFF"},
      std::string{"a\xE9" "b\xFC" "c"},
      std::string{"\xE9" "a\xE9" "a\xE9" "a"},
      std::string{"\xA5"},
      std::string{"x\x7F\x80y"},
      std::string{"\x80\x7F"},
      std::string{"\x7F\x80"},
      std::string{"a\0b", 3},
      std::string{"\0", 1},
      std::string{str_all},
      std::string{" leading and trailing "},
      std::string{"0123456789"},
      std::string{"ab\xC3\xA9"}};
  const std::array<std::string_view, 16> karr_fixed{
      "",
      "A",
      "Hello, world!",
      "\xC3\xA9" "abc",
      "abc\xC3\xA9",
      "a\x7F" "b",
      "\xC2\x80" "abc",
      "abc\xC2\x80",
      "\xC3\xBF",
      "abc\xC3\xBF",
      "a\xC3\xA9" "b\xC3\xBC" "c",
      "\xC3\xA9" "a\xC3\xA9" "a\xC3\xA9" "a",
      "\xC2\xA5",
      "x\x7F\xC2\x80y",
      "\xC2\x80\x7F",
      "\x7F\xC2\x80"};
  std::vector<XlEntry> vec_entries;
  for (const std::string& str_raw : karr_raw) {
    XlEntry entry_out;
    entry_out.vec_raw = fn_str_bytes(str_raw);
    vec_entries.push_back(entry_out);
    XlEntry entry_wide{entry_out};
    entry_wide.b_wide_head = true;
    vec_entries.push_back(std::move(entry_wide));
  }
  {
    XlEntry entry_out;
    entry_out.vec_raw = fn_str_bytes(str_long);
    XlSeg seg_out;
    seg_out.st_chars = str_long.size() - 4000;
    entry_out.vec_segs.push_back(seg_out);
    vec_entries.push_back(std::move(entry_out));
    XlEntry entry_latin;
    entry_latin.vec_raw = fn_str_bytes(str_latin);
    vec_entries.push_back(std::move(entry_latin));
  }
  const std::optional<std::vector<std::string>> opt_edge{
      fn_xl_sst_read_back("edge set", vec_entries)};
  if (!opt_edge) {
    return 1;
  }
  for (std::size_t st_i{0}; st_i < karr_fixed.size(); ++st_i) {
    if ((*opt_edge)[st_i * 2] != karr_fixed[st_i] ||
        (*opt_edge)[st_i * 2 + 1] != karr_fixed[st_i]) {
      std::println("compressed sst fixed {}: got [{}] [{}] want [{}]", st_i,
                   fn_xl_hex((*opt_edge)[st_i * 2]),
                   fn_xl_hex((*opt_edge)[st_i * 2 + 1]),
                   fn_xl_hex(std::string{karr_fixed[st_i]}));
      return 1;
    }
  }
  if ((*opt_edge)[16 * 2] != std::string{"a\0b", 3} ||
      (*opt_edge)[17 * 2] != std::string{"\0", 1}) {
    std::println("compressed sst embedded nul: got [{}] [{}]",
                 fn_xl_hex((*opt_edge)[16 * 2]), fn_xl_hex((*opt_edge)[17 * 2]));
    return 1;
  }
  {
    const std::string& str_got{(*opt_edge)[18 * 2]};
    const std::size_t kst_wide{(*opt_edge)[18 * 2 + 1].size()};
    std::size_t st_bytes{0};
    for (std::uint32_t u4_b{0}; u4_b < 256; ++u4_b) {
      st_bytes += u4_b < 0x80 ? 1u : 2u;
    }
    if (str_got.size() != st_bytes || kst_wide != st_bytes ||
        str_got[0] != '\0' || str_got[0x7F] != '\x7F' ||
        str_got.substr(0x80, 2) != "\xC2\x80" ||
        str_got.substr(st_bytes - 2) != "\xC3\xBF") {
      std::println("compressed sst all bytes: size {} want {}",
                   str_got.size(), st_bytes);
      return 1;
    }
    const std::size_t kst_long{vec_entries.size() - 2};
    const std::size_t kst_latin{vec_entries.size() - 1};
    if ((*opt_edge)[kst_long].size() != str_long.size() + 1 ||
        (*opt_edge)[kst_latin].size() != str_latin.size() * 2) {
      std::println("compressed sst long: sizes {} {}",
                   (*opt_edge)[kst_long].size(), (*opt_edge)[kst_latin].size());
      return 1;
    }
  }

  std::vector<XlEntry> vec_split;
  vec_split.push_back(
      fn_segs({"ABCD", "EFGH\xE9" "IJ", "KL"}, {false, false, false}));
  vec_split.push_back(fn_segs({"AB", "CD\xE9", "EF"}, {false, true, false}));
  vec_split.push_back(fn_segs({"\xE9" "A", "B\xFF" "C"}, {true, false}));
  vec_split.push_back(
      fn_segs({"AB", "\x80" "CD\x7F", "EF"}, {false, false, false}));
  vec_split.push_back(fn_segs({"AB", "EF\x80"}, {true, true}));
  vec_split.push_back(fn_segs({"AB", "\xFF\x80\x7F"}, {false, false}));
  vec_split.push_back(fn_segs({"AB", "\x7F\x80"}, {false, false}));
  vec_split.push_back(fn_segs({"\xE9\xFF", "AB"}, {false, false}));
  vec_split.push_back(fn_segs({"\xE9" "A\xFC", "B\x80"}, {false, false}));
  vec_split.push_back(
      fn_segs({"A", "\xE9", "B", "\xFF", "\x7F", "\x80"},
              {false, true, false, true, false, true}));
  vec_split.push_back(fn_segs({"", "AB\xE9"}, {false, false}));
  {
    XlSeg seg_only;
    seg_only.b_flag_only = true;
    seg_only.b_wide = true;
    vec_split[0].vec_segs.insert(vec_split[0].vec_segs.begin(), seg_only);
    vec_split[3].vec_segs.insert(vec_split[3].vec_segs.begin() + 1, seg_only);
  }
  {
    XlEntry entry_out;
    entry_out.vec_raw = fn_str_bytes("a\xE9" "b\xFF" "c");
    entry_out.st_runs = 3;
    vec_split.push_back(std::move(entry_out));
  }
  {
    XlEntry entry_out{fn_segs({"AB\xE9" "CD", "EF\xFF"}, {false, false})};
    entry_out.st_runs = 4;
    entry_out.st_tail_cut = 5;
    vec_split.push_back(std::move(entry_out));
  }
  {
    XlEntry entry_out;
    entry_out.vec_raw = fn_str_bytes("AB\xE9");
    entry_out.st_ext = 6;
    entry_out.b_wide_head = true;
    vec_split.push_back(std::move(entry_out));
  }
  {
    XlEntry entry_out{fn_segs({"AB", "\x80" "CD"}, {false, false})};
    entry_out.st_runs = 2;
    entry_out.st_ext = 9;
    entry_out.st_tail_cut = 3;
    vec_split.push_back(std::move(entry_out));
  }
  {
    XlEntry entry_out;
    entry_out.vec_raw = fn_str_bytes("");
    entry_out.st_runs = 2;
    vec_split.push_back(std::move(entry_out));
    XlEntry entry_ext;
    entry_ext.vec_raw = fn_str_bytes("\xFF");
    entry_ext.st_ext = 1;
    entry_ext.st_tail_cut = 0;
    vec_split.push_back(std::move(entry_ext));
  }
  {
    std::string str_a(4000, 'x');
    std::string str_b(4000, 'y');
    str_b.front() = '\xE9';
    const std::string str_c(3000, 'z');
    vec_split.push_back(fn_segs({str_a, str_b, str_c}, {false, false, true}));
  }
  if (!fn_xl_sst_read_back("split records", vec_split)) {
    return 1;
  }

  std::uint32_t u4_state{0x12345678u};
  const auto fn_next{[&u4_state]() {
    u4_state = u4_state * 1664525u + 1013904223u;
    return u4_state >> 8;
  }};
  const auto fn_below{[&fn_next](std::uint32_t u4_n) {
    return static_cast<std::size_t>(fn_next() % u4_n);
  }};
  std::vector<XlEntry> vec_batch;
  std::size_t st_batch_bytes{0};
  std::size_t st_batches{0};
  std::size_t st_bodies{0};
  std::size_t st_spanned{0};
  constexpr std::array<std::uint8_t, 10> karr_edge{0x00, 0x01, 0x7E, 0x7F, 0x80,
                                                   0x81, 0xFE, 0xFF, 'A', 'a'};
  for (std::size_t st_n{0}; st_n < 600; ++st_n) {
    XlEntry entry_out;
    std::size_t st_len{fn_below(301)};
    if (fn_below(16) == 0) {
      st_len = 1000 + fn_below(2001);
    }
    const std::uint32_t ku4_mode{static_cast<std::uint32_t>(fn_below(5))};
    for (std::size_t st_i{0}; st_i < st_len; ++st_i) {
      const std::uint32_t ku4_r{fn_next()};
      std::uint8_t u1_b{static_cast<std::uint8_t>(ku4_r >> 16)};
      if (ku4_mode == 1 && (ku4_r & 0x07u) != 0) {
        u1_b = static_cast<std::uint8_t>(' ' + ((ku4_r >> 20) & 0x5Fu));
      } else if (ku4_mode == 2) {
        u1_b = karr_edge[(ku4_r >> 20) % karr_edge.size()];
      } else if (ku4_mode == 3) {
        u1_b = static_cast<std::uint8_t>(' ' + (ku4_r % 0x5Fu));
      } else if (ku4_mode == 4) {
        u1_b = static_cast<std::uint8_t>(0x80u + (ku4_r % 0x80u));
      }
      entry_out.vec_raw.push_back(std::byte{u1_b});
    }
    entry_out.b_wide_head = fn_below(2) != 0;
    std::vector<std::size_t> vec_cuts;
    const std::size_t kst_cuts{fn_below(4)};
    for (std::size_t st_c{0}; st_c < kst_cuts && entry_out.vec_raw.size() > 1;
         ++st_c) {
      vec_cuts.push_back(1 + fn_below(entry_out.vec_raw.size() - 1));
    }
    std::sort(vec_cuts.begin(), vec_cuts.end());
    vec_cuts.erase(std::unique(vec_cuts.begin(), vec_cuts.end()),
                   vec_cuts.end());
    std::size_t st_prev{0};
    for (const std::size_t kst_cut : vec_cuts) {
      if (fn_below(8) == 0) {
        XlSeg seg_only;
        seg_only.b_flag_only = true;
        seg_only.b_wide = fn_below(2) != 0;
        entry_out.vec_segs.push_back(seg_only);
      }
      XlSeg seg_out;
      seg_out.st_chars = kst_cut - st_prev;
      seg_out.b_wide = fn_below(2) != 0;
      entry_out.vec_segs.push_back(seg_out);
      st_prev = kst_cut;
    }
    entry_out.st_runs = fn_below(6) == 0 ? 0 : 1 + fn_below(5);
    entry_out.st_ext = fn_below(6) == 0 ? 0 : 1 + fn_below(24);
    const std::size_t kst_tail{entry_out.st_runs * 4 + entry_out.st_ext};
    entry_out.st_tail_cut =
        fn_below(3) != 0 || kst_tail == 0 ? kStNoCut : fn_below(kst_tail);
    st_batch_bytes += entry_out.vec_raw.size() * 3 + 64;
    st_spanned += entry_out.vec_segs.empty() ? 0 : 1;
    vec_batch.push_back(std::move(entry_out));
    if (st_batch_bytes >= 16000) {
      ++st_batches;
      st_bodies += fn_xl_sst_chain(vec_batch).size();
      if (!fn_xl_sst_read_back("random", vec_batch)) {
        return 1;
      }
      vec_batch.clear();
      st_batch_bytes = 0;
    }
  }
  if (!vec_batch.empty()) {
    ++st_batches;
    st_bodies += fn_xl_sst_chain(vec_batch).size();
    if (!fn_xl_sst_read_back("random", vec_batch)) {
      return 1;
    }
  }
  if (st_batches < 2 || st_bodies < 400 || st_spanned < 150) {
    std::println("compressed sst random: batches {} bodies {} spanned {}",
                 st_batches, st_bodies, st_spanned);
    return 1;
  }

  {
    const auto fn_cell_text = [](std::vector<std::byte> vec_sheet)
        -> std::optional<std::string> {
      auto res_wb{open_wb(make_ole(globals_then(std::move(vec_sheet)),
                                   default_spec()))};
      if (!res_wb) {
        return std::nullopt;
      }
      const cppxls::core::Workbook wb{std::move(*res_wb)};
      auto res{cppxls::xls::parse_worksheet(wb, 0)};
      if (!res) {
        std::println("compressed cell continue: parse failed: {}",
                     res.error().str_message);
        return std::nullopt;
      }
      const cppxls::core::Cell* p{sheet_cell(*res, 0, 0)};
      if (p == nullptr || !p->opt_str) {
        return std::nullopt;
      }
      return *p->opt_str;
    };
    ByteBuilder bb_label;
    fn_bb_u2(bb_label, 0);
    fn_bb_u2(bb_label, 0);
    fn_bb_u2(bb_label, 0);
    fn_bb_u2(bb_label, 9);
    fn_bb_u1(bb_label, 0x00);
    fn_bb_raw(bb_label, "AB\xE9" "CD");
    ByteBuilder bb_cont;
    fn_bb_u1(bb_cont, 0x00);
    fn_bb_raw(bb_cont, "\x80" "EF\xFF");
    ByteBuilder bb_label_wide;
    fn_bb_u2(bb_label_wide, 0);
    fn_bb_u2(bb_label_wide, 0);
    fn_bb_u2(bb_label_wide, 0);
    fn_bb_u2(bb_label_wide, 8);
    fn_bb_u1(bb_label_wide, 0x00);
    fn_bb_raw(bb_label_wide, "\xE9" "AB");
    ByteBuilder bb_cont_wide;
    fn_bb_u1(bb_cont_wide, 0x01);
    fn_bb_u2(bb_cont_wide, 'C');
    fn_bb_u2(bb_cont_wide, 0x00E9);
    fn_bb_u2(bb_cont_wide, 'D');
    fn_bb_u2(bb_cont_wide, 0x00FF);
    fn_bb_u2(bb_cont_wide, 'E');
    ByteBuilder bb_formula;
    fn_bb_u2(bb_formula, 0);
    fn_bb_u2(bb_formula, 0);
    fn_bb_u2(bb_formula, 0);
    for (std::size_t st_i{0}; st_i < 6; ++st_i) {
      fn_bb_u1(bb_formula, 0);
    }
    fn_bb_u1(bb_formula, 0xFF);
    fn_bb_u1(bb_formula, 0xFF);
    fn_bb_u2(bb_formula, 0);
    fn_bb_u4(bb_formula, 0);
    fn_bb_u2(bb_formula, 0);
    ByteBuilder bb_str8;
    fn_bb_u2(bb_str8, 8);
    fn_bb_u1(bb_str8, 0x00);
    fn_bb_raw(bb_str8, "\x7F" "ab\x80");
    ByteBuilder bb_cont8;
    fn_bb_u1(bb_cont8, 0x00);
    fn_bb_raw(bb_cont8, "\xFF" "cd\xA5");
    const std::optional<std::string> opt_label{fn_cell_text(join(
        {bof_sheet(), rec(0x0204, fn_bb_take(bb_label)),
         rec(0x003C, fn_bb_take(bb_cont)), eof_rec()}))};
    const std::optional<std::string> opt_label_wide{fn_cell_text(join(
        {bof_sheet(), rec(0x0204, fn_bb_take(bb_label_wide)),
         rec(0x003C, fn_bb_take(bb_cont_wide)), eof_rec()}))};
    const std::optional<std::string> opt_str{fn_cell_text(join(
        {bof_sheet(), rec(0x0006, fn_bb_take(bb_formula)),
         rec(0x0207, fn_bb_take(bb_str8)), rec(0x003C, fn_bb_take(bb_cont8)),
         eof_rec()}))};
    const std::string str_want{cppxls::core::decode_latin1_span(
        fn_str_bytes("AB\xE9" "CD\x80" "EF\xFF"))};
    const std::string str_want_wide{cppxls::core::decode_latin1_span(
        fn_str_bytes("\xE9" "ABC\xE9" "D\xFF" "E"))};
    const std::string str_want8{cppxls::core::decode_latin1_span(
        fn_str_bytes("\x7F" "ab\x80\xFF" "cd\xA5"))};
    if (!opt_label || *opt_label != str_want || !opt_label_wide ||
        *opt_label_wide != str_want_wide || !opt_str || *opt_str != str_want8) {
      std::println(
          "compressed cell continue: got [{}] [{}] [{}] want [{}] [{}] [{}]",
          opt_label ? fn_xl_hex(*opt_label) : std::string{"missing"},
          opt_label_wide ? fn_xl_hex(*opt_label_wide) : std::string{"missing"},
          opt_str ? fn_xl_hex(*opt_str) : std::string{"missing"},
          fn_xl_hex(str_want), fn_xl_hex(str_want_wide), fn_xl_hex(str_want8));
      return 1;
    }
  }
  return 0;
}
auto case_xls_sst_mixed_ascii() -> int {
  ByteBuilder sst;
  fn_bb_u4(sst, 4);
  fn_bb_u4(sst, 4);
  fn_bb_u2(sst, 5);
  fn_bb_u1(sst, 0x01);
  fn_bb_u2(sst, 'A');
  fn_bb_u2(sst, 'B');
  fn_bb_u2(sst, 0x4E2D);
  fn_bb_u2(sst, 0x6587);
  fn_bb_u2(sst, 'Z');
  fn_bb_u2(sst, 3);
  fn_bb_u1(sst, 0x01);
  fn_bb_u2(sst, 0xD83D);
  fn_bb_u2(sst, 0xDE00);
  fn_bb_u2(sst, 'x');
  fn_bb_u2(sst, 7);
  fn_bb_u1(sst, 0x01);
  fn_bb_u2(sst, 0xE9);
  fn_bb_u2(sst, 'a');
  fn_bb_u2(sst, 'b');
  fn_bb_u2(sst, 0x80);
  fn_bb_u2(sst, 0xFF);
  fn_bb_u2(sst, 'c');
  fn_bb_u2(sst, 0x4E2D);
  fn_bb_u2(sst, 4);
  fn_bb_u1(sst, 0x01);
  fn_bb_u2(sst, 'x');
  fn_bb_u2(sst, 'y');
  fn_bb_u2(sst, 0xD83D);
  fn_bb_u2(sst, 0xDE00);
  const std::vector<std::byte> vec_stream{join(
      {bof_globals(), boundsheet(0), rec(0x00FC, fn_bb_take(sst)), eof_rec(),
       pad_rec(kStPad)})};
  auto res_wb{open_wb(make_ole(vec_stream, default_spec()))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb{std::move(*res_wb)};
  const std::array<std::string, 4> karr_want{
      std::string{"AB中文Z"}, "\xF0\x9F\x98\x80" + std::string{"x"},
      "\xC3\xA9" "ab\xC2\x80\xC3\xBF" "c\xE4\xB8\xAD", "xy\xF0\x9F\x98\x80"};
  if (wb.vec_sst.size() != karr_want.size()) {
    std::println("mixed sst wrong: size {}", wb.vec_sst.size());
    return 1;
  }
  for (std::size_t st_i{0}; st_i < karr_want.size(); ++st_i) {
    if (wb.vec_sst[st_i] != karr_want[st_i]) {
      std::println("mixed sst wrong: [{}] got [{}] want [{}]", st_i,
                   wb.vec_sst[st_i], karr_want[st_i]);
      return 1;
    }
  }
  return 0;
}

auto fn_u2_le(std::span<const std::byte> sp_in, std::size_t st_pos)
    -> std::uint16_t {
  return static_cast<std::uint16_t>(
      static_cast<std::uint16_t>(sp_in[st_pos]) |
      (static_cast<std::uint16_t>(sp_in[st_pos + 1]) << 8));
}

auto fn_corpus_sst_shape(const cppxls::test::CorpusParams& params_xls,
                         bool b_rich, std::size_t st_refs,
                         const std::vector<std::string>& vec_sst,
                         const std::vector<std::byte>& vec_ole) -> bool {
  constexpr std::size_t kStRecBodyMax{8224};
  auto res_ole{cppxls::ole::open_buffer(vec_ole)};
  if (!res_ole) {
    std::println("corpus sst shape: ole open failed: {}",
                 res_ole.error().str_message);
    return false;
  }
  auto res_stream{cppxls::xls::read_workbook_stream(*res_ole)};
  if (!res_stream) {
    std::println("corpus sst shape: stream failed: {}",
                 res_stream.error().str_message);
    return false;
  }
  const std::span<const std::byte> sp_stream{*res_stream};
  std::vector<std::byte> vec_flat;
  std::size_t st_pos{0};
  std::size_t st_recs{0};
  std::size_t st_max_body{0};
  bool b_chain{false};
  while (st_pos + 4 <= sp_stream.size()) {
    const std::uint16_t ku2_id{fn_u2_le(sp_stream, st_pos)};
    const std::uint16_t ku2_len{fn_u2_le(sp_stream, st_pos + 2)};
    st_pos += 4;
    if (st_pos + ku2_len > sp_stream.size()) {
      break;
    }
    if (ku2_id == 0x00FC || (b_chain && ku2_id == 0x003C)) {
      b_chain = true;
      ++st_recs;
      st_max_body = std::max(st_max_body, static_cast<std::size_t>(ku2_len));
      vec_flat.insert(vec_flat.end(), sp_stream.begin() + st_pos,
                      sp_stream.begin() + st_pos + ku2_len);
    } else {
      b_chain = false;
    }
    st_pos += ku2_len;
  }
  if (vec_sst.empty()) {
    if (st_recs != 0) {
      std::println("corpus sst shape: unexpected sst records {}", st_recs);
      return false;
    }
    return true;
  }
  if (st_recs < 2 || st_max_body > kStRecBodyMax) {
    std::println("corpus sst shape: records {} max body {}", st_recs,
                 st_max_body);
    return false;
  }
  const std::span<const std::byte> sp_flat{vec_flat};
  const std::uint32_t ku4_total{
      static_cast<std::uint32_t>(fn_u2_le(sp_flat, 0)) |
      (static_cast<std::uint32_t>(fn_u2_le(sp_flat, 2)) << 16)};
  const std::uint32_t ku4_unique{
      static_cast<std::uint32_t>(fn_u2_le(sp_flat, 4)) |
      (static_cast<std::uint32_t>(fn_u2_le(sp_flat, 6)) << 16)};
  if (ku4_total != st_refs || ku4_unique != vec_sst.size()) {
    std::println("corpus sst shape: total {} unique {} want {} {}", ku4_total,
                 ku4_unique, st_refs, vec_sst.size());
    return false;
  }
  std::size_t st_off{8};
  for (std::size_t st_i{0}; st_i < vec_sst.size(); ++st_i) {
    if (st_off + 3 > sp_flat.size()) {
      std::println("corpus sst shape: entry {} header truncated", st_i);
      return false;
    }
    const std::uint16_t ku2_cch{fn_u2_le(sp_flat, st_off)};
    const std::uint8_t ku1_flags{static_cast<std::uint8_t>(sp_flat[st_off + 2])};
    st_off += 3;
    if ((ku1_flags & 0x05) != 0 || ((ku1_flags & 0x08) != 0) != b_rich) {
      std::println("corpus sst shape: entry {} flags {:#x} want compressed",
                   st_i, static_cast<unsigned>(ku1_flags));
      return false;
    }
    if (b_rich) {
      if (st_off + 2 > sp_flat.size() ||
          fn_u2_le(sp_flat, st_off) != params_xls.st_runs) {
        std::println("corpus sst shape: entry {} runs mismatch", st_i);
        return false;
      }
      st_off += 2;
    }
    if (ku2_cch != vec_sst[st_i].size() ||
        st_off + ku2_cch > sp_flat.size()) {
      std::println("corpus sst shape: entry {} cch {} want {}", st_i, ku2_cch,
                   vec_sst[st_i].size());
      return false;
    }
    for (std::size_t st_c{0}; st_c < ku2_cch; ++st_c) {
      if (sp_flat[st_off + st_c] !=
          static_cast<std::byte>(vec_sst[st_i][st_c])) {
        std::println("corpus sst shape: entry {} char {} mismatch", st_i, st_c);
        return false;
      }
    }
    st_off += ku2_cch;
    if (b_rich) {
      const std::size_t kst_run_len{vec_sst[st_i].size() / params_xls.st_runs};
      for (std::size_t st_r{0}; st_r < params_xls.st_runs; ++st_r) {
        if (st_off + 4 > sp_flat.size() ||
            fn_u2_le(sp_flat, st_off) != st_r * kst_run_len ||
            fn_u2_le(sp_flat, st_off + 2) != 1) {
          std::println("corpus sst shape: entry {} run {} mismatch", st_i, st_r);
          return false;
        }
        st_off += 4;
      }
    }
  }
  if (st_off != sp_flat.size()) {
    std::println("corpus sst shape: trailing {} bytes", sp_flat.size() - st_off);
    return false;
  }
  return true;
}

auto case_bench_corpus() -> int {
  using cppxls::test::CorpusParams;
  using cppxls::test::CorpusScale;
  using cppxls::test::CorpusShape;
  using cppxls::test::corpus_cells;
  using cppxls::test::corpus_num_text;
  using cppxls::test::corpus_params;
  using cppxls::test::corpus_strings;
  using cppxls::test::make_corpus_xls;
  using cppxls::test::make_corpus_xlsx;

  {
    using cppxls::test::corpus_xl_entry;
    const auto fn_bytes = [](std::initializer_list<std::uint8_t> vec_v) {
      std::vector<std::byte> vec_out;
      for (const std::uint8_t u1_v : vec_v) {
        vec_out.push_back(std::byte{u1_v});
      }
      return vec_out;
    };
    const std::vector<std::byte> vec_cjk{
        corpus_xl_entry("\xE4\xB8\xAD\xC2\xA5", 0)};
    const std::vector<std::byte> vec_mixed{
        corpus_xl_entry("a\xC3\xA9\xE4\xB8\xAD", 2)};
    const auto fn_hex_of = [](const std::vector<std::byte>& vec_v) {
      return fn_xl_hex(std::string{
          reinterpret_cast<const char*>(vec_v.data()), vec_v.size()});
    };
    if (vec_cjk != fn_bytes({0x02, 0x00, 0x01, 0x2D, 0x4E, 0xA5, 0x00}) ||
        vec_mixed !=
            fn_bytes({0x03, 0x00, 0x09, 0x02, 0x00, 0x61, 0x00, 0xE9, 0x00,
                      0x2D, 0x4E, 0x00, 0x00, 0x01, 0x00, 0x01, 0x00, 0x01,
                      0x00})) {
      std::println("corpus xl entry: non latin-1 fallback wrong: [{}] [{}]",
                   fn_hex_of(vec_cjk), fn_hex_of(vec_mixed));
      return 1;
    }
  }

  const std::array<CorpusScale, 2> karr_scales{CorpusScale::eS,
                                                CorpusScale::eM};
  const std::array<CorpusShape, 4> karr_shapes{
      CorpusShape::eDense, CorpusShape::eSst, CorpusShape::eSparse,
      CorpusShape::eRich};
  for (const CorpusScale e_scale : karr_scales) {
    for (const CorpusShape e_shape : karr_shapes) {
      const auto fn_tag = [&] {
        return std::format("corpus {} {}", static_cast<int>(e_scale),
                           static_cast<int>(e_shape));
      };
      const CorpusParams params{corpus_params(e_shape, e_scale, true)};
      const bool b_rich{e_shape == CorpusShape::eRich};
      const std::vector<std::string> vec_sst{
          params.st_unique > 0 ? corpus_strings(params, b_rich)
                               : std::vector<std::string>{}};
      const std::vector<cppxls::test::CorpusCell> vec_cells{
          corpus_cells(e_shape, params)};
      const auto fn_expect_text = [&](const cppxls::test::CorpusCell& cell) {
        return vec_sst[cell.st_sst];
      };

      auto res_wb_x{open_xlsx_wb(make_corpus_xlsx(e_shape, params))};
      if (!res_wb_x) {
        return 1;
      }
      const cppxls::core::Workbook wb_x{std::move(*res_wb_x)};
      const auto res_x{cppxls::xlsx::parse_xlsx_worksheet(wb_x, 0)};
      if (!res_x) {
        std::println("{}: xlsx parse failed: {}", fn_tag(),
                     res_x.error().str_message);
        return 1;
      }
      std::size_t st_x_cells{0};
      for (const cppxls::core::RowData& row : res_x->vec_rows) {
        st_x_cells += row.vec_cells.size();
      }
      if (st_x_cells != vec_cells.size() ||
          res_x->vec_rows.size() != vec_cells.back().u4_row + 1) {
        std::println("{}: xlsx cells {} (want {}) rows {} (want {})",
                     fn_tag(), st_x_cells, vec_cells.size(),
                     res_x->vec_rows.size(), vec_cells.back().u4_row + 1);
        return 1;
      }
      const auto& first{vec_cells.front()};
      const auto& last{vec_cells.back()};
      const cppxls::core::Cell* p_x_first{
          sheet_cell(*res_x, first.u4_row, first.u4_col)};
      const cppxls::core::Cell* p_x_last{sheet_cell(*res_x, last.u4_row,
                                                   last.u4_col)};
      if (p_x_first == nullptr || p_x_last == nullptr) {
        std::println("{}: xlsx first/last cell missing", fn_tag());
        return 1;
      }
      const std::string str_x_first{
          cppxls::core::cell_text(wb_x, *p_x_first).str_value};
      const std::string str_x_last{
          cppxls::core::cell_text(wb_x, *p_x_last).str_value};
      if (first.b_text) {
        if (str_x_first != fn_expect_text(first) ||
            str_x_last != fn_expect_text(last)) {
          std::println("{}: xlsx text wrong: [{}] [{}]",
                       fn_tag(), str_x_first, str_x_last);
          return 1;
        }
      } else if (p_x_first->fp8_value != first.fp8_value ||
                 p_x_last->fp8_value != last.fp8_value) {
        std::println("{}: xlsx value wrong: {} {}",
                     fn_tag(), p_x_first->fp8_value,
                     p_x_last->fp8_value);
        return 1;
      }

      const std::vector<std::byte> vec_xlsx{make_corpus_xlsx(e_shape, params)};
      auto res_seq{cppxls::xlsx::seq_open_buffer(vec_xlsx, {})};
      if (!res_seq) {
        std::println("{}: seq open failed: {}",
                     fn_tag(), res_seq.error().str_message);
        return 1;
      }
      std::size_t st_seq_cells{0};
      std::string str_seq_first;
      std::string str_seq_last;
      double fp8_seq_first{0.0};
      double fp8_seq_last{0.0};
      while (true) {
        const auto res_sheet{cppxls::xlsx::seq_sheet_next(*res_seq)};
        if (!res_sheet || !res_sheet->has_value()) {
          break;
        }
        while (true) {
          const auto res_cell{cppxls::xlsx::seq_cell_next(*res_seq)};
          if (!res_cell || !res_cell->has_value()) {
            break;
          }
          const cppxls::xlsx::SeqCell& seq_cell{**res_cell};
          if (st_seq_cells == 0) {
            str_seq_first = std::string{seq_cell.str_text};
            fp8_seq_first = seq_cell.fp8_value;
          }
          str_seq_last = std::string{seq_cell.str_text};
          fp8_seq_last = seq_cell.fp8_value;
          ++st_seq_cells;
        }
      }
      if (st_seq_cells != vec_cells.size()) {
        std::println("{}: seq cells {} (want {})",
                     fn_tag(), st_seq_cells, vec_cells.size());
        return 1;
      }
      if ((first.b_text &&
           (str_seq_first != fn_expect_text(first) ||
            str_seq_last != fn_expect_text(last))) ||
          (!first.b_text &&
           (fp8_seq_first != first.fp8_value || fp8_seq_last != last.fp8_value))) {
        std::println("{}: seq first/last mismatch: [{}] (want {}) v={} (want {})",
                     fn_tag(), str_seq_first,
                     first.b_text ? fn_expect_text(first) : std::string{"-"},
                     fp8_seq_first, first.fp8_value);
        return 1;
      }

      const CorpusParams params_xls{corpus_params(e_shape, e_scale, false)};
      const std::vector<cppxls::test::CorpusCell> vec_cells_xls{
          corpus_cells(e_shape, params_xls)};
      const auto res_xls{make_corpus_xls(e_shape, params_xls)};
      if (!res_xls) {
        std::println("{}: xls make failed: {}",
                     fn_tag(), res_xls.error().str_message);
        return 1;
      }
      const auto res_wb_xls{
          cppxls::xls::open_workbook_buffer(*res_xls,
                                            cppxls::core::OpenMode::eFull)};
      if (!res_wb_xls) {
        std::println("{}: xls open failed: {}",
                     fn_tag(), res_wb_xls.error().str_message);
        return 1;
      }
      const auto res_ws_xls{cppxls::xls::parse_worksheet(*res_wb_xls, 0)};
      if (!res_ws_xls) {
        std::println("{}: xls parse failed: {}",
                     fn_tag(), res_ws_xls.error().str_message);
        return 1;
      }
      std::size_t st_xls_cells{0};
      for (const cppxls::core::RowData& row : res_ws_xls->vec_rows) {
        st_xls_cells += row.vec_cells.size();
      }
      const cppxls::core::Cell* p_xls_first{
          sheet_cell(*res_ws_xls, vec_cells_xls.front().u4_row,
                     vec_cells_xls.front().u4_col)};
      const cppxls::core::Cell* p_xls_last{
          sheet_cell(*res_ws_xls, vec_cells_xls.back().u4_row,
                     vec_cells_xls.back().u4_col)};
      if (st_xls_cells != vec_cells.size() || p_xls_first == nullptr ||
          p_xls_last == nullptr) {
        std::println("{}: xls cells {} (want {})",
                     fn_tag(), st_xls_cells, vec_cells.size());
        return 1;
      }
      const std::string str_xls_first{
          cppxls::core::cell_text(*res_wb_xls, *p_xls_first).str_value};
      const std::string str_xls_last{
          cppxls::core::cell_text(*res_wb_xls, *p_xls_last).str_value};
      if (str_xls_first != str_x_first || str_xls_last != str_x_last) {
        std::println("{}: cross-format mismatch: [{}] vs [{}]",
                     fn_tag(), str_xls_first, str_x_first);
        return 1;
      }
      if (!fn_corpus_sst_shape(params_xls, b_rich, vec_cells.size(), vec_sst,
                               *res_xls)) {
        std::println("{}: xls sst shape wrong", fn_tag());
        return 1;
      }
    }
  }
  return 0;
}

auto case_xlsx_inline() -> int {
  XlsxSpec spec;
  spec.str_sheet1 =
      "<sheetData><row r=\"3\"><c r=\"C3\" t=\"inlineStr\">"
      "<is><t>hi &lt;there&gt;</t></is></c></row></sheetData>";
  auto res_wb{open_xlsx_wb(make_xlsx(spec))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb{std::move(*res_wb)};
  const auto res{cppxls::xlsx::parse_xlsx_worksheet(wb, 0)};
  if (!res) {
    std::println("parse failed: {}", res.error().str_message);
    return 1;
  }
  const cppxls::core::Cell* p_c3{sheet_cell(*res, 2, 2)};
  if (p_c3 == nullptr || p_c3->e_id != cppxls::core::Record::kLabel ||
      !p_c3->opt_str || *p_c3->opt_str != "hi <there>") {
    std::println("inline wrong");
    return 1;
  }
  return 0;
}

auto case_xlsx_bool_err() -> int {
  XlsxSpec spec;
  spec.str_sheet1 =
      "<sheetData><row r=\"1\">"
      "<c r=\"A1\" t=\"b\"><v>1</v></c>"
      "<c r=\"B1\" t=\"b\"><v>0</v></c>"
      "<c r=\"C1\" t=\"e\"><v>#DIV/0!</v></c>"
      "<c r=\"D1\" t=\"e\"><v>#SPILL!</v></c>"
      "</row></sheetData>";
  auto res_wb{open_xlsx_wb(make_xlsx(spec))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb{std::move(*res_wb)};
  const auto res{cppxls::xlsx::parse_xlsx_worksheet(wb, 0)};
  if (!res) {
    std::println("parse failed: {}", res.error().str_message);
    return 1;
  }
  const cppxls::core::Cell* p_a1{sheet_cell(*res, 0, 0)};
  const cppxls::core::Cell* p_b1{sheet_cell(*res, 0, 1)};
  const cppxls::core::Cell* p_c1{sheet_cell(*res, 0, 2)};
  const cppxls::core::Cell* p_d1{sheet_cell(*res, 0, 3)};
  if (p_a1 == nullptr || !p_a1->b_bool || p_a1->fp8_value != 1.0) {
    return 1;
  }
  if (p_b1 == nullptr || !p_b1->b_bool || p_b1->fp8_value != 0.0) {
    return 1;
  }
  if (p_c1 == nullptr || !p_c1->b_err
      || p_c1->e_errcode != cppxls::core::CellErr::kDiv0) {
    return 1;
  }
  if (p_d1 == nullptr || !p_d1->b_err
      || p_d1->e_errcode != cppxls::core::CellErr::kUnknown) {
    return 1;
  }
  return cppxls::core::cell_text(wb, *p_a1).str_value == "true" &&
                 cppxls::core::cell_text(wb, *p_c1).str_value == "#ERR"
             ? 0
             : 1;
}

auto case_xlsx_formula_text() -> int {
  XlsxSpec spec;
  spec.str_sheet1 =
      "<sheetData><row r=\"1\"><c r=\"A1\">"
      "<f>=B1+1</f><v>3</v></c></row></sheetData>";
  auto res_wb{open_xlsx_wb(make_xlsx(spec))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb{std::move(*res_wb)};
  const auto res{cppxls::xlsx::parse_xlsx_worksheet(wb, 0)};
  if (!res) {
    std::println("parse failed: {}", res.error().str_message);
    return 1;
  }
  const cppxls::core::Cell* p_a1{sheet_cell(*res, 0, 0)};
  if (p_a1 == nullptr || p_a1->e_id != cppxls::core::Record::kFormula ||
      !p_a1->opt_formula || *p_a1->opt_formula != "B1+1" ||
      p_a1->fp8_value != 3.0) {
    std::println("formula wrong: {}",
                 p_a1 && p_a1->opt_formula ? *p_a1->opt_formula : "none");
    return 1;
  }
  return 0;
}

auto case_xlsx_formula_shared() -> int {
  XlsxSpec spec;
  spec.str_sheet1 =
      "<sheetData><row r=\"1\"><c r=\"A1\">"
      "<f t=\"shared\" ref=\"A1:A2\" si=\"0\">B1*2</f><v>2</v></c></row>"
      "<row r=\"2\"><c r=\"A2\">"
      "<f t=\"shared\" si=\"0\"/><v>4</v></c></row></sheetData>";
  auto res_wb{open_xlsx_wb(make_xlsx(spec))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb{std::move(*res_wb)};
  const auto res{cppxls::xlsx::parse_xlsx_worksheet(wb, 0)};
  if (!res) {
    std::println("parse failed: {}", res.error().str_message);
    return 1;
  }
  const cppxls::core::Cell* p_a1{sheet_cell(*res, 0, 0)};
  const cppxls::core::Cell* p_a2{sheet_cell(*res, 1, 0)};
  if (p_a1 == nullptr || p_a2 == nullptr) {
    return 1;
  }
  if (!p_a1->opt_formula || *p_a1->opt_formula != "B1*2") {
    std::println("master wrong");
    return 1;
  }
  if (!p_a2->opt_formula || *p_a2->opt_formula != "B2*2") {
    std::println("slave wrong: {}",
                 p_a2->opt_formula ? *p_a2->opt_formula : "none");
    return 1;
  }
  return p_a2->fp8_value == 4.0 ? 0 : 1;
}

auto case_xlsx_merge_span() -> int {
  XlsxSpec spec;
  spec.str_sheet1 =
      "<sheetData><row r=\"1\"><c r=\"A1\"><v>9</v></c></row></sheetData>"
      "<mergeCells count=\"1\"><mergeCell ref=\"A1:C3\"/></mergeCells>";
  auto res_wb{open_xlsx_wb(make_xlsx(spec))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb{std::move(*res_wb)};
  const auto res{cppxls::xlsx::parse_xlsx_worksheet(wb, 0)};
  if (!res) {
    std::println("parse failed: {}", res.error().str_message);
    return 1;
  }
  const cppxls::core::Cell* p_a1{sheet_cell(*res, 0, 0)};
  if (res->vec_merges.size() != 1 || res->vec_merges[0].u4_c2 != 2 ||
      res->vec_merges[0].u4_r2 != 2) {
    std::println("merge range wrong");
    return 1;
  }
  if (p_a1 == nullptr || p_a1->u4_rowspan != 3 || p_a1->u4_colspan != 3) {
    std::println("span wrong");
    return 1;
  }
  return res->b_empty ? 1 : 0;
}

auto case_xlsx_sparse() -> int {
  XlsxSpec spec;
  spec.str_sheet1 =
      "<sheetData><row r=\"1\"><c r=\"A1\"><v>1</v></c></row>"
      "<row r=\"5\"><c r=\"B5\"><v>2</v></c></row></sheetData>";
  auto res_wb{open_xlsx_wb(make_xlsx(spec))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb{std::move(*res_wb)};
  const auto res{cppxls::xlsx::parse_xlsx_worksheet(wb, 0)};
  if (!res) {
    std::println("parse failed: {}", res.error().str_message);
    return 1;
  }
  if (res->vec_rows.size() != 5 || res->vec_rows[2].u4_index != 2 ||
      !res->vec_rows[2].vec_cells.empty() ||
      res->vec_rows[1].vec_cells.size() != 0) {
    std::println("sparse layout wrong: rows={}", res->vec_rows.size());
    return 1;
  }
  return sheet_cell(*res, 4, 1) != nullptr &&
                 sheet_cell(*res, 4, 1)->fp8_value == 2.0
             ? 0
             : 1;
}

auto case_xlsx_row_1m() -> int {
  XlsxSpec spec;
  spec.str_sheet1 =
      "<sheetData><row r=\"1048576\"><c r=\"A1048576\"><v>7</v></c></row>"
      "</sheetData>";
  auto res_wb{open_xlsx_wb(make_xlsx(spec))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb{std::move(*res_wb)};
  const auto res{cppxls::xlsx::parse_xlsx_worksheet(wb, 0)};
  if (!res) {
    std::println("parse failed: {}", res.error().str_message);
    return 1;
  }
  if (res->vec_rows.size() != 1048576) {
    std::println("rows {}", res->vec_rows.size());
    return 1;
  }
  const cppxls::core::Cell* p_a{sheet_cell(*res, 1048575, 0)};
  return p_a != nullptr && p_a->fp8_value == 7.0 ? 0 : 1;
}

auto case_xlsx_col_xfd() -> int {
  XlsxSpec spec;
  spec.str_sheet1 =
      "<sheetData><row r=\"1\"><c r=\"XFD1\"><v>1</v></c></row></sheetData>";
  auto res_wb{open_xlsx_wb(make_xlsx(spec))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb{std::move(*res_wb)};
  const auto res{cppxls::xlsx::parse_xlsx_worksheet(wb, 0)};
  if (!res) {
    std::println("parse failed: {}", res.error().str_message);
    return 1;
  }
  return sheet_cell(*res, 0, 16383) != nullptr ? 0 : 1;
}

auto case_xlsx_hidden() -> int {
  XlsxSpec spec;
  spec.str_sheet2 =
      "<sheetData><row r=\"1\"><c r=\"A1\"><v>1</v></c></row></sheetData>";
  spec.str_state2 = "hidden";
  auto res_wb{open_xlsx_wb(make_xlsx(spec))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb{std::move(*res_wb)};
  if (wb.vec_sheets.size() != 2 ||
      wb.vec_sheets[1].e_visibility !=
          cppxls::core::SheetVisibility::kHidden ||
      wb.vec_sheets[0].e_visibility !=
          cppxls::core::SheetVisibility::kVisible) {
    return 1;
  }
  return 0;
}

auto case_xlsx_active_tab() -> int {
  XlsxSpec spec;
  spec.str_sheet2 = "<sheetData/>";
  spec.opt_active = 1;
  auto res_wb{open_xlsx_wb(make_xlsx(spec))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb{std::move(*res_wb)};
  return wb.u2_active_sheet == 1 &&
                 wb.vec_sheets[1].e_type == cppxls::core::SheetKind::kWorksheet
             ? 0
             : 1;
}

auto case_xlsx_date1904() -> int {
  XlsxSpec spec;
  spec.b_1904 = true;
  auto res_wb{open_xlsx_wb(make_xlsx(spec))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb{std::move(*res_wb)};
  return wb.b_1904 ? 0 : 1;
}

auto case_xlsx_fonts() -> int {
  XlsxSpec spec;
  spec.str_styles =
      "<fonts count=\"2\">"
      "<font><sz val=\"11\"/><name val=\"Arial\"/><b/></font>"
      "<font><sz val=\"14\"/><name val=\"Calibri\"/><i/><strike/>"
      "<u val=\"double\"/></font>"
      "</fonts>"
      "<cellXfs count=\"2\"><xf fontId=\"0\"/>"
      "<xf fontId=\"1\"/></cellXfs>";
  spec.str_sheet1 =
      "<sheetData><row r=\"1\"><c r=\"A1\" s=\"1\"><v>1</v></c></row>"
      "</sheetData>";
  auto res_wb{open_xlsx_wb(make_xlsx(spec))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb{std::move(*res_wb)};
  if (wb.vec_fonts.size() != 2 || wb.vec_xfs.size() != 2) {
    std::println("styles counts wrong {} {}", wb.vec_fonts.size(),
                 wb.vec_xfs.size());
    return 1;
  }
  if (wb.vec_fonts[0].str_name != "Arial" || wb.vec_fonts[0].u2_height != 220 ||
      wb.vec_fonts[0].u2_bold != 700) {
    std::println("font0 wrong");
    return 1;
  }
  const cppxls::core::FontAttr ke_want{
      cppxls::core::FontAttr::kItalic | cppxls::core::FontAttr::kStrike};
  if ((wb.vec_fonts[1].e_attr & ke_want) != ke_want ||
      wb.vec_fonts[1].e_underline != cppxls::core::FontUnderline::kDouble ||
      wb.vec_fonts[1].u2_height != 280) {
    std::println("font1 wrong {:x} {} {}",
                 static_cast<std::uint16_t>(wb.vec_fonts[1].e_attr),
                 static_cast<std::uint8_t>(wb.vec_fonts[1].e_underline),
                 wb.vec_fonts[1].u2_height);
    return 1;
  }
  cppxls::core::FontAttr e_keep{wb.vec_fonts[1].e_attr};
  e_keep &= cppxls::core::FontAttr::kItalic | cppxls::core::FontAttr::kShadow;
  if (e_keep != cppxls::core::FontAttr::kItalic) {
    std::println("font1 attr mask wrong {:x}",
                 static_cast<std::uint16_t>(e_keep));
    return 1;
  }
  const auto res{cppxls::xlsx::parse_xlsx_worksheet(wb, 0)};
  if (!res) {
    std::println("parse failed: {}", res.error().str_message);
    return 1;
  }
  const cppxls::core::Cell* p_a1{sheet_cell(*res, 0, 0)};
  if (p_a1 == nullptr || p_a1->u2_xf != 1) {
    return 1;
  }
  const cppxls::core::FontInfo* p_font{cppxls::core::cell_font(wb, *p_a1)};
  return p_font != nullptr && p_font->str_name == "Calibri" ? 0 : 1;
}

auto case_xlsx_empty() -> int {
  XlsxSpec spec;
  spec.str_sheet1 = "<sheetData/>";
  auto res_wb{open_xlsx_wb(make_xlsx(spec))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb{std::move(*res_wb)};
  const auto res{cppxls::xlsx::parse_xlsx_worksheet(wb, 0)};
  if (!res) {
    std::println("parse failed: {}", res.error().str_message);
    return 1;
  }
  return res->b_empty && cppxls::core::worksheet_row_count(*res) == 0 &&
                 cppxls::core::worksheet_col_count(*res) == 0
             ? 0
             : 1;
}

auto case_xlsx_bad_xml() -> int {
  XlsxSpec spec;
  spec.str_sheet1 = "<sheetData><row r=\"1\"";
  const auto res{cppxls::xlsx::open_xlsx_owned(
      make_xlsx(spec), cppxls::core::OpenMode::eFull, {})};
  if (res) {
    const auto res_ws{cppxls::xlsx::parse_xlsx_worksheet(*res, 0)};
    if (res_ws) {
      std::println("bad xml parsed");
      return 1;
    }
    return res_ws.error().u1_code == cppxls::core::ErrorCode::kParse ? 0 : 1;
  }
  return res.error().u1_code == cppxls::core::ErrorCode::kParse ? 0 : 1;
}

auto case_xlsx_password_unsupported() -> int {
  XlsxSpec spec;
  const auto res{cppxls::xlsx::open_xlsx_owned(
      make_xlsx(spec), cppxls::core::OpenMode::eFull, "pw")};
  return !res &&
                 res.error().u1_code ==
                     cppxls::core::ErrorCode::kUnsupportedEncryption
             ? 0
             : 1;
}

auto case_xlsx_relup() -> int {
  XlsxSpec spec;
  spec.str_target1 = "worksheets/../worksheets/sheet1.xml";
  auto res_wb{open_xlsx_wb(make_xlsx(spec))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb{std::move(*res_wb)};
  const auto res{cppxls::xlsx::parse_xlsx_worksheet(wb, 0)};
  if (!res) {
    std::println("parse failed: {}", res.error().str_message);
    return 1;
  }
  return sheet_cell(*res, 0, 0) != nullptr ? 0 : 1;
}

auto case_xlsx_sniff() -> int {
  const std::vector<std::byte> vec_zip{make_zip({ZipSpec{"a", "b", 0}})};
  if (!cppxls::xlsx::looks_like_zip(vec_zip)) {
    std::println("zip sniff wrong");
    return 1;
  }
  const std::vector<std::byte> vec_ole{
      make_ole(bof_globals(), default_spec())};
  if (cppxls::xlsx::looks_like_zip(vec_ole)) {
    std::println("ole sniff wrong");
    return 1;
  }
  const std::vector<std::byte> vec_junk(32, std::byte{0x41});
  if (cppxls::xlsx::looks_like_zip(vec_junk)) {
    std::println("junk sniff wrong");
    return 1;
  }
  return 0;
}



auto t_hex(std::string_view str_hex) -> std::vector<std::byte> {
  std::vector<std::byte> vec_out;
  for (std::size_t st_i{0}; st_i + 1 < str_hex.size(); st_i += 2) {
    const std::string_view str_pair{str_hex.substr(st_i, 2)};
    std::uint8_t u1_v{0};
    std::from_chars(str_pair.data(), std::to_address(str_pair.end()), u1_v, 16);
    vec_out.push_back(static_cast<std::byte>(u1_v));
  }
  return vec_out;
}

auto t_u32b(std::uint32_t u4_v) -> std::vector<std::byte> {
  return {static_cast<std::byte>(u4_v & 0xFF),
          static_cast<std::byte>((u4_v >> 8) & 0xFF),
          static_cast<std::byte>((u4_v >> 16) & 0xFF),
          static_cast<std::byte>((u4_v >> 24) & 0xFF)};
}

auto t_sha(cppxls::core::HashKind e_kind, std::span<const std::byte> sp_a,
           std::span<const std::byte> sp_b = {}) -> std::vector<std::byte> {
  cppxls::core::HashHandle up_h{cppxls::core::hash_new(e_kind)};
  cppxls::core::hash_update(*up_h, sp_a);
  if (!sp_b.empty()) {
    cppxls::core::hash_update(*up_h, sp_b);
  }
  cppxls::core::HashDigest kd{};
  cppxls::core::hash_final(*up_h, kd);
  const std::span<const std::byte> sp_out{
      std::span<const std::byte>{kd.arr}.first(kd.st_size)};
  return {sp_out.begin(), sp_out.end()};
}

auto t_ecb(bool b_enc, std::span<const std::byte> sp_key,
           std::span<const std::byte> sp_in) -> std::vector<std::byte> {
  cppxls::core::AesHandle up_a{cppxls::core::aes_new(sp_key)};
  std::vector<std::byte> vec_out(sp_in.size());
  if (b_enc) {
    cppxls::core::aes_ecb_enc(*up_a, sp_in, vec_out);
  } else {
    cppxls::core::aes_ecb_dec(*up_a, sp_in, vec_out);
  }
  return vec_out;
}

auto t_cbc_enc(std::span<const std::byte> sp_key,
               std::span<const std::byte> sp_iv,
               std::span<const std::byte> sp_data) -> std::vector<std::byte> {
  std::vector<std::byte> vec_prev{sp_iv.begin(), sp_iv.end()};
  std::vector<std::byte> vec_out;
  for (std::size_t st_off{0}; st_off < sp_data.size(); st_off += 16) {
    std::vector<std::byte> vec_block{
        sp_data.begin() + static_cast<std::ptrdiff_t>(st_off),
        sp_data.begin() +
            static_cast<std::ptrdiff_t>(std::min(st_off + 16, sp_data.size()))};
    vec_block.resize(16, std::byte{0});
    std::transform(vec_block.begin(), vec_block.end(), vec_prev.begin(),
                   vec_block.begin(), std::bit_xor<std::byte>{});
    const std::vector<std::byte> vec_ct{t_ecb(true, sp_key, vec_block)};
    vec_out.insert(vec_out.end(), vec_ct.begin(), vec_ct.end());
    vec_prev = vec_ct;
  }
  return vec_out;
}

auto t_b64(std::span<const std::byte> sp_in) -> std::string {
  constexpr std::string_view kstr_t{
      "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/"};
  std::string str_out;
  for (std::size_t st_i{0}; st_i < sp_in.size(); st_i += 3) {
    const std::uint32_t ku4_word{
        (static_cast<std::uint32_t>(sp_in[st_i]) << 16) |
        (st_i + 1 < sp_in.size()
             ? (static_cast<std::uint32_t>(sp_in[st_i + 1]) << 8)
             : 0U) |
        (st_i + 2 < sp_in.size() ? static_cast<std::uint32_t>(sp_in[st_i + 2])
                                 : 0U)};
    str_out.push_back(kstr_t[(ku4_word >> 18) & 63]);
    str_out.push_back(kstr_t[(ku4_word >> 12) & 63]);
    str_out.push_back(st_i + 1 < sp_in.size() ? kstr_t[(ku4_word >> 6) & 63]
                                              : '=');
    str_out.push_back(st_i + 2 < sp_in.size() ? kstr_t[ku4_word & 63] : '=');
  }
  return str_out;
}

auto t_pw16(std::string_view str_pw) -> std::vector<std::byte> {
  const std::u16string str16{cppxls::core::encode_utf16(str_pw)};
  std::vector<std::byte> vec_out;
  for (const char16_t ch : str16) {
    vec_out.push_back(static_cast<std::byte>(ch & 0xFF));
    vec_out.push_back(static_cast<std::byte>((ch >> 8) & 0xFF));
  }
  return vec_out;
}

constexpr std::array<std::byte, 8> kt_blk_ver_in{
    std::byte{0xFE}, std::byte{0xA7}, std::byte{0xD2}, std::byte{0x76},
    std::byte{0x3B}, std::byte{0x4B}, std::byte{0x9E}, std::byte{0x79}};
constexpr std::array<std::byte, 8> kt_blk_ver_val{
    std::byte{0xD7}, std::byte{0xAA}, std::byte{0x0F}, std::byte{0x6D},
    std::byte{0x30}, std::byte{0x61}, std::byte{0x34}, std::byte{0x4E}};
constexpr std::array<std::byte, 8> kt_blk_key_val{
    std::byte{0x14}, std::byte{0x6E}, std::byte{0x0B}, std::byte{0xE7},
    std::byte{0xAB}, std::byte{0xAC}, std::byte{0xD0}, std::byte{0xD6}};

auto t_spin(std::span<const std::byte> sp_pw, std::span<const std::byte> sp_salt,
            std::uint32_t u4_spin) -> std::vector<std::byte> {
  std::vector<std::byte> vec_h{t_sha(cppxls::core::HashKind::kSha512, sp_salt, sp_pw)};
  for (std::uint32_t u4_i{0}; u4_i < u4_spin; ++u4_i) {
    vec_h = t_sha(cppxls::core::HashKind::kSha512, t_u32b(u4_i), vec_h);
  }
  return vec_h;
}

auto t_agile_ole(std::span<const std::byte> sp_zip, std::string_view str_pw,
                 std::uint32_t u4_spin,
                 std::size_t kst_secret_units = 32)
    -> std::vector<std::byte> {
  const std::vector<std::byte> vec_pw_salt{
      t_hex("000102030405060708090a0b0c0d0e0f")};
  const std::vector<std::byte> vec_key_salt{
      t_hex("101112131415161718191a1b1c1d1e1f")};
  const std::vector<std::byte> vec_ver_in{t_hex(
      "202122232425262728292a2b2c2d2e2f")};
  std::vector<std::byte> vec_secret{};
  for (std::size_t st_i{0}; st_i < kst_secret_units; ++st_i) {
    vec_secret.push_back(static_cast<std::byte>(0x30 + st_i));
  }
  const std::vector<std::byte> vec_h{
      t_spin(t_pw16(str_pw), vec_pw_salt, u4_spin)};
  const std::vector<std::byte> vec_k1{
      t_sha(cppxls::core::HashKind::kSha512, vec_h, std::span<const std::byte>{kt_blk_ver_in})};
  const std::vector<std::byte> vec_k2{
      t_sha(cppxls::core::HashKind::kSha512, vec_h, std::span<const std::byte>{kt_blk_ver_val})};
  const std::vector<std::byte> vec_k3{
      t_sha(cppxls::core::HashKind::kSha512, vec_h, std::span<const std::byte>{kt_blk_key_val})};
  const std::vector<std::byte> vec_enc_in{
      t_cbc_enc(std::span<const std::byte>{vec_k1}.first(32), vec_pw_salt,
                vec_ver_in)};
  const std::vector<std::byte> vec_enc_val{t_cbc_enc(
      std::span<const std::byte>{vec_k2}.first(32), vec_pw_salt,
      t_sha(cppxls::core::HashKind::kSha512, vec_ver_in))};
  const std::vector<std::byte> vec_enc_key{t_cbc_enc(
      std::span<const std::byte>{vec_k3}.first(32), vec_pw_salt, vec_secret)};

  ByteBuilder pkg;
  for (std::size_t st_i{0}; st_i < 8; ++st_i) {
    fn_bb_u1(pkg, static_cast<std::uint8_t>(
                      (static_cast<std::uint64_t>(sp_zip.size()) >>
                       (8 * st_i)) & 0xFF));
  }
  for (std::size_t st_off{0}; st_off < sp_zip.size(); st_off += 4096) {
    const std::vector<std::byte> vec_iv{t_sha(
        cppxls::core::HashKind::kSha512, vec_key_salt, t_u32b(static_cast<std::uint32_t>(st_off / 4096)))};
    fn_bb_raw(pkg, t_cbc_enc(
        std::span<const std::byte>{vec_secret}.first(
            std::min<std::size_t>(vec_secret.size(), 32)),
        std::span<const std::byte>{vec_iv}.first(16),
        sp_zip.subspan(
            st_off, std::min<std::size_t>(4096, sp_zip.size() - st_off))));
  }
  while (pkg.vec.size() < 4200) {
    fn_bb_u1(pkg, 0);
  }

  const std::string str_xml{
      "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
      "<encryption xmlns=\"http://schemas.microsoft.com/office/2006/encryption\">"
      "<keyData saltSize=\"16\" blockSize=\"16\" keyBits=\"256\" hashSize=\"64\" "
      "cipherAlgorithm=\"AES\" cipherChaining=\"ChainingModeCBC\" "
      "hashAlgorithm=\"SHA512\" saltValue=\"" +
      t_b64(vec_key_salt) + "\"/>"
      "<keyEncryptors><keyEncryptor uri=\"http://schemas.microsoft.com/"
      "office/2006/keyEncryptor/password\"><p:encryptedKey xmlns:p=\"http://schemas.microsoft.com/office/2006/keyEncryptor/password\" spinCount=\"" +
      cppxls::test::corpus_u32_text(u4_spin) +
      "\" saltSize=\"16\" blockSize=\"16\" keyBits=\"256\" hashSize=\"64\" "
      "cipherAlgorithm=\"AES\" cipherChaining=\"ChainingModeCBC\" "
      "hashAlgorithm=\"SHA512\" saltValue=\"" +
      t_b64(vec_pw_salt) + "\" encryptedVerifierHashInput=\"" +
      t_b64(vec_enc_in) + "\" encryptedVerifierHashValue=\"" +
      t_b64(vec_enc_val) + "\" encryptedKeyValue=\"" + t_b64(vec_enc_key) +
      "\"/></keyEncryptor></keyEncryptors></encryption> "};
  std::vector<std::byte> vec_info{std::byte{4}, std::byte{0}, std::byte{4},
                                  std::byte{0}, std::byte{0x40}, std::byte{0},
                                  std::byte{0}, std::byte{0}};
  for (const char ch : str_xml) {
    vec_info.push_back(static_cast<std::byte>(ch));
  }
  while (vec_info.size() < 4200) {
    vec_info.push_back(std::byte{' '});
  }
  return cppxls::test::make_ole2(
      "EncryptionInfo", vec_info, "EncryptedPackage", fn_bb_take(pkg));
}

auto t_std_ole(std::span<const std::byte> sp_zip, std::string_view str_pw)
    -> cppxls::core::Result<std::vector<std::byte>> {
  const std::vector<std::byte> vec_salt{
      t_hex("505152535455565758595a5b5c5d5e5f")};
  const std::vector<std::byte> vec_ver{t_hex(
      "606162636465666768696a6b6c6d6e6f")};
  const auto res_key{cppxls::core::ooxml_standard_key(vec_salt, 128, str_pw)};
  if (!res_key) {
    std::println("standard key failed: {}", res_key.error().str_message);
    return std::unexpected{res_key.error()};
  }
  const std::vector<std::byte> vec_key{*res_key};
  const std::vector<std::byte> vec_enc_ver{t_ecb(true, vec_key, vec_ver)};
  std::vector<std::byte> vec_hash{t_sha(cppxls::core::HashKind::kSha1, vec_ver)};
  vec_hash.resize(32, std::byte{0});
  const std::vector<std::byte> vec_enc_hash{t_ecb(true, vec_key, vec_hash)};

  ByteBuilder pkg;
  fn_bb_u4(pkg, static_cast<std::uint32_t>(sp_zip.size()));
  fn_bb_u4(pkg, 0);
  std::vector<std::byte> vec_pad_zip{sp_zip.begin(), sp_zip.end()};
  while (vec_pad_zip.size() % 16 != 0) {
    vec_pad_zip.push_back(std::byte{0});
  }
  fn_bb_raw(pkg, t_ecb(true, vec_key, vec_pad_zip));
  while (pkg.vec.size() < 4200) {
    fn_bb_u1(pkg, 0);
  }

  ByteBuilder info;
  fn_bb_u2(info, 3);
  fn_bb_u2(info, 2);
  fn_bb_u4(info, 0x24);
  fn_bb_u4(info, 0);
  fn_bb_u4(info, 0x660E);
  fn_bb_u4(info, 0x8004);
  fn_bb_u4(info, 128);
  fn_bb_u4(info, 0x18);
  fn_bb_u4(info, 0);
  fn_bb_u4(info, 0);
  fn_bb_u2(info, 'A');
  fn_bb_u2(info, 0);
  fn_bb_u4(info, 16);
  fn_bb_raw(info, vec_salt);
  fn_bb_raw(info, vec_enc_ver);
  fn_bb_u4(info, 20);
  fn_bb_raw(info, vec_enc_hash);
  while (info.vec.size() < 4200) {
    fn_bb_u1(info, 0);
  }
  return cppxls::test::make_ole2(
      "EncryptionInfo", fn_bb_take(info), "EncryptedPackage", fn_bb_take(pkg));
}

auto case_xlsx_agile_kat() -> int {
  const auto res{cppxls::core::ooxml_agile_key(
      t_hex("4c725d45dc610f939412a04da7910466"), "SHA512", 100000, 256,
      t_hex("a16cd5165a7ab9d271113ed386a78cf49692e8e527b0c5fc0055ed080b7cb94b"),
      "Password1234_")};
  if (!res) {
    std::println("agile kat failed: {}", res.error().str_message);
    return 1;
  }
  const std::vector<std::byte> vec_want{t_hex(
      "40206609d9faadf24b076aebf2c435b74292c8b8a7aa81bc679be89711b02ac2")};
  return *res == vec_want ? 0 : 1;
}

auto case_xlsx_std_kat() -> int {
  const auto res{cppxls::core::ooxml_standard_key(
      t_hex("e88266490c5bd1eebd2b4394e3f830ef"), 128, "Password1234_")};
  if (!res) {
    std::println("std kat failed: {}", res.error().str_message);
    return 1;
  }
  const std::vector<std::byte> vec_want{
      t_hex("40b13a71f90b966e375408f2d181a1aa")};
  return *res == vec_want ? 0 : 1;
}

auto case_xlsx_agile_roundtrip() -> int {
  XlsxSpec spec;
  spec.str_sheet1 =
      "<sheetData><row r=\"1\"><c r=\"A1\"><v>7.25</v></c>"
      "<c r=\"B1\" t=\"inlineStr\"><is><t>enc</t></is></c></row></sheetData>";
  spec.str_sst = "<si><t>x</t></si>";
  const std::vector<std::byte> vec_zip{make_xlsx(spec)};
  const std::vector<std::byte> vec_ole{t_agile_ole(vec_zip, "pw1", 64)};
  const auto res{cppxls::xlsx::open_xlsx_owned(
      std::vector<std::byte>{vec_ole}, cppxls::core::OpenMode::eFull, "pw1")};
  if (!res) {
    std::println("agile open failed: {}", res.error().str_message);
    return 1;
  }
  if (!res->b_xlsx || res->vec_sheets.size() != 1) {
    return 1;
  }
  const auto res_ws{cppxls::xlsx::parse_xlsx_worksheet(*res, 0)};
  if (!res_ws) {
    std::println("parse failed: {}", res_ws.error().str_message);
    return 1;
  }
  const cppxls::core::Cell* p_a1{sheet_cell(*res_ws, 0, 0)};
  const cppxls::core::Cell* p_b1{sheet_cell(*res_ws, 0, 1)};
  if (p_a1 == nullptr || p_a1->fp8_value != 7.25 || p_b1 == nullptr ||
      !p_b1->opt_str || *p_b1->opt_str != "enc") {
    return 1;
  }
  return 0;
}

auto case_xlsx_agile_wrong_pw() -> int {
  XlsxSpec spec;
  const std::vector<std::byte> vec_ole{t_agile_ole(make_xlsx(spec), "pw1", 64)};
  const auto res{cppxls::xlsx::open_xlsx_owned(
      std::vector<std::byte>{vec_ole}, cppxls::core::OpenMode::eFull, "nope")};
  return !res && res.error().u1_code == cppxls::core::ErrorCode::kWrongPassword
             ? 0
             : 1;
}

auto case_xlsx_agile_no_pw() -> int {
  XlsxSpec spec;
  const std::vector<std::byte> vec_ole{t_agile_ole(make_xlsx(spec), "pw1", 64)};
  const auto res{cppxls::xlsx::open_xlsx_owned(
      std::vector<std::byte>{vec_ole}, cppxls::core::OpenMode::eFull, "")};
  return !res &&
                 res.error().u1_code ==
                     cppxls::core::ErrorCode::kUnsupportedEncryption
             ? 0
             : 1;
}

auto case_xlsx_std_roundtrip() -> int {
  XlsxSpec spec;
  spec.str_sheet1 =
      "<sheetData><row r=\"2\"><c r=\"C2\"><v>-1.5</v></c></row></sheetData>";
  auto res_ole{t_std_ole(make_xlsx(spec), "pw2")};
  if (!res_ole) {
    return 1;
  }
  const std::vector<std::byte> vec_ole{std::move(*res_ole)};
  const auto res{cppxls::xlsx::open_xlsx_owned(
      std::vector<std::byte>{vec_ole}, cppxls::core::OpenMode::eFull, "pw2")};
  if (!res) {
    std::println("std open failed: {}", res.error().str_message);
    return 1;
  }
  const auto res_ws{cppxls::xlsx::parse_xlsx_worksheet(*res, 0)};
  if (!res_ws) {
    std::println("parse failed: {}", res_ws.error().str_message);
    return 1;
  }
  const cppxls::core::Cell* p_c2{sheet_cell(*res_ws, 1, 2)};
  return p_c2 != nullptr && p_c2->fp8_value == -1.5 ? 0 : 1;
}

auto case_xlsx_enc_bad_version() -> int {
  ByteBuilder info;
  fn_bb_u2(info, 4);
  fn_bb_u2(info, 3);
  fn_bb_u4(info, 0);
  std::vector<std::byte> vec_info{fn_bb_take(info)};
  vec_info.resize(4200, std::byte{0});
  const std::vector<std::byte> vec_pkg(4200, std::byte{0});
  const std::vector<std::byte> vec_ole{cppxls::test::make_ole2(
      "EncryptionInfo", vec_info, "EncryptedPackage", vec_pkg)};
  const auto res{cppxls::xlsx::open_xlsx_owned(
      std::vector<std::byte>{vec_ole}, cppxls::core::OpenMode::eFull, "pw")};
  return !res &&
                 res.error().u1_code ==
                     cppxls::core::ErrorCode::kUnsupportedEncryption
             ? 0
             : 1;
}


auto case_xlsx_seq_basic() -> int {
  XlsxSpec spec;
  spec.str_sheet1 =
      "<sheetData><row r=\"1\"><c r=\"A1\"><v>1</v></c>"
      "<c r=\"C1\"><v>3</v></c></row>"
      "<row><c><v>10</v></c><c><v>11</v></c></row></sheetData>";
  auto res{cppxls::xlsx::seq_open_owned(make_xlsx(spec), {})};
  if (!res) {
    std::println("seq open failed: {}", res.error().str_message);
    return 1;
  }
  cppxls::xlsx::SeqStream& stream{*res};
  const auto res_sheet{cppxls::xlsx::seq_sheet_next(stream)};
  if (!res_sheet || !*res_sheet || **res_sheet != "Sheet1") {
    return 1;
  }
  const auto c1{cppxls::xlsx::seq_cell_next(stream)};
  const auto c2{cppxls::xlsx::seq_cell_next(stream)};
  const auto c3{cppxls::xlsx::seq_cell_next(stream)};
  const auto c4{cppxls::xlsx::seq_cell_next(stream)};
  if (!c1 || !*c1 || (*c1)->u4_row != 0 || (*c1)->u4_col != 0 ||
      (*c1)->e_id != cppxls::core::Record::kNumber ||
      (*c1)->fp8_value != 1.0) {
    return 1;
  }
  if (!c2 || !*c2 || (*c2)->u4_col != 2 || (*c2)->fp8_value != 3.0) {
    return 1;
  }
  if (!c3 || !*c3 || (*c3)->u4_row != 1 || (*c3)->u4_col != 0 ||
      (*c3)->fp8_value != 10.0) {
    return 1;
  }
  if (!c4 || !*c4 || (*c4)->u4_col != 1 || (*c4)->fp8_value != 11.0) {
    return 1;
  }
  const auto res_more{cppxls::xlsx::seq_cell_next(stream)};
  if (!res_more || res_more->has_value()) {
    return 1;
  }
  const auto res_end{cppxls::xlsx::seq_sheet_next(stream)};
  return res_end && !*res_end ? 0 : 1;
}

auto case_xlsx_seq_types() -> int {
  XlsxSpec spec;
  spec.str_sst = "<si><t>alpha</t></si>";
  spec.str_sheet1 =
      "<sheetData><row r=\"1\">"
      "<c r=\"A1\" t=\"s\"><v>0</v></c>"
      "<c r=\"B1\" t=\"inlineStr\"><is><t>inl</t></is></c>"
      "<c r=\"C1\" t=\"b\"><v>1</v></c>"
      "<c r=\"D1\" t=\"e\"><v>#DIV/0!</v></c>"
      "<c r=\"E1\"><f>=A1*2</f><v>4</v></c>"
      "</row></sheetData>";
  auto res{cppxls::xlsx::seq_open_owned(make_xlsx(spec), {})};
  if (!res) {
    std::println("seq open failed: {}", res.error().str_message);
    return 1;
  }
  cppxls::xlsx::SeqStream& stream{*res};
  const auto res_sheet{cppxls::xlsx::seq_sheet_next(stream)};
  if (!res_sheet || !*res_sheet) {
    std::println("seq sheet missing");
    return 1;
  }
  const auto c1{cppxls::xlsx::seq_cell_next(stream)};
  if (!c1 || !*c1 || (*c1)->str_text != "alpha" ||
      (*c1)->e_id != cppxls::core::Record::kLabelSst) {
    std::println("sst cell wrong");
    return 1;
  }
  const auto c2{cppxls::xlsx::seq_cell_next(stream)};
  if (!c2 || !*c2 || (*c2)->str_text != "inl") {
    return 1;
  }
  const auto c3{cppxls::xlsx::seq_cell_next(stream)};
  if (!c3 || !*c3 || !(*c3)->b_bool || (*c3)->fp8_value != 1.0) {
    return 1;
  }
  const auto c4{cppxls::xlsx::seq_cell_next(stream)};
  if (!c4 || !*c4 || !(*c4)->b_err
      || (*c4)->e_errcode != cppxls::core::CellErr::kDiv0) {
    return 1;
  }
  const auto c5{cppxls::xlsx::seq_cell_next(stream)};
  if (!c5 || !*c5) {
    std::println("formula cell missing");
    return 1;
  }
  if ((*c5)->str_formula != "A1*2" ||
      (*c5)->e_id != cppxls::core::Record::kFormula ||
      (*c5)->fp8_value != 4.0) {
    std::println("formula cell wrong: {}", (*c5)->str_formula);
    return 1;
  }
  return 0;
}

auto case_xlsx_seq_multisheet() -> int {
  XlsxSpec spec;
  spec.str_sheet1 =
      "<sheetData><row r=\"1\"><c r=\"A1\"><v>1</v></c></row></sheetData>";
  spec.str_sheet2 =
      "<sheetData><row r=\"1\"><c r=\"B1\"><v>2</v></c></row></sheetData>"
      "<mergeCells count=\"1\"><mergeCell ref=\"A2:C3\"/></mergeCells>";
  auto res{cppxls::xlsx::seq_open_owned(make_xlsx(spec), {})};
  if (!res) {
    std::println("seq open failed: {}", res.error().str_message);
    return 1;
  }
  cppxls::xlsx::SeqStream& stream{*res};
  const auto res_s1{cppxls::xlsx::seq_sheet_next(stream)};
  if (!res_s1 || !*res_s1 || **res_s1 != "Sheet1") {
    return 1;
  }
  const auto c1{cppxls::xlsx::seq_cell_next(stream)};
  if (!c1 || !*c1 || (*c1)->fp8_value != 1.0) {
    return 1;
  }
  const auto res_more{cppxls::xlsx::seq_cell_next(stream)};
  if (!res_more || res_more->has_value()) {
    return 1;
  }
  const auto res_s2{cppxls::xlsx::seq_sheet_next(stream)};
  if (!res_s2 || !*res_s2 || **res_s2 != "Sheet2") {
    return 1;
  }
  const auto c2{cppxls::xlsx::seq_cell_next(stream)};
  if (!c2 || !*c2 || (*c2)->u4_col != 1 || (*c2)->fp8_value != 2.0) {
    return 1;
  }
  const auto res_leak{cppxls::xlsx::seq_cell_next(stream)};
  if (!res_leak || res_leak->has_value()) {
    std::println("cells leaked past sheetData");
    return 1;
  }
  return 0;
}

auto case_xlsx_seq_encrypted() -> int {
  XlsxSpec spec;
  spec.str_sheet1 =
      "<sheetData><row r=\"4\"><c r=\"D4\" t=\"inlineStr\">"
      "<is><t>enc</t></is></c></row></sheetData>";
  const std::vector<std::byte> vec_ole{t_agile_ole(make_xlsx(spec), "pw9", 32)};
  auto res{cppxls::xlsx::seq_open_owned(
      std::vector<std::byte>{vec_ole}, "pw9")};
  if (!res) {
    std::println("seq encrypted open failed: {}", res.error().str_message);
    return 1;
  }
  cppxls::xlsx::SeqStream& stream{*res};
  const auto res_sheet{cppxls::xlsx::seq_sheet_next(stream)};
  if (!res_sheet || !*res_sheet) {
    std::println("seq sheet missing");
    return 1;
  }
  const auto c1{cppxls::xlsx::seq_cell_next(stream)};
  if (!c1 || !*c1 || (*c1)->u4_row != 3 || (*c1)->u4_col != 3 ||
      (*c1)->str_text != "enc") {
    return 1;
  }
  auto res_bad{cppxls::xlsx::seq_open_owned(
      std::vector<std::byte>{vec_ole}, "WRONG")};
  return !res_bad &&
                 res_bad.error().u1_code ==
                     cppxls::core::ErrorCode::kWrongPassword
             ? 0
             : 1;
}

auto case_xlsx_seq_bad() -> int {
  XlsxSpec spec;
  spec.str_sheet1 = "<sheetData><row r=\"1\"><c r=\"A1\"><v>1</v>";
  auto res{cppxls::xlsx::seq_open_owned(make_xlsx(spec), {})};
  if (!res) {
    return 1;
  }
  cppxls::xlsx::SeqStream& stream{*res};
  const auto res_sheet{cppxls::xlsx::seq_sheet_next(stream)};
  if (!res_sheet) {
    return res_sheet.error().u1_code == cppxls::core::ErrorCode::kParse ? 0
                                                                        : 1;
  }
  const auto res_cell{cppxls::xlsx::seq_cell_next(stream)};
  if (res_cell && !res_cell->has_value()) {
    std::println("truncated xml drained cleanly");
    return 1;
  }
  return !res_cell &&
                 res_cell.error().u1_code == cppxls::core::ErrorCode::kParse
             ? 0
             : 1;
}

auto case_xlsx_dup_lastwins() -> int {
  XlsxSpec spec;
  spec.str_sheet1 =
      "<sheetData><row r=\"1\">"
      "<c r=\"A1\"><v>1</v></c>"
      "<c r=\"A1\" t=\"inlineStr\"><is><t>later</t></is></c>"
      "<c r=\"A1\"><v>7.5</v></c>"
      "<c r=\"B1\"><v>2</v></c>"
      "</row></sheetData>";
  auto res_wb{open_xlsx_wb(make_xlsx(spec))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb{std::move(*res_wb)};
  const auto res{cppxls::xlsx::parse_xlsx_worksheet(wb, 0)};
  if (!res) {
    std::println("parse failed: {}", res.error().str_message);
    return 1;
  }
  const cppxls::core::Cell* p_a1{sheet_cell(*res, 0, 0)};
  const cppxls::core::Cell* p_b1{sheet_cell(*res, 0, 1)};
  if (p_a1 == nullptr || p_b1 == nullptr) {
    return 1;
  }
  if (res->vec_rows[0].vec_cells.size() != 2) {
    std::println("dup cells not deduped: {}",
                 res->vec_rows[0].vec_cells.size());
    return 1;
  }
  return p_a1->fp8_value == 7.5 && p_a1->e_id == cppxls::core::Record::kNumber
             ? 0
             : 1;
}

auto case_seq_value_long() -> int {
  XlsxSpec spec;
  spec.str_sheet1 =
      "<sheetData><row r=\"1\">"
      "<c r=\"A1\"><v>2.7182818284590452</v></c>"
      "<c r=\"B1\" t=\"str\"><v>0123456789abcdefghij</v></c>"
      "<c r=\"C1\"><v>0.30000000000000004</v></c>"
      "</row></sheetData>";
  auto res{cppxls::xlsx::seq_open_owned(make_xlsx(spec), {})};
  if (!res) {
    std::println("seq open failed: {}", res.error().str_message);
    return 1;
  }
  cppxls::xlsx::SeqStream& stream{*res};
  if (const auto res_sheet{cppxls::xlsx::seq_sheet_next(stream)};
      !res_sheet || !*res_sheet) {
    return 1;
  }
  const auto c1{cppxls::xlsx::seq_cell_next(stream)};
  const auto c2{cppxls::xlsx::seq_cell_next(stream)};
  const auto c3{cppxls::xlsx::seq_cell_next(stream)};
  if (!c1 || !*c1 || (*c1)->e_id != cppxls::core::Record::kNumber ||
      (*c1)->fp8_value != 2.7182818284590452) {
    std::println("long numeric wrong: {}", c1 && *c1 ? (*c1)->fp8_value : -1);
    return 1;
  }
  if (!c2 || !*c2 || !(*c2)->b_text ||
      (*c2)->str_text != "0123456789abcdefghij") {
    std::println("long str wrong");
    return 1;
  }
  if (!c3 || !*c3 || (*c3)->fp8_value != 0.30000000000000004) {
    std::println("long numeric 2 wrong");
    return 1;
  }
  return 0;
}

auto case_xlsx_agile_bad_fields() -> int {
  const auto fn_info{
      [](std::string_view str_hash, std::string_view str_ver_in) {
        const std::string str_xml{
            "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
            "<encryption xmlns=\"http://schemas.microsoft.com/office/2006/"
            "encryption\">"
            "<keyData saltSize=\"16\" blockSize=\"16\" keyBits=\"256\" "
            "hashSize=\"64\" cipherAlgorithm=\"AES\" "
            "cipherChaining=\"ChainingModeCBC\" hashAlgorithm=\"SHA512\" "
            "saltValue=\"AAAAAAAAAAAAAAAAAAAAAA==\"/>"
            "<keyEncryptors><keyEncryptor uri=\"http://schemas.microsoft.com/"
            "office/2006/keyEncryptor/password\">"
            "<p:encryptedKey xmlns:p=\"http://schemas.microsoft.com/office/"
            "2006/keyEncryptor/password\" spinCount=\"1\" saltSize=\"16\" "
            "blockSize=\"16\" keyBits=\"256\" hashSize=\"64\" "
            "cipherAlgorithm=\"AES\" cipherChaining=\"ChainingModeCBC\" "
            "hashAlgorithm=\""};
        const std::string str_tail{
            "\" saltValue=\"AAAAAAAAAAAAAAAAAAAAAA==\" "
            "encryptedVerifierHashInput=\""};
        const std::string str_tail2{
            "\" encryptedVerifierHashValue=\"AAAAAAAAAAAAAAAAAAAAAA==\" "
            "encryptedKeyValue=\"AAAAAAAAAAAAAAAAAAAAAA==\"/>"
            "</keyEncryptor></keyEncryptors></encryption>"};
        std::vector<std::byte> vec_info{
            std::byte{4}, std::byte{0}, std::byte{4}, std::byte{0},
            std::byte{0x40}, std::byte{0}, std::byte{0}, std::byte{0}};
        const std::string str_all{
            str_xml + std::string{str_hash} + str_tail +
            std::string{str_ver_in} + str_tail2};
        for (const char ch : str_all) {
          vec_info.push_back(static_cast<std::byte>(ch));
        }
        return vec_info;
      }};
  const std::vector<std::byte> vec_pkg(24, std::byte{0});
  {
    const auto res{cppxls::core::ooxml_decrypt(
        fn_info("SHA512", "AAAAAAAAAAAA"), vec_pkg, "pw")};
    if (res || res.error().u1_code != cppxls::core::ErrorCode::kParse) {
      std::println("9-byte verifier accepted");
      return 1;
    }
  }
  {
    const auto res{cppxls::core::ooxml_decrypt(
        fn_info("SHA1", "AAAAAAAAAAAAAAAAAAAAAA=="), vec_pkg, "pw")};
    if (res || res.error().u1_code != cppxls::core::ErrorCode::kParse) {
      std::println("SHA1+256 accepted");
      return 1;
    }
  }
  return 0;
}

auto case_xlsx_agile_long_secret() -> int {
  XlsxSpec spec;
  const std::vector<std::byte> vec_ole{
      t_agile_ole(make_xlsx(spec), "pw1", 64, 48)};
  const auto res{cppxls::xlsx::open_xlsx_owned(
      std::vector<std::byte>{vec_ole}, cppxls::core::OpenMode::eFull, "pw1")};
  if (res || res.error().u1_code != cppxls::core::ErrorCode::kParse) {
    std::println("48-byte secret accepted");
    return 1;
  }
  return 0;
}

auto case_xlsx_col_width_edge() -> int {
  XlsxSpec spec;
  spec.str_sheet1 =
      "<cols><col min=\"1\" max=\"1\" width=\"255.999\" customWidth=\"1\"/>"
      "<col min=\"2\" max=\"2\" width=\"8.5\" customWidth=\"1\"/></cols>"
      "<sheetData><row r=\"1\"><c r=\"A1\"><v>1</v></c></row></sheetData>";
  auto res_wb{open_xlsx_wb(make_xlsx(spec))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb{std::move(*res_wb)};
  const auto res{cppxls::xlsx::parse_xlsx_worksheet(wb, 0)};
  if (!res || res->vec_colinfo.size() != 2 ||
      res->vec_colinfo[0].u2_width != 65535 ||
      res->vec_colinfo[1].u2_width != 2176) {
    std::println("col widths wrong: {} entries",
                 res ? res->vec_colinfo.size() : 0);
    return 1;
  }
  return 0;
}

auto case_xlsx_worksheet_bad_idx() -> int {
  XlsxSpec spec;
  auto res_wb{open_xlsx_wb(make_xlsx(spec))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb{std::move(*res_wb)};
  const auto res{cppxls::xlsx::parse_xlsx_worksheet(wb, 5)};
  if (res || res.error().u1_code != cppxls::core::ErrorCode::kInvalid) {
    std::println("bad sheet index accepted");
    return 1;
  }
  return 0;
}

[[nodiscard]] auto fn_dump_workbook(const cppxls::core::Workbook& wb)
    -> cppxls::core::Result<std::string> {
  std::string str_out;
  for (std::size_t st_s{0}; st_s < wb.vec_sheets.size(); ++st_s) {
    auto res_ws{cppxls::xlsx::parse_xlsx_worksheet(wb, st_s)};
    if (!res_ws) {
      return std::unexpected{res_ws.error()};
    }
    str_out += wb.vec_sheets[st_s].str_name + ";";
    str_out += std::format("{}x{};merges{};", res_ws->vec_rows.size(),
                           cppxls::core::worksheet_col_count(*res_ws),
                           res_ws->vec_merges.size());
    for (const cppxls::core::RowData& row_data : res_ws->vec_rows) {
      for (const cppxls::core::Cell& cell_cur : row_data.vec_cells) {
        const cppxls::core::CellText ct_text{
            cppxls::core::cell_text(wb, cell_cur)};
        str_out += std::format("{}:{},{},", cell_cur.u4_row, cell_cur.u4_col,
                               ct_text.str_value);
        if (cell_cur.opt_formula) {
          str_out += *cell_cur.opt_formula + ",";
        }
      }
    }
    str_out += "\n";
  }
  return str_out;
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
    if (res || res.error().u1_code != cppxls::core::ErrorCode::kInvalid ||
        res.error().str_message != "worksheet index out of range") {
      std::println(
          "xls worksheet index {} accepted code {}", kst_idx,
          res ? std::string{"ok"}
              : std::string{cppxls::core::error_text(res.error().u1_code)});
      b_ok = false;
    }
  }
  const auto res_ok{cppxls::xls::parse_worksheet(wb, 0)};
  return b_ok && res_ok ? 0 : 1;
}

auto case_xlsx_empty_part_name() -> int {
  const auto fn_with_empty{
      [](std::string_view kstr_type) -> std::vector<std::byte> {
    const std::vector<std::byte> vec_full{make_xlsx(XlsxSpec{})};
    auto res_zip{
        cppxls::xlsx::zip_open_owned(std::vector<std::byte>{vec_full})};
    if (!res_zip) {
      return {};
    }
    std::vector<ZipSpec> vec_zip;
    for (const cppxls::xlsx::ZipEntry& entry : res_zip->vec_entries) {
      const auto res_bytes{cppxls::xlsx::zip_read(*res_zip, entry)};
      if (!res_bytes) {
        return {};
      }
      std::string str_data{reinterpret_cast<const char*>(res_bytes->data()),
                           res_bytes->size()};
      if (entry.str_name == "[Content_Types].xml") {
        const std::size_t st_at{str_data.find("</Types>")};
        if (st_at == std::string::npos) {
          return {};
        }
        str_data.insert(st_at, "<Override PartName=\"\" ContentType=\"" +
                                   std::string{kstr_type} + "\"/>");
      }
      vec_zip.push_back(ZipSpec{entry.str_name, std::move(str_data), 0, false});
    }
    return make_zip(vec_zip);
  }};
  constexpr std::string_view kstr_sst_type{
      "application/vnd.openxmlformats-officedocument.spreadsheetml."
      "sharedStrings+xml"};
  constexpr std::string_view kstr_sheet_type{
      "application/vnd.openxmlformats-officedocument.spreadsheetml."
      "worksheet+xml"};
  const std::array<std::pair<std::string_view, std::string_view>, 2>
      karr_types{{{std::string_view{"sharedStrings"}, kstr_sst_type},
                  {std::string_view{"worksheet"}, kstr_sheet_type}}};
  bool b_ok{true};
  for (const auto& [kstr_label, kstr_type] : karr_types) {
    const std::vector<std::byte> vec_pkg{fn_with_empty(kstr_type)};
    const auto res_wb{cppxls::xlsx::open_xlsx_owned(
        std::vector<std::byte>{vec_pkg}, cppxls::core::OpenMode::eFull, {})};
    if (!res_wb) {
      std::println("empty PartName as {}: open failed: {}", kstr_label,
                   res_wb.error().str_message);
      b_ok = false;
    } else {
      const auto res_ws{cppxls::xlsx::parse_xlsx_worksheet(*res_wb, 0)};
      const cppxls::core::Cell* p{res_ws ? sheet_cell(*res_ws, 0, 0) : nullptr};
      if (res_wb->vec_sheets.size() != 1 || p == nullptr ||
          cppxls::core::cell_text(*res_wb, *p).str_value != "1") {
        std::println("empty PartName as {}: sheet cells wrong", kstr_label);
        b_ok = false;
      }
    }
    auto res_stream{
        cppxls::xlsx::seq_open_owned(std::vector<std::byte>{vec_pkg}, {})};
    if (!res_stream) {
      std::println("empty PartName as {}: seq open failed: {}", kstr_label,
                   res_stream.error().str_message);
      b_ok = false;
    } else {
      const auto res_sheet{cppxls::xlsx::seq_sheet_next(*res_stream)};
      const auto res_cell{cppxls::xlsx::seq_cell_next(*res_stream)};
      if (!res_sheet || !*res_sheet || **res_sheet != "Sheet1" || !res_cell ||
          !*res_cell || (*res_cell)->fp8_value != 1.0) {
        std::println("empty PartName as {}: seq cells wrong", kstr_label);
        b_ok = false;
      }
    }
  }
  return b_ok ? 0 : 1;
}

struct PctPartRow {
  std::string_view str_target{};
  std::string_view str_part_name{};
  std::string_view str_entry{};
};

constexpr auto karr_pct_rows{std::to_array<PctPartRow>({
    {"worksheets/%73heet%31.xml", "/xl/worksheets/sheet%31.xml",
     "xl/worksheets/sheet1.xml"},
    {"/xl/worksheets/sheet%5F2.xml", "/xl/worksheets/sheet_2.xml",
     "xl/worksheets/sheet_2.xml"},
    {"worksheets/../worksheets/sheet%7e3.xml", "/xl/worksheets/sheet%7E3.xml",
     "xl/worksheets/sheet~3.xml"},
    {"worksheets/sheet%GG4.xml", "/xl/worksheets/sheet%GG4.xml",
     "xl/worksheets/sheet%GG4.xml"},
    {"worksheets/sheet5%", "/xl/worksheets/sheet5%", "xl/worksheets/sheet5%"},
    {"worksheets/sheet%7", "/xl/worksheets/sheet%7", "xl/worksheets/sheet%7"},
})};

auto case_xlsx_percent_part() -> int {
  const std::string str_head{
      "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"};
  const std::string str_ns_main{
      "xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\""};
  const std::string str_ns_r{
      "xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/"
      "relationships\""};
  const std::string str_ns_pkg{
      "http://schemas.openxmlformats.org/package/2006/relationships"};
  const std::string str_type_sheet{
      "application/vnd.openxmlformats-officedocument.spreadsheetml."
      "worksheet+xml"};
  std::string str_types{
      str_head +
      "<Types xmlns=\"http://schemas.openxmlformats.org/package/2006/"
      "content-types\">"
      "<Default Extension=\"xml\" ContentType=\"application/xml\"/>"
      "<Override PartName=\"/xl/workbook.xml\" ContentType=\"application/"
      "vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml\"/>"};
  std::string str_workbook{str_head + "<workbook " + str_ns_main + " " +
                           str_ns_r + "><sheets>"};
  std::string str_rels{str_head + "<Relationships xmlns=\"" + str_ns_pkg +
                       "\">"};
  std::vector<ZipSpec> vec_zip;
  for (std::size_t st_i{0}; st_i < karr_pct_rows.size(); ++st_i) {
    const PctPartRow& row{karr_pct_rows[st_i]};
    const char kchr_no{static_cast<char>('1' + st_i)};
    str_types += "<Override PartName=\"" + std::string{row.str_part_name} +
                 "\" ContentType=\"" + str_type_sheet + "\"/>";
    str_workbook += std::string{"<sheet name=\"S"} + kchr_no +
                    "\" sheetId=\"" + kchr_no + "\" r:id=\"rId" + kchr_no +
                    "\"/>";
    str_rels += std::string{"<Relationship Id=\"rId"} + kchr_no +
                "\" Type=\"http://schemas.openxmlformats.org/"
                "officeDocument/2006/relationships/worksheet\" Target=\"" +
                std::string{row.str_target} + "\"/>";
    vec_zip.push_back(ZipSpec{
        std::string{row.str_entry},
        str_head + "<worksheet " + str_ns_main +
            "><sheetData><row r=\"1\"><c r=\"A1\"><v>" + kchr_no +
            "</v></c></row></sheetData></worksheet>",
        0, false});
  }
  str_types += "</Types>";
  str_workbook += "</sheets></workbook>";
  str_rels += "</Relationships>";
  vec_zip.push_back(ZipSpec{"[Content_Types].xml", str_types, 0, false});
  vec_zip.push_back(ZipSpec{"xl/workbook.xml", str_workbook, 0, false});
  vec_zip.push_back(
      ZipSpec{"xl/_rels/workbook.xml.rels", str_rels, 0, false});
  const std::vector<std::byte> vec_pkg{make_zip(vec_zip)};
  bool b_ok{true};
  auto res_wb{cppxls::xlsx::open_xlsx_owned(
      std::vector<std::byte>{vec_pkg}, cppxls::core::OpenMode::eFull, {})};
  if (!res_wb) {
    std::println("percent part: open failed: {}",
                 res_wb.error().str_message);
    return 1;
  }
  if (res_wb->vec_sheets.size() != karr_pct_rows.size()) {
    std::println("percent part: sheet count {} want {}",
                 res_wb->vec_sheets.size(), karr_pct_rows.size());
    b_ok = false;
  }
  for (std::size_t st_i{0};
       b_ok && st_i < std::min(res_wb->vec_sheets.size(), karr_pct_rows.size());
       ++st_i) {
    const auto res_ws{cppxls::xlsx::parse_xlsx_worksheet(*res_wb, st_i)};
    const cppxls::core::Cell* p{res_ws ? sheet_cell(*res_ws, 0, 0) : nullptr};
    const std::string str_want(1, static_cast<char>('1' + st_i));
    if (res_wb->vec_sheets[st_i].str_name != "S" + str_want || p == nullptr ||
        cppxls::core::cell_text(*res_wb, *p).str_value != str_want) {
      std::println("percent part: full pipeline sheet {} wrong", st_i);
      b_ok = false;
    }
  }
  auto res_stream{
      cppxls::xlsx::seq_open_owned(std::vector<std::byte>{vec_pkg}, {})};
  if (!res_stream) {
    std::println("percent part: seq open failed: {}",
                 res_stream.error().str_message);
    return 1;
  }
  for (std::size_t st_i{0}; st_i < karr_pct_rows.size(); ++st_i) {
    const auto res_sheet{cppxls::xlsx::seq_sheet_next(*res_stream)};
    const auto res_cell{cppxls::xlsx::seq_cell_next(*res_stream)};
    const std::string str_want(1, static_cast<char>('1' + st_i));
    if (!res_sheet || !*res_sheet || **res_sheet != "S" + str_want ||
        !res_cell || !*res_cell ||
        (*res_cell)->fp8_value != static_cast<double>(st_i + 1)) {
      std::println("percent part: seq sheet {} wrong", st_i);
      b_ok = false;
    }
  }
  const auto res_end{cppxls::xlsx::seq_sheet_next(*res_stream)};
  if (!res_end || *res_end) {
    std::println("percent part: seq did not end");
    b_ok = false;
  }
  return b_ok ? 0 : 1;
}

auto case_xlsx_err_table() -> int {
  constexpr auto karr_errs{
      std::to_array<std::pair<std::string_view, cppxls::core::CellErr>>({
          {"#NULL!", cppxls::core::CellErr::kNull},
          {"#DIV/0!", cppxls::core::CellErr::kDiv0},
          {"#VALUE!", cppxls::core::CellErr::kValue},
          {"#REF!", cppxls::core::CellErr::kRef},
          {"#NAME?", cppxls::core::CellErr::kName},
          {"#NUM!", cppxls::core::CellErr::kNum},
          {"#N/A", cppxls::core::CellErr::kNA},
          {"#GETTING_DATA", cppxls::core::CellErr::kGettingData},
      })};
  const auto fn_cell_xml{
      [](std::size_t st_i, std::string_view kstr_err) -> std::string {
    return std::string{"<c r=\""} + static_cast<char>('A' + st_i) +
           "1\" t=\"e\"><v>" + std::string{kstr_err} + "</v></c>";
  }};
  const auto fn_check_full{
      [&](const std::vector<std::byte>& vec_pkg,
          std::string_view kstr_tag) -> bool {
    auto res_wb{cppxls::xlsx::open_xlsx_owned(
        std::vector<std::byte>{vec_pkg}, cppxls::core::OpenMode::eFull, {})};
    if (!res_wb) {
      std::println("err table {}: open failed: {}", kstr_tag,
                   res_wb.error().str_message);
      return false;
    }
    const auto res_ws{cppxls::xlsx::parse_xlsx_worksheet(*res_wb, 0)};
    bool b_row{res_ws.has_value()};
    for (std::size_t st_i{0}; st_i < karr_errs.size(); ++st_i) {
      const cppxls::core::Cell* p{res_ws ? sheet_cell(*res_ws, 0, st_i)
                                         : nullptr};
      if (p == nullptr || !p->b_err ||
          p->e_errcode != karr_errs[st_i].second ||
          cppxls::core::cell_text(*res_wb, *p).str_value != "#ERR") {
        std::println("err table {}: full pipeline col {} wrong", kstr_tag,
                     st_i);
        b_row = false;
      }
    }
    return b_row;
  }};
  const auto fn_check_seq{
      [&](const std::vector<std::byte>& vec_pkg,
          std::string_view kstr_tag) -> bool {
    auto res_stream{
        cppxls::xlsx::seq_open_owned(std::vector<std::byte>{vec_pkg}, {})};
    if (!res_stream) {
      std::println("err table {}: seq open failed: {}", kstr_tag,
                   res_stream.error().str_message);
      return false;
    }
    const auto res_sheet{cppxls::xlsx::seq_sheet_next(*res_stream)};
    if (!res_sheet || !*res_sheet) {
      std::println("err table {}: seq sheet missing", kstr_tag);
      return false;
    }
    bool b_row{true};
    for (std::size_t st_i{0}; st_i < karr_errs.size(); ++st_i) {
      const auto res_cell{cppxls::xlsx::seq_cell_next(*res_stream)};
      if (!res_cell || !*res_cell || (*res_cell)->u4_col != st_i ||
          !(*res_cell)->b_err ||
          (*res_cell)->e_errcode != karr_errs[st_i].second) {
        std::println("err table {}: seq col {} wrong", kstr_tag, st_i);
        b_row = false;
      }
    }
    return b_row;
  }};
  std::string str_row{"<row r=\"1\">"};
  for (std::size_t st_i{0}; st_i < karr_errs.size(); ++st_i) {
    str_row += fn_cell_xml(st_i, karr_errs[st_i].first);
  }
  XlsxSpec spec;
  spec.str_sheet1 = "<sheetData>" + str_row + "</row></sheetData>";
  const std::vector<std::byte> vec_pkg{make_xlsx(spec)};
  cppxls::xlsx::WriteWorkbook wb;
  cppxls::xlsx::WriteSheet sheet;
  sheet.str_name = "E";
  for (std::size_t st_i{0}; st_i < karr_errs.size(); ++st_i) {
    cppxls::xlsx::WriteCell cell;
    cell.u4_row = 0;
    cell.u4_col = static_cast<std::uint32_t>(st_i);
    cell.e_kind = cppxls::xlsx::WriteKind::eError;
    cell.e_errcode = karr_errs[st_i].second;
    sheet.vec_cells.push_back(cell);
  }
  wb.vec_sheets.push_back(std::move(sheet));
  const auto res_bytes{cppxls::xlsx::write_workbook_bytes(wb)};
  if (!res_bytes) {
    std::println("err table: write failed: {}",
                 res_bytes.error().str_message);
    return 1;
  }
  const std::vector<std::byte> vec_written{*res_bytes};
  std::string str_part;
  bool b_ok{false};
  auto res_zip{cppxls::xlsx::zip_open_owned(
      std::vector<std::byte>{vec_written})};
  if (res_zip) {
    const auto res_part{
        cppxls::xlsx::zip_read_named(*res_zip, "xl/worksheets/sheet1.xml")};
    if (res_part) {
      str_part.assign(reinterpret_cast<const char*>(res_part->data()),
                      res_part->size());
      b_ok = true;
    }
  }
  if (!b_ok) {
    std::println("err table: written sheet part unreadable");
  }
  for (std::size_t st_i{0}; b_ok && st_i < karr_errs.size(); ++st_i) {
    if (str_part.find(fn_cell_xml(st_i, karr_errs[st_i].first)) ==
        std::string::npos) {
      std::println("err table: written col {} lacks {}", st_i,
                   karr_errs[st_i].first);
      b_ok = false;
    }
  }
  b_ok = fn_check_full(vec_pkg, "read") && b_ok;
  b_ok = fn_check_seq(vec_pkg, "read") && b_ok;
  b_ok = fn_check_full(vec_written, "roundtrip") && b_ok;
  b_ok = fn_check_seq(vec_written, "roundtrip") && b_ok;
  return b_ok ? 0 : 1;
}

auto case_xlsx_workbook_move() -> int {
  static_assert(!std::is_copy_constructible_v<cppxls::core::Workbook>);
  static_assert(!std::is_copy_assignable_v<cppxls::core::Workbook>);
  static_assert(std::is_move_constructible_v<cppxls::core::Workbook>);
  static_assert(std::is_move_assignable_v<cppxls::core::Workbook>);
  XlsxSpec spec;
  spec.str_sst = "<si><t>alpha</t></si><si><t>beta</t></si>";
  spec.str_sheet1 =
      "<sheetData><row r=\"1\"><c r=\"A1\"><v>42.5</v></c>"
      "<c r=\"B1\" t=\"s\"><v>0</v></c></row>"
      "<row r=\"3\"><c r=\"C3\"><v>-7</v></c></row></sheetData>"
      "<mergeCells count=\"1\"><mergeCell ref=\"A5:B6\"/></mergeCells>";
  spec.str_sheet2 =
      "<sheetData><row r=\"2\"><c r=\"B2\" t=\"inlineStr\"><is><t>two</t>"
      "</is></c><c r=\"C2\"><f>B1+1</f><v>3</v></c></row></sheetData>";
  std::string str_before;
  cppxls::core::Workbook wb{};
  {
    auto res_wb{open_xlsx_wb(make_xlsx(spec))};
    if (!res_wb) {
      return 1;
    }
    if (cppxls::core::workbook_attachment(*res_wb) == nullptr) {
      std::println("xlsx workbook has no attachment");
      return 1;
    }
    auto res_before{fn_dump_workbook(*res_wb)};
    if (!res_before) {
      std::println("dump before move failed: {}",
                   res_before.error().str_message);
      return 1;
    }
    str_before = std::move(*res_before);
    wb = std::move(*res_wb);
  }
  const std::string str_want{
      "Sheet1;6x3;merges1;0:0,42.5,0:1,alpha,2:2,-7,4:0,,\n"
      "Sheet2;2x3;merges0;1:1,two,1:2,3,B1+1,\n"};
  if (str_before != str_want) {
    std::println("dump before move unexpected: [{}]", str_before);
    return 1;
  }
  if (cppxls::core::workbook_attachment(wb) == nullptr) {
    std::println("attachment lost on move assignment");
    return 1;
  }
  auto res_after{fn_dump_workbook(wb)};
  if (!res_after || *res_after != str_want) {
    std::println("dump after move assignment differs");
    return 1;
  }
  cppxls::core::Workbook wb_again{std::move(wb)};
  if (cppxls::core::workbook_attachment(wb_again) == nullptr) {
    std::println("attachment lost on move construction");
    return 1;
  }
  auto res_again{fn_dump_workbook(wb_again)};
  if (!res_again || *res_again != str_want) {
    std::println("dump after move construction differs");
    return 1;
  }
  const cppxls::core::Workbook wb_default{};
  if (cppxls::core::workbook_attachment(wb_default) != nullptr) {
    std::println("default workbook has an attachment");
    return 1;
  }
  const auto res_none{cppxls::xlsx::parse_xlsx_worksheet(wb_default, 0)};
  if (res_none ||
      res_none.error().u1_code != cppxls::core::ErrorCode::kInvalid) {
    std::println("workbook without attachment accepted");
    return 1;
  }
  return 0;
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
  if (res_xls.error().u1_code != cppxls::core::ErrorCode::kParse) {
    std::println("xls entry on an xlsx workbook: {} [{}]",
                 cppxls::core::error_text(res_xls.error().u1_code),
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

auto case_write_fast_long_label() -> int {
  cppxls::xls::WriteWorkbook wb;
  cppxls::xls::WriteSheet sheet;
  sheet.str_name = "S";
  sheet.vec_cells = {cppxls::xls::WriteCell{
      .u4_row = 0, .u4_col = 0, .opt_str = std::string(4200, 'x')}};
  wb.vec_sheets = {sheet};
  const auto res_full{cppxls::xls::write_workbook_bytes(wb)};
  if (res_full ||
      res_full.error().u1_code != cppxls::core::ErrorCode::kInvalid) {
    std::println("full mode accepted long label");
    return 1;
  }
  const auto res_fast{cppxls::xls::write_workbook_bytes(
      wb, cppxls::xls::SaveMode::eFastWrite)};
  if (res_fast ||
      res_fast.error().u1_code != cppxls::core::ErrorCode::kInvalid) {
    std::println("fast mode accepted long label");
    return 1;
  }
  return 0;
}

auto case_xlsx_write_roundtrip() -> int {
  cppxls::xlsx::WriteWorkbook wb;
  cppxls::xlsx::WriteSheet sheet;
  sheet.str_name = "Data";
  sheet.vec_cells = {cppxls::xlsx::WriteCell{.u4_row = 0, .u4_col = 0,
                                             .fp8_value = 1.5},
                     cppxls::xlsx::WriteCell{.u4_row = 0, .u4_col = 1,
                                             .fp8_value = -3.0}};
  wb.vec_sheets = {sheet};
  const auto res{cppxls::xlsx::write_workbook_bytes(wb)};
  if (!res) {
    std::println("write failed: {}", res.error().str_message);
    return 1;
  }
  auto res_wb2{open_xlsx_wb(*res)};
  if (!res_wb2) {
    return 1;
  }
  const cppxls::core::Workbook wb2{std::move(*res_wb2)};
  if (!wb2.b_xlsx || wb2.vec_sheets.size() != 1 ||
      wb2.vec_sheets[0].str_name != "Data") {
    std::println("globals wrong");
    return 1;
  }
  const auto ws{cppxls::xlsx::parse_xlsx_worksheet(wb2, 0)};
  if (!ws) {
    std::println("parse failed: {}", ws.error().str_message);
    return 1;
  }
  if (cppxls::core::worksheet_row_count(*ws) != 1 ||
      cppxls::core::worksheet_col_count(*ws) != 2) {
    std::println("dims wrong");
    return 1;
  }
  const cppxls::core::Cell* p_a1{sheet_cell(*ws, 0, 0)};
  const cppxls::core::Cell* p_b1{sheet_cell(*ws, 0, 1)};
  if (p_a1 == nullptr || p_b1 == nullptr ||
      p_a1->fp8_value != 1.5 || p_b1->fp8_value != -3.0 ||
      p_a1->e_id != cppxls::core::Record::kNumber ||
      p_b1->e_id != cppxls::core::Record::kNumber) {
    std::println("cells wrong");
    return 1;
  }
  return 0;
}

auto case_xlsx_write_types() -> int {
  cppxls::xlsx::WriteWorkbook wb;
  cppxls::xlsx::WriteSheet sheet;
  sheet.str_name = "T";
  sheet.vec_cells = {
      cppxls::xlsx::WriteCell{.u4_row = 0, .u4_col = 0, .fp8_value = 1e30},
      cppxls::xlsx::WriteCell{.u4_row = 0,
                              .u4_col = 1,
                              .e_kind = cppxls::xlsx::WriteKind::eText,
                              .str_text = "a<b>&\"'c"},
      cppxls::xlsx::WriteCell{.u4_row = 0,
                              .u4_col = 2,
                              .e_kind = cppxls::xlsx::WriteKind::eText,
                              .str_text = "中文🚀"},
      cppxls::xlsx::WriteCell{.u4_row = 1,
                              .u4_col = 0,
                              .e_kind = cppxls::xlsx::WriteKind::eBool,
                              .fp8_value = 1.0},
      cppxls::xlsx::WriteCell{.u4_row = 1,
                              .u4_col = 1,
                              .e_kind = cppxls::xlsx::WriteKind::eBool},
      cppxls::xlsx::WriteCell{.u4_row = 1,
                              .u4_col = 2,
                              .e_kind = cppxls::xlsx::WriteKind::eError,
                              .e_errcode = cppxls::core::CellErr::kDiv0},
      cppxls::xlsx::WriteCell{.u4_row = 1,
                              .u4_col = 3,
                              .e_kind = cppxls::xlsx::WriteKind::eError,
                              .e_errcode = cppxls::core::CellErr::kGettingData},
      cppxls::xlsx::WriteCell{.u4_row = 2,
                              .u4_col = 0,
                              .e_kind = cppxls::xlsx::WriteKind::eText,
                              .str_text = " pad "}};
  wb.vec_sheets = {sheet};
  const auto res{cppxls::xlsx::write_workbook_bytes(wb)};
  if (!res) {
    std::println("write failed: {}", res.error().str_message);
    return 1;
  }
  auto res_wb2{open_xlsx_wb(*res)};
  if (!res_wb2) {
    return 1;
  }
  const cppxls::core::Workbook wb2{std::move(*res_wb2)};
  const auto ws{cppxls::xlsx::parse_xlsx_worksheet(wb2, 0)};
  if (!ws) {
    std::println("parse failed: {}", ws.error().str_message);
    return 1;
  }
  const cppxls::core::Cell* p_num{sheet_cell(*ws, 0, 0)};
  const cppxls::core::Cell* p_esc{sheet_cell(*ws, 0, 1)};
  const cppxls::core::Cell* p_uni{sheet_cell(*ws, 0, 2)};
  const cppxls::core::Cell* p_true{sheet_cell(*ws, 1, 0)};
  const cppxls::core::Cell* p_false{sheet_cell(*ws, 1, 1)};
  const cppxls::core::Cell* p_div{sheet_cell(*ws, 1, 2)};
  const cppxls::core::Cell* p_get{sheet_cell(*ws, 1, 3)};
  const cppxls::core::Cell* p_pad{sheet_cell(*ws, 2, 0)};
  if (p_num == nullptr || p_num->fp8_value != 1e30 ||
      p_num->e_id != cppxls::core::Record::kNumber) {
    std::println("number wrong");
    return 1;
  }
  if (p_esc == nullptr || p_esc->opt_str != "a<b>&\"'c") {
    std::println("escape wrong");
    return 1;
  }
  if (p_uni == nullptr || p_uni->opt_str != "中文🚀") {
    std::println("unicode wrong");
    return 1;
  }
  if (p_true == nullptr || !p_true->b_bool || p_true->fp8_value != 1.0) {
    std::println("bool true wrong");
    return 1;
  }
  if (p_false == nullptr || !p_false->b_bool || p_false->fp8_value != 0.0) {
    std::println("bool false wrong");
    return 1;
  }
  if (p_div == nullptr || !p_div->b_err
      || p_div->e_errcode != cppxls::core::CellErr::kDiv0) {
    std::println("error div wrong");
    return 1;
  }
  if (p_get == nullptr || !p_get->b_err
      || p_get->e_errcode != cppxls::core::CellErr::kGettingData) {
    std::println("error getting wrong");
    return 1;
  }
  if (p_pad == nullptr || p_pad->opt_str != " pad ") {
    std::println("padding wrong");
    return 1;
  }
  return 0;
}

auto case_xlsx_write_structure() -> int {
  cppxls::xlsx::WriteWorkbook wb;
  wb.b_1904 = true;
  cppxls::xlsx::WriteSheet sheet_a;
  sheet_a.str_name = "总表";
  sheet_a.vec_cells = {cppxls::xlsx::WriteCell{.u4_row = 0,
                                               .u4_col = 0,
                                               .fp8_value = 45000.0},
                       cppxls::xlsx::WriteCell{.u4_row = 5,
                                               .u4_col = 16383,
                                               .fp8_value = 2.5}};
  cppxls::xlsx::WriteSheet sheet_b;
  sheet_b.str_name = "隐藏表";
  sheet_b.e_visibility = cppxls::core::SheetVisibility::kHidden;
  sheet_b.vec_cells = {cppxls::xlsx::WriteCell{.u4_row = 1, .u4_col = 1,
                                               .fp8_value = 7.0}};
  cppxls::xlsx::WriteSheet sheet_c;
  sheet_c.str_name = "深度隐藏";
  sheet_c.e_visibility = cppxls::core::SheetVisibility::kVeryHidden;
  wb.vec_sheets = {sheet_a, sheet_b, sheet_c};
  const auto res{cppxls::xlsx::write_workbook_bytes(wb)};
  if (!res) {
    std::println("write failed: {}", res.error().str_message);
    return 1;
  }
  auto res_wb2{open_xlsx_wb(*res)};
  if (!res_wb2) {
    return 1;
  }
  const cppxls::core::Workbook wb2{std::move(*res_wb2)};
  if (!wb2.b_1904 || wb2.vec_sheets.size() != 3 ||
      wb2.vec_sheets[0].str_name != "总表" ||
      wb2.vec_sheets[0].e_visibility !=
          cppxls::core::SheetVisibility::kVisible ||
      wb2.vec_sheets[1].str_name != "隐藏表" ||
      wb2.vec_sheets[1].e_visibility !=
          cppxls::core::SheetVisibility::kHidden ||
      wb2.vec_sheets[2].str_name != "深度隐藏" ||
      wb2.vec_sheets[2].e_visibility !=
          cppxls::core::SheetVisibility::kVeryHidden) {
    std::println("globals wrong");
    return 1;
  }
  const auto ws{cppxls::xlsx::parse_xlsx_worksheet(wb2, 0)};
  if (!ws) {
    std::println("parse failed: {}", ws.error().str_message);
    return 1;
  }
  if (cppxls::core::worksheet_row_count(*ws) != 6 ||
      cppxls::core::worksheet_col_count(*ws) != 16384) {
    std::println("dims wrong: {}x{}",
                 cppxls::core::worksheet_row_count(*ws),
                 cppxls::core::worksheet_col_count(*ws));
    return 1;
  }
  const cppxls::core::Cell* p_a1{sheet_cell(*ws, 0, 0)};
  const cppxls::core::Cell* p_xfd6{sheet_cell(*ws, 5, 16383)};
  if (p_a1 == nullptr || p_a1->fp8_value != 45000.0 ||
      p_xfd6 == nullptr || p_xfd6->fp8_value != 2.5) {
    std::println("cells wrong");
    return 1;
  }
  return 0;
}

auto write_rejects(const cppxls::xlsx::WriteWorkbook& wb) -> bool {
  const auto res{cppxls::xlsx::write_workbook_bytes(wb)};
  return !res && res.error().u1_code == cppxls::core::ErrorCode::kInvalid;
}

auto case_xlsx_write_invalid() -> int {
  cppxls::xlsx::WriteWorkbook wb_empty;
  if (!write_rejects(wb_empty)) {
    std::println("empty workbook accepted");
    return 1;
  }
  cppxls::xlsx::WriteSheet sheet;
  sheet.str_name = "S";
  sheet.vec_cells = {cppxls::xlsx::WriteCell{}};
  cppxls::xlsx::WriteWorkbook wb_ok;
  wb_ok.vec_sheets = {sheet};
  const auto res_ok{cppxls::xlsx::write_workbook_bytes(wb_ok)};
  if (!res_ok || res_ok->empty()) {
    std::println("baseline write broken");
    return 1;
  }
  cppxls::xlsx::WriteWorkbook wb_bad{wb_ok};
  wb_bad.vec_sheets[0].str_name.clear();
  if (!write_rejects(wb_bad)) {
    std::println("empty name accepted");
    return 1;
  }
  wb_bad = wb_ok;
  wb_bad.vec_sheets[0].str_name = std::string(32, 'x');
  if (!write_rejects(wb_bad)) {
    std::println("long name accepted");
    return 1;
  }
  wb_bad = wb_ok;
  wb_bad.vec_sheets[0].str_name = "a:b";
  if (!write_rejects(wb_bad)) {
    std::println("bad char name accepted");
    return 1;
  }
  wb_bad = wb_ok;
  wb_bad.vec_sheets[0].str_name = "'S'";
  if (!write_rejects(wb_bad)) {
    std::println("quoted name accepted");
    return 1;
  }
  wb_bad = wb_ok;
  wb_bad.vec_sheets.push_back(sheet);
  wb_bad.vec_sheets[1].str_name = "s";
  if (!write_rejects(wb_bad)) {
    std::println("dup name accepted");
    return 1;
  }
  wb_bad = wb_ok;
  wb_bad.vec_sheets[0].e_visibility =
      static_cast<cppxls::core::SheetVisibility>(3);
  if (!write_rejects(wb_bad)) {
    std::println("bad visibility accepted");
    return 1;
  }
  wb_bad = wb_ok;
  wb_bad.vec_sheets[0].vec_cells[0].u4_row = 1048576;
  if (!write_rejects(wb_bad)) {
    std::println("row overflow accepted");
    return 1;
  }
  wb_bad = wb_ok;
  wb_bad.vec_sheets[0].vec_cells[0].u4_col = 16384;
  if (!write_rejects(wb_bad)) {
    std::println("col overflow accepted");
    return 1;
  }
  wb_bad = wb_ok;
  wb_bad.vec_sheets[0].vec_cells[0].fp8_value =
      std::numeric_limits<double>::quiet_NaN();
  if (!write_rejects(wb_bad)) {
    std::println("nan accepted");
    return 1;
  }
  wb_bad = wb_ok;
  wb_bad.vec_sheets[0].vec_cells[0].e_kind = cppxls::xlsx::WriteKind::eError;
  wb_bad.vec_sheets[0].vec_cells[0].e_errcode =
      static_cast<cppxls::core::CellErr>(0x99);
  if (!write_rejects(wb_bad)) {
    std::println("bad error code accepted");
    return 1;
  }
  wb_bad = wb_ok;
  wb_bad.vec_sheets[0].vec_cells[0].e_kind = cppxls::xlsx::WriteKind::eText;
  wb_bad.vec_sheets[0].vec_cells[0].str_text = std::string(32768, 'x');
  if (!write_rejects(wb_bad)) {
    std::println("long text accepted");
    return 1;
  }
  wb_bad = wb_ok;
  wb_bad.vec_sheets[0].vec_cells[0].e_kind = cppxls::xlsx::WriteKind::eText;
  wb_bad.vec_sheets[0].vec_cells[0].str_text = std::string(32767, 'x');
  if (write_rejects(wb_bad)) {
    std::println("32767 text rejected");
    return 1;
  }
  wb_bad = wb_ok;
  wb_bad.vec_sheets[0].vec_cells[0].e_kind = cppxls::xlsx::WriteKind::eText;
  std::string str_cjk{};
  str_cjk.reserve(60000);
  for (int i{0}; i < 20000; ++i) {
    str_cjk += "中";
  }
  wb_bad.vec_sheets[0].vec_cells[0].str_text = std::move(str_cjk);
  if (write_rejects(wb_bad)) {
    std::println("cjk under char limit rejected");
    return 1;
  }
  wb_bad = wb_ok;
  wb_bad.vec_sheets[0].vec_cells.push_back(
      cppxls::xlsx::WriteCell{.u4_row = 0, .u4_col = 0, .fp8_value = 9.0});
  if (!write_rejects(wb_bad)) {
    std::println("dup coords accepted");
    return 1;
  }
  wb_bad = wb_ok;
  wb_bad.vec_sheets[0].vec_cells[0].e_kind = cppxls::xlsx::WriteKind::eText;
  wb_bad.vec_sheets[0].vec_cells[0].str_text = "a\x01" "b";
  if (!write_rejects(wb_bad)) {
    std::println("control char accepted");
    return 1;
  }
  wb_bad = wb_ok;
  wb_bad.vec_sheets[0].vec_cells[0].e_kind = cppxls::xlsx::WriteKind::eText;
  wb_bad.vec_sheets[0].vec_cells[0].str_text = "a\tb\nc\rd";
  if (write_rejects(wb_bad)) {
    std::println("tab newline rejected");
    return 1;
  }
  wb_bad = wb_ok;
  wb_bad.vec_sheets[0].vec_cells[0].e_kind = cppxls::xlsx::WriteKind::eText;
  wb_bad.vec_sheets[0].vec_cells[0].str_text = "a\xF5\x80\x80\x80";
  if (!write_rejects(wb_bad)) {
    std::println("utf8 f5 lead accepted");
    return 1;
  }
  wb_bad = wb_ok;
  wb_bad.vec_sheets[0].vec_cells[0].e_kind = cppxls::xlsx::WriteKind::eText;
  wb_bad.vec_sheets[0].vec_cells[0].str_text = "a\x80" "b";
  if (!write_rejects(wb_bad)) {
    std::println("utf8 lone continuation accepted");
    return 1;
  }
  wb_bad = wb_ok;
  wb_bad.vec_sheets[0].vec_cells[0].e_kind = cppxls::xlsx::WriteKind::eText;
  wb_bad.vec_sheets[0].vec_cells[0].str_text = "a\xED\xA0\x80" "b";
  if (!write_rejects(wb_bad)) {
    std::println("utf8 surrogate accepted");
    return 1;
  }
  wb_bad = wb_ok;
  wb_bad.vec_sheets[0].vec_cells[0].e_kind = cppxls::xlsx::WriteKind::eBool;
  wb_bad.vec_sheets[0].vec_cells[0].fp8_value =
      std::numeric_limits<double>::quiet_NaN();
  if (!write_rejects(wb_bad)) {
    std::println("bool nan accepted");
    return 1;
  }
  wb_bad = wb_ok;
  wb_bad.vec_sheets[0].str_name = "a\x80" "b";
  if (!write_rejects(wb_bad)) {
    std::println("bad utf8 name accepted");
    return 1;
  }
  constexpr std::array<std::string_view, 7> karr_after_eol{
      "\t\x80", "a\n\xC0\xAF", "\r\xED\xA0\x80", "\t\xF5", "x\t\ry\xE4\xB8",
      "\n\x80", "a\tb\xFF"};
  for (const std::string_view kstr_bad : karr_after_eol) {
    wb_bad = wb_ok;
    wb_bad.vec_sheets[0].vec_cells[0].e_kind = cppxls::xlsx::WriteKind::eText;
    wb_bad.vec_sheets[0].vec_cells[0].str_text = std::string{kstr_bad};
    if (!write_rejects(wb_bad)) {
      std::print("invalid utf-8 after tab/newline/cr accepted:");
      for (const char ch : kstr_bad) {
        std::print(" {:02X}", static_cast<unsigned char>(ch));
      }
      std::println("");
      return 1;
    }
  }
  wb_bad = wb_ok;
  wb_bad.vec_sheets[0].vec_cells[0].e_kind = cppxls::xlsx::WriteKind::eText;
  wb_bad.vec_sheets[0].vec_cells[0].str_text =
      "a\t\xE4\xB8\xAD\nb\r\xF0\x9F\x98\x80";
  if (write_rejects(wb_bad)) {
    std::println("valid utf-8 after tab/newline/cr rejected");
    return 1;
  }
  cppxls::xlsx::WriteWorkbook wb_many;
  wb_many.vec_sheets.resize(65001);
  for (std::size_t st_i{0}; st_i < wb_many.vec_sheets.size(); ++st_i) {
    wb_many.vec_sheets[st_i].str_name = std::format("S{}", st_i);
  }
  if (!write_rejects(wb_many)) {
    std::println("too many sheets accepted");
    return 1;
  }
  return 0;
}

auto case_xlsx_write_crossfmt() -> int {
  cppxls::xls::WriteWorkbook wb_src;
  cppxls::xls::WriteSheet sheet_src;
  sheet_src.str_name = "X";
  sheet_src.vec_cells = {
      cppxls::xls::WriteCell{.u4_row = 0, .u4_col = 0, .fp8_value = 3.25},
      cppxls::xls::WriteCell{.u4_row = 0, .u4_col = 1,
                             .opt_str = std::string("跨格式")},
      cppxls::xls::WriteCell{.u4_row = 1, .u4_col = 0, .fp8_value = -0.5}};
  wb_src.vec_sheets = {sheet_src};
  const auto res_xls{cppxls::xls::write_workbook_bytes(wb_src)};
  if (!res_xls) {
    std::println("xls write failed: {}", res_xls.error().str_message);
    return 1;
  }
  const auto res_open{cppxls::xls::open_workbook_buffer(*res_xls)};
  if (!res_open) {
    std::println("xls open failed: {}", res_open.error().str_message);
    return 1;
  }
  const auto ws_src{cppxls::xls::parse_worksheet(*res_open, 0)};
  if (!ws_src) {
    std::println("xls parse failed");
    return 1;
  }
  cppxls::xlsx::WriteWorkbook wb_dst;
  cppxls::xlsx::WriteSheet sheet_dst;
  sheet_dst.str_name = (*res_open).vec_sheets[0].str_name;
  for (const cppxls::core::RowData& row : ws_src->vec_rows) {
    for (const cppxls::core::Cell& cell : row.vec_cells) {
      if (cell.opt_str.has_value()) {
        sheet_dst.vec_cells.push_back(cppxls::xlsx::WriteCell{
            .u4_row = cell.u4_row, .u4_col = cell.u4_col,
            .e_kind = cppxls::xlsx::WriteKind::eText,
            .str_text = *cell.opt_str});
      } else {
        sheet_dst.vec_cells.push_back(cppxls::xlsx::WriteCell{
            .u4_row = cell.u4_row, .u4_col = cell.u4_col,
            .fp8_value = cell.fp8_value});
      }
    }
  }
  wb_dst.vec_sheets = {sheet_dst};
  const auto res_xlsx{cppxls::xlsx::write_workbook_bytes(wb_dst)};
  if (!res_xlsx) {
    std::println("xlsx write failed: {}", res_xlsx.error().str_message);
    return 1;
  }
  auto res_wb2{open_xlsx_wb(*res_xlsx)};
  if (!res_wb2) {
    return 1;
  }
  const cppxls::core::Workbook wb2{std::move(*res_wb2)};
  const auto ws{cppxls::xlsx::parse_xlsx_worksheet(wb2, 0)};
  if (!ws) {
    std::println("xlsx parse failed: {}", ws.error().str_message);
    return 1;
  }
  if (wb2.vec_sheets[0].str_name != "X" ||
      cppxls::core::worksheet_row_count(*ws) != 2 ||
      cppxls::core::worksheet_col_count(*ws) != 2) {
    std::println("crossfmt dims wrong");
    return 1;
  }
  const cppxls::core::Cell* p_a1{sheet_cell(*ws, 0, 0)};
  const cppxls::core::Cell* p_b1{sheet_cell(*ws, 0, 1)};
  const cppxls::core::Cell* p_a2{sheet_cell(*ws, 1, 0)};
  if (p_a1 == nullptr || p_a1->fp8_value != 3.25 ||
      p_b1 == nullptr || p_b1->opt_str != "跨格式" ||
      p_a2 == nullptr || p_a2->fp8_value != -0.5) {
    std::println("crossfmt cells wrong");
    return 1;
  }
  return 0;
}

auto case_xlsx_write_file() -> int {
  const std::filesystem::path pth{"xlsx_write_case.tmp"};
  std::error_code ec_remove{};
  std::filesystem::remove(pth, ec_remove);
  cppxls::xlsx::WriteWorkbook wb;
  cppxls::xlsx::WriteSheet sheet;
  sheet.str_name = "F";
  sheet.vec_cells = {cppxls::xlsx::WriteCell{.u4_row = 0, .u4_col = 0,
                                             .fp8_value = 11.0}};
  wb.vec_sheets = {sheet};
  const auto res{cppxls::xlsx::write_workbook_file(pth, wb)};
  if (!res) {
    std::println("file write failed: {}", res.error().str_message);
    return 1;
  }
  const auto res_open{
      cppxls::xlsx::open_xlsx_file(pth, cppxls::core::OpenMode::eFull, "")};
  bool b_ok{false};
  if (res_open) {
    const auto ws{cppxls::xlsx::parse_xlsx_worksheet(*res_open, 0)};
    const cppxls::core::Cell* p_a1{ws ? sheet_cell(*ws, 0, 0) : nullptr};
    b_ok = ws && p_a1 != nullptr && p_a1->fp8_value == 11.0;
  }
  std::filesystem::remove(pth, ec_remove);
  if (!b_ok) {
    std::println("file roundtrip wrong");
    return 1;
  }
  return 0;
}

auto case_xlsx_write_zip_overflow() -> int {
  constexpr std::uint32_t kU4Seed{0x9E3779B9};
  const auto fn_items{[](std::size_t st_count, std::size_t st_size) {
    std::vector<cppxls::xlsx::detail::ZipItem> vec_items;
    std::uint32_t u4_state{kU4Seed};
    for (std::size_t st_i{0}; st_i < st_count; ++st_i) {
      std::string str_data;
      for (std::size_t st_j{0}; st_j < st_size; ++st_j) {
        u4_state = u4_state * 1664525u + 1013904223u;
        str_data.push_back(static_cast<char>(0x20u + (u4_state >> 27) % 95u));
      }
      vec_items.push_back(cppxls::xlsx::detail::ZipItem{
          std::format("e{}.bin", st_i), std::move(str_data)});
    }
    return vec_items;
  }};
  const auto fn_reject{
      [&](std::size_t st_count, std::size_t st_size, std::uint64_t u8_max,
          std::string_view str_msg) -> bool {
        const auto res{cppxls::xlsx::detail::zip_pack(
            fn_items(st_count, st_size), u8_max)};
        if (res ||
            res.error().u1_code != cppxls::core::ErrorCode::kInvalid ||
            res.error().str_message != str_msg) {
          std::println("max {}: {} (want {})", u8_max,
                       res ? std::string{"accepted"}
                           : res.error().str_message,
                       str_msg);
          return false;
        }
        return true;
      }};
  const auto fn_accept{
      [&](std::size_t st_count, std::size_t st_size, std::uint64_t u8_max)
          -> bool {
        const auto res{cppxls::xlsx::detail::zip_pack(
            fn_items(st_count, st_size), u8_max)};
        if (!res) {
          std::println("max {}: rejected: {}", u8_max,
                       res.error().str_message);
          return false;
        }
        auto res_zip{
            cppxls::xlsx::zip_open_owned(std::vector<std::byte>{*res})};
        if (!res_zip || res_zip->vec_entries.size() != st_count) {
          std::println("max {}: package not readable", u8_max);
          return false;
        }
        for (const cppxls::xlsx::detail::ZipItem& item :
             fn_items(st_count, st_size)) {
          const auto res_read{
              cppxls::xlsx::zip_read_named(*res_zip, item.str_name)};
          if (!res_read) {
            std::println("max {}: entry {} missing", u8_max, item.str_name);
            return false;
          }
          const std::string str_got{
              reinterpret_cast<const char*>(res_read->data()),
              res_read->size()};
          if (str_got != item.str_data) {
            std::println("max {}: entry {} reads back wrong", u8_max,
                         item.str_name);
            return false;
          }
        }
        return true;
      }};
  constexpr std::uint64_t kU8Real{0xFFFFFFFF};
  bool b_ok{true};
  b_ok = fn_accept(2, 200, kU8Real) && b_ok;
  b_ok = fn_accept(1, 100, 200) && b_ok;
  b_ok = fn_reject(1, 101, 100, "zip entry too large") && b_ok;
  const auto res_pack{cppxls::xlsx::detail::zip_pack(fn_items(2, 20), kU8Real)};
  if (!res_pack) {
    std::println("baseline package not packed");
    return 1;
  }
  const auto res_base{cppxls::xlsx::zip_open_owned(
      std::vector<std::byte>{*res_pack})};
  if (!res_base || res_base->vec_entries.size() != 2) {
    std::println("baseline package unreadable");
    return 1;
  }
  const cppxls::xlsx::ZipEntry& entry_second{res_base->vec_entries[1]};
  const std::uint64_t kU8Second{entry_second.u4_local_off};
  const std::uint64_t kU8CentralOff{
      entry_second.u4_local_off + 30 + entry_second.str_name.size() +
      entry_second.u4_size_comp};
  b_ok = fn_reject(2, 20, kU8Second - 1, "zip entry offset too large") &&
         b_ok;
  b_ok = fn_reject(2, 20, kU8Second, "zip directory too large") && b_ok;
  b_ok = fn_reject(2, 20, kU8CentralOff - 1, "zip directory too large") &&
         b_ok;
  b_ok = fn_accept(2, 20, kU8CentralOff) && b_ok;
  const auto res_pack_empty{
      cppxls::xlsx::detail::zip_pack(fn_items(3, 0), kU8Real)};
  if (!res_pack_empty) {
    std::println("baseline empty package not packed");
    return 1;
  }
  const auto res_empty{cppxls::xlsx::zip_open_owned(
      std::vector<std::byte>{*res_pack_empty})};
  if (!res_empty || res_empty->vec_entries.size() != 3) {
    std::println("baseline empty package unreadable");
    return 1;
  }
  const cppxls::xlsx::ZipEntry& entry_last{res_empty->vec_entries[2]};
  const std::uint64_t kU8EmptyCentralOff{
      entry_last.u4_local_off + 30 + entry_last.str_name.size()};
  const std::uint64_t kU8EmptyCentralSize{
      3 * (46 + entry_last.str_name.size())};
  b_ok = fn_reject(3, 0, kU8EmptyCentralOff, "zip directory too large") &&
         b_ok;
  b_ok = fn_accept(3, 0, kU8EmptyCentralSize) && b_ok;
  return b_ok ? 0 : 1;
}

auto case_xlsx_write_eol_roundtrip() -> int {
  constexpr std::array<std::string_view, 9> karr_text{
      "a\rb", "a\r\nb", "a\nb", "a\tb", "\r", " \r ", "l1\r\nl2\nl3\rl4",
      "<&\">\r'\t\n", "  x\r\n"};
  cppxls::xlsx::WriteWorkbook wb_eol{};
  cppxls::xlsx::WriteSheet sheet_eol{};
  sheet_eol.str_name = "E";
  for (std::size_t st_i{0}; st_i < karr_text.size(); ++st_i) {
    sheet_eol.vec_cells.push_back(cppxls::xlsx::WriteCell{
        .u4_row = 0,
        .u4_col = static_cast<std::uint32_t>(st_i),
        .e_kind = cppxls::xlsx::WriteKind::eText,
        .str_text = std::string{karr_text[st_i]}});
  }
  wb_eol.vec_sheets = {std::move(sheet_eol)};
  const auto res{cppxls::xlsx::write_workbook_bytes(wb_eol)};
  if (!res) {
    std::println("write failed: {}", res.error().str_message);
    return 1;
  }
  auto res_zip{cppxls::xlsx::zip_open_owned(std::vector<std::byte>{*res})};
  if (!res_zip) {
    std::println("package re-open failed: {}", res_zip.error().str_message);
    return 1;
  }
  const auto res_xml{
      cppxls::xlsx::zip_read_named(*res_zip, "xl/worksheets/sheet1.xml")};
  if (!res_xml) {
    std::println("sheet part read failed: {}", res_xml.error().str_message);
    return 1;
  }
  const std::string str_xml{
      reinterpret_cast<const char*>(res_xml->data()), res_xml->size()};
  std::size_t st_cr{0};
  for (const std::string_view kstr_text : karr_text) {
    st_cr += static_cast<std::size_t>(std::ranges::count(kstr_text, '\r'));
  }
  std::size_t st_ref{0};
  for (std::size_t st_pos{str_xml.find("&#13;")};
       st_pos != std::string::npos;
       st_pos = str_xml.find("&#13;", st_pos + 5)) {
    st_ref += 1;
  }
  const std::size_t st_raw{
      static_cast<std::size_t>(std::ranges::count(str_xml, '\r'))};
  bool b_ok{true};
  if (st_raw != 0 || st_ref != st_cr) {
    std::println("sheet xml raw cr {} reference {} want 0 and {}", st_raw,
                 st_ref, st_cr);
    b_ok = false;
  }
  auto res_wb_back{open_xlsx_wb(*res)};
  if (!res_wb_back) {
    return 1;
  }
  const cppxls::core::Workbook wb_back{std::move(*res_wb_back)};
  auto res_ws{cppxls::xlsx::parse_xlsx_worksheet(wb_back, 0)};
  if (!res_ws) {
    std::println("parse failed: {}", res_ws.error().str_message);
    return 1;
  }
  for (std::size_t st_i{0}; st_i < karr_text.size(); ++st_i) {
    const cppxls::core::Cell* p_cell{sheet_cell(*res_ws, 0, st_i)};
    if (p_cell == nullptr || p_cell->opt_str != karr_text[st_i]) {
      std::println("full pipeline cell {} wrong: [{}]", st_i,
                   p_cell && p_cell->opt_str ? *p_cell->opt_str
                                             : std::string{"<none>"});
      b_ok = false;
    }
  }
  auto res_seq{cppxls::xlsx::seq_open_owned(std::vector<std::byte>{*res}, {})};
  if (!res_seq) {
    std::println("seq open failed: {}", res_seq.error().str_message);
    return 1;
  }
  const auto res_sheet{cppxls::xlsx::seq_sheet_next(*res_seq)};
  if (!res_sheet || !*res_sheet) {
    std::println("seq sheet missing");
    return 1;
  }
  for (std::size_t st_i{0}; st_i < karr_text.size(); ++st_i) {
    const auto res_cell{cppxls::xlsx::seq_cell_next(*res_seq)};
    if (!res_cell || !*res_cell ||
        (*res_cell)->e_id != cppxls::core::Record::kLabel ||
        (*res_cell)->u4_row != 0 ||
        (*res_cell)->u4_col != static_cast<std::uint32_t>(st_i) ||
        (*res_cell)->str_text != karr_text[st_i]) {
      std::println("seq cell {} wrong: [{}]", st_i,
                   res_cell && *res_cell ? std::string{(*res_cell)->str_text}
                                         : std::string{"<none>"});
      b_ok = false;
    }
  }
  return b_ok ? 0 : 1;
}

auto case_xlsx_seq_part_missing() -> int {
  const auto fn_without{
      [](const std::vector<std::byte>& vec_full, std::string_view kstr_drop)
          -> std::vector<std::byte> {
    auto res_zip{
        cppxls::xlsx::zip_open_owned(std::vector<std::byte>{vec_full})};
    if (!res_zip) {
      return {};
    }
    std::vector<ZipSpec> vec_zip;
    for (const cppxls::xlsx::ZipEntry& entry : res_zip->vec_entries) {
      if (entry.str_name == kstr_drop) {
        continue;
      }
      const auto res_bytes{cppxls::xlsx::zip_read(*res_zip, entry)};
      if (!res_bytes) {
        return {};
      }
      vec_zip.push_back(ZipSpec{
          entry.str_name,
          std::string{reinterpret_cast<const char*>(res_bytes->data()),
                      res_bytes->size()},
          0, false});
    }
    return make_zip(vec_zip);
  }};
  const auto fn_describe{
      [](const auto& res_in) -> std::pair<bool, std::string> {
    if (res_in) {
      return {true, std::string{}};
    }
    return {false,
            std::string{cppxls::core::error_text(res_in.error().u1_code)} +
                " " + res_in.error().str_message};
  }};
  const std::string str_code{
      cppxls::core::error_text(cppxls::core::ErrorCode::kStreamNotFound)};
  const std::filesystem::path pth{"xlsx_seq_missing.tmp"};
  bool b_ok{true};
  const std::vector<std::byte> vec_full{make_xlsx(XlsxSpec{})};
  for (const std::string_view kstr_drop : std::array<std::string_view, 3>{
           "[Content_Types].xml", "xl/workbook.xml",
           "xl/_rels/workbook.xml.rels"}) {
    const std::vector<std::byte> vec_pkg{fn_without(vec_full, kstr_drop)};
    const std::pair<bool, std::string> pair_want{
        false, str_code + " xlsx: part not found: " + std::string{kstr_drop}};
    const auto res_pipeline{cppxls::xlsx::open_xlsx_owned(
        std::vector<std::byte>{vec_pkg}, cppxls::core::OpenMode::eFull, {})};
    const auto pair_pipeline{fn_describe(res_pipeline)};
    if (pair_pipeline != pair_want) {
      std::println("full pipeline drop [{}]: accepted {} got [{}]", kstr_drop,
                   pair_pipeline.first, pair_pipeline.second);
      b_ok = false;
    }
    const auto res_owned{
        cppxls::xlsx::seq_open_owned(std::vector<std::byte>{vec_pkg}, {})};
    const auto res_buffer{cppxls::xlsx::seq_open_buffer(vec_pkg, {})};
    if (const auto res_write{cppxls::core::write_file_bytes(pth, vec_pkg)};
        !res_write) {
      std::println("temp write failed: {}", res_write.error().str_message);
      return 1;
    }
    const auto res_file{cppxls::xlsx::seq_open_file(pth, {})};
    std::error_code ec_remove{};
    std::filesystem::remove(pth, ec_remove);
    for (const auto* p_res : std::array{&res_owned, &res_buffer, &res_file}) {
      const std::pair<bool, std::string> pair_seq{fn_describe(*p_res)};
      if (pair_seq != pair_want) {
        std::println("seq drop [{}]: accepted {} got [{}]", kstr_drop,
                     pair_seq.first, pair_seq.second);
        b_ok = false;
      }
    }
  }
  XlsxSpec spec_sst;
  spec_sst.str_sst = "<si><t>s0</t></si>";
  spec_sst.str_sheet1 =
      "<sheetData><row r=\"1\"><c r=\"A1\" t=\"s\"><v>0</v></c></row>"
      "</sheetData>";
  const std::vector<std::byte> vec_sst{
      fn_without(make_xlsx(spec_sst), "xl/sharedStrings.xml")};
  const auto res_sst_pipeline{cppxls::xlsx::open_xlsx_owned(
      std::vector<std::byte>{vec_sst}, cppxls::core::OpenMode::eFull, {})};
  const auto res_sst_seq{
      cppxls::xlsx::seq_open_owned(std::vector<std::byte>{vec_sst}, {})};
  const std::pair<bool, std::string> pair_sst_pipeline{
      fn_describe(res_sst_pipeline)};
  const std::pair<bool, std::string> pair_sst_seq{fn_describe(res_sst_seq)};
  if (pair_sst_pipeline != pair_sst_seq || pair_sst_pipeline.first ||
      pair_sst_pipeline.second !=
          str_code + " xlsx: part not found: xl/sharedStrings.xml") {
    std::println("sst part missing: [{}] vs [{}]", pair_sst_pipeline.second,
                 pair_sst_seq.second);
    b_ok = false;
  }
  const std::vector<std::byte> vec_sheet{
      fn_without(vec_full, "xl/worksheets/sheet1.xml")};
  auto res_wb_sheet{open_xlsx_wb(vec_sheet)};
  if (!res_wb_sheet) {
    return 1;
  }
  const cppxls::core::Workbook wb_sheet{std::move(*res_wb_sheet)};
  auto res_sheet_seq{
      cppxls::xlsx::seq_open_owned(std::vector<std::byte>{vec_sheet}, {})};
  if (!res_sheet_seq) {
    std::println("sheet part missing: seq open failed: {}",
                 res_sheet_seq.error().str_message);
    return 1;
  }
  auto res_sheet_ws{cppxls::xlsx::parse_xlsx_worksheet(wb_sheet, 0)};
  const std::pair<bool, std::string> pair_sheet_ws{
      fn_describe(res_sheet_ws)};
  const std::pair<bool, std::string> pair_sheet_seq{
      fn_describe(cppxls::xlsx::seq_sheet_next(*res_sheet_seq))};
  const std::string str_sheet_want{
      str_code + " xlsx: part not found: xl/worksheets/sheet1.xml"};
  if (pair_sheet_ws != pair_sheet_seq || pair_sheet_ws.first ||
      pair_sheet_ws.second != str_sheet_want) {
    std::println("sheet part missing: [{}] vs [{}]", pair_sheet_ws.second,
                 pair_sheet_seq.second);
    b_ok = false;
  }
  const std::vector<std::byte> vec_rels{fn_without(vec_full, "_rels/.rels")};
  auto res_wb_rels{open_xlsx_wb(vec_rels)};
  if (!res_wb_rels) {
    return 1;
  }
  const cppxls::core::Workbook wb_rels{std::move(*res_wb_rels)};
  auto res_rels_ws{cppxls::xlsx::parse_xlsx_worksheet(wb_rels, 0)};
  const cppxls::core::Cell* p_rels{
      res_rels_ws ? sheet_cell(*res_rels_ws, 0, 0) : nullptr};
  if (p_rels == nullptr || p_rels->fp8_value != 1.0) {
    std::println("root rels part missing: full pipeline sheet unreadable");
    return 1;
  }
  auto res_rels_seq{
      cppxls::xlsx::seq_open_owned(std::vector<std::byte>{vec_rels}, {})};
  if (!res_rels_seq) {
    std::println("root rels part missing: seq open failed: {}",
                 res_rels_seq.error().str_message);
    return 1;
  }
  const auto res_rels_sheet{cppxls::xlsx::seq_sheet_next(*res_rels_seq)};
  if (!res_rels_sheet || !*res_rels_sheet || **res_rels_sheet != "Sheet1") {
    std::println("root rels part missing: seq sheet wrong");
    return 1;
  }
  const auto res_rels_cell{cppxls::xlsx::seq_cell_next(*res_rels_seq)};
  if (!res_rels_cell || !*res_rels_cell ||
      (*res_rels_cell)->fp8_value != 1.0) {
    std::println("root rels part missing: seq cell wrong");
    return 1;
  }
  return b_ok ? 0 : 1;
}

auto case_xlsx_write_xml_char() -> int {
  constexpr std::array<std::string_view, 8> karr_reject{
      "\xEF\xBF\xBE", "\xEF\xBF\xBF", "a\xEF\xBF\xBE" "b", "a\xEF\xBF\xBF",
      "\xEF\xBF\xBE" "\xEF\xBF\xBF" "c", "\x01", "\x1F", "a\xC2\x80" "b\x01"};
  constexpr std::array<std::string_view, 14> karr_accept{
      " ", "~", "\x7F", "\xC2\x80", "\xC2\x9F", "\xC3\xBF",
      "\xED\x9F\xBF", "\xEE\x80\x80", "\xEF\xB7\x90", "\xEF\xB7\xAF",
      "\xEF\xBF\xBD", "\xF0\x90\x80\x80", "\xF4\x8F\xBF\xBF",
      "\xE4\xB8\xAD" "\xEF\xBF\xBD" "z"};
  const auto fn_wb{[](std::string str_name, std::string str_text) {
    cppxls::xlsx::WriteWorkbook wb_bad{};
    cppxls::xlsx::WriteSheet sheet_bad{};
    sheet_bad.str_name = std::move(str_name);
    sheet_bad.vec_cells = {cppxls::xlsx::WriteCell{
        .u4_row = 0, .u4_col = 0, .e_kind = cppxls::xlsx::WriteKind::eText,
        .str_text = std::move(str_text)}};
    wb_bad.vec_sheets = {std::move(sheet_bad)};
    return wb_bad;
  }};
  bool b_ok{true};
  for (const std::string_view kstr_bad : karr_reject) {
    if (!write_rejects(fn_wb("S", std::string{kstr_bad}))) {
      std::print("text accepted by xml char gate:");
      for (const char ch : kstr_bad) {
        std::print(" {:02X}", static_cast<unsigned char>(ch));
      }
      std::println("");
      b_ok = false;
    }
  }
  for (const std::string_view kstr_bad :
       std::array<std::string_view, 2>{"\xEF\xBF\xBE", "s\xEF\xBF\xBF"}) {
    if (!write_rejects(fn_wb(std::string{kstr_bad}, "x"))) {
      std::println("sheet name accepted by xml char gate");
      b_ok = false;
    }
  }
  cppxls::xlsx::WriteWorkbook wb_ok{};
  cppxls::xlsx::WriteSheet sheet_ok{};
  sheet_ok.str_name = "C\xEF\xBF\xBD";
  for (std::size_t st_i{0}; st_i < karr_accept.size(); ++st_i) {
    sheet_ok.vec_cells.push_back(cppxls::xlsx::WriteCell{
        .u4_row = 0,
        .u4_col = static_cast<std::uint32_t>(st_i),
        .e_kind = cppxls::xlsx::WriteKind::eText,
        .str_text = std::string{karr_accept[st_i]}});
  }
  wb_ok.vec_sheets = {std::move(sheet_ok)};
  const auto res{cppxls::xlsx::write_workbook_bytes(wb_ok)};
  if (!res) {
    std::println("valid char samples rejected: {}", res.error().str_message);
    return 1;
  }
  auto res_wb_back{open_xlsx_wb(*res)};
  if (!res_wb_back) {
    return 1;
  }
  const cppxls::core::Workbook wb_back{std::move(*res_wb_back)};
  auto res_ws{cppxls::xlsx::parse_xlsx_worksheet(wb_back, 0)};
  if (wb_back.vec_sheets.size() != 1 ||
      wb_back.vec_sheets[0].str_name != "C\xEF\xBF\xBD" || !res_ws) {
    std::println("valid char samples: workbook wrong");
    b_ok = false;
  }
  auto res_seq{cppxls::xlsx::seq_open_owned(std::vector<std::byte>{*res}, {})};
  if (!res_seq) {
    std::println("valid char samples: seq open failed: {}",
                 res_seq.error().str_message);
    return 1;
  }
  const auto res_sheet{cppxls::xlsx::seq_sheet_next(*res_seq)};
  if (!res_sheet || !*res_sheet || **res_sheet != "C\xEF\xBF\xBD") {
    std::println("valid char samples: seq sheet name wrong");
    b_ok = false;
  }
  for (std::size_t st_i{0}; st_i < karr_accept.size(); ++st_i) {
    const cppxls::core::Cell* p_cell{
        res_ws ? sheet_cell(*res_ws, 0, st_i) : nullptr};
    const auto res_cell{cppxls::xlsx::seq_cell_next(*res_seq)};
    if (p_cell == nullptr || p_cell->opt_str != karr_accept[st_i] ||
        !res_cell || !*res_cell ||
        (*res_cell)->e_id != cppxls::core::Record::kLabel ||
        (*res_cell)->str_text != karr_accept[st_i]) {
      std::print("valid char sample {} reads back wrong: [{}] [{}]", st_i,
                 p_cell && p_cell->opt_str ? *p_cell->opt_str
                                           : std::string{"<none>"},
                 res_cell && *res_cell ? std::string{(*res_cell)->str_text}
                                       : std::string{"<none>"});
      std::println("");
      b_ok = false;
    }
  }
  return b_ok ? 0 : 1;
}

auto case_write_row_limit() -> int {
  const auto fn_cell_wb{
      [](std::uint32_t u4_row, std::uint32_t u4_kinds)
          -> cppxls::xls::WriteWorkbook {
    cppxls::xls::WriteWorkbook wb{};
    cppxls::xls::WriteSheet sheet{};
    sheet.str_name = "S";
    if ((u4_kinds & 1U) != 0) {
      sheet.vec_cells.push_back(cppxls::xls::WriteCell{
          .u4_row = u4_row, .u4_col = 0, .fp8_value = 1.0});
    }
    if ((u4_kinds & 2U) != 0) {
      sheet.vec_cells.push_back(cppxls::xls::WriteCell{
          .u4_row = u4_row, .u4_col = 1, .opt_str = std::string{"x"}});
    }
    if ((u4_kinds & 4U) != 0) {
      sheet.vec_cells.push_back(cppxls::xls::WriteCell{
          .u4_row = u4_row, .u4_col = 2,
          .opt_formula = std::string{"=1+1"}, .fp8_value = 2.0});
    }
    wb.vec_sheets = {std::move(sheet)};
    return wb;
  }};
  const auto fn_merge_wb{
      [](std::uint32_t u4_r1, std::uint32_t u4_r2)
          -> cppxls::xls::WriteWorkbook {
    cppxls::xls::WriteWorkbook wb{};
    cppxls::xls::WriteSheet sheet{};
    sheet.str_name = "S";
    sheet.vec_merges = {cppxls::core::MergeRange{u4_r1, u4_r2, 0, 1}};
    wb.vec_sheets = {std::move(sheet)};
    return wb;
  }};
  constexpr std::array<std::string_view, 2> karr_mode_names{"full", "fast"};
  std::vector<std::byte> vec_full{};
  std::vector<std::byte> vec_fast{};
  for (std::size_t st_m{0}; st_m < karr_mode_names.size(); ++st_m) {
    const cppxls::xls::SaveMode e_mode{
        st_m == 0 ? cppxls::xls::SaveMode::eFull
                  : cppxls::xls::SaveMode::eFastWrite};
    const std::string_view str_mode{karr_mode_names[st_m]};
    const auto fn_rejects{[&](const cppxls::xls::WriteWorkbook& wb,
                              std::string_view str_what) -> bool {
      const auto res{cppxls::xls::write_workbook_bytes(wb, e_mode)};
      if (res || res.error().u1_code != cppxls::core::ErrorCode::kInvalid) {
        std::println("mode {}: {} accepted (code {})", str_mode, str_what,
                     res ? std::string{"ok"}
                         : std::string{cppxls::core::error_text(
                               res.error().u1_code)});
        return false;
      }
      return true;
    }};
    const auto res_cells{
        cppxls::xls::write_workbook_bytes(fn_cell_wb(65535, 7), e_mode)};
    if (!res_cells) {
      std::println("mode {}: row 65535 rejected: {}", str_mode,
                   res_cells.error().str_message);
      return 1;
    }
    auto res_wb_cells{open_wb(*res_cells)};
    if (!res_wb_cells) {
      return 1;
    }
    const cppxls::core::Workbook wb_cells{std::move(*res_wb_cells)};
    auto res_ws{cppxls::xls::parse_worksheet(wb_cells, 0)};
    if (!res_ws) {
      std::println("mode {}: row 65535 parse failed: {}", str_mode,
                   res_ws.error().str_message);
      return 1;
    }
    const cppxls::core::Cell* p_num{sheet_cell(*res_ws, 65535, 0)};
    const cppxls::core::Cell* p_str{sheet_cell(*res_ws, 65535, 1)};
    const cppxls::core::Cell* p_fn{sheet_cell(*res_ws, 65535, 2)};
    if (p_num == nullptr || p_num->fp8_value != 1.0 || p_str == nullptr ||
        p_fn == nullptr || !p_fn->opt_formula ||
        cppxls::core::cell_text(wb_cells, *p_str).str_value != "x" ||
        cppxls::core::worksheet_row_count(*res_ws) != 65536) {
      std::println("mode {}: row 65535 roundtrip wrong", str_mode);
      return 1;
    }
    const auto res_merge{
        cppxls::xls::write_workbook_bytes(fn_merge_wb(65535, 65535), e_mode)};
    if (!res_merge) {
      std::println("mode {}: merge row 65535 rejected: {}", str_mode,
                   res_merge.error().str_message);
      return 1;
    }
    auto res_wb_merge{open_wb(*res_merge)};
    if (!res_wb_merge) {
      return 1;
    }
    const cppxls::core::Workbook wb_merge{std::move(*res_wb_merge)};
    auto res_mws{cppxls::xls::parse_worksheet(wb_merge, 0)};
    if (!res_mws || res_mws->vec_merges.size() != 1 ||
        !merge_is(res_mws->vec_merges[0], 65535, 65535, 0, 1)) {
      std::println("mode {}: merge row 65535 roundtrip wrong", str_mode);
      return 1;
    }
    for (const std::uint32_t ku4_row : {65536U, 65537U, 65541U, 0xFFFFFFFFU}) {
      const std::string str_what{std::format("cell row {}", ku4_row)};
      if (!fn_rejects(fn_cell_wb(ku4_row, 7), str_what)) {
        return 1;
      }
    }
    for (const std::uint32_t ku4_kinds : {1U, 2U, 4U}) {
      const std::string str_what{
          std::format("cell kinds {} row 65536", ku4_kinds)};
      if (!fn_rejects(fn_cell_wb(65536, ku4_kinds), str_what)) {
        return 1;
      }
    }
    if (!fn_rejects(fn_merge_wb(65536, 65536), "merge rows 65536") ||
        !fn_rejects(fn_merge_wb(65535, 65536), "merge r2 65536") ||
        !fn_rejects(fn_merge_wb(0, 65536), "merge r2 65536 from 0") ||
        !fn_rejects(fn_merge_wb(65536, 70000), "merge rows past limit") ||
        !fn_rejects(fn_merge_wb(0xFFFFFFFFU, 0xFFFFFFFFU), "merge rows max")) {
      return 1;
    }
    if (st_m == 0) {
      cppxls::xls::WriteWorkbook wb_unsorted{fn_cell_wb(65536, 7)};
      cppxls::xls::WriteSheet& sheet{wb_unsorted.vec_sheets[0]};
      sheet.vec_cells.insert(sheet.vec_cells.begin(),
                             cppxls::xls::WriteCell{.u4_row = 1, .u4_col = 5,
                                                     .fp8_value = 5.0});
      sheet.vec_cells.push_back(
          cppxls::xls::WriteCell{.u4_row = 0, .u4_col = 5, .fp8_value = 6.0});
      if (!fn_rejects(wb_unsorted, "unsorted cells row 65536")) {
        return 1;
      }
      vec_full = *res_cells;
    } else {
      vec_fast = *res_cells;
    }
  }
  if (vec_full != vec_fast) {
    std::println("row 65535 full bytes differ from fast: {} vs {}",
                 vec_full.size(), vec_fast.size());
    return 1;
  }
  return 0;
}

auto case_write_utf8_gates() -> int {
  constexpr std::array<std::string_view, 11> karr_bad{
      "\x80",             "\xC0\xAF",     "\xC1\xBF",     "\xE0\x80\xAF",
      "\xED\xA0\x80",     "\xF0\x80\x80\xAF", "\xF4\x90\x80\x80",
      "\xF5\x80\x80\x80", "\xFE",         "\xFF",         "ok\xE4\xB8"};
  constexpr std::array<std::string_view, 13> karr_good{
      "a\x7Fz",           "\xC2\x80",     "\xC2\xA9",     "\xDF\xBF",
      "\xE0\xA0\x80",     "\xE4\xB8\xAD\xE6\x96\x87",     "\xED\x9F\xBF",
      "\xEF\xBF\xBD",     "\xEF\xBF\xBF", "\xF0\x90\x80\x80",
      "\xF0\x9F\x98\x80", "\xF4\x8F\xBF\xBF",             "tab\tlf\ncr\r"};
  constexpr std::array<std::string_view, 2> karr_mode_names{"full", "fast"};
  const auto fn_plain{[]() -> cppxls::xls::WriteWorkbook {
    cppxls::xls::WriteWorkbook wb{};
    cppxls::xls::WriteSheet sheet{};
    sheet.str_name = "S";
    sheet.vec_cells = {cppxls::xls::WriteCell{.u4_row = 0, .u4_col = 0,
                                               .fp8_value = 1.0}};
    wb.vec_sheets = {std::move(sheet)};
    return wb;
  }};
  const auto fn_bad{
      [](const auto& res, std::string_view str_what, std::size_t st_sample,
         std::string_view str_mode) -> bool {
    if (res || res.error().u1_code != cppxls::core::ErrorCode::kInvalid) {
      std::println("mode {}: {} sample {} accepted (code {})", str_mode,
                   str_what, st_sample,
                   res ? std::string{"ok"}
                       : std::string{cppxls::core::error_text(
                             res.error().u1_code)});
      return false;
    }
    return true;
  }};
  const cppxls::xls::WriteWorkbook wb_plain{fn_plain()};
  for (std::size_t st_bad{0}; st_bad < karr_bad.size(); ++st_bad) {
    const std::string str_bad{karr_bad[st_bad]};
    for (std::size_t st_m{0}; st_m < karr_mode_names.size(); ++st_m) {
      const cppxls::xls::SaveMode e_mode{
          st_m == 0 ? cppxls::xls::SaveMode::eFull
                    : cppxls::xls::SaveMode::eFastWrite};
      const std::string_view str_mode{karr_mode_names[st_m]};
      cppxls::xls::WriteWorkbook wb_name{fn_plain()};
      wb_name.vec_sheets[0].str_name = "A" + str_bad + "B";
      if (!fn_bad(cppxls::xls::write_workbook_bytes(wb_name, e_mode),
                  "sheet name", st_bad, str_mode)) {
        return 1;
      }
      cppxls::xls::WriteWorkbook wb_font{fn_plain()};
      cppxls::xls::WriteFont font_ok{};
      font_ok.str_name = "Arial";
      cppxls::xls::WriteFont font_bad{};
      font_bad.str_name = "F" + str_bad;
      wb_font.vec_fonts = {std::move(font_ok), std::move(font_bad)};
      if (!fn_bad(cppxls::xls::write_workbook_bytes(wb_font, e_mode),
                  "font name", st_bad, str_mode)) {
        return 1;
      }
      cppxls::xls::WriteWorkbook wb_text{fn_plain()};
      wb_text.vec_sheets[0].vec_cells[0].opt_str = "a" + str_bad + "b";
      if (!fn_bad(cppxls::xls::write_workbook_bytes(wb_text, e_mode),
                  "cell text", st_bad, str_mode)) {
        return 1;
      }
      if (!fn_bad(cppxls::xls::write_workbook_bytes(wb_plain, e_mode, str_bad),
                  "password", st_bad, str_mode)) {
        return 1;
      }
    }
    if (!fn_bad(cppxls::xls::write_workbook_bytes(wb_plain, str_bad),
                "password bytes overload", st_bad, "full")) {
      return 1;
    }
    const std::filesystem::path pth{"xls_utf8_pw.tmp"};
    if (!fn_bad(cppxls::xls::write_workbook_file(pth, wb_plain, str_bad),
                "password file overload", st_bad, "full")) {
      return 1;
    }
    if (std::filesystem::exists(pth)) {
      std::println("sample {}: rejected password still wrote a file", st_bad);
      return 1;
    }
  }
  for (std::size_t st_good{0}; st_good < karr_good.size(); ++st_good) {
    const std::string_view kstr_good{karr_good[st_good]};
    for (std::size_t st_m{0}; st_m < karr_mode_names.size(); ++st_m) {
      const cppxls::xls::SaveMode e_mode{
          st_m == 0 ? cppxls::xls::SaveMode::eFull
                    : cppxls::xls::SaveMode::eFastWrite};
      const std::string_view str_mode{karr_mode_names[st_m]};
      cppxls::xls::WriteWorkbook wb{fn_plain()};
      cppxls::xls::WriteFont font{};
      font.str_name = std::string{kstr_good};
      wb.vec_fonts = {std::move(font)};
      wb.vec_sheets[0].str_name = std::string{kstr_good};
      wb.vec_sheets[0].vec_cells[0].opt_str = std::string{kstr_good};
      const auto res{cppxls::xls::write_workbook_bytes(wb, e_mode)};
      if (!res) {
        std::println("mode {}: good sample {} rejected: {}", str_mode, st_good,
                     res.error().str_message);
        return 1;
      }
      auto res_wb2{open_wb(*res)};
      if (!res_wb2) {
        return 1;
      }
      const cppxls::core::Workbook wb2{std::move(*res_wb2)};
      auto res_ws{cppxls::xls::parse_worksheet(wb2, 0)};
      const cppxls::core::Cell* p_text{
          res_ws ? sheet_cell(*res_ws, 0, 0) : nullptr};
      if (wb2.vec_sheets[0].str_name != kstr_good ||
          wb2.vec_fonts.size() != 1 ||
          wb2.vec_fonts[0].str_name != kstr_good || p_text == nullptr ||
          cppxls::core::cell_text(wb2, *p_text).str_value != kstr_good) {
        std::println("mode {}: good sample {} roundtrip wrong", str_mode,
                     st_good);
        return 1;
      }
      const auto res_enc{
          cppxls::xls::write_workbook_bytes(wb, e_mode, kstr_good)};
      if (!res_enc) {
        std::println("mode {}: good password {} rejected: {}", str_mode,
                     st_good, res_enc.error().str_message);
        return 1;
      }
      const auto res_open{cppxls::xls::open_workbook_buffer(
          *res_enc, cppxls::core::OpenMode::eFull, kstr_good)};
      if (!res_open) {
        std::println("mode {}: good password {} reopen failed: {}", str_mode,
                     st_good, res_open.error().str_message);
        return 1;
      }
    }
  }
  return 0;
}

auto case_utf8_valid() -> int {
  constexpr std::array<std::pair<std::string_view, bool>, 44> karr{
      {{"", true},
       {"a", true},
       {"\x7F", true},
       {"ab", true},
       {"\x80", false},
       {"\xBF", false},
       {"a\x80", false},
       {"\xC0\x80", false},
       {"\xC0\xAF", false},
       {"\xC1\xBF", false},
       {"\xC2\x80", true},
       {"\xC2\xBF", true},
       {"\xDF\xBF", true},
       {"\xC2", false},
       {"\xC2x", false},
       {"\xE0\x80\x80", false},
       {"\xE0\x9F\xBF", false},
       {"\xE0\xA0\x80", true},
       {"\xED\x9F\xBF", true},
       {"\xED\xA0\x80", false},
       {"\xED\xBF\xBF", false},
       {"\xEE\x80\x80", true},
       {"\xEF\xBF\xBD", true},
       {"\xEF\xBF\xBF", true},
       {"\xE4\xB8", false},
       {"\xE4\xB8\xAD", true},
       {"\xF0\x80\x80\x80", false},
       {"\xF0\x8F\xBF\xBF", false},
       {"\xF0\x90\x80\x80", true},
       {"\xF4\x8F\xBF\xBF", true},
       {"\xF4\x90\x80\x80", false},
       {"\xF5\x80\x80\x80", false},
       {"\xF8\x88\x80\x80\x80", false},
       {"\xFE", false},
       {"\xFF", false},
       {"\xE4\xB8\xAD\xE6\x96\x87", true},
       {"\xF0\x9F\x98\x80", true},
       {"tab\tlf\ncr\r", true},
       {"\xEF\xBF\xBD" "bad\xC3", false},
       {"a\xF0\x9F\x98\x80\xE4\xB8\xADz", true},
       {"\xF4\x8F\xBF\xBE", true},
       {"\xEF\xB7\x90", true},
       {"\xC2\x80\xC2\x80\xDF\xBF", true},
       {"\xE4\xB8\xAD\x80", false}}};
  for (std::size_t st_i{0}; st_i < karr.size(); ++st_i) {
    const auto& [kstr_sample, kb_want] = karr[st_i];
    if (cppxls::core::utf8_valid(kstr_sample) != kb_want) {
      std::println("utf8_valid disagrees on sample {}", st_i);
      return 1;
    }
  }
  constexpr std::array<std::string_view, 12> karr_units{
      "\xC2\x80",     "\xC2\xBF",     "\xDF\xBF",     "\xE0\xA0\x80",
      "\xED\x9F\xBF", "\xEE\x80\x80", "\xEF\xB7\x90", "\xEF\xBF\xBD",
      "\xEF\xBF\xBF", "\xF0\x90\x80\x80", "\xF4\x8F\xBF\xBE",
      "\xF4\x8F\xBF\xBF"};
  for (std::size_t st_i{0}; st_i < karr_units.size(); ++st_i) {
    for (std::size_t st_len{1}; st_len < karr_units[st_i].size(); ++st_len) {
      if (cppxls::core::utf8_valid(karr_units[st_i].substr(0, st_len))) {
        std::println("utf8_valid accepts prefix {} of unit sample {}", st_len,
                     st_i);
        return 1;
      }
    }
  }
  std::string str_s{};
  str_s.resize(4);
  std::u16string str16_scratch{};
  std::size_t st_checked{0};
  const auto fn_mismatch{[&](std::size_t st_len) -> bool {
    const std::string_view str_view{str_s.data(), st_len};
    if (str_view.find("\xEF\xBF\xBD") != std::string_view::npos) {
      return false;
    }
    st_checked += 1;
    str16_scratch.clear();
    cppxls::core::encode_utf16_to(str16_scratch, str_view);
    const bool b_ref{str16_scratch.find(u'\uFFFD') == std::u16string::npos};
    if (cppxls::core::utf8_valid(str_view) == b_ref) {
      return false;
    }
    std::string str_hex{};
    for (const char ch : str_view) {
      str_hex += std::format("{:02X} ", static_cast<std::uint8_t>(ch));
    }
    std::println("utf8_valid disagrees with encode_utf16 on [{}]", str_hex);
    return true;
  }};
  constexpr std::array<std::uint8_t, 4> karr_tail{0x7F, 0x80, 0xBF, 0xC0};
  for (std::uint32_t u4_a{0}; u4_a <= 0xFF; ++u4_a) {
    str_s[0] = static_cast<char>(u4_a);
    if (fn_mismatch(1)) {
      return 1;
    }
    for (std::uint32_t u4_b{0}; u4_b <= 0xFF; ++u4_b) {
      str_s[1] = static_cast<char>(u4_b);
      if (fn_mismatch(2)) {
        return 1;
      }
      for (const std::uint8_t ku1_c : karr_tail) {
        str_s[2] = static_cast<char>(ku1_c);
        if (fn_mismatch(3)) {
          return 1;
        }
        for (const std::uint8_t ku1_d : karr_tail) {
          str_s[3] = static_cast<char>(ku1_d);
          if (fn_mismatch(4)) {
            return 1;
          }
        }
      }
    }
  }
  constexpr std::array<std::uint8_t, 16> karr_alpha{
      0x00, 0x41, 0x7F, 0x80, 0xBF, 0xC0, 0xC2, 0xDF,
      0xE0, 0xE4, 0xED, 0xEF, 0xF0, 0xF4, 0xF5, 0xFF};
  for (const std::uint8_t ku1_a : karr_alpha) {
    str_s[0] = static_cast<char>(ku1_a);
    if (fn_mismatch(1)) {
      return 1;
    }
    for (const std::uint8_t ku1_b : karr_alpha) {
      str_s[1] = static_cast<char>(ku1_b);
      if (fn_mismatch(2)) {
        return 1;
      }
      for (const std::uint8_t ku1_c : karr_alpha) {
        str_s[2] = static_cast<char>(ku1_c);
        if (fn_mismatch(3)) {
          return 1;
        }
      }
    }
  }
  const std::size_t kst_expect{
      0x100 + 0x100 * 0x100 * (1 + karr_tail.size() * (1 + karr_tail.size())) +
      karr_alpha.size() * (1 + karr_alpha.size() * (1 + karr_alpha.size()))};
  if (st_checked != kst_expect) {
    std::println("differential sweep checked {} want {}", st_checked,
                 kst_expect);
    return 1;
  }
  return 0;
}

auto case_write_sheet_name_case_dup() -> int {
  const auto fn_wb{[](std::string str_a, std::string str_b)
                       -> cppxls::xls::WriteWorkbook {
    cppxls::xls::WriteWorkbook wb{};
    cppxls::xls::WriteSheet sheet_a{};
    sheet_a.str_name = std::move(str_a);
    cppxls::xls::WriteSheet sheet_b{};
    sheet_b.str_name = std::move(str_b);
    wb.vec_sheets = {std::move(sheet_a), std::move(sheet_b)};
    return wb;
  }};
  constexpr std::array<std::pair<std::string_view, std::string_view>, 4>
      karr_dup{{{"S", "s"}, {"Data", "DATA"}, {"a1", "A1"},
                {"Sheet1", "sHEET1"}}};
  for (const auto& [kstr_a, kstr_b] : karr_dup) {
    const auto res{cppxls::xls::write_workbook_bytes(
        fn_wb(std::string{kstr_a}, std::string{kstr_b}))};
    if (res || res.error().u1_code != cppxls::core::ErrorCode::kInvalid) {
      std::println("case-duplicate names [{}] [{}] accepted (code {})", kstr_a,
                   kstr_b,
                   res ? std::string{"ok"}
                       : std::string{cppxls::core::error_text(
                             res.error().u1_code)});
      return 1;
    }
  }
  constexpr std::array<std::pair<std::string_view, std::string_view>, 4>
      karr_distinct{{{"S", "T"}, {"S", "s2"}, {"Report2024", "Report2025"},
                     {" S", "s "}}};
  for (const auto& [kstr_a, kstr_b] : karr_distinct) {
    const auto res{cppxls::xls::write_workbook_bytes(
        fn_wb(std::string{kstr_a}, std::string{kstr_b}))};
    if (!res) {
      std::println("distinct names [{}] [{}] rejected: {}", kstr_a, kstr_b,
                   res.error().str_message);
      return 1;
    }
  }
  const auto res_fast{cppxls::xls::write_workbook_bytes(
      fn_wb("S", "s"), cppxls::xls::SaveMode::eFastWrite)};
  if (!res_fast) {
    std::println("fast mode rejected case-duplicate names: {}",
                 res_fast.error().str_message);
    return 1;
  }
  auto res_wb_fast{open_wb(*res_fast)};
  if (!res_wb_fast) {
    return 1;
  }
  const cppxls::core::Workbook wb_fast{std::move(*res_wb_fast)};
  if (wb_fast.vec_sheets.size() != 2 ||
      wb_fast.vec_sheets[0].str_name != "S" ||
      wb_fast.vec_sheets[1].str_name != "s") {
    std::println("fast mode case-duplicate names roundtrip wrong: {}",
                 wb_fast.vec_sheets.size());
    return 1;
  }
  return 0;
}

auto case_crypt_pw_length_codes() -> int {
  cppxls::xls::WriteWorkbook wb{};
  cppxls::xls::WriteSheet sheet{};
  sheet.str_name = "S";
  sheet.vec_cells = {cppxls::xls::WriteCell{.u4_row = 0, .u4_col = 0,
                                             .fp8_value = 1.0}};
  wb.vec_sheets = {std::move(sheet)};
  const auto fn_code{[](const auto& res) -> cppxls::core::ErrorCode {
    return res ? cppxls::core::ErrorCode::kOk : res.error().u1_code;
  }};
  const auto res_enc{cppxls::xls::write_workbook_bytes(wb, "secret")};
  if (!res_enc) {
    std::println("encrypted write failed: {}", res_enc.error().str_message);
    return 1;
  }
  std::string str_cjk{};
  for (std::size_t st_i{0}; st_i < 256; ++st_i) {
    str_cjk += "\xE4\xB8\xAD";
  }
  std::vector<std::tuple<std::string_view, std::string,
                        cppxls::core::ErrorCode>>
      vec_read{};
  vec_read.emplace_back("rc4 256 ascii units", std::string(256, 'x'),
                        cppxls::core::ErrorCode::kInvalid);
  vec_read.emplace_back("rc4 256 cjk units", str_cjk,
                        cppxls::core::ErrorCode::kInvalid);
  vec_read.emplace_back("rc4 255 ascii units wrong", std::string(255, 'x'),
                        cppxls::core::ErrorCode::kWrongPassword);
  vec_read.emplace_back("rc4 255 cjk units wrong", str_cjk.substr(0, 255 * 3),
                        cppxls::core::ErrorCode::kWrongPassword);
  vec_read.emplace_back("rc4 no password", std::string{},
                        cppxls::core::ErrorCode::kUnsupportedEncryption);
  for (const auto& [kstr_what, kstr_pw, e_want] : vec_read) {
    const auto res{cppxls::xls::open_workbook_buffer(
        *res_enc, cppxls::core::OpenMode::eFull, kstr_pw)};
    if (fn_code(res) != e_want) {
      std::println("{}: code {} want {}", kstr_what,
                   cppxls::core::error_text(fn_code(res)),
                   cppxls::core::error_text(e_want));
      return 1;
    }
  }
  ByteBuilder xor_stream{};
  fn_bb_u2(xor_stream, 0x0809);
  fn_bb_u2(xor_stream, 4);
  fn_bb_u2(xor_stream, 0x0600);
  fn_bb_u2(xor_stream, 0x0005);
  fn_bb_u2(xor_stream, 0x002F);
  fn_bb_u2(xor_stream, 6);
  fn_bb_u2(xor_stream, 0x0000);
  fn_bb_u2(xor_stream, 0x0000);
  fn_bb_u2(xor_stream, 0xCE4B);
  fn_bb_u2(xor_stream, 0x0203);
  fn_bb_u2(xor_stream, 14);
  fn_bb_u2(xor_stream, 0);
  fn_bb_u2(xor_stream, 0);
  fn_bb_u2(xor_stream, 0);
  fn_bb_f8(xor_stream, 1.0);
  fn_bb_u2(xor_stream, 0x000A);
  fn_bb_u2(xor_stream, 0);
  constexpr std::array<std::pair<std::size_t, cppxls::core::ErrorCode>, 6>
      karr_xor{{{0, cppxls::core::ErrorCode::kInvalid},
                {1, cppxls::core::ErrorCode::kWrongPassword},
                {15, cppxls::core::ErrorCode::kWrongPassword},
                {16, cppxls::core::ErrorCode::kInvalid},
                {17, cppxls::core::ErrorCode::kInvalid},
                {256, cppxls::core::ErrorCode::kInvalid}}};
  for (const auto& [kst_units, e_want] : karr_xor) {
    std::vector<std::byte> vec_xor{xor_stream.vec};
    const std::u16string str16_pw(kst_units, u'x');
    const std::u16string_view kstr16_pw{str16_pw};
    const auto res{cppxls::core::decrypt_workbook_stream(
        vec_xor, std::optional<std::u16string_view>{kstr16_pw})};
    if (fn_code(res) != e_want) {
      std::println("xor {} units: code {} want {}", kst_units,
                   cppxls::core::error_text(fn_code(res)),
                   cppxls::core::error_text(e_want));
      return 1;
    }
  }
  constexpr std::array<std::string_view, 2> karr_mode_names{"full", "fast"};
  for (std::size_t st_m{0}; st_m < karr_mode_names.size(); ++st_m) {
    const cppxls::xls::SaveMode e_mode{
        st_m == 0 ? cppxls::xls::SaveMode::eFull
                  : cppxls::xls::SaveMode::eFastWrite};
    const std::string_view str_mode{karr_mode_names[st_m]};
    const auto res_long{
        cppxls::xls::write_workbook_bytes(wb, e_mode, std::string(256, 'x'))};
    const auto res_cjk{cppxls::xls::write_workbook_bytes(wb, e_mode, str_cjk)};
    const auto res_empty{cppxls::xls::write_workbook_bytes(
        wb, e_mode, std::string_view{})};
    if (fn_code(res_long) != cppxls::core::ErrorCode::kInvalid ||
        fn_code(res_cjk) != cppxls::core::ErrorCode::kInvalid ||
        fn_code(res_empty) != cppxls::core::ErrorCode::kInvalid) {
      std::println("mode {}: write password length codes {} {} {}", str_mode,
                   cppxls::core::error_text(fn_code(res_long)),
                   cppxls::core::error_text(fn_code(res_cjk)),
                   cppxls::core::error_text(fn_code(res_empty)));
      return 1;
    }
    const std::string str_pw_255{str_cjk.substr(0, 255 * 3)};
    const auto res_ok{cppxls::xls::write_workbook_bytes(wb, e_mode, str_pw_255)};
    if (!res_ok) {
      std::println("mode {}: 255-unit password rejected: {}", str_mode,
                   res_ok.error().str_message);
      return 1;
    }
    const auto res_open{cppxls::xls::open_workbook_buffer(
        *res_ok, cppxls::core::OpenMode::eFull, str_pw_255)};
    if (!res_open) {
      std::println("mode {}: 255-unit password reopen failed: {}", str_mode,
                   res_open.error().str_message);
      return 1;
    }
  }
  if (fn_code(cppxls::xls::write_workbook_bytes(wb, std::string(256, 'x'))) !=
      cppxls::core::ErrorCode::kInvalid) {
    std::println("bytes overload accepted 256-unit password");
    return 1;
  }
  const std::filesystem::path pth{"xls_pw_length.tmp"};
  const auto res_file{
      cppxls::xls::write_workbook_file(pth, wb, std::string(256, 'x'))};
  if (fn_code(res_file) != cppxls::core::ErrorCode::kInvalid ||
      std::filesystem::exists(pth)) {
    std::println("file overload 256-unit password: code {} exists {}",
                 cppxls::core::error_text(fn_code(res_file)),
                 std::filesystem::exists(pth));
    return 1;
  }
  return 0;
}

auto case_write_font_empty_index() -> int {
  const auto fn_wb{[](std::uint16_t u2_font) -> cppxls::xls::WriteWorkbook {
    cppxls::xls::WriteWorkbook wb{};
    cppxls::xls::WriteSheet sheet{};
    sheet.str_name = "S";
    sheet.vec_cells = {cppxls::xls::WriteCell{
        .u4_row = 0, .u4_col = 0, .u2_font = u2_font,
        .opt_str = std::string{"x"}}};
    wb.vec_sheets = {std::move(sheet)};
    return wb;
  }};
  for (const std::uint16_t ku2_font :
       {std::uint16_t{1}, std::uint16_t{7}, std::uint16_t{4095}}) {
    const auto res{cppxls::xls::write_workbook_bytes(fn_wb(ku2_font))};
    if (res || res.error().u1_code != cppxls::core::ErrorCode::kInvalid) {
      std::println("empty font table accepted index {} (code {})", ku2_font,
                   res ? std::string{"ok"}
                       : std::string{cppxls::core::error_text(
                             res.error().u1_code)});
      return 1;
    }
  }
  const auto fn_cell_xf{[](const cppxls::xls::WriteWorkbook& wb_in,
                           cppxls::xls::SaveMode e_mode) -> std::uint16_t {
    const auto res{cppxls::xls::write_workbook_bytes(wb_in, e_mode)};
    if (!res) {
      std::println("write failed: {}", res.error().str_message);
      return 0xFFFF;
    }
    auto res_wb2{open_wb(*res)};
    if (!res_wb2) {
      return 0xFFFF;
    }
    const cppxls::core::Workbook wb2{std::move(*res_wb2)};
    auto res_ws{cppxls::xls::parse_worksheet(wb2, 0)};
    const cppxls::core::Cell* p{res_ws ? sheet_cell(*res_ws, 0, 0) : nullptr};
    return p == nullptr ? 0xFFFE : p->u2_xf;
  }};
  const auto res_zero{cppxls::xls::write_workbook_bytes(fn_wb(0))};
  if (!res_zero) {
    std::println("empty font table rejected index 0: {}",
                 res_zero.error().str_message);
    return 1;
  }
  auto res_wb_zero{open_wb(*res_zero)};
  if (!res_wb_zero) {
    return 1;
  }
  const cppxls::core::Workbook wb_zero{std::move(*res_wb_zero)};
  if (wb_zero.vec_fonts.size() != 1 ||
      wb_zero.vec_fonts[0].str_name != "Arial" ||
      fn_cell_xf(fn_wb(0), cppxls::xls::SaveMode::eFull) != 0x000F) {
    std::println("index 0 with empty font table wrong: fonts {} xf {}",
                 wb_zero.vec_fonts.size(),
                 fn_cell_xf(fn_wb(0), cppxls::xls::SaveMode::eFull));
    return 1;
  }
  if (fn_cell_xf(fn_wb(7), cppxls::xls::SaveMode::eFastWrite) != 0x000F) {
    std::println("fast mode empty font table index 7 not default xf");
    return 1;
  }
  cppxls::xls::WriteWorkbook wb_last{fn_wb(1)};
  cppxls::xls::WriteFont font_a{};
  font_a.str_name = "Arial";
  cppxls::xls::WriteFont font_b{};
  font_b.str_name = "Calibri";
  wb_last.vec_fonts = {std::move(font_a), std::move(font_b)};
  if (fn_cell_xf(wb_last, cppxls::xls::SaveMode::eFull) != 1) {
    std::println("last font index rejected for non-empty table");
    return 1;
  }
  cppxls::xls::WriteWorkbook wb_past{wb_last};
  wb_past.vec_sheets[0].vec_cells[0].u2_font = 2;
  const auto res_past{
      cppxls::xls::write_workbook_bytes(wb_past, cppxls::xls::SaveMode::eFull)};
  if (res_past ||
      res_past.error().u1_code != cppxls::core::ErrorCode::kInvalid) {
    std::println("non-empty font table accepted index past end");
    return 1;
  }
  return 0;
}

auto case_write_col_limit() -> int {
  const auto fn_cell_wb{
      [](std::uint32_t u4_col, std::uint32_t u4_kinds)
          -> cppxls::xls::WriteWorkbook {
    cppxls::xls::WriteWorkbook wb{};
    cppxls::xls::WriteSheet sheet{};
    sheet.str_name = "S";
    if ((u4_kinds & 1U) != 0) {
      sheet.vec_cells.push_back(cppxls::xls::WriteCell{
          .u4_row = 0, .u4_col = u4_col, .fp8_value = 1.0});
    }
    if ((u4_kinds & 2U) != 0) {
      sheet.vec_cells.push_back(cppxls::xls::WriteCell{
          .u4_row = 1, .u4_col = u4_col, .opt_str = std::string{"x"}});
    }
    if ((u4_kinds & 4U) != 0) {
      sheet.vec_cells.push_back(cppxls::xls::WriteCell{
          .u4_row = 2, .u4_col = u4_col,
          .opt_formula = std::string{"=1+1"}, .fp8_value = 2.0});
    }
    wb.vec_sheets = {std::move(sheet)};
    return wb;
  }};
  const auto fn_merge_wb{
      [](std::uint32_t u4_c1, std::uint32_t u4_c2)
          -> cppxls::xls::WriteWorkbook {
    cppxls::xls::WriteWorkbook wb{};
    cppxls::xls::WriteSheet sheet{};
    sheet.str_name = "S";
    sheet.vec_merges = {cppxls::core::MergeRange{0, 0, u4_c1, u4_c2}};
    wb.vec_sheets = {std::move(sheet)};
    return wb;
  }};
  constexpr std::array<std::string_view, 2> karr_mode_names{"full", "fast"};
  std::vector<std::byte> vec_full{};
  std::vector<std::byte> vec_fast{};
  for (std::size_t st_m{0}; st_m < karr_mode_names.size(); ++st_m) {
    const cppxls::xls::SaveMode e_mode{
        st_m == 0 ? cppxls::xls::SaveMode::eFull
                  : cppxls::xls::SaveMode::eFastWrite};
    const std::string_view str_mode{karr_mode_names[st_m]};
    const auto fn_rejects{[&](const cppxls::xls::WriteWorkbook& wb,
                              std::string_view str_what) -> bool {
      const auto res{cppxls::xls::write_workbook_bytes(wb, e_mode)};
      if (res || res.error().u1_code != cppxls::core::ErrorCode::kInvalid) {
        std::println("mode {}: {} accepted (code {})", str_mode, str_what,
                     res ? std::string{"ok"}
                         : std::string{cppxls::core::error_text(
                               res.error().u1_code)});
        return false;
      }
      return true;
    }};
    const auto res_cells{
        cppxls::xls::write_workbook_bytes(fn_cell_wb(255, 7), e_mode)};
    if (!res_cells) {
      std::println("mode {}: column 255 rejected: {}", str_mode,
                   res_cells.error().str_message);
      return 1;
    }
    auto res_wb_cells{open_wb(*res_cells)};
    if (!res_wb_cells) {
      return 1;
    }
    const cppxls::core::Workbook wb_cells{std::move(*res_wb_cells)};
    auto res_ws{cppxls::xls::parse_worksheet(wb_cells, 0)};
    const cppxls::core::Cell* p_num{
        res_ws ? sheet_cell(*res_ws, 0, 255) : nullptr};
    const cppxls::core::Cell* p_str{
        res_ws ? sheet_cell(*res_ws, 1, 255) : nullptr};
    const cppxls::core::Cell* p_fn{
        res_ws ? sheet_cell(*res_ws, 2, 255) : nullptr};
    if (p_num == nullptr || p_num->fp8_value != 1.0 || p_str == nullptr ||
        p_fn == nullptr || !p_fn->opt_formula ||
        cppxls::core::cell_text(wb_cells, *p_str).str_value != "x" ||
        cppxls::core::worksheet_col_count(*res_ws) != 256) {
      std::println("mode {}: column 255 roundtrip wrong", str_mode);
      return 1;
    }
    const auto res_merge{
        cppxls::xls::write_workbook_bytes(fn_merge_wb(255, 255), e_mode)};
    if (!res_merge) {
      std::println("mode {}: merge column 255 rejected: {}", str_mode,
                   res_merge.error().str_message);
      return 1;
    }
    auto res_wb_merge{open_wb(*res_merge)};
    if (!res_wb_merge) {
      return 1;
    }
    const cppxls::core::Workbook wb_merge{std::move(*res_wb_merge)};
    auto res_mws{cppxls::xls::parse_worksheet(wb_merge, 0)};
    if (!res_mws || res_mws->vec_merges.size() != 1 ||
        !merge_is(res_mws->vec_merges[0], 0, 0, 255, 255)) {
      std::println("mode {}: merge column 255 roundtrip wrong", str_mode);
      return 1;
    }
    for (const std::uint32_t ku4_col : {256U, 257U, 65536U, 0xFFFFFFFFU}) {
      const std::string str_what{std::format("cell column {}", ku4_col)};
      if (!fn_rejects(fn_cell_wb(ku4_col, 7), str_what)) {
        return 1;
      }
    }
    for (const std::uint32_t ku4_kinds : {1U, 2U, 4U}) {
      const std::string str_what{
          std::format("cell kinds {} column 256", ku4_kinds)};
      if (!fn_rejects(fn_cell_wb(256, ku4_kinds), str_what)) {
        return 1;
      }
    }
    if (!fn_rejects(fn_merge_wb(0, 256), "merge c2 256") ||
        !fn_rejects(fn_merge_wb(256, 256), "merge columns 256") ||
        !fn_rejects(fn_merge_wb(255, 256), "merge c1 255 c2 256") ||
        !fn_rejects(fn_merge_wb(256, 300), "merge columns past limit") ||
        !fn_rejects(fn_merge_wb(300, 256), "merge c1 past c2") ||
        !fn_rejects(fn_merge_wb(0xFFFFFFFFU, 0xFFFFFFFFU),
                    "merge columns max")) {
      return 1;
    }
    if (st_m == 0) {
      cppxls::xls::WriteWorkbook wb_unsorted{fn_cell_wb(256, 7)};
      cppxls::xls::WriteSheet& sheet{wb_unsorted.vec_sheets[0]};
      sheet.vec_cells.push_back(
          cppxls::xls::WriteCell{.u4_row = 3, .u4_col = 5, .fp8_value = 6.0});
      sheet.vec_cells.insert(sheet.vec_cells.begin(),
                             cppxls::xls::WriteCell{.u4_row = 4, .u4_col = 5,
                                                     .fp8_value = 5.0});
      if (!fn_rejects(wb_unsorted, "unsorted cells column 256")) {
        return 1;
      }
      vec_full = *res_cells;
    } else {
      vec_fast = *res_cells;
    }
  }
  if (vec_full != vec_fast) {
    std::println("column 255 full bytes differ from fast: {} vs {}",
                 vec_full.size(), vec_fast.size());
    return 1;
  }
  return 0;
}

auto case_write_formula_utf8() -> int {
  constexpr std::array<std::string_view, 7> karr_bad{
      "=\"x\x80y\"",       "=\"\xC0\xAF\"",    "=\"\xE0\x80\xAF\"",
      "=\"\xED\xA0\x80\"", "=\"ok\xE4\xB8\"",  "=\"\xF4\x90\x80\x80\"",
      "=\"\xFF\""};
  constexpr std::array<std::string_view, 5> karr_good{
      "=\"\xE4\xB8\xAD\xE6\x96\x87\"", "=\"\xF0\x9F\x98\x80\"",
      "=\"\xC2\x80\xDF\xBF\"", "=\"a\"&\"\xE4\xB8\xAD\"",
      "IF(A1>0,\"\xE4\xB8\xAD\",\"small\")&\"-ok\""};
  constexpr std::array<std::string_view, 2> karr_mode_names{"full", "fast"};
  const auto fn_wb{[](std::string str_formula) -> cppxls::xls::WriteWorkbook {
    cppxls::xls::WriteWorkbook wb{};
    cppxls::xls::WriteSheet sheet{};
    sheet.str_name = "S";
    sheet.vec_cells = {cppxls::xls::WriteCell{
        .u4_row = 0, .u4_col = 0, .opt_formula = std::move(str_formula),
        .fp8_value = 0.0}};
    wb.vec_sheets = {std::move(sheet)};
    return wb;
  }};
  for (std::size_t st_bad{0}; st_bad < karr_bad.size(); ++st_bad) {
    for (std::size_t st_m{0}; st_m < karr_mode_names.size(); ++st_m) {
      const cppxls::xls::SaveMode e_mode{
          st_m == 0 ? cppxls::xls::SaveMode::eFull
                    : cppxls::xls::SaveMode::eFastWrite};
      const std::string_view str_mode{karr_mode_names[st_m]};
      const auto res{cppxls::xls::write_workbook_bytes(
          fn_wb(std::string{karr_bad[st_bad]}), e_mode)};
      if (res || res.error().u1_code != cppxls::core::ErrorCode::kInvalid) {
        std::println("mode {}: formula sample {} accepted (code {})", str_mode,
                     st_bad,
                     res ? std::string{"ok"}
                         : std::string{cppxls::core::error_text(
                               res.error().u1_code)});
        return 1;
      }
    }
  }
  for (std::size_t st_good{0}; st_good < karr_good.size(); ++st_good) {
    std::string_view str_body{karr_good[st_good]};
    if (str_body.front() == '=') {
      str_body.remove_prefix(1);
    }
    for (std::size_t st_m{0}; st_m < karr_mode_names.size(); ++st_m) {
      const cppxls::xls::SaveMode e_mode{
          st_m == 0 ? cppxls::xls::SaveMode::eFull
                    : cppxls::xls::SaveMode::eFastWrite};
      const std::string_view str_mode{karr_mode_names[st_m]};
      const auto res{cppxls::xls::write_workbook_bytes(
          fn_wb(std::string{karr_good[st_good]}), e_mode)};
      if (!res) {
        std::println("mode {}: good formula {} rejected: {}", str_mode,
                     st_good, res.error().str_message);
        return 1;
      }
      auto res_wb2{open_wb(*res)};
      if (!res_wb2) {
        return 1;
      }
      const cppxls::core::Workbook wb2{std::move(*res_wb2)};
      auto res_ws{cppxls::xls::parse_worksheet(wb2, 0)};
      const cppxls::core::Cell* p{
          res_ws ? sheet_cell(*res_ws, 0, 0) : nullptr};
      if (p == nullptr || !p->opt_formula || *p->opt_formula != str_body) {
        std::println("mode {}: good formula {} roundtrip wrong: {}", str_mode,
                     st_good,
                     p && p->opt_formula ? *p->opt_formula : std::string{"?"});
        return 1;
      }
    }
  }
  return 0;
}

auto case_crypt_read_pw_utf8() -> int {
  cppxls::xls::WriteWorkbook wb{};
  cppxls::xls::WriteSheet sheet{};
  sheet.str_name = "S";
  sheet.vec_cells = {cppxls::xls::WriteCell{.u4_row = 0, .u4_col = 0,
                                             .fp8_value = 1.0}};
  wb.vec_sheets = {std::move(sheet)};
  const auto fn_code{[](const auto& res) -> cppxls::core::ErrorCode {
    return res ? cppxls::core::ErrorCode::kOk : res.error().u1_code;
  }};
  const auto fn_want{[](std::string_view str_what,
                        cppxls::core::ErrorCode e_got,
                        cppxls::core::ErrorCode e_want,
                        std::size_t st_sample) -> bool {
    if (e_got != e_want) {
      std::println("sample {} {}: code {} want {}", st_sample, str_what,
                   cppxls::core::error_text(e_got),
                   cppxls::core::error_text(e_want));
      return false;
    }
    return true;
  }};
  const std::filesystem::path pth_enc{"xls_read_pw_enc.tmp"};
  const std::filesystem::path pth_plain{"xls_read_pw_plain.tmp"};
  std::error_code ec_remove{};
  std::filesystem::remove(pth_enc, ec_remove);
  std::filesystem::remove(pth_plain, ec_remove);
  const auto res_plain{cppxls::xls::write_workbook_bytes(wb)};
  const auto res_enc{cppxls::xls::write_workbook_bytes(wb, "secret")};
  const auto res_file_enc{
      cppxls::xls::write_workbook_file(pth_enc, wb, "secret")};
  const auto res_file_plain{cppxls::xls::write_workbook_file(pth_plain, wb)};
  if (!res_plain || !res_enc || !res_file_enc || !res_file_plain) {
    std::println("fixture write failed");
    return 1;
  }
  constexpr std::array<std::string_view, 5> karr_bad{
      "\x80", "secret\xC0", "\xED\xA0\x80", "pw\xE4\xB8", "\xFF"};
  bool b_ok{true};
  for (std::size_t st_bad{0}; st_bad < karr_bad.size() && b_ok; ++st_bad) {
    const std::string str_bad{karr_bad[st_bad]};
    b_ok = fn_want("encrypted buffer full",
                   fn_code(cppxls::xls::open_workbook_buffer(
                       *res_enc, cppxls::core::OpenMode::eFull, str_bad)),
                   cppxls::core::ErrorCode::kInvalid, st_bad) &&
           fn_want("encrypted buffer fast",
                   fn_code(cppxls::xls::open_workbook_buffer(
                       *res_enc, cppxls::core::OpenMode::eFastRead, str_bad)),
                   cppxls::core::ErrorCode::kInvalid, st_bad) &&
           fn_want("encrypted owned",
                   fn_code(cppxls::xls::open_workbook_owned(
                       std::vector<std::byte>{*res_enc},
                       cppxls::core::OpenMode::eFull, str_bad)),
                   cppxls::core::ErrorCode::kInvalid, st_bad) &&
           fn_want("encrypted file",
                   fn_code(cppxls::xls::open_workbook_file(
                       pth_enc, cppxls::core::OpenMode::eFull, str_bad)),
                   cppxls::core::ErrorCode::kInvalid, st_bad) &&
           fn_want("plain buffer",
                   fn_code(cppxls::xls::open_workbook_buffer(
                       *res_plain, cppxls::core::OpenMode::eFull, str_bad)),
                   cppxls::core::ErrorCode::kInvalid, st_bad) &&
           fn_want("plain file",
                   fn_code(cppxls::xls::open_workbook_file(
                       pth_plain, cppxls::core::OpenMode::eFull, str_bad)),
                   cppxls::core::ErrorCode::kInvalid, st_bad);
  }
  if (b_ok) {
    b_ok = fn_want("encrypted no password",
                   fn_code(cppxls::xls::open_workbook_buffer(
                       *res_enc, cppxls::core::OpenMode::eFull, "")),
                   cppxls::core::ErrorCode::kUnsupportedEncryption, 0) &&
           fn_want("plain no password full",
                   fn_code(cppxls::xls::open_workbook_buffer(
                       *res_plain, cppxls::core::OpenMode::eFull, "")),
                   cppxls::core::ErrorCode::kOk, 0) &&
           fn_want("plain no password fast",
                   fn_code(cppxls::xls::open_workbook_buffer(
                       *res_plain, cppxls::core::OpenMode::eFastRead, "")),
                   cppxls::core::ErrorCode::kOk, 0) &&
           fn_want("plain no password file",
                   fn_code(cppxls::xls::open_workbook_file(
                       pth_plain, cppxls::core::OpenMode::eFull, "")),
                   cppxls::core::ErrorCode::kOk, 0);
  }
  const char kchr_pw[]{"pw \xE6\xB5\x8B\xE8\xAF\x95"};
  for (const cppxls::xls::SaveMode e_save :
       {cppxls::xls::SaveMode::eFull, cppxls::xls::SaveMode::eFastWrite}) {
    if (!b_ok) {
      break;
    }
    const auto res_e{cppxls::xls::write_workbook_bytes(wb, e_save, kchr_pw)};
    if (!res_e) {
      std::println("unicode password write failed: {}",
                   res_e.error().str_message);
      b_ok = false;
      break;
    }
    for (const cppxls::core::OpenMode e_open :
         {cppxls::core::OpenMode::eFull, cppxls::core::OpenMode::eFastRead}) {
      const auto res_o{
          cppxls::xls::open_workbook_buffer(*res_e, e_open, kchr_pw)};
      if (!res_o) {
        std::println("unicode password reopen failed: {}",
                     res_o.error().str_message);
        b_ok = false;
      }
    }
    b_ok = b_ok &&
           fn_want("unicode password with ascii guess",
                   fn_code(cppxls::xls::open_workbook_buffer(
                       *res_e, cppxls::core::OpenMode::eFull, "secret")),
                   cppxls::core::ErrorCode::kWrongPassword, 0);
  }
  if (b_ok) {
    b_ok = fn_want("file with password",
                   fn_code(cppxls::xls::open_workbook_file(
                       pth_enc, cppxls::core::OpenMode::eFull, "secret")),
                   cppxls::core::ErrorCode::kOk, 0);
  }
  std::filesystem::remove(pth_enc, ec_remove);
  std::filesystem::remove(pth_plain, ec_remove);
  return b_ok ? 0 : 1;
}

constexpr std::array<std::string_view, 3> karr_xlsx_open_entries{"file",
                                                                 "buffer",
                                                                 "owned"};

constexpr std::array<std::string_view, 2> karr_xlsx_open_families{
    "open_xlsx", "seq"};

struct XlsxOpenSample {
  std::string_view str_name{};
  std::vector<std::byte> vec_data{};
  std::string str_pw{};
  std::filesystem::path pth_file{};
};

struct XlsxOpenSamples {
  std::array<XlsxOpenSample, 3> arr_samples{};
};

struct XlsxOpenCase {
  std::string_view str_name{};
  std::size_t st_sample{0};
  std::string_view str_pw{};
  cppxls::core::ErrorCode e_want{cppxls::core::ErrorCode::kOk};
  bool b_default{false};
};

[[nodiscard]] auto fn_xlsx_open_samples_build(
    const std::vector<std::byte>& vec_zip, std::string_view str_pw_agile,
    std::string_view str_pw_std, std::string_view str_prefix)
    -> cppxls::core::Result<XlsxOpenSamples> {
  XlsxOpenSamples samples{};
  samples.arr_samples[0] =
      XlsxOpenSample{.str_name = "plain", .vec_data = vec_zip};
  samples.arr_samples[1] = XlsxOpenSample{
      .str_name = "agile",
      .vec_data = t_agile_ole(vec_zip, str_pw_agile, 64),
      .str_pw = std::string{str_pw_agile}};
  auto res_std{t_std_ole(vec_zip, str_pw_std)};
  if (!res_std) {
    return std::unexpected{res_std.error()};
  }
  samples.arr_samples[2] = XlsxOpenSample{
      .str_name = "standard",
      .vec_data = std::move(*res_std),
      .str_pw = std::string{str_pw_std}};
  for (XlsxOpenSample& sample : samples.arr_samples) {
    sample.pth_file = std::filesystem::path{
        std::format("{}_{}.tmp", str_prefix, sample.str_name)};
  }
  return samples;
}

[[nodiscard]] auto fn_xlsx_open_samples_write(const XlsxOpenSamples& samples)
    -> bool {
  for (const XlsxOpenSample& sample : samples.arr_samples) {
    std::error_code ec_remove{};
    std::filesystem::remove(sample.pth_file, ec_remove);
    const auto res{
        cppxls::core::write_file_bytes(sample.pth_file, sample.vec_data)};
    if (!res) {
      std::println("fixture write failed: {}", res.error().str_message);
      return false;
    }
  }
  return true;
}

auto fn_xlsx_open_samples_remove(const XlsxOpenSamples& samples) -> void {
  for (const XlsxOpenSample& sample : samples.arr_samples) {
    std::error_code ec_remove{};
    std::filesystem::remove(sample.pth_file, ec_remove);
  }
}

[[nodiscard]] auto fn_xlsx_open_entry(
    std::size_t st_entry, const XlsxOpenSample& sample,
    cppxls::core::OpenMode e_mode, std::string_view str_pw)
    -> cppxls::core::Result<cppxls::core::Workbook> {
  if (st_entry == 0) {
    return cppxls::xlsx::open_xlsx_file(sample.pth_file, e_mode, str_pw);
  }
  if (st_entry == 1) {
    return cppxls::xlsx::open_xlsx_buffer(sample.vec_data, e_mode, str_pw);
  }
  return cppxls::xlsx::open_xlsx_owned(
      std::vector<std::byte>{sample.vec_data}, e_mode, str_pw);
}

[[nodiscard]] auto fn_xlsx_open_default(std::size_t st_entry,
                                        const XlsxOpenSample& sample,
                                        bool b_with_mode)
    -> cppxls::core::Result<cppxls::core::Workbook> {
  if (st_entry == 0) {
    return b_with_mode
               ? cppxls::xlsx::open_xlsx_file(
                     sample.pth_file, cppxls::core::OpenMode::eFull)
               : cppxls::xlsx::open_xlsx_file(sample.pth_file);
  }
  if (st_entry == 1) {
    return b_with_mode
               ? cppxls::xlsx::open_xlsx_buffer(
                     sample.vec_data, cppxls::core::OpenMode::eFull)
               : cppxls::xlsx::open_xlsx_buffer(sample.vec_data);
  }
  return b_with_mode
             ? cppxls::xlsx::open_xlsx_owned(
                   std::vector<std::byte>{sample.vec_data},
                   cppxls::core::OpenMode::eFull)
             : cppxls::xlsx::open_xlsx_owned(
                   std::vector<std::byte>{sample.vec_data});
}

[[nodiscard]] auto fn_xlsx_open_code(const auto& res)
    -> cppxls::core::ErrorCode {
  return res ? cppxls::core::ErrorCode::kOk : res.error().u1_code;
}

[[nodiscard]] auto fn_xlsx_open_code_is(std::string_view str_what,
                                        cppxls::core::ErrorCode e_got,
                                        cppxls::core::ErrorCode e_want)
    -> bool {
  if (e_got != e_want) {
    std::println("{}: code {} want {}", str_what,
                 cppxls::core::error_text(e_got),
                 cppxls::core::error_text(e_want));
    return false;
  }
  return true;
}

[[nodiscard]] auto fn_xlsx_open_check(
    std::string_view str_what,
    cppxls::core::Result<cppxls::core::Workbook> res,
    cppxls::core::ErrorCode e_want) -> bool {
  if (!fn_xlsx_open_code_is(str_what, fn_xlsx_open_code(res), e_want)) {
    return false;
  }
  if (!res) {
    return true;
  }
  if (!res->b_xlsx || res->vec_sheets.size() != 1) {
    std::println("{}: workbook shape wrong", str_what);
    return false;
  }
  const auto res_ws{cppxls::xlsx::parse_xlsx_worksheet(*res, 0)};
  const cppxls::core::Cell* p_a1{res_ws ? sheet_cell(*res_ws, 0, 0) : nullptr};
  const cppxls::core::Cell* p_b1{res_ws ? sheet_cell(*res_ws, 0, 1) : nullptr};
  if (p_a1 == nullptr || p_a1->fp8_value != 7.25 || p_b1 == nullptr ||
      !p_b1->opt_str || *p_b1->opt_str != "enc") {
    std::println("{}: cell content wrong", str_what);
    return false;
  }
  return true;
}

[[nodiscard]] auto fn_seq_open_entry(std::size_t st_entry,
                                     const XlsxOpenSample& sample,
                                     std::string_view str_pw)
    -> cppxls::core::Result<cppxls::xlsx::SeqStream> {
  if (st_entry == 0) {
    return cppxls::xlsx::seq_open_file(sample.pth_file, str_pw);
  }
  if (st_entry == 1) {
    return cppxls::xlsx::seq_open_buffer(sample.vec_data, str_pw);
  }
  return cppxls::xlsx::seq_open_owned(
      std::vector<std::byte>{sample.vec_data}, str_pw);
}

[[nodiscard]] auto fn_seq_open_check(
    std::string_view str_what,
    cppxls::core::Result<cppxls::xlsx::SeqStream> res,
    cppxls::core::ErrorCode e_want) -> bool {
  if (!fn_xlsx_open_code_is(str_what, fn_xlsx_open_code(res), e_want)) {
    return false;
  }
  if (!res) {
    return true;
  }
  const auto res_sheet{cppxls::xlsx::seq_sheet_next(*res)};
  if (!res_sheet || !*res_sheet || **res_sheet != "Sheet1") {
    std::println("{}: seq sheet wrong", str_what);
    return false;
  }
  const auto res_a1{cppxls::xlsx::seq_cell_next(*res)};
  if (!res_a1 || !*res_a1 || (*res_a1)->u4_row != 0 ||
      (*res_a1)->u4_col != 0 || (*res_a1)->fp8_value != 7.25) {
    std::println("{}: seq cell A1 wrong", str_what);
    return false;
  }
  const auto res_b1{cppxls::xlsx::seq_cell_next(*res)};
  if (!res_b1 || !*res_b1 || (*res_b1)->u4_col != 1 ||
      (*res_b1)->str_text != "enc") {
    std::println("{}: seq cell B1 wrong", str_what);
    return false;
  }
  return true;
}

auto case_xlsx_open_entries() -> int {
  XlsxSpec spec{};
  spec.str_sheet1 =
      "<sheetData><row r=\"1\"><c r=\"A1\"><v>7.25</v></c>"
      "<c r=\"B1\" t=\"inlineStr\"><is><t>enc</t></is></c></row></sheetData>";
  auto res_samples{fn_xlsx_open_samples_build(
      make_xlsx(spec), "pw1", "pw2", "xlsx_open_entries")};
  if (!res_samples) {
    return 1;
  }
  const XlsxOpenSamples samples{std::move(*res_samples)};
  constexpr std::array<XlsxOpenCase, 8> karr_matrix{{
      {.str_name = "no password",
       .st_sample = 0,
       .str_pw = "",
       .e_want = cppxls::core::ErrorCode::kOk,
       .b_default = true},
      {.str_name = "password given",
       .st_sample = 0,
       .str_pw = "pw",
       .e_want = cppxls::core::ErrorCode::kUnsupportedEncryption},
      {.str_name = "correct password",
       .st_sample = 1,
       .str_pw = "pw1",
       .e_want = cppxls::core::ErrorCode::kOk},
      {.str_name = "wrong password",
       .st_sample = 1,
       .str_pw = "nope",
       .e_want = cppxls::core::ErrorCode::kWrongPassword},
      {.str_name = "no password",
       .st_sample = 1,
       .str_pw = "",
       .e_want = cppxls::core::ErrorCode::kUnsupportedEncryption,
       .b_default = true},
      {.str_name = "correct password",
       .st_sample = 2,
       .str_pw = "pw2",
       .e_want = cppxls::core::ErrorCode::kOk},
      {.str_name = "wrong password",
       .st_sample = 2,
       .str_pw = "nope",
       .e_want = cppxls::core::ErrorCode::kWrongPassword},
      {.str_name = "no password",
       .st_sample = 2,
       .str_pw = "",
       .e_want = cppxls::core::ErrorCode::kUnsupportedEncryption,
       .b_default = true},
  }};
  if (!fn_xlsx_open_samples_write(samples)) {
    fn_xlsx_open_samples_remove(samples);
    return 1;
  }
  bool b_ok{true};
  for (const XlsxOpenCase& row : karr_matrix) {
    const XlsxOpenSample& sample{samples.arr_samples[row.st_sample]};
    for (std::size_t st_entry{0};
         st_entry < karr_xlsx_open_entries.size(); ++st_entry) {
      const std::string str_what{std::format(
          "{} entry {}: {}", sample.str_name,
          karr_xlsx_open_entries[st_entry], row.str_name)};
      b_ok = fn_xlsx_open_check(
                 str_what,
                 fn_xlsx_open_entry(st_entry, sample,
                                    cppxls::core::OpenMode::eFull, row.str_pw),
                 row.e_want) &&
             b_ok;
      if (row.e_want == cppxls::core::ErrorCode::kOk) {
        b_ok = fn_xlsx_open_check(
                   str_what + " fast read",
                   fn_xlsx_open_entry(st_entry, sample,
                                      cppxls::core::OpenMode::eFastRead,
                                      row.str_pw),
                   row.e_want) &&
               b_ok;
      }
      if (!row.b_default) {
        continue;
      }
      for (const bool b_with_mode : {true, false}) {
        b_ok = fn_xlsx_open_check(
                   std::format("{} [{}]", str_what,
                               b_with_mode ? "password argument omitted"
                                           : "mode and password omitted"),
                   fn_xlsx_open_default(st_entry, sample, b_with_mode),
                   row.e_want) &&
               b_ok;
      }
    }
  }
  fn_xlsx_open_samples_remove(samples);
  return b_ok ? 0 : 1;
}

auto case_xlsx_open_pw_utf8() -> int {
  XlsxSpec spec{};
  spec.str_sheet1 =
      "<sheetData><row r=\"1\"><c r=\"A1\"><v>7.25</v></c>"
      "<c r=\"B1\" t=\"inlineStr\"><is><t>enc</t></is></c></row></sheetData>";
  const char kchr_pw[]{"pw \xE6\xB5\x8B\xE8\xAF\x95"};
  auto res_samples{fn_xlsx_open_samples_build(
      make_xlsx(spec), kchr_pw, kchr_pw, "xlsx_open_pw_utf8")};
  if (!res_samples) {
    return 1;
  }
  const XlsxOpenSamples samples{std::move(*res_samples)};
  constexpr std::array<std::string_view, 5> karr_bad{
      "\x80", "secret\xC0", "\xED\xA0\x80", "pw\xE4\xB8", "\xFF"};
  const XlsxOpenSample missing{
      .str_name = "missing",
      .vec_data = {},
      .str_pw = {},
      .pth_file = "xlsx_open_pw_utf8_missing.tmp"};
  std::error_code ec_remove{};
  std::filesystem::remove(missing.pth_file, ec_remove);
  if (!fn_xlsx_open_samples_write(samples)) {
    fn_xlsx_open_samples_remove(samples);
    return 1;
  }
  const auto fn_check{
      [&](std::string_view str_what, std::size_t st_family,
          std::size_t st_entry, const XlsxOpenSample& sample,
          std::string_view str_pw, cppxls::core::ErrorCode e_want) -> bool {
        if (st_family == 0) {
          return fn_xlsx_open_check(
              str_what,
              fn_xlsx_open_entry(st_entry, sample,
                                 cppxls::core::OpenMode::eFull, str_pw),
              e_want);
        }
        return fn_seq_open_check(
            str_what, fn_seq_open_entry(st_entry, sample, str_pw), e_want);
      }};
  bool b_ok{true};
  for (std::size_t st_bad{0}; st_bad < karr_bad.size(); ++st_bad) {
    for (const XlsxOpenSample& sample : samples.arr_samples) {
      for (std::size_t st_family{0};
           st_family < karr_xlsx_open_families.size(); ++st_family) {
        for (std::size_t st_entry{0};
             st_entry < karr_xlsx_open_entries.size(); ++st_entry) {
          b_ok = fn_check(
                     std::format(
                         "invalid utf8 password sample {} on {} {} entry {}",
                         st_bad, sample.str_name,
                         karr_xlsx_open_families[st_family],
                         karr_xlsx_open_entries[st_entry]),
                     st_family, st_entry, sample,
                     std::string{karr_bad[st_bad]},
                     cppxls::core::ErrorCode::kInvalid) &&
                 b_ok;
        }
      }
    }
  }
  for (std::size_t st_sample{1}; st_sample < samples.arr_samples.size();
       ++st_sample) {
    const XlsxOpenSample& sample{samples.arr_samples[st_sample]};
    for (std::size_t st_family{0};
         st_family < karr_xlsx_open_families.size(); ++st_family) {
      for (std::size_t st_entry{0};
           st_entry < karr_xlsx_open_entries.size(); ++st_entry) {
        const std::string str_what{std::format(
            "unicode password on {} {} entry {}", sample.str_name,
            karr_xlsx_open_families[st_family],
            karr_xlsx_open_entries[st_entry])};
        b_ok = fn_check(str_what, st_family, st_entry, sample, kchr_pw,
                        cppxls::core::ErrorCode::kOk) &&
               b_ok;
        b_ok = fn_check(str_what + " with ascii guess", st_family, st_entry,
                        sample, "pw ",
                        cppxls::core::ErrorCode::kWrongPassword) &&
               b_ok;
      }
    }
  }
  for (std::size_t st_family{0}; st_family < karr_xlsx_open_families.size();
       ++st_family) {
    for (std::size_t st_entry{0}; st_entry < karr_xlsx_open_entries.size();
         ++st_entry) {
      b_ok = fn_check(
                 std::format("unicode password on plain {} entry {}",
                             karr_xlsx_open_families[st_family],
                             karr_xlsx_open_entries[st_entry]),
                 st_family, st_entry, samples.arr_samples[0], kchr_pw,
                 cppxls::core::ErrorCode::kUnsupportedEncryption) &&
             b_ok;
    }
    b_ok = fn_check(
               std::format(
                   "missing path with invalid utf8 password sample 0 on {} "
                   "entry file",
                   karr_xlsx_open_families[st_family]),
               st_family, 0, missing, std::string{karr_bad[0]},
               cppxls::core::ErrorCode::kInvalid) &&
           b_ok;
    b_ok = fn_check(
               std::format(
                   "missing path with a valid password on {} entry file",
                   karr_xlsx_open_families[st_family]),
               st_family, 0, missing, "pw", cppxls::core::ErrorCode::kOpen) &&
           b_ok;
    b_ok = fn_check(
               std::format("missing path without password on {} entry file",
                           karr_xlsx_open_families[st_family]),
               st_family, 0, missing, "", cppxls::core::ErrorCode::kOpen) &&
           b_ok;
  }
  fn_xlsx_open_samples_remove(samples);
  return b_ok ? 0 : 1;
}

struct NestingProbe {
  cppxls::core::ErrorCode e_code{cppxls::core::ErrorCode::kOk};
  std::string str_text{};
};

constexpr std::size_t kStSstTextDepth{3};
constexpr std::size_t kStSheetIsDepth{5};
constexpr std::size_t kStNestingDeep{4096};

[[nodiscard]] auto fn_nesting_text(std::size_t st_wrap) -> std::string {
  std::string str_out{"a"};
  str_out.reserve(st_wrap * 7 + 1);
  for (std::size_t st_i{0}; st_i < st_wrap; ++st_i) {
    str_out += "<x>";
  }
  str_out += "b";
  for (std::size_t st_i{0}; st_i < st_wrap; ++st_i) {
    str_out += "</x>";
  }
  return str_out;
}

[[nodiscard]] auto fn_nesting_spec_sst(std::size_t st_depth) -> XlsxSpec {
  XlsxSpec spec{};
  spec.str_sst =
      "<si><t>" + fn_nesting_text(st_depth - kStSstTextDepth) + "</t></si>";
  spec.str_sheet1 =
      "<sheetData><row r=\"1\"><c r=\"A1\" t=\"s\"><v>0</v></c></row></sheetData>";
  return spec;
}

[[nodiscard]] auto fn_nesting_spec_sheet(std::size_t st_depth) -> XlsxSpec {
  XlsxSpec spec{};
  spec.str_sheet1 =
      "<sheetData><row r=\"1\"><c r=\"A1\" t=\"inlineStr\"><is>" +
      fn_nesting_text(st_depth - kStSheetIsDepth) + "</is></c></row></sheetData>";
  return spec;
}

[[nodiscard]] auto fn_nesting_spec_sheet_skipped(std::size_t st_depth)
    -> XlsxSpec {
  XlsxSpec spec{};
  spec.str_sheet1 =
      "<sheetData><row r=\"1\"><c r=\"A1\" t=\"inlineStr\"><junk>" +
      fn_nesting_text(st_depth - kStSheetIsDepth) +
      "</junk><is><t>ab</t></is></c></row></sheetData>";
  return spec;
}

[[nodiscard]] auto fn_nesting_probe_scan(std::size_t st_depth)
    -> NestingProbe {
  NestingProbe probe{};
  const std::string str_xml{"<r>" + fn_nesting_text(st_depth - 1) + "</r>"};
  std::vector<std::byte> vec_part{};
  for (const char ch : str_xml) {
    vec_part.push_back(static_cast<std::byte>(ch));
  }
  auto res_cur{cppxls::core::xml_open(vec_part)};
  if (!res_cur) {
    probe.e_code = res_cur.error().u1_code;
    return probe;
  }
  while (true) {
    const auto res_kind{cppxls::core::xml_next(*res_cur)};
    if (!res_kind) {
      probe.e_code = res_kind.error().u1_code;
      return probe;
    }
    if (*res_kind == cppxls::core::XmlKind::eEnd) {
      return probe;
    }
    if (*res_kind == cppxls::core::XmlKind::eText) {
      probe.str_text.append(cppxls::core::xml_value(*res_cur));
    }
  }
}

[[nodiscard]] auto fn_nesting_probe_full(const XlsxSpec& spec,
                                         cppxls::core::OpenMode e_mode)
    -> NestingProbe {
  NestingProbe probe{};
  auto res{cppxls::xlsx::open_xlsx_owned(make_xlsx(spec), e_mode)};
  if (!res) {
    probe.e_code = res.error().u1_code;
    return probe;
  }
  const auto res_ws{cppxls::xlsx::parse_xlsx_worksheet(*res, 0)};
  if (!res_ws) {
    probe.e_code = res_ws.error().u1_code;
    return probe;
  }
  const cppxls::core::Cell* p_a1{sheet_cell(*res_ws, 0, 0)};
  if (p_a1 != nullptr) {
    probe.str_text = cppxls::core::cell_text(*res, *p_a1).str_value;
  }
  return probe;
}

[[nodiscard]] auto fn_nesting_probe_seq(const XlsxSpec& spec)
    -> NestingProbe {
  NestingProbe probe{};
  auto res{cppxls::xlsx::seq_open_owned(make_xlsx(spec), {})};
  if (!res) {
    probe.e_code = res.error().u1_code;
    return probe;
  }
  const auto res_sheet{cppxls::xlsx::seq_sheet_next(*res)};
  if (!res_sheet) {
    probe.e_code = res_sheet.error().u1_code;
    return probe;
  }
  if (*res_sheet) {
    const auto res_cell{cppxls::xlsx::seq_cell_next(*res)};
    if (!res_cell) {
      probe.e_code = res_cell.error().u1_code;
      return probe;
    }
    if (*res_cell) {
      probe.str_text.assign((*res_cell)->str_text);
    }
  }
  return probe;
}

[[nodiscard]] auto fn_nesting_check(std::string_view str_what,
                                    const NestingProbe& probe,
                                    cppxls::core::ErrorCode e_want) -> bool {
  if (probe.e_code != e_want) {
    std::println(std::cerr, "{}: code {} want {}", str_what,
                 cppxls::core::error_text(probe.e_code),
                 cppxls::core::error_text(e_want));
    return false;
  }
  if (probe.e_code == cppxls::core::ErrorCode::kOk &&
      probe.str_text != "ab") {
    std::println(std::cerr, "{}: text wrong: [{}]", str_what, probe.str_text);
    return false;
  }
  return true;
}

auto case_xml_depth_limit() -> int {
  constexpr std::array<std::size_t, 3> karr_depth{256, 257, kStNestingDeep};
  constexpr std::array<cppxls::core::ErrorCode, 3> karr_want{
      cppxls::core::ErrorCode::kOk, cppxls::core::ErrorCode::kParse,
      cppxls::core::ErrorCode::kParse};
  constexpr std::array<cppxls::core::OpenMode, 2> karr_modes{
      cppxls::core::OpenMode::eFull, cppxls::core::OpenMode::eFastRead};
  bool b_ok{true};
  for (std::size_t st_d{0}; st_d < karr_depth.size(); ++st_d) {
    const std::size_t kst_depth{karr_depth[st_d]};
    const cppxls::core::ErrorCode ke_want{karr_want[st_d]};
    b_ok = fn_nesting_check(std::format("scanner depth {}", kst_depth),
                            fn_nesting_probe_scan(kst_depth), ke_want) &&
           b_ok;
    for (const cppxls::core::OpenMode e_mode : karr_modes) {
      const std::string_view kstr_mode{
          e_mode == cppxls::core::OpenMode::eFull ? "full" : "fast"};
      b_ok = fn_nesting_check(
                 std::format("full sst depth {} mode {}", kst_depth, kstr_mode),
                 fn_nesting_probe_full(fn_nesting_spec_sst(kst_depth), e_mode),
                 ke_want) &&
             b_ok;
    }
    b_ok = fn_nesting_check(
               std::format("full sheet depth {}", kst_depth),
               fn_nesting_probe_full(fn_nesting_spec_sheet(kst_depth),
                                     cppxls::core::OpenMode::eFull),
               ke_want) &&
           b_ok;
    b_ok = fn_nesting_check(
               std::format("full sheet skipped subtree depth {}", kst_depth),
               fn_nesting_probe_full(fn_nesting_spec_sheet_skipped(kst_depth),
                                     cppxls::core::OpenMode::eFull),
               ke_want) &&
           b_ok;
    b_ok = fn_nesting_check(std::format("seq sst depth {}", kst_depth),
                            fn_nesting_probe_seq(fn_nesting_spec_sst(kst_depth)),
                            ke_want) &&
           b_ok;
    b_ok = fn_nesting_check(
               std::format("seq sheet depth {}", kst_depth),
               fn_nesting_probe_seq(fn_nesting_spec_sheet(kst_depth)),
               ke_want) &&
           b_ok;
    b_ok = fn_nesting_check(
               std::format("seq sheet skipped subtree depth {}", kst_depth),
               fn_nesting_probe_seq(fn_nesting_spec_sheet_skipped(kst_depth)),
               ke_want) &&
           b_ok;
  }
  return b_ok ? 0 : 1;
}

struct ScanTrace {
  cppxls::core::ErrorCode e_code{cppxls::core::ErrorCode::kOk};
  std::string str_trace{};
};

[[nodiscard]] auto fn_scan_trace_esc(std::string_view str_in) -> std::string {
  constexpr std::string_view kstr_hex{"0123456789abcdef"};
  std::string str_out;
  for (const char ch : str_in) {
    const unsigned char ku1_c{static_cast<unsigned char>(ch)};
    if (ku1_c >= 0x20 && ku1_c < 0x7F) {
      str_out.push_back(ch);
      continue;
    }
    str_out += "\\x";
    str_out.push_back(kstr_hex[ku1_c >> 4]);
    str_out.push_back(kstr_hex[ku1_c & 0x0F]);
  }
  return str_out;
}

[[nodiscard]] auto fn_scan_trace(std::string_view str_xml) -> ScanTrace {
  std::vector<std::byte> vec_part;
  for (const char ch : str_xml) {
    vec_part.push_back(static_cast<std::byte>(ch));
  }
  ScanTrace trace;
  auto res_cur{cppxls::core::xml_open(vec_part)};
  if (!res_cur) {
    trace.e_code = res_cur.error().u1_code;
    return trace;
  }
  while (true) {
    const auto res_kind{cppxls::core::xml_next(*res_cur)};
    if (!res_kind) {
      trace.e_code = res_kind.error().u1_code;
      return trace;
    }
    if (*res_kind == cppxls::core::XmlKind::eEnd) {
      return trace;
    }
    if (*res_kind == cppxls::core::XmlKind::eElem) {
      trace.str_trace += '[';
      trace.str_trace +=
          fn_scan_trace_esc(cppxls::core::xml_local_name(*res_cur));
      for (const auto& pair_a : res_cur->vec_attrs) {
        trace.str_trace += ' ';
        trace.str_trace += fn_scan_trace_esc(pair_a.first);
        trace.str_trace += "=\"";
        trace.str_trace += fn_scan_trace_esc(pair_a.second);
        trace.str_trace += '"';
      }
      trace.str_trace += cppxls::core::xml_empty(*res_cur) ? "/]" : "]";
      continue;
    }
    if (*res_kind == cppxls::core::XmlKind::eEndElem) {
      trace.str_trace += "[/";
      trace.str_trace +=
          fn_scan_trace_esc(cppxls::core::xml_local_name(*res_cur));
      trace.str_trace += ']';
      continue;
    }
    if (*res_kind == cppxls::core::XmlKind::eText) {
      trace.str_trace += '{';
      trace.str_trace +=
          fn_scan_trace_esc(cppxls::core::xml_value(*res_cur));
      trace.str_trace += '}';
    }
  }
}

auto case_xml_scan_conformance() -> int {
  const auto fn_row = [&](std::string_view str_what, std::string_view str_xml,
                         bool b_accept, std::string_view str_want) -> bool {
    const ScanTrace trace{fn_scan_trace(str_xml)};
    if (!b_accept) {
      if (trace.e_code == cppxls::core::ErrorCode::kOk) {
        std::println(std::cerr, "{}: accepted, want kParse: [{}]", str_what,
                     trace.str_trace);
        return false;
      }
      if (trace.e_code != cppxls::core::ErrorCode::kParse) {
        std::println(std::cerr, "{}: code {} want {}", str_what,
                     cppxls::core::error_text(trace.e_code),
                     cppxls::core::error_text(cppxls::core::ErrorCode::kParse));
        return false;
      }
      return true;
    }
    if (trace.e_code != cppxls::core::ErrorCode::kOk ||
        trace.str_trace != str_want) {
      std::println(std::cerr, "{}: code {} trace [{}] want [{}]", str_what,
                   cppxls::core::error_text(trace.e_code), trace.str_trace,
                   str_want);
      return false;
    }
    return true;
  };
  bool b_ok{true};
  for (const ScanNameCp& cp : karr_scan_name_cp) {
    const std::string str_name{fn_scan_utf8(cp.u4_cp)};
    const std::string str_esc{fn_scan_trace_esc(str_name)};
    const std::string str_elem{"<" + str_name + "/>"};
    const std::string str_elem_char{"<r" + str_name + "/>"};
    const std::string str_attr{"<r " + str_name + "=\"1\"/>"};
    const std::string str_attr_char{"<r a" + str_name + "=\"1\"/>"};
    b_ok = fn_row(std::format("name cp {:#x} element start", cp.u4_cp),
                  str_elem, cp.b_start, "[" + str_esc + "/]") &&
           b_ok;
    b_ok = fn_row(std::format("name cp {:#x} element char", cp.u4_cp),
                  str_elem_char, cp.b_char, "[r" + str_esc + "/]") &&
           b_ok;
    b_ok = fn_row(std::format("name cp {:#x} attr start", cp.u4_cp), str_attr,
                  cp.b_start, "[r " + str_esc + "=\"1\"/]") &&
           b_ok;
    b_ok = fn_row(std::format("name cp {:#x} attr char", cp.u4_cp),
                  str_attr_char, cp.b_char, "[r a" + str_esc + "=\"1\"/]") &&
           b_ok;
  }
  for (const ScanRow& row : karr_scan_name_rows) {
    b_ok = fn_row(row.str_label, row.str_xml, row.b_accept, row.str_trace) &&
           b_ok;
  }
  for (const std::string_view str_bad : karr_scan_name_bad) {
    const std::string str_elem{"<" + std::string{str_bad} + "/>"};
    const std::string str_attr{"<r " + std::string{str_bad} + "=\"1\"/>"};
    b_ok = fn_row("bad utf8 name element", str_elem, false, "") && b_ok;
    b_ok = fn_row("bad utf8 name attr", str_attr, false, "") && b_ok;
  }
  const auto fn_cdata_doc = [](std::string_view str_mid) {
    return "<r><![CDATA[a" + std::string{str_mid} + "b]]></r>";
  };
  for (std::uint32_t u4_cp{0}; u4_cp <= 0x20; ++u4_cp) {
    const std::string str_mid{fn_scan_utf8(u4_cp)};
    const bool b_ok_cp{u4_cp == 0x09 || u4_cp == 0x0A || u4_cp == 0x0D ||
                       u4_cp == 0x20};
    std::string str_want;
    if (b_ok_cp) {
      const std::string_view str_show{u4_cp == 0x0D
                                          ? std::string_view{"\n"}
                                          : std::string_view{str_mid}};
      str_want = "[r]{a" + fn_scan_trace_esc(str_show) + "b}[/r]";
    }
    b_ok = fn_row(std::format("cdata cp {:#x}", u4_cp), fn_cdata_doc(str_mid),
                  b_ok_cp, str_want) &&
           b_ok;
  }
  for (const std::string_view str_bad : karr_scan_cdata_bad) {
    b_ok = fn_row("cdata bad utf8", fn_cdata_doc(str_bad), false, "") && b_ok;
  }
  for (const std::uint32_t ku4_cp :
       {0x7F, 0xB7, 0xFDD0, 0xFFFD, 0x10000, 0x10FFFF}) {
    const std::string str_mid{fn_scan_utf8(ku4_cp)};
    b_ok = fn_row(std::format("cdata cp {:#x}", ku4_cp), fn_cdata_doc(str_mid),
                  true, "[r]{a" + fn_scan_trace_esc(str_mid) + "b}[/r]") &&
           b_ok;
  }
  for (const std::uint32_t ku4_cp : {0xFFFE, 0xFFFF, 0x110000}) {
    b_ok = fn_row(std::format("cdata cp {:#x}", ku4_cp),
                  fn_cdata_doc(fn_scan_utf8(ku4_cp)), false, "") &&
           b_ok;
  }
  for (const ScanRow& row : karr_scan_text_rows) {
    b_ok = fn_row(row.str_label, row.str_xml, row.b_accept, row.str_trace) &&
           b_ok;
  }
  for (const ScanRow& row : karr_scan_attr_rows) {
    b_ok = fn_row(row.str_label, row.str_xml, row.b_accept, row.str_trace) &&
           b_ok;
  }
  {
    XlsxSpec spec;
    spec.str_sst = kstr_conf_sst;
    spec.str_styles = kstr_conf_styles;
    spec.str_sheet1 = kstr_conf_sheet;
    constexpr std::array<cppxls::core::OpenMode, 2> karr_modes{
        cppxls::core::OpenMode::eFull, cppxls::core::OpenMode::eFastRead};
    for (const cppxls::core::OpenMode e_mode : karr_modes) {
      const std::string_view str_mode{
          e_mode == cppxls::core::OpenMode::eFull ? "full" : "fast"};
      auto res{cppxls::xlsx::open_xlsx_owned(make_xlsx(spec), e_mode)};
      if (!res) {
        std::println(std::cerr, "full mode {} open failed: {}", str_mode,
                     res.error().str_message);
        b_ok = false;
        continue;
      }
      if (res->vec_sst.size() != 2 || res->vec_sst[0] != "a\rb" ||
          res->vec_sst[1] != "c\nd") {
        std::println(
            std::cerr, "full mode {} sst wrong: {}", str_mode,
            res->vec_sst.size() == 2
                ? std::format("[{}] [{}]", fn_scan_trace_esc(res->vec_sst[0]),
                              fn_scan_trace_esc(res->vec_sst[1]))
                : std::format("n={}", res->vec_sst.size()));
        b_ok = false;
      }
      if (res->vec_formats.size() != 2 ||
          res->vec_formats[0].str_value != "a b" ||
          res->vec_formats[1].str_value != "c\rd") {
        std::println(
            std::cerr, "full mode {} formats wrong: {}", str_mode,
            res->vec_formats.size() == 2
                ? std::format("[{}] [{}]",
                              fn_scan_trace_esc(res->vec_formats[0].str_value),
                              fn_scan_trace_esc(res->vec_formats[1].str_value))
                : std::format("n={}", res->vec_formats.size()));
        b_ok = false;
      }
    }
    auto res{cppxls::xlsx::seq_open_owned(make_xlsx(spec), {})};
    if (!res) {
      std::println(std::cerr, "seq open failed: {}", res.error().str_message);
      b_ok = false;
    } else {
      cppxls::xlsx::SeqStream& stream{*res};
      const auto res_sheet{cppxls::xlsx::seq_sheet_next(stream)};
      const auto c1{cppxls::xlsx::seq_cell_next(stream)};
      const auto c2{cppxls::xlsx::seq_cell_next(stream)};
      const auto fn_cell = [&](const auto& res_cell) -> std::string {
        return res_cell && *res_cell ? fn_scan_trace_esc((*res_cell)->str_text)
                                     : std::string{"-"};
      };
      if (!res_sheet || !c1 || !*c1 || (*c1)->str_text != "a\rb" || !c2 ||
          !*c2 || (*c2)->str_text != "c\nd") {
        std::println(std::cerr, "seq sst wrong: [{}] [{}]", fn_cell(c1),
                     fn_cell(c2));
        b_ok = false;
      }
      if (stream.vec_formats.size() != 2 ||
          stream.vec_formats[0].str_value != "a b" ||
          stream.vec_formats[1].str_value != "c\rd") {
        std::println(
            std::cerr, "seq formats wrong: {}",
            stream.vec_formats.size() == 2
                ? std::format(
                      "[{}] [{}]",
                      fn_scan_trace_esc(stream.vec_formats[0].str_value),
                      fn_scan_trace_esc(stream.vec_formats[1].str_value))
                : std::format("n={}", stream.vec_formats.size()));
        b_ok = false;
      }
    }
  }
  return b_ok ? 0 : 1;
}

[[nodiscard]] auto fn_scan_row_ok(std::string_view str_what,
                                  std::string_view str_xml, bool b_accept,
                                  std::string_view str_want) -> bool {
  const ScanTrace trace{fn_scan_trace(str_xml)};
  if (!b_accept) {
    if (trace.e_code == cppxls::core::ErrorCode::kOk) {
      std::println(std::cerr, "{}: accepted, want kParse: [{}]", str_what,
                   trace.str_trace);
      return false;
    }
    if (trace.e_code != cppxls::core::ErrorCode::kParse) {
      std::println(std::cerr, "{}: code {} want {}", str_what,
                   cppxls::core::error_text(trace.e_code),
                   cppxls::core::error_text(cppxls::core::ErrorCode::kParse));
      return false;
    }
    return true;
  }
  if (trace.e_code != cppxls::core::ErrorCode::kOk ||
      trace.str_trace != str_want) {
    std::println(std::cerr, "{}: code {} trace [{}] want [{}]", str_what,
                 cppxls::core::error_text(trace.e_code), trace.str_trace,
                 str_want);
    return false;
  }
  return true;
}

[[nodiscard]] auto fn_scan_lookup(std::string_view str_xml,
                                  std::string_view str_name) -> std::string {
  std::vector<std::byte> vec_part{};
  for (const char ch : str_xml) {
    vec_part.push_back(static_cast<std::byte>(ch));
  }
  auto res_cur{cppxls::core::xml_open(vec_part)};
  if (!res_cur) {
    return "<reject>";
  }
  while (true) {
    const auto res_kind{cppxls::core::xml_next(*res_cur)};
    if (!res_kind) {
      return "<reject>";
    }
    if (*res_kind == cppxls::core::XmlKind::eElem) {
      const auto opt_v{cppxls::core::xml_attr(*res_cur, str_name)};
      return opt_v ? fn_scan_trace_esc(*opt_v) : std::string{"<none>"};
    }
    if (*res_kind == cppxls::core::XmlKind::eEnd) {
      return "<none>";
    }
  }
}

auto case_xml_scan_surface() -> int {
  bool b_ok{true};
  const auto fn_row = [&](const ScanRow& row) {
    b_ok = fn_scan_row_ok(row.str_label, row.str_xml, row.b_accept,
                          row.str_trace) &&
           b_ok;
  };
  for (const ScanRow& row : karr_surface_text_rows) {
    fn_row(row);
  }
  for (const ScanRow& row : karr_surface_attr_rows) {
    fn_row(row);
  }
  for (const ScanRow& row : karr_surface_ref_rows) {
    fn_row(row);
  }
  for (const ScanRow& row : karr_surface_comment_rows) {
    fn_row(row);
  }
  for (const ScanRow& row : karr_surface_decl_rows) {
    fn_row(row);
  }
  for (const ScanRow& row : karr_surface_pi_rows) {
    fn_row(row);
  }
  for (const ScanRow& row : karr_surface_misc_rows) {
    fn_row(row);
  }
  for (const ScanRow& row : karr_surface_attr_syntax_rows) {
    fn_row(row);
  }
  for (const ScanRow& row : karr_surface_name_rows) {
    fn_row(row);
  }
  for (const std::string_view str_bad : karr_surface_bad_utf8) {
    const std::string str_bad_s{str_bad};
    b_ok = fn_scan_row_ok("text bad utf8", "<r>a" + str_bad_s + "b</r>",
                          false, "") &&
           b_ok;
    b_ok = fn_scan_row_ok("attr bad utf8", "<r a=\"a" + str_bad_s + "b\"/>",
                          false, "") &&
           b_ok;
  }
  for (std::uint32_t u4_cp{0}; u4_cp <= 0x20; ++u4_cp) {
    const bool b_ok_cp{u4_cp == 0x09 || u4_cp == 0x0A || u4_cp == 0x0D ||
                       u4_cp == 0x20};
    std::string str_cp{};
    str_cp.assign(1, static_cast<char>(u4_cp));
    b_ok = fn_scan_row_ok(std::format("attr raw cp {:#x}", u4_cp),
                          "<r a=\"a" + str_cp + "b\"/>", b_ok_cp,
                          b_ok_cp ? "[r a=\"a b\"/]" : "") &&
           b_ok;
  }
  for (const std::size_t kst_len : karr_surface_name_len) {
    std::string str_name{};
    str_name.assign(kst_len, 'a');
    b_ok = fn_scan_row_ok("long element name", "<" + str_name + "/>", true,
                          "[" + str_name + "/]") &&
           b_ok;
    b_ok = fn_scan_row_ok("long attr name", "<r " + str_name + "=\"1\"/>",
                          true, "[r " + str_name + "=\"1\"/]") &&
           b_ok;
    b_ok = fn_scan_row_ok(
                 "long name pair", "<" + str_name + "></" + str_name + ">",
                 true, "[" + str_name + "][/" + str_name + "]") &&
           b_ok;
    b_ok = fn_scan_row_ok("long pi target",
                          "<r><?" + str_name + " x?><t/></r>", true,
                          "[r][t/][/r]") &&
           b_ok;
  }
  {
    std::string str_name{};
    str_name.assign(kst_surface_name_over, 'a');
    b_ok = fn_scan_row_ok("overlong element name", "<" + str_name + "/>",
                          false, "") &&
           b_ok;
    b_ok = fn_scan_row_ok("overlong attr name", "<r " + str_name + "=\"1\"/>",
                          false, "") &&
           b_ok;
    b_ok = fn_scan_row_ok("overlong pi target",
                          "<r><?" + str_name + " x?><t/></r>", false, "") &&
           b_ok;
  }
  for (const ScanLookup& look : karr_surface_lookup_rows) {
    const std::string str_got{fn_scan_lookup(look.str_xml, look.str_name)};
    if (str_got != look.str_want) {
      std::println(std::cerr, "lookup [{}] {} got [{}] want [{}]", look.str_xml,
                   look.str_name, str_got, look.str_want);
      b_ok = false;
    }
  }
  return b_ok ? 0 : 1;
}

struct ReadSemColRow {
  std::string_view str_label{};
  std::string_view str_col{};
  std::uint16_t u2_want{0};
};

constexpr auto karr_col_flag_rows{std::to_array<ReadSemColRow>({
    {"no-flags", "<col min=\"1\" max=\"1\" width=\"9\"/>", 0x0000},
    {"hidden-1", "<col min=\"2\" max=\"2\" width=\"9\" hidden=\"1\"/>",
     0x0001},
    {"custom-width-1",
     "<col min=\"3\" max=\"3\" width=\"9\" customWidth=\"1\"/>", 0x0002},
    {"hidden-and-custom",
     "<col min=\"4\" max=\"4\" width=\"9\" hidden=\"1\" customWidth=\"1\"/>",
     0x0003},
    {"explicit-false",
     "<col min=\"5\" max=\"6\" width=\"9\" hidden=\"0\" customWidth=\"false\"/>",
     0x0000},
    {"hidden-true", "<col min=\"7\" max=\"7\" width=\"9\" hidden=\"true\"/>",
     0x0001},
    {"hidden-no-width", "<col min=\"8\" max=\"8\" hidden=\"1\"/>", 0x0001},
    {"best-fit-1", "<col min=\"9\" max=\"9\" width=\"9\" bestFit=\"1\"/>",
     0x0004},
    {"all-three",
     "<col min=\"10\" max=\"10\" width=\"9\" hidden=\"1\" customWidth=\"1\" "
     "bestFit=\"1\"/>",
     0x0007},
})};

struct ReadSemRstRow {
  std::string_view str_label{};
  std::string_view str_rst{};
  std::string_view str_want{};
};

constexpr auto karr_phonetic_rows{std::to_array<ReadSemRstRow>({
    {"after-plain",
     "<t>\xE6\x9C\xAC\xE6\x96\x87</t><rPh sb=\"0\" eb=\"2\">"
     "<t>\xE3\x82\xB7\xE3\x83\xA7\xE3\x82\xA6\xE3\x83\xA1\xE3\x82\xA4</t>"
     "</rPh>",
     "\xE6\x9C\xAC\xE6\x96\x87"},
    {"after-runs",
     "<r><rPr b=\"1\"/><t>\xE5\xAF\x8C</t></r><r><t>\xE6\x96\x87\xE6\x9C"
     "\xAC</t></r><rPh sb=\"0\" eb=\"3\"><t>\xE3\x83\x95\xE3\x83\x86\xE3\x82"
     "\xAD\xE3\x82\xB9\xE3\x83\x88</t></rPh>",
     "\xE5\xAF\x8C\xE6\x96\x87\xE6\x9C\xAC"},
    {"self-closing",
     "<t>\xE6\x9C\xAC\xE6\x96\x87</t><rPh sb=\"0\" eb=\"0\"/>",
     "\xE6\x9C\xAC\xE6\x96\x87"},
    {"phonetic-pr",
     "<phoneticPr fontId=\"0\"/><t>\xE6\x9D\xB1\xE4\xBA\xAC\xE9\x83\xBD"
     "</t><rPh sb=\"0\" eb=\"3\"><t>\xE3\x83\x88\xE3\x82\xA6\xE3\x82\xAD"
     "\xE3\x83\xA7\xE3\x82\xA6\xE3\x83\x88</t></rPh>",
     "\xE6\x9D\xB1\xE4\xBA\xAC\xE9\x83\xBD"},
    {"run-after-phonetic",
     "<t>\xE6\x9C\xAC\xE6\x96\x87</t><rPh sb=\"0\" eb=\"2\">"
     "<t>\xE3\x82\xB7\xE3\x83\xA7\xE3\x82\xA6\xE3\x83\xA1\xE3\x82\xA4</t>"
     "</rPh><r><t>\xE5\xB0\xBE</t></r>",
     "\xE6\x9C\xAC\xE6\x96\x87\xE5\xB0\xBE"},
    {"nested-phonetic",
     "<rPh sb=\"0\" eb=\"2\"><t>\xE3\x82\xAB\xE3\x83\x8A</t>"
     "<rPh sb=\"0\" eb=\"1\"><t>\xE3\x83\x8A</t></rPh></rPh>"
     "<t>\xE6\x9C\xAC\xE4\xBD\x93</t>",
     "\xE6\x9C\xAC\xE4\xBD\x93"},
    {"phonetic-entities",
     "<t>\xE5\x80\xA4</t><rPh sb=\"0\" eb=\"1\"><t>&amp;<![CDATA["
     "\xE3\x82\xAB\xE3\x83\x8A]]></t></rPh>",
     "\xE5\x80\xA4"},
})};

auto case_xlsx_read_semantics() -> int {
  bool b_ok{true};
  constexpr std::array<cppxls::core::OpenMode, 2> karr_modes{
      cppxls::core::OpenMode::eFull, cppxls::core::OpenMode::eFastRead};
  {
    std::string str_cols{};
    for (const ReadSemColRow& row : karr_col_flag_rows) {
      str_cols += row.str_col;
    }
    XlsxSpec spec{};
    spec.str_sheet1 =
        "<cols>" + str_cols + "</cols>"
        "<sheetData><row r=\"1\"><c r=\"A1\"><v>1</v></c></row></sheetData>";
    for (const cppxls::core::OpenMode e_mode : karr_modes) {
      const std::string_view kstr_mode{
          e_mode == cppxls::core::OpenMode::eFull ? "full" : "fast"};
      auto res{cppxls::xlsx::open_xlsx_owned(make_xlsx(spec), e_mode)};
      if (!res) {
        std::println(std::cerr, "full mode {} open failed: {}", kstr_mode,
                     res.error().str_message);
        b_ok = false;
        continue;
      }
      const auto res_ws{cppxls::xlsx::parse_xlsx_worksheet(*res, 0)};
      if (!res_ws) {
        std::println(std::cerr, "full mode {} sheet failed: {}", kstr_mode,
                     res_ws.error().str_message);
        b_ok = false;
        continue;
      }
      if (res_ws->vec_colinfo.size() != karr_col_flag_rows.size()) {
        std::println(std::cerr, "full mode {} colinfo count {} want {}",
                     kstr_mode, res_ws->vec_colinfo.size(),
                     karr_col_flag_rows.size());
        b_ok = false;
        continue;
      }
      for (std::size_t st_i{0}; st_i < karr_col_flag_rows.size(); ++st_i) {
        const cppxls::core::ColInfoRec& info{res_ws->vec_colinfo[st_i]};
        const std::uint16_t ku2_want{karr_col_flag_rows[st_i].u2_want};
        const cppxls::core::ColFlags ke_want{
            static_cast<cppxls::core::ColFlags>(ku2_want)};
        cppxls::core::ColFlags e_mask{
            cppxls::core::ColFlags::kHidden | cppxls::core::ColFlags::kBestFit};
        e_mask &= info.e_flags;
        if (info.e_flags != ke_want ||
            (info.e_flags & cppxls::core::ColFlags::kHidden) !=
                static_cast<cppxls::core::ColFlags>(ku2_want & 0x0001) ||
            (info.e_flags | cppxls::core::ColFlags::kUserSet) !=
                static_cast<cppxls::core::ColFlags>(ku2_want | 0x0002) ||
            e_mask != static_cast<cppxls::core::ColFlags>(ku2_want & 0x0005)) {
          std::println(std::cerr,
                       "full mode {} col flags {}: got {:#06x} want {:#06x}",
                       kstr_mode, karr_col_flag_rows[st_i].str_label,
                       static_cast<std::uint16_t>(info.e_flags), ku2_want);
          b_ok = false;
        }
      }
    }
  }
  {
    const std::size_t kst_rows{karr_phonetic_rows.size()};
    std::string str_sst{};
    std::string str_row_sst{};
    std::string str_row_inline{};
    for (std::size_t st_i{0}; st_i < kst_rows; ++st_i) {
      const ReadSemRstRow& row{karr_phonetic_rows[st_i]};
      const char kchr_col{static_cast<char>('A' + st_i)};
      str_sst += "<si>" + std::string{row.str_rst} + "</si>";
      str_row_sst += std::format(
          "<c r=\"{}1\" t=\"s\"><v>{}</v></c>", kchr_col, st_i);
      str_row_inline += std::format(
          "<c r=\"{}2\" t=\"inlineStr\"><is>{}</is></c>", kchr_col,
          row.str_rst);
    }
    XlsxSpec spec{};
    spec.str_sst = std::move(str_sst);
    spec.str_sheet1 =
        "<sheetData><row r=\"1\">" + str_row_sst + "</row><row r=\"2\">" +
        str_row_inline + "</row></sheetData>";
    std::vector<std::string> vec_full{};
    std::vector<std::string> vec_seq{};
    for (const cppxls::core::OpenMode e_mode : karr_modes) {
      const std::string_view kstr_mode{
          e_mode == cppxls::core::OpenMode::eFull ? "full" : "fast"};
      auto res{cppxls::xlsx::open_xlsx_owned(make_xlsx(spec), e_mode)};
      if (!res) {
        std::println(std::cerr, "full mode {} open failed: {}", kstr_mode,
                     res.error().str_message);
        b_ok = false;
        continue;
      }
      if (res->vec_sst.size() != kst_rows) {
        std::println(std::cerr, "full mode {} sst count {} want {}",
                     kstr_mode, res->vec_sst.size(), kst_rows);
        b_ok = false;
        continue;
      }
      for (std::size_t st_i{0}; st_i < kst_rows; ++st_i) {
        const ReadSemRstRow& row{karr_phonetic_rows[st_i]};
        if (res->vec_sst[st_i] != row.str_want) {
          std::println(std::cerr,
                       "full mode {} sst {}: got [{}] want [{}]", kstr_mode,
                       row.str_label, fn_scan_trace_esc(res->vec_sst[st_i]),
                       fn_scan_trace_esc(row.str_want));
          b_ok = false;
        }
      }
      const auto res_ws{cppxls::xlsx::parse_xlsx_worksheet(*res, 0)};
      if (!res_ws) {
        std::println(std::cerr, "full mode {} sheet failed: {}", kstr_mode,
                     res_ws.error().str_message);
        b_ok = false;
        continue;
      }
      const auto fn_cells_ok = [&](std::uint32_t u4_row,
                                   std::string_view str_host) {
        for (std::size_t st_i{0}; st_i < kst_rows; ++st_i) {
          const ReadSemRstRow& row{karr_phonetic_rows[st_i]};
          const cppxls::core::Cell* p_cell{
              sheet_cell(*res_ws, u4_row, static_cast<std::uint32_t>(st_i))};
          if (p_cell == nullptr) {
            std::println(std::cerr, "full mode {} cell {} {} missing",
                         kstr_mode, str_host, row.str_label);
            b_ok = false;
            continue;
          }
          const std::string str_got{
              cppxls::core::cell_text(*res, *p_cell).str_value};
          if (e_mode == cppxls::core::OpenMode::eFull) {
            vec_full.push_back(str_got);
          }
          if (str_got != row.str_want) {
            std::println(std::cerr,
                         "full mode {} cell {} {}: got [{}] want [{}]",
                         kstr_mode, str_host, row.str_label,
                         fn_scan_trace_esc(str_got),
                         fn_scan_trace_esc(row.str_want));
            b_ok = false;
          }
        }
      };
      fn_cells_ok(0, "sst");
      fn_cells_ok(1, "inline");
    }
    auto res{cppxls::xlsx::seq_open_owned(make_xlsx(spec), {})};
    if (!res) {
      std::println(std::cerr, "seq open failed: {}",
                   res.error().str_message);
      b_ok = false;
    } else {
      cppxls::xlsx::SeqStream& stream{*res};
      const auto res_sheet{cppxls::xlsx::seq_sheet_next(stream)};
      if (!res_sheet || !*res_sheet) {
        std::println(std::cerr, "seq sheet missing");
        b_ok = false;
      } else {
        for (std::size_t st_n{0}; st_n < kst_rows * 2; ++st_n) {
          const bool b_sst{st_n < kst_rows};
          const std::string_view kstr_host{b_sst ? "sst" : "inline"};
          const std::uint32_t ku4_row{b_sst ? 0U : 1U};
          const ReadSemRstRow& row{karr_phonetic_rows[st_n % kst_rows]};
          const auto res_cell{cppxls::xlsx::seq_cell_next(stream)};
          if (!res_cell || !*res_cell) {
            std::println(std::cerr, "seq cell {} {} missing", kstr_host,
                         row.str_label);
            b_ok = false;
            continue;
          }
          const std::string str_got{(*res_cell)->str_text};
          vec_seq.push_back(str_got);
          if ((*res_cell)->u4_row != ku4_row) {
            std::println(std::cerr, "seq cell {} {}: row {} want {}",
                         kstr_host, row.str_label, (*res_cell)->u4_row,
                         ku4_row);
            b_ok = false;
          }
          if (str_got != row.str_want) {
            std::println(std::cerr, "seq cell {} {}: got [{}] want [{}]",
                         kstr_host, row.str_label, fn_scan_trace_esc(str_got),
                         fn_scan_trace_esc(row.str_want));
            b_ok = false;
          }
        }
        const auto res_end{cppxls::xlsx::seq_cell_next(stream)};
        if (!res_end || res_end->has_value()) {
          std::println(std::cerr, "seq trailing cell");
          b_ok = false;
        }
      }
    }
    if (vec_full.size() == kst_rows * 2 && vec_seq.size() == kst_rows * 2 &&
        vec_full != vec_seq) {
      for (std::size_t st_n{0}; st_n < vec_full.size(); ++st_n) {
        if (vec_full[st_n] != vec_seq[st_n]) {
          std::println(std::cerr, "full/seq differ at {} {}: full [{}] seq [{}]",
                       st_n < kst_rows ? "sst" : "inline",
                       karr_phonetic_rows[st_n % kst_rows].str_label,
                       fn_scan_trace_esc(vec_full[st_n]),
                       fn_scan_trace_esc(vec_seq[st_n]));
          b_ok = false;
        }
      }
    }
  }
  {
    XlsxSpec spec{};
    spec.str_sst = "<si><t>a</t><rPh sb=\"0\" eb=\"1\"><t>b</t></si>";
    spec.str_sheet1 =
        "<sheetData><row r=\"1\"><c r=\"A1\" t=\"s\"><v>0</v></c></row></sheetData>";
    for (const cppxls::core::OpenMode e_mode : karr_modes) {
      const std::string_view kstr_mode{
          e_mode == cppxls::core::OpenMode::eFull ? "full" : "fast"};
      auto res{cppxls::xlsx::open_xlsx_owned(make_xlsx(spec), e_mode)};
      if (res || res.error().u1_code != cppxls::core::ErrorCode::kParse) {
        const std::string_view kstr_code{
            res ? std::string_view{"no error"}
                : cppxls::core::error_text(res.error().u1_code)};
        std::println(std::cerr, "full mode {} unclosed rPh: code {}", kstr_mode,
                     kstr_code);
        b_ok = false;
      }
    }
    auto res{cppxls::xlsx::seq_open_owned(make_xlsx(spec), {})};
    if (res || res.error().u1_code != cppxls::core::ErrorCode::kParse) {
      const std::string_view kstr_code{
          res ? std::string_view{"no error"}
              : cppxls::core::error_text(res.error().u1_code)};
      std::println(std::cerr, "seq unclosed rPh: code {}", kstr_code);
      b_ok = false;
    }
  }
  return b_ok ? 0 : 1;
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

auto run_case(std::string_view str_case) -> int {
  if (str_case == "xlsx_dup_lastwins") {
    return case_xlsx_dup_lastwins();
  }

  if (str_case == "xlsx_seq_basic") {
    return case_xlsx_seq_basic();
  }
  if (str_case == "xlsx_seq_types") {
    return case_xlsx_seq_types();
  }
  if (str_case == "xlsx_seq_multisheet") {
    return case_xlsx_seq_multisheet();
  }
  if (str_case == "xlsx_seq_encrypted") {
    return case_xlsx_seq_encrypted();
  }
  if (str_case == "xlsx_seq_bad") {
    return case_xlsx_seq_bad();
  }

  if (str_case == "xlsx_agile_kat") {
    return case_xlsx_agile_kat();
  }
  if (str_case == "xlsx_std_kat") {
    return case_xlsx_std_kat();
  }
  if (str_case == "xlsx_agile_roundtrip") {
    return case_xlsx_agile_roundtrip();
  }
  if (str_case == "xlsx_agile_wrong_pw") {
    return case_xlsx_agile_wrong_pw();
  }
  if (str_case == "xlsx_agile_no_pw") {
    return case_xlsx_agile_no_pw();
  }
  if (str_case == "xlsx_std_roundtrip") {
    return case_xlsx_std_roundtrip();
  }
  if (str_case == "xlsx_enc_bad_version") {
    return case_xlsx_enc_bad_version();
  }

  if (str_case == "xlsx_sniff") {
    return case_xlsx_sniff();
  }
  if (str_case == "zip_eocd_truncated") {
    return case_zip_eocd_truncated();
  }
  if (str_case == "zip_bad_method") {
    return case_zip_bad_method();
  }
  if (str_case == "zip_crc_fail") {
    return case_zip_crc_fail();
  }
  if (str_case == "zip_missing_entry") {
    return case_zip_missing_entry();
  }
  if (str_case == "xlsx_minimal") {
    return case_xlsx_minimal();
  }
  if (str_case == "xlsx_sst_shared") {
    return case_xlsx_sst_shared();
  }
  if (str_case == "xlsx_sst_rich") {
    return case_xlsx_sst_rich();
  }
  if (str_case == "xlsx_inline") {
    return case_xlsx_inline();
  }
  if (str_case == "xlsx_bool_err") {
    return case_xlsx_bool_err();
  }
  if (str_case == "xlsx_formula_text") {
    return case_xlsx_formula_text();
  }
  if (str_case == "xlsx_formula_shared") {
    return case_xlsx_formula_shared();
  }
  if (str_case == "xlsx_merge_span") {
    return case_xlsx_merge_span();
  }
  if (str_case == "xlsx_sparse") {
    return case_xlsx_sparse();
  }
  if (str_case == "xlsx_row_1m") {
    return case_xlsx_row_1m();
  }
  if (str_case == "xlsx_col_xfd") {
    return case_xlsx_col_xfd();
  }
  if (str_case == "xlsx_hidden") {
    return case_xlsx_hidden();
  }
  if (str_case == "xlsx_active_tab") {
    return case_xlsx_active_tab();
  }
  if (str_case == "xlsx_date1904") {
    return case_xlsx_date1904();
  }
  if (str_case == "xlsx_fonts") {
    return case_xlsx_fonts();
  }
  if (str_case == "xlsx_empty") {
    return case_xlsx_empty();
  }
  if (str_case == "xlsx_bad_xml") {
    return case_xlsx_bad_xml();
  }
  if (str_case == "xlsx_password_unsupported") {
    return case_xlsx_password_unsupported();
  }
  if (str_case == "xlsx_relup") {
    return case_xlsx_relup();
  }
    
  if (str_case == "crypt_vectors") {    return case_crypt_vectors();
  }
  if (str_case == "crypt_roundtrip") {
    return case_crypt_roundtrip();
  }
  if (str_case == "crypt_errors") {
    return case_crypt_errors();
  }
  if (str_case == "label_oob") {    return case_label_oob();
  }
  if (str_case == "font_oob") {
    return case_font_oob();
  }
  if (str_case == "boundsheet_oob") {
    return case_boundsheet_oob();
  }
  if (str_case == "format_oob") {
    return case_format_oob();
  }
  if (str_case == "sst_cont_flag") {
    return case_sst_cont_flag();
  }
  if (str_case == "dir_surrogate") {
    return case_dir_surrogate();
  }
  if (str_case == "formula_nan") {
    return case_formula_nan();
  }
  if (str_case == "masked_error") {
    return case_masked_error();
  }
  if (str_case == "dims_extent") {
    return case_dims_extent();
  }
  if (str_case == "grid_sparse") {
    return case_grid_sparse();
  }
  if (str_case == "merged_underflow") {
    return case_merged_underflow();
  }
  if (str_case == "bof_check") {
    return case_bof_check();
  }
  if (str_case == "hostile_fat") {
    return case_hostile_fat();
  }
  if (str_case == "sst_continue_oob") {
    return case_sst_continue_oob();
  }
  if (str_case == "biff5_formula_string") {
    return case_biff5_formula_string();
  }
  if (str_case == "datemode") {
    return case_datemode();
  }
  if (str_case == "sst_richrun_continue") {
    return case_sst_richrun_continue();
  }
  if (str_case == "sst_phonetic_continue") {
    return case_sst_phonetic_continue();
  }
  if (str_case == "sst_astral") {
    return case_sst_astral();
  }
  if (str_case == "merge_fullcol") {
    return case_merge_fullcol();
  }
  if (str_case == "merge_fullrow") {
    return case_merge_fullrow();
  }
  if (str_case == "blank_cell") {
    return case_blank_cell();
  }
  if (str_case == "globals_nobof") {
    return case_globals_nobof();
  }
  if (str_case == "sheet_type_gate") {
    return case_sheet_type_gate();
  }
  if (str_case == "sst_flag_only_cont") {
    return case_sst_flag_only_cont();
  }
  if (str_case == "sst_lone_hi_surrogate") {
    return case_sst_lone_hi_surrogate();
  }
  if (str_case == "truncated_record") {
    return case_truncated_record();
  }
  if (str_case == "sheet_bof_dt") {
    return case_sheet_bof_dt();
  }
  if (str_case == "sst_count_mismatch") {
    return case_sst_count_mismatch();
  }
  if (str_case == "biff5_cp1252") {
    return case_biff5_cp1252();
  }
  if (str_case == "small_stream") {
    return case_small_stream();
  }
  if (str_case == "bool_err_cell") {
    return case_bool_err_cell();
  }
  if (str_case == "rstring_cell") {
    return case_rstring_cell();
  }
  if (str_case == "biff8_formula_string") {
    return case_biff8_formula_string();
  }
  if (str_case == "meta_fields") {
    return case_meta_fields();
  }
  if (str_case == "cell_overwrite") {
    return case_cell_overwrite();
  }
  if (str_case == "boundsheet5_empty_name") {
    return case_boundsheet5_empty_name();
  }
  if (str_case == "font5_empty_name") {
    return case_font5_empty_name();
  }
  if (str_case == "format5_empty_name") {
    return case_format5_empty_name();
  }
  if (str_case == "fast_open_parity") {
    return case_fast_open_parity();
  }
  if (str_case == "fast_sst_intact") {
    return case_fast_sst_intact();
  }
  if (str_case == "fast_truncated") {
    return case_fast_truncated();
  }
  if (str_case == "biff8_latin1_compressed") {
    return case_biff8_latin1_compressed();
  }
  if (str_case == "biff5_nocodepage_latin1") {
    return case_biff5_nocodepage_latin1();
  }
  if (str_case == "formula_string_missing") {
    return case_formula_string_missing();
  }
  if (str_case == "empty_sheet") {
    return case_empty_sheet();
  }
  if (str_case == "formula_string_interleave") {
    return case_formula_string_interleave();
  }
  if (str_case == "write_merge_roundtrip") {
    return case_write_merge_roundtrip();
  }
  if (str_case == "write_merge_split") {
    return case_write_merge_split();
  }
  if (str_case == "write_merge_inverted") {
    return case_write_merge_inverted();
  }
  if (str_case == "write_validation") {
    return case_write_validation();
  }
  if (str_case == "write_container_paths") {
    return case_write_container_paths();
  }
  if (str_case == "write_cell_last_wins") {
    return case_write_cell_last_wins();
  }
  if (str_case == "write_sheet_offsets") {
    return case_write_sheet_offsets();
  }
  if (str_case == "write_utf16_content") {
    return case_write_utf16_content();
  }
  if (str_case == "write_cfb_minifat_count") {
    return case_write_cfb_minifat_count();
  }
  if (str_case == "write_window_records") {
    return case_write_window_records();
  }
  if (str_case == "cfb_name_validation") {
    return case_cfb_name_validation();
  }
  if (str_case == "cell_descending_row") {
    return case_cell_descending_row();
  }
  if (str_case == "cell_deferred_semantics") {
    return case_cell_deferred_semantics();
  }
  if (str_case == "deferred_string_wins") {
    return case_deferred_string_wins();
  }
  if (str_case == "write_fast_parity") {
    return case_write_fast_parity();
  }
  if (str_case == "write_fast_unsorted") {
    return case_write_fast_unsorted();
  }
  if (str_case == "write_fast_no_validate") {
    return case_write_fast_no_validate();
  }
  if (str_case == "font_attrs") {
    return case_font_attrs();
  }
  if (str_case == "write_font_roundtrip") {
    return case_write_font_roundtrip();
  }
  if (str_case == "write_font_default") {
    return case_write_font_default();
  }
  if (str_case == "write_font_validation") {
    return case_write_font_validation();
  }
  if (str_case == "write_font_fast_clamp") {
    return case_write_font_fast_clamp();
  }
  if (str_case == "write_font_many") {
    return case_write_font_many();
  }
  if (str_case == "formula_rpn_roundtrip") {
    return case_formula_rpn_roundtrip();
  }
  if (str_case == "formula_encode_invalid") {
    return case_formula_encode_invalid();
  }
  if (str_case == "formula_read_basic") {
    return case_formula_read_basic();
  }
  if (str_case == "formula_read_shared") {
    return case_formula_read_shared();
  }
  if (str_case == "formula_shared_overwrite") {
    return case_formula_shared_overwrite();
  }
  if (str_case == "formula_read_array") {
    return case_formula_read_array();
  }
  if (str_case == "formula_write_read") {
    return case_formula_write_read();
  }
  if (str_case == "formula_write_invalid") {
    return case_formula_write_invalid();
  }
  if (str_case == "formula_depth_limit") {
    return case_formula_depth_limit();
  }
  if (str_case == "formula_mem_token") {
    return case_formula_mem_token();
  }
  if (str_case == "xor_even_password") {
    return case_xor_even_password();
  }
  if (str_case == "rc4_salt_clamp") {
    return case_rc4_salt_clamp();
  }
  if (str_case == "formula_long_chain") {
    return case_formula_long_chain();
  }
  if (str_case == "formula_rel_flags") {
    return case_formula_rel_flags();
  }
  if (str_case == "merge_span_coords") {
    return case_merge_span_coords();
  }
  if (str_case == "write_formula_nan") {
    return case_write_formula_nan();
  }
  if (str_case == "label_continue") {
    return case_label_continue();
  }
  if (str_case == "string_continue") {
    return case_string_continue();
  }
  if (str_case == "fs_atomic_write") {
    return case_fs_atomic_write();
  }
  if (str_case == "formula_attr_choose") {
    return case_formula_attr_choose();
  }
  if (str_case == "formula_ptg_space") {
    return case_formula_ptg_space();
  }
  if (str_case == "formula_array_const") {
    return case_formula_array_const();
  }
  if (str_case == "formula_roundtrip_gaps") {
    return case_formula_roundtrip_gaps();
  }
  if (str_case == "formula_nonfinite") {
    return case_formula_nonfinite();
  }
  if (str_case == "crypt_idempotent") {
    return case_crypt_idempotent();
  }
  if (str_case == "write_merge_overlap") {
    return case_write_merge_overlap();
  }
  if (str_case == "shrfmla_member_shift") {
    return case_shrfmla_member_shift();
  }
  if (str_case == "biff5_ref_tokens") {
    return case_biff5_ref_tokens();
  }
  if (str_case == "biff5_ptgstr_codepage") {
    return case_biff5_ptgstr_codepage();
  }
  if (str_case == "formula_continue_rgce") {
    return case_formula_continue_rgce();
  }
  if (str_case == "sheet_name_bad_chars") {
    return case_sheet_name_bad_chars();
  }
  if (str_case == "row_reserved3_flag") {
    return case_row_reserved3_flag();
  }
  if (str_case == "seq_value_long") {
    return case_seq_value_long();
  }
  if (str_case == "xlsx_agile_bad_fields") {
    return case_xlsx_agile_bad_fields();
  }
  if (str_case == "xlsx_agile_long_secret") {
    return case_xlsx_agile_long_secret();
  }
  if (str_case == "xlsx_col_width_edge") {
    return case_xlsx_col_width_edge();
  }
  if (str_case == "xlsx_worksheet_bad_idx") {
    return case_xlsx_worksheet_bad_idx();
  }
  if (str_case == "write_fast_long_label") {
    return case_write_fast_long_label();
  }
  if (str_case == "xlsx_write_roundtrip") {
    return case_xlsx_write_roundtrip();
  }
  if (str_case == "xlsx_write_types") {
    return case_xlsx_write_types();
  }
  if (str_case == "xlsx_write_structure") {
    return case_xlsx_write_structure();
  }
  if (str_case == "xlsx_write_invalid") {
    return case_xlsx_write_invalid();
  }
  if (str_case == "xlsx_write_crossfmt") {
    return case_xlsx_write_crossfmt();
  }
  if (str_case == "xlsx_write_file") {
    return case_xlsx_write_file();
  }
  if (str_case == "bench_corpus") {
    return case_bench_corpus();
  }
  if (str_case == "xml_scan_gates") {
    return case_xml_scan_gates();
  }
  if (str_case == "xlsx_unsorted_grid") {
    return case_xlsx_unsorted_grid();
  }
  if (str_case == "xls_sst_mixed_ascii") {
    return case_xls_sst_mixed_ascii();
  }
  if (str_case == "write_row_limit") {
    return case_write_row_limit();
  }
  if (str_case == "write_utf8_gates") {
    return case_write_utf8_gates();
  }
  if (str_case == "utf8_valid") {
    return case_utf8_valid();
  }
  if (str_case == "write_sheet_name_case_dup") {
    return case_write_sheet_name_case_dup();
  }
  if (str_case == "crypt_pw_length_codes") {
    return case_crypt_pw_length_codes();
  }
  if (str_case == "write_font_empty_index") {
    return case_write_font_empty_index();
  }
  if (str_case == "write_col_limit") {
    return case_write_col_limit();
  }
  if (str_case == "write_formula_utf8") {
    return case_write_formula_utf8();
  }
  if (str_case == "crypt_read_pw_utf8") {
    return case_crypt_read_pw_utf8();
  }
  if (str_case == "xlsx_open_entries") {
    return case_xlsx_open_entries();
  }
  if (str_case == "xlsx_open_pw_utf8") {
    return case_xlsx_open_pw_utf8();
  }
  if (str_case == "xml_depth_limit") {
    return case_xml_depth_limit();
  }
  if (str_case == "xml_scan_conformance") {
    return case_xml_scan_conformance();
  }
  if (str_case == "xml_scan_surface") {
    return case_xml_scan_surface();
  }
  if (str_case == "xlsx_read_semantics") {
    return case_xlsx_read_semantics();
  }
  if (str_case == "biff5_codepage") {
    return case_biff5_codepage();
  }
  if (str_case == "xls_sst_compressed_batch") {
    return case_xls_sst_compressed_batch();
  }
  if (str_case == "xls_dims_mismatch") {
    return case_xls_dims_mismatch();
  }
  if (str_case == "formula_percent_depth") {
    return case_formula_percent_depth();
  }
  if (str_case == "xlsx_write_zip_overflow") {
    return case_xlsx_write_zip_overflow();
  }
  if (str_case == "xlsx_write_eol_roundtrip") {
    return case_xlsx_write_eol_roundtrip();
  }
  if (str_case == "xlsx_seq_part_missing") {
    return case_xlsx_seq_part_missing();
  }
  if (str_case == "formula_deep_syntax_error") {
    return case_formula_deep_syntax_error();
  }
  if (str_case == "xlsx_write_xml_char") {
    return case_xlsx_write_xml_char();
  }
  if (str_case == "xlsx_workbook_move") {
    return case_xlsx_workbook_move();
  }
  if (str_case == "xls_parse_no_dispatch") {
    return case_xls_parse_no_dispatch();
  }
  if (str_case == "xls_worksheet_bad_idx") {
    return case_xls_worksheet_bad_idx();
  }
  if (str_case == "xlsx_empty_part_name") {
    return case_xlsx_empty_part_name();
  }
  if (str_case == "xlsx_percent_part") {
    return case_xlsx_percent_part();
  }
  if (str_case == "xlsx_err_table") {
    return case_xlsx_err_table();
  }
  std::println("unknown case: {}", str_case);
  return 2;
}

}

auto main(int argc, char** argv) -> int {
  if (argc != 2) {
    std::println("usage: xls_unit <case>|--list|--all");
    return 2;
  }
  const std::vector<std::string_view> vec_args{
      cppxls::test::fn_args(argc, argv)};
  const std::string_view str_case{vec_args[1]};
  if (str_case == "--list") {
    for (const std::string_view str_name : karr_cases) {
      std::println("{}", str_name);
    }
    return 0;
  }
  if (str_case == "--all") {
    std::size_t st_bad{0};
    for (const std::string_view str_name : karr_cases) {
      const int int4_rc{run_case(str_name)};
      if (int4_rc != 0) {
        std::println("FAIL {} rc {}", str_name, int4_rc);
        st_bad += 1;
      }
    }
    std::println("cases {} failed {}", karr_cases.size(), st_bad);
    return st_bad == 0 ? 0 : 1;
  }
  return run_case(str_case);
}
