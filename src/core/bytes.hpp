#pragma once

import std;

namespace cppxls::core {

[[nodiscard]] auto u1_at(std::span<const std::byte> sp,
                         std::size_t st_off) -> std::uint8_t;

[[nodiscard]] auto u2_at(std::span<const std::byte> sp,
                         std::size_t st_off) -> std::uint16_t;

[[nodiscard]] auto u4_at(std::span<const std::byte> sp,
                         std::size_t st_off) -> std::uint32_t;

[[nodiscard]] auto u8_at(std::span<const std::byte> sp,
                         std::size_t st_off) -> std::uint64_t;

[[nodiscard]] auto f8_at(std::span<const std::byte> sp,
                         std::size_t st_off) -> double;

struct OutBytes {
  std::vector<std::byte> vec;

  auto u1(std::uint8_t u1_v) -> OutBytes&;

  auto u2(std::uint16_t u2_v) -> OutBytes&;

  auto u4(std::uint32_t u4_v) -> OutBytes&;

  auto u8(std::uint64_t u8_v) -> OutBytes&;

  auto f8(double fp8_v) -> OutBytes&;

  auto raw(std::string_view str_v) -> OutBytes&;

  auto u16s(std::u16string_view str16_v) -> OutBytes&;

  auto bytes(std::span<const std::byte> sp) -> OutBytes&;

  auto pad_to(std::size_t st_len) -> OutBytes&;
};

}
