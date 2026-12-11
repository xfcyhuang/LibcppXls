module cppxls.xls;

import std;
import cppxls.core;

namespace cppxls::xls {

namespace {

using core::u1_at;
using core::u2_at;

auto src_advance(StrSource& src_state) -> void {
  while (src_state.st_next + kStRecHeader <= src_state.sp_stream.size()) {
    const std::uint16_t u2_id{u2_at(src_state.sp_stream, src_state.st_next)};
    const std::uint16_t u2_len{
        u2_at(src_state.sp_stream, src_state.st_next + 2)};
    src_state.st_next += kStRecHeader;
    if (u2_id != static_cast<std::uint16_t>(core::Record::kContinue)) {
      src_state.b_bad = true;
      return;
    }
    if (src_state.st_next + u2_len > src_state.sp_stream.size()) {
      src_state.b_bad = true;
      return;
    }
    if (u2_len == 0) {
      continue;
    }
    src_state.sp_cur = src_state.sp_stream.subspan(src_state.st_next, u2_len);
    src_state.st_next += u2_len;
    if (src_state.b_chars) {
      src_state.st_pos = 1;
      src_state.b_unicode = (u1_at(src_state.sp_cur, 0) & 0x01) != 0;
    } else {
      src_state.st_pos = 0;
    }
    return;
  }
  src_state.b_bad = true;
}

auto src_get_u4(StrSource& src_state) -> std::optional<std::uint32_t> {
  const auto opt_lo{src_get_u2(src_state)};
  if (!opt_lo) {
    return std::nullopt;
  }
  const auto opt_hi{src_get_u2(src_state)};
  if (!opt_hi) {
    return std::nullopt;
  }
  return static_cast<std::uint32_t>(*opt_lo) |
         (static_cast<std::uint32_t>(*opt_hi) << 16);
}

auto src_skip(StrSource& src_state, std::uint64_t u8_n) -> void {
  while (u8_n > 0 && !src_state.b_bad) {
    if (!src_get_u8(src_state)) {
      src_state.b_bad = true;
      return;
    }
    u8_n -= 1;
  }
}

}

auto src_get_u8(StrSource& src_state) -> std::optional<std::uint8_t> {
  while (src_state.st_pos >= src_state.sp_cur.size()) {
    src_advance(src_state);
    if (src_state.b_bad) {
      return std::nullopt;
    }
  }
  const std::uint8_t u1_v{u1_at(src_state.sp_cur, src_state.st_pos)};
  src_state.st_pos += 1;
  return u1_v;
}

auto src_get_u2(StrSource& src_state) -> std::optional<std::uint16_t> {
  const auto opt_lo{src_get_u8(src_state)};
  const auto opt_hi{src_get_u8(src_state)};
  if (!opt_lo || !opt_hi) {
    src_state.b_bad = true;
    return std::nullopt;
  }
  return static_cast<std::uint16_t>(static_cast<std::uint16_t>(*opt_lo) |
                                    (static_cast<std::uint16_t>(*opt_hi) << 8));
}

auto read_xl_string(StrSource& src_state, std::uint16_t u2_cch,
                    std::uint8_t u1_flags) -> std::string {
  src_state.b_chars = false;
  const std::uint16_t u2_runs{(u1_flags & 0x08) != 0
                                  ? src_get_u2(src_state).value_or(0)
                                  : std::uint16_t{0}};
  const std::uint32_t u4_ext{(u1_flags & 0x04) != 0
                                 ? src_get_u4(src_state).value_or(0)
                                 : std::uint32_t{0}};
  std::string str_out{};
  str_out.reserve(std::size_t{u2_cch} * 3);
  src_state.b_chars = true;
  std::uint32_t u4_left{u2_cch};
  while (u4_left > 0 && !src_state.b_bad) {
    while (src_state.st_pos >= src_state.sp_cur.size()) {
      src_advance(src_state);
      if (src_state.b_bad) {
        break;
      }
    }
    if (src_state.b_bad) {
      break;
    }
    const std::size_t st_avail{src_state.sp_cur.size() - src_state.st_pos};
    if (!src_state.b_unicode) {
      const std::size_t st_take{
          std::min(st_avail, static_cast<std::size_t>(u4_left))};
      const std::span<const std::byte> sp_seg{
          src_state.sp_cur.subspan(src_state.st_pos, st_take)};
      std::size_t st_done{0};
      while (st_done < st_take) {
        std::size_t st_run{st_done};
        while (st_run < st_take && sp_seg[st_run] < std::byte{0x80}) {
          ++st_run;
        }
        if (st_run > st_done) {
          str_out.append(
              reinterpret_cast<const char*>(
                  sp_seg.subspan(st_done, st_run - st_done).data()),
              st_run - st_done);
          st_done = st_run;
        }
        if (st_done < st_take) [[unlikely]] {
          core::latin1_push(str_out,
                            static_cast<std::uint8_t>(sp_seg[st_done]));
          st_done += 1;
        }
      }
      src_state.st_pos += st_take;
      u4_left -= static_cast<std::uint32_t>(st_take);
      continue;
    }
    const std::size_t st_units{
        std::min(st_avail / 2, static_cast<std::size_t>(u4_left))};
    if (st_units == 0) {
      src_state.st_pos = src_state.sp_cur.size();
      continue;
    }
    std::size_t st_done{0};
    while (st_done < st_units) {
      std::size_t st_run{st_done};
      while (
          st_run < st_units &&
          src_state.sp_cur[src_state.st_pos + st_run * 2 + 1] == std::byte{0} &&
          src_state.sp_cur[src_state.st_pos + st_run * 2] < std::byte{0x80}) {
        ++st_run;
      }
      if (st_run > st_done) {
        const std::size_t st_ascii{st_run - st_done};
        const std::size_t st_old{str_out.size()};
        str_out.resize(st_old + st_ascii);
        for (std::size_t st_i{0}; st_i < st_ascii; ++st_i) {
          str_out[st_old + st_i] = static_cast<char>(
              u2_at(src_state.sp_cur, src_state.st_pos + (st_done + st_i) * 2));
        }
        st_done = st_run;
        continue;
      }
      const std::uint16_t u2_unit{
          u2_at(src_state.sp_cur, src_state.st_pos + st_done * 2)};
      if (u2_unit >= 0xD800 && u2_unit <= 0xDFFF) {
        break;
      }
      core::utf8_push(str_out, u2_unit);
      st_done += 1;
    }
    src_state.st_pos += st_done * 2;
    u4_left -= static_cast<std::uint32_t>(st_done);
    if (st_done == st_units) {
      continue;
    }
    const auto opt_hi{src_get_u2(src_state)};
    if (!opt_hi) {
      break;
    }
    const std::uint16_t u2_hi{*opt_hi};
    if (u2_hi >= 0xDC00 && u2_hi <= 0xDFFF) {
      core::utf8_push(str_out, 0xFFFD);
      u4_left -= 1;
      continue;
    }
    if (u4_left < 2) {
      core::utf8_push(str_out, 0xFFFD);
      u4_left -= 1;
      continue;
    }
    const auto opt_lo{src_get_u2(src_state)};
    if (!opt_lo) {
      break;
    }
    const std::uint16_t u2_lo{*opt_lo};
    if (u2_lo >= 0xDC00 && u2_lo <= 0xDFFF) {
      core::utf8_push(str_out,
                      0x10000 +
                          ((static_cast<std::uint32_t>(u2_hi - 0xD800) << 10) |
                           (u2_lo - 0xDC00)));
    } else {
      core::utf8_push(str_out, 0xFFFD);
      core::utf8_push(str_out,
                      u2_lo < 0xD800 || u2_lo > 0xDFFF ? u2_lo : 0xFFFD);
    }
    u4_left -= 2;
  }
  src_state.b_chars = false;
  src_skip(src_state, static_cast<std::uint64_t>(u2_runs) * 4);
  src_skip(src_state, u4_ext);
  return str_out;
}

}
