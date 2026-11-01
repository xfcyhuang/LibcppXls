// #3 prototype: tag-level streaming scanner for the OOXML subset.
// Pull events matching core::xml_next semantics: ElemOpen (self-closing
// flagged), EndElem, Text (entities decoded; plain runs zero-copy), End,
// Error. Comments/PI/decl skipped like libxml's eNone. DOCTYPE rejected
// (prototype constraint — parts never carry one).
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
  std::string_view str_value{}; // text (decoded) or full raw text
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
  std::string str_text; // decode buffer (entities/CDATA runs)

  explicit Scanner(std::string_view sp_in) : sp{sp_in} {
    if (sp.size() >= 3 && static_cast<unsigned char>(sp[0]) == 0xEF &&
        static_cast<unsigned char>(sp[1]) == 0xBB &&
        static_cast<unsigned char>(sp[2]) == 0xBF) {
      st_pos = 3;
    }
  }

  auto fn_local(std::string_view str_raw) const -> std::string_view {
    const std::size_t kst_colon{str_raw.rfind(':')};
    return kst_colon == std::string_view::npos
               ? str_raw
               : str_raw.substr(kst_colon + 1);
  }

  auto fn_is_ws(char ch) const -> bool {
    return ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n';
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

  // decodes entity at st_pos ('&' consumed by caller); returns false on
  // unknown/invalid; appends decoded char(s) to str_dec
  auto fn_entity(std::string& str_dec) -> bool {
    // st_pos points at char after '&'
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
    std::uint32_t u4_cp{0};
    bool b_hex{false};
    if (st_pos < sp.size() && sp[st_pos] == '#') {
      if (st_pos + 1 < sp.size() && (sp[st_pos + 1] == 'x' || sp[st_pos + 1] == 'X')) {
        b_hex = true;
        st_pos += 2;
      } else {
        st_pos += 1;
      }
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
    return false; // named beyond the five predefined: reject (subset)
  }

  // scans a quoted attr/element text run into str_dec; st_pos at open quote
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
      str_dec.push_back(ch);
      ++st_pos;
    }
    return false;
  }

  auto fn_fail(ScanEvent& out) -> ScanEvent {
    out.e_kind = ScanKind::eError;
    return out;
  }

  auto next() -> ScanEvent {
    ScanEvent out;
    if (b_root_closed) {
      out.e_kind = ScanKind::eEnd;
      return out;
    }
    if (b_bad || st_pos >= sp.size()) {
      out.e_kind = st_pos >= sp.size() && !b_bad ? ScanKind::eEnd
                                                 : ScanKind::eError;
      if (b_bad) {
        out.e_kind = ScanKind::eError;
      }
      return out;
    }
    if (sp[st_pos] != '<') {
      // text run up to next '<' (may span entities; decode when present)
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
      if (!b_entity) {
        st_pos = st_scan;
        if (!b_saw_root) {
          return next(); // root 外空白不产事件（libxml 语义）
        }
        out.e_kind = ScanKind::eText;
        out.str_value = sp.substr(kst_start, st_scan - kst_start);
        return out;
      }
      str_text.clear();
      const bool b_before_root{!b_saw_root};
      while (st_pos < st_scan) {
        const char ch{sp[st_pos]};
        if (ch == '&') {
          ++st_pos;
          if (!fn_entity(str_text)) {
            return fn_fail(out);
          }
          continue;
        }
        str_text.push_back(ch);
        ++st_pos;
      }
      if (b_before_root) {
        return next();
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
      return next(); // comments invisible, like libxml eNone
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
      str_text.assign(sp.substr(kst_start, st_pos - kst_start));
      st_pos += 3;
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
    bool b_end{false};
    if (sp.compare(st_pos, 2, "</") == 0) {
      b_end = true;
      st_pos += 2;
    } else {
      st_pos += 1;
    }
    // name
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
    if (b_end) {
      fn_skip_ws();
      if (st_pos >= sp.size() || sp[st_pos] != '>') {
        return fn_fail(out);
      }
      ++st_pos;
      out.e_kind = ScanKind::eEndElem;
      out.str_name = fn_local(str_raw);
      out.i_depth = --i_depth;
      if (i_depth == 0) {
        b_root_closed = true;
      }
      return out;
    }
    out.e_kind = ScanKind::eElem;
    out.str_name = fn_local(str_raw);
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
      const std::string_view str_attr{
          sp.substr(kst_attr, st_pos - kst_attr)};
      fn_skip_ws();
      if (st_pos >= sp.size() || sp[st_pos] != '=') {
        return fn_fail(out); // attr without value (subset)
      }
      ++st_pos;
      fn_skip_ws();
      if (st_pos >= sp.size() ||
          (sp[st_pos] != '"' && sp[st_pos] != '\'')) {
        return fn_fail(out);
      }
      if (!fn_scan_quoted(vec_attr_val(str_attr))) {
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
      return out;
    }
    ++st_pos; // '>'
    return out;
  }

  // attr access after eElem: values stashed decoded in vec_attrs; linear
  // scan by local name (OOXML attrs are unprefixed)
  std::vector<std::pair<std::string_view, std::string>> vec_attrs{};

  auto vec_attr_val(std::string_view str_name) -> std::string& {
    for (auto& pair_a : vec_attrs) {
      if (pair_a.first == str_name) {
        return pair_a.second;
      }
    }
    vec_attrs.emplace_back(str_name, std::string{});
    return vec_attrs.back().second;
  }

  auto attr(std::string_view str_name) const -> std::optional<std::string_view> {
    for (const auto& pair_a : vec_attrs) {
      if (fn_local(pair_a.first) == str_name) {
        return std::optional<std::string_view>{pair_a.second};
      }
    }
    return std::nullopt;
  }
};

}  // namespace proto
