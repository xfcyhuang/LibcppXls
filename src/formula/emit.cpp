module cppxls.formula;

import std;
import cppxls.core;

namespace cppxls::formula {

namespace {

auto ref_word_flags(const RefField& ref) -> std::pair<std::uint16_t, std::uint16_t> {
  const std::uint16_t ku2_rw{static_cast<std::uint16_t>(ref.u4_row)};
  const std::uint16_t ku2_cl{static_cast<std::uint16_t>(
      ref.u4_col | (ref.b_abs_row ? 0 : 0x8000) |
      (ref.b_abs_col ? 0 : 0x4000))};
  return {ku2_rw, ku2_cl};
}

}

auto emit(const std::vector<Ast>& vec_nodes, std::uint32_t u4_root,
          core::OutBytes& out) -> core::Result<void> {
  struct Frame {
    std::uint32_t u4_node;
    std::uint32_t u4_step;
  };
  std::vector<Frame> vec_stack;
  vec_stack.push_back(Frame{u4_root, 0});
  while (!vec_stack.empty()) {
    if (out.vec_bytes.size() > 8204) {
      return core::fail(core::ErrorCode::kInvalid, "formula rgce too long");
    }
    const Ast& ast_node{vec_nodes[vec_stack.back().u4_node]};
    const std::uint32_t ku4_step{vec_stack.back().u4_step};
    switch (ast_node.e_kind) {
      case Ast::E::kNum: {
        const double kFp{ast_node.fp8_num};
        if (kFp >= 0.0 && kFp <= 65535.0 &&
            kFp == std::floor(kFp) &&
            kFp == static_cast<double>(static_cast<std::int64_t>(kFp))) {
          core::u1_put(out, static_cast<std::uint8_t>(Ptg::kInt));
          core::u2_put(
              out, static_cast<std::uint16_t>(static_cast<std::int64_t>(kFp)));
          vec_stack.pop_back();
          continue;
        }
        core::u1_put(out, static_cast<std::uint8_t>(Ptg::kNum));
        core::f8_put(out, kFp);
        vec_stack.pop_back();
        continue;
      }
      case Ast::E::kStr: {
        const std::u16string str16{core::encode_utf16(ast_node.str_text)};
        if (str16.size() > 255) {
          return core::fail(core::ErrorCode::kInvalid,
                            "formula string literal too long");
        }
        core::u1_put(out, static_cast<std::uint8_t>(Ptg::kStr));
        core::u1_put(out, static_cast<std::uint8_t>(str16.size()));
        core::u1_put(out, 0x01);
        core::u16s_put(out, str16);
        vec_stack.pop_back();
        continue;
      }
      case Ast::E::kBool:
        core::u1_put(out, static_cast<std::uint8_t>(Ptg::kBool));
        core::u1_put(out, ast_node.b_bool ? 1 : 0);
        vec_stack.pop_back();
        continue;
      case Ast::E::kErr:
        core::u1_put(out, static_cast<std::uint8_t>(Ptg::kErr));
        core::u1_put(out, static_cast<std::uint8_t>(ast_node.e_err));
        vec_stack.pop_back();
        continue;
      case Ast::E::kMissArg:
        core::u1_put(out, static_cast<std::uint8_t>(Ptg::kMissarg));
        vec_stack.pop_back();
        continue;
      case Ast::E::kRef: {
        const auto [ku2_rw, ku2_cl] = ref_word_flags(ast_node.ref_a);
        core::u1_put(out, static_cast<std::uint8_t>(Ptg::kRefReference));
        core::u2_put(out, ku2_rw);
        core::u2_put(out, ku2_cl);
        vec_stack.pop_back();
        continue;
      }
      case Ast::E::kRange: {
        const auto [ku2_rw1, ku2_cl1] = ref_word_flags(ast_node.ref_a);
        const auto [ku2_rw2, ku2_cl2] = ref_word_flags(ast_node.ref_b);
        core::u1_put(out, static_cast<std::uint8_t>(Ptg::kAreaReference));
        core::u2_put(out, ku2_rw1);
        core::u2_put(out, ku2_rw2);
        core::u2_put(out, ku2_cl1);
        core::u2_put(out, ku2_cl2);
        vec_stack.pop_back();
        continue;
      }
      case Ast::E::kCall: {
        if (ku4_step < ast_node.vec_args.size()) {
          vec_stack.back().u4_step = ku4_step + 1;
          vec_stack.push_back(
              Frame{ast_node.vec_args[ku4_step], 0});
          continue;
        }
        core::u1_put(out, static_cast<std::uint8_t>(Ptg::kFuncVarValue));
        core::u1_put(out, static_cast<std::uint8_t>(ast_node.vec_args.size()));
        core::u2_put(out, ast_node.u2_func);
        vec_stack.pop_back();
        continue;
      }
      case Ast::E::kUnPos:
      case Ast::E::kUnNeg:
      case Ast::E::kPct:
      case Ast::E::kParen: {
        if (ku4_step == 0) {
          vec_stack.back().u4_step = 1;
          vec_stack.push_back(Frame{ast_node.vec_kids.front(), 0});
          continue;
        }
        switch (ast_node.e_kind) {
          case Ast::E::kUnPos:
            core::u1_put(out, static_cast<std::uint8_t>(Ptg::kUplus));
            break;
          case Ast::E::kUnNeg:
            core::u1_put(out, static_cast<std::uint8_t>(Ptg::kUminus));
            break;
          case Ast::E::kPct:
            core::u1_put(out, static_cast<std::uint8_t>(Ptg::kPercent));
            break;
          default:
            core::u1_put(out, static_cast<std::uint8_t>(Ptg::kParen));
            break;
        }
        vec_stack.pop_back();
        continue;
      }
      case Ast::E::kBin: {
        if (ku4_step == 0) {
          vec_stack.back().u4_step = 1;
          vec_stack.push_back(Frame{ast_node.vec_kids.front(), 0});
          continue;
        }
        if (ku4_step == 1) {
          vec_stack.back().u4_step = 2;
          vec_stack.push_back(Frame{ast_node.vec_kids.back(), 0});
          continue;
        }
        core::u1_put(out, static_cast<std::uint8_t>(ast_node.e_op));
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
  Parser parser{*res_toks};
  auto res_ast{fn_parse_cmp(parser)};
  if (!res_ast) {
    return std::unexpected{res_ast.error()};
  }
  if (parser.b_pct_capped) {
    return core::fail(core::ErrorCode::kInvalid, "formula nesting too deep");
  }
  if (parser.st_pos != res_toks->size()) {
    return core::fail(core::ErrorCode::kInvalid, "formula trailing input");
  }
  core::OutBytes out;
  auto res_emit{emit(parser.vec_nodes, *res_ast, out)};
  if (!res_emit) {
    return std::unexpected{res_emit.error()};
  }
  if (out.vec_bytes.size() > 8204) {
    return core::fail(core::ErrorCode::kInvalid, "formula rgce too long");
  }
  return std::move(out.vec_bytes);
}

}
