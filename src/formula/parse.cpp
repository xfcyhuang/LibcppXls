module cppxls.formula;

import std;
import cppxls.core;

namespace cppxls::formula {

namespace {

constexpr std::size_t kStDepthMax = 128;

auto col_value(std::string_view str_letters) -> std::optional<std::uint32_t> {
  std::uint32_t u4_col{0};
  for (const char ch_in : str_letters) {
    if (ch_in < 'A' || ch_in > 'Z') {
      return std::nullopt;
    }
    u4_col = u4_col * 26 + static_cast<std::uint32_t>(ch_in - 'A' + 1);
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
  RefField ref_out{};
  if (st_i < str_word.size() && str_word[st_i] == '$') {
    ref_out.b_abs_col = true;
    st_i += 1;
  }
  const std::size_t st_letters{st_i};
  while (st_i < str_word.size() && str_word[st_i] >= 'A' &&
         str_word[st_i] <= 'Z') {
    st_i += 1;
  }
  const std::string_view str_letters{
      str_word.substr(st_letters, st_i - st_letters)};
  if (str_letters.empty() || str_letters.size() > 3) {
    return std::nullopt;
  }
  if (st_i < str_word.size() && str_word[st_i] == '$') {
    ref_out.b_abs_row = true;
    st_i += 1;
  }
  const std::size_t st_digits{st_i};
  while (st_i < str_word.size() && str_word[st_i] >= '0' &&
         str_word[st_i] <= '9') {
    st_i += 1;
  }
  if (st_i != str_word.size() || st_i == st_digits) {
    return std::nullopt;
  }
  const auto opt_col{col_value(str_letters)};
  if (!opt_col) {
    return std::nullopt;
  }
  std::uint64_t u8_row{0};
  for (std::size_t st_d{st_digits}; st_d < st_i; ++st_d) {
    u8_row = u8_row * 10 +
             static_cast<std::uint64_t>(str_word[st_d] - '0');
    if (u8_row > 0x10000) {
      return std::nullopt;
    }
  }
  if (u8_row == 0) {
    return std::nullopt;
  }
  ref_out.u4_col = static_cast<std::uint16_t>(*opt_col);
  ref_out.u4_row = static_cast<std::uint16_t>(u8_row - 1);
  return ref_out;
}

struct DepthScope {
  std::size_t& st_depth;
  explicit DepthScope(std::size_t& st_depth_in) : st_depth{st_depth_in} {
    ++st_depth;
  }
  ~DepthScope() { --st_depth; }
};

auto fn_parse_concat(Parser& ps_state) -> core::Result<std::uint32_t>;
auto fn_parse_add(Parser& ps_state) -> core::Result<std::uint32_t>;
auto fn_parse_term(Parser& ps_state) -> core::Result<std::uint32_t>;
auto fn_parse_pow(Parser& ps_state) -> core::Result<std::uint32_t>;
auto fn_parse_unary(Parser& ps_state) -> core::Result<std::uint32_t>;
auto fn_parse_postfix(Parser& ps_state) -> core::Result<std::uint32_t>;
auto fn_parse_primary(Parser& ps_state) -> core::Result<std::uint32_t>;

auto fn_peek(Parser& ps_state) -> const Tok& {
  static constexpr Tok tok_end{};
  if (ps_state.st_pos >= ps_state.vec_toks.size()) {
    return tok_end;
  }
  return ps_state.vec_toks[ps_state.st_pos];
}

auto fn_match_op(Parser& ps_state, std::string_view str_op) -> bool {
  if (fn_peek(ps_state).e_kind == Tok::E::kOp &&
      fn_peek(ps_state).str_text == str_op) {
    ps_state.st_pos += 1;
    return true;
  }
  return false;
}

auto fn_fail_msg(std::string_view str_msg) -> core::Result<std::uint32_t> {
  return core::fail(core::ErrorCode::kInvalid, str_msg);
}

auto fn_add_node(Parser& ps_state, Ast ast_node) -> std::uint32_t {
  ps_state.vec_nodes.push_back(std::move(ast_node));
  return static_cast<std::uint32_t>(ps_state.vec_nodes.size() - 1);
}

auto fn_unit_depth(Parser& ps_state, std::uint32_t u4_node) -> std::uint16_t {
  return ps_state.vec_nodes[u4_node].u2_unit_depth;
}

auto fn_merge_unit(Parser& ps_state, std::uint32_t u4_node,
                   std::uint32_t u4_other) -> void {
  Ast& ast_node{ps_state.vec_nodes[u4_node]};
  ast_node.u2_unit_depth =
      std::max(ast_node.u2_unit_depth, fn_unit_depth(ps_state, u4_other));
}

auto fn_add_unit(Parser& ps_state, std::uint32_t u4_node) -> void {
  Ast& ast_node{ps_state.vec_nodes[u4_node]};
  ast_node.u2_unit_depth =
      static_cast<std::uint16_t>(ast_node.u2_unit_depth + 1);
}

auto fn_add_arg(Parser& ps_state, std::uint32_t u4_node, std::uint32_t u4_arg)
    -> void {
  ps_state.vec_nodes[u4_node].vec_args.push_back(u4_arg);
}

auto fn_add_unary(Parser& ps_state, Ast::E e_kind, std::uint32_t u4_child)
    -> std::uint32_t {
  Ast ast_node{};
  ast_node.e_kind = e_kind;
  ast_node.u2_unit_depth =
      static_cast<std::uint16_t>(fn_unit_depth(ps_state, u4_child) + 1);
  ast_node.vec_kids = {u4_child};
  return fn_add_node(ps_state, std::move(ast_node));
}

auto fn_add_bin(Parser& ps_state, Ptg e_ptg, std::uint32_t u4_left,
                std::uint32_t u4_right) -> std::uint32_t {
  Ast ast_bin{};
  ast_bin.e_kind = Ast::E::kBin;
  ast_bin.e_op = e_ptg;
  ast_bin.u2_unit_depth = std::max(fn_unit_depth(ps_state, u4_left),
                                   fn_unit_depth(ps_state, u4_right));
  ast_bin.vec_kids = {u4_left, u4_right};
  return fn_add_node(ps_state, std::move(ast_bin));
}

auto fn_parse_concat(Parser& ps_state) -> core::Result<std::uint32_t> {
  auto res_left{fn_parse_add(ps_state)};
  if (!res_left) {
    return res_left;
  }
  std::uint32_t u4_node{*res_left};
  while (fn_match_op(ps_state, "&")) {
    auto res_right{fn_parse_add(ps_state)};
    if (!res_right) {
      return res_right;
    }
    u4_node = fn_add_bin(ps_state, Ptg::kConcat, u4_node, *res_right);
  }
  return u4_node;
}

auto fn_parse_add(Parser& ps_state) -> core::Result<std::uint32_t> {
  auto res_left{fn_parse_term(ps_state)};
  if (!res_left) {
    return res_left;
  }
  std::uint32_t u4_node{*res_left};
  while (true) {
    Ptg e_ptg{};
    if (fn_match_op(ps_state, "+")) {
      e_ptg = Ptg::kAdd;
    } else if (fn_match_op(ps_state, "-")) {
      e_ptg = Ptg::kSub;
    } else {
      break;
    }
    auto res_right{fn_parse_term(ps_state)};
    if (!res_right) {
      return res_right;
    }
    u4_node = fn_add_bin(ps_state, e_ptg, u4_node, *res_right);
  }
  return u4_node;
}

auto fn_parse_term(Parser& ps_state) -> core::Result<std::uint32_t> {
  auto res_left{fn_parse_pow(ps_state)};
  if (!res_left) {
    return res_left;
  }
  std::uint32_t u4_node{*res_left};
  while (true) {
    Ptg e_ptg{};
    if (fn_match_op(ps_state, "*")) {
      e_ptg = Ptg::kMul;
    } else if (fn_match_op(ps_state, "/")) {
      e_ptg = Ptg::kDiv;
    } else {
      break;
    }
    auto res_right{fn_parse_pow(ps_state)};
    if (!res_right) {
      return res_right;
    }
    u4_node = fn_add_bin(ps_state, e_ptg, u4_node, *res_right);
  }
  return u4_node;
}

auto fn_parse_pow(Parser& ps_state) -> core::Result<std::uint32_t> {
  auto res_left{fn_parse_unary(ps_state)};
  if (!res_left) {
    return res_left;
  }
  std::uint32_t u4_node{*res_left};
  while (fn_match_op(ps_state, "^")) {
    auto res_right{fn_parse_unary(ps_state)};
    if (!res_right) {
      return res_right;
    }
    u4_node = fn_add_bin(ps_state, Ptg::kPow, u4_node, *res_right);
  }
  return u4_node;
}

auto fn_parse_unary(Parser& ps_state) -> core::Result<std::uint32_t> {
  DepthScope scope_guard{ps_state.st_depth};
  if (ps_state.st_depth > kStDepthMax) {
    return fn_fail_msg("formula nesting too deep");
  }
  if (fn_match_op(ps_state, "-")) {
    auto res_child{fn_parse_unary(ps_state)};
    if (!res_child) {
      return res_child;
    }
    return fn_add_unary(ps_state, Ast::E::kUnNeg, *res_child);
  }
  if (fn_match_op(ps_state, "+")) {
    auto res_child{fn_parse_unary(ps_state)};
    if (!res_child) {
      return res_child;
    }
    return fn_add_unary(ps_state, Ast::E::kUnPos, *res_child);
  }
  return fn_parse_postfix(ps_state);
}

auto fn_parse_postfix(Parser& ps_state) -> core::Result<std::uint32_t> {
  auto res_child{fn_parse_primary(ps_state)};
  if (!res_child) {
    return res_child;
  }
  std::uint32_t u4_node{*res_child};
  const std::size_t st_base{ps_state.st_depth};
  while (fn_match_op(ps_state, "%")) {
    if (ps_state.b_pct_capped ||
        st_base + fn_unit_depth(ps_state, u4_node) + 1 > kStDepthMax) {
      ps_state.b_pct_capped = true;
      continue;
    }
    u4_node = fn_add_unary(ps_state, Ast::E::kPct, u4_node);
  }
  return u4_node;
}

auto fn_parse_paren(Parser& ps_state) -> core::Result<std::uint32_t> {
  ps_state.st_pos += 1;
  auto res_first{fn_parse_cmp(ps_state)};
  if (!res_first) {
    return res_first;
  }
  std::uint32_t u4_node{*res_first};
  while (fn_peek(ps_state).e_kind == Tok::E::kComma) {
    ps_state.st_pos += 1;
    auto res_next{fn_parse_cmp(ps_state)};
    if (!res_next) {
      return res_next;
    }
    u4_node = fn_add_bin(ps_state, Ptg::kList, u4_node, *res_next);
  }
  if (fn_peek(ps_state).e_kind != Tok::E::kRP) {
    return fn_fail_msg("formula right paren missing");
  }
  ps_state.st_pos += 1;
  return fn_add_unary(ps_state, Ast::E::kParen, u4_node);
}

auto fn_parse_call(Parser& ps_state, const Tok& tok_ident)
    -> core::Result<std::uint32_t> {
  const std::string str_name{tok_ident.str_text};
  const FuncDef* p_def{fn_def_name(str_name)};
  if (p_def == nullptr) {
    return fn_fail_msg("formula function unknown: " + str_name);
  }
  ps_state.st_pos += 2;
  Ast ast_call{};
  ast_call.e_kind = Ast::E::kCall;
  ast_call.u2_func = p_def->u2_index;
  const std::uint32_t u4_call{fn_add_node(ps_state, std::move(ast_call))};
  if (fn_peek(ps_state).e_kind != Tok::E::kRP) {
    while (true) {
      if (fn_peek(ps_state).e_kind == Tok::E::kComma ||
          fn_peek(ps_state).e_kind == Tok::E::kRP) {
        Ast ast_miss{};
        ast_miss.e_kind = Ast::E::kMissArg;
        fn_add_arg(ps_state, u4_call,
                   fn_add_node(ps_state, std::move(ast_miss)));
      } else {
        auto res_arg{fn_parse_cmp(ps_state)};
        if (!res_arg) {
          return res_arg;
        }
        fn_merge_unit(ps_state, u4_call, *res_arg);
        fn_add_arg(ps_state, u4_call, *res_arg);
      }
      if (fn_peek(ps_state).e_kind == Tok::E::kComma) {
        ps_state.st_pos += 1;
        continue;
      }
      break;
    }
    if (fn_peek(ps_state).e_kind != Tok::E::kRP) {
      return fn_fail_msg("formula call right paren missing");
    }
  }
  ps_state.st_pos += 1;
  fn_add_unit(ps_state, u4_call);
  if (ps_state.vec_nodes[u4_call].vec_args.size() < p_def->u2_min ||
      ps_state.vec_nodes[u4_call].vec_args.size() > p_def->u2_max) {
    return fn_fail_msg("formula function arg count: " + str_name);
  }
  return u4_call;
}

auto fn_parse_range(Parser& ps_state, const RefField& ref_first)
    -> core::Result<std::uint32_t> {
  ps_state.st_pos += 1;
  if (fn_peek(ps_state).e_kind != Tok::E::kIdent) {
    return fn_fail_msg("formula range second ref missing");
  }
  const auto opt_ref2{parse_ref_word(fn_peek(ps_state).str_text)};
  if (!opt_ref2) {
    return fn_fail_msg("formula range second ref invalid");
  }
  if (ref_first.u4_row > opt_ref2->u4_row ||
      ref_first.u4_col > opt_ref2->u4_col) {
    return fn_fail_msg("formula range inverted");
  }
  ps_state.st_pos += 1;
  Ast ast_range{};
  ast_range.e_kind = Ast::E::kRange;
  ast_range.ref_a = ref_first;
  ast_range.ref_b = *opt_ref2;
  std::uint32_t u4_node{fn_add_node(ps_state, std::move(ast_range))};
  while (fn_peek(ps_state).e_kind == Tok::E::kColon) {
    ps_state.st_pos += 1;
    if (fn_peek(ps_state).e_kind != Tok::E::kIdent) {
      return fn_fail_msg("formula range ref missing");
    }
    const auto opt_next{parse_ref_word(fn_peek(ps_state).str_text)};
    if (!opt_next) {
      return fn_fail_msg("formula range ref invalid");
    }
    ps_state.st_pos += 1;
    Ast ast_right{};
    ast_right.e_kind = Ast::E::kRef;
    ast_right.ref_a = *opt_next;
    const std::uint32_t u4_right{fn_add_node(ps_state, std::move(ast_right))};
    u4_node = fn_add_bin(ps_state, Ptg::kRange, u4_node, u4_right);
  }
  return u4_node;
}

auto fn_parse_ref(Parser& ps_state, const Tok& tok_ident)
    -> core::Result<std::uint32_t> {
  const auto opt_ref{parse_ref_word(tok_ident.str_text)};
  if (!opt_ref) {
    return fn_fail_msg("formula identifier unknown: " + tok_ident.str_text);
  }
  ps_state.st_pos += 1;
  if (fn_peek(ps_state).e_kind == Tok::E::kColon) {
    return fn_parse_range(ps_state, *opt_ref);
  }
  Ast ast_ref{};
  ast_ref.e_kind = Ast::E::kRef;
  ast_ref.ref_a = *opt_ref;
  return fn_add_node(ps_state, std::move(ast_ref));
}

auto fn_parse_primary(Parser& ps_state) -> core::Result<std::uint32_t> {
  const Tok& tok_cur{fn_peek(ps_state)};
  switch (tok_cur.e_kind) {
    case Tok::E::kNum: {
      Ast ast_num{};
      ast_num.e_kind = Ast::E::kNum;
      ast_num.fp8_num = tok_cur.fp8_num;
      ps_state.st_pos += 1;
      return fn_add_node(ps_state, std::move(ast_num));
    }
    case Tok::E::kStr: {
      Ast ast_str{};
      ast_str.e_kind = Ast::E::kStr;
      ast_str.str_text = tok_cur.str_text;
      ps_state.st_pos += 1;
      return fn_add_node(ps_state, std::move(ast_str));
    }
    case Tok::E::kBool: {
      if (ps_state.st_pos + 2 < ps_state.vec_toks.size() &&
          ps_state.vec_toks[ps_state.st_pos + 1].e_kind == Tok::E::kLP &&
          ps_state.vec_toks[ps_state.st_pos + 2].e_kind == Tok::E::kRP) {
        Ast ast_call{};
        ast_call.e_kind = Ast::E::kCall;
        ast_call.u2_func = tok_cur.b_bool ? 34 : 35;
        ast_call.u2_unit_depth = 1;
        ps_state.st_pos += 3;
        return fn_add_node(ps_state, std::move(ast_call));
      }
      Ast ast_bool{};
      ast_bool.e_kind = Ast::E::kBool;
      ast_bool.b_bool = tok_cur.b_bool;
      ps_state.st_pos += 1;
      return fn_add_node(ps_state, std::move(ast_bool));
    }
    case Tok::E::kErr: {
      Ast ast_err{};
      ast_err.e_kind = Ast::E::kErr;
      ast_err.e_err = tok_cur.e_err;
      ps_state.st_pos += 1;
      return fn_add_node(ps_state, std::move(ast_err));
    }
    case Tok::E::kLP:
      return fn_parse_paren(ps_state);
    case Tok::E::kIdent: {
      if (ps_state.st_pos + 1 < ps_state.vec_toks.size() &&
          ps_state.vec_toks[ps_state.st_pos + 1].e_kind == Tok::E::kLP) {
        return fn_parse_call(ps_state, tok_cur);
      }
      return fn_parse_ref(ps_state, tok_cur);
    }
    default:
      break;
  }
  return fn_fail_msg("formula token unexpected");
}

}

auto fn_parse_cmp(Parser& ps_state) -> core::Result<std::uint32_t> {
  DepthScope scope_guard{ps_state.st_depth};
  if (ps_state.st_depth > kStDepthMax) {
    return fn_fail_msg("formula nesting too deep");
  }
  auto res_left{fn_parse_concat(ps_state)};
  if (!res_left) {
    return res_left;
  }
  std::uint32_t u4_node{*res_left};
  while (fn_peek(ps_state).e_kind == Tok::E::kOp) {
    const std::string& str_op{fn_peek(ps_state).str_text};
    Ptg e_ptg{};
    if (str_op == "=") {
      e_ptg = Ptg::kEq;
    } else if (str_op == "<>") {
      e_ptg = Ptg::kNe;
    } else if (str_op == "<") {
      e_ptg = Ptg::kLt;
    } else if (str_op == "<=") {
      e_ptg = Ptg::kLe;
    } else if (str_op == ">") {
      e_ptg = Ptg::kGt;
    } else if (str_op == ">=") {
      e_ptg = Ptg::kGe;
    } else {
      break;
    }
    ps_state.st_pos += 1;
    auto res_right{fn_parse_concat(ps_state)};
    if (!res_right) {
      return res_right;
    }
    u4_node = fn_add_bin(ps_state, e_ptg, u4_node, *res_right);
  }
  return u4_node;
}

}
