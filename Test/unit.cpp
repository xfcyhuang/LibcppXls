import std;

#include "reader/biff.hpp"
#include "reader/ole.hpp"
#include "synth.hpp"
#include "writer/biff.hpp"
#include "writer/cfb.hpp"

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

constexpr std::size_t kStPad{4200};

auto globals_then(std::vector<std::byte> vec_tail) -> std::vector<std::byte> {
  const std::uint32_t ku4_pos{static_cast<std::uint32_t>(
      bof_globals().size() + 13 + 4 + (kStPad + 4))};
  return join({bof_globals(), boundsheet(ku4_pos), eof_rec(), pad_rec(kStPad),
               std::move(vec_tail)});
}

auto open_wb(const std::vector<std::byte>& vec_ole)
    -> cppxls::reader::Workbook {
  auto res{cppxls::reader::open_workbook_buffer(vec_ole)};
  if (!res) {
    std::println("open_workbook_buffer failed: {}", res.error().str_message);
    std::exit(1);
  }
  return std::move(*res);
}

auto sheet_cell(const cppxls::reader::Worksheet& ws, std::uint16_t u2_row,
                std::uint16_t u2_col) -> const cppxls::reader::Cell* {
  if (u2_row >= ws.vec_rows.size()) {
    return nullptr;
  }
  for (const cppxls::reader::Cell& cell : ws.vec_rows[u2_row].vec_cells) {
    if (cell.u2_col == u2_col) {
      return &cell;
    }
    if (cell.u2_col > u2_col) {
      return nullptr;
    }
  }
  return nullptr;
}

