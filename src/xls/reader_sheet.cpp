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

auto fn_src_collect(StrSource& src, std::size_t st_n)
    -> std::vector<std::byte> {
  std::vector<std::byte> vec_out;
  vec_out.reserve(st_n);
  while (vec_out.size() < st_n) {
    const auto o_byte{src_get_u8(src)};
    if (!o_byte) {
      break;
    }
    vec_out.push_back(static_cast<std::byte>(*o_byte));
  }
  return vec_out;
}

struct SpliceRgce {
  std::vector<std::byte> vec_rgce{};
  std::span<const std::byte> sp_tail{};
  std::size_t st_next{0};
};

auto fn_splice_rgce(RecCursor& cur, std::span<const std::byte> sp_stream,
                    std::span<const std::byte> sp_body, std::size_t st_off,
                    std::uint32_t u4_count) -> std::optional<SpliceRgce> {
  StrSource src{.sp_stream = sp_stream,
                .st_next = cur.st_pos,
                .sp_cur = sp_body,
                .st_pos = st_off,
                .b_unicode = false,
                .b_bad = false,
                .b_chars = false};
  SpliceRgce out;
  out.vec_rgce.reserve(u4_count);
  while (out.vec_rgce.size() < u4_count) {
    const auto o_byte{src_get_u8(src)};
    if (!o_byte) {
      return std::nullopt;
    }
    out.vec_rgce.push_back(static_cast<std::byte>(*o_byte));
  }
  out.sp_tail = src.sp_cur.subspan(src.st_pos);
  out.st_next = src.st_next;
  return out;
}

