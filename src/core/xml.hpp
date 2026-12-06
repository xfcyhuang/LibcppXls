#pragma once

import std;

#include "core/error.hpp"

namespace cppxls::core {

enum class XmlKind : std::uint8_t {
  eNone,
  eElem,
  eEndElem,
  eText,
  eEnd,
};

struct XmlCursor {
  XmlCursor() = default;
  XmlCursor(const XmlCursor&) = delete;
  auto operator=(const XmlCursor&) -> XmlCursor& = delete;
  XmlCursor(XmlCursor&&) = default;
  auto operator=(XmlCursor&&) -> XmlCursor& = default;

  std::vector<std::byte> vec_data;
  std::string_view sp{};
  std::string_view str_name{};
  std::string_view str_value{};
  std::string str_text;
  std::vector<std::pair<std::string_view, std::string>> vec_attrs{};
  std::vector<std::string_view> vec_open{};
  std::vector<std::pair<std::string_view, int>> vec_ns{};
  std::size_t st_pos{0};
  int i_depth{0};
  int i_depth_event{0};
  bool b_bad{false};
  bool b_saw_root{false};
  bool b_root_closed{false};
  bool b_elem_empty{false};
};

[[nodiscard]] auto xml_open(std::span<const std::byte> sp_xml)
    -> Result<XmlCursor>;

[[nodiscard]] auto xml_next(XmlCursor& cur) -> Result<XmlKind>;

[[nodiscard]] auto xml_local_name(const XmlCursor& cur) -> std::string_view;

[[nodiscard]] auto xml_value(const XmlCursor& cur) -> std::string_view;

[[nodiscard]] auto xml_attr(const XmlCursor& cur, std::string_view str_name)
    -> std::optional<std::string>;

[[nodiscard]] auto xml_attr_view(const XmlCursor& cur,
                                 std::string_view str_name)
    -> std::optional<std::string_view>;

inline constexpr int kiXmlDepthMax{256};

[[nodiscard]] auto xml_depth(const XmlCursor& cur) -> int;

[[nodiscard]] auto xml_empty(const XmlCursor& cur) -> bool;

[[nodiscard]] auto xml_had_error(const XmlCursor& cur) -> bool;

[[nodiscard]] auto xml_char_ok(std::uint32_t u4_cp) -> bool;

struct XmlPick3 {
  std::optional<std::string_view> opt_a{};
  std::optional<std::string_view> opt_b{};
  std::optional<std::string_view> opt_c{};
};

[[nodiscard]] auto xml_attr_pick3(const XmlCursor& cur, std::string_view str_a,
                                  std::string_view str_b,
                                  std::string_view str_c) -> XmlPick3;

}
