import std;
import cppxls.core;
import cppxls.xlsx;
import cppxls.test.fixture;

#include "unit_cases.hpp"
#include "unit_common.hpp"

namespace cppxls::test::unit {

namespace {

struct RoWant {
  std::uint32_t u4_row{0};
  std::uint32_t u4_col{0};
  core::Record e_id{core::Record::kBlank};
  double fp8_value{0.0};
  std::uint16_t u2_xf{0};
  core::CellErr e_errcode{core::CellErr::kNull};
  bool b_bool{false};
  bool b_err{false};
  bool b_text{false};
  std::string str_text{};
  std::string str_formula{};
};

struct RoOut {
  bool b_ok{false};
  cppxls::core::ErrorCode e_code{cppxls::core::ErrorCode::kOk};
  std::string str_msg{};
  std::vector<RoWant> vec_cells{};
  std::vector<std::string> vec_names{};
  std::size_t st_fallbacks{0};
  bool b_views_stable{true};
};

[[nodiscard]] auto fn_ro_full(const std::vector<std::byte>& vec_xlsx) -> RoOut {
  RoOut out{};
  auto res_wb{cppxls::xlsx::open_xlsx_owned(
      std::vector<std::byte>{vec_xlsx}, cppxls::core::OpenMode::kFull, {})};
  if (!res_wb) {
    out.e_code = res_wb.error().e_code;
    out.str_msg = res_wb.error().str_message;
    return out;
  }
  for (std::size_t st_i{0}; st_i < res_wb->vec_sheets.size(); ++st_i) {
    auto res_ws{cppxls::xlsx::parse_xlsx_worksheet(*res_wb, st_i)};
    if (!res_ws) {
      out.e_code = res_ws.error().e_code;
      out.str_msg = res_ws.error().str_message;
      return out;
    }
    out.vec_names.push_back(res_wb->vec_sheets[st_i].str_name);
    for (const cppxls::core::RowData& row_cur : res_ws->vec_rows) {
      for (const cppxls::core::Cell& cell_cur : row_cur.vec_cells) {
        RoWant want_out{};
        want_out.u4_row = cell_cur.u4_row;
        want_out.u4_col = cell_cur.u4_col;
        want_out.e_id = cell_cur.e_id;
        want_out.fp8_value = cell_cur.fp8_value;
        want_out.u2_xf = cell_cur.u2_xf;
        want_out.e_errcode = cell_cur.e_errcode;
        want_out.b_bool = cell_cur.b_bool;
        want_out.b_err = cell_cur.b_err;
        want_out.b_text =
            cell_cur.e_id == cppxls::core::Record::kFormula &&
            cell_cur.opt_str.has_value();
        if (cell_cur.u4_sst != cppxls::core::kU4SstNone) {
          want_out.str_text = res_wb->vec_sst[cell_cur.u4_sst];
        } else if (cell_cur.opt_str) {
          want_out.str_text = *cell_cur.opt_str;
        }
        if (cell_cur.opt_formula) {
          want_out.str_formula = *cell_cur.opt_formula;
        }
        out.vec_cells.push_back(std::move(want_out));
      }
    }
  }
  out.b_ok = true;
  return out;
}

[[nodiscard]] auto fn_ro_read(const std::vector<std::byte>& vec_xlsx,
                              std::string_view str_password = {}) -> RoOut {
  RoOut out{};
  auto res_rbook{cppxls::xlsx::readonly_open_buffer(vec_xlsx, str_password)};
  if (!res_rbook) {
    out.e_code = res_rbook.error().e_code;
    out.str_msg = res_rbook.error().str_message;
    return out;
  }
  cppxls::xlsx::ReadOnlyCursor rocur_state{};
  std::vector<cppxls::xlsx::SeqCell> vec_views{};
  while (true) {
    auto res_next{cppxls::xlsx::readonly_sheet_next(*res_rbook, rocur_state)};
    if (!res_next) {
      out.e_code = res_next.error().e_code;
      out.str_msg = res_next.error().str_message;
      return out;
    }
    if (!*res_next) {
      break;
    }
    out.vec_names.emplace_back(rocur_state.str_sheet_name);
    for (const cppxls::xlsx::SeqCell& scell_cur : rocur_state.vec_stage) {
      RoWant want_out{};
      want_out.u4_row = scell_cur.u4_row;
      want_out.u4_col = scell_cur.u4_col;
      want_out.e_id = scell_cur.e_id;
      want_out.fp8_value = scell_cur.fp8_value;
      want_out.u2_xf = scell_cur.u2_xf;
      want_out.e_errcode = scell_cur.e_errcode;
      want_out.b_bool = scell_cur.b_bool;
      want_out.b_err = scell_cur.b_err;
      want_out.b_text = scell_cur.b_text;
      want_out.str_text = std::string{scell_cur.str_text};
      want_out.str_formula = std::string{scell_cur.str_formula};
      out.vec_cells.push_back(std::move(want_out));
      vec_views.push_back(scell_cur);
    }
  }
  out.b_ok = true;
  out.st_fallbacks = rocur_state.st_fallbacks;
  for (std::size_t st_i{0}; st_i < vec_views.size(); ++st_i) {
    if (std::string_view{vec_views[st_i].str_text} !=
            out.vec_cells[st_i].str_text ||
        std::string_view{vec_views[st_i].str_formula} !=
            out.vec_cells[st_i].str_formula) {
      out.b_views_stable = false;
    }
  }
  return out;
}

[[nodiscard]] auto fn_ro_diff(const RoOut& out_a, const RoOut& out_b)
    -> std::string {
  if (out_a.b_ok != out_b.b_ok) {
    return std::format("ok {} vs {}", out_a.b_ok, out_b.b_ok);
  }
  if (!out_a.b_ok) {
    if (out_a.e_code != out_b.e_code || out_a.str_msg != out_b.str_msg) {
      return std::format("error {} [{}] vs {} [{}]",
                         cppxls::core::error_text(out_a.e_code),
                         out_a.str_msg, cppxls::core::error_text(out_b.e_code),
                         out_b.str_msg);
    }
    return {};
  }
  if (out_a.vec_names != out_b.vec_names) {
    return "sheet names differ";
  }
  if (out_a.vec_cells.size() != out_b.vec_cells.size()) {
    return std::format("cells {} vs {}", out_a.vec_cells.size(),
                       out_b.vec_cells.size());
  }
  for (std::size_t st_i{0}; st_i < out_a.vec_cells.size(); ++st_i) {
    const RoWant& want_a{out_a.vec_cells[st_i]};
    const RoWant& want_b{out_b.vec_cells[st_i]};
    if (want_a.u4_row != want_b.u4_row || want_a.u4_col != want_b.u4_col ||
        want_a.e_id != want_b.e_id ||
        want_a.fp8_value != want_b.fp8_value ||
        want_a.u2_xf != want_b.u2_xf || want_a.e_errcode != want_b.e_errcode ||
        want_a.b_bool != want_b.b_bool || want_a.b_err != want_b.b_err ||
        want_a.b_text != want_b.b_text || want_a.str_text != want_b.str_text ||
        want_a.str_formula != want_b.str_formula) {
      return std::format("cell {} differs", st_i);
    }
  }
  return {};
}

constexpr std::string_view kStrRoSst{
    R"XS(<si><t>first</t></si><si><t>a &amp; b</t></si>
<si><r><rPr b="1"/><t>rich</t></r><r><t>&#108;ine</t></r>
<rPh sb="0" eb="4"><t>kanji</t></rPh></si>
<si><t xml:space="preserve"> sp </t></si>
<si><t>plain</t><t>+more</t></si><si><t><![CDATA[cd&ata]]></t></si>
<si><t>caf&#233; &#252;ber &#946; &#20013;</t></si>)XS"};

struct RoCase {
  std::string_view str_name{};
  std::string str_sheet1{};
  std::string str_sheet2{};
  std::string str_sst{};
};

[[nodiscard]] auto fn_ro_cases() -> std::vector<RoCase> {
  std::vector<RoCase> vec_out{};
  const auto fn_add = [&](std::string_view str_name, std::string str_sheet1,
                         std::string str_sheet2 = std::string{},
                         std::string str_sst = std::string{}) {
    vec_out.push_back(RoCase{str_name, std::move(str_sheet1),
                             std::move(str_sheet2), std::move(str_sst)});
  };
  fn_add("mixed_types",
         R"XS(<sheetData><row r="1">
<c r="A1"><v>1.5</v></c><c r="B1" t="s"><v>0</v></c><c r="C1" t="b"><v>1</v></c>
<c r="D1" t="e"><v>#DIV/0!</v></c><c r="E1" t="str"><v>hi &amp; bye</v></c>
<c r="F1" t="inlineStr"><is><t>in &lt;line&gt;</t></is></c><c r="G1" s="3"/>
<c r="H1"><f>A1*2</f><v>3</v></c><c r="I1" t="s"><v>1</v></c>
<c r="J1" t="s"><v>2</v></c><c r="K1" t="s"><v>3</v></c>
<c r="L1" t="s"><v>4</v></c><c r="M1" t="s"><v>5</v></c>
<c r="N1" t="s"><v>6</v></c></row></sheetData><pageMargins left="0.7"/>)XS",
         std::string{}, std::string{kStrRoSst});
  fn_add("auto_coords",
         R"XS(<sheetData><row><c><v>1</v></c><c><v>2</v></c></row>
<row><c><v>3</v></c></row>
<row r="10"><c t="b"><v>0</v></c><c><f>1+1</f></c></row></sheetData>)XS");
  fn_add("inline_rich",
         R"XS(<sheetData><row r="1">
<c r="A1" t="inlineStr"><is><r><rPr b="1"/><t>ab</t></r><r><t>cd</t></r>
<rPh sb="0" eb="2"><t>kanji</t></rPh></is></c>
<c r="B1" t="inlineStr"><is><t> x </t></is></c></row></sheetData>)XS");
  fn_add("array_formula",
         R"XS(<sheetData><row r="1">
<c r="A1"><f t="array" ref="A1:A2">SUM(B1:B2)</f><v>3</v></c><c r="B1"><v>1</v>
</c></row><row r="2">
<c r="A2"><f t="array" ref="A1:A2">SUM(B1:B2)</f><v>3</v></c>
<c r="B2"><v>2</v></c></row></sheetData>)XS");
  fn_add("formula_sst_cached",
         R"XS(<sheetData><row r="1"><c r="A1" t="s"><f>"x"</f><v>0</v></c>
<c r="B1"><v>2</v></c></row></sheetData>)XS",
         std::string{}, std::string{kStrRoSst});
  fn_add("noise_nodes",
         R"XS(<?pi x?><!-- c --><sheetPr><tabColor rgb="FF0000"/></sheetPr>
<dimension ref="A1:B2"/><sheetViews><sheetView workbookViewId="0"/></sheetViews>
<sheetFormatPr defaultRowHeight="15"/>
<sheetData>
  <row r="1">
    <c r="A1"><v>1</v></c>
    <c r="B1" t="inlineStr"><is><t><![CDATA[a&b]]></t></is></c>
  </row>
  <row r="2"><c r="A2" t="e"><v>#N/A</v></c></row>
</sheetData>
<cols><col min="1" max="2" width="10" customWidth="1"/></cols>)XS");
  fn_add("empty_cells",
         R"XS(<sheetData><row r="1"><c r="A1" s="2"/><c r="B1"/>
<c r="C1"><v></v></c><c r="D1" t="b"><v></v></c></row>
<row r="2"><c r="A2" t="inlineStr"><is><t></t></is></c></row></sheetData>)XS");
  fn_add("two_sheets",
         R"XS(<sheetData><row r="1"><c r="A1"><v>1</v></c></row>
</sheetData>)XS",
         R"XS(<sheetData><row r="1"><c r="A1" t="s"><v>0</v></c>
<c r="B1"><v>2</v></c></row></sheetData>)XS",
         R"XS(<si><t>sheet two</t></si>)XS");
  fn_add("unsorted_rows",
         R"XS(<sheetData><row r="3"><c r="A3"><v>3</v></c></row>
<row r="1"><c r="A1"><v>1</v></c></row>
<row r="2"><c r="A2"><v>2</v></c></row></sheetData>)XS",
         std::string{}, std::string{});
  fn_add("unsorted_cols",
         R"XS(<sheetData><row r="1"><c r="B1"><v>2</v></c>
<c r="A1"><v>1</v></c></row></sheetData>)XS",
         std::string{}, std::string{});
  fn_add("dup_sorted",
         R"XS(<sheetData><row r="1"><c r="A1"><v>1</v></c><c r="A1"><v>2</v></c>
<c r="B1"><v>3</v></c></row></sheetData>)XS",
         std::string{}, std::string{});
  fn_add("dup_unsorted",
         R"XS(<sheetData><row r="1"><c r="A1"><v>1</v></c></row>
<row r="2"><c r="A1"><v>4</v></c><c r="A2" t="s"><v>0</v></c></row>
<row r="1"><c r="A1" t="s"><v>1</v></c></row></sheetData>)XS",
         std::string{}, R"XS(<si><t>one</t></si><si><t>two</t></si>)XS");
  fn_add("merges_anchor",
         R"XS(<sheetData><row r="1"><c r="A1"><v>1</v></c></row></sheetData>
<mergeCells count="2"><mergeCell ref="A1:B2"/><mergeCell ref="D4:E5"/>
</mergeCells>)XS",
         std::string{}, std::string{});
  fn_add("merges_no_data",
         R"XS(<sheetData/>
<mergeCells count="1"><mergeCell ref="B2:C3"/></mergeCells>)XS",
         std::string{}, std::string{});
  fn_add("shared_formula",
         R"XS(<sheetData><row r="1"><c r="A1"><v>1</v></c>
<c r="B1"><f t="shared" ref="B1:B3" si="0">A1*2</f><v>2</v></c></row>
<row r="2"><c r="A2"><v>2</v></c>
<c r="B2"><f t="shared" si="0"/><v>4</v></c></row>
<row r="3"><c r="A3"><v>3</v></c>
<c r="B3"><f t="shared" si="0"/></c></row></sheetData>)XS",
         std::string{}, std::string{});
  fn_add("rows_1_2_1",
         R"XS(<sheetData><row r="1"><c r="A1"><v>1</v></c></row>
<row r="2"><c r="A2"><v>2</v></c></row>
<row r="1"><c r="B1"><v>3</v></c></row></sheetData>)XS",
         std::string{}, std::string{});
  fn_add("row_r_equal",
         R"XS(<sheetData><row r="5"><c r="A5"><v>1</v></c></row>
<row r="5"><c r="B5"><v>2</v></c></row></sheetData>)XS");
  fn_add("is_with_t_n",
         R"XS(<sheetData><row r="1"><c r="A1" t="n"><is><t>5</t></is></c>
</row></sheetData>)XS",
         std::string{}, std::string{});
  fn_add("two_v",
         R"XS(<sheetData><row r="1"><c r="A1"><v>1</v><v>2</v></c></row>
</sheetData>)XS",
         std::string{}, std::string{});
  fn_add("empty_sheet", R"XS(<sheetData/>)XS");
  fn_add("err_bad_ref",
         R"XS(<sheetData><row r="1"><c r="A"><v>1</v></c></row>
</sheetData>)XS");
  fn_add("err_a0",
         R"XS(<sheetData><row r="1"><c r="A0"><v>1</v></c></row></sheetData>
)XS");
  fn_add("err_col_range",
         R"XS(<sheetData><row r="1"><c r="XFE1"><v>1</v></c></row>
</sheetData>)XS");
  fn_add("err_row_number",
         R"XS(<sheetData><row r="0"><c r="A1"><v>1</v></c></row></sheetData>
)XS");
  fn_add("err_sst_range",
         R"XS(<sheetData><row r="1"><c r="A1" t="s"><v>9</v></c></row>
</sheetData>)XS");
  fn_add("err_bad_number",
         R"XS(<sheetData><row r="1"><c r="A1"><v>abc</v></c></row></sheetData>
)XS");
  fn_add("err_truncated",
         R"XS(<sheetData><row r="1"><c r="A1"><v>1</v></c></row>)XS");
  fn_add("empty_row_r",
         R"XS(<sheetData><row r="5"/><row><c><v>1</v></c></row></sheetData>
)XS",
         std::string{}, std::string{});
  fn_add("empty_rows",
         R"XS(<sheetData><row/><row><c><v>1</v></c></row></sheetData>)XS",
         std::string{}, std::string{});
  fn_add("trailing_empty_row",
         R"XS(<sheetData><row r="1"><c r="A1"><v>1</v></c></row>
<row r="5"/></sheetData>)XS",
         std::string{}, std::string{});
  fn_add("v_inline_str",
         R"XS(<sheetData><row r="1">
<c r="A1" t="inlineStr"><v>3</v></c></row></sheetData>)XS",
         std::string{}, std::string{});
  fn_add("cell_no_value",
         R"XS(<sheetData><row r="1"><c r="A1" t="str"/><c r="B1" t="b"/>
<c r="C1" t="e"/><c r="D1" t="inlineStr"/><c r="E1"/></row></sheetData>)XS",
         std::string{}, std::string{});
  fn_add("cell_ws_only",
         R"XS(<sheetData><row r="1"><c r="A1" t="b"> </c>
<c r="B1" t="str">

</c></row></sheetData>)XS",
         std::string{}, std::string{});
  fn_add("empty_cell_t_s",
         R"XS(<sheetData><row r="1"><c r="A1" t="s"/></row></sheetData>)XS",
         std::string{}, R"XS(<si><t>x</t></si>)XS");
  fn_add("two_f",
         R"XS(<sheetData><row r="1">
<c r="A1"><f>A1</f><f></f><v>1</v></c></row></sheetData>)XS",
         std::string{}, std::string{});
  fn_add("row_outside",
         R"XS(<row r="1"><c r="A1"><v>1</v></c></row>
<sheetData><row r="5"><c r="A5"><v>2</v></c></row></sheetData>)XS",
         std::string{}, std::string{});
  fn_add("cell_outside_row",
         R"XS(<sheetData><c r="A1"><v>1</v></c>
<row r="2"><c r="A2"><v>2</v></c></row></sheetData>)XS",
         std::string{}, std::string{});
  fn_add("cell_after_row",
         R"XS(<sheetData><row r="1"><c r="A1"><v>1</v></c></row>
<c r="A2"><v>2</v></c></sheetData>)XS",
         std::string{}, std::string{});
  fn_add("nested_row",
         R"XS(<sheetData><row r="1"><row r="2"><c r="A2"><v>2</v></c></row>
</row></sheetData>)XS",
         std::string{}, std::string{});
  fn_add("merges_before_data",
         R"XS(<mergeCells count="1"><mergeCell ref="B2:C3"/></mergeCells>
<sheetData><row r="1"><c r="A1"><v>1</v></c></row></sheetData>)XS",
         std::string{}, std::string{});
  fn_add("merges_empty",
         R"XS(<sheetData><row r="1"><c r="A1"><v>1</v></c></row></sheetData>
<mergeCells count="0"/>)XS");
  fn_add("second_sheet_data",
         R"XS(<sheetData/><sheetData><row r="1"><c r="A1"><v>1</v></c></row>
</sheetData>)XS",
         std::string{}, std::string{});
  fn_add("two_sheet_data",
         R"XS(<sheetData><row r="1"><c r="A1"><v>1</v></c></row></sheetData>
<sheetData><row r="2"><c r="A2"><v>2</v></c></row></sheetData>)XS",
         std::string{}, std::string{});
  fn_add("number_bounds",
         R"XS(<sheetData><row r="1">
<c r="A1"><v>1.7976931348623157e308</v></c>
<c r="B1"><v>-1.7976931348623157e308</v></c>
<c r="C1"><v>2.2250738585072014e-308</v></c>
<c r="D1"><v>5e-324</v></c><c r="E1"><v>-0</v></c>
<c r="F1"><v>9007199254740993</v></c>
<c r="G1"><v>1E+5</v></c><c r="H1"><v>0.1</v></c>
<c r="I1"><v>4.9406564584124654e-324</v></c>
<c r="J1"><v>18446744073709551616</v></c>
</row></sheetData>)XS");
  fn_add("err_number_overflow",
         R"XS(<sheetData><row r="1"><c r="A1"><v>1</v></c>
<c r="B1"><v>1e309</v></c></row></sheetData>)XS");
  fn_add("err_number_point",
         R"XS(<sheetData><row r="1"><c r="A1"><v>.</v></c></row>
</sheetData>)XS");
  fn_add("sst_mixed_fallback",
         R"XS(<sheetData><row r="2"><c r="A2" t="s"><v>6</v></c>
<c r="B2" t="s"><v>5</v></c></row>
<row r="1"><c r="A1" t="s"><v>4</v></c><c r="B1" t="s"><v>3</v></c>
<c r="C1" t="s"><v>2</v></c></row></sheetData>)XS",
         std::string{},
         std::string{kStrRoSst});
  fn_add("nested_sheet_data",
         R"XS(<sheetData><row r="1"><c r="A1"><v>1</v></c></row>
<sheetData><row r="2"><c r="A2"><v>2</v></c></row></sheetData>
<row r="3"><c r="A3"><v>3</v></c></row></sheetData>)XS");
  fn_add("nested_empty_sheet_data",
         R"XS(<sheetData><row r="1"><c r="A1"><v>1</v></c></row>
<sheetData/><row r="2"><c r="A2"><v>2</v></c></row></sheetData>)XS");
  fn_add("str_formula_fallback",
         R"XS(<sheetData><row r="2">
<c r="A2" t="str"><f>A1&amp;B1</f><v>hi &amp; bye</v></c></row>
<row r="1"><c r="A1"><v>1</v></c><c r="B1" t="inlineStr"><is><t>in</t></is>
</c></row></sheetData>)XS",
         std::string{}, std::string{});
  fn_add("fallback_then_clean",
         R"XS(<sheetData><row r="2"/><row r="1"><c r="A1"><v>1</v></c></row>
</sheetData>)XS",
         R"XS(<sheetData><row r="1"><c r="A1" t="inlineStr"><is><t>two</t>