[[nodiscard]] auto rk_to_double(std::uint32_t u4_rk) -> double {
  double fp8_out{0.0};
  if ((u4_rk & 0x02) != 0) {
    fp8_out = static_cast<double>(
        static_cast<std::int32_t>(u4_rk) >> 2);
  } else {
    const std::uint64_t ku8_bits{
        static_cast<std::uint64_t>(u4_rk & 0xFFFFFFFC) << 32};
    fp8_out = std::bit_cast<double>(ku8_bits);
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
  const core::Workbook& wb;
  std::span<const std::byte> sp_stream{};
  RecCursor& cur;
  core::Worksheet ws{};
  std::unordered_map<std::uint32_t, std::vector<PendCell>> map_pend{};
  std::vector<SharedPend> vec_shared_pend{};
  std::unordered_map<std::uint32_t, SharedDef> map_shared{};
  std::uint16_t u2_maxrow{0};
  std::uint32_t u4_maxcol{0};
  bool b_pending_string{false};
  std::uint16_t u2_pending_row{0};
  std::uint16_t u2_pending_col{0};
};

auto fn_pend_add(SheetState& sh, std::uint32_t u4_row, std::uint32_t u4_col,
                 bool b_span) -> core::Cell* {
  PendCell& pend{sh.map_pend[u4_row].emplace_back()};
  pend.u4_col = u4_col;
  pend.b_span = b_span;
  pend.cell_value.u4_row = u4_row;
  pend.cell_value.u4_col = u4_col;
  return &pend.cell_value;
}

auto fn_store(SheetState& sh, std::uint32_t u4_row, std::uint32_t u4_col,
              bool b_span) -> core::Cell* {
  if (u4_row >= sh.ws.vec_rows.size()) {
    sh.ws.vec_rows.resize(u4_row + 1);
  }
  if (sh.map_pend.find(u4_row) != sh.map_pend.end()) {
    return fn_pend_add(sh, u4_row, u4_col, b_span);
  }
  std::vector<core::Cell>& vec_cells{sh.ws.vec_rows[u4_row].vec_cells};
  if (vec_cells.empty() || vec_cells.back().u4_col < u4_col) {
    core::Cell& cell{vec_cells.emplace_back()};
    cell.u4_row = u4_row;
    cell.u4_col = u4_col;
    return &cell;
  }
  const auto it_find{std::lower_bound(
      vec_cells.begin(), vec_cells.end(), u4_col,
      [](const core::Cell& cell, std::uint32_t ku4_key) {
        return cell.u4_col < ku4_key;
      })};
  if (it_find != vec_cells.end() && it_find->u4_col == u4_col) {
    return &*it_find;
  }
  return fn_pend_add(sh, u4_row, u4_col, b_span);
}

auto fn_find(SheetState& sh, std::uint32_t u4_row, std::uint32_t u4_col)
    -> core::Cell* {
  const auto it_pend{sh.map_pend.find(u4_row)};
  if (it_pend != sh.map_pend.end()) {
    core::Cell* p_last{nullptr};
    for (PendCell& pend : it_pend->second) {
      if (pend.u4_col == u4_col && !pend.b_span) {
        p_last = &pend.cell_value;
      }
    }
    if (p_last != nullptr) {
      return p_last;
    }
  }
  if (u4_row >= sh.ws.vec_rows.size()) {
    return nullptr;
  }
  std::vector<core::Cell>& vec_cells{sh.ws.vec_rows[u4_row].vec_cells};
  const auto it_find{std::lower_bound(
      vec_cells.begin(), vec_cells.end(), u4_col,
      [](const core::Cell& cell, std::uint32_t ku4_key) {
        return cell.u4_col < ku4_key;
      })};
  if (it_find != vec_cells.end() && it_find->u4_col == u4_col) {
    return &*it_find;
  }
  return nullptr;
}

auto fn_reset(core::Cell& cell) -> void {
  cell.opt_str.reset();
  cell.opt_formula.reset();
  cell.u4_sst = core::kU4SstNone;
  cell.fp8_value = 0.0;
  cell.b_bool = false;
  cell.b_err = false;
}

auto fn_shared_key(std::uint32_t u4_row, std::uint32_t u4_col)
    -> std::uint32_t {
  return (static_cast<std::uint32_t>(u4_row) << 16) | u4_col;
}

auto fn_sheet_on_row(SheetState& sh, std::span<const std::byte> sp) -> void {
  if (sp.size() >= 2) {
    sh.u2_maxrow = std::max(sh.u2_maxrow, u2_at(sp, 0));
    sh.ws.b_empty = false;
  }
}

auto fn_sheet_touch_cell(SheetState& sh, core::Record e_id,
                         std::span<const std::byte> sp) -> void {
  if (is_cell_record(e_id) && sp.size() >= 4) {
    sh.ws.b_empty = false;
    sh.b_pending_string = false;
    sh.u2_maxrow = std::max(sh.u2_maxrow, u2_at(sp, 0));
    if (e_id == core::Record::kMulRk || e_id == core::Record::kMulBlank) {
      if (sp.size() >= 6) {
        sh.u4_maxcol = std::max(
            sh.u4_maxcol,
            static_cast<std::uint32_t>(u2_at(sp, sp.size() - 2)));
      }
    } else {
      sh.u4_maxcol =
          std::max(sh.u4_maxcol, static_cast<std::uint32_t>(u2_at(sp, 2)));
    }
  }
}

auto fn_sheet_label_text(SheetState& sh, std::span<const std::byte> sp,
                         core::Cell& cell) -> void {
  const std::uint16_t ku2_cch{u2_at(sp, 6)};
  if (sh.wb.b_biff5) {
    if (sp.size() >= 8 + std::size_t{ku2_cch}) {
      cell.opt_str = core::decode_8bit_span(
          sp.subspan(8, ku2_cch), sh.wb.u2_codepage);
    } else {
      StrSource src{.sp_stream = sh.sp_stream,
                    .st_next = sh.cur.st_pos,
                    .sp_cur = sp,
                    .st_pos = 8,
                    .b_unicode = false,
                    .b_bad = false,
                    .b_chars = false};
      const std::vector<std::byte> vec_raw{
          fn_src_collect(src, ku2_cch)};
      if (!src.b_bad && vec_raw.size() == ku2_cch) {
        cell.opt_str = core::decode_8bit_span(vec_raw, sh.wb.u2_codepage);
        sh.cur.st_pos = src.st_next;
      }
    }
  } else if (sp.size() < 9) {
    if (ku2_cch == 0) {
      cell.opt_str = std::string{};
    }
  } else {
    const std::uint8_t ku1_flags{u1_at(sp, 8)};
    const std::size_t kst_chars{
        (ku1_flags & 0x01) != 0
            ? std::size_t{ku2_cch} * 2
            : std::size_t{ku2_cch}};
    if (sp.size() >= 9 + kst_chars) {
      cell.opt_str =
          (ku1_flags & 0x01) != 0
              ? core::decode_utf16_span(
                    sp.subspan(9, kst_chars))
              : core::decode_latin1_span(
                    sp.subspan(9, kst_chars));
    } else {
      StrSource src{.sp_stream = sh.sp_stream,
                    .st_next = sh.cur.st_pos,
                    .sp_cur = sp,
                    .st_pos = 9,
                    .b_unicode = (ku1_flags & 0x01) != 0,
                    .b_bad = false,
                    .b_chars = true};
      const std::string str_out{read_xl_string(
          src, ku2_cch,
          static_cast<std::uint8_t>(ku1_flags & 0x01))};
      if (!src.b_bad) {
        cell.opt_str = str_out;
        sh.cur.st_pos = src.st_next;
      }
    }
  }
}

auto fn_sheet_formula_rpn(SheetState& sh, std::span<const std::byte> sp,
                          std::uint32_t u4_row, std::uint32_t u4_col,
                          core::Cell& cell) -> void {
  const std::uint32_t ku4_cce{
      sp.size() >= 22 ? static_cast<std::uint32_t>(u2_at(sp, 20))
                      : 0U};
  if (ku4_cce > 0 && sp.size() >= 22) {
    std::optional<SpliceRgce> o_splice{};
    std::span<const std::byte> sp_rgce{};
    std::span<const std::byte> sp_arr{};
    if (sp.size() - 22 >= ku4_cce) {
      sp_rgce = sp.subspan(22, ku4_cce);
      sp_arr = sp.subspan(22 + std::size_t{ku4_cce});
    } else {
      o_splice = fn_splice_rgce(sh.cur, sh.sp_stream, sp, 22, ku4_cce);
      if (!o_splice) {
        return;
      }
      sp_rgce = o_splice->vec_rgce;
      sp_arr = o_splice->sp_tail;
      sh.cur.st_pos = o_splice->st_next;
    }
    const auto o_dec{formula::decode_rpn(
        sp_rgce, u4_row, u4_col, sh.wb.b_biff5, sp_arr,
        sh.wb.u2_codepage)};
    if (o_dec) {
      if (o_dec->b_shared) {
        sh.vec_shared_pend.push_back(SharedPend{
            u4_row, u4_col, o_dec->u4_base_row,
            o_dec->u4_base_col});
      } else {
        cell.opt_formula = std::move(o_dec->str_formula);
      }
    }
  }
}

auto fn_sheet_on_formula(SheetState& sh, std::span<const std::byte> sp)
    -> void {
  if (sp.size() < 16) {
    return;
  }
  const std::uint32_t ku4_row{u2_at(sp, 0)};
  const std::uint32_t ku4_col{u2_at(sp, 2)};
  if (core::Cell* p{fn_store(sh, ku4_row, ku4_col, false)}) {
    fn_reset(*p);
    if (!sh.vec_shared_pend.empty()) {
      std::erase_if(sh.vec_shared_pend,
                    [&](const SharedPend& pend) {
                      return pend.u4_row == ku4_row &&
                             pend.u4_col == ku4_col;
                    });
    }
    p->e_id = core::Record::kFormula;
    p->u2_xf = u2_at(sp, 4);
    if (u2_at(sp, 12) == 0xFFFF) {
      const std::uint8_t ku1_kind{u1_at(sp, 6)};
      if (ku1_kind == 0) {
        p->opt_str = std::string{};
        sh.b_pending_string = true;
        sh.u2_pending_row = ku4_row;
        sh.u2_pending_col = ku4_col;
      } else if (ku1_kind == 1) {
        p->b_bool = true;
        p->fp8_value = (u1_at(sp, 7) & 0x01) != 0 ? 1.0 : 0.0;
      } else {
        p->b_err = true;
        p->e_errcode = static_cast<core::CellErr>(u1_at(sp, 7));
      }
    } else {
      p->fp8_value = f8_at(sp, 6);
    }
    fn_sheet_formula_rpn(sh, sp, ku4_row, ku4_col, *p);
  }
}

auto fn_sheet_on_sharedfmla(SheetState& sh, std::span<const std::byte> sp)
    -> void {
  if (sp.size() >= 10) {
    const std::uint16_t ku2_r1{u2_at(sp, 0)};
    const std::uint16_t ku2_c1{u1_at(sp, 4)};
    const std::uint32_t ku4_cce{u2_at(sp, 8)};
    if (ku4_cce > 0) {
      std::optional<SpliceRgce> o_splice{};
      std::span<const std::byte> sp_rgce{};
      std::span<const std::byte> sp_arr{};
      if (10 + std::size_t{ku4_cce} <= sp.size()) {
        sp_rgce = sp.subspan(10, ku4_cce);
        sp_arr = sp.subspan(10 + std::size_t{ku4_cce});
      } else {
        o_splice = fn_splice_rgce(sh.cur, sh.sp_stream, sp, 10, ku4_cce);
        if (o_splice) {
          sp_rgce = o_splice->vec_rgce;
          sp_arr = o_splice->sp_tail;
          sh.cur.st_pos = o_splice->st_next;
        }
      }
      if (!sp_rgce.empty()) {
        const auto o_dec{formula::decode_rpn(
            sp_rgce, ku2_r1, ku2_c1, sh.wb.b_biff5, sp_arr,
            sh.wb.u2_codepage)};
        if (o_dec && !o_dec->str_formula.empty()) {
          SharedDef def;
          def.b_shift = true;
          def.str_template = std::move(o_dec->str_formula);
          def.vec_rgce.assign(sp_rgce.begin(), sp_rgce.end());
          def.vec_tail.assign(sp_arr.begin(), sp_arr.end());
          sh.map_shared[fn_shared_key(ku2_r1, ku2_c1)] = std::move(def);
        }
      }
    }
  }
}

auto fn_sheet_on_array(SheetState& sh, std::span<const std::byte> sp)
    -> void {
  if (sp.size() >= 14) {
    const std::uint16_t ku2_r1{u2_at(sp, 0)};
    const std::uint16_t ku2_c1{u1_at(sp, 4)};
    const std::uint32_t ku4_cce{u2_at(sp, 12)};
    if (ku4_cce > 0) {
      std::optional<SpliceRgce> o_splice{};
      std::span<const std::byte> sp_rgce{};
      std::span<const std::byte> sp_arr{};
      if (14 + std::size_t{ku4_cce} <= sp.size()) {
        sp_rgce = sp.subspan(14, ku4_cce);
        sp_arr = sp.subspan(14 + std::size_t{ku4_cce});
      } else {
        o_splice = fn_splice_rgce(sh.cur, sh.sp_stream, sp, 14, ku4_cce);
        if (o_splice) {
          sp_rgce = o_splice->vec_rgce;
          sp_arr = o_splice->sp_tail;
          sh.cur.st_pos = o_splice->st_next;
        }
      }
      if (!sp_rgce.empty()) {
        const auto o_dec{formula::decode_rpn(
            sp_rgce, ku2_r1, ku2_c1, sh.wb.b_biff5, sp_arr,
            sh.wb.u2_codepage)};
        if (o_dec && !o_dec->str_formula.empty()) {
          SharedDef def;
          def.b_shift = false;
          def.str_template = std::move(o_dec->str_formula);
          def.vec_rgce.assign(sp_rgce.begin(), sp_rgce.end());
          def.vec_tail.assign(sp_arr.begin(), sp_arr.end());
          sh.map_shared[fn_shared_key(ku2_r1, ku2_c1)] = std::move(def);
        }
      }
    }
  }
}

auto fn_sheet_string_text(SheetState& sh, std::span<const std::byte> sp,
                          core::Cell& cell) -> void {
  const std::uint16_t ku2_cch{u2_at(sp, 0)};
  if (sh.wb.b_biff5) {
    if (sp.size() >= 2 + std::size_t{ku2_cch}) {
      cell.opt_str = core::decode_8bit_span(
          sp.subspan(2, ku2_cch), sh.wb.u2_codepage);
    } else {
      StrSource src{.sp_stream = sh.sp_stream,
                    .st_next = sh.cur.st_pos,
                    .sp_cur = sp,
                    .st_pos = 2,
                    .b_unicode = false,
                    .b_bad = false,
                    .b_chars = false};
      const std::vector<std::byte> vec_raw{
          fn_src_collect(src, ku2_cch)};
      if (!src.b_bad && vec_raw.size() == ku2_cch) {
        cell.opt_str =
            core::decode_8bit_span(vec_raw, sh.wb.u2_codepage);
        sh.cur.st_pos = src.st_next;
      }
    }
  } else if (sp.size() < 3) {
    if (ku2_cch == 0) {
      cell.opt_str = std::string{};
    }
  } else {
    const std::uint8_t ku1_flags{u1_at(sp, 2)};
    const std::size_t kst_chars{
        (ku1_flags & 0x01) != 0
            ? std::size_t{ku2_cch} * 2
            : std::size_t{ku2_cch}};
    if (sp.size() >= 3 + kst_chars) {
      cell.opt_str =
          (ku1_flags & 0x01) != 0
              ? core::decode_utf16_span(
                    sp.subspan(3, kst_chars))
              : core::decode_latin1_span(
                    sp.subspan(3, kst_chars));
    } else {
      StrSource src{.sp_stream = sh.sp_stream,
                    .st_next = sh.cur.st_pos,
                    .sp_cur = sp,
                    .st_pos = 3,
                    .b_unicode = (ku1_flags & 0x01) != 0,
                    .b_bad = false,
                    .b_chars = true};
      const std::string str_out{read_xl_string(
          src, ku2_cch,
          static_cast<std::uint8_t>(ku1_flags & 0x01))};
      if (!src.b_bad) {
        cell.opt_str = str_out;
        sh.cur.st_pos = src.st_next;
      }
    }
  }
}

auto fn_sheet_on_defcolwidth(SheetState& sh, std::span<const std::byte> sp)
    -> void {
  if (sp.size() >= 2) {
    sh.ws.u2_defcolwidth = u2_at(sp, 0);
  }
}

auto fn_sheet_on_colinfo(SheetState& sh, std::span<const std::byte> sp)
    -> void {
  if (sp.size() >= 12) {
    sh.ws.vec_colinfo.push_back(core::ColInfoRec{
        u2_at(sp, 0), u2_at(sp, 2), u2_at(sp, 4), u2_at(sp, 6),
        static_cast<core::ColFlags>(u2_at(sp, 8))});
  }
}

auto fn_sheet_on_mergedcells(SheetState& sh, std::span<const std::byte> sp)
    -> void {
  if (sp.size() < 2) {
    return;
  }
  const std::uint16_t ku2_count{u2_at(sp, 0)};
  for (std::uint32_t u4_n{0}; u4_n < ku2_count; ++u4_n) {
    const std::size_t kst_off{2 + std::size_t{u4_n} * 8};
    if (kst_off + 8 > sp.size()) {
      break;
    }
    const std::uint16_t ku2_r1{u2_at(sp, kst_off)};
    const std::uint16_t ku2_r2{u2_at(sp, kst_off + 2)};
    const std::uint16_t ku2_c1{u2_at(sp, kst_off + 4)};
    const std::uint16_t ku2_c2{u2_at(sp, kst_off + 6)};
    if (ku2_r2 < ku2_r1 || ku2_c2 < ku2_c1) {
      continue;
    }
    sh.u2_maxrow = std::max(sh.u2_maxrow, ku2_r2);
    sh.u4_maxcol = std::max(sh.u4_maxcol, static_cast<std::uint32_t>(ku2_c2));
    sh.ws.b_empty = false;
    sh.ws.vec_merges.push_back(
        core::MergeRange{ku2_r1, ku2_r2, ku2_c1, ku2_c2});
    if (core::Cell* p{fn_store(sh, ku2_r1, ku2_c1, true)}) {
      p->u4_rowspan = ku2_r2 - ku2_r1 + 1;
      p->u4_colspan = ku2_c2 - ku2_c1 + 1;
    }
  }
}

auto fn_sheet_flush_pend(SheetState& sh) -> void {
  for (auto& [u4_row_key, vec_pend] : sh.map_pend) {
    std::stable_sort(vec_pend.begin(), vec_pend.end(),
                     [](const PendCell& p_a, const PendCell& p_b) {
                       return p_a.u4_col < p_b.u4_col;
                     });
    std::vector<core::Cell>& vec_main{sh.ws.vec_rows[u4_row_key].vec_cells};
    std::vector<core::Cell> vec_out;
    vec_out.reserve(vec_main.size() + vec_pend.size());
    std::size_t st_m{0};
    std::size_t st_p{0};
    while (st_p < vec_pend.size()) {
      const std::uint32_t ku4_col{vec_pend[st_p].u4_col};
      std::size_t st_run_end{st_p};
      while (st_run_end < vec_pend.size() &&
             vec_pend[st_run_end].u4_col == ku4_col) {
        ++st_run_end;
      }
      while (st_m < vec_main.size() && vec_main[st_m].u4_col < ku4_col) {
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
      if (st_m < vec_main.size() && vec_main[st_m].u4_col == ku4_col) {
        p_main_same = &vec_main[st_m];
        ++st_m;
      }
      core::Cell cell_out;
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

auto fn_sheet_fill_shared(SheetState& sh) -> void {
  for (const SharedPend& pend : sh.vec_shared_pend) {
    const auto it_find{sh.map_shared.find(
        fn_shared_key(pend.u4_base_row, pend.u4_base_col))};
    if (it_find == sh.map_shared.end()) {
      continue;
    }
    if (pend.u4_row >= sh.ws.vec_rows.size()) {
      continue;
    }
    std::vector<core::Cell>& vec_cells{sh.ws.vec_rows[pend.u4_row].vec_cells};
    const auto it_cell{std::lower_bound(
        vec_cells.begin(), vec_cells.end(), pend.u4_col,
        [](const core::Cell& cell, std::uint16_t ku2_key) {
          return cell.u4_col < ku2_key;
        })};
    if (it_cell != vec_cells.end() && it_cell->u4_col == pend.u4_col &&
        it_cell->e_id == core::Record::kFormula) {
      if (it_find->second.b_shift) {
        const auto o_member{formula::decode_rpn_member(
            it_find->second.vec_rgce, pend.u4_row, pend.u4_col,
            pend.u4_base_row, pend.u4_base_col, sh.wb.b_biff5,
            sh.wb.u2_codepage, it_find->second.vec_tail)};
        it_cell->opt_formula =
            o_member && !o_member->str_formula.empty()
                ? std::move(o_member->str_formula)
                : it_find->second.str_template;
      } else {
        it_cell->opt_formula = it_find->second.str_template;
      }
    }
  }
}

}

auto rec_next(RecCursor& cur) -> std::optional<RecView> {
  if (cur.b_bad || cur.st_pos + kStRecHeader > cur.sp_stream.size()) {
    return std::nullopt;
  }
  const std::uint16_t ku2_id{u2_at(cur.sp_stream, cur.st_pos)};
  const std::uint16_t ku2_len{u2_at(cur.sp_stream, cur.st_pos + 2)};
  cur.st_pos += kStRecHeader;
  if (cur.st_pos + ku2_len > cur.sp_stream.size()) {
    cur.b_bad = true;
    return std::nullopt;
  }
  RecView view{static_cast<core::Record>(ku2_id),
               cur.sp_stream.subspan(cur.st_pos, ku2_len)};
  cur.st_pos += ku2_len;
  return view;
}

auto parse_worksheet(const core::Workbook& wb, std::size_t st_idx)
    -> core::Result<core::Worksheet> {
  if (st_idx >= wb.vec_sheets.size()) {
    return core::fail(core::ErrorCode::kParse, "worksheet index out of range");
  }
  if (wb.vec_sheets[st_idx].e_type != core::SheetKind::kWorksheet) {
    return core::fail(core::ErrorCode::kParse, "not a worksheet substream");
  }
  const std::uint32_t ku4_pos{wb.vec_sheets[st_idx].u4_filepos};
  if (ku4_pos >= wb.vec_stream.size()) {
    return core::fail(core::ErrorCode::kParse, "worksheet offset out of range");
  }
  const std::span<const std::byte> sp_stream{wb.vec_stream};
  RecCursor cur{.sp_stream = sp_stream, .st_pos = ku4_pos, .b_bad = false};
  const auto o_bof{rec_next(cur)};
  if (!o_bof || o_bof->e_id != core::Record::kBof) {
    return core::fail(core::ErrorCode::kParse, "worksheet bof missing");
  }
  if (o_bof->sp_body.size() < 4 ||
      u2_at(o_bof->sp_body, 2) != 0x0010) {
    return core::fail(core::ErrorCode::kParse, "not a worksheet bof");
  }

  SheetState sh{.wb = wb, .sp_stream = sp_stream, .cur = cur};

  while (true) {
    const auto o_rec{rec_next(sh.cur)};
    if (!o_rec || o_rec->e_id == core::Record::kEof) {
      break;
    }
    const core::Record e_id{o_rec->e_id};
    const std::span<const std::byte> sp{o_rec->sp_body};
    if (e_id == core::Record::kRow) {
      fn_sheet_on_row(sh, sp);
      continue;
    }
    fn_sheet_touch_cell(sh, e_id, sp);
    switch (e_id) {
      case core::Record::kNumber: {
        if (sp.size() < 14) {
          break;
        }
        if (core::Cell* p{fn_store(sh, u2_at(sp, 0), u2_at(sp, 2), false)}) {
          fn_reset(*p);
          p->e_id = core::Record::kNumber;
          p->u2_xf = u2_at(sp, 4);
          p->fp8_value = f8_at(sp, 6);
        }
        break;
      }
      case core::Record::kRk: {
        if (sp.size() < 10) {
          break;
        }
        if (core::Cell* p{fn_store(sh, u2_at(sp, 0), u2_at(sp, 2), false)}) {
          fn_reset(*p);
          p->e_id = core::Record::kRk;
          p->u2_xf = u2_at(sp, 4);
          p->fp8_value = rk_to_double(u4_at(sp, 6));
        }
        break;
      }
      case core::Record::kMulRk: {
        if (sp.size() < 6) {
          break;
        }
        const std::uint32_t ku4_row{u2_at(sp, 0)};
        const std::uint32_t ku4_first{u2_at(sp, 2)};
        const std::uint32_t ku4_last{u2_at(sp, sp.size() - 2)};
        for (std::uint32_t u4_c{ku4_first}; u4_c <= ku4_last; ++u4_c) {
          const std::size_t kst_off{4 + std::size_t{u4_c - ku4_first} * 6};
          if (kst_off + 6 > sp.size() - 2) {
            break;
          }
          if (core::Cell* p{
                  fn_store(sh, ku4_row, static_cast<std::uint16_t>(u4_c),
                           false)}) {
            fn_reset(*p);
            p->e_id = core::Record::kRk;
            p->u2_xf = u2_at(sp, kst_off);
            p->fp8_value = rk_to_double(u4_at(sp, kst_off + 2));
          }
        }
        break;
      }
      case core::Record::kMulBlank: {
        if (sp.size() < 6) {
          break;
        }
        const std::uint32_t ku4_row{u2_at(sp, 0)};
        const std::uint32_t ku4_first{u2_at(sp, 2)};
        const std::uint32_t ku4_last{u2_at(sp, sp.size() - 2)};
        for (std::uint32_t u4_c{ku4_first}; u4_c <= ku4_last; ++u4_c) {
          const std::size_t kst_off{4 + std::size_t{u4_c - ku4_first} * 2};
          if (kst_off + 2 > sp.size() - 2) {
            break;
          }
          if (core::Cell* p{
                  fn_store(sh, ku4_row, static_cast<std::uint16_t>(u4_c),
                           false)}) {
            fn_reset(*p);
            p->e_id = core::Record::kBlank;
            p->u2_xf = u2_at(sp, kst_off);
          }
        }
        break;
      }
      case core::Record::kBlank: {
        if (sp.size() < 6) {
          break;
        }
        if (core::Cell* p{fn_store(sh, u2_at(sp, 0), u2_at(sp, 2), false)}) {
          fn_reset(*p);
          p->e_id = core::Record::kBlank;
          p->u2_xf = u2_at(sp, 4);
        }
        break;
      }
      case core::Record::kLabelSst: {
        if (sp.size() < 10) {
          break;
        }
        const std::uint32_t ku4_idx{u4_at(sp, 6)};
        if (core::Cell* p{fn_store(sh, u2_at(sp, 0), u2_at(sp, 2), false)}) {
          fn_reset(*p);
          p->e_id = core::Record::kLabelSst;
          p->u2_xf = u2_at(sp, 4);
          p->u4_sst = ku4_idx;
        }
        break;
      }
      case core::Record::kLabel:
      case core::Record::kRString: {
        if (sp.size() < 8) {
          break;
        }
        if (core::Cell* p{fn_store(sh, u2_at(sp, 0), u2_at(sp, 2), false)}) {
          fn_reset(*p);
          p->e_id = core::Record::kLabel;
          p->u2_xf = u2_at(sp, 4);
          fn_sheet_label_text(sh, sp, *p);
        }
        break;
      }
      case core::Record::kBoolErr: {
        if (sp.size() < 8) {
          break;
        }
        if (core::Cell* p{fn_store(sh, u2_at(sp, 0), u2_at(sp, 2), false)}) {
          fn_reset(*p);
          p->e_id = core::Record::kBoolErr;
          p->u2_xf = u2_at(sp, 4);
          p->b_err = u1_at(sp, 7) != 0;
          if (p->b_err) {
            p->e_errcode = static_cast<core::CellErr>(u1_at(sp, 6));
          } else {
            p->b_bool = true;
            p->fp8_value = u1_at(sp, 6) != 0 ? 1.0 : 0.0;
          }
        }
        break;
      }
      case core::Record::kFormula:
      case core::Record::kFormulaAlt:
        fn_sheet_on_formula(sh, sp);
        break;
      case core::Record::kSharedFmla:
        fn_sheet_on_sharedfmla(sh, sp);
        break;
      case core::Record::kArray:
        fn_sheet_on_array(sh, sp);
        break;
      case core::Record::kString: {
        if (sh.b_pending_string && sp.size() >= 2) {
          core::Cell* p_str{fn_find(sh, sh.u2_pending_row, sh.u2_pending_col)};
          if (p_str != nullptr) {
            fn_sheet_string_text(sh, sp, *p_str);
          }
        }
        sh.b_pending_string = false;
        break;
      }
      case core::Record::kDefColWidth:
        fn_sheet_on_defcolwidth(sh, sp);
        break;
      case core::Record::kColInfo:
        fn_sheet_on_colinfo(sh, sp);
        break;
      case core::Record::kMergedCells:
        fn_sheet_on_mergedcells(sh, sp);
        break;
      default:
        break;
    }
  }
  if (sh.cur.b_bad) {
    return core::fail(core::ErrorCode::kParse, "record body truncated");
  }

  fn_sheet_flush_pend(sh);
  fn_sheet_fill_shared(sh);

  sh.ws.u4_maxcol = sh.u4_maxcol;
  if (!sh.ws.b_empty && sh.ws.vec_rows.size() <= sh.u2_maxrow) {
    sh.ws.vec_rows.resize(static_cast<std::size_t>(sh.u2_maxrow) + 1);
  }
  for (std::size_t st_r{0}; st_r < sh.ws.vec_rows.size(); ++st_r) {
    sh.ws.vec_rows[st_r].u4_index = static_cast<std::uint32_t>(st_r);
  }
  return std::move(sh.ws);
}

}
