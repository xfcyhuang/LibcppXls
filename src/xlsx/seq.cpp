module cppxls.xlsx;

import std;
import cppxls.core;

namespace cppxls::xlsx {

namespace {

[[nodiscard]] auto fn_walk_sheets(core::XmlCursor& cur, SeqStream& stream,
                                  std::vector<std::string>& vec_ids)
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
        if (*res_in != core::XmlKind::eElem ||
            core::xml_local_name(cur) != "sheet") {
          continue;
        }
        const auto opt_name{core::xml_attr(cur, "name")};
        const auto opt_id{core::xml_attr(cur, "id")};
        if (!opt_id) {
          return fn_fail(core::ErrorCode::kParse, "xlsx: sheet missing r:id");
        }
        stream.vec_sheet_names.push_back(
            opt_name ? std::move(*opt_name) : std::string{});
        vec_ids.push_back(*opt_id);
      }
    } else if (str_name == "workbookPr") {
      if (const auto opt_dm{core::xml_attr(cur, "date1904")}) {
        stream.b_1904 = *opt_dm == "1" || *opt_dm == "true";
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
  return {};
}

[[nodiscard]] auto fn_seq_prepare(std::vector<std::byte> vec_data,
                                  std::string_view str_password)
    -> core::Result<std::vector<std::byte>> {
  if (const auto res_pw{fn_check_password(str_password)}; !res_pw) {
    return std::unexpected{res_pw.error()};
  }
  if (looks_like_zip(vec_data)) {
    if (!str_password.empty()) {
      return fn_fail(core::ErrorCode::kUnsupportedEncryption,
                     "xlsx: file is not encrypted");
    }
    return vec_data;
  }
  return xlsx_container_to_zip(std::move(vec_data), str_password);
}

[[nodiscard]] auto fn_seq_init_parts(SeqStream& stream) -> core::Result<void> {
  const ZipFile& zf{*stream.opt_zf};

  std::map<std::string, std::string> map_types;
  {
    auto res_cur{fn_xml_open_part(zf, "[Content_Types].xml")};
    if (!res_cur) {
      return std::unexpected{res_cur.error()};
    }
    if (const auto res_walk{fn_walk_content_types(*res_cur, map_types)};
        !res_walk) {
      return std::unexpected{res_walk.error()};
    }
  }
  std::vector<std::string> vec_ids;
  {
    auto res_cur{fn_xml_open_part(zf, "xl/workbook.xml")};
    if (!res_cur) {
      return std::unexpected{res_cur.error()};
    }
    if (const auto res_root{fn_root(*res_cur)}; !res_root) {
      return std::unexpected{res_root.error()};
    }
    if (const auto res_walk{fn_walk_sheets(*res_cur, stream, vec_ids)};
        !res_walk) {
      return std::unexpected{res_walk.error()};
    }
  }
  std::map<std::string, std::string> map_rels;
  {
    auto res_cur{fn_xml_open_part(zf, "xl/_rels/workbook.xml.rels")};
    if (!res_cur) {
      return std::unexpected{res_cur.error()};
    }
    if (const auto res_root{fn_root(*res_cur)}; !res_root) {
      return std::unexpected{res_root.error()};
    }
    if (const auto res_walk{fn_walk_rels(*res_cur, map_rels)};
        !res_walk) {
      return std::unexpected{res_walk.error()};
    }
  }
  std::vector<std::string> vec_names_kept;
  for (std::size_t st_i{0}; st_i < vec_ids.size(); ++st_i) {
    const auto it_find{map_rels.find(vec_ids[st_i])};
    if (it_find == map_rels.end()) {
      return fn_fail(core::ErrorCode::kParse,
                     "xlsx: sheet relationship missing");
    }
    const auto it_type{map_types.find(it_find->second)};
    if (it_type != map_types.end() &&
        it_type->second.ends_with("worksheet+xml")) {
      vec_names_kept.push_back(std::move(stream.vec_sheet_names[st_i]));
      stream.vec_sheet_parts.push_back(it_find->second);
    }
  }
  stream.vec_sheet_names = std::move(vec_names_kept);
  const auto it_sst{std::ranges::find_if(
      map_types, [](const auto& kv) {
        return kv.second.ends_with("sharedStrings+xml");
      })};
  if (it_sst != map_types.end()) {
    auto res_cur{fn_xml_open_part(zf, it_sst->first)};
    if (!res_cur) {
      return std::unexpected{res_cur.error()};
    }
    if (const auto res_walk{fn_walk_sst(*res_cur, stream.vec_sst)}; !res_walk) {
      return std::unexpected{res_walk.error()};
    }
  }
  const auto it_styles{std::ranges::find_if(
      map_types, [](const auto& kv) {
        return kv.second.ends_with("styles+xml");
      })};
  if (it_styles != map_types.end()) {
    if (const auto res_styles{load_styles_numfmt(
            zf, it_styles->first, stream.vec_formats, stream.vec_xfs)};
        !res_styles) {
      return std::unexpected{res_styles.error()};
    }
  }
  stream.opt_cur.reset();
  return {};
}

[[nodiscard]] auto fn_seq_init(SeqStream& stream) -> core::Result<void> {
  auto res_zf{zip_open_owned(std::move(stream.vec_zip))};
  if (!res_zf) {
    return std::unexpected{res_zf.error()};
  }
  stream.opt_zf = std::move(*res_zf);
  return fn_seq_init_parts(stream);
}

[[nodiscard]] auto fn_value_bad() -> std::unexpected<core::Error> {
  return fn_fail(core::ErrorCode::kParse, "xlsx: bad value element");
}

auto fn_fill_dispatch(std::string_view str_v, std::string_view str_type,
                      SeqStream& stream, SeqCell& cell) -> bool {
  if (str_type == "s") {
    std::uint32_t u4_idx{0};
    const auto res_num{
        std::from_chars(str_v.data(), std::to_address(str_v.end()), u4_idx)};
    if (res_num.ec != std::errc{} ||
        res_num.ptr != std::to_address(str_v.end()) ||
        u4_idx >= stream.vec_sst.size()) {
      return false;
    }
    cell.e_id = core::Record::kLabelSst;
    cell.str_text = stream.vec_sst[u4_idx];
    return true;
  }
  if (str_type == "str") {
    stream.str_scratch.assign(str_v);
    cell.str_text = stream.str_scratch;
    cell.e_id = core::Record::kFormula;
    cell.b_text = true;
    return true;
  }
  if (str_type == "b") {
    cell.e_id = core::Record::kBoolErr;
    cell.b_bool = true;
    cell.fp8_value = str_v == "1" ? 1.0 : 0.0;
    return true;
  }
  if (str_type == "e") {
    cell.e_id = core::Record::kBoolErr;
    cell.b_err = true;
    cell.e_errcode = fn_err_code(str_v);
    return true;
  }
  if (str_v.empty()) {
    return true;
  }
  double fp_val{0.0};
  const auto res_num{
      std::from_chars(str_v.data(), std::to_address(str_v.end()), fp_val)};
  if (res_num.ec != std::errc{} ||
      res_num.ptr != std::to_address(str_v.end())) {
    return false;
  }
  cell.e_id = core::Record::kNumber;
  cell.fp8_value = fp_val;
  return true;
}

[[nodiscard]] auto fn_fill_value(core::XmlCursor& cur,
                                 std::string_view str_type,
                                 SeqStream& stream, SeqCell& cell)
    -> core::Result<void> {
  if (core::xml_empty(cur)) {
    return fn_fill_dispatch(std::string_view{}, str_type, stream, cell)
               ? core::Result<void>{}
               : fn_fail(core::ErrorCode::kParse, "xlsx: bad cell value");
  }
  const int i_depth{core::xml_depth(cur)};
  while (true) {
    const auto res_kind{core::xml_next(cur)};
    if (!res_kind) {
      return fn_value_bad();
    }
    if (*res_kind == core::XmlKind::eEnd) {
      return fn_value_bad();
    }
    if (*res_kind == core::XmlKind::eEndElem &&
        core::xml_depth(cur) <= i_depth) {
      return fn_fill_dispatch(std::string_view{}, str_type, stream, cell)
                 ? core::Result<void>{}
                 : fn_fail(core::ErrorCode::kParse,
                           "xlsx: bad cell value");
    }
    if (*res_kind == core::XmlKind::eElem) {
      return fn_value_bad();
    }
    if (*res_kind != core::XmlKind::eText) {
      continue;
    }
    const bool b_ok{
        fn_fill_dispatch(core::xml_value(cur), str_type, stream, cell)};
    while (true) {
      const auto res_next{core::xml_next(cur)};
      if (!res_next) {
        return fn_value_bad();
      }
      if (*res_next == core::XmlKind::eEnd) {
        return fn_value_bad();
      }
      if (*res_next == core::XmlKind::eEndElem &&
          core::xml_depth(cur) <= i_depth) {
        return b_ok ? core::Result<void>{}
                    : fn_fail(core::ErrorCode::kParse,
                              "xlsx: bad cell value");
      }
      if (*res_next == core::XmlKind::eText ||
          *res_next == core::XmlKind::eElem) {
        return fn_value_bad();
      }
    }
  }
}

auto fn_seq_on_end_elem(core::XmlCursor& cur, SeqStream& stream) -> bool {
  const std::string_view str_name{core::xml_local_name(cur)};
  if (str_name == "row") {
    stream.u4_next_row = stream.u4_row_cur + 1;
    return false;
  }
  if (str_name == "worksheet") {
    stream.b_root_closed = true;
    stream.b_sheet_done = true;
    return true;
  }
  if (str_name == "sheetData") {
    stream.b_sheet_done = true;
    return true;
  }
  return false;
}

[[nodiscard]] auto fn_seq_on_row(core::XmlCursor& cur, SeqStream& stream)
    -> core::Result<void> {
  if (const auto opt_r{core::xml_attr(cur, "r")}) {
    std::uint32_t u4_val{0};
    const auto res_num{std::from_chars(
        opt_r->data(), std::to_address(opt_r->end()), u4_val)};
    if (res_num.ec != std::errc{} ||
        res_num.ptr != std::to_address(opt_r->end()) || u4_val < 1 ||
        u4_val > 1048576) {
      return fn_fail(core::ErrorCode::kParse, "xlsx: bad row number");
    }
    stream.u4_next_row = u4_val - 1;
  }
  stream.u4_row_cur = stream.u4_next_row;
  stream.u4_next_col = 0;
  return {};
}

[[nodiscard]] auto fn_seq_cell_col(const core::XmlPick3& pick,
                                   SeqStream& stream)
    -> core::Result<std::uint32_t> {
  std::uint32_t u4_col{stream.u4_next_col};
  const auto opt_r{pick.opt_a};
  if (opt_r) {
    std::uint32_t u4_letters{0};
    std::size_t st_i{0};
    for (; st_i < opt_r->size() && (*opt_r)[st_i] >= 'A' &&
           (*opt_r)[st_i] <= 'Z';
         ++st_i) {
      u4_letters = u4_letters * 26 +
                   static_cast<std::uint32_t>((*opt_r)[st_i] - 'A' + 1);
      if (u4_letters > 18278) {
        break;
      }
    }
    if (st_i == 0 || st_i == opt_r->size() || u4_letters == 0 ||
        u4_letters > 18278) {
      return fn_fail(core::ErrorCode::kParse, "xlsx: bad cell ref");
    }
    std::uint32_t u4_digits{0};
    bool b_bad{false};
    for (; st_i < opt_r->size(); ++st_i) {
      const char ch{(*opt_r)[st_i]};
      if (ch < '0' || ch > '9') {
        b_bad = true;
        break;
      }
      u4_digits = u4_digits * 10 + static_cast<std::uint32_t>(ch - '0');
      if (u4_digits > 1048576) {
        b_bad = true;
        break;
      }
    }
    if (b_bad || u4_digits == 0) {
      return fn_fail(core::ErrorCode::kParse, "xlsx: bad cell ref");
    }
    u4_col = u4_letters - 1;
  }
  if (u4_col > 16383) {
    return fn_fail(core::ErrorCode::kParse, "xlsx: column out of range");
  }
  stream.u4_next_col = u4_col + 1;
  return u4_col;
}

[[nodiscard]] auto fn_seq_cell_children(core::XmlCursor& cur,
                                        std::string_view str_type,
                                        SeqStream& stream, SeqCell& cell)
    -> core::Result<bool> {
  const int i_depth{core::xml_depth(cur)};
  bool b_formula{false};
  while (true) {
    const auto res_child{core::xml_next(cur)};
    if (!res_child) {
      return std::unexpected{res_child.error()};
    }
    if (*res_child == core::XmlKind::eEnd) {
      return fn_fail(core::ErrorCode::kParse, "xlsx: unexpected end");
    }
    if (*res_child == core::XmlKind::eEndElem &&
        core::xml_depth(cur) <= i_depth) {
      break;
    }
    if (*res_child != core::XmlKind::eElem) {
      continue;
    }
    const std::string_view str_child{core::xml_local_name(cur)};
    if (str_child == "v") {
      if (const auto res_fill{fn_fill_value(cur, str_type, stream, cell)};
          !res_fill) {
        return std::unexpected{res_fill.error()};
      }
    } else if (str_child == "is") {
      const auto res_text{fn_read_text(cur)};
      if (!res_text) {
        return std::unexpected{res_text.error()};
      }
      stream.str_scratch = std::move(*res_text);
      cell.str_text = stream.str_scratch;
      cell.e_id = core::Record::kLabel;
    } else if (str_child == "f") {
      const auto res_text{fn_read_text(cur)};
      if (!res_text) {
        return std::unexpected{res_text.error()};
      }
      if (!res_text->empty()) {
        std::string_view str_view{*res_text};
        if (str_view.front() == '=') {
          str_view.remove_prefix(1);
        }
        stream.str_scratch_f.assign(str_view);
        cell.str_formula = stream.str_scratch_f;
        b_formula = true;
      }
    } else {
      if (const auto res_skip{fn_skip_subtree(cur)}; !res_skip) {
        return std::unexpected{res_skip.error()};
      }
    }
  }
  return b_formula;
}

[[nodiscard]] auto fn_seq_read_cell(core::XmlCursor& cur, SeqStream& stream)
    -> core::Result<SeqCell> {
  const std::uint32_t u4_row{stream.u4_next_row};
  const core::XmlPick3 pick{core::xml_attr_pick3(cur, "r", "t", "s")};
  auto res_col{fn_seq_cell_col(pick, stream)};
  if (!res_col) {
    return std::unexpected{res_col.error()};
  }
  const std::uint32_t u4_col{*res_col};

  const auto opt_t{pick.opt_b};
  std::string str_type{"n"};
  if (opt_t) {
    str_type.assign(*opt_t);
  }
  std::uint16_t u2_xf{0};
  if (const auto opt_s{pick.opt_c}) {
    std::uint32_t u4_style{0};
    const auto res_num{std::from_chars(
        opt_s->data(), std::to_address(opt_s->end()), u4_style)};
    if (res_num.ec == std::errc{} &&
        res_num.ptr == std::to_address(opt_s->end()) &&
        u4_style <= 0xFFFF) {
      u2_xf = static_cast<std::uint16_t>(u4_style);
    }
  }
  SeqCell cell;
  cell.u4_row = u4_row;
  cell.u4_col = u4_col;
  cell.u2_xf = u2_xf;
  bool b_formula{false};
  if (!core::xml_empty(cur)) {
    auto res_children{fn_seq_cell_children(cur, str_type, stream, cell)};
    if (!res_children) {
      return std::unexpected{res_children.error()};
    }
    b_formula = *res_children;
  }
  if (b_formula) {
    cell.e_id = core::Record::kFormula;
  }
  return cell;
}

}

