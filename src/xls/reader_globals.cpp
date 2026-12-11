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
  core::Workbook& wb_target;
  std::span<const std::byte> sp_stream{};
  RecCursor& rcur_scan;
};

auto fn_globals_check_bof(const core::Workbook& wb_source)
    -> core::Result<void> {
  const std::span<const std::byte> sp_stream{wb_source.vec_stream};
  RecCursor rcur_head{.sp_stream = sp_stream, .st_pos = 0, .b_bad = false};
  const auto opt_bof{rec_next(rcur_head)};
  if (!opt_bof || opt_bof->e_id != core::Record::kBof) {
    return core::fail(core::ErrorCode::kParse, "workbook globals bof missing");
  }
  if (opt_bof->sp_body.size() < 4 || u2_at(opt_bof->sp_body, 2) != 0x0005) {
    return core::fail(core::ErrorCode::kParse,
                      "not a workbook globals bof");
  }
  return {};
}

auto fn_globals_scan_codepage(core::Workbook& wb_target) -> core::Result<void> {
  const std::span<const std::byte> sp_stream{wb_target.vec_stream};
  RecCursor rcur_cp{.sp_stream = sp_stream, .st_pos = 0, .b_bad = false};
  while (true) {
    const auto opt_rec{rec_next(rcur_cp)};
    if (!opt_rec || opt_rec->e_id == core::Record::kEof) {
      break;
    }
    if (opt_rec->e_id == core::Record::kCodepage &&
        opt_rec->sp_body.size() >= 2) {
      wb_target.u2_codepage = u2_at(opt_rec->sp_body, 0);
    }
  }
  if (rcur_cp.b_bad) {
    return core::fail(core::ErrorCode::kParse, "record body truncated");
  }
  return {};
}

auto fn_globals_on_bof(GlobalsState& gl_state,
                       std::span<const std::byte> sp_body) -> void {
  if (sp_body.size() >= 4) {
    const std::uint16_t u2_ver{u2_at(sp_body, 0)};
    gl_state.wb_target.b_biff5 = u2_ver < 0x0600;
  }
}

auto fn_globals_on_datemode(GlobalsState& gl_state,
                            std::span<const std::byte> sp_body) -> void {
  if (sp_body.size() >= 2) {
    gl_state.wb_target.b_1904 = u2_at(sp_body, 0) != 0;
  }
}

auto fn_globals_on_window1(GlobalsState& gl_state,
                           std::span<const std::byte> sp_body) -> void {
  if (sp_body.size() >= 12) {
    gl_state.wb_target.u2_active_sheet = u2_at(sp_body, 10);
  }
}

auto fn_globals_on_boundsheet(GlobalsState& gl_state,
                              std::span<const std::byte> sp_body) -> void {
  if (sp_body.size() < 7) {
    return;
  }
  core::SheetInfo sinfo_out{};
  sinfo_out.u4_filepos = u4_at(sp_body, 0);
  sinfo_out.e_visibility =
      static_cast<core::SheetVisibility>(u1_at(sp_body, 4));
  sinfo_out.e_type = static_cast<core::SheetKind>(u1_at(sp_body, 5));
  if (gl_state.wb_target.b_biff5) {
    const std::uint8_t u1_cch{u1_at(sp_body, 6)};
    if (sp_body.size() >= 7 + std::size_t{u1_cch}) {
      sinfo_out.str_name = core::decode_8bit_span(
          sp_body.subspan(7, u1_cch), gl_state.wb_target.u2_codepage);
    }
  } else {
    if (sp_body.size() < 8) {
      return;
    }
    const std::uint8_t u1_cch{u1_at(sp_body, 6)};
    const std::uint8_t u1_flags{u1_at(sp_body, 7)};
    const std::size_t st_chars{(u1_flags & 0x01) != 0 ? std::size_t{u1_cch} * 2
                                                      : std::size_t{u1_cch}};
    if (sp_body.size() >= 8 + st_chars) {
      sinfo_out.str_name =
          (u1_flags & 0x01) != 0
              ? core::decode_utf16_span(sp_body.subspan(8, st_chars))
              : core::decode_latin1_span(sp_body.subspan(8, st_chars));
    }
  }
  gl_state.wb_target.vec_sheets.push_back(std::move(sinfo_out));
}

[[nodiscard]] auto fn_globals_on_sst(GlobalsState& gl_state,
                                     std::span<const std::byte> sp_body)
    -> core::Result<void> {
  if (sp_body.size() < 8) {
    return {};
  }
  const std::uint32_t u4_unique{u4_at(sp_body, 4)};
  StrSource src_state{.sp_stream = gl_state.sp_stream,
                .st_next = gl_state.rcur_scan.st_pos,
                .sp_cur = sp_body,
                .st_pos = 8,
                .b_unicode = false,
                .b_bad = false,
                .b_chars = false};
  for (std::uint32_t u4_n{0}; u4_n < u4_unique && !src_state.b_bad; ++u4_n) {
    const std::uint16_t u2_cch{src_get_u2(src_state).value_or(0)};
    if (src_state.b_bad) {
      break;
    }
    const auto opt_flags{src_get_u8(src_state)};
    if (!opt_flags) {
      src_state.b_bad = true;
      break;
    }
    src_state.b_unicode = (*opt_flags & 0x01) != 0;
    gl_state.wb_target.vec_sst.push_back(
        read_xl_string(src_state, u2_cch, *opt_flags));
  }
  if (src_state.b_bad) {
    return core::fail(core::ErrorCode::kParse, "sst body truncated");
  }
  gl_state.rcur_scan.st_pos = src_state.st_next;
  return {};
}

