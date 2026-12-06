module cppxls.xls;

import std;
import cppxls.core;
import cppxls.formula;
import cppxls.ole;

namespace cppxls::xls {

namespace {

using core::OutBytes;

constexpr std::uint16_t ku2_max_col = 255;
constexpr std::uint16_t ku2_max_row = 65535;
constexpr std::size_t kst_merge_per_rec = 1027;
constexpr std::size_t kst_merge_count_max = 4096;
constexpr std::size_t kst_label_body_max = 8224;
constexpr std::size_t kst_label_chars_max = (kst_label_body_max - 9) / 2;
constexpr std::size_t kst_name_units_max = 31;
constexpr std::size_t kst_sheet_count_max = 255;
constexpr std::string_view kstr_name_bad = ":\\/?*[]";
constexpr std::size_t kst_xf_floor = 16;
constexpr std::size_t kst_font_name_units_max = 255;
constexpr std::size_t kst_font_count_max = 4096;
constexpr std::uint16_t ku2_default_xf = 0x000F;
constexpr std::size_t kst_plypos_max =
    static_cast<std::size_t>(0xFFFFFFFFUL);

constexpr std::uint16_t ku2_rec_eof = 0x000A;
constexpr std::uint16_t ku2_rec_window1 = 0x003D;
constexpr std::uint16_t ku2_rec_font = 0x0031;
constexpr std::uint16_t ku2_rec_boundsheet = 0x0085;
constexpr std::uint16_t ku2_rec_mergedcells = 0x00E5;
constexpr std::uint16_t ku2_rec_xf = 0x00E0;
constexpr std::uint16_t ku2_rec_dimensions = 0x0200;
constexpr std::uint16_t ku2_rec_row = 0x0208;
constexpr std::uint16_t ku2_rec_number = 0x0203;
constexpr std::uint16_t ku2_rec_formula = 0x0006;
constexpr std::uint16_t ku2_rec_label = 0x0204;
constexpr std::uint16_t ku2_rec_window2 = 0x023E;
constexpr std::uint16_t ku2_rec_bof = 0x0809;
constexpr std::size_t kst_rec_body_max = 8224;
constexpr std::size_t kst_formula_header = 22;

auto rec(std::uint16_t u2_id, std::vector<std::byte> vec_body)
    -> std::vector<std::byte> {
  OutBytes out;
  core::u2_put(out, u2_id);
  core::u2_put(out, static_cast<std::uint16_t>(vec_body.size()));
  core::bytes_put(out, vec_body);
  return std::move(out.vec);
}

auto bof_rec(std::uint16_t u2_substream) -> std::vector<std::byte> {
  OutBytes body;
  core::u2_put(body, 0x0600);
  core::u2_put(body, u2_substream);
  return rec(ku2_rec_bof, std::move(body.vec));
}

auto same_coords(const WriteCell* p_a, const WriteCell* p_b) -> bool {
  return p_a->u4_row == p_b->u4_row && p_a->u4_col == p_b->u4_col;
}

auto default_font() -> WriteFont {
  WriteFont font;
  font.str_name = "Arial";
  font.u2_height = 200;
  font.u2_bold = 0x0190;
  font.u1_charset = 1;
  return font;
}

auto font_rec(const WriteFont& font) -> core::Result<std::vector<std::byte>> {
  const std::u16string str16{core::encode_utf16(font.str_name)};
  if (str16.size() > kst_font_name_units_max) {
    return core::fail(core::ErrorCode::kInvalid, "font name too long");
  }
  OutBytes body;
  core::u2_put(body, font.u2_height);
  core::u2_put(body, static_cast<std::uint16_t>(font.e_attr));
  core::u2_put(body, font.u2_color);
  core::u2_put(body, font.u2_bold);
  core::u2_put(body, static_cast<std::uint16_t>(font.e_escapement));
  core::u1_put(body, static_cast<std::uint8_t>(font.e_underline));
  core::u1_put(body, font.u1_family);
  core::u1_put(body, font.u1_charset);
  core::u1_put(body, 0);
  core::u1_put(body, static_cast<std::uint8_t>(str16.size()));
  core::u1_put(body, 0x01);
  core::u16s_put(body, str16);
  return rec(ku2_rec_font, std::move(body.vec));
}

auto font_rec_size(const WriteFont& font) -> std::size_t {
  return 20 + core::encode_utf16(font.str_name).size() * 2;
}

auto xf_count(const WriteWorkbook& wb) -> std::size_t {
  return std::max(kst_xf_floor, wb.vec_fonts.size());
}

struct SheetDims {
  bool b_any{false};
  std::uint16_t u2_row_first{0};
  std::uint16_t u2_row_last{0};
  std::uint16_t u2_col_first{0};
  std::uint16_t u2_col_last{0};
};

auto fn_cell_xf(const WriteCell& cell, std::size_t st_fonts)
    -> std::uint16_t {
  if (st_fonts == 0) {
    return ku2_default_xf;
  }
  return cell.u2_font < st_fonts
             ? cell.u2_font
             : static_cast<std::uint16_t>(st_fonts - 1);
}

auto fn_dims_expand(SheetDims& dims, std::uint32_t u4_row,
                    std::uint32_t u4_col) -> void {
  const std::uint16_t ku2_row{static_cast<std::uint16_t>(u4_row)};
  const std::uint16_t ku2_col{static_cast<std::uint16_t>(u4_col)};
  if (!dims.b_any) {
    dims.u2_row_first = ku2_row;
    dims.u2_row_last = ku2_row;
    dims.u2_col_first = ku2_col;
    dims.u2_col_last = ku2_col;
    dims.b_any = true;
    return;
  }
  dims.u2_row_first = std::min(dims.u2_row_first, ku2_row);
  dims.u2_row_last = std::max(dims.u2_row_last, ku2_row);
  dims.u2_col_first = std::min(dims.u2_col_first, ku2_col);
  dims.u2_col_last = std::max(dims.u2_col_last, ku2_col);
}

[[nodiscard]] auto fn_sheet_check_merges(const WriteSheet& ws)
    -> core::Result<void> {
  for (const core::MergeRange& range : ws.vec_merges) {
    if (range.u4_r2 < range.u4_r1 || range.u4_c2 < range.u4_c1) {
      return core::fail(core::ErrorCode::kInvalid,
                        "merge range inverted: " + ws.str_name);
    }
  }
  std::vector<core::MergeRange> vec_sorted{ws.vec_merges};
  std::sort(vec_sorted.begin(), vec_sorted.end(),
            [](const core::MergeRange& a, const core::MergeRange& b) {
              return a.u4_r1 != b.u4_r1 ? a.u4_r1 < b.u4_r1
                                        : a.u4_c1 < b.u4_c1;
            });
  for (std::size_t st_i{0}; st_i < vec_sorted.size(); ++st_i) {
    for (std::size_t st_j{st_i + 1}; st_j < vec_sorted.size(); ++st_j) {
      if (vec_sorted[st_j].u4_r1 > vec_sorted[st_i].u4_r2) {
        break;
      }
      if (vec_sorted[st_j].u4_c1 <= vec_sorted[st_i].u4_c2 &&
          vec_sorted[st_i].u4_c1 <= vec_sorted[st_j].u4_c2) {
        return core::fail(core::ErrorCode::kInvalid,
                          "merge ranges overlap: " + ws.str_name);
      }
    }
  }
  return {};
}

[[nodiscard]] auto fn_sheet_check_cells(const WriteSheet& ws,
                                        std::size_t st_fonts)
    -> core::Result<void> {
  for (const WriteCell& cell : ws.vec_cells) {
    if ((st_fonts == 0 && cell.u2_font != 0) ||
        (st_fonts != 0 && cell.u2_font >= st_fonts)) {
      return core::fail(core::ErrorCode::kInvalid,
                        "cell font index out of range: " + ws.str_name);
    }
    if (cell.opt_str && cell.opt_formula) {
      return core::fail(core::ErrorCode::kInvalid,
                        "cell cannot be string and formula: " +
                            ws.str_name);
    }
  }
  return {};
}

auto fn_sheet_final_cells(const WriteSheet& ws, bool b_sorted)
    -> std::vector<const WriteCell*> {
  std::vector<const WriteCell*> vec_final;
  vec_final.reserve(ws.vec_cells.size());
  if (b_sorted) {
    for (std::size_t st_i{0}; st_i < ws.vec_cells.size(); ++st_i) {
      if (st_i + 1 < ws.vec_cells.size() &&
          same_coords(&ws.vec_cells[st_i], &ws.vec_cells[st_i + 1])) {
        continue;
      }
      vec_final.push_back(&ws.vec_cells[st_i]);
    }
  } else {
    for (const WriteCell& cell : ws.vec_cells) {
      vec_final.push_back(&cell);
    }
    std::stable_sort(vec_final.begin(), vec_final.end(),
                     [](const WriteCell* p_a, const WriteCell* p_b) {
                       return p_a->u4_row == p_b->u4_row
                                  ? p_a->u4_col < p_b->u4_col
                                  : p_a->u4_row < p_b->u4_row;
                     });
    std::size_t st_write{0};
    for (std::size_t st_i{0}; st_i < vec_final.size(); ++st_i) {
      if (st_i + 1 < vec_final.size() &&
          same_coords(vec_final[st_i], vec_final[st_i + 1])) {
        continue;
      }
      vec_final[st_write] = vec_final[st_i];
      st_write += 1;
    }
    vec_final.resize(st_write);
  }
  return vec_final;
}

[[nodiscard]] auto fn_sheet_check_ranges(SheetDims& dims,
                                         const WriteSheet& ws,
                                         const std::vector<const WriteCell*>&
                                             vec_final)
    -> core::Result<void> {
  for (const WriteCell* p_cell : vec_final) {
    if (p_cell->u4_row > ku2_max_row) {
      return core::fail(core::ErrorCode::kInvalid,
                        "cell row out of range: " + ws.str_name);
    }
    if (p_cell->u4_col > ku2_max_col) {
      return core::fail(core::ErrorCode::kInvalid,
                        "cell column out of range: " + ws.str_name);
    }
    fn_dims_expand(dims, p_cell->u4_row, p_cell->u4_col);
  }
  for (const core::MergeRange& range : ws.vec_merges) {
    if (range.u4_r1 > ku2_max_row || range.u4_r2 > ku2_max_row) {
      return core::fail(core::ErrorCode::kInvalid,
                        "merge row out of range: " + ws.str_name);
    }
    if (range.u4_c1 > ku2_max_col || range.u4_c2 > ku2_max_col) {
      return core::fail(core::ErrorCode::kInvalid,
                        "merge column out of range: " + ws.str_name);
    }
    fn_dims_expand(dims, range.u4_r1, range.u4_c1);
    fn_dims_expand(dims, range.u4_r2, range.u4_c2);
  }
  return {};
}

auto fn_emit_sheet_head(OutBytes& out, const SheetDims& dims) -> void {
  core::u2_put(out, ku2_rec_bof);
  core::u2_put(out, 4);
  core::u2_put(out, 0x0600);
  core::u2_put(out, 0x0010);
  core::u2_put(out, ku2_rec_dimensions);
  core::u2_put(out, 14);
  core::u4_put(out, dims.u2_row_first);
  core::u4_put(
      out, dims.b_any ? static_cast<std::uint32_t>(dims.u2_row_last) + 1 : 0U);
  core::u2_put(out, dims.u2_col_first);
  core::u2_put(out, static_cast<std::uint16_t>(dims.b_any ? dims.u2_col_last + 1 : 0));
  core::u2_put(out, 0);
}

[[nodiscard]] auto fn_emit_cell(OutBytes& out, const WriteSheet& ws,
                                const WriteCell& cell, std::size_t st_fonts,
                                std::u16string& str16_scratch)
    -> core::Result<void> {
  if (cell.opt_str) {
    if (!core::utf8_valid(*cell.opt_str)) {
      return core::fail(core::ErrorCode::kInvalid,
                        "cell text has invalid utf-8: " + ws.str_name);
    }
    str16_scratch.clear();
    core::encode_utf16_to(str16_scratch, *cell.opt_str);
    if (str16_scratch.size() > kst_label_chars_max) {
      return core::fail(core::ErrorCode::kInvalid,
                        "inline string too long: " + ws.str_name);
    }
    core::u2_put(out, ku2_rec_label);
    core::u2_put(
        out, static_cast<std::uint16_t>(9 + str16_scratch.size() * 2));
    core::u2_put(out, cell.u4_row);
    core::u2_put(out, cell.u4_col);
    core::u2_put(out, fn_cell_xf(cell, st_fonts));
    core::u2_put(out, static_cast<std::uint16_t>(str16_scratch.size()));
    core::u1_put(out, 0x01);
    core::u16s_put(out, str16_scratch);
  } else if (cell.opt_formula) {
    if (!core::utf8_valid(*cell.opt_formula)) {
      return core::fail(core::ErrorCode::kInvalid,
                        "formula text has invalid utf-8: " + ws.str_name);
    }
    auto res_rpn{formula::encode_rpn(*cell.opt_formula)};
    if (!res_rpn) {
      return std::unexpected{res_rpn.error()};
    }
    const std::size_t kst_body{kst_formula_header + res_rpn->size()};
    if (kst_body > kst_rec_body_max) {
      return core::fail(core::ErrorCode::kInvalid,
                        "formula record too long: " + ws.str_name);
    }
    const double kfp8_cached{std::isnan(cell.fp8_value)
                                 ? std::numeric_limits<double>::quiet_NaN()
                                 : cell.fp8_value};
    core::u2_put(out, ku2_rec_formula);
    core::u2_put(out, static_cast<std::uint16_t>(kst_body));
    core::u2_put(out, cell.u4_row);
    core::u2_put(out, cell.u4_col);
    core::u2_put(out, fn_cell_xf(cell, st_fonts));
    core::f8_put(out, kfp8_cached);
    core::u2_put(out, 0x0003);
    core::u4_put(out, 0);
    core::u2_put(out, static_cast<std::uint16_t>(res_rpn->size()));
    core::bytes_put(out, *res_rpn);
  } else {
    core::u2_put(out, ku2_rec_number);
    core::u2_put(out, 14);
    core::u2_put(out, cell.u4_row);
    core::u2_put(out, cell.u4_col);
    core::u2_put(out, fn_cell_xf(cell, st_fonts));
    core::f8_put(out, cell.fp8_value);
  }
  return {};
}

[[nodiscard]] auto fn_emit_rows(OutBytes& out, const WriteSheet& ws,
                                const std::vector<const WriteCell*>& vec_final,
                                std::size_t st_fonts) -> core::Result<void> {
  std::u16string str16_scratch;
  std::size_t st_i{0};
  while (st_i < vec_final.size()) {
    std::size_t st_row_end{st_i + 1};
    while (st_row_end < vec_final.size() &&
           vec_final[st_row_end]->u4_row == vec_final[st_i]->u4_row) {
      ++st_row_end;
    }
    core::u2_put(out, ku2_rec_row);
    core::u2_put(out, 16);
    core::u2_put(out, vec_final[st_i]->u4_row);
    core::u2_put(out, vec_final[st_i]->u4_col);
    core::u2_put(
        out, static_cast<std::uint16_t>(vec_final[st_row_end - 1]->u4_col) + 1);
    core::u2_put(out, 0x00F0);
    core::u2_put(out, 0);
    core::u2_put(out, 0);
    core::u1_put(out, 0);
    core::u1_put(out, 1);
    core::u2_put(out, ku2_default_xf);
    for (std::size_t st_c{st_i}; st_c < st_row_end; ++st_c) {
      const WriteCell& cell{*vec_final[st_c]};
      auto res_cell{fn_emit_cell(out, ws, cell, st_fonts, str16_scratch)};
      if (!res_cell) {
        return std::unexpected{res_cell.error()};
      }
    }
    st_i = st_row_end;
  }
  return {};
}

auto fn_emit_merges(OutBytes& out, const std::vector<core::MergeRange>& vec_merges)
    -> void {
  for (std::size_t st_m{0}; st_m < vec_merges.size();
       st_m += kst_merge_per_rec) {
    const std::size_t kst_take{
        std::min(kst_merge_per_rec, vec_merges.size() - st_m)};
    core::u2_put(out, ku2_rec_mergedcells);
    core::u2_put(out, static_cast<std::uint16_t>(2 + kst_take * 8));
    core::u2_put(out, static_cast<std::uint16_t>(kst_take));
    for (std::size_t st_j{0}; st_j < kst_take; ++st_j) {
      const core::MergeRange& range{vec_merges[st_m + st_j]};
      core::u2_put(out, range.u4_r1);
      core::u2_put(out, range.u4_r2);
      core::u2_put(out, range.u4_c1);
      core::u2_put(out, range.u4_c2);
    }
  }
}

auto fn_emit_sheet_tail(OutBytes& out) -> void {
  core::u2_put(out, ku2_rec_window2);
  core::u2_put(out, 18);
  core::u2_put(out, 0x00B6);
  core::u2_put(out, 0);
  core::u2_put(out, 0);
  core::u2_put(out, 0x0040);
  core::u2_put(out, 0);
  core::u2_put(out, 0);
  core::u2_put(out, 0);
  core::u2_put(out, 0);
  core::u2_put(out, 0);
  core::u2_put(out, ku2_rec_eof);
  core::u2_put(out, 0);
}

auto serialize_sheet(OutBytes& out, const WriteSheet& ws, SaveMode e_mode,
                     std::size_t kst_fonts) -> core::Result<void> {
  const bool b_validate{e_mode == SaveMode::eFull};
  if (ws.vec_merges.size() > kst_merge_count_max) {
    return core::fail(core::ErrorCode::kInvalid,
                      "too many merges: " + ws.str_name);
  }
  if (b_validate) {
    if (const auto res_merges{fn_sheet_check_merges(ws)}; !res_merges) {
      return std::unexpected{res_merges.error()};
    }
    if (const auto res_cells{fn_sheet_check_cells(ws, kst_fonts)};
        !res_cells) {
      return std::unexpected{res_cells.error()};
    }
  }

  const bool b_sorted{std::ranges::is_sorted(
      ws.vec_cells, std::less<>{}, [](const WriteCell& cell) {
        return std::pair{cell.u4_row, cell.u4_col};
      })};
  if (!b_sorted && e_mode == SaveMode::eFastWrite) {
    return core::fail(core::ErrorCode::kInvalid,
                      "fast save requires cells sorted by (row, col): " +
                          ws.str_name);
  }
  const std::vector<const WriteCell*> vec_final{
      fn_sheet_final_cells(ws, b_sorted)};

  SheetDims dims{.b_any = !vec_final.empty() || !ws.vec_merges.empty()};
  if (const auto res_ranges{fn_sheet_check_ranges(dims, ws, vec_final)};
      !res_ranges) {
    return std::unexpected{res_ranges.error()};
  }

  fn_emit_sheet_head(out, dims);
  if (const auto res_rows{fn_emit_rows(out, ws, vec_final, kst_fonts)};
      !res_rows) {
    return std::unexpected{res_rows.error()};
  }
  fn_emit_merges(out, ws.vec_merges);
  fn_emit_sheet_tail(out);
  return {};
}

auto globals_size(const std::vector<std::u16string>& vec_names,
                  const WriteWorkbook& wb,
                  std::size_t kst_file_pass) -> std::size_t {
  std::size_t st_total{34 + 24 * xf_count(wb) + kst_file_pass};
  if (wb.vec_fonts.empty()) {
    st_total += font_rec_size(default_font());
  } else {
    for (const WriteFont& font : wb.vec_fonts) {
      st_total += font_rec_size(font);
    }
  }
  for (const std::u16string& str16 : vec_names) {
    st_total += 12 + std::size_t{str16.size()} * 2;
  }
  return st_total;
}

auto serialize_globals(const std::vector<std::u16string>& vec_names,
                       const std::vector<std::uint32_t>& vec_positions,
                       const WriteWorkbook& wb,
                       const std::vector<std::byte>& vec_file_pass)
    -> core::Result<std::vector<std::byte>> {
  OutBytes out;
  core::bytes_put(out, bof_rec(0x0005));
  if (!vec_file_pass.empty()) {
    core::bytes_put(out, vec_file_pass);
  }

  OutBytes win;
  core::u2_put(win, 0x0078);
  core::u2_put(win, 0x0078);
  core::u2_put(win, 0x1F40);
  core::u2_put(win, 0x0E4C);
  core::u2_put(win, 0x0038);
  core::u2_put(win, 0);
  core::u2_put(win, 0);
  core::u2_put(win, 1);
  core::u2_put(win, 0x0258);
  core::bytes_put(out, rec(ku2_rec_window1, std::move(win.vec)));

  if (wb.vec_fonts.empty()) {
    auto res_font{font_rec(default_font())};
    if (!res_font) {
      return std::unexpected{res_font.error()};
    }
    core::bytes_put(out, std::move(*res_font));
  } else {
    for (const WriteFont& font : wb.vec_fonts) {
      auto res_font{font_rec(font)};
      if (!res_font) {
        return std::unexpected{res_font.error()};
      }
      core::bytes_put(out, std::move(*res_font));
    }
  }

  const std::size_t kst_fonts{
      wb.vec_fonts.empty() ? std::size_t{0} : wb.vec_fonts.size()};
  for (std::size_t st_x{0}; st_x < xf_count(wb); ++st_x) {
    OutBytes xf;
    core::u2_put(xf, static_cast<std::uint16_t>(
                         kst_fonts == 0 ? 0 : std::min(st_x, kst_fonts - 1)));
    core::u2_put(xf, 0);
    core::u2_put(xf, 0x0001);
    xf.vec.resize(20);
    core::bytes_put(out, rec(ku2_rec_xf, std::move(xf.vec)));
  }

  for (std::size_t st_s{0}; st_s < vec_names.size(); ++st_s) {
    OutBytes bs;
    core::u4_put(bs, vec_positions[st_s]);
    core::u1_put(
        bs, static_cast<std::uint8_t>(core::SheetVisibility::kVisible));
    core::u1_put(bs, static_cast<std::uint8_t>(core::SheetKind::kWorksheet));
    core::u1_put(bs, static_cast<std::uint8_t>(vec_names[st_s].size()));
    core::u1_put(bs, 0x01);
    core::u16s_put(bs, vec_names[st_s]);
    core::bytes_put(out, rec(ku2_rec_boundsheet, std::move(bs.vec)));
  }

  core::bytes_put(out, rec(ku2_rec_eof, {}));
  return std::move(out.vec);
}

}

namespace {

[[nodiscard]] auto fn_fold_ascii(std::u16string_view str16_in)
    -> std::u16string {
  std::u16string str16_out{};
  str16_out.reserve(str16_in.size());
  for (const char16_t ch16 : str16_in) {
    const bool b_upper{ch16 >= u'A' && ch16 <= u'Z'};
    str16_out.push_back(b_upper ? static_cast<char16_t>(ch16 - u'A' + u'a')
                                : ch16);
  }
  return str16_out;
}

auto write_bytes_impl(const WriteWorkbook& wb, SaveMode e_mode,
                      const std::u16string* p_pw)
    -> core::Result<std::vector<std::byte>> {
  if (wb.vec_sheets.empty()) {
    return core::fail(core::ErrorCode::kInvalid,
                      "workbook needs at least one sheet");
  }
  if (wb.vec_sheets.size() > kst_sheet_count_max) {
    return core::fail(core::ErrorCode::kInvalid, "too many sheets");
  }
  if (wb.vec_fonts.size() > kst_font_count_max) {
    return core::fail(core::ErrorCode::kInvalid, "too many fonts");
  }
  for (const WriteFont& font : wb.vec_fonts) {
    if (!core::utf8_valid(font.str_name)) {
      return core::fail(core::ErrorCode::kInvalid,
                        "font name has invalid utf-8: " + font.str_name);
    }
  }
  const bool b_validate{e_mode == SaveMode::eFull};
  std::vector<std::byte> vec_file_pass;
  if (p_pw != nullptr) {
    auto res_pass{core::make_file_pass_record(*p_pw)};
    if (!res_pass) {
      return std::unexpected{res_pass.error()};
    }
    vec_file_pass = std::move(*res_pass);
  }
  std::vector<std::u16string> vec_names;
  vec_names.reserve(wb.vec_sheets.size());
  std::set<std::u16string> set_seen;
  for (const WriteSheet& ws : wb.vec_sheets) {
    if (!core::utf8_valid(ws.str_name)) {
      return core::fail(core::ErrorCode::kInvalid,
                        "sheet name has invalid utf-8: " + ws.str_name);
    }
    const std::u16string str16{core::encode_utf16(ws.str_name)};
    if (str16.empty() || str16.size() > kst_name_units_max) {
      return core::fail(core::ErrorCode::kInvalid,
                        "sheet name length out of range: " + ws.str_name);
    }
    if (b_validate) {
      if (ws.str_name.find_first_of(kstr_name_bad) != std::string::npos) {
        return core::fail(core::ErrorCode::kInvalid,
                          "sheet name has illegal character: " + ws.str_name);
      }
      bool b_bad_units{false};
      for (const char16_t ch16 : str16) {
        if (ch16 == u'\0' || ch16 == u'\u0003') {
          b_bad_units = true;
          break;
        }
      }
      if (!str16.empty() &&
          (str16.front() == u'\'' || str16.back() == u'\'')) {
        b_bad_units = true;
      }
      if (b_bad_units) {
        return core::fail(core::ErrorCode::kInvalid,
                          "sheet name has illegal character: " + ws.str_name);
      }
      if (!set_seen.insert(fn_fold_ascii(str16)).second) {
        return core::fail(core::ErrorCode::kInvalid,
                          "duplicate sheet name: " + ws.str_name);
      }
    }
    vec_names.push_back(str16);
  }

  std::size_t st_est{globals_size(vec_names, wb, vec_file_pass.size())};
  for (const WriteSheet& ws : wb.vec_sheets) {
    st_est += 60 + ws.vec_cells.size() * 20;
    for (const WriteCell& cell : ws.vec_cells) {
      if (cell.opt_str) {
        st_est += cell.opt_str->size() * 2;
      }
      if (cell.opt_formula) {
        st_est += cell.opt_formula->size() * 2;
      }
    }
    st_est += ws.vec_merges.size() * 8 +
              (ws.vec_merges.size() / kst_merge_per_rec + 1) * 6;
  }

  const std::size_t kst_globals{
      globals_size(vec_names, wb, vec_file_pass.size())};
  OutBytes stream;
  stream.vec.reserve(st_est);
  stream.vec.resize(kst_globals);
  std::vector<std::uint32_t> vec_positions;
  vec_positions.reserve(wb.vec_sheets.size());
  for (const WriteSheet& ws : wb.vec_sheets) {
    if (stream.vec.size() > kst_plypos_max) {
      return core::fail(core::ErrorCode::kInvalid,
                        "workbook stream too large");
    }
    vec_positions.push_back(static_cast<std::uint32_t>(stream.vec.size()));
    auto res_sheet{serialize_sheet(stream, ws, e_mode, wb.vec_fonts.size())};
    if (!res_sheet) {
      return std::unexpected{res_sheet.error()};
    }
  }

  auto res_globals{serialize_globals(vec_names, vec_positions, wb,
                                     vec_file_pass)};
  if (!res_globals) {
    return std::unexpected{res_globals.error()};
  }
  if (res_globals->size() != kst_globals) {
    return core::fail(core::ErrorCode::kInvalid,
                      "globals size invariant broken");
  }
  std::ranges::copy(*res_globals, stream.vec.begin());
  if (p_pw != nullptr) {
    auto res_crypt{core::encrypt_workbook_stream(stream.vec, *p_pw)};
    if (!res_crypt) {
      return std::unexpected{res_crypt.error()};
    }
  }
  return ole::build_cfb("Workbook", std::move(stream.vec));
}

}

namespace {

auto write_file_impl(const std::filesystem::path& pth_file,
                     const WriteWorkbook& wb, SaveMode e_mode,
                     const std::u16string* p_pw) -> core::Result<void> {
  auto res_bytes{write_bytes_impl(wb, e_mode, p_pw)};
  if (!res_bytes) {
    return std::unexpected{res_bytes.error()};
  }
  return core::write_file_bytes(pth_file, *res_bytes);
}

}

auto write_workbook_file(const std::filesystem::path& pth_file,
                         const WriteWorkbook& wb, SaveMode e_mode,
                         std::string_view str_password)
    -> core::Result<void> {
  if (str_password.empty()) {
    return core::fail(core::ErrorCode::kInvalid, "password must not be empty");
  }
  if (!core::utf8_valid(str_password)) {
    return core::fail(core::ErrorCode::kInvalid,
                      "password has invalid utf-8");
  }
  const std::u16string str16_pw{core::encode_utf16(str_password)};
  return write_file_impl(pth_file, wb, e_mode, &str16_pw);
}

auto write_workbook_bytes(const WriteWorkbook& wb)
    -> core::Result<std::vector<std::byte>> {
  return write_bytes_impl(wb, SaveMode::eFull, nullptr);
}

auto write_workbook_file(const std::filesystem::path& pth_file,
                         const WriteWorkbook& wb) -> core::Result<void> {
  return write_file_impl(pth_file, wb, SaveMode::eFull, nullptr);
}

auto write_workbook_bytes(const WriteWorkbook& wb, SaveMode e_mode)
    -> core::Result<std::vector<std::byte>> {
  return write_bytes_impl(wb, e_mode, nullptr);
}

auto write_workbook_file(const std::filesystem::path& pth_file,
                         const WriteWorkbook& wb, SaveMode e_mode)
    -> core::Result<void> {
  return write_file_impl(pth_file, wb, e_mode, nullptr);
}

auto write_workbook_bytes(const WriteWorkbook& wb,
                          std::string_view str_password)
    -> core::Result<std::vector<std::byte>> {
  return write_workbook_bytes(wb, SaveMode::eFull, str_password);
}

auto write_workbook_file(const std::filesystem::path& pth_file,
                         const WriteWorkbook& wb,
                         std::string_view str_password)
    -> core::Result<void> {
  return write_workbook_file(pth_file, wb, SaveMode::eFull, str_password);
}

auto write_workbook_bytes(const WriteWorkbook& wb, SaveMode e_mode,
                          std::string_view str_password)
    -> core::Result<std::vector<std::byte>> {
  if (str_password.empty()) {
    return core::fail(core::ErrorCode::kInvalid, "password must not be empty");
  }
  if (!core::utf8_valid(str_password)) {
    return core::fail(core::ErrorCode::kInvalid,
                      "password has invalid utf-8");
  }
  const std::u16string str16_pw{core::encode_utf16(str_password)};
  return write_bytes_impl(wb, e_mode, &str16_pw);
}

}