auto seq_open_file(const std::filesystem::path& pth_file,
                   std::string_view str_password) -> core::Result<SeqStream> {
  if (const auto res_pw{fn_check_password(str_password)}; !res_pw) {
    return std::unexpected{res_pw.error()};
  }
  auto res_data{core::read_file_bytes(pth_file)};
  if (!res_data) {
    return std::unexpected{res_data.error()};
  }
  return seq_open_owned(std::move(*res_data), str_password);
}

auto seq_open_buffer(std::span<const std::byte> sp_data,
                     std::string_view str_password) -> core::Result<SeqStream> {
  return seq_open_owned(std::vector<std::byte>{sp_data.begin(), sp_data.end()},
                        str_password);
}

auto seq_open_owned(std::vector<std::byte> vec_data,
                    std::string_view str_password) -> core::Result<SeqStream> {
  auto res_zip{fn_seq_prepare(std::move(vec_data), str_password)};
  if (!res_zip) {
    return std::unexpected{res_zip.error()};
  }
  SeqStream stream;
  stream.vec_zip = std::move(*res_zip);
  if (const auto res_init{fn_seq_init(stream)}; !res_init) {
    return std::unexpected{res_init.error()};
  }
  return stream;
}

auto seq_sheet_next(SeqStream& stream)
    -> core::Result<std::optional<std::string_view>> {
  if (stream.st_sheet >= stream.vec_sheet_parts.size()) {
    stream.b_in_sheet = false;
    stream.opt_cur.reset();
    return std::optional<std::string_view>{};
  }
  const std::size_t st_idx{stream.st_sheet};
  ++stream.st_sheet;
  stream.opt_cur.reset();
  auto res_cur{
      fn_xml_open_part(*stream.opt_zf, stream.vec_sheet_parts[st_idx])};
  if (!res_cur) {
    return std::unexpected{res_cur.error()};
  }
  if (const auto res_root{fn_root(*res_cur)}; !res_root) {
    return std::unexpected{res_root.error()};
  }
  stream.opt_cur = std::move(*res_cur);
  stream.b_in_sheet = true;
  stream.b_sheet_done = false;
  stream.b_root_closed = false;
  stream.u4_next_row = 0;
  return std::optional<std::string_view>{stream.vec_sheet_names[st_idx]};
}