</is></c></row></sheetData>)XS",
         std::string{});
  return vec_out;
}

[[nodiscard]] auto fn_ro_parity(const RoCase& rcase_source, bool b_deflate)
    -> std::string {
  XlsxSpec spec_cur{};
  spec_cur.str_sheet1 = rcase_source.str_sheet1;
  spec_cur.str_sheet2 = rcase_source.str_sheet2;
  spec_cur.str_sst = rcase_source.str_sst;
  spec_cur.b_deflate = b_deflate;
  const std::vector<std::byte> vec_xlsx{make_xlsx(spec_cur)};
  const RoOut out_full{fn_ro_full(vec_xlsx)};
  const RoOut out_ro{fn_ro_read(vec_xlsx)};
  const std::string str_diff{fn_ro_diff(out_full, out_ro)};
  if (!str_diff.empty()) {
    return std::format("{} [fallbacks {}]", str_diff, out_ro.st_fallbacks);
  }
  if (!out_ro.b_views_stable) {
    return "views changed after later sheets";
  }
  return {};
}

}

auto case_xlsx_readonly_parity() -> int {
  bool b_deflate{false};
  for (const RoCase& rcase_cur : fn_ro_cases()) {
    const std::string str_diff{fn_ro_parity(rcase_cur, b_deflate)};
    b_deflate = !b_deflate;
    if (!str_diff.empty()) {
      std::println("readonly parity {}: {}", rcase_cur.str_name, str_diff);
      return 1;
    }
  }
  return 0;
}

