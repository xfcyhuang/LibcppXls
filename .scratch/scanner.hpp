// #3 prototype hardened for replacement: tag-level streaming scanner for
// the OOXML subset, pull events matching core::xml_next semantics.
// Comments/PI/decl skipped (eNone-like); CDATA maps to text; root-outside
// text produces no event; self-closing element is one event (no EndElem);
// local name = substring after ':'; five predefined entities + numeric
// char refs decoded; DOCTYPE rejected (subset); duplicate qualified attr
// rejected; ]]> / control chars / post-root junk rejected; EOL normalized
// (CRLF|CR -> LF) per XML 1.0 2.11.
#pragma once

import std;

namespace proto {

enum class ScanKind : std::uint8_t {
  eNone,
  eElem,
  eEndElem,
  eText,
  eEnd,
  eError,
};

struct ScanEvent {
  ScanKind e_kind{ScanKind::eNone};
  std::string_view str_name{};  // local name (after ':')
  std::string_view str_value{}; // text (decoded, EOL-normalized)
  int i_depth{0};
  bool b_empty{false};          // self-closing element
};

inline constexpr std::size_t kStNameMax{1024};

struct Scanner {
  std::string_view sp{};
  std::size_t st_pos{0};
  int i_depth{0};
  bool b_bad{false};
  bool b_saw_root{false};
  bool b_root_closed{false};
  std::string str_text; // decode buffer (entities/CDATA/CR runs)
  std::vector<std::pair<std::string_view, std::string>> vec_attrs{};
  std::vector<std::string_view> vec_open{}; // 开标签栈（闭标签匹配校验）

  explicit Scanner(std::string_view sp_in) : sp{sp_in} {
    if (sp.size() >= 3 && static_cast<unsigned char>(sp[0]) == 0xEF &&
        static_cast<unsigned char>(sp[1]) == 0xBB &&
        static_cast<unsigned char>(sp[2]) == 0xBF) {
      st_pos = 3;
    }
  }

  static auto local_of(std::string_view str_raw) -> std::string_view {
    const std::size_t kst_colon{str_raw.rfind(':')};
    return kst_colon == std::string_view::npos
               ? str_raw
               : str_raw.substr(kst_colon + 1);
  }

  auto text_depth() const -> int { return i_depth; }

  auto fn_is_ws(char ch) const -> bool {
    return ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n';
  }

  // XML 1.0 name chars（ASCII 全表 + 多字节首/续字节放行）
  auto fn_name_start_ok(unsigned char u1_c) const -> bool {
    if (u1_c >= 'a' && u1_c <= 'z') {
      return true;
    }
    if (u1_c >= 'A' && u1_c <= 'Z') {
      return true;
    }
    if (u1_c == '_' || u1_c == ':') {
      return true;
    }
    return u1_c >= 0xC0;
  }
  auto fn_name_char_ok(unsigned char u1_c) const -> bool {
    if (fn_name_start_ok(u1_c)) {
      return true;
    }
    if (u1_c >= '0' && u1_c <= '9') {
      return true;
    }
    if (u1_c == '-' || u1_c == '.') {
      return true;
    }
    return u1_c >= 0x80;
  }
  auto fn_name_valid(std::string_view str_raw) const -> bool {
    if (str_raw.empty()) {
      return false;
    }
    if (!fn_name_start_ok(static_cast<unsigned char>(str_raw[0]))) {
      return false;
    }
    for (const char ch : str_raw.substr(1)) {
      if (!fn_name_char_ok(static_cast<unsigned char>(ch))) {
        return false;
      }
    }
    return true;
  }

  // 文本合法性：XML 1.0 有效字符 + 无 "]]>"
  auto fn_text_valid(std::string_view str_t) const -> bool {
    for (std::size_t st_i{0}; st_i < str_t.size(); ++st_i) {
      const unsigned char ku1_c{static_cast<unsigned char>(str_t[st_i])};
      if (ku1_c < 0x20 && ku1_c != 0x09 && ku1_c != 0x0A &&
          ku1_c != 0x0D) {
        return false;
      }
      if (ku1_c == ']' && str_t.size() - st_i >= 3 &&
          str_t[st_i + 1] == ']' && str_t[st_i + 2] == '>') {
        return false;
      }
    }
    return true;
  }

  auto fn_has_cr(std::string_view str_in) const -> bool {
    return str_in.find('\r') != std::string_view::npos;
  }