auto seq_cell_next(SeqStream& stream)
    -> core::Result<std::optional<SeqCell>> {
  if (!stream.b_in_sheet || stream.b_sheet_done) {
    return std::optional<SeqCell>{};
  }
  core::XmlCursor& cur{*stream.opt_cur};
  while (true) {
    const auto res_kind{core::xml_next(cur)};
    if (!res_kind) {
      return std::unexpected{res_kind.error()};
    }
    if (*res_kind == core::XmlKind::eEnd) {
      if (core::xml_had_error(cur) || !stream.b_root_closed) {
        return fn_fail(core::ErrorCode::kParse, "xlsx: truncated sheet xml");
      }
      stream.b_sheet_done = true;
      return std::optional<SeqCell>{};
    }
    if (*res_kind == core::XmlKind::eEndElem) {
      if (fn_seq_on_end_elem(cur, stream)) {
        return std::optional<SeqCell>{};
      }
      continue;
    }
    if (*res_kind != core::XmlKind::eElem) {
      continue;
    }
    const std::string_view str_name{core::xml_local_name(cur)};
    if (str_name == "sheetData") {
      if (core::xml_empty(cur)) {
        stream.b_sheet_done = true;
        return std::optional<SeqCell>{};
      }
      continue;
    }
    if (str_name == "row") {
      if (const auto res_row{fn_seq_on_row(cur, stream)}; !res_row) {
        return std::unexpected{res_row.error()};
      }
      continue;
    }
    if (str_name != "c") {
      if (const auto res_skip{fn_skip_subtree(cur)}; !res_skip) {
        return std::unexpected{res_skip.error()};
      }
      continue;
    }
    auto res_cell{fn_seq_read_cell(cur, stream)};
    if (!res_cell) {
      return std::unexpected{res_cell.error()};
    }
    return std::optional<SeqCell>{std::move(*res_cell)};
  }
}

}

