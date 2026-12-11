module cppxls.xlsx;

import std;
import cppxls.core;
import cppxls.ole;

namespace cppxls::xlsx {

namespace {

[[nodiscard]] auto fn_attr_flag(const core::XmlCursor& cur_scan,
                                std::string_view str_name) -> bool {
  const auto opt_val{core::xml_attr(cur_scan, str_name)};
  if (!opt_val) {
    return true;
  }
  return *opt_val != "0" && *opt_val != "false";
}

[[nodiscard]] auto fn_walk_workbook(core::XmlCursor& cur_scan,
                                    core::Workbook& wb_target,
                                    std::vector<std::string>& vec_ids)
    -> core::Result<std::optional<std::uint32_t>> {
  std::optional<std::uint32_t> opt_active{};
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
        if (*res_in != core::XmlKind::kElem) {
          continue;
        }
        if (core::xml_local_name(cur_scan) == "sheet") {
          const auto opt_name{core::xml_attr(cur_scan, "name")};
          const auto opt_state{core::xml_attr(cur_scan, "state")};
          const auto opt_id{core::xml_attr(cur_scan, "id")};
          if (!opt_id) {
            return core::fail(core::ErrorCode::kParse,
                           "xlsx: sheet missing r:id");
          }
          core::SheetInfo sinfo_out{};
          sinfo_out.str_name = opt_name ? std::move(*opt_name) : std::string{};
          if (opt_state && *opt_state == "hidden") {
            sinfo_out.e_visibility = core::SheetVisibility::kHidden;
          } else if (opt_state && *opt_state == "veryHidden") {
            sinfo_out.e_visibility = core::SheetVisibility::kVeryHidden;
          }
          sinfo_out.e_type = core::SheetKind::kChart;
          wb_target.vec_sheets.push_back(std::move(sinfo_out));
          vec_ids.push_back(*opt_id);
        }
      }
    } else if (str_name == "workbookPr") {
      const auto opt_1904{core::xml_attr(cur_scan, "date1904")};
      if (opt_1904 && (*opt_1904 == "1" || *opt_1904 == "true")) {
        wb_target.b_1904 = true;
      }
      if (const auto res_skip{fn_skip_subtree(cur_scan)}; !res_skip) {
        return std::unexpected{res_skip.error()};
      }
    } else if (str_name == "bookViews" && !core::xml_empty(cur_scan)) {
      const int i4_depth{core::xml_depth(cur_scan)};
      while (true) {
        const auto res_bv{core::xml_next(cur_scan)};
        if (!res_bv) {
          return std::unexpected{res_bv.error()};
        }
        if (*res_bv == core::XmlKind::kEnd) {
          return core::fail(core::ErrorCode::kParse, "xlsx: unexpected end");
        }
        if (*res_bv == core::XmlKind::kEndElem &&
            core::xml_depth(cur_scan) <= i4_depth) {
          break;
        }
        if (*res_bv != core::XmlKind::kElem) {
          continue;
        }
        if (core::xml_local_name(cur_scan) == "workbookView") {
          fn_attr_u32(cur_scan, "activeTab", opt_active);
        }
        if (const auto res_skip{fn_skip_subtree(cur_scan)}; !res_skip) {
          return std::unexpected{res_skip.error()};
        }
      }
    } else {
      if (const auto res_skip{fn_skip_subtree(cur_scan)}; !res_skip) {
        return std::unexpected{res_skip.error()};
      }
    }
  }
  return opt_active;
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