auto case_xlsx_readonly_entries() -> int {
  XlsxSpec spec_out{};
  spec_out.str_sst = "<si><t>alpha</t></si>";
  spec_out.str_sheet1 =
      "<sheetData><row r=\"1\"><c r=\"A1\"><v>1</v></c>"
      "<c r=\"B1\" t=\"s\"><v>0</v></c>"
      "<c r=\"C1\" t=\"inlineStr\"><is><t>in&amp;line</t></is></c>"
      "</row></sheetData>";
  spec_out.str_sheet2 =
      "<sheetData><row r=\"1\"><c r=\"A1\"><f>B9+1</f><v>2</v></c>"
      "</row></sheetData>";
  const std::vector<std::byte> vec_xlsx{make_xlsx(spec_out)};
  const std::filesystem::path pth_tmp{"xlsx_readonly_entries.tmp"};
  std::error_code ec_remove{};
  std::filesystem::remove(pth_tmp, ec_remove);
  const auto res_write{cppxls::core::write_file_bytes(pth_tmp, vec_xlsx)};
  if (!res_write) {
    std::println("readonly fixture write failed: {}",
                 res_write.error().str_message);
    return 1;
  }
  const auto fn_line = [](std::uint32_t u4_row, std::uint32_t u4_col,
                          cppxls::core::Record e_id, double fp8_value,
                          std::string_view str_text,
                          std::string_view str_formula) {
    return std::format("{}:{}:{}:{}:{}:{}", u4_row, u4_col,
                       static_cast<int>(e_id), fp8_value, str_text,
                       str_formula);
  };
  const std::vector<std::string> vec_want{
      fn_line(0, 0, cppxls::core::Record::kNumber, 1.0, "", ""),
      fn_line(0, 1, cppxls::core::Record::kLabelSst, 0.0, "alpha", ""),
      fn_line(0, 2, cppxls::core::Record::kLabel, 0.0, "in&line", ""),
      fn_line(0, 0, cppxls::core::Record::kFormula, 2.0, "", "B9+1")};
  const std::vector<std::size_t> vec_want_idx{0, 0, 0, 1};
  const std::vector<std::string> vec_want_names{"Sheet1", "Sheet1", "Sheet1",
                                                "Sheet2"};
  const auto fn_pass = [&](cppxls::xlsx::ReadOnlyBook& rbook_source) -> bool {
    std::vector<std::string> vec_seen{};
    std::vector<std::size_t> vec_idx{};
    std::vector<std::string> vec_names{};
    const auto res_consume{cppxls::xlsx::readonly_consume(
        rbook_source,
        [&](std::size_t st_sheet, std::string_view str_name,
            const cppxls::xlsx::SeqCell& scell_cur) {
          vec_idx.push_back(st_sheet);
          vec_names.emplace_back(str_name);
          vec_seen.push_back(fn_line(scell_cur.u4_row, scell_cur.u4_col,
                                     scell_cur.e_id, scell_cur.fp8_value,
                                     scell_cur.str_text,
                                     scell_cur.str_formula));
          return true;
        })};
    return res_consume && *res_consume == 4 && vec_seen == vec_want &&
           vec_idx == vec_want_idx && vec_names == vec_want_names;
  };
  int i4_bad{0};
  for (std::size_t st_entry{0}; st_entry < 3; ++st_entry) {
    auto res_rbook{
        st_entry == 0
            ? cppxls::xlsx::readonly_open_file(pth_tmp)
            : st_entry == 1
                  ? cppxls::xlsx::readonly_open_buffer(vec_xlsx)
                  : cppxls::xlsx::readonly_open_owned(
                        std::vector<std::byte>{vec_xlsx})};
    if (!res_rbook) {
      std::println("readonly open {} failed: {}", st_entry,
                   res_rbook.error().str_message);
      i4_bad = 1;
      break;
    }
    if (!fn_pass(*res_rbook) || !fn_pass(*res_rbook)) {
      std::println("readonly consume {} wrong", st_entry);
      i4_bad = 1;
      break;
    }
  }
  std::filesystem::remove(pth_tmp, ec_remove);
  return i4_bad;
}

