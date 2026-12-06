module cppxls.xls;

import std;
import cppxls.core;

namespace cppxls::xls {

namespace {

using core::u1_at;
using core::u2_at;

auto src_advance(StrSource& src) -> void {
  while (src.st_next + kStRecHeader <= src.sp_stream.size()) {
    const std::uint16_t ku2_id{u2_at(src.sp_stream, src.st_next)};
    const std::uint16_t ku2_len{u2_at(src.sp_stream, src.st_next + 2)};
    src.st_next += kStRecHeader;
    if (ku2_id != static_cast<std::uint16_t>(core::Record::kContinue)) {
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

auto read_xl_string(StrSource& src, std::uint16_t u2_cch,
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
      const std::span<const std::byte> ksp_seg{
          src.sp_cur.subspan(src.st_pos, kst_take)};
      std::size_t st_done{0};
      while (st_done < kst_take) {
        std::size_t st_run{st_done};
        while (st_run < kst_take && ksp_seg[st_run] < std::byte{0x80}) {
          ++st_run;
        }
        if (st_run > st_done) {
          str_out.append(
              reinterpret_cast<const char*>(
                  ksp_seg.subspan(st_done, st_run - st_done).data()),
              st_run - st_done);
          st_done = st_run;
        }
        if (st_done < kst_take) [[unlikely]] {
          core::latin1_push(str_out,
                            static_cast<std::uint8_t>(ksp_seg[st_done]));
          st_done += 1;
        }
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

}