[[nodiscard]] auto fn_walk_font(core::XmlCursor& cur_scan,
                                core::FontInfo& font_target)
    -> core::Result<void> {
  if (!core::xml_empty(cur_scan)) {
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
        break;
      }
      if (*res_kind != core::XmlKind::kElem) {
        continue;
      }
      const std::string_view str_name{core::xml_local_name(cur_scan)};
      if (str_name == "sz") {
        std::optional<double> opt_val{};
        fn_attr_fp(cur_scan, "val", opt_val);
        if (opt_val && *opt_val >= 0.0 && *opt_val < 1000.0) {
          font_target.u2_height =
              static_cast<std::uint16_t>(*opt_val * 20.0 + 0.5);
        }
      } else if (str_name == "name") {
        if (const auto opt_val{core::xml_attr(cur_scan, "val")}) {
          font_target.str_name = *opt_val;
        }
      } else if (str_name == "b") {
        if (fn_attr_flag(cur_scan, "val")) {
          font_target.u2_bold = 700;
        }
      } else if (str_name == "i") {
        if (fn_attr_flag(cur_scan, "val")) {
          font_target.e_attr |= core::FontAttr::kItalic;
        }
      } else if (str_name == "strike") {
        if (fn_attr_flag(cur_scan, "val")) {
          font_target.e_attr |= core::FontAttr::kStrike;
        }
      } else if (str_name == "outline") {
        if (fn_attr_flag(cur_scan, "val")) {
          font_target.e_attr |= core::FontAttr::kOutline;
        }
      } else if (str_name == "shadow") {
        if (fn_attr_flag(cur_scan, "val")) {
          font_target.e_attr |= core::FontAttr::kShadow;
        }
      } else if (str_name == "u") {
        const auto opt_val{core::xml_attr(cur_scan, "val")};
        if (opt_val &&
            (*opt_val == "double" || *opt_val == "doubleAccounting")) {
          font_target.e_underline = core::FontUnderline::kDouble;
        } else if (!opt_val || *opt_val == "single" ||
                   *opt_val == "singleAccounting") {
          font_target.e_underline = core::FontUnderline::kSingle;
        }
      } else if (str_name == "family") {
        std::optional<std::uint32_t> opt_val{};
        fn_attr_u32(cur_scan, "val", opt_val);
        if (opt_val && *opt_val <= 0xFF) {
          font_target.u1_family = static_cast<std::uint8_t>(*opt_val);
        }
      } else if (str_name == "charset") {
        std::optional<std::uint32_t> opt_val{};
        fn_attr_u32(cur_scan, "val", opt_val);
        if (opt_val && *opt_val <= 0xFF) {
          font_target.u1_charset = static_cast<std::uint8_t>(*opt_val);
        }
      } else if (str_name == "color") {
        std::optional<std::uint32_t> opt_val{};
        fn_attr_u32(cur_scan, "indexed", opt_val);
        if (opt_val && *opt_val <= 0xFFFF) {
          font_target.u2_color = static_cast<std::uint16_t>(*opt_val);
        }
      } else if (str_name == "vertAlign") {
        const auto opt_val{core::xml_attr(cur_scan, "val")};
        if (opt_val && *opt_val == "superscript") {
          font_target.e_escapement = core::FontEscapement::kSuperscript;
        } else if (opt_val && *opt_val == "subscript") {
          font_target.e_escapement = core::FontEscapement::kSubscript;
        }
      }
    }
  }
  return {};
}

[[nodiscard]] auto fn_walk_styles(core::XmlCursor& cur_scan,
                                  core::Workbook& wb_target)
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
    if ((str_name == "fonts" || str_name == "cellXfs" ||
         str_name == "numFmts") &&
        core::xml_empty(cur_scan)) {
      continue;
    }
    if (str_name == "fonts") {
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
        if (*res_in != core::XmlKind::kElem) {
          continue;
        }
        if (core::xml_local_name(cur_scan) == "font") {
          core::FontInfo font_out{};
          const auto res_font{fn_walk_font(cur_scan, font_out)};
          if (!res_font) {
            return std::unexpected{res_font.error()};
          }
          wb_target.vec_fonts.push_back(std::move(font_out));
        }
      }
    } else if (str_name == "numFmts") {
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
        if (*res_in != core::XmlKind::kElem) {
          continue;
        }
        if (core::xml_local_name(cur_scan) == "numFmt") {
          std::optional<std::uint32_t> opt_id{};
          fn_attr_u32(cur_scan, "numFmtId", opt_id);
          const auto opt_code{core::xml_attr(cur_scan, "formatCode")};
          if (opt_id && *opt_id <= 0xFFFF) {
            core::FormatInfo format_out{};
            format_out.u2_index = static_cast<std::uint16_t>(*opt_id);
            if (opt_code) {
              format_out.str_value = std::string{*opt_code};
            }
            wb_target.vec_formats.push_back(std::move(format_out));
          }
        }
      }
    } else if (str_name == "cellXfs") {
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
        if (*res_in != core::XmlKind::kElem) {
          continue;
        }
        if (core::xml_local_name(cur_scan) == "xf") {
          core::XfInfo xf_out{};
          std::optional<std::uint32_t> opt_font{};
          std::optional<std::uint32_t> opt_fmt{};
          fn_attr_u32(cur_scan, "fontId", opt_font);
          fn_attr_u32(cur_scan, "numFmtId", opt_fmt);
          if (opt_font && *opt_font <= 0xFFFF) {
            xf_out.u2_font = static_cast<std::uint16_t>(*opt_font);
          }
          if (opt_fmt && *opt_fmt <= 0xFFFF) {
            xf_out.u2_format = static_cast<std::uint16_t>(*opt_fmt);
          }
          wb_target.vec_xfs.push_back(xf_out);
        }
      }
    }
  }
  return {};
}

