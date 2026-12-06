module cppxls.formula;

import std;

namespace cppxls::formula {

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

auto err_text(core::CellErr e_code) -> std::optional<std::string_view> {
  switch (e_code) {
    case core::CellErr::kNull:
      return "#NULL!";
    case core::CellErr::kDiv0:
      return "#DIV/0!";
    case core::CellErr::kValue:
      return "#VALUE!";
    case core::CellErr::kRef:
      return "#REF!";
    case core::CellErr::kName:
      return "#NAME?";
    case core::CellErr::kNum:
      return "#NUM!";
    case core::CellErr::kNA:
      return "#N/A";
    default:
      return std::nullopt;
  }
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
