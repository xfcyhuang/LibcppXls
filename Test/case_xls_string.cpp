import std;
import cppxls.core;
import cppxls.xls;
import cppxls.test.fixture;

#include "unit_cases.hpp"
#include "unit_common.hpp"

namespace cppxls::test::unit {

namespace {

auto fn_biff5_book(std::uint16_t u2_codepage, std::string_view str_sheet,
                   std::vector<std::byte> vec_globals_extra,
                   std::vector<std::byte> vec_sheet) -> std::vector<std::byte> {
  const auto fn_bof5{[](std::uint16_t u2_dt) -> std::vector<std::byte> {
    ByteBuilder bb_out{};
    fn_bb_u2(bb_out, kU2Biff5);
    fn_bb_u2(bb_out, u2_dt);
    return rec(kU2RecBof, fn_bb_take(bb_out));
  }};
  const auto fn_boundsheet{[str_sheet](std::uint32_t u4_pos)
                               -> std::vector<std::byte> {
    ByteBuilder bb_bs{};
    fn_bb_u4(bb_bs, u4_pos);
    fn_bb_u1(bb_bs, 0);
    fn_bb_u1(bb_bs, 0);
    fn_bb_u1(bb_bs, static_cast<std::uint8_t>(str_sheet.size()));
    fn_bb_raw(bb_bs, str_sheet);
    return rec(kU2RecBoundsheet, fn_bb_take(bb_bs));
  }};
  ByteBuilder bb_cp{};
  fn_bb_u2(bb_cp, u2_codepage);
  const std::vector<std::byte> vec_cp{rec(kU2RecCodepage, fn_bb_take(bb_cp))};
  const std::size_t st_sheet_pos{
      fn_bof5(kU2SubGlobals).size() + fn_boundsheet(0).size() + vec_cp.size()
      + vec_globals_extra.size() + eof_rec().size()};
  return make_ole(
      join({fn_bof5(kU2SubGlobals),
            fn_boundsheet(static_cast<std::uint32_t>(st_sheet_pos)), vec_cp,
            std::move(vec_globals_extra), eof_rec(), fn_bof5(kU2SubSheet),
            std::move(vec_sheet), eof_rec()}),
      default_spec());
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
  std::vector<std::byte> vec_out{};
  for (const char ch_in : str_raw) {
    vec_out.push_back(static_cast<std::byte>(ch_in));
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
  std::vector<std::vector<std::byte>> vec_bodies{};
  ByteBuilder bb_cur{};
  fn_bb_u4(bb_cur, static_cast<std::uint32_t>(vec_entries.size()));
  fn_bb_u4(bb_cur, static_cast<std::uint32_t>(vec_entries.size()));
  for (const XlEntry& xlentry_in : vec_entries) {
    std::size_t st_rest{0};
    for (const XlSeg& xlseg_in : xlentry_in.vec_segs) {
      st_rest += xlseg_in.st_chars;
    }
    const std::size_t st_head{xlentry_in.vec_raw.size() - st_rest};
    const std::size_t st_head_bytes{st_head * (xlentry_in.b_wide_head ? 2 : 1) +
                                    9};
    if (bb_cur.vec_bytes.size() + st_head_bytes > kStSstRecMax) {
      vec_bodies.push_back(fn_bb_take(bb_cur));
      bb_cur = ByteBuilder{};
    }
    fn_bb_u2(bb_cur, static_cast<std::uint16_t>(xlentry_in.vec_raw.size()));
    fn_bb_u1(
        bb_cur,
        static_cast<std::uint8_t>(xlentry_in.b_wide_head ? 0x01 : 0x00) |
            static_cast<std::uint8_t>(xlentry_in.st_runs > 0 ? 0x08 : 0x00) |
            static_cast<std::uint8_t>(xlentry_in.st_ext > 0 ? 0x04 : 0x00));
    if (xlentry_in.st_runs > 0) {
      fn_bb_u2(bb_cur, static_cast<std::uint16_t>(xlentry_in.st_runs));
    }
    if (xlentry_in.st_ext > 0) {
      fn_bb_u4(bb_cur, static_cast<std::uint32_t>(xlentry_in.st_ext));
    }
    fn_xl_put_chars(bb_cur, std::span{xlentry_in.vec_raw}.first(st_head),
                    xlentry_in.b_wide_head);
    std::size_t st_off{st_head};
    for (const XlSeg& xlseg_in : xlentry_in.vec_segs) {
      if (!bb_cur.vec_bytes.empty()) {
        vec_bodies.push_back(fn_bb_take(bb_cur));
        bb_cur = ByteBuilder{};
      }
      fn_bb_u1(bb_cur, xlseg_in.b_wide ? 0x01 : 0x00);
      if (!xlseg_in.b_flag_only) {
        fn_xl_put_chars(
            bb_cur,
            std::span{xlentry_in.vec_raw}.subspan(st_off, xlseg_in.st_chars),
            xlseg_in.b_wide);
        st_off += xlseg_in.st_chars;
      }
    }
    ByteBuilder bb_tail{};
    if (xlentry_in.st_runs > 0) {
      const std::size_t st_run_len{xlentry_in.vec_raw.size() /
                                   xlentry_in.st_runs};
      for (std::size_t st_r{0}; st_r < xlentry_in.st_runs; ++st_r) {
        fn_bb_u2(bb_tail, static_cast<std::uint16_t>(st_r * st_run_len));
        fn_bb_u2(bb_tail, 1);
      }
    }
    for (std::size_t st_i{0}; st_i < xlentry_in.st_ext; ++st_i) {
      fn_bb_u1(bb_tail, static_cast<std::uint8_t>(0x5A + st_i));
    }
    const std::size_t st_keep{
        xlentry_in.st_tail_cut == kStNoCut
            ? bb_tail.vec_bytes.size()
            : std::min(xlentry_in.st_tail_cut, bb_tail.vec_bytes.size())};
    bb_cur.vec_bytes.insert(bb_cur.vec_bytes.end(), bb_tail.vec_bytes.begin(),
                            bb_tail.vec_bytes.begin() + st_keep);
    if (st_keep < bb_tail.vec_bytes.size()) {
      vec_bodies.push_back(fn_bb_take(bb_cur));
      bb_cur = ByteBuilder{};
      bb_cur.vec_bytes.assign(bb_tail.vec_bytes.begin() + st_keep,
                              bb_tail.vec_bytes.end());
    }
  }
  vec_bodies.push_back(fn_bb_take(bb_cur));
  std::vector<std::vector<std::byte>> vec_recs{};
  vec_recs.push_back(rec(kU2RecSst, std::move(vec_bodies.front())));
  for (std::size_t st_i{1}; st_i < vec_bodies.size(); ++st_i) {
    vec_recs.push_back(rec(kU2RecContinue, std::move(vec_bodies[st_i])));
  }
  return vec_recs;
}

auto fn_xl_open_sst(const std::vector<XlEntry>& vec_entries)
    -> std::optional<std::vector<std::string>> {
  std::vector<std::vector<std::byte>> vec_parts{};
  vec_parts.push_back(bof_globals());
  vec_parts.push_back(boundsheet(0));
  for (const std::vector<std::byte>& vec_r : fn_xl_sst_chain(vec_entries)) {
    vec_parts.push_back(vec_r);
  }
  vec_parts.push_back(eof_rec());
  auto res_open{cppxls::xls::open_workbook_buffer(
      make_ole(join(std::move(vec_parts)), default_spec()))};
  if (!res_open) {
    std::println("compressed sst open failed: {}",
                 res_open.error().str_message);
    return std::nullopt;
  }
  return std::move(res_open->vec_sst);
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

}

auto case_sst_cont_flag() -> int {
  ByteBuilder bb_sst{};
  fn_bb_u4(bb_sst, 1);
  fn_bb_u4(bb_sst, 1);
  fn_bb_u2(bb_sst, 8);
  fn_bb_u1(bb_sst, 0);
  fn_bb_raw(bb_sst, "ABCD");
  ByteBuilder bb_cont{};
  fn_bb_u1(bb_cont, 0x08);
  fn_bb_raw(bb_cont, "EFGH");
  const std::vector<std::byte> vec_stream{
      join({bof_globals(), pad_rec(kStPad), boundsheet(4229),
            rec(kU2RecSst, fn_bb_take(bb_sst)),
            rec(kU2RecContinue, fn_bb_take(bb_cont)), eof_rec()})};
  auto res_wb{open_wb(make_ole(vec_stream, default_spec()))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb_open{std::move(*res_wb)};
  if (wb_open.vec_sst.size() != 1 || wb_open.vec_sst[0] != "ABCDEFGH") {
    std::println("sst size {} [0]={}", wb_open.vec_sst.size(),
                 wb_open.vec_sst.empty() ? "?" : wb_open.vec_sst[0]);
    return 1;
  }
  return 0;
}

auto case_sst_continue_oob() -> int {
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
  const std::vector<std::byte> vec_stream{join(
      {bof_globals(), boundsheet(0), rec(kU2RecSst, fn_bb_take(bb_sst)),
       rec(kU2RecContinue, fn_bb_take(bb_c1)),
       rec(kU2RecContinue, fn_bb_take(bb_c2)), eof_rec(), pad_rec(kStPad)})};
  auto res_wb{open_wb(make_ole(vec_stream, default_spec()))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb_open{std::move(*res_wb)};
  if (wb_open.vec_sst.size() != 1 || wb_open.vec_sst[0] != "AB") {
    std::println("sst size {} [0]={}", wb_open.vec_sst.size(),
                 wb_open.vec_sst.empty() ? "?" : wb_open.vec_sst[0]);
    return 1;
  }
  return 0;
}

auto case_sst_richrun_continue() -> int {
  ByteBuilder bb_sst{};
  fn_bb_u4(bb_sst, 2);
  fn_bb_u4(bb_sst, 2);
  fn_bb_u2(bb_sst, 3);
  fn_bb_u1(bb_sst, 0x08);
  fn_bb_u2(bb_sst, 2);
  fn_bb_raw(bb_sst, "AAA");
  fn_bb_u2(bb_sst, 0);
  fn_bb_u2(bb_sst, 0);
  ByteBuilder bb_cont{};
  fn_bb_u2(bb_cont, 1);
  fn_bb_u2(bb_cont, 1);
  fn_bb_u2(bb_cont, 2);
  fn_bb_u1(bb_cont, 0);
  fn_bb_raw(bb_cont, "BB");
  const std::vector<std::byte> vec_stream{join(
      {bof_globals(), boundsheet(0), rec(kU2RecSst, fn_bb_take(bb_sst)),
       rec(kU2RecContinue, fn_bb_take(bb_cont)), eof_rec(), pad_rec(kStPad)})};
  auto res_wb{open_wb(make_ole(vec_stream, default_spec()))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb_open{std::move(*res_wb)};
  if (wb_open.vec_sst.size() != 2 || wb_open.vec_sst[0] != "AAA" ||
      wb_open.vec_sst[1] != "BB") {
    std::println(
        "sst size {} [0]={} [1]={}", wb_open.vec_sst.size(),
        wb_open.vec_sst.size() > 0 ? wb_open.vec_sst[0] : std::string{"?"},
        wb_open.vec_sst.size() > 1 ? wb_open.vec_sst[1] : std::string{"?"});
    return 1;
  }
  return 0;
}

auto case_sst_phonetic_continue() -> int {
  ByteBuilder bb_sst{};
  fn_bb_u4(bb_sst, 2);
  fn_bb_u4(bb_sst, 2);
  fn_bb_u2(bb_sst, 3);
  fn_bb_u1(bb_sst, 0x04);
  fn_bb_u4(bb_sst, 8);
  fn_bb_raw(bb_sst, "AAA");
  fn_bb_u1(bb_sst, 0x11);
  fn_bb_u1(bb_sst, 0x22);
  ByteBuilder bb_cont{};
  fn_bb_u1(bb_cont, 0x33);
  fn_bb_u1(bb_cont, 0x44);
  fn_bb_u1(bb_cont, 0x55);
  fn_bb_u1(bb_cont, 0x66);
  fn_bb_u1(bb_cont, 0x77);
  fn_bb_u1(bb_cont, 0x88);
  fn_bb_u2(bb_cont, 2);
  fn_bb_u1(bb_cont, 0);
  fn_bb_raw(bb_cont, "CC");
  const std::vector<std::byte> vec_stream{join(
      {bof_globals(), boundsheet(0), rec(kU2RecSst, fn_bb_take(bb_sst)),
       rec(kU2RecContinue, fn_bb_take(bb_cont)), eof_rec(), pad_rec(kStPad)})};
  auto res_wb{open_wb(make_ole(vec_stream, default_spec()))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb_open{std::move(*res_wb)};
  if (wb_open.vec_sst.size() != 2 || wb_open.vec_sst[0] != "AAA" ||
      wb_open.vec_sst[1] != "CC") {
    std::println(
        "sst size {} [0]={} [1]={}", wb_open.vec_sst.size(),
        wb_open.vec_sst.size() > 0 ? wb_open.vec_sst[0] : std::string{"?"},
        wb_open.vec_sst.size() > 1 ? wb_open.vec_sst[1] : std::string{"?"});
    return 1;
  }
  return 0;
}

auto case_sst_astral() -> int {
  ByteBuilder bb_sst{};
  fn_bb_u4(bb_sst, 2);
  fn_bb_u4(bb_sst, 2);
  fn_bb_u2(bb_sst, 2);
  fn_bb_u1(bb_sst, 0x01);
  fn_bb_u2(bb_sst, 0xD83D);
  fn_bb_u2(bb_sst, 0xDE00);
  fn_bb_u2(bb_sst, 2);
  fn_bb_u1(bb_sst, 0);
  fn_bb_raw(bb_sst, "BB");
  const std::vector<std::byte> vec_stream{
      join({bof_globals(), boundsheet(0), rec(kU2RecSst, fn_bb_take(bb_sst)),
            eof_rec(), pad_rec(kStPad)})};
  auto res_wb{open_wb(make_ole(vec_stream, default_spec()))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb_open{std::move(*res_wb)};
  if (wb_open.vec_sst.size() != 2 || wb_open.vec_sst[0] != "\xF0\x9F\x98\x80" ||
      wb_open.vec_sst[1] != "BB") {
    std::println(
        "sst size {} [0]={} [1]={}", wb_open.vec_sst.size(),
        wb_open.vec_sst.size() > 0 ? wb_open.vec_sst[0] : std::string{"?"},
        wb_open.vec_sst.size() > 1 ? wb_open.vec_sst[1] : std::string{"?"});
    return 1;
  }
  return 0;
}

auto case_sst_flag_only_cont() -> int {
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
  auto res_wb{open_wb(make_ole(vec_stream, default_spec()))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb_open{std::move(*res_wb)};
  if (wb_open.vec_sst.size() != 1 || wb_open.vec_sst[0] != "AB") {
    std::println("sst size {} [0]={}", wb_open.vec_sst.size(),
                 wb_open.vec_sst.empty() ? "?" : wb_open.vec_sst[0]);
    return 1;
  }
  return 0;
}

auto case_sst_lone_hi_surrogate() -> int {
  ByteBuilder bb_sst{};
  fn_bb_u4(bb_sst, 2);
  fn_bb_u4(bb_sst, 2);
  fn_bb_u2(bb_sst, 1);
  fn_bb_u1(bb_sst, 0x01);
  fn_bb_u2(bb_sst, 0xD83D);
  fn_bb_u2(bb_sst, 2);
  fn_bb_u1(bb_sst, 0);
  fn_bb_raw(bb_sst, "XY");
  const std::vector<std::byte> vec_stream{
      join({bof_globals(), pad_rec(kStPad), boundsheet(4229),
            rec(kU2RecSst, fn_bb_take(bb_sst)), eof_rec()})};
  auto res_wb{open_wb(make_ole(vec_stream, default_spec()))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb_open{std::move(*res_wb)};
  if (wb_open.vec_sst.size() != 2 || wb_open.vec_sst[0] != "\xEF\xBF\xBD" ||
      wb_open.vec_sst[1] != "XY") {
    std::println(
        "sst size {} [0]={} [1]={}", wb_open.vec_sst.size(),
        wb_open.vec_sst.size() > 0 ? wb_open.vec_sst[0] : std::string{"?"},
        wb_open.vec_sst.size() > 1 ? wb_open.vec_sst[1] : std::string{"?"});
    return 1;
  }
  return 0;
}

auto case_sst_count_mismatch() -> int {
  ByteBuilder bb_sst{};
  fn_bb_u4(bb_sst, 2);
  fn_bb_u4(bb_sst, 2);
  fn_bb_u2(bb_sst, 1);
  fn_bb_u1(bb_sst, 0);
  fn_bb_raw(bb_sst, "Q");
  const std::vector<std::byte> vec_stream{
      join({bof_globals(), pad_rec(kStPad), boundsheet(4229),
            rec(kU2RecSst, fn_bb_take(bb_sst)), eof_rec()})};
  auto res_open{
      cppxls::xls::open_workbook_buffer(make_ole(vec_stream, default_spec()))};
  if (res_open || res_open.error().e_code != cppxls::core::ErrorCode::kParse) {
    std::println("open rc {}",
                 res_open ? 0 : static_cast<int>(res_open.error().e_code));
    return 1;
  }
  return 0;
}

auto case_biff5_cp1252() -> int {
  ByteBuilder bb_bof5g{};
  fn_bb_u2(bb_bof5g, kU2Biff5);
  fn_bb_u2(bb_bof5g, kU2SubGlobals);
  ByteBuilder bb_bof5s{};
  fn_bb_u2(bb_bof5s, kU2Biff5);
  fn_bb_u2(bb_bof5s, kU2SubSheet);
  ByteBuilder bb_cp{};
  fn_bb_u2(bb_cp, 1252);
  ByteBuilder bb_label{};
  fn_bb_u2(bb_label, 0);
  fn_bb_u2(bb_label, 0);
  fn_bb_u2(bb_label, 0);
  fn_bb_u2(bb_label, 3);
  fn_bb_u1(bb_label, 0x93);
  fn_bb_raw(bb_label, "A");
  fn_bb_u1(bb_label, 0x80);
  ByteBuilder bb_sheet5{};
  fn_bb_u4(bb_sheet5, 30);
  fn_bb_u1(bb_sheet5, 0);
  fn_bb_u1(bb_sheet5, 0);
  fn_bb_u1(bb_sheet5, 1);
  fn_bb_raw(bb_sheet5, "S");
  const std::vector<std::byte> vec_stream{
      join({rec(kU2RecBof, fn_bb_take(bb_bof5g)),
            rec(kU2RecBoundsheet, fn_bb_take(bb_sheet5)),
            rec(kU2RecCodepage, fn_bb_take(bb_cp)), eof_rec(),
            rec(kU2RecBof, fn_bb_take(bb_bof5s)),
            rec(kU2RecLabel, fn_bb_take(bb_label)), eof_rec()})};
  auto res_wb{open_wb(make_ole(vec_stream, default_spec()))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb_open{std::move(*res_wb)};
  if (wb_open.vec_sheets.size() != 1 || wb_open.vec_sheets[0].str_name != "S") {
    std::println("sheet name mismatch");
    return 1;
  }
  auto res_parse{cppxls::xls::parse_worksheet(wb_open, 0)};
  if (!res_parse) {
    std::println("parse failed: {}", res_parse.error().str_message);
    return 1;
  }
  const cppxls::core::Cell* p_cell{sheet_cell(*res_parse, 0, 0)};
  if (p_cell == nullptr || !p_cell->opt_str ||
      *p_cell->opt_str != "\xE2\x80\x9C"
                          "A"
                          "\xE2\x82\xAC") {
    std::println("cell string {}", p_cell != nullptr && p_cell->opt_str
                                       ? *p_cell->opt_str
                                       : std::string{"<none>"});
    return 1;
  }
  return 0;
}

auto case_biff8_latin1_compressed() -> int {
  ByteBuilder bb_bs{};
  fn_bb_u4(bb_bs, 0);
  fn_bb_u1(bb_bs, 0);
  fn_bb_u1(bb_bs, 0);
  fn_bb_u1(bb_bs, 1);
  fn_bb_u1(bb_bs, 0);
  fn_bb_u1(bb_bs, 0x80);
  ByteBuilder bb_sst{};
  fn_bb_u4(bb_sst, 1);
  fn_bb_u4(bb_sst, 1);
  fn_bb_u2(bb_sst, 3);
  fn_bb_u1(bb_sst, 0);
  fn_bb_u1(bb_sst, 0x27);
  fn_bb_u1(bb_sst, 0x92);
  fn_bb_u1(bb_sst, 0x27);
  const std::vector<std::byte> vec_stream{
      join({bof_globals(), rec(kU2RecBoundsheet, fn_bb_take(bb_bs)),
            rec(kU2RecSst, fn_bb_take(bb_sst)), eof_rec(), pad_rec(kStPad)})};
  auto res_wb{open_wb(make_ole(vec_stream, default_spec()))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb_open{std::move(*res_wb)};
  if (wb_open.vec_sheets.size() != 1 ||
      wb_open.vec_sheets[0].str_name != "\xC2\x80") {
    std::println("sheet name {}", wb_open.vec_sheets.empty()
                                      ? std::string{"?"}
                                      : wb_open.vec_sheets[0].str_name);
    return 1;
  }
  if (wb_open.vec_sst.size() != 1 || wb_open.vec_sst[0] != "'\xC2\x92'") {
    std::println("sst size {} [0]={}", wb_open.vec_sst.size(),
                 wb_open.vec_sst.empty() ? "?" : wb_open.vec_sst[0]);
    return 1;
  }
  return 0;
}

auto case_biff5_nocodepage_latin1() -> int {
  ByteBuilder bb_bof5g{};
  fn_bb_u2(bb_bof5g, kU2Biff5);
  fn_bb_u2(bb_bof5g, kU2SubGlobals);
  ByteBuilder bb_sheet5{};
  fn_bb_u4(bb_sheet5, 30);
  fn_bb_u1(bb_sheet5, 0);
  fn_bb_u1(bb_sheet5, 0);
  fn_bb_u1(bb_sheet5, 2);
  fn_bb_u1(bb_sheet5, 0x27);
  fn_bb_u1(bb_sheet5, 0x92);
  const std::vector<std::byte> vec_stream{
      join({rec(kU2RecBof, fn_bb_take(bb_bof5g)),
            rec(kU2RecBoundsheet, fn_bb_take(bb_sheet5)), eof_rec(),
            rec(kU2RecBof, fn_bb_take(bb_bof5g)), eof_rec()})};
  auto res_wb{open_wb(make_ole(vec_stream, default_spec()))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb_open{std::move(*res_wb)};
  if (wb_open.u2_codepage != 0 || wb_open.vec_sheets.size() != 1 ||
      wb_open.vec_sheets[0].str_name != "'\xC2\x92") {
    std::println("codepage {} name {}", wb_open.u2_codepage,
                 wb_open.vec_sheets.empty() ? std::string{"?"}
                                            : wb_open.vec_sheets[0].str_name);
    return 1;
  }
  return 0;
}

auto case_biff5_codepage() -> int {
  const auto fn_label5{[](std::uint16_t u2_row,
                          std::string_view str_raw) -> std::vector<std::byte> {
    ByteBuilder bb_out{};
    fn_bb_u2(bb_out, u2_row);
    fn_bb_u2(bb_out, 0);
    fn_bb_u2(bb_out, 0);
    fn_bb_u2(bb_out, static_cast<std::uint16_t>(str_raw.size()));
    fn_bb_raw(bb_out, str_raw);
    return rec(kU2RecLabel, fn_bb_take(bb_out));
  }};
  const auto fn_formula5{[](std::uint16_t u2_row, std::string_view str_rgce,
                            bool b_string) -> std::vector<std::byte> {
    ByteBuilder bb_out{};
    fn_bb_u2(bb_out, u2_row);
    fn_bb_u2(bb_out, 1);
    fn_bb_u2(bb_out, 0);
    if (b_string) {
      for (std::size_t st_i{0}; st_i < 6; ++st_i) {
        fn_bb_u1(bb_out, 0);
      }
      fn_bb_u1(bb_out, 0xFF);
      fn_bb_u1(bb_out, 0xFF);
    } else {
      fn_bb_f8(bb_out, 1.0);
    }
    fn_bb_u2(bb_out, 0x0003);
    fn_bb_u4(bb_out, 0);
    fn_bb_u2(bb_out, static_cast<std::uint16_t>(str_rgce.size()));
    fn_bb_raw(bb_out, str_rgce);
    return rec(kU2RecFormula, fn_bb_take(bb_out));
  }};
  const auto fn_cell{[](const cppxls::core::Worksheet& ws_source,
                        std::uint32_t u4_row,
                        std::uint32_t u4_col) -> std::string {
    const cppxls::core::Cell* p_cell{sheet_cell(ws_source, u4_row, u4_col)};
    return p_cell != nullptr && p_cell->opt_str ? *p_cell->opt_str
                                                : std::string{"<none>"};
  }};
  const auto fn_formula{[](const cppxls::core::Worksheet& ws_source,
                           std::uint32_t u4_row) -> std::string {
    const cppxls::core::Cell* p_cell{sheet_cell(ws_source, u4_row, 1)};
    return p_cell != nullptr && p_cell->opt_formula ? *p_cell->opt_formula
                                                    : std::string{"<none>"};
  }};
  const auto fn_parse{[](const cppxls::core::Workbook& wb_source)
                          -> cppxls::core::Result<cppxls::core::Worksheet> {
    auto res_parse{cppxls::xls::parse_worksheet(wb_source, 0)};
    if (!res_parse) {
      std::println("parse failed: {}", res_parse.error().str_message);
    }
    return res_parse;
  }};
  std::size_t st_bad{0};
  const auto fn_expect{[&](std::string_view str_what, std::string_view str_got,
                          std::string_view str_want) -> void {
    if (str_got != str_want) {
      std::println("{}: got [{}] want [{}]", str_what, str_got, str_want);
      st_bad += 1;
    }
  }};
  const std::array<std::pair<std::string_view, std::string_view>, 9> arr_936{{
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
      arr_936_formula{{
          {"\x17\x04\xD6\xD0\xCE\xC4", "\"\xE4\xB8\xAD\xE6\x96\x87\""},
          {"\x17\x04\xB2\xE2\xCA\xD4\x17\x04\xCE\xC4\xB1\xBE\x08",
           "\"\xE6\xB5\x8B\xE8\xAF\x95\"&\"\xE6\x96\x87\xE6\x9C\xAC\""},
          {"\x17\x03\xD6\x20\x41", "\"\xEF\xBF\xBD A\""}}};
  std::vector<std::vector<std::byte>> vec_records{};
  for (std::size_t st_i{0}; st_i < arr_936.size(); ++st_i) {
    vec_records.push_back(
        fn_label5(static_cast<std::uint16_t>(st_i), arr_936[st_i].first));
  }
  for (std::size_t st_i{0}; st_i < arr_936_formula.size(); ++st_i) {
    vec_records.push_back(fn_formula5(static_cast<std::uint16_t>(20 + st_i),
                                      arr_936_formula[st_i].first, false));
  }
  ByteBuilder bb_label_cut{};
  fn_bb_u2(bb_label_cut, 30);
  fn_bb_u2(bb_label_cut, 0);
  fn_bb_u2(bb_label_cut, 0);
  fn_bb_u2(bb_label_cut, 3);
  fn_bb_raw(bb_label_cut, "\xD6");
  ByteBuilder bb_cont_text{};
  fn_bb_raw(bb_cont_text, "\xD0"
                          "A");
  ByteBuilder bb_label_cut_bad{};
  fn_bb_u2(bb_label_cut_bad, 31);
  fn_bb_u2(bb_label_cut_bad, 0);
  fn_bb_u2(bb_label_cut_bad, 0);
  fn_bb_u2(bb_label_cut_bad, 2);
  fn_bb_raw(bb_label_cut_bad, "\xD6");
  ByteBuilder bb_cont_space{};
  fn_bb_raw(bb_cont_space, "\x20");
  ByteBuilder bb_str_cut{};
  fn_bb_u2(bb_str_cut, 3);
  fn_bb_raw(bb_str_cut, "\xCE");
  ByteBuilder bb_cont_text2{};
  fn_bb_raw(bb_cont_text2, "\xC4"
                           "B");
  vec_records.push_back(rec(kU2RecLabel, fn_bb_take(bb_label_cut)));
  vec_records.push_back(rec(kU2RecContinue, fn_bb_take(bb_cont_text)));
  vec_records.push_back(rec(kU2RecLabel, fn_bb_take(bb_label_cut_bad)));
  vec_records.push_back(rec(kU2RecContinue, fn_bb_take(bb_cont_space)));
  vec_records.push_back(fn_formula5(32,
                                    "\x17\x02"
                                    "AB",
                                    true));
  vec_records.push_back(rec(kU2RecString, fn_bb_take(bb_str_cut)));
  vec_records.push_back(rec(kU2RecContinue, fn_bb_take(bb_cont_text2)));
  ByteBuilder bb_font5{};
  fn_bb_u2(bb_font5, 200);
  fn_bb_u2(bb_font5, 0);
  fn_bb_u2(bb_font5, 0x7FFF);
  fn_bb_u2(bb_font5, 400);
  fn_bb_u2(bb_font5, 0);
  fn_bb_u1(bb_font5, 0);
  fn_bb_u1(bb_font5, 0);
  fn_bb_u1(bb_font5, 0);
  fn_bb_u1(bb_font5, 0);
  fn_bb_u1(bb_font5, 4);
  fn_bb_raw(bb_font5, "\xCB\xCE\xCC\xE5");
  ByteBuilder bb_format5{};
  fn_bb_u2(bb_format5, 164);
  fn_bb_u1(bb_format5, 4);
  fn_bb_raw(bb_format5, "\xB8\xF1\xCA\xBD");
  const std::vector<std::byte> vec_ole936{
      fn_biff5_book(936, "\xD6\xD0\xCE\xC4\xB1\xED",
                    join({rec(kU2RecFont, fn_bb_take(bb_font5)),
                          rec(kU2RecFormat, fn_bb_take(bb_format5))}),
                    join(std::move(vec_records)))};
  auto res_wb936{open_wb_mode(vec_ole936, cppxls::core::OpenMode::kFull)};
  if (!res_wb936) {
    return 1;
  }
  auto res_wb936_fast{
      open_wb_mode(vec_ole936, cppxls::core::OpenMode::kFastRead)};
  if (!res_wb936_fast) {
    return 1;
  }
  const cppxls::core::Workbook wb_936{std::move(*res_wb936)};
  const cppxls::core::Workbook wb_936_fast{std::move(*res_wb936_fast)};
  if (wb_936.vec_sheets.empty() || wb_936_fast.vec_sheets.empty()) {
    std::println("cp936 sheet missing");
    return 1;
  }
  fn_expect("cp936 sheet name", wb_936.vec_sheets[0].str_name,
            "\xE4\xB8\xAD\xE6\x96\x87\xE8\xA1\xA8");
  fn_expect("cp936 fast sheet name", wb_936_fast.vec_sheets[0].str_name,
            "\xE4\xB8\xAD\xE6\x96\x87\xE8\xA1\xA8");
  fn_expect("cp936 font name",
            wb_936.vec_fonts.size() == 1 ? wb_936.vec_fonts[0].str_name
                                         : std::string{"<none>"},
            "\xE5\xAE\x8B\xE4\xBD\x93");
  fn_expect("cp936 format",
            wb_936.vec_formats.size() == 1 ? wb_936.vec_formats[0].str_value
                                           : std::string{"<none>"},
            "\xE6\xA0\xBC\xE5\xBC\x8F");
  auto res_ws936{fn_parse(wb_936)};
  if (!res_ws936) {
    return 1;
  }
  auto res_ws936_fast{fn_parse(wb_936_fast)};
  if (!res_ws936_fast) {
    return 1;
  }
  const cppxls::core::Worksheet ws_936{std::move(*res_ws936)};
  const cppxls::core::Worksheet ws_936_fast{std::move(*res_ws936_fast)};
  for (std::size_t st_i{0}; st_i < arr_936.size(); ++st_i) {
    fn_expect(std::format("cp936 label {}", st_i), fn_cell(ws_936, st_i, 0),
              arr_936[st_i].second);
    fn_expect(std::format("cp936 fast label {}", st_i),
              fn_cell(ws_936_fast, st_i, 0), arr_936[st_i].second);
  }
  for (std::size_t st_i{0}; st_i < arr_936_formula.size(); ++st_i) {
    fn_expect(std::format("cp936 formula {}", st_i),
              fn_formula(ws_936, static_cast<std::uint32_t>(20 + st_i)),
              arr_936_formula[st_i].second);
    fn_expect(std::format("cp936 fast formula {}", st_i),
              fn_formula(ws_936_fast, static_cast<std::uint32_t>(20 + st_i)),
              arr_936_formula[st_i].second);
  }
  fn_expect("cp936 label across continue", fn_cell(ws_936, 30, 0),
            "\xE4\xB8\xAD"
            "A");
  fn_expect("cp936 fast label across continue", fn_cell(ws_936_fast, 30, 0),
            "\xE4\xB8\xAD"
            "A");
  fn_expect("cp936 bad lead across continue", fn_cell(ws_936, 31, 0),
            "\xEF\xBF\xBD"
            " ");
  fn_expect("cp936 string result across continue", fn_cell(ws_936, 32, 1),
            "\xE6\x96\x87"
            "B");
  fn_expect("cp936 fast string result across continue",
            fn_cell(ws_936_fast, 32, 1),
            "\xE6\x96\x87"
            "B");
  if (!worksheets_equal(ws_936, ws_936_fast)) {
    std::println("cp936 fast mode differs from full mode");
    st_bad += 1;
  }
  const std::vector<std::byte> vec_ole1251{fn_biff5_book(
      1251, "S", {},
      join({fn_label5(0, "\xCF\xF0\xE8\xE2\xE5\xF2"),
            fn_label5(1, "A\xCF\xF0" "B"),
            fn_formula5(2, "\x17\x06\xCF\xF0\xE8\xE2\xE5\xF2", false)}))};
  auto res_wb1251{open_wb_mode(vec_ole1251, cppxls::core::OpenMode::kFull)};
  if (!res_wb1251) {
    return 1;
  }
  const cppxls::core::Workbook wb_1251{std::move(*res_wb1251)};
  auto res_ws1251{fn_parse(wb_1251)};
  if (!res_ws1251) {
    return 1;
  }
  const cppxls::core::Worksheet ws_1251{std::move(*res_ws1251)};
  fn_expect("cp1251 label", fn_cell(ws_1251, 0, 0),
            "\xD0\x9F\xD1\x80\xD0\xB8\xD0\xB2\xD0\xB5\xD1\x82");
  fn_expect("cp1251 mixed label", fn_cell(ws_1251, 1, 0),
            "A\xD0\x9F\xD1\x80"
            "B");
  fn_expect("cp1251 formula literal", fn_formula(ws_1251, 2),
            "\"\xD0\x9F\xD1\x80\xD0\xB8\xD0\xB2\xD0\xB5\xD1\x82\"");
  std::string str_all{};
  for (std::uint32_t u4_b{0}; u4_b < 256; ++u4_b) {
    str_all.push_back(static_cast<char>(u4_b));
  }
  const std::vector<std::byte> vec_ole1252{fn_biff5_book(
      1252, "S", {},
      join({fn_label5(0, "\x80"), fn_label5(1, "\x93"),
            fn_label5(2, "\x94"), fn_label5(3, str_all)}))};
  auto res_wb1252{open_wb_mode(vec_ole1252, cppxls::core::OpenMode::kFull)};
  if (!res_wb1252) {
    return 1;
  }
  const cppxls::core::Workbook wb_1252{std::move(*res_wb1252)};
  auto res_ws1252{fn_parse(wb_1252)};
  if (!res_ws1252) {
    return 1;
  }
  const cppxls::core::Worksheet ws_1252{std::move(*res_ws1252)};
  fn_expect("cp1252 byte 0x80", fn_cell(ws_1252, 0, 0), "\xE2\x82\xAC");
  fn_expect("cp1252 byte 0x93", fn_cell(ws_1252, 1, 0), "\xE2\x80\x9C");
  fn_expect("cp1252 byte 0x94", fn_cell(ws_1252, 2, 0), "\xE2\x80\x9D");
  constexpr std::array<std::uint16_t, 32> arr_cp1252{
      0x20AC, 0x0081, 0x201A, 0x0192, 0x201E, 0x2026, 0x2020, 0x2021,
      0x02C6, 0x2030, 0x0160, 0x2039, 0x0152, 0x008D, 0x017D, 0x008F,
      0x0090, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014,
      0x02DC, 0x2122, 0x0161, 0x203A, 0x0153, 0x009D, 0x017E, 0x0178};
  std::string str_want{};
  for (std::uint32_t u4_b{0}; u4_b < 256; ++u4_b) {
    const std::uint16_t u2_cp{u4_b < 0x80 || u4_b > 0x9F
                                  ? static_cast<std::uint16_t>(u4_b)
                                  : arr_cp1252[u4_b - 0x80]};
    cppxls::core::utf8_push(str_want, u2_cp);
  }
  const std::string str_got{fn_cell(ws_1252, 3, 0)};
  if (str_got != str_want) {
    const std::size_t st_diff{static_cast<std::size_t>(
        std::mismatch(str_got.begin(), str_got.end(), str_want.begin(),
                      str_want.end())
            .first
        - str_got.begin())};
    std::println("cp1252 all bytes: size {} want {} first diff at {}",
                 str_got.size(), str_want.size(), st_diff);
    st_bad += 1;
  }
  for (const std::uint16_t u2_cp : std::array<std::uint16_t, 2>{9999, 1}) {
    const std::vector<std::byte> vec_ole{
        fn_biff5_book(u2_cp, "S", {},
                      join({fn_label5(0, "\xD6\xD0"
                                         "A")}))};
    auto res_wb{open_wb_mode(vec_ole, cppxls::core::OpenMode::kFull)};
    if (!res_wb) {
      return 1;
    }
    const cppxls::core::Workbook wb_cur{std::move(*res_wb)};
    auto res_ws{fn_parse(wb_cur)};
    if (!res_ws) {
      return 1;
    }
    const cppxls::core::Worksheet ws_cur{std::move(*res_ws)};
    fn_expect(std::format("codepage {} latin1 fallback", u2_cp),
              fn_cell(ws_cur, 0, 0),
              "\xC3\x96\xC3\x90"
              "A");
  }
  return st_bad == 0 ? 0 : 1;
}

auto case_label_continue() -> int {
  ByteBuilder bb_label{};
  fn_bb_u2(bb_label, 0);
  fn_bb_u2(bb_label, 0);
  fn_bb_u2(bb_label, 0x000F);
  fn_bb_u2(bb_label, 6);
  fn_bb_u1(bb_label, 0x01);
  fn_bb_utf16(bb_label, u"ABC");
  ByteBuilder bb_cont{};
  fn_bb_u1(bb_cont, 0x01);
  fn_bb_utf16(bb_cont, u"DEF");
  const std::vector<std::byte> vec_stream{globals_then(
      join({bof_sheet(), rec(kU2RecLabel, fn_bb_take(bb_label)),
            rec(kU2RecContinue, fn_bb_take(bb_cont)), eof_rec()}))};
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
  if (p_cell == nullptr || !p_cell->opt_str || *p_cell->opt_str != "ABCDEF") {
    std::println("label continue [{}]", p_cell && p_cell->opt_str
                                            ? *p_cell->opt_str
                                            : std::string{"missing"});
    return 1;
  }
  return 0;
}

auto case_string_continue() -> int {
  const auto fn_formula{[]() -> std::vector<std::byte> {
    ByteBuilder bb_f{};
    fn_bb_u2(bb_f, 0);
    fn_bb_u2(bb_f, 0);
    fn_bb_u2(bb_f, 0);
    fn_bb_u1(bb_f, 0);
    fn_bb_u1(bb_f, 0);
    fn_bb_u1(bb_f, 0);
    fn_bb_u1(bb_f, 0);
    fn_bb_u1(bb_f, 0);
    fn_bb_u1(bb_f, 0);
    fn_bb_u1(bb_f, 0xFF);
    fn_bb_u1(bb_f, 0xFF);
    fn_bb_u2(bb_f, 0);
    fn_bb_u4(bb_f, 0);
    fn_bb_u2(bb_f, 0);
    return fn_bb_take(bb_f);
  }};
  ByteBuilder bb_str8{};
  fn_bb_u2(bb_str8, 6);
  fn_bb_u1(bb_str8, 0x01);
  fn_bb_utf16(bb_str8, u"ABC");
  ByteBuilder bb_cont8{};
  fn_bb_u1(bb_cont8, 0x01);
  fn_bb_utf16(bb_cont8, u"DEF");
  const std::vector<std::byte> vec_stream8{globals_then(
      join({bof_sheet(), rec(kU2RecFormula, fn_formula()),
            rec(kU2RecString, fn_bb_take(bb_str8)),
            rec(kU2RecContinue, fn_bb_take(bb_cont8)), eof_rec()}))};
  auto res_wb8{open_wb(make_ole(vec_stream8, default_spec()))};
  if (!res_wb8) {
    return 1;
  }
  const cppxls::core::Workbook wb_8{std::move(*res_wb8)};
  auto res_8{cppxls::xls::parse_worksheet(wb_8, 0)};
  if (!res_8) {
    std::println("parse failed: {}", res_8.error().str_message);
    return 1;
  }
  const cppxls::core::Cell* p_cell8{sheet_cell(*res_8, 0, 0)};
  if (p_cell8 == nullptr || !p_cell8->opt_str ||
      *p_cell8->opt_str != "ABCDEF") {
    std::println("string continue [{}]", p_cell8 && p_cell8->opt_str
                                             ? *p_cell8->opt_str
                                             : std::string{"missing"});
    return 1;
  }
  ByteBuilder bb_str_cut{};
  fn_bb_u2(bb_str_cut, 6);
  fn_bb_u1(bb_str_cut, 0x01);
  fn_bb_utf16(bb_str_cut, u"ABC");
  const std::vector<std::byte> vec_stream_cut{globals_then(
      join({bof_sheet(), rec(kU2RecFormula, fn_formula()),
            rec(kU2RecString, fn_bb_take(bb_str_cut)), eof_rec()}))};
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
  ByteBuilder bb_bof5g{};
  fn_bb_u2(bb_bof5g, kU2Biff5);
  fn_bb_u2(bb_bof5g, kU2SubGlobals);
  ByteBuilder bb_bof5s{};
  fn_bb_u2(bb_bof5s, kU2Biff5);
  fn_bb_u2(bb_bof5s, kU2SubSheet);
  ByteBuilder bb_str5{};
  fn_bb_u2(bb_str5, 4);
  fn_bb_raw(bb_str5, "AB");
  ByteBuilder bb_cont5{};
  fn_bb_raw(bb_cont5, "CD");
  const std::uint32_t u4_pos{25};
  const std::vector<std::byte> vec_stream5{join(
      {rec(kU2RecBof, fn_bb_take(bb_bof5g)), boundsheet(u4_pos), eof_rec(),
       rec(kU2RecBof, fn_bb_take(bb_bof5s)), rec(kU2RecFormula, fn_formula()),
       rec(kU2RecString, fn_bb_take(bb_str5)),
       rec(kU2RecContinue, fn_bb_take(bb_cont5)), eof_rec(), pad_rec(kStPad)})};
  auto res_wb5{open_wb(make_ole(vec_stream5, default_spec()))};
  if (!res_wb5) {
    return 1;
  }
  const cppxls::core::Workbook wb_5{std::move(*res_wb5)};
  auto res_5{cppxls::xls::parse_worksheet(wb_5, 0)};
  if (!res_5) {
    std::println("parse biff5 failed: {}", res_5.error().str_message);
    return 1;
  }
  const cppxls::core::Cell* p_cell5{sheet_cell(*res_5, 0, 0)};
  if (p_cell5 == nullptr || !p_cell5->opt_str || *p_cell5->opt_str != "ABCD") {
    std::println("string continue biff5 [{}]", p_cell5 && p_cell5->opt_str
                                                   ? *p_cell5->opt_str
                                                   : std::string{"missing"});
    return 1;
  }
  return 0;
}

auto case_xls_sst_compressed_batch() -> int {
  const auto fn_segs = [](std::initializer_list<std::string_view> vec_parts,
                          std::initializer_list<bool> vec_wide) {
    XlEntry xlentry_out{};
    std::size_t st_i{0};
    for (const auto& [str_p, b_wide] : std::views::zip(vec_parts, vec_wide)) {
      const std::vector<std::byte> vec_p{fn_str_bytes(str_p)};
      if (st_i == 0) {
        xlentry_out.b_wide_head = b_wide;
      } else {
        XlSeg xlseg_out{};
        xlseg_out.st_chars = vec_p.size();
        xlseg_out.b_wide = b_wide;
        xlentry_out.vec_segs.push_back(xlseg_out);
      }
      xlentry_out.vec_raw.insert(xlentry_out.vec_raw.end(), vec_p.begin(),
                                 vec_p.end());
      ++st_i;
    }
    return xlentry_out;
  };

  std::string str_all{};
  for (std::uint32_t u4_b{0}; u4_b < 256; ++u4_b) {
    str_all.push_back(static_cast<char>(u4_b));
  }
  std::string str_long(4096, 'x');
  str_long += "\xE9";
  str_long.append(4096, 'y');
  const std::string str_latin(4096, static_cast<char>(0xA5));
  const std::array<std::string, 22> arr_raw{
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
  const std::array<std::string_view, 16> arr_fixed{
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
  std::vector<XlEntry> vec_entries{};
  for (const std::string& str_raw : arr_raw) {
    XlEntry xlentry_out{};
    xlentry_out.vec_raw = fn_str_bytes(str_raw);
    vec_entries.push_back(xlentry_out);
    XlEntry xlentry_wide{xlentry_out};
    xlentry_wide.b_wide_head = true;
    vec_entries.push_back(std::move(xlentry_wide));
  }
  {
    XlEntry xlentry_out{};
    xlentry_out.vec_raw = fn_str_bytes(str_long);
    XlSeg xlseg_out{};
    xlseg_out.st_chars = str_long.size() - 4000;
    xlentry_out.vec_segs.push_back(xlseg_out);
    vec_entries.push_back(std::move(xlentry_out));
    XlEntry xlentry_latin{};
    xlentry_latin.vec_raw = fn_str_bytes(str_latin);
    vec_entries.push_back(std::move(xlentry_latin));
  }
  const std::optional<std::vector<std::string>> opt_edge{
      fn_xl_sst_read_back("edge set", vec_entries)};
  if (!opt_edge) {
    return 1;
  }
  for (std::size_t st_i{0}; st_i < arr_fixed.size(); ++st_i) {
    if ((*opt_edge)[st_i * 2] != arr_fixed[st_i] ||
        (*opt_edge)[st_i * 2 + 1] != arr_fixed[st_i]) {
      std::println("compressed sst fixed {}: got [{}] [{}] want [{}]", st_i,
                   fn_xl_hex((*opt_edge)[st_i * 2]),
                   fn_xl_hex((*opt_edge)[st_i * 2 + 1]),
                   fn_xl_hex(std::string{arr_fixed[st_i]}));
      return 1;
    }
  }
  if ((*opt_edge)[16 * 2] != std::string{"a\0b", 3} ||
      (*opt_edge)[17 * 2] != std::string{"\0", 1}) {
    std::println("compressed sst embedded nul: got [{}] [{}]",
                 fn_xl_hex((*opt_edge)[16 * 2]),
                 fn_xl_hex((*opt_edge)[17 * 2]));
    return 1;
  }
  {
    const std::string& str_got{(*opt_edge)[18 * 2]};
    const std::size_t st_wide{(*opt_edge)[18 * 2 + 1].size()};
    std::size_t st_bytes{0};
    for (std::uint32_t u4_b{0}; u4_b < 256; ++u4_b) {
      st_bytes += u4_b < 0x80 ? 1u : 2u;
    }
    if (str_got.size() != st_bytes || st_wide != st_bytes ||
        str_got[0] != '\0' || str_got[0x7F] != '\x7F' ||
        str_got.substr(0x80, 2) != "\xC2\x80" ||
        str_got.substr(st_bytes - 2) != "\xC3\xBF") {
      std::println("compressed sst all bytes: size {} want {}",
                   str_got.size(), st_bytes);
      return 1;
    }
    const std::size_t st_long{vec_entries.size() - 2};
    const std::size_t st_latin{vec_entries.size() - 1};
    if ((*opt_edge)[st_long].size() != str_long.size() + 1 ||
        (*opt_edge)[st_latin].size() != str_latin.size() * 2) {
      std::println("compressed sst long: sizes {} {}",
                   (*opt_edge)[st_long].size(), (*opt_edge)[st_latin].size());
      return 1;
    }
  }

  std::vector<XlEntry> vec_split{};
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
    XlSeg xlseg_only{};
    xlseg_only.b_flag_only = true;
    xlseg_only.b_wide = true;
    vec_split[0].vec_segs.insert(vec_split[0].vec_segs.begin(), xlseg_only);
    vec_split[3].vec_segs.insert(vec_split[3].vec_segs.begin() + 1, xlseg_only);
  }
  {
    XlEntry xlentry_out{};
    xlentry_out.vec_raw = fn_str_bytes("a\xE9"
                                       "b\xFF"
                                       "c");
    xlentry_out.st_runs = 3;
    vec_split.push_back(std::move(xlentry_out));
  }
  {
    XlEntry xlentry_out{fn_segs({"AB\xE9"
                                 "CD",
                                 "EF\xFF"},
                                {false, false})};
    xlentry_out.st_runs = 4;
    xlentry_out.st_tail_cut = 5;
    vec_split.push_back(std::move(xlentry_out));
  }
  {
    XlEntry xlentry_out{};
    xlentry_out.vec_raw = fn_str_bytes("AB\xE9");
    xlentry_out.st_ext = 6;
    xlentry_out.b_wide_head = true;
    vec_split.push_back(std::move(xlentry_out));
  }
  {
    XlEntry xlentry_out{fn_segs({"AB", "\x80"
                                       "CD"},
                                {false, false})};
    xlentry_out.st_runs = 2;
    xlentry_out.st_ext = 9;
    xlentry_out.st_tail_cut = 3;
    vec_split.push_back(std::move(xlentry_out));
  }
  {
    XlEntry xlentry_out{};
    xlentry_out.vec_raw = fn_str_bytes("");
    xlentry_out.st_runs = 2;
    vec_split.push_back(std::move(xlentry_out));
    XlEntry xlentry_ext{};
    xlentry_ext.vec_raw = fn_str_bytes("\xFF");
    xlentry_ext.st_ext = 1;
    xlentry_ext.st_tail_cut = 0;
    vec_split.push_back(std::move(xlentry_ext));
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
  std::vector<XlEntry> vec_batch{};
  std::size_t st_batch_bytes{0};
  std::size_t st_batches{0};
  std::size_t st_bodies{0};
  std::size_t st_spanned{0};
  constexpr std::array<std::uint8_t, 10> arr_edge{0x00, 0x01, 0x7E, 0x7F, 0x80,
                                                  0x81, 0xFE, 0xFF, 'A',  'a'};
  for (std::size_t st_n{0}; st_n < 600; ++st_n) {
    XlEntry xlentry_out{};
    std::size_t st_len{fn_below(301)};
    if (fn_below(16) == 0) {
      st_len = 1000 + fn_below(2001);
    }
    const std::uint32_t u4_mode{static_cast<std::uint32_t>(fn_below(5))};
    for (std::size_t st_i{0}; st_i < st_len; ++st_i) {
      const std::uint32_t u4_r{fn_next()};
      std::uint8_t u1_b{static_cast<std::uint8_t>(u4_r >> 16)};
      if (u4_mode == 1 && (u4_r & 0x07u) != 0) {
        u1_b = static_cast<std::uint8_t>(' ' + ((u4_r >> 20) & 0x5Fu));
      } else if (u4_mode == 2) {
        u1_b = arr_edge[(u4_r >> 20) % arr_edge.size()];
      } else if (u4_mode == 3) {
        u1_b = static_cast<std::uint8_t>(' ' + (u4_r % 0x5Fu));
      } else if (u4_mode == 4) {
        u1_b = static_cast<std::uint8_t>(0x80u + (u4_r % 0x80u));
      }
      xlentry_out.vec_raw.push_back(std::byte{u1_b});
    }
    xlentry_out.b_wide_head = fn_below(2) != 0;
    std::vector<std::size_t> vec_cuts{};
    const std::size_t st_cuts{fn_below(4)};
    for (std::size_t st_c{0}; st_c < st_cuts && xlentry_out.vec_raw.size() > 1;
         ++st_c) {
      vec_cuts.push_back(1 + fn_below(xlentry_out.vec_raw.size() - 1));
    }
    std::sort(vec_cuts.begin(), vec_cuts.end());
    vec_cuts.erase(std::unique(vec_cuts.begin(), vec_cuts.end()),
                   vec_cuts.end());
    std::size_t st_prev{0};
    for (const std::size_t st_cut : vec_cuts) {
      if (fn_below(8) == 0) {
        XlSeg xlseg_only{};
        xlseg_only.b_flag_only = true;
        xlseg_only.b_wide = fn_below(2) != 0;
        xlentry_out.vec_segs.push_back(xlseg_only);
      }
      XlSeg xlseg_out{};
      xlseg_out.st_chars = st_cut - st_prev;
      xlseg_out.b_wide = fn_below(2) != 0;
      xlentry_out.vec_segs.push_back(xlseg_out);
      st_prev = st_cut;
    }
    xlentry_out.st_runs = fn_below(6) == 0 ? 0 : 1 + fn_below(5);
    xlentry_out.st_ext = fn_below(6) == 0 ? 0 : 1 + fn_below(24);
    const std::size_t st_tail{xlentry_out.st_runs * 4 + xlentry_out.st_ext};
    xlentry_out.st_tail_cut =
        fn_below(3) != 0 || st_tail == 0 ? kStNoCut : fn_below(st_tail);
    st_batch_bytes += xlentry_out.vec_raw.size() * 3 + 64;
    st_spanned += xlentry_out.vec_segs.empty() ? 0 : 1;
    vec_batch.push_back(std::move(xlentry_out));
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
      const cppxls::core::Workbook wb_open{std::move(*res_wb)};
      auto res_parse{cppxls::xls::parse_worksheet(wb_open, 0)};
      if (!res_parse) {
        std::println("compressed cell continue: parse failed: {}",
                     res_parse.error().str_message);
        return std::nullopt;
      }
      const cppxls::core::Cell* p_cell{sheet_cell(*res_parse, 0, 0)};
      if (p_cell == nullptr || !p_cell->opt_str) {
        return std::nullopt;
      }
      return *p_cell->opt_str;
    };
    ByteBuilder bb_label{};
    fn_bb_u2(bb_label, 0);
    fn_bb_u2(bb_label, 0);
    fn_bb_u2(bb_label, 0);
    fn_bb_u2(bb_label, 9);
    fn_bb_u1(bb_label, 0x00);
    fn_bb_raw(bb_label, "AB\xE9"
                        "CD");
    ByteBuilder bb_cont{};
    fn_bb_u1(bb_cont, 0x00);
    fn_bb_raw(bb_cont, "\x80"
                       "EF\xFF");
    ByteBuilder bb_label_wide{};
    fn_bb_u2(bb_label_wide, 0);
    fn_bb_u2(bb_label_wide, 0);
    fn_bb_u2(bb_label_wide, 0);
    fn_bb_u2(bb_label_wide, 8);
    fn_bb_u1(bb_label_wide, 0x00);
    fn_bb_raw(bb_label_wide, "\xE9"
                             "AB");
    ByteBuilder bb_cont_wide{};
    fn_bb_u1(bb_cont_wide, 0x01);
    fn_bb_u2(bb_cont_wide, 'C');
    fn_bb_u2(bb_cont_wide, 0x00E9);
    fn_bb_u2(bb_cont_wide, 'D');
    fn_bb_u2(bb_cont_wide, 0x00FF);
    fn_bb_u2(bb_cont_wide, 'E');
    ByteBuilder bb_formula{};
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
    ByteBuilder bb_str8{};
    fn_bb_u2(bb_str8, 8);
    fn_bb_u1(bb_str8, 0x00);
    fn_bb_raw(bb_str8, "\x7F"
                       "ab\x80");
    ByteBuilder bb_cont8{};
    fn_bb_u1(bb_cont8, 0x00);
    fn_bb_raw(bb_cont8, "\xFF"
                        "cd\xA5");
    const std::optional<std::string> opt_label{fn_cell_text(
        join({bof_sheet(), rec(kU2RecLabel, fn_bb_take(bb_label)),
              rec(kU2RecContinue, fn_bb_take(bb_cont)), eof_rec()}))};
    const std::optional<std::string> opt_label_wide{fn_cell_text(
        join({bof_sheet(), rec(kU2RecLabel, fn_bb_take(bb_label_wide)),
              rec(kU2RecContinue, fn_bb_take(bb_cont_wide)), eof_rec()}))};
    const std::optional<std::string> opt_str{fn_cell_text(
        join({bof_sheet(), rec(kU2RecFormula, fn_bb_take(bb_formula)),
              rec(kU2RecString, fn_bb_take(bb_str8)),
              rec(kU2RecContinue, fn_bb_take(bb_cont8)), eof_rec()}))};
    const std::string str_want{
        cppxls::core::decode_latin1_span(fn_str_bytes("AB\xE9"
                                                      "CD\x80"
                                                      "EF\xFF"))};
    const std::string str_want_wide{
        cppxls::core::decode_latin1_span(fn_str_bytes("\xE9"
                                                      "ABC\xE9"
                                                      "D\xFF"
                                                      "E"))};
    const std::string str_want8{
        cppxls::core::decode_latin1_span(fn_str_bytes("\x7F"
                                                      "ab\x80\xFF"
                                                      "cd\xA5"))};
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
  ByteBuilder bb_sst{};
  fn_bb_u4(bb_sst, 4);
  fn_bb_u4(bb_sst, 4);
  fn_bb_u2(bb_sst, 5);
  fn_bb_u1(bb_sst, 0x01);
  fn_bb_u2(bb_sst, 'A');
  fn_bb_u2(bb_sst, 'B');
  fn_bb_u2(bb_sst, 0x4E2D);
  fn_bb_u2(bb_sst, 0x6587);
  fn_bb_u2(bb_sst, 'Z');
  fn_bb_u2(bb_sst, 3);
  fn_bb_u1(bb_sst, 0x01);
  fn_bb_u2(bb_sst, 0xD83D);
  fn_bb_u2(bb_sst, 0xDE00);
  fn_bb_u2(bb_sst, 'x');
  fn_bb_u2(bb_sst, 7);
  fn_bb_u1(bb_sst, 0x01);
  fn_bb_u2(bb_sst, 0xE9);
  fn_bb_u2(bb_sst, 'a');
  fn_bb_u2(bb_sst, 'b');
  fn_bb_u2(bb_sst, 0x80);
  fn_bb_u2(bb_sst, 0xFF);
  fn_bb_u2(bb_sst, 'c');
  fn_bb_u2(bb_sst, 0x4E2D);
  fn_bb_u2(bb_sst, 4);
  fn_bb_u1(bb_sst, 0x01);
  fn_bb_u2(bb_sst, 'x');
  fn_bb_u2(bb_sst, 'y');
  fn_bb_u2(bb_sst, 0xD83D);
  fn_bb_u2(bb_sst, 0xDE00);
  const std::vector<std::byte> vec_stream{
      join({bof_globals(), boundsheet(0), rec(kU2RecSst, fn_bb_take(bb_sst)),
            eof_rec(), pad_rec(kStPad)})};
  auto res_wb{open_wb(make_ole(vec_stream, default_spec()))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb_open{std::move(*res_wb)};
  const std::array<std::string, 4> arr_want{
      std::string{"AB中文Z"}, "\xF0\x9F\x98\x80" + std::string{"x"},
      "\xC3\xA9"
      "ab\xC2\x80\xC3\xBF"
      "c\xE4\xB8\xAD",
      "xy\xF0\x9F\x98\x80"};
  if (wb_open.vec_sst.size() != arr_want.size()) {
    std::println("mixed sst wrong: size {}", wb_open.vec_sst.size());
    return 1;
  }
  for (std::size_t st_i{0}; st_i < arr_want.size(); ++st_i) {
    if (wb_open.vec_sst[st_i] != arr_want[st_i]) {
      std::println("mixed sst wrong: [{}] got [{}] want [{}]", st_i,
                   wb_open.vec_sst[st_i], arr_want[st_i]);
      return 1;
    }
  }
  return 0;
}

}