  // EOL 规范化（XML 1.0 2.11）：CRLF/CR -> LF
  static auto fn_append_norm(std::string& str_dec, std::string_view str_in)
      -> void {
    for (std::size_t st_i{0}; st_i < str_in.size(); ++st_i) {
      if (str_in[st_i] == '\r') {
        str_dec.push_back('\n');
        if (st_i + 1 < str_in.size() && str_in[st_i + 1] == '\n') {
          ++st_i;
        }
        continue;
      }
      str_dec.push_back(str_in[st_i]);
    }
  }

  auto fn_skip_ws() -> void {
    while (st_pos < sp.size() && fn_is_ws(sp[st_pos])) {
      ++st_pos;
    }
  }

  auto fn_skip_until(char ch_close) -> bool {
    while (st_pos < sp.size()) {
      if (sp[st_pos] == ch_close) {
        ++st_pos;
        return true;
      }
      ++st_pos;
    }
    return false;
  }

  // decodes entity after '&'; false on unknown/invalid
  auto fn_entity(std::string& str_dec) -> bool {
    if (sp.compare(st_pos, 3, "lt;") == 0) {
      str_dec.push_back('<');
      st_pos += 3;
      return true;
    }
    if (sp.compare(st_pos, 3, "gt;") == 0) {
      str_dec.push_back('>');
      st_pos += 3;
      return true;
    }
    if (sp.compare(st_pos, 4, "amp;") == 0) {
      str_dec.push_back('&');
      st_pos += 4;
      return true;
    }
    if (sp.compare(st_pos, 5, "quot;") == 0) {
      str_dec.push_back('"');
      st_pos += 5;
      return true;
    }
    if (sp.compare(st_pos, 5, "apos;") == 0) {
      str_dec.push_back('\'');
      st_pos += 5;
      return true;
    }
    if (st_pos >= sp.size() || sp[st_pos] != '#') {
      return false;
    }
    bool b_hex{false};
    if (st_pos + 1 < sp.size() &&
        (sp[st_pos + 1] == 'x' || sp[st_pos + 1] == 'X')) {
      b_hex = true;
      st_pos += 2;
    } else {
      st_pos += 1;
    }
    std::uint32_t u4_cp{0};
    std::size_t st_digits{0};
    while (st_pos < sp.size() && st_digits < 8) {
      const char ch{sp[st_pos]};
      int i_v{0};
      if (ch >= '0' && ch <= '9') {
        i_v = ch - '0';
      } else if (b_hex && ch >= 'a' && ch <= 'f') {
        i_v = ch - 'a' + 10;
      } else if (b_hex && ch >= 'A' && ch <= 'F') {
        i_v = ch - 'A' + 10;
      } else {
        break;
      }
      u4_cp = u4_cp * (b_hex ? 16u : 10u) + static_cast<std::uint32_t>(i_v);
      ++st_pos;
      ++st_digits;
    }
    if (st_digits == 0 || u4_cp == 0 || u4_cp > 0x10FFFF ||
        (u4_cp >= 0xD800 && u4_cp <= 0xDFFF)) {
      return false;
    }
    if (st_pos >= sp.size() || sp[st_pos] != ';') {
      return false;
    }
    ++st_pos;
    if (u4_cp < 0x80) {
      str_dec.push_back(static_cast<char>(u4_cp));
    } else if (u4_cp < 0x800) {
      str_dec.push_back(static_cast<char>(0xC0 | (u4_cp >> 6)));
      str_dec.push_back(static_cast<char>(0x80 | (u4_cp & 0x3F)));
    } else if (u4_cp < 0x10000) {
      str_dec.push_back(static_cast<char>(0xE0 | (u4_cp >> 12)));
      str_dec.push_back(static_cast<char>(0x80 | ((u4_cp >> 6) & 0x3F)));
      str_dec.push_back(static_cast<char>(0x80 | (u4_cp & 0x3F)));
    } else {
      str_dec.push_back(static_cast<char>(0xF0 | (u4_cp >> 18)));
      str_dec.push_back(static_cast<char>(0x80 | ((u4_cp >> 12) & 0x3F)));
      str_dec.push_back(static_cast<char>(0x80 | ((u4_cp >> 6) & 0x3F)));
      str_dec.push_back(static_cast<char>(0x80 | (u4_cp & 0x3F)));
    }
    return true;
  }

