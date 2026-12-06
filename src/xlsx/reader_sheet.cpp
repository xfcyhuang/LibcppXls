module cppxls.xlsx;

import std;
import cppxls.core;
import cppxls.formula;

namespace cppxls::xlsx {

namespace {

constexpr std::uint32_t ku4_max_row{1048575};
constexpr std::uint32_t ku4_max_col{16383};

struct A1Ref {
  std::uint32_t u4_row{0};
  std::uint32_t u4_col{0};
};

[[nodiscard]] auto fn_parse_a1(std::string_view str_ref)
    -> std::optional<A1Ref> {
  if (str_ref.empty() || str_ref.size() > 10) {
    return std::nullopt;
  }
  std::uint32_t u4_col{0};
  std::size_t st_i{0};
  for (; st_i < str_ref.size() && str_ref[st_i] >= 'A' &&
         str_ref[st_i] <= 'Z';
       ++st_i) {
    u4_col = u4_col * 26 + static_cast<std::uint32_t>(str_ref[st_i] - 'A' + 1);
    if (u4_col > 18278) {
      return std::nullopt;
    }
  }
  if (st_i == 0 || st_i == str_ref.size()) {
    return std::nullopt;
  }
  std::uint32_t u4_row{0};
  for (; st_i < str_ref.size(); ++st_i) {
    if (str_ref[st_i] < '0' || str_ref[st_i] > '9') {
      return std::nullopt;
    }
    u4_row = u4_row * 10 + static_cast<std::uint32_t>(str_ref[st_i] - '0');
    if (u4_row > 1048576) {
      return std::nullopt;
    }
  }
  if (u4_row == 0 || u4_col == 0) {
    return std::nullopt;
  }
  return A1Ref{u4_row - 1, u4_col - 1};
}

[[nodiscard]] auto fn_err_code(std::string_view str_err) -> core::CellErr {
  if (str_err == "#NULL!") {
    return core::CellErr::kNull;
  }
  if (str_err == "#DIV/0!") {
    return core::CellErr::kDiv0;
  }
  if (str_err == "#VALUE!") {
    return core::CellErr::kValue;
  }
  if (str_err == "#REF!") {
    return core::CellErr::kRef;
  }
  if (str_err == "#NAME?") {
    return core::CellErr::kName;
  }
  if (str_err == "#NUM!") {
    return core::CellErr::kNum;
  }
  if (str_err == "#N/A") {
    return core::CellErr::kNA;
  }
  if (str_err == "#GETTING_DATA") {
    return core::CellErr::kGettingData;
  }
  return core::CellErr::kUnknown;
}

[[nodiscard]] auto fn_attr_set(const core::XmlCursor& cur,
                               std::string_view str_name) -> bool {
  const auto opt_val{core::xml_attr(cur, str_name)};
  return opt_val && *opt_val != "0" && *opt_val != "false";
}

struct SharedMaster {
  std::string str_formula;
  std::uint32_t u4_row{0};
  std::uint32_t u4_col{0};
  std::optional<std::vector<std::byte>> opt_rgce{};
  bool b_rgce_tried{false};
};

struct SharedPend {
  std::uint32_t u4_row{0};
  std::uint32_t u4_col{0};
  std::uint32_t u4_si{0};
};

struct SheetCells {
  std::vector<core::Cell> vec_cells;
  std::vector<SharedPend> vec_shared;
  std::map<std::uint32_t, SharedMaster> map_shared;
  std::uint32_t u4_maxrow{0};
  std::uint32_t u4_maxcol{0};
};

auto fn_touch(SheetCells& cells, std::uint32_t u4_row, std::uint32_t u4_col)
    -> core::Cell& {
  if (u4_row > cells.u4_maxrow) {
    cells.u4_maxrow = u4_row;
  }
  if (u4_col > cells.u4_maxcol) {
    cells.u4_maxcol = u4_col;
  }
  core::Cell& cell{cells.vec_cells.emplace_back()};
  cell.u4_row = u4_row;
  cell.u4_col = u4_col;
  return cell;
}

struct CellParts {
  std::string str_v{};
  std::string str_f{};
  std::optional<std::uint32_t> opt_si{};
  bool b_f_shared{false};
};

[[nodiscard]] auto fn_read_c_children(core::XmlCursor& cur, CellParts& parts)
    -> core::Result<void> {
  const int i_depth{core::xml_depth(cur)};
  while (true) {
    const auto res_kind{core::xml_next(cur)};
    if (!res_kind) {
      return std::unexpected{res_kind.error()};
    }
    if (*res_kind == core::XmlKind::eEnd) {
      return fn_fail(core::ErrorCode::kParse, "xlsx: unexpected end");
    }
    if (*res_kind == core::XmlKind::eEndElem &&
        core::xml_depth(cur) <= i_depth) {
      break;
    }
    if (*res_kind != core::XmlKind::eElem) {
      continue;
    }
    const std::string_view str_name{core::xml_local_name(cur)};
    const bool b_name_v{str_name == "v"};
    const bool b_name_is{str_name == "is"};
    if (b_name_v || b_name_is) {
      const auto res_text{fn_read_text(cur)};
      if (!res_text) {
        return std::unexpected{res_text.error()};
      }
      if (b_name_v && parts.str_v.empty()) {
        parts.str_v = std::move(*res_text);
      } else if (b_name_is) {
        parts.str_v = std::move(*res_text);
      }
    } else if (str_name == "f") {
      const auto opt_ft{core::xml_attr(cur, "t")};
      if (opt_ft && *opt_ft == "shared") {
        parts.b_f_shared = true;
        fn_attr_u32(cur, "si", parts.opt_si);
      }
      const auto res_text{fn_read_text(cur)};
      if (!res_text) {
        return std::unexpected{res_text.error()};
      }
      parts.str_f = std::move(*res_text);
    } else {
      if (const auto res_skip{fn_skip_subtree(cur)}; !res_skip) {
        return std::unexpected{res_skip.error()};
      }
    }
  }
  return {};
}

[[nodiscard]] auto fn_cell_set_value(core::Cell& cell,
                                     std::string_view str_type,
                                     std::string& str_v,
                                     const core::Workbook& wb)
    -> core::Result<void> {
  if (str_type == "s") {
    std::uint32_t u4_idx{0};
    const auto res_num{
        std::from_chars(str_v.data(), std::to_address(str_v.end()), u4_idx)};
    if (res_num.ec != std::errc{} ||
        res_num.ptr != std::to_address(str_v.end()) ||
        u4_idx >= wb.vec_sst.size()) {
      return fn_fail(core::ErrorCode::kParse, "xlsx: sst index out of range");
    }
    cell.e_id = core::Record::kLabelSst;
    cell.u4_sst = u4_idx;
  } else if (str_type == "inlineStr") {
    cell.e_id = core::Record::kLabel;
    cell.opt_str = std::move(str_v);
  } else if (str_type == "str") {
    cell.e_id = core::Record::kFormula;
    cell.opt_str = std::move(str_v);
  } else if (str_type == "b") {
    cell.e_id = core::Record::kBoolErr;
    cell.b_bool = true;
    cell.fp8_value = str_v == "1" ? 1.0 : 0.0;
  } else if (str_type == "e") {
    cell.e_id = core::Record::kBoolErr;
    cell.b_err = true;
    cell.e_errcode = fn_err_code(str_v);
  } else {
    if (!str_v.empty()) {
      double fp_val{0.0};
      const auto res_num{std::from_chars(
          str_v.data(), std::to_address(str_v.end()), fp_val)};
      if (res_num.ec != std::errc{} ||
          res_num.ptr != std::to_address(str_v.end())) {
        return fn_fail(core::ErrorCode::kParse, "xlsx: bad numeric value");
      }
      cell.e_id = core::Record::kNumber;
      cell.fp8_value = fp_val;
    }
  }
  return {};
}

auto fn_cell_set_formula(SheetCells& cells, core::Cell& cell,
                         CellParts& parts, std::uint32_t u4_row,
                         std::uint32_t u4_col) -> void {
  std::string& str_f{parts.str_f};
  if (!str_f.empty() && str_f.front() == '=') {
    str_f.erase(0, 1);
  }
  if (parts.b_f_shared) {
    if (!str_f.empty()) {
      cells.map_shared[parts.opt_si.value_or(0)] =
          SharedMaster{str_f, u4_row, u4_col};
      cell.opt_formula = std::move(str_f);
    } else {
      cells.vec_shared.push_back(
          SharedPend{u4_row, u4_col, parts.opt_si.value_or(0)});
    }
    cell.e_id = core::Record::kFormula;
  } else {
    cell.e_id = core::Record::kFormula;
    cell.opt_formula = std::move(str_f);
  }
}

auto fn_cell_set_xf(core::Cell& cell,
                    const std::optional<std::string>& opt_s) -> void {
  if (opt_s) {
    std::uint32_t u4_style{0};
    const auto res_num{std::from_chars(
        opt_s->data(), std::to_address(opt_s->end()), u4_style)};
    if (res_num.ec == std::errc{} &&
        res_num.ptr == std::to_address(opt_s->end()) &&
        u4_style <= 0xFFFF) {
      cell.u2_xf = static_cast<std::uint16_t>(u4_style);
    }
  }
}

[[nodiscard]] auto fn_read_c(core::XmlCursor& cur, const core::Workbook& wb,
                             SheetCells& cells, std::uint32_t u4_row,
                             std::uint32_t u4_next_col)
    -> core::Result<std::uint32_t> {
  std::uint32_t u4_col{u4_next_col};
  if (const auto opt_r{core::xml_attr(cur, "r")}) {
    if (const auto o_ref{fn_parse_a1(*opt_r)}) {
      u4_col = o_ref->u4_col;
    } else {
      return fn_fail(core::ErrorCode::kParse, "xlsx: bad cell ref");
    }
  }
  if (u4_col > ku4_max_col) {
    return fn_fail(core::ErrorCode::kParse, "xlsx: column out of range");
  }
  const auto opt_t{core::xml_attr(cur, "t")};
  const auto opt_s{core::xml_attr(cur, "s")};
  core::Cell& cell{fn_touch(cells, u4_row, u4_col)};
  const std::string_view str_type{opt_t ? std::string_view{*opt_t} : "n"};
  CellParts parts{};
  if (!core::xml_empty(cur)) {
    if (const auto res_children{fn_read_c_children(cur, parts)};
        !res_children) {
      return std::unexpected{res_children.error()};
    }
  }
  if (const auto res_value{fn_cell_set_value(cell, str_type, parts.str_v, wb)};
      !res_value) {
    return std::unexpected{res_value.error()};
  }
  if (!parts.str_f.empty() || parts.b_f_shared) {
    fn_cell_set_formula(cells, cell, parts, u4_row, u4_col);
  }
  fn_cell_set_xf(cell, opt_s);
  return u4_col + 1;
}

[[nodiscard]] auto fn_walk_row(core::XmlCursor& cur, const core::Workbook& wb,
                               SheetCells& cells, std::uint32_t u4_next_row)
    -> core::Result<std::uint32_t> {
  std::uint32_t u4_row{u4_next_row};
  if (const auto opt_r{core::xml_attr(cur, "r")}) {
    std::uint32_t u4_val{0};
    const auto res_num{std::from_chars(
        opt_r->data(), std::to_address(opt_r->end()), u4_val)};
    if (res_num.ec == std::errc{} &&
        res_num.ptr == std::to_address(opt_r->end()) &&
        u4_val >= 1 && u4_val <= ku4_max_row + 1) {
      u4_row = u4_val - 1;
    } else {
      return fn_fail(core::ErrorCode::kParse, "xlsx: bad row number");
    }
  }
  if (core::xml_empty(cur)) {
    return u4_row + 1;
  }
  const int i_depth{core::xml_depth(cur)};
  std::uint32_t u4_next_col{0};
  while (true) {
    const auto res_kind{core::xml_next(cur)};
    if (!res_kind) {
      return std::unexpected{res_kind.error()};
    }
    if (*res_kind == core::XmlKind::eEnd) {
      return fn_fail(core::ErrorCode::kParse, "xlsx: unexpected end");
    }
    if (*res_kind == core::XmlKind::eEndElem &&
        core::xml_depth(cur) <= i_depth) {
      return u4_row + 1;
    }
    if (*res_kind != core::XmlKind::eElem) {
      continue;
    }
    if (core::xml_local_name(cur) == "c") {
      const auto res_col{fn_read_c(cur, wb, cells, u4_row, u4_next_col)};
      if (!res_col) {
        return std::unexpected{res_col.error()};
      }
      u4_next_col = *res_col;
    } else {
      if (const auto res_skip{fn_skip_subtree(cur)}; !res_skip) {
        return std::unexpected{res_skip.error()};
      }
    }
  }
}

struct SheetWalk {
  core::XmlCursor& cur;
  const core::Workbook& wb;
  SheetCells cells{};
  std::vector<core::MergeRange> vec_merges{};
  std::uint32_t u4_next_row{0};
  bool b_data{false};
};

[[nodiscard]] auto fn_walk_rows(SheetWalk& walk) -> core::Result<void> {
  core::XmlCursor& cur{walk.cur};
  SheetCells& cells{walk.cells};
  const int i_depth{core::xml_depth(cur)};
  while (true) {
    const auto res_row{core::xml_next(cur)};
    if (!res_row) {
      return std::unexpected{res_row.error()};
    }
    if (*res_row == core::XmlKind::eEnd) {
      return fn_fail(core::ErrorCode::kParse, "xlsx: unexpected end");
    }
    if (*res_row == core::XmlKind::eEndElem &&
        core::xml_depth(cur) <= i_depth) {
      break;
    }
    if (*res_row != core::XmlKind::eElem) {
      continue;
    }
    if (core::xml_local_name(cur) == "row") {
      const auto res_next{fn_walk_row(cur, walk.wb, cells, walk.u4_next_row)};
      if (!res_next) {
        return std::unexpected{res_next.error()};
      }
      walk.u4_next_row = *res_next;
    } else {
      if (const auto res_skip{fn_skip_subtree(cur)}; !res_skip) {
        return std::unexpected{res_skip.error()};
      }
    }
  }
  return {};
}

[[nodiscard]] auto fn_walk_merges(SheetWalk& walk) -> core::Result<void> {
  core::XmlCursor& cur{walk.cur};
  const int i_depth{core::xml_depth(cur)};
  while (true) {
    const auto res_mc{core::xml_next(cur)};
    if (!res_mc) {
      return std::unexpected{res_mc.error()};
    }
    if (*res_mc == core::XmlKind::eEnd) {
      return fn_fail(core::ErrorCode::kParse, "xlsx: unexpected end");
    }
    if (*res_mc == core::XmlKind::eEndElem &&
        core::xml_depth(cur) <= i_depth) {
      break;
    }
    if (*res_mc != core::XmlKind::eElem) {
      continue;
    }
    if (core::xml_local_name(cur) == "mergeCell") {
      const auto opt_ref{core::xml_attr(cur, "ref")};
      if (opt_ref) {
        const std::size_t st_colon{opt_ref->find(':')};
        const auto o_first{
            fn_parse_a1(st_colon == std::string::npos
                            ? std::string_view{*opt_ref}
                            : std::string_view{*opt_ref}.substr(0, st_colon))};
        const auto o_last{
            st_colon == std::string::npos
                ? o_first
                : fn_parse_a1(
                      std::string_view{*opt_ref}.substr(st_colon + 1))};
        if (o_first && o_last) {
          walk.vec_merges.push_back(core::MergeRange{
              std::min(o_first->u4_row, o_last->u4_row),
              std::max(o_first->u4_row, o_last->u4_row),
              std::min(o_first->u4_col, o_last->u4_col),
              std::max(o_first->u4_col, o_last->u4_col)});
        }
      }
    }
    if (const auto res_skip{fn_skip_subtree(cur)}; !res_skip) {
      return std::unexpected{res_skip.error()};
    }
  }
  return {};
}

[[nodiscard]] auto fn_walk_cols(SheetWalk& walk, core::Worksheet& ws)
    -> core::Result<void> {
  core::XmlCursor& cur{walk.cur};
  const int i_depth{core::xml_depth(cur)};
  while (true) {
    const auto res_col{core::xml_next(cur)};
    if (!res_col) {
      return std::unexpected{res_col.error()};
    }
    if (*res_col == core::XmlKind::eEnd) {
      return fn_fail(core::ErrorCode::kParse, "xlsx: unexpected end");
    }
    if (*res_col == core::XmlKind::eEndElem &&
        core::xml_depth(cur) <= i_depth) {
      break;
    }
    if (*res_col != core::XmlKind::eElem) {
      continue;
    }
    if (core::xml_local_name(cur) == "col") {
      std::optional<std::uint32_t> opt_min;
      std::optional<std::uint32_t> opt_max;
      std::optional<double> opt_width;
      fn_attr_u32(cur, "min", opt_min);
      fn_attr_u32(cur, "max", opt_max);
      fn_attr_fp(cur, "width", opt_width);
      if (opt_min && opt_max && *opt_min >= 1 && *opt_max >= *opt_min &&
          *opt_max <= ku4_max_col + 1) {
        core::ColInfoRec info;
        info.u2_first = static_cast<std::uint16_t>(*opt_min - 1);
        info.u2_last = static_cast<std::uint16_t>(*opt_max - 1);
        if (opt_width && *opt_width >= 0.0 && *opt_width < 256.0) {
          info.u2_width = static_cast<std::uint16_t>(std::min(
              *opt_width * 256.0 + 0.5, 65535.0));
        }
        if (fn_attr_set(cur, "hidden")) {
          info.e_flags |= core::ColFlags::kHidden;
        }
        if (fn_attr_set(cur, "customWidth")) {
          info.e_flags |= core::ColFlags::kUserSet;
        }
        if (fn_attr_set(cur, "bestFit")) {
          info.e_flags |= core::ColFlags::kBestFit;
        }
        ws.vec_colinfo.push_back(info);
      }
    }
  }
  return {};
}

[[nodiscard]] auto fn_walk_format_pr(core::XmlCursor& cur,
                                     core::Worksheet& ws)
    -> core::Result<void> {
  std::optional<double> opt_width;
  fn_attr_fp(cur, "defaultColWidth", opt_width);
  if (opt_width && *opt_width >= 0.0 && *opt_width < 256.0) {
    ws.u2_defcolwidth = static_cast<std::uint16_t>(
        std::min(*opt_width * 256.0 + 0.5, 65535.0));
  }
  return fn_skip_subtree(cur);
}

auto fn_sheet_sorted(SheetCells& cells) -> std::vector<core::Cell> {
  bool b_sorted{true};
  for (std::size_t st_i{1}; st_i < cells.vec_cells.size(); ++st_i) {
    const core::Cell& cell_prev{cells.vec_cells[st_i - 1]};
    const core::Cell& cell_cur{cells.vec_cells[st_i]};
    if (cell_cur.u4_row < cell_prev.u4_row ||
        (cell_cur.u4_row == cell_prev.u4_row &&
         cell_cur.u4_col < cell_prev.u4_col)) {
      b_sorted = false;
      break;
    }
  }
  std::vector<core::Cell> vec_sorted;
  if (b_sorted) {
    vec_sorted.reserve(cells.vec_cells.size());
    for (core::Cell& cell : cells.vec_cells) {
      if (!vec_sorted.empty() &&
          vec_sorted.back().u4_row == cell.u4_row &&
          vec_sorted.back().u4_col == cell.u4_col) {
        vec_sorted.back() = std::move(cell);
      } else {
        vec_sorted.push_back(std::move(cell));
      }
    }
  } else {
    std::vector<const core::Cell*> vec_ptr;
    vec_ptr.reserve(cells.vec_cells.size());
    for (const core::Cell& cell : cells.vec_cells) {
      vec_ptr.push_back(&cell);
    }
    std::stable_sort(vec_ptr.begin(), vec_ptr.end(),
                     [](const core::Cell* p_a, const core::Cell* p_b) {
                       return p_a->u4_row != p_b->u4_row
                                  ? p_a->u4_row < p_b->u4_row
                                  : p_a->u4_col < p_b->u4_col;
                     });
    vec_sorted.reserve(vec_ptr.size());
    for (const core::Cell* p_cell : vec_ptr) {
      if (!vec_sorted.empty() &&
          vec_sorted.back().u4_row == p_cell->u4_row &&
          vec_sorted.back().u4_col == p_cell->u4_col) {
        vec_sorted.back() = *p_cell;
      } else {
        vec_sorted.push_back(*p_cell);
      }
    }
  }
  return vec_sorted;
}

auto fn_sheet_apply_merges(SheetWalk& walk, std::vector<core::Cell>& vec_sorted,
                           core::Worksheet& ws) -> void {
  SheetCells& cells{walk.cells};
  for (const core::MergeRange& range : walk.vec_merges) {
    ws.vec_merges.push_back(range);
    if (range.u4_r2 > cells.u4_maxrow) {
      cells.u4_maxrow = range.u4_r2;
    }
    if (range.u4_c2 > cells.u4_maxcol) {
      cells.u4_maxcol = range.u4_c2;
    }
    const auto it_anchor{std::lower_bound(
        vec_sorted.begin(), vec_sorted.end(), range.u4_r1,
        [](const core::Cell& cell, std::uint32_t u4_key) {
          return cell.u4_row < u4_key;
        })};
    std::vector<core::Cell>::iterator it_cell{vec_sorted.end()};
    for (auto it{it_anchor};
         it != vec_sorted.end() && it->u4_row == range.u4_r1; ++it) {
      if (it->u4_col == range.u4_c1) {
        it_cell = it;
        break;
      }
      if (it->u4_col > range.u4_c1) {
        break;
      }
    }
    if (it_cell == vec_sorted.end()) {
      core::Cell blank;
      blank.u4_row = range.u4_r1;
      blank.u4_col = range.u4_c1;
      blank.u4_rowspan = range.u4_r2 - range.u4_r1 + 1;
      blank.u4_colspan = range.u4_c2 - range.u4_c1 + 1;
      vec_sorted.insert(
          std::upper_bound(vec_sorted.begin(), vec_sorted.end(), blank,
                           [](const core::Cell& a, const core::Cell& b) {
                             return a.u4_row != b.u4_row
                                        ? a.u4_row < b.u4_row
                                        : a.u4_col < b.u4_col;
                           }),
          blank);
    } else {
      it_cell->u4_rowspan = range.u4_r2 - range.u4_r1 + 1;
      it_cell->u4_colspan = range.u4_c2 - range.u4_c1 + 1;
    }
    walk.b_data = true;
  }
}

auto fn_sheet_commit_rows(const SheetWalk& walk,
                          std::vector<core::Cell>& vec_sorted,
                          core::Worksheet& ws) -> void {
  if (walk.b_data && !vec_sorted.empty()) {
    ws.b_empty = false;
    ws.u4_maxcol = walk.cells.u4_maxcol;
    ws.vec_rows.resize(static_cast<std::size_t>(walk.cells.u4_maxrow) + 1);
    for (core::Cell& cell : vec_sorted) {
      ws.vec_rows[cell.u4_row].vec_cells.push_back(std::move(cell));
    }
  }
  for (std::size_t st_r{0}; st_r < ws.vec_rows.size(); ++st_r) {
    ws.vec_rows[st_r].u4_index = static_cast<std::uint32_t>(st_r);
  }
}

auto fn_sheet_fill_shared(SheetCells& cells, core::Worksheet& ws) -> void {
  for (const SharedPend& pend : cells.vec_shared) {
    const auto it_find{cells.map_shared.find(pend.u4_si)};
    if (it_find == cells.map_shared.end() ||
        pend.u4_row >= ws.vec_rows.size()) {
      continue;
    }
    for (core::Cell& cell : ws.vec_rows[pend.u4_row].vec_cells) {
      if (cell.u4_col != pend.u4_col || cell.e_id != core::Record::kFormula) {
        continue;
      }
      SharedMaster& master{it_find->second};
      if (!master.b_rgce_tried) {
        const auto res_rgce{formula::encode_rpn(master.str_formula)};
        if (res_rgce) {
          master.opt_rgce = std::move(*res_rgce);
        } else {
          master.opt_rgce.reset();
        }
        master.b_rgce_tried = true;
      }
      if (master.opt_rgce) {
        const auto o_member{formula::decode_rpn_member(
            *master.opt_rgce, pend.u4_row, pend.u4_col, master.u4_row,
            master.u4_col, false, 1200, {})};
        cell.opt_formula = o_member && !o_member->str_formula.empty()
                               ? std::move(o_member->str_formula)
                               : master.str_formula;
      } else {
        cell.opt_formula = master.str_formula;
      }
      break;
    }
  }
}

[[nodiscard]] auto fn_walk_sheet(core::XmlCursor& cur, const core::Workbook& wb,
                                 core::Worksheet& ws) -> core::Result<void> {
  SheetWalk walk{.cur = cur, .wb = wb};
  while (true) {
    const auto res_kind{core::xml_next(cur)};
    if (!res_kind) {
      return std::unexpected{res_kind.error()};
    }
    if (*res_kind == core::XmlKind::eEnd) {
      break;
    }
    if (*res_kind != core::XmlKind::eElem) {
      continue;
    }
    const std::string_view str_name{core::xml_local_name(cur)};
    if (str_name == "sheetData" && !core::xml_empty(cur)) {
      walk.b_data = true;
      if (const auto res_rows{fn_walk_rows(walk)}; !res_rows) {
        return std::unexpected{res_rows.error()};
      }
    } else if (str_name == "mergeCells" && !core::xml_empty(cur)) {
      if (const auto res_merges{fn_walk_merges(walk)}; !res_merges) {
        return std::unexpected{res_merges.error()};
      }
    } else if (str_name == "cols" && !core::xml_empty(cur)) {
      if (const auto res_cols{fn_walk_cols(walk, ws)}; !res_cols) {
        return std::unexpected{res_cols.error()};
      }
    } else if (str_name == "sheetFormatPr") {
      if (const auto res_fmt{fn_walk_format_pr(cur, ws)}; !res_fmt) {
        return std::unexpected{res_fmt.error()};
      }
    } else {
      if (const auto res_skip{fn_skip_subtree(cur)}; !res_skip) {
        return std::unexpected{res_skip.error()};
      }
    }
  }

  std::vector<core::Cell> vec_sorted{fn_sheet_sorted(walk.cells)};
  fn_sheet_apply_merges(walk, vec_sorted, ws);
  fn_sheet_commit_rows(walk, vec_sorted, ws);
  fn_sheet_fill_shared(walk.cells, ws);
  return {};
}

}

auto parse_xlsx_worksheet(const core::Workbook& wb, std::size_t st_idx)
    -> core::Result<core::Worksheet> {
  const XlsxState* p_state{fn_xlsx_state(wb)};
  if (p_state == nullptr || st_idx >= p_state->vec_parts.size()) {
    return fn_fail(core::ErrorCode::kInvalid, "xlsx: bad sheet index");
  }
  const auto res_bytes{
      fn_read_part(p_state->zf_cache, p_state->vec_parts[st_idx])};
  if (!res_bytes) {
    return std::unexpected{res_bytes.error()};
  }
  auto res_cur{core::xml_open(*res_bytes)};
  if (!res_cur) {
    return std::unexpected{res_cur.error()};
  }
  core::XmlCursor& cur{*res_cur};
  if (const auto res_root{fn_root(cur)}; !res_root) {
    return std::unexpected{res_root.error()};
  }
  core::Worksheet ws;
  const auto res_walk{fn_walk_sheet(cur, wb, ws)};
  if (!res_walk) {
    return std::unexpected{res_walk.error()};
  }
  return ws;
}

}