[[nodiscard]] auto fn_walk_numfmt(core::XmlCursor& cur_scan,
                                  std::vector<core::FormatInfo>& vec_formats,
                                  std::vector<core::XfInfo>& vec_xfs)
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
    if (str_name != "numFmts" && str_name != "cellXfs") {
      if (const auto res_skip{fn_skip_subtree(cur_scan)}; !res_skip) {
        return std::unexpected{res_skip.error()};
      }
      continue;
    }
    if (core::xml_empty(cur_scan)) {
      continue;
    }
    const bool b_fmts{str_name == "numFmts"};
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
      if (*res_in != core::XmlKind::kElem) {
        continue;
      }
      if (b_fmts) {
        if (core::xml_local_name(cur_scan) != "numFmt") {
          continue;
        }
        std::optional<std::uint32_t> opt_id{};
        fn_attr_u32(cur_scan, "numFmtId", opt_id);
        const auto opt_code{core::xml_attr(cur_scan, "formatCode")};
        if (opt_id && *opt_id <= 0xFFFF) {
          core::FormatInfo format_out{};
          format_out.u2_index = static_cast<std::uint16_t>(*opt_id);
          if (opt_code) {
            format_out.str_value = std::string{*opt_code};
          }
          vec_formats.push_back(std::move(format_out));
        }
      } else {
        if (core::xml_local_name(cur_scan) != "xf") {
          continue;
        }
        std::optional<std::uint32_t> opt_fmt{};
        fn_attr_u32(cur_scan, "numFmtId", opt_fmt);
        core::XfInfo xf_out{};
        if (opt_fmt && *opt_fmt <= 0xFFFF) {
          xf_out.u2_format = static_cast<std::uint16_t>(*opt_fmt);
        }
        vec_xfs.push_back(xf_out);
      }
    }
  }
  return {};
}

[[nodiscard]] auto fn_open_xlsx(std::vector<std::byte> vec_data,
                                core::OpenMode e_mode,
                                std::string_view str_password)
    -> core::Result<core::Workbook> {
  auto res_zip{fn_pkg_to_zip(std::move(vec_data), str_password)};
  if (!res_zip) {
    return std::unexpected{res_zip.error()};
  }
  return load_xlsx(std::move(*res_zip), e_mode);
}

auto fn_attach_zip(core::Workbook& wb_target, ZipFile zf_in,
                   std::vector<std::string> vec_parts) -> void {
  std::unique_ptr<XlsxState> up_state{std::make_unique<XlsxState>(
      std::move(zf_in), std::move(vec_parts))};
  core::workbook_set_attachment(
      wb_target, up_state.release(), [](void* p_raw) {
        std::default_delete<XlsxState>{}(static_cast<XlsxState*>(p_raw));
      });
}

}

