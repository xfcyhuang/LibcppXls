import std;
import cppxls.core;
import cppxls.xls;
import cppxls.xlsx;

#include "unit_cases.hpp"
#include "unit_common.hpp"

namespace cppxls::test::unit {

namespace {

auto write_rejects(const cppxls::xlsx::WriteWorkbook& wwb_source) -> bool {
  const auto res_write{cppxls::xlsx::write_workbook_bytes(wwb_source)};
  return !res_write &&
         res_write.error().e_code == cppxls::core::ErrorCode::kInvalid;
}

}

auto case_xlsx_write_roundtrip() -> int {
  cppxls::xlsx::WriteWorkbook wwb_out{};
  cppxls::xlsx::WriteSheet sheet_out{};
  sheet_out.str_name = "Data";
  sheet_out.vec_cells = {cppxls::xlsx::WriteCell{.u4_row = 0, .u4_col = 0,
                                             .fp8_value = 1.5},
                     cppxls::xlsx::WriteCell{.u4_row = 0, .u4_col = 1,
                                             .fp8_value = -3.0}};
  wwb_out.vec_sheets = {sheet_out};
  const auto res_write{cppxls::xlsx::write_workbook_bytes(wwb_out)};
  if (!res_write) {
    std::println("write failed: {}", res_write.error().str_message);
    return 1;
  }
  auto res_wb2{open_xlsx_wb(*res_write)};
  if (!res_wb2) {
    return 1;
  }
  const cppxls::core::Workbook wb_2{std::move(*res_wb2)};
  if (!wb_2.b_xlsx || wb_2.vec_sheets.size() != 1 ||
      wb_2.vec_sheets[0].str_name != "Data") {
    std::println("globals wrong");
    return 1;
  }
  const auto res_parse{cppxls::xlsx::parse_xlsx_worksheet(wb_2, 0)};
  if (!res_parse) {
    std::println("parse failed: {}", res_parse.error().str_message);
    return 1;
  }
  if (cppxls::core::worksheet_row_count(*res_parse) != 1 ||
      cppxls::core::worksheet_col_count(*res_parse) != 2) {
    std::println("dims wrong");
    return 1;
  }
  const cppxls::core::Cell* p_a1{sheet_cell(*res_parse, 0, 0)};
  const cppxls::core::Cell* p_b1{sheet_cell(*res_parse, 0, 1)};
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
  cppxls::xlsx::WriteWorkbook wwb_out{};
  cppxls::xlsx::WriteSheet sheet_out{};
  sheet_out.str_name = "T";
  sheet_out.vec_cells = {
      cppxls::xlsx::WriteCell{.u4_row = 0, .u4_col = 0, .fp8_value = 1e30},
      cppxls::xlsx::WriteCell{.u4_row = 0,
                              .u4_col = 1,
                              .e_kind = cppxls::xlsx::WriteKind::kText,
                              .str_text = "a<b>&\"'c"},
      cppxls::xlsx::WriteCell{.u4_row = 0,
                              .u4_col = 2,
                              .e_kind = cppxls::xlsx::WriteKind::kText,
                              .str_text = "中文🚀"},
      cppxls::xlsx::WriteCell{.u4_row = 1,
                              .u4_col = 0,
                              .e_kind = cppxls::xlsx::WriteKind::kBool,
                              .fp8_value = 1.0},
      cppxls::xlsx::WriteCell{.u4_row = 1,
                              .u4_col = 1,
                              .e_kind = cppxls::xlsx::WriteKind::kBool},
      cppxls::xlsx::WriteCell{.u4_row = 1,
                              .u4_col = 2,
                              .e_kind = cppxls::xlsx::WriteKind::kError,
                              .e_errcode = cppxls::core::CellErr::kDiv0},
      cppxls::xlsx::WriteCell{.u4_row = 1,
                              .u4_col = 3,
                              .e_kind = cppxls::xlsx::WriteKind::kError,
                              .e_errcode = cppxls::core::CellErr::kGettingData},
      cppxls::xlsx::WriteCell{.u4_row = 2,
                              .u4_col = 0,
                              .e_kind = cppxls::xlsx::WriteKind::kText,
                              .str_text = " pad "}};
  wwb_out.vec_sheets = {sheet_out};
  const auto res_write{cppxls::xlsx::write_workbook_bytes(wwb_out)};
  if (!res_write) {
    std::println("write failed: {}", res_write.error().str_message);
    return 1;
  }
  auto res_wb2{open_xlsx_wb(*res_write)};
  if (!res_wb2) {
    return 1;
  }
  const cppxls::core::Workbook wb_2{std::move(*res_wb2)};
  const auto res_parse{cppxls::xlsx::parse_xlsx_worksheet(wb_2, 0)};
  if (!res_parse) {
    std::println("parse failed: {}", res_parse.error().str_message);
    return 1;
  }
  const cppxls::core::Cell* p_num{sheet_cell(*res_parse, 0, 0)};
  const cppxls::core::Cell* p_esc{sheet_cell(*res_parse, 0, 1)};
  const cppxls::core::Cell* p_uni{sheet_cell(*res_parse, 0, 2)};
  const cppxls::core::Cell* p_true{sheet_cell(*res_parse, 1, 0)};
  const cppxls::core::Cell* p_false{sheet_cell(*res_parse, 1, 1)};
  const cppxls::core::Cell* p_div{sheet_cell(*res_parse, 1, 2)};
  const cppxls::core::Cell* p_get{sheet_cell(*res_parse, 1, 3)};
  const cppxls::core::Cell* p_pad{sheet_cell(*res_parse, 2, 0)};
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
  cppxls::xlsx::WriteWorkbook wwb_out{};
  wwb_out.b_1904 = true;
  cppxls::xlsx::WriteSheet sheet_a{};
  sheet_a.str_name = "总表";
  sheet_a.vec_cells = {cppxls::xlsx::WriteCell{.u4_row = 0,
                                               .u4_col = 0,
                                               .fp8_value = 45000.0},
                       cppxls::xlsx::WriteCell{.u4_row = 5,
                                               .u4_col = 16383,
                                               .fp8_value = 2.5}};
  cppxls::xlsx::WriteSheet sheet_b{};
  sheet_b.str_name = "隐藏表";
  sheet_b.e_visibility = cppxls::core::SheetVisibility::kHidden;
  sheet_b.vec_cells = {cppxls::xlsx::WriteCell{.u4_row = 1, .u4_col = 1,
                                               .fp8_value = 7.0}};
  cppxls::xlsx::WriteSheet sheet_c{};
  sheet_c.str_name = "深度隐藏";
  sheet_c.e_visibility = cppxls::core::SheetVisibility::kVeryHidden;
  wwb_out.vec_sheets = {sheet_a, sheet_b, sheet_c};
  const auto res_write{cppxls::xlsx::write_workbook_bytes(wwb_out)};
  if (!res_write) {
    std::println("write failed: {}", res_write.error().str_message);
    return 1;
  }
  auto res_wb2{open_xlsx_wb(*res_write)};
  if (!res_wb2) {
    return 1;
  }
  const cppxls::core::Workbook wb_2{std::move(*res_wb2)};
  if (!wb_2.b_1904 || wb_2.vec_sheets.size() != 3 ||
      wb_2.vec_sheets[0].str_name != "总表" ||
      wb_2.vec_sheets[0].e_visibility !=
          cppxls::core::SheetVisibility::kVisible ||
      wb_2.vec_sheets[1].str_name != "隐藏表" ||
      wb_2.vec_sheets[1].e_visibility !=
          cppxls::core::SheetVisibility::kHidden ||
      wb_2.vec_sheets[2].str_name != "深度隐藏" ||
      wb_2.vec_sheets[2].e_visibility !=
          cppxls::core::SheetVisibility::kVeryHidden) {
    std::println("globals wrong");
    return 1;
  }
  const auto res_parse{cppxls::xlsx::parse_xlsx_worksheet(wb_2, 0)};
  if (!res_parse) {
    std::println("parse failed: {}", res_parse.error().str_message);
    return 1;
  }
  if (cppxls::core::worksheet_row_count(*res_parse) != 6 ||
      cppxls::core::worksheet_col_count(*res_parse) != 16384) {
    std::println("dims wrong: {}x{}",
                 cppxls::core::worksheet_row_count(*res_parse),
                 cppxls::core::worksheet_col_count(*res_parse));
    return 1;
  }
  const cppxls::core::Cell* p_a1{sheet_cell(*res_parse, 0, 0)};
  const cppxls::core::Cell* p_xfd6{sheet_cell(*res_parse, 5, 16383)};
  if (p_a1 == nullptr || p_a1->fp8_value != 45000.0 ||
      p_xfd6 == nullptr || p_xfd6->fp8_value != 2.5) {
    std::println("cells wrong");
    return 1;
  }
  return 0;
}

auto case_xlsx_write_invalid() -> int {
  cppxls::xlsx::WriteWorkbook wwb_empty{};
  if (!write_rejects(wwb_empty)) {
    std::println("empty workbook accepted");
    return 1;
  }
  cppxls::xlsx::WriteSheet sheet_out{};
  sheet_out.str_name = "S";
  sheet_out.vec_cells = {cppxls::xlsx::WriteCell{}};
  cppxls::xlsx::WriteWorkbook wwb_ok{};
  wwb_ok.vec_sheets = {sheet_out};
  const auto res_ok{cppxls::xlsx::write_workbook_bytes(wwb_ok)};
  if (!res_ok || res_ok->empty()) {
    std::println("baseline write broken");
    return 1;
  }
  cppxls::xlsx::WriteWorkbook wwb_bad{wwb_ok};
  wwb_bad.vec_sheets[0].str_name.clear();
  if (!write_rejects(wwb_bad)) {
    std::println("empty name accepted");
    return 1;
  }
  wwb_bad = wwb_ok;
  wwb_bad.vec_sheets[0].str_name = std::string(32, 'x');
  if (!write_rejects(wwb_bad)) {
    std::println("long name accepted");
    return 1;
  }
  wwb_bad = wwb_ok;
  wwb_bad.vec_sheets[0].str_name = "a:b";
  if (!write_rejects(wwb_bad)) {
    std::println("bad char name accepted");
    return 1;
  }
  wwb_bad = wwb_ok;
  wwb_bad.vec_sheets[0].str_name = "'S'";
  if (!write_rejects(wwb_bad)) {
    std::println("quoted name accepted");
    return 1;
  }
  wwb_bad = wwb_ok;
  wwb_bad.vec_sheets.push_back(sheet_out);
  wwb_bad.vec_sheets[1].str_name = "s";
  if (!write_rejects(wwb_bad)) {
    std::println("dup name accepted");
    return 1;
  }
  wwb_bad = wwb_ok;
  wwb_bad.vec_sheets[0].e_visibility =
      static_cast<cppxls::core::SheetVisibility>(3);
  if (!write_rejects(wwb_bad)) {
    std::println("bad visibility accepted");
    return 1;
  }
  wwb_bad = wwb_ok;
  wwb_bad.vec_sheets[0].vec_cells[0].u4_row = 1048576;
  if (!write_rejects(wwb_bad)) {
    std::println("row overflow accepted");
    return 1;
  }
  wwb_bad = wwb_ok;
  wwb_bad.vec_sheets[0].vec_cells[0].u4_col = 16384;
  if (!write_rejects(wwb_bad)) {
    std::println("col overflow accepted");
    return 1;
  }
  wwb_bad = wwb_ok;
  wwb_bad.vec_sheets[0].vec_cells[0].fp8_value =
      std::numeric_limits<double>::quiet_NaN();
  if (!write_rejects(wwb_bad)) {
    std::println("nan accepted");
    return 1;
  }
  wwb_bad = wwb_ok;
  wwb_bad.vec_sheets[0].vec_cells[0].e_kind = cppxls::xlsx::WriteKind::kError;
  wwb_bad.vec_sheets[0].vec_cells[0].e_errcode =
      static_cast<cppxls::core::CellErr>(0x99);
  if (!write_rejects(wwb_bad)) {
    std::println("bad error code accepted");
    return 1;
  }
  wwb_bad = wwb_ok;
  wwb_bad.vec_sheets[0].vec_cells[0].e_kind = cppxls::xlsx::WriteKind::kText;
  wwb_bad.vec_sheets[0].vec_cells[0].str_text = std::string(32768, 'x');
  if (!write_rejects(wwb_bad)) {
    std::println("long text accepted");
    return 1;
  }
  wwb_bad = wwb_ok;
  wwb_bad.vec_sheets[0].vec_cells[0].e_kind = cppxls::xlsx::WriteKind::kText;
  wwb_bad.vec_sheets[0].vec_cells[0].str_text = std::string(32767, 'x');
  if (write_rejects(wwb_bad)) {
    std::println("32767 text rejected");
    return 1;
  }
  wwb_bad = wwb_ok;
  wwb_bad.vec_sheets[0].vec_cells[0].e_kind = cppxls::xlsx::WriteKind::kText;
  std::string str_cjk{};
  str_cjk.reserve(60000);
  for (int i4_i{0}; i4_i < 20000; ++i4_i) {
    str_cjk += "中";
  }
  wwb_bad.vec_sheets[0].vec_cells[0].str_text = std::move(str_cjk);
  if (write_rejects(wwb_bad)) {
    std::println("cjk under char limit rejected");
    return 1;
  }
  wwb_bad = wwb_ok;
  wwb_bad.vec_sheets[0].vec_cells.push_back(
      cppxls::xlsx::WriteCell{.u4_row = 0, .u4_col = 0, .fp8_value = 9.0});
  if (!write_rejects(wwb_bad)) {
    std::println("dup coords accepted");
    return 1;
  }
  wwb_bad = wwb_ok;
  wwb_bad.vec_sheets[0].vec_cells[0].e_kind = cppxls::xlsx::WriteKind::kText;
  wwb_bad.vec_sheets[0].vec_cells[0].str_text = "a\x01"
                                                "b";
  if (!write_rejects(wwb_bad)) {
    std::println("control char accepted");
    return 1;
  }
  wwb_bad = wwb_ok;
  wwb_bad.vec_sheets[0].vec_cells[0].e_kind = cppxls::xlsx::WriteKind::kText;
  wwb_bad.vec_sheets[0].vec_cells[0].str_text = "a\tb\nc\rd";
  if (write_rejects(wwb_bad)) {
    std::println("tab newline rejected");
    return 1;
  }
  wwb_bad = wwb_ok;
  wwb_bad.vec_sheets[0].vec_cells[0].e_kind = cppxls::xlsx::WriteKind::kText;
  wwb_bad.vec_sheets[0].vec_cells[0].str_text = "a\xF5\x80\x80\x80";
  if (!write_rejects(wwb_bad)) {
    std::println("utf8 f5 lead accepted");
    return 1;
  }
  wwb_bad = wwb_ok;
  wwb_bad.vec_sheets[0].vec_cells[0].e_kind = cppxls::xlsx::WriteKind::kText;
  wwb_bad.vec_sheets[0].vec_cells[0].str_text = "a\x80"
                                                "b";
  if (!write_rejects(wwb_bad)) {
    std::println("utf8 lone continuation accepted");
    return 1;
  }
  wwb_bad = wwb_ok;
  wwb_bad.vec_sheets[0].vec_cells[0].e_kind = cppxls::xlsx::WriteKind::kText;
  wwb_bad.vec_sheets[0].vec_cells[0].str_text = "a\xED\xA0\x80"
                                                "b";
  if (!write_rejects(wwb_bad)) {
    std::println("utf8 surrogate accepted");
    return 1;
  }
  wwb_bad = wwb_ok;
  wwb_bad.vec_sheets[0].vec_cells[0].e_kind = cppxls::xlsx::WriteKind::kBool;
  wwb_bad.vec_sheets[0].vec_cells[0].fp8_value =
      std::numeric_limits<double>::quiet_NaN();
  if (!write_rejects(wwb_bad)) {
    std::println("bool nan accepted");
    return 1;
  }
  wwb_bad = wwb_ok;
  wwb_bad.vec_sheets[0].str_name = "a\x80"
                                   "b";
  if (!write_rejects(wwb_bad)) {
    std::println("bad utf8 name accepted");
    return 1;
  }
  constexpr std::array<std::string_view, 7> arr_after_eol{
      "\t\x80",         "a\n\xC0\xAF", "\r\xED\xA0\x80", "\t\xF5",
      "x\t\ry\xE4\xB8", "\n\x80",      "a\tb\xFF"};
  for (const std::string_view str_bad : arr_after_eol) {
    wwb_bad = wwb_ok;
    wwb_bad.vec_sheets[0].vec_cells[0].e_kind = cppxls::xlsx::WriteKind::kText;
    wwb_bad.vec_sheets[0].vec_cells[0].str_text = std::string{str_bad};
    if (!write_rejects(wwb_bad)) {
      std::print("invalid utf-8 after tab/newline/cr accepted:");
      for (const char ch_in : str_bad) {
        std::print(" {:02X}", static_cast<unsigned char>(ch_in));
      }
      std::println("");
      return 1;
    }
  }
  wwb_bad = wwb_ok;
  wwb_bad.vec_sheets[0].vec_cells[0].e_kind = cppxls::xlsx::WriteKind::kText;
  wwb_bad.vec_sheets[0].vec_cells[0].str_text =
      "a\t\xE4\xB8\xAD\nb\r\xF0\x9F\x98\x80";
  if (write_rejects(wwb_bad)) {
    std::println("valid utf-8 after tab/newline/cr rejected");
    return 1;
  }
  cppxls::xlsx::WriteWorkbook wwb_many{};
  wwb_many.vec_sheets.resize(65001);
  for (std::size_t st_i{0}; st_i < wwb_many.vec_sheets.size(); ++st_i) {
    wwb_many.vec_sheets[st_i].str_name = std::format("S{}", st_i);
  }
  if (!write_rejects(wwb_many)) {
    std::println("too many sheets accepted");
    return 1;
  }
  return 0;
}

auto case_xlsx_write_crossfmt() -> int {
  cppxls::xls::WriteWorkbook wwb_src{};
  cppxls::xls::WriteSheet sheet_src{};
  sheet_src.str_name = "X";
  sheet_src.vec_cells = {
      cppxls::xls::WriteCell{.u4_row = 0, .u4_col = 0, .fp8_value = 3.25},
      cppxls::xls::WriteCell{.u4_row = 0, .u4_col = 1,
                             .opt_str = std::string("跨格式")},
      cppxls::xls::WriteCell{.u4_row = 1, .u4_col = 0, .fp8_value = -0.5}};
  wwb_src.vec_sheets = {sheet_src};
  const auto res_xls{cppxls::xls::write_workbook_bytes(wwb_src)};
  if (!res_xls) {
    std::println("xls write failed: {}", res_xls.error().str_message);
    return 1;
  }
  const auto res_open{cppxls::xls::open_workbook_buffer(*res_xls)};
  if (!res_open) {
    std::println("xls open failed: {}", res_open.error().str_message);
    return 1;
  }
  const auto res_src{cppxls::xls::parse_worksheet(*res_open, 0)};
  if (!res_src) {
    std::println("xls parse failed");
    return 1;
  }
  cppxls::xlsx::WriteWorkbook wwb_dst{};
  cppxls::xlsx::WriteSheet sheet_dst{};
  sheet_dst.str_name = (*res_open).vec_sheets[0].str_name;
  for (const cppxls::core::RowData& row_cur : res_src->vec_rows) {
    for (const cppxls::core::Cell& cell_cur : row_cur.vec_cells) {
      if (cell_cur.opt_str.has_value()) {
        sheet_dst.vec_cells.push_back(
            cppxls::xlsx::WriteCell{.u4_row = cell_cur.u4_row,
                                    .u4_col = cell_cur.u4_col,
                                    .e_kind = cppxls::xlsx::WriteKind::kText,
                                    .str_text = *cell_cur.opt_str});
      } else {
        sheet_dst.vec_cells.push_back(
            cppxls::xlsx::WriteCell{.u4_row = cell_cur.u4_row,
                                    .u4_col = cell_cur.u4_col,
                                    .fp8_value = cell_cur.fp8_value});
      }
    }
  }
  wwb_dst.vec_sheets = {sheet_dst};
  const auto res_xlsx{cppxls::xlsx::write_workbook_bytes(wwb_dst)};
  if (!res_xlsx) {
    std::println("xlsx write failed: {}", res_xlsx.error().str_message);
    return 1;
  }
  auto res_wb2{open_xlsx_wb(*res_xlsx)};
  if (!res_wb2) {
    return 1;
  }
  const cppxls::core::Workbook wb_2{std::move(*res_wb2)};
  const auto res_parse{cppxls::xlsx::parse_xlsx_worksheet(wb_2, 0)};
  if (!res_parse) {
    std::println("xlsx parse failed: {}", res_parse.error().str_message);
    return 1;
  }
  if (wb_2.vec_sheets[0].str_name != "X" ||
      cppxls::core::worksheet_row_count(*res_parse) != 2 ||
      cppxls::core::worksheet_col_count(*res_parse) != 2) {
    std::println("crossfmt dims wrong");
    return 1;
  }
  const cppxls::core::Cell* p_a1{sheet_cell(*res_parse, 0, 0)};
  const cppxls::core::Cell* p_b1{sheet_cell(*res_parse, 0, 1)};
  const cppxls::core::Cell* p_a2{sheet_cell(*res_parse, 1, 0)};
  if (p_a1 == nullptr || p_a1->fp8_value != 3.25 ||
      p_b1 == nullptr || p_b1->opt_str != "跨格式" ||
      p_a2 == nullptr || p_a2->fp8_value != -0.5) {
    std::println("crossfmt cells wrong");
    return 1;
  }
  return 0;
}

auto case_xlsx_write_file() -> int {
  const std::filesystem::path pth_tmp{"xlsx_write_case.tmp"};
  std::error_code ec_remove{};
  std::filesystem::remove(pth_tmp, ec_remove);
  cppxls::xlsx::WriteWorkbook wwb_out{};
  cppxls::xlsx::WriteSheet sheet_out{};
  sheet_out.str_name = "F";
  sheet_out.vec_cells = {
      cppxls::xlsx::WriteCell{.u4_row = 0, .u4_col = 0, .fp8_value = 11.0}};
  wwb_out.vec_sheets = {sheet_out};
  const auto res_write{cppxls::xlsx::write_workbook_file(pth_tmp, wwb_out)};
  if (!res_write) {
    std::println("file write failed: {}", res_write.error().str_message);
    return 1;
  }
  const auto res_open{
      cppxls::xlsx::open_xlsx_file(pth_tmp, cppxls::core::OpenMode::kFull, "")};
  bool b_ok{false};
  if (res_open) {
    const auto res_parse{cppxls::xlsx::parse_xlsx_worksheet(*res_open, 0)};
    const cppxls::core::Cell* p_a1{res_parse ? sheet_cell(*res_parse, 0, 0)
                                             : nullptr};
    b_ok = res_parse && p_a1 != nullptr && p_a1->fp8_value == 11.0;
  }
  std::filesystem::remove(pth_tmp, ec_remove);
  if (!b_ok) {
    std::println("file roundtrip wrong");
    return 1;
  }
  return 0;
}

auto case_xlsx_write_zip_overflow() -> int {
  constexpr std::uint32_t u4_seed{0x9E3779B9};
  const auto fn_items{[](std::size_t st_count, std::size_t st_size) {
    std::vector<cppxls::xlsx::detail::ZipItem> vec_items{};
    std::uint32_t u4_state{u4_seed};
    for (std::size_t st_i{0}; st_i < st_count; ++st_i) {
      std::string str_data{};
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
        const auto res_zip_pack{cppxls::xlsx::detail::zip_pack(
            fn_items(st_count, st_size), u8_max)};
        if (res_zip_pack ||
            res_zip_pack.error().e_code != cppxls::core::ErrorCode::kInvalid ||
            res_zip_pack.error().str_message != str_msg) {
          std::println("max {}: {} (want {})", u8_max,
                       res_zip_pack ? std::string{"accepted"}
                           : res_zip_pack.error().str_message,
                       str_msg);
          return false;
        }
        return true;
      }};
  const auto fn_accept{
      [&](std::size_t st_count, std::size_t st_size, std::uint64_t u8_max)
          -> bool {
        const auto res_zip_pack{cppxls::xlsx::detail::zip_pack(
            fn_items(st_count, st_size), u8_max)};
        if (!res_zip_pack) {
          std::println("max {}: rejected: {}", u8_max,
                       res_zip_pack.error().str_message);
          return false;
        }
        auto res_zip{cppxls::xlsx::zip_open_owned(
            std::vector<std::byte>{*res_zip_pack})};
        if (!res_zip || res_zip->vec_entries.size() != st_count) {
          std::println("max {}: package not readable", u8_max);
          return false;
        }
        for (const cppxls::xlsx::detail::ZipItem& item_cur :
             fn_items(st_count, st_size)) {
          const auto res_read{
              cppxls::xlsx::zip_read_named(*res_zip, item_cur.str_name)};
          if (!res_read) {
            std::println("max {}: entry {} missing", u8_max, item_cur.str_name);
            return false;
          }
          const std::string str_got{
              reinterpret_cast<const char*>(res_read->data()),
              res_read->size()};
          if (str_got != item_cur.str_data) {
            std::println("max {}: entry {} reads back wrong", u8_max,
                         item_cur.str_name);
            return false;
          }
        }
        return true;
      }};
  constexpr std::uint64_t u8_real{0xFFFFFFFF};
  bool b_ok{true};
  b_ok = fn_accept(2, 200, u8_real) && b_ok;
  b_ok = fn_accept(1, 100, 200) && b_ok;
  b_ok = fn_reject(1, 101, 100, "zip entry too large") && b_ok;
  const auto res_pack{cppxls::xlsx::detail::zip_pack(fn_items(2, 20), u8_real)};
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
  const std::uint64_t u8_second{entry_second.u4_local_off};
  const std::uint64_t u8_central_off{entry_second.u4_local_off + 30 +
                                     entry_second.str_name.size() +
                                     entry_second.u4_size_comp};
  b_ok = fn_reject(2, 20, u8_second - 1, "zip entry offset too large") && b_ok;
  b_ok = fn_reject(2, 20, u8_second, "zip directory too large") && b_ok;
  b_ok =
      fn_reject(2, 20, u8_central_off - 1, "zip directory too large") && b_ok;
  b_ok = fn_accept(2, 20, u8_central_off) && b_ok;
  const auto res_pack_empty{
      cppxls::xlsx::detail::zip_pack(fn_items(3, 0), u8_real)};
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
  const std::uint64_t u8_empty_central_off{entry_last.u4_local_off + 30 +
                                           entry_last.str_name.size()};
  const std::uint64_t u8_empty_central_size{3 *
                                            (46 + entry_last.str_name.size())};
  b_ok =
      fn_reject(3, 0, u8_empty_central_off, "zip directory too large") && b_ok;
  b_ok = fn_accept(3, 0, u8_empty_central_size) && b_ok;
  return b_ok ? 0 : 1;
}

auto case_xlsx_write_eol_roundtrip() -> int {
  constexpr std::array<std::string_view, 9> arr_text{
      "a\rb", "a\r\nb",           "a\nb",         "a\tb",   "\r",
      " \r ", "l1\r\nl2\nl3\rl4", "<&\">\r'\t\n", "  x\r\n"};
  cppxls::xlsx::WriteWorkbook wwb_eol{};
  cppxls::xlsx::WriteSheet sheet_eol{};
  sheet_eol.str_name = "E";
  for (std::size_t st_i{0}; st_i < arr_text.size(); ++st_i) {
    sheet_eol.vec_cells.push_back(cppxls::xlsx::WriteCell{
        .u4_row = 0,
        .u4_col = static_cast<std::uint32_t>(st_i),
        .e_kind = cppxls::xlsx::WriteKind::kText,
        .str_text = std::string{arr_text[st_i]}});
  }
  wwb_eol.vec_sheets = {std::move(sheet_eol)};
  const auto res_write{cppxls::xlsx::write_workbook_bytes(wwb_eol)};
  if (!res_write) {
    std::println("write failed: {}", res_write.error().str_message);
    return 1;
  }
  auto res_zip{
      cppxls::xlsx::zip_open_owned(std::vector<std::byte>{*res_write})};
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
  for (const std::string_view str_text : arr_text) {
    st_cr += static_cast<std::size_t>(std::ranges::count(str_text, '\r'));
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
  auto res_wb_back{open_xlsx_wb(*res_write)};
  if (!res_wb_back) {
    return 1;
  }
  const cppxls::core::Workbook wb_back{std::move(*res_wb_back)};
  auto res_ws{cppxls::xlsx::parse_xlsx_worksheet(wb_back, 0)};
  if (!res_ws) {
    std::println("parse failed: {}", res_ws.error().str_message);
    return 1;
  }
  for (std::size_t st_i{0}; st_i < arr_text.size(); ++st_i) {
    const cppxls::core::Cell* p_cell{sheet_cell(*res_ws, 0, st_i)};
    if (p_cell == nullptr || p_cell->opt_str != arr_text[st_i]) {
      std::println("full pipeline cell {} wrong: [{}]", st_i,
                   p_cell && p_cell->opt_str ? *p_cell->opt_str
                                             : std::string{"<none>"});
      b_ok = false;
    }
  }
  auto res_seq{
      cppxls::xlsx::seq_open_owned(std::vector<std::byte>{*res_write}, {})};
  if (!res_seq) {
    std::println("seq open failed: {}", res_seq.error().str_message);
    return 1;
  }
  const auto res_sheet{cppxls::xlsx::seq_sheet_next(*res_seq)};
  if (!res_sheet || !*res_sheet) {
    std::println("seq sheet missing");
    return 1;
  }
  for (std::size_t st_i{0}; st_i < arr_text.size(); ++st_i) {
    const auto res_cell{cppxls::xlsx::seq_cell_next(*res_seq)};
    if (!res_cell || !*res_cell ||
        (*res_cell)->e_id != cppxls::core::Record::kLabel ||
        (*res_cell)->u4_row != 0 ||
        (*res_cell)->u4_col != static_cast<std::uint32_t>(st_i) ||
        (*res_cell)->str_text != arr_text[st_i]) {
      std::println("seq cell {} wrong: [{}]", st_i,
                   res_cell && *res_cell ? std::string{(*res_cell)->str_text}
                                         : std::string{"<none>"});
      b_ok = false;
    }
  }
  return b_ok ? 0 : 1;
}

auto case_xlsx_write_xml_char() -> int {
  constexpr std::array<std::string_view, 8> arr_reject{
      "\xEF\xBF\xBE", "\xEF\xBF\xBF", "a\xEF\xBF\xBE" "b", "a\xEF\xBF\xBF",
      "\xEF\xBF\xBE" "\xEF\xBF\xBF" "c", "\x01", "\x1F", "a\xC2\x80" "b\x01"};
  constexpr std::array<std::string_view, 14> arr_accept{
      " ", "~", "\x7F", "\xC2\x80", "\xC2\x9F", "\xC3\xBF",
      "\xED\x9F\xBF", "\xEE\x80\x80", "\xEF\xB7\x90", "\xEF\xB7\xAF",
      "\xEF\xBF\xBD", "\xF0\x90\x80\x80", "\xF4\x8F\xBF\xBF",
      "\xE4\xB8\xAD" "\xEF\xBF\xBD" "z"};
  const auto fn_wb{[](std::string str_name, std::string str_text) {
    cppxls::xlsx::WriteWorkbook wwb_bad{};
    cppxls::xlsx::WriteSheet sheet_bad{};
    sheet_bad.str_name = std::move(str_name);
    sheet_bad.vec_cells = {cppxls::xlsx::WriteCell{
        .u4_row = 0, .u4_col = 0, .e_kind = cppxls::xlsx::WriteKind::kText,
        .str_text = std::move(str_text)}};
    wwb_bad.vec_sheets = {std::move(sheet_bad)};
    return wwb_bad;
  }};
  bool b_ok{true};
  for (const std::string_view str_bad : arr_reject) {
    if (!write_rejects(fn_wb("S", std::string{str_bad}))) {
      std::print("text accepted by xml char gate:");
      for (const char ch_in : str_bad) {
        std::print(" {:02X}", static_cast<unsigned char>(ch_in));
      }
      std::println("");
      b_ok = false;
    }
  }
  for (const std::string_view str_bad :
       std::array<std::string_view, 2>{"\xEF\xBF\xBE", "s\xEF\xBF\xBF"}) {
    if (!write_rejects(fn_wb(std::string{str_bad}, "x"))) {
      std::println("sheet name accepted by xml char gate");
      b_ok = false;
    }
  }
  cppxls::xlsx::WriteWorkbook wwb_ok{};
  cppxls::xlsx::WriteSheet sheet_ok{};
  sheet_ok.str_name = "C\xEF\xBF\xBD";
  for (std::size_t st_i{0}; st_i < arr_accept.size(); ++st_i) {
    sheet_ok.vec_cells.push_back(cppxls::xlsx::WriteCell{
        .u4_row = 0,
        .u4_col = static_cast<std::uint32_t>(st_i),
        .e_kind = cppxls::xlsx::WriteKind::kText,
        .str_text = std::string{arr_accept[st_i]}});
  }
  wwb_ok.vec_sheets = {std::move(sheet_ok)};
  const auto res_write{cppxls::xlsx::write_workbook_bytes(wwb_ok)};
  if (!res_write) {
    std::println("valid char samples rejected: {}",
                 res_write.error().str_message);
    return 1;
  }
  auto res_wb_back{open_xlsx_wb(*res_write)};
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
  auto res_seq{
      cppxls::xlsx::seq_open_owned(std::vector<std::byte>{*res_write}, {})};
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
  for (std::size_t st_i{0}; st_i < arr_accept.size(); ++st_i) {
    const cppxls::core::Cell* p_cell{
        res_ws ? sheet_cell(*res_ws, 0, st_i) : nullptr};
    const auto res_cell{cppxls::xlsx::seq_cell_next(*res_seq)};
    if (p_cell == nullptr || p_cell->opt_str != arr_accept[st_i] || !res_cell ||
        !*res_cell || (*res_cell)->e_id != cppxls::core::Record::kLabel ||
        (*res_cell)->str_text != arr_accept[st_i]) {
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

}
