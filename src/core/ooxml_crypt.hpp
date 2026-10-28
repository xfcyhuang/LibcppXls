#pragma once

import std;

#include "core/error.hpp"

namespace cppxls::core {

enum class OoxmlCryptKind : std::uint8_t {
  eNone,
  eAgile,
  eStandard,
};

[[nodiscard]] auto ooxml_decrypt(std::span<const std::byte> sp_info,
                                 std::span<const std::byte> sp_pkg,
                                 std::string_view str_password)
    -> Result<std::vector<std::byte>>;

[[nodiscard]] auto ooxml_probe_kind(std::span<const std::byte> sp_info)
    -> Result<OoxmlCryptKind>;

[[nodiscard]] auto ooxml_agile_key(std::span<const std::byte> sp_pw_salt,
                                   std::string_view str_hash_name,
                                   std::uint32_t u4_spin, std::uint32_t u4_keybits,
                                   std::span<const std::byte> sp_enc_key_value,
                                   std::string_view str_password)
    -> Result<std::vector<std::byte>>;

[[nodiscard]] auto ooxml_standard_key(std::span<const std::byte> sp_salt,
                                      std::uint32_t u4_keybits,
                                      std::string_view str_password)
    -> Result<std::vector<std::byte>>;

}