  // quoted attr value; st_pos at open quote; entities decoded; raw
  // whitespace chars map to space (XML 1.0 3.3.3 first stage — applies to
  // all attribute values), char-ref-produced chars kept verbatim
  auto fn_scan_quoted(std::string& str_dec) -> bool {
    const char kchr_quote{sp[st_pos]};
    ++st_pos;
    while (st_pos < sp.size()) {
      const char ch{sp[st_pos]};
      if (ch == kchr_quote) {
        ++st_pos;
        return true;
      }
      if (ch == '<') {
        return false;
      }
      if (ch == '&') {
        ++st_pos;
        if (!fn_entity(str_dec)) {
          return false;
        }
        continue;
      }
      if (ch == '\t' || ch == '\n' || ch == '\r') {
        str_dec.push_back(' ');
        ++st_pos;
        continue;
      }
      str_dec.push_back(ch);
      ++st_pos;
    }
    return false;
  }

  auto fn_attr_slot(std::string_view str_name) -> std::string* {
    for (auto& pair_a : vec_attrs) {
      if (pair_a.first == str_name) {
        return &pair_a.second;
      }
    }
    return nullptr;
  }

  auto fn_fail(ScanEvent& out) -> ScanEvent {
    b_bad = true;
    out.e_kind = ScanKind::eError;
    return out;
  }

