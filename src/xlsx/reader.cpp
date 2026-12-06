#include "xlsx/reader.hpp"

#include "core/bytes.hpp"
#include "core/fs.hpp"
#include "core/ooxml_crypt.hpp"
#include "core/text.hpp"
#include "core/xml.hpp"
#include "formula/rpn.hpp"
#include "xls/ole.hpp"
#include "xlsx/zip.hpp"

namespace cppxls::xlsx {

namespace {

constexpr std::uint32_t ku4_max_row{1048575};
constexpr std::uint32_t ku4_max_col{16383};

struct A1Ref {
  std::uint32_t u4_row{0};
  std::uint32_t u4_col{0};
};

[[nodiscard]] auto fn_fail(core::ErrorCode e_code, std::string_view str_msg)
    -> std::unexpected<core::Error> {
  return core::fail(e_code, str_msg);
}

[[nodiscard]] auto fn_percent_decode(std::string_view str_in) -> std::string {
  std::string str_out;
  str_out.reserve(str_in.size());
  for (std::size_t st_i{0}; st_i < str_in.size(); ++st_i) {
    if (str_in[st_i] == '%' && st_i + 2 < str_in.size()) {
      const std::string_view str_hex{str_in.substr(st_i + 1, 2)};
      std::uint8_t u1_byte{0};
      const auto res_hex{std::from_chars(str_hex.data(),
                                          std::to_address(str_hex.end()),
                                          u1_byte, 16)};
      if (res_hex.ec == std::errc{} &&
          res_hex.ptr == std::to_address(str_hex.end())) {
        str_out.push_back(static_cast<char>(u1_byte));
        st_i += 2;
        continue;
      }
    }
    str_out.push_back(str_in[st_i]);
  }
  return str_out;
}

[[nodiscard]] auto fn_norm_part(std::string_view str_base,
                                std::string_view str_target) -> std::string {
  std::string str_full;
  if (!str_target.empty() && str_target.front() == '/') {
    str_full = std::string{str_target.substr(1)};
  } else {
    str_full = std::string{str_base} + "/" + std::string{str_target};
  }
  std::vector<std::string_view> vec_seg;
  std::size_t st_pos{0};
  const std::string_view str_all{str_full};
  while (st_pos <= str_all.size()) {
    const std::size_t st_cut{str_all.find('/', st_pos)};
    const std::string_view str_seg{
        str_all.substr(st_pos, st_cut == std::string_view::npos
                                   ? std::string_view::npos
                                   : st_cut - st_pos)};
    if (str_seg == ".." && !vec_seg.empty()) {
      vec_seg.pop_back();
    } else if (!str_seg.empty() && str_seg != ".") {
      vec_seg.push_back(str_seg);
    }
    if (st_cut == std::string_view::npos) {
      break;
    }
    st_pos = st_cut + 1;
  }
  std::string str_out;
  for (const std::string_view str_seg : vec_seg) {
    if (!str_out.empty()) {
      str_out.push_back('/');
    }
    str_out.append(str_seg);
  }
  return str_out;
}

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

[[nodiscard]] auto fn_err_code(std::string_view str_err) -> std::uint8_t {
  if (str_err == "#NULL!") {
    return 0x00;
  }
  if (str_err == "#DIV/0!") {
    return 0x07;
  }
  if (str_err == "#VALUE!") {
    return 0x0F;
  }
  if (str_err == "#REF!") {
    return 0x17;
  }
  if (str_err == "#NAME?") {
    return 0x1D;
  }
  if (str_err == "#NUM!") {
    return 0x24;
  }
  if (str_err == "#N/A") {
    return 0x2A;
  }
  if (str_err == "#GETTING_DATA") {
    return 0x2B;
  }
  return 0xFF;
}

[[nodiscard]] auto fn_skip_subtree(core::XmlCursor& cur)
    -> core::Result<void> {
  if (core::xml_empty(cur)) {
    return {};
  }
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
      return {};
    }
  }
}

[[nodiscard]] auto fn_read_text(core::XmlCursor& cur)
    -> core::Result<std::string> {
  if (core::xml_depth(cur) >= core::kiXmlDepthMax) {
    return fn_fail(core::ErrorCode::kParse, "xlsx: xml nesting too deep");
  }
  std::string str_out;
  if (core::xml_empty(cur)) {
    return str_out;
  }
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
      return str_out;
    }
    if (*res_kind == core::XmlKind::eText) {
      if (str_out.empty()) {
        str_out.reserve(core::xml_value(cur).size());
      }
      str_out.append(core::xml_value(cur));
    } else if (*res_kind == core::XmlKind::eElem) {
      if (core::xml_local_name(cur) == "rPh") {
        if (const auto res_skip{fn_skip_subtree(cur)}; !res_skip) {
          return std::unexpected{res_skip.error()};
        }
        continue;
      }
      const auto res_in{fn_read_text(cur)};
      if (!res_in) {
        return std::unexpected{res_in.error()};
      }
      str_out.append(*res_in);
    }
  }
}

