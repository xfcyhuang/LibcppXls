import std;

#include "core/bytes.hpp"
#include "core/error.hpp"
#include "core/text.hpp"
#include "formula/rpn.hpp"

namespace cppxls::formula {

namespace {

struct FuncDef {
  std::uint16_t u2_index;
  std::uint16_t u2_min;
  std::uint16_t u2_max;
  std::string_view str_name;
};

constexpr std::array kArr_funcs{
    FuncDef{0, 0, 30, "COUNT"},       FuncDef{1, 2, 3, "IF"},
    FuncDef{2, 1, 1, "ISNA"},         FuncDef{3, 1, 1, "ISERROR"},
    FuncDef{4, 0, 30, "SUM"},         FuncDef{5, 1, 30, "AVERAGE"},
    FuncDef{6, 0, 30, "MIN"},         FuncDef{7, 0, 30, "MAX"},
    FuncDef{8, 0, 1, "ROW"},          FuncDef{9, 0, 1, "COLUMN"},
    FuncDef{10, 0, 0, "NA"},          FuncDef{11, 2, 30, "NPV"},
    FuncDef{12, 1, 30, "STDEV"},      FuncDef{13, 1, 2, "DOLLAR"},
    FuncDef{14, 2, 3, "FIXED"},       FuncDef{15, 1, 1, "SIN"},
    FuncDef{16, 1, 1, "COS"},         FuncDef{17, 1, 1, "TAN"},
    FuncDef{18, 1, 1, "ATAN"},        FuncDef{19, 0, 0, "PI"},
    FuncDef{20, 1, 1, "SQRT"},        FuncDef{21, 1, 1, "EXP"},
    FuncDef{22, 1, 1, "LN"},          FuncDef{23, 1, 1, "LOG10"},
    FuncDef{24, 1, 1, "ABS"},         FuncDef{25, 1, 1, "INT"},
    FuncDef{26, 1, 1, "SIGN"},        FuncDef{27, 2, 2, "ROUND"},
    FuncDef{28, 2, 3, "LOOKUP"},      FuncDef{29, 2, 4, "INDEX"},
    FuncDef{30, 2, 2, "REPT"},        FuncDef{31, 3, 3, "MID"},
    FuncDef{32, 1, 1, "LEN"},         FuncDef{33, 1, 1, "VALUE"},
    FuncDef{34, 0, 0, "TRUE"},        FuncDef{35, 0, 0, "FALSE"},
    FuncDef{36, 1, 30, "AND"},        FuncDef{37, 1, 30, "OR"},
    FuncDef{38, 1, 1, "NOT"},         FuncDef{39, 2, 2, "MOD"},
    FuncDef{40, 3, 3, "DCOUNT"},      FuncDef{41, 3, 3, "DSUM"},
    FuncDef{42, 3, 3, "DAVERAGE"},    FuncDef{43, 3, 3, "DMIN"},
    FuncDef{44, 3, 3, "DMAX"},        FuncDef{45, 3, 3, "DSTDEV"},
    FuncDef{46, 1, 30, "VAR"},        FuncDef{47, 3, 3, "DVAR"},
    FuncDef{48, 2, 2, "TEXT"},        FuncDef{49, 1, 4, "LINEST"},
    FuncDef{50, 1, 4, "TREND"},       FuncDef{51, 1, 4, "LOGEST"},
    FuncDef{52, 1, 4, "GROWTH"},      FuncDef{56, 3, 5, "PV"},
    FuncDef{57, 3, 5, "FV"},          FuncDef{58, 3, 5, "NPER"},
    FuncDef{59, 3, 5, "PMT"},         FuncDef{60, 3, 6, "RATE"},
    FuncDef{61, 3, 3, "MIRR"},        FuncDef{62, 1, 2, "IRR"},
    FuncDef{63, 0, 0, "RAND"},        FuncDef{64, 2, 3, "MATCH"},
    FuncDef{65, 3, 3, "DATE"},        FuncDef{66, 3, 3, "TIME"},
    FuncDef{67, 1, 1, "DAY"},         FuncDef{68, 1, 1, "MONTH"},
    FuncDef{69, 1, 1, "YEAR"},        FuncDef{70, 1, 2, "WEEKDAY"},
    FuncDef{71, 1, 1, "HOUR"},        FuncDef{72, 1, 1, "MINUTE"},
    FuncDef{73, 1, 1, "SECOND"},      FuncDef{74, 0, 0, "NOW"},
    FuncDef{75, 1, 1, "AREAS"},       FuncDef{76, 1, 1, "ROWS"},
    FuncDef{77, 1, 1, "COLUMNS"},     FuncDef{78, 3, 5, "OFFSET"},
    FuncDef{82, 2, 3, "SEARCH"},      FuncDef{83, 1, 1, "TRANSPOSE"},
    FuncDef{86, 1, 1, "TYPE"},        FuncDef{97, 2, 2, "ATAN2"},
    FuncDef{98, 1, 1, "ASIN"},        FuncDef{99, 1, 1, "ACOS"},
    FuncDef{100, 2, 30, "CHOOSE"},    FuncDef{101, 3, 4, "HLOOKUP"},
    FuncDef{102, 3, 4, "VLOOKUP"},    FuncDef{105, 1, 1, "ISREF"},
    FuncDef{109, 1, 2, "LOG"},        FuncDef{111, 1, 1, "CHAR"},
    FuncDef{112, 1, 1, "LOWER"},      FuncDef{113, 1, 1, "UPPER"},
    FuncDef{114, 1, 1, "PROPER"},     FuncDef{115, 1, 2, "LEFT"},
    FuncDef{116, 1, 2, "RIGHT"},      FuncDef{117, 2, 2, "EXACT"},
    FuncDef{118, 1, 1, "TRIM"},       FuncDef{119, 4, 4, "REPLACE"},
    FuncDef{120, 3, 4, "SUBSTITUTE"}, FuncDef{121, 1, 1, "CODE"},
    FuncDef{124, 3, 3, "FIND"},       FuncDef{125, 1, 2, "CELL"},
    FuncDef{126, 1, 1, "ISERR"},      FuncDef{127, 1, 1, "ISTEXT"},
    FuncDef{128, 1, 1, "ISNUMBER"},   FuncDef{129, 1, 1, "ISBLANK"},
    FuncDef{130, 1, 1, "T"},          FuncDef{131, 1, 1, "N"},
    FuncDef{140, 1, 1, "DATEVALUE"},  FuncDef{141, 1, 1, "TIMEVALUE"},
    FuncDef{142, 3, 3, "SLN"},        FuncDef{143, 4, 4, "SYD"},
    FuncDef{144, 4, 5, "DDB"},        FuncDef{148, 2, 2, "INDIRECT"},
    FuncDef{162, 1, 1, "CLEAN"},      FuncDef{163, 1, 1, "MDETERM"},
    FuncDef{164, 1, 1, "MINVERSE"},   FuncDef{165, 2, 2, "MMULT"},
    FuncDef{167, 4, 6, "IPMT"},       FuncDef{168, 4, 6, "PPMT"},
    FuncDef{169, 1, 30, "COUNTA"},    FuncDef{183, 1, 30, "PRODUCT"},
    FuncDef{184, 1, 1, "FACT"},       FuncDef{189, 3, 3, "DPRODUCT"},
    FuncDef{190, 1, 1, "ISNONTEXT"},  FuncDef{193, 1, 30, "STDEVP"},
    FuncDef{194, 1, 30, "VARP"},      FuncDef{195, 3, 3, "DSTDEVP"},
    FuncDef{196, 3, 3, "DVARP"},      FuncDef{197, 1, 2, "TRUNC"},
    FuncDef{198, 1, 1, "ISLOGICAL"},  FuncDef{199, 3, 3, "DCOUNTA"},
    FuncDef{204, 2, 2, "USDOLLAR"},   FuncDef{205, 3, 4, "FINDB"},
    FuncDef{206, 3, 4, "SEARCHB"},    FuncDef{207, 4, 4, "REPLACEB"},
    FuncDef{208, 1, 2, "LEFTB"},      FuncDef{209, 1, 2, "RIGHTB"},
    FuncDef{210, 3, 3, "MIDB"},       FuncDef{211, 1, 1, "LENB"},
    FuncDef{212, 2, 2, "ROUNDUP"},    FuncDef{213, 2, 2, "ROUNDDOWN"},
    FuncDef{216, 2, 3, "RANK"},       FuncDef{219, 3, 3, "ADDRESS"},
    FuncDef{220, 2, 3, "DAYS360"},    FuncDef{221, 0, 0, "TODAY"},
    FuncDef{222, 5, 7, "VDB"},        FuncDef{227, 1, 30, "MEDIAN"},
    FuncDef{228, 1, 30, "SUMPRODUCT"}, FuncDef{229, 1, 1, "SINH"},
    FuncDef{230, 1, 1, "COSH"},       FuncDef{231, 1, 1, "TANH"},
    FuncDef{232, 1, 1, "ASINH"},      FuncDef{233, 1, 1, "ACOSH"},
    FuncDef{234, 1, 1, "ATANH"},      FuncDef{235, 3, 3, "DGET"},
    FuncDef{244, 1, 2, "INFO"},       FuncDef{247, 4, 5, "DB"},
    FuncDef{252, 2, 2, "FREQUENCY"},  FuncDef{261, 1, 1, "ERROR.TYPE"},
    FuncDef{269, 1, 30, "AVEDEV"},    FuncDef{270, 4, 4, "BETADIST"},
    FuncDef{271, 1, 1, "GAMMALN"},    FuncDef{272, 3, 4, "BETAINV"},
    FuncDef{273, 4, 4, "BINOMDIST"},  FuncDef{274, 2, 2, "CHIDIST"},
    FuncDef{275, 2, 2, "CHIINV"},     FuncDef{276, 2, 2, "COMBIN"},
    FuncDef{277, 3, 3, "CONFIDENCE"}, FuncDef{278, 3, 3, "CRITBINOM"},
    FuncDef{279, 1, 1, "EVEN"},       FuncDef{280, 3, 3, "EXPONDIST"},
    FuncDef{281, 3, 3, "FDIST"},      FuncDef{282, 3, 3, "FINV"},
    FuncDef{283, 1, 1, "FISHER"},     FuncDef{284, 1, 1, "FISHERINV"},
    FuncDef{285, 2, 2, "FLOOR"},      FuncDef{286, 4, 4, "GAMMADIST"},
    FuncDef{287, 3, 3, "GAMMAINV"},   FuncDef{288, 2, 2, "CEILING"},
    FuncDef{289, 4, 4, "HYPGEOMDIST"}, FuncDef{290, 3, 3, "LOGNORMDIST"},
    FuncDef{291, 3, 3, "LOGINV"},     FuncDef{292, 3, 3, "NEGBINOMDIST"},
    FuncDef{293, 4, 4, "NORMDIST"},   FuncDef{294, 1, 1, "NORMSDIST"},
    FuncDef{295, 3, 3, "NORMINV"},    FuncDef{296, 2, 2, "NORMSINV"},
    FuncDef{297, 3, 3, "STANDARDIZE"}, FuncDef{298, 1, 1, "ODD"},
    FuncDef{299, 2, 2, "PERMUT"},     FuncDef{300, 3, 3, "POISSON"},
    FuncDef{301, 3, 3, "TDIST"},      FuncDef{302, 4, 4, "WEIBULL"},
    FuncDef{303, 2, 2, "SUMXMY2"},    FuncDef{304, 2, 2, "SUMX2MY2"},
    FuncDef{305, 2, 2, "SUMX2PY2"},   FuncDef{306, 2, 2, "CHITEST"},
    FuncDef{307, 2, 2, "CORREL"},     FuncDef{308, 2, 2, "COVAR"},
    FuncDef{309, 2, 3, "FORECAST"},   FuncDef{310, 2, 2, "FTEST"},
    FuncDef{311, 2, 2, "INTERCEPT"},  FuncDef{312, 2, 2, "PEARSON"},
    FuncDef{313, 2, 2, "RSQ"},        FuncDef{314, 2, 2, "STEYX"},
    FuncDef{315, 2, 2, "SLOPE"},      FuncDef{316, 3, 3, "TTEST"},
    FuncDef{317, 3, 4, "PROB"},       FuncDef{318, 1, 30, "DEVSQ"},
    FuncDef{319, 1, 30, "GEOMEAN"},   FuncDef{320, 1, 30, "HARMEAN"},
    FuncDef{321, 1, 30, "SUMSQ"},     FuncDef{322, 1, 30, "KURT"},
    FuncDef{323, 1, 30, "SKEW"},      FuncDef{324, 2, 3, "ZTEST"},
    FuncDef{325, 2, 2, "LARGE"},      FuncDef{326, 2, 2, "SMALL"},
    FuncDef{327, 2, 2, "QUARTILE"},   FuncDef{328, 2, 2, "PERCENTILE"},
    FuncDef{329, 2, 2, "PERCENTRANK"}, FuncDef{330, 1, 30, "MODE"},
    FuncDef{331, 2, 2, "TRIMMEAN"},   FuncDef{332, 2, 2, "TINV"},
    FuncDef{336, 1, 30, "CONCATENATE"}, FuncDef{337, 2, 2, "POWER"},
    FuncDef{342, 1, 1, "RADIANS"},    FuncDef{343, 1, 1, "DEGREES"},
    FuncDef{344, 2, 30, "SUBTOTAL"},  FuncDef{345, 2, 3, "SUMIF"},
    FuncDef{346, 2, 2, "COUNTIF"},    FuncDef{347, 1, 1, "COUNTBLANK"},
    FuncDef{350, 4, 4, "ISPMT"},      FuncDef{351, 3, 3, "DATEDIF"},
    FuncDef{354, 1, 2, "ROMAN"},      FuncDef{359, 1, 2, "HYPERLINK"},
    FuncDef{361, 1, 30, "AVERAGEA"},  FuncDef{362, 1, 30, "MAXA"},
    FuncDef{363, 1, 30, "MINA"},      FuncDef{364, 1, 30, "STDEVPA"},
    FuncDef{365, 1, 30, "VARPA"},     FuncDef{366, 1, 30, "STDEVA"},
    FuncDef{367, 1, 30, "VARA"},
};

constexpr std::uint8_t ku1_ptg_exp = 0x01;
constexpr std::uint8_t ku1_ptg_tbl = 0x02;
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
constexpr std::uint8_t ku1_ptg_isect = 0x0F;
constexpr std::uint8_t ku1_ptg_list = 0x10;
constexpr std::uint8_t ku1_ptg_range = 0x11;
constexpr std::uint8_t ku1_ptg_uplus = 0x12;
constexpr std::uint8_t ku1_ptg_uminus = 0x13;
constexpr std::uint8_t ku1_ptg_percent = 0x14;
constexpr std::uint8_t ku1_ptg_paren = 0x15;
constexpr std::uint8_t ku1_ptg_missarg = 0x16;
constexpr std::uint8_t ku1_ptg_str = 0x17;
constexpr std::uint8_t ku1_ptg_space = 0x18;
constexpr std::uint8_t ku1_ptg_attr = 0x19;
constexpr std::uint8_t ku1_ptg_err = 0x1C;
constexpr std::uint8_t ku1_ptg_bool = 0x1D;
constexpr std::uint8_t ku1_ptg_int = 0x1E;
constexpr std::uint8_t ku1_ptg_num = 0x1F;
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

constexpr std::size_t kst_depth_max = 128;

struct Node {
  std::string str{};
  int int4_prec{kInt4_prec_atom};
};

auto fn_def(std::uint16_t u2_index) -> const FuncDef* {
  const auto it_find{std::lower_bound(
      kArr_funcs.begin(), kArr_funcs.end(), u2_index,
      [](const FuncDef& def, std::uint16_t u2_key) {
        return def.u2_index < u2_key;
      })};
  if (it_find == kArr_funcs.end() || it_find->u2_index != u2_index) {
    return nullptr;
  }
  return &*it_find;
}

auto fn_def_name(std::string_view str_name) -> const FuncDef* {
  for (const FuncDef& def : kArr_funcs) {
    if (def.str_name == str_name) {
      return &def;
    }
  }
  return nullptr;
}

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

auto err_text(std::uint8_t u1_code) -> std::optional<std::string_view> {
  switch (u1_code) {
    case 0x00:
      return "#NULL!";
    case 0x07:
      return "#DIV/0!";
    case 0x0F:
      return "#VALUE!";
    case 0x17:
      return "#REF!";
    case 0x1D:
      return "#NAME?";
    case 0x24:
      return "#NUM!";
    case 0x2A:
      return "#N/A";
    default:
      return std::nullopt;
  }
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

  auto need(std::size_t st_n) -> bool {
    b_ok = b_ok && st_pos + st_n <= sp.size();
    return b_ok;
  }

  auto u1_next() -> std::uint8_t {
    const std::uint8_t ku1_v{std::to_integer<std::uint8_t>(sp[st_pos])};
    st_pos += 1;
    return ku1_v;
  }

  auto u2_next() -> std::uint16_t {
    const std::uint16_t ku2_v{static_cast<std::uint16_t>(
        std::to_integer<std::uint8_t>(sp[st_pos]) |
        (std::to_integer<std::uint8_t>(sp[st_pos + 1]) << 8))};
    st_pos += 2;
    return ku2_v;
  }

  auto f8_next() -> double {
    const double kFp{core::f8_at(sp, st_pos)};
    st_pos += 8;
    return kFp;
  }

  auto need_extra(std::size_t st_n) -> bool {
    b_ok = b_ok && st_extra + st_n <= sp_extra.size();
    return b_ok;
  }

  auto u1_extra() -> std::uint8_t {
    const std::uint8_t ku1_v{
        std::to_integer<std::uint8_t>(sp_extra[st_extra])};
    st_extra += 1;
    return ku1_v;
  }

  auto u2_extra() -> std::uint16_t {
    const std::uint16_t ku2_v{static_cast<std::uint16_t>(
        std::to_integer<std::uint8_t>(sp_extra[st_extra]) |
        (std::to_integer<std::uint8_t>(sp_extra[st_extra + 1]) << 8))};
    st_extra += 2;
    return ku2_v;
  }

  auto f8_extra() -> double {
    const double kFp{core::f8_at(sp_extra, st_extra)};
    st_extra += 8;
    return kFp;
  }

  auto push(Node node) -> void { vec_stack.push_back(std::move(node)); }

  auto pop() -> std::optional<Node> {
    if (vec_stack.empty()) {
      b_ok = false;
      return std::nullopt;
    }
    Node node{std::move(vec_stack.back())};
    vec_stack.pop_back();
    return node;
  }

  auto push_binary(std::string_view str_op, int int4_prec) -> void {
    const auto o_right{pop()};
    const auto o_left{pop()};
    if (!o_left || !o_right) {
      return;
    }
    push(Node{wrap_left(*o_left, int4_prec) + std::string{str_op} +
                  wrap_right(*o_right, int4_prec),
              int4_prec});
  }

  auto push_str_token() -> void {
    if (!need(1)) {
      return;
    }
    const std::uint16_t ku2_cch{u1_next()};
    if (b_biff5) {
      if (!need(ku2_cch)) {
        return;
      }
      push(Node{quote_text(core::decode_8bit_span(
                    sp.subspan(st_pos, ku2_cch), u2_codepage)),
                kInt4_prec_atom});
      st_pos += ku2_cch;
      return;
    }
    if (!need(1)) {
      return;
    }
    const std::uint8_t ku1_flags{u1_next()};
    if ((ku1_flags & 0x01) != 0) {
      if (!need(std::size_t{ku2_cch} * 2)) {
        return;
      }
      const std::size_t kst_start{st_pos};
      st_pos += std::size_t{ku2_cch} * 2;
      push(Node{quote_text(u16_units_to_utf8(sp.subspan(kst_start),
                                                ku2_cch)),
                kInt4_prec_atom});
    } else {
      if (!need(ku2_cch)) {
        return;
      }
      std::string str_raw;
      str_raw.reserve(ku2_cch);
      for (std::size_t st_i{0}; st_i < ku2_cch; ++st_i) {
        core::latin1_push(str_raw, u1_next());
      }
      push(Node{quote_text(str_raw), kInt4_prec_atom});
    }
  }

  auto shift_row(std::uint32_t u4_row, bool b_rel) -> std::uint16_t {
    if (!b_rel) {
      return u4_row;
    }
    return wrap_pos(static_cast<std::int64_t>(u4_row) + int4_drow,
                    0x10000);
  }

  auto shift_col(std::uint32_t u4_col, bool b_rel) -> std::uint16_t {
    if (!b_rel) {
      return u4_col;
    }
    return wrap_pos(static_cast<std::int64_t>(u4_col) + int4_dcol, 0x100);
  }

  auto push_ref(std::uint16_t u2_rw, std::uint16_t u2_cl) -> void {
    const bool kb_row_rel{(u2_cl & 0x8000) != 0};
    const bool kb_col_rel{(u2_cl & 0x4000) != 0};
    const std::uint16_t ku2_row{shift_row(u2_rw, kb_row_rel)};
    const std::uint16_t ku2_col{
        shift_col(static_cast<std::uint16_t>(u2_cl & 0x3FFF), kb_col_rel)};
    const std::uint16_t ku2_flags{
        static_cast<std::uint16_t>((kb_row_rel ? 0x8000 : 0) |
                                   (kb_col_rel ? 0x4000 : 0) | ku2_col)};
    push(Node{ref_text(ku2_row, ku2_flags), kInt4_prec_atom});
  }

  auto push_ref5(std::uint16_t u2_rw_field, std::uint8_t u1_cl) -> void {
    const bool kb_row_rel{(u2_rw_field & 0x8000) != 0};
    const bool kb_col_rel{(u2_rw_field & 0x4000) != 0};
    const std::uint16_t ku2_row{
        shift_row(static_cast<std::uint16_t>(u2_rw_field & 0x3FFF),
                  kb_row_rel)};
    const std::uint16_t ku2_col{shift_col(u1_cl, kb_col_rel)};
    const std::uint16_t ku2_flags{
        static_cast<std::uint16_t>((kb_row_rel ? 0x8000 : 0) |
                                   (kb_col_rel ? 0x4000 : 0) | ku2_col)};
    push(Node{ref_text(ku2_row, ku2_flags), kInt4_prec_atom});
  }

  auto push_refn5(std::uint16_t u2_rw_field, std::uint8_t u1_cl) -> void {
    const bool kb_row_rel{(u2_rw_field & 0x8000) != 0};
    const bool kb_col_rel{(u2_rw_field & 0x4000) != 0};
    std::uint16_t u2_row_out{};
    if (kb_row_rel) {
      const std::int32_t kint4_raw{
          static_cast<std::int32_t>(u2_rw_field & 0x3FFF)};
      const std::int32_t kint4_delta{
          kint4_raw >= 0x2000 ? kint4_raw - 0x4000 : kint4_raw};
      u2_row_out =
          wrap_pos(static_cast<std::int64_t>(u4_row) + kint4_delta, 0x10000);
    } else {
      u2_row_out = static_cast<std::uint16_t>(u2_rw_field & 0x3FFF);
    }
    std::uint16_t u2_col_out{};
    if (kb_col_rel) {
      const std::int32_t kint4_delta{static_cast<std::int8_t>(u1_cl)};
      u2_col_out =
          wrap_pos(static_cast<std::int64_t>(u4_col) + kint4_delta, 0x100);
    } else {
      u2_col_out = u1_cl;
    }
    const std::uint16_t ku2_flags{
        static_cast<std::uint16_t>((kb_row_rel ? 0x8000 : 0) |
                                   (kb_col_rel ? 0x4000 : 0) | u2_col_out)};
    push(Node{ref_text(u2_row_out, ku2_flags), kInt4_prec_atom});
  }

  auto push_ref_rel(std::uint16_t u2_rw_field, std::uint16_t u2_cl_field)
      -> void {
    const bool kb_row_rel{(u2_cl_field & 0x8000) != 0};
    const bool kb_col_rel{(u2_cl_field & 0x4000) != 0};
    std::uint16_t u2_row_out{};
    if (kb_row_rel) {
      const std::int64_t kint8_v{
          static_cast<std::int64_t>(u4_row) +
          static_cast<std::int16_t>(u2_rw_field)};
      u2_row_out = static_cast<std::uint16_t>(
          ((kint8_v % 0x10000) + 0x10000) % 0x10000);
    } else {
      u2_row_out = u2_rw_field;
    }
    if (!kb_col_rel && (u2_cl_field & 0x3FFF) > 0xFF) {
      b_ok = false;
      return;
    }
    std::uint16_t u2_col_out{};
    if (kb_col_rel) {
      const std::int32_t kint4_dc{
          static_cast<std::int16_t>(static_cast<std::uint16_t>(
              u2_cl_field << 2)) >>
          2};
      const std::int64_t kint8_v{
          static_cast<std::int64_t>(u4_col) + kint4_dc};
      u2_col_out =
          static_cast<std::uint16_t>(((kint8_v % 0x100) + 0x100) % 0x100);
    } else {
      u2_col_out = static_cast<std::uint16_t>(u2_cl_field & 0x3FFF);
    }
    const std::uint16_t ku2_flags{
        static_cast<std::uint16_t>((kb_row_rel ? 0x8000 : 0) |
                                   (kb_col_rel ? 0x4000 : 0) | u2_col_out)};
    push(Node{ref_text(u2_row_out, ku2_flags), kInt4_prec_atom});
  }

  auto push_area_rel(std::uint32_t u4_r1, std::uint32_t u4_r2,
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
    const std::uint16_t ku2_r1{fn_row(u4_row, u4_r1, kb_r1_rel)};
    const std::uint16_t ku2_r2{fn_row(u4_row, u4_r2, kb_r2_rel)};
    const auto o_c1{fn_col(u4_col, u4_c1, kb_c1_rel)};
    const auto o_c2{fn_col(u4_col, u4_c2, kb_c2_rel)};
    if (!o_c1 || !o_c2 || ku2_r1 > ku2_r2 || *o_c1 > *o_c2) {
      b_ok = false;
      return;
    }
    const std::uint16_t ku2_f1{
        static_cast<std::uint16_t>((kb_r1_rel ? 0x8000 : 0) |
                                   (kb_c1_rel ? 0x4000 : 0) | *o_c1)};
    const std::uint16_t ku2_f2{
        static_cast<std::uint16_t>((kb_r2_rel ? 0x8000 : 0) |
                                   (kb_c2_rel ? 0x4000 : 0) | *o_c2)};
    push(Node{ref_text(ku2_r1, ku2_f1) + ":" + ref_text(ku2_r2, ku2_f2),
              kInt4_prec_atom});
  }

  auto push_area_abs(std::uint32_t u4_r1, std::uint32_t u4_r2,
                     std::uint32_t u4_c1, std::uint32_t u4_c2) -> void {
    const bool kb_r1_rel{(u4_c1 & 0x8000) != 0};
    const bool kb_c1_rel{(u4_c1 & 0x4000) != 0};
    const bool kb_r2_rel{(u4_c2 & 0x8000) != 0};
    const bool kb_c2_rel{(u4_c2 & 0x4000) != 0};
    const std::uint16_t ku2_r1{shift_row(u4_r1, kb_r1_rel)};
    const std::uint16_t ku2_r2{shift_row(u4_r2, kb_r2_rel)};
    const std::uint16_t ku2_c1{
        shift_col(static_cast<std::uint16_t>(u4_c1 & 0x3FFF), kb_c1_rel)};
    const std::uint16_t ku2_c2{
        shift_col(static_cast<std::uint16_t>(u4_c2 & 0x3FFF), kb_c2_rel)};
    if (ku2_r1 > ku2_r2 || ku2_c1 > ku2_c2) {
      b_ok = false;
      return;
    }
    const std::uint16_t ku2_f1{
        static_cast<std::uint16_t>((kb_r1_rel ? 0x8000 : 0) |
                                   (kb_c1_rel ? 0x4000 : 0) | ku2_c1)};
    const std::uint16_t ku2_f2{
        static_cast<std::uint16_t>((kb_r2_rel ? 0x8000 : 0) |
                                   (kb_c2_rel ? 0x4000 : 0) | ku2_c2)};
    push(Node{ref_text(ku2_r1, ku2_f1) + ":" + ref_text(ku2_r2, ku2_f2),
              kInt4_prec_atom});
  }

  auto push_area5(std::uint16_t u2_r1w, std::uint16_t u2_r2w,
                  std::uint8_t u1_c1, std::uint8_t u1_c2) -> void {
    const bool kb_r1_rel{(u2_r1w & 0x8000) != 0};
    const bool kb_c1_rel{(u2_r1w & 0x4000) != 0};
    const bool kb_r2_rel{(u2_r2w & 0x8000) != 0};
    const bool kb_c2_rel{(u2_r2w & 0x4000) != 0};
    const std::uint16_t ku2_r1{
        shift_row(static_cast<std::uint16_t>(u2_r1w & 0x3FFF), kb_r1_rel)};
    const std::uint16_t ku2_r2{
        shift_row(static_cast<std::uint16_t>(u2_r2w & 0x3FFF), kb_r2_rel)};
    const std::uint16_t ku2_c1{shift_col(u1_c1, kb_c1_rel)};
    const std::uint16_t ku2_c2{shift_col(u1_c2, kb_c2_rel)};
    if (ku2_r1 > ku2_r2 || ku2_c1 > ku2_c2) {
      b_ok = false;
      return;
    }
    const std::uint16_t ku2_f1{
        static_cast<std::uint16_t>((kb_r1_rel ? 0x8000 : 0) |
                                   (kb_c1_rel ? 0x4000 : 0) | ku2_c1)};
    const std::uint16_t ku2_f2{
        static_cast<std::uint16_t>((kb_r2_rel ? 0x8000 : 0) |
                                   (kb_c2_rel ? 0x4000 : 0) | ku2_c2)};
    push(Node{ref_text(ku2_r1, ku2_f1) + ":" + ref_text(ku2_r2, ku2_f2),
              kInt4_prec_atom});
  }

  auto push_arean5(std::uint16_t u2_r1w, std::uint16_t u2_r2w,
                   std::uint8_t u1_c1, std::uint8_t u1_c2) -> void {
    const auto fn_row{
        [this](std::uint16_t u2_field) -> std::uint16_t {
          const bool kb_rel{(u2_field & 0x8000) != 0};
          if (!kb_rel) {
            return static_cast<std::uint16_t>(u2_field & 0x3FFF);
          }
          const std::int32_t kint4_raw{
              static_cast<std::int32_t>(u2_field & 0x3FFF)};
          const std::int32_t kint4_delta{
              kint4_raw >= 0x2000 ? kint4_raw - 0x4000 : kint4_raw};
          return wrap_pos(static_cast<std::int64_t>(u4_row) + kint4_delta,
                          0x10000);
        }};
    const auto fn_col{
        [this](std::uint8_t u1_field, bool b_rel) -> std::uint16_t {
          if (!b_rel) {
            return u1_field;
          }
          const std::int32_t kint4_delta{
              static_cast<std::int8_t>(u1_field)};
          return wrap_pos(static_cast<std::int64_t>(u4_col) + kint4_delta,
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
      b_ok = false;
      return;
    }
    const std::uint16_t ku2_f1{
        static_cast<std::uint16_t>((kb_r1_rel ? 0x8000 : 0) |
                                   (kb_c1_rel ? 0x4000 : 0) | ku2_c1)};
    const std::uint16_t ku2_f2{
        static_cast<std::uint16_t>((kb_r2_rel ? 0x8000 : 0) |
                                   (kb_c2_rel ? 0x4000 : 0) | ku2_c2)};
    push(Node{ref_text(ku2_r1, ku2_f1) + ":" + ref_text(ku2_r2, ku2_f2),
              kInt4_prec_atom});
  }

  auto array_text() -> std::string {
    if (!need_extra(3)) {
      return {};
    }
    const std::size_t kst_cols{std::size_t{u1_extra()} + 1};
    const std::size_t kst_rows{std::size_t{u2_extra()} + 1};
    std::string str_out{"{"};
    for (std::size_t st_r{0}; st_r < kst_rows; ++st_r) {
      for (std::size_t st_c{0}; st_c < kst_cols; ++st_c) {
        if (st_r != 0 && st_c == 0) {
          str_out.push_back(';');
        } else if (st_r != 0 || st_c != 0) {
          str_out.push_back(',');
        }
        if (!need_extra(1)) {
          return {};
        }
        switch (u1_extra()) {
          case 0x00: {
            if (!need_extra(8)) {
              return {};
            }
            st_extra += 8;
            break;
          }
          case 0x01: {
            if (!need_extra(8)) {
              return {};
            }
            const double kfp{f8_extra()};
            if (!std::isfinite(kfp)) {
              b_ok = false;
              return {};
            }
            str_out += num_text(kfp);
            break;
          }
          case 0x02: {
            if (!need_extra(3)) {
              return {};
            }
            const std::uint16_t ku2_cch{u2_extra()};
            const std::uint8_t ku1_flags{u1_extra()};
            std::string str_raw;
            if ((ku1_flags & 0x01) != 0) {
              if (!need_extra(std::size_t{ku2_cch} * 2)) {
                return {};
              }
              const std::size_t kst_start{st_extra};
              st_extra += std::size_t{ku2_cch} * 2;
              str_raw = u16_units_to_utf8(sp_extra.subspan(kst_start),
                                          ku2_cch);
            } else {
              if (!need_extra(ku2_cch)) {
                return {};
              }
              str_raw.reserve(ku2_cch);
              for (std::size_t st_i{0}; st_i < ku2_cch; ++st_i) {
                core::latin1_push(str_raw, u1_extra());
              }
            }
            str_out += quote_text(str_raw);
            break;
          }
          case 0x04: {
            if (!need_extra(8)) {
              return {};
            }
            const std::uint8_t ku1_b{u1_extra()};
            if (ku1_b > 1) {
              b_ok = false;
              return {};
            }
            st_extra += 7;
            str_out += ku1_b != 0 ? "TRUE" : "FALSE";
            break;
          }
          case 0x10: {
            if (!need_extra(8)) {
              return {};
            }
            const std::uint16_t ku2_code{u2_extra()};
            if (ku2_code > 0xFF) {
              b_ok = false;
              return {};
            }
            const auto o_text{err_text(static_cast<std::uint8_t>(ku2_code))};
            if (!o_text) {
              b_ok = false;
              return {};
            }
            st_extra += 6;
            str_out += *o_text;
            break;
          }
          default:
            b_ok = false;
            return {};
        }
      }
    }
    str_out.push_back('}');
    return str_out;
  }

  auto push_call(std::string_view str_name, std::uint32_t u4_args) -> void {
    std::vector<Node> vec_args_rev;
    vec_args_rev.reserve(u4_args);
    for (std::uint32_t u4_n{0}; u4_n < u4_args; ++u4_n) {
      auto o_arg{pop()};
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
    push(Node{std::move(str_out), kInt4_prec_atom});
  }

  auto run() -> std::optional<RpnText> {
    while (b_ok && st_pos < sp.size()) {
      const std::uint8_t ku1_ptg{
          std::to_integer<std::uint8_t>(sp[st_pos])};
      st_pos += 1;
      if (ku1_ptg == ku1_ptg_exp || ku1_ptg == ku1_ptg_tbl) {
        if (st_pos != 1 || !need(4)) {
          b_ok = false;
          break;
        }
        result.b_shared = true;
        result.u4_base_row = u2_next();
        result.u4_base_col = u2_next();
        continue;
      }
      if (ku1_ptg == ku1_ptg_space) {
        if (!need(2)) {
          break;
        }
        st_pos += 2;
        continue;
      }
      if (ku1_ptg == ku1_ptg_attr) {
        if (!need(3)) {
          break;
        }
        const std::uint8_t ku1_type{u1_next()};
        const std::uint16_t ku2_data{u2_next()};
        if ((ku1_type & 0x04) != 0) {
          const std::size_t kst_jump{(std::size_t{ku2_data} + 1) * 2};
          if (!need(kst_jump)) {
            break;
          }
          st_pos += kst_jump;
        }
        continue;
      }
      if (ku1_ptg == ku1_ptg_str) {
        push_str_token();
        continue;
      }
      switch (ku1_ptg) {
        case ku1_ptg_add:
          push_binary("+", kInt4_prec_add);
          continue;
        case ku1_ptg_sub:
          push_binary("-", kInt4_prec_add);
          continue;
        case ku1_ptg_mul:
          push_binary("*", kInt4_prec_mul);
          continue;
        case ku1_ptg_div:
          push_binary("/", kInt4_prec_mul);
          continue;
        case ku1_ptg_pow:
          push_binary("^", kInt4_prec_pow);
          continue;
        case ku1_ptg_concat:
          push_binary("&", kInt4_prec_concat);
          continue;
        case ku1_ptg_lt:
          push_binary("<", kInt4_prec_cmp);
          continue;
        case ku1_ptg_le:
          push_binary("<=", kInt4_prec_cmp);
          continue;
        case ku1_ptg_eq:
          push_binary("=", kInt4_prec_cmp);
          continue;
        case ku1_ptg_ge:
          push_binary(">=", kInt4_prec_cmp);
          continue;
        case ku1_ptg_gt:
          push_binary(">", kInt4_prec_cmp);
          continue;
        case ku1_ptg_ne:
          push_binary("<>", kInt4_prec_cmp);
          continue;
        case ku1_ptg_isect: {
          const auto o_right{pop()};
          const auto o_left{pop()};
          if (!o_left || !o_right) {
            break;
          }
          push(Node{wrap_left(*o_left, kInt4_prec_atom) + " " +
                        wrap_right(*o_right, kInt4_prec_atom),
                    kInt4_prec_atom});
          continue;
        }
        case ku1_ptg_list: {
          const auto o_right{pop()};
          const auto o_left{pop()};
          if (!o_left || !o_right) {
            break;
          }
          push(Node{o_left->str + "," + o_right->str, 0});
          continue;
        }
        case ku1_ptg_range: {
          const auto o_right{pop()};
          const auto o_left{pop()};
          if (!o_left || !o_right) {
            break;
          }
          push(Node{wrap_left(*o_left, kInt4_prec_atom) + ":" +
                        (o_right->int4_prec < kInt4_prec_atom
                             ? "(" + o_right->str + ")"
                             : o_right->str),
                    kInt4_prec_atom});
          continue;
        }
        case ku1_ptg_uplus: {
          const auto o_v{pop()};
          if (!o_v) {
            break;
          }
          push(Node{"+" + wrap_left(*o_v, kInt4_prec_unary),
                    kInt4_prec_unary});
          continue;
        }
        case ku1_ptg_uminus: {
          const auto o_v{pop()};
          if (!o_v) {
            break;
          }
          push(Node{"-" + wrap_left(*o_v, kInt4_prec_unary),
                    kInt4_prec_unary});
          continue;
        }
        case ku1_ptg_percent: {
          const auto o_v{pop()};
          if (!o_v) {
            break;
          }
          push(Node{wrap_left(*o_v, kInt4_prec_pct) + "%", kInt4_prec_pct});
          continue;
        }
        case ku1_ptg_paren: {
          const auto o_v{pop()};
          if (!o_v) {
            break;
          }
          push(Node{"(" + o_v->str + ")", kInt4_prec_atom});
          continue;
        }
        case ku1_ptg_missarg:
          push(Node{"", kInt4_prec_atom});
          continue;
        case ku1_ptg_err: {
          if (!need(1)) {
            break;
          }
          const auto o_text{err_text(u1_next())};
          if (!o_text) {
            b_ok = false;
            break;
          }
          push(Node{std::string{*o_text}, kInt4_prec_atom});
          continue;
        }
        case ku1_ptg_bool: {
          if (!need(1)) {
            break;
          }
          push(Node{u1_next() != 0 ? "TRUE" : "FALSE", kInt4_prec_atom});
          continue;
        }
        case ku1_ptg_int: {
          if (!need(2)) {
            break;
          }
          std::array<char, 8> arr_buf{};
          const auto res_num{
              std::to_chars(arr_buf.data(), std::to_address(arr_buf.end()),
                            u2_next())};
          push(Node{std::string{arr_buf.data(),
                                 static_cast<std::size_t>(res_num.ptr -
                                                          arr_buf.data())},
                    kInt4_prec_atom});
          continue;
        }
        case ku1_ptg_num: {
          if (!need(8)) {
            break;
          }
          const double kfp{f8_next()};
          if (!std::isfinite(kfp)) {
            b_ok = false;
            break;
          }
          push(Node{num_text(kfp), kInt4_prec_atom});
          continue;
        }
        default:
          break;
      }
      if (!b_ok) {
        break;
      }
      if (ku1_ptg < 0x20) {
        b_ok = false;
        break;
      }
      const std::uint8_t ku1_id{static_cast<std::uint8_t>(ku1_ptg & 0x1F)};
      switch (ku1_id) {
        case ku1_ptg_array: {
          if (!need(7)) {
            break;
          }
          st_pos += 7;
          push(Node{array_text(), kInt4_prec_atom});
          continue;
        }
        case ku1_ptg_func: {
          if (!need(2)) {
            break;
          }
          const std::uint16_t ku2_ift{u2_next()};
          const FuncDef* p_def{fn_def(ku2_ift)};
          if (p_def == nullptr || p_def->u2_min != p_def->u2_max) {
            b_ok = false;
            break;
          }
          push_call(p_def->str_name, p_def->u2_max);
          continue;
        }
        case ku1_ptg_funcvar: {
          if (!need(3)) {
            break;
          }
          const std::uint16_t ku2_cargs{u1_next()};
          const std::uint16_t ku2_ift{u2_next()};
          if (ku2_ift == 0xFFFF) {
            if (!need(2)) {
              break;
            }
            const std::uint16_t ku2_cch{u1_next()};
            const std::uint8_t ku1_flags{u1_next()};
            std::string str_name;
            if ((ku1_flags & 0x01) != 0) {
              if (!need(std::size_t{ku2_cch} * 2)) {
                break;
              }
              const std::size_t kst_start{st_pos};
              st_pos += std::size_t{ku2_cch} * 2;
              str_name = u16_units_to_utf8(sp.subspan(kst_start), ku2_cch);
            } else {
              if (!need(ku2_cch)) {
                break;
              }
              std::string str_raw;
              str_raw.reserve(ku2_cch);
              for (std::size_t st_i{0}; st_i < ku2_cch; ++st_i) {
                core::latin1_push(str_raw, u1_next());
              }
              str_name = std::move(str_raw);
            }
            push_call(str_name, ku2_cargs & 0x7F);
            continue;
          }
          const FuncDef* p_def{fn_def(ku2_ift)};
          if (p_def == nullptr) {
            b_ok = false;
            break;
          }
          push_call(p_def->str_name, ku2_cargs & 0x7F);
          continue;
        }
        case ku1_ptg_name:
          b_ok = false;
          break;
        case ku1_ptg_ref: {
          if (b_biff5) {
            if (!need(3)) {
              break;
            }
            const std::uint16_t ku2_rw{u2_next()};
            const std::uint8_t ku1_cl{u1_next()};
            push_ref5(ku2_rw, ku1_cl);
            continue;
          }
          if (!need(4)) {
            break;
          }
          const std::uint16_t ku2_rw{u2_next()};
          const std::uint16_t ku2_cl{u2_next()};
          push_ref(ku2_rw, ku2_cl);
          continue;
        }
        case ku1_ptg_area: {
          if (b_biff5) {
            if (!need(6)) {
              break;
            }
            const std::uint16_t ku2_r1{u2_next()};
            const std::uint16_t ku2_r2{u2_next()};
            const std::uint8_t ku1_c1{u1_next()};
            const std::uint8_t ku1_c2{u1_next()};
            push_area5(ku2_r1, ku2_r2, ku1_c1, ku1_c2);
            continue;
          }
          if (!need(8)) {
            break;
          }
          const std::uint16_t ku2_r1{u2_next()};
          const std::uint16_t ku2_r2{u2_next()};
          const std::uint16_t ku2_c1{u2_next()};
          const std::uint16_t ku2_c2{u2_next()};
          push_area_abs(ku2_r1, ku2_r2, ku2_c1, ku2_c2);
          continue;
        }
        case ku1_ptg_mem_area:
        case ku1_ptg_mem_nomem:
        case ku1_ptg_mem_err: {
          if (!need(6)) {
            break;
          }
          st_pos += 6;
          continue;
        }
        case ku1_ptg_mem_func: {
          if (!need(2)) {
            break;
          }
          st_pos += 2;
          continue;
        }
        case ku1_ptg_ref_err: {
          if (!need(4)) {
            break;
          }
          st_pos += 4;
          push(Node{"#REF!", kInt4_prec_atom});
          continue;
        }
        case ku1_ptg_area_err: {
          if (!need(8)) {
            break;
          }
          st_pos += 8;
          push(Node{"#REF!", kInt4_prec_atom});
          continue;
        }
        case ku1_ptg_refn: {
          if (b_biff5) {
            if (!need(3)) {
              break;
            }
            const std::uint16_t ku2_rw{u2_next()};
            const std::uint8_t ku1_cl{u1_next()};
            push_refn5(ku2_rw, ku1_cl);
            continue;
          }
          if (!need(4)) {
            break;
          }
          const std::uint16_t ku2_rw{u2_next()};
          const std::uint16_t ku2_cl{u2_next()};
          push_ref_rel(ku2_rw, ku2_cl);
          continue;
        }
        case ku1_ptg_arean: {
          if (b_biff5) {
            if (!need(6)) {
              break;
            }
            const std::uint16_t ku2_r1{u2_next()};
            const std::uint16_t ku2_r2{u2_next()};
            const std::uint8_t ku1_c1{u1_next()};
            const std::uint8_t ku1_c2{u1_next()};
            push_arean5(ku2_r1, ku2_r2, ku1_c1, ku1_c2);
            continue;
          }
          if (!need(8)) {
            break;
          }
          const std::uint16_t ku2_r1{u2_next()};
          const std::uint16_t ku2_r2{u2_next()};
          const std::uint16_t ku2_c1{u2_next()};
          const std::uint16_t ku2_c2{u2_next()};
          push_area_rel(ku2_r1, ku2_r2, ku2_c1, ku2_c2);
          continue;
        }
        default:
          b_ok = false;
          break;
      }
      if (!b_ok) {
        break;
      }
    }
    if (!b_ok || vec_stack.size() != 1 || result.b_shared) {
      if (!b_ok || !result.b_shared) {
        return std::nullopt;
      }
      return result;
    }
    result.str_formula = std::move(vec_stack.back().str);
    if (result.str_formula.empty()) {
      return std::nullopt;
    }
    return result;
  }
};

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

auto lex(std::string_view str_in) -> core::Result<std::vector<Tok>> {
  std::vector<Tok> vec_out;
  std::size_t st_i{0};
  while (st_i < str_in.size()) {
    const char ch{str_in[st_i]};
    if (ch == ' ' || ch == '\t' || ch == '\n' || ch == '\r') {
      st_i += 1;
      continue;
    }
    if (ch == '(') {
      vec_out.push_back(Tok{.e_kind = Tok::E::kLP});
      st_i += 1;
      continue;
    }
    if (ch == ')') {
      vec_out.push_back(Tok{.e_kind = Tok::E::kRP});
      st_i += 1;
      continue;
    }
    if (ch == ',') {
      vec_out.push_back(Tok{.e_kind = Tok::E::kComma});
      st_i += 1;
      continue;
    }
    if (ch == ':') {
      vec_out.push_back(Tok{.e_kind = Tok::E::kColon});
      st_i += 1;
      continue;
    }
    if (ch == '"') {
      std::string str_raw;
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
      vec_out.push_back(Tok{.e_kind = Tok::E::kStr, .str_text = std::move(str_raw)});
      continue;
    }
    if (ch == '#') {
      const auto o_code{[&]() -> std::optional<std::uint8_t> {
        for (std::uint16_t u2_n{0}; u2_n <= 0x7F; ++u2_n) {
          const auto o_text{err_text(static_cast<std::uint8_t>(u2_n))};
          if (o_text && str_in.substr(st_i, o_text->size()) == *o_text) {
            return static_cast<std::uint8_t>(u2_n);
          }
        }
        return std::nullopt;
      }()};
      if (!o_code) {
        return core::fail(core::ErrorCode::kInvalid,
                          "formula error literal unknown");
      }
      const auto o_text{err_text(*o_code)};
      vec_out.push_back(Tok{.e_kind = Tok::E::kErr, .u1_err = *o_code});
      st_i += o_text->size();
      continue;
    }
    if ((ch >= '0' && ch <= '9') ||
        (ch == '.' && st_i + 1 < str_in.size() &&
         str_in[st_i + 1] >= '0' && str_in[st_i + 1] <= '9')) {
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
        return core::fail(core::ErrorCode::kInvalid,
                          "formula number malformed");
      }
      vec_out.push_back(Tok{.e_kind = Tok::E::kNum, .fp8_num = fp8_v});
      st_i = st_end;
      continue;
    }
    if (std::string_view{"+-*/^&<>=%"}.find(ch) != std::string_view::npos) {
      if (ch == '<' && st_i + 1 < str_in.size() &&
          (str_in[st_i + 1] == '>' || str_in[st_i + 1] == '=')) {
        vec_out.push_back(
            Tok{.e_kind = Tok::E::kOp,
                .str_text = std::string{ch} + str_in[st_i + 1]});
        st_i += 2;
        continue;
      }
      if ((ch == '>' || ch == '<') && st_i + 1 < str_in.size() &&
          str_in[st_i + 1] == '=') {
        vec_out.push_back(
            Tok{.e_kind = Tok::E::kOp,
                .str_text = std::string{ch} + "="});
        st_i += 2;
        continue;
      }
      std::string str_op;
      str_op.push_back(ch);
      vec_out.push_back(
          Tok{.e_kind = Tok::E::kOp, .str_text = std::move(str_op)});
      st_i += 1;
      continue;
    }
    if ((ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') || ch == '_' ||
        ch == '$') {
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
      if (str_word == "TRUE" || str_word == "FALSE") {
        vec_out.push_back(Tok{.e_kind = Tok::E::kBool,
                              .b_bool = str_word == "TRUE"});
        st_i = st_end;
        continue;
      }
      vec_out.push_back(Tok{.e_kind = Tok::E::kIdent,
                            .str_text = std::move(str_word)});
      st_i = st_end;
      continue;
    }
    return core::fail(core::ErrorCode::kInvalid, "formula character unknown");
  }
  return vec_out;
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

struct DepthScope {
  std::size_t& st_depth;
  explicit DepthScope(std::size_t& st_depth_in) : st_depth{st_depth_in} {
    ++st_depth;
  }
  ~DepthScope() { --st_depth; }
};

struct Parser {
  const std::vector<Tok>& vec_toks;
  std::vector<Ast> vec_nodes{};
  std::size_t st_pos{0};
  std::size_t st_depth{0};
  bool b_pct_capped{false};

  auto peek() -> const Tok& {
    static constexpr Tok kTok_end{};
    if (st_pos >= vec_toks.size()) {
      return kTok_end;
    }
    return vec_toks[st_pos];
  }

  auto match_op(std::string_view str_op) -> bool {
    if (peek().e_kind == Tok::E::kOp && peek().str_text == str_op) {
      st_pos += 1;
      return true;
    }
    return false;
  }

  auto fail_msg(std::string_view str_msg)
      -> core::Result<std::uint32_t> {
    return core::fail(core::ErrorCode::kInvalid, str_msg);
  }

  auto add_node(Ast ast_node) -> std::uint32_t {
    vec_nodes.push_back(std::move(ast_node));
    return static_cast<std::uint32_t>(vec_nodes.size() - 1);
  }

  auto unit_depth(std::uint32_t u4_node) -> std::uint16_t {
    return vec_nodes[u4_node].u2_unit_depth;
  }

  auto merge_unit(std::uint32_t u4_node, std::uint32_t u4_other) -> void {
    Ast& ast_node{vec_nodes[u4_node]};
    ast_node.u2_unit_depth =
        std::max(ast_node.u2_unit_depth, unit_depth(u4_other));
  }

  auto add_unit(std::uint32_t u4_node) -> void {
    Ast& ast_node{vec_nodes[u4_node]};
    ast_node.u2_unit_depth =
        static_cast<std::uint16_t>(ast_node.u2_unit_depth + 1);
  }

  auto add_arg(std::uint32_t u4_node, std::uint32_t u4_arg) -> void {
    vec_nodes[u4_node].vec_args.push_back(u4_arg);
  }

  auto add_unary(Ast::E e_kind, std::uint32_t u4_child) -> std::uint32_t {
    Ast ast_node;
    ast_node.e_kind = e_kind;
    ast_node.u2_unit_depth =
        static_cast<std::uint16_t>(unit_depth(u4_child) + 1);
    ast_node.vec_kids = {u4_child};
    return add_node(std::move(ast_node));
  }

  auto add_bin(std::uint8_t u1_ptg, std::uint32_t u4_left,
               std::uint32_t u4_right) -> std::uint32_t {
    Ast ast_bin;
    ast_bin.e_kind = Ast::E::kBin;
    ast_bin.u1_op = u1_ptg;
    ast_bin.u2_unit_depth = std::max(unit_depth(u4_left), unit_depth(u4_right));
    ast_bin.vec_kids = {u4_left, u4_right};
    return add_node(std::move(ast_bin));
  }

  auto parse_cmp() -> core::Result<std::uint32_t> {
    DepthScope scope{st_depth};
    if (st_depth > kst_depth_max) {
      return fail_msg("formula nesting too deep");
    }
    auto res_left{parse_concat()};
    if (!res_left) {
      return res_left;
    }
    std::uint32_t u4_node{*res_left};
    while (peek().e_kind == Tok::E::kOp) {
      const std::string& kstr_op{peek().str_text};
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
      st_pos += 1;
      auto res_right{parse_concat()};
      if (!res_right) {
        return res_right;
      }
      u4_node = add_bin(u1_ptg, u4_node, *res_right);
    }
    return u4_node;
  }

  auto parse_concat() -> core::Result<std::uint32_t> {
    auto res_left{parse_add()};
    if (!res_left) {
      return res_left;
    }
    std::uint32_t u4_node{*res_left};
    while (match_op("&")) {
      auto res_right{parse_add()};
      if (!res_right) {
        return res_right;
      }
      u4_node = add_bin(ku1_ptg_concat, u4_node, *res_right);
    }
    return u4_node;
  }

  auto parse_add() -> core::Result<std::uint32_t> {
    auto res_left{parse_term()};
    if (!res_left) {
      return res_left;
    }
    std::uint32_t u4_node{*res_left};
    while (true) {
      std::uint8_t u1_ptg{0};
      if (match_op("+")) {
        u1_ptg = ku1_ptg_add;
      } else if (match_op("-")) {
        u1_ptg = ku1_ptg_sub;
      } else {
        break;
      }
      auto res_right{parse_term()};
      if (!res_right) {
        return res_right;
      }
      u4_node = add_bin(u1_ptg, u4_node, *res_right);
    }
    return u4_node;
  }

  auto parse_term() -> core::Result<std::uint32_t> {
    auto res_left{parse_pow()};
    if (!res_left) {
      return res_left;
    }
    std::uint32_t u4_node{*res_left};
    while (true) {
      std::uint8_t u1_ptg{0};
      if (match_op("*")) {
        u1_ptg = ku1_ptg_mul;
      } else if (match_op("/")) {
        u1_ptg = ku1_ptg_div;
      } else {
        break;
      }
      auto res_right{parse_pow()};
      if (!res_right) {
        return res_right;
      }
      u4_node = add_bin(u1_ptg, u4_node, *res_right);
    }
    return u4_node;
  }

  auto parse_pow() -> core::Result<std::uint32_t> {
    auto res_left{parse_unary()};
    if (!res_left) {
      return res_left;
    }
    std::uint32_t u4_node{*res_left};
    while (match_op("^")) {
      auto res_right{parse_unary()};
      if (!res_right) {
        return res_right;
      }
      u4_node = add_bin(ku1_ptg_pow, u4_node, *res_right);
    }
    return u4_node;
  }

  auto parse_unary() -> core::Result<std::uint32_t> {
    DepthScope scope{st_depth};
    if (st_depth > kst_depth_max) {
      return fail_msg("formula nesting too deep");
    }
    if (match_op("-")) {
      auto res_child{parse_unary()};
      if (!res_child) {
        return res_child;
      }
      return add_unary(Ast::E::kUnNeg, *res_child);
    }
    if (match_op("+")) {
      auto res_child{parse_unary()};
      if (!res_child) {
        return res_child;
      }
      return add_unary(Ast::E::kUnPos, *res_child);
    }
    return parse_postfix();
  }

  auto parse_postfix() -> core::Result<std::uint32_t> {
    auto res_child{parse_primary()};
    if (!res_child) {
      return res_child;
    }
    std::uint32_t u4_node{*res_child};
    const std::size_t kst_base{st_depth};
    while (match_op("%")) {
      if (b_pct_capped || kst_base + unit_depth(u4_node) + 1 > kst_depth_max) {
        b_pct_capped = true;
        continue;
      }
      u4_node = add_unary(Ast::E::kPct, u4_node);
    }
    return u4_node;
  }

  auto parse_primary() -> core::Result<std::uint32_t> {
    const Tok& tok{peek()};
    switch (tok.e_kind) {
      case Tok::E::kNum: {
        Ast node;
        node.e_kind = Ast::E::kNum;
        node.fp8_num = tok.fp8_num;
        st_pos += 1;
        return add_node(std::move(node));
      }
      case Tok::E::kStr: {
        Ast node;
        node.e_kind = Ast::E::kStr;
        node.str_text = tok.str_text;
        st_pos += 1;
        return add_node(std::move(node));
      }
      case Tok::E::kBool: {
        if (st_pos + 2 < vec_toks.size() &&
            vec_toks[st_pos + 1].e_kind == Tok::E::kLP &&
            vec_toks[st_pos + 2].e_kind == Tok::E::kRP) {
          Ast node;
          node.e_kind = Ast::E::kCall;
          node.u2_func = tok.b_bool ? 34 : 35;
          node.u2_unit_depth = 1;
          st_pos += 3;
          return add_node(std::move(node));
        }
        Ast node;
        node.e_kind = Ast::E::kBool;
        node.b_bool = tok.b_bool;
        st_pos += 1;
        return add_node(std::move(node));
      }
      case Tok::E::kErr: {
        Ast node;
        node.e_kind = Ast::E::kErr;
        node.u1_err = tok.u1_err;
        st_pos += 1;
        return add_node(std::move(node));
      }
      case Tok::E::kLP: {
        st_pos += 1;
        auto res_first{parse_cmp()};
        if (!res_first) {
          return res_first;
        }
        std::uint32_t u4_node{*res_first};
        while (peek().e_kind == Tok::E::kComma) {
          st_pos += 1;
          auto res_next{parse_cmp()};
          if (!res_next) {
            return res_next;
          }
          u4_node = add_bin(ku1_ptg_list, u4_node, *res_next);
        }
        if (peek().e_kind != Tok::E::kRP) {
          return fail_msg("formula right paren missing");
        }
        st_pos += 1;
        return add_unary(Ast::E::kParen, u4_node);
      }
      case Tok::E::kIdent: {
        if (st_pos + 1 < vec_toks.size() &&
            vec_toks[st_pos + 1].e_kind == Tok::E::kLP) {
          const std::string kstr_name{tok.str_text};
          const FuncDef* p_def{fn_def_name(kstr_name)};
          if (p_def == nullptr) {
            return fail_msg("formula function unknown: " + kstr_name);
          }
          st_pos += 2;
          Ast node;
          node.e_kind = Ast::E::kCall;
          node.u2_func = p_def->u2_index;
          const std::uint32_t ku4_call{add_node(std::move(node))};
          if (peek().e_kind != Tok::E::kRP) {
            while (true) {
              if (peek().e_kind == Tok::E::kComma ||
                  peek().e_kind == Tok::E::kRP) {
                Ast miss;
                miss.e_kind = Ast::E::kMissArg;
                add_arg(ku4_call, add_node(std::move(miss)));
              } else {
                auto res_arg{parse_cmp()};
                if (!res_arg) {
                  return res_arg;
                }
                merge_unit(ku4_call, *res_arg);
                add_arg(ku4_call, *res_arg);
              }
              if (peek().e_kind == Tok::E::kComma) {
                st_pos += 1;
                continue;
              }
              break;
            }
            if (peek().e_kind != Tok::E::kRP) {
              return fail_msg("formula call right paren missing");
            }
          }
          st_pos += 1;
          add_unit(ku4_call);
          if (vec_nodes[ku4_call].vec_args.size() < p_def->u2_min ||
              vec_nodes[ku4_call].vec_args.size() > p_def->u2_max) {
            return fail_msg("formula function arg count: " + kstr_name);
          }
          return ku4_call;
        }
        const auto o_ref{parse_ref_word(tok.str_text)};
        if (!o_ref) {
          return fail_msg("formula identifier unknown: " + tok.str_text);
        }
        st_pos += 1;
        if (peek().e_kind == Tok::E::kColon) {
          st_pos += 1;
          if (peek().e_kind != Tok::E::kIdent) {
            return fail_msg("formula range second ref missing");
          }
          const auto o_ref2{parse_ref_word(peek().str_text)};
          if (!o_ref2) {
            return fail_msg("formula range second ref invalid");
          }
          if (o_ref->u4_row > o_ref2->u4_row ||
              o_ref->u4_col > o_ref2->u4_col) {
            return fail_msg("formula range inverted");
          }
          st_pos += 1;
          Ast node;
          node.e_kind = Ast::E::kRange;
          node.ref_a = *o_ref;
          node.ref_b = *o_ref2;
          std::uint32_t u4_node{add_node(std::move(node))};
          while (peek().e_kind == Tok::E::kColon) {
            st_pos += 1;
            if (peek().e_kind != Tok::E::kIdent) {
              return fail_msg("formula range ref missing");
            }
            const auto o_next{parse_ref_word(peek().str_text)};
            if (!o_next) {
              return fail_msg("formula range ref invalid");
            }
            st_pos += 1;
            Ast right;
            right.e_kind = Ast::E::kRef;
            right.ref_a = *o_next;
            const std::uint32_t ku4_right{add_node(std::move(right))};
            u4_node = add_bin(ku1_ptg_range, u4_node, ku4_right);
          }
          return u4_node;
        }
        Ast node;
        node.e_kind = Ast::E::kRef;
        node.ref_a = *o_ref;
        return add_node(std::move(node));
      }
      default:
        break;
    }
    return fail_msg("formula token unexpected");
  }
};

auto ref_word_flags(const RefField& ref) -> std::pair<std::uint16_t, std::uint16_t> {
  const std::uint16_t ku2_rw{static_cast<std::uint16_t>(ref.u4_row)};
  const std::uint16_t ku2_cl{static_cast<std::uint16_t>(
      ref.u4_col | (ref.b_abs_row ? 0 : 0x8000) |
      (ref.b_abs_col ? 0 : 0x4000))};
  return {ku2_rw, ku2_cl};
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
    if (out.vec.size() > 8204) {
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
          out.u1(ku1_ptg_int)
              .u2(static_cast<std::uint16_t>(static_cast<std::int64_t>(kFp)));
          vec_stack.pop_back();
          continue;
        }
        out.u1(ku1_ptg_num).f8(kFp);
        vec_stack.pop_back();
        continue;
      }
      case Ast::E::kStr: {
        const std::u16string str16{core::encode_utf16(ast_node.str_text)};
        if (str16.size() > 255) {
          return core::fail(core::ErrorCode::kInvalid,
                            "formula string literal too long");
        }
        out.u1(ku1_ptg_str)
            .u1(static_cast<std::uint8_t>(str16.size()))
            .u1(0x01)
            .u16s(str16);
        vec_stack.pop_back();
        continue;
      }
      case Ast::E::kBool:
        out.u1(ku1_ptg_bool).u1(ast_node.b_bool ? 1 : 0);
        vec_stack.pop_back();
        continue;
      case Ast::E::kErr:
        out.u1(ku1_ptg_err).u1(ast_node.u1_err);
        vec_stack.pop_back();
        continue;
      case Ast::E::kMissArg:
        out.u1(ku1_ptg_missarg);
        vec_stack.pop_back();
        continue;
      case Ast::E::kRef: {
        const auto [ku2_rw, ku2_cl] = ref_word_flags(ast_node.ref_a);
        out.u1(0x24).u2(ku2_rw).u2(ku2_cl);
        vec_stack.pop_back();
        continue;
      }
      case Ast::E::kRange: {
        const auto [ku2_rw1, ku2_cl1] = ref_word_flags(ast_node.ref_a);
        const auto [ku2_rw2, ku2_cl2] = ref_word_flags(ast_node.ref_b);
        out.u1(0x25)
            .u2(ku2_rw1)
            .u2(ku2_rw2)
            .u2(ku2_cl1)
            .u2(ku2_cl2);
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
        out.u1(0x42)
            .u1(static_cast<std::uint8_t>(ast_node.vec_args.size()))
            .u2(ast_node.u2_func);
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
            out.u1(ku1_ptg_uplus);
            break;
          case Ast::E::kUnNeg:
            out.u1(ku1_ptg_uminus);
            break;
          case Ast::E::kPct:
            out.u1(ku1_ptg_percent);
            break;
          default:
            out.u1(ku1_ptg_paren);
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
        out.u1(ast_node.u1_op);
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
  return reader.run();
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
  auto res_ast{parser.parse_cmp()};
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
  if (out.vec.size() > 8204) {
    return core::fail(core::ErrorCode::kInvalid, "formula rgce too long");
  }
  return std::move(out.vec);
}

auto function_name(std::uint16_t u2_index) -> std::optional<std::string_view> {
  const FuncDef* p_def{fn_def(u2_index)};
  if (p_def == nullptr) {
    return std::nullopt;
  }
  return p_def->str_name;
}

auto function_index(std::string_view str_name) -> std::optional<std::uint16_t> {
  const FuncDef* p_def{fn_def_name(str_name)};
  if (p_def == nullptr) {
    return std::nullopt;
  }
  return p_def->u2_index;
}

}
