#include "core/xml.hpp"

namespace cppxls::core {

namespace {

constexpr std::size_t kStNameMax{1024};

// 嵌套深度上限：封死 int 计数的理论溢出 UB 面（敌意深嵌套输入）
constexpr int kiDepthMax{1000000};

auto fn_is_ws(char ch) -> bool {
  return ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n';
}

auto fn_local_of(std::string_view str_raw) -> std::string_view {
  const std::size_t kst_colon{str_raw.rfind(':')};
  return kst_colon == std::string_view::npos
             ? str_raw
             : str_raw.substr(kst_colon + 1);
}

// XML 1.0 名字字符：ASCII 全表校验 + 多字节首/续字节放行（具体码位
// 交由上游 UTF-8 物理可开性门，见 xlsx 写出校验）
auto fn_name_start_ok(unsigned char u1_c) -> bool {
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

auto fn_name_char_ok(unsigned char u1_c) -> bool {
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

auto fn_name_valid(std::string_view str_raw) -> bool {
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

// 文本合法性：XML 1.0 有效字符 + 无 "]]>"（调用方保证无 '<'）
auto fn_text_valid(std::string_view str_t) -> bool {
  for (std::size_t st_i{0}; st_i < str_t.size(); ++st_i) {
    const unsigned char ku1_c{static_cast<unsigned char>(str_t[st_i])};
    if (ku1_c < 0x20 && ku1_c != 0x09 && ku1_c != 0x0A && ku1_c != 0x0D) {
      return false;
    }
    if (ku1_c == ']' && str_t.size() - st_i >= 3 && str_t[st_i + 1] == ']' &&
        str_t[st_i + 2] == '>') {
      return false;
    }
  }
  return true;
}

auto fn_has_cr(std::string_view str_in) -> bool {
  return str_in.find('\r') != std::string_view::npos;
}

// EOL 规范化（XML 1.0 §2.11）：CRLF/CR -> LF（文本与 CDATA）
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

// 实体解码（cur.st_pos 指向 '&' 后一字符）：五预定义 + 十/十六进制数字
// 引用；代理解区/越界/未定义名一律 false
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
  bool b_hex{false};
  if (st_pos + 1 < sp.size() && (sp[st_pos + 1] == 'x' || sp[st_pos + 1] == 'X')) {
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

// 带引号属性值：实体解码 + 原始空白字符折算为空格（XML 1.0 §3.3.3
// 无条件阶段，字符引用产物保留原字面）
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
      str_dec.push_back(' ');
      ++cur.st_pos;
      continue;
    }
    str_dec.push_back(ch);
    ++cur.st_pos;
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

// 文本 run（至下一 '<'）：无实体无 CR 时零拷贝视图，否则解码 + EOL 规范化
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
  while (st_p < st_scan) {
    const char ch{sp[st_p]};
    if (ch == '&') {
      cur.st_pos = st_p + 1;
      if (!fn_entity(cur, cur.str_text)) {
        return fn_fail_scan(cur, st_p);
      }
      st_p = cur.st_pos;
      continue;
    }
    cur.str_text.push_back(ch);
    ++st_p;
  }
  cur.st_pos = st_scan;
  if (fn_has_cr(cur.str_text)) {
    std::string str_norm;
    fn_append_norm(str_norm, cur.str_text);
    cur.str_text = std::move(str_norm);
  }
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
  if (cur.sp.size() >= 3 && static_cast<unsigned char>(cur.sp[0]) == 0xEF &&
      static_cast<unsigned char>(cur.sp[1]) == 0xBB &&
      static_cast<unsigned char>(cur.sp[2]) == 0xBF) {
    cur.st_pos = 3;
  }
  return cur;
}

auto xml_next(XmlCursor& cur) -> Result<XmlKind> {
  const std::string_view sp{cur.sp};
  if (cur.b_root_closed) {
    fn_skip_ws(cur);
    if (cur.st_pos < sp.size()) {
      return fn_fail_scan(cur, cur.st_pos);
    }
    return Result<XmlKind>{XmlKind::eEnd};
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
    return fn_scan_text(cur);
  }
  if (sp.compare(cur.st_pos, 4, "<!--") == 0) {
    cur.st_pos += 4;
    while (cur.st_pos + 2 < sp.size() &&
           !(sp[cur.st_pos] == '-' && sp[cur.st_pos + 1] == '-' &&
             sp[cur.st_pos + 2] == '>')) {
      ++cur.st_pos;
    }
    if (cur.st_pos + 2 >= sp.size()) {
      return fn_fail_scan(cur, cur.st_pos);
    }
    cur.st_pos += 3;
    return Result<XmlKind>{XmlKind::eNone};
  }
  if (sp.compare(cur.st_pos, 9, "<![CDATA[") == 0) {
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
    cur.st_pos += 3;
    cur.str_text.clear();
    fn_append_norm(cur.str_text, str_cdata);
    cur.str_value = cur.str_text;
    cur.i_depth_event = cur.i_depth;
    return Result<XmlKind>{XmlKind::eText};
  }
  if (sp.compare(cur.st_pos, 2, "<?") == 0) {
    cur.st_pos += 2;
    while (cur.st_pos < sp.size() && sp[cur.st_pos] != '?') {
      ++cur.st_pos;
    }
    if (cur.st_pos >= sp.size() || cur.st_pos + 1 >= sp.size() ||
        sp[cur.st_pos + 1] != '>') {
      return fn_fail_scan(cur, cur.st_pos);
    }
    cur.st_pos += 2;
    return Result<XmlKind>{XmlKind::eNone};
  }
  if (sp.compare(cur.st_pos, 9, "<!DOCTYPE") == 0) {
    return fn_fail_scan(cur, cur.st_pos);
  }
  const bool b_end{sp.compare(cur.st_pos, 2, "</") == 0};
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
    cur.str_name = fn_local_of(str_raw);
    cur.i_depth -= 1;
    cur.i_depth_event = cur.i_depth;
    if (cur.i_depth == 0) {
      cur.b_root_closed = true;
    }
    return Result<XmlKind>{XmlKind::eEndElem};
  }
  cur.str_name = fn_local_of(str_raw);
  cur.i_depth_event = cur.i_depth;
  cur.i_depth += 1;
  if (cur.i_depth > kiDepthMax) {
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
    if (cur.st_pos == kst_attr) {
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
    fn_skip_ws(cur);
  }
  if (cur.st_pos >= sp.size()) {
    return fn_fail_scan(cur, cur.st_pos);
  }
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
    if (fn_local_of(pair_a.first) == str_name) {
      return std::optional<std::string>{pair_a.second};
    }
  }
  return std::nullopt;
}

auto xml_attr_view(const XmlCursor& cur, std::string_view str_name)
    -> std::optional<std::string_view> {
  for (const auto& pair_a : cur.vec_attrs) {
    if (fn_local_of(pair_a.first) == str_name) {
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
    const std::string_view str_attr{fn_local_of(pair_a.first)};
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