auto fn_attr_u32(const core::XmlCursor& cur, std::string_view str_name,
                 std::optional<std::uint32_t>& opt_out) -> void {
  const auto opt_val{core::xml_attr(cur, str_name)};
  if (!opt_val) {
    return;
  }
  std::uint32_t u4_val{0};
  const auto res_num{
      std::from_chars(opt_val->data(), std::to_address(opt_val->end()),
                      u4_val)};
  if (res_num.ec == std::errc{} &&
      res_num.ptr == std::to_address(opt_val->end())) {
    opt_out = u4_val;
  }
}

auto fn_attr_fp(const core::XmlCursor& cur, std::string_view str_name,
                std::optional<double>& opt_out) -> void {
  const auto opt_val{core::xml_attr(cur, str_name)};
  if (!opt_val) {
    return;
  }
  double fp_val{0.0};
  const auto res_num{
      std::from_chars(opt_val->data(), std::to_address(opt_val->end()),
                      fp_val)};
  if (res_num.ec == std::errc{} &&
      res_num.ptr == std::to_address(opt_val->end())) {
    opt_out = fp_val;
  }
}

[[nodiscard]] auto fn_attr_flag(const core::XmlCursor& cur,
                                std::string_view str_name) -> bool {
  const auto opt_val{core::xml_attr(cur, str_name)};
  if (!opt_val) {
    return true;
  }
  return *opt_val != "0" && *opt_val != "false";
}

[[nodiscard]] auto fn_attr_set(const core::XmlCursor& cur,
                               std::string_view str_name) -> bool {
  const auto opt_val{core::xml_attr(cur, str_name)};
  return opt_val && *opt_val != "0" && *opt_val != "false";
}

[[nodiscard]] auto fn_zip_part(const ZipFile& zf, std::string_view str_name)
    -> const ZipEntry* {
  if (const ZipEntry* p_exact{zip_find(zf, str_name)}) {
    return p_exact;
  }
  std::string str_lower;
  str_lower.reserve(str_name.size());
  for (const char ch : str_name) {
    str_lower.push_back(ch >= 'A' && ch <= 'Z'
                            ? static_cast<char>(ch - 'A' + 'a')
                            : ch);
  }
  for (std::size_t st_i{0}; st_i < zf.vec_entries.size(); ++st_i) {
    if (zf.vec_lower[st_i] == str_lower) {
      return &zf.vec_entries[st_i];
    }
  }
  return nullptr;
}

[[nodiscard]] auto fn_read_part(const ZipFile& zf, std::string_view str_name)
    -> core::Result<std::vector<std::byte>> {
  const ZipEntry* p_entry{fn_zip_part(zf, str_name)};
  if (p_entry == nullptr) {
    return fn_fail(core::ErrorCode::kStreamNotFound,
                   "xlsx: part not found: " + std::string{str_name});
  }
  return zip_read(zf, *p_entry);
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
  std::string str_v;
  std::string str_f;
  std::optional<std::uint32_t> opt_si;
  bool b_f_shared{false};
  if (!core::xml_empty(cur)) {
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
        if (b_name_v && str_v.empty()) {
          str_v = std::move(*res_text);
        } else if (b_name_is) {
          str_v = std::move(*res_text);
        }
      } else if (str_name == "f") {
        const auto opt_ft{core::xml_attr(cur, "t")};
        if (opt_ft && *opt_ft == "shared") {
          b_f_shared = true;
          fn_attr_u32(cur, "si", opt_si);
        }
        const auto res_text{fn_read_text(cur)};
        if (!res_text) {
          return std::unexpected{res_text.error()};
        }
        str_f = std::move(*res_text);
      } else {
        if (const auto res_skip{fn_skip_subtree(cur)}; !res_skip) {
          return std::unexpected{res_skip.error()};
        }
      }
    }
  }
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
    cell.u1_errcode = fn_err_code(str_v);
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
  if (!str_f.empty() || b_f_shared) {
    if (!str_f.empty() && str_f.front() == '=') {
      str_f.erase(0, 1);
    }
    if (b_f_shared) {
      if (!str_f.empty()) {
        cells.map_shared[opt_si.value_or(0)] =
            SharedMaster{str_f, u4_row, u4_col};
        cell.opt_formula = std::move(str_f);
      } else {
        cells.vec_shared.push_back(
            SharedPend{u4_row, u4_col, opt_si.value_or(0)});
      }
      cell.e_id = core::Record::kFormula;
    } else {
      cell.e_id = core::Record::kFormula;
      cell.opt_formula = std::move(str_f);
    }
  }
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

