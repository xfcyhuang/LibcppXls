#include "xlsx/seq.hpp"

#include "core/fs.hpp"
#include "core/text.hpp"
#include "xlsx/reader.hpp"

namespace cppxls::xlsx {

namespace {

[[nodiscard]] auto fn_fail(core::ErrorCode e_code, std::string_view str_msg)
    -> std::unexpected<core::Error> {
  return core::fail(e_code, str_msg);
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

[[nodiscard]] auto fn_hex_val(char ch) -> int {
  if (ch >= '0' && ch <= '9') {
    return ch - '0';
  }
  if (ch >= 'a' && ch <= 'f') {
    return ch - 'a' + 10;
  }
  if (ch >= 'A' && ch <= 'F') {
    return ch - 'A' + 10;
  }
  return -1;
}

[[nodiscard]] auto fn_percent_decode(std::string_view str_in) -> std::string {
  std::string str_out;
  str_out.reserve(str_in.size());
  for (std::size_t st_i{0}; st_i < str_in.size(); ++st_i) {
    if (str_in[st_i] == '%' && st_i + 2 < str_in.size()) {
      const int i_hi{fn_hex_val(str_in[st_i + 1])};
      const int i_lo{fn_hex_val(str_in[st_i + 2])};
      if (i_hi >= 0 && i_lo >= 0) {
        str_out.push_back(static_cast<char>(i_hi * 16 + i_lo));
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

[[nodiscard]] auto fn_open_part(const ZipFile& zf, std::string_view str_part,
                                std::vector<std::byte>& vec_store)
    -> core::Result<std::optional<core::XmlCursor>> {
  const ZipEntry* p_entry{fn_zip_part(zf, str_part)};
  if (p_entry == nullptr) {
    return fn_fail(core::ErrorCode::kStreamNotFound,
                   "xlsx: part not found: " + std::string{str_part});
  }
  auto res_bytes{zip_read(zf, *p_entry)};
  if (!res_bytes) {
    return std::unexpected{res_bytes.error()};
  }
  vec_store = std::move(*res_bytes);
  return core::xml_open(vec_store);
}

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
      map_rels[*opt_id] =
          fn_percent_decode(fn_norm_part("xl", *opt_target));
    }
  }
  return {};
}

[[nodiscard]] auto fn_walk_types(core::XmlCursor& cur,
                                 std::map<std::string, std::string>& map_types)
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
      const std::string_view str_part{*opt_part};
      map_types[fn_percent_decode(
          str_part.front() == '/' ? str_part.substr(1) : str_part)] = *opt_type;
    }
  }
  return {};
}

constexpr std::uint32_t ku4SstReserveCap{1000000};

[[nodiscard]] auto fn_walk_sst(core::XmlCursor& cur, SeqStream& stream)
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
        const auto res_num{
            std::from_chars(opt_count->data(),
                            opt_count->data() + opt_count->size(), u4_count)};
        if (res_num.ec == std::errc{} &&
            res_num.ptr == opt_count->data() + opt_count->size()) {
          stream.vec_sst.reserve(
              std::min(u4_count, ku4SstReserveCap));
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
    stream.vec_sst.push_back(std::move(str_text));
  }
  return {};
}

