#pragma once

import std;

#include "core/error.hpp"

namespace cppxls::core {

enum class CryptKind : std::uint8_t {
  eNone,
  eXor,
  eRc4,
  eRc4CryptoApi,
};

struct CryptInfo {
  CryptKind e_kind{CryptKind::eNone};
  std::uint16_t u2_xor_verify{0};
  std::array<std::byte, 16> arr_salt{};
  std::array<std::byte, 16> arr_enc_verifier{};
  std::array<std::byte, 20> arr_enc_verifier_hash{};
  std::uint32_t u4_key_bits{128};
};

[[nodiscard]] auto parse_file_pass(std::span<const std::byte> sp_body)
    -> Result<CryptInfo>;

[[nodiscard]] auto verify_password(const CryptInfo& info,
                                   std::u16string_view str16_pw) -> bool;

[[nodiscard]] auto decrypt_workbook_stream(
    std::vector<std::byte>& vec_stream,
    std::optional<std::u16string_view> opt_pw) -> Result<void>;

[[nodiscard]] auto encrypt_workbook_stream(std::vector<std::byte>& vec_stream,
                                           std::u16string_view str16_pw)
    -> Result<void>;

[[nodiscard]] auto make_file_pass_record(std::u16string_view str16_pw)
    -> Result<std::vector<std::byte>>;

[[nodiscard]] auto rc4_block_key(std::span<const std::byte> sp_pw16,
                                 std::span<const std::byte> sp_salt,
                                 std::uint32_t u4_block)
    -> std::array<std::byte, 16>;

[[nodiscard]] auto xor_verify_word(std::u16string_view str16_pw)
    -> std::uint16_t;

}
