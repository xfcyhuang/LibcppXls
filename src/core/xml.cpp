module cppxls.core;

import std;

namespace cppxls::core {

namespace {

constexpr std::size_t kStNameMax{50000};
constexpr std::string_view kStrXmlNs{"http://www.w3.org/XML/1998/namespace"};
constexpr std::string_view kStrXmlnsNs{"http://www.w3.org/2000/xmlns/"};

auto fn_is_ws(char ch_in) -> bool {
  return ch_in == ' ' || ch_in == '\t' || ch_in == '\r' || ch_in == '\n';
}

[[nodiscard]] auto fn_ieq_ascii(std::string_view str_a, std::string_view str_b)
    -> bool {
  if (str_a.size() != str_b.size()) {
    return false;
  }
  for (std::size_t st_i{0}; st_i < str_a.size(); ++st_i) {
    char ch_a{str_a[st_i]};
    char ch_b{str_b[st_i]};
    if (ch_a >= 'A' && ch_a <= 'Z') {
      ch_a = static_cast<char>(ch_a - 'A' + 'a');
    }
    if (ch_b >= 'A' && ch_b <= 'Z') {
      ch_b = static_cast<char>(ch_b - 'A' + 'a');
    }
    if (ch_a != ch_b) {
      return false;
    }
  }
  return true;
}

auto fn_ns_push(XmlCursor& cur_scan) -> void {
  for (const auto& pair_a : cur_scan.vec_attrs) {
    if (!pair_a.first.starts_with("xmlns:")) {
      continue;
    }
    const std::string_view str_prefix{pair_a.first.substr(6)};
    if (str_prefix.empty() || str_prefix.find(':') != std::string_view::npos ||
        str_prefix == "xml" || str_prefix == "xmlns" || pair_a.second.empty() ||
        pair_a.second == kStrXmlNs || pair_a.second == kStrXmlnsNs) {
      continue;
    }
    cur_scan.vec_ns.emplace_back(str_prefix, cur_scan.i4_depth);
  }
}

auto fn_ns_pop(XmlCursor& cur_scan) -> void {
  while (!cur_scan.vec_ns.empty() &&
         cur_scan.vec_ns.back().second > cur_scan.i4_depth) {
    cur_scan.vec_ns.pop_back();
  }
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
  const auto opt_first{utf8_next(str_raw, st_pos)};
  if (!opt_first || !fn_name_start_ok(*opt_first)) {
    return false;
  }
  while (st_pos < str_raw.size()) {
    const auto opt_cp{utf8_next(str_raw, st_pos)};
    if (!opt_cp || !fn_name_char_ok(*opt_cp)) {
      return false;
    }
  }
  return true;
}

[[nodiscard]] auto fn_cdata_valid(std::string_view str_in, std::size_t& st_pos)
    -> bool {
  while (st_pos < str_in.size()) {
    const std::size_t st_at{st_pos};
    const auto opt_cp{utf8_next(str_in, st_pos)};
    if (!opt_cp || !xml_char_ok(*opt_cp)) {
      st_pos = st_at;
      return false;
    }
  }
  return true;
}

auto fn_char_step(std::string_view str_source, std::size_t& st_pos) -> bool {
  const unsigned char u1_c{static_cast<unsigned char>(str_source[st_pos])};
  if (u1_c >= 0x80) {
    const auto opt_cp{utf8_next(str_source, st_pos)};
    return opt_cp && xml_char_ok(*opt_cp);
  }
  if (u1_c < 0x20 && u1_c != 0x09 && u1_c != 0x0A && u1_c != 0x0D) {
    return false;
  }
  ++st_pos;
  return true;
}

auto fn_text_valid(std::string_view str_t) -> bool {
  std::size_t st_pos{0};
  while (st_pos < str_t.size()) {
    const unsigned char u1_c{static_cast<unsigned char>(str_t[st_pos])};
    if (u1_c >= 0x80) {
      if (!fn_char_step(str_t, st_pos)) {
        return false;
      }
      continue;
    }
    if (u1_c < 0x20 && u1_c != 0x09 && u1_c != 0x0A && u1_c != 0x0D) {
      return false;
    }
    if (u1_c == ']' && str_t.size() - st_pos >= 3 && str_t[st_pos + 1] == ']' &&
        str_t[st_pos + 2] == '>') {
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

auto fn_skip_ws(XmlCursor& cur_scan) -> void {
  while (cur_scan.st_pos < cur_scan.str_rest.size() &&
         fn_is_ws(cur_scan.str_rest[cur_scan.st_pos])) {
    ++cur_scan.st_pos;
  }
}

auto fn_entity(XmlCursor& cur_scan, std::string& str_dec) -> bool {
  const std::string_view str_rest{cur_scan.str_rest};
  std::size_t& st_pos{cur_scan.st_pos};
  if (str_rest.compare(st_pos, 3, "lt;") == 0) {
    str_dec.push_back('<');
    st_pos += 3;
    return true;
  }
  if (str_rest.compare(st_pos, 3, "gt;") == 0) {
    str_dec.push_back('>');
    st_pos += 3;
    return true;
  }
  if (str_rest.compare(st_pos, 4, "amp;") == 0) {
    str_dec.push_back('&');
    st_pos += 4;
    return true;
  }
  if (str_rest.compare(st_pos, 5, "quot;") == 0) {
    str_dec.push_back('"');
    st_pos += 5;
    return true;
  }
  if (str_rest.compare(st_pos, 5, "apos;") == 0) {
    str_dec.push_back('\'');
    st_pos += 5;
    return true;
  }
  if (st_pos >= str_rest.size() || str_rest[st_pos] != '#') {
    return false;
  }
  const bool b_hex{st_pos + 1 < str_rest.size() && str_rest[st_pos + 1] == 'x'};
  st_pos += b_hex ? 2 : 1;
  std::uint32_t u4_cp{0};
  std::size_t st_digits{0};
  while (st_pos < str_rest.size()) {
    const char ch_cur{str_rest[st_pos]};
    int i4_digit{0};
    if (ch_cur >= '0' && ch_cur <= '9') {
      i4_digit = ch_cur - '0';
    } else if (b_hex && ch_cur >= 'a' && ch_cur <= 'f') {
      i4_digit = ch_cur - 'a' + 10;
    } else if (b_hex && ch_cur >= 'A' && ch_cur <= 'F') {
      i4_digit = ch_cur - 'A' + 10;
    } else {
      break;
    }
    if (u4_cp <= 0x10FFFF) {
      u4_cp =
          u4_cp * (b_hex ? 16u : 10u) + static_cast<std::uint32_t>(i4_digit);
    }
    ++st_pos;
    ++st_digits;
  }
  if (st_digits == 0 || !xml_char_ok(u4_cp)) {
    return false;
  }
  if (st_pos >= str_rest.size() || str_rest[st_pos] != ';') {
    return false;
  }
  ++st_pos;
  utf8_push(str_dec, u4_cp);
  return true;
}

auto fn_scan_quoted(XmlCursor& cur_scan, std::string& str_dec) -> bool {
  const std::string_view str_rest{cur_scan.str_rest};
  const char ch_quote{str_rest[cur_scan.st_pos]};
  ++cur_scan.st_pos;
  while (cur_scan.st_pos < str_rest.size()) {
    const char ch_cur{str_rest[cur_scan.st_pos]};
    if (ch_cur == ch_quote) {
      ++cur_scan.st_pos;
      return true;
    }
    if (ch_cur == '<') {
      return false;
    }
    if (ch_cur == '&') {
      ++cur_scan.st_pos;
      if (!fn_entity(cur_scan, str_dec)) {
        return false;
      }
      continue;
    }
    if (ch_cur == '\t' || ch_cur == '\n' || ch_cur == '\r') {
      const bool b_crlf{ch_cur == '\r' &&
                        cur_scan.st_pos + 1 < str_rest.size() &&
                        str_rest[cur_scan.st_pos + 1] == '\n'};
      str_dec.push_back(' ');
      cur_scan.st_pos += b_crlf ? 2 : 1;
      continue;
    }
    const unsigned char u1_c{static_cast<unsigned char>(ch_cur)};
    if (u1_c < 0x80) {
      if (u1_c < 0x20) {
        return false;
      }
      str_dec.push_back(ch_cur);
      ++cur_scan.st_pos;
      continue;
    }
    const std::size_t st_at{cur_scan.st_pos};
    if (!fn_char_step(str_rest, cur_scan.st_pos)) {
      return false;
    }
    str_dec.append(str_rest.substr(st_at, cur_scan.st_pos - st_at));
  }
  return false;
}

auto fn_attr_slot(XmlCursor& cur_scan, std::string_view str_name)
    -> std::string* {
  for (auto& pair_a : cur_scan.vec_attrs) {
    if (pair_a.first == str_name) {
      return &pair_a.second;
    }
  }
  return nullptr;
}

auto fn_fail_scan(XmlCursor& cur_scan, std::size_t st_where)
    -> std::unexpected<Error> {
  cur_scan.b_bad = true;
  std::array<char, 24> arr_buf{};
  const auto res_num{
      std::to_chars(arr_buf.data(), std::to_address(arr_buf.end()), st_where)};
  return fail(ErrorCode::kParse,
              std::string{"xml: parse error at offset "} +
                  std::string_view{
                      arr_buf.data(),
                      static_cast<std::size_t>(res_num.ptr - arr_buf.data())});
}

auto fn_doc_start(std::string_view str_doc) -> std::size_t {
  const bool b_bom{str_doc.size() >= 3 &&
                   static_cast<unsigned char>(str_doc[0]) == 0xEF &&
                   static_cast<unsigned char>(str_doc[1]) == 0xBB &&
                   static_cast<unsigned char>(str_doc[2]) == 0xBF};
  return b_bom ? 3 : 0;
}

auto fn_scan_comment(XmlCursor& cur_scan) -> Result<XmlKind> {
  const std::string_view str_rest{cur_scan.str_rest};
  cur_scan.st_pos += 4;
  while (cur_scan.st_pos < str_rest.size()) {
    if (str_rest[cur_scan.st_pos] == '-') {
      if (cur_scan.st_pos + 2 < str_rest.size() &&
          str_rest[cur_scan.st_pos + 1] == '-' &&
          str_rest[cur_scan.st_pos + 2] == '>') {
        cur_scan.st_pos += 3;
        return Result<XmlKind>{XmlKind::eNone};
      }
      if (cur_scan.st_pos + 1 < str_rest.size() &&
          str_rest[cur_scan.st_pos + 1] == '-') {
        break;
      }
      ++cur_scan.st_pos;
      continue;
    }
    if (!fn_char_step(str_rest, cur_scan.st_pos)) {
      break;
    }
  }
  return fn_fail_scan(cur_scan, cur_scan.st_pos);
}

[[nodiscard]] auto fn_decl_quote(XmlCursor& cur_scan, std::string_view str_key)
    -> char {
  const std::string_view str_rest{cur_scan.str_rest};
  if (str_rest.compare(cur_scan.st_pos, str_key.size(), str_key) != 0) {
    return '\0';
  }
  cur_scan.st_pos += str_key.size();
  fn_skip_ws(cur_scan);
  if (cur_scan.st_pos >= str_rest.size() || str_rest[cur_scan.st_pos] != '=') {
    return '\0';
  }
  ++cur_scan.st_pos;
  fn_skip_ws(cur_scan);
  if (cur_scan.st_pos >= str_rest.size() ||
      (str_rest[cur_scan.st_pos] != '"' && str_rest[cur_scan.st_pos] != '\'')) {
    return '\0';
  }
  const char ch_quote{str_rest[cur_scan.st_pos]};
  ++cur_scan.st_pos;
  return ch_quote;
}

auto fn_scan_decl(XmlCursor& cur_scan) -> Result<XmlKind> {
  const std::string_view str_rest{cur_scan.str_rest};
  const std::size_t st_at{cur_scan.st_pos};
  cur_scan.st_pos += 5;
  if (cur_scan.st_pos >= str_rest.size() ||
      !fn_is_ws(str_rest[cur_scan.st_pos])) {
    return fn_fail_scan(cur_scan, st_at);
  }
  fn_skip_ws(cur_scan);
  const char ch_quote_version{fn_decl_quote(cur_scan, "version")};
  const std::size_t st_major{cur_scan.st_pos};
  while (cur_scan.st_pos < str_rest.size() &&
         str_rest[cur_scan.st_pos] >= '0' && str_rest[cur_scan.st_pos] <= '9') {
    ++cur_scan.st_pos;
  }
  if (ch_quote_version == '\0' || cur_scan.st_pos - st_major != 1 ||
      str_rest[st_major] != '1' || cur_scan.st_pos >= str_rest.size() ||
      str_rest[cur_scan.st_pos] != '.') {
    return fn_fail_scan(cur_scan, st_at);
  }
  ++cur_scan.st_pos;
  const std::size_t st_minor{cur_scan.st_pos};
  while (cur_scan.st_pos < str_rest.size() &&
         str_rest[cur_scan.st_pos] >= '0' && str_rest[cur_scan.st_pos] <= '9') {
    ++cur_scan.st_pos;
  }
  if (cur_scan.st_pos == st_minor || cur_scan.st_pos >= str_rest.size() ||
      str_rest[cur_scan.st_pos] != ch_quote_version) {
    return fn_fail_scan(cur_scan, st_at);
  }
  ++cur_scan.st_pos;
  if (cur_scan.st_pos >= str_rest.size()) {
    return fn_fail_scan(cur_scan, st_at);
  }
  if (!fn_is_ws(str_rest[cur_scan.st_pos])) {
    if (str_rest.compare(cur_scan.st_pos, 2, "?>") != 0) {
      return fn_fail_scan(cur_scan, st_at);
    }
    cur_scan.st_pos += 2;
    return Result<XmlKind>{XmlKind::eNone};
  }
  fn_skip_ws(cur_scan);
  if (str_rest.compare(cur_scan.st_pos, 8, "encoding") == 0) {
    const char ch_quote_encoding{fn_decl_quote(cur_scan, "encoding")};
    const std::size_t st_enc{cur_scan.st_pos};
    while (ch_quote_encoding != '\0' && cur_scan.st_pos < str_rest.size() &&
           ((str_rest[cur_scan.st_pos] >= 'A' &&
             str_rest[cur_scan.st_pos] <= 'Z') ||
            (str_rest[cur_scan.st_pos] >= 'a' &&
             str_rest[cur_scan.st_pos] <= 'z') ||
            (str_rest[cur_scan.st_pos] >= '0' &&
             str_rest[cur_scan.st_pos] <= '9') ||
            str_rest[cur_scan.st_pos] == '.' ||
            str_rest[cur_scan.st_pos] == '_' ||
            str_rest[cur_scan.st_pos] == '-')) {
      ++cur_scan.st_pos;
    }
    const std::string_view str_enc{
        str_rest.substr(st_enc, cur_scan.st_pos - st_enc)};
    if (ch_quote_encoding == '\0' || cur_scan.st_pos >= str_rest.size() ||
        str_rest[cur_scan.st_pos] != ch_quote_encoding ||
        (!fn_ieq_ascii(str_enc, "utf-8") && !fn_ieq_ascii(str_enc, "utf8"))) {
      return fn_fail_scan(cur_scan, st_at);
    }
    ++cur_scan.st_pos;
    if (cur_scan.st_pos >= str_rest.size()) {
      return fn_fail_scan(cur_scan, st_at);
    }
    if (!fn_is_ws(str_rest[cur_scan.st_pos])) {
      if (str_rest.compare(cur_scan.st_pos, 2, "?>") != 0) {
        return fn_fail_scan(cur_scan, st_at);
      }
      cur_scan.st_pos += 2;
      return Result<XmlKind>{XmlKind::eNone};
    }
    fn_skip_ws(cur_scan);
  }
  if (str_rest.compare(cur_scan.st_pos, 10, "standalone") == 0) {
    const char ch_quote_standalone{fn_decl_quote(cur_scan, "standalone")};
    const bool b_yes{str_rest.compare(cur_scan.st_pos, 3, "yes") == 0};
    const bool b_no{!b_yes && str_rest.compare(cur_scan.st_pos, 2, "no") == 0};
    if (ch_quote_standalone == '\0' || (!b_yes && !b_no)) {
      return fn_fail_scan(cur_scan, st_at);
    }
    cur_scan.st_pos += b_yes ? 3 : 2;
    if (cur_scan.st_pos >= str_rest.size() ||
        str_rest[cur_scan.st_pos] != ch_quote_standalone) {
      return fn_fail_scan(cur_scan, st_at);
    }
    ++cur_scan.st_pos;
  }
  fn_skip_ws(cur_scan);
  if (str_rest.compare(cur_scan.st_pos, 2, "?>") != 0) {
    return fn_fail_scan(cur_scan, st_at);
  }
  cur_scan.st_pos += 2;
  return Result<XmlKind>{XmlKind::eNone};
}

auto fn_scan_pi(XmlCursor& cur_scan) -> Result<XmlKind> {
  const std::string_view str_rest{cur_scan.str_rest};
  const std::size_t st_at{cur_scan.st_pos};
  cur_scan.st_pos += 2;
  const std::size_t st_target{cur_scan.st_pos};
  while (cur_scan.st_pos < str_rest.size() &&
         str_rest[cur_scan.st_pos] != '?' && str_rest[cur_scan.st_pos] != '>' &&
         !fn_is_ws(str_rest[cur_scan.st_pos])) {
    ++cur_scan.st_pos;
  }
  const std::string_view str_target{
      str_rest.substr(st_target, cur_scan.st_pos - st_target)};
  if (str_target.empty() || str_target.size() > kStNameMax ||
      (str_target.size() == 3 && fn_ieq_ascii(str_target, "xml")) ||
      !fn_name_valid(str_target)) {
    return fn_fail_scan(cur_scan, st_at);
  }
  if (str_rest.compare(cur_scan.st_pos, 2, "?>") == 0) {
    cur_scan.st_pos += 2;
    return Result<XmlKind>{XmlKind::eNone};
  }
  if (cur_scan.st_pos >= str_rest.size() ||
      !fn_is_ws(str_rest[cur_scan.st_pos])) {
    return fn_fail_scan(cur_scan, st_at);
  }
  fn_skip_ws(cur_scan);
  while (cur_scan.st_pos < str_rest.size()) {
    if (str_rest[cur_scan.st_pos] == '?' &&
        cur_scan.st_pos + 1 < str_rest.size() &&
        str_rest[cur_scan.st_pos + 1] == '>') {
      cur_scan.st_pos += 2;
      return Result<XmlKind>{XmlKind::eNone};
    }
    if (!fn_char_step(str_rest, cur_scan.st_pos)) {
      break;
    }
  }
  return fn_fail_scan(cur_scan, cur_scan.st_pos);
}

auto fn_scan_text(XmlCursor& cur_scan) -> Result<XmlKind> {
  const std::string_view str_rest{cur_scan.str_rest};
  const std::size_t st_start{cur_scan.st_pos};
  std::size_t st_scan{cur_scan.st_pos};
  bool b_entity{false};
  while (st_scan < str_rest.size() && str_rest[st_scan] != '<') {
    if (str_rest[st_scan] == '&') {
      b_entity = true;
    }
    ++st_scan;
  }
  if (st_scan >= str_rest.size()) {
    return fn_fail_scan(cur_scan, st_start);
  }
  const std::string_view str_raw{str_rest.substr(st_start, st_scan - st_start)};
  const auto fn_root_outside = [&](std::string_view str_t) -> Result<XmlKind> {
    for (const char ch_in : str_t) {
      if (!fn_is_ws(ch_in)) {
        return fn_fail_scan(cur_scan, st_start);
      }
    }
    return Result<XmlKind>{XmlKind::eNone};
  };
  if (!b_entity && !fn_has_cr(str_raw)) {
    cur_scan.st_pos = st_scan;
    if (!fn_text_valid(str_raw)) {
      return fn_fail_scan(cur_scan, st_start);
    }
    if (!cur_scan.b_saw_root) {
      return fn_root_outside(str_raw);
    }
    cur_scan.str_value = str_raw;
    cur_scan.i4_depth_event = cur_scan.i4_depth;
    return Result<XmlKind>{XmlKind::eText};
  }
  cur_scan.str_text.clear();
  std::size_t st_p{st_start};
  std::size_t st_plain{st_start};
  while (st_p < st_scan) {
    if (str_rest[st_p] != '&') {
      ++st_p;
      continue;
    }
    fn_append_norm(cur_scan.str_text,
                   str_rest.substr(st_plain, st_p - st_plain));
    cur_scan.st_pos = st_p + 1;
    if (!fn_entity(cur_scan, cur_scan.str_text)) {
      return fn_fail_scan(cur_scan, st_p);
    }
    st_p = cur_scan.st_pos;
    st_plain = st_p;
  }
  fn_append_norm(cur_scan.str_text,
                 str_rest.substr(st_plain, st_scan - st_plain));
  cur_scan.st_pos = st_scan;
  if (!cur_scan.b_saw_root) {
    return fn_root_outside(cur_scan.str_text);
  }
  if (!fn_text_valid(cur_scan.str_text)) {
    return fn_fail_scan(cur_scan, st_start);
  }
  cur_scan.str_value = cur_scan.str_text;
  cur_scan.i4_depth_event = cur_scan.i4_depth;
  return Result<XmlKind>{XmlKind::eText};
}

auto fn_scan_cdata(XmlCursor& cur_scan) -> Result<XmlKind> {
  const std::string_view str_rest{cur_scan.str_rest};
  if (!cur_scan.b_saw_root || cur_scan.b_root_closed) {
    return fn_fail_scan(cur_scan, cur_scan.st_pos);
  }
  cur_scan.st_pos += 9;
  const std::size_t st_start{cur_scan.st_pos};
  while (cur_scan.st_pos + 2 < str_rest.size() &&
         !(str_rest[cur_scan.st_pos] == ']' &&
           str_rest[cur_scan.st_pos + 1] == ']' &&
           str_rest[cur_scan.st_pos + 2] == '>')) {
    ++cur_scan.st_pos;
  }
  if (cur_scan.st_pos + 2 >= str_rest.size()) {
    return fn_fail_scan(cur_scan, cur_scan.st_pos);
  }
  const std::string_view str_cdata{
      str_rest.substr(st_start, cur_scan.st_pos - st_start)};
  std::size_t st_bad{0};
  if (!fn_cdata_valid(str_cdata, st_bad)) {
    return fn_fail_scan(cur_scan, st_start + st_bad);
  }
  cur_scan.st_pos += 3;
  cur_scan.str_text.clear();
  fn_append_norm(cur_scan.str_text, str_cdata);
  cur_scan.str_value = cur_scan.str_text;
  cur_scan.i4_depth_event = cur_scan.i4_depth;
  return Result<XmlKind>{XmlKind::eText};
}

[[nodiscard]] auto fn_scan_tag_name(XmlCursor& cur_scan, bool b_end,
                                    std::size_t& st_name)
    -> Result<std::string_view> {
  const std::string_view str_rest{cur_scan.str_rest};
  cur_scan.st_pos += b_end ? 2 : 1;
  const std::size_t st_name_start{cur_scan.st_pos};
  st_name = st_name_start;
  while (cur_scan.st_pos < str_rest.size() &&
         str_rest[cur_scan.st_pos] != '>' && str_rest[cur_scan.st_pos] != '/' &&
         !fn_is_ws(str_rest[cur_scan.st_pos])) {
    ++cur_scan.st_pos;
  }
  if (cur_scan.st_pos == st_name_start ||
      cur_scan.st_pos - st_name_start > kStNameMax ||
      cur_scan.st_pos >= str_rest.size()) {
    return fn_fail_scan(cur_scan, st_name_start);
  }
  const std::string_view str_raw{
      str_rest.substr(st_name_start, cur_scan.st_pos - st_name_start)};
  if (!fn_name_valid(str_raw)) {
    return fn_fail_scan(cur_scan, st_name_start);
  }
  return str_raw;
}

auto fn_scan_end_tag(XmlCursor& cur_scan, std::string_view str_raw,
                     std::size_t st_name) -> Result<XmlKind> {
  const std::string_view str_rest{cur_scan.str_rest};
  fn_skip_ws(cur_scan);
  if (cur_scan.st_pos >= str_rest.size() || str_rest[cur_scan.st_pos] != '>') {
    return fn_fail_scan(cur_scan, cur_scan.st_pos);
  }
  ++cur_scan.st_pos;
  if (cur_scan.vec_open.empty() || cur_scan.vec_open.back() != str_raw) {
    return fn_fail_scan(cur_scan, st_name);
  }
  cur_scan.vec_open.pop_back();
  cur_scan.str_name = fn_local_of(cur_scan, str_raw, false);
  cur_scan.i4_depth -= 1;
  cur_scan.i4_depth_event = cur_scan.i4_depth;
  if (cur_scan.i4_depth == 0) {
    cur_scan.b_root_closed = true;
  }
  return Result<XmlKind>{XmlKind::eEndElem};
}

[[nodiscard]] auto fn_scan_attrs(XmlCursor& cur_scan) -> Result<void> {
  const std::string_view str_rest{cur_scan.str_rest};
  while (cur_scan.st_pos < str_rest.size() &&
         str_rest[cur_scan.st_pos] != '>' && str_rest[cur_scan.st_pos] != '/') {
    const std::size_t st_attr{cur_scan.st_pos};
    while (cur_scan.st_pos < str_rest.size() &&
           str_rest[cur_scan.st_pos] != '=' &&
           str_rest[cur_scan.st_pos] != '>' &&
           !fn_is_ws(str_rest[cur_scan.st_pos])) {
      ++cur_scan.st_pos;
    }
    if (cur_scan.st_pos == st_attr || cur_scan.st_pos - st_attr > kStNameMax) {
      return fn_fail_scan(cur_scan, st_attr);
    }
    const std::string_view str_attr{
        str_rest.substr(st_attr, cur_scan.st_pos - st_attr)};
    if (!fn_name_valid(str_attr)) {
      return fn_fail_scan(cur_scan, st_attr);
    }
    if (fn_attr_slot(cur_scan, str_attr) != nullptr) {
      return fn_fail_scan(cur_scan, st_attr);
    }
    fn_skip_ws(cur_scan);
    if (cur_scan.st_pos >= str_rest.size() ||
        str_rest[cur_scan.st_pos] != '=') {
      return fn_fail_scan(cur_scan, cur_scan.st_pos);
    }
    ++cur_scan.st_pos;
    fn_skip_ws(cur_scan);
    if (cur_scan.st_pos >= str_rest.size() ||
        (str_rest[cur_scan.st_pos] != '"' &&
         str_rest[cur_scan.st_pos] != '\'')) {
      return fn_fail_scan(cur_scan, cur_scan.st_pos);
    }
    cur_scan.vec_attrs.emplace_back(str_attr, std::string{});
    if (!fn_scan_quoted(cur_scan, cur_scan.vec_attrs.back().second)) {
      return fn_fail_scan(cur_scan, st_attr);
    }
    if (cur_scan.st_pos < str_rest.size() &&
        fn_is_ws(str_rest[cur_scan.st_pos])) {
      fn_skip_ws(cur_scan);
    } else if (cur_scan.st_pos >= str_rest.size() ||
               (str_rest[cur_scan.st_pos] != '>' &&
                str_rest[cur_scan.st_pos] != '/')) {
      return fn_fail_scan(cur_scan, cur_scan.st_pos);
    }
  }
  if (cur_scan.st_pos >= str_rest.size()) {
    return fn_fail_scan(cur_scan, cur_scan.st_pos);
  }
  return {};
}

auto fn_scan_start_tag(XmlCursor& cur_scan, std::string_view str_raw,
                       std::size_t st_name) -> Result<XmlKind> {
  const std::string_view str_rest{cur_scan.str_rest};
  cur_scan.i4_depth_event = cur_scan.i4_depth;
  cur_scan.i4_depth += 1;
  if (cur_scan.i4_depth > kI4XmlDepthMax) {
    return fn_fail_scan(cur_scan, st_name);
  }
  cur_scan.b_saw_root = true;
  cur_scan.vec_attrs.clear();
  fn_skip_ws(cur_scan);
  if (const auto res_attrs{fn_scan_attrs(cur_scan)}; !res_attrs) {
    return std::unexpected{res_attrs.error()};
  }
  fn_ns_push(cur_scan);
  cur_scan.str_name = fn_local_of(cur_scan, str_raw, false);
  if (str_rest[cur_scan.st_pos] == '/') {
    ++cur_scan.st_pos;
    if (cur_scan.st_pos >= str_rest.size() ||
        str_rest[cur_scan.st_pos] != '>') {
      return fn_fail_scan(cur_scan, cur_scan.st_pos);
    }
    ++cur_scan.st_pos;
    cur_scan.i4_depth -= 1;
    cur_scan.b_elem_empty = true;
    if (cur_scan.i4_depth == 0) {
      cur_scan.b_root_closed = true;
    }
  } else {
    ++cur_scan.st_pos;
    cur_scan.vec_open.push_back(str_raw);
  }
  return Result<XmlKind>{XmlKind::eElem};
}

}

[[nodiscard]] auto utf8_next(std::string_view str_in, std::size_t& st_pos)
    -> std::optional<std::uint32_t> {
  const unsigned char u1_lead{static_cast<unsigned char>(str_in[st_pos])};
  if (u1_lead < 0x80) {
    ++st_pos;
    return static_cast<std::uint32_t>(u1_lead);
  }
  std::size_t st_len{0};
  std::uint32_t u4_cp{0};
  std::uint32_t u4_min{0};
  if (u1_lead >= 0xC2 && u1_lead <= 0xDF) {
    st_len = 2;
    u4_cp = u1_lead & 0x1F;
    u4_min = 0x80;
  } else if (u1_lead >= 0xE0 && u1_lead <= 0xEF) {
    st_len = 3;
    u4_cp = u1_lead & 0x0F;
    u4_min = 0x800;
  } else if (u1_lead >= 0xF0 && u1_lead <= 0xF4) {
    st_len = 4;
    u4_cp = u1_lead & 0x07;
    u4_min = 0x10000;
  } else {
    return std::nullopt;
  }
  if (st_pos + st_len > str_in.size()) {
    return std::nullopt;
  }
  for (std::size_t st_j{1}; st_j < st_len; ++st_j) {
    const unsigned char u1_c{static_cast<unsigned char>(str_in[st_pos + st_j])};
    if ((u1_c & 0xC0) != 0x80) {
      return std::nullopt;
    }
    u4_cp = (u4_cp << 6) | (u1_c & 0x3F);
  }
  if (u4_cp < u4_min || u4_cp > 0x10FFFF ||
      (u4_cp >= 0xD800 && u4_cp <= 0xDFFF)) {
    return std::nullopt;
  }
  st_pos += st_len;
  return u4_cp;
}

auto xml_char_ok(std::uint32_t u4_cp) -> bool {
  return u4_cp == 0x09 || u4_cp == 0x0A || u4_cp == 0x0D ||
         (u4_cp >= 0x20 && u4_cp <= 0xD7FF) ||
         (u4_cp >= 0xE000 && u4_cp <= 0xFFFD) ||
         (u4_cp >= 0x10000 && u4_cp <= 0x10FFFF);
}

auto xml_open(std::span<const std::byte> sp_xml) -> Result<XmlCursor> {
  if (sp_xml.empty()) {
    return fail(ErrorCode::kParse, "xml: empty document");
  }
  XmlCursor cur_out{};
  cur_out.vec_data.assign(sp_xml.begin(), sp_xml.end());
  cur_out.str_rest =
      std::string_view{reinterpret_cast<const char*>(cur_out.vec_data.data()),
                       cur_out.vec_data.size()};
  cur_out.st_pos = fn_doc_start(cur_out.str_rest);
  return cur_out;
}

auto xml_next(XmlCursor& cur_scan) -> Result<XmlKind> {
  const std::string_view str_rest{cur_scan.str_rest};
  fn_ns_pop(cur_scan);
  if (cur_scan.b_root_closed) {
    fn_skip_ws(cur_scan);
    if (cur_scan.st_pos >= str_rest.size()) {
      return Result<XmlKind>{XmlKind::eEnd};
    }
  }
  if (cur_scan.b_bad) {
    return fail(ErrorCode::kParse, "xml: parse error");
  }
  if (cur_scan.st_pos >= str_rest.size()) {
    cur_scan.b_bad = true;
    return fail(ErrorCode::kParse, "xml: parse error");
  }
  cur_scan.str_name = std::string_view{};
  cur_scan.str_value = std::string_view{};
  cur_scan.b_elem_empty = false;
  if (str_rest[cur_scan.st_pos] != '<') {
    if (cur_scan.b_root_closed) {
      return fn_fail_scan(cur_scan, cur_scan.st_pos);
    }
    return fn_scan_text(cur_scan);
  }
  if (str_rest.compare(cur_scan.st_pos, 4, "<!--") == 0) {
    return fn_scan_comment(cur_scan);
  }
  if (str_rest.compare(cur_scan.st_pos, 9, "<![CDATA[") == 0) {
    return fn_scan_cdata(cur_scan);
  }
  if (str_rest.compare(cur_scan.st_pos, 2, "<?") == 0) {
    if (cur_scan.st_pos == fn_doc_start(str_rest) &&
        str_rest.compare(cur_scan.st_pos, 5, "<?xml") == 0 &&
        cur_scan.st_pos + 5 < str_rest.size() &&
        fn_is_ws(str_rest[cur_scan.st_pos + 5])) {
      return fn_scan_decl(cur_scan);
    }
    return fn_scan_pi(cur_scan);
  }
  if (str_rest.compare(cur_scan.st_pos, 9, "<!DOCTYPE") == 0) {
    return fn_fail_scan(cur_scan, cur_scan.st_pos);
  }
  const bool b_end{str_rest.compare(cur_scan.st_pos, 2, "</") == 0};
  if (cur_scan.b_root_closed) {
    return fn_fail_scan(cur_scan, cur_scan.st_pos);
  }
  std::size_t st_name{0};
  auto res_name{fn_scan_tag_name(cur_scan, b_end, st_name)};
  if (!res_name) {
    return std::unexpected{res_name.error()};
  }
  if (b_end) {
    return fn_scan_end_tag(cur_scan, *res_name, st_name);
  }
  return fn_scan_start_tag(cur_scan, *res_name, st_name);
}

}
