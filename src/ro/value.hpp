#pragma once

import std;

namespace cppxls::ro {

struct DateVal {
  std::uint16_t u2_year{0};
  std::uint8_t u1_month{0};
  std::uint8_t u1_day{0};

  [[nodiscard]] friend auto operator==(const DateVal&,
                                       const DateVal&) -> bool = default;
};

struct TimeVal {
  std::uint8_t u1_hour{0};
  std::uint8_t u1_minute{0};
  std::uint8_t u1_second{0};
  std::uint32_t u4_ms{0};

  [[nodiscard]] friend auto operator==(const TimeVal&,
                                       const TimeVal&) -> bool = default;
};

struct DateTimeVal {
  DateVal date{};
  TimeVal time{};

  [[nodiscard]] friend auto operator==(const DateTimeVal&,
                                       const DateTimeVal&) -> bool = default;
};

struct DurationVal {
  bool b_neg{false};
  std::uint32_t u4_days{0};
  std::uint8_t u1_hour{0};
  std::uint8_t u1_minute{0};
  std::uint8_t u1_second{0};
  std::uint32_t u4_ms{0};

  [[nodiscard]] friend auto operator==(const DurationVal&,
                                       const DurationVal&) -> bool = default;
};

enum class CellErr : std::uint8_t {
  eNull,
  eDiv0,
  eValue,
  eRef,
  eName,
  eNum,
  eNa,
  eGettingData,
};

enum class NumKind : std::uint8_t {
  eNumber,
  eDate,
  eDuration,
};

struct NumInfo {
  NumKind e_kind{NumKind::eNumber};
  bool b_1904{false};
};

using CellValue = std::variant<std::monostate, bool, std::int64_t, double,
                               std::string, DateVal, TimeVal, DateTimeVal,
                               DurationVal, CellErr>;

[[nodiscard]] auto err_text(CellErr e_err) -> std::string_view;

[[nodiscard]] auto err_from_code(std::uint8_t u1_code) -> CellErr;

[[nodiscard]] auto err_from_text(std::string_view str_err)
    -> std::optional<CellErr>;

[[nodiscard]] auto date_from_serial(double fp8_serial, bool b_1904)
    -> std::optional<DateVal>;

[[nodiscard]] auto time_from_fraction(double fp8_frac) -> TimeVal;

[[nodiscard]] auto number_value(double fp8_v, const NumInfo& info)
    -> CellValue;

[[nodiscard]] auto is_date_format(std::string_view str_fmt) -> bool;

[[nodiscard]] auto is_duration_format(std::string_view str_fmt) -> bool;

[[nodiscard]] auto builtin_date_format(std::uint16_t u2_id) -> bool;

}
