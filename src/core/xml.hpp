#pragma once

import std;

#include "core/error.hpp"
#include "core/xmllib.hpp"

namespace cppxls::core {

enum class XmlKind : std::uint8_t {
  eNone,
  eElem,
  eEndElem,
  eText,
  eEnd,
};

struct XmlCursor {
  std::vector<std::byte> vec_data;
  std::unique_ptr<void, void (*)(void*)> up_r{nullptr, xmlc::reader_free};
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

[[nodiscard]] auto xml_depth(const XmlCursor& cur) -> int;

[[nodiscard]] auto xml_empty(const XmlCursor& cur) -> bool;

[[nodiscard]] auto xml_had_error(const XmlCursor& cur) -> bool;

struct XmlPick3 {
  std::optional<std::string_view> opt_a{};
  std::optional<std::string_view> opt_b{};
  std::optional<std::string_view> opt_c{};
};

[[nodiscard]] auto xml_attr_pick3(const XmlCursor& cur, std::string_view str_a,
                                  std::string_view str_b,
                                  std::string_view str_c) -> XmlPick3;

}
