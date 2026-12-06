module cppxls.formula;

import std;
import cppxls.core;

namespace cppxls::formula {

namespace {

constexpr std::size_t kst_depth_max = 128;

auto col_value(std::string_view str_letters) -> std::optional<std::uint32_t> {
  std::uint32_t u4_col{0};
  for (const char ch : str_letters) {
    if (ch < 'A' || ch > 'Z') {
      return std::nullopt;
    }
    u4_col = u4_col * 26 + static_cast<std::uint32_t>(ch - 'A' + 1);
    if (u4_col > 256) {
      return std::nullopt;
    }
  }
  if (u4_col == 0 || u4_col > 256) {
    return std::nullopt;
  }
  return u4_col - 1;
}

auto parse_ref_word(std::string_view str_word) -> std::optional<RefField> {
  std::size_t st_i{0};
  RefField ref;
  if (st_i < str_word.size() && str_word[st_i] == '$') {
    ref.b_abs_col = true;
    st_i += 1;
  }
  const std::size_t kst_letters{st_i};
  while (st_i < str_word.size() && str_word[st_i] >= 'A' &&
         str_word[st_i] <= 'Z') {
    st_i += 1;
  }
  const std::string_view kstr_letters{
      str_word.substr(kst_letters, st_i - kst_letters)};
  if (kstr_letters.empty() || kstr_letters.size() > 3) {
    return std::nullopt;
  }
  if (st_i < str_word.size() && str_word[st_i] == '$') {
    ref.b_abs_row = true;
    st_i += 1;
  }
  const std::size_t kst_digits{st_i};
  while (st_i < str_word.size() && str_word[st_i] >= '0' &&
         str_word[st_i] <= '9') {
    st_i += 1;
  }
  if (st_i != str_word.size() || st_i == kst_digits) {
    return std::nullopt;
  }
  const auto o_col{col_value(kstr_letters)};
  if (!o_col) {
    return std::nullopt;
  }
  std::uint64_t u8_row{0};
  for (std::size_t st_d{kst_digits}; st_d < st_i; ++st_d) {
    u8_row = u8_row * 10 +
             static_cast<std::uint64_t>(str_word[st_d] - '0');
    if (u8_row > 0x10000) {
      return std::nullopt;
    }
  }
  if (u8_row == 0) {
    return std::nullopt;
  }
  ref.u4_col = static_cast<std::uint16_t>(*o_col);
  ref.u4_row = static_cast<std::uint16_t>(u8_row - 1);
  return ref;
}

struct DepthScope {
  std::size_t& st_depth;
  explicit DepthScope(std::size_t& st_depth_in) : st_depth{st_depth_in} {
    ++st_depth;
  }
  ~DepthScope() { --st_depth; }
};

auto fn_parse_concat(Parser& ps) -> core::Result<std::uint32_t>;
auto fn_parse_add(Parser& ps) -> core::Result<std::uint32_t>;
auto fn_parse_term(Parser& ps) -> core::Result<std::uint32_t>;
auto fn_parse_pow(Parser& ps) -> core::Result<std::uint32_t>;
auto fn_parse_unary(Parser& ps) -> core::Result<std::uint32_t>;
auto fn_parse_postfix(Parser& ps) -> core::Result<std::uint32_t>;
auto fn_parse_primary(Parser& ps) -> core::Result<std::uint32_t>;

auto fn_peek(Parser& ps) -> const Tok& {
  static constexpr Tok kTok_end{};
  if (ps.st_pos >= ps.vec_toks.size()) {
    return kTok_end;
  }
  return ps.vec_toks[ps.st_pos];
}

auto fn_match_op(Parser& ps, std::string_view str_op) -> bool {
  if (fn_peek(ps).e_kind == Tok::E::kOp && fn_peek(ps).str_text == str_op) {
    ps.st_pos += 1;
    return true;
  }
  return false;
}

auto fn_fail_msg(std::string_view str_msg) -> core::Result<std::uint32_t> {
  return core::fail(core::ErrorCode::kInvalid, str_msg);
}

auto fn_add_node(Parser& ps, Ast ast_node) -> std::uint32_t {
  ps.vec_nodes.push_back(std::move(ast_node));
  return static_cast<std::uint32_t>(ps.vec_nodes.size() - 1);
}

auto fn_unit_depth(Parser& ps, std::uint32_t u4_node) -> std::uint16_t {
  return ps.vec_nodes[u4_node].u2_unit_depth;
}

auto fn_merge_unit(Parser& ps, std::uint32_t u4_node, std::uint32_t u4_other)
    -> void {
  Ast& ast_node{ps.vec_nodes[u4_node]};
  ast_node.u2_unit_depth =
      std::max(ast_node.u2_unit_depth, fn_unit_depth(ps, u4_other));
}

auto fn_add_unit(Parser& ps, std::uint32_t u4_node) -> void {
  Ast& ast_node{ps.vec_nodes[u4_node]};
  ast_node.u2_unit_depth =
      static_cast<std::uint16_t>(ast_node.u2_unit_depth + 1);
}

auto fn_add_arg(Parser& ps, std::uint32_t u4_node, std::uint32_t u4_arg)
    -> void {
  ps.vec_nodes[u4_node].vec_args.push_back(u4_arg);
}

auto fn_add_unary(Parser& ps, Ast::E e_kind, std::uint32_t u4_child)
    -> std::uint32_t {
  Ast ast_node;
  ast_node.e_kind = e_kind;
  ast_node.u2_unit_depth =
      static_cast<std::uint16_t>(fn_unit_depth(ps, u4_child) + 1);
  ast_node.vec_kids = {u4_child};
  return fn_add_node(ps, std::move(ast_node));
}

auto fn_add_bin(Parser& ps, std::uint8_t u1_ptg, std::uint32_t u4_left,
                std::uint32_t u4_right) -> std::uint32_t {
  Ast ast_bin;
  ast_bin.e_kind = Ast::E::kBin;
  ast_bin.u1_op = u1_ptg;
  ast_bin.u2_unit_depth =
      std::max(fn_unit_depth(ps, u4_left), fn_unit_depth(ps, u4_right));
  ast_bin.vec_kids = {u4_left, u4_right};
  return fn_add_node(ps, std::move(ast_bin));
}

auto fn_parse_concat(Parser& ps) -> core::Result<std::uint32_t> {
  auto res_left{fn_parse_add(ps)};
  if (!res_left) {
    return res_left;
  }
  std::uint32_t u4_node{*res_left};
  while (fn_match_op(ps, "&")) {
    auto res_right{fn_parse_add(ps)};
    if (!res_right) {
      return res_right;
    }
    u4_node = fn_add_bin(ps, ku1_ptg_concat, u4_node, *res_right);
  }
  return u4_node;
}

auto fn_parse_add(Parser& ps) -> core::Result<std::uint32_t> {
  auto res_left{fn_parse_term(ps)};
  if (!res_left) {
    return res_left;
  }
  std::uint32_t u4_node{*res_left};
  while (true) {
    std::uint8_t u1_ptg{0};
    if (fn_match_op(ps, "+")) {
      u1_ptg = ku1_ptg_add;
    } else if (fn_match_op(ps, "-")) {
      u1_ptg = ku1_ptg_sub;
    } else {
      break;
    }
    auto res_right{fn_parse_term(ps)};
    if (!res_right) {
      return res_right;
    }
    u4_node = fn_add_bin(ps, u1_ptg, u4_node, *res_right);
  }
  return u4_node;
}

auto fn_parse_term(Parser& ps) -> core::Result<std::uint32_t> {
  auto res_left{fn_parse_pow(ps)};
  if (!res_left) {
    return res_left;
  }
  std::uint32_t u4_node{*res_left};
  while (true) {
    std::uint8_t u1_ptg{0};
    if (fn_match_op(ps, "*")) {
      u1_ptg = ku1_ptg_mul;
    } else if (fn_match_op(ps, "/")) {
      u1_ptg = ku1_ptg_div;
    } else {
      break;
    }
    auto res_right{fn_parse_pow(ps)};
    if (!res_right) {
      return res_right;
    }
    u4_node = fn_add_bin(ps, u1_ptg, u4_node, *res_right);
  }
  return u4_node;
}

auto fn_parse_pow(Parser& ps) -> core::Result<std::uint32_t> {
  auto res_left{fn_parse_unary(ps)};
  if (!res_left) {
    return res_left;
  }
  std::uint32_t u4_node{*res_left};
  while (fn_match_op(ps, "^")) {
    auto res_right{fn_parse_unary(ps)};
    if (!res_right) {
      return res_right;
    }
    u4_node = fn_add_bin(ps, ku1_ptg_pow, u4_node, *res_right);
  }
  return u4_node;
}

auto fn_parse_unary(Parser& ps) -> core::Result<std::uint32_t> {
  DepthScope scope{ps.st_depth};
  if (ps.st_depth > kst_depth_max) {
    return fn_fail_msg("formula nesting too deep");
  }
  if (fn_match_op(ps, "-")) {
    auto res_child{fn_parse_unary(ps)};
    if (!res_child) {
      return res_child;
    }
    return fn_add_unary(ps, Ast::E::kUnNeg, *res_child);
  }
  if (fn_match_op(ps, "+")) {
    auto res_child{fn_parse_unary(ps)};
    if (!res_child) {
      return res_child;
    }
    return fn_add_unary(ps, Ast::E::kUnPos, *res_child);
  }
  return fn_parse_postfix(ps);
}

auto fn_parse_postfix(Parser& ps) -> core::Result<std::uint32_t> {
  auto res_child{fn_parse_primary(ps)};
  if (!res_child) {
    return res_child;
  }
  std::uint32_t u4_node{*res_child};
  const std::size_t kst_base{ps.st_depth};
  while (fn_match_op(ps, "%")) {
    if (ps.b_pct_capped ||
        kst_base + fn_unit_depth(ps, u4_node) + 1 > kst_depth_max) {
      ps.b_pct_capped = true;
      continue;
    }
    u4_node = fn_add_unary(ps, Ast::E::kPct, u4_node);
  }
  return u4_node;
}

auto fn_parse_paren(Parser& ps) -> core::Result<std::uint32_t> {
  ps.st_pos += 1;
  auto res_first{fn_parse_cmp(ps)};
  if (!res_first) {
    return res_first;
  }
  std::uint32_t u4_node{*res_first};
  while (fn_peek(ps).e_kind == Tok::E::kComma) {
    ps.st_pos += 1;
    auto res_next{fn_parse_cmp(ps)};
    if (!res_next) {
      return res_next;
    }
    u4_node = fn_add_bin(ps, ku1_ptg_list, u4_node, *res_next);
  }
  if (fn_peek(ps).e_kind != Tok::E::kRP) {
    return fn_fail_msg("formula right paren missing");
  }
  ps.st_pos += 1;
  return fn_add_unary(ps, Ast::E::kParen, u4_node);
}

auto fn_parse_call(Parser& ps, const Tok& tok)
    -> core::Result<std::uint32_t> {
  const std::string kstr_name{tok.str_text};
  const FuncDef* p_def{fn_def_name(kstr_name)};
  if (p_def == nullptr) {
    return fn_fail_msg("formula function unknown: " + kstr_name);
  }
  ps.st_pos += 2;
  Ast node;
  node.e_kind = Ast::E::kCall;
  node.u2_func = p_def->u2_index;
  const std::uint32_t ku4_call{fn_add_node(ps, std::move(node))};
  if (fn_peek(ps).e_kind != Tok::E::kRP) {
    while (true) {
      if (fn_peek(ps).e_kind == Tok::E::kComma ||
          fn_peek(ps).e_kind == Tok::E::kRP) {
        Ast miss;
        miss.e_kind = Ast::E::kMissArg;
        fn_add_arg(ps, ku4_call, fn_add_node(ps, std::move(miss)));
      } else {
        auto res_arg{fn_parse_cmp(ps)};
        if (!res_arg) {
          return res_arg;
        }
        fn_merge_unit(ps, ku4_call, *res_arg);
        fn_add_arg(ps, ku4_call, *res_arg);
      }
      if (fn_peek(ps).e_kind == Tok::E::kComma) {
        ps.st_pos += 1;
        continue;
      }
      break;
    }
    if (fn_peek(ps).e_kind != Tok::E::kRP) {
      return fn_fail_msg("formula call right paren missing");
    }
  }
  ps.st_pos += 1;
  fn_add_unit(ps, ku4_call);
  if (ps.vec_nodes[ku4_call].vec_args.size() < p_def->u2_min ||
      ps.vec_nodes[ku4_call].vec_args.size() > p_def->u2_max) {
    return fn_fail_msg("formula function arg count: " + kstr_name);
  }
  return ku4_call;
}

auto fn_parse_range(Parser& ps, const RefField& ref)
    -> core::Result<std::uint32_t> {
  ps.st_pos += 1;
  if (fn_peek(ps).e_kind != Tok::E::kIdent) {
    return fn_fail_msg("formula range second ref missing");
  }
  const auto o_ref2{parse_ref_word(fn_peek(ps).str_text)};
  if (!o_ref2) {
    return fn_fail_msg("formula range second ref invalid");
  }
  if (ref.u4_row > o_ref2->u4_row || ref.u4_col > o_ref2->u4_col) {
    return fn_fail_msg("formula range inverted");
  }
  ps.st_pos += 1;
  Ast node;
  node.e_kind = Ast::E::kRange;
  node.ref_a = ref;
  node.ref_b = *o_ref2;
  std::uint32_t u4_node{fn_add_node(ps, std::move(node))};
  while (fn_peek(ps).e_kind == Tok::E::kColon) {
    ps.st_pos += 1;
    if (fn_peek(ps).e_kind != Tok::E::kIdent) {
      return fn_fail_msg("formula range ref missing");
    }
    const auto o_next{parse_ref_word(fn_peek(ps).str_text)};
    if (!o_next) {
      return fn_fail_msg("formula range ref invalid");
    }
    ps.st_pos += 1;
    Ast right;
    right.e_kind = Ast::E::kRef;
    right.ref_a = *o_next;
    const std::uint32_t ku4_right{fn_add_node(ps, std::move(right))};
    u4_node = fn_add_bin(ps, ku1_ptg_range, u4_node, ku4_right);
  }
  return u4_node;
}

auto fn_parse_ref(Parser& ps, const Tok& tok) -> core::Result<std::uint32_t> {
  const auto o_ref{parse_ref_word(tok.str_text)};
  if (!o_ref) {
    return fn_fail_msg("formula identifier unknown: " + tok.str_text);
  }
  ps.st_pos += 1;
  if (fn_peek(ps).e_kind == Tok::E::kColon) {
    return fn_parse_range(ps, *o_ref);
  }
  Ast node;
  node.e_kind = Ast::E::kRef;
  node.ref_a = *o_ref;
  return fn_add_node(ps, std::move(node));
}

auto fn_parse_primary(Parser& ps) -> core::Result<std::uint32_t> {
  const Tok& tok{fn_peek(ps)};
  switch (tok.e_kind) {
    case Tok::E::kNum: {
      Ast node;
      node.e_kind = Ast::E::kNum;
      node.fp8_num = tok.fp8_num;
      ps.st_pos += 1;
      return fn_add_node(ps, std::move(node));
    }
    case Tok::E::kStr: {
      Ast node;
      node.e_kind = Ast::E::kStr;
      node.str_text = tok.str_text;
      ps.st_pos += 1;
      return fn_add_node(ps, std::move(node));
    }
    case Tok::E::kBool: {
      if (ps.st_pos + 2 < ps.vec_toks.size() &&
          ps.vec_toks[ps.st_pos + 1].e_kind == Tok::E::kLP &&
          ps.vec_toks[ps.st_pos + 2].e_kind == Tok::E::kRP) {
        Ast node;
        node.e_kind = Ast::E::kCall;
        node.u2_func = tok.b_bool ? 34 : 35;
        node.u2_unit_depth = 1;
        ps.st_pos += 3;
        return fn_add_node(ps, std::move(node));
      }
      Ast node;
      node.e_kind = Ast::E::kBool;
      node.b_bool = tok.b_bool;
      ps.st_pos += 1;
      return fn_add_node(ps, std::move(node));
    }
    case Tok::E::kErr: {
      Ast node;
      node.e_kind = Ast::E::kErr;
      node.u1_err = tok.u1_err;
      ps.st_pos += 1;
      return fn_add_node(ps, std::move(node));
    }
    case Tok::E::kLP:
      return fn_parse_paren(ps);
    case Tok::E::kIdent: {
      if (ps.st_pos + 1 < ps.vec_toks.size() &&
          ps.vec_toks[ps.st_pos + 1].e_kind == Tok::E::kLP) {
        return fn_parse_call(ps, tok);
      }
      return fn_parse_ref(ps, tok);
    }
    default:
      break;
  }
  return fn_fail_msg("formula token unexpected");
}

}

auto fn_parse_cmp(Parser& ps) -> core::Result<std::uint32_t> {
  DepthScope scope{ps.st_depth};
  if (ps.st_depth > kst_depth_max) {
    return fn_fail_msg("formula nesting too deep");
  }
  auto res_left{fn_parse_concat(ps)};
  if (!res_left) {
    return res_left;
  }
  std::uint32_t u4_node{*res_left};
  while (fn_peek(ps).e_kind == Tok::E::kOp) {
    const std::string& kstr_op{fn_peek(ps).str_text};
    std::uint8_t u1_ptg{0};
    if (kstr_op == "=") {
      u1_ptg = ku1_ptg_eq;
    } else if (kstr_op == "<>") {
      u1_ptg = ku1_ptg_ne;
    } else if (kstr_op == "<") {
      u1_ptg = ku1_ptg_lt;
    } else if (kstr_op == "<=") {
      u1_ptg = ku1_ptg_le;
    } else if (kstr_op == ">") {
      u1_ptg = ku1_ptg_gt;
    } else if (kstr_op == ">=") {
      u1_ptg = ku1_ptg_ge;
    } else {
      break;
    }
    ps.st_pos += 1;
    auto res_right{fn_parse_concat(ps)};
    if (!res_right) {
      return res_right;
    }
    u4_node = fn_add_bin(ps, u1_ptg, u4_node, *res_right);
  }
  return u4_node;
}

}
