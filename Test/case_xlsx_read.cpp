import std;
import cppxls.core;
import cppxls.xlsx;
import cppxls.test.fixture;

#include "unit_cases.hpp"
#include "unit_common.hpp"

namespace cppxls::test::unit {

namespace {

[[nodiscard]] auto fn_dump_workbook(const cppxls::core::Workbook& wb_source)
    -> cppxls::core::Result<std::string> {
  std::string str_out{};
  for (std::size_t st_s{0}; st_s < wb_source.vec_sheets.size(); ++st_s) {
    auto res_ws{cppxls::xlsx::parse_xlsx_worksheet(wb_source, st_s)};
    if (!res_ws) {
      return std::unexpected{res_ws.error()};
    }
    str_out += wb_source.vec_sheets[st_s].str_name + ";";
    str_out += std::format("{}x{};merges{};", res_ws->vec_rows.size(),
                           cppxls::core::worksheet_col_count(*res_ws),
                           res_ws->vec_merges.size());
    for (const cppxls::core::RowData& row_data : res_ws->vec_rows) {
      for (const cppxls::core::Cell& cell_cur : row_data.vec_cells) {
        const cppxls::core::CellText ctext_cur{
            cppxls::core::cell_text(wb_source, cell_cur)};
        str_out += std::format("{}:{},{},", cell_cur.u4_row, cell_cur.u4_col,
                               ctext_cur.str_value);
        if (cell_cur.opt_formula) {
          str_out += *cell_cur.opt_formula + ",";
        }
      }
    }
    str_out += "\n";
  }
  return str_out;
}

struct PctPartRow {
  std::string_view str_target{};
  std::string_view str_part_name{};
  std::string_view str_entry{};
};

constexpr auto kArrPctRows{std::to_array<PctPartRow>({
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

constexpr std::array<std::string_view, 3> kArrXlsxOpenEntries{"file",
                                                                 "buffer",
                                                                 "owned"};

constexpr std::array<std::string_view, 2> kArrXlsxOpenFamilies{"open_xlsx",
                                                               "seq"};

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
  XlsxOpenSamples samples_out{};
  samples_out.arr_samples[0] =
      XlsxOpenSample{.str_name = "plain", .vec_data = vec_zip};
  samples_out.arr_samples[1] = XlsxOpenSample{
      .str_name = "agile",
      .vec_data = t_agile_ole(vec_zip, str_pw_agile, 64),
      .str_pw = std::string{str_pw_agile}};
  auto res_std{t_std_ole(vec_zip, str_pw_std)};
  if (!res_std) {
    return std::unexpected{res_std.error()};
  }
  samples_out.arr_samples[2] = XlsxOpenSample{
      .str_name = "standard",
      .vec_data = std::move(*res_std),
      .str_pw = std::string{str_pw_std}};
  for (XlsxOpenSample& sample_cur : samples_out.arr_samples) {
    sample_cur.pth_file = std::filesystem::path{
        std::format("{}_{}.tmp", str_prefix, sample_cur.str_name)};
  }
  return samples_out;
}

[[nodiscard]] auto fn_xlsx_open_samples_write(
    const XlsxOpenSamples& samples_source) -> bool {
  for (const XlsxOpenSample& sample_cur : samples_source.arr_samples) {
    std::error_code ec_remove{};
    std::filesystem::remove(sample_cur.pth_file, ec_remove);
    const auto res_cur{cppxls::core::write_file_bytes(sample_cur.pth_file,
                                                      sample_cur.vec_data)};
    if (!res_cur) {
      std::println("fixture write failed: {}", res_cur.error().str_message);
      return false;
    }
  }
  return true;
}

auto fn_xlsx_open_samples_remove(
    const XlsxOpenSamples& samples_source) -> void {
  for (const XlsxOpenSample& sample_cur : samples_source.arr_samples) {
    std::error_code ec_remove{};
    std::filesystem::remove(sample_cur.pth_file, ec_remove);
  }
}

[[nodiscard]] auto
fn_xlsx_open_entry(std::size_t st_entry, const XlsxOpenSample& sample_source,
                   cppxls::core::OpenMode e_mode, std::string_view str_pw)
    -> cppxls::core::Result<cppxls::core::Workbook> {
  if (st_entry == 0) {
    return cppxls::xlsx::open_xlsx_file(sample_source.pth_file, e_mode, str_pw);
  }
  if (st_entry == 1) {
    return cppxls::xlsx::open_xlsx_buffer(sample_source.vec_data, e_mode,
                                          str_pw);
  }
  return cppxls::xlsx::open_xlsx_owned(
      std::vector<std::byte>{sample_source.vec_data}, e_mode, str_pw);
}

[[nodiscard]] auto fn_xlsx_open_default(std::size_t st_entry,
                                        const XlsxOpenSample& sample_source,
                                        bool b_with_mode)
    -> cppxls::core::Result<cppxls::core::Workbook> {
  if (st_entry == 0) {
    return b_with_mode
               ? cppxls::xlsx::open_xlsx_file(sample_source.pth_file,
                                              cppxls::core::OpenMode::eFull)
               : cppxls::xlsx::open_xlsx_file(sample_source.pth_file);
  }
  if (st_entry == 1) {
    return b_with_mode
               ? cppxls::xlsx::open_xlsx_buffer(sample_source.vec_data,
                                                cppxls::core::OpenMode::eFull)
               : cppxls::xlsx::open_xlsx_buffer(sample_source.vec_data);
  }
  return b_with_mode
             ? cppxls::xlsx::open_xlsx_owned(
                   std::vector<std::byte>{sample_source.vec_data},
                   cppxls::core::OpenMode::eFull)
             : cppxls::xlsx::open_xlsx_owned(
                   std::vector<std::byte>{sample_source.vec_data});
}

[[nodiscard]] auto fn_xlsx_open_code(const auto& res_source)
    -> cppxls::core::ErrorCode {
  return res_source ? cppxls::core::ErrorCode::kOk : res_source.error().e_code;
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
    cppxls::core::Result<cppxls::core::Workbook> res_source,
    cppxls::core::ErrorCode e_want) -> bool {
  if (!fn_xlsx_open_code_is(str_what, fn_xlsx_open_code(res_source), e_want)) {
    return false;
  }
  if (!res_source) {
    return true;
  }
  if (!res_source->b_xlsx || res_source->vec_sheets.size() != 1) {
    std::println("{}: workbook shape wrong", str_what);
    return false;
  }
  const auto res_ws{cppxls::xlsx::parse_xlsx_worksheet(*res_source, 0)};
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
                                     const XlsxOpenSample& sample_source,
                                     std::string_view str_pw)
    -> cppxls::core::Result<cppxls::xlsx::SeqStream> {
  if (st_entry == 0) {
    return cppxls::xlsx::seq_open_file(sample_source.pth_file, str_pw);
  }
  if (st_entry == 1) {
    return cppxls::xlsx::seq_open_buffer(sample_source.vec_data, str_pw);
  }
  return cppxls::xlsx::seq_open_owned(
      std::vector<std::byte>{sample_source.vec_data}, str_pw);
}

[[nodiscard]] auto fn_seq_open_check(
    std::string_view str_what,
    cppxls::core::Result<cppxls::xlsx::SeqStream> res_source,
    cppxls::core::ErrorCode e_want) -> bool {
  if (!fn_xlsx_open_code_is(str_what, fn_xlsx_open_code(res_source), e_want)) {
    return false;
  }
  if (!res_source) {
    return true;
  }
  const auto res_sheet{cppxls::xlsx::seq_sheet_next(*res_source)};
  if (!res_sheet || !*res_sheet || **res_sheet != "Sheet1") {
    std::println("{}: seq sheet wrong", str_what);
    return false;
  }
  const auto res_a1{cppxls::xlsx::seq_cell_next(*res_source)};
  if (!res_a1 || !*res_a1 || (*res_a1)->u4_row != 0 ||
      (*res_a1)->u4_col != 0 || (*res_a1)->fp8_value != 7.25) {
    std::println("{}: seq cell A1 wrong", str_what);
    return false;
  }
  const auto res_b1{cppxls::xlsx::seq_cell_next(*res_source)};
  if (!res_b1 || !*res_b1 || (*res_b1)->u4_col != 1 ||
      (*res_b1)->str_text != "enc") {
    std::println("{}: seq cell B1 wrong", str_what);
    return false;
  }
  return true;
}

struct ReadSemColRow {
  std::string_view str_label{};
  std::string_view str_col{};
  std::uint16_t u2_want{0};
};

constexpr auto kArrColFlagRows{std::to_array<ReadSemColRow>({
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

constexpr auto kArrPhoneticRows{std::to_array<ReadSemRstRow>({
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

}

auto case_xlsx_minimal() -> int {
  XlsxSpec spec_out{};
  spec_out.str_sheet1 =
      "<sheetData><row r=\"1\"><c r=\"A1\"><v>42.5</v></c>"
      "<c r=\"B1\"><v>-3</v></c></row>"
      "<row r=\"2\"><c r=\"A2\"><v>0</v></c></row></sheetData>";
  auto res_wb{open_xlsx_wb(make_xlsx(spec_out))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb_open{std::move(*res_wb)};
  if (!wb_open.b_xlsx || wb_open.vec_sheets.size() != 1 ||
      wb_open.vec_sheets[0].str_name != "Sheet1") {
    std::println("globals wrong");
    return 1;
  }
  const auto res_parse{cppxls::xlsx::parse_xlsx_worksheet(wb_open, 0)};
  if (!res_parse) {
    std::println("parse failed: {}", res_parse.error().str_message);
    return 1;
  }
  if (cppxls::core::worksheet_row_count(*res_parse) != 2 ||
      cppxls::core::worksheet_col_count(*res_parse) != 2) {
    std::println("dims wrong: {}x{}",
                 cppxls::core::worksheet_row_count(*res_parse),
                 cppxls::core::worksheet_col_count(*res_parse));
    return 1;
  }
  const cppxls::core::Cell* p_a1{sheet_cell(*res_parse, 0, 0)};
  const cppxls::core::Cell* p_b1{sheet_cell(*res_parse, 0, 1)};
  const cppxls::core::Cell* p_a2{sheet_cell(*res_parse, 1, 0)};
  if (p_a1 == nullptr || p_b1 == nullptr || p_a2 == nullptr) {
    return 1;
  }
  if (p_a1->e_id != cppxls::core::Record::kNumber || p_a1->fp8_value != 42.5 ||
      p_b1->fp8_value != -3.0 || p_a2->fp8_value != 0.0 || res_parse->b_empty ||
      res_parse->u4_maxcol != 1) {
    std::println("cell values wrong");
    return 1;
  }
  return 0;
}

auto case_xlsx_sst_shared() -> int {
  XlsxSpec spec_out{};
  spec_out.str_sst = "<si><t>alpha</t></si><si><t>beta</t></si>";
  spec_out.str_sheet1 =
      "<sheetData><row r=\"1\"><c r=\"A1\" t=\"s\"><v>0</v></c>"
      "<c r=\"B1\" t=\"s\"><v>1</v></c></row></sheetData>";
  auto res_wb{open_xlsx_wb(make_xlsx(spec_out))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb_open{std::move(*res_wb)};
  if (wb_open.vec_sst.size() != 2 || wb_open.vec_sst[1] != "beta") {
    std::println("sst wrong");
    return 1;
  }
  const auto res_parse{cppxls::xlsx::parse_xlsx_worksheet(wb_open, 0)};
  if (!res_parse) {
    std::println("parse failed: {}", res_parse.error().str_message);
    return 1;
  }
  const cppxls::core::Cell* p_a1{sheet_cell(*res_parse, 0, 0)};
  const cppxls::core::Cell* p_b1{sheet_cell(*res_parse, 0, 1)};
  if (p_a1 == nullptr || p_b1 == nullptr ||
      p_a1->e_id != cppxls::core::Record::kLabelSst || p_a1->u4_sst != 0 ||
      p_b1->u4_sst != 1) {
    return 1;
  }
  return cppxls::core::cell_text(wb_open, *p_b1).str_value == "beta" ? 0 : 1;
}

auto case_xlsx_sst_rich() -> int {
  XlsxSpec spec_out{};
  spec_out.str_sst =
      "<si><r><rPr b=\"1\"/><t>AB</t></r><r><t>C&amp;D</t></r></si>"
      "<si><t>plain</t></si>";
  spec_out.str_sheet1 =
      "<sheetData><row r=\"1\"><c r=\"A1\" t=\"s\"><v>0</v></c></row>"
      "</sheetData>";
  auto res_wb{open_xlsx_wb(make_xlsx(spec_out))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb_open{std::move(*res_wb)};
  if (wb_open.vec_sst.size() != 2 || wb_open.vec_sst[0] != "ABC&D") {
    std::println("rich sst wrong: [{}]",
                 wb_open.vec_sst.empty() ? "" : wb_open.vec_sst[0]);
    return 1;
  }
  return 0;
}

auto case_xlsx_unsorted_grid() -> int {
  XlsxSpec spec_out{};
  spec_out.str_sheet1 =
      "<sheetData>"
      "<row r=\"2\"><c r=\"C2\" t=\"inlineStr\"><is><t>late</t></is></c>"
      "<c r=\"A2\"><v>2.5</v></c></row>"
      "<row r=\"1\"><c r=\"B1\"><v>1.5</v></c></row>"
      "<row r=\"2\"><c r=\"A2\"><v>9</v></c></row>"
      "<row r=\"1\"><c r=\"A1\"><v>1</v></c>"
      "<c r=\"B1\"><v>7.5</v></c></row>"
      "</sheetData>";
  auto res_wb{open_xlsx_wb(make_xlsx(spec_out))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb_open{std::move(*res_wb)};
  const auto res_parse{cppxls::xlsx::parse_xlsx_worksheet(wb_open, 0)};
  if (!res_parse) {
    std::println("parse failed: {}", res_parse.error().str_message);
    return 1;
  }
  if (res_parse->vec_rows.size() != 2 ||
      res_parse->vec_rows[0].vec_cells.size() != 2 ||
      res_parse->vec_rows[1].vec_cells.size() != 2) {
    std::println("rows {} row0 {} row1 {}", res_parse->vec_rows.size(),
                 res_parse->vec_rows[0].vec_cells.size(),
                 res_parse->vec_rows[1].vec_cells.size());
    return 1;
  }
  const cppxls::core::Cell* p_a1{sheet_cell(*res_parse, 0, 0)};
  const cppxls::core::Cell* p_b1{sheet_cell(*res_parse, 0, 1)};
  const cppxls::core::Cell* p_a2{sheet_cell(*res_parse, 1, 0)};
  const cppxls::core::Cell* p_c2{sheet_cell(*res_parse, 1, 2)};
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

auto case_xlsx_inline() -> int {
  XlsxSpec spec_out{};
  spec_out.str_sheet1 =
      "<sheetData><row r=\"3\"><c r=\"C3\" t=\"inlineStr\">"
      "<is><t>hi &lt;there&gt;</t></is></c></row></sheetData>";
  auto res_wb{open_xlsx_wb(make_xlsx(spec_out))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb_open{std::move(*res_wb)};
  const auto res_parse{cppxls::xlsx::parse_xlsx_worksheet(wb_open, 0)};
  if (!res_parse) {
    std::println("parse failed: {}", res_parse.error().str_message);
    return 1;
  }
  const cppxls::core::Cell* p_c3{sheet_cell(*res_parse, 2, 2)};
  if (p_c3 == nullptr || p_c3->e_id != cppxls::core::Record::kLabel ||
      !p_c3->opt_str || *p_c3->opt_str != "hi <there>") {
    std::println("inline wrong");
    return 1;
  }
  return 0;
}

auto case_xlsx_bool_err() -> int {
  XlsxSpec spec_out{};
  spec_out.str_sheet1 =
      "<sheetData><row r=\"1\">"
      "<c r=\"A1\" t=\"b\"><v>1</v></c>"
      "<c r=\"B1\" t=\"b\"><v>0</v></c>"
      "<c r=\"C1\" t=\"e\"><v>#DIV/0!</v></c>"
      "<c r=\"D1\" t=\"e\"><v>#SPILL!</v></c>"
      "</row></sheetData>";
  auto res_wb{open_xlsx_wb(make_xlsx(spec_out))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb_open{std::move(*res_wb)};
  const auto res_parse{cppxls::xlsx::parse_xlsx_worksheet(wb_open, 0)};
  if (!res_parse) {
    std::println("parse failed: {}", res_parse.error().str_message);
    return 1;
  }
  const cppxls::core::Cell* p_a1{sheet_cell(*res_parse, 0, 0)};
  const cppxls::core::Cell* p_b1{sheet_cell(*res_parse, 0, 1)};
  const cppxls::core::Cell* p_c1{sheet_cell(*res_parse, 0, 2)};
  const cppxls::core::Cell* p_d1{sheet_cell(*res_parse, 0, 3)};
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
  return cppxls::core::cell_text(wb_open, *p_a1).str_value == "true" &&
                 cppxls::core::cell_text(wb_open, *p_c1).str_value == "#ERR"
             ? 0
             : 1;
}

auto case_xlsx_formula_text() -> int {
  XlsxSpec spec_out{};
  spec_out.str_sheet1 = "<sheetData><row r=\"1\"><c r=\"A1\">"
                        "<f>=B1+1</f><v>3</v></c></row></sheetData>";
  auto res_wb{open_xlsx_wb(make_xlsx(spec_out))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb_open{std::move(*res_wb)};
  const auto res_parse{cppxls::xlsx::parse_xlsx_worksheet(wb_open, 0)};
  if (!res_parse) {
    std::println("parse failed: {}", res_parse.error().str_message);
    return 1;
  }
  const cppxls::core::Cell* p_a1{sheet_cell(*res_parse, 0, 0)};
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
  XlsxSpec spec_out{};
  spec_out.str_sheet1 =
      "<sheetData><row r=\"1\"><c r=\"A1\">"
      "<f t=\"shared\" ref=\"A1:A2\" si=\"0\">B1*2</f><v>2</v></c></row>"
      "<row r=\"2\"><c r=\"A2\">"
      "<f t=\"shared\" si=\"0\"/><v>4</v></c></row></sheetData>";
  auto res_wb{open_xlsx_wb(make_xlsx(spec_out))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb_open{std::move(*res_wb)};
  const auto res_parse{cppxls::xlsx::parse_xlsx_worksheet(wb_open, 0)};
  if (!res_parse) {
    std::println("parse failed: {}", res_parse.error().str_message);
    return 1;
  }
  const cppxls::core::Cell* p_a1{sheet_cell(*res_parse, 0, 0)};
  const cppxls::core::Cell* p_a2{sheet_cell(*res_parse, 1, 0)};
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
  XlsxSpec spec_out{};
  spec_out.str_sheet1 =
      "<sheetData><row r=\"1\"><c r=\"A1\"><v>9</v></c></row></sheetData>"
      "<mergeCells count=\"1\"><mergeCell ref=\"A1:C3\"/></mergeCells>";
  auto res_wb{open_xlsx_wb(make_xlsx(spec_out))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb_open{std::move(*res_wb)};
  const auto res_parse{cppxls::xlsx::parse_xlsx_worksheet(wb_open, 0)};
  if (!res_parse) {
    std::println("parse failed: {}", res_parse.error().str_message);
    return 1;
  }
  const cppxls::core::Cell* p_a1{sheet_cell(*res_parse, 0, 0)};
  if (res_parse->vec_merges.size() != 1 ||
      res_parse->vec_merges[0].u4_c2 != 2 ||
      res_parse->vec_merges[0].u4_r2 != 2) {
    std::println("merge range wrong");
    return 1;
  }
  if (p_a1 == nullptr || p_a1->u4_rowspan != 3 || p_a1->u4_colspan != 3) {
    std::println("span wrong");
    return 1;
  }
  return res_parse->b_empty ? 1 : 0;
}

auto case_xlsx_sparse() -> int {
  XlsxSpec spec_out{};
  spec_out.str_sheet1 =
      "<sheetData><row r=\"1\"><c r=\"A1\"><v>1</v></c></row>"
      "<row r=\"5\"><c r=\"B5\"><v>2</v></c></row></sheetData>";
  auto res_wb{open_xlsx_wb(make_xlsx(spec_out))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb_open{std::move(*res_wb)};
  const auto res_parse{cppxls::xlsx::parse_xlsx_worksheet(wb_open, 0)};
  if (!res_parse) {
    std::println("parse failed: {}", res_parse.error().str_message);
    return 1;
  }
  if (res_parse->vec_rows.size() != 5 || res_parse->vec_rows[2].u4_index != 2 ||
      !res_parse->vec_rows[2].vec_cells.empty() ||
      res_parse->vec_rows[1].vec_cells.size() != 0) {
    std::println("sparse layout wrong: rows={}", res_parse->vec_rows.size());
    return 1;
  }
  return sheet_cell(*res_parse, 4, 1) != nullptr &&
                 sheet_cell(*res_parse, 4, 1)->fp8_value == 2.0
             ? 0
             : 1;
}

auto case_xlsx_row_1m() -> int {
  XlsxSpec spec_out{};
  spec_out.str_sheet1 =
      "<sheetData><row r=\"1048576\"><c r=\"A1048576\"><v>7</v></c></row>"
      "</sheetData>";
  auto res_wb{open_xlsx_wb(make_xlsx(spec_out))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb_open{std::move(*res_wb)};
  const auto res_parse{cppxls::xlsx::parse_xlsx_worksheet(wb_open, 0)};
  if (!res_parse) {
    std::println("parse failed: {}", res_parse.error().str_message);
    return 1;
  }
  if (res_parse->vec_rows.size() != 1048576) {
    std::println("rows {}", res_parse->vec_rows.size());
    return 1;
  }
  const cppxls::core::Cell* p_a{sheet_cell(*res_parse, 1048575, 0)};
  return p_a != nullptr && p_a->fp8_value == 7.0 ? 0 : 1;
}

auto case_xlsx_col_xfd() -> int {
  XlsxSpec spec_out{};
  spec_out.str_sheet1 =
      "<sheetData><row r=\"1\"><c r=\"XFD1\"><v>1</v></c></row></sheetData>";
  auto res_wb{open_xlsx_wb(make_xlsx(spec_out))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb_open{std::move(*res_wb)};
  const auto res_parse{cppxls::xlsx::parse_xlsx_worksheet(wb_open, 0)};
  if (!res_parse) {
    std::println("parse failed: {}", res_parse.error().str_message);
    return 1;
  }
  return sheet_cell(*res_parse, 0, 16383) != nullptr ? 0 : 1;
}

auto case_xlsx_hidden() -> int {
  XlsxSpec spec_out{};
  spec_out.str_sheet2 =
      "<sheetData><row r=\"1\"><c r=\"A1\"><v>1</v></c></row></sheetData>";
  spec_out.str_state2 = "hidden";
  auto res_wb{open_xlsx_wb(make_xlsx(spec_out))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb_open{std::move(*res_wb)};
  if (wb_open.vec_sheets.size() != 2 ||
      wb_open.vec_sheets[1].e_visibility !=
          cppxls::core::SheetVisibility::kHidden ||
      wb_open.vec_sheets[0].e_visibility !=
          cppxls::core::SheetVisibility::kVisible) {
    return 1;
  }
  return 0;
}

auto case_xlsx_active_tab() -> int {
  XlsxSpec spec_out{};
  spec_out.str_sheet2 = "<sheetData/>";
  spec_out.opt_active = 1;
  auto res_wb{open_xlsx_wb(make_xlsx(spec_out))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb_open{std::move(*res_wb)};
  return wb_open.u2_active_sheet == 1 && wb_open.vec_sheets[1].e_type ==
                                             cppxls::core::SheetKind::kWorksheet
             ? 0
             : 1;
}

auto case_xlsx_date1904() -> int {
  XlsxSpec spec_out{};
  spec_out.b_1904 = true;
  auto res_wb{open_xlsx_wb(make_xlsx(spec_out))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb_open{std::move(*res_wb)};
  return wb_open.b_1904 ? 0 : 1;
}

auto case_xlsx_fonts() -> int {
  XlsxSpec spec_out{};
  spec_out.str_styles =
      "<fonts count=\"2\">"
      "<font><sz val=\"11\"/><name val=\"Arial\"/><b/></font>"
      "<font><sz val=\"14\"/><name val=\"Calibri\"/><i/><strike/>"
      "<u val=\"double\"/></font>"
      "</fonts>"
      "<cellXfs count=\"2\"><xf fontId=\"0\"/>"
      "<xf fontId=\"1\"/></cellXfs>";
  spec_out.str_sheet1 =
      "<sheetData><row r=\"1\"><c r=\"A1\" s=\"1\"><v>1</v></c></row>"
      "</sheetData>";
  auto res_wb{open_xlsx_wb(make_xlsx(spec_out))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb_open{std::move(*res_wb)};
  if (wb_open.vec_fonts.size() != 2 || wb_open.vec_xfs.size() != 2) {
    std::println("styles counts wrong {} {}", wb_open.vec_fonts.size(),
                 wb_open.vec_xfs.size());
    return 1;
  }
  if (wb_open.vec_fonts[0].str_name != "Arial" ||
      wb_open.vec_fonts[0].u2_height != 220 ||
      wb_open.vec_fonts[0].u2_bold != 700) {
    std::println("font0 wrong");
    return 1;
  }
  const cppxls::core::FontAttr e_want{cppxls::core::FontAttr::kItalic |
                                      cppxls::core::FontAttr::kStrike};
  if ((wb_open.vec_fonts[1].e_attr & e_want) != e_want ||
      wb_open.vec_fonts[1].e_underline !=
          cppxls::core::FontUnderline::kDouble ||
      wb_open.vec_fonts[1].u2_height != 280) {
    std::println("font1 wrong {:x} {} {}",
                 static_cast<std::uint16_t>(wb_open.vec_fonts[1].e_attr),
                 static_cast<std::uint8_t>(wb_open.vec_fonts[1].e_underline),
                 wb_open.vec_fonts[1].u2_height);
    return 1;
  }
  cppxls::core::FontAttr e_keep{wb_open.vec_fonts[1].e_attr};
  e_keep &= cppxls::core::FontAttr::kItalic | cppxls::core::FontAttr::kShadow;
  if (e_keep != cppxls::core::FontAttr::kItalic) {
    std::println("font1 attr mask wrong {:x}",
                 static_cast<std::uint16_t>(e_keep));
    return 1;
  }
  const auto res_parse{cppxls::xlsx::parse_xlsx_worksheet(wb_open, 0)};
  if (!res_parse) {
    std::println("parse failed: {}", res_parse.error().str_message);
    return 1;
  }
  const cppxls::core::Cell* p_a1{sheet_cell(*res_parse, 0, 0)};
  if (p_a1 == nullptr || p_a1->u2_xf != 1) {
    return 1;
  }
  const cppxls::core::FontInfo* p_font{cppxls::core::cell_font(wb_open, *p_a1)};
  return p_font != nullptr && p_font->str_name == "Calibri" ? 0 : 1;
}

auto case_xlsx_empty() -> int {
  XlsxSpec spec_out{};
  spec_out.str_sheet1 = "<sheetData/>";
  auto res_wb{open_xlsx_wb(make_xlsx(spec_out))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb_open{std::move(*res_wb)};
  const auto res_parse{cppxls::xlsx::parse_xlsx_worksheet(wb_open, 0)};
  if (!res_parse) {
    std::println("parse failed: {}", res_parse.error().str_message);
    return 1;
  }
  return res_parse->b_empty &&
                 cppxls::core::worksheet_row_count(*res_parse) == 0 &&
                 cppxls::core::worksheet_col_count(*res_parse) == 0
             ? 0
             : 1;
}

auto case_xlsx_bad_xml() -> int {
  XlsxSpec spec_out{};
  spec_out.str_sheet1 = "<sheetData><row r=\"1\"";
  const auto res_open{cppxls::xlsx::open_xlsx_owned(
      make_xlsx(spec_out), cppxls::core::OpenMode::eFull, {})};
  if (res_open) {
    const auto res_ws{cppxls::xlsx::parse_xlsx_worksheet(*res_open, 0)};
    if (res_ws) {
      std::println("bad xml parsed");
      return 1;
    }
    return res_ws.error().e_code == cppxls::core::ErrorCode::kParse ? 0 : 1;
  }
  return res_open.error().e_code == cppxls::core::ErrorCode::kParse ? 0 : 1;
}

auto case_xlsx_password_unsupported() -> int {
  XlsxSpec spec_out{};
  const auto res_open{cppxls::xlsx::open_xlsx_owned(
      make_xlsx(spec_out), cppxls::core::OpenMode::eFull, "pw")};
  return !res_open && res_open.error().e_code ==
                          cppxls::core::ErrorCode::kUnsupportedEncryption
             ? 0
             : 1;
}

auto case_xlsx_relup() -> int {
  XlsxSpec spec_out{};
  spec_out.str_target1 = "worksheets/../worksheets/sheet1.xml";
  auto res_wb{open_xlsx_wb(make_xlsx(spec_out))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb_open{std::move(*res_wb)};
  const auto res_parse{cppxls::xlsx::parse_xlsx_worksheet(wb_open, 0)};
  if (!res_parse) {
    std::println("parse failed: {}", res_parse.error().str_message);
    return 1;
  }
  return sheet_cell(*res_parse, 0, 0) != nullptr ? 0 : 1;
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

auto case_xlsx_dup_lastwins() -> int {
  XlsxSpec spec_out{};
  spec_out.str_sheet1 =
      "<sheetData><row r=\"1\">"
      "<c r=\"A1\"><v>1</v></c>"
      "<c r=\"A1\" t=\"inlineStr\"><is><t>later</t></is></c>"
      "<c r=\"A1\"><v>7.5</v></c>"
      "<c r=\"B1\"><v>2</v></c>"
      "</row></sheetData>";
  auto res_wb{open_xlsx_wb(make_xlsx(spec_out))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb_open{std::move(*res_wb)};
  const auto res_parse{cppxls::xlsx::parse_xlsx_worksheet(wb_open, 0)};
  if (!res_parse) {
    std::println("parse failed: {}", res_parse.error().str_message);
    return 1;
  }
  const cppxls::core::Cell* p_a1{sheet_cell(*res_parse, 0, 0)};
  const cppxls::core::Cell* p_b1{sheet_cell(*res_parse, 0, 1)};
  if (p_a1 == nullptr || p_b1 == nullptr) {
    return 1;
  }
  if (res_parse->vec_rows[0].vec_cells.size() != 2) {
    std::println("dup cells not deduped: {}",
                 res_parse->vec_rows[0].vec_cells.size());
    return 1;
  }
  return p_a1->fp8_value == 7.5 && p_a1->e_id == cppxls::core::Record::kNumber
             ? 0
             : 1;
}

auto case_xlsx_col_width_edge() -> int {
  XlsxSpec spec_out{};
  spec_out.str_sheet1 =
      "<cols><col min=\"1\" max=\"1\" width=\"255.999\" customWidth=\"1\"/>"
      "<col min=\"2\" max=\"2\" width=\"8.5\" customWidth=\"1\"/></cols>"
      "<sheetData><row r=\"1\"><c r=\"A1\"><v>1</v></c></row></sheetData>";
  auto res_wb{open_xlsx_wb(make_xlsx(spec_out))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb_open{std::move(*res_wb)};
  const auto res_parse{cppxls::xlsx::parse_xlsx_worksheet(wb_open, 0)};
  if (!res_parse || res_parse->vec_colinfo.size() != 2 ||
      res_parse->vec_colinfo[0].u2_width != 65535 ||
      res_parse->vec_colinfo[1].u2_width != 2176) {
    std::println("col widths wrong: {} entries",
                 res_parse ? res_parse->vec_colinfo.size() : 0);
    return 1;
  }
  return 0;
}

auto case_xlsx_worksheet_bad_idx() -> int {
  XlsxSpec spec_out{};
  auto res_wb{open_xlsx_wb(make_xlsx(spec_out))};
  if (!res_wb) {
    return 1;
  }
  const cppxls::core::Workbook wb_open{std::move(*res_wb)};
  const auto res_parse{cppxls::xlsx::parse_xlsx_worksheet(wb_open, 5)};
  if (res_parse ||
      res_parse.error().e_code != cppxls::core::ErrorCode::kInvalid) {
    std::println("bad sheet index accepted");
    return 1;
  }
  return 0;
}

auto case_xlsx_empty_part_name() -> int {
  const auto fn_with_empty{
      [](std::string_view str_type) -> std::vector<std::byte> {
    const std::vector<std::byte> vec_full{make_xlsx(XlsxSpec{})};
    auto res_zip{
        cppxls::xlsx::zip_open_owned(std::vector<std::byte>{vec_full})};
    if (!res_zip) {
      return {};
    }
    std::vector<ZipSpec> vec_zip{};
    for (const cppxls::xlsx::ZipEntry& entry_cur : res_zip->vec_entries) {
      const auto res_bytes{cppxls::xlsx::zip_read(*res_zip, entry_cur)};
      if (!res_bytes) {
        return {};
      }
      std::string str_data{reinterpret_cast<const char*>(res_bytes->data()),
                           res_bytes->size()};
      if (entry_cur.str_name == "[Content_Types].xml") {
        const std::size_t st_at{str_data.find("</Types>")};
        if (st_at == std::string::npos) {
          return {};
        }
        str_data.insert(st_at, "<Override PartName=\"\" ContentType=\"" +
                                   std::string{str_type} + "\"/>");
      }
      vec_zip.push_back(ZipSpec{entry_cur.str_name, std::move(str_data),
                                0, false});
    }
    return make_zip(vec_zip);
  }};
  constexpr std::string_view str_sst_type{
      "application/vnd.openxmlformats-officedocument.spreadsheetml."
      "sharedStrings+xml"};
  constexpr std::string_view str_sheet_type{
      "application/vnd.openxmlformats-officedocument.spreadsheetml."
      "worksheet+xml"};
  const std::array<std::pair<std::string_view, std::string_view>, 2> arr_types{
      {{std::string_view{"sharedStrings"}, str_sst_type},
       {std::string_view{"worksheet"}, str_sheet_type}}};
  bool b_ok{true};
  for (const auto& [str_label, str_type] : arr_types) {
    const std::vector<std::byte> vec_pkg{fn_with_empty(str_type)};
    const auto res_wb{cppxls::xlsx::open_xlsx_owned(
        std::vector<std::byte>{vec_pkg}, cppxls::core::OpenMode::eFull, {})};
    if (!res_wb) {
      std::println("empty PartName as {}: open failed: {}", str_label,
                   res_wb.error().str_message);
      b_ok = false;
    } else {
      const auto res_ws{cppxls::xlsx::parse_xlsx_worksheet(*res_wb, 0)};
      const cppxls::core::Cell* p_cell{res_ws ? sheet_cell(*res_ws, 0, 0)
                                              : nullptr};
      if (res_wb->vec_sheets.size() != 1 || p_cell == nullptr ||
          cppxls::core::cell_text(*res_wb, *p_cell).str_value != "1") {
        std::println("empty PartName as {}: sheet cells wrong", str_label);
        b_ok = false;
      }
    }
    auto res_stream{
        cppxls::xlsx::seq_open_owned(std::vector<std::byte>{vec_pkg}, {})};
    if (!res_stream) {
      std::println("empty PartName as {}: seq open failed: {}", str_label,
                   res_stream.error().str_message);
      b_ok = false;
    } else {
      const auto res_sheet{cppxls::xlsx::seq_sheet_next(*res_stream)};
      const auto res_cell{cppxls::xlsx::seq_cell_next(*res_stream)};
      if (!res_sheet || !*res_sheet || **res_sheet != "Sheet1" || !res_cell ||
          !*res_cell || (*res_cell)->fp8_value != 1.0) {
        std::println("empty PartName as {}: seq cells wrong", str_label);
        b_ok = false;
      }
    }
  }
  return b_ok ? 0 : 1;
}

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
  std::vector<ZipSpec> vec_zip{};
  for (std::size_t st_i{0}; st_i < kArrPctRows.size(); ++st_i) {
    const PctPartRow& pctrow_source{kArrPctRows[st_i]};
    const char ch_no{static_cast<char>('1' + st_i)};
    str_types += "<Override PartName=\"" +
                 std::string{pctrow_source.str_part_name} +
                 "\" ContentType=\"" + str_type_sheet + "\"/>";
    str_workbook += std::string{"<sheet name=\"S"} + ch_no + "\" sheetId=\"" +
                    ch_no + "\" r:id=\"rId" + ch_no + "\"/>";
    str_rels += std::string{"<Relationship Id=\"rId"} + ch_no +
                "\" Type=\"http://schemas.openxmlformats.org/"
                "officeDocument/2006/relationships/worksheet\" Target=\"" +
                std::string{pctrow_source.str_target} + "\"/>";
    vec_zip.push_back(ZipSpec{
        std::string{pctrow_source.str_entry},
        str_head + "<worksheet " + str_ns_main +
            "><sheetData><row r=\"1\"><c r=\"A1\"><v>" + ch_no +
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
  if (res_wb->vec_sheets.size() != kArrPctRows.size()) {
    std::println("percent part: sheet count {} want {}",
                 res_wb->vec_sheets.size(), kArrPctRows.size());
    b_ok = false;
  }
  for (std::size_t st_i{0};
       b_ok && st_i < std::min(res_wb->vec_sheets.size(), kArrPctRows.size());
       ++st_i) {
    const auto res_ws{cppxls::xlsx::parse_xlsx_worksheet(*res_wb, st_i)};
    const cppxls::core::Cell* p_cell{res_ws ? sheet_cell(*res_ws, 0, 0)
                                            : nullptr};
    const std::string str_want(1, static_cast<char>('1' + st_i));
    if (res_wb->vec_sheets[st_i].str_name != "S" + str_want ||
        p_cell == nullptr ||
        cppxls::core::cell_text(*res_wb, *p_cell).str_value != str_want) {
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
  for (std::size_t st_i{0}; st_i < kArrPctRows.size(); ++st_i) {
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
  constexpr auto arr_errs{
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
      [](std::size_t st_i, std::string_view str_err) -> std::string {
    return std::string{"<c r=\""} + static_cast<char>('A' + st_i) +
           "1\" t=\"e\"><v>" + std::string{str_err} + "</v></c>";
  }};
  const auto fn_check_full{
      [&](const std::vector<std::byte>& vec_pkg,
          std::string_view str_tag) -> bool {
    auto res_wb{cppxls::xlsx::open_xlsx_owned(
        std::vector<std::byte>{vec_pkg}, cppxls::core::OpenMode::eFull, {})};
    if (!res_wb) {
      std::println("err table {}: open failed: {}", str_tag,
                   res_wb.error().str_message);
      return false;
    }
    const auto res_ws{cppxls::xlsx::parse_xlsx_worksheet(*res_wb, 0)};
    bool b_row{res_ws.has_value()};
    for (std::size_t st_i{0}; st_i < arr_errs.size(); ++st_i) {
      const cppxls::core::Cell* p_cell{res_ws ? sheet_cell(*res_ws, 0, st_i)
                                              : nullptr};
      if (p_cell == nullptr || !p_cell->b_err ||
          p_cell->e_errcode != arr_errs[st_i].second ||
          cppxls::core::cell_text(*res_wb, *p_cell).str_value != "#ERR") {
        std::println("err table {}: full pipeline col {} wrong", str_tag, st_i);
        b_row = false;
      }
    }
    return b_row;
  }};
  const auto fn_check_seq{
      [&](const std::vector<std::byte>& vec_pkg,
          std::string_view str_tag) -> bool {
    auto res_stream{
        cppxls::xlsx::seq_open_owned(std::vector<std::byte>{vec_pkg}, {})};
    if (!res_stream) {
      std::println("err table {}: seq open failed: {}", str_tag,
                   res_stream.error().str_message);
      return false;
    }
    const auto res_sheet{cppxls::xlsx::seq_sheet_next(*res_stream)};
    if (!res_sheet || !*res_sheet) {
      std::println("err table {}: seq sheet missing", str_tag);
      return false;
    }
    bool b_row{true};
    for (std::size_t st_i{0}; st_i < arr_errs.size(); ++st_i) {
      const auto res_cell{cppxls::xlsx::seq_cell_next(*res_stream)};
      if (!res_cell || !*res_cell || (*res_cell)->u4_col != st_i ||
          !(*res_cell)->b_err ||
          (*res_cell)->e_errcode != arr_errs[st_i].second) {
        std::println("err table {}: seq col {} wrong", str_tag, st_i);
        b_row = false;
      }
    }
    return b_row;
  }};
  std::string str_row{"<row r=\"1\">"};
  for (std::size_t st_i{0}; st_i < arr_errs.size(); ++st_i) {
    str_row += fn_cell_xml(st_i, arr_errs[st_i].first);
  }
  XlsxSpec spec_out{};
  spec_out.str_sheet1 = "<sheetData>" + str_row + "</row></sheetData>";
  const std::vector<std::byte> vec_pkg{make_xlsx(spec_out)};
  cppxls::xlsx::WriteWorkbook wwb_out{};
  cppxls::xlsx::WriteSheet sheet_out{};
  sheet_out.str_name = "E";
  for (std::size_t st_i{0}; st_i < arr_errs.size(); ++st_i) {
    cppxls::xlsx::WriteCell wcell_out{};
    wcell_out.u4_row = 0;
    wcell_out.u4_col = static_cast<std::uint32_t>(st_i);
    wcell_out.e_kind = cppxls::xlsx::WriteKind::eError;
    wcell_out.e_errcode = arr_errs[st_i].second;
    sheet_out.vec_cells.push_back(wcell_out);
  }
  wwb_out.vec_sheets.push_back(std::move(sheet_out));
  const auto res_bytes{cppxls::xlsx::write_workbook_bytes(wwb_out)};
  if (!res_bytes) {
    std::println("err table: write failed: {}",
                 res_bytes.error().str_message);
    return 1;
  }
  const std::vector<std::byte> vec_written{*res_bytes};
  std::string str_part{};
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
  for (std::size_t st_i{0}; b_ok && st_i < arr_errs.size(); ++st_i) {
    if (str_part.find(fn_cell_xml(st_i, arr_errs[st_i].first)) ==
        std::string::npos) {
      std::println("err table: written col {} lacks {}", st_i,
                   arr_errs[st_i].first);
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
  XlsxSpec spec_out{};
  spec_out.str_sst = "<si><t>alpha</t></si><si><t>beta</t></si>";
  spec_out.str_sheet1 =
      "<sheetData><row r=\"1\"><c r=\"A1\"><v>42.5</v></c>"
      "<c r=\"B1\" t=\"s\"><v>0</v></c></row>"
      "<row r=\"3\"><c r=\"C3\"><v>-7</v></c></row></sheetData>"
      "<mergeCells count=\"1\"><mergeCell ref=\"A5:B6\"/></mergeCells>";
  spec_out.str_sheet2 =
      "<sheetData><row r=\"2\"><c r=\"B2\" t=\"inlineStr\"><is><t>two</t>"
      "</is></c><c r=\"C2\"><f>B1+1</f><v>3</v></c></row></sheetData>";
  std::string str_before{};
  cppxls::core::Workbook wb_out{};
  {
    auto res_wb{open_xlsx_wb(make_xlsx(spec_out))};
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
    wb_out = std::move(*res_wb);
  }
  const std::string str_want{
      "Sheet1;6x3;merges1;0:0,42.5,0:1,alpha,2:2,-7,4:0,,\n"
      "Sheet2;2x3;merges0;1:1,two,1:2,3,B1+1,\n"};
  if (str_before != str_want) {
    std::println("dump before move unexpected: [{}]", str_before);
    return 1;
  }
  if (cppxls::core::workbook_attachment(wb_out) == nullptr) {
    std::println("attachment lost on move assignment");
    return 1;
  }
  auto res_after{fn_dump_workbook(wb_out)};
  if (!res_after || *res_after != str_want) {
    std::println("dump after move assignment differs");
    return 1;
  }
  cppxls::core::Workbook wb_again{std::move(wb_out)};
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
      res_none.error().e_code != cppxls::core::ErrorCode::kInvalid) {
    std::println("workbook without attachment accepted");
    return 1;
  }
  return 0;
}

auto case_xlsx_open_entries() -> int {
  XlsxSpec spec_out{};
  spec_out.str_sheet1 =
      "<sheetData><row r=\"1\"><c r=\"A1\"><v>7.25</v></c>"
      "<c r=\"B1\" t=\"inlineStr\"><is><t>enc</t></is></c></row></sheetData>";
  auto res_samples{fn_xlsx_open_samples_build(make_xlsx(spec_out), "pw1", "pw2",
                                              "xlsx_open_entries")};
  if (!res_samples) {
    return 1;
  }
  const XlsxOpenSamples samples_source{std::move(*res_samples)};
  constexpr std::array<XlsxOpenCase, 8> arr_matrix{{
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
  if (!fn_xlsx_open_samples_write(samples_source)) {
    fn_xlsx_open_samples_remove(samples_source);
    return 1;
  }
  bool b_ok{true};
  for (const XlsxOpenCase& ocase_cur : arr_matrix) {
    const XlsxOpenSample& sample_cur{
        samples_source.arr_samples[ocase_cur.st_sample]};
    for (std::size_t st_entry{0}; st_entry < kArrXlsxOpenEntries.size();
         ++st_entry) {
      const std::string str_what{
          std::format("{} entry {}: {}", sample_cur.str_name,
                      kArrXlsxOpenEntries[st_entry], ocase_cur.str_name)};
      b_ok =
          fn_xlsx_open_check(str_what,
                             fn_xlsx_open_entry(st_entry, sample_cur,
                                                cppxls::core::OpenMode::eFull,
                                                ocase_cur.str_pw),
                             ocase_cur.e_want) &&
          b_ok;
      if (ocase_cur.e_want == cppxls::core::ErrorCode::kOk) {
        b_ok = fn_xlsx_open_check(
                   str_what + " fast read",
                   fn_xlsx_open_entry(st_entry, sample_cur,
                                      cppxls::core::OpenMode::eFastRead,
                                      ocase_cur.str_pw),
                   ocase_cur.e_want) &&
               b_ok;
      }
      if (!ocase_cur.b_default) {
        continue;
      }
      for (const bool b_with_mode : {true, false}) {
        b_ok = fn_xlsx_open_check(
                   std::format("{} [{}]", str_what,
                               b_with_mode ? "password argument omitted"
                                           : "mode and password omitted"),
                   fn_xlsx_open_default(st_entry, sample_cur, b_with_mode),
                   ocase_cur.e_want) &&
               b_ok;
      }
    }
  }
  fn_xlsx_open_samples_remove(samples_source);
  return b_ok ? 0 : 1;
}

auto case_xlsx_open_pw_utf8() -> int {
  XlsxSpec spec_out{};
  spec_out.str_sheet1 =
      "<sheetData><row r=\"1\"><c r=\"A1\"><v>7.25</v></c>"
      "<c r=\"B1\" t=\"inlineStr\"><is><t>enc</t></is></c></row></sheetData>";
  const char ch_pw[]{"pw \xE6\xB5\x8B\xE8\xAF\x95"};
  auto res_samples{fn_xlsx_open_samples_build(make_xlsx(spec_out), ch_pw, ch_pw,
                                              "xlsx_open_pw_utf8")};
  if (!res_samples) {
    return 1;
  }
  const XlsxOpenSamples samples_source{std::move(*res_samples)};
  constexpr std::array<std::string_view, 5> arr_bad{
      "\x80", "secret\xC0", "\xED\xA0\x80", "pw\xE4\xB8", "\xFF"};
  const XlsxOpenSample sample_missing{
      .str_name = "missing",
      .vec_data = {},
      .str_pw = {},
      .pth_file = "xlsx_open_pw_utf8_missing.tmp"};
  std::error_code ec_remove{};
  std::filesystem::remove(sample_missing.pth_file, ec_remove);
  if (!fn_xlsx_open_samples_write(samples_source)) {
    fn_xlsx_open_samples_remove(samples_source);
    return 1;
  }
  const auto fn_check{[&](std::string_view str_what, std::size_t st_family,
                          std::size_t st_entry,
                          const XlsxOpenSample& sample_source,
                          std::string_view str_pw,
                          cppxls::core::ErrorCode e_want) -> bool {
    if (st_family == 0) {
      return fn_xlsx_open_check(
          str_what,
          fn_xlsx_open_entry(st_entry, sample_source,
                             cppxls::core::OpenMode::eFull, str_pw),
          e_want);
    }
    return fn_seq_open_check(
        str_what, fn_seq_open_entry(st_entry, sample_source, str_pw), e_want);
  }};
  bool b_ok{true};
  for (std::size_t st_bad{0}; st_bad < arr_bad.size(); ++st_bad) {
    for (const XlsxOpenSample& sample_cur : samples_source.arr_samples) {
      for (std::size_t st_family{0};
           st_family < kArrXlsxOpenFamilies.size(); ++st_family) {
        for (std::size_t st_entry{0};
             st_entry < kArrXlsxOpenEntries.size(); ++st_entry) {
          b_ok = fn_check(
                     std::format(
                         "invalid utf8 password sample {} on {} {} entry {}",
                         st_bad, sample_cur.str_name,
                         kArrXlsxOpenFamilies[st_family],
                         kArrXlsxOpenEntries[st_entry]),
                     st_family, st_entry, sample_cur,
                     std::string{arr_bad[st_bad]},
                     cppxls::core::ErrorCode::kInvalid) &&
                 b_ok;
        }
      }
    }
  }
  for (std::size_t st_sample{1}; st_sample < samples_source.arr_samples.size();
       ++st_sample) {
    const XlsxOpenSample& sample_source{samples_source.arr_samples[st_sample]};
    for (std::size_t st_family{0}; st_family < kArrXlsxOpenFamilies.size();
         ++st_family) {
      for (std::size_t st_entry{0}; st_entry < kArrXlsxOpenEntries.size();
           ++st_entry) {
        const std::string str_what{std::format(
            "unicode password on {} {} entry {}", sample_source.str_name,
            kArrXlsxOpenFamilies[st_family], kArrXlsxOpenEntries[st_entry])};
        b_ok = fn_check(str_what, st_family, st_entry, sample_source, ch_pw,
                        cppxls::core::ErrorCode::kOk) &&
               b_ok;
        b_ok = fn_check(str_what + " with ascii guess", st_family, st_entry,
                        sample_source, "pw ",
                        cppxls::core::ErrorCode::kWrongPassword) &&
               b_ok;
      }
    }
  }
  for (std::size_t st_family{0}; st_family < kArrXlsxOpenFamilies.size();
       ++st_family) {
    for (std::size_t st_entry{0}; st_entry < kArrXlsxOpenEntries.size();
         ++st_entry) {
      b_ok = fn_check(
                 std::format("unicode password on plain {} entry {}",
                             kArrXlsxOpenFamilies[st_family],
                             kArrXlsxOpenEntries[st_entry]),
                 st_family, st_entry, samples_source.arr_samples[0], ch_pw,
                 cppxls::core::ErrorCode::kUnsupportedEncryption) &&
             b_ok;
    }
    b_ok = fn_check(
               std::format(
                   "missing path with invalid utf8 password sample 0 on {} "
                   "entry file",
                   kArrXlsxOpenFamilies[st_family]),
               st_family, 0, sample_missing, std::string{arr_bad[0]},
               cppxls::core::ErrorCode::kInvalid) &&
           b_ok;
    b_ok = fn_check(
               std::format(
                   "missing path with a valid password on {} entry file",
                   kArrXlsxOpenFamilies[st_family]),
               st_family, 0, sample_missing, "pw",
               cppxls::core::ErrorCode::kOpen) &&
           b_ok;
    b_ok = fn_check(
               std::format("missing path without password on {} entry file",
                           kArrXlsxOpenFamilies[st_family]),
               st_family, 0, sample_missing, "",
               cppxls::core::ErrorCode::kOpen) &&
           b_ok;
  }
  fn_xlsx_open_samples_remove(samples_source);
  return b_ok ? 0 : 1;
}

auto case_xlsx_read_semantics() -> int {
  bool b_ok{true};
  constexpr std::array<cppxls::core::OpenMode, 2> arr_modes{
      cppxls::core::OpenMode::eFull, cppxls::core::OpenMode::eFastRead};
  {
    std::string str_cols{};
    for (const ReadSemColRow& semcol_cur : kArrColFlagRows) {
      str_cols += semcol_cur.str_col;
    }
    XlsxSpec spec_out{};
    spec_out.str_sheet1 =
        "<cols>" + str_cols +
        "</cols>"
        "<sheetData><row r=\"1\"><c r=\"A1\"><v>1</v></c></row></sheetData>";
    for (const cppxls::core::OpenMode e_mode : arr_modes) {
      const std::string_view str_mode{
          e_mode == cppxls::core::OpenMode::eFull ? "full" : "fast"};
      auto res_cur{cppxls::xlsx::open_xlsx_owned(make_xlsx(spec_out), e_mode)};
      if (!res_cur) {
        std::println(std::cerr, "full mode {} open failed: {}", str_mode,
                     res_cur.error().str_message);
        b_ok = false;
        continue;
      }
      const auto res_ws{cppxls::xlsx::parse_xlsx_worksheet(*res_cur, 0)};
      if (!res_ws) {
        std::println(std::cerr, "full mode {} sheet failed: {}", str_mode,
                     res_ws.error().str_message);
        b_ok = false;
        continue;
      }
      if (res_ws->vec_colinfo.size() != kArrColFlagRows.size()) {
        std::println(std::cerr, "full mode {} colinfo count {} want {}",
                     str_mode, res_ws->vec_colinfo.size(),
                     kArrColFlagRows.size());
        b_ok = false;
        continue;
      }
      for (std::size_t st_i{0}; st_i < kArrColFlagRows.size(); ++st_i) {
        const cppxls::core::ColInfoRec& col_cur{res_ws->vec_colinfo[st_i]};
        const std::uint16_t u2_want{kArrColFlagRows[st_i].u2_want};
        const cppxls::core::ColFlags e_want{
            static_cast<cppxls::core::ColFlags>(u2_want)};
        cppxls::core::ColFlags e_mask{cppxls::core::ColFlags::kHidden |
                                      cppxls::core::ColFlags::kBestFit};
        e_mask &= col_cur.e_flags;
        if (col_cur.e_flags != e_want ||
            (col_cur.e_flags & cppxls::core::ColFlags::kHidden) !=
                static_cast<cppxls::core::ColFlags>(u2_want & 0x0001) ||
            (col_cur.e_flags | cppxls::core::ColFlags::kUserSet) !=
                static_cast<cppxls::core::ColFlags>(u2_want | 0x0002) ||
            e_mask != static_cast<cppxls::core::ColFlags>(u2_want & 0x0005)) {
          std::println(std::cerr,
                       "full mode {} col flags {}: got {:#06x} want {:#06x}",
                       str_mode, kArrColFlagRows[st_i].str_label,
                       static_cast<std::uint16_t>(col_cur.e_flags), u2_want);
          b_ok = false;
        }
      }
    }
  }
  {
    const std::size_t st_rows{kArrPhoneticRows.size()};
    std::string str_sst{};
    std::string str_row_sst{};
    std::string str_row_inline{};
    for (std::size_t st_i{0}; st_i < st_rows; ++st_i) {
      const ReadSemRstRow& semrow_source{kArrPhoneticRows[st_i]};
      const char ch_col{static_cast<char>('A' + st_i)};
      str_sst += "<si>" + std::string{semrow_source.str_rst} + "</si>";
      str_row_sst +=
          std::format("<c r=\"{}1\" t=\"s\"><v>{}</v></c>", ch_col, st_i);
      str_row_inline +=
          std::format("<c r=\"{}2\" t=\"inlineStr\"><is>{}</is></c>", ch_col,
                      semrow_source.str_rst);
    }
    XlsxSpec spec_out{};
    spec_out.str_sst = std::move(str_sst);
    spec_out.str_sheet1 =
        "<sheetData><row r=\"1\">" + str_row_sst + "</row><row r=\"2\">" +
        str_row_inline + "</row></sheetData>";
    std::vector<std::string> vec_full{};
    std::vector<std::string> vec_seq{};
    for (const cppxls::core::OpenMode e_mode : arr_modes) {
      const std::string_view str_mode{
          e_mode == cppxls::core::OpenMode::eFull ? "full" : "fast"};
      auto res_cur{cppxls::xlsx::open_xlsx_owned(make_xlsx(spec_out), e_mode)};
      if (!res_cur) {
        std::println(std::cerr, "full mode {} open failed: {}", str_mode,
                     res_cur.error().str_message);
        b_ok = false;
        continue;
      }
      if (res_cur->vec_sst.size() != st_rows) {
        std::println(std::cerr, "full mode {} sst count {} want {}", str_mode,
                     res_cur->vec_sst.size(), st_rows);
        b_ok = false;
        continue;
      }
      for (std::size_t st_i{0}; st_i < st_rows; ++st_i) {
        const ReadSemRstRow& semrow_cur{kArrPhoneticRows[st_i]};
        if (res_cur->vec_sst[st_i] != semrow_cur.str_want) {
          std::println(std::cerr, "full mode {} sst {}: got [{}] want [{}]",
                       str_mode, semrow_cur.str_label,
                       fn_scan_trace_esc(res_cur->vec_sst[st_i]),
                       fn_scan_trace_esc(semrow_cur.str_want));
          b_ok = false;
        }
      }
      const auto res_ws{cppxls::xlsx::parse_xlsx_worksheet(*res_cur, 0)};
      if (!res_ws) {
        std::println(std::cerr, "full mode {} sheet failed: {}", str_mode,
                     res_ws.error().str_message);
        b_ok = false;
        continue;
      }
      const auto fn_cells_ok = [&](std::uint32_t u4_row,
                                   std::string_view str_host) {
        for (std::size_t st_i{0}; st_i < st_rows; ++st_i) {
          const ReadSemRstRow& semrow_source{kArrPhoneticRows[st_i]};
          const cppxls::core::Cell* p_cell{
              sheet_cell(*res_ws, u4_row, static_cast<std::uint32_t>(st_i))};
          if (p_cell == nullptr) {
            std::println(std::cerr, "full mode {} cell {} {} missing", str_mode,
                         str_host, semrow_source.str_label);
            b_ok = false;
            continue;
          }
          const std::string str_got{
              cppxls::core::cell_text(*res_cur, *p_cell).str_value};
          if (e_mode == cppxls::core::OpenMode::eFull) {
            vec_full.push_back(str_got);
          }
          if (str_got != semrow_source.str_want) {
            std::println(std::cerr,
                         "full mode {} cell {} {}: got [{}] want [{}]",
                         str_mode, str_host, semrow_source.str_label,
                         fn_scan_trace_esc(str_got),
                         fn_scan_trace_esc(semrow_source.str_want));
            b_ok = false;
          }
        }
      };
      fn_cells_ok(0, "sst");
      fn_cells_ok(1, "inline");
    }
    auto res_seq{cppxls::xlsx::seq_open_owned(make_xlsx(spec_out), {})};
    if (!res_seq) {
      std::println(std::cerr, "seq open failed: {}",
                   res_seq.error().str_message);
      b_ok = false;
    } else {
      cppxls::xlsx::SeqStream& stream_state{*res_seq};
      const auto res_sheet{cppxls::xlsx::seq_sheet_next(stream_state)};
      if (!res_sheet || !*res_sheet) {
        std::println(std::cerr, "seq sheet missing");
        b_ok = false;
      } else {
        for (std::size_t st_n{0}; st_n < st_rows * 2; ++st_n) {
          const bool b_sst{st_n < st_rows};
          const std::string_view str_host{b_sst ? "sst" : "inline"};
          const std::uint32_t u4_row{b_sst ? 0U : 1U};
          const ReadSemRstRow& semrow_source{kArrPhoneticRows[st_n % st_rows]};
          const auto res_cell{cppxls::xlsx::seq_cell_next(stream_state)};
          if (!res_cell || !*res_cell) {
            std::println(std::cerr, "seq cell {} {} missing", str_host,
                         semrow_source.str_label);
            b_ok = false;
            continue;
          }
          const std::string str_got{(*res_cell)->str_text};
          vec_seq.push_back(str_got);
          if ((*res_cell)->u4_row != u4_row) {
            std::println(std::cerr, "seq cell {} {}: row {} want {}", str_host,
                         semrow_source.str_label, (*res_cell)->u4_row, u4_row);
            b_ok = false;
          }
          if (str_got != semrow_source.str_want) {
            std::println(std::cerr, "seq cell {} {}: got [{}] want [{}]",
                         str_host, semrow_source.str_label,
                         fn_scan_trace_esc(str_got),
                         fn_scan_trace_esc(semrow_source.str_want));
            b_ok = false;
          }
        }
        const auto res_end{cppxls::xlsx::seq_cell_next(stream_state)};
        if (!res_end || res_end->has_value()) {
          std::println(std::cerr, "seq trailing cell");
          b_ok = false;
        }
      }
    }
    if (vec_full.size() == st_rows * 2 && vec_seq.size() == st_rows * 2 &&
        vec_full != vec_seq) {
      for (std::size_t st_n{0}; st_n < vec_full.size(); ++st_n) {
        if (vec_full[st_n] != vec_seq[st_n]) {
          std::println(std::cerr,
                       "full/seq differ at {} {}: full [{}] seq [{}]",
                       st_n < st_rows ? "sst" : "inline",
                       kArrPhoneticRows[st_n % st_rows].str_label,
                       fn_scan_trace_esc(vec_full[st_n]),
                       fn_scan_trace_esc(vec_seq[st_n]));
          b_ok = false;
        }
      }
    }
  }
  {
    XlsxSpec spec_out{};
    spec_out.str_sst = "<si><t>a</t><rPh sb=\"0\" eb=\"1\"><t>b</t></si>";
    spec_out.str_sheet1 =
        "<sheetData><row r=\"1\"><c r=\"A1\" t=\"s\"><v>0</v></c></row></sheetData>";
    for (const cppxls::core::OpenMode e_mode : arr_modes) {
      const std::string_view str_mode{
          e_mode == cppxls::core::OpenMode::eFull ? "full" : "fast"};
      auto res_cur{cppxls::xlsx::open_xlsx_owned(make_xlsx(spec_out), e_mode)};
      if (res_cur ||
          res_cur.error().e_code != cppxls::core::ErrorCode::kParse) {
        const std::string_view str_code{
            res_cur ? std::string_view{"no error"}
                    : cppxls::core::error_text(res_cur.error().e_code)};
        std::println(std::cerr, "full mode {} unclosed rPh: code {}", str_mode,
                     str_code);
        b_ok = false;
      }
    }
    auto res_seq{cppxls::xlsx::seq_open_owned(make_xlsx(spec_out), {})};
    if (res_seq || res_seq.error().e_code != cppxls::core::ErrorCode::kParse) {
      const std::string_view str_code{
          res_seq ? std::string_view{"no error"}
                  : cppxls::core::error_text(res_seq.error().e_code)};
      std::println(std::cerr, "seq unclosed rPh: code {}", str_code);
      b_ok = false;
    }
  }
  return b_ok ? 0 : 1;
}

}