  auto next() -> ScanEvent {
    ScanEvent out;
    if (b_root_closed) {
      fn_skip_ws();
      if (st_pos < sp.size()) {
        return fn_fail(out); // 根后杂质
      }
      out.e_kind = ScanKind::eEnd;
      return out;
    }
    if (b_bad || st_pos >= sp.size()) {
      out.e_kind = ScanKind::eError;
      return out;
    }
    if (sp[st_pos] != '<') {
      // text run up to next '<'
      const std::size_t kst_start{st_pos};
      std::size_t st_scan{st_pos};
      bool b_entity{false};
      while (st_scan < sp.size() && sp[st_scan] != '<') {
        if (sp[st_scan] == '&') {
          b_entity = true;
        }
        ++st_scan;
      }
      if (st_scan >= sp.size()) {
        return fn_fail(out); // unterminated text
      }
      const std::string_view str_raw_text{
          sp.substr(kst_start, st_scan - kst_start)};
      const bool b_plain{!b_entity && !fn_has_cr(str_raw_text)};
      if (b_plain) {
        st_pos = st_scan;
        if (!fn_text_valid(str_raw_text)) {
          return fn_fail(out);
        }
        if (!b_saw_root) {
          for (const char ch : str_raw_text) {
            if (!fn_is_ws(ch)) {
              return fn_fail(out); // 根外非空白
            }
          }
          return next();
        }
        out.e_kind = ScanKind::eText;
        out.str_value = str_raw_text;
        return out;
      }
      // decode path (entities and/or CR)
      str_text.clear();
      std::size_t st_p{kst_start};
      while (st_p < st_scan) {
        const char ch{sp[st_p]};
        if (ch == '&') {
          st_pos = st_p + 1;
          if (!fn_entity(str_text)) {
            return fn_fail(out);
          }
          st_p = st_pos;
          continue;
        }
        str_text.push_back(ch);
        ++st_p;
      }
      st_pos = st_scan;
      if (fn_has_cr(str_text)) {
        std::string str_norm;
        fn_append_norm(str_norm, str_text);
        str_text = std::move(str_norm);
      }
      if (!b_saw_root) {
        for (const char ch : str_text) {
          if (!fn_is_ws(ch)) {
            return fn_fail(out); // 根外非空白
          }
        }
        return next();
      }
      if (!fn_text_valid(str_text)) {
        return fn_fail(out);
      }
      out.e_kind = ScanKind::eText;
      out.str_value = str_text;
      return out;
    }
    // markup
    if (sp.compare(st_pos, 4, "<!--") == 0) {
      st_pos += 4;
      while (st_pos + 2 < sp.size() &&
             !(sp[st_pos] == '-' && sp[st_pos + 1] == '-' &&
               sp[st_pos + 2] == '>')) {
        ++st_pos;
      }
      if (st_pos + 2 >= sp.size()) {
        return fn_fail(out);
      }
      st_pos += 3;
      return next();
    }
    if (sp.compare(st_pos, 9, "<![CDATA[") == 0) {
      st_pos += 9;
      const std::size_t kst_start{st_pos};
      while (st_pos + 2 < sp.size() &&
             !(sp[st_pos] == ']' && sp[st_pos + 1] == ']' &&
               sp[st_pos + 2] == '>')) {
        ++st_pos;
      }
      if (st_pos + 2 >= sp.size()) {
        return fn_fail(out);
      }
      const std::string_view str_cdata{
          sp.substr(kst_start, st_pos - kst_start)};
      st_pos += 3;
      str_text.clear();
      fn_append_norm(str_text, str_cdata);
      out.e_kind = ScanKind::eText;
      out.str_value = str_text;
      return out;
    }
    if (sp.compare(st_pos, 2, "<?") == 0) {
      st_pos += 2;
      if (!fn_skip_until('?')) {
        return fn_fail(out);
      }
      if (st_pos >= sp.size() || sp[st_pos] != '>') {
        return fn_fail(out);
      }
      ++st_pos;
      return next();
    }
    if (sp.compare(st_pos, 9, "<!DOCTYPE") == 0) {
      return fn_fail(out); // subset: rejected
    }
    const bool b_end{sp.compare(st_pos, 2, "</") == 0};
    st_pos += b_end ? 2 : 1;
    const std::size_t kst_name{st_pos};
    while (st_pos < sp.size() && sp[st_pos] != '>' && sp[st_pos] != '/' &&
           !fn_is_ws(sp[st_pos])) {
      ++st_pos;
    }
    if (st_pos == kst_name || st_pos - kst_name > kStNameMax ||
        st_pos >= sp.size()) {
      return fn_fail(out);
    }
    const std::string_view str_raw{sp.substr(kst_name, st_pos - kst_name)};
    if (!fn_name_valid(str_raw)) {
      return fn_fail(out);
    }
    if (b_end) {
      fn_skip_ws();
      if (st_pos >= sp.size() || sp[st_pos] != '>') {
        return fn_fail(out);
      }
      ++st_pos;
      if (vec_open.empty() || vec_open.back() != str_raw) {
        return fn_fail(out); // 闭标签与开标签不匹配
      }
      vec_open.pop_back();
      out.e_kind = ScanKind::eEndElem;
      out.str_name = local_of(str_raw);
      out.i_depth = --i_depth;
      if (i_depth == 0) {
        b_root_closed = true;
      }
      return out;
    }
    out.e_kind = ScanKind::eElem;
    out.str_name = local_of(str_raw);
    out.i_depth = i_depth;
    ++i_depth;
    b_saw_root = true;
    // attributes until '>' or '/>'
    vec_attrs.clear();
    fn_skip_ws();
    while (st_pos < sp.size() && sp[st_pos] != '>' && sp[st_pos] != '/') {
      const std::size_t kst_attr{st_pos};
      while (st_pos < sp.size() && sp[st_pos] != '=' && sp[st_pos] != '>' &&
             !fn_is_ws(sp[st_pos])) {
        ++st_pos;
      }
      if (st_pos == kst_attr) {
        return fn_fail(out);
      }
      const std::string_view str_attr{
          sp.substr(kst_attr, st_pos - kst_attr)};
      if (!fn_name_valid(str_attr)) {
        return fn_fail(out);
      }
      if (fn_attr_slot(str_attr) != nullptr) {
        return fn_fail(out); // 重复限定名属性
      }
      fn_skip_ws();
      if (st_pos >= sp.size() || sp[st_pos] != '=') {
        return fn_fail(out);
      }
      ++st_pos;
      fn_skip_ws();
      if (st_pos >= sp.size() ||
          (sp[st_pos] != '"' && sp[st_pos] != '\'')) {
        return fn_fail(out);
      }
      vec_attrs.emplace_back(str_attr, std::string{});
      if (!fn_scan_quoted(vec_attrs.back().second)) {
        return fn_fail(out);
      }
      fn_skip_ws();
    }
    if (st_pos >= sp.size()) {
      return fn_fail(out);
    }
    if (sp[st_pos] == '/') {
      ++st_pos;
      if (st_pos >= sp.size() || sp[st_pos] != '>') {
        return fn_fail(out);
      }
      ++st_pos;
      out.b_empty = true;
      --i_depth;
      if (i_depth == 0) {
        b_root_closed = true;
      }
      return out;
    }
    ++st_pos; // '>'
    vec_open.push_back(str_raw);
    return out;
  }

  // attr by local name (mirrors libxml local-name lookup); only valid on
  // the current element event
  auto attr(std::string_view str_name) const
      -> std::optional<std::string_view> {
    for (const auto& pair_a : vec_attrs) {
      if (local_of(pair_a.first) == str_name) {
        return std::optional<std::string_view>{pair_a.second};
      }
    }
    return std::nullopt;
  }
};

}  // namespace proto