auto case_xlsx_readonly_early_stop() -> int {
  XlsxSpec spec_out{};
  spec_out.str_sheet1 =
      "<sheetData><row r=\"1\"><c r=\"A1\"><v>1</v></c><c r=\"B1\"><v>2</v>"
      "</c><c r=\"C1\"><v>3</v></c></row></sheetData>";
  spec_out.str_sheet2 =
      "<sheetData><row r=\"1\"><c r=\"A1\"><v>4</v></c><c r=\"B1\"><v>5</v>"
      "</c></row></sheetData>";
  auto res_rbook{
      cppxls::xlsx::readonly_open_owned(make_xlsx(spec_out), {})};
  if (!res_rbook) {
    std::println("readonly open failed: {}", res_rbook.error().str_message);
    return 1;
  }
  const auto fn_run =
      [&](const auto& fn_stop) -> std::pair<std::size_t, std::size_t> {
    std::size_t st_calls{0};
    const auto res_consume{cppxls::xlsx::readonly_consume(
        *res_rbook,
        [&](std::size_t st_sheet, std::string_view,
            const cppxls::xlsx::SeqCell& scell_cur) {
          ++st_calls;
          return !fn_stop(st_sheet, scell_cur);
        })};
    if (!res_consume) {
      return {static_cast<std::size_t>(-1), st_calls};
    }
    return {*res_consume, st_calls};
  };
  std::size_t st_bad{0};
  if (fn_run([](std::size_t st_sheet,
                const cppxls::xlsx::SeqCell& scell_cur) {
        return st_sheet == 0 && scell_cur.u4_col == 1;
      }) != std::pair<std::size_t, std::size_t>{1, 2}) {
    ++st_bad;
  }
  if (fn_run([](std::size_t st_sheet, const cppxls::xlsx::SeqCell&) {
        return st_sheet == 1;
      }) != std::pair<std::size_t, std::size_t>{3, 4}) {
    ++st_bad;
  }
  if (fn_run([](std::size_t, const cppxls::xlsx::SeqCell&) {
        return false;
      }) != std::pair<std::size_t, std::size_t>{5, 5}) {
    ++st_bad;
  }
  if (fn_run([](std::size_t, const cppxls::xlsx::SeqCell&) {
        return true;
      }) != std::pair<std::size_t, std::size_t>{0, 1}) {
    ++st_bad;
  }
  cppxls::xlsx::ReadOnlyCursor rocur_state{};
  std::size_t st_sheets{0};
  while (true) {
    auto res_next{cppxls::xlsx::readonly_sheet_next(*res_rbook, rocur_state)};
    if (!res_next) {
      ++st_bad;
      break;
    }
    if (!*res_next) {
      break;
    }
    ++st_sheets;
  }
  const auto res_again{
      cppxls::xlsx::readonly_sheet_next(*res_rbook, rocur_state)};
  if (st_sheets != 2 || !res_again || *res_again ||
      !rocur_state.vec_stage.empty()) {
    ++st_bad;
  }
  if (st_bad != 0) {
    std::println("readonly early stop: {} checks failed", st_bad);
    return 1;
  }
  return 0;
}

