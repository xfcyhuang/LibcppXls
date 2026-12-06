module cppxls.xls;

import std;
import cppxls.core;
import cppxls.ole;

namespace cppxls::xls {

namespace {

using core::u1_at;
using core::u2_at;
using core::u4_at;

[[nodiscard]] auto is_font_record(core::Record e_id) -> bool {
  switch (e_id) {
    case core::Record::kFont:
    case core::Record::kFontAlt:
      return true;
    default:
      return false;
  }
}

struct GlobalsState {
  core::Workbook& wb;
  std::span<const std::byte> sp_stream{};
  RecCursor& cur;
};

auto fn_globals_check_bof(const core::Workbook& wb) -> core::Result<void> {
  const std::span<const std::byte> sp_stream{wb.vec_stream};
  RecCursor cur_head{.sp_stream = sp_stream, .st_pos = 0, .b_bad = false};
  const auto o_bof{rec_next(cur_head)};
  if (!o_bof || o_bof->e_id != core::Record::kBof) {
    return core::fail(core::ErrorCode::kParse, "workbook globals bof missing");
  }
  if (o_bof->sp_body.size() < 4 || u2_at(o_bof->sp_body, 2) != 0x0005) {
    return core::fail(core::ErrorCode::kParse,
                      "not a workbook globals bof");
  }
  return {};
}

auto fn_globals_scan_codepage(core::Workbook& wb) -> core::Result<void> {
  const std::span<const std::byte> sp_stream{wb.vec_stream};
  RecCursor cur_cp{.sp_stream = sp_stream, .st_pos = 0, .b_bad = false};
  while (true) {
    const auto o_rec{rec_next(cur_cp)};
    if (!o_rec || o_rec->e_id == core::Record::kEof) {
      break;
    }
    if (o_rec->e_id == core::Record::kCodepage && o_rec->sp_body.size() >= 2) {
      wb.u2_codepage = u2_at(o_rec->sp_body, 0);
    }
  }
  if (cur_cp.b_bad) {
    return core::fail(core::ErrorCode::kParse, "record body truncated");
  }
  return {};
}

auto fn_globals_on_bof(GlobalsState& gl, std::span<const std::byte> sp)
    -> void {
  if (sp.size() >= 4) {
    const std::uint16_t ku2_ver{u2_at(sp, 0)};
    gl.wb.b_biff5 = ku2_ver < 0x0600;
  }
}

auto fn_globals_on_datemode(GlobalsState& gl, std::span<const std::byte> sp)
    -> void {
  if (sp.size() >= 2) {
    gl.wb.b_1904 = u2_at(sp, 0) != 0;
  }
}

auto fn_globals_on_window1(GlobalsState& gl, std::span<const std::byte> sp)
    -> void {
  if (sp.size() >= 12) {
    gl.wb.u2_active_sheet = u2_at(sp, 10);
  }
}

auto fn_globals_on_boundsheet(GlobalsState& gl,
                              std::span<const std::byte> sp) -> void {
  if (sp.size() < 7) {
    return;
  }
  core::SheetInfo sheet;
  sheet.u4_filepos = u4_at(sp, 0);
  sheet.e_visibility = static_cast<core::SheetVisibility>(u1_at(sp, 4));
  sheet.e_type = static_cast<core::SheetKind>(u1_at(sp, 5));
  if (gl.wb.b_biff5) {
    const std::uint8_t ku1_cch{u1_at(sp, 6)};
    if (sp.size() >= 7 + std::size_t{ku1_cch}) {
      sheet.str_name = core::decode_8bit_span(
          sp.subspan(7, ku1_cch), gl.wb.u2_codepage);
    }
  } else {
    if (sp.size() < 8) {
      return;
    }
    const std::uint8_t ku1_cch{u1_at(sp, 6)};
    const std::uint8_t ku1_flags{u1_at(sp, 7)};
    const std::size_t kst_chars{
        (ku1_flags & 0x01) != 0
            ? std::size_t{ku1_cch} * 2
            : std::size_t{ku1_cch}};
    if (sp.size() >= 8 + kst_chars) {
      sheet.str_name =
          (ku1_flags & 0x01) != 0
              ? core::decode_utf16_span(sp.subspan(8, kst_chars))
              : core::decode_latin1_span(sp.subspan(8, kst_chars));
    }
  }
  gl.wb.vec_sheets.push_back(std::move(sheet));
}

[[nodiscard]] auto fn_globals_on_sst(GlobalsState& gl,
                                     std::span<const std::byte> sp)
    -> core::Result<void> {
  if (sp.size() < 8) {
    return {};
  }
  const std::uint32_t ku4_unique{u4_at(sp, 4)};
  StrSource src{.sp_stream = gl.sp_stream,
                .st_next = gl.cur.st_pos,
                .sp_cur = sp,
                .st_pos = 8,
                .b_unicode = false,
                .b_bad = false,
                .b_chars = false};
  for (std::uint32_t u4_n{0}; u4_n < ku4_unique && !src.b_bad; ++u4_n) {
    const std::uint16_t ku2_cch{src_get_u2(src).value_or(0)};
    if (src.b_bad) {
      break;
    }
    const auto o_flags{src_get_u8(src)};
    if (!o_flags) {
      src.b_bad = true;
      break;
    }
    src.b_unicode = (*o_flags & 0x01) != 0;
    gl.wb.vec_sst.push_back(read_xl_string(src, ku2_cch, *o_flags));
  }
  if (src.b_bad) {
    return core::fail(core::ErrorCode::kParse, "sst body truncated");
  }
  gl.cur.st_pos = src.st_next;
  return {};
}

auto fn_globals_on_font(GlobalsState& gl, std::span<const std::byte> sp)
    -> void {
  if (sp.size() < 15) {
    return;
  }
  core::FontInfo font;
  font.u2_height = u2_at(sp, 0);
  font.e_attr = static_cast<core::FontAttr>(u2_at(sp, 2));
  font.u2_color = u2_at(sp, 4);
  font.u2_bold = u2_at(sp, 6);
  if (sp.size() >= 14) {
    font.e_escapement = static_cast<core::FontEscapement>(u2_at(sp, 8));
    font.e_underline = static_cast<core::FontUnderline>(u1_at(sp, 10));
    font.u1_family = u1_at(sp, 11);
    font.u1_charset = u1_at(sp, 12);
  }
  if (gl.wb.b_biff5) {
    const std::uint8_t ku1_cch{u1_at(sp, 14)};
    if (sp.size() >= 15 + std::size_t{ku1_cch}) {
      font.str_name = core::decode_8bit_span(
          sp.subspan(15, ku1_cch), gl.wb.u2_codepage);
    }
  } else {
    if (sp.size() < 16) {
      return;
    }
    const std::uint8_t ku1_cch{u1_at(sp, 14)};
    const std::uint8_t ku1_flags{u1_at(sp, 15)};
    const std::size_t kst_chars{
        (ku1_flags & 0x01) != 0
            ? std::size_t{ku1_cch} * 2
            : std::size_t{ku1_cch}};
    if (sp.size() >= 16 + kst_chars) {
      font.str_name =
          (ku1_flags & 0x01) != 0
              ? core::decode_utf16_span(sp.subspan(16, kst_chars))
              : core::decode_latin1_span(sp.subspan(16, kst_chars));
    }
  }
  gl.wb.vec_fonts.push_back(std::move(font));
}

auto fn_globals_on_format(GlobalsState& gl, std::span<const std::byte> sp)
    -> void {
  if (sp.size() < 3) {
    return;
  }
  core::FormatInfo format;
  format.u2_index = u2_at(sp, 0);
  if (gl.wb.b_biff5) {
    const std::uint8_t ku1_cch{u1_at(sp, 2)};
    if (sp.size() >= 3 + std::size_t{ku1_cch}) {
      format.str_value = core::decode_8bit_span(
          sp.subspan(3, ku1_cch), gl.wb.u2_codepage);
    }
  } else {
    if (sp.size() < 4) {
      return;
    }
    const std::uint16_t ku2_cch{u2_at(sp, 2)};
    if (sp.size() >= 5) {
      const std::uint8_t ku1_flags{u1_at(sp, 4)};
      const std::size_t kst_chars{
          (ku1_flags & 0x01) != 0
              ? std::size_t{ku2_cch} * 2
              : std::size_t{ku2_cch}};
      if (sp.size() >= 5 + kst_chars) {
        format.str_value =
            (ku1_flags & 0x01) != 0
                ? core::decode_utf16_span(sp.subspan(5, kst_chars))
                : core::decode_latin1_span(sp.subspan(5, kst_chars));
      }
    }
  }
  gl.wb.vec_formats.push_back(std::move(format));
}

auto fn_globals_on_xf(GlobalsState& gl, std::span<const std::byte> sp)
    -> void {
  if (sp.size() < 4) {
    return;
  }
  core::XfInfo xf;
  xf.u2_font = u2_at(sp, 0);
  xf.u2_format = u2_at(sp, 2);
  gl.wb.vec_xfs.push_back(xf);
}

auto parse_globals(core::Workbook& wb, core::OpenMode e_mode)
    -> core::Result<void> {
  if (const auto res_bof{fn_globals_check_bof(wb)}; !res_bof) {
    return std::unexpected{res_bof.error()};
  }
  if (const auto res_cp{fn_globals_scan_codepage(wb)}; !res_cp) {
    return std::unexpected{res_cp.error()};
  }

  const std::span<const std::byte> sp_stream{wb.vec_stream};
  RecCursor cur{.sp_stream = sp_stream, .st_pos = 0, .b_bad = false};
  GlobalsState gl{.wb = wb, .sp_stream = sp_stream, .cur = cur};
  const bool b_skip_fonts{e_mode == core::OpenMode::eFastRead};
  while (true) {
    const auto o_rec{rec_next(gl.cur)};
    if (!o_rec || o_rec->e_id == core::Record::kEof) {
      break;
    }
    const core::Record e_id{o_rec->e_id};
    const std::span<const std::byte> sp{o_rec->sp_body};
    if (b_skip_fonts && is_font_record(e_id)) {
      continue;
    }
    switch (e_id) {
      case core::Record::kBof:
        fn_globals_on_bof(gl, sp);
        break;
      case core::Record::kFilePass:
        break;
      case core::Record::kCodepage:
        break;
      case core::Record::kDateMode:
        fn_globals_on_datemode(gl, sp);
        break;
      case core::Record::kWindow1:
        fn_globals_on_window1(gl, sp);
        break;
      case core::Record::kBoundsheet:
        fn_globals_on_boundsheet(gl, sp);
        break;
      case core::Record::kSst:
        if (const auto res_sst{fn_globals_on_sst(gl, sp)}; !res_sst) {
          return std::unexpected{res_sst.error()};
        }
        break;
      case core::Record::kFont:
      case core::Record::kFontAlt:
        fn_globals_on_font(gl, sp);
        break;
      case core::Record::kFormat:
        fn_globals_on_format(gl, sp);
        break;
      case core::Record::kXf:
        fn_globals_on_xf(gl, sp);
        break;
      default:
        break;
    }
  }
  if (gl.cur.b_bad) {
    return core::fail(core::ErrorCode::kParse, "record body truncated");
  }
  return {};
}

[[nodiscard]] auto fn_password_arg_valid(std::string_view str_password)
    -> bool {
  return str_password.empty() || core::utf8_valid(str_password);
}

[[nodiscard]] auto load_workbook(ole::OleFile&& ole_file, core::OpenMode e_mode,
                                 std::optional<std::u16string> str16_pw)
    -> core::Result<core::Workbook> {
  auto res_stream{read_workbook_stream(ole_file)};
  if (!res_stream) {
    return std::unexpected{res_stream.error()};
  }
  core::Workbook wb;
  wb.vec_stream = std::move(*res_stream);
  ole_file.vec_data.clear();
  ole_file.vec_data.shrink_to_fit();
  auto res_crypt{core::decrypt_workbook_stream(
      wb.vec_stream,
      str16_pw ? std::optional<std::u16string_view>{*str16_pw}
               : std::nullopt)};
  if (!res_crypt) {
    return std::unexpected{res_crypt.error()};
  }
  auto res_globals{parse_globals(wb, e_mode)};
  if (!res_globals) {
    return std::unexpected{res_globals.error()};
  }
  return std::move(wb);
}

}

auto open_workbook_file(const std::filesystem::path& pth_file)
    -> core::Result<core::Workbook> {
  return open_workbook_file(pth_file, core::OpenMode::eFull);
}

auto open_workbook_buffer(std::span<const std::byte> sp_data)
    -> core::Result<core::Workbook> {
  return open_workbook_buffer(sp_data, core::OpenMode::eFull);
}

auto open_workbook_owned(std::vector<std::byte> vec_data)
    -> core::Result<core::Workbook> {
  return open_workbook_owned(std::move(vec_data), core::OpenMode::eFull);
}

auto open_workbook_file(const std::filesystem::path& pth_file,
                        core::OpenMode e_mode)
    -> core::Result<core::Workbook> {
  return open_workbook_file(pth_file, e_mode, {});
}

auto open_workbook_buffer(std::span<const std::byte> sp_data,
                          core::OpenMode e_mode)
    -> core::Result<core::Workbook> {
  return open_workbook_buffer(sp_data, e_mode, {});
}

auto open_workbook_owned(std::vector<std::byte> vec_data, core::OpenMode e_mode)
    -> core::Result<core::Workbook> {
  return open_workbook_owned(std::move(vec_data), e_mode, {});
}

auto open_workbook_file(const std::filesystem::path& pth_file,
                        std::string_view str_password)
    -> core::Result<core::Workbook> {
  return open_workbook_file(pth_file, core::OpenMode::eFull, str_password);
}

auto open_workbook_buffer(std::span<const std::byte> sp_data,
                          std::string_view str_password)
    -> core::Result<core::Workbook> {
  return open_workbook_buffer(sp_data, core::OpenMode::eFull, str_password);
}

auto open_workbook_owned(std::vector<std::byte> vec_data,
                         std::string_view str_password)
    -> core::Result<core::Workbook> {
  return open_workbook_owned(std::move(vec_data), core::OpenMode::eFull,
                             str_password);
}

auto open_workbook_file(const std::filesystem::path& pth_file,
                        core::OpenMode e_mode, std::string_view str_password)
    -> core::Result<core::Workbook> {
  if (!fn_password_arg_valid(str_password)) {
    return core::fail(core::ErrorCode::kInvalid,
                      "password has invalid utf-8");
  }
  auto res_data{core::read_file_bytes(pth_file)};
  if (!res_data) {
    return std::unexpected{res_data.error()};
  }
  auto res_ole{ole::open_owned(std::move(*res_data))};
  if (!res_ole) {
    return std::unexpected{res_ole.error()};
  }
  return load_workbook(std::move(*res_ole), e_mode,
                       str_password.empty()
                           ? std::optional<std::u16string>{}
                           : std::optional<std::u16string>{
                                 core::encode_utf16(str_password)});
}

auto open_workbook_buffer(std::span<const std::byte> sp_data,
                          core::OpenMode e_mode, std::string_view str_password)
    -> core::Result<core::Workbook> {
  if (!fn_password_arg_valid(str_password)) {
    return core::fail(core::ErrorCode::kInvalid,
                      "password has invalid utf-8");
  }
  auto res_ole{ole::open_buffer(sp_data)};
  if (!res_ole) {
    return std::unexpected{res_ole.error()};
  }
  return load_workbook(std::move(*res_ole), e_mode,
                       str_password.empty()
                           ? std::optional<std::u16string>{}
                           : std::optional<std::u16string>{
                                 core::encode_utf16(str_password)});
}

auto open_workbook_owned(std::vector<std::byte> vec_data, core::OpenMode e_mode,
                         std::string_view str_password)
    -> core::Result<core::Workbook> {
  if (!fn_password_arg_valid(str_password)) {
    return core::fail(core::ErrorCode::kInvalid,
                      "password has invalid utf-8");
  }
  auto res_ole{ole::open_owned(std::move(vec_data))};
  if (!res_ole) {
    return std::unexpected{res_ole.error()};
  }
  return load_workbook(std::move(*res_ole), e_mode,
                       str_password.empty()
                           ? std::optional<std::u16string>{}
                           : std::optional<std::u16string>{
                                 core::encode_utf16(str_password)});
}

auto read_workbook_stream(const ole::OleFile& ole_file)
    -> core::Result<std::vector<std::byte>> {
  auto res_main{ole::read_stream(ole_file, "Workbook")};
  if (res_main) {
    return res_main;
  }
  if (res_main.error().u1_code != core::ErrorCode::kStreamNotFound) {
    return std::unexpected{res_main.error()};
  }
  return ole::read_stream(ole_file, "Book");
}

}
