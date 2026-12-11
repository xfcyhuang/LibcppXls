module cppxls.formula;

import std;
import cppxls.core;

namespace cppxls::formula {

namespace {

[[nodiscard]] auto fn_lex_string(std::string_view str_in, std::size_t& st_i)
    -> core::Result<Tok> {
  std::string str_raw{};
  st_i += 1;
  bool b_closed{false};
  while (st_i < str_in.size()) {
    if (str_in[st_i] == '"') {
      if (st_i + 1 < str_in.size() && str_in[st_i + 1] == '"') {
        str_raw.push_back('"');
        st_i += 2;
        continue;
      }
      st_i += 1;
      b_closed = true;
      break;
    }
    str_raw.push_back(str_in[st_i]);
    st_i += 1;
  }
  if (!b_closed) {
    return core::fail(core::ErrorCode::kInvalid,
                      "formula string literal unterminated");
  }
  return Tok{.e_kind = Tok::E::kStr, .str_text = std::move(str_raw)};
}

[[nodiscard]] auto fn_lex_error(std::string_view str_in, std::size_t& st_i)
    -> core::Result<Tok> {
  const auto opt_code{[&]() -> std::optional<core::CellErr> {
    for (std::uint16_t u2_n{0}; u2_n <= 0x7F; ++u2_n) {
      const auto opt_text{err_text(static_cast<core::CellErr>(u2_n))};
      if (opt_text && str_in.substr(st_i, opt_text->size()) == *opt_text) {
        return static_cast<core::CellErr>(u2_n);
      }
    }
    return std::nullopt;
  }()};
  if (!opt_code) {
    return core::fail(core::ErrorCode::kInvalid,
                      "formula error literal unknown");
  }
  const auto opt_text{err_text(*opt_code)};
  st_i += opt_text->size();
  return Tok{.e_kind = Tok::E::kErr, .e_err = *opt_code};
}

[[nodiscard]] auto fn_lex_number(std::string_view str_in, std::size_t& st_i)
    -> core::Result<Tok> {
  std::size_t st_end{st_i};
  while (st_end < str_in.size() &&
         ((str_in[st_end] >= '0' && str_in[st_end] <= '9') ||
          str_in[st_end] == '.')) {
    st_end += 1;
  }
  if (st_end < str_in.size() &&
      (str_in[st_end] == 'e' || str_in[st_end] == 'E')) {
    std::size_t st_exp{st_end + 1};
    if (st_exp < str_in.size() &&
        (str_in[st_exp] == '+' || str_in[st_exp] == '-')) {
      st_exp += 1;
    }
    if (st_exp < str_in.size() && str_in[st_exp] >= '0' &&
        str_in[st_exp] <= '9') {
      while (st_exp < str_in.size() &&
             str_in[st_exp] >= '0' && str_in[st_exp] <= '9') {
        st_exp += 1;
      }
      st_end = st_exp;
    }
  }
  double fp8_v{0.0};
  const std::span sp_num{std::span{str_in}.subspan(st_i, st_end - st_i)};
  const auto res_num{std::from_chars(sp_num.data(),
                                     std::to_address(sp_num.end()), fp8_v)};
  if (res_num.ec != std::errc{} ||
      res_num.ptr != std::to_address(sp_num.end())) {
    return core::fail(core::ErrorCode::kInvalid, "formula number malformed");
  }
  st_i = st_end;
  return Tok{.e_kind = Tok::E::kNum, .fp8_num = fp8_v};
}

auto fn_lex_operator(std::string_view str_in, std::size_t& st_i) -> Tok {
  const char ch_cur{str_in[st_i]};
  if (ch_cur == '<' && st_i + 1 < str_in.size() &&
      (str_in[st_i + 1] == '>' || str_in[st_i + 1] == '=')) {
    Tok tok_op{.e_kind = Tok::E::kOp,
               .str_text = std::string{ch_cur} + str_in[st_i + 1]};
    st_i += 2;
    return tok_op;
  }
  if ((ch_cur == '>' || ch_cur == '<') && st_i + 1 < str_in.size() &&
      str_in[st_i + 1] == '=') {
    Tok tok_op{.e_kind = Tok::E::kOp, .str_text = std::string{ch_cur} + "="};
    st_i += 2;
    return tok_op;
  }
  std::string str_op{};
  str_op.push_back(ch_cur);
  st_i += 1;
  return Tok{.e_kind = Tok::E::kOp, .str_text = std::move(str_op)};
}

auto fn_lex_word(std::string_view str_in, std::size_t& st_i) -> Tok {
  std::size_t st_end{st_i};
  while (st_end < str_in.size()) {
    const char ch_c{str_in[st_end]};
    if ((ch_c >= 'A' && ch_c <= 'Z') || (ch_c >= 'a' && ch_c <= 'z') ||
        (ch_c >= '0' && ch_c <= '9') || ch_c == '_' || ch_c == '.' ||
        ch_c == '$') {
      st_end += 1;
      continue;
    }
    break;
  }
  std::string str_word{str_in.substr(st_i, st_end - st_i)};
  for (char& ch_c : str_word) {
    if (ch_c >= 'a' && ch_c <= 'z') {
      ch_c = static_cast<char>(ch_c - 'a' + 'A');
    }
  }
  st_i = st_end;
  if (str_word == "TRUE" || str_word == "FALSE") {
    return Tok{.e_kind = Tok::E::kBool, .b_bool = str_word == "TRUE"};
  }
  return Tok{.e_kind = Tok::E::kIdent, .str_text = std::move(str_word)};
}

}

auto lex(std::string_view str_in) -> core::Result<std::vector<Tok>> {
  std::vector<Tok> vec_out{};
  std::size_t st_i{0};
  while (st_i < str_in.size()) {
    const char ch_cur{str_in[st_i]};
    if (ch_cur == ' ' || ch_cur == '\t' || ch_cur == '\n' || ch_cur == '\r') {
      st_i += 1;
      continue;
    }
    if (ch_cur == '(') {
      vec_out.push_back(Tok{.e_kind = Tok::E::kLP});
      st_i += 1;
      continue;
    }
    if (ch_cur == ')') {
      vec_out.push_back(Tok{.e_kind = Tok::E::kRP});
      st_i += 1;
      continue;
    }
    if (ch_cur == ',') {
      vec_out.push_back(Tok{.e_kind = Tok::E::kComma});
      st_i += 1;
      continue;
    }
    if (ch_cur == ':') {
      vec_out.push_back(Tok{.e_kind = Tok::E::kColon});
      st_i += 1;
      continue;
    }
    if (ch_cur == '"') {
      auto res_tok{fn_lex_string(str_in, st_i)};
      if (!res_tok) {
        return std::unexpected{res_tok.error()};
      }
      vec_out.push_back(std::move(*res_tok));
      continue;
    }
    if (ch_cur == '#') {
      auto res_tok{fn_lex_error(str_in, st_i)};
      if (!res_tok) {
        return std::unexpected{res_tok.error()};
      }
      vec_out.push_back(std::move(*res_tok));
      continue;
    }
    if ((ch_cur >= '0' && ch_cur <= '9') ||
        (ch_cur == '.' && st_i + 1 < str_in.size() && str_in[st_i + 1] >= '0' &&
         str_in[st_i + 1] <= '9')) {
      auto res_tok{fn_lex_number(str_in, st_i)};
      if (!res_tok) {
        return std::unexpected{res_tok.error()};
      }
      vec_out.push_back(std::move(*res_tok));
      continue;
    }
    if (std::string_view{"+-*/^&<>=%"}.find(ch_cur) != std::string_view::npos) {
      vec_out.push_back(fn_lex_operator(str_in, st_i));
      continue;
    }
    if ((ch_cur >= 'A' && ch_cur <= 'Z') || (ch_cur >= 'a' && ch_cur <= 'z') ||
        ch_cur == '_' || ch_cur == '$') {
      vec_out.push_back(fn_lex_word(str_in, st_i));
      continue;
    }
    return core::fail(core::ErrorCode::kInvalid, "formula character unknown");
  }
  return vec_out;
}

}
