#include "core/xml.hpp"

namespace cppxls::core {

namespace {

constexpr std::size_t kStNameMax{50000};

constexpr std::string_view kstr_xml_ns{"http://www.w3.org/XML/1998/namespace"};
constexpr std::string_view kstr_xmlns_ns{"http://www.w3.org/2000/xmlns/"};

auto fn_is_ws(char ch) -> bool {
  return ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n';
}

[[nodiscard]] auto fn_ieq_ascii(std::string_view str_a, std::string_view str_b)
    -> bool {
  if (str_a.size() != str_b.size()) {
    return false;
  }
  for (std::size_t st_i{0}; st_i < str_a.size(); ++st_i) {
    char chr_a{str_a[st_i]};
    char chr_b{str_b[st_i]};
    if (chr_a >= 'A' && chr_a <= 'Z') {
      chr_a = static_cast<char>(chr_a - 'A' + 'a');
    }
    if (chr_b >= 'A' && chr_b <= 'Z') {
      chr_b = static_cast<char>(chr_b - 'A' + 'a');
    }
    if (chr_a != chr_b) {
      return false;
    }
  }
  return true;
}

[[nodiscard]] auto fn_ns_bound(const XmlCursor& cur,
                               std::string_view str_prefix) -> bool {
  for (auto it_ns{cur.vec_ns.rbegin()}; it_ns != cur.vec_ns.rend(); ++it_ns) {
    if (it_ns->first == str_prefix) {
      return true;
    }
  }
  return false;
}

[[nodiscard]] auto fn_local_of(const XmlCursor& cur, std::string_view str_raw,
                               bool b_attr) -> std::string_view {
  const std::size_t kst_colon{str_raw.find(':')};
  if (kst_colon == std::string_view::npos || kst_colon == 0) {
    return str_raw;
  }
  const std::string_view str_prefix{str_raw.substr(0, kst_colon)};
  const std::string_view str_local{str_raw.substr(kst_colon + 1)};
  if (str_local.empty() || str_local.find(':') != std::string_view::npos) {
    return str_raw;
  }
  if (str_prefix == "xml" || (b_attr && str_prefix == "xmlns") ||
      fn_ns_bound(cur, str_prefix)) {
    return str_local;
  }
  return str_raw;
}

auto fn_ns_push(XmlCursor& cur) -> void {
  for (const auto& pair_a : cur.vec_attrs) {
    if (!pair_a.first.starts_with("xmlns:")) {
      continue;
    }
    const std::string_view str_prefix{pair_a.first.substr(6)};
    if (str_prefix.empty() || str_prefix.find(':') != std::string_view::npos ||
        str_prefix == "xml" || str_prefix == "xmlns" || pair_a.second.empty() ||
        pair_a.second == kstr_xml_ns || pair_a.second == kstr_xmlns_ns) {
      continue;
    }
    cur.vec_ns.emplace_back(str_prefix, cur.i_depth);
  }
}

auto fn_ns_pop(XmlCursor& cur) -> void {
  while (!cur.vec_ns.empty() && cur.vec_ns.back().second > cur.i_depth) {
    cur.vec_ns.pop_back();
  }
}

[[nodiscard]] auto fn_utf8_next(std::string_view str_in, std::size_t& st_pos)
    -> std::optional<std::uint32_t> {
  const unsigned char ku1_lead{static_cast<unsigned char>(str_in[st_pos])};
  if (ku1_lead < 0x80) {
    ++st_pos;
    return static_cast<std::uint32_t>(ku1_lead);
  }
  std::size_t st_len{0};
  std::uint32_t u4_cp{0};
  std::uint32_t u4_min{0};
  if (ku1_lead >= 0xC2 && ku1_lead <= 0xDF) {
    st_len = 2;
    u4_cp = ku1_lead & 0x1F;
    u4_min = 0x80;
  } else if (ku1_lead >= 0xE0 && ku1_lead <= 0xEF) {
    st_len = 3;
    u4_cp = ku1_lead & 0x0F;
    u4_min = 0x800;
  } else if (ku1_lead >= 0xF0 && ku1_lead <= 0xF4) {
    st_len = 4;
    u4_cp = ku1_lead & 0x07;
    u4_min = 0x10000;
  } else {
    return std::nullopt;
  }
  if (st_pos + st_len > str_in.size()) {
    return std::nullopt;
  }
  for (std::size_t st_j{1}; st_j < st_len; ++st_j) {
    const unsigned char ku1_c{static_cast<unsigned char>(
        str_in[st_pos + st_j])};
    if ((ku1_c & 0xC0) != 0x80) {
      return std::nullopt;
    }
    u4_cp = (u4_cp << 6) | (ku1_c & 0x3F);
  }
  if (u4_cp < u4_min || u4_cp > 0x10FFFF ||
      (u4_cp >= 0xD800 && u4_cp <= 0xDFFF)) {
    return std::nullopt;
  }
  st_pos += st_len;
  return u4_cp;
}

[[nodiscard]] auto fn_name_start_ok(std::uint32_t u4_cp) -> bool {
  if (u4_cp < 0x80) {
    return (u4_cp >= 'a' && u4_cp <= 'z') ||
           (u4_cp >= 'A' && u4_cp <= 'Z') || u4_cp == '_' || u4_cp == ':';
  }
  return (u4_cp >= 0xC0 && u4_cp <= 0xD6) ||
         (u4_cp >= 0xD8 && u4_cp <= 0xF6) ||
         (u4_cp >= 0xF8 && u4_cp <= 0x2FF) ||
         (u4_cp >= 0x370 && u4_cp <= 0x37D) ||
         (u4_cp >= 0x37F && u4_cp <= 0x1FFF) ||
         (u4_cp >= 0x200C && u4_cp <= 0x200D) ||
         (u4_cp >= 0x2070 && u4_cp <= 0x218F) ||
         (u4_cp >= 0x2C00 && u4_cp <= 0x2FEF) ||
         (u4_cp >= 0x3001 && u4_cp <= 0xD7FF) ||
         (u4_cp >= 0xF900 && u4_cp <= 0xFDCF) ||
         (u4_cp >= 0xFDF0 && u4_cp <= 0xFFFD) ||
         (u4_cp >= 0x10000 && u4_cp <= 0xEFFFF);
}

[[nodiscard]] auto fn_name_char_ok(std::uint32_t u4_cp) -> bool {
  if (fn_name_start_ok(u4_cp)) {
    return true;
  }
  if (u4_cp < 0x80) {
    return (u4_cp >= '0' && u4_cp <= '9') || u4_cp == '-' || u4_cp == '.';
  }
  return u4_cp == 0xB7 || (u4_cp >= 0x300 && u4_cp <= 0x36F) ||
         (u4_cp >= 0x203F && u4_cp <= 0x2040);
}

auto fn_name_valid(std::string_view str_raw) -> bool {
  if (str_raw.empty()) {
    return false;
  }
  std::size_t st_pos{0};
  const auto opt_first{fn_utf8_next(str_raw, st_pos)};
  if (!opt_first || !fn_name_start_ok(*opt_first)) {
    return false;
  }
  while (st_pos < str_raw.size()) {
    const auto opt_cp{fn_utf8_next(str_raw, st_pos)};
    if (!opt_cp || !fn_name_char_ok(*opt_cp)) {
      return false;
    }
  }
  return true;
}

[[nodiscard]] auto fn_char_ok(std::uint32_t u4_cp) -> bool {
  return u4_cp == 0x09 || u4_cp == 0x0A || u4_cp == 0x0D ||
         (u4_cp >= 0x20 && u4_cp <= 0xD7FF) ||
         (u4_cp >= 0xE000 && u4_cp <= 0xFFFD) ||
         (u4_cp >= 0x10000 && u4_cp <= 0x10FFFF);
}

[[nodiscard]] auto fn_cdata_valid(std::string_view str_in, std::size_t& st_pos)
    -> bool {
  while (st_pos < str_in.size()) {
    const std::size_t kst_at{st_pos};
    const auto opt_cp{fn_utf8_next(str_in, st_pos)};
    if (!opt_cp || !fn_char_ok(*opt_cp)) {
      st_pos = kst_at;
      return false;
    }
  }
  return true;
}

auto fn_char_step(std::string_view sp, std::size_t& st_pos) -> bool {
  const unsigned char ku1_c{static_cast<unsigned char>(sp[st_pos])};
  if (ku1_c >= 0x80) {
    const auto opt_cp{fn_utf8_next(sp, st_pos)};
    return opt_cp && fn_char_ok(*opt_cp);
  }
  if (ku1_c < 0x20 && ku1_c != 0x09 && ku1_c != 0x0A && ku1_c != 0x0D) {
    return false;
  }
  ++st_pos;
  return true;
}

auto fn_text_valid(std::string_view str_t) -> bool {
  std::size_t st_pos{0};
  while (st_pos < str_t.size()) {
    const unsigned char ku1_c{static_cast<unsigned char>(str_t[st_pos])};
    if (ku1_c >= 0x80) {
      if (!fn_char_step(str_t, st_pos)) {
        return false;
      }
      continue;
    }
    if (ku1_c < 0x20 && ku1_c != 0x09 && ku1_c != 0x0A && ku1_c != 0x0D) {
      return false;
    }
    if (ku1_c == ']' && str_t.size() - st_pos >= 3 &&
        str_t[st_pos + 1] == ']' && str_t[st_pos + 2] == '>') {
      return false;
    }
    ++st_pos;
  }
  return true;
}

auto fn_has_cr(std::string_view str_in) -> bool {
  return str_in.find('\r') != std::string_view::npos;
}

auto fn_append_norm(std::string& str_dec, std::string_view str_in) -> void {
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

auto fn_skip_ws(XmlCursor& cur) -> void {
  while (cur.st_pos < cur.sp.size() && fn_is_ws(cur.sp[cur.st_pos])) {
    ++cur.st_pos;
  }
}

auto fn_entity(XmlCursor& cur, std::string& str_dec) -> bool {
  const std::string_view sp{cur.sp};
  std::size_t& st_pos{cur.st_pos};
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
  const bool b_hex{st_pos + 1 < sp.size() && sp[st_pos + 1] == 'x'};
  st_pos += b_hex ? 2 : 1;
  std::uint32_t u4_cp{0};
  std::size_t st_digits{0};
  while (st_pos < sp.size()) {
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
    if (u4_cp <= 0x10FFFF) {
      u4_cp = u4_cp * (b_hex ? 16u : 10u) + static_cast<std::uint32_t>(i_v);
    }
    ++st_pos;
    ++st_digits;
  }
  if (st_digits == 0 || !fn_char_ok(u4_cp)) {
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

auto fn_scan_quoted(XmlCursor& cur, std::string& str_dec) -> bool {
  const std::string_view sp{cur.sp};
  const char kchr_quote{sp[cur.st_pos]};
  ++cur.st_pos;
  while (cur.st_pos < sp.size()) {
    const char ch{sp[cur.st_pos]};
    if (ch == kchr_quote) {
      ++cur.st_pos;
      return true;
    }
    if (ch == '<') {
      return false;
    }
    if (ch == '&') {
      ++cur.st_pos;
      if (!fn_entity(cur, str_dec)) {
        return false;
      }
      continue;
    }
    if (ch == '\t' || ch == '\n' || ch == '\r') {
      const bool b_crlf{ch == '\r' && cur.st_pos + 1 < sp.size() &&
                        sp[cur.st_pos + 1] == '\n'};
      str_dec.push_back(' ');
      cur.st_pos += b_crlf ? 2 : 1;
      continue;
    }
    const unsigned char ku1_c{static_cast<unsigned char>(ch)};
    if (ku1_c < 0x80) {
      if (ku1_c < 0x20) {
        return false;
      }
      str_dec.push_back(ch);
      ++cur.st_pos;
      continue;
    }
    const std::size_t kst_at{cur.st_pos};
    if (!fn_char_step(sp, cur.st_pos)) {
      return false;
    }
    str_dec.append(sp.substr(kst_at, cur.st_pos - kst_at));
  }
  return false;
}

auto fn_attr_slot(XmlCursor& cur, std::string_view str_name) -> std::string* {
  for (auto& pair_a : cur.vec_attrs) {
    if (pair_a.first == str_name) {
      return &pair_a.second;
    }
  }
  return nullptr;
}

auto fn_fail_scan(XmlCursor& cur, std::size_t st_where)
    -> std::unexpected<Error> {
  cur.b_bad = true;
  std::array<char, 24> arr_buf{};
  const auto res_num{
      std::to_chars(arr_buf.data(), arr_buf.data() + arr_buf.size(), st_where)};
  return fail(ErrorCode::kParse,
              std::string{"xml: parse error at offset "} +
                  std::string_view{
                      arr_buf.data(),
                      static_cast<std::size_t>(res_num.ptr - arr_buf.data())});
}

auto fn_doc_start(std::string_view sp) -> std::size_t {
  const bool b_bom{sp.size() >= 3 &&
                   static_cast<unsigned char>(sp[0]) == 0xEF &&
                   static_cast<unsigned char>(sp[1]) == 0xBB &&
                   static_cast<unsigned char>(sp[2]) == 0xBF};
  return b_bom ? 3 : 0;
}

auto fn_scan_comment(XmlCursor& cur) -> Result<XmlKind> {
  const std::string_view sp{cur.sp};
  cur.st_pos += 4;
  while (cur.st_pos < sp.size()) {
    if (sp[cur.st_pos] == '-') {
      if (cur.st_pos + 2 < sp.size() && sp[cur.st_pos + 1] == '-' &&
          sp[cur.st_pos + 2] == '>') {
        cur.st_pos += 3;
        return Result<XmlKind>{XmlKind::eNone};
      }
      if (cur.st_pos + 1 < sp.size() && sp[cur.st_pos + 1] == '-') {
        break;
      }
      ++cur.st_pos;
      continue;
    }
    if (!fn_char_step(sp, cur.st_pos)) {
      break;
    }
  }
  return fn_fail_scan(cur, cur.st_pos);
}

[[nodiscard]] auto fn_decl_quote(XmlCursor& cur, std::string_view str_key)
    -> char {
  const std::string_view sp{cur.sp};
  if (sp.compare(cur.st_pos, str_key.size(), str_key) != 0) {
    return '\0';
  }
  cur.st_pos += str_key.size();
  fn_skip_ws(cur);
  if (cur.st_pos >= sp.size() || sp[cur.st_pos] != '=') {
    return '\0';
  }
  ++cur.st_pos;
  fn_skip_ws(cur);
  if (cur.st_pos >= sp.size() ||
      (sp[cur.st_pos] != '"' && sp[cur.st_pos] != '\'')) {
    return '\0';
  }
  const char kchr_quote{sp[cur.st_pos]};
  ++cur.st_pos;
  return kchr_quote;
}

auto fn_scan_decl(XmlCursor& cur) -> Result<XmlKind> {
  const std::string_view sp{cur.sp};
  const std::size_t kst_at{cur.st_pos};
  cur.st_pos += 5;
  if (cur.st_pos >= sp.size() || !fn_is_ws(sp[cur.st_pos])) {
    return fn_fail_scan(cur, kst_at);
  }
  fn_skip_ws(cur);
  const char kchr_v{fn_decl_quote(cur, "version")};
  const std::size_t kst_major{cur.st_pos};
  while (cur.st_pos < sp.size() && sp[cur.st_pos] >= '0' &&
         sp[cur.st_pos] <= '9') {
    ++cur.st_pos;
  }
  if (kchr_v == '\0' || cur.st_pos - kst_major != 1 || sp[kst_major] != '1' ||
      cur.st_pos >= sp.size() || sp[cur.st_pos] != '.') {
    return fn_fail_scan(cur, kst_at);
  }
  ++cur.st_pos;
  const std::size_t kst_minor{cur.st_pos};
  while (cur.st_pos < sp.size() && sp[cur.st_pos] >= '0' &&
         sp[cur.st_pos] <= '9') {
    ++cur.st_pos;
  }
  if (cur.st_pos == kst_minor || cur.st_pos >= sp.size() ||
      sp[cur.st_pos] != kchr_v) {
    return fn_fail_scan(cur, kst_at);
  }
  ++cur.st_pos;
  if (cur.st_pos >= sp.size()) {
    return fn_fail_scan(cur, kst_at);
  }
  if (!fn_is_ws(sp[cur.st_pos])) {
    if (sp.compare(cur.st_pos, 2, "?>") != 0) {
      return fn_fail_scan(cur, kst_at);
    }
    cur.st_pos += 2;
    return Result<XmlKind>{XmlKind::eNone};
  }
  fn_skip_ws(cur);
  if (sp.compare(cur.st_pos, 8, "encoding") == 0) {
    const char kchr_e{fn_decl_quote(cur, "encoding")};
    const std::size_t kst_enc{cur.st_pos};
    while (kchr_e != '\0' && cur.st_pos < sp.size() &&
           ((sp[cur.st_pos] >= 'A' && sp[cur.st_pos] <= 'Z') ||
            (sp[cur.st_pos] >= 'a' && sp[cur.st_pos] <= 'z') ||
            (sp[cur.st_pos] >= '0' && sp[cur.st_pos] <= '9') ||
            sp[cur.st_pos] == '.' || sp[cur.st_pos] == '_' ||
            sp[cur.st_pos] == '-')) {
      ++cur.st_pos;
    }
    const std::string_view str_enc{sp.substr(kst_enc, cur.st_pos - kst_enc)};
    if (kchr_e == '\0' || cur.st_pos >= sp.size() || sp[cur.st_pos] != kchr_e ||
        (!fn_ieq_ascii(str_enc, "utf-8") &&
         !fn_ieq_ascii(str_enc, "utf8"))) {
      return fn_fail_scan(cur, kst_at);
    }
    ++cur.st_pos;
    if (cur.st_pos >= sp.size()) {
      return fn_fail_scan(cur, kst_at);
    }
    if (!fn_is_ws(sp[cur.st_pos])) {
      if (sp.compare(cur.st_pos, 2, "?>") != 0) {
        return fn_fail_scan(cur, kst_at);
      }
      cur.st_pos += 2;
      return Result<XmlKind>{XmlKind::eNone};
    }
    fn_skip_ws(cur);
  }
  if (sp.compare(cur.st_pos, 10, "standalone") == 0) {
    const char kchr_s{fn_decl_quote(cur, "standalone")};
    const bool b_yes{sp.compare(cur.st_pos, 3, "yes") == 0};
    const bool b_no{!b_yes && sp.compare(cur.st_pos, 2, "no") == 0};
    if (kchr_s == '\0' || (!b_yes && !b_no)) {
      return fn_fail_scan(cur, kst_at);
    }
    cur.st_pos += b_yes ? 3 : 2;
    if (cur.st_pos >= sp.size() || sp[cur.st_pos] != kchr_s) {
      return fn_fail_scan(cur, kst_at);
    }
    ++cur.st_pos;
  }
  fn_skip_ws(cur);
  if (sp.compare(cur.st_pos, 2, "?>") != 0) {
    return fn_fail_scan(cur, kst_at);
  }
  cur.st_pos += 2;
  return Result<XmlKind>{XmlKind::eNone};
}

auto fn_scan_pi(XmlCursor& cur) -> Result<XmlKind> {
  const std::string_view sp{cur.sp};
  const std::size_t kst_at{cur.st_pos};
  cur.st_pos += 2;
  const std::size_t kst_target{cur.st_pos};
  while (cur.st_pos < sp.size() && sp[cur.st_pos] != '?' &&
         sp[cur.st_pos] != '>' && !fn_is_ws(sp[cur.st_pos])) {
    ++cur.st_pos;
  }
  const std::string_view str_target{
      sp.substr(kst_target, cur.st_pos - kst_target)};
  if (str_target.empty() || str_target.size() > kStNameMax ||
      (str_target.size() == 3 && fn_ieq_ascii(str_target, "xml")) ||
      !fn_name_valid(str_target)) {
    return fn_fail_scan(cur, kst_at);
  }
  if (sp.compare(cur.st_pos, 2, "?>") == 0) {
    cur.st_pos += 2;
    return Result<XmlKind>{XmlKind::eNone};
  }
  if (cur.st_pos >= sp.size() || !fn_is_ws(sp[cur.st_pos])) {
    return fn_fail_scan(cur, kst_at);
  }
  fn_skip_ws(cur);
  while (cur.st_pos < sp.size()) {
    if (sp[cur.st_pos] == '?' && cur.st_pos + 1 < sp.size() &&
        sp[cur.st_pos + 1] == '>') {
      cur.st_pos += 2;
      return Result<XmlKind>{XmlKind::eNone};
    }
    if (!fn_char_step(sp, cur.st_pos)) {
      break;
    }
  }
  return fn_fail_scan(cur, cur.st_pos);
}

auto fn_scan_text(XmlCursor& cur) -> Result<XmlKind> {
  const std::string_view sp{cur.sp};
  const std::size_t kst_start{cur.st_pos};
  std::size_t st_scan{cur.st_pos};
  bool b_entity{false};
  while (st_scan < sp.size() && sp[st_scan] != '<') {
    if (sp[st_scan] == '&') {
      b_entity = true;
    }
    ++st_scan;
  }
  if (st_scan >= sp.size()) {
    return fn_fail_scan(cur, kst_start);
  }
  const std::string_view str_raw{sp.substr(kst_start, st_scan - kst_start)};
  const auto fn_root_outside =
      [&](std::string_view str_t) -> Result<XmlKind> {
    for (const char ch : str_t) {
      if (!fn_is_ws(ch)) {
        return fn_fail_scan(cur, kst_start);
      }
    }
    return Result<XmlKind>{XmlKind::eNone};
  };
  if (!b_entity && !fn_has_cr(str_raw)) {
    cur.st_pos = st_scan;
    if (!fn_text_valid(str_raw)) {
      return fn_fail_scan(cur, kst_start);
    }
    if (!cur.b_saw_root) {
      return fn_root_outside(str_raw);
    }
    cur.str_value = str_raw;
    cur.i_depth_event = cur.i_depth;
    return Result<XmlKind>{XmlKind::eText};
  }
  cur.str_text.clear();
  std::size_t st_p{kst_start};
  std::size_t st_plain{kst_start};
  while (st_p < st_scan) {
    if (sp[st_p] != '&') {
      ++st_p;
      continue;
    }
    fn_append_norm(cur.str_text, sp.substr(st_plain, st_p - st_plain));
    cur.st_pos = st_p + 1;
    if (!fn_entity(cur, cur.str_text)) {
      return fn_fail_scan(cur, st_p);
    }
    st_p = cur.st_pos;
    st_plain = st_p;
  }
  fn_append_norm(cur.str_text, sp.substr(st_plain, st_scan - st_plain));
  cur.st_pos = st_scan;
  if (!cur.b_saw_root) {
    return fn_root_outside(cur.str_text);
  }
  if (!fn_text_valid(cur.str_text)) {
    return fn_fail_scan(cur, kst_start);
  }
  cur.str_value = cur.str_text;
  cur.i_depth_event = cur.i_depth;
  return Result<XmlKind>{XmlKind::eText};
}

}  // namespace

auto xml_open(std::span<const std::byte> sp_xml) -> Result<XmlCursor> {
  if (sp_xml.empty()) {
    return fail(ErrorCode::kParse, "xml: empty document");
  }
  XmlCursor cur;
  cur.vec_data.assign(sp_xml.begin(), sp_xml.end());
  cur.sp = std::string_view{reinterpret_cast<const char*>(cur.vec_data.data()),
                            cur.vec_data.size()};
  cur.st_pos = fn_doc_start(cur.sp);
  return cur;
}

auto xml_next(XmlCursor& cur) -> Result<XmlKind> {
  const std::string_view sp{cur.sp};
  fn_ns_pop(cur);
  if (cur.b_root_closed) {
    fn_skip_ws(cur);
    if (cur.st_pos >= sp.size()) {
      return Result<XmlKind>{XmlKind::eEnd};
    }
  }
  if (cur.b_bad) {
    return fail(ErrorCode::kParse, "xml: parse error");
  }
  if (cur.st_pos >= sp.size()) {
    cur.b_bad = true;
    return fail(ErrorCode::kParse, "xml: parse error");
  }
  cur.str_name = std::string_view{};
  cur.str_value = std::string_view{};
  cur.b_elem_empty = false;
  if (sp[cur.st_pos] != '<') {
    if (cur.b_root_closed) {
      return fn_fail_scan(cur, cur.st_pos);
    }
    return fn_scan_text(cur);
  }
  if (sp.compare(cur.st_pos, 4, "<!--") == 0) {
    return fn_scan_comment(cur);
  }
  if (sp.compare(cur.st_pos, 9, "<![CDATA[") == 0) {
    if (!cur.b_saw_root || cur.b_root_closed) {
      return fn_fail_scan(cur, cur.st_pos);
    }
    cur.st_pos += 9;
    const std::size_t kst_start{cur.st_pos};
    while (cur.st_pos + 2 < sp.size() &&
           !(sp[cur.st_pos] == ']' && sp[cur.st_pos + 1] == ']' &&
             sp[cur.st_pos + 2] == '>')) {
      ++cur.st_pos;
    }
    if (cur.st_pos + 2 >= sp.size()) {
      return fn_fail_scan(cur, cur.st_pos);
    }
    const std::string_view str_cdata{
        sp.substr(kst_start, cur.st_pos - kst_start)};
    std::size_t st_bad{0};
    if (!fn_cdata_valid(str_cdata, st_bad)) {
      return fn_fail_scan(cur, kst_start + st_bad);
    }
    cur.st_pos += 3;
    cur.str_text.clear();
    fn_append_norm(cur.str_text, str_cdata);
    cur.str_value = cur.str_text;
    cur.i_depth_event = cur.i_depth;
    return Result<XmlKind>{XmlKind::eText};
  }
  if (sp.compare(cur.st_pos, 2, "<?") == 0) {
    if (cur.st_pos == fn_doc_start(sp) &&
        sp.compare(cur.st_pos, 5, "<?xml") == 0 && cur.st_pos + 5 < sp.size() &&
        fn_is_ws(sp[cur.st_pos + 5])) {
      return fn_scan_decl(cur);
    }
    return fn_scan_pi(cur);
  }
  if (sp.compare(cur.st_pos, 9, "<!DOCTYPE") == 0) {
    return fn_fail_scan(cur, cur.st_pos);
  }
  const bool b_end{sp.compare(cur.st_pos, 2, "</") == 0};
  if (cur.b_root_closed) {
    return fn_fail_scan(cur, cur.st_pos);
  }
  cur.st_pos += b_end ? 2 : 1;
  const std::size_t kst_name{cur.st_pos};
  while (cur.st_pos < sp.size() && sp[cur.st_pos] != '>' &&
         sp[cur.st_pos] != '/' && !fn_is_ws(sp[cur.st_pos])) {
    ++cur.st_pos;
  }
  if (cur.st_pos == kst_name || cur.st_pos - kst_name > kStNameMax ||
      cur.st_pos >= sp.size()) {
    return fn_fail_scan(cur, kst_name);
  }
  const std::string_view str_raw{sp.substr(kst_name, cur.st_pos - kst_name)};
  if (!fn_name_valid(str_raw)) {
    return fn_fail_scan(cur, kst_name);
  }
  if (b_end) {
    fn_skip_ws(cur);
    if (cur.st_pos >= sp.size() || sp[cur.st_pos] != '>') {
      return fn_fail_scan(cur, cur.st_pos);
    }
    ++cur.st_pos;
    if (cur.vec_open.empty() || cur.vec_open.back() != str_raw) {
      return fn_fail_scan(cur, kst_name);
    }
    cur.vec_open.pop_back();
    cur.str_name = fn_local_of(cur, str_raw, false);
    cur.i_depth -= 1;
    cur.i_depth_event = cur.i_depth;
    if (cur.i_depth == 0) {
      cur.b_root_closed = true;
    }
    return Result<XmlKind>{XmlKind::eEndElem};
  }
  cur.i_depth_event = cur.i_depth;
  cur.i_depth += 1;
  if (cur.i_depth > kiXmlDepthMax) {
    return fn_fail_scan(cur, kst_name);
  }
  cur.b_saw_root = true;
  cur.vec_attrs.clear();
  fn_skip_ws(cur);
  while (cur.st_pos < sp.size() && sp[cur.st_pos] != '>' &&
         sp[cur.st_pos] != '/') {
    const std::size_t kst_attr{cur.st_pos};
    while (cur.st_pos < sp.size() && sp[cur.st_pos] != '=' &&
           sp[cur.st_pos] != '>' && !fn_is_ws(sp[cur.st_pos])) {
      ++cur.st_pos;
    }
    if (cur.st_pos == kst_attr || cur.st_pos - kst_attr > kStNameMax) {
      return fn_fail_scan(cur, kst_attr);
    }
    const std::string_view str_attr{
        sp.substr(kst_attr, cur.st_pos - kst_attr)};
    if (!fn_name_valid(str_attr)) {
      return fn_fail_scan(cur, kst_attr);
    }
    if (fn_attr_slot(cur, str_attr) != nullptr) {
      return fn_fail_scan(cur, kst_attr);
    }
    fn_skip_ws(cur);
    if (cur.st_pos >= sp.size() || sp[cur.st_pos] != '=') {
      return fn_fail_scan(cur, cur.st_pos);
    }
    ++cur.st_pos;
    fn_skip_ws(cur);
    if (cur.st_pos >= sp.size() ||
        (sp[cur.st_pos] != '"' && sp[cur.st_pos] != '\'')) {
      return fn_fail_scan(cur, cur.st_pos);
    }
    cur.vec_attrs.emplace_back(str_attr, std::string{});
    if (!fn_scan_quoted(cur, cur.vec_attrs.back().second)) {
      return fn_fail_scan(cur, kst_attr);
    }
    if (cur.st_pos < sp.size() && fn_is_ws(sp[cur.st_pos])) {
      fn_skip_ws(cur);
    } else if (cur.st_pos >= sp.size() ||
               (sp[cur.st_pos] != '>' && sp[cur.st_pos] != '/')) {
      return fn_fail_scan(cur, cur.st_pos);
    }
  }
  if (cur.st_pos >= sp.size()) {
    return fn_fail_scan(cur, cur.st_pos);
  }
  fn_ns_push(cur);
  cur.str_name = fn_local_of(cur, str_raw, false);
  if (sp[cur.st_pos] == '/') {
    ++cur.st_pos;
    if (cur.st_pos >= sp.size() || sp[cur.st_pos] != '>') {
      return fn_fail_scan(cur, cur.st_pos);
    }
    ++cur.st_pos;
    cur.i_depth -= 1;
    cur.b_elem_empty = true;
    if (cur.i_depth == 0) {
      cur.b_root_closed = true;
    }
  } else {
    ++cur.st_pos;
    cur.vec_open.push_back(str_raw);
  }
  return Result<XmlKind>{XmlKind::eElem};
}

auto xml_local_name(const XmlCursor& cur) -> std::string_view {
  return cur.str_name;
}

auto xml_value(const XmlCursor& cur) -> std::string_view {
  return cur.str_value;
}

auto xml_attr(const XmlCursor& cur, std::string_view str_name)
    -> std::optional<std::string> {
  for (const auto& pair_a : cur.vec_attrs) {
    if (fn_local_of(cur, pair_a.first, true) == str_name) {
      return std::optional<std::string>{pair_a.second};
    }
  }
  return std::nullopt;
}

auto xml_attr_view(const XmlCursor& cur, std::string_view str_name)
    -> std::optional<std::string_view> {
  for (const auto& pair_a : cur.vec_attrs) {
    if (fn_local_of(cur, pair_a.first, true) == str_name) {
      return std::optional<std::string_view>{pair_a.second};
    }
  }
  return std::nullopt;
}

auto xml_depth(const XmlCursor& cur) -> int {
  return cur.i_depth_event;
}

auto xml_empty(const XmlCursor& cur) -> bool {
  return cur.b_elem_empty;
}

auto xml_had_error(const XmlCursor& cur) -> bool {
  return cur.b_bad;
}

auto xml_attr_pick3(const XmlCursor& cur, std::string_view str_a,
                    std::string_view str_b, std::string_view str_c)
    -> XmlPick3 {
  XmlPick3 pick;
  for (const auto& pair_a : cur.vec_attrs) {
    const std::string_view str_attr{fn_local_of(cur, pair_a.first, true)};
    if (!pick.opt_a.has_value() && str_attr == str_a) {
      pick.opt_a = std::optional<std::string_view>{pair_a.second};
    } else if (!pick.opt_b.has_value() && str_attr == str_b) {
      pick.opt_b = std::optional<std::string_view>{pair_a.second};
    } else if (!pick.opt_c.has_value() && str_attr == str_c) {
      pick.opt_c = std::optional<std::string_view>{pair_a.second};
    }
    if (pick.opt_a.has_value() && pick.opt_b.has_value() &&
        pick.opt_c.has_value()) {
      break;
    }
  }
  return pick;
}

}
