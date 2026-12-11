module cppxls.xlsx;

import std;
import cppxls.core;

namespace cppxls::xlsx {

namespace {

[[nodiscard]] auto fn_walk_sheets(core::XmlCursor& cur_scan,
                                  SeqStream& stream_state,
                                  std::vector<std::string>& vec_ids)
    -> core::Result<void> {
  while (true) {
    const auto res_kind{core::xml_next(cur_scan)};
    if (!res_kind) {
      return std::unexpected{res_kind.error()};
    }
    if (*res_kind == core::XmlKind::kEnd) {
      break;
    }
    if (*res_kind != core::XmlKind::kElem) {
      continue;
    }
    const std::string_view str_name{core::xml_local_name(cur_scan)};
    if (str_name == "sheets" && !core::xml_empty(cur_scan)) {
      const int i4_depth{core::xml_depth(cur_scan)};
      while (true) {
        const auto res_in{core::xml_next(cur_scan)};
        if (!res_in) {
          return std::unexpected{res_in.error()};
        }
        if (*res_in == core::XmlKind::kEnd) {
          return core::fail(core::ErrorCode::kParse, "xlsx: unexpected end");
        }
        if (*res_in == core::XmlKind::kEndElem &&
            core::xml_depth(cur_scan) <= i4_depth) {
          break;
        }
        if (*res_in != core::XmlKind::kElem ||
            core::xml_local_name(cur_scan) != "sheet") {
          continue;
        }
        const auto opt_name{core::xml_attr(cur_scan, "name")};
        const auto opt_id{core::xml_attr(cur_scan, "id")};
        if (!opt_id) {
          return core::fail(core::ErrorCode::kParse,
                            "xlsx: sheet missing r:id");
        }
        stream_state.vec_sheet_names.push_back(opt_name ? std::move(*opt_name)
                                                        : std::string{});
        vec_ids.push_back(*opt_id);
      }
    } else if (str_name == "workbookPr") {
      if (const auto opt_dm{core::xml_attr(cur_scan, "date1904")}) {
        stream_state.b_1904 = *opt_dm == "1" || *opt_dm == "true";
      }
      if (const auto res_skip{fn_skip_subtree(cur_scan)}; !res_skip) {
        return std::unexpected{res_skip.error()};
      }
    } else {
      if (const auto res_skip{fn_skip_subtree(cur_scan)}; !res_skip) {
        return std::unexpected{res_skip.error()};
      }
    }
  }
  return {};
}

[[nodiscard]] auto fn_seq_init_parts(SeqStream& stream_state)
    -> core::Result<void> {
  const ZipFile& zf_source{*stream_state.opt_zf};

  std::map<std::string, std::string> map_types{};
  {
    auto res_cur{fn_xml_open_part(zf_source, "[Content_Types].xml")};
    if (!res_cur) {
      return std::unexpected{res_cur.error()};
    }
    if (const auto res_walk{fn_walk_content_types(*res_cur, map_types)};
        !res_walk) {
      return std::unexpected{res_walk.error()};
    }
  }
  std::vector<std::string> vec_ids{};
  {
    auto res_cur{fn_xml_open_part(zf_source, "xl/workbook.xml")};
    if (!res_cur) {
      return std::unexpected{res_cur.error()};
    }
    if (const auto res_root{fn_root(*res_cur)}; !res_root) {
      return std::unexpected{res_root.error()};
    }
    if (const auto res_walk{fn_walk_sheets(*res_cur, stream_state, vec_ids)};
        !res_walk) {
      return std::unexpected{res_walk.error()};
    }
  }
  std::map<std::string, std::string> map_rels{};
  {
    auto res_cur{fn_xml_open_part(zf_source, "xl/_rels/workbook.xml.rels")};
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
  std::vector<std::string> vec_names_kept{};
  for (std::size_t st_i{0}; st_i < vec_ids.size(); ++st_i) {
    const auto it_find{map_rels.find(vec_ids[st_i])};
    if (it_find == map_rels.end()) {
      return core::fail(core::ErrorCode::kParse,
                     "xlsx: sheet relationship missing");
    }
    const auto it_type{map_types.find(it_find->second)};
    if (it_type != map_types.end() &&
        it_type->second.ends_with("worksheet+xml")) {
      vec_names_kept.push_back(std::move(stream_state.vec_sheet_names[st_i]));
      stream_state.vec_sheet_parts.push_back(it_find->second);
    }
  }
  stream_state.vec_sheet_names = std::move(vec_names_kept);
  const auto it_sst{std::ranges::find_if(map_types, [](const auto& pair_kv) {
    return pair_kv.second.ends_with("sharedStrings+xml");
  })};
  if (it_sst != map_types.end()) {
    auto res_cur{fn_xml_open_part(zf_source, it_sst->first)};
    if (!res_cur) {
      return std::unexpected{res_cur.error()};
    }
    if (const auto res_walk{fn_walk_sst(*res_cur, stream_state.vec_sst)};
        !res_walk) {
      return std::unexpected{res_walk.error()};
    }
  }
  const auto it_styles{std::ranges::find_if(map_types, [](const auto& pair_kv) {
    return pair_kv.second.ends_with("styles+xml");
  })};
  if (it_styles != map_types.end()) {
    if (const auto res_styles{load_styles_numfmt(zf_source, it_styles->first,
                                                 stream_state.vec_formats,
                                                 stream_state.vec_xfs)};
        !res_styles) {
      return std::unexpected{res_styles.error()};
    }
  }
  stream_state.opt_cur.reset();
  return {};
}

[[nodiscard]] auto fn_seq_init(SeqStream& stream_state) -> core::Result<void> {
  auto res_zf{zip_open_owned(std::move(stream_state.vec_zip))};
  if (!res_zf) {
    return std::unexpected{res_zf.error()};
  }
  stream_state.opt_zf = std::move(*res_zf);
  return fn_seq_init_parts(stream_state);
}

[[nodiscard]] auto fn_seq_open(std::vector<std::byte> vec_data,
                               std::string_view str_password)
    -> core::Result<SeqStream> {
  auto res_zip{fn_pkg_to_zip(std::move(vec_data), str_password)};
  if (!res_zip) {
    return std::unexpected{res_zip.error()};
  }
  SeqStream stream_out{};
  stream_out.vec_zip = std::move(*res_zip);
  if (const auto res_init{fn_seq_init(stream_out)}; !res_init) {
    return std::unexpected{res_init.error()};
  }
  return stream_out;
}

[[nodiscard]] auto fn_value_bad() -> std::unexpected<core::Error> {
  return core::fail(core::ErrorCode::kParse, "xlsx: bad value element");
}

auto fn_fill_dispatch(std::string_view str_v, std::string_view str_type,
                      SeqStream& stream_state, SeqCell& scell_target) -> bool {
  if (str_type == "s") {
    std::uint32_t u4_idx{0};
    const auto res_num{
        std::from_chars(str_v.data(), std::to_address(str_v.end()), u4_idx)};
    if (res_num.ec != std::errc{} ||
        res_num.ptr != std::to_address(str_v.end()) ||
        u4_idx >= stream_state.vec_sst.size()) {
      return false;
    }
    scell_target.e_id = core::Record::kLabelSst;
    scell_target.str_text = stream_state.vec_sst[u4_idx];
    return true;
  }
  if (str_type == "str") {
    stream_state.str_scratch.assign(str_v);
    scell_target.str_text = stream_state.str_scratch;
    scell_target.e_id = core::Record::kFormula;
    scell_target.b_text = true;
    return true;
  }
  if (str_type == "b") {
    scell_target.e_id = core::Record::kBoolErr;
    scell_target.b_bool = true;
    scell_target.fp8_value = str_v == "1" ? 1.0 : 0.0;
    return true;
  }
  if (str_type == "e") {
    scell_target.e_id = core::Record::kBoolErr;
    scell_target.b_err = true;
    scell_target.e_errcode = fn_err_code(str_v);
    return true;
  }
  if (str_v.empty()) {
    return true;
  }
  double fp8_val{0.0};
  const auto res_num{
      std::from_chars(str_v.data(), std::to_address(str_v.end()), fp8_val)};
  if (res_num.ec != std::errc{} ||
      res_num.ptr != std::to_address(str_v.end())) {
    return false;
  }
  scell_target.e_id = core::Record::kNumber;
  scell_target.fp8_value = fp8_val;
  return true;
}

[[nodiscard]] auto fn_fill_value(core::XmlCursor& cur_scan,
                                 std::string_view str_type,
                                 SeqStream& stream_state, SeqCell& scell_target)
    -> core::Result<void> {
  if (core::xml_empty(cur_scan)) {
    return fn_fill_dispatch(std::string_view{}, str_type, stream_state,
                            scell_target)
               ? core::Result<void>{}
               : core::fail(core::ErrorCode::kParse, "xlsx: bad cell value");
  }
  const int i4_depth{core::xml_depth(cur_scan)};
  while (true) {
    const auto res_kind{core::xml_next(cur_scan)};
    if (!res_kind) {
      return fn_value_bad();
    }
    if (*res_kind == core::XmlKind::kEnd) {
      return fn_value_bad();
    }
    if (*res_kind == core::XmlKind::kEndElem &&
        core::xml_depth(cur_scan) <= i4_depth) {
      return fn_fill_dispatch(std::string_view{}, str_type, stream_state,
                              scell_target)
                 ? core::Result<void>{}
                 : core::fail(core::ErrorCode::kParse,
                           "xlsx: bad cell value");
    }
    if (*res_kind == core::XmlKind::kElem) {
      return fn_value_bad();
    }
    if (*res_kind != core::XmlKind::kText) {
      continue;
    }
    const bool b_ok{fn_fill_dispatch(core::xml_value(cur_scan), str_type,
                                     stream_state, scell_target)};
    while (true) {
      const auto res_next{core::xml_next(cur_scan)};
      if (!res_next) {
        return fn_value_bad();
      }
      if (*res_next == core::XmlKind::kEnd) {
        return fn_value_bad();
      }
      if (*res_next == core::XmlKind::kEndElem &&
          core::xml_depth(cur_scan) <= i4_depth) {
        return b_ok ? core::Result<void>{}
                    : core::fail(core::ErrorCode::kParse,
                              "xlsx: bad cell value");
      }
      if (*res_next == core::XmlKind::kText ||
          *res_next == core::XmlKind::kElem) {
        return fn_value_bad();
      }
    }
  }
}

auto fn_seq_on_end_elem(core::XmlCursor& cur_scan,
                        SeqStream& stream_state) -> bool {
  const std::string_view str_name{core::xml_local_name(cur_scan)};
  if (str_name == "row") {
    stream_state.u4_next_row = stream_state.u4_row_cur + 1;
    return false;
  }
  if (str_name == "worksheet") {
    stream_state.b_root_closed = true;
    stream_state.b_sheet_done = true;
    return true;
  }
  if (str_name == "sheetData") {
    stream_state.b_sheet_done = true;
    return true;
  }
  return false;
}

[[nodiscard]] auto fn_seq_on_row(core::XmlCursor& cur_scan,
                                 SeqStream& stream_state)
    -> core::Result<void> {
  if (const auto opt_r{core::xml_attr(cur_scan, "r")}) {
    std::uint32_t u4_val{0};
    const auto res_num{std::from_chars(
        opt_r->data(), std::to_address(opt_r->end()), u4_val)};
    if (res_num.ec != std::errc{} ||
        res_num.ptr != std::to_address(opt_r->end()) || u4_val < 1 ||
        u4_val > 1048576) {
      return core::fail(core::ErrorCode::kParse, "xlsx: bad row number");
    }
    stream_state.u4_next_row = u4_val - 1;
  }
  stream_state.u4_row_cur = stream_state.u4_next_row;
  stream_state.u4_next_col = 0;
  return {};
}

[[nodiscard]] auto fn_seq_cell_col(const core::XmlPick3& pick_attr,
                                   SeqStream& stream_state)
    -> core::Result<std::uint32_t> {
  std::uint32_t u4_col{stream_state.u4_next_col};
  const auto opt_r{pick_attr.opt_a};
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
      return core::fail(core::ErrorCode::kParse, "xlsx: bad cell ref");
    }
    std::uint32_t u4_digits{0};
    bool b_bad{false};
    for (; st_i < opt_r->size(); ++st_i) {
      const char ch_cur{(*opt_r)[st_i]};
      if (ch_cur < '0' || ch_cur > '9') {
        b_bad = true;
        break;
      }
      u4_digits = u4_digits * 10 + static_cast<std::uint32_t>(ch_cur - '0');
      if (u4_digits > 1048576) {
        b_bad = true;
        break;
      }
    }
    if (b_bad || u4_digits == 0) {
      return core::fail(core::ErrorCode::kParse, "xlsx: bad cell ref");
    }
    u4_col = u4_letters - 1;
  }
  if (u4_col > 16383) {
    return core::fail(core::ErrorCode::kParse, "xlsx: column out of range");
  }
  stream_state.u4_next_col = u4_col + 1;
  return u4_col;
}

[[nodiscard]] auto
fn_seq_cell_children(core::XmlCursor& cur_scan, std::string_view str_type,
                     SeqStream& stream_state, SeqCell& scell_target)
    -> core::Result<bool> {
  const int i4_depth{core::xml_depth(cur_scan)};
  bool b_formula{false};
  while (true) {
    const auto res_child{core::xml_next(cur_scan)};
    if (!res_child) {
      return std::unexpected{res_child.error()};
    }
    if (*res_child == core::XmlKind::kEnd) {
      return core::fail(core::ErrorCode::kParse, "xlsx: unexpected end");
    }
    if (*res_child == core::XmlKind::kEndElem &&
        core::xml_depth(cur_scan) <= i4_depth) {
      break;
    }
    if (*res_child != core::XmlKind::kElem) {
      continue;
    }
    const std::string_view str_child{core::xml_local_name(cur_scan)};
    if (str_child == "v") {
      if (const auto res_fill{
              fn_fill_value(cur_scan, str_type, stream_state, scell_target)};
          !res_fill) {
        return std::unexpected{res_fill.error()};
      }
    } else if (str_child == "is") {
      const auto res_text{fn_read_text(cur_scan)};
      if (!res_text) {
        return std::unexpected{res_text.error()};
      }
      stream_state.str_scratch = std::move(*res_text);
      scell_target.str_text = stream_state.str_scratch;
      scell_target.e_id = core::Record::kLabel;
    } else if (str_child == "f") {
      const auto res_text{fn_read_text(cur_scan)};
      if (!res_text) {
        return std::unexpected{res_text.error()};
      }
      if (!res_text->empty()) {
        std::string_view str_view{*res_text};
        if (str_view.front() == '=') {
          str_view.remove_prefix(1);
        }
        stream_state.str_scratch_f.assign(str_view);
        scell_target.str_formula = stream_state.str_scratch_f;
        b_formula = true;
      }
    } else {
      if (const auto res_skip{fn_skip_subtree(cur_scan)}; !res_skip) {
        return std::unexpected{res_skip.error()};
      }
    }
  }
  return b_formula;
}

[[nodiscard]] auto fn_seq_read_cell(core::XmlCursor& cur_scan,
                                    SeqStream& stream_state)
    -> core::Result<SeqCell> {
  const std::uint32_t u4_row{stream_state.u4_next_row};
  const core::XmlPick3 pick_attr{core::xml_attr_pick3(cur_scan, "r", "t", "s")};
  auto res_col{fn_seq_cell_col(pick_attr, stream_state)};
  if (!res_col) {
    return std::unexpected{res_col.error()};
  }
  const std::uint32_t u4_col{*res_col};

  const auto opt_t{pick_attr.opt_b};
  std::string str_type{"n"};
  if (opt_t) {
    str_type.assign(*opt_t);
  }
  std::uint16_t u2_xf{0};
  if (const auto opt_s{pick_attr.opt_c}) {
    std::uint32_t u4_style{0};
    const auto res_num{std::from_chars(
        opt_s->data(), std::to_address(opt_s->end()), u4_style)};
    if (res_num.ec == std::errc{} &&
        res_num.ptr == std::to_address(opt_s->end()) &&
        u4_style <= 0xFFFF) {
      u2_xf = static_cast<std::uint16_t>(u4_style);
    }
  }
  SeqCell scell_out{};
  scell_out.u4_row = u4_row;
  scell_out.u4_col = u4_col;
  scell_out.u2_xf = u2_xf;
  bool b_formula{false};
  if (!core::xml_empty(cur_scan)) {
    auto res_children{
        fn_seq_cell_children(cur_scan, str_type, stream_state, scell_out)};
    if (!res_children) {
      return std::unexpected{res_children.error()};
    }
    b_formula = *res_children;
  }
  if (b_formula) {
    scell_out.e_id = core::Record::kFormula;
  }
  return scell_out;
}

}

