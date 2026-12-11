module cppxls.formula;

import std;
import cppxls.core;

namespace cppxls::formula {

namespace {

auto ref_word_flags(const RefField& ref_source)
    -> std::pair<std::uint16_t, std::uint16_t> {
  const std::uint16_t u2_rw{static_cast<std::uint16_t>(ref_source.u4_row)};
  const std::uint16_t u2_cl{static_cast<std::uint16_t>(
      ref_source.u4_col | (ref_source.b_abs_row ? 0 : 0x8000) |
      (ref_source.b_abs_col ? 0 : 0x4000))};
  return {u2_rw, u2_cl};
}

}

auto emit(const std::vector<Ast>& vec_nodes, std::uint32_t u4_root,
          core::OutBytes& ob_rgce) -> core::Result<void> {
  struct Frame {
    std::uint32_t u4_node{};
    std::uint32_t u4_step{};
  };
  std::vector<Frame> vec_stack{};
  vec_stack.push_back(Frame{u4_root, 0});
  while (!vec_stack.empty()) {
    if (ob_rgce.vec_bytes.size() > 8204) {
      return core::fail(core::ErrorCode::kInvalid, "formula rgce too long");
    }
    const Ast& ast_node{vec_nodes[vec_stack.back().u4_node]};
    const std::uint32_t u4_step_cur{vec_stack.back().u4_step};
    switch (ast_node.e_kind) {
      case Ast::E::kNum: {
        const double fp8_v{ast_node.fp8_num};
        if (fp8_v >= 0.0 && fp8_v <= 65535.0 && fp8_v == std::floor(fp8_v) &&
            fp8_v == static_cast<double>(static_cast<std::int64_t>(fp8_v))) {
          core::u1_put(ob_rgce, static_cast<std::uint8_t>(Ptg::kInt));
          core::u2_put(ob_rgce, static_cast<std::uint16_t>(
                                    static_cast<std::int64_t>(fp8_v)));
          vec_stack.pop_back();
          continue;
        }
        core::u1_put(ob_rgce, static_cast<std::uint8_t>(Ptg::kNum));
        core::f8_put(ob_rgce, fp8_v);
        vec_stack.pop_back();
        continue;
      }
      case Ast::E::kStr: {
        const std::u16string str16_text{core::encode_utf16(ast_node.str_text)};
        if (str16_text.size() > 255) {
          return core::fail(core::ErrorCode::kInvalid,
                            "formula string literal too long");
        }
        core::u1_put(ob_rgce, static_cast<std::uint8_t>(Ptg::kStr));
        core::u1_put(ob_rgce, static_cast<std::uint8_t>(str16_text.size()));
        core::u1_put(ob_rgce, 0x01);
        core::u16s_put(ob_rgce, str16_text);
        vec_stack.pop_back();
        continue;
      }
      case Ast::E::kBool:
        core::u1_put(ob_rgce, static_cast<std::uint8_t>(Ptg::kBool));
        core::u1_put(ob_rgce, ast_node.b_bool ? 1 : 0);
        vec_stack.pop_back();
        continue;
      case Ast::E::kErr:
        core::u1_put(ob_rgce, static_cast<std::uint8_t>(Ptg::kErr));
        core::u1_put(ob_rgce, static_cast<std::uint8_t>(ast_node.e_err));
        vec_stack.pop_back();
        continue;
      case Ast::E::kMissArg:
        core::u1_put(ob_rgce, static_cast<std::uint8_t>(Ptg::kMissarg));
        vec_stack.pop_back();
        continue;
      case Ast::E::kRef: {
        const auto [u2_rw, u2_cl] = ref_word_flags(ast_node.ref_a);
        core::u1_put(ob_rgce, static_cast<std::uint8_t>(Ptg::kRefReference));
        core::u2_put(ob_rgce, u2_rw);
        core::u2_put(ob_rgce, u2_cl);
        vec_stack.pop_back();
        continue;
      }
      case Ast::E::kRange: {
        const auto [u2_rw1, u2_cl1] = ref_word_flags(ast_node.ref_a);
        const auto [u2_rw2, u2_cl2] = ref_word_flags(ast_node.ref_b);
        core::u1_put(ob_rgce, static_cast<std::uint8_t>(Ptg::kAreaReference));
        core::u2_put(ob_rgce, u2_rw1);
        core::u2_put(ob_rgce, u2_rw2);
        core::u2_put(ob_rgce, u2_cl1);
        core::u2_put(ob_rgce, u2_cl2);
        vec_stack.pop_back();
        continue;
      }
      case Ast::E::kCall: {
        if (u4_step_cur < ast_node.vec_args.size()) {
          vec_stack.back().u4_step = u4_step_cur + 1;
          vec_stack.push_back(Frame{ast_node.vec_args[u4_step_cur], 0});
          continue;
        }
        core::u1_put(ob_rgce, static_cast<std::uint8_t>(Ptg::kFuncVarValue));
        core::u1_put(ob_rgce,
                     static_cast<std::uint8_t>(ast_node.vec_args.size()));
        core::u2_put(ob_rgce, ast_node.u2_func);
        vec_stack.pop_back();
        continue;
      }
      case Ast::E::kUnPos:
      case Ast::E::kUnNeg:
      case Ast::E::kPct:
      case Ast::E::kParen: {
        if (u4_step_cur == 0) {
          vec_stack.back().u4_step = 1;
          vec_stack.push_back(Frame{ast_node.vec_kids.front(), 0});
          continue;
        }
        switch (ast_node.e_kind) {
          case Ast::E::kUnPos:
            core::u1_put(ob_rgce, static_cast<std::uint8_t>(Ptg::kUplus));
            break;
          case Ast::E::kUnNeg:
            core::u1_put(ob_rgce, static_cast<std::uint8_t>(Ptg::kUminus));
            break;
          case Ast::E::kPct:
            core::u1_put(ob_rgce, static_cast<std::uint8_t>(Ptg::kPercent));
            break;
          default:
            core::u1_put(ob_rgce, static_cast<std::uint8_t>(Ptg::kParen));
            break;
        }
        vec_stack.pop_back();
        continue;
      }
      case Ast::E::kBin: {
        if (u4_step_cur == 0) {
          vec_stack.back().u4_step = 1;
          vec_stack.push_back(Frame{ast_node.vec_kids.front(), 0});
          continue;
        }
        if (u4_step_cur == 1) {
          vec_stack.back().u4_step = 2;
          vec_stack.push_back(Frame{ast_node.vec_kids.back(), 0});
          continue;
        }
        core::u1_put(ob_rgce, static_cast<std::uint8_t>(ast_node.e_op));
        vec_stack.pop_back();
        continue;
      }
      default:
        break;
    }
    return core::fail(core::ErrorCode::kInvalid, "formula ast malformed");
  }
  return {};
}

auto encode_rpn(std::string_view str_formula)
    -> core::Result<std::vector<std::byte>> {
  std::string_view str_body{str_formula};
  if (!str_body.empty() && str_body.front() == '=') {
    str_body.remove_prefix(1);
  }
  if (str_body.size() > 8192) {
    return core::fail(core::ErrorCode::kInvalid, "formula too long");
  }
  auto res_toks{lex(str_body)};
  if (!res_toks) {
    return std::unexpected{res_toks.error()};
  }
  if (res_toks->empty()) {
    return core::fail(core::ErrorCode::kInvalid, "formula empty");
  }
  Parser ps_state{*res_toks};
  auto res_ast{fn_parse_cmp(ps_state)};
  if (!res_ast) {
    return std::unexpected{res_ast.error()};
  }
  if (ps_state.b_pct_capped) {
    return core::fail(core::ErrorCode::kInvalid, "formula nesting too deep");
  }
  if (ps_state.st_pos != res_toks->size()) {
    return core::fail(core::ErrorCode::kInvalid, "formula trailing input");
  }
  core::OutBytes ob_rgce{};
  auto res_emit{emit(ps_state.vec_nodes, *res_ast, ob_rgce)};
  if (!res_emit) {
    return std::unexpected{res_emit.error()};
  }
  if (ob_rgce.vec_bytes.size() > 8204) {
    return core::fail(core::ErrorCode::kInvalid, "formula rgce too long");
  }
  return std::move(ob_rgce.vec_bytes);
}

}
