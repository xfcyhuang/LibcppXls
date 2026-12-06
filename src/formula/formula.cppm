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

auto err_text(core::CellErr e_code) -> std::optional<std::string_view>;

enum class Ptg : std::uint8_t {
  kExp = 0x01,
  kTbl = 0x02,
  kAdd = 0x03,
  kSub = 0x04,
  kMul = 0x05,
  kDiv = 0x06,
  kPow = 0x07,
  kConcat = 0x08,
  kLt = 0x09,
  kLe = 0x0A,
  kEq = 0x0B,
  kGe = 0x0C,
  kGt = 0x0D,
  kNe = 0x0E,
  kIsect = 0x0F,
  kList = 0x10,
  kRange = 0x11,
  kUplus = 0x12,
  kUminus = 0x13,
  kPercent = 0x14,
  kParen = 0x15,
  kMissarg = 0x16,
  kStr = 0x17,
  kSpace = 0x18,
  kAttr = 0x19,
  kErr = 0x1C,
  kBool = 0x1D,
  kInt = 0x1E,
  kNum = 0x1F,
  kRefReference = 0x24,
  kAreaReference = 0x25,
  kFuncVarValue = 0x42,
};

static_assert(static_cast<std::uint8_t>(Ptg::kExp) == 0x01);
static_assert(static_cast<std::uint8_t>(Ptg::kTbl) == 0x02);
static_assert(static_cast<std::uint8_t>(Ptg::kAdd) == 0x03);
static_assert(static_cast<std::uint8_t>(Ptg::kSub) == 0x04);
static_assert(static_cast<std::uint8_t>(Ptg::kMul) == 0x05);
static_assert(static_cast<std::uint8_t>(Ptg::kDiv) == 0x06);
static_assert(static_cast<std::uint8_t>(Ptg::kPow) == 0x07);
static_assert(static_cast<std::uint8_t>(Ptg::kConcat) == 0x08);
static_assert(static_cast<std::uint8_t>(Ptg::kLt) == 0x09);
static_assert(static_cast<std::uint8_t>(Ptg::kLe) == 0x0A);
static_assert(static_cast<std::uint8_t>(Ptg::kEq) == 0x0B);
static_assert(static_cast<std::uint8_t>(Ptg::kGe) == 0x0C);
static_assert(static_cast<std::uint8_t>(Ptg::kGt) == 0x0D);
static_assert(static_cast<std::uint8_t>(Ptg::kNe) == 0x0E);
static_assert(static_cast<std::uint8_t>(Ptg::kIsect) == 0x0F);
static_assert(static_cast<std::uint8_t>(Ptg::kList) == 0x10);
static_assert(static_cast<std::uint8_t>(Ptg::kRange) == 0x11);
static_assert(static_cast<std::uint8_t>(Ptg::kUplus) == 0x12);
static_assert(static_cast<std::uint8_t>(Ptg::kUminus) == 0x13);
static_assert(static_cast<std::uint8_t>(Ptg::kPercent) == 0x14);
static_assert(static_cast<std::uint8_t>(Ptg::kParen) == 0x15);
static_assert(static_cast<std::uint8_t>(Ptg::kMissarg) == 0x16);
static_assert(static_cast<std::uint8_t>(Ptg::kStr) == 0x17);
static_assert(static_cast<std::uint8_t>(Ptg::kSpace) == 0x18);
static_assert(static_cast<std::uint8_t>(Ptg::kAttr) == 0x19);
static_assert(static_cast<std::uint8_t>(Ptg::kErr) == 0x1C);
static_assert(static_cast<std::uint8_t>(Ptg::kBool) == 0x1D);
static_assert(static_cast<std::uint8_t>(Ptg::kInt) == 0x1E);
static_assert(static_cast<std::uint8_t>(Ptg::kNum) == 0x1F);
static_assert(static_cast<std::uint8_t>(Ptg::kRefReference) == 0x24);
static_assert(static_cast<std::uint8_t>(Ptg::kAreaReference) == 0x25);
static_assert(static_cast<std::uint8_t>(Ptg::kFuncVarValue) == 0x42);

enum class PtgKind : std::uint8_t {
  kArray = 0x00,
  kFunc = 0x01,
  kFuncVar = 0x02,
  kName = 0x03,
  kRef = 0x04,
  kArea = 0x05,
  kMemArea = 0x06,
  kMemErr = 0x07,
  kMemNoMem = 0x08,
  kMemFunc = 0x09,
  kRefErr = 0x0A,
  kAreaErr = 0x0B,
  kRefN = 0x0C,
  kAreaN = 0x0D,
};

static_assert(static_cast<std::uint8_t>(PtgKind::kArray) == 0x00);
static_assert(static_cast<std::uint8_t>(PtgKind::kFunc) == 0x01);
static_assert(static_cast<std::uint8_t>(PtgKind::kFuncVar) == 0x02);
static_assert(static_cast<std::uint8_t>(PtgKind::kName) == 0x03);
static_assert(static_cast<std::uint8_t>(PtgKind::kRef) == 0x04);
static_assert(static_cast<std::uint8_t>(PtgKind::kArea) == 0x05);
static_assert(static_cast<std::uint8_t>(PtgKind::kMemArea) == 0x06);
static_assert(static_cast<std::uint8_t>(PtgKind::kMemErr) == 0x07);
static_assert(static_cast<std::uint8_t>(PtgKind::kMemNoMem) == 0x08);
static_assert(static_cast<std::uint8_t>(PtgKind::kMemFunc) == 0x09);
static_assert(static_cast<std::uint8_t>(PtgKind::kRefErr) == 0x0A);
static_assert(static_cast<std::uint8_t>(PtgKind::kAreaErr) == 0x0B);
static_assert(static_cast<std::uint8_t>(PtgKind::kRefN) == 0x0C);
static_assert(static_cast<std::uint8_t>(PtgKind::kAreaN) == 0x0D);
static_assert((static_cast<std::uint8_t>(Ptg::kRefReference) & 0x1F) ==
              static_cast<std::uint8_t>(PtgKind::kRef));
static_assert((static_cast<std::uint8_t>(Ptg::kAreaReference) & 0x1F) ==
              static_cast<std::uint8_t>(PtgKind::kArea));
static_assert((static_cast<std::uint8_t>(Ptg::kFuncVarValue) & 0x1F) ==
              static_cast<std::uint8_t>(PtgKind::kFuncVar));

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
  core::CellErr e_err{core::CellErr::kNull};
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
  core::CellErr e_err{core::CellErr::kNull};
  std::uint16_t u2_func{0};
  Ptg e_op{};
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