auto case_label_oob() -> int {
  const std::vector<std::byte> vec_stream{globals_then(join(
      {bof_sheet(), rec(0x0204, ByteBuilder().u2(0).u2(0).u2(0).u2(0).take())}))};
  const cppxls::reader::Workbook wb{open_wb(make_ole(vec_stream, default_spec()))};
  auto res{cppxls::reader::parse_worksheet(wb, 0)};
  if (!res) {
    std::println("parse failed: {}", res.error().str_message);
    return 1;
  }
  const cppxls::reader::Cell* p{sheet_cell(*res, 0, 0)};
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
  const cppxls::reader::Workbook wb{open_wb(make_ole(vec_stream, default_spec()))};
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
  const cppxls::reader::Workbook wb{open_wb(make_ole(vec_stream, default_spec()))};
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
  const cppxls::reader::Workbook wb{open_wb(make_ole(vec_stream, default_spec()))};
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
  const cppxls::reader::Workbook wb{open_wb(make_ole(vec_stream, default_spec()))};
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
  auto res{cppxls::reader::open_ole_buffer(vec_ole)};
  if (!res) {
    std::println("ole open failed: {}", res.error().str_message);
    return 1;
  }
  for (const cppxls::reader::OleEntry& entry : res->vec_entries) {
    if (entry.str_name == "\xF0\x90\x90\x82") {
      return 0;
    }
  }
  std::print("names:");
  for (const cppxls::reader::OleEntry& entry : res->vec_entries) {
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
  const cppxls::reader::Workbook wb{open_wb(make_ole(vec_stream, default_spec()))};
  auto res{cppxls::reader::parse_worksheet(wb, 0)};
  if (!res) {
    std::println("parse failed: {}", res.error().str_message);
    return 1;
  }
  const cppxls::reader::Cell* p{sheet_cell(*res, 0, 0)};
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
  auto res_ole{cppxls::reader::open_ole_buffer(vec_ole)};
  if (!res_ole) {
    std::println("ole open failed: {}", res_ole.error().str_message);
    return 1;
  }
  auto res{cppxls::reader::ole_read_workbook_stream(*res_ole)};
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
  const cppxls::reader::Workbook wb{open_wb(make_ole(vec_stream, default_spec()))};
  auto res{cppxls::reader::parse_worksheet(wb, 0)};
  if (!res) {
    std::println("parse failed: {}", res.error().str_message);
    return 1;
  }
  if (res->vec_rows.size() != 1 || res->u2_maxcol != 0) {
    std::println("rows {} maxcol {}", res->vec_rows.size(), res->u2_maxcol);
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
  const cppxls::reader::Workbook wb{open_wb(make_ole(vec_stream, default_spec()))};
  auto res{cppxls::reader::parse_worksheet(wb, 0)};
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
  const cppxls::reader::Workbook wb{open_wb(make_ole(vec_stream, default_spec()))};
  auto res{cppxls::reader::parse_worksheet(wb, 0)};
  if (!res) {
    std::println("parse failed: {}", res.error().str_message);
    return 1;
  }
  for (const cppxls::reader::RowData& row : res->vec_rows) {
    for (const cppxls::reader::Cell& cell : row.vec_cells) {
      if (cell.u4_rowspan > 1 || cell.u4_colspan > 1) {
        std::println("span r{} c{} rowspan {} colspan {}", row.u2_index,
                     cell.u2_col, cell.u4_rowspan, cell.u4_colspan);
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
  const cppxls::reader::Workbook wb{open_wb(make_ole(vec_stream, default_spec()))};
  auto res{cppxls::reader::parse_worksheet(wb, 0)};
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
  const cppxls::reader::Workbook wb{open_wb(make_ole(vec_stream, default_spec()))};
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
  const cppxls::reader::Workbook wb{open_wb(make_ole(vec_stream, default_spec()))};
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
  const cppxls::reader::Workbook wb{open_wb(make_ole(vec_stream, default_spec()))};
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
  const cppxls::reader::Workbook wb{open_wb(make_ole(vec_stream, default_spec()))};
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
  const cppxls::reader::Workbook wb{open_wb(make_ole(vec_stream, default_spec()))};
  auto res{cppxls::reader::parse_worksheet(wb, 0)};
  if (!res) {
    std::println("parse failed: {}", res.error().str_message);
    return 1;
  }
  const cppxls::reader::Cell* p{sheet_cell(*res, 0, 0)};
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
  const cppxls::reader::Workbook wb{open_wb(make_ole(vec_stream, default_spec()))};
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
  const cppxls::reader::Workbook wb{open_wb(make_ole(vec_stream, default_spec()))};
  auto res{cppxls::reader::parse_worksheet(wb, 0)};
  if (!res) {
    std::println("parse failed: {}", res.error().str_message);
    return 1;
  }
  const cppxls::reader::Cell* p{sheet_cell(*res, 0, 0)};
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
  const cppxls::reader::Workbook wb{open_wb(make_ole(vec_stream, default_spec()))};
  auto res{cppxls::reader::parse_worksheet(wb, 0)};
  if (!res) {
    std::println("parse failed: {}", res.error().str_message);
    return 1;
  }
  const cppxls::reader::Cell* p{sheet_cell(*res, 0, 0)};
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
  const cppxls::reader::Workbook wb{open_wb(make_ole(vec_stream, default_spec()))};
  auto res{cppxls::reader::parse_worksheet(wb, 0)};
  if (!res) {
    std::println("parse failed: {}", res.error().str_message);
    return 1;
  }
  const cppxls::reader::Cell* p{sheet_cell(*res, 1, 2)};
  if (res->vec_rows.size() != 2 || p == nullptr
      || p->e_id != cppxls::reader::Record::kBlank || p->u2_xf != 77) {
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
  auto res{cppxls::reader::open_workbook_buffer(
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
  const cppxls::reader::Workbook wb{open_wb(make_ole(vec_stream, default_spec()))};
  auto res{cppxls::reader::parse_worksheet(wb, 0)};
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
  auto res{cppxls::reader::open_ole_buffer(vec_ole)};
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
  const cppxls::reader::Workbook wb{open_wb(make_ole(vec_stream, default_spec()))};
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
  const cppxls::reader::Workbook wb{open_wb(make_ole(vec_stream, default_spec()))};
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
  const cppxls::reader::Workbook wb{open_wb(make_ole(vec_stream, default_spec()))};
  auto res{cppxls::reader::parse_worksheet(wb, 0)};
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
  const cppxls::reader::Workbook wb{open_wb(make_ole(vec_stream, default_spec()))};
  auto res{cppxls::reader::parse_worksheet(wb, 0)};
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
  auto res{cppxls::reader::open_workbook_buffer(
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
  const cppxls::reader::Workbook wb{open_wb(make_ole(vec_stream, default_spec()))};
  if (wb.vec_sheets.size() != 1 || wb.vec_sheets[0].str_name != "S") {
    std::println("sheet name mismatch");
    return 1;
  }
  auto res{cppxls::reader::parse_worksheet(wb, 0)};
  if (!res) {
    std::println("parse failed: {}", res.error().str_message);
    return 1;
  }
  const cppxls::reader::Cell* p{sheet_cell(*res, 0, 0)};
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
  const cppxls::reader::Workbook wb{open_wb(vec_ole)};
  auto res{cppxls::reader::parse_worksheet(wb, 0)};
  if (!res) {
    std::println("parse failed: {}", res.error().str_message);
    return 1;
  }
  const cppxls::reader::Cell* p{sheet_cell(*res, 0, 0)};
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
  const cppxls::reader::Workbook wb{open_wb(make_ole(vec_stream, default_spec()))};
  auto res{cppxls::reader::parse_worksheet(wb, 0)};
  if (!res) {
    std::println("parse failed: {}", res.error().str_message);
    return 1;
  }
  const cppxls::reader::Cell* p_true{sheet_cell(*res, 0, 0)};
  const cppxls::reader::Cell* p_false{sheet_cell(*res, 0, 1)};
  const cppxls::reader::Cell* p_err{sheet_cell(*res, 0, 2)};
  if (p_true == nullptr || !p_true->b_bool || p_true->fp8_value != 1.0
      || p_false == nullptr || !p_false->b_bool || p_false->fp8_value != 0.0
      || p_err == nullptr || !p_err->b_err || p_err->u1_errcode != 0x07) {
    std::println("boolerr cells malformed");
    return 1;
  }
  if (cppxls::reader::cell_text(wb, *p_true).str_value != "true"
      || cppxls::reader::cell_text(wb, *p_err).str_value != "#ERR") {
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
  const cppxls::reader::Workbook wb{open_wb(make_ole(vec_stream, default_spec()))};
  auto res{cppxls::reader::parse_worksheet(wb, 0)};
  if (!res) {
    std::println("parse failed: {}", res.error().str_message);
    return 1;
  }
  const cppxls::reader::Cell* p{sheet_cell(*res, 0, 0)};
  if (p == nullptr || !p->opt_str || *p->opt_str != "QQ"
      || p->e_id != cppxls::reader::Record::kLabel) {
    std::println("rstring cell malformed");
    return 1;
  }
  if (!cppxls::reader::cell_text(wb, *p).b_quoted) {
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
  const cppxls::reader::Workbook wb{open_wb(make_ole(vec_stream, default_spec()))};
  auto res{cppxls::reader::parse_worksheet(wb, 0)};
  if (!res) {
    std::println("parse failed: {}", res.error().str_message);
    return 1;
  }
  const cppxls::reader::Cell* p{sheet_cell(*res, 0, 0)};
  if (p == nullptr || !p->opt_str || *p->opt_str != "AB"
      || p->e_id != cppxls::reader::Record::kFormula) {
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
  const cppxls::reader::Workbook wb{open_wb(make_ole(vec_stream, default_spec()))};
  auto res{cppxls::reader::parse_worksheet(wb, 0)};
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
  const cppxls::reader::Workbook wb{open_wb(make_ole(vec_stream, default_spec()))};
  auto res{cppxls::reader::parse_worksheet(wb, 0)};
  if (!res) {
    std::println("parse failed: {}", res.error().str_message);
    return 1;
  }
  const cppxls::reader::Cell* p_num{sheet_cell(*res, 0, 0)};
  const cppxls::reader::Cell* p_blank{sheet_cell(*res, 0, 1)};
  const cppxls::reader::Cell* p_label{sheet_cell(*res, 0, 2)};
  if (p_num == nullptr || p_num->e_id != cppxls::reader::Record::kNumber
      || p_num->opt_str || p_num->fp8_value != 1.5
      || cppxls::reader::cell_text(wb, *p_num).str_value != "1.5") {
    std::println("number-after-label stale: {}",
                 p_num == nullptr ? std::string{"<none>"}
                                  : cppxls::reader::cell_text(wb, *p_num).str_value);
    return 1;
  }
  if (p_blank == nullptr || p_blank->e_id != cppxls::reader::Record::kBlank
      || p_blank->opt_str
      || !cppxls::reader::cell_text(wb, *p_blank).str_value.empty()) {
    std::println("blank-after-label stale: {}",
                 p_blank == nullptr ? std::string{"<none>"}
                                    : cppxls::reader::cell_text(wb, *p_blank).str_value);
    return 1;
  }
  if (p_label == nullptr || p_label->e_id != cppxls::reader::Record::kLabel
      || !p_label->opt_str || *p_label->opt_str != "PQ"
      || cppxls::reader::cell_text(wb, *p_label).str_value != "PQ") {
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
  const cppxls::reader::Workbook wb{open_wb(make_ole(vec_stream, default_spec()))};
  if (wb.vec_sheets.size() != 1 || !wb.vec_sheets[0].str_name.empty()) {
    std::println("sheets {} name {}", wb.vec_sheets.size(),
                 wb.vec_sheets.empty() ? "?" : wb.vec_sheets[0].str_name);
    return 1;
  }
  auto res{cppxls::reader::parse_worksheet(wb, 0)};
  if (!res) {
    std::println("parse failed: {}", res.error().str_message);
    return 1;
  }
  const cppxls::reader::Cell* p{sheet_cell(*res, 0, 0)};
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
  const cppxls::reader::Workbook wb{open_wb(make_ole(vec_stream, default_spec()))};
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
  const cppxls::reader::Workbook wb{open_wb(make_ole(vec_stream, default_spec()))};
  if (wb.vec_formats.size() != 1 || !wb.vec_formats[0].str_value.empty()) {
    std::println("formats {} value {}", wb.vec_formats.size(),
                 wb.vec_formats.empty() ? "?" : wb.vec_formats[0].str_value);
    return 1;
  }
  return 0;
}

auto open_wb_mode(const std::vector<std::byte>& vec_ole,
                  cppxls::reader::OpenMode e_mode)
    -> cppxls::reader::Workbook {
  auto res{cppxls::reader::open_workbook_buffer(vec_ole, e_mode)};
  if (!res) {
    std::println("open_workbook_buffer failed: {}", res.error().str_message);
    std::exit(1);
  }
  return std::move(*res);
}

auto cells_equal(const cppxls::reader::Cell& cell_a,
                 const cppxls::reader::Cell& cell_b) -> bool {
  return cell_a.e_id == cell_b.e_id && cell_a.u2_row == cell_b.u2_row
         && cell_a.u2_col == cell_b.u2_col && cell_a.u2_xf == cell_b.u2_xf
         && cell_a.opt_str == cell_b.opt_str
         && cell_a.u4_sst == cell_b.u4_sst
         && cell_a.fp8_value == cell_b.fp8_value
         && cell_a.u4_colspan == cell_b.u4_colspan
         && cell_a.u4_rowspan == cell_b.u4_rowspan
         && cell_a.b_bool == cell_b.b_bool && cell_a.b_err == cell_b.b_err
         && cell_a.u1_errcode == cell_b.u1_errcode;
}

auto worksheets_equal(const cppxls::reader::Worksheet& ws_a,
                      const cppxls::reader::Worksheet& ws_b) -> bool {
  if (ws_a.u2_maxcol != ws_b.u2_maxcol
      || ws_a.u2_defcolwidth != ws_b.u2_defcolwidth
      || ws_a.vec_merges.size() != ws_b.vec_merges.size()
      || ws_a.vec_colinfo.size() != ws_b.vec_colinfo.size()
      || ws_a.vec_rows.size() != ws_b.vec_rows.size()) {
    return false;
  }
  for (std::size_t st_i{0}; st_i < ws_a.vec_merges.size(); ++st_i) {
    const cppxls::reader::MergeRange& ra{ws_a.vec_merges[st_i]};
    const cppxls::reader::MergeRange& rb{ws_b.vec_merges[st_i]};
    if (ra.u2_r1 != rb.u2_r1 || ra.u2_r2 != rb.u2_r2
        || ra.u2_c1 != rb.u2_c1 || ra.u2_c2 != rb.u2_c2) {
      return false;
    }
  }
  for (std::size_t st_i{0}; st_i < ws_a.vec_colinfo.size(); ++st_i) {
    const cppxls::reader::ColInfoRec& ca{ws_a.vec_colinfo[st_i]};
    const cppxls::reader::ColInfoRec& cb{ws_b.vec_colinfo[st_i]};
    if (ca.u2_first != cb.u2_first || ca.u2_last != cb.u2_last
        || ca.u2_width != cb.u2_width || ca.u2_xf != cb.u2_xf
        || ca.u2_flags != cb.u2_flags) {
      return false;
    }
  }
  for (std::size_t st_r{0}; st_r < ws_a.vec_rows.size(); ++st_r) {
    const cppxls::reader::RowData& row_a{ws_a.vec_rows[st_r]};
    const cppxls::reader::RowData& row_b{ws_b.vec_rows[st_r]};
    if (row_a.u2_index != row_b.u2_index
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
  const cppxls::reader::Workbook wb_full{
      open_wb_mode(vec_ole, cppxls::reader::OpenMode::eFull)};
  const cppxls::reader::Workbook wb_fast{
      open_wb_mode(vec_ole, cppxls::reader::OpenMode::eFastRead)};
  if (wb_full.vec_fonts.size() != 1 || wb_full.vec_fonts[0].str_name != "Arial"
      || wb_full.vec_formats.size() != 1
      || wb_full.vec_formats[0].str_value != "0.00"
      || wb_full.vec_xfs.size() != 1 || wb_full.vec_xfs[0].u2_format != 1) {
    std::println("full mode styles malformed");
    return 1;
  }
  if (!wb_fast.vec_fonts.empty() || !wb_fast.vec_formats.empty()
      || !wb_fast.vec_xfs.empty()) {
    std::println("fast mode styles not skipped: fonts {} formats {} xfs {}",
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
  auto res_full{cppxls::reader::parse_worksheet(wb_full, 0)};
  auto res_fast{cppxls::reader::parse_worksheet(wb_fast, 0)};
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
  const cppxls::reader::Cell* p_full{sheet_cell(*res_full, 0, 1)};
  const cppxls::reader::Cell* p_fast{sheet_cell(*res_fast, 0, 1)};
  if (p_full == nullptr || p_fast == nullptr
      || cppxls::reader::cell_text(wb_full, *p_full).str_value
             != cppxls::reader::cell_text(wb_fast, *p_fast).str_value
      || cppxls::reader::cell_text(wb_fast, *p_fast).str_value != "AAA") {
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
  const cppxls::reader::Workbook wb_full{
      open_wb_mode(vec_ole, cppxls::reader::OpenMode::eFull)};
  const cppxls::reader::Workbook wb_fast{
      open_wb_mode(vec_ole, cppxls::reader::OpenMode::eFastRead)};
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
  auto res{cppxls::reader::open_workbook_buffer(
      make_ole(vec_stream, default_spec()),
      cppxls::reader::OpenMode::eFastRead)};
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
  const cppxls::reader::Workbook wb{open_wb(make_ole(vec_stream, default_spec()))};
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
  const cppxls::reader::Workbook wb{open_wb(make_ole(vec_stream, default_spec()))};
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
  const cppxls::reader::Workbook wb{open_wb(make_ole(vec_stream, default_spec()))};
  auto res{cppxls::reader::parse_worksheet(wb, 0)};
  if (!res) {
    std::println("parse failed: {}", res.error().str_message);
    return 1;
  }
  const cppxls::reader::Cell* p{sheet_cell(*res, 0, 0)};
  if (p == nullptr) {
    std::println("cell missing");
    return 1;
  }
  const cppxls::reader::CellText text{cppxls::reader::cell_text(wb, *p)};
  if (!p->opt_str || !text.str_value.empty() || !text.b_quoted
      || p->e_id != cppxls::reader::Record::kFormula) {
    std::println("cell text {} quoted {}", text.str_value, text.b_quoted);
    return 1;
  }
  return 0;
}

auto case_empty_sheet() -> int {
  const std::vector<std::byte> vec_stream{
      globals_then(join({bof_sheet(), eof_rec()}))};
  const cppxls::reader::Workbook wb{open_wb(make_ole(vec_stream, default_spec()))};
  auto res{cppxls::reader::parse_worksheet(wb, 0)};
  if (!res) {
    std::println("parse failed: {}", res.error().str_message);
    return 1;
  }
  if (!res->b_empty || !res->vec_rows.empty()
      || cppxls::reader::worksheet_row_count(*res) != 0
      || cppxls::reader::worksheet_col_count(*res) != 0) {
    std::println("rows {} cols {}", res->vec_rows.size(),
                 cppxls::reader::worksheet_col_count(*res));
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
  const cppxls::reader::Workbook wb{open_wb(make_ole(vec_stream, default_spec()))};
  auto res{cppxls::reader::parse_worksheet(wb, 0)};
  if (!res) {
    std::println("parse failed: {}", res.error().str_message);
    return 1;
  }
  const cppxls::reader::Cell* p{sheet_cell(*res, 0, 0)};
  if (p == nullptr || p->e_id != cppxls::reader::Record::kBlank || p->opt_str
      || !cppxls::reader::cell_text(wb, *p).str_value.empty()) {
    std::println("cell id {} str {}",
                 p == nullptr ? -1 : static_cast<int>(p->e_id),
                 p != nullptr && p->opt_str ? *p->opt_str
                                            : std::string{"<none>"});
    return 1;
  }
  return 0;
}

auto write_ok(const cppxls::writer::WriteWorkbook& wb) -> std::vector<std::byte> {
  auto res{cppxls::writer::write_workbook_bytes(wb)};
  if (!res) {
    std::println("write failed: {}", res.error().str_message);
    std::exit(1);
  }
  return std::move(*res);
}

auto merge_is(const cppxls::core::MergeRange& range, std::uint16_t u2_r1,
              std::uint16_t u2_r2, std::uint16_t u2_c1, std::uint16_t u2_c2)
    -> bool {
  return range.u2_r1 == u2_r1 && range.u2_r2 == u2_r2 &&
         range.u2_c1 == u2_c1 && range.u2_c2 == u2_c2;
}

auto case_write_merge_roundtrip() -> int {
  cppxls::writer::WriteWorkbook wb;
  cppxls::writer::WriteSheet sheet1;
  sheet1.str_name = "Data";
  sheet1.vec_cells = {
      cppxls::writer::WriteCell{.u2_row = 0, .u2_col = 0,
                                .opt_str = std::string{"\xE6\xA0\x87\xE9\xA2\x98"}},
      cppxls::writer::WriteCell{.u2_row = 0, .u2_col = 1, .fp8_value = 1.5},
      cppxls::writer::WriteCell{.u2_row = 1, .u2_col = 0,
                                .opt_str = std::string{"B"}},
  };
  sheet1.vec_merges = {cppxls::core::MergeRange{0, 0, 0, 1},
                       cppxls::core::MergeRange{1, 1, 0, 2}};
  cppxls::writer::WriteSheet sheet2;
  sheet2.str_name = "\xE6\xB1\x87\xE6\x80\xBB\xC2\xB7\xE8\xA1\xA8";
  sheet2.vec_merges = {cppxls::core::MergeRange{0, 0, 0, 255},
                       cppxls::core::MergeRange{2, 4, 1, 2}};
  wb.vec_sheets = {std::move(sheet1), std::move(sheet2)};

  const std::vector<std::byte> vec_file{write_ok(wb)};
  const cppxls::reader::Workbook wb2{open_wb(vec_file)};
  if (wb2.b_biff5 || wb2.vec_sheets.size() != 2 ||
      wb2.vec_sheets[0].str_name != "Data" ||
      wb2.vec_sheets[1].str_name != "\xE6\xB1\x87\xE6\x80\xBB\xC2\xB7\xE8\xA1\xA8") {
    std::println("sheet meta wrong: {} {}",
                 wb2.vec_sheets.size(),
                 wb2.vec_sheets.empty() ? "?" : wb2.vec_sheets[0].str_name);
    return 1;
  }
  auto res0{cppxls::reader::parse_worksheet(wb2, 0)};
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
  const cppxls::reader::Cell* p_anchor{sheet_cell(*res0, 0, 0)};
  if (p_anchor == nullptr || p_anchor->u4_rowspan != 1 ||
      p_anchor->u4_colspan != 2 ||
      cppxls::reader::cell_text(wb2, *p_anchor).str_value !=
          "\xE6\xA0\x87\xE9\xA2\x98") {
    std::println("sheet0 anchor wrong");
    return 1;
  }
  const cppxls::reader::Cell* p_num{sheet_cell(*res0, 0, 1)};
  if (p_num == nullptr || p_num->fp8_value != 1.5 ||
      cppxls::reader::cell_text(wb2, *p_num).str_value != "1.5") {
    std::println("sheet0 number wrong");
    return 1;
  }
  auto res1{cppxls::reader::parse_worksheet(wb2, 1)};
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
  if (cppxls::reader::worksheet_row_count(*res1) != 5 ||
      cppxls::reader::worksheet_col_count(*res1) != 256) {
    std::println("sheet1 extent {} {}",
                 cppxls::reader::worksheet_row_count(*res1),
                 cppxls::reader::worksheet_col_count(*res1));
    return 1;
  }
  const auto res_fast{
      cppxls::reader::open_workbook_buffer(vec_file,
                                            cppxls::reader::OpenMode::eFastRead)};
  if (!res_fast) {
    std::println("fast open failed: {}", res_fast.error().str_message);
    return 1;
  }
  auto res_fast_ws{cppxls::reader::parse_worksheet(*res_fast, 1)};
  if (!res_fast_ws || res_fast_ws->vec_merges.size() != 2) {
    std::println("fast mode merges differ");
    return 1;
  }
  return 0;
}

auto case_write_merge_split() -> int {
  cppxls::writer::WriteWorkbook wb;
  cppxls::writer::WriteSheet sheet;
  sheet.str_name = "S";
  for (std::uint16_t u2_i{0}; u2_i < 1032; ++u2_i) {
    sheet.vec_merges.push_back(cppxls::core::MergeRange{u2_i, u2_i, 0, 1});
  }
  wb.vec_sheets = {std::move(sheet)};
  const cppxls::reader::Workbook wb2{open_wb(write_ok(wb))};
  auto res{cppxls::reader::parse_worksheet(wb2, 0)};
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
  cppxls::writer::WriteWorkbook wb;
  cppxls::writer::WriteSheet sheet;
  sheet.str_name = "S";
  sheet.vec_merges = {cppxls::core::MergeRange{3, 2, 0, 0}};
  wb.vec_sheets = {sheet};
  const auto res_row{cppxls::writer::write_workbook_bytes(wb)};
  wb.vec_sheets[0].vec_merges = {cppxls::core::MergeRange{0, 0, 5, 4}};
  const auto res_col{cppxls::writer::write_workbook_bytes(wb)};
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
  const auto fn_rejects{[](const cppxls::writer::WriteWorkbook& wb,
                           std::string_view str_what) -> bool {
    const auto res{cppxls::writer::write_workbook_bytes(wb)};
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
  cppxls::writer::WriteWorkbook wb_bad_col;
  cppxls::writer::WriteSheet sheet;
  sheet.str_name = "S";
  sheet.vec_cells = {cppxls::writer::WriteCell{.u2_row = 0, .u2_col = 256,
                                               .fp8_value = 1.0}};
  wb_bad_col.vec_sheets = {sheet};

  cppxls::writer::WriteWorkbook wb_bad_merge;
  sheet.vec_cells.clear();
  sheet.vec_merges = {cppxls::core::MergeRange{0, 0, 0, 300}};
  wb_bad_merge.vec_sheets = {sheet};

  cppxls::writer::WriteWorkbook wb_empty_name;
  sheet.vec_merges.clear();
  sheet.str_name.clear();
  wb_empty_name.vec_sheets = {sheet};

  cppxls::writer::WriteWorkbook wb_long_name;
  sheet.str_name = std::string(32, 'x');
  wb_long_name.vec_sheets = {sheet};

  cppxls::writer::WriteWorkbook wb_no_sheets;

  cppxls::writer::WriteWorkbook wb_long_label;
  sheet.str_name = "S";
  sheet.vec_cells = {cppxls::writer::WriteCell{
      .u2_row = 0, .u2_col = 0, .opt_str = std::string(4108, 'A')}};
  wb_long_label.vec_sheets = {sheet};

  cppxls::writer::WriteWorkbook wb_bad_char;
  sheet.vec_cells.clear();
  sheet.str_name = "a/b";
  wb_bad_char.vec_sheets = {sheet};

  cppxls::writer::WriteWorkbook wb_dup_name;
  sheet.str_name = "S";
  cppxls::writer::WriteSheet sheet_dup{sheet};
  wb_dup_name.vec_sheets = {sheet, sheet_dup};

  cppxls::writer::WriteWorkbook wb_too_many;
  for (std::size_t st_i{0}; st_i < 256; ++st_i) {
    cppxls::writer::WriteSheet sheet_n;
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
  cppxls::writer::WriteWorkbook wb_small;
  cppxls::writer::WriteSheet sheet_small;
  sheet_small.str_name = "S";
  sheet_small.vec_cells = {cppxls::writer::WriteCell{.u2_row = 0, .u2_col = 0,
                                                     .opt_str = std::string{"x"}}};
  sheet_small.vec_merges = {cppxls::core::MergeRange{0, 1, 0, 1}};
  wb_small.vec_sheets = {sheet_small};
  const std::vector<std::byte> vec_small{write_ok(wb_small)};
  const cppxls::reader::Workbook wb1{open_wb(vec_small)};
  auto res1{cppxls::reader::parse_worksheet(wb1, 0)};
  if (!res1 || res1->vec_merges.size() != 1) {
    std::println("ministream roundtrip failed");
    return 1;
  }

  cppxls::writer::WriteWorkbook wb_medium;
  cppxls::writer::WriteSheet sheet_medium;
  sheet_medium.str_name = "M";
  sheet_medium.vec_cells = {cppxls::writer::WriteCell{
      .u2_row = 0, .u2_col = 0, .opt_str = std::string(4000, 'B')}};
  sheet_medium.vec_merges = {cppxls::core::MergeRange{0, 0, 0, 2}};
  wb_medium.vec_sheets = {sheet_medium};
  const cppxls::reader::Workbook wb2{open_wb(write_ok(wb_medium))};
  auto res2{cppxls::reader::parse_worksheet(wb2, 0)};
  if (!res2 || res2->vec_merges.size() != 1 ||
      cppxls::reader::cell_text(wb2, *sheet_cell(*res2, 0, 0)).str_value !=
          std::string(4000, 'B')) {
    std::println("regular fat roundtrip failed");
    return 1;
  }

  cppxls::writer::WriteWorkbook wb_large;
  cppxls::writer::WriteSheet sheet_large;
  sheet_large.str_name = "L";
  for (std::uint16_t u2_r{0}; u2_r < 2000; ++u2_r) {
    sheet_large.vec_cells.push_back(cppxls::writer::WriteCell{
        .u2_row = u2_r, .u2_col = 0, .opt_str = std::string(3600, 'C')});
  }
  sheet_large.vec_merges = {cppxls::core::MergeRange{0, 0, 0, 1}};
  wb_large.vec_sheets = {sheet_large};
  const std::vector<std::byte> vec_large{write_ok(wb_large)};
  if (vec_large.size() < 8 * 1024 * 1024) {
    std::println("large file unexpectedly small: {}", vec_large.size());
    return 1;
  }
  const cppxls::reader::Workbook wb3{open_wb(vec_large)};
  auto res3{cppxls::reader::parse_worksheet(wb3, 0)};
  if (!res3 || res3->vec_merges.size() != 1 ||
      res3->vec_rows.size() != 2000) {
    std::println("difat roundtrip failed");
    return 1;
  }
  return 0;
}

auto case_write_cfb_minifat_count() -> int {
  cppxls::writer::WriteWorkbook wb;
  cppxls::writer::WriteSheet sheet;
  sheet.str_name = "S";
  sheet.vec_cells = {cppxls::writer::WriteCell{.u2_row = 0, .u2_col = 0,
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
  const cppxls::reader::Workbook wb2{open_wb(vec_file)};
  auto res{cppxls::reader::parse_worksheet(wb2, 0)};
  if (!res || sheet_cell(*res, 0, 0) == nullptr ||
      cppxls::reader::cell_text(wb2, *sheet_cell(*res, 0, 0)).str_value !=
          "1") {
    std::println("mini path roundtrip wrong");
    return 1;
  }
  return 0;
}

auto case_write_window_records() -> int {
  cppxls::writer::WriteWorkbook wb;
  cppxls::writer::WriteSheet sheet;
  sheet.str_name = "S";
  sheet.vec_cells = {cppxls::writer::WriteCell{.u2_row = 0, .u2_col = 0,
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
  cppxls::writer::WriteWorkbook wb;
  cppxls::writer::WriteSheet sheet;
  sheet.str_name = "S";
  sheet.vec_cells = {
      cppxls::writer::WriteCell{.u2_row = 0, .u2_col = 0,
                                .opt_str = std::string{"A"}},
      cppxls::writer::WriteCell{.u2_row = 0, .u2_col = 0, .fp8_value = 7.0},
      cppxls::writer::WriteCell{.u2_row = 1, .u2_col = 1, .fp8_value = 5.0},
      cppxls::writer::WriteCell{.u2_row = 1, .u2_col = 1,
                                .opt_str = std::string{"Z"}},
  };
  wb.vec_sheets = {sheet};
  const cppxls::reader::Workbook wb2{open_wb(write_ok(wb))};
  auto res{cppxls::reader::parse_worksheet(wb2, 0)};
  if (!res) {
    std::println("parse failed: {}", res.error().str_message);
    return 1;
  }
  const cppxls::reader::Cell* p_num{sheet_cell(*res, 0, 0)};
  const cppxls::reader::Cell* p_txt{sheet_cell(*res, 1, 1)};
  if (p_num == nullptr || p_num->opt_str || p_num->fp8_value != 7.0 ||
      p_txt == nullptr || !p_txt->opt_str || *p_txt->opt_str != "Z") {
    std::println("overwrite semantics wrong");
    return 1;
  }
  return 0;
}

auto case_write_sheet_offsets() -> int {
  cppxls::writer::WriteWorkbook wb;
  for (const char ch_name : std::string_view{"ABC"}) {
    cppxls::writer::WriteSheet sheet;
    sheet.str_name = std::string{ch_name};
    sheet.vec_cells = {cppxls::writer::WriteCell{
        .u2_row = 0, .u2_col = 0, .opt_str = std::string{ch_name}}};
    sheet.vec_merges = {cppxls::core::MergeRange{0, 0, 0, 1}};
    wb.vec_sheets.push_back(std::move(sheet));
  }
  const cppxls::reader::Workbook wb2{open_wb(write_ok(wb))};
  for (std::size_t st_i{0}; st_i < 3; ++st_i) {
    const std::string str_expect{static_cast<char>('A' + st_i)};
    if (wb2.vec_sheets[st_i].str_name != str_expect) {
      std::println("sheet {} name {}", st_i, wb2.vec_sheets[st_i].str_name);
      return 1;
    }
    auto res{cppxls::reader::parse_worksheet(wb2, st_i)};
    if (!res || res->vec_merges.size() != 1 ||
        cppxls::reader::cell_text(wb2, *sheet_cell(*res, 0, 0)).str_value !=
            str_expect) {
      std::println("sheet {} content wrong", st_i);
      return 1;
    }
  }
  return 0;
}

auto case_write_utf16_content() -> int {
  cppxls::writer::WriteWorkbook wb;
  cppxls::writer::WriteSheet sheet;
  sheet.str_name = "\xE8\xA1\xA8" "1\xC2\xB7\xF0\x9F\x98\x80";
  sheet.vec_cells = {
      cppxls::writer::WriteCell{
          .u2_row = 0, .u2_col = 0,
          .opt_str = std::string{
              "\xE4\xB8\xAD\xE6\x96\x87 \xE2\x82\xAC \xE2\x80\x9Cq\xE2\x80\x9D "
              "\xF0\x9F\x98\x80"}},
      cppxls::writer::WriteCell{.u2_row = 1, .u2_col = 0,
                                .opt_str = std::string{}},
  };
  sheet.vec_merges = {cppxls::core::MergeRange{0, 1, 0, 1}};
  wb.vec_sheets = {sheet};
  const cppxls::reader::Workbook wb2{open_wb(write_ok(wb))};
  if (wb2.vec_sheets[0].str_name !=
      "\xE8\xA1\xA8" "1\xC2\xB7\xF0\x9F\x98\x80") {
    std::println("unicode name wrong: {}", wb2.vec_sheets[0].str_name);
    return 1;
  }
  auto res{cppxls::reader::parse_worksheet(wb2, 0)};
  if (!res) {
    std::println("parse failed: {}", res.error().str_message);
    return 1;
  }
  const cppxls::reader::CellText text0{
      cppxls::reader::cell_text(wb2, *sheet_cell(*res, 0, 0))};
  const cppxls::reader::CellText text1{
      cppxls::reader::cell_text(wb2, *sheet_cell(*res, 1, 0))};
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
  auto res_long{cppxls::writer::build_cfb(std::string(32, 'X'), vec_data)};
  if (res_long) {
    std::println("32-unit stream name accepted");
    return 1;
  }
  auto res_empty{cppxls::writer::build_cfb("", vec_data)};
  if (res_empty) {
    std::println("empty stream name accepted");
    return 1;
  }
  auto res_ok{cppxls::writer::build_cfb("Workbook", vec_data)};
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
  const cppxls::reader::Workbook wb{open_wb(make_ole(vec_stream, default_spec()))};
  auto res{cppxls::reader::parse_worksheet(wb, 0)};
  if (!res) {
    std::println("parse failed: {}", res.error().str_message);
    return 1;
  }
  if (res->vec_rows.size() != 1 || res->vec_rows[0].vec_cells.size() != 6
      || cppxls::reader::worksheet_col_count(*res) != 6) {
    std::println("descending row shape rows {} cells {} cols {}",
                 res->vec_rows.size(), res->vec_rows[0].vec_cells.size(),
                 cppxls::reader::worksheet_col_count(*res));
    return 1;
  }
  for (std::uint16_t u2_c{0}; u2_c < 6; ++u2_c) {
    const cppxls::reader::Cell& cell{res->vec_rows[0].vec_cells[u2_c]};
    if (cell.u2_col != u2_c) {
      std::println("col {} out of order at index {}", cell.u2_col, u2_c);
      return 1;
    }
    const cppxls::reader::CellText txt{cppxls::reader::cell_text(wb, cell)};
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
  const cppxls::reader::Workbook wb{open_wb(make_ole(vec_stream, default_spec()))};
  auto res{cppxls::reader::parse_worksheet(wb, 0)};
  if (!res) {
    std::println("parse failed: {}", res.error().str_message);
    return 1;
  }
  if (res->vec_rows[0].vec_cells.size() != 5
      || cppxls::reader::worksheet_col_count(*res) != 6) {
    std::println("deferred row shape cells {} cols {}",
                 res->vec_rows[0].vec_cells.size(),
                 cppxls::reader::worksheet_col_count(*res));
    return 1;
  }
  struct WantCol {
    std::uint16_t u2_col;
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
    const cppxls::reader::Cell* p{sheet_cell(*res, 0, want.u2_col)};
    if (p == nullptr) {
      std::println("cell col {} missing", want.u2_col);
      return 1;
    }
    const cppxls::reader::CellText txt{cppxls::reader::cell_text(wb, *p)};
    if (txt.str_value != want.ch_text || txt.b_quoted != want.b_quoted
        || p->u4_rowspan != want.u4_rows || p->u4_colspan != want.u4_cols) {
      std::println("col {} text {} quoted {} rowspan {} colspan {}",
                   want.u2_col, txt.str_value, txt.b_quoted, p->u4_rowspan,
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
  const cppxls::reader::Workbook wb{open_wb(make_ole(vec_stream, default_spec()))};
  auto res{cppxls::reader::parse_worksheet(wb, 0)};
  if (!res) {
    std::println("parse failed: {}", res.error().str_message);
    return 1;
  }
  const cppxls::reader::Cell* p{sheet_cell(*res, 0, 0)};
  if (p == nullptr || p->e_id != cppxls::reader::Record::kFormula) {
    std::println("col0 missing or not formula");
    return 1;
  }
  const cppxls::reader::CellText txt{cppxls::reader::cell_text(wb, *p)};
  if (txt.str_value != "X" || !txt.b_quoted) {
    std::println("col0 text [{}] quoted {}", txt.str_value, txt.b_quoted);
    return 1;
  }
  if (res->vec_rows[0].vec_cells.size() != 3
      || cppxls::reader::worksheet_col_count(*res) != 6) {
    std::println("shape cells {} cols {}", res->vec_rows[0].vec_cells.size(),
                 cppxls::reader::worksheet_col_count(*res));
    return 1;
  }
  return 0;
}

auto case_write_fast_parity() -> int {
  const auto fn_build{[]() -> cppxls::writer::WriteWorkbook {
    cppxls::writer::WriteWorkbook wb;
    cppxls::writer::WriteSheet sheet1;
    sheet1.str_name = "\xE6\x95\xB0\xE6\x8D\xAE";
    sheet1.vec_cells = {
        cppxls::writer::WriteCell{.u2_row = 0, .u2_col = 0,
                                  .opt_str = std::string{"\xE6\xA0\x87\xE9\xA2\x98"}},
        cppxls::writer::WriteCell{.u2_row = 0, .u2_col = 1, .fp8_value = 1.5},
        cppxls::writer::WriteCell{.u2_row = 0, .u2_col = 1, .fp8_value = 2.5},
        cppxls::writer::WriteCell{.u2_row = 1, .u2_col = 0,
                                  .opt_str = std::string{"B"}},
    };
    sheet1.vec_merges = {cppxls::core::MergeRange{0, 0, 0, 1},
                         cppxls::core::MergeRange{1, 1, 0, 2}};
    cppxls::writer::WriteSheet sheet2;
    sheet2.str_name = "Merges";
    for (std::uint16_t u2_i{0}; u2_i < 1032; ++u2_i) {
      sheet2.vec_merges.push_back(
          cppxls::core::MergeRange{u2_i, u2_i, 0, 1});
    }
    cppxls::writer::WriteSheet sheet3;
    sheet3.str_name = "Sparse";
    sheet3.vec_merges = {cppxls::core::MergeRange{0, 2, 0, 2}};
    wb.vec_sheets = {std::move(sheet1), std::move(sheet2), std::move(sheet3)};
    return wb;
  }};
  const cppxls::writer::WriteWorkbook wb{fn_build()};
  const auto res_full{cppxls::writer::write_workbook_bytes(wb)};
  const auto res_fast{cppxls::writer::write_workbook_bytes(
      wb, cppxls::writer::SaveMode::eFastWrite)};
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
  const cppxls::reader::Workbook wb2{open_wb(*res_fast)};
  auto res1{cppxls::reader::parse_worksheet(wb2, 0)};
  if (!res1 || res1->vec_merges.size() != 2) {
    std::println("sheet0 wrong");
    return 1;
  }
  const cppxls::reader::Cell* p{sheet_cell(*res1, 0, 1)};
  if (p == nullptr || p->fp8_value != 2.5) {
    std::println("dup col not last-wins");
    return 1;
  }
  auto res2{cppxls::reader::parse_worksheet(wb2, 1)};
  if (!res2 || res2->vec_merges.size() != 1032) {
    std::println("sheet1 merges {}", res2 ? res2->vec_merges.size() : 0);
    return 1;
  }
  return 0;
}

auto case_write_fast_unsorted() -> int {
  cppxls::writer::WriteWorkbook wb;
  cppxls::writer::WriteSheet sheet;
  sheet.str_name = "S";
  sheet.vec_cells = {
      cppxls::writer::WriteCell{.u2_row = 1, .u2_col = 0, .fp8_value = 1.0},
      cppxls::writer::WriteCell{.u2_row = 0, .u2_col = 0, .fp8_value = 2.0},
  };
  wb.vec_sheets = {sheet};
  const auto res_fast{cppxls::writer::write_workbook_bytes(
      wb, cppxls::writer::SaveMode::eFastWrite)};
  if (res_fast ||
      res_fast.error().u1_code != cppxls::core::ErrorCode::kInvalid) {
    std::println("unsorted accepted by fast mode");
    return 1;
  }
  const auto res_full{cppxls::writer::write_workbook_bytes(wb)};
  if (!res_full) {
    std::println("full mode rejected unsorted: {}",
                 res_full.error().str_message);
    return 1;
  }
  std::ranges::sort(sheet.vec_cells, {}, [](const cppxls::writer::WriteCell& c) {
    return std::pair{c.u2_row, c.u2_col};
  });
  wb.vec_sheets = {sheet};
  const auto res_fast_sorted{cppxls::writer::write_workbook_bytes(
      wb, cppxls::writer::SaveMode::eFastWrite)};
  if (!res_fast_sorted || *res_fast_sorted != *res_full) {
    std::println("sorted fast bytes differ from full");
    return 1;
  }
  return 0;
}

auto case_write_fast_no_validate() -> int {
  cppxls::writer::WriteWorkbook wb;
  cppxls::writer::WriteSheet sheet;
  sheet.str_name = "S";
  sheet.vec_merges = {cppxls::core::MergeRange{3, 2, 0, 0}};
  wb.vec_sheets = {sheet};
  const auto res_full{cppxls::writer::write_workbook_bytes(wb)};
  if (res_full ||
      res_full.error().u1_code != cppxls::core::ErrorCode::kInvalid) {
    std::println("full mode accepted inverted merge");
    return 1;
  }
  const auto res_fast{cppxls::writer::write_workbook_bytes(
      wb, cppxls::writer::SaveMode::eFastWrite)};
  if (!res_fast) {
    std::println("fast mode rejected: {}", res_fast.error().str_message);
    return 1;
  }
  const cppxls::reader::Workbook wb2{open_wb(*res_fast)};
  auto res{cppxls::reader::parse_worksheet(wb2, 0)};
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

constexpr std::array<std::string_view, 64> karr_cases{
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
    "write_fast_parity", "write_fast_unsorted", "write_fast_no_validate"};

auto run_case(std::string_view str_case) -> int {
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