auto case_xlsx_readonly_views_stable() -> int {
  XlsxSpec spec_out{};
  spec_out.str_sst = "<si><t>sst &amp; one</t></si><si><t>sst two</t></si>";
  spec_out.str_sheet1 =
      "<sheetData><row r=\"1\"><c r=\"A1\" t=\"s\"><v>0</v></c>"
      "<c r=\"B1\" t=\"inlineStr\"><is><t>inline &lt;one&gt;</t></is></c>"
      "<c r=\"C1\"><f>A1&amp;B1</f><v>3</v></c>"
      "<c r=\"D1\" t=\"str\"><v>cached &quot;str&quot;</v></c>"
      "</row></sheetData>";
  spec_out.str_sheet2 =
      "<sheetData><row r=\"3\"><c r=\"A3\" t=\"s\"><v>1</v></c></row>"
      "<row r=\"1\"><c r=\"A1\" t=\"inlineStr\"><is><t>fallback inline</t>"
      "</is></c><c r=\"B1\"><f t=\"shared\" ref=\"B1:B2\" si=\"0\">A1*2</f>"
      "<v>7</v></c></row>"
      "<row r=\"2\"><c r=\"A2\"><v>5</v></c>"
      "<c r=\"B2\"><f t=\"shared\" si=\"0\"/></c></row></sheetData>";
  const std::vector<std::byte> vec_xlsx{make_xlsx(spec_out)};
  auto res_rbook{cppxls::xlsx::readonly_open_owned(
      std::vector<std::byte>{vec_xlsx}, {})};
  if (!res_rbook) {
    std::println("readonly open failed: {}", res_rbook.error().str_message);
    return 1;
  }
  std::vector<std::string_view> vec_text{};
  std::vector<std::string_view> vec_formula{};
  std::vector<std::string_view> vec_names{};
  cppxls::xlsx::ReadOnlyCursor rocur_state{};
  while (true) {
    auto res_next{cppxls::xlsx::readonly_sheet_next(*res_rbook, rocur_state)};
    if (!res_next) {
      std::println("readonly sheet failed: {}",
                   res_next.error().str_message);
      return 1;
    }
    if (!*res_next) {
      break;
    }
    vec_names.push_back(rocur_state.str_sheet_name);
    for (const cppxls::xlsx::SeqCell& scell_cur : rocur_state.vec_stage) {
      vec_text.push_back(scell_cur.str_text);
      vec_formula.push_back(scell_cur.str_formula);
    }
  }
  const RoOut out_full{fn_ro_full(vec_xlsx)};
  const auto fn_views_ok = [&]() -> bool {
    if (!out_full.b_ok ||
        vec_names.size() != out_full.vec_names.size() ||
        vec_text.size() != out_full.vec_cells.size()) {
      return false;
    }
    for (std::size_t st_i{0}; st_i < out_full.vec_names.size(); ++st_i) {
      if (vec_names[st_i] != out_full.vec_names[st_i]) {
        return false;
      }
    }
    for (std::size_t st_i{0}; st_i < vec_text.size(); ++st_i) {
      if (vec_text[st_i] != out_full.vec_cells[st_i].str_text ||
          vec_formula[st_i] != out_full.vec_cells[st_i].str_formula) {
        return false;
      }
    }
    return true;
  };
  if (!fn_views_ok()) {
    std::println("readonly views changed after later sheets and fallback");
    return 1;
  }
  cppxls::xlsx::ReadOnlyBook rbook_moved{std::move(*res_rbook)};
  if (!fn_views_ok()) {
    std::println("readonly views changed after the book was moved");
    return 1;
  }
  return 0;
}