[[nodiscard]] auto fn_walk_sheet(core::XmlCursor& cur, const core::Workbook& wb,
                                 core::Worksheet& ws) -> core::Result<void> {
  SheetCells cells;
  std::vector<core::MergeRange> vec_merges;
  std::uint32_t u4_next_row{0};
  bool b_data{false};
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
      b_data = true;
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
          const auto res_next{fn_walk_row(cur, wb, cells, u4_next_row)};
          if (!res_next) {
            return std::unexpected{res_next.error()};
          }
          u4_next_row = *res_next;
        } else {
          if (const auto res_skip{fn_skip_subtree(cur)}; !res_skip) {
            return std::unexpected{res_skip.error()};
          }
        }
      }
    } else if (str_name == "mergeCells" && !core::xml_empty(cur)) {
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
              vec_merges.push_back(core::MergeRange{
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
    } else if (str_name == "cols" && !core::xml_empty(cur)) {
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
              info.u2_flags |= 0x0001;
            }
            if (fn_attr_set(cur, "customWidth")) {
              info.u2_flags |= 0x0002;
            }
            if (fn_attr_set(cur, "bestFit")) {
              info.u2_flags |= 0x0004;
            }
            ws.vec_colinfo.push_back(info);
          }
        }
      }
    } else if (str_name == "sheetFormatPr") {
      std::optional<double> opt_width;
      fn_attr_fp(cur, "defaultColWidth", opt_width);
      if (opt_width && *opt_width >= 0.0 && *opt_width < 256.0) {
        ws.u2_defcolwidth = static_cast<std::uint16_t>(
            std::min(*opt_width * 256.0 + 0.5, 65535.0));
      }
      if (const auto res_skip{fn_skip_subtree(cur)}; !res_skip) {
        return std::unexpected{res_skip.error()};
      }
    } else {
      if (const auto res_skip{fn_skip_subtree(cur)}; !res_skip) {
        return std::unexpected{res_skip.error()};
      }
    }
  }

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

  for (const core::MergeRange& range : vec_merges) {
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
    b_data = true;
  }

  if (b_data && !vec_sorted.empty()) {
    ws.b_empty = false;
    ws.u4_maxcol = cells.u4_maxcol;
    ws.vec_rows.resize(static_cast<std::size_t>(cells.u4_maxrow) + 1);
    for (core::Cell& cell : vec_sorted) {
      ws.vec_rows[cell.u4_row].vec_cells.push_back(std::move(cell));
    }
  }
  for (std::size_t st_r{0}; st_r < ws.vec_rows.size(); ++st_r) {
    ws.vec_rows[st_r].u4_index = static_cast<std::uint32_t>(st_r);
  }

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
  return {};
}

constexpr std::uint32_t ku4SstReserveCap{1000000};

[[nodiscard]] auto fn_walk_sst(core::XmlCursor& cur, core::Workbook& wb)
    -> core::Result<void> {
  bool b_reserved{false};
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
    if (str_name == "sst" && !b_reserved) {
      b_reserved = true;
      if (const auto opt_count{core::xml_attr_view(cur, "uniqueCount")}) {
        std::uint32_t u4_count{0};
        const auto res_num{std::from_chars(
            opt_count->data(), std::to_address(opt_count->end()), u4_count)};
        if (res_num.ec == std::errc{} &&
            res_num.ptr == std::to_address(opt_count->end())) {
          wb.vec_sst.reserve(std::min(u4_count, ku4SstReserveCap));
        }
      }
      continue;
    }
    if (str_name != "si") {
      continue;
    }
    std::string str_text;
    if (!core::xml_empty(cur)) {
      const int i_depth{core::xml_depth(cur)};
      while (true) {
        const auto res_in{core::xml_next(cur)};
        if (!res_in) {
          return std::unexpected{res_in.error()};
        }
        if (*res_in == core::XmlKind::eEnd) {
          return fn_fail(core::ErrorCode::kParse, "xlsx: unexpected end");
        }
        if (*res_in == core::XmlKind::eEndElem &&
            core::xml_depth(cur) <= i_depth) {
          break;
        }
        if (*res_in == core::XmlKind::eElem &&
            core::xml_local_name(cur) == "rPh") {
          if (const auto res_skip{fn_skip_subtree(cur)}; !res_skip) {
            return std::unexpected{res_skip.error()};
          }
          continue;
        }
        if (*res_in == core::XmlKind::eElem &&
            core::xml_local_name(cur) == "t") {
          const auto res_text{fn_read_text(cur)};
          if (!res_text) {
            return std::unexpected{res_text.error()};
          }
          str_text.append(*res_text);
        }
      }
    }
    wb.vec_sst.push_back(std::move(str_text));
  }
  return {};
}

