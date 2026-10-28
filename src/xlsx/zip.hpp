#pragma once

import std;

#include "core/error.hpp"

namespace cppxls::xlsx {

struct ZipEntry {
  std::string str_name;
  std::uint16_t u2_method{0};
  std::uint32_t u4_crc{0};
  std::uint32_t u4_size_comp{0};
  std::uint32_t u4_size_uncomp{0};
  std::uint32_t u4_local_off{0};
};

struct ZipFile {
  std::vector<std::byte> vec_data;
  std::vector<ZipEntry> vec_entries;
  std::vector<std::string> vec_lower;
};

[[nodiscard]] auto zip_open_owned(std::vector<std::byte> vec_data)
    -> core::Result<ZipFile>;

[[nodiscard]] auto zip_find(const ZipFile& zf, std::string_view str_name)
    -> const ZipEntry*;

[[nodiscard]] auto zip_read(const ZipFile& zf, const ZipEntry& entry)
    -> core::Result<std::vector<std::byte>>;

[[nodiscard]] auto zip_read_named(const ZipFile& zf, std::string_view str_name)
    -> core::Result<std::vector<std::byte>>;

}