auto seq_open_file(const std::filesystem::path& pth_file,
                   std::string_view str_password) -> core::Result<SeqStream> {
  auto res_data{fn_read_file_pw(pth_file, str_password)};
  if (!res_data) {
    return std::unexpected{res_data.error()};
  }
  return fn_seq_open(std::move(*res_data), str_password);
}

auto seq_open_buffer(std::span<const std::byte> sp_data,
                     std::string_view str_password) -> core::Result<SeqStream> {
  if (const auto res_pw{fn_check_password(str_password)}; !res_pw) {
    return std::unexpected{res_pw.error()};
  }
  return fn_seq_open(std::vector<std::byte>{sp_data.begin(), sp_data.end()},
                     str_password);
}

auto seq_open_owned(std::vector<std::byte> vec_data,
                    std::string_view str_password) -> core::Result<SeqStream> {
  if (const auto res_pw{fn_check_password(str_password)}; !res_pw) {
    return std::unexpected{res_pw.error()};
  }
  return fn_seq_open(std::move(vec_data), str_password);
}

auto seq_sheet_next(SeqStream& stream_state)
    -> core::Result<std::optional<std::string_view>> {
  if (stream_state.st_sheet >= stream_state.vec_sheet_parts.size()) {
    stream_state.b_in_sheet = false;
    stream_state.opt_cur.reset();
    return std::optional<std::string_view>{};
  }
  const std::size_t st_idx{stream_state.st_sheet};
  ++stream_state.st_sheet;
  stream_state.opt_cur.reset();
  auto res_cur{fn_xml_open_part(*stream_state.opt_zf,
                                stream_state.vec_sheet_parts[st_idx])};
  if (!res_cur) {
    return std::unexpected{res_cur.error()};
  }
  if (const auto res_root{fn_root(*res_cur)}; !res_root) {
    return std::unexpected{res_root.error()};
  }
  stream_state.opt_cur = std::move(*res_cur);
  stream_state.b_in_sheet = true;
  stream_state.b_sheet_done = false;
  stream_state.b_root_closed = false;
  stream_state.u4_next_row = 0;
  return std::optional<std::string_view>{stream_state.vec_sheet_names[st_idx]};
}