[[nodiscard]] auto fn_walk_workbook(core::XmlCursor& cur, core::Workbook& wb,
                                    std::vector<std::string>& vec_ids)
    -> core::Result<std::optional<std::uint32_t>> {
  std::optional<std::uint32_t> opt_active;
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
    if (str_name == "sheets" && !core::xml_empty(cur)) {
      const int i_depth{core::xml_depth(cur)};
      while (true) {
        const auto res_in{core::xml_next(cur)};
        if (!res_in) {
          return std::unexpected{res_in.error()};
        }
        if (*res_in == core::XmlKind::eEnd) {
          return fn_fail(core::ErrorCode::kParse, "xlsx: unexpected end");
        }
        if (*res_in == core::XmlKind::eEndElem &&
            core::xml_depth(cur) <= i_depth) {
          break;
        }
        if (*res_in != core::XmlKind::eElem) {
          continue;
        }
        if (core::xml_local_name(cur) == "sheet") {
          const auto opt_name{core::xml_attr(cur, "name")};
          const auto opt_state{core::xml_attr(cur, "state")};
          const auto opt_id{core::xml_attr(cur, "id")};
          if (!opt_id) {
            return fn_fail(core::ErrorCode::kParse,
                           "xlsx: sheet missing r:id");
          }
          core::SheetInfo info;
          info.str_name = opt_name ? std::move(*opt_name) : std::string{};
          if (opt_state && *opt_state == "hidden") {
            info.u1_visibility = 1;
          } else if (opt_state && *opt_state == "veryHidden") {
            info.u1_visibility = 2;
          }
          info.u1_type = 2;
          wb.vec_sheets.push_back(std::move(info));
          vec_ids.push_back(*opt_id);
        }
      }
    } else if (str_name == "workbookPr") {
      const auto opt_1904{core::xml_attr(cur, "date1904")};
      if (opt_1904 && (*opt_1904 == "1" || *opt_1904 == "true")) {
        wb.b_1904 = true;
      }
      if (const auto res_skip{fn_skip_subtree(cur)}; !res_skip) {
        return std::unexpected{res_skip.error()};
      }
    } else if (str_name == "bookViews" && !core::xml_empty(cur)) {
      const int i_depth{core::xml_depth(cur)};
      while (true) {
        const auto res_bv{core::xml_next(cur)};
        if (!res_bv) {
          return std::unexpected{res_bv.error()};
        }
        if (*res_bv == core::XmlKind::eEnd) {
          return fn_fail(core::ErrorCode::kParse, "xlsx: unexpected end");
        }
        if (*res_bv == core::XmlKind::eEndElem &&
            core::xml_depth(cur) <= i_depth) {
          break;
        }
        if (*res_bv != core::XmlKind::eElem) {
          continue;
        }
        if (core::xml_local_name(cur) == "workbookView") {
          fn_attr_u32(cur, "activeTab", opt_active);
        }
        if (const auto res_skip{fn_skip_subtree(cur)}; !res_skip) {
          return std::unexpected{res_skip.error()};
        }
      }
    } else {
      if (const auto res_skip{fn_skip_subtree(cur)}; !res_skip) {
        return std::unexpected{res_skip.error()};
      }
    }
  }
  return opt_active;
}

[[nodiscard]] auto fn_walk_rels(core::XmlCursor& cur,
                                std::map<std::string, std::string>& map_rels)
    -> core::Result<void> {
  while (true) {
    const auto res_kind{core::xml_next(cur)};
    if (!res_kind) {
      return std::unexpected{res_kind.error()};
    }
    if (*res_kind == core::XmlKind::eEnd) {
      break;
    }
    if (*res_kind != core::XmlKind::eElem ||
        core::xml_local_name(cur) != "Relationship") {
      continue;
    }
    const auto opt_id{core::xml_attr(cur, "Id")};
    const auto opt_target{core::xml_attr(cur, "Target")};
    if (opt_id && opt_target) {
      map_rels[*opt_id] = fn_percent_decode(
          fn_norm_part("xl", *opt_target));
    }
  }
  return {};
}

[[nodiscard]] auto fn_walk_content_types(
    core::XmlCursor& cur, std::map<std::string, std::string>& map_types)
    -> core::Result<void> {
  while (true) {
    const auto res_kind{core::xml_next(cur)};
    if (!res_kind) {
      return std::unexpected{res_kind.error()};
    }
    if (*res_kind == core::XmlKind::eEnd) {
      break;
    }
    if (*res_kind != core::XmlKind::eElem ||
        core::xml_local_name(cur) != "Override") {
      continue;
    }
    const auto opt_part{core::xml_attr(cur, "PartName")};
    const auto opt_type{core::xml_attr(cur, "ContentType")};
    if (opt_part && opt_type) {
      std::string str_part{std::string_view{*opt_part}.front() == '/'
                               ? std::string{opt_part->substr(1)}
                               : std::string{*opt_part}};
      map_types[fn_percent_decode(str_part)] = *opt_type;
    }
  }
  return {};
}

[[nodiscard]] auto fn_find_part_by_type(
    const std::map<std::string, std::string>& map_types,
    std::string_view str_suffix) -> std::optional<std::string> {
  for (const auto& [str_part, str_type] : map_types) {
    if (str_type.ends_with(str_suffix)) {
      return str_part;
    }
  }
  return std::nullopt;
}

