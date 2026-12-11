module cppxls.xls;

import std;
import cppxls.core;
import cppxls.formula;

namespace cppxls::xls {

namespace {

using core::f8_at;
using core::u1_at;
using core::u2_at;
using core::u4_at;

auto fn_src_collect(StrSource& src_state, std::size_t st_n)
    -> std::vector<std::byte> {
  std::vector<std::byte> vec_out{};
  vec_out.reserve(st_n);
  while (vec_out.size() < st_n) {
    const auto opt_byte{src_get_u8(src_state)};
    if (!opt_byte) {
      break;
    }
    vec_out.push_back(static_cast<std::byte>(*opt_byte));
  }
  return vec_out;
}

struct RgceSegment {
  std::span<const std::byte> sp_rgce{};
  std::span<const std::byte> sp_arr{};
  std::size_t st_next{0};
};

[[nodiscard]] auto fn_rgce_segment(RecCursor& rcur_scan,
                                   std::span<const std::byte> sp_stream,
                                   std::span<const std::byte> sp_body,
                                   std::size_t st_head, std::uint32_t u4_count,
                                   std::vector<std::byte>& vec_store)
    -> std::optional<RgceSegment> {
  if (st_head + std::size_t{u4_count} <= sp_body.size()) {
    return RgceSegment{.sp_rgce = sp_body.subspan(st_head, u4_count),
                       .sp_arr =
                           sp_body.subspan(st_head + std::size_t{u4_count}),
                       .st_next = rcur_scan.st_pos};
  }
  StrSource src_state{.sp_stream = sp_stream,
                .st_next = rcur_scan.st_pos,
                .sp_cur = sp_body,
                .st_pos = st_head,
                .b_unicode = false,
                .b_bad = false,
                .b_chars = false};
  vec_store.reserve(u4_count);
  while (vec_store.size() < u4_count) {
    const auto opt_byte{src_get_u8(src_state)};
    if (!opt_byte) {
      return std::nullopt;
    }
    vec_store.push_back(static_cast<std::byte>(*opt_byte));
  }
  return RgceSegment{.sp_rgce = vec_store,
                     .sp_arr = src_state.sp_cur.subspan(src_state.st_pos),
                     .st_next = src_state.st_next};
}

[[nodiscard]] auto rk_to_double(std::uint32_t u4_rk) -> double {
  double fp8_out{0.0};
  if ((u4_rk & 0x02) != 0) {
    fp8_out = static_cast<double>(
        static_cast<std::int32_t>(u4_rk) >> 2);
  } else {
    const std::uint64_t u8_bits{static_cast<std::uint64_t>(u4_rk & 0xFFFFFFFC)
                                << 32};
    fp8_out = std::bit_cast<double>(u8_bits);
  }
  if ((u4_rk & 0x01) != 0) {
    fp8_out /= 100.0;
  }
  return fp8_out;
}

[[nodiscard]] auto is_cell_record(core::Record e_id) -> bool {
  switch (e_id) {
    case core::Record::kFormula:
    case core::Record::kFormulaAlt:
    case core::Record::kNumber:
    case core::Record::kRk:
    case core::Record::kMulRk:
    case core::Record::kMulBlank:
    case core::Record::kLabel:
    case core::Record::kLabelSst:
    case core::Record::kBlank:
    case core::Record::kBoolErr:
    case core::Record::kRString:
      return true;
    default:
      return false;
  }
}

struct PendCell {
  std::uint32_t u4_col{0};
  bool b_span{false};
  core::Cell cell_value{};
};

struct SharedPend {
  std::uint32_t u4_row{0};
  std::uint32_t u4_col{0};
  std::uint32_t u4_base_row{0};
  std::uint32_t u4_base_col{0};
};

struct SharedDef {
  std::string str_template{};
  std::vector<std::byte> vec_rgce{};
  std::vector<std::byte> vec_tail{};
  bool b_shift{false};
};

struct SheetState {
  const core::Workbook& wb_source;
  std::span<const std::byte> sp_stream{};
  RecCursor& rcur_scan;
  core::Worksheet ws_out{};
  std::unordered_map<std::uint32_t, std::vector<PendCell>> map_pend{};
  std::vector<SharedPend> vec_shared_pend{};
  std::unordered_map<std::uint32_t, SharedDef> map_shared{};
  std::uint16_t u2_maxrow{0};
  std::uint32_t u4_maxcol{0};
  bool b_pending_string{false};
  std::uint16_t u2_pending_row{0};
  std::uint16_t u2_pending_col{0};
};

auto fn_pend_add(SheetState& sh_state, std::uint32_t u4_row,
                 std::uint32_t u4_col, bool b_span) -> core::Cell* {
  PendCell& pcell_new{sh_state.map_pend[u4_row].emplace_back()};
  pcell_new.u4_col = u4_col;
  pcell_new.b_span = b_span;
  pcell_new.cell_value.u4_row = u4_row;
  pcell_new.cell_value.u4_col = u4_col;
  return &pcell_new.cell_value;
}

auto fn_store(SheetState& sh_state, std::uint32_t u4_row, std::uint32_t u4_col,
              bool b_span) -> core::Cell* {
  if (u4_row >= sh_state.ws_out.vec_rows.size()) {
    sh_state.ws_out.vec_rows.resize(u4_row + 1);
  }
  if (sh_state.map_pend.find(u4_row) != sh_state.map_pend.end()) {
    return fn_pend_add(sh_state, u4_row, u4_col, b_span);
  }
  std::vector<core::Cell>& vec_cells{
      sh_state.ws_out.vec_rows[u4_row].vec_cells};
  if (vec_cells.empty() || vec_cells.back().u4_col < u4_col) {
    core::Cell& cell_new{vec_cells.emplace_back()};
    cell_new.u4_row = u4_row;
    cell_new.u4_col = u4_col;
    return &cell_new;
  }
  const auto it_find{std::lower_bound(
      vec_cells.begin(), vec_cells.end(), u4_col,
      [](const core::Cell& cell_source, std::uint32_t u4_key) {
        return cell_source.u4_col < u4_key;
      })};
  if (it_find != vec_cells.end() && it_find->u4_col == u4_col) {
    return &*it_find;
  }
  return fn_pend_add(sh_state, u4_row, u4_col, b_span);
}

auto fn_find(SheetState& sh_state, std::uint32_t u4_row, std::uint32_t u4_col)
    -> core::Cell* {
  const auto it_pend{sh_state.map_pend.find(u4_row)};
  if (it_pend != sh_state.map_pend.end()) {
    core::Cell* p_last{nullptr};
    for (PendCell& pcell_cur : it_pend->second) {
      if (pcell_cur.u4_col == u4_col && !pcell_cur.b_span) {
        p_last = &pcell_cur.cell_value;
      }
    }
    if (p_last != nullptr) {
      return p_last;
    }
  }
  if (u4_row >= sh_state.ws_out.vec_rows.size()) {
    return nullptr;
  }
  std::vector<core::Cell>& vec_cells{
      sh_state.ws_out.vec_rows[u4_row].vec_cells};
  const auto it_find{
      std::lower_bound(vec_cells.begin(), vec_cells.end(), u4_col,
                       [](const core::Cell& cell_source, std::uint32_t u4_key) {
                         return cell_source.u4_col < u4_key;
                       })};
  if (it_find != vec_cells.end() && it_find->u4_col == u4_col) {
    return &*it_find;
  }
  return nullptr;
}

auto fn_reset(core::Cell& cell_target) -> void {
  cell_target.opt_str.reset();
  cell_target.opt_formula.reset();
  cell_target.u4_sst = core::kU4SstNone;
  cell_target.fp8_value = 0.0;
  cell_target.b_bool = false;
  cell_target.b_err = false;
}

auto fn_shared_key(std::uint32_t u4_row, std::uint32_t u4_col)
    -> std::uint32_t {
  return (static_cast<std::uint32_t>(u4_row) << 16) | u4_col;
}

auto fn_sheet_on_row(SheetState& sh_state,
                     std::span<const std::byte> sp_body) -> void {
  if (sp_body.size() >= 2) {
    sh_state.u2_maxrow = std::max(sh_state.u2_maxrow, u2_at(sp_body, 0));
    sh_state.ws_out.b_empty = false;
  }
}

auto fn_sheet_touch_cell(SheetState& sh_state, core::Record e_id,
                         std::span<const std::byte> sp_body) -> void {
  if (is_cell_record(e_id) && sp_body.size() >= 4) {
    sh_state.ws_out.b_empty = false;
    sh_state.b_pending_string = false;
    sh_state.u2_maxrow = std::max(sh_state.u2_maxrow, u2_at(sp_body, 0));
    if (e_id == core::Record::kMulRk || e_id == core::Record::kMulBlank) {
      if (sp_body.size() >= 6) {
        sh_state.u4_maxcol = std::max(
            sh_state.u4_maxcol,
            static_cast<std::uint32_t>(u2_at(sp_body, sp_body.size() - 2)));
      }
    } else {
      sh_state.u4_maxcol = std::max(
          sh_state.u4_maxcol, static_cast<std::uint32_t>(u2_at(sp_body, 2)));
    }
  }
}

auto fn_sheet_cell_text(SheetState& sh_state,
                        std::span<const std::byte> sp_body,
                        std::size_t st_cch_off, std::size_t st_off,
                        core::Cell& cell_target) -> void {
  const std::uint16_t u2_cch{u2_at(sp_body, st_cch_off)};
  if (sh_state.wb_source.b_biff5) {
    if (sp_body.size() >= st_off + std::size_t{u2_cch}) {
      cell_target.opt_str = core::decode_8bit_span(
          sp_body.subspan(st_off, u2_cch), sh_state.wb_source.u2_codepage);
    } else {
      StrSource src_state{.sp_stream = sh_state.sp_stream,
                    .st_next = sh_state.rcur_scan.st_pos,
                    .sp_cur = sp_body,
                    .st_pos = st_off,
                    .b_unicode = false,
                    .b_bad = false,
                    .b_chars = false};
      const std::vector<std::byte> vec_raw{
          fn_src_collect(src_state, u2_cch)};
      if (!src_state.b_bad && vec_raw.size() == u2_cch) {
        cell_target.opt_str =
            core::decode_8bit_span(vec_raw, sh_state.wb_source.u2_codepage);
        sh_state.rcur_scan.st_pos = src_state.st_next;
      }
    }
  } else if (sp_body.size() < st_off + 1) {
    if (u2_cch == 0) {
      cell_target.opt_str = std::string{};
    }
  } else {
    const std::uint8_t u1_flags{u1_at(sp_body, st_off)};
    const std::size_t st_chars{(u1_flags & 0x01) != 0 ? std::size_t{u2_cch} * 2
                                                      : std::size_t{u2_cch}};
    if (sp_body.size() >= st_off + 1 + st_chars) {
      cell_target.opt_str =
          (u1_flags & 0x01) != 0
              ? core::decode_utf16_span(sp_body.subspan(st_off + 1, st_chars))
              : core::decode_latin1_span(sp_body.subspan(st_off + 1, st_chars));
    } else {
      StrSource src_state{.sp_stream = sh_state.sp_stream,
                    .st_next = sh_state.rcur_scan.st_pos,
                    .sp_cur = sp_body,
                    .st_pos = st_off + 1,
                    .b_unicode = (u1_flags & 0x01) != 0,
                    .b_bad = false,
                    .b_chars = true};
      const std::string str_out{read_xl_string(
          src_state, u2_cch, static_cast<std::uint8_t>(u1_flags & 0x01))};
      if (!src_state.b_bad) {
        cell_target.opt_str = str_out;
        sh_state.rcur_scan.st_pos = src_state.st_next;
      }
    }
  }
}

auto fn_sheet_formula_rpn(SheetState& sh_state,
                          std::span<const std::byte> sp_body,
                          std::uint32_t u4_row, std::uint32_t u4_col,
                          core::Cell& cell_target) -> void {
  const std::uint32_t u4_cce{
      sp_body.size() >= 22 ? static_cast<std::uint32_t>(u2_at(sp_body, 20))
                           : 0U};
  if (u4_cce > 0 && sp_body.size() >= 22) {
    std::vector<std::byte> vec_store{};
    const auto opt_seg{fn_rgce_segment(sh_state.rcur_scan, sh_state.sp_stream,
                                       sp_body, 22, u4_cce, vec_store)};
    if (!opt_seg) {
      return;
    }
    sh_state.rcur_scan.st_pos = opt_seg->st_next;
    const auto opt_dec{formula::decode_rpn(
        opt_seg->sp_rgce, u4_row, u4_col, sh_state.wb_source.b_biff5,
        opt_seg->sp_arr, sh_state.wb_source.u2_codepage)};
    if (opt_dec) {
      if (opt_dec->b_shared) {
        sh_state.vec_shared_pend.push_back(SharedPend{
            u4_row, u4_col, opt_dec->u4_base_row, opt_dec->u4_base_col});
      } else {
        cell_target.opt_formula = std::move(opt_dec->str_formula);
      }
    }
  }
}

auto fn_sheet_on_formula(SheetState& sh_state,
                         std::span<const std::byte> sp_body) -> void {
  if (sp_body.size() < 16) {
    return;
  }
  const std::uint32_t u4_row{u2_at(sp_body, 0)};
  const std::uint32_t u4_col{u2_at(sp_body, 2)};
  if (core::Cell* p_cell{fn_store(sh_state, u4_row, u4_col, false)}) {
    fn_reset(*p_cell);
    if (!sh_state.vec_shared_pend.empty()) {
      std::erase_if(
          sh_state.vec_shared_pend, [&](const SharedPend& pend_source) {
            return pend_source.u4_row == u4_row && pend_source.u4_col == u4_col;
          });
    }
    p_cell->e_id = core::Record::kFormula;
    p_cell->u2_xf = u2_at(sp_body, 4);
    if (u2_at(sp_body, 12) == 0xFFFF) {
      const std::uint8_t u1_kind{u1_at(sp_body, 6)};
      if (u1_kind == 0) {
        p_cell->opt_str = std::string{};
        sh_state.b_pending_string = true;
        sh_state.u2_pending_row = u4_row;
        sh_state.u2_pending_col = u4_col;
      } else if (u1_kind == 1) {
        p_cell->b_bool = true;
        p_cell->fp8_value = (u1_at(sp_body, 7) & 0x01) != 0 ? 1.0 : 0.0;
      } else {
        p_cell->b_err = true;
        p_cell->e_errcode = static_cast<core::CellErr>(u1_at(sp_body, 7));
      }
    } else {
      p_cell->fp8_value = f8_at(sp_body, 6);
    }
    fn_sheet_formula_rpn(sh_state, sp_body, u4_row, u4_col, *p_cell);
  }
}

auto fn_sheet_on_shareddef(SheetState& sh_state,
                           std::span<const std::byte> sp_body,
                           std::size_t st_head, std::size_t st_cce_off,
                           bool b_shift) -> void {
  if (sp_body.size() >= st_head) {
    const std::uint16_t u2_r1{u2_at(sp_body, 0)};
    const std::uint16_t u2_c1{u1_at(sp_body, 4)};
    const std::uint32_t u4_cce{u2_at(sp_body, st_cce_off)};
    if (u4_cce > 0) {
      std::vector<std::byte> vec_store{};
      const auto opt_seg{fn_rgce_segment(sh_state.rcur_scan, sh_state.sp_stream,
                                         sp_body, st_head, u4_cce, vec_store)};
      if (!opt_seg) {
        return;
      }
      sh_state.rcur_scan.st_pos = opt_seg->st_next;
      const auto opt_dec{formula::decode_rpn(
          opt_seg->sp_rgce, u2_r1, u2_c1, sh_state.wb_source.b_biff5,
          opt_seg->sp_arr, sh_state.wb_source.u2_codepage)};
      if (opt_dec && !opt_dec->str_formula.empty()) {
        SharedDef sdef_out{};
        sdef_out.b_shift = b_shift;
        sdef_out.str_template = std::move(opt_dec->str_formula);
        sdef_out.vec_rgce.assign(opt_seg->sp_rgce.begin(),
                                 opt_seg->sp_rgce.end());
        sdef_out.vec_tail.assign(opt_seg->sp_arr.begin(),
                                 opt_seg->sp_arr.end());
        sh_state.map_shared[fn_shared_key(u2_r1, u2_c1)] = std::move(sdef_out);
      }
    }
  }
}

auto fn_sheet_on_defcolwidth(SheetState& sh_state,
                             std::span<const std::byte> sp_body) -> void {
  if (sp_body.size() >= 2) {
    sh_state.ws_out.u2_defcolwidth = u2_at(sp_body, 0);
  }
}

auto fn_sheet_on_colinfo(SheetState& sh_state,
                        std::span<const std::byte> sp_body) -> void {
  if (sp_body.size() >= 12) {
    sh_state.ws_out.vec_colinfo.push_back(core::ColInfoRec{
        u2_at(sp_body, 0), u2_at(sp_body, 2), u2_at(sp_body, 4),
        u2_at(sp_body, 6), static_cast<core::ColFlags>(u2_at(sp_body, 8))});
  }
}

auto fn_sheet_on_mergedcells(SheetState& sh_state,
                            std::span<const std::byte> sp_body) -> void {
  if (sp_body.size() < 2) {
    return;
  }
  const std::uint16_t u2_count{u2_at(sp_body, 0)};
  for (std::uint32_t u4_n{0}; u4_n < u2_count; ++u4_n) {
    const std::size_t st_off{2 + std::size_t{u4_n} * 8};
    if (st_off + 8 > sp_body.size()) {
      break;
    }
    const std::uint16_t u2_r1{u2_at(sp_body, st_off)};
    const std::uint16_t u2_r2{u2_at(sp_body, st_off + 2)};
    const std::uint16_t u2_c1{u2_at(sp_body, st_off + 4)};
    const std::uint16_t u2_c2{u2_at(sp_body, st_off + 6)};
    if (u2_r2 < u2_r1 || u2_c2 < u2_c1) {
      continue;
    }
    sh_state.u2_maxrow = std::max(sh_state.u2_maxrow, u2_r2);
    sh_state.u4_maxcol =
        std::max(sh_state.u4_maxcol, static_cast<std::uint32_t>(u2_c2));
    sh_state.ws_out.b_empty = false;
    sh_state.ws_out.vec_merges.push_back(
        core::MergeRange{u2_r1, u2_r2, u2_c1, u2_c2});
    if (core::Cell* p_cell{fn_store(sh_state, u2_r1, u2_c1, true)}) {
      p_cell->u4_rowspan = u2_r2 - u2_r1 + 1;
      p_cell->u4_colspan = u2_c2 - u2_c1 + 1;
    }
  }
}

auto fn_sheet_flush_pend(SheetState& sh_state) -> void {
  for (auto& [u4_row_key, vec_pend] : sh_state.map_pend) {
    std::stable_sort(vec_pend.begin(), vec_pend.end(),
                     [](const PendCell& pcell_a, const PendCell& pcell_b) {
                       return pcell_a.u4_col < pcell_b.u4_col;
                     });
    std::vector<core::Cell>& vec_main{
        sh_state.ws_out.vec_rows[u4_row_key].vec_cells};
    std::vector<core::Cell> vec_out{};
    vec_out.reserve(vec_main.size() + vec_pend.size());
    std::size_t st_m{0};
    std::size_t st_p{0};
    while (st_p < vec_pend.size()) {
      const std::uint32_t u4_col{vec_pend[st_p].u4_col};
      std::size_t st_run_end{st_p};
      while (st_run_end < vec_pend.size() &&
             vec_pend[st_run_end].u4_col == u4_col) {
        ++st_run_end;
      }
      while (st_m < vec_main.size() && vec_main[st_m].u4_col < u4_col) {
        vec_out.push_back(vec_main[st_m]);
        ++st_m;
      }
      const core::Cell* p_val{nullptr};
      const core::Cell* p_span{nullptr};
      for (std::size_t st_i{st_p}; st_i < st_run_end; ++st_i) {
        if (vec_pend[st_i].b_span) {
          p_span = &vec_pend[st_i].cell_value;
        } else {
          p_val = &vec_pend[st_i].cell_value;
        }
      }
      const core::Cell* p_main_same{nullptr};
      if (st_m < vec_main.size() && vec_main[st_m].u4_col == u4_col) {
        p_main_same = &vec_main[st_m];
        ++st_m;
      }
      core::Cell cell_out{};
      if (p_val != nullptr) {
        cell_out = *p_val;
      } else if (p_main_same != nullptr) {
        cell_out = *p_main_same;
      } else if (p_span != nullptr) {
        cell_out = *p_span;
      }
      if (p_span != nullptr) {
        cell_out.u4_rowspan = p_span->u4_rowspan;
        cell_out.u4_colspan = p_span->u4_colspan;
      } else if (p_val != nullptr && p_main_same != nullptr) {
        cell_out.u4_rowspan = p_main_same->u4_rowspan;
        cell_out.u4_colspan = p_main_same->u4_colspan;
      }
      vec_out.push_back(std::move(cell_out));
      st_p = st_run_end;
    }
    while (st_m < vec_main.size()) {
      vec_out.push_back(vec_main[st_m]);
      ++st_m;
    }
    vec_main = std::move(vec_out);
  }
}

auto fn_sheet_fill_shared(SheetState& sh_state) -> void {
  for (const SharedPend& pend_source : sh_state.vec_shared_pend) {
    const auto it_find{sh_state.map_shared.find(
        fn_shared_key(pend_source.u4_base_row, pend_source.u4_base_col))};
    if (it_find == sh_state.map_shared.end()) {
      continue;
    }
    if (pend_source.u4_row >= sh_state.ws_out.vec_rows.size()) {
      continue;
    }
    std::vector<core::Cell>& vec_cells{
        sh_state.ws_out.vec_rows[pend_source.u4_row].vec_cells};
    const auto it_cell{std::lower_bound(
        vec_cells.begin(), vec_cells.end(), pend_source.u4_col,
        [](const core::Cell& cell_source, std::uint16_t u2_key) {
          return cell_source.u4_col < u2_key;
        })};
    if (it_cell != vec_cells.end() && it_cell->u4_col == pend_source.u4_col &&
        it_cell->e_id == core::Record::kFormula) {
      if (it_find->second.b_shift) {
        const auto opt_member{formula::decode_rpn_member(
            it_find->second.vec_rgce, pend_source.u4_row, pend_source.u4_col,
            pend_source.u4_base_row, pend_source.u4_base_col,
            sh_state.wb_source.b_biff5, sh_state.wb_source.u2_codepage,
            it_find->second.vec_tail)};
        it_cell->opt_formula = opt_member && !opt_member->str_formula.empty()
                                   ? std::move(opt_member->str_formula)
                                   : it_find->second.str_template;
      } else {
        it_cell->opt_formula = it_find->second.str_template;
      }
    }
  }
}

}

auto rec_next(RecCursor& rcur_scan) -> std::optional<RecView> {
  if (rcur_scan.b_bad ||
      rcur_scan.st_pos + kStRecHeader > rcur_scan.sp_stream.size()) {
    return std::nullopt;
  }
  const std::uint16_t u2_id{u2_at(rcur_scan.sp_stream, rcur_scan.st_pos)};
  const std::uint16_t u2_len{u2_at(rcur_scan.sp_stream, rcur_scan.st_pos + 2)};
  rcur_scan.st_pos += kStRecHeader;
  if (rcur_scan.st_pos + u2_len > rcur_scan.sp_stream.size()) {
    rcur_scan.b_bad = true;
    return std::nullopt;
  }
  RecView view_out{static_cast<core::Record>(u2_id),
                   rcur_scan.sp_stream.subspan(rcur_scan.st_pos, u2_len)};
  rcur_scan.st_pos += u2_len;
  return view_out;
}

auto parse_worksheet(const core::Workbook& wb_source, std::size_t st_idx)
    -> core::Result<core::Worksheet> {
  if (st_idx >= wb_source.vec_sheets.size()) {
    return core::fail(core::ErrorCode::kInvalid,
                      "worksheet index out of range");
  }
  if (wb_source.vec_sheets[st_idx].e_type != core::SheetKind::kWorksheet) {
    return core::fail(core::ErrorCode::kParse, "not a worksheet substream");
  }
  const std::uint32_t u4_pos{wb_source.vec_sheets[st_idx].u4_filepos};
  if (u4_pos >= wb_source.vec_stream.size()) {
    return core::fail(core::ErrorCode::kParse, "worksheet offset out of range");
  }
  const std::span<const std::byte> sp_stream{wb_source.vec_stream};
  RecCursor rcur_scan{.sp_stream = sp_stream, .st_pos = u4_pos, .b_bad = false};
  const auto opt_bof{rec_next(rcur_scan)};
  if (!opt_bof || opt_bof->e_id != core::Record::kBof) {
    return core::fail(core::ErrorCode::kParse, "worksheet bof missing");
  }
  if (opt_bof->sp_body.size() < 4 || u2_at(opt_bof->sp_body, 2) != 0x0010) {
    return core::fail(core::ErrorCode::kParse, "not a worksheet bof");
  }

  SheetState sh_state{
      .wb_source = wb_source, .sp_stream = sp_stream, .rcur_scan = rcur_scan};

  while (true) {
    const auto opt_rec{rec_next(sh_state.rcur_scan)};
    if (!opt_rec || opt_rec->e_id == core::Record::kEof) {
      break;
    }
    const core::Record e_id{opt_rec->e_id};
    const std::span<const std::byte> sp_body{opt_rec->sp_body};
    if (e_id == core::Record::kRow) {
      fn_sheet_on_row(sh_state, sp_body);
      continue;
    }
    fn_sheet_touch_cell(sh_state, e_id, sp_body);
    switch (e_id) {
      case core::Record::kNumber: {
        if (sp_body.size() < 14) {
          break;
        }
        if (core::Cell* p_cell{fn_store(sh_state, u2_at(sp_body, 0),
                                        u2_at(sp_body, 2), false)}) {
          fn_reset(*p_cell);
          p_cell->e_id = core::Record::kNumber;
          p_cell->u2_xf = u2_at(sp_body, 4);
          p_cell->fp8_value = f8_at(sp_body, 6);
        }
        break;
      }
      case core::Record::kRk: {
        if (sp_body.size() < 10) {
          break;
        }
        if (core::Cell* p_cell{fn_store(sh_state, u2_at(sp_body, 0),
                                        u2_at(sp_body, 2), false)}) {
          fn_reset(*p_cell);
          p_cell->e_id = core::Record::kRk;
          p_cell->u2_xf = u2_at(sp_body, 4);
          p_cell->fp8_value = rk_to_double(u4_at(sp_body, 6));
        }
        break;
      }
      case core::Record::kMulRk: {
        if (sp_body.size() < 6) {
          break;
        }
        const std::uint32_t u4_row{u2_at(sp_body, 0)};
        const std::uint32_t u4_first{u2_at(sp_body, 2)};
        const std::uint32_t u4_last{u2_at(sp_body, sp_body.size() - 2)};
        for (std::uint32_t u4_c{u4_first}; u4_c <= u4_last; ++u4_c) {
          const std::size_t st_off{4 + std::size_t{u4_c - u4_first} * 6};
          if (st_off + 6 > sp_body.size() - 2) {
            break;
          }
          if (core::Cell* p_cell{
                  fn_store(sh_state, u4_row,
                           static_cast<std::uint16_t>(u4_c), false)}) {
            fn_reset(*p_cell);
            p_cell->e_id = core::Record::kRk;
            p_cell->u2_xf = u2_at(sp_body, st_off);
            p_cell->fp8_value = rk_to_double(u4_at(sp_body, st_off + 2));
          }
        }
        break;
      }
      case core::Record::kMulBlank: {
        if (sp_body.size() < 6) {
          break;
        }
        const std::uint32_t u4_row{u2_at(sp_body, 0)};
        const std::uint32_t u4_first{u2_at(sp_body, 2)};
        const std::uint32_t u4_last{u2_at(sp_body, sp_body.size() - 2)};
        for (std::uint32_t u4_c{u4_first}; u4_c <= u4_last; ++u4_c) {
          const std::size_t st_off{4 + std::size_t{u4_c - u4_first} * 2};
          if (st_off + 2 > sp_body.size() - 2) {
            break;
          }
          if (core::Cell* p_cell{
                  fn_store(sh_state, u4_row,
                           static_cast<std::uint16_t>(u4_c), false)}) {
            fn_reset(*p_cell);
            p_cell->e_id = core::Record::kBlank;
            p_cell->u2_xf = u2_at(sp_body, st_off);
          }
        }
        break;
      }
      case core::Record::kBlank: {
        if (sp_body.size() < 6) {
          break;
        }
        if (core::Cell* p_cell{fn_store(sh_state, u2_at(sp_body, 0),
                                        u2_at(sp_body, 2), false)}) {
          fn_reset(*p_cell);
          p_cell->e_id = core::Record::kBlank;
          p_cell->u2_xf = u2_at(sp_body, 4);
        }
        break;
      }
      case core::Record::kLabelSst: {
        if (sp_body.size() < 10) {
          break;
        }
        const std::uint32_t u4_idx{u4_at(sp_body, 6)};
        if (core::Cell* p_cell{fn_store(sh_state, u2_at(sp_body, 0),
                                        u2_at(sp_body, 2), false)}) {
          fn_reset(*p_cell);
          p_cell->e_id = core::Record::kLabelSst;
          p_cell->u2_xf = u2_at(sp_body, 4);
          p_cell->u4_sst = u4_idx;
        }
        break;
      }
      case core::Record::kLabel:
      case core::Record::kRString: {
        if (sp_body.size() < 8) {
          break;
        }
        if (core::Cell* p_cell{fn_store(sh_state, u2_at(sp_body, 0),
                                        u2_at(sp_body, 2), false)}) {
          fn_reset(*p_cell);
          p_cell->e_id = core::Record::kLabel;
          p_cell->u2_xf = u2_at(sp_body, 4);
          fn_sheet_cell_text(sh_state, sp_body, 6, 8, *p_cell);
        }
        break;
      }
      case core::Record::kBoolErr: {
        if (sp_body.size() < 8) {
          break;
        }
        if (core::Cell* p_cell{fn_store(sh_state, u2_at(sp_body, 0),
                                        u2_at(sp_body, 2), false)}) {
          fn_reset(*p_cell);
          p_cell->e_id = core::Record::kBoolErr;
          p_cell->u2_xf = u2_at(sp_body, 4);
          p_cell->b_err = u1_at(sp_body, 7) != 0;
          if (p_cell->b_err) {
            p_cell->e_errcode = static_cast<core::CellErr>(u1_at(sp_body, 6));
          } else {
            p_cell->b_bool = true;
            p_cell->fp8_value = u1_at(sp_body, 6) != 0 ? 1.0 : 0.0;
          }
        }
        break;
      }
      case core::Record::kFormula:
      case core::Record::kFormulaAlt:
        fn_sheet_on_formula(sh_state, sp_body);
        break;
      case core::Record::kSharedFmla:
        fn_sheet_on_shareddef(sh_state, sp_body, 10, 8, true);
        break;
      case core::Record::kArray:
        fn_sheet_on_shareddef(sh_state, sp_body, 14, 12, false);
        break;
      case core::Record::kString: {
        if (sh_state.b_pending_string && sp_body.size() >= 2) {
          core::Cell* p_str{fn_find(sh_state, sh_state.u2_pending_row,
                                    sh_state.u2_pending_col)};
          if (p_str != nullptr) {
            fn_sheet_cell_text(sh_state, sp_body, 0, 2, *p_str);
          }
        }
        sh_state.b_pending_string = false;
        break;
      }
      case core::Record::kDefColWidth:
        fn_sheet_on_defcolwidth(sh_state, sp_body);
        break;
      case core::Record::kColInfo:
        fn_sheet_on_colinfo(sh_state, sp_body);
        break;
      case core::Record::kMergedCells:
        fn_sheet_on_mergedcells(sh_state, sp_body);
        break;
      default:
        break;
    }
  }
  if (sh_state.rcur_scan.b_bad) {
    return core::fail(core::ErrorCode::kParse, "record body truncated");
  }

  fn_sheet_flush_pend(sh_state);
  fn_sheet_fill_shared(sh_state);

  sh_state.ws_out.u4_maxcol = sh_state.u4_maxcol;
  if (!sh_state.ws_out.b_empty &&
      sh_state.ws_out.vec_rows.size() <= sh_state.u2_maxrow) {
    sh_state.ws_out.vec_rows.resize(
        static_cast<std::size_t>(sh_state.u2_maxrow) + 1);
  }
  for (std::size_t st_r{0}; st_r < sh_state.ws_out.vec_rows.size(); ++st_r) {
    sh_state.ws_out.vec_rows[st_r].u4_index = static_cast<std::uint32_t>(st_r);
  }
  return std::move(sh_state.ws_out);
}

}
