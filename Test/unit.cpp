import std;

#include "core/crypt.hpp"
#include "core/text.hpp"
#include "core/fs.hpp"
#include "xls/reader.hpp"
#include "xls/ole.hpp"
#include "synth.hpp"
#include "formula/rpn.hpp"
#include "xls/writer.hpp"
#include "xls/cfb.hpp"
#include "core/botan.hpp"
#include "core/ooxml_crypt.hpp"
#include "xlsx/reader.hpp"
#include "xlsx/seq.hpp"
#include "xlsx/zip.hpp"
#include "ro/reader.hpp"
#include "ro/value.hpp"

namespace {

using cppxls::test::ByteBuilder;
using cppxls::test::bof_globals;
using cppxls::test::bof_sheet;
using cppxls::test::boundsheet;
using cppxls::test::default_spec;
using cppxls::test::eof_rec;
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

constexpr std::size_t kStPad{4200};

auto globals_then(std::vector<std::byte> vec_tail) -> std::vector<std::byte> {
  const std::uint32_t ku4_pos{static_cast<std::uint32_t>(
      bof_globals().size() + 13 + 4 + (kStPad + 4))};
  return join({bof_globals(), boundsheet(ku4_pos), eof_rec(), pad_rec(kStPad),
               std::move(vec_tail)});
}

auto open_wb(const std::vector<std::byte>& vec_ole)
    -> cppxls::xls::Workbook {
  auto res{cppxls::xls::open_workbook_buffer(vec_ole)};
  if (!res) {
    std::println("open_workbook_buffer failed: {}", res.error().str_message);
    std::exit(1);
  }
  return std::move(*res);
}

auto sheet_cell(const cppxls::xls::Worksheet& ws, std::uint32_t u4_row,
                std::uint32_t u4_col) -> const cppxls::xls::Cell* {
  if (u4_row >= ws.vec_rows.size()) {
    return nullptr;
  }
  for (const cppxls::xls::Cell& cell : ws.vec_rows[u4_row].vec_cells) {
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
  const std::vector<std::byte> vec_stream{globals_then(join(
      {bof_sheet(), rec(0x0204, ByteBuilder().u2(0).u2(0).u2(0).u2(0).take())}))};
  const cppxls::xls::Workbook wb{open_wb(make_ole(vec_stream, default_spec()))};
  auto res{cppxls::xls::parse_worksheet(wb, 0)};
  if (!res) {
    std::println("parse failed: {}", res.error().str_message);
    return 1;
  }
  const cppxls::xls::Cell* p{sheet_cell(*res, 0, 0)};
  if (p == nullptr) {
    std::println("cell (0,0) missing");
    return 1;
  }
  return 0;
}

auto case_font_oob() -> int {
  ByteBuilder font;
  for (std::size_t st_i{0}; st_i < 7; ++st_i) {
    font.u2(0);
  }
  font.u1(100).u1(1);
  for (std::size_t st_i{0}; st_i < 100; ++st_i) {
    font.u1(0);
  }
  const std::vector<std::byte> vec_stream{
      join({bof_globals(), pad_rec(kStPad), rec(0x0231, font.take())})};
  const cppxls::xls::Workbook wb{open_wb(make_ole(vec_stream, default_spec()))};
  if (wb.vec_fonts.size() != 1 || !wb.vec_fonts[0].str_name.empty()) {
    std::println("font count {} name {}", wb.vec_fonts.size(),
                 wb.vec_fonts.empty() ? "?" : wb.vec_fonts[0].str_name);
    return 1;
  }
  return 0;
}

auto case_boundsheet_oob() -> int {
  ByteBuilder bs;
  bs.u4(0).u1(0).u1(0).u1(100).u1(1);
  for (std::size_t st_i{0}; st_i < 100; ++st_i) {
    bs.u1(0);
  }
  const std::vector<std::byte> vec_stream{
      join({bof_globals(), pad_rec(kStPad), rec(0x0085, bs.take())})};
  const cppxls::xls::Workbook wb{open_wb(make_ole(vec_stream, default_spec()))};
  if (wb.vec_sheets.size() != 1 || !wb.vec_sheets[0].str_name.empty()) {
    std::println("sheet count {}", wb.vec_sheets.size());
    return 1;
  }
  return 0;
}

auto case_format_oob() -> int {
  ByteBuilder fmt;
  fmt.u2(0).u2(100).u1(1);
  for (std::size_t st_i{0}; st_i < 100; ++st_i) {
    fmt.u1(0);
  }
  const std::vector<std::byte> vec_stream{
      join({bof_globals(), pad_rec(kStPad), rec(0x041E, fmt.take())})};
  const cppxls::xls::Workbook wb{open_wb(make_ole(vec_stream, default_spec()))};
  if (wb.vec_formats.size() != 1 || !wb.vec_formats[0].str_value.empty()) {
    std::println("format count {}", wb.vec_formats.size());
    return 1;
  }
  return 0;
}

auto case_sst_cont_flag() -> int {
  ByteBuilder sst;
  sst.u4(1).u4(1).u2(8).u1(0).raw("ABCD");
  ByteBuilder cont;
  cont.u1(0x08).raw("EFGH");
  const std::vector<std::byte> vec_stream{join(
      {bof_globals(), pad_rec(kStPad), boundsheet(4229), rec(0x00FC, sst.take()),
       rec(0x003C, cont.take()), eof_rec()})};
  const cppxls::xls::Workbook wb{open_wb(make_ole(vec_stream, default_spec()))};
  if (wb.vec_sst.size() != 1 || wb.vec_sst[0] != "ABCDEFGH") {
    std::println("sst size {} [0]={}", wb.vec_sst.size(),
                 wb.vec_sst.empty() ? "?" : wb.vec_sst[0]);
    return 1;
  }
  return 0;
}

auto case_dir_surrogate() -> int {
  cppxls::test::OleSpec spec{default_spec()};
  spec.vec_extra_name = ByteBuilder().u2(0xD801).u2(0xDC02).u2(0).take();
  const std::vector<std::byte> vec_ole{
      make_ole(bof_globals(), spec)};
  auto res{cppxls::xls::open_ole_buffer(vec_ole)};
  if (!res) {
    std::println("ole open failed: {}", res.error().str_message);
    return 1;
  }
  for (const cppxls::xls::OleEntry& entry : res->vec_entries) {
    if (entry.str_name == "\xF0\x90\x90\x82") {
      return 0;
    }
  }
  std::print("names:");
  for (const cppxls::xls::OleEntry& entry : res->vec_entries) {
    std::print(" [{}]", entry.str_name);
  }
  std::println("");
  return 1;
}

auto case_formula_nan() -> int {
  const double kFpNan{
      std::bit_cast<double>(std::uint64_t{0xFFFF8000DEADBEEFULL})};
  ByteBuilder formula;
  formula.u2(0).u2(0).u2(0).f8(kFpNan).u2(0).u4(0).u2(0);
  const std::vector<std::byte> vec_stream{globals_then(join(
      {bof_sheet(), rec(0x0006, formula.take()), eof_rec()}))};
  const cppxls::xls::Workbook wb{open_wb(make_ole(vec_stream, default_spec()))};
  auto res{cppxls::xls::parse_worksheet(wb, 0)};
  if (!res) {
    std::println("parse failed: {}", res.error().str_message);
    return 1;
  }
  const cppxls::xls::Cell* p{sheet_cell(*res, 0, 0)};
  if (p == nullptr || !p->b_err || p->u1_errcode != 0xBE) {
    std::println("cell err={} code={}", p == nullptr ? -1 : p->b_err,
                 p == nullptr ? 0 : p->u1_errcode);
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
  auto res_ole{cppxls::xls::open_ole_buffer(vec_ole)};
  if (!res_ole) {
    std::println("ole open failed: {}", res_ole.error().str_message);
    return 1;
  }
  auto res{cppxls::xls::ole_read_workbook_stream(*res_ole)};
  if (res || res.error().u1_code != cppxls::core::ErrorCode::kParse) {
    std::println("error code {}", res ? 0 : static_cast<int>(res.error().u1_code));
    return 1;
  }
  return 0;
}

auto case_dims_extent() -> int {
  ByteBuilder dims;
  dims.u4(0).u4(5).u2(0).u2(3).u2(0);
  ByteBuilder number;
  number.u2(0).u2(0).u2(0).f8(1.5);
  const std::vector<std::byte> vec_stream{globals_then(join(
      {bof_sheet(), rec(0x0200, dims.take()), rec(0x0203, number.take()),
       eof_rec()}))};
  const cppxls::xls::Workbook wb{open_wb(make_ole(vec_stream, default_spec()))};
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
  mul.u2(99).u2(0);
  for (std::size_t st_i{0}; st_i < 256; ++st_i) {
    mul.u2(0);
  }
  mul.u2(255);
  const std::vector<std::byte> vec_stream{
      globals_then(join({bof_sheet(), rec(0x00BE, mul.take()), eof_rec()}))};
  const cppxls::xls::Workbook wb{open_wb(make_ole(vec_stream, default_spec()))};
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
  anchor.u2(2).u2(0).u2(0).f8(1.5);
  ByteBuilder merged;
  merged.u2(1).u2(2).u2(0).u2(0).u2(1);
  const std::vector<std::byte> vec_stream{globals_then(join(
      {bof_sheet(), rec(0x0203, anchor.take()), rec(0x00E5, merged.take()),
       eof_rec()}))};
  const cppxls::xls::Workbook wb{open_wb(make_ole(vec_stream, default_spec()))};
  auto res{cppxls::xls::parse_worksheet(wb, 0)};
  if (!res) {
    std::println("parse failed: {}", res.error().str_message);
    return 1;
  }
  for (const cppxls::xls::RowData& row : res->vec_rows) {
    for (const cppxls::xls::Cell& cell : row.vec_cells) {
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
  number.u2(0).u2(0).u2(0).f8(1.5);
  const std::vector<std::byte> vec_stream{globals_then(
      join({rec(0x0203, number.take()), eof_rec()}))};
  const cppxls::xls::Workbook wb{open_wb(make_ole(vec_stream, default_spec()))};
  auto res{cppxls::xls::parse_worksheet(wb, 0)};
  if (res) {
    std::println("parse unexpectedly ok, rows {}", res->vec_rows.size());
    return 1;
  }
  return 0;
}

auto case_sst_continue_oob() -> int {
  ByteBuilder sst;
  sst.u4(1).u4(1).u2(2).u1(0).raw("A");
  ByteBuilder c1;
  c1.u1(0);
  ByteBuilder c2;
  c2.u1(0).raw("B");
  const std::vector<std::byte> vec_stream{join(
      {bof_globals(), boundsheet(0), rec(0x00FC, sst.take()),
       rec(0x003C, c1.take()), rec(0x003C, c2.take()), eof_rec(),
       pad_rec(kStPad)})};
  const cppxls::xls::Workbook wb{open_wb(make_ole(vec_stream, default_spec()))};
  if (wb.vec_sst.size() != 1 || wb.vec_sst[0] != "AB") {
    std::println("sst size {} [0]={}", wb.vec_sst.size(),
                 wb.vec_sst.empty() ? "?" : wb.vec_sst[0]);
    return 1;
  }
  return 0;
}

auto case_sst_richrun_continue() -> int {
  ByteBuilder sst;
  sst.u4(2).u4(2).u2(3).u1(0x08).u2(2).raw("AAA").u2(0).u2(0);
  ByteBuilder cont;
  cont.u2(1).u2(1).u2(2).u1(0).raw("BB");
  const std::vector<std::byte> vec_stream{join(
      {bof_globals(), boundsheet(0), rec(0x00FC, sst.take()),
       rec(0x003C, cont.take()), eof_rec(), pad_rec(kStPad)})};
  const cppxls::xls::Workbook wb{open_wb(make_ole(vec_stream, default_spec()))};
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
  sst.u4(2).u4(2).u2(3).u1(0x04).u4(8).raw("AAA").u1(0x11).u1(0x22);
  ByteBuilder cont;
  cont.u1(0x33).u1(0x44).u1(0x55).u1(0x66).u1(0x77).u1(0x88);
  cont.u2(2).u1(0).raw("CC");
  const std::vector<std::byte> vec_stream{join(
      {bof_globals(), boundsheet(0), rec(0x00FC, sst.take()),
       rec(0x003C, cont.take()), eof_rec(), pad_rec(kStPad)})};
  const cppxls::xls::Workbook wb{open_wb(make_ole(vec_stream, default_spec()))};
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
  sst.u4(2).u4(2);
  sst.u2(2).u1(0x01).u2(0xD83D).u2(0xDE00);
  sst.u2(2).u1(0).raw("BB");
  const std::vector<std::byte> vec_stream{join(
      {bof_globals(), boundsheet(0), rec(0x00FC, sst.take()), eof_rec(),
       pad_rec(kStPad)})};
  const cppxls::xls::Workbook wb{open_wb(make_ole(vec_stream, default_spec()))};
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
  bof5g.u2(0x0500).u2(0x0005);
  ByteBuilder bof5s;
  bof5s.u2(0x0500).u2(0x0010);
  ByteBuilder formula;
  formula.u2(0).u2(0).u2(0);
  formula.u1(0).u1(0).u1(0).u1(0).u1(0).u1(0).u1(0xFF).u1(0xFF);
  formula.u2(0).u4(0).u2(0);
  ByteBuilder str;
  str.u2(2).raw("AB");
  const std::uint32_t ku4_pos{25};
  const std::vector<std::byte> vec_stream{join(
      {rec(0x0809, bof5g.take()), boundsheet(ku4_pos), eof_rec(),
       rec(0x0809, bof5s.take()), rec(0x0006, formula.take()),
       rec(0x0207, str.take()), eof_rec(), pad_rec(kStPad)})};
  const cppxls::xls::Workbook wb{open_wb(make_ole(vec_stream, default_spec()))};
  auto res{cppxls::xls::parse_worksheet(wb, 0)};
  if (!res) {
    std::println("parse failed: {}", res.error().str_message);
    return 1;
  }
  const cppxls::xls::Cell* p{sheet_cell(*res, 0, 0)};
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
  dm.u2(1);
  const std::vector<std::byte> vec_stream{join(
      {bof_globals(), rec(0x0022, dm.take()), boundsheet(0), eof_rec(),
       pad_rec(kStPad)})};
  const cppxls::xls::Workbook wb{open_wb(make_ole(vec_stream, default_spec()))};
  if (!wb.b_1904) {
    std::println("b_1904 false");
    return 1;
  }
  return 0;
}

auto case_merge_fullcol() -> int {
  ByteBuilder merged;
  merged.u2(1).u2(0).u2(65535).u2(0).u2(0);
  ByteBuilder number;
  number.u2(0).u2(0).u2(0).f8(1.5);
  const std::vector<std::byte> vec_stream{globals_then(join(
      {bof_sheet(), rec(0x0203, number.take()), rec(0x00E5, merged.take()),
       eof_rec()}))};
  const cppxls::xls::Workbook wb{open_wb(make_ole(vec_stream, default_spec()))};
  auto res{cppxls::xls::parse_worksheet(wb, 0)};
  if (!res) {
    std::println("parse failed: {}", res.error().str_message);
    return 1;
  }
  const cppxls::xls::Cell* p{sheet_cell(*res, 0, 0)};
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
  merged.u2(1).u2(0).u2(0).u2(0).u2(255);
  ByteBuilder number;
  number.u2(0).u2(0).u2(0).f8(1.5);
  const std::vector<std::byte> vec_stream{globals_then(join(
      {bof_sheet(), rec(0x0203, number.take()), rec(0x00E5, merged.take()),
       eof_rec()}))};
  const cppxls::xls::Workbook wb{open_wb(make_ole(vec_stream, default_spec()))};
  auto res{cppxls::xls::parse_worksheet(wb, 0)};
  if (!res) {
    std::println("parse failed: {}", res.error().str_message);
    return 1;
  }
  const cppxls::xls::Cell* p{sheet_cell(*res, 0, 0)};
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
  blank.u2(1).u2(2).u2(77);
  const std::vector<std::byte> vec_stream{globals_then(join(
      {bof_sheet(), rec(0x0201, blank.take()), eof_rec()}))};
  const cppxls::xls::Workbook wb{open_wb(make_ole(vec_stream, default_spec()))};
  auto res{cppxls::xls::parse_worksheet(wb, 0)};
  if (!res) {
    std::println("parse failed: {}", res.error().str_message);
    return 1;
  }
  const cppxls::xls::Cell* p{sheet_cell(*res, 1, 2)};
  if (res->vec_rows.size() != 2 || p == nullptr
      || p->e_id != cppxls::xls::Record::kBlank || p->u2_xf != 77) {
    std::println("rows {} cell {}", res->vec_rows.size(),
                 p == nullptr ? "missing" : "present");
    return 1;
  }
  return 0;
}

auto case_globals_nobof() -> int {
  ByteBuilder number;
  number.u2(0).u2(0).u2(0).f8(1.5);
  const std::vector<std::byte> vec_stream{join(
      {rec(0x0203, number.take()), bof_globals(), eof_rec(),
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
  bs.u4(0).u1(0).u1(2).u1(1).u1(0).raw("C");
  const std::vector<std::byte> vec_stream{join(
      {bof_globals(), rec(0x0085, bs.take()), eof_rec(), pad_rec(kStPad)})};
  const cppxls::xls::Workbook wb{open_wb(make_ole(vec_stream, default_spec()))};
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
  auto res{cppxls::xls::open_ole_buffer(vec_ole)};
  if (res || res.error().u1_code != cppxls::core::ErrorCode::kParse) {
    std::println("error code {}", res ? 0 : static_cast<int>(res.error().u1_code));
    return 1;
  }
  return 0;
}

auto case_sst_flag_only_cont() -> int {
  ByteBuilder sst;
  sst.u4(1).u4(1).u2(2).u1(0).raw("A");
  ByteBuilder c1;
  c1.u1(0);
  ByteBuilder c2;
  c2.u1(0).raw("B");
  const std::vector<std::byte> vec_stream{join(
      {bof_globals(), pad_rec(kStPad), boundsheet(4229), rec(0x00FC, sst.take()),
       rec(0x003C, c1.take()), rec(0x003C, c2.take()), eof_rec()})};
  const cppxls::xls::Workbook wb{open_wb(make_ole(vec_stream, default_spec()))};
  if (wb.vec_sst.size() != 1 || wb.vec_sst[0] != "AB") {
    std::println("sst size {} [0]={}", wb.vec_sst.size(),
                 wb.vec_sst.empty() ? "?" : wb.vec_sst[0]);
    return 1;
  }
  return 0;
}

auto case_sst_lone_hi_surrogate() -> int {
  ByteBuilder sst;
  sst.u4(2).u4(2);
  sst.u2(1).u1(0x01).u2(0xD83D);
  sst.u2(2).u1(0).raw("XY");
  const std::vector<std::byte> vec_stream{join(
      {bof_globals(), pad_rec(kStPad), boundsheet(4229), rec(0x00FC, sst.take()),
       eof_rec()})};
  const cppxls::xls::Workbook wb{open_wb(make_ole(vec_stream, default_spec()))};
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
  number.u2(0).u2(0).u2(0).f8(1.5);
  ByteBuilder trunc;
  trunc.u2(0x0203).u2(100);
  for (std::size_t st_i{0}; st_i < 10; ++st_i) {
    trunc.u1(0);
  }
  const std::vector<std::byte> vec_stream{globals_then(
      join({bof_sheet(), rec(0x0203, number.take()), trunc.take()}))};
  const cppxls::xls::Workbook wb{open_wb(make_ole(vec_stream, default_spec()))};
  auto res{cppxls::xls::parse_worksheet(wb, 0)};
  if (res || res.error().u1_code != cppxls::core::ErrorCode::kParse) {
    std::println("parse rc {}", res ? 0 : static_cast<int>(res.error().u1_code));
    return 1;
  }
  return 0;
}

auto case_sheet_bof_dt() -> int {
  ByteBuilder wrong_bof;
  wrong_bof.u2(0x0600).u2(0x0005);
  const std::vector<std::byte> vec_stream{
      globals_then(join({rec(0x0809, wrong_bof.take()), eof_rec()}))};
  const cppxls::xls::Workbook wb{open_wb(make_ole(vec_stream, default_spec()))};
  auto res{cppxls::xls::parse_worksheet(wb, 0)};
  if (res || res.error().u1_code != cppxls::core::ErrorCode::kParse) {
    std::println("parse rc {}", res ? 0 : static_cast<int>(res.error().u1_code));
    return 1;
  }
  return 0;
}

auto case_sst_count_mismatch() -> int {
  ByteBuilder sst;
  sst.u4(2).u4(2).u2(1).u1(0).raw("Q");
  const std::vector<std::byte> vec_stream{join(
      {bof_globals(), pad_rec(kStPad), boundsheet(4229), rec(0x00FC, sst.take()),
       eof_rec()})};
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
  bof5g.u2(0x0500).u2(0x0005);
  ByteBuilder bof5s;
  bof5s.u2(0x0500).u2(0x0010);
  ByteBuilder cp;
  cp.u2(1252);
  ByteBuilder label;
  label.u2(0).u2(0).u2(0).u2(3).u1(0x93).raw("A").u1(0x80);
  ByteBuilder sheet5;
  sheet5.u4(30).u1(0).u1(0).u1(1).raw("S");
  const std::vector<std::byte> vec_stream{
      join({rec(0x0809, bof5g.take()), rec(0x0085, sheet5.take()),
            rec(0x0042, cp.take()), eof_rec(),
            rec(0x0809, bof5s.take()), rec(0x0204, label.take()), eof_rec()})};
  const cppxls::xls::Workbook wb{open_wb(make_ole(vec_stream, default_spec()))};
  if (wb.vec_sheets.size() != 1 || wb.vec_sheets[0].str_name != "S") {
    std::println("sheet name mismatch");
    return 1;
  }
  auto res{cppxls::xls::parse_worksheet(wb, 0)};
  if (!res) {
    std::println("parse failed: {}", res.error().str_message);
    return 1;
  }
  const cppxls::xls::Cell* p{sheet_cell(*res, 0, 0)};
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
  number.u2(0).u2(0).u2(0).f8(42.5);
  const std::uint32_t ku4_pos{25};
  const std::vector<std::byte> vec_stream{
      join({bof_globals(), boundsheet(ku4_pos), eof_rec(), bof_sheet(),
            rec(0x0203, number.take()), eof_rec()})};
  const std::vector<std::byte> vec_ole{make_ole(vec_stream, default_spec())};
  const cppxls::xls::Workbook wb{open_wb(vec_ole)};
  auto res{cppxls::xls::parse_worksheet(wb, 0)};
  if (!res) {
    std::println("parse failed: {}", res.error().str_message);
    return 1;
  }
  const cppxls::xls::Cell* p{sheet_cell(*res, 0, 0)};
  if (p == nullptr || p->fp8_value != 42.5) {
    std::println("cell value {}", p == nullptr ? -1.0 : p->fp8_value);
    return 1;
  }
  return 0;
}

auto case_bool_err_cell() -> int {
  ByteBuilder b_true;
  b_true.u2(0).u2(0).u2(0).u1(1).u1(0);
  ByteBuilder b_false;
  b_false.u2(0).u2(1).u2(0).u1(0).u1(0);
  ByteBuilder b_err;
  b_err.u2(0).u2(2).u2(0).u1(0x07).u1(1);
  const std::vector<std::byte> vec_stream{globals_then(join(
      {bof_sheet(), rec(0x0205, b_true.take()), rec(0x0205, b_false.take()),
       rec(0x0205, b_err.take()), eof_rec()}))};
  const cppxls::xls::Workbook wb{open_wb(make_ole(vec_stream, default_spec()))};
  auto res{cppxls::xls::parse_worksheet(wb, 0)};
  if (!res) {
    std::println("parse failed: {}", res.error().str_message);
    return 1;
  }
  const cppxls::xls::Cell* p_true{sheet_cell(*res, 0, 0)};
  const cppxls::xls::Cell* p_false{sheet_cell(*res, 0, 1)};
  const cppxls::xls::Cell* p_err{sheet_cell(*res, 0, 2)};
  if (p_true == nullptr || !p_true->b_bool || p_true->fp8_value != 1.0
      || p_false == nullptr || !p_false->b_bool || p_false->fp8_value != 0.0
      || p_err == nullptr || !p_err->b_err || p_err->u1_errcode != 0x07) {
    std::println("boolerr cells malformed");
    return 1;
  }
  if (cppxls::xls::cell_text(wb, *p_true).str_value != "true"
      || cppxls::xls::cell_text(wb, *p_err).str_value != "#ERR") {
    std::println("cell_text bool/err mismatch");
    return 1;
  }
  return 0;
}

auto case_rstring_cell() -> int {
  ByteBuilder rstring;
  rstring.u2(0).u2(0).u2(0).u2(2).u1(0).raw("QQ").u2(0);
  const std::vector<std::byte> vec_stream{globals_then(join(
      {bof_sheet(), rec(0x00D6, rstring.take()), eof_rec()}))};
  const cppxls::xls::Workbook wb{open_wb(make_ole(vec_stream, default_spec()))};
  auto res{cppxls::xls::parse_worksheet(wb, 0)};
  if (!res) {
    std::println("parse failed: {}", res.error().str_message);
    return 1;
  }
  const cppxls::xls::Cell* p{sheet_cell(*res, 0, 0)};
  if (p == nullptr || !p->opt_str || *p->opt_str != "QQ"
      || p->e_id != cppxls::xls::Record::kLabel) {
    std::println("rstring cell malformed");
    return 1;
  }
  if (!cppxls::xls::cell_text(wb, *p).b_quoted) {
    std::println("cell_text not quoted");
    return 1;
  }
  return 0;
}

auto case_biff8_formula_string() -> int {
  ByteBuilder formula;
  formula.u2(0).u2(0).u2(0);
  formula.u1(0).u1(0).u1(0).u1(0).u1(0).u1(0);
  formula.u1(0xFF).u1(0xFF);
  formula.u2(0).u4(0).u2(0);
  ByteBuilder str;
  str.u2(2).u1(1).u2(0x41).u2(0x42);
  const std::vector<std::byte> vec_stream{globals_then(join(
      {bof_sheet(), rec(0x0006, formula.take()), rec(0x0207, str.take()),
       eof_rec()}))};
  const cppxls::xls::Workbook wb{open_wb(make_ole(vec_stream, default_spec()))};
  auto res{cppxls::xls::parse_worksheet(wb, 0)};
  if (!res) {
    std::println("parse failed: {}", res.error().str_message);
    return 1;
  }
  const cppxls::xls::Cell* p{sheet_cell(*res, 0, 0)};
  if (p == nullptr || !p->opt_str || *p->opt_str != "AB"
      || p->e_id != cppxls::xls::Record::kFormula) {
    std::println("formula string cell malformed");
    return 1;
  }
  return 0;
}

auto case_meta_fields() -> int {
  ByteBuilder window1;
  for (std::size_t st_i{0}; st_i < 5; ++st_i) {
    window1.u2(0);
  }
  window1.u2(3).u2(0).u2(0).u2(0);
  const std::vector<std::byte> vec_window1{rec(0x003D, window1.take())};
  ByteBuilder defcol;
  defcol.u2(9);
  ByteBuilder colinfo;
  colinfo.u2(1).u2(3).u2(2000).u2(5).u2(1).u2(0);
  const std::uint32_t ku4_pos{static_cast<std::uint32_t>(
      bof_globals().size() + 13 + vec_window1.size() + 4 + (kStPad + 4))};
  const std::vector<std::byte> vec_stream{
      join({bof_globals(), boundsheet(ku4_pos), vec_window1, eof_rec(),
            pad_rec(kStPad), bof_sheet(), rec(0x0055, defcol.take()),
            rec(0x007D, colinfo.take()), eof_rec()})};
  const cppxls::xls::Workbook wb{open_wb(make_ole(vec_stream, default_spec()))};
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
      || res->vec_colinfo[0].u2_flags != 1) {
    std::println("meta fields mismatch active {} defcol {} cols {}",
                 wb.u2_active_sheet, res->u2_defcolwidth,
                 res->vec_colinfo.size());
    return 1;
  }
  return 0;
}

auto case_cell_overwrite() -> int {
  ByteBuilder label1;
  label1.u2(0).u2(0).u2(0).u2(2).u1(0).raw("AB");
  ByteBuilder num1;
  num1.u2(0).u2(0).u2(0).f8(1.5);
  ByteBuilder label2;
  label2.u2(0).u2(1).u2(0).u2(2).u1(0).raw("XY");
  ByteBuilder blank2;
  blank2.u2(0).u2(1).u2(9);
  ByteBuilder num3;
  num3.u2(0).u2(2).u2(0).f8(9.5);
  ByteBuilder label3;
  label3.u2(0).u2(2).u2(0).u2(2).u1(0).raw("PQ");
  const std::vector<std::byte> vec_stream{globals_then(join(
      {bof_sheet(), rec(0x0204, label1.take()), rec(0x0203, num1.take()),
       rec(0x0204, label2.take()), rec(0x0201, blank2.take()),
       rec(0x0203, num3.take()), rec(0x0204, label3.take()), eof_rec()}))};
  const cppxls::xls::Workbook wb{open_wb(make_ole(vec_stream, default_spec()))};
  auto res{cppxls::xls::parse_worksheet(wb, 0)};
  if (!res) {
    std::println("parse failed: {}", res.error().str_message);
    return 1;
  }
  const cppxls::xls::Cell* p_num{sheet_cell(*res, 0, 0)};
  const cppxls::xls::Cell* p_blank{sheet_cell(*res, 0, 1)};
  const cppxls::xls::Cell* p_label{sheet_cell(*res, 0, 2)};
  if (p_num == nullptr || p_num->e_id != cppxls::xls::Record::kNumber
      || p_num->opt_str || p_num->fp8_value != 1.5
      || cppxls::xls::cell_text(wb, *p_num).str_value != "1.5") {
    std::println("number-after-label stale: {}",
                 p_num == nullptr ? std::string{"<none>"}
                                  : cppxls::xls::cell_text(wb, *p_num).str_value);
    return 1;
  }
  if (p_blank == nullptr || p_blank->e_id != cppxls::xls::Record::kBlank
      || p_blank->opt_str
      || !cppxls::xls::cell_text(wb, *p_blank).str_value.empty()) {
    std::println("blank-after-label stale: {}",
                 p_blank == nullptr ? std::string{"<none>"}
                                    : cppxls::xls::cell_text(wb, *p_blank).str_value);
    return 1;
  }
  if (p_label == nullptr || p_label->e_id != cppxls::xls::Record::kLabel
      || !p_label->opt_str || *p_label->opt_str != "PQ"
      || cppxls::xls::cell_text(wb, *p_label).str_value != "PQ") {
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
  bof5g.u2(0x0500).u2(0x0005);
  ByteBuilder bof5s;
  bof5s.u2(0x0500).u2(0x0010);
  ByteBuilder bs;
  bs.u4(23).u1(0).u1(0).u1(0);
  ByteBuilder number;
  number.u2(0).u2(0).u2(0).f8(1.5);
  const std::vector<std::byte> vec_stream{join(
      {rec(0x0809, bof5g.take()), rec(0x0085, bs.take()), eof_rec(),
       rec(0x0809, bof5s.take()), rec(0x0203, number.take()), eof_rec(),
       pad_rec(kStPad)})};
  const cppxls::xls::Workbook wb{open_wb(make_ole(vec_stream, default_spec()))};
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
  const cppxls::xls::Cell* p{sheet_cell(*res, 0, 0)};
  if (p == nullptr || p->fp8_value != 1.5) {
    std::println("cell {}", p == nullptr ? -1.0 : p->fp8_value);
    return 1;
  }
  return 0;
}

auto case_font5_empty_name() -> int {
  ByteBuilder bof5g;
  bof5g.u2(0x0500).u2(0x0005);
  ByteBuilder font;
  for (std::size_t st_i{0}; st_i < 7; ++st_i) {
    font.u2(0);
  }
  font.u1(0);
  const std::vector<std::byte> vec_stream{join(
      {rec(0x0809, bof5g.take()), rec(0x0031, font.take()), eof_rec(),
       pad_rec(kStPad)})};
  const cppxls::xls::Workbook wb{open_wb(make_ole(vec_stream, default_spec()))};
  if (wb.vec_fonts.size() != 1 || !wb.vec_fonts[0].str_name.empty()) {
    std::println("fonts {} name {}", wb.vec_fonts.size(),
                 wb.vec_fonts.empty() ? "?" : wb.vec_fonts[0].str_name);
    return 1;
  }
  return 0;
}

auto case_format5_empty_name() -> int {
  ByteBuilder bof5g;
  bof5g.u2(0x0500).u2(0x0005);
  ByteBuilder fmt;
  fmt.u2(0).u1(0);
  const std::vector<std::byte> vec_stream{join(
      {rec(0x0809, bof5g.take()), rec(0x041E, fmt.take()), eof_rec(),
       pad_rec(kStPad)})};
  const cppxls::xls::Workbook wb{open_wb(make_ole(vec_stream, default_spec()))};
  if (wb.vec_formats.size() != 1 || !wb.vec_formats[0].str_value.empty()) {
    std::println("formats {} value {}", wb.vec_formats.size(),
                 wb.vec_formats.empty() ? "?" : wb.vec_formats[0].str_value);
    return 1;
  }
  return 0;
}

auto open_wb_mode(const std::vector<std::byte>& vec_ole,
                  cppxls::xls::OpenMode e_mode)
    -> cppxls::xls::Workbook {
  auto res{cppxls::xls::open_workbook_buffer(vec_ole, e_mode)};
  if (!res) {
    std::println("open_workbook_buffer failed: {}", res.error().str_message);
    std::exit(1);
  }
  return std::move(*res);
}

auto cells_equal(const cppxls::xls::Cell& cell_a,
                 const cppxls::xls::Cell& cell_b) -> bool {
  return cell_a.e_id == cell_b.e_id && cell_a.u4_row == cell_b.u4_row
         && cell_a.u4_col == cell_b.u4_col && cell_a.u2_xf == cell_b.u2_xf
         && cell_a.opt_str == cell_b.opt_str
         && cell_a.u4_sst == cell_b.u4_sst
         && cell_a.fp8_value == cell_b.fp8_value
         && cell_a.u4_colspan == cell_b.u4_colspan
         && cell_a.u4_rowspan == cell_b.u4_rowspan
         && cell_a.b_bool == cell_b.b_bool && cell_a.b_err == cell_b.b_err
         && cell_a.u1_errcode == cell_b.u1_errcode;
}

auto worksheets_equal(const cppxls::xls::Worksheet& ws_a,
                      const cppxls::xls::Worksheet& ws_b) -> bool {
  if (ws_a.u4_maxcol != ws_b.u4_maxcol
      || ws_a.u2_defcolwidth != ws_b.u2_defcolwidth
      || ws_a.vec_merges.size() != ws_b.vec_merges.size()
      || ws_a.vec_colinfo.size() != ws_b.vec_colinfo.size()
      || ws_a.vec_rows.size() != ws_b.vec_rows.size()) {
    return false;
  }
  for (std::size_t st_i{0}; st_i < ws_a.vec_merges.size(); ++st_i) {
    const cppxls::xls::MergeRange& ra{ws_a.vec_merges[st_i]};
    const cppxls::xls::MergeRange& rb{ws_b.vec_merges[st_i]};
    if (ra.u4_r1 != rb.u4_r1 || ra.u4_r2 != rb.u4_r2
        || ra.u4_c1 != rb.u4_c1 || ra.u4_c2 != rb.u4_c2) {
      return false;
    }
  }
  for (std::size_t st_i{0}; st_i < ws_a.vec_colinfo.size(); ++st_i) {
    const cppxls::xls::ColInfoRec& ca{ws_a.vec_colinfo[st_i]};
    const cppxls::xls::ColInfoRec& cb{ws_b.vec_colinfo[st_i]};
    if (ca.u2_first != cb.u2_first || ca.u2_last != cb.u2_last
        || ca.u2_width != cb.u2_width || ca.u2_xf != cb.u2_xf
        || ca.u2_flags != cb.u2_flags) {
      return false;
    }
  }
  for (std::size_t st_r{0}; st_r < ws_a.vec_rows.size(); ++st_r) {
    const cppxls::xls::RowData& row_a{ws_a.vec_rows[st_r]};
    const cppxls::xls::RowData& row_b{ws_b.vec_rows[st_r]};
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
    font.u2(0);
  }
  font.u1(5).u1(0).raw("Arial");
  ByteBuilder format;
  format.u2(0).u2(4).u1(0).raw("0.00");
  ByteBuilder xf;
  xf.u2(0).u2(1);
  ByteBuilder sst;
  sst.u4(2).u4(2);
  sst.u2(3).u1(0).raw("AAA");
  sst.u2(2).u1(0).raw("BB");
  ByteBuilder number;
  number.u2(0).u2(0).u2(0).f8(1.5);
  ByteBuilder labelsst;
  labelsst.u2(0).u2(1).u2(0).u4(0);
  ByteBuilder label;
  label.u2(1).u2(0).u2(0).u2(2).u1(0).raw("PQ");
  ByteBuilder boolerr;
  boolerr.u2(3).u2(0).u2(0).u1(1).u1(0);
  ByteBuilder rowrec;
  rowrec.u2(5);
  ByteBuilder merged;
  merged.u2(1).u2(0).u2(1).u2(0).u2(0);
  const std::vector<std::byte> vec_font{rec(0x0231, font.take())};
  const std::vector<std::byte> vec_format{rec(0x041E, format.take())};
  const std::vector<std::byte> vec_xf{rec(0x00E0, xf.take())};
  const std::vector<std::byte> vec_sst{rec(0x00FC, sst.take())};
  const std::uint32_t ku4_pos{static_cast<std::uint32_t>(
      bof_globals().size() + 13 + vec_font.size() + vec_format.size()
      + vec_xf.size() + vec_sst.size() + 4 + (kStPad + 4))};
  const std::vector<std::byte> vec_stream{
      join({bof_globals(), boundsheet(ku4_pos), vec_font, vec_format, vec_xf,
            vec_sst, eof_rec(), pad_rec(kStPad), bof_sheet(), rec(0x0203, number.take()),
            rec(0x00FD, labelsst.take()), rec(0x0204, label.take()),
            rec(0x0205, boolerr.take()), rec(0x0208, rowrec.take()),
            rec(0x00E5, merged.take()), eof_rec()})};
  const std::vector<std::byte> vec_ole{make_ole(vec_stream, default_spec())};
  const cppxls::xls::Workbook wb_full{
      open_wb_mode(vec_ole, cppxls::xls::OpenMode::eFull)};
  const cppxls::xls::Workbook wb_fast{
      open_wb_mode(vec_ole, cppxls::xls::OpenMode::eFastRead)};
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
  const cppxls::xls::Cell* p_full{sheet_cell(*res_full, 0, 1)};
  const cppxls::xls::Cell* p_fast{sheet_cell(*res_fast, 0, 1)};
  if (p_full == nullptr || p_fast == nullptr
      || cppxls::xls::cell_text(wb_full, *p_full).str_value
             != cppxls::xls::cell_text(wb_fast, *p_fast).str_value
      || cppxls::xls::cell_text(wb_fast, *p_fast).str_value != "AAA") {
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
  sst.u4(1).u4(1).u2(2).u1(0).raw("A");
  ByteBuilder c1;
  c1.u1(0);
  ByteBuilder c2;
  c2.u1(0).raw("B");
  const std::vector<std::byte> vec_stream{join(
      {bof_globals(), pad_rec(kStPad), boundsheet(4229), rec(0x00FC, sst.take()),
       rec(0x003C, c1.take()), rec(0x003C, c2.take()), eof_rec()})};
  const std::vector<std::byte> vec_ole{make_ole(vec_stream, default_spec())};
  const cppxls::xls::Workbook wb_full{
      open_wb_mode(vec_ole, cppxls::xls::OpenMode::eFull)};
  const cppxls::xls::Workbook wb_fast{
      open_wb_mode(vec_ole, cppxls::xls::OpenMode::eFastRead)};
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
  trunc.u2(0x0203).u2(100);
  for (std::size_t st_i{0}; st_i < 10; ++st_i) {
    trunc.u1(0);
  }
  const std::vector<std::byte> vec_stream{
      join({bof_globals(), boundsheet(0), trunc.take()})};
  auto res{cppxls::xls::open_workbook_buffer(
      make_ole(vec_stream, default_spec()),
      cppxls::xls::OpenMode::eFastRead)};
  if (res || res.error().u1_code != cppxls::core::ErrorCode::kParse) {
    std::println("open rc {}", res ? 0 : static_cast<int>(res.error().u1_code));
    return 1;
  }
  return 0;
}

auto case_biff8_latin1_compressed() -> int {
  ByteBuilder bs;
  bs.u4(0).u1(0).u1(0).u1(1).u1(0).u1(0x80);
  ByteBuilder sst;
  sst.u4(1).u4(1).u2(3).u1(0).u1(0x27).u1(0x92).u1(0x27);
  const std::vector<std::byte> vec_stream{join(
      {bof_globals(), rec(0x0085, bs.take()), rec(0x00FC, sst.take()),
       eof_rec(), pad_rec(kStPad)})};
  const cppxls::xls::Workbook wb{open_wb(make_ole(vec_stream, default_spec()))};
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
  bof5g.u2(0x0500).u2(0x0005);
  ByteBuilder sheet5;
  sheet5.u4(30).u1(0).u1(0).u1(2).u1(0x27).u1(0x92);
  const std::vector<std::byte> vec_stream{
      join({rec(0x0809, bof5g.take()), rec(0x0085, sheet5.take()),
            eof_rec(), rec(0x0809, bof5g.take()), eof_rec()})};
  const cppxls::xls::Workbook wb{open_wb(make_ole(vec_stream, default_spec()))};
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
  formula.u2(0).u2(0).u2(0);
  formula.u1(0).u1(0).u1(0).u1(0).u1(0).u1(0);
  formula.u1(0xFF).u1(0xFF);
  formula.u2(0).u4(0).u2(0);
  const std::vector<std::byte> vec_stream{globals_then(join(
      {bof_sheet(), rec(0x0006, formula.take()), eof_rec()}))};
  const cppxls::xls::Workbook wb{open_wb(make_ole(vec_stream, default_spec()))};
  auto res{cppxls::xls::parse_worksheet(wb, 0)};
  if (!res) {
    std::println("parse failed: {}", res.error().str_message);
    return 1;
  }
  const cppxls::xls::Cell* p{sheet_cell(*res, 0, 0)};
  if (p == nullptr) {
    std::println("cell missing");
    return 1;
  }
  const cppxls::xls::CellText text{cppxls::xls::cell_text(wb, *p)};
  if (!p->opt_str || !text.str_value.empty() || !text.b_quoted
      || p->e_id != cppxls::xls::Record::kFormula) {
    std::println("cell text {} quoted {}", text.str_value, text.b_quoted);
    return 1;
  }
  return 0;
}

auto case_empty_sheet() -> int {
  const std::vector<std::byte> vec_stream{
      globals_then(join({bof_sheet(), eof_rec()}))};
  const cppxls::xls::Workbook wb{open_wb(make_ole(vec_stream, default_spec()))};
  auto res{cppxls::xls::parse_worksheet(wb, 0)};
  if (!res) {
    std::println("parse failed: {}", res.error().str_message);
    return 1;
  }
  if (!res->b_empty || !res->vec_rows.empty()
      || cppxls::xls::worksheet_row_count(*res) != 0
      || cppxls::xls::worksheet_col_count(*res) != 0) {
    std::println("rows {} cols {}", res->vec_rows.size(),
                 cppxls::xls::worksheet_col_count(*res));
    return 1;
  }
  return 0;
}

auto case_formula_string_interleave() -> int {
  ByteBuilder formula;
  formula.u2(0).u2(0).u2(0);
  formula.u1(0).u1(0).u1(0).u1(0).u1(0).u1(0);
  formula.u1(0xFF).u1(0xFF);
  formula.u2(0).u4(0).u2(0);
  ByteBuilder blank;
  blank.u2(0).u2(0).u2(9);
  ByteBuilder str;
  str.u2(1).u1(0).raw("X");
  const std::vector<std::byte> vec_stream{globals_then(join(
      {bof_sheet(), rec(0x0006, formula.take()), rec(0x0201, blank.take()),
       rec(0x0207, str.take()), eof_rec()}))};
  const cppxls::xls::Workbook wb{open_wb(make_ole(vec_stream, default_spec()))};
  auto res{cppxls::xls::parse_worksheet(wb, 0)};
  if (!res) {
    std::println("parse failed: {}", res.error().str_message);
    return 1;
  }
  const cppxls::xls::Cell* p{sheet_cell(*res, 0, 0)};
  if (p == nullptr || p->e_id != cppxls::xls::Record::kBlank || p->opt_str
      || !cppxls::xls::cell_text(wb, *p).str_value.empty()) {
    std::println("cell id {} str {}",
                 p == nullptr ? -1 : static_cast<int>(p->e_id),
                 p != nullptr && p->opt_str ? *p->opt_str
                                            : std::string{"<none>"});
    return 1;
  }
  return 0;
}

auto write_ok(const cppxls::xls::WriteWorkbook& wb) -> std::vector<std::byte> {
  auto res{cppxls::xls::write_workbook_bytes(wb)};
  if (!res) {
    std::println("write failed: {}", res.error().str_message);
    std::exit(1);
  }
  return std::move(*res);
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

  const std::vector<std::byte> vec_file{write_ok(wb)};
  const cppxls::xls::Workbook wb2{open_wb(vec_file)};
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
  const cppxls::xls::Cell* p_anchor{sheet_cell(*res0, 0, 0)};
  if (p_anchor == nullptr || p_anchor->u4_rowspan != 1 ||
      p_anchor->u4_colspan != 2 ||
      cppxls::xls::cell_text(wb2, *p_anchor).str_value !=
          "\xE6\xA0\x87\xE9\xA2\x98") {
    std::println("sheet0 anchor wrong");
    return 1;
  }
  const cppxls::xls::Cell* p_num{sheet_cell(*res0, 0, 1)};
  if (p_num == nullptr || p_num->fp8_value != 1.5 ||
      cppxls::xls::cell_text(wb2, *p_num).str_value != "1.5") {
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
  if (cppxls::xls::worksheet_row_count(*res1) != 5 ||
      cppxls::xls::worksheet_col_count(*res1) != 256) {
    std::println("sheet1 extent {} {}",
                 cppxls::xls::worksheet_row_count(*res1),
                 cppxls::xls::worksheet_col_count(*res1));
    return 1;
  }
  const auto res_fast{
      cppxls::xls::open_workbook_buffer(vec_file,
                                            cppxls::xls::OpenMode::eFastRead)};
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
  const cppxls::xls::Workbook wb2{open_wb(write_ok(wb))};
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
    sheet_n.str_name = "S" + std::to_string(st_i);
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
  const std::vector<std::byte> vec_small{write_ok(wb_small)};
  const cppxls::xls::Workbook wb1{open_wb(vec_small)};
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
  const cppxls::xls::Workbook wb2{open_wb(write_ok(wb_medium))};
  auto res2{cppxls::xls::parse_worksheet(wb2, 0)};
  if (!res2 || res2->vec_merges.size() != 1 ||
      cppxls::xls::cell_text(wb2, *sheet_cell(*res2, 0, 0)).str_value !=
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
  const std::vector<std::byte> vec_large{write_ok(wb_large)};
  if (vec_large.size() < 8 * 1024 * 1024) {
    std::println("large file unexpectedly small: {}", vec_large.size());
    return 1;
  }
  const cppxls::xls::Workbook wb3{open_wb(vec_large)};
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
  const std::vector<std::byte> vec_file{write_ok(wb)};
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
  const cppxls::xls::Workbook wb2{open_wb(vec_file)};
  auto res{cppxls::xls::parse_worksheet(wb2, 0)};
  if (!res || sheet_cell(*res, 0, 0) == nullptr ||
      cppxls::xls::cell_text(wb2, *sheet_cell(*res, 0, 0)).str_value !=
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
  const std::vector<std::byte> vec_file{write_ok(wb)};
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
  const cppxls::xls::Workbook wb2{open_wb(write_ok(wb))};
  auto res{cppxls::xls::parse_worksheet(wb2, 0)};
  if (!res) {
    std::println("parse failed: {}", res.error().str_message);
    return 1;
  }
  const cppxls::xls::Cell* p_num{sheet_cell(*res, 0, 0)};
  const cppxls::xls::Cell* p_txt{sheet_cell(*res, 1, 1)};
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
  const cppxls::xls::Workbook wb2{open_wb(write_ok(wb))};
  for (std::size_t st_i{0}; st_i < 3; ++st_i) {
    const std::string str_expect{static_cast<char>('A' + st_i)};
    if (wb2.vec_sheets[st_i].str_name != str_expect) {
      std::println("sheet {} name {}", st_i, wb2.vec_sheets[st_i].str_name);
      return 1;
    }
    auto res{cppxls::xls::parse_worksheet(wb2, st_i)};
    if (!res || res->vec_merges.size() != 1 ||
        cppxls::xls::cell_text(wb2, *sheet_cell(*res, 0, 0)).str_value !=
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
  const cppxls::xls::Workbook wb2{open_wb(write_ok(wb))};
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
  const cppxls::xls::CellText text0{
      cppxls::xls::cell_text(wb2, *sheet_cell(*res, 0, 0))};
  const cppxls::xls::CellText text1{
      cppxls::xls::cell_text(wb2, *sheet_cell(*res, 1, 0))};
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

}

auto case_cfb_name_validation() -> int {
  const std::vector<std::byte> vec_data{ByteBuilder().raw("data").take()};
  auto res_long{cppxls::xls::build_cfb(std::string(32, 'X'), vec_data)};
  if (res_long) {
    std::println("32-unit stream name accepted");
    return 1;
  }
  auto res_empty{cppxls::xls::build_cfb("", vec_data)};
  if (res_empty) {
    std::println("empty stream name accepted");
    return 1;
  }
  auto res_ok{cppxls::xls::build_cfb("Workbook", vec_data)};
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
    num.u2(0)
        .u2(static_cast<std::uint16_t>(int4_col))
        .u2(0)
        .f8(100.0 + int4_col);
    const std::vector<std::byte> vec_rec{rec(0x0203, num.take())};
    vec_sheet.insert(vec_sheet.end(), vec_rec.begin(), vec_rec.end());
  }
  const std::vector<std::byte> vec_eof{eof_rec()};
  vec_sheet.insert(vec_sheet.end(), vec_eof.begin(), vec_eof.end());
  const std::vector<std::byte> vec_stream{globals_then(std::move(vec_sheet))};
  const cppxls::xls::Workbook wb{open_wb(make_ole(vec_stream, default_spec()))};
  auto res{cppxls::xls::parse_worksheet(wb, 0)};
  if (!res) {
    std::println("parse failed: {}", res.error().str_message);
    return 1;
  }
  if (res->vec_rows.size() != 1 || res->vec_rows[0].vec_cells.size() != 6
      || cppxls::xls::worksheet_col_count(*res) != 6) {
    std::println("descending row shape rows {} cells {} cols {}",
                 res->vec_rows.size(), res->vec_rows[0].vec_cells.size(),
                 cppxls::xls::worksheet_col_count(*res));
    return 1;
  }
  for (std::uint16_t u2_c{0}; u2_c < 6; ++u2_c) {
    const cppxls::xls::Cell& cell{res->vec_rows[0].vec_cells[u2_c]};
    if (cell.u4_col != u2_c) {
      std::println("col {} out of order at index {}", cell.u4_col, u2_c);
      return 1;
    }
    const cppxls::xls::CellText txt{cppxls::xls::cell_text(wb, cell)};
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
  num0.u2(0).u2(0).u2(0).f8(1.0);
  ByteBuilder num2;
  num2.u2(0).u2(2).u2(0).f8(2.0);
  ByteBuilder merge0;
  merge0.u2(1).u2(0).u2(0).u2(0).u2(3);
  ByteBuilder num1a;
  num1a.u2(0).u2(1).u2(0).f8(3.0);
  ByteBuilder merge1;
  merge1.u2(1).u2(0).u2(0).u2(1).u2(2);
  ByteBuilder num1b;
  num1b.u2(0).u2(1).u2(0).f8(4.0);
  ByteBuilder num5;
  num5.u2(0).u2(5).u2(0).f8(5.0);
  ByteBuilder formula;
  formula.u2(0).u2(4).u2(0);
  formula.u1(0).u1(0).u1(0).u1(0).u1(0).u1(0);
  formula.u1(0xFF).u1(0xFF);
  formula.u2(0).u4(0).u2(0);
  ByteBuilder str;
  str.u2(1).u1(1).u2(0x44);
  const std::vector<std::byte> vec_stream{globals_then(join(
      {bof_sheet(), rec(0x0203, num0.take()), rec(0x0203, num2.take()),
       rec(0x00E5, merge0.take()), rec(0x0203, num1a.take()),
       rec(0x00E5, merge1.take()), rec(0x0203, num1b.take()),
       rec(0x0203, num5.take()), rec(0x0006, formula.take()),
       rec(0x0207, str.take()), eof_rec()}))};
  const cppxls::xls::Workbook wb{open_wb(make_ole(vec_stream, default_spec()))};
  auto res{cppxls::xls::parse_worksheet(wb, 0)};
  if (!res) {
    std::println("parse failed: {}", res.error().str_message);
    return 1;
  }
  if (res->vec_rows[0].vec_cells.size() != 5
      || cppxls::xls::worksheet_col_count(*res) != 6) {
    std::println("deferred row shape cells {} cols {}",
                 res->vec_rows[0].vec_cells.size(),
                 cppxls::xls::worksheet_col_count(*res));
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
    const cppxls::xls::Cell* p{sheet_cell(*res, 0, want.u4_col)};
    if (p == nullptr) {
      std::println("cell col {} missing", want.u4_col);
      return 1;
    }
    const cppxls::xls::CellText txt{cppxls::xls::cell_text(wb, *p)};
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
  label.u2(0).u2(0).u2(0x000F).u2(3).u1(0x01).utf16(u"AAA");
  ByteBuilder num5;
  num5.u2(0).u2(5).u2(0).f8(200.0);
  ByteBuilder num2;
  num2.u2(0).u2(2).u2(0).f8(100.0);
  ByteBuilder formula;
  formula.u2(0).u2(0).u2(0);
  formula.u1(0).u1(0).u1(0).u1(0).u1(0).u1(0);
  formula.u1(0xFF).u1(0xFF);
  formula.u2(0).u4(0).u2(0);
  ByteBuilder str;
  str.u2(1).u1(1).u2(0x58);
  const std::vector<std::byte> vec_stream{globals_then(join(
      {bof_sheet(), rec(0x0204, label.take()), rec(0x0203, num5.take()),
       rec(0x0203, num2.take()), rec(0x0006, formula.take()),
       rec(0x0207, str.take()), eof_rec()}))};
  const cppxls::xls::Workbook wb{open_wb(make_ole(vec_stream, default_spec()))};
  auto res{cppxls::xls::parse_worksheet(wb, 0)};
  if (!res) {
    std::println("parse failed: {}", res.error().str_message);
    return 1;
  }
  const cppxls::xls::Cell* p{sheet_cell(*res, 0, 0)};
  if (p == nullptr || p->e_id != cppxls::xls::Record::kFormula) {
    std::println("col0 missing or not formula");
    return 1;
  }
  const cppxls::xls::CellText txt{cppxls::xls::cell_text(wb, *p)};
  if (txt.str_value != "X" || !txt.b_quoted) {
    std::println("col0 text [{}] quoted {}", txt.str_value, txt.b_quoted);
    return 1;
  }
  if (res->vec_rows[0].vec_cells.size() != 3
      || cppxls::xls::worksheet_col_count(*res) != 6) {
    std::println("shape cells {} cols {}", res->vec_rows[0].vec_cells.size(),
                 cppxls::xls::worksheet_col_count(*res));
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
  const cppxls::xls::Workbook wb2{open_wb(*res_fast)};
  auto res1{cppxls::xls::parse_worksheet(wb2, 0)};
  if (!res1 || res1->vec_merges.size() != 2) {
    std::println("sheet0 wrong");
    return 1;
  }
  const cppxls::xls::Cell* p{sheet_cell(*res1, 0, 1)};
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
  font.u2(240)
      .u2(0x003A)
      .u2(10)
      .u2(0x02BC)
      .u2(1)
      .u1(2)
      .u1(3)
      .u1(134)
      .u1(0)
      .u1(5)
      .u1(0x01)
      .utf16(u"FontX");
  const std::vector<std::byte> vec_stream{
      join({bof_globals(), pad_rec(kStPad), rec(0x0031, font.take())})};
  const cppxls::xls::Workbook wb{open_wb(make_ole(vec_stream, default_spec()))};
  if (wb.vec_fonts.size() != 1) {
    std::println("font count {}", wb.vec_fonts.size());
    return 1;
  }
  const cppxls::xls::FontInfo& f{wb.vec_fonts[0]};
  if (f.str_name != "FontX" || f.u2_height != 240 || f.u2_attr != 0x003A ||
      f.u2_color != 10 || f.u2_bold != 0x02BC || f.u2_escapement != 1 ||
      f.u1_underline != 2 || f.u1_family != 3 || f.u1_charset != 134) {
    std::println("font fields wrong: name {} h {} attr {} col {} bold {} esc {}"
                 " ul {} fam {} cs {}",
                 f.str_name, f.u2_height, f.u2_attr, f.u2_color, f.u2_bold,
                 f.u2_escapement, f.u1_underline, f.u1_family, f.u1_charset);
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
  font1.u2_attr = 0x0002;
  font1.u2_color = 10;
  font1.u2_bold = 0x02BC;
  font1.u1_charset = 134;
  font1.u1_family = 3;
  cppxls::xls::WriteFont font2;
  font2.str_name = "Calibri";
  font2.u2_attr = 0x0008;
  font2.u1_underline = 1;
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
  const std::vector<std::byte> vec_file{write_ok(font_case_workbook())};
  const cppxls::xls::Workbook wb2{open_wb(vec_file)};
  if (wb2.vec_fonts.size() != 3) {
    std::println("font count {}", wb2.vec_fonts.size());
    return 1;
  }
  const cppxls::xls::FontInfo& f0{wb2.vec_fonts[0]};
  const cppxls::xls::FontInfo& f1{wb2.vec_fonts[1]};
  const cppxls::xls::FontInfo& f2{wb2.vec_fonts[2]};
  if (f0.str_name != "Arial" || f0.u2_height != 220 || f0.u2_color != 0x7FFF ||
      f0.u2_bold != 0x0190 || f0.u2_attr != 0 || f0.u1_underline != 0 ||
      f0.u1_family != 0 || f0.u1_charset != 0) {
    std::println("font0 wrong: {} {} {} {}", f0.str_name, f0.u2_height,
                 f0.u2_color, f0.u2_bold);
    return 1;
  }
  if (f1.str_name != "\xE5\xAE\x8B\xE4\xBD\x93" || f1.u2_height != 240 ||
      f1.u2_attr != 0x0002 || f1.u2_color != 10 || f1.u2_bold != 0x02BC ||
      f1.u1_charset != 134 || f1.u1_family != 3) {
    std::println("font1 wrong: {} {} {} {} {} {} {}", f1.str_name,
                 f1.u2_height, f1.u2_attr, f1.u2_color, f1.u2_bold,
                 f1.u1_charset, f1.u1_family);
    return 1;
  }
  if (f2.str_name != "Calibri" || f2.u2_attr != 0x0008 ||
      f2.u1_underline != 1 || f2.u2_bold != 0x0190) {
    std::println("font2 wrong: {} {} {} {}", f2.str_name, f2.u2_attr,
                 f2.u1_underline, f2.u2_bold);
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
  const cppxls::xls::Cell* p0{sheet_cell(*res, 0, 0)};
  const cppxls::xls::Cell* p1{sheet_cell(*res, 0, 1)};
  const cppxls::xls::Cell* p2{sheet_cell(*res, 1, 0)};
  const cppxls::xls::Cell* p3{sheet_cell(*res, 1, 1)};
  if (p0 == nullptr || p0->u2_xf != 0 || p1 == nullptr || p1->u2_xf != 1 ||
      p2 == nullptr || p2->u2_xf != 2 || p3 == nullptr || p3->u2_xf != 0) {
    std::println("cell xf wrong: {} {} {} {}", p0 ? p0->u2_xf : 999,
                 p1 ? p1->u2_xf : 999, p2 ? p2->u2_xf : 999,
                 p3 ? p3->u2_xf : 999);
    return 1;
  }
  const cppxls::xls::FontInfo* pf0{cppxls::xls::cell_font(wb2, *p0)};
  const cppxls::xls::FontInfo* pf1{cppxls::xls::cell_font(wb2, *p1)};
  const cppxls::xls::FontInfo* pf2{cppxls::xls::cell_font(wb2, *p2)};
  if (pf0 == nullptr || pf0->str_name != "Arial" || pf1 == nullptr ||
      pf1->str_name != "\xE5\xAE\x8B\xE4\xBD\x93" || pf1->u2_bold != 0x02BC ||
      pf2 == nullptr || pf2->str_name != "Calibri" ||
      pf2->u1_underline != 1) {
    std::println("cell_font wrong: {} {} {}",
                 pf0 ? pf0->str_name : "?", pf1 ? pf1->str_name : "?",
                 pf2 ? pf2->str_name : "?");
    return 1;
  }
  const auto res_fast{
      cppxls::xls::open_workbook_buffer(vec_file,
                                            cppxls::xls::OpenMode::eFastRead)};
  if (!res_fast) {
    std::println("fast open failed: {}", res_fast.error().str_message);
    return 1;
  }
  auto res_fast_ws{cppxls::xls::parse_worksheet(*res_fast, 0)};
  const cppxls::xls::Cell* pf_cell{sheet_cell(*res_fast_ws, 0, 1)};
  if (!res_fast_ws || pf_cell == nullptr ||
      cppxls::xls::cell_font(*res_fast, *pf_cell) != nullptr) {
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
  const std::vector<std::byte> vec_file{write_ok(wb)};
  const cppxls::xls::Workbook wb2{open_wb(vec_file)};
  if (wb2.vec_fonts.size() != 1 || wb2.vec_fonts[0].str_name != "Arial" ||
      wb2.vec_fonts[0].u2_height != 200 || wb2.vec_fonts[0].u2_bold != 0x0190 ||
      wb2.vec_fonts[0].u1_charset != 1) {
    std::println("default font wrong: {}",
                 wb2.vec_fonts.empty() ? "?" : wb2.vec_fonts[0].str_name);
    return 1;
  }
  auto res{cppxls::xls::parse_worksheet(wb2, 0)};
  const cppxls::xls::Cell* p{sheet_cell(*res, 0, 0)};
  if (!res || p == nullptr || p->u2_xf != 0x000F) {
    std::println("default cell xf wrong: {}",
                 p ? p->u2_xf : 999);
    return 1;
  }
  const cppxls::xls::FontInfo* pf{cppxls::xls::cell_font(wb2, *p)};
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
    font.str_name = "F" + std::to_string(st_i);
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
  const cppxls::xls::Workbook wb2{open_wb(*res)};
  if (wb2.vec_fonts.size() != 3 || wb2.vec_xfs.size() != 16) {
    std::println("fast clamp fonts {} xfs {}", wb2.vec_fonts.size(),
                 wb2.vec_xfs.size());
    return 1;
  }
  auto res_ws{cppxls::xls::parse_worksheet(wb2, 0)};
  const cppxls::xls::Cell* p{sheet_cell(*res_ws, 2, 0)};
  if (!res_ws || p == nullptr || p->u2_xf != 2) {
    std::println("fast clamp xf wrong: {}", p ? p->u2_xf : 999);
    return 1;
  }
  const cppxls::xls::FontInfo* pf{cppxls::xls::cell_font(wb2, *p)};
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
    font.str_name = "F" + std::to_string(st_i);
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
  const std::vector<std::byte> vec_file{write_ok(wb)};
  const cppxls::xls::Workbook wb2{open_wb(vec_file)};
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
  const cppxls::xls::Cell* p17{sheet_cell(*res, 0, 0)};
  const cppxls::xls::Cell* p19{sheet_cell(*res, 0, 1)};
  if (!res || p17 == nullptr || p17->u2_xf != 17 || p19 == nullptr ||
      p19->u2_xf != 19) {
    std::println("many font cell xf wrong: {} {}",
                 p17 ? p17->u2_xf : 999, p19 ? p19->u2_xf : 999);
    return 1;
  }
  const cppxls::xls::FontInfo* pf17{cppxls::xls::cell_font(wb2, *p17)};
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
  const cppxls::xls::Workbook wb2{open_wb(*res_fast)};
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
  body.u2(u4_row).u2(u4_col).u2(0).f8(fp8_cached).u2(0x0003).u4(0).u2(
      static_cast<std::uint16_t>(vec_rgce.size()));
  std::vector<std::byte> vec_body{body.take()};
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
  rgce0.u1(0x1E).u2(1).u1(0x1E).u2(2).u1(0x1E).u2(3).u1(0x05).u1(0x03);
  ByteBuilder rgce2;
  rgce2.u1(0x17).u1(1).u1(0x01).u2('a').u1(0x17).u1(1).u1(0x01).u2('b')
      .u1(0x08);
  ByteBuilder bare;
  bare.u2(1).u2(0).u2(0).f8(0.0).u2(0).u4(0);
  const std::vector<std::byte> vec_stream{globals_then(join(
      {bof_sheet(), formula_rec(0, 0, 7.0, rgce0.take()),
       rec(0x0006, bare.take()), formula_rec(2, 0, 0.0, rgce2.take()),
       eof_rec()}))};
  const cppxls::xls::Workbook wb{open_wb(make_ole(vec_stream, default_spec()))};
  auto res{cppxls::xls::parse_worksheet(wb, 0)};
  if (!res) {
    std::println("parse failed: {}", res.error().str_message);
    return 1;
  }
  const cppxls::xls::Cell* p0{sheet_cell(*res, 0, 0)};
  if (p0 == nullptr || !p0->opt_formula || *p0->opt_formula != "1+2*3" ||
      p0->fp8_value != 7.0) {
    std::println("cell0 formula {} value {}",
                 p0 && p0->opt_formula ? *p0->opt_formula : "?",
                 p0 ? p0->fp8_value : -1.0);
    return 1;
  }
  const cppxls::xls::Cell* p1{sheet_cell(*res, 1, 0)};
  if (p1 == nullptr || p1->opt_formula) {
    std::println("cell1 formula unexpected");
    return 1;
  }
  const cppxls::xls::Cell* p2{sheet_cell(*res, 2, 0)};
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
  rgce_master.u1(0x24).u2(0).u2(0xC000).u1(0x1E).u2(1).u1(0x03);
  const std::vector<std::byte> vec_rgce_master{rgce_master.take()};
  ByteBuilder shf;
  shf.u2(0).u2(1).u1(0).u1(0).u1(0).u1(2).u2(
      static_cast<std::uint16_t>(vec_rgce_master.size()));
  std::vector<std::byte> vec_shf_body{shf.take()};
  vec_shf_body.insert(vec_shf_body.end(), vec_rgce_master.begin(),
                      vec_rgce_master.end());
  ByteBuilder rgce_follower;
  rgce_follower.u1(0x01).u2(0).u2(0);
  const std::vector<std::byte> vec_stream{
      globals_then(join({bof_sheet(),
                         formula_rec(0, 0, 2.0, vec_rgce_master),
                         rec(0x04BC, std::move(vec_shf_body)),
                         formula_rec(1, 0, 3.0, rgce_follower.take()),
                         eof_rec()}))};
  const cppxls::xls::Workbook wb{open_wb(make_ole(vec_stream, default_spec()))};
  auto res{cppxls::xls::parse_worksheet(wb, 0)};
  if (!res) {
    std::println("parse failed: {}", res.error().str_message);
    return 1;
  }
  const cppxls::xls::Cell* p0{sheet_cell(*res, 0, 0)};
  const cppxls::xls::Cell* p1{sheet_cell(*res, 1, 0)};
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
  rgce_tmpl.u1(0x24).u2(0).u2(0xC001).u1(0x1E).u2(2).u1(0x05);
  const std::vector<std::byte> vec_rgce{rgce_tmpl.take()};
  ByteBuilder shf;
  shf.u2(0).u2(4).u1(0).u1(0).u1(0).u1(5).u2(
      static_cast<std::uint16_t>(vec_rgce.size()));
  std::vector<std::byte> vec_shf_body{shf.take()};
  vec_shf_body.insert(vec_shf_body.end(), vec_rgce.begin(), vec_rgce.end());
  ByteBuilder rgce_exp;
  rgce_exp.u1(0x01).u2(0).u2(0);
  const std::vector<std::byte> vec_exp{rgce_exp.take()};
  const std::vector<std::byte> vec_stream{globals_then(join(
      {bof_sheet(), formula_rec(0, 0, 2.0, vec_exp),
       rec(0x04BC, std::move(vec_shf_body)),
       formula_rec(1, 0, 4.0, vec_exp),
       formula_rec(2, 0, 6.0, vec_exp),
       formula_rec(3, 0, 8.0, vec_exp),
       formula_rec(4, 0, 10.0, vec_exp), eof_rec()}))};
  const cppxls::xls::Workbook wb{open_wb(make_ole(vec_stream, default_spec()))};
  auto res{cppxls::xls::parse_worksheet(wb, 0)};
  if (!res) {
    std::println("parse failed: {}", res.error().str_message);
    return 1;
  }
  const std::array<std::pair<std::uint16_t, std::string_view>, 5> karr{
      {{0, "B1*2"}, {1, "B2*2"}, {2, "B3*2"}, {3, "B4*2"}, {4, "B5*2"}}};
  for (const auto& [u4_row, str_expect] : karr) {
    const cppxls::xls::Cell* p{sheet_cell(*res, u4_row, 0)};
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
  bof5g.u2(0x0500).u2(0x0005);
  ByteBuilder bof5s;
  bof5s.u2(0x0500).u2(0x0010);
  ByteBuilder rgce_abs;
  rgce_abs.u1(0x24).u2(0).u1(3).u1(0x1E).u2(1).u1(0x03);
  ByteBuilder rgce_rel;
  rgce_rel.u1(0x24).u2(0xC001).u1(2);
  ByteBuilder rgce_refn;
  rgce_refn.u1(0x2C).u2(0xC001).u1(1);
  ByteBuilder rgce_area;
  rgce_area.u1(0x25).u2(1).u2(2).u1(1).u1(2);
  ByteBuilder sheet5;
  sheet5.u4(24).u1(0).u1(0).u1(1).raw("S");
  const std::vector<std::byte> vec_stream{
      join({rec(0x0809, bof5g.take()), rec(0x0085, sheet5.take()), eof_rec(),
            rec(0x0809, bof5s.take()),
            formula_rec(0, 0, 4.0, rgce_abs.take()),
            formula_rec(1, 0, 3.0, rgce_rel.take()),
            formula_rec(2, 0, 4.0, rgce_refn.take()),
            formula_rec(3, 0, 2.0, rgce_area.take()), eof_rec()})};
  const cppxls::xls::Workbook wb{open_wb(make_ole(vec_stream, default_spec()))};
  auto res{cppxls::xls::parse_worksheet(wb, 0)};
  if (!res) {
    std::println("parse failed: {}", res.error().str_message);
    return 1;
  }
  const std::array<std::pair<std::uint16_t, std::string_view>, 4> karr{
      {{0, "$D$1+1"}, {1, "C2"}, {2, "B4"}, {3, "$B$2:$C$3"}}};
  for (const auto& [u4_row, str_expect] : karr) {
    const cppxls::xls::Cell* p{sheet_cell(*res, u4_row, 0)};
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
  bof5g.u2(0x0500).u2(0x0005);
  ByteBuilder bof5s;
  bof5s.u2(0x0500).u2(0x0010);
  ByteBuilder cp;
  cp.u2(1252);
  ByteBuilder rgce_str;
  rgce_str.u1(0x17).u1(1).u1(0x80);
  ByteBuilder sheet5;
  sheet5.u4(30).u1(0).u1(0).u1(1).raw("S");
  const std::vector<std::byte> vec_stream{
      join({rec(0x0809, bof5g.take()), rec(0x0085, sheet5.take()),
            rec(0x0042, cp.take()), eof_rec(),
            rec(0x0809, bof5s.take()),
            formula_rec(0, 0, 1.0, rgce_str.take()), eof_rec()})};
  const cppxls::xls::Workbook wb{open_wb(make_ole(vec_stream, default_spec()))};
  auto res{cppxls::xls::parse_worksheet(wb, 0)};
  if (!res) {
    std::println("parse failed: {}", res.error().str_message);
    return 1;
  }
  const cppxls::xls::Cell* p{sheet_cell(*res, 0, 0)};
  if (p == nullptr || !p->opt_formula ||
      *p->opt_formula != "\"\xE2\x82\xAC\"") {
    std::println("cell formula {}",
                 p && p->opt_formula ? *p->opt_formula : std::string{"?"});
    return 1;
  }
  return 0;
}

auto case_formula_continue_rgce() -> int {
  ByteBuilder rgce_full;
  rgce_full.u1(0x1E).u2(1).u1(0x1E).u2(2).u1(0x03);
  const std::vector<std::byte> vec_rgce{rgce_full.take()};
  ByteBuilder head;
  head.u2(0).u2(0).u2(0).f8(3.0).u2(0x0003).u4(0).u2(
      static_cast<std::uint16_t>(vec_rgce.size()));
  std::vector<std::byte> vec_head{head.take()};
  vec_head.insert(vec_head.end(), vec_rgce.begin(), vec_rgce.begin() + 3);
  std::vector<std::byte> vec_rest{vec_rgce.begin() + 3, vec_rgce.end()};
  const std::vector<std::byte> vec_stream{globals_then(join(
      {bof_sheet(), rec(0x0006, std::move(vec_head)),
       rec(0x003C, std::move(vec_rest)), eof_rec()}))};
  const cppxls::xls::Workbook wb{open_wb(make_ole(vec_stream, default_spec()))};
  auto res{cppxls::xls::parse_worksheet(wb, 0)};
  if (!res) {
    std::println("parse failed: {}", res.error().str_message);
    return 1;
  }
  const cppxls::xls::Cell* p{sheet_cell(*res, 0, 0)};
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
  rgce_master.u1(0x24).u2(0).u2(0xC000).u1(0x1E).u2(1).u1(0x03);
  const std::vector<std::byte> vec_rgce_master{rgce_master.take()};
  ByteBuilder shf;
  shf.u2(0).u2(1).u1(0).u1(0).u1(0).u1(2).u2(
      static_cast<std::uint16_t>(vec_rgce_master.size()));
  std::vector<std::byte> vec_shf_body{shf.take()};
  vec_shf_body.insert(vec_shf_body.end(), vec_rgce_master.begin(),
                      vec_rgce_master.end());
  ByteBuilder rgce_follower;
  rgce_follower.u1(0x01).u2(0).u2(0);
  ByteBuilder rgce_real;
  rgce_real.u1(0x1E).u2(7);
  const std::vector<std::byte> vec_stream{
      globals_then(join({bof_sheet(),
                         formula_rec(0, 0, 2.0, vec_rgce_master),
                         rec(0x04BC, std::move(vec_shf_body)),
                         formula_rec(1, 0, 3.0, rgce_follower.take()),
                         formula_rec(1, 0, 7.0, rgce_real.take()),
                         eof_rec()}))};
  const cppxls::xls::Workbook wb{open_wb(make_ole(vec_stream, default_spec()))};
  auto res{cppxls::xls::parse_worksheet(wb, 0)};
  if (!res) {
    std::println("parse failed: {}", res.error().str_message);
    return 1;
  }
  const cppxls::xls::Cell* p1{sheet_cell(*res, 1, 0)};
  if (p1 == nullptr || !p1->opt_formula || *p1->opt_formula != "7" ||
      p1->fp8_value != 7.0) {
    std::println("overwritten cell formula {}",
                 p1 && p1->opt_formula ? *p1->opt_formula : std::string{"?"});
    return 1;
  }
  return 0;
}

auto case_formula_read_array() -> int {  ByteBuilder rgce_arr;
  rgce_arr.u1(0x25)
      .u2(0)
      .u2(0)
      .u2(0xC000)
      .u2(0xC000 | 1)
      .u1(0x42)
      .u1(1)
      .u2(4);
  ByteBuilder arr;
  arr.u2(0).u2(0).u1(0).u1(1).u2(0).u4(0).u2(
      static_cast<std::uint16_t>(rgce_arr.vec.size()));
  std::vector<std::byte> vec_arr_body{arr.take()};
  const std::vector<std::byte> vec_rgce{rgce_arr.take()};
  vec_arr_body.insert(vec_arr_body.end(), vec_rgce.begin(), vec_rgce.end());
  ByteBuilder rgce_m1;
  rgce_m1.u1(0x02).u2(0).u2(0);
  ByteBuilder rgce_m2;
  rgce_m2.u1(0x02).u2(0).u2(0);
  const std::vector<std::byte> vec_stream{globals_then(join(
      {bof_sheet(), rec(0x0221, std::move(vec_arr_body)),
       formula_rec(0, 0, 9.0, rgce_m1.take()),
       formula_rec(0, 1, 9.0, rgce_m2.take()), eof_rec()}))};
  const cppxls::xls::Workbook wb{open_wb(make_ole(vec_stream, default_spec()))};
  auto res{cppxls::xls::parse_worksheet(wb, 0)};
  if (!res) {
    std::println("parse failed: {}", res.error().str_message);
    return 1;
  }
  const cppxls::xls::Cell* p0{sheet_cell(*res, 0, 0)};
  const cppxls::xls::Cell* p1{sheet_cell(*res, 0, 1)};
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
  const std::vector<std::byte> vec_file{write_ok(wb)};
  const auto res_fast{cppxls::xls::write_workbook_bytes(
      wb, cppxls::xls::SaveMode::eFastWrite)};
  if (!res_fast || *res_fast != vec_file) {
    std::println("fast mode formula bytes differ");
    return 1;
  }
  const cppxls::xls::Workbook wb2{open_wb(vec_file)};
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
    const cppxls::xls::Cell* p{sheet_cell(*res, kcoords.first,
                                             kcoords.second)};
    if (p == nullptr || !p->opt_formula || *p->opt_formula != kwant.first ||
        p->fp8_value != kwant.second || p->e_id != cppxls::xls::Record::kFormula) {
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

constexpr std::array<std::string_view, 162> karr_cases{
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
    "ro_value_units",
    "ro_autodetect",
    "ro_value_types",
    "ro_dates_builtin",
    "ro_dates_custom",
    "ro_dates_1904",
    "ro_dates_time",
    "ro_skip_empty",
    "ro_by_name",
    "ro_merges",
    "ro_formulas",
    "ro_err_named",
    "ro_iter_rows",
    "ro_fast_styles",
    "seq_value_long",
    "xlsx_agile_bad_fields",
    "xlsx_agile_long_secret",
    "xlsx_col_width_edge",
    "xlsx_worksheet_bad_idx",
    "write_fast_long_label"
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
                                  .opt_str = str_pad + std::to_string(u2_r)});
    sheet_big.vec_cells.push_back(
        cppxls::xls::WriteCell{.u4_row = u2_r, .u4_col = 1,
                                  .fp8_value = static_cast<double>(u2_r)});
  }
  wb.vec_sheets.push_back(std::move(sheet_big));
  return wb;
}

auto crypt_dump_cells(const cppxls::xls::Workbook& wb) -> std::string {
  std::string str_out;
  for (std::size_t st_s{0}; st_s < wb.vec_sheets.size(); ++st_s) {
    auto res_ws{cppxls::xls::parse_worksheet(wb, st_s)};
    if (!res_ws) {
      return "parse failed";
    }
    str_out += wb.vec_sheets[st_s].str_name + ";";
    str_out += std::format("{}x{};", res_ws->vec_rows.size(),
                           cppxls::xls::worksheet_col_count(*res_ws));
    str_out += std::format("merges{};", res_ws->vec_merges.size());
    for (const cppxls::xls::RowData& row : res_ws->vec_rows) {
      for (const cppxls::xls::Cell& cell : row.vec_cells) {
        const cppxls::xls::CellText text{
            cppxls::xls::cell_text(wb, cell)};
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
    for (const cppxls::xls::OpenMode e_open :
         {cppxls::xls::OpenMode::eFull, cppxls::xls::OpenMode::eFastRead}) {
      const auto res_wb{
          cppxls::xls::open_workbook_buffer(*res_enc, e_open, kchr_pw)};
      if (!res_wb) {
        std::println("encrypted open failed: {}",
                     res_wb.error().str_message);
        return 1;
      }
      if (e_open == cppxls::xls::OpenMode::eFull &&
          crypt_dump_cells(*res_wb) != str_plain) {
        std::println("encrypted roundtrip cells differ (save mode {})",
                     e_mode == cppxls::xls::SaveMode::eFull ? 0 : 1);
        return 1;
      }
    }
  }
  const auto res_owned{
      cppxls::xls::open_workbook_owned(*res_plain, kchr_pw)};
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
      cppxls::xls::open_workbook_buffer(*res_enc, "wrong")};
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
                     : std::string{cppxls::core::to_string(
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
  xor_stream.u2(0x0809).u2(4).u2(0x0600).u2(0x0005);
  xor_stream.u2(0x002F).u2(6).u2(0x0000).u2(0x0000).u2(0xCE4B);
  xor_stream.u2(0x0203).u2(14).u2(0).u2(0).u2(0).f8(1.0);
  xor_stream.u2(0x000A).u2(0);
  std::vector<std::byte> vec_xor{xor_stream.vec};
  const auto res_xor_empty{cppxls::core::decrypt_workbook_stream(
      vec_xor, std::optional<std::u16string_view>{std::u16string_view{}})};
  if (res_xor_empty ||
      res_xor_empty.error().u1_code !=
          cppxls::core::ErrorCode::kWrongPassword) {
    std::println("empty xor password not rejected (ok={})",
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
  xor_stream.u2(0x0809).u2(4).u2(0x0600).u2(0x0005);
  const std::uint16_t ku2_verify{static_cast<std::uint16_t>(
      cppxls::core::xor_verify_word(str16_pw) ^ 0xCE4B)};
  xor_stream.u2(0x002F).u2(6).u2(0x0000).u2(0x0000).u2(ku2_verify);
  xor_stream.u2(0x0203).u2(14).u2(0).u2(0).u2(0).f8(1.0);
  xor_stream.u2(0x000A).u2(0);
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
  return 0;
}

auto case_formula_rel_flags() -> int {
  ByteBuilder ref_mixed;
  ref_mixed.u1(0x2C).u2(3).u2(0x8002);
  const auto o_mixed{
      cppxls::formula::decode_rpn(ref_mixed.take(), 10, 10, false)};
  if (!o_mixed || o_mixed->str_formula != "$C14") {
    std::println("ref mixed [{}]",
                 o_mixed ? o_mixed->str_formula : std::string{"failed"});
    return 1;
  }
  ByteBuilder ref_abs;
  ref_abs.u1(0x2C).u2(3).u2(0x0002);
  const auto o_abs{cppxls::formula::decode_rpn(ref_abs.take(), 10, 10, false)};
  if (!o_abs || o_abs->str_formula != "$C$4") {
    std::println("ref abs [{}]",
                 o_abs ? o_abs->str_formula : std::string{"failed"});
    return 1;
  }
  ByteBuilder ref_rel;
  ref_rel.u1(0x2C).u2(3).u2(0xC002);
  const auto o_rel{cppxls::formula::decode_rpn(ref_rel.take(), 10, 10, false)};
  if (!o_rel || o_rel->str_formula != "M14") {
    std::println("ref rel [{}]",
                 o_rel ? o_rel->str_formula : std::string{"failed"});
    return 1;
  }
  ByteBuilder ref_wrap;
  ref_wrap.u1(0x2C).u2(0xFFFF).u2(0xC000);
  const auto o_wrap{cppxls::formula::decode_rpn(ref_wrap.take(), 0, 0, false)};
  if (!o_wrap || o_wrap->str_formula != "A65536") {
    std::println("ref wrap [{}]",
                 o_wrap ? o_wrap->str_formula : std::string{"failed"});
    return 1;
  }
  ByteBuilder area_mixed;
  area_mixed.u1(0x2D).u2(0).u2(2).u2(0x8002).u2(0xC004);
  const auto o_area{
      cppxls::formula::decode_rpn(area_mixed.take(), 10, 10, false)};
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
  num5.u2(0).u2(5).u2(0).f8(5.0);
  ByteBuilder merge;
  merge.u2(1).u2(0).u2(0).u2(1).u2(2);
  const std::vector<std::byte> vec_stream{globals_then(join(
      {bof_sheet(), rec(0x0203, num5.take()), rec(0x00E5, merge.take()),
       eof_rec()}))};
  const cppxls::xls::Workbook wb{open_wb(make_ole(vec_stream, default_spec()))};
  auto res{cppxls::xls::parse_worksheet(wb, 0)};
  if (!res) {
    std::println("parse failed: {}", res.error().str_message);
    return 1;
  }
  const cppxls::xls::Cell* p{sheet_cell(*res, 0, 1)};
  if (p == nullptr || p->u4_row != 0 || p->u4_col != 1 ||
      p->u4_rowspan != 1 || p->u4_colspan != 2) {
    std::println("anchor cell row {} col {} rowspan {} colspan {}",
                 p ? p->u4_row : 9999, p ? p->u4_col : 9999,
                 p ? p->u4_rowspan : 0, p ? p->u4_colspan : 0);
    return 1;
  }
  const cppxls::xls::Cell* p5{sheet_cell(*res, 0, 5)};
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
  const cppxls::xls::Cell* p{sheet_cell(*res_ws, 0, 0)};
  if (p == nullptr || p->e_id != cppxls::xls::Record::kFormula ||
      p->opt_str || p->b_bool || p->b_err || !std::isnan(p->fp8_value)) {
    std::println("nan formula roundtrip lost");
    return 1;
  }
  return 0;
}

auto case_label_continue() -> int {
  ByteBuilder label;
  label.u2(0).u2(0).u2(0x000F).u2(6).u1(0x01).utf16(u"ABC");
  ByteBuilder cont;
  cont.u1(0x01).utf16(u"DEF");
  const std::vector<std::byte> vec_stream{globals_then(join(
      {bof_sheet(), rec(0x0204, label.take()), rec(0x003C, cont.take()),
       eof_rec()}))};
  const cppxls::xls::Workbook wb{open_wb(make_ole(vec_stream, default_spec()))};
  auto res{cppxls::xls::parse_worksheet(wb, 0)};
  if (!res) {
    std::println("parse failed: {}", res.error().str_message);
    return 1;
  }
  const cppxls::xls::Cell* p{sheet_cell(*res, 0, 0)};
  if (p == nullptr || !p->opt_str || *p->opt_str != "ABCDEF") {
    std::println("label continue [{}]",
                 p && p->opt_str ? *p->opt_str : std::string{"missing"});
    return 1;
  }
  return 0;
}

auto case_string_continue() -> int {
  const auto fn_formula{[]() -> ByteBuilder {
    ByteBuilder f;
    f.u2(0).u2(0).u2(0);
    f.u1(0).u1(0).u1(0).u1(0).u1(0).u1(0).u1(0xFF).u1(0xFF);
    f.u2(0).u4(0).u2(0);
    return f;
  }};
  ByteBuilder str8;
  str8.u2(6).u1(0x01).utf16(u"ABC");
  ByteBuilder cont8;
  cont8.u1(0x01).utf16(u"DEF");
  const std::vector<std::byte> vec_stream8{globals_then(join(
      {bof_sheet(), rec(0x0006, fn_formula().take()),
       rec(0x0207, str8.take()), rec(0x003C, cont8.take()), eof_rec()}))};
  const cppxls::xls::Workbook wb8{
      open_wb(make_ole(vec_stream8, default_spec()))};
  auto res8{cppxls::xls::parse_worksheet(wb8, 0)};
  if (!res8) {
    std::println("parse failed: {}", res8.error().str_message);
    return 1;
  }
  const cppxls::xls::Cell* p8{sheet_cell(*res8, 0, 0)};
  if (p8 == nullptr || !p8->opt_str || *p8->opt_str != "ABCDEF") {
    std::println("string continue [{}]",
                 p8 && p8->opt_str ? *p8->opt_str : std::string{"missing"});
    return 1;
  }
  ByteBuilder str_cut;
  str_cut.u2(6).u1(0x01).utf16(u"ABC");
  const std::vector<std::byte> vec_stream_cut{globals_then(join(
      {bof_sheet(), rec(0x0006, fn_formula().take()),
       rec(0x0207, str_cut.take()), eof_rec()}))};
  const cppxls::xls::Workbook wb_cut{
      open_wb(make_ole(vec_stream_cut, default_spec()))};
  auto res_cut{cppxls::xls::parse_worksheet(wb_cut, 0)};
  if (!res_cut) {
    std::println("parse cut failed: {}", res_cut.error().str_message);
    return 1;
  }
  const cppxls::xls::Cell* p_cut{sheet_cell(*res_cut, 0, 0)};
  if (p_cut == nullptr || !p_cut->opt_str || !p_cut->opt_str->empty()) {
    std::println("string cut [{}]",
                 p_cut && p_cut->opt_str ? *p_cut->opt_str
                                         : std::string{"missing"});
    return 1;
  }
  ByteBuilder bof5g;
  bof5g.u2(0x0500).u2(0x0005);
  ByteBuilder bof5s;
  bof5s.u2(0x0500).u2(0x0010);
  ByteBuilder str5;
  str5.u2(4).raw("AB");
  ByteBuilder cont5;
  cont5.raw("CD");
  const std::uint32_t ku4_pos{25};
  const std::vector<std::byte> vec_stream5{join(
      {rec(0x0809, bof5g.take()), boundsheet(ku4_pos), eof_rec(),
       rec(0x0809, bof5s.take()), rec(0x0006, fn_formula().take()),
       rec(0x0207, str5.take()), rec(0x003C, cont5.take()), eof_rec(),
       pad_rec(kStPad)})};
  const cppxls::xls::Workbook wb5{
      open_wb(make_ole(vec_stream5, default_spec()))};
  auto res5{cppxls::xls::parse_worksheet(wb5, 0)};
  if (!res5) {
    std::println("parse biff5 failed: {}", res5.error().str_message);
    return 1;
  }
  const cppxls::xls::Cell* p5{sheet_cell(*res5, 0, 0)};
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
  rgce.u1(0x1E).u2(1);
  rgce.u1(0x19).u1(0x04).u2(2).u2(13).u2(23).u2(33);
  rgce.u1(0x44).u2(0).u2(0xC000);
  rgce.u1(0x44).u2(1).u2(0xC001);
  rgce.u1(0x42).u1(3).u2(100);
  const std::vector<std::byte> vec_full{rgce.vec};
  const auto o_dec{cppxls::formula::decode_rpn(rgce.take(), 4, 4, false)};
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
  rgce_sum.u1(0x18).u1(0x28).u1(1).u1(0x1E).u2(1).u1(0x42).u1(1).u2(4);
  const auto o_sum{cppxls::formula::decode_rpn(rgce_sum.take(), 0, 0, false)};
  if (!o_sum || o_sum->str_formula != "SUM(1)") {
    std::println("space sum [{}]",
                 o_sum ? o_sum->str_formula : std::string{"failed"});
    return 1;
  }
  ByteBuilder rgce_add;
  rgce_add.u1(0x1E).u2(1).u1(0x18).u1(0x21).u1(1).u1(0x1E).u2(2).u1(0x03);
  const auto o_add{cppxls::formula::decode_rpn(rgce_add.take(), 0, 0, false)};
  if (!o_add || o_add->str_formula != "1+2") {
    std::println("space add [{}]",
                 o_add ? o_add->str_formula : std::string{"failed"});
    return 1;
  }
  return 0;
}

auto case_formula_array_const() -> int {
  ByteBuilder rgce;
  rgce.u1(0x40);
  for (int i{0}; i < 7; ++i) {
    rgce.u1(0);
  }
  ByteBuilder extra;
  extra.u1(1).u2(1);
  extra.u1(0x01).f8(1.0);
  extra.u1(0x01).f8(2.5);
  extra.u1(0x04).u1(1).u1(0).u1(0).u1(0).u1(0).u1(0).u1(0).u1(0);
  extra.u1(0x10).u2(7).u1(0).u1(0).u1(0).u1(0).u1(0).u1(0);
  const auto o_arr{cppxls::formula::decode_rpn(rgce.take(), 0, 0, false,
                                               extra.take())};
  if (!o_arr || o_arr->str_formula != "{1,2.5;TRUE,#DIV/0!}") {
    std::println("array decode [{}]",
                 o_arr ? o_arr->str_formula : std::string{"failed"});
    return 1;
  }
  ByteBuilder rgce2;
  rgce2.u1(0x40);
  for (int i{0}; i < 7; ++i) {
    rgce2.u1(0);
  }
  ByteBuilder extra2;
  extra2.u1(1).u2(0);
  extra2.u1(0x00).u1(0).u1(0).u1(0).u1(0).u1(0).u1(0).u1(0).u1(0);
  extra2.u1(0x02).u2(1).u1(0x00).u1('a');
  const auto o_arr2{cppxls::formula::decode_rpn(rgce2.take(), 0, 0, false,
                                                extra2.take())};
  if (!o_arr2 || o_arr2->str_formula != "{,\"a\"}") {
    std::println("array decode 2 [{}]",
                 o_arr2 ? o_arr2->str_formula : std::string{"failed"});
    return 1;
  }
  ByteBuilder rgce3;
  rgce3.u1(0x40);
  for (int i{0}; i < 7; ++i) {
    rgce3.u1(0);
  }
  if (cppxls::formula::decode_rpn(rgce3.take(), 0, 0, false)) {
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
  rgce_nan.u1(0x1F).f8(std::numeric_limits<double>::quiet_NaN());
  if (cppxls::formula::decode_rpn(rgce_nan.take(), 0, 0, false)) {
    std::println("nan ptgNum accepted");
    return 1;
  }
  ByteBuilder rgce_inf;
  rgce_inf.u1(0x1F).f8(std::numeric_limits<double>::infinity());
  if (cppxls::formula::decode_rpn(rgce_inf.take(), 0, 0, false)) {
    std::println("inf ptgNum accepted");
    return 1;
  }
  ByteBuilder rgce_ok;
  rgce_ok.u1(0x1F).f8(1.5);
  const auto o_ok{cppxls::formula::decode_rpn(rgce_ok.take(), 0, 0, false)};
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
  xor_stream.u2(0x0809).u2(4).u2(0x0600).u2(0x0005);
  const std::uint16_t ku2_verify{static_cast<std::uint16_t>(
      cppxls::core::xor_verify_word(str16_pw) ^ 0xCE4B)};
  xor_stream.u2(0x002F).u2(6).u2(0x0000).u2(0x0000).u2(ku2_verify);
  xor_stream.u2(0x0203).u2(14).u2(0).u2(0).u2(0).f8(1.0);
  xor_stream.u2(0x000A).u2(0);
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
    -> cppxls::xls::Workbook {
  auto res{cppxls::xlsx::open_xlsx_owned(
      std::vector<std::byte>{vec_zip}, cppxls::xls::OpenMode::eFull, {})};
  if (!res) {
    std::println("open_xlsx_owned failed: {}", res.error().str_message);
    std::exit(1);
  }
  return std::move(*res);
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
  const cppxls::xls::Workbook wb{open_xlsx_wb(make_xlsx(spec))};
  if (!wb.b_xlsx || wb.vec_sheets.size() != 1 ||
      wb.vec_sheets[0].str_name != "Sheet1") {
    std::println("globals wrong");
    return 1;
  }
  const auto res{cppxls::xls::parse_worksheet(wb, 0)};
  if (!res) {
    std::println("parse failed: {}", res.error().str_message);
    return 1;
  }
  if (cppxls::xls::worksheet_row_count(*res) != 2 ||
      cppxls::xls::worksheet_col_count(*res) != 2) {
    std::println("dims wrong: {}x{}",
                 cppxls::xls::worksheet_row_count(*res),
                 cppxls::xls::worksheet_col_count(*res));
    return 1;
  }
  const cppxls::xls::Cell* p_a1{sheet_cell(*res, 0, 0)};
  const cppxls::xls::Cell* p_b1{sheet_cell(*res, 0, 1)};
  const cppxls::xls::Cell* p_a2{sheet_cell(*res, 1, 0)};
  if (p_a1 == nullptr || p_b1 == nullptr || p_a2 == nullptr) {
    return 1;
  }
  if (p_a1->e_id != cppxls::xls::Record::kNumber || p_a1->fp8_value != 42.5 ||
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
  const cppxls::xls::Workbook wb{open_xlsx_wb(make_xlsx(spec))};
  if (wb.vec_sst.size() != 2 || wb.vec_sst[1] != "beta") {
    std::println("sst wrong");
    return 1;
  }
  const auto res{cppxls::xls::parse_worksheet(wb, 0)};
  const cppxls::xls::Cell* p_a1{sheet_cell(*res, 0, 0)};
  const cppxls::xls::Cell* p_b1{sheet_cell(*res, 0, 1)};
  if (p_a1 == nullptr || p_b1 == nullptr ||
      p_a1->e_id != cppxls::xls::Record::kLabelSst || p_a1->u4_sst != 0 ||
      p_b1->u4_sst != 1) {
    return 1;
  }
  return cppxls::xls::cell_text(wb, *p_b1).str_value == "beta" ? 0 : 1;
}

auto case_xlsx_sst_rich() -> int {
  XlsxSpec spec;
  spec.str_sst =
      "<si><r><rPr b=\"1\"/><t>AB</t></r><r><t>C&amp;D</t></r></si>"
      "<si><t>plain</t></si>";
  spec.str_sheet1 =
      "<sheetData><row r=\"1\"><c r=\"A1\" t=\"s\"><v>0</v></c></row>"
      "</sheetData>";
  const cppxls::xls::Workbook wb{open_xlsx_wb(make_xlsx(spec))};
  if (wb.vec_sst.size() != 2 || wb.vec_sst[0] != "ABC&D") {
    std::println("rich sst wrong: [{}]",
                 wb.vec_sst.empty() ? "" : wb.vec_sst[0]);
    return 1;
  }
  return 0;
}

auto case_xlsx_inline() -> int {
  XlsxSpec spec;
  spec.str_sheet1 =
      "<sheetData><row r=\"3\"><c r=\"C3\" t=\"inlineStr\">"
      "<is><t>hi &lt;there&gt;</t></is></c></row></sheetData>";
  const cppxls::xls::Workbook wb{open_xlsx_wb(make_xlsx(spec))};
  const auto res{cppxls::xls::parse_worksheet(wb, 0)};
  const cppxls::xls::Cell* p_c3{sheet_cell(*res, 2, 2)};
  if (p_c3 == nullptr || p_c3->e_id != cppxls::xls::Record::kLabel ||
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
  const cppxls::xls::Workbook wb{open_xlsx_wb(make_xlsx(spec))};
  const auto res{cppxls::xls::parse_worksheet(wb, 0)};
  const cppxls::xls::Cell* p_a1{sheet_cell(*res, 0, 0)};
  const cppxls::xls::Cell* p_b1{sheet_cell(*res, 0, 1)};
  const cppxls::xls::Cell* p_c1{sheet_cell(*res, 0, 2)};
  const cppxls::xls::Cell* p_d1{sheet_cell(*res, 0, 3)};
  if (p_a1 == nullptr || !p_a1->b_bool || p_a1->fp8_value != 1.0) {
    return 1;
  }
  if (p_b1 == nullptr || !p_b1->b_bool || p_b1->fp8_value != 0.0) {
    return 1;
  }
  if (p_c1 == nullptr || !p_c1->b_err || p_c1->u1_errcode != 0x07) {
    return 1;
  }
  if (p_d1 == nullptr || !p_d1->b_err || p_d1->u1_errcode != 0xFF) {
    return 1;
  }
  return cppxls::xls::cell_text(wb, *p_a1).str_value == "true" &&
                 cppxls::xls::cell_text(wb, *p_c1).str_value == "#ERR"
             ? 0
             : 1;
}

auto case_xlsx_formula_text() -> int {
  XlsxSpec spec;
  spec.str_sheet1 =
      "<sheetData><row r=\"1\"><c r=\"A1\">"
      "<f>=B1+1</f><v>3</v></c></row></sheetData>";
  const cppxls::xls::Workbook wb{open_xlsx_wb(make_xlsx(spec))};
  const auto res{cppxls::xls::parse_worksheet(wb, 0)};
  const cppxls::xls::Cell* p_a1{sheet_cell(*res, 0, 0)};
  if (p_a1 == nullptr || p_a1->e_id != cppxls::xls::Record::kFormula ||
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
  const cppxls::xls::Workbook wb{open_xlsx_wb(make_xlsx(spec))};
  const auto res{cppxls::xls::parse_worksheet(wb, 0)};
  const cppxls::xls::Cell* p_a1{sheet_cell(*res, 0, 0)};
  const cppxls::xls::Cell* p_a2{sheet_cell(*res, 1, 0)};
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
  const cppxls::xls::Workbook wb{open_xlsx_wb(make_xlsx(spec))};
  const auto res{cppxls::xls::parse_worksheet(wb, 0)};
  const cppxls::xls::Cell* p_a1{sheet_cell(*res, 0, 0)};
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
  const cppxls::xls::Workbook wb{open_xlsx_wb(make_xlsx(spec))};
  const auto res{cppxls::xls::parse_worksheet(wb, 0)};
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
  const cppxls::xls::Workbook wb{open_xlsx_wb(make_xlsx(spec))};
  const auto res{cppxls::xls::parse_worksheet(wb, 0)};
  if (res->vec_rows.size() != 1048576) {
    std::println("rows {}", res->vec_rows.size());
    return 1;
  }
  const cppxls::xls::Cell* p_a{sheet_cell(*res, 1048575, 0)};
  return p_a != nullptr && p_a->fp8_value == 7.0 ? 0 : 1;
}

auto case_xlsx_col_xfd() -> int {
  XlsxSpec spec;
  spec.str_sheet1 =
      "<sheetData><row r=\"1\"><c r=\"XFD1\"><v>1</v></c></row></sheetData>";
  const cppxls::xls::Workbook wb{open_xlsx_wb(make_xlsx(spec))};
  const auto res{cppxls::xls::parse_worksheet(wb, 0)};
  return sheet_cell(*res, 0, 16383) != nullptr ? 0 : 1;
}

auto case_xlsx_hidden() -> int {
  XlsxSpec spec;
  spec.str_sheet2 =
      "<sheetData><row r=\"1\"><c r=\"A1\"><v>1</v></c></row></sheetData>";
  spec.str_state2 = "hidden";
  const cppxls::xls::Workbook wb{open_xlsx_wb(make_xlsx(spec))};
  if (wb.vec_sheets.size() != 2 || wb.vec_sheets[1].u1_visibility != 1 ||
      wb.vec_sheets[0].u1_visibility != 0) {
    return 1;
  }
  return 0;
}

auto case_xlsx_active_tab() -> int {
  XlsxSpec spec;
  spec.str_sheet2 = "<sheetData/>";
  spec.opt_active = 1;
  const cppxls::xls::Workbook wb{open_xlsx_wb(make_xlsx(spec))};
  return wb.u2_active_sheet == 1 &&
                 wb.vec_sheets[1].u1_type == 0
             ? 0
             : 1;
}

auto case_xlsx_date1904() -> int {
  XlsxSpec spec;
  spec.b_1904 = true;
  const cppxls::xls::Workbook wb{open_xlsx_wb(make_xlsx(spec))};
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
  const cppxls::xls::Workbook wb{open_xlsx_wb(make_xlsx(spec))};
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
  if ((wb.vec_fonts[1].u2_attr & 0x0012) != 0x0012 ||
      wb.vec_fonts[1].u1_underline != 2 ||
      wb.vec_fonts[1].u2_height != 280) {
    std::println("font1 wrong {:x} {} {}", wb.vec_fonts[1].u2_attr,
                 wb.vec_fonts[1].u1_underline, wb.vec_fonts[1].u2_height);
    return 1;
  }
  const auto res{cppxls::xls::parse_worksheet(wb, 0)};
  const cppxls::xls::Cell* p_a1{sheet_cell(*res, 0, 0)};
  const cppxls::xls::FontInfo* p_font{cppxls::xls::cell_font(wb, *p_a1)};
  if (p_a1 == nullptr || p_a1->u2_xf != 1) {
    return 1;
  }
  return p_font != nullptr && p_font->str_name == "Calibri" ? 0 : 1;
}

auto case_xlsx_empty() -> int {
  XlsxSpec spec;
  spec.str_sheet1 = "<sheetData/>";
  const cppxls::xls::Workbook wb{open_xlsx_wb(make_xlsx(spec))};
  const auto res{cppxls::xls::parse_worksheet(wb, 0)};
  return res->b_empty && cppxls::xls::worksheet_row_count(*res) == 0 &&
                 cppxls::xls::worksheet_col_count(*res) == 0
             ? 0
             : 1;
}

auto case_xlsx_bad_xml() -> int {
  XlsxSpec spec;
  spec.str_sheet1 = "<sheetData><row r=\"1\"";
  const auto res{cppxls::xlsx::open_xlsx_owned(
      make_xlsx(spec), cppxls::xls::OpenMode::eFull, {})};
  if (res) {
    const auto res_ws{cppxls::xls::parse_worksheet(*res, 0)};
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
      make_xlsx(spec), cppxls::xls::OpenMode::eFull, "pw")};
  return !res &&
                 res.error().u1_code ==
                     cppxls::core::ErrorCode::kUnsupportedEncryption
             ? 0
             : 1;
}

auto case_xlsx_relup() -> int {
  XlsxSpec spec;
  spec.str_target1 = "worksheets/../worksheets/sheet1.xml";
  const cppxls::xls::Workbook wb{open_xlsx_wb(make_xlsx(spec))};
  const auto res{cppxls::xls::parse_worksheet(wb, 0)};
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
    std::from_chars(str_pair.data(), str_pair.data() + 2, u1_v, 16);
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

auto t_sha(int i_kind, std::span<const std::byte> sp_a,
           std::span<const std::byte> sp_b = {}) -> std::vector<std::byte> {
  std::vector<std::byte> vec_out(i_kind == 64 ? 32 : (i_kind == 51 ? 20 : 64));
  if (i_kind == 51) {
    void* p_h{cppxls::core::botanc::sha1_new()};
    cppxls::core::botanc::sha1_update(
        p_h, reinterpret_cast<const std::uint8_t*>(sp_a.data()), sp_a.size());
    if (!sp_b.empty()) {
      cppxls::core::botanc::sha1_update(
          p_h, reinterpret_cast<const std::uint8_t*>(sp_b.data()), sp_b.size());
    }
    cppxls::core::botanc::sha1_final(
        p_h, reinterpret_cast<std::uint8_t*>(vec_out.data()));
    cppxls::core::botanc::sha1_free(p_h);
  } else if (i_kind == 64) {
    void* p_h{cppxls::core::botanc::sha256_new()};
    cppxls::core::botanc::sha256_update(
        p_h, reinterpret_cast<const std::uint8_t*>(sp_a.data()), sp_a.size());
    if (!sp_b.empty()) {
      cppxls::core::botanc::sha256_update(
          p_h, reinterpret_cast<const std::uint8_t*>(sp_b.data()), sp_b.size());
    }
    cppxls::core::botanc::sha256_final(
        p_h, reinterpret_cast<std::uint8_t*>(vec_out.data()));
    cppxls::core::botanc::sha256_free(p_h);
  } else {
    void* p_h{cppxls::core::botanc::sha512_new()};
    cppxls::core::botanc::sha512_update(
        p_h, reinterpret_cast<const std::uint8_t*>(sp_a.data()), sp_a.size());
    if (!sp_b.empty()) {
      cppxls::core::botanc::sha512_update(
          p_h, reinterpret_cast<const std::uint8_t*>(sp_b.data()), sp_b.size());
    }
    cppxls::core::botanc::sha512_final(
        p_h, reinterpret_cast<std::uint8_t*>(vec_out.data()));
    cppxls::core::botanc::sha512_free(p_h);
  }
  return vec_out;
}

auto t_ecb(bool b_enc, std::span<const std::byte> sp_key,
           std::span<const std::byte> sp_in) -> std::vector<std::byte> {
  void* p_a{cppxls::core::botanc::aes_new(
      reinterpret_cast<const std::uint8_t*>(sp_key.data()), sp_key.size())};
  std::vector<std::byte> vec_out(sp_in.size());
  if (b_enc) {
    cppxls::core::botanc::aes_ecb_enc(
        p_a, reinterpret_cast<const std::uint8_t*>(sp_in.data()),
        reinterpret_cast<std::uint8_t*>(vec_out.data()), sp_in.size() / 16);
  } else {
    cppxls::core::botanc::aes_ecb_dec(
        p_a, reinterpret_cast<const std::uint8_t*>(sp_in.data()),
        reinterpret_cast<std::uint8_t*>(vec_out.data()), sp_in.size() / 16);
  }
  cppxls::core::botanc::aes_free(p_a);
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
  std::vector<std::byte> vec_h{t_sha(512, sp_salt, sp_pw)};
  for (std::uint32_t u4_i{0}; u4_i < u4_spin; ++u4_i) {
    vec_h = t_sha(512, t_u32b(u4_i), vec_h);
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
      t_sha(512, vec_h, std::span<const std::byte>{kt_blk_ver_in})};
  const std::vector<std::byte> vec_k2{
      t_sha(512, vec_h, std::span<const std::byte>{kt_blk_ver_val})};
  const std::vector<std::byte> vec_k3{
      t_sha(512, vec_h, std::span<const std::byte>{kt_blk_key_val})};
  const std::vector<std::byte> vec_enc_in{
      t_cbc_enc(std::span<const std::byte>{vec_k1.data(), 32}, vec_pw_salt,
                vec_ver_in)};
  const std::vector<std::byte> vec_enc_val{t_cbc_enc(
      std::span<const std::byte>{vec_k2.data(), 32}, vec_pw_salt,
      t_sha(512, vec_ver_in))};
  const std::vector<std::byte> vec_enc_key{t_cbc_enc(
      std::span<const std::byte>{vec_k3.data(), 32}, vec_pw_salt, vec_secret)};

  ByteBuilder pkg;
  for (std::size_t st_i{0}; st_i < 8; ++st_i) {
    pkg.u1(static_cast<std::uint8_t>(
        (static_cast<std::uint64_t>(sp_zip.size()) >> (8 * st_i)) & 0xFF));
  }
  for (std::size_t st_off{0}; st_off < sp_zip.size(); st_off += 4096) {
    const std::vector<std::byte> vec_iv{t_sha(
        512, vec_key_salt, t_u32b(static_cast<std::uint32_t>(st_off / 4096)))};
    // 非 32 字节 secret 变体在包体解密前即被库拒绝，此处密钥切片仅为
    // 构造合法 AES 密钥
    pkg.raw(t_cbc_enc(
        std::span<const std::byte>{
            vec_secret.data(), std::min<std::size_t>(vec_secret.size(), 32)},
        std::span<const std::byte>{vec_iv.data(), 16},
        sp_zip.subspan(
            st_off, std::min<std::size_t>(4096, sp_zip.size() - st_off))));
  }
  while (pkg.vec.size() < 4200) {
    pkg.u1(0);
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
      std::to_string(u4_spin) +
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
      "EncryptionInfo", vec_info, "EncryptedPackage", pkg.take());
}

auto t_std_ole(std::span<const std::byte> sp_zip, std::string_view str_pw)
    -> std::vector<std::byte> {
  const std::vector<std::byte> vec_salt{
      t_hex("505152535455565758595a5b5c5d5e5f")};
  const std::vector<std::byte> vec_ver{t_hex(
      "606162636465666768696a6b6c6d6e6f")};
  const auto res_key{cppxls::core::ooxml_standard_key(vec_salt, 128, str_pw)};
  const std::vector<std::byte> vec_key{*res_key};
  const std::vector<std::byte> vec_enc_ver{t_ecb(true, vec_key, vec_ver)};
  std::vector<std::byte> vec_hash{t_sha(51, vec_ver)};
  vec_hash.resize(32, std::byte{0});
  const std::vector<std::byte> vec_enc_hash{t_ecb(true, vec_key, vec_hash)};

  ByteBuilder pkg;
  pkg.u4(static_cast<std::uint32_t>(sp_zip.size())).u4(0);
  std::vector<std::byte> vec_pad_zip{sp_zip.begin(), sp_zip.end()};
  while (vec_pad_zip.size() % 16 != 0) {
    vec_pad_zip.push_back(std::byte{0});
  }
  pkg.raw(t_ecb(true, vec_key, vec_pad_zip));
  while (pkg.vec.size() < 4200) {
    pkg.u1(0);
  }

  ByteBuilder info;
  info.u2(3).u2(2).u4(0x24).u4(0).u4(0x660E).u4(0x8004).u4(128).u4(0x18).u4(0).u4(0);
  info.u2('A').u2(0);
  info.u4(16).raw(vec_salt).raw(vec_enc_ver).u4(20).raw(vec_enc_hash);
  while (info.vec.size() < 4200) {
    info.u1(0);
  }
  return cppxls::test::make_ole2(
      "EncryptionInfo", info.take(), "EncryptedPackage", pkg.take());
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
      std::vector<std::byte>{vec_ole}, cppxls::xls::OpenMode::eFull, "pw1")};
  if (!res) {
    std::println("agile open failed: {}", res.error().str_message);
    return 1;
  }
  if (!res->b_xlsx || res->vec_sheets.size() != 1) {
    return 1;
  }
  const auto res_ws{cppxls::xls::parse_worksheet(*res, 0)};
  const cppxls::xls::Cell* p_a1{sheet_cell(*res_ws, 0, 0)};
  const cppxls::xls::Cell* p_b1{sheet_cell(*res_ws, 0, 1)};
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
      std::vector<std::byte>{vec_ole}, cppxls::xls::OpenMode::eFull, "nope")};
  return !res && res.error().u1_code == cppxls::core::ErrorCode::kWrongPassword
             ? 0
             : 1;
}

auto case_xlsx_agile_no_pw() -> int {
  XlsxSpec spec;
  const std::vector<std::byte> vec_ole{t_agile_ole(make_xlsx(spec), "pw1", 64)};
  const auto res{cppxls::xlsx::open_xlsx_owned(
      std::vector<std::byte>{vec_ole}, cppxls::xls::OpenMode::eFull, "")};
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
  const std::vector<std::byte> vec_ole{t_std_ole(make_xlsx(spec), "pw2")};
  const auto res{cppxls::xlsx::open_xlsx_owned(
      std::vector<std::byte>{vec_ole}, cppxls::xls::OpenMode::eFull, "pw2")};
  if (!res) {
    std::println("std open failed: {}", res.error().str_message);
    return 1;
  }
  const auto res_ws{cppxls::xls::parse_worksheet(*res, 0)};
  const cppxls::xls::Cell* p_c2{sheet_cell(*res_ws, 1, 2)};
  return p_c2 != nullptr && p_c2->fp8_value == -1.5 ? 0 : 1;
}

auto case_xlsx_enc_bad_version() -> int {
  ByteBuilder info;
  info.u2(4).u2(3).u4(0);
  std::vector<std::byte> vec_info{info.take()};
  vec_info.resize(4200, std::byte{0});
  const std::vector<std::byte> vec_pkg(4200, std::byte{0});
  const std::vector<std::byte> vec_ole{cppxls::test::make_ole2(
      "EncryptionInfo", vec_info, "EncryptedPackage", vec_pkg)};
  const auto res{cppxls::xlsx::open_xlsx_owned(
      std::vector<std::byte>{vec_ole}, cppxls::xls::OpenMode::eFull, "pw")};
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
      (*c1)->e_id != cppxls::xls::Record::kNumber ||
      (*c1)->fp8_value != 1.0) {
    return 1;
  }
  if (!c2 || (*c2)->u4_col != 2 || (*c2)->fp8_value != 3.0) {
    return 1;
  }
  if (!c3 || (*c3)->u4_row != 1 || (*c3)->u4_col != 0 ||
      (*c3)->fp8_value != 10.0) {
    return 1;
  }
  if (!c4 || (*c4)->u4_col != 1 || (*c4)->fp8_value != 11.0) {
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
  cppxls::xlsx::SeqStream& stream{*res};
  (void)cppxls::xlsx::seq_sheet_next(stream);
  const auto c1{cppxls::xlsx::seq_cell_next(stream)};
  if (!c1 || (*c1)->str_text != "alpha" ||
      (*c1)->e_id != cppxls::xls::Record::kLabelSst) {
    std::println("sst cell wrong");
    return 1;
  }
  const auto c2{cppxls::xlsx::seq_cell_next(stream)};
  if (!c2 || (*c2)->str_text != "inl") {
    return 1;
  }
  const auto c3{cppxls::xlsx::seq_cell_next(stream)};
  if (!c3 || !(*c3)->b_bool || (*c3)->fp8_value != 1.0) {
    return 1;
  }
  const auto c4{cppxls::xlsx::seq_cell_next(stream)};
  if (!c4 || !(*c4)->b_err || (*c4)->u1_errcode != 0x07) {
    return 1;
  }
  const auto c5{cppxls::xlsx::seq_cell_next(stream)};
  if (!c5 || (*c5)->str_formula != "A1*2" ||
      (*c5)->e_id != cppxls::xls::Record::kFormula ||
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
  cppxls::xlsx::SeqStream& stream{*res};
  const auto res_s1{cppxls::xlsx::seq_sheet_next(stream)};
  if (!res_s1 || !*res_s1 || **res_s1 != "Sheet1") {
    return 1;
  }
  const auto c1{cppxls::xlsx::seq_cell_next(stream)};
  if (!c1 || (*c1)->fp8_value != 1.0) {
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
  if (!c2 || (*c2)->u4_col != 1 || (*c2)->fp8_value != 2.0) {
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
  (void)cppxls::xlsx::seq_sheet_next(stream);
  const auto c1{cppxls::xlsx::seq_cell_next(stream)};
  if (!c1 || (*c1)->u4_row != 3 || (*c1)->u4_col != 3 ||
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
  const cppxls::xls::Workbook wb{open_xlsx_wb(make_xlsx(spec))};
  const auto res{cppxls::xls::parse_worksheet(wb, 0)};
  const cppxls::xls::Cell* p_a1{sheet_cell(*res, 0, 0)};
  const cppxls::xls::Cell* p_b1{sheet_cell(*res, 0, 1)};
  if (p_a1 == nullptr || p_b1 == nullptr) {
    return 1;
  }
  if (res->vec_rows[0].vec_cells.size() != 2) {
    std::println("dup cells not deduped: {}",
                 res->vec_rows[0].vec_cells.size());
    return 1;
  }
  return p_a1->fp8_value == 7.5 && p_a1->e_id == cppxls::xls::Record::kNumber
             ? 0
             : 1;
}

auto ro_open(const std::vector<std::byte>& vec_data) -> cppxls::ro::Reader {
  auto res{cppxls::ro::Reader::open_buffer(vec_data)};
  if (!res) {
    std::println("ro open failed: {}", res.error().str_message);
    std::exit(1);
  }
  return std::move(*res);
}

auto ro_read(const cppxls::ro::Reader& rd, std::size_t st_idx,
             const cppxls::ro::ReadOpts& opts) -> cppxls::ro::SheetGrid {
  auto res{rd.read(st_idx, opts)};
  if (!res) {
    std::println("ro read failed: {}", res.error().str_message);
    std::exit(1);
  }
  return std::move(*res);
}

auto ro_cat(std::vector<std::vector<std::byte>> vec_parts)
    -> std::vector<std::byte> {
  std::vector<std::byte> vec_out;
  for (std::vector<std::byte>& vec_p : vec_parts) {
    vec_out.insert(vec_out.end(), vec_p.begin(), vec_p.end());
  }
  return vec_out;
}

auto ro_globals(std::vector<std::vector<std::byte>> vec_mid,
                std::vector<std::byte> vec_sheet) -> std::vector<std::byte> {
  std::size_t st_mid{0};
  for (const std::vector<std::byte>& vec_rec : vec_mid) {
    st_mid += vec_rec.size();
  }
  const std::uint32_t ku4_pos{static_cast<std::uint32_t>(
      bof_globals().size() + 13 + st_mid + 4 + (kStPad + 4))};
  vec_mid.insert(vec_mid.begin(), boundsheet(ku4_pos));
  vec_mid.insert(vec_mid.begin(), bof_globals());
  vec_mid.push_back(eof_rec());
  vec_mid.push_back(pad_rec(kStPad));
  vec_mid.push_back(bof_sheet());
  vec_mid.push_back(std::move(vec_sheet));
  vec_mid.push_back(eof_rec());
  return make_ole(ro_cat(std::move(vec_mid)), default_spec());
}

auto ro_format(std::uint16_t u2_id, std::string_view str_code)
    -> std::vector<std::byte> {
  ByteBuilder bb;
  bb.u2(u2_id)
      .u2(static_cast<std::uint16_t>(str_code.size()))
      .u1(0)
      .raw(str_code);
  return rec(0x041E, bb.take());
}

auto ro_xf(std::uint16_t u2_ifmt) -> std::vector<std::byte> {
  ByteBuilder bb;
  bb.u2(0).u2(u2_ifmt);
  return rec(0x00E0, bb.take());
}

auto ro_number(std::uint16_t u2_row, std::uint16_t u2_col, std::uint16_t u2_xf,
               double fp8_v) -> std::vector<std::byte> {
  ByteBuilder bb;
  bb.u2(u2_row).u2(u2_col).u2(u2_xf).f8(fp8_v);
  return rec(0x0203, bb.take());
}

auto ro_boolerr(std::uint16_t u2_row, std::uint16_t u2_col,
                std::uint16_t u2_xf, std::uint8_t u1_val, std::uint8_t u1_err)
    -> std::vector<std::byte> {
  ByteBuilder bb;
  bb.u2(u2_row).u2(u2_col).u2(u2_xf).u1(u1_val).u1(u1_err);
  return rec(0x0205, bb.take());
}

auto ro_date_eq(const cppxls::ro::CellValue& val, std::uint16_t u2_year,
                std::uint8_t u1_month, std::uint8_t u1_day) -> bool {
  const auto* p{std::get_if<cppxls::ro::DateVal>(&val)};
  return p != nullptr && p->u2_year == u2_year && p->u1_month == u1_month &&
         p->u1_day == u1_day;
}

auto ro_time_eq(const cppxls::ro::CellValue& val, std::uint8_t u1_hour,
                std::uint8_t u1_minute, std::uint8_t u1_second,
                std::uint32_t u4_ms) -> bool {
  const auto* p{std::get_if<cppxls::ro::TimeVal>(&val)};
  return p != nullptr && p->u1_hour == u1_hour && p->u1_minute == u1_minute &&
         p->u1_second == u1_second && p->u4_ms == u4_ms;
}

auto case_ro_value_units() -> int {
  using cppxls::ro::NumInfo;
  using cppxls::ro::NumKind;
  if (!ro_date_eq(cppxls::ro::number_value(45000.0, NumInfo{.e_kind = NumKind::eDate}), 2023, 3, 15)) {
    std::println("serial 45000 wrong");
    return 1;
  }
  if (!ro_date_eq(cppxls::ro::number_value(1.0, NumInfo{.e_kind = NumKind::eDate}), 1900, 1, 1) ||
      !ro_date_eq(cppxls::ro::number_value(59.0, NumInfo{.e_kind = NumKind::eDate}), 1900, 2, 28) ||
      !ro_date_eq(cppxls::ro::number_value(61.0, NumInfo{.e_kind = NumKind::eDate}), 1900, 3, 1)) {
    std::println("1900 anchors wrong");
    return 1;
  }
  if (cppxls::ro::number_value(60.0, NumInfo{.e_kind = NumKind::eDate}).index() != 3) {
    std::println("fake leap day not falling back to double");
    return 1;
  }
  if (!ro_date_eq(cppxls::ro::number_value(1.0, NumInfo{.e_kind = NumKind::eDate, .b_1904 = true}), 1904, 1, 2)) {
    std::println("1904 anchor wrong");
    return 1;
  }
  if (!ro_time_eq(cppxls::ro::number_value(0.5, NumInfo{.e_kind = NumKind::eDate}), 12, 0, 0, 0) ||
      !ro_time_eq(cppxls::ro::number_value(0.0, NumInfo{.e_kind = NumKind::eDate}), 0, 0, 0, 0) ||
      !ro_time_eq(cppxls::ro::number_value(0.999999999, NumInfo{.e_kind = NumKind::eDate}), 23, 59, 59, 999)) {
    std::println("time anchors wrong");
    return 1;
  }
  const auto val_dt{
      cppxls::ro::number_value(45000.75, NumInfo{.e_kind = NumKind::eDate})};
  const auto* p_dt{std::get_if<cppxls::ro::DateTimeVal>(&val_dt)};
  if (p_dt == nullptr || p_dt->date.u2_year != 2023 || p_dt->date.u1_month != 3 ||
      p_dt->date.u1_day != 15 || p_dt->time.u1_hour != 18) {
    std::println("datetime anchor wrong");
    return 1;
  }
  const auto val_dur{
      cppxls::ro::number_value(1.5, NumInfo{.e_kind = NumKind::eDuration})};
  const auto* p_dur{std::get_if<cppxls::ro::DurationVal>(&val_dur)};
  if (p_dur == nullptr || p_dur->b_neg || p_dur->u4_days != 1 ||
      p_dur->u1_hour != 12) {
    std::println("duration anchor wrong");
    return 1;
  }
  const auto val_neg{
      cppxls::ro::number_value(-0.25, NumInfo{.e_kind = NumKind::eDuration})};
  const auto* p_neg{std::get_if<cppxls::ro::DurationVal>(&val_neg)};
  if (p_neg == nullptr || !p_neg->b_neg || p_neg->u4_days != 0 ||
      p_neg->u1_hour != 6) {
    std::println("negative duration wrong");
    return 1;
  }
  if (!std::holds_alternative<std::int64_t>(
          cppxls::ro::number_value(3.0, NumInfo{})) ||
      !std::holds_alternative<std::int64_t>(
          cppxls::ro::number_value(-3.0, NumInfo{})) ||
      !std::holds_alternative<double>(
          cppxls::ro::number_value(2.5, NumInfo{}))) {
    std::println("int/double split wrong");
    return 1;
  }
  if (!cppxls::ro::is_date_format("dd/mm/yyyy") ||
      !cppxls::ro::is_date_format("[$-409]m/d/yy h:mm") ||
      !cppxls::ro::is_date_format("h:mm") ||
      cppxls::ro::is_date_format("0.00") ||
      cppxls::ro::is_date_format("General") ||
      cppxls::ro::is_date_format("0.00%") ||
      cppxls::ro::is_date_format("\"day\"0.00") ||
      cppxls::ro::is_date_format("\\d0.00")) {
    std::println("date format heuristic wrong");
    return 1;
  }
  if (!cppxls::ro::is_duration_format("[h]:mm:ss") ||
      !cppxls::ro::is_duration_format("[mm]") ||
      !cppxls::ro::is_duration_format("[ss].00") ||
      cppxls::ro::is_duration_format("hh:mm") ||
      cppxls::ro::is_duration_format("[Red]0.00") ||
      cppxls::ro::is_duration_format("[$-409]0.00")) {
    std::println("duration format heuristic wrong");
    return 1;
  }
  if (!cppxls::ro::builtin_date_format(14) ||
      !cppxls::ro::builtin_date_format(22) ||
      !cppxls::ro::builtin_date_format(58) ||
      cppxls::ro::builtin_date_format(13) ||
      cppxls::ro::builtin_date_format(23) ||
      cppxls::ro::builtin_date_format(164)) {
    std::println("builtin ids wrong");
    return 1;
  }
  if (cppxls::ro::err_from_code(0x17) != cppxls::ro::CellErr::eRef ||
      cppxls::ro::err_from_code(0x1D) != cppxls::ro::CellErr::eName ||
      cppxls::ro::err_from_code(0x24) != cppxls::ro::CellErr::eNum ||
      cppxls::ro::err_from_code(0x2A) != cppxls::ro::CellErr::eNa ||
      cppxls::ro::err_text(cppxls::ro::CellErr::eName) != "#NAME?" ||
      cppxls::ro::err_from_text("#NUM!") != cppxls::ro::CellErr::eNum ||
      cppxls::ro::err_from_text("#BOGUS!").has_value()) {
    std::println("error mapping wrong");
    return 1;
  }
  return 0;
}

auto case_ro_autodetect() -> int {
  const std::vector<std::byte> vec_xls{
      ro_globals({}, join({ro_number(0, 0, 0, 1.0)}))};
  cppxls::ro::Reader rd_xls{ro_open(vec_xls)};
  if (rd_xls.b_xlsx() || rd_xls.sheet_count() != 1 ||
      rd_xls.sheet_names().size() != 1 || rd_xls.sheet_names()[0] != "S") {
    std::println("xls sniff wrong");
    return 1;
  }
  const std::vector<std::byte> vec_xlsx{make_xlsx(XlsxSpec{})};
  cppxls::ro::Reader rd_xlsx{ro_open(vec_xlsx)};
  if (!rd_xlsx.b_xlsx() || rd_xlsx.sheet_names().size() != 1 ||
      rd_xlsx.sheet_names()[0] != "Sheet1") {
    std::println("xlsx sniff wrong");
    return 1;
  }
  const std::vector<std::byte> vec_garbage(16, std::byte{0});
  const auto res_bad{cppxls::ro::Reader::open_buffer(vec_garbage)};
  if (res_bad ||
      res_bad.error().u1_code != cppxls::core::ErrorCode::kBadFormat) {
    std::println("garbage not rejected");
    return 1;
  }
  return 0;
}

auto case_ro_value_types() -> int {
  XlsxSpec spec;
  spec.str_sst = "<si><t>Alpha</t></si>";
  spec.str_sheet1 =
      "<sheetData><row r=\"1\">"
      "<c r=\"A1\"><v>3</v></c>"
      "<c r=\"B1\"><v>2.5</v></c>"
      "<c r=\"C1\" t=\"s\"><v>0</v></c>"
      "<c r=\"D1\" t=\"inlineStr\"><is><t>Inl</t></is></c>"
      "<c r=\"E1\" t=\"b\"><v>1</v></c>"
      "<c r=\"F1\" t=\"e\"><v>#DIV/0!</v></c>"
      "</row>"
      "<row r=\"2\"><c r=\"A2\"><f>A1+1</f><v>4</v></c></row>"
      "</sheetData>";
  const cppxls::ro::SheetGrid grid{
      ro_read(ro_open(make_xlsx(spec)), 0, cppxls::ro::ReadOpts{})};
  if (grid.height() != 2 || grid.width() != 6 || grid.u4_r0 != 0 ||
      grid.u4_c0 != 0 || grid.u4_r1 != 1 || grid.u4_c1 != 5) {
    std::println("xlsx grid shape {}x{}", grid.height(), grid.width());
    return 1;
  }
  if (!std::holds_alternative<std::int64_t>(grid.cell(0, 0)) ||
      std::get<std::int64_t>(grid.cell(0, 0)) != 3 ||
      !std::holds_alternative<double>(grid.cell(0, 1)) ||
      std::get<double>(grid.cell(0, 1)) != 2.5 ||
      !std::holds_alternative<std::string>(grid.cell(0, 2)) ||
      std::get<std::string>(grid.cell(0, 2)) != "Alpha" ||
      std::get<std::string>(grid.cell(0, 3)) != "Inl" ||
      !std::holds_alternative<bool>(grid.cell(0, 4)) ||
      !std::get<bool>(grid.cell(0, 4)) ||
      grid.cell(0, 5) != cppxls::ro::CellValue{cppxls::ro::CellErr::eDiv0} ||
      !std::holds_alternative<std::int64_t>(grid.cell(1, 0)) ||
      std::get<std::int64_t>(grid.cell(1, 0)) != 4) {
    std::println("xlsx value types wrong");
    return 1;
  }
  ByteBuilder sst;
  sst.u4(1).u4(1).u2(3).u1(0).raw("AAA");
  ByteBuilder rk;
  rk.u2(0).u2(1).u2(0).u4(0x40040000);
  ByteBuilder labelsst;
  labelsst.u2(0).u2(2).u2(0).u4(0);
  const std::vector<std::byte> vec_xls{ro_globals(
      {rec(0x00FC, sst.take())},
      join({ro_number(0, 0, 0, 3.0), rec(0x027E, rk.take()),
            rec(0x00FD, labelsst.take()), ro_boolerr(0, 3, 0, 1, 0),
            ro_boolerr(0, 4, 0, 0x07, 1), ro_number(1, 0, 0, 2.5)}))};
  const cppxls::ro::SheetGrid grid2{
      ro_read(ro_open(vec_xls), 0, cppxls::ro::ReadOpts{})};
  if (grid2.height() != 2 || grid2.width() != 5) {
    std::println("xls grid shape {}x{}", grid2.height(), grid2.width());
    return 1;
  }
  if (!std::holds_alternative<std::int64_t>(grid2.cell(0, 0)) ||
      std::get<std::int64_t>(grid2.cell(0, 0)) != 3 ||
      !std::holds_alternative<double>(grid2.cell(0, 1)) ||
      std::get<double>(grid2.cell(0, 1)) != 2.5 ||
      std::get<std::string>(grid2.cell(0, 2)) != "AAA" ||
      !std::get<bool>(grid2.cell(0, 3)) ||
      grid2.cell(0, 4) != cppxls::ro::CellValue{cppxls::ro::CellErr::eDiv0} ||
      !std::holds_alternative<double>(grid2.cell(1, 0))) {
    std::println("xls value types wrong");
    return 1;
  }
  return 0;
}

auto case_ro_dates_builtin() -> int {
  const std::vector<std::byte> vec_xls{ro_globals(
      {ro_xf(14), ro_xf(0)},
      join({ro_number(0, 0, 0, 45000.0), ro_number(0, 1, 0, 45000.75),
            ro_number(0, 2, 1, 45000.0)}))};
  const cppxls::ro::SheetGrid grid{
      ro_read(ro_open(vec_xls), 0, cppxls::ro::ReadOpts{})};
  if (!ro_date_eq(grid.cell(0, 0), 2023, 3, 15)) {
    std::println("builtin date wrong");
    return 1;
  }
  const auto* p_dt{std::get_if<cppxls::ro::DateTimeVal>(&grid.cell(0, 1))};
  if (p_dt == nullptr || p_dt->date.u1_day != 15 || p_dt->time.u1_hour != 18) {
    std::println("builtin datetime wrong");
    return 1;
  }
  if (!std::holds_alternative<std::int64_t>(grid.cell(0, 2)) ||
      std::get<std::int64_t>(grid.cell(0, 2)) != 45000) {
    std::println("general format not int");
    return 1;
  }
  XlsxSpec spec;
  spec.str_styles =
      "<cellXfs count=\"2\"><xf numFmtId=\"14\"/><xf numFmtId=\"0\"/></cellXfs>";
  spec.str_sheet1 =
      "<sheetData><row r=\"1\">"
      "<c r=\"A1\" s=\"0\"><v>45000</v></c>"
      "<c r=\"B1\" s=\"1\"><v>45000</v></c>"
      "</row></sheetData>";
  const cppxls::ro::SheetGrid grid2{
      ro_read(ro_open(make_xlsx(spec)), 0, cppxls::ro::ReadOpts{})};
  if (!ro_date_eq(grid2.cell(0, 0), 2023, 3, 15) ||
      !std::holds_alternative<std::int64_t>(grid2.cell(0, 1))) {
    std::println("xlsx builtin date wrong");
    return 1;
  }
  return 0;
}

auto case_ro_dates_custom() -> int {
  const std::vector<std::byte> vec_xls{ro_globals(
      {ro_format(164, "dd/mm/yyyy"), ro_format(165, "[h]:mm:ss"),
       ro_format(166, "0.00"), ro_xf(164), ro_xf(165), ro_xf(166)},
      join({ro_number(0, 0, 0, 1.0), ro_number(0, 1, 1, 1.5),
            ro_number(0, 2, 1, -0.25), ro_number(0, 3, 2, 2.5)}))};
  const cppxls::ro::SheetGrid grid{
      ro_read(ro_open(vec_xls), 0, cppxls::ro::ReadOpts{})};
  if (!ro_date_eq(grid.cell(0, 0), 1900, 1, 1)) {
    std::println("custom date wrong");
    return 1;
  }
  const auto* p_dur{std::get_if<cppxls::ro::DurationVal>(&grid.cell(0, 1))};
  const auto* p_neg{std::get_if<cppxls::ro::DurationVal>(&grid.cell(0, 2))};
  if (p_dur == nullptr || p_dur->u4_days != 1 || p_dur->u1_hour != 12 ||
      p_neg == nullptr || !p_neg->b_neg || p_neg->u1_hour != 6) {
    std::println("custom duration wrong");
    return 1;
  }
  if (!std::holds_alternative<double>(grid.cell(0, 3)) ||
      std::get<double>(grid.cell(0, 3)) != 2.5) {
    std::println("custom numeric wrong");
    return 1;
  }
  XlsxSpec spec;
  spec.str_styles =
      "<numFmts count=\"2\"><numFmt numFmtId=\"164\" formatCode=\"dd/mm/yyyy\"/>"
      "<numFmt numFmtId=\"165\" formatCode=\"[h]:mm:ss\"/></numFmts>"
      "<cellXfs count=\"2\"><xf numFmtId=\"164\"/><xf numFmtId=\"165\"/></cellXfs>";
  spec.str_sheet1 =
      "<sheetData><row r=\"1\">"
      "<c r=\"A1\" s=\"0\"><v>1</v></c>"
      "<c r=\"B1\" s=\"1\"><v>1.5</v></c>"
      "</row></sheetData>";
  const cppxls::ro::SheetGrid grid2{
      ro_read(ro_open(make_xlsx(spec)), 0, cppxls::ro::ReadOpts{})};
  if (!ro_date_eq(grid2.cell(0, 0), 1900, 1, 1)) {
    std::println("xlsx custom date wrong");
    return 1;
  }
  const auto* p_dur2{std::get_if<cppxls::ro::DurationVal>(&grid2.cell(0, 1))};
  if (p_dur2 == nullptr || p_dur2->u4_days != 1 || p_dur2->u1_hour != 12) {
    std::println("xlsx custom duration wrong");
    return 1;
  }
  return 0;
}

auto case_ro_dates_1904() -> int {
  ByteBuilder dm;
  dm.u2(1);
  const std::vector<std::byte> vec_xls{ro_globals(
      {rec(0x0022, dm.take()), ro_xf(14)},
      join({ro_number(0, 0, 0, 1.0), ro_number(0, 1, 0, 0.5)}))};
  const cppxls::ro::SheetGrid grid{
      ro_read(ro_open(vec_xls), 0, cppxls::ro::ReadOpts{})};
  if (!ro_date_eq(grid.cell(0, 0), 1904, 1, 2)) {
    std::println("xls 1904 date wrong");
    return 1;
  }
  if (!ro_time_eq(grid.cell(0, 1), 12, 0, 0, 0)) {
    std::println("xls 1904 time wrong");
    return 1;
  }
  XlsxSpec spec;
  spec.b_1904 = true;
  spec.str_styles = "<cellXfs count=\"1\"><xf numFmtId=\"14\"/></cellXfs>";
  spec.str_sheet1 =
      "<sheetData><row r=\"1\">"
      "<c r=\"A1\" s=\"0\"><v>1</v></c>"
      "<c r=\"B1\" s=\"0\"><v>0.5</v></c>"
      "</row></sheetData>";
  const cppxls::ro::SheetGrid grid2{
      ro_read(ro_open(make_xlsx(spec)), 0, cppxls::ro::ReadOpts{})};
  if (!ro_date_eq(grid2.cell(0, 0), 1904, 1, 2) ||
      !ro_time_eq(grid2.cell(0, 1), 12, 0, 0, 0)) {
    std::println("xlsx 1904 wrong");
    return 1;
  }
  return 0;
}

auto case_ro_dates_time() -> int {
  const std::vector<std::byte> vec_xls{ro_globals(
      {ro_format(164, "hh:mm:ss"), ro_format(165, "dd/mm/yyyy"), ro_xf(164),
       ro_xf(165)},
      join({ro_number(0, 0, 0, 0.5), ro_number(0, 1, 0, 0.0),
            ro_number(0, 2, 0, 0.999999999), ro_number(0, 3, 1, 59.0),
            ro_number(0, 4, 1, 60.0), ro_number(0, 5, 1, 61.0)}))};
  const cppxls::ro::SheetGrid grid{
      ro_read(ro_open(vec_xls), 0, cppxls::ro::ReadOpts{})};
  if (!ro_time_eq(grid.cell(0, 0), 12, 0, 0, 0) ||
      !ro_time_eq(grid.cell(0, 1), 0, 0, 0, 0) ||
      !ro_time_eq(grid.cell(0, 2), 23, 59, 59, 999)) {
    std::println("time values wrong");
    return 1;
  }
  if (!ro_date_eq(grid.cell(0, 3), 1900, 2, 28) ||
      !std::holds_alternative<double>(grid.cell(0, 4)) ||
      std::get<double>(grid.cell(0, 4)) != 60.0 ||
      !ro_date_eq(grid.cell(0, 5), 1900, 3, 1)) {
    std::println("fake leap window wrong");
    return 1;
  }
  return 0;
}

auto case_ro_skip_empty() -> int {
  XlsxSpec spec;
  spec.str_sheet1 =
      "<sheetData>"
      "<row r=\"2\">"
      "<c r=\"B2\" t=\"inlineStr\"><is><t>x</t></is></c>"
      "<c r=\"C2\" t=\"inlineStr\"><is><t>y</t></is></c>"
      "</row>"
      "<row r=\"3\"><c r=\"B3\" t=\"inlineStr\"><is><t>z</t></is></c></row>"
      "</sheetData>";
  const cppxls::ro::Reader rd{ro_open(make_xlsx(spec))};
  const cppxls::ro::SheetGrid grid{
      ro_read(rd, 0, cppxls::ro::ReadOpts{})};
  if (grid.u4_r0 != 1 || grid.u4_c0 != 1 || grid.u4_r1 != 2 ||
      grid.u4_c1 != 2 || grid.height() != 2 || grid.width() != 2 ||
      std::get<std::string>(grid.cell(0, 0)) != "x" ||
      std::get<std::string>(grid.cell(0, 1)) != "y" ||
      std::get<std::string>(grid.cell(1, 0)) != "z" ||
      !std::holds_alternative<std::monostate>(grid.cell(1, 1))) {
    std::println("skip_empty_area default wrong r0 {} c0 {}", grid.u4_r0,
                 grid.u4_c0);
    return 1;
  }
  cppxls::ro::ReadOpts opts_anchor;
  opts_anchor.b_skip_empty_area = false;
  const cppxls::ro::SheetGrid grid_anchor{ro_read(rd, 0, opts_anchor)};
  if (grid_anchor.u4_r0 != 0 || grid_anchor.u4_c0 != 0 ||
      grid_anchor.height() != 3 || grid_anchor.width() != 3 ||
      !std::holds_alternative<std::monostate>(grid_anchor.cell(0, 0)) ||
      std::get<std::string>(grid_anchor.cell(1, 1)) != "x" ||
      !std::holds_alternative<std::monostate>(grid_anchor.cell(2, 2))) {
    std::println("skip_empty_area anchor wrong");
    return 1;
  }
  cppxls::ro::ReadOpts opts_nrows;
  opts_nrows.b_skip_empty_area = false;
  opts_nrows.opt_nrows = 2;
  const cppxls::ro::SheetGrid grid_nrows{ro_read(rd, 0, opts_nrows)};
  if (grid_nrows.height() != 2 ||
      std::get<std::string>(grid_nrows.cell(1, 1)) != "x") {
    std::println("nrows cap wrong height {}", grid_nrows.height());
    return 1;
  }
  cppxls::ro::ReadOpts opts_zero;
  opts_zero.opt_nrows = 0;
  const cppxls::ro::SheetGrid grid_zero{ro_read(rd, 0, opts_zero)};
  if (grid_zero.height() != 0) {
    std::println("nrows zero wrong");
    return 1;
  }
  const std::vector<std::byte> vec_xls{
      ro_globals({}, join({ro_number(1, 1, 0, 7.0)}))};
  const cppxls::ro::SheetGrid grid_xls{
      ro_read(ro_open(vec_xls), 0, cppxls::ro::ReadOpts{})};
  if (grid_xls.u4_r0 != 1 || grid_xls.u4_c0 != 1 || grid_xls.height() != 1 ||
      std::get<std::int64_t>(grid_xls.cell(0, 0)) != 7) {
    std::println("xls skip_empty wrong");
    return 1;
  }
  return 0;
}

auto case_ro_by_name() -> int {
  XlsxSpec spec;
  spec.str_sheet1 = "<sheetData><row r=\"1\"><c r=\"A1\"><v>1</v></c></row></sheetData>";
  spec.str_sheet2 = "<sheetData><row r=\"1\"><c r=\"A1\"><v>2</v></c></row></sheetData>";
  const cppxls::ro::Reader rd{ro_open(make_xlsx(spec))};
  const std::vector<std::string_view> vec_names{rd.sheet_names()};
  if (vec_names.size() != 2 || vec_names[0] != "Sheet1" ||
      vec_names[1] != "Sheet2") {
    std::println("names wrong");
    return 1;
  }
  const auto res_idx{rd.sheet_by_name("Sheet2")};
  if (!res_idx || *res_idx != 1) {
    std::println("by name wrong");
    return 1;
  }
  const auto res_missing{rd.sheet_by_name("Nope")};
  if (res_missing ||
      res_missing.error().u1_code != cppxls::core::ErrorCode::kSheetNotFound) {
    std::println("missing name not rejected");
    return 1;
  }
  const cppxls::ro::SheetGrid grid{
      ro_read(rd, *res_idx, cppxls::ro::ReadOpts{})};
  const cppxls::ro::SheetGrid grid_again{
      ro_read(rd, *res_idx, cppxls::ro::ReadOpts{})};
  if (grid.height() != 1 ||
      std::get<std::int64_t>(grid.cell(0, 0)) != 2 ||
      grid_again.height() != grid.height() ||
      std::get<std::int64_t>(grid_again.cell(0, 0)) != 2) {
    std::println("sheet2 read wrong");
    return 1;
  }
  const auto res_range{rd.read(2, cppxls::ro::ReadOpts{})};
  if (res_range ||
      res_range.error().u1_code != cppxls::core::ErrorCode::kSheetNotFound) {
    std::println("index range not rejected");
    return 1;
  }
  const std::vector<std::byte> vec_xls{
      ro_globals({}, join({ro_number(0, 0, 0, 1.0)}))};
  const cppxls::ro::Reader rd_xls{ro_open(vec_xls)};
  if (!rd_xls.sheet_by_name("S") || *rd_xls.sheet_by_name("S") != 0) {
    std::println("xls by name wrong");
    return 1;
  }
  return 0;
}

auto case_ro_merges() -> int {
  ByteBuilder merged;
  merged.u2(1).u2(0).u2(1).u2(0).u2(1);
  const std::vector<std::byte> vec_xls{ro_globals(
      {}, join({ro_number(0, 0, 0, 1.0), rec(0x00E5, merged.take())}))};
  const cppxls::ro::SheetGrid grid{
      ro_read(ro_open(vec_xls), 0, cppxls::ro::ReadOpts{})};
  if (grid.vec_merges.size() != 1 || grid.vec_merges[0].u4_r1 != 0 ||
      grid.vec_merges[0].u4_r2 != 1 || grid.vec_merges[0].u4_c1 != 0 ||
      grid.vec_merges[0].u4_c2 != 1) {
    std::println("xls merges wrong");
    return 1;
  }
  XlsxSpec spec;
  spec.str_sheet1 =
      "<sheetData><row r=\"1\"><c r=\"A1\"><v>1</v></c></row></sheetData>"
      "<mergeCells count=\"1\"><mergeCell ref=\"A1:B2\"/></mergeCells>";
  const cppxls::ro::SheetGrid grid2{
      ro_read(ro_open(make_xlsx(spec)), 0, cppxls::ro::ReadOpts{})};
  if (grid2.vec_merges.size() != 1 || grid2.vec_merges[0].u4_r2 != 1 ||
      grid2.vec_merges[0].u4_c2 != 1) {
    std::println("xlsx merges wrong");
    return 1;
  }
  return 0;
}

auto case_ro_formulas() -> int {
  XlsxSpec spec;
  spec.str_sheet1 =
      "<sheetData>"
      "<row r=\"1\"><c r=\"A1\"><v>1</v></c><c r=\"B1\"><v>2</v></c></row>"
      "<row r=\"2\"><c r=\"A2\"><f>A1+B1</f><v>3</v></c></row>"
      "</sheetData>";
  const cppxls::ro::Reader rd{ro_open(make_xlsx(spec))};
  cppxls::ro::ReadOpts opts;
  opts.b_formulas = true;
  const cppxls::ro::SheetGrid grid{ro_read(rd, 0, opts)};
  if (std::get<std::int64_t>(grid.cell(1, 0)) != 3 ||
      grid.vec_formulas.size() != 2 ||
      grid.vec_formulas[1][0] != "A1+B1" ||
      !grid.vec_formulas[0][0].empty()) {
    std::println("formulas wrong");
    return 1;
  }
  const cppxls::ro::SheetGrid grid_plain{ro_read(rd, 0, cppxls::ro::ReadOpts{})};
  if (!grid_plain.vec_formulas.empty()) {
    std::println("formulas present without opt-in");
    return 1;
  }
  return 0;
}

auto case_ro_err_named() -> int {
  XlsxSpec spec;
  spec.str_sheet1 =
      "<sheetData><row r=\"1\">"
      "<c r=\"A1\" t=\"e\"><v>#NAME?</v></c>"
      "<c r=\"B1\" t=\"e\"><v>#NUM!</v></c>"
      "<c r=\"C1\" t=\"e\"><v>#N/A</v></c>"
      "<c r=\"D1\" t=\"e\"><v>#GETTING_DATA</v></c>"
      "</row></sheetData>";
  const std::vector<std::byte> vec_xlsx{make_xlsx(spec)};
  const cppxls::ro::Reader rd{ro_open(vec_xlsx)};
  const cppxls::ro::SheetGrid grid{ro_read(rd, 0, cppxls::ro::ReadOpts{})};
  if (grid.cell(0, 0) != cppxls::ro::CellValue{cppxls::ro::CellErr::eName} ||
      grid.cell(0, 1) != cppxls::ro::CellValue{cppxls::ro::CellErr::eNum} ||
      grid.cell(0, 2) != cppxls::ro::CellValue{cppxls::ro::CellErr::eNa} ||
      grid.cell(0, 3) !=
          cppxls::ro::CellValue{cppxls::ro::CellErr::eGettingData}) {
    std::println("xlsx named errors wrong");
    return 1;
  }
  auto res_it{rd.iter_rows(0)};
  if (!res_it) {
    std::println("iter_rows open failed: {}", res_it.error().str_message);
    return 1;
  }
  std::array<cppxls::ro::CellErr, 4> arr_seen{
      cppxls::ro::CellErr::eNull, cppxls::ro::CellErr::eNull,
      cppxls::ro::CellErr::eNull, cppxls::ro::CellErr::eNull};
  while (true) {
    const auto res_row{(*res_it).next()};
    if (!res_row) {
      std::println("iter_rows next failed: {}", res_row.error().str_message);
      return 1;
    }
    if (!*res_row) {
      break;
    }
    for (std::size_t st_i{0}; st_i < (*res_row)->size() && st_i < 4; ++st_i) {
      const auto* p_err{
          std::get_if<cppxls::ro::CellErr>(&(**res_row)[st_i])};
      if (p_err != nullptr) {
        arr_seen[st_i] = *p_err;
      }
    }
  }
  if (arr_seen[0] != cppxls::ro::CellErr::eName ||
      arr_seen[1] != cppxls::ro::CellErr::eNum ||
      arr_seen[2] != cppxls::ro::CellErr::eNa ||
      arr_seen[3] != cppxls::ro::CellErr::eGettingData) {
    std::println("seq named errors wrong");
    return 1;
  }
  const std::vector<std::byte> vec_xls{ro_globals(
      {}, join({ro_boolerr(0, 0, 0, 0x1D, 1), ro_boolerr(0, 1, 0, 0x24, 1)}))};
  const cppxls::ro::SheetGrid grid2{
      ro_read(ro_open(vec_xls), 0, cppxls::ro::ReadOpts{})};
  if (grid2.cell(0, 0) != cppxls::ro::CellValue{cppxls::ro::CellErr::eName} ||
      grid2.cell(0, 1) != cppxls::ro::CellValue{cppxls::ro::CellErr::eNum}) {
    std::println("xls named errors wrong");
    return 1;
  }
  return 0;
}

auto case_ro_iter_rows() -> int {
  XlsxSpec spec;
  spec.str_sheet1 =
      "<sheetData>"
      "<row r=\"1\">"
      "<c r=\"A1\"><v>1</v></c>"
      "<c r=\"B1\" t=\"inlineStr\"><is><t>x</t></is></c>"
      "</row>"
      "<row r=\"3\"><c r=\"A3\"><v>5</v></c></row>"
      "</sheetData>";
  spec.str_sheet2 = "<sheetData><row r=\"1\"><c r=\"A1\"><v>9</v></c></row></sheetData>";
  const cppxls::ro::Reader rd{ro_open(make_xlsx(spec))};
  const cppxls::ro::SheetGrid grid{ro_read(rd, 0, cppxls::ro::ReadOpts{})};
  auto res_it{rd.iter_rows(0)};
  if (!res_it) {
    std::println("iter_rows failed: {}", res_it.error().str_message);
    return 1;
  }
  std::size_t st_rows{0};
  bool b_ok{true};
  while (true) {
    const auto res_row{(*res_it).next()};
    if (!res_row) {
      std::println("iter next failed: {}", res_row.error().str_message);
      return 1;
    }
    if (!*res_row) {
      break;
    }
    const std::span<const cppxls::ro::CellValue> sp_row{**res_row};
    if (st_rows == 0) {
      b_ok = b_ok && (*res_it).row_index() == 0 && sp_row.size() == 2 &&
             std::get<std::int64_t>(sp_row[0]) == 1 &&
             std::get<std::string>(sp_row[1]) == "x";
    } else if (st_rows == 1) {
      b_ok = b_ok && (*res_it).row_index() == 1 && sp_row.empty();
    } else if (st_rows == 2) {
      b_ok = b_ok && (*res_it).row_index() == 2 && sp_row.size() == 1 &&
             std::get<std::int64_t>(sp_row[0]) == 5;
    } else {
      b_ok = false;
    }
    st_rows += 1;
  }
  if (!b_ok || st_rows != 3) {
    std::println("iter rows wrong count {}", st_rows);
    return 1;
  }
  if (!std::holds_alternative<std::monostate>(grid.cell(1, 0)) ||
      !std::holds_alternative<std::monostate>(grid.cell(1, 1)) ||
      std::get<std::int64_t>(grid.cell(2, 0)) != 5) {
    std::println("grid gap wrong");
    return 1;
  }
  auto res_it2{rd.iter_rows(1)};
  if (!res_it2) {
    std::println("iter_rows sheet2 failed: {}", res_it2.error().str_message);
    return 1;
  }
  const auto res_row2{(*res_it2).next()};
  if (!res_row2 || !*res_row2 || (**res_row2).size() != 1 ||
      std::get<std::int64_t>((**res_row2)[0]) != 9) {
    std::println("iter_rows sheet2 row wrong");
    return 1;
  }
  const std::vector<std::byte> vec_xls{
      ro_globals({}, join({ro_number(0, 0, 0, 1.0)}))};
  const cppxls::ro::Reader rd_xls{ro_open(vec_xls)};
  const auto res_bad{rd_xls.iter_rows(0)};
  if (res_bad || res_bad.error().u1_code != cppxls::core::ErrorCode::kInvalid) {
    std::println("xls iter_rows not rejected");
    return 1;
  }
  return 0;
}

auto case_ro_fast_styles() -> int {
  XlsxSpec spec;
  spec.str_styles =
      "<fonts count=\"1\"><font><sz val=\"11\"/><name val=\"Calibri\"/></font></fonts>"
      "<numFmts count=\"1\"><numFmt numFmtId=\"164\" formatCode=\"0.00\"/></numFmts>"
      "<cellXfs count=\"1\"><xf numFmtId=\"164\" fontId=\"0\"/></cellXfs>";
  const std::vector<std::byte> vec_xlsx{make_xlsx(spec)};
  auto res_fast{cppxls::xlsx::open_xlsx_buffer(
      vec_xlsx, cppxls::xls::OpenMode::eFastRead, "")};
  auto res_full{cppxls::xlsx::open_xlsx_buffer(
      vec_xlsx, cppxls::xls::OpenMode::eFull, "")};
  if (!res_fast || !res_full) {
    std::println("xlsx open failed");
    return 1;
  }
  if (!res_fast->vec_fonts.empty() || res_full->vec_fonts.size() != 1) {
    std::println("fonts fast/full wrong {} {}", res_fast->vec_fonts.size(),
                 res_full->vec_fonts.size());
    return 1;
  }
  if (res_fast->vec_formats.size() != 1 ||
      res_fast->vec_formats[0].str_value != "0.00" ||
      res_fast->vec_xfs.size() != 1 || res_fast->vec_xfs[0].u2_format != 164 ||
      res_full->vec_formats.size() != 1 ||
      res_full->vec_xfs.size() != 1) {
    std::println("numfmt fast/full wrong");
    return 1;
  }
  return 0;
}

// #65：≥16 字节 <v> 文本走 libxml2 堆分配路径，旧码在推进后使用已释放视图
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
  if (!c1 || !*c1 || (*c1)->e_id != cppxls::xls::Record::kNumber ||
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

// #66/#67：agile 描述符敌意字段——非 16 倍数 verifier 与 hash/keyBits 交叉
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

// #67：48 字节 encryptedKeyValue（密码校验通过后）→ 干净报错而非异常逃逸
auto case_xlsx_agile_long_secret() -> int {
  XlsxSpec spec;
  const std::vector<std::byte> vec_ole{
      t_agile_ole(make_xlsx(spec), "pw1", 64, 48)};
  const auto res{cppxls::xlsx::open_xlsx_owned(
      std::vector<std::byte>{vec_ole}, cppxls::xls::OpenMode::eFull, "pw1")};
  if (res || res.error().u1_code != cppxls::core::ErrorCode::kParse) {
    std::println("48-byte secret accepted");
    return 1;
  }
  return 0;
}

// #70：width∈[255.998046875,256) 的浮点截断 UB 界——钳位后落 65535
auto case_xlsx_col_width_edge() -> int {
  XlsxSpec spec;
  spec.str_sheet1 =
      "<cols><col min=\"1\" max=\"1\" width=\"255.999\" customWidth=\"1\"/>"
      "<col min=\"2\" max=\"2\" width=\"8.5\" customWidth=\"1\"/></cols>"
      "<sheetData><row r=\"1\"><c r=\"A1\"><v>1</v></c></row></sheetData>";
  const cppxls::xls::Workbook wb{open_xlsx_wb(make_xlsx(spec))};
  const auto res{cppxls::xls::parse_worksheet(wb, 0)};
  if (!res || res->vec_colinfo.size() != 2 ||
      res->vec_colinfo[0].u2_width != 65535 ||
      res->vec_colinfo[1].u2_width != 2176) {
    std::println("col widths wrong: {} entries",
                 res ? res->vec_colinfo.size() : 0);
    return 1;
  }
  return 0;
}

// #79：越界 sheet 索引 → kInvalid 而非 operator[] UB
auto case_xlsx_worksheet_bad_idx() -> int {
  XlsxSpec spec;
  const cppxls::xls::Workbook wb{open_xlsx_wb(make_xlsx(spec))};
  const auto res{cppxls::xlsx::parse_xlsx_worksheet(wb, 5)};
  if (res || res.error().u1_code != cppxls::core::ErrorCode::kInvalid) {
    std::println("bad sheet index accepted");
    return 1;
  }
  return 0;
}

// #77：超长 LABEL 串在 fast 模式同样拒绝（u16 记录长回绕产出畸形文件）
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
  if (str_case == "ro_value_units") {
    return case_ro_value_units();
  }
  if (str_case == "ro_autodetect") {
    return case_ro_autodetect();
  }
  if (str_case == "ro_value_types") {
    return case_ro_value_types();
  }
  if (str_case == "ro_dates_builtin") {
    return case_ro_dates_builtin();
  }
  if (str_case == "ro_dates_custom") {
    return case_ro_dates_custom();
  }
  if (str_case == "ro_dates_1904") {
    return case_ro_dates_1904();
  }
  if (str_case == "ro_dates_time") {
    return case_ro_dates_time();
  }
  if (str_case == "ro_skip_empty") {
    return case_ro_skip_empty();
  }
  if (str_case == "ro_by_name") {
    return case_ro_by_name();
  }
  if (str_case == "ro_merges") {
    return case_ro_merges();
  }
  if (str_case == "ro_formulas") {
    return case_ro_formulas();
  }
  if (str_case == "ro_err_named") {
    return case_ro_err_named();
  }
  if (str_case == "ro_iter_rows") {
    return case_ro_iter_rows();
  }
  if (str_case == "ro_fast_styles") {
    return case_ro_fast_styles();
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
  std::println("unknown case: {}", str_case);
  return 2;
}

auto main(int argc, char** argv) -> int {
  if (argc != 2) {
    std::println("usage: xls_unit <case>|--list|--all");
    return 2;
  }
  const std::string_view str_case{argv[1]};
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