auto case_xlsx_readonly_encrypted() -> int {
  XlsxSpec spec_out{};
  spec_out.str_sst = "<si><t>secret &amp; sst</t></si>";
  spec_out.str_sheet1 =
      "<sheetData><row r=\"1\"><c r=\"A1\" t=\"s\"><v>0</v></c>"
      "<c r=\"B1\" t=\"inlineStr\"><is><t>inline secret</t></is></c>"
      "<c r=\"C1\"><v>42</v></c></row></sheetData>";
  spec_out.b_deflate = true;
  const std::vector<std::byte> vec_zip{make_xlsx(spec_out)};
  const RoOut out_plain{fn_ro_read(vec_zip)};
  if (!out_plain.b_ok || out_plain.vec_cells.size() != 3) {
    std::println("readonly plaintext read failed");
    return 1;
  }
  auto res_std{t_std_ole(vec_zip, "pw2")};
  if (!res_std) {
    std::println("standard fixture failed: {}", res_std.error().str_message);
    return 1;
  }
  const std::array<std::vector<std::byte>, 2> arr_enc{
      t_agile_ole(vec_zip, "pw1", 64), std::move(*res_std)};
  const std::array<std::string_view, 2> arr_pw{"pw1", "pw2"};
  std::size_t st_bad{0};
  for (std::size_t st_i{0}; st_i < arr_enc.size(); ++st_i) {
    const RoOut out_ro{fn_ro_read(arr_enc[st_i], arr_pw[st_i])};
    const std::string str_diff{fn_ro_diff(out_plain, out_ro)};
    if (!str_diff.empty() || !out_ro.b_views_stable) {
      std::println("readonly encrypted {}: {}", st_i, str_diff);
      ++st_bad;
    }
  }
  const auto fn_open_code = [&](const std::vector<std::byte>& vec_data,
                                std::string_view str_pw,
                                cppxls::core::ErrorCode e_want) -> bool {
    auto res_ro{cppxls::xlsx::readonly_open_buffer(vec_data, str_pw)};
    if (res_ro) {
      return e_want == cppxls::core::ErrorCode::kOk;
    }
    return res_ro.error().e_code == e_want;
  };
  if (!fn_open_code(arr_enc[0], "pw1", cppxls::core::ErrorCode::kOk) ||
      !fn_open_code(arr_enc[1], "pw2", cppxls::core::ErrorCode::kOk)) {
    ++st_bad;
  }
  if (!fn_open_code(arr_enc[0], {},
                    cppxls::core::ErrorCode::kUnsupportedEncryption) ||
      !fn_open_code(arr_enc[1], {},
                    cppxls::core::ErrorCode::kUnsupportedEncryption) ||
      !fn_open_code(vec_zip, "pw",
                    cppxls::core::ErrorCode::kUnsupportedEncryption)) {
    ++st_bad;
  }
  if (!fn_open_code(arr_enc[0], "wrong",
                    cppxls::core::ErrorCode::kWrongPassword) ||
      !fn_open_code(arr_enc[1], "bad",
                    cppxls::core::ErrorCode::kWrongPassword)) {
    ++st_bad;
  }
  if (!fn_open_code(arr_enc[0], "\xFF", cppxls::core::ErrorCode::kInvalid) ||
      !fn_open_code(vec_zip, "\xC3\x28", cppxls::core::ErrorCode::kInvalid)) {
    ++st_bad;
  }
  if (st_bad != 0) {
    std::println("readonly encrypted: {} checks failed", st_bad);
    return 1;
  }
  return 0;
}

