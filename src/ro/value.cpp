import std;

#include "ro/value.hpp"

namespace cppxls::ro {

namespace {

constexpr std::int64_t ki8_serial_min_1900{1};
constexpr std::int64_t ki8_fake_leap_1900{60};
constexpr std::int64_t ki8_unix_day_1900_pre{25568};
constexpr std::int64_t ki8_unix_day_1900_post{25569};
constexpr std::int64_t ki8_unix_day_1904{-24107};
constexpr std::uint64_t ku8_ms_per_day{86400000};
constexpr double kfp8_exact_int{9007199254740992.0};

struct CivilDate {
  std::int64_t i8_year{0};
  std::uint32_t u4_month{0};
  std::uint32_t u4_day{0};
};

[[nodiscard]] auto civil_from_days(std::int64_t i8_days) -> CivilDate {
  i8_days += 719468;
  const std::int64_t i8_era{
      (i8_days >= 0 ? i8_days : i8_days - 146096) / 146097};
  const std::uint64_t ku8_doe{
      static_cast<std::uint64_t>(i8_days - i8_era * 146097)};
  const std::uint64_t ku8_yoe{
      (ku8_doe - ku8_doe / 1460 + ku8_doe / 36524 - ku8_doe / 146096) / 365};
  const std::int64_t i8_y{
      static_cast<std::int64_t>(ku8_yoe) + i8_era * 400};
  const std::uint64_t ku8_doy{
      ku8_doe - (365 * ku8_yoe + ku8_yoe / 4 - ku8_yoe / 100)};
  const std::uint64_t ku8_mp{(5 * ku8_doy + 2) / 153};
  const std::uint64_t ku8_d{ku8_doy - (153 * ku8_mp + 2) / 5 + 1};
  const std::uint64_t ku8_m{ku8_mp < 10 ? ku8_mp + 3 : ku8_mp - 9};
  CivilDate out;
  out.i8_year = i8_y + (ku8_m <= 2 ? 1 : 0);
  out.u4_month = static_cast<std::uint32_t>(ku8_m);
  out.u4_day = static_cast<std::uint32_t>(ku8_d);
  return out;
}

[[nodiscard]] auto time_from_ms(std::uint64_t ku8_ms) -> TimeVal {
  TimeVal out;
  out.u1_hour = static_cast<std::uint8_t>(ku8_ms / 3600000);
  out.u1_minute = static_cast<std::uint8_t>((ku8_ms / 60000) % 60);
  out.u1_second = static_cast<std::uint8_t>((ku8_ms / 1000) % 60);
  out.u4_ms = static_cast<std::uint32_t>(ku8_ms % 1000);
  return out;
}

}

auto err_text(CellErr e_err) -> std::string_view {
  switch (e_err) {
    case CellErr::eNull:
      return "#NULL!";
    case CellErr::eDiv0:
      return "#DIV/0!";
    case CellErr::eValue:
      return "#VALUE!";
    case CellErr::eRef:
      return "#REF!";
    case CellErr::eName:
      return "#NAME?";
    case CellErr::eNum:
      return "#NUM!";
    case CellErr::eNa:
      return "#N/A";
    case CellErr::eGettingData:
      return "#GETTING_DATA";
  }
  std::unreachable();
}

auto err_from_code(std::uint8_t u1_code) -> CellErr {
  switch (u1_code) {
    case 0x00:
      return CellErr::eNull;
    case 0x07:
      return CellErr::eDiv0;
    case 0x0F:
      return CellErr::eValue;
    case 0x17:
      return CellErr::eRef;
    case 0x1D:
      return CellErr::eName;
    case 0x24:
      return CellErr::eNum;
    case 0x2A:
      return CellErr::eNa;
    case 0x2B:
      return CellErr::eGettingData;
    default:
      return CellErr::eNa;
  }
}

auto err_from_text(std::string_view str_err) -> std::optional<CellErr> {
  if (str_err == "#NULL!") {
    return CellErr::eNull;
  }
  if (str_err == "#DIV/0!") {
    return CellErr::eDiv0;
  }
  if (str_err == "#VALUE!") {
    return CellErr::eValue;
  }
  if (str_err == "#REF!") {
    return CellErr::eRef;
  }
  if (str_err == "#NAME?") {
    return CellErr::eName;
  }
  if (str_err == "#NUM!") {
    return CellErr::eNum;
  }
  if (str_err == "#N/A") {
    return CellErr::eNa;
  }
  if (str_err == "#GETTING_DATA") {
    return CellErr::eGettingData;
  }
  return std::nullopt;
}

auto date_from_serial(double fp8_serial, bool b_1904)
    -> std::optional<DateVal> {
  if (std::isnan(fp8_serial) || fp8_serial < 0.0) {
    return std::nullopt;
  }
  double fp8_day{0.0};
  if (std::modf(fp8_serial, &fp8_day) < 0.0) {
    fp8_day -= 1.0;
  }
  if (fp8_day > 2958465.0 || fp8_day < 0.0) {
    return std::nullopt;
  }
  const std::int64_t ki8_serial{static_cast<std::int64_t>(fp8_day)};
  std::int64_t ki8_days{0};
  if (b_1904) {
    ki8_days = ki8_serial + ki8_unix_day_1904;
  } else {
    if (ki8_serial < ki8_serial_min_1900 || ki8_serial == ki8_fake_leap_1900) {
      return std::nullopt;
    }
    ki8_days = ki8_serial <= 59 ? ki8_serial - ki8_unix_day_1900_pre
                                : ki8_serial - ki8_unix_day_1900_post;
  }
  const CivilDate civil{civil_from_days(ki8_days)};
  if (civil.i8_year < 1 || civil.i8_year > 9999) {
    return std::nullopt;
  }
  DateVal out;
  out.u2_year = static_cast<std::uint16_t>(civil.i8_year);
  out.u1_month = static_cast<std::uint8_t>(civil.u4_month);
  out.u1_day = static_cast<std::uint8_t>(civil.u4_day);
  return out;
}

auto time_from_fraction(double fp8_frac) -> TimeVal {
  double fp8_int{0.0};
  const double fp8_frac_part{std::modf(fp8_frac, &fp8_int)};
  std::uint64_t ku8_ms{static_cast<std::uint64_t>(fp8_frac_part *
                                                  static_cast<double>(
                                                      ku8_ms_per_day) +
                                                  0.5)};
  if (ku8_ms >= ku8_ms_per_day) {
    ku8_ms = ku8_ms_per_day - 1;
  }
  return time_from_ms(ku8_ms);
}

auto number_value(double fp8_v, const NumInfo& info) -> CellValue {
  if (std::isnan(fp8_v) || std::isinf(fp8_v)) {
    return CellValue{fp8_v};
  }
  if (info.e_kind == NumKind::eDuration) {
    const bool b_neg{std::signbit(fp8_v)};
    const double fp8_abs{b_neg ? -fp8_v : fp8_v};
    double fp8_days{0.0};
    const double fp8_frac{std::modf(fp8_abs, &fp8_days)};
    std::uint64_t ku8_ms{static_cast<std::uint64_t>(
        fp8_frac * static_cast<double>(ku8_ms_per_day) + 0.5)};
    if (ku8_ms >= ku8_ms_per_day) {
      fp8_days += 1.0;
      ku8_ms -= ku8_ms_per_day;
    }
    if (fp8_days > 4294967295.0) {
      return CellValue{fp8_v};
    }
    DurationVal out;
    out.b_neg = b_neg;
    out.u4_days = static_cast<std::uint32_t>(fp8_days);
    out.u1_hour = static_cast<std::uint8_t>(ku8_ms / 3600000);
    out.u1_minute = static_cast<std::uint8_t>((ku8_ms / 60000) % 60);
    out.u1_second = static_cast<std::uint8_t>((ku8_ms / 1000) % 60);
    out.u4_ms = static_cast<std::uint32_t>(ku8_ms % 1000);
    return CellValue{out};
  }
  if (info.e_kind == NumKind::eDate) {
    if (std::signbit(fp8_v)) {
      return CellValue{fp8_v};
    }
    if (fp8_v < 1.0) {
      return CellValue{time_from_fraction(fp8_v)};
    }
    double fp8_days{0.0};
    const double fp8_frac{std::modf(fp8_v, &fp8_days)};
    if (fp8_frac == 0.0) {
      const auto o_date{date_from_serial(fp8_v, info.b_1904)};
      if (!o_date) {
        return CellValue{fp8_v};
      }
      return CellValue{*o_date};
    }
    std::uint64_t ku8_ms{static_cast<std::uint64_t>(
        fp8_frac * static_cast<double>(ku8_ms_per_day) + 0.5)};
    double fp8_date{fp8_days};
    if (ku8_ms >= ku8_ms_per_day) {
      fp8_date += 1.0;
      ku8_ms = 0;
    }
    const auto o_date{date_from_serial(fp8_date, info.b_1904)};
    if (!o_date) {
      return CellValue{fp8_v};
    }
    DateTimeVal out;
    out.date = *o_date;
    out.time = time_from_ms(ku8_ms);
    return CellValue{out};
  }
  if (fp8_v == std::trunc(fp8_v) && std::fabs(fp8_v) <= kfp8_exact_int) {
    return CellValue{static_cast<std::int64_t>(fp8_v)};
  }
  return CellValue{fp8_v};
}

auto is_date_format(std::string_view str_fmt) -> bool {
  bool b_quoted{false};
  bool b_escaped{false};
  bool b_bracket{false};
  for (const char ch : str_fmt) {
    if (b_escaped) {
      b_escaped = false;
      continue;
    }
    if (b_quoted) {
      if (ch == '"') {
        b_quoted = false;
      }
      continue;
    }
    switch (ch) {
      case '\\':
        b_escaped = true;
        break;
      case '"':
        b_quoted = true;
        break;
      case '[':
        b_bracket = true;
        break;
      case ']':
        b_bracket = false;
        break;
      default:
        if (!b_bracket) {
          switch (ch) {
            case 'd':
            case 'D':
            case 'y':
            case 'Y':
            case 'm':
            case 'M':
            case 'h':
            case 'H':
            case 's':
            case 'S':
              return true;
            default:
              break;
          }
        }
        break;
    }
  }
  return false;
}

auto is_duration_format(std::string_view str_fmt) -> bool {
  bool b_quoted{false};
  bool b_escaped{false};
  bool b_bracket{false};
  bool b_units{true};
  bool b_any{false};
  for (const char ch : str_fmt) {
    if (b_escaped) {
      b_escaped = false;
      continue;
    }
    if (b_quoted) {
      if (ch == '"') {
        b_quoted = false;
      }
      continue;
    }
    switch (ch) {
      case '\\':
        b_escaped = true;
        break;
      case '"':
        b_quoted = true;
        break;
      case '[':
        b_bracket = true;
        b_units = true;
        b_any = false;
        break;
      case ']':
        if (b_bracket && b_units && b_any) {
          return true;
        }
        b_bracket = false;
        break;
      default:
        if (b_bracket) {
          switch (ch) {
            case 'h':
            case 'H':
            case 'm':
            case 'M':
            case 's':
            case 'S':
              b_any = true;
              break;
            default:
              b_units = false;
              break;
          }
        }
        break;
    }
  }
  return false;
}

auto builtin_date_format(std::uint16_t u2_id) -> bool {
  return (u2_id >= 14 && u2_id <= 22) || (u2_id >= 27 && u2_id <= 36) ||
         (u2_id >= 45 && u2_id <= 47) || (u2_id >= 50 && u2_id <= 58);
}

}