[[nodiscard]] auto fn_check_password(std::string_view str_password)
    -> core::Result<void> {
  if (str_password.empty() || core::utf8_valid(str_password)) {
    return {};
  }
  return fn_fail(core::ErrorCode::kInvalid,
                 "xlsx: password has invalid utf-8");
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
  const ZipFile& zf{*stream.sp_zf};

  std::map<std::string, std::string> map_types;
  {
    auto res_cur{fn_open_part(zf, "[Content_Types].xml", stream.vec_part)};
    if (!res_cur || !*res_cur) {
      return fn_fail(core::ErrorCode::kParse,
                     "xlsx: content types part missing");
    }
    if (const auto res_walk{fn_walk_types(**res_cur, map_types)};
        !res_walk) {
      return std::unexpected{res_walk.error()};
    }
  }
  std::vector<std::string> vec_ids;
  {
    auto res_cur{fn_open_part(zf, "xl/workbook.xml", stream.vec_part)};
    if (!res_cur || !*res_cur) {
      return fn_fail(core::ErrorCode::kParse, "xlsx: workbook part missing");
    }
    if (const auto res_root{fn_root(**res_cur)}; !res_root) {
      return std::unexpected{res_root.error()};
    }
    if (const auto res_walk{fn_walk_sheets(**res_cur, stream, vec_ids)};
        !res_walk) {
      return std::unexpected{res_walk.error()};
    }
  }
  std::map<std::string, std::string> map_rels;
  {
    auto res_cur{
        fn_open_part(zf, "xl/_rels/workbook.xml.rels", stream.vec_part)};
    if (!res_cur || !*res_cur) {
      return fn_fail(core::ErrorCode::kParse, "xlsx: rels part missing");
    }
    if (const auto res_root{fn_root(**res_cur)}; !res_root) {
      return std::unexpected{res_root.error()};
    }
    if (const auto res_walk{fn_walk_rels(**res_cur, map_rels)};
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
    auto res_cur{fn_open_part(zf, it_sst->first, stream.vec_part)};
    if (!res_cur || !*res_cur) {
      return std::unexpected{res_cur.error()};
    }
    if (const auto res_walk{fn_walk_sst(**res_cur, stream)}; !res_walk) {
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
  stream.vec_part.clear();
  stream.vec_part.shrink_to_fit();
  stream.opt_cur.reset();
  return {};
}

[[nodiscard]] auto fn_seq_init(SeqStream& stream) -> core::Result<void> {
  auto res_zf{zip_open_owned(std::move(stream.vec_zip))};
  if (!res_zf) {
    return std::unexpected{res_zf.error()};
  }
  stream.sp_zf = std::make_shared<ZipFile>(std::move(*res_zf));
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
        std::from_chars(str_v.data(), str_v.data() + str_v.size(), u4_idx)};
    if (res_num.ec != std::errc{} ||
        res_num.ptr != str_v.data() + str_v.size() ||
        u4_idx >= stream.vec_sst.size()) {
      return false;
    }
    cell.e_id = xls::Record::kLabelSst;
    cell.str_text = stream.vec_sst[u4_idx];
    return true;
  }
  if (str_type == "str") {
    stream.str_scratch.assign(str_v);
    cell.str_text = stream.str_scratch;
    cell.e_id = xls::Record::kFormula;
    cell.b_text = true;
    return true;
  }
  if (str_type == "b") {
    cell.e_id = xls::Record::kBoolErr;
    cell.b_bool = true;
    cell.fp8_value = str_v == "1" ? 1.0 : 0.0;
    return true;
  }
  if (str_type == "e") {
    cell.e_id = xls::Record::kBoolErr;
    cell.b_err = true;
    if (str_v == "#NULL!") {
      cell.u1_errcode = 0x00;
    } else if (str_v == "#DIV/0!") {
      cell.u1_errcode = 0x07;
    } else if (str_v == "#VALUE!") {
      cell.u1_errcode = 0x0F;
    } else if (str_v == "#REF!") {
      cell.u1_errcode = 0x17;
    } else if (str_v == "#NAME?") {
      cell.u1_errcode = 0x1D;
    } else if (str_v == "#NUM!") {
      cell.u1_errcode = 0x24;
    } else if (str_v == "#N/A") {
      cell.u1_errcode = 0x2A;
    } else if (str_v == "#GETTING_DATA") {
      cell.u1_errcode = 0x2B;
    } else {
      cell.u1_errcode = 0xFF;
    }
    return true;
  }
  if (str_v.empty()) {
    return true;
  }
  double fp_val{0.0};
  const auto res_num{
      std::from_chars(str_v.data(), str_v.data() + str_v.size(), fp_val)};
  if (res_num.ec != std::errc{} ||
      res_num.ptr != str_v.data() + str_v.size()) {
    return false;
  }
  cell.e_id = xls::Record::kNumber;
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
      fn_open_part(*stream.sp_zf, stream.vec_sheet_parts[st_idx],
                   stream.vec_part)};
  if (!res_cur || !*res_cur) {
    return std::unexpected{res_cur.error()};
  }
  if (const auto res_root{fn_root(**res_cur)}; !res_root) {
    return std::unexpected{res_root.error()};
  }
  stream.opt_cur = std::move(**res_cur);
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
      const std::string_view str_name{core::xml_local_name(cur)};
      if (str_name == "row") {
        stream.u4_next_row = stream.u4_row_cur + 1;
        continue;
      }
      if (str_name == "worksheet") {
        stream.b_root_closed = true;
        stream.b_sheet_done = true;
        return std::optional<SeqCell>{};
      }
      if (str_name == "sheetData") {
        stream.b_sheet_done = true;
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
      if (const auto opt_r{core::xml_attr(cur, "r")}) {
        std::uint32_t u4_val{0};
        const auto res_num{std::from_chars(
            opt_r->data(), opt_r->data() + opt_r->size(), u4_val)};
        if (res_num.ec != std::errc{} ||
            res_num.ptr != opt_r->data() + opt_r->size() || u4_val < 1 ||
            u4_val > 1048576) {
          return fn_fail(core::ErrorCode::kParse, "xlsx: bad row number");
        }
        stream.u4_next_row = u4_val - 1;
      }
      stream.u4_row_cur = stream.u4_next_row;
      stream.u4_next_col = 0;
      continue;
    }
    if (str_name != "c") {
      if (const auto res_skip{fn_skip_subtree(cur)}; !res_skip) {
        return std::unexpected{res_skip.error()};
      }
      continue;
    }
    const std::uint32_t u4_row{stream.u4_next_row};
    std::uint32_t u4_col{stream.u4_next_col};
    const core::XmlPick3 pick{core::xml_attr_pick3(cur, "r", "t", "s")};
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

    const auto opt_t{pick.opt_b};
    std::string str_type{"n"};
    if (opt_t) {
      str_type.assign(*opt_t);
    }
    std::uint16_t u2_xf{0};
    if (const auto opt_s{pick.opt_c}) {
      std::uint32_t u4_style{0};
      const auto res_num{std::from_chars(opt_s->data(),
                                         opt_s->data() + opt_s->size(),
                                         u4_style)};
      if (res_num.ec == std::errc{} &&
          res_num.ptr == opt_s->data() + opt_s->size() &&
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
      const int i_depth{core::xml_depth(cur)};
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
          cell.e_id = xls::Record::kLabel;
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
    }
    if (b_formula) {
      cell.e_id = xls::Record::kFormula;
    }
    return cell;
  }
}

}