auto seq_cell_next(SeqStream& stream_state)
    -> core::Result<std::optional<SeqCell>> {
  if (!stream_state.b_in_sheet || stream_state.b_sheet_done) {
    return std::optional<SeqCell>{};
  }
  core::XmlCursor& cur_scan{*stream_state.opt_cur};
  while (true) {
    const auto res_kind{core::xml_next(cur_scan)};
    if (!res_kind) {
      return std::unexpected{res_kind.error()};
    }
    if (*res_kind == core::XmlKind::kEnd) {
      if (core::xml_had_error(cur_scan) || !stream_state.b_root_closed) {
        return core::fail(core::ErrorCode::kParse, "xlsx: truncated sheet xml");
      }
      stream_state.b_sheet_done = true;
      return std::optional<SeqCell>{};
    }
    if (*res_kind == core::XmlKind::kEndElem) {
      if (fn_seq_on_end_elem(cur_scan, stream_state)) {
        return std::optional<SeqCell>{};
      }
      continue;
    }
    if (*res_kind != core::XmlKind::kElem) {
      continue;
    }
    const std::string_view str_name{core::xml_local_name(cur_scan)};
    if (str_name == "sheetData") {
      if (core::xml_empty(cur_scan)) {
        stream_state.b_sheet_done = true;
        return std::optional<SeqCell>{};
      }
      continue;
    }
    if (str_name == "row") {
      if (const auto res_row{fn_seq_on_row(cur_scan, stream_state)}; !res_row) {
        return std::unexpected{res_row.error()};
      }
      continue;
    }
    if (str_name != "c") {
      if (const auto res_skip{fn_skip_subtree(cur_scan)}; !res_skip) {
        return std::unexpected{res_skip.error()};
      }
      continue;
    }
    auto res_cell{fn_seq_read_cell(cur_scan, stream_state)};
    if (!res_cell) {
      return std::unexpected{res_cell.error()};
    }
    return std::optional<SeqCell>{std::move(*res_cell)};
  }
}

}

