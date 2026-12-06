module cppxls.formula;

import std;
import cppxls.core;

namespace cppxls::formula {

namespace {

constexpr std::uint8_t ku1_ptg_exp = 0x01;
constexpr std::uint8_t ku1_ptg_tbl = 0x02;

constexpr std::uint8_t ku1_ptg_isect = 0x0F;

constexpr std::uint8_t ku1_ptg_space = 0x18;
constexpr std::uint8_t ku1_ptg_attr = 0x19;

constexpr std::uint8_t ku1_ptg_func = 0x01;
constexpr std::uint8_t ku1_ptg_funcvar = 0x02;
constexpr std::uint8_t ku1_ptg_name = 0x03;
constexpr std::uint8_t ku1_ptg_ref = 0x04;
constexpr std::uint8_t ku1_ptg_area = 0x05;
constexpr std::uint8_t ku1_ptg_mem_area = 0x06;
constexpr std::uint8_t ku1_ptg_mem_err = 0x07;
constexpr std::uint8_t ku1_ptg_mem_nomem = 0x08;
constexpr std::uint8_t ku1_ptg_mem_func = 0x09;
constexpr std::uint8_t ku1_ptg_ref_err = 0x0A;
constexpr std::uint8_t ku1_ptg_area_err = 0x0B;
constexpr std::uint8_t ku1_ptg_refn = 0x0C;
constexpr std::uint8_t ku1_ptg_arean = 0x0D;
constexpr std::uint8_t ku1_ptg_array = 0x00;
constexpr int kInt4_prec_cmp = 1;
constexpr int kInt4_prec_concat = 2;
constexpr int kInt4_prec_add = 3;
constexpr int kInt4_prec_mul = 4;
constexpr int kInt4_prec_pow = 5;
constexpr int kInt4_prec_unary = 6;
constexpr int kInt4_prec_pct = 7;
constexpr int kInt4_prec_atom = 8;

struct Node {
  std::string str{};
  int int4_prec{kInt4_prec_atom};
};

auto col_text(std::uint32_t u4_col) -> std::string {
  std::string str_out;
  u4_col += 1;
  while (u4_col > 0) {
    u4_col -= 1;
    str_out.push_back(static_cast<char>('A' + u4_col % 26));
    u4_col /= 26;
  }
  std::ranges::reverse(str_out);
  return str_out;
}

auto ref_text(std::uint16_t u2_rw, std::uint32_t u4_col) -> std::string {
  const bool b_row_rel{(u4_col & 0x8000) != 0};
  const bool b_col_rel{(u4_col & 0x4000) != 0};
  const std::uint32_t ku4_row{static_cast<std::uint32_t>(u2_rw)};
  const std::uint32_t ku4_col{
      static_cast<std::uint32_t>(u4_col & 0x3FFF)};
  std::string str_out;
  if (!b_col_rel) {
    str_out.push_back('$');
  }
  str_out += col_text(ku4_col);
  if (!b_row_rel) {
    str_out.push_back('$');
  }
  std::array<char, 16> arr_buf{};
  const auto res_num{
      std::to_chars(arr_buf.data(), std::to_address(arr_buf.end()),
                    ku4_row + 1)};
  str_out.append(arr_buf.data(),
                 static_cast<std::size_t>(res_num.ptr - arr_buf.data()));
  return str_out;
}

auto num_text(double fp8_v) -> std::string {
  std::array<char, 48> arr_buf{};
  const auto res_fmt{
      std::to_chars(arr_buf.data(), std::to_address(arr_buf.end()), fp8_v)};
  if (res_fmt.ec != std::errc{}) {
    return "0";
  }
  return std::string{arr_buf.data(),
                     static_cast<std::size_t>(res_fmt.ptr - arr_buf.data())};
}

auto quote_text(std::string_view str_in) -> std::string {
  std::string str_out{"\""};
  for (const char ch : str_in) {
    str_out.push_back(ch);
    if (ch == '"') {
      str_out.push_back('"');
    }
  }
  str_out.push_back('"');
  return str_out;
}

auto wrap_left(const Node& node, int int4_min) -> std::string {
  return node.int4_prec < int4_min ? "(" + node.str + ")" : node.str;
}

auto wrap_right(const Node& node, int int4_min) -> std::string {
  return node.int4_prec <= int4_min ? "(" + node.str + ")" : node.str;
}

auto u16_units_to_utf8(std::span<const std::byte> sp_units, std::size_t st_len)
    -> std::string {
  std::string str_out;
  str_out.reserve(st_len);
  std::size_t st_i{0};
  while (st_i < st_len) {
    const std::uint16_t ku2_unit{
        static_cast<std::uint16_t>(std::to_integer<std::uint8_t>(sp_units[st_i * 2]) |
                                   (std::to_integer<std::uint8_t>(
                                        sp_units[st_i * 2 + 1])
                                    << 8))};
    if (ku2_unit >= 0xD800 && ku2_unit <= 0xDBFF && st_i + 1 < st_len) {
      const std::uint16_t ku2_next{
          static_cast<std::uint16_t>(std::to_integer<std::uint8_t>(sp_units[(st_i + 1) * 2]) |
                                     (std::to_integer<std::uint8_t>(
                                          sp_units[(st_i + 1) * 2 + 1])
                                      << 8))};
      if (ku2_next >= 0xDC00 && ku2_next <= 0xDFFF) {
        core::utf8_push(str_out, 0x10000 +
                                     ((static_cast<std::uint32_t>(ku2_unit - 0xD800)
                                           << 10) |
                                      (ku2_next - 0xDC00)));
        st_i += 2;
        continue;
      }
      core::utf8_push(str_out, 0xFFFD);
      st_i += 1;
      continue;
    }
    if (ku2_unit >= 0xD800 && ku2_unit <= 0xDFFF) {
      core::utf8_push(str_out, 0xFFFD);
    } else {
      core::utf8_push(str_out, ku2_unit);
    }
    st_i += 1;
  }
  return str_out;
}

auto wrap_pos(std::int64_t int8_v, std::int32_t int4_mod) -> std::uint16_t {
  return static_cast<std::uint16_t>(
      ((int8_v % int4_mod) + int4_mod) % int4_mod);
}

struct RpnReader {
  std::span<const std::byte> sp{};
  std::size_t st_pos{0};
  std::uint32_t u4_row{0};
  std::uint32_t u4_col{0};
  bool b_biff5{false};
  std::uint16_t u2_codepage{0};
  std::int32_t int4_drow{0};
  std::int32_t int4_dcol{0};
  std::span<const std::byte> sp_extra{};
  std::size_t st_extra{0};
  std::vector<Node> vec_stack;
  RpnText result{};
  bool b_ok{true};
};

auto fn_need(RpnReader& rd, std::size_t st_n) -> bool {
  rd.b_ok = rd.b_ok && rd.st_pos + st_n <= rd.sp.size();
  return rd.b_ok;
}

auto fn_u1_next(RpnReader& rd) -> std::uint8_t {
  const std::uint8_t ku1_v{std::to_integer<std::uint8_t>(rd.sp[rd.st_pos])};
  rd.st_pos += 1;
  return ku1_v;
}

auto fn_u2_next(RpnReader& rd) -> std::uint16_t {
  const std::uint16_t ku2_v{static_cast<std::uint16_t>(
      std::to_integer<std::uint8_t>(rd.sp[rd.st_pos]) |
      (std::to_integer<std::uint8_t>(rd.sp[rd.st_pos + 1]) << 8))};
  rd.st_pos += 2;
  return ku2_v;
}

auto fn_f8_next(RpnReader& rd) -> double {
  const double kFp{core::f8_at(rd.sp, rd.st_pos)};
  rd.st_pos += 8;
  return kFp;
}

auto fn_need_extra(RpnReader& rd, std::size_t st_n) -> bool {
  rd.b_ok = rd.b_ok && rd.st_extra + st_n <= rd.sp_extra.size();
  return rd.b_ok;
}

auto fn_u1_extra(RpnReader& rd) -> std::uint8_t {
  const std::uint8_t ku1_v{
      std::to_integer<std::uint8_t>(rd.sp_extra[rd.st_extra])};
  rd.st_extra += 1;
  return ku1_v;
}

auto fn_u2_extra(RpnReader& rd) -> std::uint16_t {
  const std::uint16_t ku2_v{static_cast<std::uint16_t>(
      std::to_integer<std::uint8_t>(rd.sp_extra[rd.st_extra]) |
      (std::to_integer<std::uint8_t>(rd.sp_extra[rd.st_extra + 1]) << 8))};
  rd.st_extra += 2;
  return ku2_v;
}

auto fn_f8_extra(RpnReader& rd) -> double {
  const double kFp{core::f8_at(rd.sp_extra, rd.st_extra)};
  rd.st_extra += 8;
  return kFp;
}

auto fn_push(RpnReader& rd, Node node) -> void {
  rd.vec_stack.push_back(std::move(node));
}

auto fn_pop(RpnReader& rd) -> std::optional<Node> {
  if (rd.vec_stack.empty()) {
    rd.b_ok = false;
    return std::nullopt;
  }
  Node node{std::move(rd.vec_stack.back())};
  rd.vec_stack.pop_back();
  return node;
}

auto fn_push_binary(RpnReader& rd, std::string_view str_op, int int4_prec)
    -> void {
  const auto o_right{fn_pop(rd)};
  const auto o_left{fn_pop(rd)};
  if (!o_left || !o_right) {
    return;
  }
  fn_push(rd, Node{wrap_left(*o_left, int4_prec) + std::string{str_op} +
                       wrap_right(*o_right, int4_prec),
                   int4_prec});
}

auto fn_push_str_token(RpnReader& rd) -> void {
  if (!fn_need(rd, 1)) {
    return;
  }
  const std::uint16_t ku2_cch{fn_u1_next(rd)};
  if (rd.b_biff5) {
    if (!fn_need(rd, ku2_cch)) {
      return;
    }
    fn_push(rd, Node{quote_text(core::decode_8bit_span(
                         rd.sp.subspan(rd.st_pos, ku2_cch), rd.u2_codepage)),
                     kInt4_prec_atom});
    rd.st_pos += ku2_cch;
    return;
  }
  if (!fn_need(rd, 1)) {
    return;
  }
  const std::uint8_t ku1_flags{fn_u1_next(rd)};
  if ((ku1_flags & 0x01) != 0) {
    if (!fn_need(rd, std::size_t{ku2_cch} * 2)) {
      return;
    }
    const std::size_t kst_start{rd.st_pos};
    rd.st_pos += std::size_t{ku2_cch} * 2;
    fn_push(rd, Node{quote_text(u16_units_to_utf8(rd.sp.subspan(kst_start),
                                                      ku2_cch)),
                     kInt4_prec_atom});
  } else {
    if (!fn_need(rd, ku2_cch)) {
      return;
    }
    std::string str_raw;
    str_raw.reserve(ku2_cch);
    for (std::size_t st_i{0}; st_i < ku2_cch; ++st_i) {
      core::latin1_push(str_raw, fn_u1_next(rd));
    }
    fn_push(rd, Node{quote_text(str_raw), kInt4_prec_atom});
  }
}

auto fn_shift_row(RpnReader& rd, std::uint32_t u4_row, bool b_rel)
    -> std::uint16_t {
  if (!b_rel) {
    return u4_row;
  }
  return wrap_pos(static_cast<std::int64_t>(u4_row) + rd.int4_drow,
                  0x10000);
}

auto fn_shift_col(RpnReader& rd, std::uint32_t u4_col, bool b_rel)
    -> std::uint16_t {
  if (!b_rel) {
    return u4_col;
  }
  return wrap_pos(static_cast<std::int64_t>(u4_col) + rd.int4_dcol, 0x100);
}

auto fn_push_ref(RpnReader& rd, std::uint16_t u2_rw, std::uint16_t u2_cl)
    -> void {
  const bool kb_row_rel{(u2_cl & 0x8000) != 0};
  const bool kb_col_rel{(u2_cl & 0x4000) != 0};
  const std::uint16_t ku2_row{fn_shift_row(rd, u2_rw, kb_row_rel)};
  const std::uint16_t ku2_col{
      fn_shift_col(rd, static_cast<std::uint16_t>(u2_cl & 0x3FFF), kb_col_rel)};
  const std::uint16_t ku2_flags{
      static_cast<std::uint16_t>((kb_row_rel ? 0x8000 : 0) |
                                 (kb_col_rel ? 0x4000 : 0) | ku2_col)};
  fn_push(rd, Node{ref_text(ku2_row, ku2_flags), kInt4_prec_atom});
}

auto fn_push_ref5(RpnReader& rd, std::uint16_t u2_rw_field, std::uint8_t u1_cl)
    -> void {
  const bool kb_row_rel{(u2_rw_field & 0x8000) != 0};
  const bool kb_col_rel{(u2_rw_field & 0x4000) != 0};
  const std::uint16_t ku2_row{
      fn_shift_row(rd, static_cast<std::uint16_t>(u2_rw_field & 0x3FFF),
                       kb_row_rel)};
  const std::uint16_t ku2_col{fn_shift_col(rd, u1_cl, kb_col_rel)};
  const std::uint16_t ku2_flags{
      static_cast<std::uint16_t>((kb_row_rel ? 0x8000 : 0) |
                                 (kb_col_rel ? 0x4000 : 0) | ku2_col)};
  fn_push(rd, Node{ref_text(ku2_row, ku2_flags), kInt4_prec_atom});
}

auto fn_push_refn5(RpnReader& rd, std::uint16_t u2_rw_field, std::uint8_t u1_cl)
    -> void {
  const bool kb_row_rel{(u2_rw_field & 0x8000) != 0};
  const bool kb_col_rel{(u2_rw_field & 0x4000) != 0};
  std::uint16_t u2_row_out{};
  if (kb_row_rel) {
    const std::int32_t kint4_raw{
        static_cast<std::int32_t>(u2_rw_field & 0x3FFF)};
    const std::int32_t kint4_delta{
        kint4_raw >= 0x2000 ? kint4_raw - 0x4000 : kint4_raw};
    u2_row_out =
        wrap_pos(static_cast<std::int64_t>(rd.u4_row) + kint4_delta, 0x10000);
  } else {
    u2_row_out = static_cast<std::uint16_t>(u2_rw_field & 0x3FFF);
  }
  std::uint16_t u2_col_out{};
  if (kb_col_rel) {
    const std::int32_t kint4_delta{static_cast<std::int8_t>(u1_cl)};
    u2_col_out =
        wrap_pos(static_cast<std::int64_t>(rd.u4_col) + kint4_delta, 0x100);
  } else {
    u2_col_out = u1_cl;
  }
  const std::uint16_t ku2_flags{
      static_cast<std::uint16_t>((kb_row_rel ? 0x8000 : 0) |
                                 (kb_col_rel ? 0x4000 : 0) | u2_col_out)};
  fn_push(rd, Node{ref_text(u2_row_out, ku2_flags), kInt4_prec_atom});
}

auto fn_push_ref_rel(RpnReader& rd, std::uint16_t u2_rw_field,
                     std::uint16_t u2_cl_field) -> void {
  const bool kb_row_rel{(u2_cl_field & 0x8000) != 0};
  const bool kb_col_rel{(u2_cl_field & 0x4000) != 0};
  std::uint16_t u2_row_out{};
  if (kb_row_rel) {
    const std::int64_t kint8_v{
        static_cast<std::int64_t>(rd.u4_row) +
        static_cast<std::int16_t>(u2_rw_field)};
    u2_row_out = static_cast<std::uint16_t>(
        ((kint8_v % 0x10000) + 0x10000) % 0x10000);
  } else {
    u2_row_out = u2_rw_field;
  }
  if (!kb_col_rel && (u2_cl_field & 0x3FFF) > 0xFF) {
    rd.b_ok = false;
    return;
  }
  std::uint16_t u2_col_out{};
  if (kb_col_rel) {
    const std::int32_t kint4_dc{
        static_cast<std::int16_t>(static_cast<std::uint16_t>(
            u2_cl_field << 2)) >>
        2};
    const std::int64_t kint8_v{
        static_cast<std::int64_t>(rd.u4_col) + kint4_dc};
    u2_col_out =
        static_cast<std::uint16_t>(((kint8_v % 0x100) + 0x100) % 0x100);
  } else {
    u2_col_out = static_cast<std::uint16_t>(u2_cl_field & 0x3FFF);
  }
  const std::uint16_t ku2_flags{
      static_cast<std::uint16_t>((kb_row_rel ? 0x8000 : 0) |
                                 (kb_col_rel ? 0x4000 : 0) | u2_col_out)};
  fn_push(rd, Node{ref_text(u2_row_out, ku2_flags), kInt4_prec_atom});
}

auto fn_push_area_rel(RpnReader& rd, std::uint32_t u4_r1, std::uint32_t u4_r2,
                      std::uint32_t u4_c1, std::uint32_t u4_c2) -> void {
  const auto fn_row{[](std::uint16_t u2_base, std::uint16_t u2_field,
                       bool b_rel) -> std::uint16_t {
    if (!b_rel) {
      return u2_field;
    }
    const std::int64_t kint8_v{
        static_cast<std::int64_t>(u2_base) +
        static_cast<std::int16_t>(u2_field)};
    return static_cast<std::uint16_t>(((kint8_v % 0x10000) + 0x10000) %
                                      0x10000);
  }};
  const auto fn_col{[](std::uint16_t u2_base, std::uint16_t u2_field,
                       bool b_rel) -> std::optional<std::uint16_t> {
    if (!b_rel) {
      if ((u2_field & 0x3FFF) > 0xFF) {
        return std::nullopt;
      }
      return static_cast<std::uint16_t>(u2_field & 0x3FFF);
    }
    const std::int32_t kint4_dc{
        static_cast<std::int16_t>(static_cast<std::uint16_t>(
            u2_field << 2)) >>
        2};
    const std::int64_t kint8_v{
        static_cast<std::int64_t>(u2_base) + kint4_dc};
    return static_cast<std::uint16_t>(((kint8_v % 0x100) + 0x100) % 0x100);
  }};
  const bool kb_r1_rel{(u4_c1 & 0x8000) != 0};
  const bool kb_r2_rel{(u4_c2 & 0x8000) != 0};
  const bool kb_c1_rel{(u4_c1 & 0x4000) != 0};
  const bool kb_c2_rel{(u4_c2 & 0x4000) != 0};
  const std::uint16_t ku2_r1{fn_row(rd.u4_row, u4_r1, kb_r1_rel)};
  const std::uint16_t ku2_r2{fn_row(rd.u4_row, u4_r2, kb_r2_rel)};
  const auto o_c1{fn_col(rd.u4_col, u4_c1, kb_c1_rel)};
  const auto o_c2{fn_col(rd.u4_col, u4_c2, kb_c2_rel)};
  if (!o_c1 || !o_c2 || ku2_r1 > ku2_r2 || *o_c1 > *o_c2) {
    rd.b_ok = false;
    return;
  }
  const std::uint16_t ku2_f1{
      static_cast<std::uint16_t>((kb_r1_rel ? 0x8000 : 0) |
                                 (kb_c1_rel ? 0x4000 : 0) | *o_c1)};
  const std::uint16_t ku2_f2{
      static_cast<std::uint16_t>((kb_r2_rel ? 0x8000 : 0) |
                                 (kb_c2_rel ? 0x4000 : 0) | *o_c2)};
  fn_push(rd, Node{ref_text(ku2_r1, ku2_f1) + ":" + ref_text(ku2_r2, ku2_f2),
                   kInt4_prec_atom});
}

auto fn_push_area_abs(RpnReader& rd, std::uint32_t u4_r1, std::uint32_t u4_r2,
                      std::uint32_t u4_c1, std::uint32_t u4_c2) -> void {
  const bool kb_r1_rel{(u4_c1 & 0x8000) != 0};
  const bool kb_c1_rel{(u4_c1 & 0x4000) != 0};
  const bool kb_r2_rel{(u4_c2 & 0x8000) != 0};
  const bool kb_c2_rel{(u4_c2 & 0x4000) != 0};
  const std::uint16_t ku2_r1{fn_shift_row(rd, u4_r1, kb_r1_rel)};
  const std::uint16_t ku2_r2{fn_shift_row(rd, u4_r2, kb_r2_rel)};
  const std::uint16_t ku2_c1{
      fn_shift_col(rd, static_cast<std::uint16_t>(u4_c1 & 0x3FFF), kb_c1_rel)};
  const std::uint16_t ku2_c2{
      fn_shift_col(rd, static_cast<std::uint16_t>(u4_c2 & 0x3FFF), kb_c2_rel)};
  if (ku2_r1 > ku2_r2 || ku2_c1 > ku2_c2) {
    rd.b_ok = false;
    return;
  }
  const std::uint16_t ku2_f1{
      static_cast<std::uint16_t>((kb_r1_rel ? 0x8000 : 0) |
                                 (kb_c1_rel ? 0x4000 : 0) | ku2_c1)};
  const std::uint16_t ku2_f2{
      static_cast<std::uint16_t>((kb_r2_rel ? 0x8000 : 0) |
                                 (kb_c2_rel ? 0x4000 : 0) | ku2_c2)};
  fn_push(rd, Node{ref_text(ku2_r1, ku2_f1) + ":" + ref_text(ku2_r2, ku2_f2),
                   kInt4_prec_atom});
}

auto fn_push_area5(RpnReader& rd, std::uint16_t u2_r1w, std::uint16_t u2_r2w,
                   std::uint8_t u1_c1, std::uint8_t u1_c2) -> void {
  const bool kb_r1_rel{(u2_r1w & 0x8000) != 0};
  const bool kb_c1_rel{(u2_r1w & 0x4000) != 0};
  const bool kb_r2_rel{(u2_r2w & 0x8000) != 0};
  const bool kb_c2_rel{(u2_r2w & 0x4000) != 0};
  const std::uint16_t ku2_r1{
      fn_shift_row(rd, static_cast<std::uint16_t>(u2_r1w & 0x3FFF), kb_r1_rel)};
  const std::uint16_t ku2_r2{
      fn_shift_row(rd, static_cast<std::uint16_t>(u2_r2w & 0x3FFF), kb_r2_rel)};
  const std::uint16_t ku2_c1{fn_shift_col(rd, u1_c1, kb_c1_rel)};
  const std::uint16_t ku2_c2{fn_shift_col(rd, u1_c2, kb_c2_rel)};
  if (ku2_r1 > ku2_r2 || ku2_c1 > ku2_c2) {
    rd.b_ok = false;
    return;
  }
  const std::uint16_t ku2_f1{
      static_cast<std::uint16_t>((kb_r1_rel ? 0x8000 : 0) |
                                 (kb_c1_rel ? 0x4000 : 0) | ku2_c1)};
  const std::uint16_t ku2_f2{
      static_cast<std::uint16_t>((kb_r2_rel ? 0x8000 : 0) |
                                 (kb_c2_rel ? 0x4000 : 0) | ku2_c2)};
  fn_push(rd, Node{ref_text(ku2_r1, ku2_f1) + ":" + ref_text(ku2_r2, ku2_f2),
                   kInt4_prec_atom});
}

auto fn_push_arean5(RpnReader& rd, std::uint16_t u2_r1w, std::uint16_t u2_r2w,
                    std::uint8_t u1_c1, std::uint8_t u1_c2) -> void {
  const auto fn_row{
      [&](std::uint16_t u2_field) -> std::uint16_t {
        const bool kb_rel{(u2_field & 0x8000) != 0};
        if (!kb_rel) {
          return static_cast<std::uint16_t>(u2_field & 0x3FFF);
        }
        const std::int32_t kint4_raw{
            static_cast<std::int32_t>(u2_field & 0x3FFF)};
        const std::int32_t kint4_delta{
            kint4_raw >= 0x2000 ? kint4_raw - 0x4000 : kint4_raw};
        return wrap_pos(static_cast<std::int64_t>(rd.u4_row) + kint4_delta,
                        0x10000);
      }};
  const auto fn_col{
      [&](std::uint8_t u1_field, bool b_rel) -> std::uint16_t {
        if (!b_rel) {
          return u1_field;
        }
        const std::int32_t kint4_delta{
            static_cast<std::int8_t>(u1_field)};
        return wrap_pos(static_cast<std::int64_t>(rd.u4_col) + kint4_delta,
                        0x100);
      }};
  const bool kb_r1_rel{(u2_r1w & 0x8000) != 0};
  const bool kb_c1_rel{(u2_r1w & 0x4000) != 0};
  const bool kb_r2_rel{(u2_r2w & 0x8000) != 0};
  const bool kb_c2_rel{(u2_r2w & 0x4000) != 0};
  const std::uint16_t ku2_r1{fn_row(u2_r1w)};
  const std::uint16_t ku2_r2{fn_row(u2_r2w)};
  const std::uint16_t ku2_c1{fn_col(u1_c1, kb_c1_rel)};
  const std::uint16_t ku2_c2{fn_col(u1_c2, kb_c2_rel)};
  if (ku2_r1 > ku2_r2 || ku2_c1 > ku2_c2) {
    rd.b_ok = false;
    return;
  }
  const std::uint16_t ku2_f1{
      static_cast<std::uint16_t>((kb_r1_rel ? 0x8000 : 0) |
                                 (kb_c1_rel ? 0x4000 : 0) | ku2_c1)};
  const std::uint16_t ku2_f2{
      static_cast<std::uint16_t>((kb_r2_rel ? 0x8000 : 0) |
                                 (kb_c2_rel ? 0x4000 : 0) | ku2_c2)};
  fn_push(rd, Node{ref_text(ku2_r1, ku2_f1) + ":" + ref_text(ku2_r2, ku2_f2),
                   kInt4_prec_atom});
}

auto fn_array_text(RpnReader& rd) -> std::string {
  if (!fn_need_extra(rd, 3)) {
    return {};
  }
  const std::size_t kst_cols{std::size_t{fn_u1_extra(rd)} + 1};
  const std::size_t kst_rows{std::size_t{fn_u2_extra(rd)} + 1};
  std::string str_out{"{"};
  for (std::size_t st_r{0}; st_r < kst_rows; ++st_r) {
    for (std::size_t st_c{0}; st_c < kst_cols; ++st_c) {
      if (st_r != 0 && st_c == 0) {
        str_out.push_back(';');
      } else if (st_r != 0 || st_c != 0) {
        str_out.push_back(',');
      }
      if (!fn_need_extra(rd, 1)) {
        return {};
      }
      switch (fn_u1_extra(rd)) {
        case 0x00: {
          if (!fn_need_extra(rd, 8)) {
            return {};
          }
          rd.st_extra += 8;
          break;
        }
        case 0x01: {
          if (!fn_need_extra(rd, 8)) {
            return {};
          }
          const double kfp{fn_f8_extra(rd)};
          if (!std::isfinite(kfp)) {
            rd.b_ok = false;
            return {};
          }
          str_out += num_text(kfp);
          break;
        }
        case 0x02: {
          if (!fn_need_extra(rd, 3)) {
            return {};
          }
          const std::uint16_t ku2_cch{fn_u2_extra(rd)};
          const std::uint8_t ku1_flags{fn_u1_extra(rd)};
          std::string str_raw;
          if ((ku1_flags & 0x01) != 0) {
            if (!fn_need_extra(rd, std::size_t{ku2_cch} * 2)) {
              return {};
            }
            const std::size_t kst_start{rd.st_extra};
            rd.st_extra += std::size_t{ku2_cch} * 2;
            str_raw = u16_units_to_utf8(rd.sp_extra.subspan(kst_start),
                                        ku2_cch);
          } else {
            if (!fn_need_extra(rd, ku2_cch)) {
              return {};
            }
            str_raw.reserve(ku2_cch);
            for (std::size_t st_i{0}; st_i < ku2_cch; ++st_i) {
              core::latin1_push(str_raw, fn_u1_extra(rd));
            }
          }
          str_out += quote_text(str_raw);
          break;
        }
        case 0x04: {
          if (!fn_need_extra(rd, 8)) {
            return {};
          }
          const std::uint8_t ku1_b{fn_u1_extra(rd)};
          if (ku1_b > 1) {
            rd.b_ok = false;
            return {};
          }
          rd.st_extra += 7;
          str_out += ku1_b != 0 ? "TRUE" : "FALSE";
          break;
        }
        case 0x10: {
          if (!fn_need_extra(rd, 8)) {
            return {};
          }
          const std::uint16_t ku2_code{fn_u2_extra(rd)};
          if (ku2_code > 0xFF) {
            rd.b_ok = false;
            return {};
          }
          const auto o_text{err_text(static_cast<std::uint8_t>(ku2_code))};
          if (!o_text) {
            rd.b_ok = false;
            return {};
          }
          rd.st_extra += 6;
          str_out += *o_text;
          break;
        }
        default:
          rd.b_ok = false;
          return {};
      }
    }
  }
  str_out.push_back('}');
  return str_out;
}

auto fn_push_call(RpnReader& rd, std::string_view str_name,
                  std::uint32_t u4_args) -> void {
  std::vector<Node> vec_args_rev;
  vec_args_rev.reserve(u4_args);
  for (std::uint32_t u4_n{0}; u4_n < u4_args; ++u4_n) {
    auto o_arg{fn_pop(rd)};
    if (!o_arg) {
      return;
    }
    vec_args_rev.push_back(std::move(*o_arg));
  }
  std::string str_out{std::string{str_name} + "("};
  for (std::size_t st_i{vec_args_rev.size()}; st_i-- > 0;) {
    if (st_i + 1 < vec_args_rev.size()) {
      str_out.push_back(',');
    }
    str_out += vec_args_rev[st_i].str;
  }
  str_out.push_back(')');
  fn_push(rd, Node{std::move(str_out), kInt4_prec_atom});
}

enum class RunStep : std::uint8_t {
  kNext,
  kAgain,
};

auto fn_run_control(RpnReader& rd, std::uint8_t u1_ptg) -> bool {
  if (u1_ptg == ku1_ptg_exp || u1_ptg == ku1_ptg_tbl) {
    if (rd.st_pos != 1 || !fn_need(rd, 4)) {
      rd.b_ok = false;
      return true;
    }
    rd.result.b_shared = true;
    rd.result.u4_base_row = fn_u2_next(rd);
    rd.result.u4_base_col = fn_u2_next(rd);
    return true;
  }
  if (u1_ptg == ku1_ptg_space) {
    if (!fn_need(rd, 2)) {
      return true;
    }
    rd.st_pos += 2;
    return true;
  }
  if (u1_ptg == ku1_ptg_attr) {
    if (!fn_need(rd, 3)) {
      return true;
    }
    const std::uint8_t ku1_type{fn_u1_next(rd)};
    const std::uint16_t ku2_data{fn_u2_next(rd)};
    if ((ku1_type & 0x04) != 0) {
      const std::size_t kst_jump{(std::size_t{ku2_data} + 1) * 2};
      if (!fn_need(rd, kst_jump)) {
        return true;
      }
      rd.st_pos += kst_jump;
    }
    return true;
  }
  if (u1_ptg == ku1_ptg_str) {
    fn_push_str_token(rd);
    return true;
  }
  return false;
}

auto fn_push_isect(RpnReader& rd) -> void {
  const auto o_right{fn_pop(rd)};
  const auto o_left{fn_pop(rd)};
  if (!o_left || !o_right) {
    return;
  }
  fn_push(rd, Node{wrap_left(*o_left, kInt4_prec_atom) + " " +
                       wrap_right(*o_right, kInt4_prec_atom),
                   kInt4_prec_atom});
}

auto fn_push_list(RpnReader& rd) -> void {
  const auto o_right{fn_pop(rd)};
  const auto o_left{fn_pop(rd)};
  if (!o_left || !o_right) {
    return;
  }
  fn_push(rd, Node{o_left->str + "," + o_right->str, 0});
}

auto fn_push_range(RpnReader& rd) -> void {
  const auto o_right{fn_pop(rd)};
  const auto o_left{fn_pop(rd)};
  if (!o_left || !o_right) {
    return;
  }
  fn_push(rd, Node{wrap_left(*o_left, kInt4_prec_atom) + ":" +
                       (o_right->int4_prec < kInt4_prec_atom
                            ? "(" + o_right->str + ")"
                            : o_right->str),
                   kInt4_prec_atom});
}

auto fn_push_uplus(RpnReader& rd) -> void {
  const auto o_v{fn_pop(rd)};
  if (!o_v) {
    return;
  }
  fn_push(rd, Node{"+" + wrap_left(*o_v, kInt4_prec_unary),
                   kInt4_prec_unary});
}

auto fn_push_uminus(RpnReader& rd) -> void {
  const auto o_v{fn_pop(rd)};
  if (!o_v) {
    return;
  }
  fn_push(rd, Node{"-" + wrap_left(*o_v, kInt4_prec_unary),
                   kInt4_prec_unary});
}

auto fn_push_percent(RpnReader& rd) -> void {
  const auto o_v{fn_pop(rd)};
  if (!o_v) {
    return;
  }
  fn_push(rd, Node{wrap_left(*o_v, kInt4_prec_pct) + "%", kInt4_prec_pct});
}

auto fn_push_paren(RpnReader& rd) -> void {
  const auto o_v{fn_pop(rd)};
  if (!o_v) {
    return;
  }
  fn_push(rd, Node{"(" + o_v->str + ")", kInt4_prec_atom});
}

[[nodiscard]] auto fn_push_err(RpnReader& rd) -> RunStep {
  if (!fn_need(rd, 1)) {
    return RunStep::kAgain;
  }
  const auto o_text{err_text(fn_u1_next(rd))};
  if (!o_text) {
    rd.b_ok = false;
    return RunStep::kAgain;
  }
  fn_push(rd, Node{std::string{*o_text}, kInt4_prec_atom});
  return RunStep::kNext;
}

auto fn_push_bool(RpnReader& rd) -> void {
  if (!fn_need(rd, 1)) {
    return;
  }
  fn_push(rd, Node{fn_u1_next(rd) != 0 ? "TRUE" : "FALSE", kInt4_prec_atom});
}

auto fn_push_int(RpnReader& rd) -> void {
  if (!fn_need(rd, 2)) {
    return;
  }
  std::array<char, 8> arr_buf{};
  const auto res_num{
      std::to_chars(arr_buf.data(), std::to_address(arr_buf.end()),
                    fn_u2_next(rd))};
  fn_push(rd, Node{std::string{arr_buf.data(),
                                static_cast<std::size_t>(res_num.ptr -
                                                         arr_buf.data())},
                   kInt4_prec_atom});
}

[[nodiscard]] auto fn_push_num(RpnReader& rd) -> RunStep {
  if (!fn_need(rd, 8)) {
    return RunStep::kAgain;
  }
  const double kfp{fn_f8_next(rd)};
  if (!std::isfinite(kfp)) {
    rd.b_ok = false;
    return RunStep::kAgain;
  }
  fn_push(rd, Node{num_text(kfp), kInt4_prec_atom});
  return RunStep::kNext;
}

[[nodiscard]] auto fn_run_operator(RpnReader& rd, std::uint8_t u1_ptg)
    -> RunStep {
  switch (u1_ptg) {
    case ku1_ptg_add:
      fn_push_binary(rd, "+", kInt4_prec_add);
      return RunStep::kNext;
    case ku1_ptg_sub:
      fn_push_binary(rd, "-", kInt4_prec_add);
      return RunStep::kNext;
    case ku1_ptg_mul:
      fn_push_binary(rd, "*", kInt4_prec_mul);
      return RunStep::kNext;
    case ku1_ptg_div:
      fn_push_binary(rd, "/", kInt4_prec_mul);
      return RunStep::kNext;
    case ku1_ptg_pow:
      fn_push_binary(rd, "^", kInt4_prec_pow);
      return RunStep::kNext;
    case ku1_ptg_concat:
      fn_push_binary(rd, "&", kInt4_prec_concat);
      return RunStep::kNext;
    case ku1_ptg_lt:
      fn_push_binary(rd, "<", kInt4_prec_cmp);
      return RunStep::kNext;
    case ku1_ptg_le:
      fn_push_binary(rd, "<=", kInt4_prec_cmp);
      return RunStep::kNext;
    case ku1_ptg_eq:
      fn_push_binary(rd, "=", kInt4_prec_cmp);
      return RunStep::kNext;
    case ku1_ptg_ge:
      fn_push_binary(rd, ">=", kInt4_prec_cmp);
      return RunStep::kNext;
    case ku1_ptg_gt:
      fn_push_binary(rd, ">", kInt4_prec_cmp);
      return RunStep::kNext;
    case ku1_ptg_ne:
      fn_push_binary(rd, "<>", kInt4_prec_cmp);
      return RunStep::kNext;
    case ku1_ptg_isect:
      fn_push_isect(rd);
      return RunStep::kNext;
    case ku1_ptg_list:
      fn_push_list(rd);
      return RunStep::kNext;
    case ku1_ptg_range:
      fn_push_range(rd);
      return RunStep::kNext;
    case ku1_ptg_uplus:
      fn_push_uplus(rd);
      return RunStep::kNext;
    case ku1_ptg_uminus:
      fn_push_uminus(rd);
      return RunStep::kNext;
    case ku1_ptg_percent:
      fn_push_percent(rd);
      return RunStep::kNext;
    case ku1_ptg_paren:
      fn_push_paren(rd);
      return RunStep::kNext;
    case ku1_ptg_missarg:
      fn_push(rd, Node{"", kInt4_prec_atom});
      return RunStep::kNext;
    case ku1_ptg_err:
      return fn_push_err(rd);
    case ku1_ptg_bool:
      fn_push_bool(rd);
      return RunStep::kNext;
    case ku1_ptg_int:
      fn_push_int(rd);
      return RunStep::kNext;
    case ku1_ptg_num:
      return fn_push_num(rd);
    default:
      break;
  }
  return RunStep::kAgain;
}

auto fn_read_func(RpnReader& rd) -> void {
  if (!fn_need(rd, 2)) {
    return;
  }
  const std::uint16_t ku2_ift{fn_u2_next(rd)};
  const FuncDef* p_def{fn_def(ku2_ift)};
  if (p_def == nullptr || p_def->u2_min != p_def->u2_max) {
    rd.b_ok = false;
    return;
  }
  fn_push_call(rd, p_def->str_name, p_def->u2_max);
}

auto fn_read_funcvar(RpnReader& rd) -> void {
  if (!fn_need(rd, 3)) {
    return;
  }
  const std::uint16_t ku2_cargs{fn_u1_next(rd)};
  const std::uint16_t ku2_ift{fn_u2_next(rd)};
  if (ku2_ift == 0xFFFF) {
    if (!fn_need(rd, 2)) {
      return;
    }
    const std::uint16_t ku2_cch{fn_u1_next(rd)};
    const std::uint8_t ku1_flags{fn_u1_next(rd)};
    std::string str_name;
    if ((ku1_flags & 0x01) != 0) {
      if (!fn_need(rd, std::size_t{ku2_cch} * 2)) {
        return;
      }
      const std::size_t kst_start{rd.st_pos};
      rd.st_pos += std::size_t{ku2_cch} * 2;
      str_name = u16_units_to_utf8(rd.sp.subspan(kst_start), ku2_cch);
    } else {
      if (!fn_need(rd, ku2_cch)) {
        return;
      }
      std::string str_raw;
      str_raw.reserve(ku2_cch);
      for (std::size_t st_i{0}; st_i < ku2_cch; ++st_i) {
        core::latin1_push(str_raw, fn_u1_next(rd));
      }
      str_name = std::move(str_raw);
    }
    fn_push_call(rd, str_name, ku2_cargs & 0x7F);
    return;
  }
  const FuncDef* p_def{fn_def(ku2_ift)};
  if (p_def == nullptr) {
    rd.b_ok = false;
    return;
  }
  fn_push_call(rd, p_def->str_name, ku2_cargs & 0x7F);
}

auto fn_read_ref(RpnReader& rd) -> void {
  if (rd.b_biff5) {
    if (!fn_need(rd, 3)) {
      return;
    }
    const std::uint16_t ku2_rw{fn_u2_next(rd)};
    const std::uint8_t ku1_cl{fn_u1_next(rd)};
    fn_push_ref5(rd, ku2_rw, ku1_cl);
    return;
  }
  if (!fn_need(rd, 4)) {
    return;
  }
  const std::uint16_t ku2_rw{fn_u2_next(rd)};
  const std::uint16_t ku2_cl{fn_u2_next(rd)};
  fn_push_ref(rd, ku2_rw, ku2_cl);
}

auto fn_read_area(RpnReader& rd) -> void {
  if (rd.b_biff5) {
    if (!fn_need(rd, 6)) {
      return;
    }
    const std::uint16_t ku2_r1{fn_u2_next(rd)};
    const std::uint16_t ku2_r2{fn_u2_next(rd)};
    const std::uint8_t ku1_c1{fn_u1_next(rd)};
    const std::uint8_t ku1_c2{fn_u1_next(rd)};
    fn_push_area5(rd, ku2_r1, ku2_r2, ku1_c1, ku1_c2);
    return;
  }
  if (!fn_need(rd, 8)) {
    return;
  }
  const std::uint16_t ku2_r1{fn_u2_next(rd)};
  const std::uint16_t ku2_r2{fn_u2_next(rd)};
  const std::uint16_t ku2_c1{fn_u2_next(rd)};
  const std::uint16_t ku2_c2{fn_u2_next(rd)};
  fn_push_area_abs(rd, ku2_r1, ku2_r2, ku2_c1, ku2_c2);
}

auto fn_read_refn(RpnReader& rd) -> void {
  if (rd.b_biff5) {
    if (!fn_need(rd, 3)) {
      return;
    }
    const std::uint16_t ku2_rw{fn_u2_next(rd)};
    const std::uint8_t ku1_cl{fn_u1_next(rd)};
    fn_push_refn5(rd, ku2_rw, ku1_cl);
    return;
  }
  if (!fn_need(rd, 4)) {
    return;
  }
  const std::uint16_t ku2_rw{fn_u2_next(rd)};
  const std::uint16_t ku2_cl{fn_u2_next(rd)};
  fn_push_ref_rel(rd, ku2_rw, ku2_cl);
}

auto fn_read_arean(RpnReader& rd) -> void {
  if (rd.b_biff5) {
    if (!fn_need(rd, 6)) {
      return;
    }
    const std::uint16_t ku2_r1{fn_u2_next(rd)};
    const std::uint16_t ku2_r2{fn_u2_next(rd)};
    const std::uint8_t ku1_c1{fn_u1_next(rd)};
    const std::uint8_t ku1_c2{fn_u1_next(rd)};
    fn_push_arean5(rd, ku2_r1, ku2_r2, ku1_c1, ku1_c2);
    return;
  }
  if (!fn_need(rd, 8)) {
    return;
  }
  const std::uint16_t ku2_r1{fn_u2_next(rd)};
  const std::uint16_t ku2_r2{fn_u2_next(rd)};
  const std::uint16_t ku2_c1{fn_u2_next(rd)};
  const std::uint16_t ku2_c2{fn_u2_next(rd)};
  fn_push_area_rel(rd, ku2_r1, ku2_r2, ku2_c1, ku2_c2);
}

auto fn_run_ref(RpnReader& rd, std::uint8_t u1_id) -> void {
  switch (u1_id) {
    case ku1_ptg_array: {
      if (!fn_need(rd, 7)) {
        return;
      }
      rd.st_pos += 7;
      fn_push(rd, Node{fn_array_text(rd), kInt4_prec_atom});
      return;
    }
    case ku1_ptg_func:
      fn_read_func(rd);
      return;
    case ku1_ptg_funcvar:
      fn_read_funcvar(rd);
      return;
    case ku1_ptg_name:
      rd.b_ok = false;
      return;
    case ku1_ptg_ref:
      fn_read_ref(rd);
      return;
    case ku1_ptg_area:
      fn_read_area(rd);
      return;
    case ku1_ptg_mem_area:
    case ku1_ptg_mem_nomem:
    case ku1_ptg_mem_err: {
      if (!fn_need(rd, 6)) {
        return;
      }
      rd.st_pos += 6;
      return;
    }
    case ku1_ptg_mem_func: {
      if (!fn_need(rd, 2)) {
        return;
      }
      rd.st_pos += 2;
      return;
    }
    case ku1_ptg_ref_err: {
      if (!fn_need(rd, 4)) {
        return;
      }
      rd.st_pos += 4;
      fn_push(rd, Node{"#REF!", kInt4_prec_atom});
      return;
    }
    case ku1_ptg_area_err: {
      if (!fn_need(rd, 8)) {
        return;
      }
      rd.st_pos += 8;
      fn_push(rd, Node{"#REF!", kInt4_prec_atom});
      return;
    }
    case ku1_ptg_refn:
      fn_read_refn(rd);
      return;
    case ku1_ptg_arean:
      fn_read_arean(rd);
      return;
    default:
      rd.b_ok = false;
      return;
  }
}

auto fn_run(RpnReader& rd) -> std::optional<RpnText> {
  while (rd.b_ok && rd.st_pos < rd.sp.size()) {
    const std::uint8_t ku1_ptg{
        std::to_integer<std::uint8_t>(rd.sp[rd.st_pos])};
    rd.st_pos += 1;
    if (fn_run_control(rd, ku1_ptg)) {
      continue;
    }
    if (fn_run_operator(rd, ku1_ptg) != RunStep::kAgain) {
      continue;
    }
    if (!rd.b_ok) {
      break;
    }
    if (ku1_ptg < 0x20) {
      rd.b_ok = false;
      break;
    }
    fn_run_ref(rd, static_cast<std::uint8_t>(ku1_ptg & 0x1F));
    if (!rd.b_ok) {
      break;
    }
  }
  if (!rd.b_ok || rd.vec_stack.size() != 1 || rd.result.b_shared) {
    if (!rd.b_ok || !rd.result.b_shared) {
      return std::nullopt;
    }
    return rd.result;
  }
  rd.result.str_formula = std::move(rd.vec_stack.back().str);
  if (rd.result.str_formula.empty()) {
    return std::nullopt;
  }
  return rd.result;
}

auto decode_rpn_impl(std::span<const std::byte> sp_rpn, std::uint32_t u4_row,
                     std::uint32_t u4_col, bool b_biff5,
                     std::uint16_t u2_codepage, std::int32_t int4_drow,
                     std::int32_t int4_dcol,
                     std::span<const std::byte> sp_array)
    -> std::optional<RpnText> {
  if (sp_rpn.empty()) {
    return std::nullopt;
  }
  RpnReader reader;
  reader.sp = sp_rpn;
  reader.u4_row = u4_row;
  reader.u4_col = u4_col;
  reader.b_biff5 = b_biff5;
  reader.u2_codepage = u2_codepage;
  reader.int4_drow = int4_drow;
  reader.int4_dcol = int4_dcol;
  reader.sp_extra = sp_array;
  return fn_run(reader);
}

}

auto decode_rpn(std::span<const std::byte> sp_rpn, std::uint32_t u4_row,
                std::uint32_t u4_col, bool b_biff5,
                std::span<const std::byte> sp_array,
                std::uint16_t u2_codepage) -> std::optional<RpnText> {
  return decode_rpn_impl(sp_rpn, u4_row, u4_col, b_biff5, u2_codepage, 0, 0,
                         sp_array);
}

auto decode_rpn_member(std::span<const std::byte> sp_rpn,
                       std::uint32_t u4_row, std::uint32_t u4_col,
                       std::uint32_t u4_base_row, std::uint32_t u4_base_col,
                       bool b_biff5, std::uint16_t u2_codepage,
                       std::span<const std::byte> sp_array)
    -> std::optional<RpnText> {
  return decode_rpn_impl(
      sp_rpn, u4_row, u4_col, b_biff5, u2_codepage,
      static_cast<std::int32_t>(u4_row) -
          static_cast<std::int32_t>(u4_base_row),
      static_cast<std::int32_t>(u4_col) -
          static_cast<std::int32_t>(u4_base_col),
      sp_array);
}

}
