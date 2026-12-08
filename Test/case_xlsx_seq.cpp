import std;
import cppxls.core;
import cppxls.xlsx;
import cppxls.test.fixture;

#include "unit_cases.hpp"
#include "unit_common.hpp"

namespace cppxls::test::unit {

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

}
