import std;
import cppxls.core;
import cppxls.formula;
import cppxls.xls;
import cppxls.test.fixture;

#include "unit_cases.hpp"
#include "unit_common.hpp"

namespace cppxls::test::unit {

namespace {

auto formula_rec(std::uint32_t u4_row, std::uint32_t u4_col, double fp8_cached,
                 std::vector<std::byte> vec_rgce) -> std::vector<std::byte> {
  ByteBuilder bb_body{};
  fn_bb_u2(bb_body, u4_row);
  fn_bb_u2(bb_body, u4_col);
  fn_bb_u2(bb_body, 0);
  fn_bb_f8(bb_body, fp8_cached);
  fn_bb_u2(bb_body, 0x0003);
  fn_bb_u4(bb_body, 0);
  fn_bb_u2(bb_body, static_cast<std::uint16_t>(vec_rgce.size()));
  std::vector<std::byte> vec_body{fn_bb_take(bb_body)};
  vec_body.insert(vec_body.end(), vec_rgce.begin(), vec_rgce.end());
  return rec(kU2RecFormula, std::move(vec_body));
}

}

auto case_formula_nan() -> int {
  const double fp8_nan{
      std::bit_cast<double>(std::uint64_t{0xFFFF8000DEADBEEFULL})};
  ByteBuilder bb_formula{};
  fn_bb_u2(bb_formula, 0);
  fn_bb_u2(bb_formula, 0);
  fn_bb_u2(bb_formula, 0);
  fn_bb_f8(bb_formula, fp8_nan);
  fn_bb_u2(bb_formula, 0);
  fn_bb_u4(bb_formula, 0);
  fn_bb_u2(bb_formula, 0);
  const std::vector<std::byte> vec_stream{globals_then(join(
      {bof_sheet(), rec(kU2RecFormula, fn_bb_take(bb_formula)), eof_rec()}))};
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
  if (p_cell == nullptr || !p_cell->b_err ||
      p_cell->e_errcode != static_cast<cppxls::core::CellErr>(0xBE)) {
    std::println("cell err={} code={}", p_cell == nullptr ? -1 : p_cell->b_err,
                 p_cell == nullptr ? 0 : static_cast<int>(p_cell->e_errcode));
    return 1;
  }
  return 0;
}

auto case_biff5_formula_string() -> int {
  ByteBuilder bb_bof5g{};
  fn_bb_u2(bb_bof5g, kU2Biff5);
  fn_bb_u2(bb_bof5g, kU2SubGlobals);
  ByteBuilder bb_bof5s{};
  fn_bb_u2(bb_bof5s, kU2Biff5);
  fn_bb_u2(bb_bof5s, kU2SubSheet);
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
  fn_bb_u2(bb_str, 2);
  fn_bb_raw(bb_str, "AB");
  const std::uint32_t u4_pos{25};
  const std::vector<std::byte> vec_stream{join(
      {rec(kU2RecBof, fn_bb_take(bb_bof5g)), boundsheet(u4_pos), eof_rec(),
       rec(kU2RecBof, fn_bb_take(bb_bof5s)),
       rec(kU2RecFormula, fn_bb_take(bb_formula)),
       rec(kU2RecString, fn_bb_take(bb_str)), eof_rec(), pad_rec(kStPad)})};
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
  if (p_cell == nullptr || !p_cell->opt_str || *p_cell->opt_str != "AB") {
    std::println("cell string {}", p_cell != nullptr && p_cell->opt_str
                                       ? *p_cell->opt_str
                                       : std::string{"<none>"});
    return 1;
  }
  return 0;
}

auto case_biff8_formula_string() -> int {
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
  fn_bb_u2(bb_str, 2);
  fn_bb_u1(bb_str, 1);
  fn_bb_u2(bb_str, 0x41);
  fn_bb_u2(bb_str, 0x42);
  const std::vector<std::byte> vec_stream{globals_then(
      join({bof_sheet(), rec(kU2RecFormula, fn_bb_take(bb_formula)),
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
  if (p_cell == nullptr || !p_cell->opt_str || *p_cell->opt_str != "AB" ||
      p_cell->e_id != cppxls::core::Record::kFormula) {
    std::println("formula string cell malformed");
    return 1;
  }
  return 0;
}

auto case_formula_string_missing() -> int {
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
  const std::vector<std::byte> vec_stream{globals_then(join(
      {bof_sheet(), rec(kU2RecFormula, fn_bb_take(bb_formula)), eof_rec()}))};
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
    std::println("cell missing");
    return 1;
  }
  const cppxls::core::CellText ctext_value{
      cppxls::core::cell_text(wb_open, *p_cell)};
  if (!p_cell->opt_str || !ctext_value.str_value.empty() ||
      !ctext_value.b_quoted || p_cell->e_id != cppxls::core::Record::kFormula) {
    std::println("cell text {} quoted {}", ctext_value.str_value,
                 ctext_value.b_quoted);
    return 1;
  }
  return 0;
}

auto case_formula_string_interleave() -> int {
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
  ByteBuilder bb_blank{};
  fn_bb_u2(bb_blank, 0);
  fn_bb_u2(bb_blank, 0);
  fn_bb_u2(bb_blank, 9);
  ByteBuilder bb_str{};
  fn_bb_u2(bb_str, 1);
  fn_bb_u1(bb_str, 0);
  fn_bb_raw(bb_str, "X");
  const std::vector<std::byte> vec_stream{globals_then(
      join({bof_sheet(), rec(kU2RecFormula, fn_bb_take(bb_formula)),
            rec(kU2RecBlank, fn_bb_take(bb_blank)),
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
  if (p_cell == nullptr || p_cell->e_id != cppxls::core::Record::kBlank ||
      p_cell->opt_str ||
      !cppxls::core::cell_text(wb_open, *p_cell).str_value.empty()) {
    std::println("cell id {} str {}",
                 p_cell == nullptr ? -1 : static_cast<int>(p_cell->e_id),
                 p_cell != nullptr && p_cell->opt_str ? *p_cell->opt_str
                                                      : std::string{"<none>"});
    return 1;
  }
  return 0;
}

auto case_formula_rpn_roundtrip() -> int {
  const std::array<std::pair<std::string_view, std::string_view>, 14> arr_cases{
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
  for (const auto& [str_in, str_want] : arr_cases) {
    const auto res_enc{cppxls::formula::encode_rpn(str_in)};
    if (!res_enc) {
      std::println("encode failed: {} ({})", str_in,
                   res_enc.error().str_message);
      return 1;
    }
    const auto opt_dec{cppxls::formula::decode_rpn(*res_enc, 4, 4, false)};
    if (!opt_dec) {
      std::println("decode failed: {}", str_in);
      return 1;
    }
    if (opt_dec->str_formula != str_want) {
      std::println("roundtrip {}: got {}", str_in, opt_dec->str_formula);
      return 1;
    }
    const auto res_enc2{cppxls::formula::encode_rpn(opt_dec->str_formula)};
    if (!res_enc2 || *res_enc2 != *res_enc) {
      std::println("re-encode differs: {}", str_in);
      return 1;
    }
  }
  return 0;
}

auto case_formula_encode_invalid() -> int {
  for (const std::string_view str_bad :
       {"SUM(", "1+", "FOO(1)", "A1:B", "IW1", "B2:A1", "", "=", "\"abc",
        "SUM(1,2))", "3..5", "A1 5"}) {
    const auto res_cur{cppxls::formula::encode_rpn(str_bad)};
    if (res_cur ||
        res_cur.error().e_code != cppxls::core::ErrorCode::kInvalid) {
      std::println("accepted invalid: {}", str_bad);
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
  if (res_deep ||
      res_deep.error().e_code != cppxls::core::ErrorCode::kInvalid) {
    std::println("accepted deep parens");
    return 1;
  }
  const auto res_unary{
      cppxls::formula::encode_rpn(std::string(300, '-') + "1")};
  if (res_unary ||
      res_unary.error().e_code != cppxls::core::ErrorCode::kInvalid) {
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
  const auto opt_area{cppxls::formula::decode_rpn(vec_mem_area, 0, 0, false)};
  if (!opt_area || opt_area->str_formula != "1+2") {
    std::println("mem_area decode {}",
                 opt_area ? opt_area->str_formula : std::string{"failed"});
    return 1;
  }
  std::vector<std::byte> vec_mem_func{std::byte{0x29}};
  vec_mem_func.insert(vec_mem_func.end(), 2, std::byte{0});
  vec_mem_func.insert(vec_mem_func.end(),
                      {std::byte{0x1E}, std::byte{1}, std::byte{0},
                       std::byte{0x1E}, std::byte{2}, std::byte{0},
                       std::byte{0x03}});
  const auto opt_func{cppxls::formula::decode_rpn(vec_mem_func, 0, 0, false)};
  if (!opt_func || opt_func->str_formula != "1+2") {
    std::println("mem_func decode {}",
                 opt_func ? opt_func->str_formula : std::string{"failed"});
    return 1;
  }
  return 0;
}

auto case_formula_read_basic() -> int {
  ByteBuilder bb_rgce0{};
  fn_bb_u1(bb_rgce0, 0x1E);
  fn_bb_u2(bb_rgce0, 1);
  fn_bb_u1(bb_rgce0, 0x1E);
  fn_bb_u2(bb_rgce0, 2);
  fn_bb_u1(bb_rgce0, 0x1E);
  fn_bb_u2(bb_rgce0, 3);
  fn_bb_u1(bb_rgce0, 0x05);
  fn_bb_u1(bb_rgce0, 0x03);
  ByteBuilder bb_rgce2{};
  fn_bb_u1(bb_rgce2, 0x17);
  fn_bb_u1(bb_rgce2, 1);
  fn_bb_u1(bb_rgce2, 0x01);
  fn_bb_u2(bb_rgce2, 'a');
  fn_bb_u1(bb_rgce2, 0x17);
  fn_bb_u1(bb_rgce2, 1);
  fn_bb_u1(bb_rgce2, 0x01);
  fn_bb_u2(bb_rgce2, 'b');
  fn_bb_u1(bb_rgce2, 0x08);
  ByteBuilder bb_bare{};
  fn_bb_u2(bb_bare, 1);
  fn_bb_u2(bb_bare, 0);
  fn_bb_u2(bb_bare, 0);
  fn_bb_f8(bb_bare, 0.0);
  fn_bb_u2(bb_bare, 0);
  fn_bb_u4(bb_bare, 0);
  const std::vector<std::byte> vec_stream{globals_then(
      join({bof_sheet(), formula_rec(0, 0, 7.0, fn_bb_take(bb_rgce0)),
            rec(kU2RecFormula, fn_bb_take(bb_bare)),
            formula_rec(2, 0, 0.0, fn_bb_take(bb_rgce2)), eof_rec()}))};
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
  const cppxls::core::Cell* p_cell0{sheet_cell(*res_parse, 0, 0)};
  if (p_cell0 == nullptr || !p_cell0->opt_formula ||
      *p_cell0->opt_formula != "1+2*3" || p_cell0->fp8_value != 7.0) {
    std::println("cell0 formula {} value {}",
                 p_cell0 && p_cell0->opt_formula ? *p_cell0->opt_formula : "?",
                 p_cell0 ? p_cell0->fp8_value : -1.0);
    return 1;
  }
  const cppxls::core::Cell* p_cell1{sheet_cell(*res_parse, 1, 0)};
  if (p_cell1 == nullptr || p_cell1->opt_formula) {
    std::println("cell1 formula unexpected");
    return 1;
  }
  const cppxls::core::Cell* p_cell2{sheet_cell(*res_parse, 2, 0)};
  if (p_cell2 == nullptr || !p_cell2->opt_formula ||
      *p_cell2->opt_formula != "\"a\"&\"b\"") {
    std::println("cell2 formula {}",
                 p_cell2 && p_cell2->opt_formula ? *p_cell2->opt_formula : "?");
    return 1;
  }
  return 0;
}

auto case_formula_read_shared() -> int {
  ByteBuilder bb_rgce_master{};
  fn_bb_u1(bb_rgce_master, 0x24);
  fn_bb_u2(bb_rgce_master, 0);
  fn_bb_u2(bb_rgce_master, 0xC000);
  fn_bb_u1(bb_rgce_master, 0x1E);
  fn_bb_u2(bb_rgce_master, 1);
  fn_bb_u1(bb_rgce_master, 0x03);
  const std::vector<std::byte> vec_rgce_master{fn_bb_take(bb_rgce_master)};
  ByteBuilder bb_shf{};
  fn_bb_u2(bb_shf, 0);
  fn_bb_u2(bb_shf, 1);
  fn_bb_u1(bb_shf, 0);
  fn_bb_u1(bb_shf, 0);
  fn_bb_u1(bb_shf, 0);
  fn_bb_u1(bb_shf, 2);
  fn_bb_u2(bb_shf, static_cast<std::uint16_t>(vec_rgce_master.size()));
  std::vector<std::byte> vec_shf_body{fn_bb_take(bb_shf)};
  vec_shf_body.insert(vec_shf_body.end(), vec_rgce_master.begin(),
                      vec_rgce_master.end());
  ByteBuilder bb_rgce_follower{};
  fn_bb_u1(bb_rgce_follower, 0x01);
  fn_bb_u2(bb_rgce_follower, 0);
  fn_bb_u2(bb_rgce_follower, 0);
  const std::vector<std::byte> vec_stream{
      globals_then(join({bof_sheet(),
                         formula_rec(0, 0, 2.0, vec_rgce_master),
                         rec(kU2RecSharedFmla, std::move(vec_shf_body)),
                         formula_rec(1, 0, 3.0, fn_bb_take(bb_rgce_follower)),
                         eof_rec()}))};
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
  const cppxls::core::Cell* p_cell0{sheet_cell(*res_parse, 0, 0)};
  const cppxls::core::Cell* p_cell1{sheet_cell(*res_parse, 1, 0)};
  if (p_cell0 == nullptr || !p_cell0->opt_formula ||
      *p_cell0->opt_formula != "A1+1") {
    std::println("master formula {}",
                 p_cell0 && p_cell0->opt_formula ? *p_cell0->opt_formula : "?");
    return 1;
  }
  if (p_cell1 == nullptr || !p_cell1->opt_formula ||
      *p_cell1->opt_formula != "A2+1") {
    std::println("follower formula {}",
                 p_cell1 && p_cell1->opt_formula ? *p_cell1->opt_formula : "?");
    return 1;
  }
  if (p_cell1->fp8_value != 3.0) {
    std::println("follower cached {}", p_cell1->fp8_value);
    return 1;
  }
  return 0;
}

auto case_shrfmla_member_shift() -> int {
  ByteBuilder bb_rgce_tmpl{};
  fn_bb_u1(bb_rgce_tmpl, 0x24);
  fn_bb_u2(bb_rgce_tmpl, 0);
  fn_bb_u2(bb_rgce_tmpl, 0xC001);
  fn_bb_u1(bb_rgce_tmpl, 0x1E);
  fn_bb_u2(bb_rgce_tmpl, 2);
  fn_bb_u1(bb_rgce_tmpl, 0x05);
  const std::vector<std::byte> vec_rgce{fn_bb_take(bb_rgce_tmpl)};
  ByteBuilder bb_shf{};
  fn_bb_u2(bb_shf, 0);
  fn_bb_u2(bb_shf, 4);
  fn_bb_u1(bb_shf, 0);
  fn_bb_u1(bb_shf, 0);
  fn_bb_u1(bb_shf, 0);
  fn_bb_u1(bb_shf, 5);
  fn_bb_u2(bb_shf, static_cast<std::uint16_t>(vec_rgce.size()));
  std::vector<std::byte> vec_shf_body{fn_bb_take(bb_shf)};
  vec_shf_body.insert(vec_shf_body.end(), vec_rgce.begin(), vec_rgce.end());
  ByteBuilder bb_rgce_exp{};
  fn_bb_u1(bb_rgce_exp, 0x01);
  fn_bb_u2(bb_rgce_exp, 0);
  fn_bb_u2(bb_rgce_exp, 0);
  const std::vector<std::byte> vec_exp{fn_bb_take(bb_rgce_exp)};
  const std::vector<std::byte> vec_stream{globals_then(join(
      {bof_sheet(), formula_rec(0, 0, 2.0, vec_exp),
       rec(kU2RecSharedFmla, std::move(vec_shf_body)),
       formula_rec(1, 0, 4.0, vec_exp),
       formula_rec(2, 0, 6.0, vec_exp),
       formula_rec(3, 0, 8.0, vec_exp),
       formula_rec(4, 0, 10.0, vec_exp), eof_rec()}))};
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
  const std::array<std::pair<std::uint16_t, std::string_view>, 5> arr_members{
      {{0, "B1*2"}, {1, "B2*2"}, {2, "B3*2"}, {3, "B4*2"}, {4, "B5*2"}}};
  for (const auto& [u2_row, str_expect] : arr_members) {
    const cppxls::core::Cell* p_cell{sheet_cell(*res_parse, u2_row, 0)};
    if (p_cell == nullptr || !p_cell->opt_formula ||
        *p_cell->opt_formula != str_expect) {
      std::println("row {} formula {}", u2_row,
                   p_cell && p_cell->opt_formula ? *p_cell->opt_formula
                                                 : std::string{"?"});
      return 1;
    }
  }
  return 0;
}

auto case_biff5_ref_tokens() -> int {
  ByteBuilder bb_bof5g{};
  fn_bb_u2(bb_bof5g, kU2Biff5);
  fn_bb_u2(bb_bof5g, kU2SubGlobals);
  ByteBuilder bb_bof5s{};
  fn_bb_u2(bb_bof5s, kU2Biff5);
  fn_bb_u2(bb_bof5s, kU2SubSheet);
  ByteBuilder bb_rgce_abs{};
  fn_bb_u1(bb_rgce_abs, 0x24);
  fn_bb_u2(bb_rgce_abs, 0);
  fn_bb_u1(bb_rgce_abs, 3);
  fn_bb_u1(bb_rgce_abs, 0x1E);
  fn_bb_u2(bb_rgce_abs, 1);
  fn_bb_u1(bb_rgce_abs, 0x03);
  ByteBuilder bb_rgce_rel{};
  fn_bb_u1(bb_rgce_rel, 0x24);
  fn_bb_u2(bb_rgce_rel, 0xC001);
  fn_bb_u1(bb_rgce_rel, 2);
  ByteBuilder bb_rgce_refn{};
  fn_bb_u1(bb_rgce_refn, 0x2C);
  fn_bb_u2(bb_rgce_refn, 0xC001);
  fn_bb_u1(bb_rgce_refn, 1);
  ByteBuilder bb_rgce_area{};
  fn_bb_u1(bb_rgce_area, 0x25);
  fn_bb_u2(bb_rgce_area, 1);
  fn_bb_u2(bb_rgce_area, 2);
  fn_bb_u1(bb_rgce_area, 1);
  fn_bb_u1(bb_rgce_area, 2);
  ByteBuilder bb_sheet5{};
  fn_bb_u4(bb_sheet5, 24);
  fn_bb_u1(bb_sheet5, 0);
  fn_bb_u1(bb_sheet5, 0);
  fn_bb_u1(bb_sheet5, 1);
  fn_bb_raw(bb_sheet5, "S");
  const std::vector<std::byte> vec_stream{
      join({rec(kU2RecBof, fn_bb_take(bb_bof5g)),
            rec(kU2RecBoundsheet, fn_bb_take(bb_sheet5)), eof_rec(),
            rec(kU2RecBof, fn_bb_take(bb_bof5s)),
            formula_rec(0, 0, 4.0, fn_bb_take(bb_rgce_abs)),
            formula_rec(1, 0, 3.0, fn_bb_take(bb_rgce_rel)),
            formula_rec(2, 0, 4.0, fn_bb_take(bb_rgce_refn)),
            formula_rec(3, 0, 2.0, fn_bb_take(bb_rgce_area)), eof_rec()})};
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
  const std::array<std::pair<std::uint16_t, std::string_view>, 4> arr_members{
      {{0, "$D$1+1"}, {1, "C2"}, {2, "B4"}, {3, "$B$2:$C$3"}}};
  for (const auto& [u2_row, str_expect] : arr_members) {
    const cppxls::core::Cell* p_cell{sheet_cell(*res_parse, u2_row, 0)};
    if (p_cell == nullptr || !p_cell->opt_formula ||
        *p_cell->opt_formula != str_expect) {
      std::println("row {} formula {}", u2_row,
                   p_cell && p_cell->opt_formula ? *p_cell->opt_formula
                                                 : std::string{"?"});
      return 1;
    }
  }
  return 0;
}

auto case_biff5_ptgstr_codepage() -> int {
  ByteBuilder bb_bof5g{};
  fn_bb_u2(bb_bof5g, kU2Biff5);
  fn_bb_u2(bb_bof5g, kU2SubGlobals);
  ByteBuilder bb_bof5s{};
  fn_bb_u2(bb_bof5s, kU2Biff5);
  fn_bb_u2(bb_bof5s, kU2SubSheet);
  ByteBuilder bb_cp{};
  fn_bb_u2(bb_cp, 1252);
  ByteBuilder bb_rgce_str{};
  fn_bb_u1(bb_rgce_str, 0x17);
  fn_bb_u1(bb_rgce_str, 1);
  fn_bb_u1(bb_rgce_str, 0x80);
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
            formula_rec(0, 0, 1.0, fn_bb_take(bb_rgce_str)), eof_rec()})};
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
  if (p_cell == nullptr || !p_cell->opt_formula ||
      *p_cell->opt_formula != "\"\xE2\x82\xAC\"") {
    std::println("cell formula {}", p_cell && p_cell->opt_formula
                                        ? *p_cell->opt_formula
                                        : std::string{"?"});
    return 1;
  }
  return 0;
}

auto case_formula_continue_rgce() -> int {
  ByteBuilder bb_rgce_full{};
  fn_bb_u1(bb_rgce_full, 0x1E);
  fn_bb_u2(bb_rgce_full, 1);
  fn_bb_u1(bb_rgce_full, 0x1E);
  fn_bb_u2(bb_rgce_full, 2);
  fn_bb_u1(bb_rgce_full, 0x03);
  const std::vector<std::byte> vec_rgce{fn_bb_take(bb_rgce_full)};
  ByteBuilder bb_head{};
  fn_bb_u2(bb_head, 0);
  fn_bb_u2(bb_head, 0);
  fn_bb_u2(bb_head, 0);
  fn_bb_f8(bb_head, 3.0);
  fn_bb_u2(bb_head, 0x0003);
  fn_bb_u4(bb_head, 0);
  fn_bb_u2(bb_head, static_cast<std::uint16_t>(vec_rgce.size()));
  std::vector<std::byte> vec_head{fn_bb_take(bb_head)};
  vec_head.insert(vec_head.end(), vec_rgce.begin(), vec_rgce.begin() + 3);
  std::vector<std::byte> vec_rest{vec_rgce.begin() + 3, vec_rgce.end()};
  const std::vector<std::byte> vec_stream{globals_then(
      join({bof_sheet(), rec(kU2RecFormula, std::move(vec_head)),
            rec(kU2RecContinue, std::move(vec_rest)), eof_rec()}))};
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
  if (p_cell == nullptr || !p_cell->opt_formula ||
      *p_cell->opt_formula != "1+2") {
    std::println("cell formula {}", p_cell && p_cell->opt_formula
                                        ? *p_cell->opt_formula
                                        : std::string{"?"});
    return 1;
  }
  return 0;
}

auto case_formula_shared_overwrite() -> int {
  ByteBuilder bb_rgce_master{};
  fn_bb_u1(bb_rgce_master, 0x24);
  fn_bb_u2(bb_rgce_master, 0);
  fn_bb_u2(bb_rgce_master, 0xC000);
  fn_bb_u1(bb_rgce_master, 0x1E);
  fn_bb_u2(bb_rgce_master, 1);
  fn_bb_u1(bb_rgce_master, 0x03);
  const std::vector<std::byte> vec_rgce_master{fn_bb_take(bb_rgce_master)};
  ByteBuilder bb_shf{};
  fn_bb_u2(bb_shf, 0);
  fn_bb_u2(bb_shf, 1);
  fn_bb_u1(bb_shf, 0);
  fn_bb_u1(bb_shf, 0);
  fn_bb_u1(bb_shf, 0);
  fn_bb_u1(bb_shf, 2);
  fn_bb_u2(bb_shf, static_cast<std::uint16_t>(vec_rgce_master.size()));
  std::vector<std::byte> vec_shf_body{fn_bb_take(bb_shf)};
  vec_shf_body.insert(vec_shf_body.end(), vec_rgce_master.begin(),
                      vec_rgce_master.end());
  ByteBuilder bb_rgce_follower{};
  fn_bb_u1(bb_rgce_follower, 0x01);
  fn_bb_u2(bb_rgce_follower, 0);
  fn_bb_u2(bb_rgce_follower, 0);
  ByteBuilder bb_rgce_real{};
  fn_bb_u1(bb_rgce_real, 0x1E);
  fn_bb_u2(bb_rgce_real, 7);
  const std::vector<std::byte> vec_stream{
      globals_then(join({bof_sheet(),
                         formula_rec(0, 0, 2.0, vec_rgce_master),
                         rec(kU2RecSharedFmla, std::move(vec_shf_body)),
                         formula_rec(1, 0, 3.0, fn_bb_take(bb_rgce_follower)),
                         formula_rec(1, 0, 7.0, fn_bb_take(bb_rgce_real)),
                         eof_rec()}))};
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
  const cppxls::core::Cell* p_cell1{sheet_cell(*res_parse, 1, 0)};
  if (p_cell1 == nullptr || !p_cell1->opt_formula ||
      *p_cell1->opt_formula != "7" || p_cell1->fp8_value != 7.0) {
    std::println("overwritten cell formula {}", p_cell1 && p_cell1->opt_formula
                                                    ? *p_cell1->opt_formula
                                                    : std::string{"?"});
    return 1;
  }
  return 0;
}

auto case_formula_read_array() -> int {
  ByteBuilder bb_rgce_arr{};
  fn_bb_u1(bb_rgce_arr, 0x25);
  fn_bb_u2(bb_rgce_arr, 0);
  fn_bb_u2(bb_rgce_arr, 0);
  fn_bb_u2(bb_rgce_arr, 0xC000);
  fn_bb_u2(bb_rgce_arr, 0xC000 | 1);
  fn_bb_u1(bb_rgce_arr, 0x42);
  fn_bb_u1(bb_rgce_arr, 1);
  fn_bb_u2(bb_rgce_arr, 4);
  ByteBuilder bb_arr{};
  fn_bb_u2(bb_arr, 0);
  fn_bb_u2(bb_arr, 0);
  fn_bb_u1(bb_arr, 0);
  fn_bb_u1(bb_arr, 1);
  fn_bb_u2(bb_arr, 0);
  fn_bb_u4(bb_arr, 0);
  fn_bb_u2(bb_arr, static_cast<std::uint16_t>(bb_rgce_arr.vec_bytes.size()));
  std::vector<std::byte> vec_arr_body{fn_bb_take(bb_arr)};
  const std::vector<std::byte> vec_rgce{fn_bb_take(bb_rgce_arr)};
  vec_arr_body.insert(vec_arr_body.end(), vec_rgce.begin(), vec_rgce.end());
  ByteBuilder bb_rgce_m1{};
  fn_bb_u1(bb_rgce_m1, 0x02);
  fn_bb_u2(bb_rgce_m1, 0);
  fn_bb_u2(bb_rgce_m1, 0);
  ByteBuilder bb_rgce_m2{};
  fn_bb_u1(bb_rgce_m2, 0x02);
  fn_bb_u2(bb_rgce_m2, 0);
  fn_bb_u2(bb_rgce_m2, 0);
  const std::vector<std::byte> vec_stream{globals_then(
      join({bof_sheet(), rec(kU2RecArray, std::move(vec_arr_body)),
            formula_rec(0, 0, 9.0, fn_bb_take(bb_rgce_m1)),
            formula_rec(0, 1, 9.0, fn_bb_take(bb_rgce_m2)), eof_rec()}))};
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
  const cppxls::core::Cell* p_cell0{sheet_cell(*res_parse, 0, 0)};
  const cppxls::core::Cell* p_cell1{sheet_cell(*res_parse, 0, 1)};
  if (p_cell0 == nullptr || !p_cell0->opt_formula ||
      *p_cell0->opt_formula != "SUM(A1:B1)") {
    std::println("array master {}",
                 p_cell0 && p_cell0->opt_formula ? *p_cell0->opt_formula : "?");
    return 1;
  }
  if (p_cell1 == nullptr || !p_cell1->opt_formula ||
      *p_cell1->opt_formula != "SUM(A1:B1)") {
    std::println("array member {}",
                 p_cell1 && p_cell1->opt_formula ? *p_cell1->opt_formula : "?");
    return 1;
  }
  return 0;
}

auto case_formula_write_read() -> int {
  cppxls::xls::WriteWorkbook wwb_out{};
  cppxls::xls::WriteSheet sheet_out{};
  sheet_out.str_name = "S";
  sheet_out.vec_cells = {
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
  wwb_out.vec_sheets = {std::move(sheet_out)};
  auto res_vec_file{write_ok(wwb_out)};
  if (!res_vec_file) {
    return 1;
  }
  const std::vector<std::byte> vec_file{std::move(*res_vec_file)};
  const auto res_fast{cppxls::xls::write_workbook_bytes(
      wwb_out, cppxls::xls::SaveMode::eFastWrite)};
  if (!res_fast || *res_fast != vec_file) {
    std::println("fast mode formula bytes differ");
    return 1;
  }
  auto res_wb2{open_wb(vec_file)};
  if (!res_wb2) {
    return 1;
  }
  const cppxls::core::Workbook wb_2{std::move(*res_wb2)};
  auto res_parse{cppxls::xls::parse_worksheet(wb_2, 0)};
  if (!res_parse) {
    std::println("parse failed: {}", res_parse.error().str_message);
    return 1;
  }
  const std::array<std::pair<std::pair<std::uint16_t, std::uint16_t>,
                             std::pair<std::string, double>>,
                   3>
      arr_cells{{{{1, 0}, {"SUM(A1:B1)", 3.0}},
                 {{1, 1}, {"IF(A1>B1,\"big\",\"small\")&\"-ok\"", 0.0}},
                 {{2, 0}, {"A1*2+ROUND(B1,0)", 4.0}}}};
  for (const auto& [pair_coords, pair_want] : arr_cells) {
    const cppxls::core::Cell* p_cell{
        sheet_cell(*res_parse, pair_coords.first, pair_coords.second)};
    if (p_cell == nullptr || !p_cell->opt_formula ||
        *p_cell->opt_formula != pair_want.first ||
        p_cell->fp8_value != pair_want.second ||
        p_cell->e_id != cppxls::core::Record::kFormula) {
      std::println("cell ({},{}) formula {} value {}", pair_coords.first,
                   pair_coords.second,
                   p_cell && p_cell->opt_formula ? *p_cell->opt_formula : "?",
                   p_cell ? p_cell->fp8_value : -1.0);
      return 1;
    }
  }
  return 0;
}

auto case_formula_write_invalid() -> int {
  cppxls::xls::WriteWorkbook wwb_out{};
  cppxls::xls::WriteSheet sheet_out{};
  sheet_out.str_name = "S";
  sheet_out.vec_cells = {
      cppxls::xls::WriteCell{.u4_row = 0, .u4_col = 0,
                                .opt_str = std::string{"x"},
                                .opt_formula = std::string{"1+1"}},
      cppxls::xls::WriteCell{.u4_row = 1, .u4_col = 0,
                                .opt_formula = std::string{"FOO(1)"}},
  };
  wwb_out.vec_sheets = {std::move(sheet_out)};
  const auto res_both{cppxls::xls::write_workbook_bytes(wwb_out)};
  if (res_both ||
      res_both.error().e_code != cppxls::core::ErrorCode::kInvalid) {
    std::println("accepted string+formula cell");
    return 1;
  }
  wwb_out.vec_sheets[0].vec_cells[0].opt_str.reset();
  const auto res_fn{cppxls::xls::write_workbook_bytes(wwb_out)};
  if (res_fn || res_fn.error().e_code != cppxls::core::ErrorCode::kInvalid) {
    std::println("accepted unknown function");
    return 1;
  }
  wwb_out.vec_sheets[0].vec_cells[1].opt_formula = std::string{"=SUM(A1:A1)"};
  const auto res_ok{cppxls::xls::write_workbook_bytes(wwb_out)};
  if (!res_ok) {
    std::println("valid formula rejected: {}", res_ok.error().str_message);
    return 1;
  }
  return 0;
}

auto case_formula_long_chain() -> int {
  std::string str_deep{};
  for (std::size_t st_i{0}; st_i < 5000; ++st_i) {
    str_deep += "1+";
  }
  str_deep += "1";
  const auto res_deep{cppxls::formula::encode_rpn(str_deep)};
  if (res_deep ||
      res_deep.error().e_code != cppxls::core::ErrorCode::kInvalid) {
    std::println("accepted overlong chain (ok={})", res_deep.has_value());
    return 1;
  }
  std::string str_wide{};
  for (std::size_t st_i{0}; st_i < 4095; ++st_i) {
    str_wide += "1+";
  }
  str_wide += "1";
  const auto res_wide{cppxls::formula::encode_rpn(str_wide)};
  if (res_wide ||
      res_wide.error().e_code != cppxls::core::ErrorCode::kInvalid) {
    std::println("accepted oversized rgce (ok={})", res_wide.has_value());
    return 1;
  }
  std::string str_ok{};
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
  constexpr std::array<ChainForm, 7> arr_chain{{
      {"concat", "", "1&", "1"},
      {"product", "", "1*", "1"},
      {"power", "", "1^", "1"},
      {"equal", "", "1=", "1"},
      {"union", "(", "1,", "1)"},
      {"range", "A1", ":A1", ""},
      {"divide", "", "1/", "1"}}};
  for (const auto& [str_name, str_head, str_unit, str_tail] : arr_chain) {
    const std::size_t st_count{(8191 - str_head.size() - str_tail.size()) /
                               str_unit.size()};
    std::string str_f{str_head};
    for (std::size_t st_i{0}; st_i < st_count; ++st_i) {
      str_f += str_unit;
    }
    str_f += str_tail;
    const auto res_cur{cppxls::formula::encode_rpn(str_f)};
    if (res_cur ||
        res_cur.error().e_code != cppxls::core::ErrorCode::kInvalid ||
        res_cur.error().str_message != "formula rgce too long") {
      std::println("{} chain ({} terms): {}", str_name, st_count + 1,
                   res_cur ? std::string{"accepted"}
                           : res_cur.error().str_message);
      return 1;
    }
  }
  return 0;
}

auto case_formula_percent_depth() -> int {
  const auto fn_pct{[](std::size_t st_n) { return std::string(st_n, '%'); }};
  const auto fn_accept{[](std::string_view str_tag,
                          std::string_view str_f) -> bool {
    const auto res_encode{cppxls::formula::encode_rpn(str_f)};
    if (!res_encode) {
      std::println("{}: rejected: {}", str_tag, res_encode.error().str_message);
      return false;
    }
    return true;
  }};
  const auto fn_reject{[](std::string_view str_tag,
                          std::string_view str_f) -> bool {
    const auto res_encode{cppxls::formula::encode_rpn(str_f)};
    if (res_encode ||
        res_encode.error().e_code != cppxls::core::ErrorCode::kInvalid ||
        res_encode.error().str_message != "formula nesting too deep") {
      std::println("{}: percent chain not stopped by depth guard ({})", str_tag,
                   res_encode ? std::string{"accepted"}
                              : res_encode.error().str_message);
      return false;
    }
    return true;
  }};
  const auto fn_roundtrip{[](std::string_view str_tag,
                             std::string_view str_f) -> bool {
    const auto res_encode{cppxls::formula::encode_rpn(str_f)};
    if (!res_encode) {
      std::println("{}: rejected: {}", str_tag, res_encode.error().str_message);
      return false;
    }
    const auto opt_dec{cppxls::formula::decode_rpn(*res_encode, 0, 0, false)};
    if (!opt_dec || opt_dec->str_formula != str_f) {
      std::println("{}: roundtrip wrong: {}", str_tag,
                   opt_dec ? opt_dec->str_formula : std::string{"failed"});
      return false;
    }
    const auto res_enc2{cppxls::formula::encode_rpn(opt_dec->str_formula)};
    if (!res_enc2 || *res_enc2 != *res_encode) {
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
      const std::size_t st_chain{124 - 2 * st_i};
      str_f += std::string(st_chain, '%');
      str_f += ")";
      st_len += st_chain + 1;
    }
    std::string str_adds{};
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
  std::string str_spread{};
  for (std::size_t st_i{0}; st_i < 200; ++st_i) {
    str_spread += "A1%+";
  }
  str_spread += "A1%";
  b_ok = fn_roundtrip("spread percent", str_spread) && b_ok;
  constexpr std::array<std::pair<std::string_view, std::size_t>, 19> arr_host{{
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
  for (const auto& [str_host, u8_max] : arr_host) {
    b_ok =
        fn_accept(str_host, std::string{str_host} + std::string(u8_max, '%')) &&
        b_ok;
    b_ok = fn_reject(str_host,
                     std::string{str_host} + std::string(u8_max + 1, '%')) &&
           b_ok;
  }
  std::string str_deepest{str_limit};
  for (std::size_t st_i{0}; st_i < 4030; ++st_i) {
    str_deepest += "+1";
  }
  const auto res_deepest{cppxls::formula::encode_rpn(str_deepest)};
  if (res_deepest ||
      res_deepest.error().e_code != cppxls::core::ErrorCode::kInvalid ||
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
    cppxls::xls::WriteWorkbook wwb_one{};
    cppxls::xls::WriteSheet sheet_one{};
    sheet_one.str_name = "S";
    sheet_one.vec_cells = {cppxls::xls::WriteCell{
        .u4_row = 0, .u4_col = 0, .opt_formula = std::move(str_formula),
        .fp8_value = 0.0}};
    wwb_one.vec_sheets = {std::move(sheet_one)};
    return wwb_one;
  }};
  constexpr std::array<std::string_view, 2> arr_mode_names{"full", "fast"};
  for (std::size_t st_m{0}; st_m < arr_mode_names.size(); ++st_m) {
    const cppxls::xls::SaveMode e_mode{
        st_m == 0 ? cppxls::xls::SaveMode::eFull
                  : cppxls::xls::SaveMode::eFastWrite};
    const std::string_view str_mode{arr_mode_names[st_m]};
    const auto res_over{cppxls::xls::write_workbook_bytes(
        fn_wb("=1" + fn_pct(127)), e_mode)};
    if (res_over ||
        res_over.error().e_code != cppxls::core::ErrorCode::kInvalid ||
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
    const std::size_t st_room{8191 - st_paren - 1 - str_mid.size() -
                              str_tail.size()};
    for (std::size_t st_i{0}; st_i < st_room / 2; ++st_i) {
      str_f += "+1";
    }
    str_f += str_mid;
    str_f += str_tail;
    return str_f;
  }};
  const auto fn_expect{
      [](std::string_view str_tag, std::string_view str_f,
         std::string_view str_msg) -> bool {
    const auto res_encode{cppxls::formula::encode_rpn(str_f)};
    if (res_encode ||
        res_encode.error().e_code != cppxls::core::ErrorCode::kInvalid ||
        res_encode.error().str_message != str_msg) {
      std::println("{} (len {}): {} (want {})", str_tag, str_f.size(),
                   res_encode ? std::string{"accepted"}
                              : res_encode.error().str_message,
                   str_msg);
      return false;
    }
    return true;
  }};
  constexpr std::string_view str_deep{"formula nesting too deep"};
  constexpr std::string_view str_rgce{"formula rgce too long"};
  constexpr std::size_t st_guard{64};
  bool b_ok{true};
  for (const std::size_t st_paren : std::array<std::size_t, 13>{
           1, 16, 17, 18, 19, 30, 50, 61, 62, 63, 64, 100, 4000}) {
    b_ok = fn_expect("unclosed", fn_fill(st_paren, "", ""),
                     st_paren >= st_guard
                         ? str_deep
                         : std::string_view{"formula right paren missing"}) &&
           b_ok;
  }
  for (const std::size_t st_paren : std::array<std::size_t, 14>{
           0, 1, 16, 17, 18, 19, 30, 50, 61, 62, 63, 64, 100, 4000}) {
    const bool b_guard{st_paren >= st_guard};
    b_ok = fn_expect("dangling operator", fn_fill(st_paren, "", "+"),
                     b_guard ? str_deep
                             : std::string_view{"formula token unexpected"}) &&
           b_ok;
    b_ok =
        fn_expect("closed", fn_fill(st_paren, "", std::string(st_paren, ')')),
                  b_guard ? str_deep : str_rgce) &&
        b_ok;
  }
  constexpr std::array<std::pair<std::string_view, std::string_view>, 7>
      arr_tail{{
          {"+FOO(1)", "formula function unknown: FOO"},
          {"+foo", "formula identifier unknown: FOO"},
          {"+B2:A1", "formula range inverted"},
          {"+SUM(1", "formula call right paren missing"},
          {"+LEN()", "formula function arg count: LEN"},
          {"+A65537", "formula identifier unknown: A65537"},
          {"+ROUND(1)", "formula function arg count: ROUND"}}};
  for (const std::size_t st_paren : std::array<std::size_t, 10>{
           1, 16, 17, 18, 30, 50, 58, 60, 61, 62}) {
    for (const auto& [str_mid, str_msg] : arr_tail) {
      b_ok =
          fn_expect(str_mid, fn_fill(st_paren, str_mid, ""), str_msg) && b_ok;
    }
    b_ok = fn_expect("trailing paren",
                     fn_fill(st_paren, "", std::string(st_paren + 1, ')')),
                     "formula trailing input") &&
           b_ok;
    b_ok = fn_expect("percent cap deferred",
                     fn_fill(st_paren, "+1%%%", std::string(st_paren, ')')),
                     st_paren >= 62 ? str_deep : str_rgce) &&
           b_ok;
  }
  for (const auto& [str_mid, str_msg] : arr_tail) {
    if (str_mid == "+SUM(1" || str_mid == "+ROUND(1)") {
      continue;
    }
    b_ok = fn_expect(str_mid, fn_fill(63, str_mid, ""), str_msg) && b_ok;
  }
  for (const std::size_t st_paren :
       std::array<std::size_t, 11>{0, 17, 18, 30, 50, 58, 59, 60, 61, 62, 63}) {
    const std::size_t st_over{st_guard - st_paren};
    b_ok =
        fn_expect("guard after chain",
                  fn_fill(st_paren, "+" + std::string(st_over, '(') + "1", ""),
                  str_deep) &&
        b_ok;
    const std::size_t st_fit{st_over - 1};
    b_ok = fn_expect("full nesting after chain",
                     fn_fill(st_paren,
                             "+" + std::string(st_fit, '(') + "1" +
                                 std::string(st_fit, ')'),
                             std::string(st_paren, ')')),
                     str_rgce) &&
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
  ByteBuilder bb_ref_mixed{};
  fn_bb_u1(bb_ref_mixed, 0x2C);
  fn_bb_u2(bb_ref_mixed, 3);
  fn_bb_u2(bb_ref_mixed, 0x8002);
  const auto opt_mixed{
      cppxls::formula::decode_rpn(fn_bb_take(bb_ref_mixed), 10, 10, false)};
  if (!opt_mixed || opt_mixed->str_formula != "$C14") {
    std::println("ref mixed [{}]",
                 opt_mixed ? opt_mixed->str_formula : std::string{"failed"});
    return 1;
  }
  ByteBuilder bb_ref_abs{};
  fn_bb_u1(bb_ref_abs, 0x2C);
  fn_bb_u2(bb_ref_abs, 3);
  fn_bb_u2(bb_ref_abs, 0x0002);
  const auto opt_abs{
      cppxls::formula::decode_rpn(fn_bb_take(bb_ref_abs), 10, 10, false)};
  if (!opt_abs || opt_abs->str_formula != "$C$4") {
    std::println("ref abs [{}]",
                 opt_abs ? opt_abs->str_formula : std::string{"failed"});
    return 1;
  }
  ByteBuilder bb_ref_rel{};
  fn_bb_u1(bb_ref_rel, 0x2C);
  fn_bb_u2(bb_ref_rel, 3);
  fn_bb_u2(bb_ref_rel, 0xC002);
  const auto opt_rel{
      cppxls::formula::decode_rpn(fn_bb_take(bb_ref_rel), 10, 10, false)};
  if (!opt_rel || opt_rel->str_formula != "M14") {
    std::println("ref rel [{}]",
                 opt_rel ? opt_rel->str_formula : std::string{"failed"});
    return 1;
  }
  ByteBuilder bb_ref_wrap{};
  fn_bb_u1(bb_ref_wrap, 0x2C);
  fn_bb_u2(bb_ref_wrap, 0xFFFF);
  fn_bb_u2(bb_ref_wrap, 0xC000);
  const auto opt_wrap{
      cppxls::formula::decode_rpn(fn_bb_take(bb_ref_wrap), 0, 0, false)};
  if (!opt_wrap || opt_wrap->str_formula != "A65536") {
    std::println("ref wrap [{}]",
                 opt_wrap ? opt_wrap->str_formula : std::string{"failed"});
    return 1;
  }
  ByteBuilder bb_area_mixed{};
  fn_bb_u1(bb_area_mixed, 0x2D);
  fn_bb_u2(bb_area_mixed, 0);
  fn_bb_u2(bb_area_mixed, 2);
  fn_bb_u2(bb_area_mixed, 0x8002);
  fn_bb_u2(bb_area_mixed, 0xC004);
  const auto opt_area{
      cppxls::formula::decode_rpn(fn_bb_take(bb_area_mixed), 10, 10, false)};
  if (!opt_area || opt_area->str_formula != "$C11:O13") {
    std::println("area mixed [{}]",
                 opt_area ? opt_area->str_formula : std::string{"failed"});
    return 1;
  }
  const auto res_enc{cppxls::formula::encode_rpn("$C14")};
  if (!res_enc) {
    std::println("encode $C14 failed: {}", res_enc.error().str_message);
    return 1;
  }
  const auto opt_rt{cppxls::formula::decode_rpn(*res_enc, 5, 5, false)};
  if (!opt_rt || opt_rt->str_formula != "$C14") {
    std::println("ref roundtrip [{}]",
                 opt_rt ? opt_rt->str_formula : std::string{"failed"});
    return 1;
  }
  return 0;
}

auto case_write_formula_nan() -> int {
  const double fp8_nan{
      std::bit_cast<double>(std::uint64_t{0xFFFF000000000001})};
  cppxls::xls::WriteWorkbook wwb_out{};
  cppxls::xls::WriteSheet sheet_out{};
  sheet_out.str_name = "S";
  sheet_out.vec_cells.push_back(
      cppxls::xls::WriteCell{.u4_row = 0,
                             .u4_col = 0,
                             .opt_formula = std::string{"=1"},
                             .fp8_value = fp8_nan});
  wwb_out.vec_sheets.push_back(std::move(sheet_out));
  auto res_write{cppxls::xls::write_workbook_bytes(wwb_out)};
  if (!res_write) {
    std::println("write failed: {}", res_write.error().str_message);
    return 1;
  }
  const auto res_wb{cppxls::xls::open_workbook_buffer(*res_write)};
  if (!res_wb) {
    std::println("open failed: {}", res_wb.error().str_message);
    return 1;
  }
  auto res_ws{cppxls::xls::parse_worksheet(*res_wb, 0)};
  if (!res_ws) {
    std::println("parse failed: {}", res_ws.error().str_message);
    return 1;
  }
  const cppxls::core::Cell* p_cell{sheet_cell(*res_ws, 0, 0)};
  if (p_cell == nullptr || p_cell->e_id != cppxls::core::Record::kFormula ||
      p_cell->opt_str || p_cell->b_bool || p_cell->b_err ||
      !std::isnan(p_cell->fp8_value)) {
    std::println("nan formula roundtrip lost");
    return 1;
  }
  return 0;
}

auto case_formula_attr_choose() -> int {
  ByteBuilder bb_rgce{};
  fn_bb_u1(bb_rgce, 0x1E);
  fn_bb_u2(bb_rgce, 1);
  fn_bb_u1(bb_rgce, 0x19);
  fn_bb_u1(bb_rgce, 0x04);
  fn_bb_u2(bb_rgce, 2);
  fn_bb_u2(bb_rgce, 13);
  fn_bb_u2(bb_rgce, 23);
  fn_bb_u2(bb_rgce, 33);
  fn_bb_u1(bb_rgce, 0x44);
  fn_bb_u2(bb_rgce, 0);
  fn_bb_u2(bb_rgce, 0xC000);
  fn_bb_u1(bb_rgce, 0x44);
  fn_bb_u2(bb_rgce, 1);
  fn_bb_u2(bb_rgce, 0xC001);
  fn_bb_u1(bb_rgce, 0x42);
  fn_bb_u1(bb_rgce, 3);
  fn_bb_u2(bb_rgce, 100);
  const std::vector<std::byte> vec_full{bb_rgce.vec_bytes};
  const auto opt_dec{
      cppxls::formula::decode_rpn(fn_bb_take(bb_rgce), 4, 4, false)};
  if (!opt_dec || opt_dec->str_formula != "CHOOSE(1,A1,B2)") {
    std::println("choose decode [{}]",
                 opt_dec ? opt_dec->str_formula : std::string{"failed"});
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
  ByteBuilder bb_rgce_sum{};
  fn_bb_u1(bb_rgce_sum, 0x18);
  fn_bb_u1(bb_rgce_sum, 0x28);
  fn_bb_u1(bb_rgce_sum, 1);
  fn_bb_u1(bb_rgce_sum, 0x1E);
  fn_bb_u2(bb_rgce_sum, 1);
  fn_bb_u1(bb_rgce_sum, 0x42);
  fn_bb_u1(bb_rgce_sum, 1);
  fn_bb_u2(bb_rgce_sum, 4);
  const auto opt_sum{
      cppxls::formula::decode_rpn(fn_bb_take(bb_rgce_sum), 0, 0, false)};
  if (!opt_sum || opt_sum->str_formula != "SUM(1)") {
    std::println("space sum [{}]",
                 opt_sum ? opt_sum->str_formula : std::string{"failed"});
    return 1;
  }
  ByteBuilder bb_rgce_add{};
  fn_bb_u1(bb_rgce_add, 0x1E);
  fn_bb_u2(bb_rgce_add, 1);
  fn_bb_u1(bb_rgce_add, 0x18);
  fn_bb_u1(bb_rgce_add, 0x21);
  fn_bb_u1(bb_rgce_add, 1);
  fn_bb_u1(bb_rgce_add, 0x1E);
  fn_bb_u2(bb_rgce_add, 2);
  fn_bb_u1(bb_rgce_add, 0x03);
  const auto opt_add{
      cppxls::formula::decode_rpn(fn_bb_take(bb_rgce_add), 0, 0, false)};
  if (!opt_add || opt_add->str_formula != "1+2") {
    std::println("space add [{}]",
                 opt_add ? opt_add->str_formula : std::string{"failed"});
    return 1;
  }
  return 0;
}

auto case_formula_array_const() -> int {
  ByteBuilder bb_rgce{};
  fn_bb_u1(bb_rgce, 0x40);
  for (int i4_i{0}; i4_i < 7; ++i4_i) {
    fn_bb_u1(bb_rgce, 0);
  }
  ByteBuilder bb_extra{};
  fn_bb_u1(bb_extra, 1);
  fn_bb_u2(bb_extra, 1);
  fn_bb_u1(bb_extra, 0x01);
  fn_bb_f8(bb_extra, 1.0);
  fn_bb_u1(bb_extra, 0x01);
  fn_bb_f8(bb_extra, 2.5);
  fn_bb_u1(bb_extra, 0x04);
  fn_bb_u1(bb_extra, 1);
  fn_bb_u1(bb_extra, 0);
  fn_bb_u1(bb_extra, 0);
  fn_bb_u1(bb_extra, 0);
  fn_bb_u1(bb_extra, 0);
  fn_bb_u1(bb_extra, 0);
  fn_bb_u1(bb_extra, 0);
  fn_bb_u1(bb_extra, 0);
  fn_bb_u1(bb_extra, 0x10);
  fn_bb_u2(bb_extra, 7);
  fn_bb_u1(bb_extra, 0);
  fn_bb_u1(bb_extra, 0);
  fn_bb_u1(bb_extra, 0);
  fn_bb_u1(bb_extra, 0);
  fn_bb_u1(bb_extra, 0);
  fn_bb_u1(bb_extra, 0);
  const auto opt_arr{cppxls::formula::decode_rpn(fn_bb_take(bb_rgce), 0, 0,
                                                 false, fn_bb_take(bb_extra))};
  if (!opt_arr || opt_arr->str_formula != "{1,2.5;TRUE,#DIV/0!}") {
    std::println("array decode [{}]",
                 opt_arr ? opt_arr->str_formula : std::string{"failed"});
    return 1;
  }
  ByteBuilder bb_rgce2{};
  fn_bb_u1(bb_rgce2, 0x40);
  for (int i4_i{0}; i4_i < 7; ++i4_i) {
    fn_bb_u1(bb_rgce2, 0);
  }
  ByteBuilder bb_extra2{};
  fn_bb_u1(bb_extra2, 1);
  fn_bb_u2(bb_extra2, 0);
  fn_bb_u1(bb_extra2, 0x00);
  fn_bb_u1(bb_extra2, 0);
  fn_bb_u1(bb_extra2, 0);
  fn_bb_u1(bb_extra2, 0);
  fn_bb_u1(bb_extra2, 0);
  fn_bb_u1(bb_extra2, 0);
  fn_bb_u1(bb_extra2, 0);
  fn_bb_u1(bb_extra2, 0);
  fn_bb_u1(bb_extra2, 0);
  fn_bb_u1(bb_extra2, 0x02);
  fn_bb_u2(bb_extra2, 1);
  fn_bb_u1(bb_extra2, 0x00);
  fn_bb_u1(bb_extra2, 'a');
  const auto opt_arr2{cppxls::formula::decode_rpn(
      fn_bb_take(bb_rgce2), 0, 0, false, fn_bb_take(bb_extra2))};
  if (!opt_arr2 || opt_arr2->str_formula != "{,\"a\"}") {
    std::println("array decode 2 [{}]",
                 opt_arr2 ? opt_arr2->str_formula : std::string{"failed"});
    return 1;
  }
  ByteBuilder bb_rgce3{};
  fn_bb_u1(bb_rgce3, 0x40);
  for (int i4_i{0}; i4_i < 7; ++i4_i) {
    fn_bb_u1(bb_rgce3, 0);
  }
  if (cppxls::formula::decode_rpn(fn_bb_take(bb_rgce3), 0, 0, false)) {
    std::println("array without extra accepted");
    return 1;
  }
  return 0;
}

auto case_formula_roundtrip_gaps() -> int {
  for (const std::string_view str_in :
       {"IF(A1,,B2)", "IF(A1,)", "IF(,A1)", "A1:B2:C3", "SUM(A1:B2:C3,,5)"}) {
    const auto res_enc{cppxls::formula::encode_rpn(str_in)};
    if (!res_enc) {
      std::println("encode failed: {} ({})", str_in,
                   res_enc.error().str_message);
      return 1;
    }
    const auto opt_dec{cppxls::formula::decode_rpn(*res_enc, 0, 0, false)};
    if (!opt_dec || opt_dec->str_formula != str_in) {
      std::println("decode {}: got {}", str_in,
                   opt_dec ? opt_dec->str_formula : std::string{"failed"});
      return 1;
    }
    const auto res_enc2{cppxls::formula::encode_rpn(opt_dec->str_formula)};
    if (!res_enc2 || *res_enc2 != *res_enc) {
      std::println("re-encode differs: {}", str_in);
      return 1;
    }
  }
  return 0;
}

auto case_formula_nonfinite() -> int {
  ByteBuilder bb_rgce_nan{};
  fn_bb_u1(bb_rgce_nan, 0x1F);
  fn_bb_f8(bb_rgce_nan, std::numeric_limits<double>::quiet_NaN());
  if (cppxls::formula::decode_rpn(fn_bb_take(bb_rgce_nan), 0, 0, false)) {
    std::println("nan ptgNum accepted");
    return 1;
  }
  ByteBuilder bb_rgce_inf{};
  fn_bb_u1(bb_rgce_inf, 0x1F);
  fn_bb_f8(bb_rgce_inf, std::numeric_limits<double>::infinity());
  if (cppxls::formula::decode_rpn(fn_bb_take(bb_rgce_inf), 0, 0, false)) {
    std::println("inf ptgNum accepted");
    return 1;
  }
  ByteBuilder bb_rgce_ok{};
  fn_bb_u1(bb_rgce_ok, 0x1F);
  fn_bb_f8(bb_rgce_ok, 1.5);
  const auto opt_ok{
      cppxls::formula::decode_rpn(fn_bb_take(bb_rgce_ok), 0, 0, false)};
  if (!opt_ok || opt_ok->str_formula != "1.5") {
    std::println("finite ptgNum [{}]",
                 opt_ok ? opt_ok->str_formula : std::string{"failed"});
    return 1;
  }
  return 0;
}

auto case_write_formula_utf8() -> int {
  constexpr std::array<std::string_view, 7> arr_bad{
      "=\"x\x80y\"",       "=\"\xC0\xAF\"",    "=\"\xE0\x80\xAF\"",
      "=\"\xED\xA0\x80\"", "=\"ok\xE4\xB8\"",  "=\"\xF4\x90\x80\x80\"",
      "=\"\xFF\""};
  constexpr std::array<std::string_view, 5> arr_good{
      "=\"\xE4\xB8\xAD\xE6\x96\x87\"", "=\"\xF0\x9F\x98\x80\"",
      "=\"\xC2\x80\xDF\xBF\"", "=\"a\"&\"\xE4\xB8\xAD\"",
      "IF(A1>0,\"\xE4\xB8\xAD\",\"small\")&\"-ok\""};
  constexpr std::array<std::string_view, 2> arr_mode_names{"full", "fast"};
  const auto fn_wb{[](std::string str_formula) -> cppxls::xls::WriteWorkbook {
    cppxls::xls::WriteWorkbook wwb_out{};
    cppxls::xls::WriteSheet sheet_out{};
    sheet_out.str_name = "S";
    sheet_out.vec_cells = {
        cppxls::xls::WriteCell{.u4_row = 0,
                               .u4_col = 0,
                               .opt_formula = std::move(str_formula),
                               .fp8_value = 0.0}};
    wwb_out.vec_sheets = {std::move(sheet_out)};
    return wwb_out;
  }};
  for (std::size_t st_bad{0}; st_bad < arr_bad.size(); ++st_bad) {
    for (std::size_t st_m{0}; st_m < arr_mode_names.size(); ++st_m) {
      const cppxls::xls::SaveMode e_mode{
          st_m == 0 ? cppxls::xls::SaveMode::eFull
                    : cppxls::xls::SaveMode::eFastWrite};
      const std::string_view str_mode{arr_mode_names[st_m]};
      const auto res_write{cppxls::xls::write_workbook_bytes(
          fn_wb(std::string{arr_bad[st_bad]}), e_mode)};
      if (res_write ||
          res_write.error().e_code != cppxls::core::ErrorCode::kInvalid) {
        std::println("mode {}: formula sample {} accepted (code {})", str_mode,
                     st_bad,
                     res_write ? std::string{"ok"}
                               : std::string{cppxls::core::error_text(
                                     res_write.error().e_code)});
        return 1;
      }
    }
  }
  for (std::size_t st_good{0}; st_good < arr_good.size(); ++st_good) {
    std::string_view str_body{arr_good[st_good]};
    if (str_body.front() == '=') {
      str_body.remove_prefix(1);
    }
    for (std::size_t st_m{0}; st_m < arr_mode_names.size(); ++st_m) {
      const cppxls::xls::SaveMode e_mode{
          st_m == 0 ? cppxls::xls::SaveMode::eFull
                    : cppxls::xls::SaveMode::eFastWrite};
      const std::string_view str_mode{arr_mode_names[st_m]};
      const auto res_write{cppxls::xls::write_workbook_bytes(
          fn_wb(std::string{arr_good[st_good]}), e_mode)};
      if (!res_write) {
        std::println("mode {}: good formula {} rejected: {}", str_mode, st_good,
                     res_write.error().str_message);
        return 1;
      }
      auto res_wb2{open_wb(*res_write)};
      if (!res_wb2) {
        return 1;
      }
      const cppxls::core::Workbook wb_2{std::move(*res_wb2)};
      auto res_ws{cppxls::xls::parse_worksheet(wb_2, 0)};
      const cppxls::core::Cell* p_cell{res_ws ? sheet_cell(*res_ws, 0, 0)
                                              : nullptr};
      if (p_cell == nullptr || !p_cell->opt_formula ||
          *p_cell->opt_formula != str_body) {
        std::println("mode {}: good formula {} roundtrip wrong: {}", str_mode,
                     st_good,
                     p_cell && p_cell->opt_formula ? *p_cell->opt_formula
                                                   : std::string{"?"});
        return 1;
      }
    }
  }
  return 0;
}

}