[[nodiscard]] auto fn_walk_font(core::XmlCursor& cur, core::FontInfo& font)
    -> core::Result<void> {
  if (!core::xml_empty(cur)) {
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
      if (str_name == "sz") {
        std::optional<double> opt_val;
        fn_attr_fp(cur, "val", opt_val);
        if (opt_val && *opt_val >= 0.0 && *opt_val < 1000.0) {
          font.u2_height = static_cast<std::uint16_t>(*opt_val * 20.0 + 0.5);
        }
      } else if (str_name == "name") {
        if (const auto opt_val{core::xml_attr(cur, "val")}) {
          font.str_name = *opt_val;
        }
      } else if (str_name == "b") {
        if (fn_attr_flag(cur, "val")) {
          font.u2_bold = 700;
        }
      } else if (str_name == "i") {
        if (fn_attr_flag(cur, "val")) {
          font.u2_attr |= 0x0002;
        }
      } else if (str_name == "strike") {
        if (fn_attr_flag(cur, "val")) {
          font.u2_attr |= 0x0010;
        }
      } else if (str_name == "outline") {
        if (fn_attr_flag(cur, "val")) {
          font.u2_attr |= 0x0020;
        }
      } else if (str_name == "shadow") {
        if (fn_attr_flag(cur, "val")) {
          font.u2_attr |= 0x0040;
        }
      } else if (str_name == "u") {
        const auto opt_val{core::xml_attr(cur, "val")};
        if (opt_val && (*opt_val == "double" || *opt_val == "doubleAccounting")) {
          font.u1_underline = 2;
        } else if (!opt_val || *opt_val == "single" ||
                   *opt_val == "singleAccounting") {
          font.u1_underline = 1;
        }
      } else if (str_name == "family") {
        std::optional<std::uint32_t> opt_val;
        fn_attr_u32(cur, "val", opt_val);
        if (opt_val && *opt_val <= 0xFF) {
          font.u1_family = static_cast<std::uint8_t>(*opt_val);
        }
      } else if (str_name == "charset") {
        std::optional<std::uint32_t> opt_val;
        fn_attr_u32(cur, "val", opt_val);
        if (opt_val && *opt_val <= 0xFF) {
          font.u1_charset = static_cast<std::uint8_t>(*opt_val);
        }
      } else if (str_name == "color") {
        std::optional<std::uint32_t> opt_val;
        fn_attr_u32(cur, "indexed", opt_val);
        if (opt_val && *opt_val <= 0xFFFF) {
          font.u2_color = static_cast<std::uint16_t>(*opt_val);
        }
      } else if (str_name == "vertAlign") {
        const auto opt_val{core::xml_attr(cur, "val")};
        if (opt_val && *opt_val == "superscript") {
          font.u2_escapement = 1;
        } else if (opt_val && *opt_val == "subscript") {
          font.u2_escapement = 2;
        }
      }
    }
  }
  return {};
}

[[nodiscard]] auto fn_walk_styles(core::XmlCursor& cur, core::Workbook& wb)
    -> core::Result<void> {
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
    if ((str_name == "fonts" || str_name == "cellXfs" || str_name == "numFmts") &&
        core::xml_empty(cur)) {
      continue;
    }
    if (str_name == "fonts") {
      const int i_depth{core::xml_depth(cur)};
      while (true) {
        const auto res_in{core::xml_next(cur)};
        if (!res_in) {
          return std::unexpected{res_in.error()};
        }
        if (*res_in == core::XmlKind::eEnd) {
          return fn_fail(core::ErrorCode::kParse, "xlsx: unexpected end");
        }
        if (*res_in == core::XmlKind::eEndElem &&
            core::xml_depth(cur) <= i_depth) {
          break;
        }
        if (*res_in != core::XmlKind::eElem) {
          continue;
        }
        if (core::xml_local_name(cur) == "font") {
          core::FontInfo font;
          const auto res_font{fn_walk_font(cur, font)};
          if (!res_font) {
            return std::unexpected{res_font.error()};
          }
          wb.vec_fonts.push_back(std::move(font));
        }
      }
    } else if (str_name == "numFmts") {
      const int i_depth{core::xml_depth(cur)};
      while (true) {
        const auto res_in{core::xml_next(cur)};
        if (!res_in) {
          return std::unexpected{res_in.error()};
        }
        if (*res_in == core::XmlKind::eEnd) {
          return fn_fail(core::ErrorCode::kParse, "xlsx: unexpected end");
        }
        if (*res_in == core::XmlKind::eEndElem &&
            core::xml_depth(cur) <= i_depth) {
          break;
        }
        if (*res_in != core::XmlKind::eElem) {
          continue;
        }
        if (core::xml_local_name(cur) == "numFmt") {
          std::optional<std::uint32_t> opt_id;
          fn_attr_u32(cur, "numFmtId", opt_id);
          const auto opt_code{core::xml_attr(cur, "formatCode")};
          if (opt_id && *opt_id <= 0xFFFF) {
            core::FormatInfo info;
            info.u2_index = static_cast<std::uint16_t>(*opt_id);
            if (opt_code) {
              info.str_value = std::string{*opt_code};
            }
            wb.vec_formats.push_back(std::move(info));
          }
        }
      }
    } else if (str_name == "cellXfs") {
      const int i_depth{core::xml_depth(cur)};
      while (true) {
        const auto res_in{core::xml_next(cur)};
        if (!res_in) {
          return std::unexpected{res_in.error()};
        }
        if (*res_in == core::XmlKind::eEnd) {
          return fn_fail(core::ErrorCode::kParse, "xlsx: unexpected end");
        }
        if (*res_in == core::XmlKind::eEndElem &&
            core::xml_depth(cur) <= i_depth) {
          break;
        }
        if (*res_in != core::XmlKind::eElem) {
          continue;
        }
        if (core::xml_local_name(cur) == "xf") {
          core::XfInfo info;
          std::optional<std::uint32_t> opt_font;
          std::optional<std::uint32_t> opt_fmt;
          fn_attr_u32(cur, "fontId", opt_font);
          fn_attr_u32(cur, "numFmtId", opt_fmt);
          if (opt_font && *opt_font <= 0xFFFF) {
            info.u2_font = static_cast<std::uint16_t>(*opt_font);
          }
          if (opt_fmt && *opt_fmt <= 0xFFFF) {
            info.u2_format = static_cast<std::uint16_t>(*opt_fmt);
          }
          wb.vec_xfs.push_back(info);
        }
      }
    }
  }
  return {};
}


