module cppxls.xlsx;

import std;
import cppxls.core;
import cppxls.formula;

namespace cppxls::xlsx {

namespace {

constexpr std::uint32_t kU4MaxRow{1048575};
constexpr std::uint32_t kU4MaxCol{16383};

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

[[nodiscard]] auto fn_attr_set(const core::XmlCursor& cur_scan,
                               std::string_view str_name) -> bool {
  const auto opt_val{core::xml_attr(cur_scan, str_name)};
  return opt_val && *opt_val != "0" && *opt_val != "false";
}

struct SharedMaster {
  std::string str_formula{};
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
  std::vector<core::Cell> vec_cells{};
  std::vector<SharedPend> vec_shared{};
  std::map<std::uint32_t, SharedMaster> map_shared{};
  std::uint32_t u4_maxrow{0};
  std::uint32_t u4_maxcol{0};
};

auto fn_touch(SheetCells& cells_target, std::uint32_t u4_row,
              std::uint32_t u4_col)
    -> core::Cell& {
  if (u4_row > cells_target.u4_maxrow) {
    cells_target.u4_maxrow = u4_row;
  }
  if (u4_col > cells_target.u4_maxcol) {
    cells_target.u4_maxcol = u4_col;
  }
  core::Cell& cell_new{cells_target.vec_cells.emplace_back()};
  cell_new.u4_row = u4_row;
  cell_new.u4_col = u4_col;
  return cell_new;
}

struct CellParts {
  std::string str_v{};
  std::string str_f{};
  std::optional<std::uint32_t> opt_si{};
  bool b_f_shared{false};
};

[[nodiscard]] auto fn_read_c_children(core::XmlCursor& cur_scan,
                                      CellParts& parts_target)
    -> core::Result<void> {
  const int i4_depth{core::xml_depth(cur_scan)};
  while (true) {
    const auto res_kind{core::xml_next(cur_scan)};
    if (!res_kind) {
      return std::unexpected{res_kind.error()};
    }
    if (*res_kind == core::XmlKind::eEnd) {
      return core::fail(core::ErrorCode::kParse, "xlsx: unexpected end");
    }
    if (*res_kind == core::XmlKind::eEndElem &&
        core::xml_depth(cur_scan) <= i4_depth) {
      break;
    }
    if (*res_kind != core::XmlKind::eElem) {
      continue;
    }
    const std::string_view str_name{core::xml_local_name(cur_scan)};
    const bool b_name_v{str_name == "v"};
    const bool b_name_is{str_name == "is"};
    if (b_name_v || b_name_is) {
      const auto res_text{fn_read_text(cur_scan)};
      if (!res_text) {
        return std::unexpected{res_text.error()};
      }
      if (b_name_v && parts_target.str_v.empty()) {
        parts_target.str_v = std::move(*res_text);
      } else if (b_name_is) {
        parts_target.str_v = std::move(*res_text);
      }
    } else if (str_name == "f") {
      const auto opt_ft{core::xml_attr(cur_scan, "t")};
      if (opt_ft && *opt_ft == "shared") {
        parts_target.b_f_shared = true;
        fn_attr_u32(cur_scan, "si", parts_target.opt_si);
      }
      const auto res_text{fn_read_text(cur_scan)};
      if (!res_text) {
        return std::unexpected{res_text.error()};
      }
      parts_target.str_f = std::move(*res_text);
    } else {
      if (const auto res_skip{fn_skip_subtree(cur_scan)}; !res_skip) {
        return std::unexpected{res_skip.error()};
      }
    }
  }
  return {};
}

[[nodiscard]] auto
fn_cell_set_value(core::Cell& cell_target, std::string_view str_type,
                  std::string& str_v, const core::Workbook& wb_source)
    -> core::Result<void> {
  if (str_type == "s") {
    std::uint32_t u4_idx{0};
    const auto res_num{
        std::from_chars(str_v.data(), std::to_address(str_v.end()), u4_idx)};
    if (res_num.ec != std::errc{} ||
        res_num.ptr != std::to_address(str_v.end()) ||
        u4_idx >= wb_source.vec_sst.size()) {
      return core::fail(core::ErrorCode::kParse,
                        "xlsx: sst index out of range");
    }
    cell_target.e_id = core::Record::kLabelSst;
    cell_target.u4_sst = u4_idx;
  } else if (str_type == "inlineStr") {
    cell_target.e_id = core::Record::kLabel;
    cell_target.opt_str = std::move(str_v);
  } else if (str_type == "str") {
    cell_target.e_id = core::Record::kFormula;
    cell_target.opt_str = std::move(str_v);
  } else if (str_type == "b") {
    cell_target.e_id = core::Record::kBoolErr;
    cell_target.b_bool = true;
    cell_target.fp8_value = str_v == "1" ? 1.0 : 0.0;
  } else if (str_type == "e") {
    cell_target.e_id = core::Record::kBoolErr;
    cell_target.b_err = true;
    cell_target.e_errcode = fn_err_code(str_v);
  } else {
    if (!str_v.empty()) {
      double fp8_val{0.0};
      const auto res_num{
          std::from_chars(str_v.data(), std::to_address(str_v.end()), fp8_val)};
      if (res_num.ec != std::errc{} ||
          res_num.ptr != std::to_address(str_v.end())) {
        return core::fail(core::ErrorCode::kParse, "xlsx: bad numeric value");
      }
      cell_target.e_id = core::Record::kNumber;
      cell_target.fp8_value = fp8_val;
    }
  }
  return {};
}

auto fn_cell_set_formula(SheetCells& cells_target, core::Cell& cell_target,
                         CellParts& parts_target, std::uint32_t u4_row,
                         std::uint32_t u4_col) -> void {
  std::string& str_f{parts_target.str_f};
  if (!str_f.empty() && str_f.front() == '=') {
    str_f.erase(0, 1);
  }
  if (parts_target.b_f_shared) {
    if (!str_f.empty()) {
      cells_target.map_shared[parts_target.opt_si.value_or(0)] =
          SharedMaster{str_f, u4_row, u4_col};
      cell_target.opt_formula = std::move(str_f);
    } else {
      cells_target.vec_shared.push_back(
          SharedPend{u4_row, u4_col, parts_target.opt_si.value_or(0)});
    }
    cell_target.e_id = core::Record::kFormula;
  } else {
    cell_target.e_id = core::Record::kFormula;
    cell_target.opt_formula = std::move(str_f);
  }
}

auto fn_cell_set_xf(core::Cell& cell_target,
                    const std::optional<std::string>& opt_s) -> void {
  if (opt_s) {
    std::uint32_t u4_style{0};
    const auto res_num{std::from_chars(
        opt_s->data(), std::to_address(opt_s->end()), u4_style)};
    if (res_num.ec == std::errc{} &&
        res_num.ptr == std::to_address(opt_s->end()) &&
        u4_style <= 0xFFFF) {
      cell_target.u2_xf = static_cast<std::uint16_t>(u4_style);
    }
  }
}

[[nodiscard]] auto fn_read_c(core::XmlCursor& cur_scan,
                             const core::Workbook& wb_source,
                             SheetCells& cells_target, std::uint32_t u4_row,
                             std::uint32_t u4_next_col)
    -> core::Result<std::uint32_t> {
  std::uint32_t u4_col{u4_next_col};
  if (const auto opt_r{core::xml_attr(cur_scan, "r")}) {
    if (const auto opt_ref{fn_parse_a1(*opt_r)}) {
      u4_col = opt_ref->u4_col;
    } else {
      return core::fail(core::ErrorCode::kParse, "xlsx: bad cell ref");
    }
  }
  if (u4_col > kU4MaxCol) {
    return core::fail(core::ErrorCode::kParse, "xlsx: column out of range");
  }
  const auto opt_t{core::xml_attr(cur_scan, "t")};
  const auto opt_s{core::xml_attr(cur_scan, "s")};
  core::Cell& cell_new{fn_touch(cells_target, u4_row, u4_col)};
  const std::string_view str_type{opt_t ? std::string_view{*opt_t} : "n"};
  CellParts parts_out{};
  if (!core::xml_empty(cur_scan)) {
    if (const auto res_children{fn_read_c_children(cur_scan, parts_out)};
        !res_children) {
      return std::unexpected{res_children.error()};
    }
  }
  if (const auto res_value{
          fn_cell_set_value(cell_new, str_type, parts_out.str_v, wb_source)};
      !res_value) {
    return std::unexpected{res_value.error()};
  }
  if (!parts_out.str_f.empty() || parts_out.b_f_shared) {
    fn_cell_set_formula(cells_target, cell_new, parts_out, u4_row, u4_col);
  }
  fn_cell_set_xf(cell_new, opt_s);
  return u4_col + 1;
}

[[nodiscard]] auto
fn_walk_row(core::XmlCursor& cur_scan, const core::Workbook& wb_source,
            SheetCells& cells_target, std::uint32_t u4_next_row)
    -> core::Result<std::uint32_t> {
  std::uint32_t u4_row{u4_next_row};
  if (const auto opt_r{core::xml_attr(cur_scan, "r")}) {
    std::uint32_t u4_val{0};
    const auto res_num{std::from_chars(
        opt_r->data(), std::to_address(opt_r->end()), u4_val)};
    if (res_num.ec == std::errc{} &&
        res_num.ptr == std::to_address(opt_r->end()) && u4_val >= 1 &&
        u4_val <= kU4MaxRow + 1) {
      u4_row = u4_val - 1;
    } else {
      return core::fail(core::ErrorCode::kParse, "xlsx: bad row number");
    }
  }
  if (core::xml_empty(cur_scan)) {
    return u4_row + 1;
  }
  const int i4_depth{core::xml_depth(cur_scan)};
  std::uint32_t u4_next_col{0};
  while (true) {
    const auto res_kind{core::xml_next(cur_scan)};
    if (!res_kind) {
      return std::unexpected{res_kind.error()};
    }
    if (*res_kind == core::XmlKind::eEnd) {
      return core::fail(core::ErrorCode::kParse, "xlsx: unexpected end");
    }
    if (*res_kind == core::XmlKind::eEndElem &&
        core::xml_depth(cur_scan) <= i4_depth) {
      return u4_row + 1;
    }
    if (*res_kind != core::XmlKind::eElem) {
      continue;
    }
    if (core::xml_local_name(cur_scan) == "c") {
      const auto res_col{
          fn_read_c(cur_scan, wb_source, cells_target, u4_row, u4_next_col)};
      if (!res_col) {
        return std::unexpected{res_col.error()};
      }
      u4_next_col = *res_col;
    } else {
      if (const auto res_skip{fn_skip_subtree(cur_scan)}; !res_skip) {
        return std::unexpected{res_skip.error()};
      }
    }
  }
}

struct SheetWalk {
  core::XmlCursor& cur_scan;
  const core::Workbook& wb_source;
  SheetCells cells_out{};
  std::vector<core::MergeRange> vec_merges{};
  std::uint32_t u4_next_row{0};
  bool b_data{false};
};

[[nodiscard]] auto fn_walk_rows(SheetWalk& walk_state) -> core::Result<void> {
  core::XmlCursor& cur_scan{walk_state.cur_scan};
  SheetCells& cells_target{walk_state.cells_out};
  const int i4_depth{core::xml_depth(cur_scan)};
  while (true) {
    const auto res_row{core::xml_next(cur_scan)};
    if (!res_row) {
      return std::unexpected{res_row.error()};
    }
    if (*res_row == core::XmlKind::eEnd) {
      return core::fail(core::ErrorCode::kParse, "xlsx: unexpected end");
    }
    if (*res_row == core::XmlKind::eEndElem &&
        core::xml_depth(cur_scan) <= i4_depth) {
      break;
    }
    if (*res_row != core::XmlKind::eElem) {
      continue;
    }
    if (core::xml_local_name(cur_scan) == "row") {
      const auto res_next{fn_walk_row(cur_scan, walk_state.wb_source,
                                      cells_target, walk_state.u4_next_row)};
      if (!res_next) {
        return std::unexpected{res_next.error()};
      }
      walk_state.u4_next_row = *res_next;
    } else {
      if (const auto res_skip{fn_skip_subtree(cur_scan)}; !res_skip) {
        return std::unexpected{res_skip.error()};
      }
    }
  }
  return {};
}

[[nodiscard]] auto fn_walk_merges(SheetWalk& walk_state) -> core::Result<void> {
  core::XmlCursor& cur_scan{walk_state.cur_scan};
  const int i4_depth{core::xml_depth(cur_scan)};
  while (true) {
    const auto res_mc{core::xml_next(cur_scan)};
    if (!res_mc) {
      return std::unexpected{res_mc.error()};
    }
    if (*res_mc == core::XmlKind::eEnd) {
      return core::fail(core::ErrorCode::kParse, "xlsx: unexpected end");
    }
    if (*res_mc == core::XmlKind::eEndElem &&
        core::xml_depth(cur_scan) <= i4_depth) {
      break;
    }
    if (*res_mc != core::XmlKind::eElem) {
      continue;
    }
    if (core::xml_local_name(cur_scan) == "mergeCell") {
      const auto opt_ref{core::xml_attr(cur_scan, "ref")};
      if (opt_ref) {
        const std::size_t st_colon{opt_ref->find(':')};
        const auto opt_first{
            fn_parse_a1(st_colon == std::string::npos
                            ? std::string_view{*opt_ref}
                            : std::string_view{*opt_ref}.substr(0, st_colon))};
        const auto opt_last{
            st_colon == std::string::npos
                ? opt_first
                : fn_parse_a1(std::string_view{*opt_ref}.substr(st_colon + 1))};
        if (opt_first && opt_last) {
          walk_state.vec_merges.push_back(
              core::MergeRange{std::min(opt_first->u4_row, opt_last->u4_row),
                               std::max(opt_first->u4_row, opt_last->u4_row),
                               std::min(opt_first->u4_col, opt_last->u4_col),
                               std::max(opt_first->u4_col, opt_last->u4_col)});
        }
      }
    }
    if (const auto res_skip{fn_skip_subtree(cur_scan)}; !res_skip) {
      return std::unexpected{res_skip.error()};
    }
  }
  return {};
}

[[nodiscard]] auto fn_walk_cols(SheetWalk& walk_state,
                                core::Worksheet& ws_target)
    -> core::Result<void> {
  core::XmlCursor& cur_scan{walk_state.cur_scan};
  const int i4_depth{core::xml_depth(cur_scan)};
  while (true) {
    const auto res_col{core::xml_next(cur_scan)};
    if (!res_col) {
      return std::unexpected{res_col.error()};
    }
    if (*res_col == core::XmlKind::eEnd) {
      return core::fail(core::ErrorCode::kParse, "xlsx: unexpected end");
    }
    if (*res_col == core::XmlKind::eEndElem &&
        core::xml_depth(cur_scan) <= i4_depth) {
      break;
    }
    if (*res_col != core::XmlKind::eElem) {
      continue;
    }
    if (core::xml_local_name(cur_scan) == "col") {
      std::optional<std::uint32_t> opt_min{};
      std::optional<std::uint32_t> opt_max{};
      std::optional<double> opt_width{};
      fn_attr_u32(cur_scan, "min", opt_min);
      fn_attr_u32(cur_scan, "max", opt_max);
      fn_attr_fp(cur_scan, "width", opt_width);
      if (opt_min && opt_max && *opt_min >= 1 && *opt_max >= *opt_min &&
          *opt_max <= kU4MaxCol + 1) {
        core::ColInfoRec col_out{};
        col_out.u2_first = static_cast<std::uint16_t>(*opt_min - 1);
        col_out.u2_last = static_cast<std::uint16_t>(*opt_max - 1);
        if (opt_width && *opt_width >= 0.0 && *opt_width < 256.0) {
          col_out.u2_width = static_cast<std::uint16_t>(
              std::min(*opt_width * 256.0 + 0.5, 65535.0));
        }
        if (fn_attr_set(cur_scan, "hidden")) {
          col_out.e_flags |= core::ColFlags::kHidden;
        }
        if (fn_attr_set(cur_scan, "customWidth")) {
          col_out.e_flags |= core::ColFlags::kUserSet;
        }
        if (fn_attr_set(cur_scan, "bestFit")) {
          col_out.e_flags |= core::ColFlags::kBestFit;
        }
        ws_target.vec_colinfo.push_back(col_out);
      }
    }
  }
  return {};
}

[[nodiscard]] auto fn_walk_format_pr(core::XmlCursor& cur_scan,
                                     core::Worksheet& ws_target)
    -> core::Result<void> {
  std::optional<double> opt_width{};
  fn_attr_fp(cur_scan, "defaultColWidth", opt_width);
  if (opt_width && *opt_width >= 0.0 && *opt_width < 256.0) {
    ws_target.u2_defcolwidth =
        static_cast<std::uint16_t>(std::min(*opt_width * 256.0 + 0.5, 65535.0));
  }
  return fn_skip_subtree(cur_scan);
}

auto fn_sheet_sorted(SheetCells& cells_target) -> std::vector<core::Cell> {
  bool b_sorted{true};
  for (std::size_t st_i{1}; st_i < cells_target.vec_cells.size(); ++st_i) {
    const core::Cell& cell_prev{cells_target.vec_cells[st_i - 1]};
    const core::Cell& cell_cur{cells_target.vec_cells[st_i]};
    if (cell_cur.u4_row < cell_prev.u4_row ||
        (cell_cur.u4_row == cell_prev.u4_row &&
         cell_cur.u4_col < cell_prev.u4_col)) {
      b_sorted = false;
      break;
    }
  }
  std::vector<core::Cell> vec_sorted{};
  if (b_sorted) {
    vec_sorted.reserve(cells_target.vec_cells.size());
    for (core::Cell& cell_target : cells_target.vec_cells) {
      if (!vec_sorted.empty() &&
          vec_sorted.back().u4_row == cell_target.u4_row &&
          vec_sorted.back().u4_col == cell_target.u4_col) {
        vec_sorted.back() = std::move(cell_target);
      } else {
        vec_sorted.push_back(std::move(cell_target));
      }
    }
  } else {
    std::vector<const core::Cell*> vec_ptr{};
    vec_ptr.reserve(cells_target.vec_cells.size());
    for (const core::Cell& cell_source : cells_target.vec_cells) {
      vec_ptr.push_back(&cell_source);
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

auto fn_sheet_apply_merges(SheetWalk& walk_state,
                           std::vector<core::Cell>& vec_sorted,
                           core::Worksheet& ws_target) -> void {
  SheetCells& cells_target{walk_state.cells_out};
  for (const core::MergeRange& range_source : walk_state.vec_merges) {
    ws_target.vec_merges.push_back(range_source);
    if (range_source.u4_r2 > cells_target.u4_maxrow) {
      cells_target.u4_maxrow = range_source.u4_r2;
    }
    if (range_source.u4_c2 > cells_target.u4_maxcol) {
      cells_target.u4_maxcol = range_source.u4_c2;
    }
    const auto it_anchor{std::lower_bound(
        vec_sorted.begin(), vec_sorted.end(), range_source.u4_r1,
        [](const core::Cell& cell_source, std::uint32_t u4_key) {
          return cell_source.u4_row < u4_key;
        })};
    std::vector<core::Cell>::iterator it_cell{vec_sorted.end()};
    for (auto it_cur{it_anchor};
         it_cur != vec_sorted.end() && it_cur->u4_row == range_source.u4_r1;
         ++it_cur) {
      if (it_cur->u4_col == range_source.u4_c1) {
        it_cell = it_cur;
        break;
      }
      if (it_cur->u4_col > range_source.u4_c1) {
        break;
      }
    }
    if (it_cell == vec_sorted.end()) {
      core::Cell cell_blank{};
      cell_blank.u4_row = range_source.u4_r1;
      cell_blank.u4_col = range_source.u4_c1;
      cell_blank.u4_rowspan = range_source.u4_r2 - range_source.u4_r1 + 1;
      cell_blank.u4_colspan = range_source.u4_c2 - range_source.u4_c1 + 1;
      vec_sorted.insert(
          std::upper_bound(
              vec_sorted.begin(), vec_sorted.end(), cell_blank,
              [](const core::Cell& cell_a, const core::Cell& cell_b) {
                return cell_a.u4_row != cell_b.u4_row
                           ? cell_a.u4_row < cell_b.u4_row
                           : cell_a.u4_col < cell_b.u4_col;
              }),
          cell_blank);
    } else {
      it_cell->u4_rowspan = range_source.u4_r2 - range_source.u4_r1 + 1;
      it_cell->u4_colspan = range_source.u4_c2 - range_source.u4_c1 + 1;
    }
    walk_state.b_data = true;
  }
}

auto fn_sheet_commit_rows(const SheetWalk& walk_state,
                          std::vector<core::Cell>& vec_sorted,
                          core::Worksheet& ws_target) -> void {
  if (walk_state.b_data && !vec_sorted.empty()) {
    ws_target.b_empty = false;
    ws_target.u4_maxcol = walk_state.cells_out.u4_maxcol;
    ws_target.vec_rows.resize(
        static_cast<std::size_t>(walk_state.cells_out.u4_maxrow) + 1);
    for (core::Cell& cell_target : vec_sorted) {
      ws_target.vec_rows[cell_target.u4_row].vec_cells.push_back(
          std::move(cell_target));
    }
  }
  for (std::size_t st_r{0}; st_r < ws_target.vec_rows.size(); ++st_r) {
    ws_target.vec_rows[st_r].u4_index = static_cast<std::uint32_t>(st_r);
  }
}

auto fn_sheet_fill_shared(SheetCells& cells_target,
                          core::Worksheet& ws_target) -> void {
  for (const SharedPend& pend_source : cells_target.vec_shared) {
    const auto it_find{cells_target.map_shared.find(pend_source.u4_si)};
    if (it_find == cells_target.map_shared.end() ||
        pend_source.u4_row >= ws_target.vec_rows.size()) {
      continue;
    }
    for (core::Cell& cell_target :
         ws_target.vec_rows[pend_source.u4_row].vec_cells) {
      if (cell_target.u4_col != pend_source.u4_col ||
          cell_target.e_id != core::Record::kFormula) {
        continue;
      }
      SharedMaster& master_target{it_find->second};
      if (!master_target.b_rgce_tried) {
        const auto res_rgce{formula::encode_rpn(master_target.str_formula)};
        if (res_rgce) {
          master_target.opt_rgce = std::move(*res_rgce);
        } else {
          master_target.opt_rgce.reset();
        }
        master_target.b_rgce_tried = true;
      }
      if (master_target.opt_rgce) {
        const auto opt_member{formula::decode_rpn_member(
            *master_target.opt_rgce, pend_source.u4_row, pend_source.u4_col,
            master_target.u4_row, master_target.u4_col, false, 1200, {})};
        cell_target.opt_formula = opt_member && !opt_member->str_formula.empty()
                                      ? std::move(opt_member->str_formula)
                                      : master_target.str_formula;
      } else {
        cell_target.opt_formula = master_target.str_formula;
      }
      break;
    }
  }
}

[[nodiscard]] auto fn_walk_sheet(core::XmlCursor& cur_scan,
                                 const core::Workbook& wb_source,
                                 core::Worksheet& ws_target)
    -> core::Result<void> {
  SheetWalk walk_state{.cur_scan = cur_scan, .wb_source = wb_source};
  while (true) {
    const auto res_kind{core::xml_next(cur_scan)};
    if (!res_kind) {
      return std::unexpected{res_kind.error()};
    }
    if (*res_kind == core::XmlKind::eEnd) {
      break;
    }
    if (*res_kind != core::XmlKind::eElem) {
      continue;
    }
    const std::string_view str_name{core::xml_local_name(cur_scan)};
    if (str_name == "sheetData" && !core::xml_empty(cur_scan)) {
      walk_state.b_data = true;
      if (const auto res_rows{fn_walk_rows(walk_state)}; !res_rows) {
        return std::unexpected{res_rows.error()};
      }
    } else if (str_name == "mergeCells" && !core::xml_empty(cur_scan)) {
      if (const auto res_merges{fn_walk_merges(walk_state)}; !res_merges) {
        return std::unexpected{res_merges.error()};
      }
    } else if (str_name == "cols" && !core::xml_empty(cur_scan)) {
      if (const auto res_cols{fn_walk_cols(walk_state, ws_target)}; !res_cols) {
        return std::unexpected{res_cols.error()};
      }
    } else if (str_name == "sheetFormatPr") {
      if (const auto res_fmt{fn_walk_format_pr(cur_scan, ws_target)};
          !res_fmt) {
        return std::unexpected{res_fmt.error()};
      }
    } else {
      if (const auto res_skip{fn_skip_subtree(cur_scan)}; !res_skip) {
        return std::unexpected{res_skip.error()};
      }
    }
  }

  std::vector<core::Cell> vec_sorted{fn_sheet_sorted(walk_state.cells_out)};
  fn_sheet_apply_merges(walk_state, vec_sorted, ws_target);
  fn_sheet_commit_rows(walk_state, vec_sorted, ws_target);
  fn_sheet_fill_shared(walk_state.cells_out, ws_target);
  return {};
}

}

auto parse_xlsx_worksheet(const core::Workbook& wb_source, std::size_t st_idx)
    -> core::Result<core::Worksheet> {
  const XlsxState* p_state{fn_xlsx_state(wb_source)};
  if (p_state == nullptr || st_idx >= p_state->vec_parts.size()) {
    return core::fail(core::ErrorCode::kInvalid, "xlsx: bad sheet index");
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
  core::XmlCursor& cur_scan{*res_cur};
  if (const auto res_root{fn_root(cur_scan)}; !res_root) {
    return std::unexpected{res_root.error()};
  }
  core::Worksheet ws_out{};
  const auto res_walk{fn_walk_sheet(cur_scan, wb_source, ws_out)};
  if (!res_walk) {
    return std::unexpected{res_walk.error()};
  }
  return ws_out;
}

}
