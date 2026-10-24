import std;

#include "reader/biff.hpp"
#include "reader/ole.hpp"
#include "synth.hpp"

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

}

constexpr std::array<std::string_view, 42> karr_cases{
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
    "fast_truncated"};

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