[[nodiscard]] auto fn_root(core::XmlCursor& cur) -> core::Result<void> {
  while (true) {
    const auto res_kind{core::xml_next(cur)};
    if (!res_kind) {
      return std::unexpected{res_kind.error()};
    }
    if (*res_kind == core::XmlKind::eEnd) {
      return fn_fail(core::ErrorCode::kParse, "xlsx: no root element");
    }
    if (*res_kind == core::XmlKind::eElem) {
      return {};
    }
  }
}

[[nodiscard]] auto fn_walk_numfmt(core::XmlCursor& cur,
                                  std::vector<core::FormatInfo>& vec_formats,
                                  std::vector<core::XfInfo>& vec_xfs)
    -> core::Result<void> {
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
    if (str_name != "numFmts" && str_name != "cellXfs") {
      if (const auto res_skip{fn_skip_subtree(cur)}; !res_skip) {
        return std::unexpected{res_skip.error()};
      }
      continue;
    }
    if (core::xml_empty(cur)) {
      continue;
    }
    const bool b_fmts{str_name == "numFmts"};
    const int i_depth{core::xml_depth(cur)};
    while (true) {
      const auto res_in{core::xml_next(cur)};
      if (!res_in) {
        return std::unexpected{res_in.error()};
      }
      if (*res_in == core::XmlKind::eEnd) {
        return fn_fail(core::ErrorCode::kParse, "xlsx: unexpected end");
      }
      if (*res_in == core::XmlKind::eEndElem &&
          core::xml_depth(cur) <= i_depth) {
        break;
      }
      if (*res_in != core::XmlKind::eElem) {
        continue;
      }
      if (b_fmts) {
        if (core::xml_local_name(cur) != "numFmt") {
          continue;
        }
        std::optional<std::uint32_t> opt_id;
        fn_attr_u32(cur, "numFmtId", opt_id);
        const auto opt_code{core::xml_attr(cur, "formatCode")};
        if (opt_id && *opt_id <= 0xFFFF) {
          core::FormatInfo info;
          info.u2_index = static_cast<std::uint16_t>(*opt_id);
          if (opt_code) {
            info.str_value = std::string{*opt_code};
          }
          vec_formats.push_back(std::move(info));
        }
      } else {
        if (core::xml_local_name(cur) != "xf") {
          continue;
        }
        std::optional<std::uint32_t> opt_fmt;
        fn_attr_u32(cur, "numFmtId", opt_fmt);
        core::XfInfo info;
        if (opt_fmt && *opt_fmt <= 0xFFFF) {
          info.u2_format = static_cast<std::uint16_t>(*opt_fmt);
        }
        vec_xfs.push_back(info);
      }
    }
  }
  return {};
}

[[nodiscard]] auto fn_xml_open_part(const ZipFile& zf,
                                    std::string_view str_part)
    -> core::Result<core::XmlCursor> {
  const auto res_bytes{fn_read_part(zf, str_part)};
  if (!res_bytes) {
    return std::unexpected{res_bytes.error()};
  }
  return core::xml_open(*res_bytes);
}

[[nodiscard]] auto fn_check_password(std::string_view str_password)
    -> core::Result<void> {
  if (str_password.empty() || core::utf8_valid(str_password)) {
    return {};
  }
  return fn_fail(core::ErrorCode::kInvalid,
                 "xlsx: password has invalid utf-8");
}

