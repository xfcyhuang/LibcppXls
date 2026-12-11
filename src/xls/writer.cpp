module cppxls.xls;

import std;
import cppxls.core;
import cppxls.formula;
import cppxls.ole;

namespace cppxls::xls {

namespace {

using core::OutBytes;

constexpr std::uint16_t kU2MaxCol = 255;
constexpr std::uint16_t kU2MaxRow = 65535;
constexpr std::size_t kStMergePerRec = 1027;
constexpr std::size_t kStMergeCountMax = 4096;
constexpr std::size_t kStLabelBodyMax = 8224;
constexpr std::size_t kStLabelCharsMax = (kStLabelBodyMax - 9) / 2;
constexpr std::size_t kStNameUnitsMax = 31;
constexpr std::size_t kStSheetCountMax = 255;
constexpr std::string_view kStrNameBad = ":\\/?*[]";
constexpr std::size_t kStXfFloor = 16;
constexpr std::size_t kStFontNameUnitsMax = 255;
constexpr std::size_t kStFontCountMax = 4096;
constexpr std::uint16_t kU2DefaultXf = 0x000F;
constexpr std::size_t kStPlyposMax = static_cast<std::size_t>(0xFFFFFFFFUL);

constexpr std::uint16_t kU2RecEof = 0x000A;
constexpr std::uint16_t kU2RecWindow1 = 0x003D;
constexpr std::uint16_t kU2RecFont = 0x0031;
constexpr std::uint16_t kU2RecBoundsheet = 0x0085;
constexpr std::uint16_t kU2RecMergedcells = 0x00E5;
constexpr std::uint16_t kU2RecXf = 0x00E0;
constexpr std::uint16_t kU2RecDimensions = 0x0200;
constexpr std::uint16_t kU2RecRow = 0x0208;
constexpr std::uint16_t kU2RecNumber = 0x0203;
constexpr std::uint16_t kU2RecFormula = 0x0006;
constexpr std::uint16_t kU2RecLabel = 0x0204;
constexpr std::uint16_t kU2RecWindow2 = 0x023E;
constexpr std::uint16_t kU2RecBof = 0x0809;
constexpr std::size_t kStRecBodyMax = 8224;
constexpr std::size_t kStFormulaHeader = 22;

auto rec(std::uint16_t u2_id, std::vector<std::byte> vec_body)
    -> std::vector<std::byte> {
  OutBytes ob_out{};
  core::u2_put(ob_out, u2_id);
  core::u2_put(ob_out, static_cast<std::uint16_t>(vec_body.size()));
  core::bytes_put(ob_out, vec_body);
  return std::move(ob_out.vec_bytes);
}

auto bof_rec(std::uint16_t u2_substream) -> std::vector<std::byte> {
  OutBytes ob_body{};
  core::u2_put(ob_body, 0x0600);
  core::u2_put(ob_body, u2_substream);
  return rec(kU2RecBof, std::move(ob_body.vec_bytes));
}

auto same_coords(const WriteCell* p_a, const WriteCell* p_b) -> bool {
  return p_a->u4_row == p_b->u4_row && p_a->u4_col == p_b->u4_col;
}

auto default_font() -> WriteFont {
  WriteFont wfont_out{};
  wfont_out.str_name = "Arial";
  wfont_out.u2_height = 200;
  wfont_out.u2_bold = 0x0190;
  wfont_out.u1_charset = 1;
  return wfont_out;
}

auto font_rec(const WriteFont& wfont_source)
    -> core::Result<std::vector<std::byte>> {
  const std::u16string str16_name{core::encode_utf16(wfont_source.str_name)};
  if (str16_name.size() > kStFontNameUnitsMax) {
    return core::fail(core::ErrorCode::kInvalid, "font name too long");
  }
  OutBytes ob_body{};
  core::u2_put(ob_body, wfont_source.u2_height);
  core::u2_put(ob_body, static_cast<std::uint16_t>(wfont_source.e_attr));
  core::u2_put(ob_body, wfont_source.u2_color);
  core::u2_put(ob_body, wfont_source.u2_bold);
  core::u2_put(ob_body, static_cast<std::uint16_t>(wfont_source.e_escapement));
  core::u1_put(ob_body, static_cast<std::uint8_t>(wfont_source.e_underline));
  core::u1_put(ob_body, wfont_source.u1_family);
  core::u1_put(ob_body, wfont_source.u1_charset);
  core::u1_put(ob_body, 0);
  core::u1_put(ob_body, static_cast<std::uint8_t>(str16_name.size()));
  core::u1_put(ob_body, 0x01);
  core::u16s_put(ob_body, str16_name);
  return rec(kU2RecFont, std::move(ob_body.vec_bytes));
}

auto font_rec_size(const WriteFont& wfont_source) -> std::size_t {
  return 20 + core::encode_utf16(wfont_source.str_name).size() * 2;
}

auto xf_count(const WriteWorkbook& wwb_source) -> std::size_t {
  return std::max(kStXfFloor, wwb_source.vec_fonts.size());
}

struct SheetDims {
  bool b_any{false};
  std::uint16_t u2_row_first{0};
  std::uint16_t u2_row_last{0};
  std::uint16_t u2_col_first{0};
  std::uint16_t u2_col_last{0};
};

auto fn_cell_xf(const WriteCell& wcell_source, std::size_t st_fonts)
    -> std::uint16_t {
  if (st_fonts == 0) {
    return kU2DefaultXf;
  }
  return wcell_source.u2_font < st_fonts
             ? wcell_source.u2_font
             : static_cast<std::uint16_t>(st_fonts - 1);
}

auto fn_dims_expand(SheetDims& dims_target, std::uint32_t u4_row,
                    std::uint32_t u4_col) -> void {
  const std::uint16_t u2_row{static_cast<std::uint16_t>(u4_row)};
  const std::uint16_t u2_col{static_cast<std::uint16_t>(u4_col)};
  if (!dims_target.b_any) {
    dims_target.u2_row_first = u2_row;
    dims_target.u2_row_last = u2_row;
    dims_target.u2_col_first = u2_col;
    dims_target.u2_col_last = u2_col;
    dims_target.b_any = true;
    return;
  }
  dims_target.u2_row_first = std::min(dims_target.u2_row_first, u2_row);
  dims_target.u2_row_last = std::max(dims_target.u2_row_last, u2_row);
  dims_target.u2_col_first = std::min(dims_target.u2_col_first, u2_col);
  dims_target.u2_col_last = std::max(dims_target.u2_col_last, u2_col);
}

[[nodiscard]] auto fn_sheet_check_merges(const WriteSheet& sheet_source)
    -> core::Result<void> {
  for (const core::MergeRange& range_source : sheet_source.vec_merges) {
    if (range_source.u4_r2 < range_source.u4_r1 ||
        range_source.u4_c2 < range_source.u4_c1) {
      return core::fail(core::ErrorCode::kInvalid,
                        "merge range inverted: " + sheet_source.str_name);
    }
  }
  std::vector<core::MergeRange> vec_sorted{sheet_source.vec_merges};
  std::sort(
      vec_sorted.begin(), vec_sorted.end(),
      [](const core::MergeRange& range_a, const core::MergeRange& range_b) {
        return range_a.u4_r1 != range_b.u4_r1 ? range_a.u4_r1 < range_b.u4_r1
                                              : range_a.u4_c1 < range_b.u4_c1;
      });
  for (std::size_t st_i{0}; st_i < vec_sorted.size(); ++st_i) {
    for (std::size_t st_j{st_i + 1}; st_j < vec_sorted.size(); ++st_j) {
      if (vec_sorted[st_j].u4_r1 > vec_sorted[st_i].u4_r2) {
        break;
      }
      if (vec_sorted[st_j].u4_c1 <= vec_sorted[st_i].u4_c2 &&
          vec_sorted[st_i].u4_c1 <= vec_sorted[st_j].u4_c2) {
        return core::fail(core::ErrorCode::kInvalid,
                          "merge ranges overlap: " + sheet_source.str_name);
      }
    }
  }
  return {};
}

[[nodiscard]] auto fn_sheet_check_cells(const WriteSheet& sheet_source,
                                        std::size_t st_fonts)
    -> core::Result<void> {
  for (const WriteCell& wcell_source : sheet_source.vec_cells) {
    if ((st_fonts == 0 && wcell_source.u2_font != 0) ||
        (st_fonts != 0 && wcell_source.u2_font >= st_fonts)) {
      return core::fail(core::ErrorCode::kInvalid,
                        "cell font index out of range: " +
                            sheet_source.str_name);
    }
    if (wcell_source.opt_str && wcell_source.opt_formula) {
      return core::fail(core::ErrorCode::kInvalid,
                        "cell cannot be string and formula: " +
                            sheet_source.str_name);
    }
  }
  return {};
}

auto fn_sheet_final_cells(const WriteSheet& sheet_source, bool b_sorted)
    -> std::vector<const WriteCell*> {
  std::vector<const WriteCell*> vec_final{};
  vec_final.reserve(sheet_source.vec_cells.size());
  if (b_sorted) {
    for (std::size_t st_i{0}; st_i < sheet_source.vec_cells.size(); ++st_i) {
      if (st_i + 1 < sheet_source.vec_cells.size() &&
          same_coords(&sheet_source.vec_cells[st_i],
                      &sheet_source.vec_cells[st_i + 1])) {
        continue;
      }
      vec_final.push_back(&sheet_source.vec_cells[st_i]);
    }
  } else {
    for (const WriteCell& wcell_source : sheet_source.vec_cells) {
      vec_final.push_back(&wcell_source);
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

[[nodiscard]] auto fn_sheet_check_ranges(SheetDims& dims_target,
                                         const WriteSheet& sheet_source,
                                         const std::vector<const WriteCell*>&
                                             vec_final)
    -> core::Result<void> {
  for (const WriteCell* p_cell : vec_final) {
    if (p_cell->u4_row > kU2MaxRow) {
      return core::fail(core::ErrorCode::kInvalid,
                        "cell row out of range: " + sheet_source.str_name);
    }
    if (p_cell->u4_col > kU2MaxCol) {
      return core::fail(core::ErrorCode::kInvalid,
                        "cell column out of range: " + sheet_source.str_name);
    }
    fn_dims_expand(dims_target, p_cell->u4_row, p_cell->u4_col);
  }
  for (const core::MergeRange& range_source : sheet_source.vec_merges) {
    if (range_source.u4_r1 > kU2MaxRow || range_source.u4_r2 > kU2MaxRow) {
      return core::fail(core::ErrorCode::kInvalid,
                        "merge row out of range: " + sheet_source.str_name);
    }
    if (range_source.u4_c1 > kU2MaxCol || range_source.u4_c2 > kU2MaxCol) {
      return core::fail(core::ErrorCode::kInvalid,
                        "merge column out of range: " + sheet_source.str_name);
    }
    fn_dims_expand(dims_target, range_source.u4_r1, range_source.u4_c1);
    fn_dims_expand(dims_target, range_source.u4_r2, range_source.u4_c2);
  }
  return {};
}

auto fn_emit_sheet_head(OutBytes& ob_target,
                        const SheetDims& dims_source) -> void {
  core::u2_put(ob_target, kU2RecBof);
  core::u2_put(ob_target, 4);
  core::u2_put(ob_target, 0x0600);
  core::u2_put(ob_target, 0x0010);
  core::u2_put(ob_target, kU2RecDimensions);
  core::u2_put(ob_target, 14);
  core::u4_put(ob_target, dims_source.u2_row_first);
  core::u4_put(ob_target,
               dims_source.b_any
                   ? static_cast<std::uint32_t>(dims_source.u2_row_last) + 1
                   : 0U);
  core::u2_put(ob_target, dims_source.u2_col_first);
  core::u2_put(ob_target,
               static_cast<std::uint16_t>(
                   dims_source.b_any ? dims_source.u2_col_last + 1 : 0));
  core::u2_put(ob_target, 0);
}

[[nodiscard]] auto fn_emit_cell(OutBytes& ob_target,
                                const WriteSheet& sheet_source,
                                const WriteCell& wcell_source,
                                std::size_t st_fonts,
                                std::u16string& str16_scratch)
    -> core::Result<void> {
  if (wcell_source.opt_str) {
    if (!core::utf8_valid(*wcell_source.opt_str)) {
      return core::fail(core::ErrorCode::kInvalid,
                        "cell text has invalid utf-8: " +
                            sheet_source.str_name);
    }
    str16_scratch.clear();
    core::encode_utf16_to(str16_scratch, *wcell_source.opt_str);
    if (str16_scratch.size() > kStLabelCharsMax) {
      return core::fail(core::ErrorCode::kInvalid,
                        "inline string too long: " + sheet_source.str_name);
    }
    core::u2_put(ob_target, kU2RecLabel);
    core::u2_put(ob_target,
                 static_cast<std::uint16_t>(9 + str16_scratch.size() * 2));
    core::u2_put(ob_target, wcell_source.u4_row);
    core::u2_put(ob_target, wcell_source.u4_col);
    core::u2_put(ob_target, fn_cell_xf(wcell_source, st_fonts));
    core::u2_put(ob_target, static_cast<std::uint16_t>(str16_scratch.size()));
    core::u1_put(ob_target, 0x01);
    core::u16s_put(ob_target, str16_scratch);
  } else if (wcell_source.opt_formula) {
    if (!core::utf8_valid(*wcell_source.opt_formula)) {
      return core::fail(core::ErrorCode::kInvalid,
                        "formula text has invalid utf-8: " +
                            sheet_source.str_name);
    }
    auto res_rpn{formula::encode_rpn(*wcell_source.opt_formula)};
    if (!res_rpn) {
      return std::unexpected{res_rpn.error()};
    }
    const std::size_t st_body{kStFormulaHeader + res_rpn->size()};
    if (st_body > kStRecBodyMax) {
      return core::fail(core::ErrorCode::kInvalid,
                        "formula record too long: " + sheet_source.str_name);
    }
    const double fp8_cached{std::isnan(wcell_source.fp8_value)
                                ? std::numeric_limits<double>::quiet_NaN()
                                : wcell_source.fp8_value};
    core::u2_put(ob_target, kU2RecFormula);
    core::u2_put(ob_target, static_cast<std::uint16_t>(st_body));
    core::u2_put(ob_target, wcell_source.u4_row);
    core::u2_put(ob_target, wcell_source.u4_col);
    core::u2_put(ob_target, fn_cell_xf(wcell_source, st_fonts));
    core::f8_put(ob_target, fp8_cached);
    core::u2_put(ob_target, 0x0003);
    core::u4_put(ob_target, 0);
    core::u2_put(ob_target, static_cast<std::uint16_t>(res_rpn->size()));
    core::bytes_put(ob_target, *res_rpn);
  } else {
    core::u2_put(ob_target, kU2RecNumber);
    core::u2_put(ob_target, 14);
    core::u2_put(ob_target, wcell_source.u4_row);
    core::u2_put(ob_target, wcell_source.u4_col);
    core::u2_put(ob_target, fn_cell_xf(wcell_source, st_fonts));
    core::f8_put(ob_target, wcell_source.fp8_value);
  }
  return {};
}

[[nodiscard]] auto fn_emit_rows(OutBytes& ob_target,
                                const WriteSheet& sheet_source,
                                const std::vector<const WriteCell*>& vec_final,
                                std::size_t st_fonts) -> core::Result<void> {
  std::u16string str16_scratch{};
  std::size_t st_i{0};
  while (st_i < vec_final.size()) {
    std::size_t st_row_end{st_i + 1};
    while (st_row_end < vec_final.size() &&
           vec_final[st_row_end]->u4_row == vec_final[st_i]->u4_row) {
      ++st_row_end;
    }
    core::u2_put(ob_target, kU2RecRow);
    core::u2_put(ob_target, 16);
    core::u2_put(ob_target, vec_final[st_i]->u4_row);
    core::u2_put(ob_target, vec_final[st_i]->u4_col);
    core::u2_put(ob_target,
                 static_cast<std::uint16_t>(vec_final[st_row_end - 1]->u4_col) +
                     1);
    core::u2_put(ob_target, 0x00F0);
    core::u2_put(ob_target, 0);
    core::u2_put(ob_target, 0);
    core::u1_put(ob_target, 0);
    core::u1_put(ob_target, 1);
    core::u2_put(ob_target, kU2DefaultXf);
    for (std::size_t st_c{st_i}; st_c < st_row_end; ++st_c) {
      const WriteCell& wcell_source{*vec_final[st_c]};
      auto res_cell{fn_emit_cell(ob_target, sheet_source, wcell_source,
                                 st_fonts, str16_scratch)};
      if (!res_cell) {
        return std::unexpected{res_cell.error()};
      }
    }
    st_i = st_row_end;
  }
  return {};
}

auto fn_emit_merges(OutBytes& ob_target,
                    const std::vector<core::MergeRange>& vec_merges) -> void {
  for (std::size_t st_m{0}; st_m < vec_merges.size();
       st_m += kStMergePerRec) {
    const std::size_t st_take{
        std::min(kStMergePerRec, vec_merges.size() - st_m)};
    core::u2_put(ob_target, kU2RecMergedcells);
    core::u2_put(ob_target, static_cast<std::uint16_t>(2 + st_take * 8));
    core::u2_put(ob_target, static_cast<std::uint16_t>(st_take));
    for (std::size_t st_j{0}; st_j < st_take; ++st_j) {
      const core::MergeRange& range_source{vec_merges[st_m + st_j]};
      core::u2_put(ob_target, range_source.u4_r1);
      core::u2_put(ob_target, range_source.u4_r2);
      core::u2_put(ob_target, range_source.u4_c1);
      core::u2_put(ob_target, range_source.u4_c2);
    }
  }
}

auto fn_emit_sheet_tail(OutBytes& ob_target) -> void {
  core::u2_put(ob_target, kU2RecWindow2);
  core::u2_put(ob_target, 18);
  core::u2_put(ob_target, 0x00B6);
  core::u2_put(ob_target, 0);
  core::u2_put(ob_target, 0);
  core::u2_put(ob_target, 0x0040);
  core::u2_put(ob_target, 0);
  core::u2_put(ob_target, 0);
  core::u2_put(ob_target, 0);
  core::u2_put(ob_target, 0);
  core::u2_put(ob_target, 0);
  core::u2_put(ob_target, kU2RecEof);
  core::u2_put(ob_target, 0);
}

auto serialize_sheet(OutBytes& ob_target, const WriteSheet& sheet_source,
                     SaveMode e_mode, std::size_t st_fonts)
    -> core::Result<void> {
  const bool b_validate{e_mode == SaveMode::eFull};
  if (sheet_source.vec_merges.size() > kStMergeCountMax) {
    return core::fail(core::ErrorCode::kInvalid,
                      "too many merges: " + sheet_source.str_name);
  }
  if (b_validate) {
    if (const auto res_merges{fn_sheet_check_merges(sheet_source)};
        !res_merges) {
      return std::unexpected{res_merges.error()};
    }
    if (const auto res_cells{fn_sheet_check_cells(sheet_source, st_fonts)};
        !res_cells) {
      return std::unexpected{res_cells.error()};
    }
  }

  const bool b_sorted{std::ranges::is_sorted(
      sheet_source.vec_cells, std::less<>{}, [](const WriteCell& wcell_source) {
        return std::pair{wcell_source.u4_row, wcell_source.u4_col};
      })};
  if (!b_sorted && e_mode == SaveMode::eFastWrite) {
    return core::fail(core::ErrorCode::kInvalid,
                      "fast save requires cells sorted by (row, col): " +
                          sheet_source.str_name);
  }
  const std::vector<const WriteCell*> vec_final{
      fn_sheet_final_cells(sheet_source, b_sorted)};

  SheetDims dims_out{.b_any = !vec_final.empty() ||
                              !sheet_source.vec_merges.empty()};
  if (const auto res_ranges{
          fn_sheet_check_ranges(dims_out, sheet_source, vec_final)};
      !res_ranges) {
    return std::unexpected{res_ranges.error()};
  }

  fn_emit_sheet_head(ob_target, dims_out);
  if (const auto res_rows{
          fn_emit_rows(ob_target, sheet_source, vec_final, st_fonts)};
      !res_rows) {
    return std::unexpected{res_rows.error()};
  }
  fn_emit_merges(ob_target, sheet_source.vec_merges);
  fn_emit_sheet_tail(ob_target);
  return {};
}

auto globals_size(const std::vector<std::u16string>& vec_names,
                  const WriteWorkbook& wwb_source,
                  std::size_t st_file_pass) -> std::size_t {
  std::size_t st_total{34 + 24 * xf_count(wwb_source) + st_file_pass};
  if (wwb_source.vec_fonts.empty()) {
    st_total += font_rec_size(default_font());
  } else {
    for (const WriteFont& wfont_source : wwb_source.vec_fonts) {
      st_total += font_rec_size(wfont_source);
    }
  }
  for (const std::u16string& str16_name : vec_names) {
    st_total += 12 + std::size_t{str16_name.size()} * 2;
  }
  return st_total;
}

auto serialize_globals(const std::vector<std::u16string>& vec_names,
                       const std::vector<std::uint32_t>& vec_positions,
                       const WriteWorkbook& wwb_source,
                       const std::vector<std::byte>& vec_file_pass)
    -> core::Result<std::vector<std::byte>> {
  OutBytes ob_out{};
  core::bytes_put(ob_out, bof_rec(0x0005));
  if (!vec_file_pass.empty()) {
    core::bytes_put(ob_out, vec_file_pass);
  }

  OutBytes ob_win{};
  core::u2_put(ob_win, 0x0078);
  core::u2_put(ob_win, 0x0078);
  core::u2_put(ob_win, 0x1F40);
  core::u2_put(ob_win, 0x0E4C);
  core::u2_put(ob_win, 0x0038);
  core::u2_put(ob_win, 0);
  core::u2_put(ob_win, 0);
  core::u2_put(ob_win, 1);
  core::u2_put(ob_win, 0x0258);
  core::bytes_put(ob_out, rec(kU2RecWindow1, std::move(ob_win.vec_bytes)));

  if (wwb_source.vec_fonts.empty()) {
    auto res_font{font_rec(default_font())};
    if (!res_font) {
      return std::unexpected{res_font.error()};
    }
    core::bytes_put(ob_out, std::move(*res_font));
  } else {
    for (const WriteFont& wfont_source : wwb_source.vec_fonts) {
      auto res_font{font_rec(wfont_source)};
      if (!res_font) {
        return std::unexpected{res_font.error()};
      }
      core::bytes_put(ob_out, std::move(*res_font));
    }
  }

  const std::size_t st_fonts{wwb_source.vec_fonts.empty()
                                 ? std::size_t{0}
                                 : wwb_source.vec_fonts.size()};
  for (std::size_t st_x{0}; st_x < xf_count(wwb_source); ++st_x) {
    OutBytes ob_xf{};
    core::u2_put(ob_xf, static_cast<std::uint16_t>(
                            st_fonts == 0 ? 0 : std::min(st_x, st_fonts - 1)));
    core::u2_put(ob_xf, 0);
    core::u2_put(ob_xf, 0x0001);
    ob_xf.vec_bytes.resize(20);
    core::bytes_put(ob_out, rec(kU2RecXf, std::move(ob_xf.vec_bytes)));
  }

  for (std::size_t st_s{0}; st_s < vec_names.size(); ++st_s) {
    OutBytes ob_bs{};
    core::u4_put(ob_bs, vec_positions[st_s]);
    core::u1_put(ob_bs,
                 static_cast<std::uint8_t>(core::SheetVisibility::kVisible));
    core::u1_put(ob_bs, static_cast<std::uint8_t>(core::SheetKind::kWorksheet));
    core::u1_put(ob_bs, static_cast<std::uint8_t>(vec_names[st_s].size()));
    core::u1_put(ob_bs, 0x01);
    core::u16s_put(ob_bs, vec_names[st_s]);
    core::bytes_put(ob_out, rec(kU2RecBoundsheet, std::move(ob_bs.vec_bytes)));
  }

  core::bytes_put(ob_out, rec(kU2RecEof, {}));
  return std::move(ob_out.vec_bytes);
}

}

namespace {

[[nodiscard]] auto fn_fold_ascii(std::u16string_view str16_in)
    -> std::u16string {
  std::u16string str16_out{};
  str16_out.reserve(str16_in.size());
  for (const char16_t ch_in : str16_in) {
    const bool b_upper{ch_in >= u'A' && ch_in <= u'Z'};
    str16_out.push_back(b_upper ? static_cast<char16_t>(ch_in - u'A' + u'a')
                                : ch_in);
  }
  return str16_out;
}

auto write_bytes_impl(const WriteWorkbook& wwb_source, SaveMode e_mode,
                      const std::u16string* p_pw)
    -> core::Result<std::vector<std::byte>> {
  if (wwb_source.vec_sheets.empty()) {
    return core::fail(core::ErrorCode::kInvalid,
                      "workbook needs at least one sheet");
  }
  if (wwb_source.vec_sheets.size() > kStSheetCountMax) {
    return core::fail(core::ErrorCode::kInvalid, "too many sheets");
  }
  if (wwb_source.vec_fonts.size() > kStFontCountMax) {
    return core::fail(core::ErrorCode::kInvalid, "too many fonts");
  }
  for (const WriteFont& wfont_source : wwb_source.vec_fonts) {
    if (!core::utf8_valid(wfont_source.str_name)) {
      return core::fail(core::ErrorCode::kInvalid,
                        "font name has invalid utf-8: " +
                            wfont_source.str_name);
    }
  }
  const bool b_validate{e_mode == SaveMode::eFull};
  std::vector<std::byte> vec_file_pass{};
  if (p_pw != nullptr) {
    auto res_pass{core::make_file_pass_record(*p_pw)};
    if (!res_pass) {
      return std::unexpected{res_pass.error()};
    }
    vec_file_pass = std::move(*res_pass);
  }
  std::vector<std::u16string> vec_names{};
  vec_names.reserve(wwb_source.vec_sheets.size());
  std::set<std::u16string> set_seen{};
  for (const WriteSheet& sheet_source : wwb_source.vec_sheets) {
    if (!core::utf8_valid(sheet_source.str_name)) {
      return core::fail(core::ErrorCode::kInvalid,
                        "sheet name has invalid utf-8: " +
                            sheet_source.str_name);
    }
    const std::u16string str16_name{core::encode_utf16(sheet_source.str_name)};
    if (str16_name.empty() || str16_name.size() > kStNameUnitsMax) {
      return core::fail(core::ErrorCode::kInvalid,
                        "sheet name length out of range: " +
                            sheet_source.str_name);
    }
    if (b_validate) {
      if (sheet_source.str_name.find_first_of(kStrNameBad) !=
          std::string::npos) {
        return core::fail(core::ErrorCode::kInvalid,
                          "sheet name has illegal character: " +
                              sheet_source.str_name);
      }
      bool b_bad_units{false};
      for (const char16_t ch_in : str16_name) {
        if (ch_in == u'\0' || ch_in == u'\u0003') {
          b_bad_units = true;
          break;
        }
      }
      if (!str16_name.empty() &&
          (str16_name.front() == u'\'' || str16_name.back() == u'\'')) {
        b_bad_units = true;
      }
      if (b_bad_units) {
        return core::fail(core::ErrorCode::kInvalid,
                          "sheet name has illegal character: " +
                              sheet_source.str_name);
      }
      if (!set_seen.insert(fn_fold_ascii(str16_name)).second) {
        return core::fail(core::ErrorCode::kInvalid,
                          "duplicate sheet name: " + sheet_source.str_name);
      }
    }
    vec_names.push_back(str16_name);
  }

  std::size_t st_est{globals_size(vec_names, wwb_source, vec_file_pass.size())};
  for (const WriteSheet& sheet_source : wwb_source.vec_sheets) {
    st_est += 60 + sheet_source.vec_cells.size() * 20;
    for (const WriteCell& wcell_source : sheet_source.vec_cells) {
      if (wcell_source.opt_str) {
        st_est += wcell_source.opt_str->size() * 2;
      }
      if (wcell_source.opt_formula) {
        st_est += wcell_source.opt_formula->size() * 2;
      }
    }
    st_est += sheet_source.vec_merges.size() * 8 +
              (sheet_source.vec_merges.size() / kStMergePerRec + 1) * 6;
  }

  const std::size_t st_globals{
      globals_size(vec_names, wwb_source, vec_file_pass.size())};
  OutBytes ob_stream{};
  ob_stream.vec_bytes.reserve(st_est);
  ob_stream.vec_bytes.resize(st_globals);
  std::vector<std::uint32_t> vec_positions{};
  vec_positions.reserve(wwb_source.vec_sheets.size());
  for (const WriteSheet& sheet_source : wwb_source.vec_sheets) {
    if (ob_stream.vec_bytes.size() > kStPlyposMax) {
      return core::fail(core::ErrorCode::kInvalid,
                        "workbook stream too large");
    }
    vec_positions.push_back(
        static_cast<std::uint32_t>(ob_stream.vec_bytes.size()));
    auto res_sheet{serialize_sheet(ob_stream, sheet_source, e_mode,
                                   wwb_source.vec_fonts.size())};
    if (!res_sheet) {
      return std::unexpected{res_sheet.error()};
    }
  }

  auto res_globals{
      serialize_globals(vec_names, vec_positions, wwb_source, vec_file_pass)};
  if (!res_globals) {
    return std::unexpected{res_globals.error()};
  }
  if (res_globals->size() != st_globals) {
    return core::fail(core::ErrorCode::kInvalid,
                      "globals size invariant broken");
  }
  std::ranges::copy(*res_globals, ob_stream.vec_bytes.begin());
  if (p_pw != nullptr) {
    auto res_crypt{core::encrypt_workbook_stream(ob_stream.vec_bytes, *p_pw)};
    if (!res_crypt) {
      return std::unexpected{res_crypt.error()};
    }
  }
  return ole::build_cfb("Workbook", std::move(ob_stream.vec_bytes));
}

}

namespace {

[[nodiscard]] auto fn_write_password(std::string_view str_password)
    -> core::Result<std::u16string> {
  if (str_password.empty()) {
    return core::fail(core::ErrorCode::kInvalid, "password must not be empty");
  }
  if (!core::utf8_valid(str_password)) {
    return core::fail(core::ErrorCode::kInvalid,
                      "password has invalid utf-8");
  }
  return core::encode_utf16(str_password);
}

auto write_file_impl(const std::filesystem::path& pth_file,
                     const WriteWorkbook& wwb_source, SaveMode e_mode,
                     const std::u16string* p_pw) -> core::Result<void> {
  auto res_bytes{write_bytes_impl(wwb_source, e_mode, p_pw)};
  if (!res_bytes) {
    return std::unexpected{res_bytes.error()};
  }
  return core::write_file_bytes(pth_file, *res_bytes);
}

}

auto write_workbook_bytes(const WriteWorkbook& wwb_source, SaveMode e_mode)
    -> core::Result<std::vector<std::byte>> {
  return write_bytes_impl(wwb_source, e_mode, nullptr);
}

auto write_workbook_file(const std::filesystem::path& pth_file,
                         const WriteWorkbook& wwb_source, SaveMode e_mode)
    -> core::Result<void> {
  return write_file_impl(pth_file, wwb_source, e_mode, nullptr);
}

auto write_workbook_bytes(const WriteWorkbook& wwb_source,
                          std::string_view str_password)
    -> core::Result<std::vector<std::byte>> {
  return write_workbook_bytes(wwb_source, SaveMode::eFull, str_password);
}

auto write_workbook_file(const std::filesystem::path& pth_file,
                         const WriteWorkbook& wwb_source,
                         std::string_view str_password)
    -> core::Result<void> {
  return write_workbook_file(pth_file, wwb_source, SaveMode::eFull,
                             str_password);
}

auto write_workbook_bytes(const WriteWorkbook& wwb_source, SaveMode e_mode,
                          std::string_view str_password)
    -> core::Result<std::vector<std::byte>> {
  auto res_pw{fn_write_password(str_password)};
  if (!res_pw) {
    return std::unexpected{res_pw.error()};
  }
  return write_bytes_impl(wwb_source, e_mode, &*res_pw);
}

auto write_workbook_file(const std::filesystem::path& pth_file,
                         const WriteWorkbook& wwb_source, SaveMode e_mode,
                         std::string_view str_password)
    -> core::Result<void> {
  auto res_pw{fn_write_password(str_password)};
  if (!res_pw) {
    return std::unexpected{res_pw.error()};
  }
  return write_file_impl(pth_file, wwb_source, e_mode, &*res_pw);
}

}
