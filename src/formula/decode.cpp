module cppxls.formula;

import std;
import cppxls.core;

namespace cppxls::formula {

namespace {

constexpr int kInt4PrecCmp = 1;
constexpr int kInt4PrecConcat = 2;
constexpr int kInt4PrecAdd = 3;
constexpr int kInt4PrecMul = 4;
constexpr int kInt4PrecPow = 5;
constexpr int kInt4PrecUnary = 6;
constexpr int kInt4PrecPct = 7;
constexpr int kInt4PrecAtom = 8;

struct Node {
  std::string str_text{};
  int i4_prec{kInt4PrecAtom};
};

auto col_text(std::uint32_t u4_col) -> std::string {
  std::string str_out{};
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
  const std::uint32_t u4_row{static_cast<std::uint32_t>(u2_rw)};
  const std::uint32_t u4_col_idx{static_cast<std::uint32_t>(u4_col & 0x3FFF)};
  std::string str_out{};
  if (!b_col_rel) {
    str_out.push_back('$');
  }
  str_out += col_text(u4_col_idx);
  if (!b_row_rel) {
    str_out.push_back('$');
  }
  std::array<char, 16> arr_buf{};
  const auto res_num{
      std::to_chars(arr_buf.data(), std::to_address(arr_buf.end()),
                    u4_row + 1)};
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
  for (const char ch_in : str_in) {
    str_out.push_back(ch_in);
    if (ch_in == '"') {
      str_out.push_back('"');
    }
  }
  str_out.push_back('"');
  return str_out;
}

auto wrap_left(const Node& node_left, int i4_min) -> std::string {
  return node_left.i4_prec < i4_min ? "(" + node_left.str_text + ")"
                                    : node_left.str_text;
}

auto wrap_right(const Node& node_right, int i4_min) -> std::string {
  return node_right.i4_prec <= i4_min ? "(" + node_right.str_text + ")"
                                      : node_right.str_text;
}

auto u16_units_to_utf8(std::span<const std::byte> sp_units, std::size_t st_len)
    -> std::string {
  std::string str_out{};
  str_out.reserve(st_len);
  std::size_t st_i{0};
  while (st_i < st_len) {
    const std::uint16_t u2_unit{
        static_cast<std::uint16_t>(std::to_integer<std::uint8_t>(sp_units[st_i * 2]) |
                                   (std::to_integer<std::uint8_t>(
                                        sp_units[st_i * 2 + 1])
                                    << 8))};
    if (u2_unit >= 0xD800 && u2_unit <= 0xDBFF && st_i + 1 < st_len) {
      const std::uint16_t u2_next{
          static_cast<std::uint16_t>(std::to_integer<std::uint8_t>(sp_units[(st_i + 1) * 2]) |
                                     (std::to_integer<std::uint8_t>(
                                          sp_units[(st_i + 1) * 2 + 1])
                                      << 8))};
      if (u2_next >= 0xDC00 && u2_next <= 0xDFFF) {
        core::utf8_push(
            str_out,
            0x10000 + ((static_cast<std::uint32_t>(u2_unit - 0xD800) << 10) |
                       (u2_next - 0xDC00)));
        st_i += 2;
        continue;
      }
      core::utf8_push(str_out, 0xFFFD);
      st_i += 1;
      continue;
    }
    if (u2_unit >= 0xD800 && u2_unit <= 0xDFFF) {
      core::utf8_push(str_out, 0xFFFD);
    } else {
      core::utf8_push(str_out, u2_unit);
    }
    st_i += 1;
  }
  return str_out;
}

auto wrap_pos(std::int64_t i8_v, std::int32_t i4_mod) -> std::uint16_t {
  return static_cast<std::uint16_t>(((i8_v % i4_mod) + i4_mod) % i4_mod);
}

struct RpnReader {
  std::span<const std::byte> sp_rpn{};
  std::size_t st_pos{0};
  std::uint32_t u4_row{0};
  std::uint32_t u4_col{0};
  bool b_biff5{false};
  std::uint16_t u2_codepage{0};
  std::int32_t i4_drow{0};
  std::int32_t i4_dcol{0};
  std::span<const std::byte> sp_extra{};
  std::size_t st_extra{0};
  std::vector<Node> vec_stack{};
  RpnText rtext_result{};
  bool b_ok{true};
};

auto fn_need(RpnReader& rd_state, std::size_t st_n) -> bool {
  rd_state.b_ok =
      rd_state.b_ok && rd_state.st_pos + st_n <= rd_state.sp_rpn.size();
  return rd_state.b_ok;
}

auto fn_u1_next(RpnReader& rd_state) -> std::uint8_t {
  const std::uint8_t u1_v{
      std::to_integer<std::uint8_t>(rd_state.sp_rpn[rd_state.st_pos])};
  rd_state.st_pos += 1;
  return u1_v;
}

auto fn_u2_next(RpnReader& rd_state) -> std::uint16_t {
  const std::uint16_t u2_v{static_cast<std::uint16_t>(
      std::to_integer<std::uint8_t>(rd_state.sp_rpn[rd_state.st_pos]) |
      (std::to_integer<std::uint8_t>(rd_state.sp_rpn[rd_state.st_pos + 1])
       << 8))};
  rd_state.st_pos += 2;
  return u2_v;
}

auto fn_f8_next(RpnReader& rd_state) -> double {
  const double fp8_v{core::f8_at(rd_state.sp_rpn, rd_state.st_pos)};
  rd_state.st_pos += 8;
  return fp8_v;
}

auto fn_need_extra(RpnReader& rd_state, std::size_t st_n) -> bool {
  rd_state.b_ok =
      rd_state.b_ok && rd_state.st_extra + st_n <= rd_state.sp_extra.size();
  return rd_state.b_ok;
}

auto fn_u1_extra(RpnReader& rd_state) -> std::uint8_t {
  const std::uint8_t u1_v{
      std::to_integer<std::uint8_t>(rd_state.sp_extra[rd_state.st_extra])};
  rd_state.st_extra += 1;
  return u1_v;
}

auto fn_u2_extra(RpnReader& rd_state) -> std::uint16_t {
  const std::uint16_t u2_v{static_cast<std::uint16_t>(
      std::to_integer<std::uint8_t>(rd_state.sp_extra[rd_state.st_extra]) |
      (std::to_integer<std::uint8_t>(rd_state.sp_extra[rd_state.st_extra + 1])
       << 8))};
  rd_state.st_extra += 2;
  return u2_v;
}

auto fn_f8_extra(RpnReader& rd_state) -> double {
  const double fp8_v{core::f8_at(rd_state.sp_extra, rd_state.st_extra)};
  rd_state.st_extra += 8;
  return fp8_v;
}

auto fn_push(RpnReader& rd_state, Node node_in) -> void {
  rd_state.vec_stack.push_back(std::move(node_in));
}

auto fn_pop(RpnReader& rd_state) -> std::optional<Node> {
  if (rd_state.vec_stack.empty()) {
    rd_state.b_ok = false;
    return std::nullopt;
  }
  Node node_top{std::move(rd_state.vec_stack.back())};
  rd_state.vec_stack.pop_back();
  return node_top;
}

auto fn_push_binary(RpnReader& rd_state, std::string_view str_op, int i4_prec)
    -> void {
  const auto opt_right{fn_pop(rd_state)};
  const auto opt_left{fn_pop(rd_state)};
  if (!opt_left || !opt_right) {
    return;
  }
  fn_push(rd_state, Node{wrap_left(*opt_left, i4_prec) + std::string{str_op} +
                             wrap_right(*opt_right, i4_prec),
                         i4_prec});
}

[[nodiscard]] auto fn_read_token_str(RpnReader& rd_state, std::uint16_t u2_cch,
                                     std::uint8_t u1_flags)
    -> std::optional<std::string> {
  if ((u1_flags & 0x01) != 0) {
    if (!fn_need(rd_state, std::size_t{u2_cch} * 2)) {
      return std::nullopt;
    }
    const std::size_t st_start{rd_state.st_pos};
    rd_state.st_pos += std::size_t{u2_cch} * 2;
    return u16_units_to_utf8(rd_state.sp_rpn.subspan(st_start), u2_cch);
  }
  if (!fn_need(rd_state, u2_cch)) {
    return std::nullopt;
  }
  std::string str_raw{};
  str_raw.reserve(u2_cch);
  for (std::size_t st_i{0}; st_i < u2_cch; ++st_i) {
    core::latin1_push(str_raw, fn_u1_next(rd_state));
  }
  return str_raw;
}

auto fn_push_str_token(RpnReader& rd_state) -> void {
  if (!fn_need(rd_state, 1)) {
    return;
  }
  const std::uint16_t u2_cch{fn_u1_next(rd_state)};
  if (rd_state.b_biff5) {
    if (!fn_need(rd_state, u2_cch)) {
      return;
    }
    fn_push(rd_state,
            Node{quote_text(core::decode_8bit_span(
                     rd_state.sp_rpn.subspan(rd_state.st_pos, u2_cch),
                     rd_state.u2_codepage)),
                 kInt4PrecAtom});
    rd_state.st_pos += u2_cch;
    return;
  }
  if (!fn_need(rd_state, 1)) {
    return;
  }
  const std::uint8_t u1_flags{fn_u1_next(rd_state)};
  const auto opt_text{fn_read_token_str(rd_state, u2_cch, u1_flags)};
  if (!opt_text) {
    return;
  }
  fn_push(rd_state, Node{quote_text(*opt_text), kInt4PrecAtom});
}

auto fn_shift_row(RpnReader& rd_state, std::uint32_t u4_row, bool b_rel)
    -> std::uint16_t {
  if (!b_rel) {
    return u4_row;
  }
  return wrap_pos(static_cast<std::int64_t>(u4_row) + rd_state.i4_drow,
                  0x10000);
}

auto fn_shift_col(RpnReader& rd_state, std::uint32_t u4_col, bool b_rel)
    -> std::uint16_t {
  if (!b_rel) {
    return u4_col;
  }
  return wrap_pos(static_cast<std::int64_t>(u4_col) + rd_state.i4_dcol, 0x100);
}

auto fn_push_ref(RpnReader& rd_state, std::uint16_t u2_rw, std::uint16_t u2_cl)
    -> void {
  const bool b_row_rel{(u2_cl & 0x8000) != 0};
  const bool b_col_rel{(u2_cl & 0x4000) != 0};
  const std::uint16_t u2_row{fn_shift_row(rd_state, u2_rw, b_row_rel)};
  const std::uint16_t u2_col{fn_shift_col(
      rd_state, static_cast<std::uint16_t>(u2_cl & 0x3FFF), b_col_rel)};
  const std::uint16_t u2_flags{static_cast<std::uint16_t>(
      (b_row_rel ? 0x8000 : 0) | (b_col_rel ? 0x4000 : 0) | u2_col)};
  fn_push(rd_state, Node{ref_text(u2_row, u2_flags), kInt4PrecAtom});
}

auto fn_push_ref5(RpnReader& rd_state, std::uint16_t u2_rw_field,
                  std::uint8_t u1_cl) -> void {
  const bool b_row_rel{(u2_rw_field & 0x8000) != 0};
  const bool b_col_rel{(u2_rw_field & 0x4000) != 0};
  const std::uint16_t u2_row{fn_shift_row(
      rd_state, static_cast<std::uint16_t>(u2_rw_field & 0x3FFF), b_row_rel)};
  const std::uint16_t u2_col{fn_shift_col(rd_state, u1_cl, b_col_rel)};
  const std::uint16_t u2_flags{static_cast<std::uint16_t>(
      (b_row_rel ? 0x8000 : 0) | (b_col_rel ? 0x4000 : 0) | u2_col)};
  fn_push(rd_state, Node{ref_text(u2_row, u2_flags), kInt4PrecAtom});
}

auto fn_push_refn5(RpnReader& rd_state, std::uint16_t u2_rw_field,
                   std::uint8_t u1_cl) -> void {
  const bool b_row_rel{(u2_rw_field & 0x8000) != 0};
  const bool b_col_rel{(u2_rw_field & 0x4000) != 0};
  std::uint16_t u2_row_out{};
  if (b_row_rel) {
    const std::int32_t i4_raw{static_cast<std::int32_t>(u2_rw_field & 0x3FFF)};
    const std::int32_t i4_delta{i4_raw >= 0x2000 ? i4_raw - 0x4000 : i4_raw};
    u2_row_out = wrap_pos(
        static_cast<std::int64_t>(rd_state.u4_row) + i4_delta, 0x10000);
  } else {
    u2_row_out = static_cast<std::uint16_t>(u2_rw_field & 0x3FFF);
  }
  std::uint16_t u2_col_out{};
  if (b_col_rel) {
    const std::int32_t i4_delta{static_cast<std::int8_t>(u1_cl)};
    u2_col_out =
        wrap_pos(static_cast<std::int64_t>(rd_state.u4_col) + i4_delta, 0x100);
  } else {
    u2_col_out = u1_cl;
  }
  const std::uint16_t u2_flags{static_cast<std::uint16_t>(
      (b_row_rel ? 0x8000 : 0) | (b_col_rel ? 0x4000 : 0) | u2_col_out)};
  fn_push(rd_state, Node{ref_text(u2_row_out, u2_flags), kInt4PrecAtom});
}

auto fn_push_ref_rel(RpnReader& rd_state, std::uint16_t u2_rw_field,
                     std::uint16_t u2_cl_field) -> void {
  const bool b_row_rel{(u2_cl_field & 0x8000) != 0};
  const bool b_col_rel{(u2_cl_field & 0x4000) != 0};
  std::uint16_t u2_row_out{};
  if (b_row_rel) {
    const std::int64_t i8_v{static_cast<std::int64_t>(rd_state.u4_row) +
                            static_cast<std::int16_t>(u2_rw_field)};
    u2_row_out =
        static_cast<std::uint16_t>(((i8_v % 0x10000) + 0x10000) % 0x10000);
  } else {
    u2_row_out = u2_rw_field;
  }
  if (!b_col_rel && (u2_cl_field & 0x3FFF) > 0xFF) {
    rd_state.b_ok = false;
    return;
  }
  std::uint16_t u2_col_out{};
  if (b_col_rel) {
    const std::int32_t i4_dc{
        static_cast<std::int16_t>(static_cast<std::uint16_t>(
            u2_cl_field << 2)) >>
        2};
    const std::int64_t i8_v{
        static_cast<std::int64_t>(rd_state.u4_col) + i4_dc};
    u2_col_out = static_cast<std::uint16_t>(((i8_v % 0x100) + 0x100) % 0x100);
  } else {
    u2_col_out = static_cast<std::uint16_t>(u2_cl_field & 0x3FFF);
  }
  const std::uint16_t u2_flags{static_cast<std::uint16_t>(
      (b_row_rel ? 0x8000 : 0) | (b_col_rel ? 0x4000 : 0) | u2_col_out)};
  fn_push(rd_state, Node{ref_text(u2_row_out, u2_flags), kInt4PrecAtom});
}

auto fn_push_area_rel(RpnReader& rd_state, std::uint32_t u4_r1,
                      std::uint32_t u4_r2, std::uint32_t u4_c1,
                      std::uint32_t u4_c2) -> void {
  const auto fn_row{[](std::uint16_t u2_base, std::uint16_t u2_field,
                       bool b_rel) -> std::uint16_t {
    if (!b_rel) {
      return u2_field;
    }
    const std::int64_t i8_v{static_cast<std::int64_t>(u2_base) +
                            static_cast<std::int16_t>(u2_field)};
    return static_cast<std::uint16_t>(((i8_v % 0x10000) + 0x10000) % 0x10000);
  }};
  const auto fn_col{[](std::uint16_t u2_base, std::uint16_t u2_field,
                       bool b_rel) -> std::optional<std::uint16_t> {
    if (!b_rel) {
      if ((u2_field & 0x3FFF) > 0xFF) {
        return std::nullopt;
      }
      return static_cast<std::uint16_t>(u2_field & 0x3FFF);
    }
    const std::int32_t i4_dc{
        static_cast<std::int16_t>(static_cast<std::uint16_t>(
            u2_field << 2)) >>
        2};
    const std::int64_t i8_v{static_cast<std::int64_t>(u2_base) + i4_dc};
    return static_cast<std::uint16_t>(((i8_v % 0x100) + 0x100) % 0x100);
  }};
  const bool b_r1_rel{(u4_c1 & 0x8000) != 0};
  const bool b_r2_rel{(u4_c2 & 0x8000) != 0};
  const bool b_c1_rel{(u4_c1 & 0x4000) != 0};
  const bool b_c2_rel{(u4_c2 & 0x4000) != 0};
  const std::uint16_t u2_r1{fn_row(rd_state.u4_row, u4_r1, b_r1_rel)};
  const std::uint16_t u2_r2{fn_row(rd_state.u4_row, u4_r2, b_r2_rel)};
  const auto opt_c1{fn_col(rd_state.u4_col, u4_c1, b_c1_rel)};
  const auto opt_c2{fn_col(rd_state.u4_col, u4_c2, b_c2_rel)};
  if (!opt_c1 || !opt_c2 || u2_r1 > u2_r2 || *opt_c1 > *opt_c2) {
    rd_state.b_ok = false;
    return;
  }
  const std::uint16_t u2_f1{static_cast<std::uint16_t>(
      (b_r1_rel ? 0x8000 : 0) | (b_c1_rel ? 0x4000 : 0) | *opt_c1)};
  const std::uint16_t u2_f2{static_cast<std::uint16_t>(
      (b_r2_rel ? 0x8000 : 0) | (b_c2_rel ? 0x4000 : 0) | *opt_c2)};
  fn_push(rd_state, Node{ref_text(u2_r1, u2_f1) + ":" + ref_text(u2_r2, u2_f2),
                         kInt4PrecAtom});
}

auto fn_push_area_abs(RpnReader& rd_state, std::uint32_t u4_r1,
                      std::uint32_t u4_r2, std::uint32_t u4_c1,
                      std::uint32_t u4_c2) -> void {
  const bool b_r1_rel{(u4_c1 & 0x8000) != 0};
  const bool b_c1_rel{(u4_c1 & 0x4000) != 0};
  const bool b_r2_rel{(u4_c2 & 0x8000) != 0};
  const bool b_c2_rel{(u4_c2 & 0x4000) != 0};
  const std::uint16_t u2_r1{fn_shift_row(rd_state, u4_r1, b_r1_rel)};
  const std::uint16_t u2_r2{fn_shift_row(rd_state, u4_r2, b_r2_rel)};
  const std::uint16_t u2_c1{fn_shift_col(
      rd_state, static_cast<std::uint16_t>(u4_c1 & 0x3FFF), b_c1_rel)};
  const std::uint16_t u2_c2{fn_shift_col(
      rd_state, static_cast<std::uint16_t>(u4_c2 & 0x3FFF), b_c2_rel)};
  if (u2_r1 > u2_r2 || u2_c1 > u2_c2) {
    rd_state.b_ok = false;
    return;
  }
  const std::uint16_t u2_f1{static_cast<std::uint16_t>(
      (b_r1_rel ? 0x8000 : 0) | (b_c1_rel ? 0x4000 : 0) | u2_c1)};
  const std::uint16_t u2_f2{static_cast<std::uint16_t>(
      (b_r2_rel ? 0x8000 : 0) | (b_c2_rel ? 0x4000 : 0) | u2_c2)};
  fn_push(rd_state, Node{ref_text(u2_r1, u2_f1) + ":" + ref_text(u2_r2, u2_f2),
                         kInt4PrecAtom});
}

auto fn_push_area5(RpnReader& rd_state, std::uint16_t u2_r1w,
                   std::uint16_t u2_r2w, std::uint8_t u1_c1,
                   std::uint8_t u1_c2) -> void {
  const bool b_r1_rel{(u2_r1w & 0x8000) != 0};
  const bool b_c1_rel{(u2_r1w & 0x4000) != 0};
  const bool b_r2_rel{(u2_r2w & 0x8000) != 0};
  const bool b_c2_rel{(u2_r2w & 0x4000) != 0};
  const std::uint16_t u2_r1{fn_shift_row(
      rd_state, static_cast<std::uint16_t>(u2_r1w & 0x3FFF), b_r1_rel)};
  const std::uint16_t u2_r2{fn_shift_row(
      rd_state, static_cast<std::uint16_t>(u2_r2w & 0x3FFF), b_r2_rel)};
  const std::uint16_t u2_c1{fn_shift_col(rd_state, u1_c1, b_c1_rel)};
  const std::uint16_t u2_c2{fn_shift_col(rd_state, u1_c2, b_c2_rel)};
  if (u2_r1 > u2_r2 || u2_c1 > u2_c2) {
    rd_state.b_ok = false;
    return;
  }
  const std::uint16_t u2_f1{static_cast<std::uint16_t>(
      (b_r1_rel ? 0x8000 : 0) | (b_c1_rel ? 0x4000 : 0) | u2_c1)};
  const std::uint16_t u2_f2{static_cast<std::uint16_t>(
      (b_r2_rel ? 0x8000 : 0) | (b_c2_rel ? 0x4000 : 0) | u2_c2)};
  fn_push(rd_state, Node{ref_text(u2_r1, u2_f1) + ":" + ref_text(u2_r2, u2_f2),
                         kInt4PrecAtom});
}

auto fn_push_arean5(RpnReader& rd_state, std::uint16_t u2_r1w,
                    std::uint16_t u2_r2w, std::uint8_t u1_c1,
                    std::uint8_t u1_c2) -> void {
  const auto fn_row{
      [&](std::uint16_t u2_field) -> std::uint16_t {
        const bool b_rel{(u2_field & 0x8000) != 0};
        if (!b_rel) {
          return static_cast<std::uint16_t>(u2_field & 0x3FFF);
        }
        const std::int32_t i4_raw{
            static_cast<std::int32_t>(u2_field & 0x3FFF)};
        const std::int32_t i4_delta{
            i4_raw >= 0x2000 ? i4_raw - 0x4000 : i4_raw};
        return wrap_pos(static_cast<std::int64_t>(rd_state.u4_row) + i4_delta,
                        0x10000);
      }};
  const auto fn_col{
      [&](std::uint8_t u1_field, bool b_rel) -> std::uint16_t {
        if (!b_rel) {
          return u1_field;
        }
        const std::int32_t i4_delta{
            static_cast<std::int8_t>(u1_field)};
        return wrap_pos(static_cast<std::int64_t>(rd_state.u4_col) + i4_delta,
                        0x100);
      }};
  const bool b_r1_rel{(u2_r1w & 0x8000) != 0};
  const bool b_c1_rel{(u2_r1w & 0x4000) != 0};
  const bool b_r2_rel{(u2_r2w & 0x8000) != 0};
  const bool b_c2_rel{(u2_r2w & 0x4000) != 0};
  const std::uint16_t u2_r1{fn_row(u2_r1w)};
  const std::uint16_t u2_r2{fn_row(u2_r2w)};
  const std::uint16_t u2_c1{fn_col(u1_c1, b_c1_rel)};
  const std::uint16_t u2_c2{fn_col(u1_c2, b_c2_rel)};
  if (u2_r1 > u2_r2 || u2_c1 > u2_c2) {
    rd_state.b_ok = false;
    return;
  }
  const std::uint16_t u2_f1{static_cast<std::uint16_t>(
      (b_r1_rel ? 0x8000 : 0) | (b_c1_rel ? 0x4000 : 0) | u2_c1)};
  const std::uint16_t u2_f2{static_cast<std::uint16_t>(
      (b_r2_rel ? 0x8000 : 0) | (b_c2_rel ? 0x4000 : 0) | u2_c2)};
  fn_push(rd_state, Node{ref_text(u2_r1, u2_f1) + ":" + ref_text(u2_r2, u2_f2),
                         kInt4PrecAtom});
}

auto fn_array_text(RpnReader& rd_state) -> std::string {
  if (!fn_need_extra(rd_state, 3)) {
    return {};
  }
  const std::size_t st_cols{std::size_t{fn_u1_extra(rd_state)} + 1};
  const std::size_t st_rows{std::size_t{fn_u2_extra(rd_state)} + 1};
  std::string str_out{"{"};
  for (std::size_t st_r{0}; st_r < st_rows; ++st_r) {
    for (std::size_t st_c{0}; st_c < st_cols; ++st_c) {
      if (st_r != 0 && st_c == 0) {
        str_out.push_back(';');
      } else if (st_r != 0 || st_c != 0) {
        str_out.push_back(',');
      }
      if (!fn_need_extra(rd_state, 1)) {
        return {};
      }
      switch (fn_u1_extra(rd_state)) {
        case 0x00: {
          if (!fn_need_extra(rd_state, 8)) {
            return {};
          }
          rd_state.st_extra += 8;
          break;
        }
        case 0x01: {
          if (!fn_need_extra(rd_state, 8)) {
            return {};
          }
          const double fp8_v{fn_f8_extra(rd_state)};
          if (!std::isfinite(fp8_v)) {
            rd_state.b_ok = false;
            return {};
          }
          str_out += num_text(fp8_v);
          break;
        }
        case 0x02: {
          if (!fn_need_extra(rd_state, 3)) {
            return {};
          }
          const std::uint16_t u2_cch{fn_u2_extra(rd_state)};
          const std::uint8_t u1_flags{fn_u1_extra(rd_state)};
          std::string str_raw{};
          if ((u1_flags & 0x01) != 0) {
            if (!fn_need_extra(rd_state, std::size_t{u2_cch} * 2)) {
              return {};
            }
            const std::size_t st_start{rd_state.st_extra};
            rd_state.st_extra += std::size_t{u2_cch} * 2;
            str_raw =
                u16_units_to_utf8(rd_state.sp_extra.subspan(st_start), u2_cch);
          } else {
            if (!fn_need_extra(rd_state, u2_cch)) {
              return {};
            }
            str_raw.reserve(u2_cch);
            for (std::size_t st_i{0}; st_i < u2_cch; ++st_i) {
              core::latin1_push(str_raw, fn_u1_extra(rd_state));
            }
          }
          str_out += quote_text(str_raw);
          break;
        }
        case 0x04: {
          if (!fn_need_extra(rd_state, 8)) {
            return {};
          }
          const std::uint8_t u1_b{fn_u1_extra(rd_state)};
          if (u1_b > 1) {
            rd_state.b_ok = false;
            return {};
          }
          rd_state.st_extra += 7;
          str_out += u1_b != 0 ? "TRUE" : "FALSE";
          break;
        }
        case 0x10: {
          if (!fn_need_extra(rd_state, 8)) {
            return {};
          }
          const std::uint16_t u2_code{fn_u2_extra(rd_state)};
          if (u2_code > 0xFF) {
            rd_state.b_ok = false;
            return {};
          }
          const auto opt_text{err_text(static_cast<core::CellErr>(u2_code))};
          if (!opt_text) {
            rd_state.b_ok = false;
            return {};
          }
          rd_state.st_extra += 6;
          str_out += *opt_text;
          break;
        }
        default:
          rd_state.b_ok = false;
          return {};
      }
    }
  }
  str_out.push_back('}');
  return str_out;
}

auto fn_push_call(RpnReader& rd_state, std::string_view str_name,
                  std::uint32_t u4_args) -> void {
  std::vector<Node> vec_args_rev{};
  vec_args_rev.reserve(u4_args);
  for (std::uint32_t u4_n{0}; u4_n < u4_args; ++u4_n) {
    auto opt_arg{fn_pop(rd_state)};
    if (!opt_arg) {
      return;
    }
    vec_args_rev.push_back(std::move(*opt_arg));
  }
  std::string str_out{std::string{str_name} + "("};
  for (std::size_t st_i{vec_args_rev.size()}; st_i-- > 0;) {
    if (st_i + 1 < vec_args_rev.size()) {
      str_out.push_back(',');
    }
    str_out += vec_args_rev[st_i].str_text;
  }
  str_out.push_back(')');
  fn_push(rd_state, Node{std::move(str_out), kInt4PrecAtom});
}

enum class RunStep : std::uint8_t {
  kNext,
  kAgain,
};

auto fn_run_control(RpnReader& rd_state, Ptg e_ptg) -> bool {
  if (e_ptg == Ptg::kExp || e_ptg == Ptg::kTbl) {
    if (rd_state.st_pos != 1 || !fn_need(rd_state, 4)) {
      rd_state.b_ok = false;
      return true;
    }
    rd_state.rtext_result.b_shared = true;
    rd_state.rtext_result.u4_base_row = fn_u2_next(rd_state);
    rd_state.rtext_result.u4_base_col = fn_u2_next(rd_state);
    return true;
  }
  if (e_ptg == Ptg::kSpace) {
    if (!fn_need(rd_state, 2)) {
      return true;
    }
    rd_state.st_pos += 2;
    return true;
  }
  if (e_ptg == Ptg::kAttr) {
    if (!fn_need(rd_state, 3)) {
      return true;
    }
    const std::uint8_t u1_type{fn_u1_next(rd_state)};
    const std::uint16_t u2_data{fn_u2_next(rd_state)};
    if ((u1_type & 0x04) != 0) {
      const std::size_t st_jump{(std::size_t{u2_data} + 1) * 2};
      if (!fn_need(rd_state, st_jump)) {
        return true;
      }
      rd_state.st_pos += st_jump;
    }
    return true;
  }
  if (e_ptg == Ptg::kStr) {
    fn_push_str_token(rd_state);
    return true;
  }
  return false;
}

auto fn_push_isect(RpnReader& rd_state) -> void {
  const auto opt_right{fn_pop(rd_state)};
  const auto opt_left{fn_pop(rd_state)};
  if (!opt_left || !opt_right) {
    return;
  }
  fn_push(rd_state, Node{wrap_left(*opt_left, kInt4PrecAtom) + " " +
                             wrap_right(*opt_right, kInt4PrecAtom),
                         kInt4PrecAtom});
}

auto fn_push_list(RpnReader& rd_state) -> void {
  const auto opt_right{fn_pop(rd_state)};
  const auto opt_left{fn_pop(rd_state)};
  if (!opt_left || !opt_right) {
    return;
  }
  fn_push(rd_state, Node{opt_left->str_text + "," + opt_right->str_text, 0});
}

auto fn_push_range(RpnReader& rd_state) -> void {
  const auto opt_right{fn_pop(rd_state)};
  const auto opt_left{fn_pop(rd_state)};
  if (!opt_left || !opt_right) {
    return;
  }
  fn_push(rd_state, Node{wrap_left(*opt_left, kInt4PrecAtom) + ":" +
                             (opt_right->i4_prec < kInt4PrecAtom
                                  ? "(" + opt_right->str_text + ")"
                                  : opt_right->str_text),
                         kInt4PrecAtom});
}

auto fn_push_uplus(RpnReader& rd_state) -> void {
  const auto opt_v{fn_pop(rd_state)};
  if (!opt_v) {
    return;
  }
  fn_push(rd_state,
          Node{"+" + wrap_left(*opt_v, kInt4PrecUnary), kInt4PrecUnary});
}

auto fn_push_uminus(RpnReader& rd_state) -> void {
  const auto opt_v{fn_pop(rd_state)};
  if (!opt_v) {
    return;
  }
  fn_push(rd_state,
          Node{"-" + wrap_left(*opt_v, kInt4PrecUnary), kInt4PrecUnary});
}

auto fn_push_percent(RpnReader& rd_state) -> void {
  const auto opt_v{fn_pop(rd_state)};
  if (!opt_v) {
    return;
  }
  fn_push(rd_state, Node{wrap_left(*opt_v, kInt4PrecPct) + "%", kInt4PrecPct});
}

auto fn_push_paren(RpnReader& rd_state) -> void {
  const auto opt_v{fn_pop(rd_state)};
  if (!opt_v) {
    return;
  }
  fn_push(rd_state, Node{"(" + opt_v->str_text + ")", kInt4PrecAtom});
}

[[nodiscard]] auto fn_push_err(RpnReader& rd_state) -> RunStep {
  if (!fn_need(rd_state, 1)) {
    return RunStep::kAgain;
  }
  const auto opt_text{
      err_text(static_cast<core::CellErr>(fn_u1_next(rd_state)))};
  if (!opt_text) {
    rd_state.b_ok = false;
    return RunStep::kAgain;
  }
  fn_push(rd_state, Node{std::string{*opt_text}, kInt4PrecAtom});
  return RunStep::kNext;
}

auto fn_push_bool(RpnReader& rd_state) -> void {
  if (!fn_need(rd_state, 1)) {
    return;
  }
  fn_push(rd_state,
          Node{fn_u1_next(rd_state) != 0 ? "TRUE" : "FALSE", kInt4PrecAtom});
}

auto fn_push_int(RpnReader& rd_state) -> void {
  if (!fn_need(rd_state, 2)) {
    return;
  }
  std::array<char, 8> arr_buf{};
  const auto res_num{
      std::to_chars(arr_buf.data(), std::to_address(arr_buf.end()),
                    fn_u2_next(rd_state))};
  fn_push(rd_state, Node{std::string{arr_buf.data(),
                                static_cast<std::size_t>(res_num.ptr -
                                                         arr_buf.data())},
                   kInt4PrecAtom});
}

[[nodiscard]] auto fn_push_num(RpnReader& rd_state) -> RunStep {
  if (!fn_need(rd_state, 8)) {
    return RunStep::kAgain;
  }
  const double fp8_v{fn_f8_next(rd_state)};
  if (!std::isfinite(fp8_v)) {
    rd_state.b_ok = false;
    return RunStep::kAgain;
  }
  fn_push(rd_state, Node{num_text(fp8_v), kInt4PrecAtom});
  return RunStep::kNext;
}

[[nodiscard]] auto fn_run_operator(RpnReader& rd_state, Ptg e_ptg)
    -> RunStep {
  switch (e_ptg) {
    case Ptg::kAdd:
      fn_push_binary(rd_state, "+", kInt4PrecAdd);
      return RunStep::kNext;
    case Ptg::kSub:
      fn_push_binary(rd_state, "-", kInt4PrecAdd);
      return RunStep::kNext;
    case Ptg::kMul:
      fn_push_binary(rd_state, "*", kInt4PrecMul);
      return RunStep::kNext;
    case Ptg::kDiv:
      fn_push_binary(rd_state, "/", kInt4PrecMul);
      return RunStep::kNext;
    case Ptg::kPow:
      fn_push_binary(rd_state, "^", kInt4PrecPow);
      return RunStep::kNext;
    case Ptg::kConcat:
      fn_push_binary(rd_state, "&", kInt4PrecConcat);
      return RunStep::kNext;
    case Ptg::kLt:
      fn_push_binary(rd_state, "<", kInt4PrecCmp);
      return RunStep::kNext;
    case Ptg::kLe:
      fn_push_binary(rd_state, "<=", kInt4PrecCmp);
      return RunStep::kNext;
    case Ptg::kEq:
      fn_push_binary(rd_state, "=", kInt4PrecCmp);
      return RunStep::kNext;
    case Ptg::kGe:
      fn_push_binary(rd_state, ">=", kInt4PrecCmp);
      return RunStep::kNext;
    case Ptg::kGt:
      fn_push_binary(rd_state, ">", kInt4PrecCmp);
      return RunStep::kNext;
    case Ptg::kNe:
      fn_push_binary(rd_state, "<>", kInt4PrecCmp);
      return RunStep::kNext;
    case Ptg::kIsect:
      fn_push_isect(rd_state);
      return RunStep::kNext;
    case Ptg::kList:
      fn_push_list(rd_state);
      return RunStep::kNext;
    case Ptg::kRange:
      fn_push_range(rd_state);
      return RunStep::kNext;
    case Ptg::kUplus:
      fn_push_uplus(rd_state);
      return RunStep::kNext;
    case Ptg::kUminus:
      fn_push_uminus(rd_state);
      return RunStep::kNext;
    case Ptg::kPercent:
      fn_push_percent(rd_state);
      return RunStep::kNext;
    case Ptg::kParen:
      fn_push_paren(rd_state);
      return RunStep::kNext;
    case Ptg::kMissarg:
      fn_push(rd_state, Node{"", kInt4PrecAtom});
      return RunStep::kNext;
    case Ptg::kErr:
      return fn_push_err(rd_state);
    case Ptg::kBool:
      fn_push_bool(rd_state);
      return RunStep::kNext;
    case Ptg::kInt:
      fn_push_int(rd_state);
      return RunStep::kNext;
    case Ptg::kNum:
      return fn_push_num(rd_state);
    default:
      break;
  }
  return RunStep::kAgain;
}

auto fn_read_func(RpnReader& rd_state) -> void {
  if (!fn_need(rd_state, 2)) {
    return;
  }
  const std::uint16_t u2_ift{fn_u2_next(rd_state)};
  const FuncDef* p_def{fn_def(u2_ift)};
  if (p_def == nullptr || p_def->u2_min != p_def->u2_max) {
    rd_state.b_ok = false;
    return;
  }
  fn_push_call(rd_state, p_def->str_name, p_def->u2_max);
}

auto fn_read_funcvar(RpnReader& rd_state) -> void {
  if (!fn_need(rd_state, 3)) {
    return;
  }
  const std::uint16_t u2_cargs{fn_u1_next(rd_state)};
  const std::uint16_t u2_ift{fn_u2_next(rd_state)};
  if (u2_ift == 0xFFFF) {
    if (!fn_need(rd_state, 2)) {
      return;
    }
    const std::uint16_t u2_cch{fn_u1_next(rd_state)};
    const std::uint8_t u1_flags{fn_u1_next(rd_state)};
    const auto opt_name{fn_read_token_str(rd_state, u2_cch, u1_flags)};
    if (!opt_name) {
      return;
    }
    fn_push_call(rd_state, *opt_name, u2_cargs & 0x7F);
    return;
  }
  const FuncDef* p_def{fn_def(u2_ift)};
  if (p_def == nullptr) {
    rd_state.b_ok = false;
    return;
  }
  fn_push_call(rd_state, p_def->str_name, u2_cargs & 0x7F);
}

auto fn_read_ref(RpnReader& rd_state) -> void {
  if (rd_state.b_biff5) {
    if (!fn_need(rd_state, 3)) {
      return;
    }
    const std::uint16_t u2_rw{fn_u2_next(rd_state)};
    const std::uint8_t u1_cl{fn_u1_next(rd_state)};
    fn_push_ref5(rd_state, u2_rw, u1_cl);
    return;
  }
  if (!fn_need(rd_state, 4)) {
    return;
  }
  const std::uint16_t u2_rw{fn_u2_next(rd_state)};
  const std::uint16_t u2_cl{fn_u2_next(rd_state)};
  fn_push_ref(rd_state, u2_rw, u2_cl);
}

auto fn_read_area(RpnReader& rd_state) -> void {
  if (rd_state.b_biff5) {
    if (!fn_need(rd_state, 6)) {
      return;
    }
    const std::uint16_t u2_r1{fn_u2_next(rd_state)};
    const std::uint16_t u2_r2{fn_u2_next(rd_state)};
    const std::uint8_t u1_c1{fn_u1_next(rd_state)};
    const std::uint8_t u1_c2{fn_u1_next(rd_state)};
    fn_push_area5(rd_state, u2_r1, u2_r2, u1_c1, u1_c2);
    return;
  }
  if (!fn_need(rd_state, 8)) {
    return;
  }
  const std::uint16_t u2_r1{fn_u2_next(rd_state)};
  const std::uint16_t u2_r2{fn_u2_next(rd_state)};
  const std::uint16_t u2_c1{fn_u2_next(rd_state)};
  const std::uint16_t u2_c2{fn_u2_next(rd_state)};
  fn_push_area_abs(rd_state, u2_r1, u2_r2, u2_c1, u2_c2);
}

auto fn_read_refn(RpnReader& rd_state) -> void {
  if (rd_state.b_biff5) {
    if (!fn_need(rd_state, 3)) {
      return;
    }
    const std::uint16_t u2_rw{fn_u2_next(rd_state)};
    const std::uint8_t u1_cl{fn_u1_next(rd_state)};
    fn_push_refn5(rd_state, u2_rw, u1_cl);
    return;
  }
  if (!fn_need(rd_state, 4)) {
    return;
  }
  const std::uint16_t u2_rw{fn_u2_next(rd_state)};
  const std::uint16_t u2_cl{fn_u2_next(rd_state)};
  fn_push_ref_rel(rd_state, u2_rw, u2_cl);
}

auto fn_read_arean(RpnReader& rd_state) -> void {
  if (rd_state.b_biff5) {
    if (!fn_need(rd_state, 6)) {
      return;
    }
    const std::uint16_t u2_r1{fn_u2_next(rd_state)};
    const std::uint16_t u2_r2{fn_u2_next(rd_state)};
    const std::uint8_t u1_c1{fn_u1_next(rd_state)};
    const std::uint8_t u1_c2{fn_u1_next(rd_state)};
    fn_push_arean5(rd_state, u2_r1, u2_r2, u1_c1, u1_c2);
    return;
  }
  if (!fn_need(rd_state, 8)) {
    return;
  }
  const std::uint16_t u2_r1{fn_u2_next(rd_state)};
  const std::uint16_t u2_r2{fn_u2_next(rd_state)};
  const std::uint16_t u2_c1{fn_u2_next(rd_state)};
  const std::uint16_t u2_c2{fn_u2_next(rd_state)};
  fn_push_area_rel(rd_state, u2_r1, u2_r2, u2_c1, u2_c2);
}

auto fn_run_ref(RpnReader& rd_state, PtgKind e_id) -> void {
  switch (e_id) {
    case PtgKind::kArray: {
      if (!fn_need(rd_state, 7)) {
        return;
      }
      rd_state.st_pos += 7;
      fn_push(rd_state, Node{fn_array_text(rd_state), kInt4PrecAtom});
      return;
    }
    case PtgKind::kFunc:
      fn_read_func(rd_state);
      return;
    case PtgKind::kFuncVar:
      fn_read_funcvar(rd_state);
      return;
    case PtgKind::kName:
      rd_state.b_ok = false;
      return;
    case PtgKind::kRef:
      fn_read_ref(rd_state);
      return;
    case PtgKind::kArea:
      fn_read_area(rd_state);
      return;
    case PtgKind::kMemArea:
    case PtgKind::kMemNoMem:
    case PtgKind::kMemErr: {
      if (!fn_need(rd_state, 6)) {
        return;
      }
      rd_state.st_pos += 6;
      return;
    }
    case PtgKind::kMemFunc: {
      if (!fn_need(rd_state, 2)) {
        return;
      }
      rd_state.st_pos += 2;
      return;
    }
    case PtgKind::kRefErr: {
      if (!fn_need(rd_state, 4)) {
        return;
      }
      rd_state.st_pos += 4;
      fn_push(rd_state, Node{"#REF!", kInt4PrecAtom});
      return;
    }
    case PtgKind::kAreaErr: {
      if (!fn_need(rd_state, 8)) {
        return;
      }
      rd_state.st_pos += 8;
      fn_push(rd_state, Node{"#REF!", kInt4PrecAtom});
      return;
    }
    case PtgKind::kRefN:
      fn_read_refn(rd_state);
      return;
    case PtgKind::kAreaN:
      fn_read_arean(rd_state);
      return;
    default:
      rd_state.b_ok = false;
      return;
  }
}

auto fn_run(RpnReader& rd_state) -> std::optional<RpnText> {
  while (rd_state.b_ok && rd_state.st_pos < rd_state.sp_rpn.size()) {
    const Ptg e_ptg{static_cast<Ptg>(
        std::to_integer<std::uint8_t>(rd_state.sp_rpn[rd_state.st_pos]))};
    rd_state.st_pos += 1;
    if (fn_run_control(rd_state, e_ptg)) {
      continue;
    }
    if (fn_run_operator(rd_state, e_ptg) != RunStep::kAgain) {
      continue;
    }
    if (!rd_state.b_ok) {
      break;
    }
    if (static_cast<std::uint8_t>(e_ptg) < 0x20) {
      rd_state.b_ok = false;
      break;
    }
    fn_run_ref(rd_state,
               static_cast<PtgKind>(static_cast<std::uint8_t>(e_ptg) & 0x1F));
    if (!rd_state.b_ok) {
      break;
    }
  }
  if (!rd_state.b_ok || rd_state.vec_stack.size() != 1 ||
      rd_state.rtext_result.b_shared) {
    if (!rd_state.b_ok || !rd_state.rtext_result.b_shared) {
      return std::nullopt;
    }
    return rd_state.rtext_result;
  }
  rd_state.rtext_result.str_formula =
      std::move(rd_state.vec_stack.back().str_text);
  if (rd_state.rtext_result.str_formula.empty()) {
    return std::nullopt;
  }
  return rd_state.rtext_result;
}

auto decode_rpn_impl(std::span<const std::byte> sp_rpn, std::uint32_t u4_row,
                     std::uint32_t u4_col, bool b_biff5,
                     std::uint16_t u2_codepage, std::int32_t i4_drow,
                     std::int32_t i4_dcol, std::span<const std::byte> sp_array)
    -> std::optional<RpnText> {
  if (sp_rpn.empty()) {
    return std::nullopt;
  }
  RpnReader rd_state{};
  rd_state.sp_rpn = sp_rpn;
  rd_state.u4_row = u4_row;
  rd_state.u4_col = u4_col;
  rd_state.b_biff5 = b_biff5;
  rd_state.u2_codepage = u2_codepage;
  rd_state.i4_drow = i4_drow;
  rd_state.i4_dcol = i4_dcol;
  rd_state.sp_extra = sp_array;
  return fn_run(rd_state);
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
