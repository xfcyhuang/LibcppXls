export module cppxls.formula;

import std;
import cppxls.core;

export namespace cppxls::formula {

struct RpnText {
  std::string str_formula{};
  std::uint32_t u4_base_row{0};
  std::uint32_t u4_base_col{0};
  bool b_shared{false};
};

[[nodiscard]] auto decode_rpn(std::span<const std::byte> sp_rpn,
                              std::uint32_t u4_row, std::uint32_t u4_col,
                              bool b_biff5,
                              std::span<const std::byte> sp_array = {},
                              std::uint16_t u2_codepage = 0)
    -> std::optional<RpnText>;

[[nodiscard]] auto decode_rpn_member(
    std::span<const std::byte> sp_rpn, std::uint32_t u4_row,
    std::uint32_t u4_col, std::uint32_t u4_base_row,
    std::uint32_t u4_base_col, bool b_biff5, std::uint16_t u2_codepage,
    std::span<const std::byte> sp_array = {}) -> std::optional<RpnText>;

[[nodiscard]] auto encode_rpn(std::string_view str_formula)
    -> core::Result<std::vector<std::byte>>;

[[nodiscard]] auto function_name(std::uint16_t u2_index)
    -> std::optional<std::string_view>;

[[nodiscard]] auto function_index(std::string_view str_name)
    -> std::optional<std::uint16_t>;
}

namespace cppxls::formula {

struct FuncDef {
  std::uint16_t u2_index;
  std::uint16_t u2_min;
  std::uint16_t u2_max;
  std::string_view str_name;
};

auto fn_def(std::uint16_t u2_index) -> const FuncDef*;

auto fn_def_name(std::string_view str_name) -> const FuncDef*;

auto err_text(std::uint8_t u1_code) -> std::optional<std::string_view>;

constexpr std::uint8_t ku1_ptg_add = 0x03;
constexpr std::uint8_t ku1_ptg_sub = 0x04;
constexpr std::uint8_t ku1_ptg_mul = 0x05;
constexpr std::uint8_t ku1_ptg_div = 0x06;
constexpr std::uint8_t ku1_ptg_pow = 0x07;
constexpr std::uint8_t ku1_ptg_concat = 0x08;
constexpr std::uint8_t ku1_ptg_lt = 0x09;
constexpr std::uint8_t ku1_ptg_le = 0x0A;
constexpr std::uint8_t ku1_ptg_eq = 0x0B;
constexpr std::uint8_t ku1_ptg_ge = 0x0C;
constexpr std::uint8_t ku1_ptg_gt = 0x0D;
constexpr std::uint8_t ku1_ptg_ne = 0x0E;

constexpr std::uint8_t ku1_ptg_list = 0x10;
constexpr std::uint8_t ku1_ptg_range = 0x11;
constexpr std::uint8_t ku1_ptg_uplus = 0x12;
constexpr std::uint8_t ku1_ptg_uminus = 0x13;
constexpr std::uint8_t ku1_ptg_percent = 0x14;
constexpr std::uint8_t ku1_ptg_paren = 0x15;
constexpr std::uint8_t ku1_ptg_missarg = 0x16;
constexpr std::uint8_t ku1_ptg_str = 0x17;

constexpr std::uint8_t ku1_ptg_err = 0x1C;
constexpr std::uint8_t ku1_ptg_bool = 0x1D;
constexpr std::uint8_t ku1_ptg_int = 0x1E;
constexpr std::uint8_t ku1_ptg_num = 0x1F;

struct RefField {
  std::uint32_t u4_row{0};
  std::uint32_t u4_col{0};
  bool b_abs_row{false};
  bool b_abs_col{false};
};

struct Tok {
  enum class E : std::uint8_t {
    kEnd,
    kNum,
    kStr,
    kBool,
    kErr,
    kIdent,
    kLP,
    kRP,
    kComma,
    kColon,
    kOp,
  };
  E e_kind{E::kEnd};
  double fp8_num{0.0};
  std::string str_text{};
  bool b_bool{false};
  std::uint8_t u1_err{0};
};

auto lex(std::string_view str_in) -> core::Result<std::vector<Tok>>;

struct Ast {
  enum class E : std::uint8_t {
    kNum,
    kStr,
    kBool,
    kErr,
    kRef,
    kRange,
    kCall,
    kUnPos,
    kUnNeg,
    kPct,
    kBin,
    kParen,
    kMissArg,
  };
  E e_kind{E::kNum};
  double fp8_num{0.0};
  std::string str_text{};
  bool b_bool{false};
  std::uint8_t u1_err{0};
  std::uint16_t u2_func{0};
  std::uint8_t u1_op{0};
  std::uint16_t u2_unit_depth{0};
  RefField ref_a{};
  RefField ref_b{};
  std::vector<std::uint32_t> vec_args{};
  std::vector<std::uint32_t> vec_kids{};
};

struct Parser {
  const std::vector<Tok>& vec_toks;
  std::vector<Ast> vec_nodes{};
  std::size_t st_pos{0};
  std::size_t st_depth{0};
  bool b_pct_capped{false};
};

auto fn_parse_cmp(Parser& ps) -> core::Result<std::uint32_t>;

auto emit(const std::vector<Ast>& vec_nodes, std::uint32_t u4_root,
          core::OutBytes& out) -> core::Result<void>;

}
