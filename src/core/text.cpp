import std;

#include "core/bytes.hpp"
#include "core/text.hpp"

namespace cppxls::core {

namespace {

constexpr std::array<std::uint16_t, 32> karr_cp1252_high{
    0x20AC, 0x0081, 0x201A, 0x0192, 0x201E, 0x2026, 0x2020, 0x2021,
    0x02C6, 0x2030, 0x0160, 0x2039, 0x0152, 0x008D, 0x017D, 0x008F,
    0x0090, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014,
    0x02DC, 0x2122, 0x0161, 0x203A, 0x0153, 0x009D, 0x017E, 0x0178};

[[nodiscard]] auto cp1252_to_unicode(std::uint8_t u1_ch) -> std::uint16_t {
  if (u1_ch >= 0x80 && u1_ch <= 0x9F) {
    return karr_cp1252_high[u1_ch - 0x80];
  }
  return u1_ch;
}

}

auto utf8_push(std::string& str_out, std::uint32_t u4_cp) -> void {
  if (u4_cp < 0x80) [[likely]] {
    str_out.push_back(static_cast<char>(u4_cp));
  } else if (u4_cp < 0x800) {
    const char arr[2]{static_cast<char>(0xC0 | (u4_cp >> 6)),
                      static_cast<char>(0x80 | (u4_cp & 0x3F))};
    str_out.append(arr, 2);
  } else if (u4_cp < 0x10000) {
    const char arr[3]{static_cast<char>(0xE0 | (u4_cp >> 12)),
                      static_cast<char>(0x80 | ((u4_cp >> 6) & 0x3F)),
                      static_cast<char>(0x80 | (u4_cp & 0x3F))};
    str_out.append(arr, 3);
  } else {
    const char arr[4]{static_cast<char>(0xF0 | (u4_cp >> 18)),
                      static_cast<char>(0x80 | ((u4_cp >> 12) & 0x3F)),
                      static_cast<char>(0x80 | ((u4_cp >> 6) & 0x3F)),
                      static_cast<char>(0x80 | (u4_cp & 0x3F))};
    str_out.append(arr, 4);
  }
}

auto latin1_push(std::string& str_out, std::uint8_t u1_ch) -> void {
  utf8_push(str_out, u1_ch);
}

auto ansi_push(std::string& str_out, std::uint8_t u1_ch,
               std::uint16_t u2_codepage) -> void {
  if (u2_codepage == 1252) {
    utf8_push(str_out, cp1252_to_unicode(u1_ch));
    return;
  }
  utf8_push(str_out, u1_ch);
}

auto decode_utf16_span(std::span<const std::byte> sp_raw) -> std::string {
  std::string str_out;
  str_out.reserve(sp_raw.size() / 2 * 3);
  for (std::size_t st_i{0}; st_i + 1 < sp_raw.size(); st_i += 2) {
    const std::uint16_t ku2_hi{u2_at(sp_raw, st_i)};
    if (ku2_hi >= 0xD800 && ku2_hi <= 0xDBFF) {
      if (st_i + 3 < sp_raw.size()) {
        const std::uint16_t ku2_lo{u2_at(sp_raw, st_i + 2)};
        if (ku2_lo >= 0xDC00 && ku2_lo <= 0xDFFF) {
          utf8_push(str_out, 0x10000 +
                                 ((static_cast<std::uint32_t>(ku2_hi - 0xD800)
                                   << 10) |
                                  (ku2_lo - 0xDC00)));
          st_i += 2;
          continue;
        }
        utf8_push(str_out, 0xFFFD);
        utf8_push(str_out, ku2_lo < 0xD800 || ku2_lo > 0xDFFF
                               ? ku2_lo
                               : 0xFFFD);
        st_i += 2;
        continue;
      }
      utf8_push(str_out, 0xFFFD);
      continue;
    }
    if (ku2_hi >= 0xDC00 && ku2_hi <= 0xDFFF) {
      utf8_push(str_out, 0xFFFD);
      continue;
    }
    utf8_push(str_out, ku2_hi);
  }
  return str_out;
}

auto decode_latin1_span(std::span<const std::byte> sp_raw) -> std::string {
  std::string str_out;
  str_out.reserve(sp_raw.size() * 2);
  for (const std::byte byte_ch : sp_raw) {
    latin1_push(str_out, static_cast<std::uint8_t>(byte_ch));
  }
  return str_out;
}

auto decode_8bit_span(std::span<const std::byte> sp_raw,
                      std::uint16_t u2_codepage) -> std::string {
  std::string str_out;
  str_out.reserve(sp_raw.size() * 2);
  for (const std::byte byte_ch : sp_raw) {
    ansi_push(str_out, static_cast<std::uint8_t>(byte_ch), u2_codepage);
  }
  return str_out;
}

auto strip_trailing_nulls(std::string& str_io) -> void {
  while (!str_io.empty() && str_io.back() == '\0') {
    str_io.pop_back();
  }
}

auto encode_utf16_to(std::u16string& str16_out, std::string_view str_in)
    -> void {
  str16_out.reserve(str16_out.size() + str_in.size());
  const auto fn_push_bad{[&]() -> void { str16_out.push_back(u'\uFFFD'); }};
  std::size_t st_i{0};
  while (st_i < str_in.size()) {
    const char ch_lead{str_in[st_i]};
    if ((ch_lead & 0x80) == 0) {
      str16_out.push_back(static_cast<char16_t>(ch_lead));
      st_i += 1;
      continue;
    }
    const auto fn_cont{[&](std::size_t st_off) -> bool {
      return st_i + st_off < str_in.size() &&
             (str_in[st_i + st_off] & 0xC0) == 0x80;
    }};
    std::uint32_t u4_cp{0};
    std::size_t st_len{0};
    if ((ch_lead & 0xE0) == 0xC0) {
      u4_cp = static_cast<std::uint32_t>(ch_lead & 0x1F);
      st_len = 2;
    } else if ((ch_lead & 0xF0) == 0xE0) {
      u4_cp = static_cast<std::uint32_t>(ch_lead & 0x0F);
      st_len = 3;
    } else if ((ch_lead & 0xF8) == 0xF0) {
      u4_cp = static_cast<std::uint32_t>(ch_lead & 0x07);
      st_len = 4;
    } else {
      fn_push_bad();
      st_i += 1;
      continue;
    }
    bool b_ok{true};
    for (std::size_t st_j{1}; st_j < st_len; ++st_j) {
      if (!fn_cont(st_j)) {
        b_ok = false;
        break;
      }
      u4_cp = (u4_cp << 6) |
              static_cast<std::uint32_t>(str_in[st_i + st_j] & 0x3F);
    }
    if (!b_ok || (st_len == 2 && u4_cp < 0x80) ||
        (st_len == 3 && u4_cp < 0x800) ||
        (st_len == 4 && u4_cp < 0x10000) || u4_cp > 0x10FFFF ||
        (u4_cp >= 0xD800 && u4_cp <= 0xDFFF)) {
      fn_push_bad();
      st_i += 1;
      continue;
    }
    if (u4_cp < 0x10000) {
      str16_out.push_back(static_cast<char16_t>(u4_cp));
    } else {
      const std::uint32_t ku4_off{u4_cp - 0x10000};
      str16_out.push_back(static_cast<char16_t>(0xD800 + (ku4_off >> 10)));
      str16_out.push_back(
          static_cast<char16_t>(0xDC00 + (ku4_off & 0x3FF)));
    }
    st_i += st_len;
  }
}

auto encode_utf16(std::string_view str_in) -> std::u16string {
  std::u16string str16_out;
  encode_utf16_to(str16_out, str_in);
  return str16_out;
}

[[nodiscard]] auto utf8_valid(std::string_view str_in) -> bool {
  std::size_t st_i{0};
  while (st_i < str_in.size()) {
    const std::uint8_t ku1_lead{static_cast<std::uint8_t>(str_in[st_i])};
    if (ku1_lead < 0x80) {
      st_i += 1;
      continue;
    }
    std::size_t st_len{0};
    std::uint8_t u1_second_lo{0x80};
    std::uint8_t u1_second_hi{0xBF};
    if (ku1_lead >= 0xC2 && ku1_lead <= 0xDF) {
      st_len = 2;
    } else if (ku1_lead >= 0xE0 && ku1_lead <= 0xEF) {
      st_len = 3;
      if (ku1_lead == 0xE0) {
        u1_second_lo = 0xA0;
      } else if (ku1_lead == 0xED) {
        u1_second_hi = 0x9F;
      }
    } else if (ku1_lead >= 0xF0 && ku1_lead <= 0xF4) {
      st_len = 4;
      if (ku1_lead == 0xF0) {
        u1_second_lo = 0x90;
      } else if (ku1_lead == 0xF4) {
        u1_second_hi = 0x8F;
      }
    } else {
      return false;
    }
    if (st_i + st_len > str_in.size()) {
      return false;
    }
    const std::uint8_t ku1_second{
        static_cast<std::uint8_t>(str_in[st_i + 1])};
    if (ku1_second < u1_second_lo || ku1_second > u1_second_hi) {
      return false;
    }
    for (std::size_t st_j{2}; st_j < st_len; ++st_j) {
      const std::uint8_t ku1_unit{
          static_cast<std::uint8_t>(str_in[st_i + st_j])};
      if (ku1_unit < 0x80 || ku1_unit > 0xBF) {
        return false;
      }
    }
    st_i += st_len;
  }
  return true;
}

}