auto case_xlsx_readonly_errors() -> int {
  const auto fn_open_diff =
      [&](const std::vector<std::byte>& vec_data) -> std::string {
    return fn_ro_diff(fn_ro_full(vec_data), fn_ro_read(vec_data));
  };
  const std::vector<std::byte> vec_junk{std::byte{0x00}, std::byte{0x01},
                                        std::byte{0x02}};
  const std::string str_junk{fn_open_diff(vec_junk)};
  const std::string str_no_book{
      fn_open_diff(make_zip({{"a.xml", "<a/>", 0, false}}))};
  if (!str_junk.empty() || !str_no_book.empty()) {
    std::println("readonly open errors differ from the full pipeline: {} | {}",
                 str_junk, str_no_book);
    return 1;
  }
  XlsxSpec spec_out{};
  spec_out.str_target1 = "worksheets/missing.xml";
  const std::vector<std::byte> vec_xlsx{make_xlsx(spec_out)};
  const RoOut out_full{fn_ro_full(vec_xlsx)};
  const RoOut out_ro{fn_ro_read(vec_xlsx)};
  const std::string str_diff{fn_ro_diff(out_full, out_ro)};
  if (!str_diff.empty() || out_full.b_ok ||
      out_full.e_code != cppxls::core::ErrorCode::kStreamNotFound) {
    std::println("readonly missing sheet part: {}", str_diff);
    return 1;
  }
  const std::vector<std::byte> vec_no_sheets{make_zip({
      {"[Content_Types].xml",
       "<Types xmlns=\"http://schemas.openxmlformats.org/package/2006/"
       "content-types\"><Default Extension=\"rels\" ContentType=\""
       "application/vnd.openxmlformats-package.relationships+xml\"/>"
       "<Default Extension=\"xml\" ContentType=\"application/xml\"/>"
       "<Override PartName=\"/xl/workbook.xml\" ContentType=\"application/"
       "vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml\"/>"
       "</Types>",
       0, false},
      {"_rels/.rels",
       "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/"
       "2006/relationships\"><Relationship Id=\"rId1\" Type=\"http://"
       "schemas.openxmlformats.org/officeDocument/2006/relationships/"
       "officeDocument\" Target=\"xl/workbook.xml\"/></Relationships>",
       0, false},
      {"xl/workbook.xml",
       "<workbook xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/"
       "2006/main\"><sheets/></workbook>",
       0, false},
      {"xl/_rels/workbook.xml.rels",
       "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/"
       "2006/relationships\"/>",
       0, false},
  })};
  const RoOut out_none_full{fn_ro_full(vec_no_sheets)};
  const RoOut out_none_ro{fn_ro_read(vec_no_sheets)};
  if (out_none_full.b_ok || out_none_ro.b_ok ||
      out_none_full.e_code != cppxls::core::ErrorCode::kParse ||
      out_none_ro.e_code != out_none_full.e_code ||
      out_none_ro.str_msg != out_none_full.str_msg) {
    std::println("readonly workbook without sheets: {}",
                 fn_ro_diff(out_none_full, out_none_ro));
    return 1;
  }
  return 0;
}