[[nodiscard]] auto fn_open_xlsx(std::vector<std::byte> vec_data,
                                core::OpenMode e_mode,
                                std::string_view str_password)
    -> core::Result<core::Workbook> {
  if (const auto res_pw{fn_check_password(str_password)}; !res_pw) {
    return std::unexpected{res_pw.error()};
  }
  if (looks_like_zip(vec_data)) {
    if (!str_password.empty()) {
      return fn_fail(core::ErrorCode::kUnsupportedEncryption,
                     "xlsx: file is not encrypted");
    }
    return load_xlsx(std::move(vec_data), e_mode);
  }
  auto res_plain{xlsx_container_to_zip(std::move(vec_data), str_password)};
  if (!res_plain) {
    return std::unexpected{res_plain.error()};
  }
  return load_xlsx(std::move(*res_plain), e_mode);
}

struct XlsxState {
  ZipFile zf_cache{};
  std::vector<std::string> vec_parts{};
};

auto fn_attach_zip(core::Workbook& wb, ZipFile zf_in,
                   std::vector<std::string> vec_parts) -> void {
  std::unique_ptr<XlsxState> up_state{std::make_unique<XlsxState>(
      std::move(zf_in), std::move(vec_parts))};
  core::workbook_set_attachment(
      wb, up_state.release(), [](void* p_raw) {
        std::default_delete<XlsxState>{}(static_cast<XlsxState*>(p_raw));
      });
}

[[nodiscard]] auto fn_xlsx_state(const core::Workbook& wb)
    -> const XlsxState* {
  return static_cast<const XlsxState*>(core::workbook_attachment(wb));
}

}

auto looks_like_zip(std::span<const std::byte> sp_data) -> bool {
  if (sp_data.size() < 4) {
    return false;
  }
  if (core::u1_at(sp_data, 0) != 0x50 || core::u1_at(sp_data, 1) != 0x4B) {
    return false;
  }
  const std::uint8_t u1_b{core::u1_at(sp_data, 2)};
  return u1_b == 0x03 || u1_b == 0x05 || u1_b == 0x07;
}

auto looks_like_xlsx(std::span<const std::byte> sp_data) -> bool {
  if (looks_like_zip(sp_data)) {
    return true;
  }
  if (sp_data.size() < 8 || sp_data[0] != std::byte{0xD0} ||
      sp_data[1] != std::byte{0xCF} || sp_data[2] != std::byte{0x11} ||
      sp_data[3] != std::byte{0xE0}) {
    return false;
  }
  const auto res_ole{xls::open_ole_buffer(sp_data)};
  if (!res_ole) {
    return false;
  }
  return static_cast<bool>(xls::ole_read_stream(*res_ole, "EncryptionInfo"));
}

auto load_styles_numfmt(
    const ZipFile& zf, std::string_view str_part,
    std::vector<core::FormatInfo>& vec_formats,
    std::vector<core::XfInfo>& vec_xfs) -> core::Result<void> {
  const auto res_bytes{fn_read_part(zf, str_part)};
  if (!res_bytes) {
    return std::unexpected{res_bytes.error()};
  }
  auto res_cur{core::xml_open(*res_bytes)};
  if (!res_cur) {
    return std::unexpected{res_cur.error()};
  }
  if (const auto res_root{fn_root(*res_cur)}; !res_root) {
    return std::unexpected{res_root.error()};
  }
  return fn_walk_numfmt(*res_cur, vec_formats, vec_xfs);
}

