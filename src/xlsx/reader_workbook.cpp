module cppxls.xlsx;

import std;
import cppxls.core;
import cppxls.ole;

namespace cppxls::xlsx {

namespace {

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

[[nodiscard]] auto fn_attr_flag(const core::XmlCursor& cur,
                                std::string_view str_name) -> bool {
  const auto opt_val{core::xml_attr(cur, str_name)};
  if (!opt_val) {
    return true;
  }
  return *opt_val != "0" && *opt_val != "false";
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
            info.e_visibility = core::SheetVisibility::kHidden;
          } else if (opt_state && *opt_state == "veryHidden") {
            info.e_visibility = core::SheetVisibility::kVeryHidden;
          }
          info.e_type = core::SheetKind::kChart;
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
          font.e_attr |= core::FontAttr::kItalic;
        }
      } else if (str_name == "strike") {
        if (fn_attr_flag(cur, "val")) {
          font.e_attr |= core::FontAttr::kStrike;
        }
      } else if (str_name == "outline") {
        if (fn_attr_flag(cur, "val")) {
          font.e_attr |= core::FontAttr::kOutline;
        }
      } else if (str_name == "shadow") {
        if (fn_attr_flag(cur, "val")) {
          font.e_attr |= core::FontAttr::kShadow;
        }
      } else if (str_name == "u") {
        const auto opt_val{core::xml_attr(cur, "val")};
        if (opt_val && (*opt_val == "double" || *opt_val == "doubleAccounting")) {
          font.e_underline = core::FontUnderline::kDouble;
        } else if (!opt_val || *opt_val == "single" ||
                   *opt_val == "singleAccounting") {
          font.e_underline = core::FontUnderline::kSingle;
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
          font.e_escapement = core::FontEscapement::kSuperscript;
        } else if (opt_val && *opt_val == "subscript") {
          font.e_escapement = core::FontEscapement::kSubscript;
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

auto fn_attach_zip(core::Workbook& wb, ZipFile zf_in,
                   std::vector<std::string> vec_parts) -> void {
  std::unique_ptr<XlsxState> up_state{std::make_unique<XlsxState>(
      std::move(zf_in), std::move(vec_parts))};
  core::workbook_set_attachment(
      wb, up_state.release(), [](void* p_raw) {
        std::default_delete<XlsxState>{}(static_cast<XlsxState*>(p_raw));
      });
}

}

[[nodiscard]] auto fn_xlsx_state(const core::Workbook& wb)
    -> const XlsxState* {
  return static_cast<const XlsxState*>(core::workbook_attachment(wb));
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
  const auto res_ole{ole::open_buffer(sp_data)};
  if (!res_ole) {
    return false;
  }
  return static_cast<bool>(ole::read_stream(*res_ole, "EncryptionInfo"));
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
      wb.vec_sheets[vec_parts.size()].e_type = core::SheetKind::kWorksheet;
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
  auto res_ole{ole::open_owned(std::move(vec_data))};
  if (!res_ole) {
    return std::unexpected{res_ole.error()};
  }
  auto res_info{ole::read_stream(*res_ole, "EncryptionInfo")};
  if (!res_info) {
    return fn_fail(core::ErrorCode::kParse,
                   "xlsx: EncryptionInfo stream missing");
  }
  auto res_pkg{ole::read_stream(*res_ole, "EncryptedPackage")};
  if (!res_pkg) {
    return fn_fail(core::ErrorCode::kParse,
                   "xlsx: EncryptedPackage stream missing");
  }
  return core::ooxml_decrypt(*res_info, *res_pkg, str_password);
}

}