auto fn_globals_on_font(GlobalsState& gl_state,
                        std::span<const std::byte> sp_body) -> void {
  if (sp_body.size() < 15) {
    return;
  }
  core::FontInfo font_out{};
  font_out.u2_height = u2_at(sp_body, 0);
  font_out.e_attr = static_cast<core::FontAttr>(u2_at(sp_body, 2));
  font_out.u2_color = u2_at(sp_body, 4);
  font_out.u2_bold = u2_at(sp_body, 6);
  if (sp_body.size() >= 14) {
    font_out.e_escapement =
        static_cast<core::FontEscapement>(u2_at(sp_body, 8));
    font_out.e_underline = static_cast<core::FontUnderline>(u1_at(sp_body, 10));
    font_out.u1_family = u1_at(sp_body, 11);
    font_out.u1_charset = u1_at(sp_body, 12);
  }
  if (gl_state.wb_target.b_biff5) {
    const std::uint8_t u1_cch{u1_at(sp_body, 14)};
    if (sp_body.size() >= 15 + std::size_t{u1_cch}) {
      font_out.str_name = core::decode_8bit_span(
          sp_body.subspan(15, u1_cch), gl_state.wb_target.u2_codepage);
    }
  } else {
    if (sp_body.size() < 16) {
      return;
    }
    const std::uint8_t u1_cch{u1_at(sp_body, 14)};
    const std::uint8_t u1_flags{u1_at(sp_body, 15)};
    const std::size_t st_chars{(u1_flags & 0x01) != 0 ? std::size_t{u1_cch} * 2
                                                      : std::size_t{u1_cch}};
    if (sp_body.size() >= 16 + st_chars) {
      font_out.str_name =
          (u1_flags & 0x01) != 0
              ? core::decode_utf16_span(sp_body.subspan(16, st_chars))
              : core::decode_latin1_span(sp_body.subspan(16, st_chars));
    }
  }
  gl_state.wb_target.vec_fonts.push_back(std::move(font_out));
}

auto fn_globals_on_format(GlobalsState& gl_state,
                          std::span<const std::byte> sp_body) -> void {
  if (sp_body.size() < 3) {
    return;
  }
  core::FormatInfo format_out{};
  format_out.u2_index = u2_at(sp_body, 0);
  if (gl_state.wb_target.b_biff5) {
    const std::uint8_t u1_cch{u1_at(sp_body, 2)};
    if (sp_body.size() >= 3 + std::size_t{u1_cch}) {
      format_out.str_value = core::decode_8bit_span(
          sp_body.subspan(3, u1_cch), gl_state.wb_target.u2_codepage);
    }
  } else {
    if (sp_body.size() < 4) {
      return;
    }
    const std::uint16_t u2_cch{u2_at(sp_body, 2)};
    if (sp_body.size() >= 5) {
      const std::uint8_t u1_flags{u1_at(sp_body, 4)};
      const std::size_t st_chars{(u1_flags & 0x01) != 0
                                     ? std::size_t{u2_cch} * 2
                                     : std::size_t{u2_cch}};
      if (sp_body.size() >= 5 + st_chars) {
        format_out.str_value =
            (u1_flags & 0x01) != 0
                ? core::decode_utf16_span(sp_body.subspan(5, st_chars))
                : core::decode_latin1_span(sp_body.subspan(5, st_chars));
      }
    }
  }
  gl_state.wb_target.vec_formats.push_back(std::move(format_out));
}

auto fn_globals_on_xf(GlobalsState& gl_state,
                      std::span<const std::byte> sp_body) -> void {
  if (sp_body.size() < 4) {
    return;
  }
  core::XfInfo xf_out{};
  xf_out.u2_font = u2_at(sp_body, 0);
  xf_out.u2_format = u2_at(sp_body, 2);
  gl_state.wb_target.vec_xfs.push_back(xf_out);
}

