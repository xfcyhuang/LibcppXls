import std;
import cppxls.core;
import cppxls.xls;
import cppxls.test.corpus;

#include "unit_cases.hpp"
#include "unit_common.hpp"

namespace cppxls::test::unit {

namespace {

auto merge_is(const cppxls::core::MergeRange& range, std::uint32_t u4_r1,
              std::uint32_t u4_r2, std::uint32_t u4_c1, std::uint32_t u4_c2)
    -> bool {
  return range.u4_r1 == u4_r1 && range.u4_r2 == u4_r2 &&
         range.u4_c1 == u4_c1 && range.u4_c2 == u4_c2;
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
  font1.e_attr = cppxls::core::FontAttr::kItalic;
  font1.u2_color = 10;
  font1.u2_bold = 0x02BC;
  font1.u1_charset = 134;
  font1.u1_family = 3;
  cppxls::xls::WriteFont font2;
  font2.str_name = "Calibri";
  font2.e_attr = static_cast<cppxls::core::FontAttr>(0x0008);
  font2.e_underline = cppxls::core::FontUnderline::kSingle;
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

  auto res_vec_file{write_ok(wb)};
  if (!res_vec_file) {
    return 1;
  }
  const std::vector<std::byte> vec_file{std::move(*res_vec_file)};
  auto res_wb2{open_wb(vec_file)};
  if (!res_wb2) {
    return 1;
  }
  const cppxls::core::Workbook wb2{std::move(*res_wb2)};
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
  const cppxls::core::Cell* p_anchor{sheet_cell(*res0, 0, 0)};
  if (p_anchor == nullptr || p_anchor->u4_rowspan != 1 ||
      p_anchor->u4_colspan != 2 ||
      cppxls::core::cell_text(wb2, *p_anchor).str_value !=
          "\xE6\xA0\x87\xE9\xA2\x98") {
    std::println("sheet0 anchor wrong");
    return 1;
  }
  const cppxls::core::Cell* p_num{sheet_cell(*res0, 0, 1)};
  if (p_num == nullptr || p_num->fp8_value != 1.5 ||
      cppxls::core::cell_text(wb2, *p_num).str_value != "1.5") {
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
  if (cppxls::core::worksheet_row_count(*res1) != 5 ||
      cppxls::core::worksheet_col_count(*res1) != 256) {
    std::println("sheet1 extent {} {}",
                 cppxls::core::worksheet_row_count(*res1),
                 cppxls::core::worksheet_col_count(*res1));
    return 1;
  }
  const auto res_fast{
      cppxls::xls::open_workbook_buffer(vec_file,
                                            cppxls::core::OpenMode::eFastRead)};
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
  auto res_vec_file{write_ok(wb)};
  if (!res_vec_file) {
    return 1;
  }
  auto res_wb2{open_wb(*res_vec_file)};
  if (!res_wb2) {
    return 1;
  }
  const cppxls::core::Workbook wb2{std::move(*res_wb2)};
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
    sheet_n.str_name =
        "S" + cppxls::test::corpus_u32_text(static_cast<std::uint32_t>(st_i));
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
  auto res_vec_small{write_ok(wb_small)};
  if (!res_vec_small) {
    return 1;
  }
  const std::vector<std::byte> vec_small{std::move(*res_vec_small)};
  auto res_wb1{open_wb(vec_small)};
  if (!res_wb1) {
    return 1;
  }
  const cppxls::core::Workbook wb1{std::move(*res_wb1)};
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
  auto res_vec_file{write_ok(wb_medium)};
  if (!res_vec_file) {
    return 1;
  }
  auto res_wb2{open_wb(*res_vec_file)};
  if (!res_wb2) {
    return 1;
  }
  const cppxls::core::Workbook wb2{std::move(*res_wb2)};
  auto res2{cppxls::xls::parse_worksheet(wb2, 0)};
  if (!res2 || res2->vec_merges.size() != 1 ||
      cppxls::core::cell_text(wb2, *sheet_cell(*res2, 0, 0)).str_value !=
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
  auto res_vec_large{write_ok(wb_large)};
  if (!res_vec_large) {
    return 1;
  }
  const std::vector<std::byte> vec_large{std::move(*res_vec_large)};
  if (vec_large.size() < 8 * 1024 * 1024) {
    std::println("large file unexpectedly small: {}", vec_large.size());
    return 1;
  }
  auto res_wb3{open_wb(vec_large)};
  if (!res_wb3) {
    return 1;
  }
  const cppxls::core::Workbook wb3{std::move(*res_wb3)};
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
  auto res_vec_file{write_ok(wb)};
  if (!res_vec_file) {
    return 1;
  }
  const std::vector<std::byte> vec_file{std::move(*res_vec_file)};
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
  auto res_wb2{open_wb(vec_file)};
  if (!res_wb2) {
    return 1;
  }
  const cppxls::core::Workbook wb2{std::move(*res_wb2)};
  auto res{cppxls::xls::parse_worksheet(wb2, 0)};
  if (!res || sheet_cell(*res, 0, 0) == nullptr ||
      cppxls::core::cell_text(wb2, *sheet_cell(*res, 0, 0)).str_value !=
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
  auto res_vec_file{write_ok(wb)};
  if (!res_vec_file) {
    return 1;
  }
  const std::vector<std::byte> vec_file{std::move(*res_vec_file)};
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
  auto res_vec_file{write_ok(wb)};
  if (!res_vec_file) {
    return 1;
  }
  auto res_wb2{open_wb(*res_vec_file)};
  if (!res_wb2) {
    return 1;
  }
  const cppxls::core::Workbook wb2{std::move(*res_wb2)};
  auto res{cppxls::xls::parse_worksheet(wb2, 0)};
  if (!res) {
    std::println("parse failed: {}", res.error().str_message);
    return 1;
  }
  const cppxls::core::Cell* p_num{sheet_cell(*res, 0, 0)};
  const cppxls::core::Cell* p_txt{sheet_cell(*res, 1, 1)};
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
  auto res_vec_file{write_ok(wb)};
  if (!res_vec_file) {
    return 1;
  }
  auto res_wb2{open_wb(*res_vec_file)};
  if (!res_wb2) {
    return 1;
  }
  const cppxls::core::Workbook wb2{std::move(*res_wb2)};
  for (std::size_t st_i{0}; st_i < 3; ++st_i) {
    const std::string str_expect{static_cast<char>('A' + st_i)};
    if (wb2.vec_sheets[st_i].str_name != str_expect) {
      std::println("sheet {} name {}", st_i, wb2.vec_sheets[st_i].str_name);
      return 1;
    }
    auto res{cppxls::xls::parse_worksheet(wb2, st_i)};
    if (!res || res->vec_merges.size() != 1 ||
        cppxls::core::cell_text(wb2, *sheet_cell(*res, 0, 0)).str_value !=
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
  auto res_vec_file{write_ok(wb)};
  if (!res_vec_file) {
    return 1;
  }
  auto res_wb2{open_wb(*res_vec_file)};
  if (!res_wb2) {
    return 1;
  }
  const cppxls::core::Workbook wb2{std::move(*res_wb2)};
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
  const cppxls::core::CellText text0{
      cppxls::core::cell_text(wb2, *sheet_cell(*res, 0, 0))};
  const cppxls::core::CellText text1{
      cppxls::core::cell_text(wb2, *sheet_cell(*res, 1, 0))};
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
  auto res_wb2{open_wb(*res_fast)};
  if (!res_wb2) {
    return 1;
  }
  const cppxls::core::Workbook wb2{std::move(*res_wb2)};
  auto res1{cppxls::xls::parse_worksheet(wb2, 0)};
  if (!res1 || res1->vec_merges.size() != 2) {
    std::println("sheet0 wrong");
    return 1;
  }
  const cppxls::core::Cell* p{sheet_cell(*res1, 0, 1)};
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

auto case_write_font_roundtrip() -> int {
  auto res_vec_file{write_ok(font_case_workbook())};
  if (!res_vec_file) {
    return 1;
  }
  const std::vector<std::byte> vec_file{std::move(*res_vec_file)};
  auto res_wb2{open_wb(vec_file)};
  if (!res_wb2) {
    return 1;
  }
  const cppxls::core::Workbook wb2{std::move(*res_wb2)};
  if (wb2.vec_fonts.size() != 3) {
    std::println("font count {}", wb2.vec_fonts.size());
    return 1;
  }
  const cppxls::core::FontInfo& f0{wb2.vec_fonts[0]};
  const cppxls::core::FontInfo& f1{wb2.vec_fonts[1]};
  const cppxls::core::FontInfo& f2{wb2.vec_fonts[2]};
  if (f0.str_name != "Arial" || f0.u2_height != 220 || f0.u2_color != 0x7FFF ||
      f0.u2_bold != 0x0190 || f0.e_attr != cppxls::core::FontAttr::kNone ||
      f0.e_underline != cppxls::core::FontUnderline::kNone ||
      f0.u1_family != 0 || f0.u1_charset != 0) {
    std::println("font0 wrong: {} {} {} {}", f0.str_name, f0.u2_height,
                 f0.u2_color, f0.u2_bold);
    return 1;
  }
  if (f1.str_name != "\xE5\xAE\x8B\xE4\xBD\x93" || f1.u2_height != 240 ||
      f1.e_attr != cppxls::core::FontAttr::kItalic || f1.u2_color != 10 ||
      f1.u2_bold != 0x02BC || f1.u1_charset != 134 || f1.u1_family != 3) {
    std::println("font1 wrong: {} {} {} {} {} {} {}", f1.str_name,
                 f1.u2_height, static_cast<std::uint16_t>(f1.e_attr),
                 f1.u2_color, f1.u2_bold,
                 f1.u1_charset, f1.u1_family);
    return 1;
  }
  if (f2.str_name != "Calibri" ||
      f2.e_attr != static_cast<cppxls::core::FontAttr>(0x0008) ||
      f2.e_underline != cppxls::core::FontUnderline::kSingle ||
      f2.u2_bold != 0x0190) {
    std::println("font2 wrong: {} {} {} {}", f2.str_name,
                 static_cast<std::uint16_t>(f2.e_attr),
                 static_cast<std::uint8_t>(f2.e_underline), f2.u2_bold);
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
  const cppxls::core::Cell* p0{sheet_cell(*res, 0, 0)};
  const cppxls::core::Cell* p1{sheet_cell(*res, 0, 1)};
  const cppxls::core::Cell* p2{sheet_cell(*res, 1, 0)};
  const cppxls::core::Cell* p3{sheet_cell(*res, 1, 1)};
  if (p0 == nullptr || p0->u2_xf != 0 || p1 == nullptr || p1->u2_xf != 1 ||
      p2 == nullptr || p2->u2_xf != 2 || p3 == nullptr || p3->u2_xf != 0) {
    std::println("cell xf wrong: {} {} {} {}", p0 ? p0->u2_xf : 999,
                 p1 ? p1->u2_xf : 999, p2 ? p2->u2_xf : 999,
                 p3 ? p3->u2_xf : 999);
    return 1;
  }
  const cppxls::core::FontInfo* pf0{cppxls::core::cell_font(wb2, *p0)};
  const cppxls::core::FontInfo* pf1{cppxls::core::cell_font(wb2, *p1)};
  const cppxls::core::FontInfo* pf2{cppxls::core::cell_font(wb2, *p2)};
  if (pf0 == nullptr || pf0->str_name != "Arial" || pf1 == nullptr ||
      pf1->str_name != "\xE5\xAE\x8B\xE4\xBD\x93" || pf1->u2_bold != 0x02BC ||
      pf2 == nullptr || pf2->str_name != "Calibri" ||
      pf2->e_underline != cppxls::core::FontUnderline::kSingle) {
    std::println("cell_font wrong: {} {} {}",
                 pf0 ? pf0->str_name : "?", pf1 ? pf1->str_name : "?",
                 pf2 ? pf2->str_name : "?");
    return 1;
  }
  const auto res_fast{
      cppxls::xls::open_workbook_buffer(vec_file,
                                            cppxls::core::OpenMode::eFastRead)};
  if (!res_fast) {
    std::println("fast open failed: {}", res_fast.error().str_message);
    return 1;
  }
  auto res_fast_ws{cppxls::xls::parse_worksheet(*res_fast, 0)};
  if (!res_fast_ws) {
    std::println("parse failed: {}", res_fast_ws.error().str_message);
    return 1;
  }
  const cppxls::core::Cell* pf_cell{sheet_cell(*res_fast_ws, 0, 1)};
  if (pf_cell == nullptr ||
      cppxls::core::cell_font(*res_fast, *pf_cell) != nullptr) {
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
  auto res_vec_file{write_ok(wb)};
  if (!res_vec_file) {
    return 1;
  }
  const std::vector<std::byte> vec_file{std::move(*res_vec_file)};
  auto res_wb2{open_wb(vec_file)};
  if (!res_wb2) {
    return 1;
  }
  const cppxls::core::Workbook wb2{std::move(*res_wb2)};
  if (wb2.vec_fonts.size() != 1 || wb2.vec_fonts[0].str_name != "Arial" ||
      wb2.vec_fonts[0].u2_height != 200 || wb2.vec_fonts[0].u2_bold != 0x0190 ||
      wb2.vec_fonts[0].u1_charset != 1) {
    std::println("default font wrong: {}",
                 wb2.vec_fonts.empty() ? "?" : wb2.vec_fonts[0].str_name);
    return 1;
  }
  auto res{cppxls::xls::parse_worksheet(wb2, 0)};
  if (!res) {
    std::println("parse failed: {}", res.error().str_message);
    return 1;
  }
  const cppxls::core::Cell* p{sheet_cell(*res, 0, 0)};
  if (p == nullptr || p->u2_xf != 0x000F) {
    std::println("default cell xf wrong: {}",
                 p ? p->u2_xf : 999);
    return 1;
  }
  const cppxls::core::FontInfo* pf{cppxls::core::cell_font(wb2, *p)};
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
    font.str_name =
        "F" + cppxls::test::corpus_u32_text(static_cast<std::uint32_t>(st_i));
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
  auto res_wb2{open_wb(*res)};
  if (!res_wb2) {
    return 1;
  }
  const cppxls::core::Workbook wb2{std::move(*res_wb2)};
  if (wb2.vec_fonts.size() != 3 || wb2.vec_xfs.size() != 16) {
    std::println("fast clamp fonts {} xfs {}", wb2.vec_fonts.size(),
                 wb2.vec_xfs.size());
    return 1;
  }
  auto res_ws{cppxls::xls::parse_worksheet(wb2, 0)};
  if (!res_ws) {
    std::println("parse failed: {}", res_ws.error().str_message);
    return 1;
  }
  const cppxls::core::Cell* p{sheet_cell(*res_ws, 2, 0)};
  if (p == nullptr || p->u2_xf != 2) {
    std::println("fast clamp xf wrong: {}", p ? p->u2_xf : 999);
    return 1;
  }
  const cppxls::core::FontInfo* pf{cppxls::core::cell_font(wb2, *p)};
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
    font.str_name =
        "F" + cppxls::test::corpus_u32_text(static_cast<std::uint32_t>(st_i));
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
  auto res_vec_file{write_ok(wb)};
  if (!res_vec_file) {
    return 1;
  }
  const std::vector<std::byte> vec_file{std::move(*res_vec_file)};
  auto res_wb2{open_wb(vec_file)};
  if (!res_wb2) {
    return 1;
  }
  const cppxls::core::Workbook wb2{std::move(*res_wb2)};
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
  if (!res) {
    std::println("parse failed: {}", res.error().str_message);
    return 1;
  }
  const cppxls::core::Cell* p17{sheet_cell(*res, 0, 0)};
  const cppxls::core::Cell* p19{sheet_cell(*res, 0, 1)};
  if (p17 == nullptr || p17->u2_xf != 17 || p19 == nullptr ||
      p19->u2_xf != 19) {
    std::println("many font cell xf wrong: {} {}",
                 p17 ? p17->u2_xf : 999, p19 ? p19->u2_xf : 999);
    return 1;
  }
  const cppxls::core::FontInfo* pf17{cppxls::core::cell_font(wb2, *p17)};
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
  auto res_wb2{open_wb(*res_fast)};
  if (!res_wb2) {
    return 1;
  }
  const cppxls::core::Workbook wb2{std::move(*res_wb2)};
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

auto case_write_row_limit() -> int {
  const auto fn_cell_wb{
      [](std::uint32_t u4_row, std::uint32_t u4_kinds)
          -> cppxls::xls::WriteWorkbook {
    cppxls::xls::WriteWorkbook wb{};
    cppxls::xls::WriteSheet sheet{};
    sheet.str_name = "S";
    if ((u4_kinds & 1U) != 0) {
      sheet.vec_cells.push_back(cppxls::xls::WriteCell{
          .u4_row = u4_row, .u4_col = 0, .fp8_value = 1.0});
    }
    if ((u4_kinds & 2U) != 0) {
      sheet.vec_cells.push_back(cppxls::xls::WriteCell{
          .u4_row = u4_row, .u4_col = 1, .opt_str = std::string{"x"}});
    }
    if ((u4_kinds & 4U) != 0) {
      sheet.vec_cells.push_back(cppxls::xls::WriteCell{
          .u4_row = u4_row, .u4_col = 2,
          .opt_formula = std::string{"=1+1"}, .fp8_value = 2.0});
    }
    wb.vec_sheets = {std::move(sheet)};
    return wb;
  }};
  const auto fn_merge_wb{
      [](std::uint32_t u4_r1, std::uint32_t u4_r2)
          -> cppxls::xls::WriteWorkbook {
    cppxls::xls::WriteWorkbook wb{};
    cppxls::xls::WriteSheet sheet{};
    sheet.str_name = "S";
    sheet.vec_merges = {cppxls::core::MergeRange{u4_r1, u4_r2, 0, 1}};
    wb.vec_sheets = {std::move(sheet)};
    return wb;
  }};
  constexpr std::array<std::string_view, 2> karr_mode_names{"full", "fast"};
  std::vector<std::byte> vec_full{};
  std::vector<std::byte> vec_fast{};
  for (std::size_t st_m{0}; st_m < karr_mode_names.size(); ++st_m) {
    const cppxls::xls::SaveMode e_mode{
        st_m == 0 ? cppxls::xls::SaveMode::eFull
                  : cppxls::xls::SaveMode::eFastWrite};
    const std::string_view str_mode{karr_mode_names[st_m]};
    const auto fn_rejects{[&](const cppxls::xls::WriteWorkbook& wb,
                              std::string_view str_what) -> bool {
      const auto res{cppxls::xls::write_workbook_bytes(wb, e_mode)};
      if (res || res.error().u1_code != cppxls::core::ErrorCode::kInvalid) {
        std::println("mode {}: {} accepted (code {})", str_mode, str_what,
                     res ? std::string{"ok"}
                         : std::string{cppxls::core::error_text(
                               res.error().u1_code)});
        return false;
      }
      return true;
    }};
    const auto res_cells{
        cppxls::xls::write_workbook_bytes(fn_cell_wb(65535, 7), e_mode)};
    if (!res_cells) {
      std::println("mode {}: row 65535 rejected: {}", str_mode,
                   res_cells.error().str_message);
      return 1;
    }
    auto res_wb_cells{open_wb(*res_cells)};
    if (!res_wb_cells) {
      return 1;
    }
    const cppxls::core::Workbook wb_cells{std::move(*res_wb_cells)};
    auto res_ws{cppxls::xls::parse_worksheet(wb_cells, 0)};
    if (!res_ws) {
      std::println("mode {}: row 65535 parse failed: {}", str_mode,
                   res_ws.error().str_message);
      return 1;
    }
    const cppxls::core::Cell* p_num{sheet_cell(*res_ws, 65535, 0)};
    const cppxls::core::Cell* p_str{sheet_cell(*res_ws, 65535, 1)};
    const cppxls::core::Cell* p_fn{sheet_cell(*res_ws, 65535, 2)};
    if (p_num == nullptr || p_num->fp8_value != 1.0 || p_str == nullptr ||
        p_fn == nullptr || !p_fn->opt_formula ||
        cppxls::core::cell_text(wb_cells, *p_str).str_value != "x" ||
        cppxls::core::worksheet_row_count(*res_ws) != 65536) {
      std::println("mode {}: row 65535 roundtrip wrong", str_mode);
      return 1;
    }
    const auto res_merge{
        cppxls::xls::write_workbook_bytes(fn_merge_wb(65535, 65535), e_mode)};
    if (!res_merge) {
      std::println("mode {}: merge row 65535 rejected: {}", str_mode,
                   res_merge.error().str_message);
      return 1;
    }
    auto res_wb_merge{open_wb(*res_merge)};
    if (!res_wb_merge) {
      return 1;
    }
    const cppxls::core::Workbook wb_merge{std::move(*res_wb_merge)};
    auto res_mws{cppxls::xls::parse_worksheet(wb_merge, 0)};
    if (!res_mws || res_mws->vec_merges.size() != 1 ||
        !merge_is(res_mws->vec_merges[0], 65535, 65535, 0, 1)) {
      std::println("mode {}: merge row 65535 roundtrip wrong", str_mode);
      return 1;
    }
    for (const std::uint32_t ku4_row : {65536U, 65537U, 65541U, 0xFFFFFFFFU}) {
      const std::string str_what{std::format("cell row {}", ku4_row)};
      if (!fn_rejects(fn_cell_wb(ku4_row, 7), str_what)) {
        return 1;
      }
    }
    for (const std::uint32_t ku4_kinds : {1U, 2U, 4U}) {
      const std::string str_what{
          std::format("cell kinds {} row 65536", ku4_kinds)};
      if (!fn_rejects(fn_cell_wb(65536, ku4_kinds), str_what)) {
        return 1;
      }
    }
    if (!fn_rejects(fn_merge_wb(65536, 65536), "merge rows 65536") ||
        !fn_rejects(fn_merge_wb(65535, 65536), "merge r2 65536") ||
        !fn_rejects(fn_merge_wb(0, 65536), "merge r2 65536 from 0") ||
        !fn_rejects(fn_merge_wb(65536, 70000), "merge rows past limit") ||
        !fn_rejects(fn_merge_wb(0xFFFFFFFFU, 0xFFFFFFFFU), "merge rows max")) {
      return 1;
    }
    if (st_m == 0) {
      cppxls::xls::WriteWorkbook wb_unsorted{fn_cell_wb(65536, 7)};
      cppxls::xls::WriteSheet& sheet{wb_unsorted.vec_sheets[0]};
      sheet.vec_cells.insert(sheet.vec_cells.begin(),
                             cppxls::xls::WriteCell{.u4_row = 1, .u4_col = 5,
                                                     .fp8_value = 5.0});
      sheet.vec_cells.push_back(
          cppxls::xls::WriteCell{.u4_row = 0, .u4_col = 5, .fp8_value = 6.0});
      if (!fn_rejects(wb_unsorted, "unsorted cells row 65536")) {
        return 1;
      }
      vec_full = *res_cells;
    } else {
      vec_fast = *res_cells;
    }
  }
  if (vec_full != vec_fast) {
    std::println("row 65535 full bytes differ from fast: {} vs {}",
                 vec_full.size(), vec_fast.size());
    return 1;
  }
  return 0;
}

auto case_write_utf8_gates() -> int {
  constexpr std::array<std::string_view, 11> karr_bad{
      "\x80",             "\xC0\xAF",     "\xC1\xBF",     "\xE0\x80\xAF",
      "\xED\xA0\x80",     "\xF0\x80\x80\xAF", "\xF4\x90\x80\x80",
      "\xF5\x80\x80\x80", "\xFE",         "\xFF",         "ok\xE4\xB8"};
  constexpr std::array<std::string_view, 13> karr_good{
      "a\x7Fz",           "\xC2\x80",     "\xC2\xA9",     "\xDF\xBF",
      "\xE0\xA0\x80",     "\xE4\xB8\xAD\xE6\x96\x87",     "\xED\x9F\xBF",
      "\xEF\xBF\xBD",     "\xEF\xBF\xBF", "\xF0\x90\x80\x80",
      "\xF0\x9F\x98\x80", "\xF4\x8F\xBF\xBF",             "tab\tlf\ncr\r"};
  constexpr std::array<std::string_view, 2> karr_mode_names{"full", "fast"};
  const auto fn_plain{[]() -> cppxls::xls::WriteWorkbook {
    cppxls::xls::WriteWorkbook wb{};
    cppxls::xls::WriteSheet sheet{};
    sheet.str_name = "S";
    sheet.vec_cells = {cppxls::xls::WriteCell{.u4_row = 0, .u4_col = 0,
                                               .fp8_value = 1.0}};
    wb.vec_sheets = {std::move(sheet)};
    return wb;
  }};
  const auto fn_bad{
      [](const auto& res, std::string_view str_what, std::size_t st_sample,
         std::string_view str_mode) -> bool {
    if (res || res.error().u1_code != cppxls::core::ErrorCode::kInvalid) {
      std::println("mode {}: {} sample {} accepted (code {})", str_mode,
                   str_what, st_sample,
                   res ? std::string{"ok"}
                       : std::string{cppxls::core::error_text(
                             res.error().u1_code)});
      return false;
    }
    return true;
  }};
  const cppxls::xls::WriteWorkbook wb_plain{fn_plain()};
  for (std::size_t st_bad{0}; st_bad < karr_bad.size(); ++st_bad) {
    const std::string str_bad{karr_bad[st_bad]};
    for (std::size_t st_m{0}; st_m < karr_mode_names.size(); ++st_m) {
      const cppxls::xls::SaveMode e_mode{
          st_m == 0 ? cppxls::xls::SaveMode::eFull
                    : cppxls::xls::SaveMode::eFastWrite};
      const std::string_view str_mode{karr_mode_names[st_m]};
      cppxls::xls::WriteWorkbook wb_name{fn_plain()};
      wb_name.vec_sheets[0].str_name = "A" + str_bad + "B";
      if (!fn_bad(cppxls::xls::write_workbook_bytes(wb_name, e_mode),
                  "sheet name", st_bad, str_mode)) {
        return 1;
      }
      cppxls::xls::WriteWorkbook wb_font{fn_plain()};
      cppxls::xls::WriteFont font_ok{};
      font_ok.str_name = "Arial";
      cppxls::xls::WriteFont font_bad{};
      font_bad.str_name = "F" + str_bad;
      wb_font.vec_fonts = {std::move(font_ok), std::move(font_bad)};
      if (!fn_bad(cppxls::xls::write_workbook_bytes(wb_font, e_mode),
                  "font name", st_bad, str_mode)) {
        return 1;
      }
      cppxls::xls::WriteWorkbook wb_text{fn_plain()};
      wb_text.vec_sheets[0].vec_cells[0].opt_str = "a" + str_bad + "b";
      if (!fn_bad(cppxls::xls::write_workbook_bytes(wb_text, e_mode),
                  "cell text", st_bad, str_mode)) {
        return 1;
      }
      if (!fn_bad(cppxls::xls::write_workbook_bytes(wb_plain, e_mode, str_bad),
                  "password", st_bad, str_mode)) {
        return 1;
      }
    }
    if (!fn_bad(cppxls::xls::write_workbook_bytes(wb_plain, str_bad),
                "password bytes overload", st_bad, "full")) {
      return 1;
    }
    const std::filesystem::path pth{"xls_utf8_pw.tmp"};
    if (!fn_bad(cppxls::xls::write_workbook_file(pth, wb_plain, str_bad),
                "password file overload", st_bad, "full")) {
      return 1;
    }
    if (std::filesystem::exists(pth)) {
      std::println("sample {}: rejected password still wrote a file", st_bad);
      return 1;
    }
  }
  for (std::size_t st_good{0}; st_good < karr_good.size(); ++st_good) {
    const std::string_view kstr_good{karr_good[st_good]};
    for (std::size_t st_m{0}; st_m < karr_mode_names.size(); ++st_m) {
      const cppxls::xls::SaveMode e_mode{
          st_m == 0 ? cppxls::xls::SaveMode::eFull
                    : cppxls::xls::SaveMode::eFastWrite};
      const std::string_view str_mode{karr_mode_names[st_m]};
      cppxls::xls::WriteWorkbook wb{fn_plain()};
      cppxls::xls::WriteFont font{};
      font.str_name = std::string{kstr_good};
      wb.vec_fonts = {std::move(font)};
      wb.vec_sheets[0].str_name = std::string{kstr_good};
      wb.vec_sheets[0].vec_cells[0].opt_str = std::string{kstr_good};
      const auto res{cppxls::xls::write_workbook_bytes(wb, e_mode)};
      if (!res) {
        std::println("mode {}: good sample {} rejected: {}", str_mode, st_good,
                     res.error().str_message);
        return 1;
      }
      auto res_wb2{open_wb(*res)};
      if (!res_wb2) {
        return 1;
      }
      const cppxls::core::Workbook wb2{std::move(*res_wb2)};
      auto res_ws{cppxls::xls::parse_worksheet(wb2, 0)};
      const cppxls::core::Cell* p_text{
          res_ws ? sheet_cell(*res_ws, 0, 0) : nullptr};
      if (wb2.vec_sheets[0].str_name != kstr_good ||
          wb2.vec_fonts.size() != 1 ||
          wb2.vec_fonts[0].str_name != kstr_good || p_text == nullptr ||
          cppxls::core::cell_text(wb2, *p_text).str_value != kstr_good) {
        std::println("mode {}: good sample {} roundtrip wrong", str_mode,
                     st_good);
        return 1;
      }
      const auto res_enc{
          cppxls::xls::write_workbook_bytes(wb, e_mode, kstr_good)};
      if (!res_enc) {
        std::println("mode {}: good password {} rejected: {}", str_mode,
                     st_good, res_enc.error().str_message);
        return 1;
      }
      const auto res_open{cppxls::xls::open_workbook_buffer(
          *res_enc, cppxls::core::OpenMode::eFull, kstr_good)};
      if (!res_open) {
        std::println("mode {}: good password {} reopen failed: {}", str_mode,
                     st_good, res_open.error().str_message);
        return 1;
      }
    }
  }
  return 0;
}

auto case_write_sheet_name_case_dup() -> int {
  const auto fn_wb{[](std::string str_a, std::string str_b)
                       -> cppxls::xls::WriteWorkbook {
    cppxls::xls::WriteWorkbook wb{};
    cppxls::xls::WriteSheet sheet_a{};
    sheet_a.str_name = std::move(str_a);
    cppxls::xls::WriteSheet sheet_b{};
    sheet_b.str_name = std::move(str_b);
    wb.vec_sheets = {std::move(sheet_a), std::move(sheet_b)};
    return wb;
  }};
  constexpr std::array<std::pair<std::string_view, std::string_view>, 4>
      karr_dup{{{"S", "s"}, {"Data", "DATA"}, {"a1", "A1"},
                {"Sheet1", "sHEET1"}}};
  for (const auto& [kstr_a, kstr_b] : karr_dup) {
    const auto res{cppxls::xls::write_workbook_bytes(
        fn_wb(std::string{kstr_a}, std::string{kstr_b}))};
    if (res || res.error().u1_code != cppxls::core::ErrorCode::kInvalid) {
      std::println("case-duplicate names [{}] [{}] accepted (code {})", kstr_a,
                   kstr_b,
                   res ? std::string{"ok"}
                       : std::string{cppxls::core::error_text(
                             res.error().u1_code)});
      return 1;
    }
  }
  constexpr std::array<std::pair<std::string_view, std::string_view>, 4>
      karr_distinct{{{"S", "T"}, {"S", "s2"}, {"Report2024", "Report2025"},
                     {" S", "s "}}};
  for (const auto& [kstr_a, kstr_b] : karr_distinct) {
    const auto res{cppxls::xls::write_workbook_bytes(
        fn_wb(std::string{kstr_a}, std::string{kstr_b}))};
    if (!res) {
      std::println("distinct names [{}] [{}] rejected: {}", kstr_a, kstr_b,
                   res.error().str_message);
      return 1;
    }
  }
  const auto res_fast{cppxls::xls::write_workbook_bytes(
      fn_wb("S", "s"), cppxls::xls::SaveMode::eFastWrite)};
  if (!res_fast) {
    std::println("fast mode rejected case-duplicate names: {}",
                 res_fast.error().str_message);
    return 1;
  }
  auto res_wb_fast{open_wb(*res_fast)};
  if (!res_wb_fast) {
    return 1;
  }
  const cppxls::core::Workbook wb_fast{std::move(*res_wb_fast)};
  if (wb_fast.vec_sheets.size() != 2 ||
      wb_fast.vec_sheets[0].str_name != "S" ||
      wb_fast.vec_sheets[1].str_name != "s") {
    std::println("fast mode case-duplicate names roundtrip wrong: {}",
                 wb_fast.vec_sheets.size());
    return 1;
  }
  return 0;
}

auto case_write_font_empty_index() -> int {
  const auto fn_wb{[](std::uint16_t u2_font) -> cppxls::xls::WriteWorkbook {
    cppxls::xls::WriteWorkbook wb{};
    cppxls::xls::WriteSheet sheet{};
    sheet.str_name = "S";
    sheet.vec_cells = {cppxls::xls::WriteCell{
        .u4_row = 0, .u4_col = 0, .u2_font = u2_font,
        .opt_str = std::string{"x"}}};
    wb.vec_sheets = {std::move(sheet)};
    return wb;
  }};
  for (const std::uint16_t ku2_font :
       {std::uint16_t{1}, std::uint16_t{7}, std::uint16_t{4095}}) {
    const auto res{cppxls::xls::write_workbook_bytes(fn_wb(ku2_font))};
    if (res || res.error().u1_code != cppxls::core::ErrorCode::kInvalid) {
      std::println("empty font table accepted index {} (code {})", ku2_font,
                   res ? std::string{"ok"}
                       : std::string{cppxls::core::error_text(
                             res.error().u1_code)});
      return 1;
    }
  }
  const auto fn_cell_xf{[](const cppxls::xls::WriteWorkbook& wb_in,
                           cppxls::xls::SaveMode e_mode) -> std::uint16_t {
    const auto res{cppxls::xls::write_workbook_bytes(wb_in, e_mode)};
    if (!res) {
      std::println("write failed: {}", res.error().str_message);
      return 0xFFFF;
    }
    auto res_wb2{open_wb(*res)};
    if (!res_wb2) {
      return 0xFFFF;
    }
    const cppxls::core::Workbook wb2{std::move(*res_wb2)};
    auto res_ws{cppxls::xls::parse_worksheet(wb2, 0)};
    const cppxls::core::Cell* p{res_ws ? sheet_cell(*res_ws, 0, 0) : nullptr};
    return p == nullptr ? 0xFFFE : p->u2_xf;
  }};
  const auto res_zero{cppxls::xls::write_workbook_bytes(fn_wb(0))};
  if (!res_zero) {
    std::println("empty font table rejected index 0: {}",
                 res_zero.error().str_message);
    return 1;
  }
  auto res_wb_zero{open_wb(*res_zero)};
  if (!res_wb_zero) {
    return 1;
  }
  const cppxls::core::Workbook wb_zero{std::move(*res_wb_zero)};
  if (wb_zero.vec_fonts.size() != 1 ||
      wb_zero.vec_fonts[0].str_name != "Arial" ||
      fn_cell_xf(fn_wb(0), cppxls::xls::SaveMode::eFull) != 0x000F) {
    std::println("index 0 with empty font table wrong: fonts {} xf {}",
                 wb_zero.vec_fonts.size(),
                 fn_cell_xf(fn_wb(0), cppxls::xls::SaveMode::eFull));
    return 1;
  }
  if (fn_cell_xf(fn_wb(7), cppxls::xls::SaveMode::eFastWrite) != 0x000F) {
    std::println("fast mode empty font table index 7 not default xf");
    return 1;
  }
  cppxls::xls::WriteWorkbook wb_last{fn_wb(1)};
  cppxls::xls::WriteFont font_a{};
  font_a.str_name = "Arial";
  cppxls::xls::WriteFont font_b{};
  font_b.str_name = "Calibri";
  wb_last.vec_fonts = {std::move(font_a), std::move(font_b)};
  if (fn_cell_xf(wb_last, cppxls::xls::SaveMode::eFull) != 1) {
    std::println("last font index rejected for non-empty table");
    return 1;
  }
  cppxls::xls::WriteWorkbook wb_past{wb_last};
  wb_past.vec_sheets[0].vec_cells[0].u2_font = 2;
  const auto res_past{
      cppxls::xls::write_workbook_bytes(wb_past, cppxls::xls::SaveMode::eFull)};
  if (res_past ||
      res_past.error().u1_code != cppxls::core::ErrorCode::kInvalid) {
    std::println("non-empty font table accepted index past end");
    return 1;
  }
  return 0;
}

auto case_write_col_limit() -> int {
  const auto fn_cell_wb{
      [](std::uint32_t u4_col, std::uint32_t u4_kinds)
          -> cppxls::xls::WriteWorkbook {
    cppxls::xls::WriteWorkbook wb{};
    cppxls::xls::WriteSheet sheet{};
    sheet.str_name = "S";
    if ((u4_kinds & 1U) != 0) {
      sheet.vec_cells.push_back(cppxls::xls::WriteCell{
          .u4_row = 0, .u4_col = u4_col, .fp8_value = 1.0});
    }
    if ((u4_kinds & 2U) != 0) {
      sheet.vec_cells.push_back(cppxls::xls::WriteCell{
          .u4_row = 1, .u4_col = u4_col, .opt_str = std::string{"x"}});
    }
    if ((u4_kinds & 4U) != 0) {
      sheet.vec_cells.push_back(cppxls::xls::WriteCell{
          .u4_row = 2, .u4_col = u4_col,
          .opt_formula = std::string{"=1+1"}, .fp8_value = 2.0});
    }
    wb.vec_sheets = {std::move(sheet)};
    return wb;
  }};
  const auto fn_merge_wb{
      [](std::uint32_t u4_c1, std::uint32_t u4_c2)
          -> cppxls::xls::WriteWorkbook {
    cppxls::xls::WriteWorkbook wb{};
    cppxls::xls::WriteSheet sheet{};
    sheet.str_name = "S";
    sheet.vec_merges = {cppxls::core::MergeRange{0, 0, u4_c1, u4_c2}};
    wb.vec_sheets = {std::move(sheet)};
    return wb;
  }};
  constexpr std::array<std::string_view, 2> karr_mode_names{"full", "fast"};
  std::vector<std::byte> vec_full{};
  std::vector<std::byte> vec_fast{};
  for (std::size_t st_m{0}; st_m < karr_mode_names.size(); ++st_m) {
    const cppxls::xls::SaveMode e_mode{
        st_m == 0 ? cppxls::xls::SaveMode::eFull
                  : cppxls::xls::SaveMode::eFastWrite};
    const std::string_view str_mode{karr_mode_names[st_m]};
    const auto fn_rejects{[&](const cppxls::xls::WriteWorkbook& wb,
                              std::string_view str_what) -> bool {
      const auto res{cppxls::xls::write_workbook_bytes(wb, e_mode)};
      if (res || res.error().u1_code != cppxls::core::ErrorCode::kInvalid) {
        std::println("mode {}: {} accepted (code {})", str_mode, str_what,
                     res ? std::string{"ok"}
                         : std::string{cppxls::core::error_text(
                               res.error().u1_code)});
        return false;
      }
      return true;
    }};
    const auto res_cells{
        cppxls::xls::write_workbook_bytes(fn_cell_wb(255, 7), e_mode)};
    if (!res_cells) {
      std::println("mode {}: column 255 rejected: {}", str_mode,
                   res_cells.error().str_message);
      return 1;
    }
    auto res_wb_cells{open_wb(*res_cells)};
    if (!res_wb_cells) {
      return 1;
    }
    const cppxls::core::Workbook wb_cells{std::move(*res_wb_cells)};
    auto res_ws{cppxls::xls::parse_worksheet(wb_cells, 0)};
    const cppxls::core::Cell* p_num{
        res_ws ? sheet_cell(*res_ws, 0, 255) : nullptr};
    const cppxls::core::Cell* p_str{
        res_ws ? sheet_cell(*res_ws, 1, 255) : nullptr};
    const cppxls::core::Cell* p_fn{
        res_ws ? sheet_cell(*res_ws, 2, 255) : nullptr};
    if (p_num == nullptr || p_num->fp8_value != 1.0 || p_str == nullptr ||
        p_fn == nullptr || !p_fn->opt_formula ||
        cppxls::core::cell_text(wb_cells, *p_str).str_value != "x" ||
        cppxls::core::worksheet_col_count(*res_ws) != 256) {
      std::println("mode {}: column 255 roundtrip wrong", str_mode);
      return 1;
    }
    const auto res_merge{
        cppxls::xls::write_workbook_bytes(fn_merge_wb(255, 255), e_mode)};
    if (!res_merge) {
      std::println("mode {}: merge column 255 rejected: {}", str_mode,
                   res_merge.error().str_message);
      return 1;
    }
    auto res_wb_merge{open_wb(*res_merge)};
    if (!res_wb_merge) {
      return 1;
    }
    const cppxls::core::Workbook wb_merge{std::move(*res_wb_merge)};
    auto res_mws{cppxls::xls::parse_worksheet(wb_merge, 0)};
    if (!res_mws || res_mws->vec_merges.size() != 1 ||
        !merge_is(res_mws->vec_merges[0], 0, 0, 255, 255)) {
      std::println("mode {}: merge column 255 roundtrip wrong", str_mode);
      return 1;
    }
    for (const std::uint32_t ku4_col : {256U, 257U, 65536U, 0xFFFFFFFFU}) {
      const std::string str_what{std::format("cell column {}", ku4_col)};
      if (!fn_rejects(fn_cell_wb(ku4_col, 7), str_what)) {
        return 1;
      }
    }
    for (const std::uint32_t ku4_kinds : {1U, 2U, 4U}) {
      const std::string str_what{
          std::format("cell kinds {} column 256", ku4_kinds)};
      if (!fn_rejects(fn_cell_wb(256, ku4_kinds), str_what)) {
        return 1;
      }
    }
    if (!fn_rejects(fn_merge_wb(0, 256), "merge c2 256") ||
        !fn_rejects(fn_merge_wb(256, 256), "merge columns 256") ||
        !fn_rejects(fn_merge_wb(255, 256), "merge c1 255 c2 256") ||
        !fn_rejects(fn_merge_wb(256, 300), "merge columns past limit") ||
        !fn_rejects(fn_merge_wb(300, 256), "merge c1 past c2") ||
        !fn_rejects(fn_merge_wb(0xFFFFFFFFU, 0xFFFFFFFFU),
                    "merge columns max")) {
      return 1;
    }
    if (st_m == 0) {
      cppxls::xls::WriteWorkbook wb_unsorted{fn_cell_wb(256, 7)};
      cppxls::xls::WriteSheet& sheet{wb_unsorted.vec_sheets[0]};
      sheet.vec_cells.push_back(
          cppxls::xls::WriteCell{.u4_row = 3, .u4_col = 5, .fp8_value = 6.0});
      sheet.vec_cells.insert(sheet.vec_cells.begin(),
                             cppxls::xls::WriteCell{.u4_row = 4, .u4_col = 5,
                                                     .fp8_value = 5.0});
      if (!fn_rejects(wb_unsorted, "unsorted cells column 256")) {
        return 1;
      }
      vec_full = *res_cells;
    } else {
      vec_fast = *res_cells;
    }
  }
  if (vec_full != vec_fast) {
    std::println("column 255 full bytes differ from fast: {} vs {}",
                 vec_full.size(), vec_fast.size());
    return 1;
  }
  return 0;
}

}
