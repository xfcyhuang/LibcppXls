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
    if (res || res.error().e_code != cppxls::core::ErrorCode::kInvalid) {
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
      res_both.error().e_code != cppxls::core::ErrorCode::kInvalid) {
    std::println("accepted string+formula cell");
    return 1;
  }
  wb.vec_sheets[0].vec_cells[0].opt_str.reset();
  const auto res_fn{cppxls::xls::write_workbook_bytes(wb)};
  if (res_fn || res_fn.error().e_code != cppxls::core::ErrorCode::kInvalid) {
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

auto case_formula_long_chain() -> int {
  std::string str_deep;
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
  std::string str_wide;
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
    if (res || res.error().e_code != cppxls::core::ErrorCode::kInvalid ||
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
        if (res || res.error().e_code != cppxls::core::ErrorCode::kInvalid ||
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
    if (res || res.error().e_code != cppxls::core::ErrorCode::kInvalid ||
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
      if (res || res.error().e_code != cppxls::core::ErrorCode::kInvalid) {
        std::println("mode {}: formula sample {} accepted (code {})", str_mode,
                     st_bad,
                     res ? std::string{"ok"}
                         : std::string{cppxls::core::error_text(
                               res.error().e_code)});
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

}