auto parse_globals(core::Workbook& wb_target, core::OpenMode e_mode)
    -> core::Result<void> {
  if (const auto res_bof{fn_globals_check_bof(wb_target)}; !res_bof) {
    return std::unexpected{res_bof.error()};
  }
  if (const auto res_cp{fn_globals_scan_codepage(wb_target)}; !res_cp) {
    return std::unexpected{res_cp.error()};
  }

  const std::span<const std::byte> sp_stream{wb_target.vec_stream};
  RecCursor rcur_scan{.sp_stream = sp_stream, .st_pos = 0, .b_bad = false};
  GlobalsState gl_state{
      .wb_target = wb_target, .sp_stream = sp_stream, .rcur_scan = rcur_scan};
  const bool b_skip_fonts{e_mode == core::OpenMode::eFastRead};
  while (true) {
    const auto opt_rec{rec_next(gl_state.rcur_scan)};
    if (!opt_rec || opt_rec->e_id == core::Record::kEof) {
      break;
    }
    const core::Record e_id{opt_rec->e_id};
    const std::span<const std::byte> sp_body{opt_rec->sp_body};
    if (b_skip_fonts && is_font_record(e_id)) {
      continue;
    }
    switch (e_id) {
      case core::Record::kBof:
        fn_globals_on_bof(gl_state, sp_body);
        break;
      case core::Record::kFilePass:
        break;
      case core::Record::kCodepage:
        break;
      case core::Record::kDateMode:
        fn_globals_on_datemode(gl_state, sp_body);
        break;
      case core::Record::kWindow1:
        fn_globals_on_window1(gl_state, sp_body);
        break;
      case core::Record::kBoundsheet:
        fn_globals_on_boundsheet(gl_state, sp_body);
        break;
      case core::Record::kSst:
        if (const auto res_sst{fn_globals_on_sst(gl_state, sp_body)};
            !res_sst) {
          return std::unexpected{res_sst.error()};
        }
        break;
      case core::Record::kFont:
      case core::Record::kFontAlt:
        fn_globals_on_font(gl_state, sp_body);
        break;
      case core::Record::kFormat:
        fn_globals_on_format(gl_state, sp_body);
        break;
      case core::Record::kXf:
        fn_globals_on_xf(gl_state, sp_body);
        break;
      default:
        break;
    }
  }
  if (gl_state.rcur_scan.b_bad) {
    return core::fail(core::ErrorCode::kParse, "record body truncated");
  }
  return {};
}

[[nodiscard]] auto fn_password_arg_valid(std::string_view str_password)
    -> bool {
  return str_password.empty() || core::utf8_valid(str_password);
}

[[nodiscard]] auto load_workbook(ole::OleFile&& ole_file, core::OpenMode e_mode,
                                 std::optional<std::u16string> opt_pw)
    -> core::Result<core::Workbook> {
  auto res_stream{read_workbook_stream(ole_file)};
  if (!res_stream) {
    return std::unexpected{res_stream.error()};
  }
  core::Workbook wb_out{};
  wb_out.vec_stream = std::move(*res_stream);
  ole_file.vec_data.clear();
  ole_file.vec_data.shrink_to_fit();
  auto res_crypt{core::decrypt_workbook_stream(
      wb_out.vec_stream,
      opt_pw ? std::optional<std::u16string_view>{*opt_pw} : std::nullopt)};
  if (!res_crypt) {
    return std::unexpected{res_crypt.error()};
  }
  auto res_globals{parse_globals(wb_out, e_mode)};
  if (!res_globals) {
    return std::unexpected{res_globals.error()};
  }
  return std::move(wb_out);
}

[[nodiscard]] auto fn_open_workbook(auto&& fn_take, core::OpenMode e_mode,
                                    std::string_view str_password)
    -> core::Result<core::Workbook> {
  if (!fn_password_arg_valid(str_password)) {
    return core::fail(core::ErrorCode::kInvalid,
                      "password has invalid utf-8");
  }
  auto res_ole{fn_take()};
  if (!res_ole) {
    return std::unexpected{res_ole.error()};
  }
  return load_workbook(std::move(*res_ole), e_mode,
                       str_password.empty()
                           ? std::optional<std::u16string>{}
                           : std::optional<std::u16string>{
                                 core::encode_utf16(str_password)});
}

}

auto open_workbook_file(const std::filesystem::path& pth_file,
                        core::OpenMode e_mode, std::string_view str_password)
    -> core::Result<core::Workbook> {
  return fn_open_workbook(
      [&]() -> core::Result<ole::OleFile> {
        auto res_data{core::read_file_bytes(pth_file)};
        if (!res_data) {
          return std::unexpected{res_data.error()};
        }
        return ole::open_owned(std::move(*res_data));
      },
      e_mode, str_password);
}

auto open_workbook_buffer(std::span<const std::byte> sp_data,
                          core::OpenMode e_mode, std::string_view str_password)
    -> core::Result<core::Workbook> {
  return fn_open_workbook(
      [&]() -> core::Result<ole::OleFile> { return ole::open_buffer(sp_data); },
      e_mode, str_password);
}

auto open_workbook_owned(std::vector<std::byte> vec_data, core::OpenMode e_mode,
                         std::string_view str_password)
    -> core::Result<core::Workbook> {
  return fn_open_workbook(
      [&]() -> core::Result<ole::OleFile> {
        return ole::open_owned(std::move(vec_data));
      },
      e_mode, str_password);
}

auto read_workbook_stream(const ole::OleFile& ole_file)
    -> core::Result<std::vector<std::byte>> {
  auto res_main{ole::read_stream(ole_file, "Workbook")};
  if (res_main) {
    return res_main;
  }
  if (res_main.error().e_code != core::ErrorCode::kStreamNotFound) {
    return std::unexpected{res_main.error()};
  }
  return ole::read_stream(ole_file, "Book");
}

}
