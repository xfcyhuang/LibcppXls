module cppxls.xlsx;

import std;
import cppxls.core;

namespace cppxls::xlsx {

namespace {

[[nodiscard]] auto fn_zip_part(const ZipFile& zf_source,
                               std::string_view str_name)
    -> const ZipEntry* {
  if (const ZipEntry* p_exact{zip_find(zf_source, str_name)}) {
    return p_exact;
  }
  std::string str_lower{};
  str_lower.reserve(str_name.size());
  for (const char ch_in : str_name) {
    str_lower.push_back(ch_in >= 'A' && ch_in <= 'Z'
                            ? static_cast<char>(ch_in - 'A' + 'a')
                            : ch_in);
  }
  for (std::size_t st_i{0}; st_i < zf_source.vec_entries.size(); ++st_i) {
    if (zf_source.vec_lower[st_i] == str_lower) {
      return &zf_source.vec_entries[st_i];
    }
  }
  return nullptr;
}

[[nodiscard]] auto fn_percent_decode(std::string_view str_in) -> std::string {
  std::string str_out{};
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
  std::string str_full{};
  if (!str_target.empty() && str_target.front() == '/') {
    str_full = std::string{str_target.substr(1)};
  } else {
    str_full = std::string{str_base} + "/" + std::string{str_target};
  }
  std::vector<std::string_view> vec_seg{};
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
  std::string str_out{};
  for (const std::string_view str_seg : vec_seg) {
    if (!str_out.empty()) {
      str_out.push_back('/');
    }
    str_out.append(str_seg);
  }
  return str_out;
}

constexpr std::uint32_t kU4SstReserveCap{1000000};

constexpr std::array<std::pair<std::string_view, core::CellErr>, 8>
    kArrErrText{{{"#NULL!", core::CellErr::kNull},
                   {"#DIV/0!", core::CellErr::kDiv0},
                   {"#VALUE!", core::CellErr::kValue},
                   {"#REF!", core::CellErr::kRef},
                   {"#NAME?", core::CellErr::kName},
                   {"#NUM!", core::CellErr::kNum},
                   {"#N/A", core::CellErr::kNA},
                   {"#GETTING_DATA", core::CellErr::kGettingData}}};

[[nodiscard]] auto fn_walk_sheets(core::XmlCursor& cur_scan,
                                  BookParts& bparts_target,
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
        bparts_target.vec_names.push_back(opt_name ? std::move(*opt_name)
                                                  : std::string{});
        vec_ids.push_back(*opt_id);
      }
    } else if (str_name == "workbookPr") {
      if (const auto opt_dm{core::xml_attr(cur_scan, "date1904")}) {
        bparts_target.b_1904 = *opt_dm == "1" || *opt_dm == "true";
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

}

[[nodiscard]] auto fn_skip_subtree(core::XmlCursor& cur_scan)
    -> core::Result<void> {
  if (core::xml_empty(cur_scan)) {
    return {};
  }
  const int i4_depth{core::xml_depth(cur_scan)};
  while (true) {
    const auto res_kind{core::xml_next(cur_scan)};
    if (!res_kind) {
      return std::unexpected{res_kind.error()};
    }
    if (*res_kind == core::XmlKind::kEnd) {
      return core::fail(core::ErrorCode::kParse, "xlsx: unexpected end");
    }
    if (*res_kind == core::XmlKind::kEndElem &&
        core::xml_depth(cur_scan) <= i4_depth) {
      return {};
    }
  }
}

[[nodiscard]] auto fn_read_text(core::XmlCursor& cur_scan)
    -> core::Result<std::string> {
  if (core::xml_depth(cur_scan) >= core::kI4XmlDepthMax) {
    return core::fail(core::ErrorCode::kParse, "xlsx: xml nesting too deep");
  }
  std::string str_out{};
  if (core::xml_empty(cur_scan)) {
    return str_out;
  }
  const int i4_depth{core::xml_depth(cur_scan)};
  while (true) {
    const auto res_kind{core::xml_next(cur_scan)};
    if (!res_kind) {
      return std::unexpected{res_kind.error()};
    }
    if (*res_kind == core::XmlKind::kEnd) {
      return core::fail(core::ErrorCode::kParse, "xlsx: unexpected end");
    }
    if (*res_kind == core::XmlKind::kEndElem &&
        core::xml_depth(cur_scan) <= i4_depth) {
      return str_out;
    }
    if (*res_kind == core::XmlKind::kText) {
      if (str_out.empty()) {
        str_out.reserve(core::xml_value(cur_scan).size());
      }
      str_out.append(core::xml_value(cur_scan));
    } else if (*res_kind == core::XmlKind::kElem) {
      if (core::xml_local_name(cur_scan) == "rPh") {
        if (const auto res_skip{fn_skip_subtree(cur_scan)}; !res_skip) {
          return std::unexpected{res_skip.error()};
        }
        continue;
      }
      const auto res_in{fn_read_text(cur_scan)};
      if (!res_in) {
        return std::unexpected{res_in.error()};
      }
      str_out.append(*res_in);
    }
  }
}

auto fn_attr_u32(const core::XmlCursor& cur_scan, std::string_view str_name,
                 std::optional<std::uint32_t>& opt_out) -> void {
  const auto opt_val{core::xml_attr(cur_scan, str_name)};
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

auto fn_attr_fp(const core::XmlCursor& cur_scan, std::string_view str_name,
                std::optional<double>& opt_out) -> void {
  const auto opt_val{core::xml_attr(cur_scan, str_name)};
  if (!opt_val) {
    return;
  }
  double fp8_val{0.0};
  const auto res_num{std::from_chars(opt_val->data(),
                                     std::to_address(opt_val->end()), fp8_val)};
  if (res_num.ec == std::errc{} &&
      res_num.ptr == std::to_address(opt_val->end())) {
    opt_out = fp8_val;
  }
}

[[nodiscard]] auto fn_read_part(const ZipFile& zf_source,
                                std::string_view str_name)
    -> core::Result<std::vector<std::byte>> {
  const ZipEntry* p_entry{fn_zip_part(zf_source, str_name)};
  if (p_entry == nullptr) {
    return core::fail(core::ErrorCode::kStreamNotFound,
                   "xlsx: part not found: " + std::string{str_name});
  }
  return zip_read(zf_source, *p_entry);
}

[[nodiscard]] auto fn_root(core::XmlCursor& cur_scan) -> core::Result<void> {
  while (true) {
    const auto res_kind{core::xml_next(cur_scan)};
    if (!res_kind) {
      return std::unexpected{res_kind.error()};
    }
    if (*res_kind == core::XmlKind::kEnd) {
      return core::fail(core::ErrorCode::kParse, "xlsx: no root element");
    }
    if (*res_kind == core::XmlKind::kElem) {
      return {};
    }
  }
}

[[nodiscard]] auto fn_err_code(std::string_view str_err) -> core::CellErr {
  for (const auto& [str_text, e_code] : kArrErrText) {
    if (str_text == str_err) {
      return e_code;
    }
  }
  return core::CellErr::kUnknown;
}

[[nodiscard]] auto fn_err_text(core::CellErr e_code) -> const char* {
  for (const auto& [str_text, e_item] : kArrErrText) {
    if (e_item == e_code) {
      return str_text.data();
    }
  }
  return nullptr;
}

[[nodiscard]] auto fn_xml_open_part(const ZipFile& zf_source,
                                    std::string_view str_part)
    -> core::Result<core::XmlCursor> {
  const auto res_bytes{fn_read_part(zf_source, str_part)};
  if (!res_bytes) {
    return std::unexpected{res_bytes.error()};
  }
  return core::xml_open(*res_bytes);
}

[[nodiscard]] auto
fn_walk_content_types(core::XmlCursor& cur_scan,
                      std::map<std::string, std::string>& map_types)
    -> core::Result<void> {
  while (true) {
    const auto res_kind{core::xml_next(cur_scan)};
    if (!res_kind) {
      return std::unexpected{res_kind.error()};
    }
    if (*res_kind == core::XmlKind::kEnd) {
      break;
    }
    if (*res_kind != core::XmlKind::kElem ||
        core::xml_local_name(cur_scan) != "Override") {
      continue;
    }
    const auto opt_part{core::xml_attr(cur_scan, "PartName")};
    const auto opt_type{core::xml_attr(cur_scan, "ContentType")};
    if (opt_part && !opt_part->empty() && opt_type) {
      std::string str_part{std::string_view{*opt_part}.front() == '/'
                               ? std::string{opt_part->substr(1)}
                               : std::string{*opt_part}};
      map_types[fn_percent_decode(str_part)] = *opt_type;
    }
  }
  return {};
}

[[nodiscard]] auto fn_walk_rels(core::XmlCursor& cur_scan,
                                std::map<std::string, std::string>& map_rels)
    -> core::Result<void> {
  while (true) {
    const auto res_kind{core::xml_next(cur_scan)};
    if (!res_kind) {
      return std::unexpected{res_kind.error()};
    }
    if (*res_kind == core::XmlKind::kEnd) {
      break;
    }
    if (*res_kind != core::XmlKind::kElem ||
        core::xml_local_name(cur_scan) != "Relationship") {
      continue;
    }
    const auto opt_id{core::xml_attr(cur_scan, "Id")};
    const auto opt_target{core::xml_attr(cur_scan, "Target")};
    if (opt_id && opt_target) {
      map_rels[*opt_id] = fn_percent_decode(
          fn_norm_part("xl", *opt_target));
    }
  }
  return {};
}

[[nodiscard]] auto fn_walk_sst(core::XmlCursor& cur_scan,
                               std::vector<std::string>& vec_sst)
    -> core::Result<void> {
  bool b_reserved{false};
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
    if (str_name == "sst" && !b_reserved) {
      b_reserved = true;
      if (const auto opt_count{core::xml_attr_view(cur_scan, "uniqueCount")}) {
        std::uint32_t u4_count{0};
        const auto res_num{std::from_chars(
            opt_count->data(), std::to_address(opt_count->end()), u4_count)};
        if (res_num.ec == std::errc{} &&
            res_num.ptr == std::to_address(opt_count->end())) {
          vec_sst.reserve(std::min(u4_count, kU4SstReserveCap));
        }
      }
      continue;
    }
    if (str_name != "si") {
      continue;
    }
    std::string str_text{};
    if (!core::xml_empty(cur_scan)) {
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
        if (*res_in == core::XmlKind::kElem &&
            core::xml_local_name(cur_scan) == "rPh") {
          if (const auto res_skip{fn_skip_subtree(cur_scan)}; !res_skip) {
            return std::unexpected{res_skip.error()};
          }
          continue;
        }
        if (*res_in == core::XmlKind::kElem &&
            core::xml_local_name(cur_scan) == "t") {
          const auto res_text{fn_read_text(cur_scan)};
          if (!res_text) {
            return std::unexpected{res_text.error()};
          }
          str_text.append(*res_text);
        }
      }
    }
    vec_sst.push_back(std::move(str_text));
  }
  return {};
}

[[nodiscard]] auto fn_book_parts(const ZipFile& zf_source,
                                BookParts& bparts_target)
    -> core::Result<void> {
  {
    auto res_cur{fn_xml_open_part(zf_source, "[Content_Types].xml")};
    if (!res_cur) {
      return std::unexpected{res_cur.error()};
    }
    if (const auto res_walk{
            fn_walk_content_types(*res_cur, bparts_target.map_types)};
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
    if (const auto res_walk{fn_walk_sheets(*res_cur, bparts_target, vec_ids)};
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
    if (const auto res_walk{fn_walk_rels(*res_cur, map_rels)}; !res_walk) {
      return std::unexpected{res_walk.error()};
    }
  }
  bparts_target.vec_parts.reserve(vec_ids.size());
  for (const std::string& str_id : vec_ids) {
    const auto it_find{map_rels.find(str_id)};
    if (it_find == map_rels.end()) {
      return core::fail(core::ErrorCode::kParse,
                        "xlsx: sheet relationship missing");
    }
    const auto it_type{bparts_target.map_types.find(it_find->second)};
    bparts_target.vec_parts.push_back(it_find->second);
    bparts_target.vec_worksheet.push_back(
        it_type != bparts_target.map_types.end() &&
        it_type->second.ends_with("worksheet+xml"));
  }
  return {};
}

[[nodiscard]] auto fn_check_password(std::string_view str_password)
    -> core::Result<void> {
  if (str_password.empty() || core::utf8_valid(str_password)) {
    return {};
  }
  return core::fail(core::ErrorCode::kInvalid,
                 "xlsx: password has invalid utf-8");
}

[[nodiscard]] auto fn_read_file_pw(const std::filesystem::path& pth_file,
                                   std::string_view str_password)
    -> core::Result<std::vector<std::byte>> {
  if (const auto res_pw{fn_check_password(str_password)}; !res_pw) {
    return std::unexpected{res_pw.error()};
  }
  return core::read_file_bytes(pth_file);
}

[[nodiscard]] auto fn_pkg_to_zip(std::vector<std::byte> vec_data,
                                 std::string_view str_password)
    -> core::Result<std::vector<std::byte>> {
  if (looks_like_zip(vec_data)) {
    if (!str_password.empty()) {
      return core::fail(core::ErrorCode::kUnsupportedEncryption,
                        "xlsx: file is not encrypted");
    }
    return vec_data;
  }
  return xlsx_container_to_zip(std::move(vec_data), str_password);
}

}