[[nodiscard]] auto fn_xlsx_state(const core::Workbook& wb_source)
    -> const XlsxState* {
  return static_cast<const XlsxState*>(core::workbook_attachment(wb_source));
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
    const ZipFile& zf_source, std::string_view str_part,
    std::vector<core::FormatInfo>& vec_formats,
    std::vector<core::XfInfo>& vec_xfs) -> core::Result<void> {
  const auto res_bytes{fn_read_part(zf_source, str_part)};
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
  core::Workbook wb_out{};
  auto res_zf{zip_open_owned(std::move(vec_zip))};
  if (!res_zf) {
    return std::unexpected{res_zf.error()};
  }
  const ZipFile& zf_source{*res_zf};

  std::map<std::string, std::string> map_types{};
  {
    auto res_ct{fn_xml_open_part(zf_source, "[Content_Types].xml")};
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

  std::vector<std::string> vec_ids{};
  std::optional<std::uint32_t> opt_active{};
  {
    auto res_wb{fn_xml_open_part(zf_source, "xl/workbook.xml")};
    if (!res_wb) {
      return std::unexpected{res_wb.error()};
    }
    if (const auto res_root{fn_root(*res_wb)}; !res_root) {
      return std::unexpected{res_root.error()};
    }
    const auto res_active{fn_walk_workbook(*res_wb, wb_out, vec_ids)};
    if (!res_active) {
      return std::unexpected{res_active.error()};
    }
    opt_active = *res_active;
  }
  if (wb_out.vec_sheets.empty()) {
    return core::fail(core::ErrorCode::kParse, "xlsx: no sheets");
  }

  std::map<std::string, std::string> map_rels{};
  {
    auto res_rels{fn_xml_open_part(zf_source, "xl/_rels/workbook.xml.rels")};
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

  std::vector<std::string> vec_parts{};
  vec_parts.reserve(vec_ids.size());
  for (const std::string& str_id : vec_ids) {
    const auto it_find{map_rels.find(str_id)};
    if (it_find == map_rels.end()) {
      return core::fail(core::ErrorCode::kParse,
                     "xlsx: sheet relationship missing");
    }
    const auto it_type{map_types.find(it_find->second)};
    if (it_type != map_types.end() &&
        it_type->second.ends_with("worksheet+xml")) {
      wb_out.vec_sheets[vec_parts.size()].e_type = core::SheetKind::kWorksheet;
    }
    vec_parts.push_back(it_find->second);
  }
  wb_out.u2_active_sheet =
      opt_active && *opt_active < wb_out.vec_sheets.size()
          ? static_cast<std::uint16_t>(*opt_active)
          : 0;

  if (const auto opt_sst{
          fn_find_part_by_type(map_types, "sharedStrings+xml")}) {
    auto res_sst{fn_xml_open_part(zf_source, *opt_sst)};
    if (!res_sst) {
      return std::unexpected{res_sst.error()};
    }
    const auto res_walk{fn_walk_sst(*res_sst, wb_out.vec_sst)};
    if (!res_walk) {
      return std::unexpected{res_walk.error()};
    }
  }

  if (const auto opt_st{fn_find_part_by_type(map_types, "styles+xml")}) {
    if (e_mode == core::OpenMode::kFull) {
      auto res_st{fn_xml_open_part(zf_source, *opt_st)};
      if (!res_st) {
        return std::unexpected{res_st.error()};
      }
      if (const auto res_root{fn_root(*res_st)}; !res_root) {
        return std::unexpected{res_root.error()};
      }
      const auto res_walk{fn_walk_styles(*res_st, wb_out)};
      if (!res_walk) {
        return std::unexpected{res_walk.error()};
      }
    } else {
      const auto res_numfmt{load_styles_numfmt(
          zf_source, *opt_st, wb_out.vec_formats, wb_out.vec_xfs)};
      if (!res_numfmt) {
        return std::unexpected{res_numfmt.error()};
      }
    }
  }

  fn_attach_zip(wb_out, std::move(*res_zf), std::move(vec_parts));
  wb_out.u2_codepage = 1200;
  wb_out.b_xlsx = true;
  return wb_out;
}

auto open_xlsx_file(const std::filesystem::path& pth_file,
                    core::OpenMode e_mode, std::string_view str_password)
    -> core::Result<core::Workbook> {
  auto res_data{fn_read_file_pw(pth_file, str_password)};
  if (!res_data) {
    return std::unexpected{res_data.error()};
  }
  return fn_open_xlsx(std::move(*res_data), e_mode, str_password);
}

auto open_xlsx_buffer(std::span<const std::byte> sp_data,
                      core::OpenMode e_mode, std::string_view str_password)
    -> core::Result<core::Workbook> {
  if (const auto res_pw{fn_check_password(str_password)}; !res_pw) {
    return std::unexpected{res_pw.error()};
  }
  return fn_open_xlsx(std::vector<std::byte>{sp_data.begin(), sp_data.end()},
                      e_mode, str_password);
}

auto open_xlsx_owned(std::vector<std::byte> vec_data,
                     core::OpenMode e_mode, std::string_view str_password)
    -> core::Result<core::Workbook> {
  if (const auto res_pw{fn_check_password(str_password)}; !res_pw) {
    return std::unexpected{res_pw.error()};
  }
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
    return core::fail(core::ErrorCode::kParse,
                   "xlsx: EncryptionInfo stream missing");
  }
  auto res_pkg{ole::read_stream(*res_ole, "EncryptedPackage")};
  if (!res_pkg) {
    return core::fail(core::ErrorCode::kParse,
                   "xlsx: EncryptedPackage stream missing");
  }
  return core::ooxml_decrypt(*res_info, *res_pkg, str_password);
}

}
