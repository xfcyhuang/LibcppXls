import std;

#include "core/bytes.hpp"
#include "core/crypt.hpp"
#include "core/fs.hpp"
#include "core/text.hpp"
#include "formula/rpn.hpp"
#include "xls/reader.hpp"
#include "xls/ole.hpp"
#include "xlsx/reader.hpp"

namespace xlsprof {
struct Buckets {
  unsigned long long u8_freq_mhz{0};
  unsigned long long u8_step{0};
  unsigned long long u8_sst_decode{0};
  unsigned long long u8_pend{0};
  unsigned long long u8_grid{0};
  unsigned long long u8_globals{0};
};
inline Buckets g_prof{};
inline unsigned long long rdtsc() { return __rdtsc(); }
struct Tick {
  unsigned long long& u8_bucket;
  unsigned long long u8_t0;
  explicit Tick(unsigned long long& u8_in) : u8_bucket{u8_in}, u8_t0{rdtsc()} {}
  Tick(const Tick&) = delete;
  auto operator=(const Tick&) -> Tick& = delete;
  ~Tick() { u8_bucket += rdtsc() - u8_t0; }
};
}


namespace cppxls::xls {

using xlsprof::Tick;

namespace {

using core::f8_at;
using core::u1_at;
using core::u2_at;
using core::u4_at;

constexpr std::size_t kStRecHeader = 4;

struct RecView {
  Record e_id{Record::kEof};
  std::span<const std::byte> sp_body{};
};

struct RecCursor {
  std::span<const std::byte> sp_stream{};
  std::size_t st_pos{0};
  bool b_bad{false};
};

auto rec_next_impl(RecCursor& cur) -> std::optional<RecView> {
  if (cur.b_bad || cur.st_pos + kStRecHeader > cur.sp_stream.size()) {
    return std::nullopt;
  }
  const std::uint16_t ku2_id{u2_at(cur.sp_stream, cur.st_pos)};
  const std::uint16_t ku2_len{u2_at(cur.sp_stream, cur.st_pos + 2)};
  cur.st_pos += kStRecHeader;
  if (cur.st_pos + ku2_len > cur.sp_stream.size()) {
    cur.b_bad = true;
    return std::nullopt;
  }
  RecView view{static_cast<Record>(ku2_id),
               cur.sp_stream.subspan(cur.st_pos, ku2_len)};
  cur.st_pos += ku2_len;
  return view;
}

auto rec_next(RecCursor& cur) -> std::optional<RecView> {
  const Tick tick{xlsprof::g_prof.u8_step};
  return rec_next_impl(cur);
}

struct StrSource {
  std::span<const std::byte> sp_stream{};
  std::size_t st_next{0};
  std::span<const std::byte> sp_cur{};
  std::size_t st_pos{0};
  bool b_unicode{false};
  bool b_bad{false};
  bool b_chars{false};
};

auto src_advance(StrSource& src) -> void {
  while (src.st_next + kStRecHeader <= src.sp_stream.size()) {
    const std::uint16_t ku2_id{u2_at(src.sp_stream, src.st_next)};
    const std::uint16_t ku2_len{u2_at(src.sp_stream, src.st_next + 2)};
    src.st_next += kStRecHeader;
    if (ku2_id != static_cast<std::uint16_t>(Record::kContinue)) {
      src.b_bad = true;
      return;
    }
    if (src.st_next + ku2_len > src.sp_stream.size()) {
      src.b_bad = true;
      return;
    }
    if (ku2_len == 0) {
      continue;
    }
    src.sp_cur = src.sp_stream.subspan(src.st_next, ku2_len);
    src.st_next += ku2_len;
    if (src.b_chars) {
      src.st_pos = 1;
      src.b_unicode = (u1_at(src.sp_cur, 0) & 0x01) != 0;
    } else {
      src.st_pos = 0;
    }
    return;
  }
  src.b_bad = true;
}

auto src_get_u8(StrSource& src) -> std::optional<std::uint8_t> {
  while (src.st_pos >= src.sp_cur.size()) {
    src_advance(src);
    if (src.b_bad) {
      return std::nullopt;
    }
  }
  const std::uint8_t ku1_v{u1_at(src.sp_cur, src.st_pos)};
  src.st_pos += 1;
  return ku1_v;
}

auto src_get_u2(StrSource& src) -> std::optional<std::uint16_t> {
  const auto o_lo{src_get_u8(src)};
  const auto o_hi{src_get_u8(src)};
  if (!o_lo || !o_hi) {
    src.b_bad = true;
    return std::nullopt;
  }
  return static_cast<std::uint16_t>(static_cast<std::uint16_t>(*o_lo) |
                                    (static_cast<std::uint16_t>(*o_hi) << 8));
}

auto src_get_u4(StrSource& src) -> std::optional<std::uint32_t> {
  const auto o_lo{src_get_u2(src)};
  if (!o_lo) {
    return std::nullopt;
  }
  const auto o_hi{src_get_u2(src)};
  if (!o_hi) {
    return std::nullopt;
  }
  return static_cast<std::uint32_t>(*o_lo) |
         (static_cast<std::uint32_t>(*o_hi) << 16);
}

auto src_skip(StrSource& src, std::uint64_t u8_n) -> void {
  while (u8_n > 0 && !src.b_bad) {
    if (!src_get_u8(src)) {
      src.b_bad = true;
      return;
    }
    u8_n -= 1;
  }
}

struct SpliceRgce {
  std::vector<std::byte> vec_rgce{};
  std::span<const std::byte> sp_tail{};
  std::size_t st_next{0};
};

auto fn_splice_rgce(RecCursor& cur, std::span<const std::byte> sp_stream,
                    std::span<const std::byte> sp_body, std::size_t st_off,
                    std::uint32_t u4_count) -> std::optional<SpliceRgce> {
  StrSource src{.sp_stream = sp_stream,
                .st_next = cur.st_pos,
                .sp_cur = sp_body,
                .st_pos = st_off,
                .b_unicode = false,
                .b_bad = false,
                .b_chars = false};
  SpliceRgce out;
  out.vec_rgce.reserve(u4_count);
  while (out.vec_rgce.size() < u4_count) {
    const auto o_byte{src_get_u8(src)};
    if (!o_byte) {
      return std::nullopt;
    }
    out.vec_rgce.push_back(static_cast<std::byte>(*o_byte));
  }
  out.sp_tail = src.sp_cur.subspan(src.st_pos);
  out.st_next = src.st_next;
  return out;
}

auto read_xl_string_impl(StrSource& src, std::uint16_t u2_cch,
                            std::uint8_t u1_flags) -> std::string {
  src.b_chars = false;
  const std::uint16_t ku2_runs{
      (u1_flags & 0x08) != 0 ? src_get_u2(src).value_or(0) : std::uint16_t{0}};
  const std::uint32_t ku4_ext{
      (u1_flags & 0x04) != 0 ? src_get_u4(src).value_or(0)
                             : std::uint32_t{0}};
  std::string str_out;
  str_out.reserve(std::size_t{u2_cch} * 3);
  src.b_chars = true;
  std::uint32_t u4_left{u2_cch};
  while (u4_left > 0 && !src.b_bad) {
    while (src.st_pos >= src.sp_cur.size()) {
      src_advance(src);
      if (src.b_bad) {
        break;
      }
    }
    if (src.b_bad) {
      break;
    }
    const std::size_t kst_avail{src.sp_cur.size() - src.st_pos};
    if (!src.b_unicode) {
      const std::size_t kst_take{
          std::min(kst_avail, static_cast<std::size_t>(u4_left))};
      for (const std::byte byte_ch : src.sp_cur.subspan(src.st_pos, kst_take)) {
        core::latin1_push(str_out, static_cast<std::uint8_t>(byte_ch));
      }
      src.st_pos += kst_take;
      u4_left -= static_cast<std::uint32_t>(kst_take);
      continue;
    }
    const std::size_t kst_units{
        std::min(kst_avail / 2, static_cast<std::size_t>(u4_left))};
    if (kst_units == 0) {
      src.st_pos = src.sp_cur.size();
      continue;
    }
    std::size_t st_done{0};
    while (st_done < kst_units) {
      std::size_t st_run{st_done};
      while (st_run < kst_units &&
             src.sp_cur[src.st_pos + st_run * 2 + 1] == std::byte{0} &&
             src.sp_cur[src.st_pos + st_run * 2] < std::byte{0x80}) {
        ++st_run;
      }
      if (st_run > st_done) {
        const std::size_t kst_ascii{st_run - st_done};
        const std::size_t kst_old{str_out.size()};
        str_out.resize(kst_old + kst_ascii);
        for (std::size_t st_i{0}; st_i < kst_ascii; ++st_i) {
          str_out[kst_old + st_i] = static_cast<char>(
              u2_at(src.sp_cur, src.st_pos + (st_done + st_i) * 2));
        }
        st_done = st_run;
        continue;
      }
      const std::uint16_t ku2_unit{u2_at(src.sp_cur, src.st_pos + st_done * 2)};
      if (ku2_unit >= 0xD800 && ku2_unit <= 0xDFFF) {
        break;
      }
      core::utf8_push(str_out, ku2_unit);
      st_done += 1;
    }
    src.st_pos += st_done * 2;
    u4_left -= static_cast<std::uint32_t>(st_done);
    if (st_done == kst_units) {
      continue;
    }
    const auto o_hi{src_get_u2(src)};
    if (!o_hi) {
      break;
    }
    const std::uint16_t ku2_hi{*o_hi};
    if (ku2_hi >= 0xDC00 && ku2_hi <= 0xDFFF) {
      core::utf8_push(str_out, 0xFFFD);
      u4_left -= 1;
      continue;
    }
    if (u4_left < 2) {
      core::utf8_push(str_out, 0xFFFD);
      u4_left -= 1;
      continue;
    }
    const auto o_lo{src_get_u2(src)};
    if (!o_lo) {
      break;
    }
    const std::uint16_t ku2_lo{*o_lo};
    if (ku2_lo >= 0xDC00 && ku2_lo <= 0xDFFF) {
      core::utf8_push(str_out,
                      0x10000 + ((static_cast<std::uint32_t>(ku2_hi - 0xD800)
                                     << 10) |
                                 (ku2_lo - 0xDC00)));
    } else {
      core::utf8_push(str_out, 0xFFFD);
      core::utf8_push(str_out,
                      ku2_lo < 0xD800 || ku2_lo > 0xDFFF ? ku2_lo : 0xFFFD);
    }
    u4_left -= 2;
  }
  src.b_chars = false;
  src_skip(src, static_cast<std::uint64_t>(ku2_runs) * 4);
  src_skip(src, ku4_ext);
  return str_out;
}

auto read_xl_string(StrSource& src, std::uint16_t u2_cch,
                    std::uint8_t u1_flags) -> std::string {
  const Tick tick{xlsprof::g_prof.u8_sst_decode};
  return read_xl_string_impl(src, u2_cch, u1_flags);
}

[[nodiscard]] auto rk_to_double(std::uint32_t u4_rk) -> double {
  double fp8_out{0.0};
  if ((u4_rk & 0x02) != 0) {
    fp8_out = static_cast<double>(
        static_cast<std::int32_t>(u4_rk) >> 2);
  } else {
    const std::uint64_t ku8_bits{
        static_cast<std::uint64_t>(u4_rk & 0xFFFFFFFC) << 32};
    fp8_out = std::bit_cast<double>(ku8_bits);
  }
  if ((u4_rk & 0x01) != 0) {
    fp8_out /= 100.0;
  }
  return fp8_out;
}

[[nodiscard]] auto is_cell_record(Record e_id) -> bool {
  switch (e_id) {
    case Record::kFormula:
    case Record::kFormulaAlt:
    case Record::kNumber:
    case Record::kRk:
    case Record::kMulRk:
    case Record::kMulBlank:
    case Record::kLabel:
    case Record::kLabelSst:
    case Record::kBlank:
    case Record::kBoolErr:
    case Record::kRString:
      return true;
    default:
      return false;
  }
}

[[nodiscard]] auto is_font_record(Record e_id) -> bool {
  switch (e_id) {
    case Record::kFont:
    case Record::kFontAlt:
      return true;
    default:
      return false;
  }
}

auto parse_globals(Workbook& wb, OpenMode e_mode) -> core::Result<void> {
  const std::span<const std::byte> sp_stream{wb.vec_stream};
  RecCursor cur_head{.sp_stream = sp_stream, .st_pos = 0, .b_bad = false};
  const auto o_bof{rec_next(cur_head)};
  if (!o_bof || o_bof->e_id != Record::kBof) {
    return core::fail(core::ErrorCode::kParse, "workbook globals bof missing");
  }
  if (o_bof->sp_body.size() < 4 || u2_at(o_bof->sp_body, 2) != 0x0005) {
    return core::fail(core::ErrorCode::kParse,
                      "not a workbook globals bof");
  }

  RecCursor cur_cp{.sp_stream = sp_stream, .st_pos = 0, .b_bad = false};
  while (true) {
    const auto o_rec{rec_next(cur_cp)};
    if (!o_rec || o_rec->e_id == Record::kEof) {
      break;
    }
    if (o_rec->e_id == Record::kCodepage && o_rec->sp_body.size() >= 2) {
      wb.u2_codepage = u2_at(o_rec->sp_body, 0);
    }
  }
  if (cur_cp.b_bad) {
    return core::fail(core::ErrorCode::kParse, "record body truncated");
  }

  const bool b_skip_fonts{e_mode == OpenMode::eFastRead};
  RecCursor cur{.sp_stream = sp_stream, .st_pos = 0, .b_bad = false};
  while (true) {
    const auto o_rec{rec_next(cur)};
    if (!o_rec || o_rec->e_id == Record::kEof) {
      break;
    }
    const Record e_id{o_rec->e_id};
    const std::span<const std::byte> sp{o_rec->sp_body};
    if (b_skip_fonts && is_font_record(e_id)) {
      continue;
    }
    switch (e_id) {
      case Record::kBof: {
        if (sp.size() >= 4) {
          const std::uint16_t ku2_ver{u2_at(sp, 0)};
          wb.b_biff5 = ku2_ver < 0x0600;
        }
        break;
      }
      case Record::kFilePass:
        break;
      case Record::kCodepage:
        break;
      case Record::kDateMode:
        if (sp.size() >= 2) {
          wb.b_1904 = u2_at(sp, 0) != 0;
        }
        break;
      case Record::kWindow1:
        if (sp.size() >= 12) {
          wb.u2_active_sheet = u2_at(sp, 10);
        }
        break;
      case Record::kBoundsheet: {
        if (sp.size() < 7) {
          break;
        }
        SheetInfo sheet;
        sheet.u4_filepos = u4_at(sp, 0);
        sheet.u1_visibility = u1_at(sp, 4);
        sheet.u1_type = u1_at(sp, 5);
        if (wb.b_biff5) {
          const std::uint8_t ku1_cch{u1_at(sp, 6)};
          if (sp.size() >= 7 + std::size_t{ku1_cch}) {
            sheet.str_name = core::decode_8bit_span(
                sp.subspan(7, ku1_cch), wb.u2_codepage);
          }
        } else {
          if (sp.size() < 8) {
            break;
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
        wb.vec_sheets.push_back(std::move(sheet));
        break;
      }
      case Record::kSst: {
        if (sp.size() < 8) {
          break;
        }
        const std::uint32_t ku4_unique{u4_at(sp, 4)};
        StrSource src{.sp_stream = sp_stream,
                      .st_next = cur.st_pos,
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
          wb.vec_sst.push_back(read_xl_string(src, ku2_cch, *o_flags));
        }
        if (src.b_bad) {
          return core::fail(core::ErrorCode::kParse, "sst body truncated");
        }
        cur.st_pos = src.st_next;
        break;
      }
      case Record::kFont:
      case Record::kFontAlt: {
        if (sp.size() < 15) {
          break;
        }
        FontInfo font;
        font.u2_height = u2_at(sp, 0);
        font.u2_attr = u2_at(sp, 2);
        font.u2_color = u2_at(sp, 4);
        font.u2_bold = u2_at(sp, 6);
        if (sp.size() >= 14) {
          font.u2_escapement = u2_at(sp, 8);
          font.u1_underline = u1_at(sp, 10);
          font.u1_family = u1_at(sp, 11);
          font.u1_charset = u1_at(sp, 12);
        }
        if (wb.b_biff5) {
          const std::uint8_t ku1_cch{u1_at(sp, 14)};
          if (sp.size() >= 15 + std::size_t{ku1_cch}) {
            font.str_name = core::decode_8bit_span(
                sp.subspan(15, ku1_cch), wb.u2_codepage);
          }
        } else {
          if (sp.size() < 16) {
            break;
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
        wb.vec_fonts.push_back(std::move(font));
        break;
      }
      case Record::kFormat: {
        if (sp.size() < 3) {
          break;
        }
        FormatInfo format;
        format.u2_index = u2_at(sp, 0);
        if (wb.b_biff5) {
          const std::uint8_t ku1_cch{u1_at(sp, 2)};
          if (sp.size() >= 3 + std::size_t{ku1_cch}) {
            format.str_value = core::decode_8bit_span(
                sp.subspan(3, ku1_cch), wb.u2_codepage);
          }
        } else {
          if (sp.size() < 4) {
            break;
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
        wb.vec_formats.push_back(std::move(format));
        break;
      }
      case Record::kXf: {
        if (sp.size() < 4) {
          break;
        }
        XfInfo xf;
        xf.u2_font = u2_at(sp, 0);
        xf.u2_format = u2_at(sp, 2);
        wb.vec_xfs.push_back(xf);
        break;
      }
      default:
        break;
    }
  }
  if (cur.b_bad) {
    return core::fail(core::ErrorCode::kParse, "record body truncated");
  }
  return {};
}

[[nodiscard]] auto load_workbook(OleFile&& ole, OpenMode e_mode,
                                 std::optional<std::u16string> str16_pw)
    -> core::Result<Workbook> {
  auto res_stream{ole_read_workbook_stream(ole)};
  if (!res_stream) {
    return std::unexpected{res_stream.error()};
  }
  Workbook wb;
  wb.vec_stream = std::move(*res_stream);
  ole.vec_data.clear();
  ole.vec_data.shrink_to_fit();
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
    -> core::Result<Workbook> {
  return open_workbook_file(pth_file, OpenMode::eFull);
}

auto open_workbook_buffer(std::span<const std::byte> sp_data)
    -> core::Result<Workbook> {
  return open_workbook_buffer(sp_data, OpenMode::eFull);
}

auto open_workbook_owned(std::vector<std::byte> vec_data)
    -> core::Result<Workbook> {
  return open_workbook_owned(std::move(vec_data), OpenMode::eFull);
}

auto open_workbook_file(const std::filesystem::path& pth_file, OpenMode e_mode)
    -> core::Result<Workbook> {
  return open_workbook_file(pth_file, e_mode, {});
}

auto open_workbook_buffer(std::span<const std::byte> sp_data, OpenMode e_mode)
    -> core::Result<Workbook> {
  return open_workbook_buffer(sp_data, e_mode, {});
}

auto open_workbook_owned(std::vector<std::byte> vec_data, OpenMode e_mode)
    -> core::Result<Workbook> {
  return open_workbook_owned(std::move(vec_data), e_mode, {});
}

auto open_workbook_file(const std::filesystem::path& pth_file,
                        std::string_view str_password) -> core::Result<Workbook> {
  return open_workbook_file(pth_file, OpenMode::eFull, str_password);
}

auto open_workbook_buffer(std::span<const std::byte> sp_data,
                          std::string_view str_password)
    -> core::Result<Workbook> {
  return open_workbook_buffer(sp_data, OpenMode::eFull, str_password);
}

auto open_workbook_owned(std::vector<std::byte> vec_data,
                         std::string_view str_password)
    -> core::Result<Workbook> {
  return open_workbook_owned(std::move(vec_data), OpenMode::eFull,
                             str_password);
}

auto open_workbook_file(const std::filesystem::path& pth_file, OpenMode e_mode,
                        std::string_view str_password)
    -> core::Result<Workbook> {
  auto res_data{core::read_file_bytes(pth_file)};
  if (!res_data) {
    return std::unexpected{res_data.error()};
  }
  auto res_ole{open_ole_owned(std::move(*res_data))};
  if (!res_ole) {
    return std::unexpected{res_ole.error()};
  }
  return load_workbook(std::move(*res_ole), e_mode,
                       str_password.empty()
                           ? std::optional<std::u16string>{}
                           : std::optional<std::u16string>{
                                 core::encode_utf16(str_password)});
}

auto open_workbook_buffer(std::span<const std::byte> sp_data, OpenMode e_mode,
                          std::string_view str_password)
    -> core::Result<Workbook> {
  auto res_ole{open_ole_buffer(sp_data)};
  if (!res_ole) {
    return std::unexpected{res_ole.error()};
  }
  return load_workbook(std::move(*res_ole), e_mode,
                       str_password.empty()
                           ? std::optional<std::u16string>{}
                           : std::optional<std::u16string>{
                                 core::encode_utf16(str_password)});
}

auto open_workbook_owned(std::vector<std::byte> vec_data, OpenMode e_mode,
                         std::string_view str_password)
    -> core::Result<Workbook> {
  auto res_ole{open_ole_owned(std::move(vec_data))};
  if (!res_ole) {
    return std::unexpected{res_ole.error()};
  }
  return load_workbook(std::move(*res_ole), e_mode,
                       str_password.empty()
                           ? std::optional<std::u16string>{}
                           : std::optional<std::u16string>{
                                 core::encode_utf16(str_password)});
}

auto parse_worksheet(const Workbook& wb, std::size_t st_idx)
    -> core::Result<Worksheet> {
  if (st_idx >= wb.vec_sheets.size()) {
    return core::fail(core::ErrorCode::kParse, "worksheet index out of range");
  }
  if (wb.b_xlsx) {
    return xlsx::parse_xlsx_worksheet(wb, st_idx);
  }
  if (wb.vec_sheets[st_idx].u1_type != 0) {
    return core::fail(core::ErrorCode::kParse, "not a worksheet substream");
  }
  const std::uint32_t ku4_pos{wb.vec_sheets[st_idx].u4_filepos};
  if (ku4_pos >= wb.vec_stream.size()) {
    return core::fail(core::ErrorCode::kParse, "worksheet offset out of range");
  }
  const std::span<const std::byte> sp_stream{wb.vec_stream};
  RecCursor cur{.sp_stream = sp_stream, .st_pos = ku4_pos, .b_bad = false};
  const auto o_bof{rec_next(cur)};
  if (!o_bof || o_bof->e_id != Record::kBof) {
    return core::fail(core::ErrorCode::kParse, "worksheet bof missing");
  }
  if (o_bof->sp_body.size() < 4 ||
      u2_at(o_bof->sp_body, 2) != 0x0010) {
    return core::fail(core::ErrorCode::kParse, "not a worksheet bof");
  }

  std::uint16_t ku2_maxrow{0};
  std::uint32_t ku4_maxcol{0};

  Worksheet ws;
  struct PendCell {
    std::uint32_t u4_col{0};
    bool b_span{false};
    Cell cell_value{};
  };
  std::unordered_map<std::uint32_t, std::vector<PendCell>> map_pend;
  const auto fn_pend_add{
      [&](std::uint32_t ku4_row, std::uint32_t ku4_col,
          bool b_span) -> Cell* {
        const Tick tick_pa{xlsprof::g_prof.u8_pend};
        PendCell& pend{map_pend[ku4_row].emplace_back()};
        pend.u4_col = ku4_col;
        pend.b_span = b_span;
        pend.cell_value.u4_row = ku4_row;
        pend.cell_value.u4_col = ku4_col;
        return &pend.cell_value;
      }};
  const auto fn_store{
      [&](std::uint32_t ku4_row, std::uint32_t ku4_col,
          bool b_span) -> Cell* {
        if (ku4_row > ku2_maxrow || ku4_col > ku4_maxcol) {
          return nullptr;
        }
        if (ku4_row >= ws.vec_rows.size()) {
          ws.vec_rows.resize(ku4_row + 1);
        }
        if (map_pend.find(ku4_row) != map_pend.end()) {
          return fn_pend_add(ku4_row, ku4_col, b_span);
        }
        std::vector<Cell>& vec_cells{ws.vec_rows[ku4_row].vec_cells};
        if (vec_cells.empty() || vec_cells.back().u4_col < ku4_col) {
          Cell& cell{vec_cells.emplace_back()};
          cell.u4_row = ku4_row;
          cell.u4_col = ku4_col;
          return &cell;
        }
        const auto it_find{std::lower_bound(
            vec_cells.begin(), vec_cells.end(), ku4_col,
            [](const Cell& cell, std::uint32_t ku4_key) {
              return cell.u4_col < ku4_key;
            })};
        if (it_find != vec_cells.end() && it_find->u4_col == ku4_col) {
          return &*it_find;
        }
        return fn_pend_add(ku4_row, ku4_col, b_span);
      }};

  const auto fn_find{[&](std::uint32_t ku4_row, std::uint32_t ku4_col) -> Cell* {
    const auto it_pend{map_pend.find(ku4_row)};
    if (it_pend != map_pend.end()) {
      Cell* p_last{nullptr};
      for (PendCell& pend : it_pend->second) {
        if (pend.u4_col == ku4_col && !pend.b_span) {
          p_last = &pend.cell_value;
        }
      }
      if (p_last != nullptr) {
        return p_last;
      }
    }
    if (ku4_row >= ws.vec_rows.size()) {
      return nullptr;
    }
    std::vector<Cell>& vec_cells{ws.vec_rows[ku4_row].vec_cells};
    const auto it_find{std::lower_bound(
        vec_cells.begin(), vec_cells.end(), ku4_col,
        [](const Cell& cell, std::uint32_t ku4_key) {
          return cell.u4_col < ku4_key;
        })};
    if (it_find != vec_cells.end() && it_find->u4_col == ku4_col) {
      return &*it_find;
    }
    return nullptr;
  }};

  const auto fn_reset{[](Cell& cell) -> void {
    cell.opt_str.reset();
    cell.opt_formula.reset();
    cell.u4_sst = kU4SstNone;
    cell.fp8_value = 0.0;
    cell.b_bool = false;
    cell.b_err = false;
  }};

  bool b_pending_string{false};
  std::uint16_t ku2_pending_row{0};
  std::uint16_t ku2_pending_col{0};

  struct SharedPend {
    std::uint32_t u4_row{0};
    std::uint32_t u4_col{0};
    std::uint32_t u4_base_row{0};
    std::uint32_t u4_base_col{0};
  };
  struct SharedDef {
    std::string str_template{};
    std::vector<std::byte> vec_rgce{};
    std::vector<std::byte> vec_tail{};
    bool b_shift{false};
  };
  std::vector<SharedPend> vec_shared_pend;
  std::unordered_map<std::uint32_t, SharedDef> map_shared;
  const auto fn_shared_key{[](std::uint32_t u4_row, std::uint32_t u4_col) {
    return (static_cast<std::uint32_t>(u4_row) << 16) | u4_col;
  }};

  while (true) {
    const auto o_rec{rec_next(cur)};
    if (!o_rec || o_rec->e_id == Record::kEof) {
      break;
    }
    const Record e_id{o_rec->e_id};
    const std::span<const std::byte> sp{o_rec->sp_body};
    if (e_id == Record::kRow) {
      if (sp.size() >= 2) {
        ku2_maxrow = std::max(ku2_maxrow, u2_at(sp, 0));
        ws.b_empty = false;
      }
      continue;
    }
    if (is_cell_record(e_id) && sp.size() >= 4) {
      ws.b_empty = false;
      b_pending_string = false;
      ku2_maxrow = std::max(ku2_maxrow, u2_at(sp, 0));
      if (e_id == Record::kMulRk || e_id == Record::kMulBlank) {
        if (sp.size() >= 6) {
          ku4_maxcol = std::max(ku4_maxcol, static_cast<std::uint32_t>(u2_at(sp, sp.size() - 2)));
        }
      } else {
        ku4_maxcol = std::max(ku4_maxcol, static_cast<std::uint32_t>(u2_at(sp, 2)));
      }
    }
    switch (e_id) {
      case Record::kNumber: {
        if (sp.size() < 14) {
          break;
        }
        if (Cell* p{fn_store(u2_at(sp, 0), u2_at(sp, 2), false)}) {
          fn_reset(*p);
          p->e_id = Record::kNumber;
          p->u2_xf = u2_at(sp, 4);
          p->fp8_value = f8_at(sp, 6);
        }
        break;
      }
      case Record::kRk: {
        if (sp.size() < 10) {
          break;
        }
        if (Cell* p{fn_store(u2_at(sp, 0), u2_at(sp, 2), false)}) {
          fn_reset(*p);
          p->e_id = Record::kRk;
          p->u2_xf = u2_at(sp, 4);
          p->fp8_value = rk_to_double(u4_at(sp, 6));
        }
        break;
      }
      case Record::kMulRk: {
        if (sp.size() < 6) {
          break;
        }
        const std::uint32_t ku4_row{u2_at(sp, 0)};
        const std::uint32_t ku4_first{u2_at(sp, 2)};
        const std::uint32_t ku4_last{u2_at(sp, sp.size() - 2)};
        for (std::uint32_t u4_c{ku4_first}; u4_c <= ku4_last; ++u4_c) {
          const std::size_t kst_off{4 + std::size_t{u4_c - ku4_first} * 6};
          if (kst_off + 6 > sp.size() - 2) {
            break;
          }
          if (Cell* p{fn_store(ku4_row, static_cast<std::uint16_t>(u4_c), false)}) {
            fn_reset(*p);
            p->e_id = Record::kRk;
            p->u2_xf = u2_at(sp, kst_off);
            p->fp8_value = rk_to_double(u4_at(sp, kst_off + 2));
          }
        }
        break;
      }
      case Record::kMulBlank: {
        if (sp.size() < 6) {
          break;
        }
        const std::uint32_t ku4_row{u2_at(sp, 0)};
        const std::uint32_t ku4_first{u2_at(sp, 2)};
        const std::uint32_t ku4_last{u2_at(sp, sp.size() - 2)};
        for (std::uint32_t u4_c{ku4_first}; u4_c <= ku4_last; ++u4_c) {
          const std::size_t kst_off{4 + std::size_t{u4_c - ku4_first} * 2};
          if (kst_off + 2 > sp.size() - 2) {
            break;
          }
          if (Cell* p{fn_store(ku4_row, static_cast<std::uint16_t>(u4_c), false)}) {
            fn_reset(*p);
            p->e_id = Record::kBlank;
            p->u2_xf = u2_at(sp, kst_off);
          }
        }
        break;
      }
      case Record::kBlank: {
        if (sp.size() < 6) {
          break;
        }
        if (Cell* p{fn_store(u2_at(sp, 0), u2_at(sp, 2), false)}) {
          fn_reset(*p);
          p->e_id = Record::kBlank;
          p->u2_xf = u2_at(sp, 4);
        }
        break;
      }
      case Record::kLabelSst: {
        if (sp.size() < 10) {
          break;
        }
        const std::uint32_t ku4_idx{u4_at(sp, 6)};
        if (Cell* p{fn_store(u2_at(sp, 0), u2_at(sp, 2), false)}) {
          fn_reset(*p);
          p->e_id = Record::kLabelSst;
          p->u2_xf = u2_at(sp, 4);
          p->u4_sst = ku4_idx;
        }
        break;
      }
      case Record::kLabel:
      case Record::kRString: {
        if (sp.size() < 8) {
          break;
        }
        if (Cell* p{fn_store(u2_at(sp, 0), u2_at(sp, 2), false)}) {
          fn_reset(*p);
          p->e_id = Record::kLabel;
          p->u2_xf = u2_at(sp, 4);
          const std::uint16_t ku2_cch{u2_at(sp, 6)};
          if (wb.b_biff5) {
            if (sp.size() >= 8 + std::size_t{ku2_cch}) {
              p->opt_str = core::decode_8bit_span(
                  sp.subspan(8, ku2_cch), wb.u2_codepage);
            } else {
              StrSource src{.sp_stream = sp_stream,
                            .st_next = cur.st_pos,
                            .sp_cur = sp,
                            .st_pos = 8,
                            .b_unicode = false,
                            .b_bad = false,
                            .b_chars = false};
              std::string str_out;
              std::uint32_t u4_left{ku2_cch};
              while (u4_left > 0 && !src.b_bad) {
                const auto o_ch{src_get_u8(src)};
                if (!o_ch) {
                  break;
                }
                core::ansi_push(str_out, *o_ch, wb.u2_codepage);
                u4_left -= 1;
              }
              if (!src.b_bad && u4_left == 0) {
                p->opt_str = std::move(str_out);
                cur.st_pos = src.st_next;
              }
            }
          } else if (sp.size() < 9) {
            if (ku2_cch == 0) {
              p->opt_str = std::string{};
            }
          } else {
            const std::uint8_t ku1_flags{u1_at(sp, 8)};
            const std::size_t kst_chars{
                (ku1_flags & 0x01) != 0
                    ? std::size_t{ku2_cch} * 2
                    : std::size_t{ku2_cch}};
            if (sp.size() >= 9 + kst_chars) {
              p->opt_str =
                  (ku1_flags & 0x01) != 0
                      ? core::decode_utf16_span(
                            sp.subspan(9, kst_chars))
                      : core::decode_latin1_span(
                            sp.subspan(9, kst_chars));
            } else {
              StrSource src{.sp_stream = sp_stream,
                            .st_next = cur.st_pos,
                            .sp_cur = sp,
                            .st_pos = 9,
                            .b_unicode = (ku1_flags & 0x01) != 0,
                            .b_bad = false,
                            .b_chars = true};
              const std::string str_out{
                  read_xl_string(src, ku2_cch,
                                 static_cast<std::uint8_t>(ku1_flags & 0x01))};
              if (!src.b_bad) {
                p->opt_str = str_out;
                cur.st_pos = src.st_next;
              }
            }
          }
        }
        break;
      }
      case Record::kBoolErr: {
        if (sp.size() < 8) {
          break;
        }
        if (Cell* p{fn_store(u2_at(sp, 0), u2_at(sp, 2), false)}) {
          fn_reset(*p);
          p->e_id = Record::kBoolErr;
          p->u2_xf = u2_at(sp, 4);
          p->b_err = u1_at(sp, 7) != 0;
          if (p->b_err) {
            p->u1_errcode = u1_at(sp, 6);
          } else {
            p->b_bool = true;
            p->fp8_value = u1_at(sp, 6) != 0 ? 1.0 : 0.0;
          }
        }
        break;
      }
      case Record::kFormula:
      case Record::kFormulaAlt: {
        if (sp.size() < 16) {
          break;
        }
        const std::uint32_t ku4_row{u2_at(sp, 0)};
        const std::uint32_t ku4_col{u2_at(sp, 2)};
        if (Cell* p{fn_store(ku4_row, ku4_col, false)}) {
          fn_reset(*p);
          if (!vec_shared_pend.empty()) {
            std::erase_if(vec_shared_pend,
                          [&](const SharedPend& pend) {
                            return pend.u4_row == ku4_row &&
                                   pend.u4_col == ku4_col;
                          });
          }
          p->e_id = Record::kFormula;
          p->u2_xf = u2_at(sp, 4);
          if (u2_at(sp, 12) == 0xFFFF) {
            const std::uint8_t ku1_kind{u1_at(sp, 6)};
            if (ku1_kind == 0) {
              p->opt_str = std::string{};
              b_pending_string = true;
              ku2_pending_row = ku4_row;
              ku2_pending_col = ku4_col;
            } else if (ku1_kind == 1) {
              p->b_bool = true;
              p->fp8_value = (u1_at(sp, 7) & 0x01) != 0 ? 1.0 : 0.0;
            } else {
              p->b_err = true;
              p->u1_errcode = u1_at(sp, 7);
            }
          } else {
            p->fp8_value = f8_at(sp, 6);
          }
          const std::uint32_t ku4_cce{
              sp.size() >= 22 ? static_cast<std::uint32_t>(u2_at(sp, 20))
                              : 0U};
          if (ku4_cce > 0 && sp.size() >= 22) {
            std::optional<SpliceRgce> o_splice{};
            std::span<const std::byte> sp_rgce{};
            std::span<const std::byte> sp_arr{};
            if (sp.size() - 22 >= ku4_cce) {
              sp_rgce = sp.subspan(22, ku4_cce);
              sp_arr = sp.subspan(22 + std::size_t{ku4_cce});
            } else {
              o_splice = fn_splice_rgce(cur, sp_stream, sp, 22, ku4_cce);
              if (!o_splice) {
                break;
              }
              sp_rgce = o_splice->vec_rgce;
              sp_arr = o_splice->sp_tail;
              cur.st_pos = o_splice->st_next;
            }
            const auto o_dec{formula::decode_rpn(
                sp_rgce, ku4_row, ku4_col, wb.b_biff5, sp_arr,
                wb.u2_codepage)};
            if (o_dec) {
              if (o_dec->b_shared) {
                vec_shared_pend.push_back(SharedPend{
                    ku4_row, ku4_col, o_dec->u4_base_row,
                    o_dec->u4_base_col});
              } else {
                p->opt_formula = std::move(o_dec->str_formula);
              }
            }
          }
        }
        break;
      }
      case Record::kSharedFmla: {
        if (sp.size() >= 10) {
          const std::uint16_t ku2_r1{u2_at(sp, 0)};
          const std::uint16_t ku2_c1{u1_at(sp, 4)};
          const std::uint32_t ku4_cce{u2_at(sp, 8)};
          if (ku4_cce > 0) {
            std::optional<SpliceRgce> o_splice{};
            std::span<const std::byte> sp_rgce{};
            std::span<const std::byte> sp_arr{};
            if (10 + std::size_t{ku4_cce} <= sp.size()) {
              sp_rgce = sp.subspan(10, ku4_cce);
              sp_arr = sp.subspan(10 + std::size_t{ku4_cce});
            } else {
              o_splice = fn_splice_rgce(cur, sp_stream, sp, 10, ku4_cce);
              if (o_splice) {
                sp_rgce = o_splice->vec_rgce;
                sp_arr = o_splice->sp_tail;
                cur.st_pos = o_splice->st_next;
              }
            }
            if (!sp_rgce.empty()) {
              const auto o_dec{formula::decode_rpn(
                  sp_rgce, ku2_r1, ku2_c1, wb.b_biff5, sp_arr,
                  wb.u2_codepage)};
              if (o_dec && !o_dec->str_formula.empty()) {
                SharedDef def;
                def.b_shift = true;
                def.str_template = std::move(o_dec->str_formula);
                def.vec_rgce.assign(sp_rgce.begin(), sp_rgce.end());
                def.vec_tail.assign(sp_arr.begin(), sp_arr.end());
                map_shared[fn_shared_key(ku2_r1, ku2_c1)] = std::move(def);
              }
            }
          }
        }
        break;
      }
      case Record::kArray: {
        if (sp.size() >= 14) {
          const std::uint16_t ku2_r1{u2_at(sp, 0)};
          const std::uint16_t ku2_c1{u1_at(sp, 4)};
          const std::uint32_t ku4_cce{u2_at(sp, 12)};
          if (ku4_cce > 0) {
            std::optional<SpliceRgce> o_splice{};
            std::span<const std::byte> sp_rgce{};
            std::span<const std::byte> sp_arr{};
            if (14 + std::size_t{ku4_cce} <= sp.size()) {
              sp_rgce = sp.subspan(14, ku4_cce);
              sp_arr = sp.subspan(14 + std::size_t{ku4_cce});
            } else {
              o_splice = fn_splice_rgce(cur, sp_stream, sp, 14, ku4_cce);
              if (o_splice) {
                sp_rgce = o_splice->vec_rgce;
                sp_arr = o_splice->sp_tail;
                cur.st_pos = o_splice->st_next;
              }
            }
            if (!sp_rgce.empty()) {
              const auto o_dec{formula::decode_rpn(
                  sp_rgce, ku2_r1, ku2_c1, wb.b_biff5, sp_arr,
                  wb.u2_codepage)};
              if (o_dec && !o_dec->str_formula.empty()) {
                SharedDef def;
                def.b_shift = false;
                def.str_template = std::move(o_dec->str_formula);
                def.vec_rgce.assign(sp_rgce.begin(), sp_rgce.end());
                def.vec_tail.assign(sp_arr.begin(), sp_arr.end());
                map_shared[fn_shared_key(ku2_r1, ku2_c1)] = std::move(def);
              }
            }
          }
        }
        break;
      }
      case Record::kString: {
        if (b_pending_string && sp.size() >= 2) {
          const std::uint16_t ku2_cch{u2_at(sp, 0)};
          Cell* p_str{fn_find(ku2_pending_row, ku2_pending_col)};
          if (p_str != nullptr) {
            if (wb.b_biff5) {
              if (sp.size() >= 2 + std::size_t{ku2_cch}) {
                p_str->opt_str = core::decode_8bit_span(
                    sp.subspan(2, ku2_cch), wb.u2_codepage);
              } else {
                StrSource src{.sp_stream = sp_stream,
                              .st_next = cur.st_pos,
                              .sp_cur = sp,
                              .st_pos = 2,
                              .b_unicode = false,
                              .b_bad = false,
                              .b_chars = false};
                std::string str_out;
                std::uint32_t u4_left{ku2_cch};
                while (u4_left > 0 && !src.b_bad) {
                  const auto o_ch{src_get_u8(src)};
                  if (!o_ch) {
                    break;
                  }
                  core::ansi_push(str_out, *o_ch, wb.u2_codepage);
                  u4_left -= 1;
                }
                if (!src.b_bad && u4_left == 0) {
                  p_str->opt_str = std::move(str_out);
                  cur.st_pos = src.st_next;
                }
              }
            } else if (sp.size() < 3) {
              if (ku2_cch == 0) {
                p_str->opt_str = std::string{};
              }
            } else {
              const std::uint8_t ku1_flags{u1_at(sp, 2)};
              const std::size_t kst_chars{
                  (ku1_flags & 0x01) != 0
                      ? std::size_t{ku2_cch} * 2
                      : std::size_t{ku2_cch}};
              if (sp.size() >= 3 + kst_chars) {
                p_str->opt_str =
                    (ku1_flags & 0x01) != 0
                        ? core::decode_utf16_span(
                              sp.subspan(3, kst_chars))
                        : core::decode_latin1_span(
                              sp.subspan(3, kst_chars));
              } else {
                StrSource src{.sp_stream = sp_stream,
                              .st_next = cur.st_pos,
                              .sp_cur = sp,
                              .st_pos = 3,
                              .b_unicode = (ku1_flags & 0x01) != 0,
                              .b_bad = false,
                              .b_chars = true};
                const std::string str_out{read_xl_string(
                    src, ku2_cch,
                    static_cast<std::uint8_t>(ku1_flags & 0x01))};
                if (!src.b_bad) {
                  p_str->opt_str = str_out;
                  cur.st_pos = src.st_next;
                }
              }
            }
          }
        }
        b_pending_string = false;
        break;
      }
      case Record::kDefColWidth: {
        if (sp.size() >= 2) {
          ws.u2_defcolwidth = u2_at(sp, 0);
        }
        break;
      }
      case Record::kColInfo: {
        if (sp.size() >= 12) {
          ws.vec_colinfo.push_back(ColInfoRec{u2_at(sp, 0), u2_at(sp, 2),
                                              u2_at(sp, 4), u2_at(sp, 6),
                                              u2_at(sp, 8)});
        }
        break;
      }
      case Record::kMergedCells: {
        if (sp.size() < 2) {
          break;
        }
        const std::uint16_t ku2_count{u2_at(sp, 0)};
        for (std::uint32_t u4_n{0}; u4_n < ku2_count; ++u4_n) {
          const std::size_t kst_off{2 + std::size_t{u4_n} * 8};
          if (kst_off + 8 > sp.size()) {
            break;
          }
          const std::uint16_t ku2_r1{u2_at(sp, kst_off)};
          const std::uint16_t ku2_r2{u2_at(sp, kst_off + 2)};
          const std::uint16_t ku2_c1{u2_at(sp, kst_off + 4)};
          const std::uint16_t ku2_c2{u2_at(sp, kst_off + 6)};
          if (ku2_r2 < ku2_r1 || ku2_c2 < ku2_c1) {
            continue;
          }
          ku2_maxrow = std::max(ku2_maxrow, ku2_r2);
          ku4_maxcol = std::max(ku4_maxcol, static_cast<std::uint32_t>(ku2_c2));
          ws.b_empty = false;
          ws.vec_merges.push_back(MergeRange{ku2_r1, ku2_r2, ku2_c1, ku2_c2});
          if (Cell* p{fn_store(ku2_r1, ku2_c1, true)}) {
            p->u4_rowspan = ku2_r2 - ku2_r1 + 1;
            p->u4_colspan = ku2_c2 - ku2_c1 + 1;
          }
        }
        break;
      }
      default:
        break;
    }
  }
  if (cur.b_bad) {
    return core::fail(core::ErrorCode::kParse, "record body truncated");
  }

  for (auto& [u4_row_key, vec_pend] : map_pend) {
    const Tick tick_g{xlsprof::g_prof.u8_grid};
    std::stable_sort(vec_pend.begin(), vec_pend.end(),
                     [](const PendCell& p_a, const PendCell& p_b) {
                       return p_a.u4_col < p_b.u4_col;
                     });
    std::vector<Cell>& vec_main{ws.vec_rows[u4_row_key].vec_cells};
    std::vector<Cell> vec_out;
    vec_out.reserve(vec_main.size() + vec_pend.size());
    std::size_t st_m{0};
    std::size_t st_p{0};
    while (st_p < vec_pend.size()) {
      const std::uint32_t ku4_col{vec_pend[st_p].u4_col};
      std::size_t st_run_end{st_p};
      while (st_run_end < vec_pend.size() &&
             vec_pend[st_run_end].u4_col == ku4_col) {
        ++st_run_end;
      }
      while (st_m < vec_main.size() && vec_main[st_m].u4_col < ku4_col) {
        vec_out.push_back(vec_main[st_m]);
        ++st_m;
      }
      const Cell* p_val{nullptr};
      const Cell* p_span{nullptr};
      for (std::size_t st_i{st_p}; st_i < st_run_end; ++st_i) {
        if (vec_pend[st_i].b_span) {
          p_span = &vec_pend[st_i].cell_value;
        } else {
          p_val = &vec_pend[st_i].cell_value;
        }
      }
      const Cell* p_main_same{nullptr};
      if (st_m < vec_main.size() && vec_main[st_m].u4_col == ku4_col) {
        p_main_same = &vec_main[st_m];
        ++st_m;
      }
      Cell cell_out;
      if (p_val != nullptr) {
        cell_out = *p_val;
      } else if (p_main_same != nullptr) {
        cell_out = *p_main_same;
      } else if (p_span != nullptr) {
        cell_out = *p_span;
      }
      if (p_span != nullptr) {
        cell_out.u4_rowspan = p_span->u4_rowspan;
        cell_out.u4_colspan = p_span->u4_colspan;
      } else if (p_val != nullptr && p_main_same != nullptr) {
        cell_out.u4_rowspan = p_main_same->u4_rowspan;
        cell_out.u4_colspan = p_main_same->u4_colspan;
      }
      vec_out.push_back(std::move(cell_out));
      st_p = st_run_end;
    }
    while (st_m < vec_main.size()) {
      vec_out.push_back(vec_main[st_m]);
      ++st_m;
    }
    vec_main = std::move(vec_out);
  }

  for (const SharedPend& pend : vec_shared_pend) {
    const auto it_find{map_shared.find(fn_shared_key(pend.u4_base_row,
                                                     pend.u4_base_col))};
    if (it_find == map_shared.end()) {
      continue;
    }
    if (pend.u4_row >= ws.vec_rows.size()) {
      continue;
    }
    std::vector<Cell>& vec_cells{ws.vec_rows[pend.u4_row].vec_cells};
    const auto it_cell{std::lower_bound(
        vec_cells.begin(), vec_cells.end(), pend.u4_col,
        [](const Cell& cell, std::uint16_t ku2_key) {
          return cell.u4_col < ku2_key;
        })};
    if (it_cell != vec_cells.end() && it_cell->u4_col == pend.u4_col &&
        it_cell->e_id == Record::kFormula) {
      if (it_find->second.b_shift) {
        const auto o_member{formula::decode_rpn_member(
            it_find->second.vec_rgce, pend.u4_row, pend.u4_col,
            pend.u4_base_row, pend.u4_base_col, wb.b_biff5, wb.u2_codepage,
            it_find->second.vec_tail)};
        it_cell->opt_formula =
            o_member && !o_member->str_formula.empty()
                ? std::move(o_member->str_formula)
                : it_find->second.str_template;
      } else {
        it_cell->opt_formula = it_find->second.str_template;
      }
    }
  }

  ws.u4_maxcol = ku4_maxcol;
  if (!ws.b_empty && ws.vec_rows.size() <= ku2_maxrow) {
    ws.vec_rows.resize(static_cast<std::size_t>(ku2_maxrow) + 1);
  }
  for (std::size_t st_r{0}; st_r < ws.vec_rows.size(); ++st_r) {
    ws.vec_rows[st_r].u4_index = static_cast<std::uint32_t>(st_r);
  }
  return ws;
}

auto worksheet_row_count(const Worksheet& ws) -> std::size_t {
  return ws.vec_rows.size();
}

auto worksheet_col_count(const Worksheet& ws) -> std::size_t {
  if (ws.b_empty) {
    return 0;
  }
  return static_cast<std::size_t>(ws.u4_maxcol) + 1;
}

auto cell_text(const Workbook& wb, const Cell& cell) -> CellText {
  if (cell.e_id == Record::kLabelSst) {
    if (cell.u4_sst < wb.vec_sst.size()) {
      return CellText{wb.vec_sst[cell.u4_sst], true};
    }
    return CellText{std::string{}, true};
  }
  if (cell.opt_str) {
    return CellText{*cell.opt_str, true};
  }
  if (cell.b_err) {
    return CellText{"#ERR", false};
  }
  if (cell.b_bool) {
    return CellText{cell.fp8_value != 0.0 ? "true" : "false", false};
  }
  if (cell.e_id == Record::kLabel || cell.e_id == Record::kBlank) {
    return CellText{std::string{}, false};
  }
  std::array<char, 48> arr_buf{};
  const auto res_fmt{
      std::to_chars(arr_buf.data(), arr_buf.data() + arr_buf.size(),
                    cell.fp8_value)};
  if (res_fmt.ec != std::errc{}) {
    return CellText{"#FMT", false};
  }
  return CellText{std::string{arr_buf.data(),
                              static_cast<std::size_t>(res_fmt.ptr
                                                       - arr_buf.data())},
                  false};
}

auto cell_font(const Workbook& wb, const Cell& cell) -> const FontInfo* {
  if (cell.u2_xf >= wb.vec_xfs.size()) {
    return nullptr;
  }
  const std::uint16_t ku2_font{wb.vec_xfs[cell.u2_xf].u2_font};
  if (ku2_font >= wb.vec_fonts.size()) {
    return nullptr;
  }
  return &wb.vec_fonts[ku2_font];
}

}