auto load_xlsx(std::vector<std::byte> vec_zip, core::OpenMode e_mode)
    -> core::Result<core::Workbook> {
  core::Workbook wb;
  auto res_zf{zip_open_owned(std::move(vec_zip))};
  if (!res_zf) {
    return std::unexpected{res_zf.error()};
  }
  const ZipFile& zf{*res_zf};

  std::map<std::string, std::string> map_types;
  {
    auto res_ct{fn_xml_open_part(zf, "[Content_Types].xml")};
    if (!res_ct) {
      return std::unexpected{res_ct.error()};
    }
    if (const auto res_root{fn_root(*res_ct)}; !res_root) {
      return std::unexpected{res_root.error()};
    }
    const auto res_walk{fn_walk_content_types(*res_ct, map_types)};
    if (!res_walk) {
      return std::unexpected{res_walk.error()};
    }
  }

  std::vector<std::string> vec_ids;
  std::optional<std::uint32_t> opt_active;
  {
    auto res_wb{fn_xml_open_part(zf, "xl/workbook.xml")};
    if (!res_wb) {
      return std::unexpected{res_wb.error()};
    }
    if (const auto res_root{fn_root(*res_wb)}; !res_root) {
      return std::unexpected{res_root.error()};
    }
    const auto res_active{fn_walk_workbook(*res_wb, wb, vec_ids)};
    if (!res_active) {
      return std::unexpected{res_active.error()};
    }
    opt_active = *res_active;
  }
  if (wb.vec_sheets.empty()) {
    return fn_fail(core::ErrorCode::kParse, "xlsx: no sheets");
  }

  std::map<std::string, std::string> map_rels;
  {
    auto res_rels{fn_xml_open_part(zf, "xl/_rels/workbook.xml.rels")};
    if (!res_rels) {
      return std::unexpected{res_rels.error()};
    }
    if (const auto res_root{fn_root(*res_rels)}; !res_root) {
      return std::unexpected{res_root.error()};
    }
    const auto res_walk{fn_walk_rels(*res_rels, map_rels)};
    if (!res_walk) {
      return std::unexpected{res_walk.error()};
    }
  }

  std::vector<std::string> vec_parts;
  vec_parts.reserve(vec_ids.size());
  for (const std::string& str_id : vec_ids) {
    const auto it_find{map_rels.find(str_id)};
    if (it_find == map_rels.end()) {
      return fn_fail(core::ErrorCode::kParse,
                     "xlsx: sheet relationship missing");
    }
    const auto it_type{map_types.find(it_find->second)};
    if (it_type != map_types.end() &&
        it_type->second.ends_with("worksheet+xml")) {
      wb.vec_sheets[vec_parts.size()].u1_type = 0;
    }
    vec_parts.push_back(it_find->second);
  }
  wb.u2_active_sheet =
      opt_active && *opt_active < wb.vec_sheets.size()
          ? static_cast<std::uint16_t>(*opt_active)
          : 0;

  if (const auto opt_sst{fn_find_part_by_type(map_types, "sharedStrings+xml")}) {
    auto res_sst{fn_xml_open_part(zf, *opt_sst)};
    if (!res_sst) {
      return std::unexpected{res_sst.error()};
    }
    const auto res_walk{fn_walk_sst(*res_sst, wb)};
    if (!res_walk) {
      return std::unexpected{res_walk.error()};
    }
  }

  if (const auto opt_st{fn_find_part_by_type(map_types, "styles+xml")}) {
    if (e_mode == core::OpenMode::eFull) {
      auto res_st{fn_xml_open_part(zf, *opt_st)};
      if (!res_st) {
        return std::unexpected{res_st.error()};
      }
      if (const auto res_root{fn_root(*res_st)}; !res_root) {
        return std::unexpected{res_root.error()};
      }
      const auto res_walk{fn_walk_styles(*res_st, wb)};
      if (!res_walk) {
        return std::unexpected{res_walk.error()};
      }
    } else {
      const auto res_numfmt{
          load_styles_numfmt(zf, *opt_st, wb.vec_formats, wb.vec_xfs)};
      if (!res_numfmt) {
        return std::unexpected{res_numfmt.error()};
      }
    }
  }

  fn_attach_zip(wb, std::move(*res_zf), std::move(vec_parts));
  wb.u2_codepage = 1200;
  wb.b_xlsx = true;
  return wb;
}

auto open_xlsx_file(const std::filesystem::path& pth_file,
                    core::OpenMode e_mode, std::string_view str_password)
    -> core::Result<core::Workbook> {
  if (const auto res_pw{fn_check_password(str_password)}; !res_pw) {
    return std::unexpected{res_pw.error()};
  }
  auto res_data{core::read_file_bytes(pth_file)};
  if (!res_data) {
    return std::unexpected{res_data.error()};
  }
  return fn_open_xlsx(std::move(*res_data), e_mode, str_password);
}

auto open_xlsx_buffer(std::span<const std::byte> sp_data,
                      core::OpenMode e_mode, std::string_view str_password)
    -> core::Result<core::Workbook> {
  return fn_open_xlsx(std::vector<std::byte>{sp_data.begin(), sp_data.end()},
                      e_mode, str_password);
}

auto open_xlsx_owned(std::vector<std::byte> vec_data,
                     core::OpenMode e_mode, std::string_view str_password)
    -> core::Result<core::Workbook> {
  return fn_open_xlsx(std::move(vec_data), e_mode, str_password);
}

auto xlsx_container_to_zip(std::vector<std::byte> vec_data,
                           std::string_view str_password)
    -> core::Result<std::vector<std::byte>> {
  auto res_ole{xls::open_ole_owned(std::move(vec_data))};
  if (!res_ole) {
    return std::unexpected{res_ole.error()};
  }
  auto res_info{xls::ole_read_stream(*res_ole, "EncryptionInfo")};
  if (!res_info) {
    return fn_fail(core::ErrorCode::kParse,
                   "xlsx: EncryptionInfo stream missing");
  }
  auto res_pkg{xls::ole_read_stream(*res_ole, "EncryptedPackage")};
  if (!res_pkg) {
    return fn_fail(core::ErrorCode::kParse,
                   "xlsx: EncryptedPackage stream missing");
  }
  return core::ooxml_decrypt(*res_info, *res_pkg, str_password);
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