auto case_xlsx_readonly_sheet_kinds() -> int {
  const std::string str_rel{
      "http://schemas.openxmlformats.org/officeDocument/2006/relationships/"};
  const std::string str_types{
      "<Types xmlns=\"http://schemas.openxmlformats.org/package/2006/"
      "content-types\">"
      "<Default Extension=\"rels\" ContentType=\"application/"
      "vnd.openxmlformats-package.relationships+xml\"/>"
      "<Default Extension=\"xml\" ContentType=\"application/xml\"/>"
      "<Override PartName=\"/xl/workbook.xml\" ContentType=\"application/"
      "vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml\"/>"
      "<Override PartName=\"/xl/worksheets/sheet1.xml\" ContentType="
      "\"application/vnd.openxmlformats-officedocument.spreadsheetml."
      "worksheet+xml\"/>"
      "<Override PartName=\"/xl/chartsheets/sheet1.xml\" ContentType="
      "\"application/vnd.openxmlformats-officedocument.spreadsheetml."
      "chartsheet+xml\"/></Types>"};
  const std::string str_ns{
      "xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\""};
  const std::string str_ns_r{
      "xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/"
      "relationships\""};
  const std::string str_pkg{
      "xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\""};
  const std::string str_sheets_two{
      "<sheet name=\"Data\" sheetId=\"1\" r:id=\"rId1\"/>"
      "<sheet name=\"Chart\" sheetId=\"2\" r:id=\"rId2\"/>"};
  const std::string str_sheets_three{
      str_sheets_two +
      "<sheet name=\"Ghost\" sheetId=\"3\" r:id=\"rId3\"/>"};
  const auto fn_rels = [&](const std::string& str_extra) {
    return "<Relationships " + str_pkg + "><Relationship Id=\"rId1\" Type=\"" +
           str_rel + "worksheet\" Target=\"worksheets/sheet1.xml\"/>" +
           "<Relationship Id=\"rId2\" Type=\"" + str_rel +
           "chartsheet\" Target=\"chartsheets/sheet1.xml\"/>" + str_extra +
           "</Relationships>";
  };
  const std::string str_ghost{"<Relationship Id=\"rId3\" Type=\"" +
                              str_rel + "worksheet\" Target=\"worksheets/"
                              "missing.xml\"/>"};
  const auto fn_make = [&](const std::string& str_sheets,
                           const std::string& str_extra) {
    return make_zip({
        {"[Content_Types].xml", str_types, 0, false},
        {"_rels/.rels",
         "<Relationships " + str_pkg + "><Relationship Id=\"rId1\" Type=\"" +
             str_rel + "officeDocument\" Target=\"xl/workbook.xml\"/>" +
             "</Relationships>",
         0, false},
        {"xl/workbook.xml",
         "<workbook " + str_ns + " " + str_ns_r + "><sheets>" + str_sheets +
             "</sheets></workbook>",
         0, false},
        {"xl/_rels/workbook.xml.rels", fn_rels(str_extra), 0, false},
        {"xl/worksheets/sheet1.xml",
         "<worksheet " + str_ns +
             "><sheetData><row r=\"1\"><c r=\"A1\"><v>7</v></c></row>"
             "</sheetData></worksheet>",
         0, false},
        {"xl/chartsheets/sheet1.xml",
         "<chartsheet " + str_ns + "/>", 0, false},
    });
  };
  const std::vector<std::byte> vec_two{
      fn_make(str_sheets_two, std::string{})};
  const RoOut out_two_full{fn_ro_full(vec_two)};
  const RoOut out_two_ro{fn_ro_read(vec_two)};
  std::string str_diff{fn_ro_diff(out_two_full, out_two_ro)};
  if (!str_diff.empty() || !out_two_full.b_ok ||
      out_two_full.vec_names.size() != 2 || !out_two_ro.b_ok ||
      out_two_ro.vec_names.size() != 2 || out_two_ro.vec_names[0] != "Data" ||
      out_two_ro.vec_names[1] != "Chart" ||
      out_two_ro.vec_cells.size() != 1 ||
      out_two_ro.vec_cells[0].fp8_value != 7.0) {
    std::println("readonly sheet kinds (worksheet + chartsheet): {}",
                 str_diff);
    return 1;
  }
  const std::vector<std::byte> vec_three{
      fn_make(str_sheets_three, str_ghost)};
  const RoOut out_three_full{fn_ro_full(vec_three)};
  const RoOut out_three_ro{fn_ro_read(vec_three)};
  str_diff = fn_ro_diff(out_three_full, out_three_ro);
  if (!str_diff.empty() || out_three_ro.b_ok ||
      out_three_ro.e_code != cppxls::core::ErrorCode::kStreamNotFound) {
    std::println("readonly sheet kinds (undeclared part): {}", str_diff);
    return 1;
  }
  auto res_seq{cppxls::xlsx::seq_open_buffer(vec_two, {})};
  if (!res_seq) {
    std::println("seq open failed: {}", res_seq.error().str_message);
    return 1;
  }
  const auto res_seq_s1{cppxls::xlsx::seq_sheet_next(*res_seq)};
  const auto res_seq_s2{cppxls::xlsx::seq_sheet_next(*res_seq)};
  if (!res_seq_s1 || !*res_seq_s1 || **res_seq_s1 != "Data" ||
      !res_seq_s2 || res_seq_s2->has_value()) {
    std::println("seq sheet list should skip the chartsheet");
    return 1;
  }
  auto res_rbook{cppxls::xlsx::readonly_open_buffer(vec_two, {})};
  if (!res_rbook) {
    std::println("readonly open failed: {}",
                 res_rbook.error().str_message);
    return 1;
  }
  std::vector<std::pair<std::size_t, std::string>> vec_seen{};
  const auto res_consume{cppxls::xlsx::readonly_consume(
      *res_rbook,
      [&](std::size_t st_sheet, std::string_view str_name,
          const cppxls::xlsx::SeqCell&) {
        vec_seen.emplace_back(st_sheet, str_name);
        return true;
      })};
  const std::vector<std::pair<std::size_t, std::string>> vec_want{
      {std::size_t{0}, std::string{"Data"}}};
  if (!res_consume || *res_consume != 1 || vec_seen != vec_want) {
    std::println("readonly sheet index or name wrong");
    return 1;
  }
  return 0;
}

auto case_xlsx_readonly_numbers() -> int {
  XlsxSpec spec_out{};
  spec_out.str_sheet1 =
      "<sheetData><row r=\"1\">"
      "<c r=\"A1\"><v>1.7976931348623157e308</v></c>"
      "<c r=\"B1\"><v>-1.7976931348623157e308</v></c>"
      "<c r=\"C1\"><v>2.2250738585072014e-308</v></c>"
      "<c r=\"D1\"><v>5e-324</v></c>"
      "<c r=\"E1\"><v>-0</v></c>"
      "<c r=\"F1\"><v>9007199254740993</v></c>"
      "<c r=\"G1\"><v>1E+5</v></c>"
      "<c r=\"H1\"><v>0.1</v></c>"
      "<c r=\"I1\"><v>4.9406564584124654e-324</v></c>"
      "<c r=\"J1\"><v>18446744073709551616</v></c>"
      "</row></sheetData>";
  auto res_rbook{
      cppxls::xlsx::readonly_open_owned(make_xlsx(spec_out), {})};
  if (!res_rbook) {
    std::println("readonly open failed: {}", res_rbook.error().str_message);
    return 1;
  }
  std::vector<double> vec_got{};
  const auto res_consume{cppxls::xlsx::readonly_consume(
      *res_rbook,
      [&](std::size_t, std::string_view,
          const cppxls::xlsx::SeqCell& scell_cur) {
        vec_got.push_back(scell_cur.fp8_value);
        return true;
      })};
  const double fp8_max{std::numeric_limits<double>::max()};
  const double fp8_min{std::numeric_limits<double>::min()};
  const double fp8_denorm{std::numeric_limits<double>::denorm_min()};
  const std::vector<double> vec_want{
      fp8_max,      -fp8_max,      fp8_min, fp8_denorm, -0.0,
      9007199254740992.0, 1.0e5,  0.1,     fp8_denorm, 18446744073709551616.0};
  if (!res_consume || *res_consume != 10 || vec_got != vec_want) {
    std::println("readonly numbers: {} cells{}", vec_got.size(),
                 res_consume ? "" : " (consume failed)");
    for (const double fp8_cur : vec_got) {
      std::println("  {:g}", fp8_cur);
    }
    return 1;
  }
  return 0;
}

}
