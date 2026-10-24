import std;

#include "core/bytes.hpp"

namespace cppxls::core {

auto u1_at(std::span<const std::byte> sp, std::size_t st_off)
    -> std::uint8_t {
  return static_cast<std::uint8_t>(sp[st_off]);
}

auto u2_at(std::span<const std::byte> sp, std::size_t st_off)
    -> std::uint16_t {
  return static_cast<std::uint16_t>(
      static_cast<std::uint16_t>(u1_at(sp, st_off)) |
      (static_cast<std::uint16_t>(u1_at(sp, st_off + 1)) << 8));
}

auto u4_at(std::span<const std::byte> sp, std::size_t st_off)
    -> std::uint32_t {
  return static_cast<std::uint32_t>(u2_at(sp, st_off)) |
         (static_cast<std::uint32_t>(u2_at(sp, st_off + 2)) << 16);
}

auto u8_at(std::span<const std::byte> sp, std::size_t st_off)
    -> std::uint64_t {
  return static_cast<std::uint64_t>(u4_at(sp, st_off)) |
         (static_cast<std::uint64_t>(u4_at(sp, st_off + 4)) << 32);
}

auto f8_at(std::span<const std::byte> sp, std::size_t st_off) -> double {
  std::uint64_t u8_bits{0};
  for (std::size_t st_i{0}; st_i < 8; ++st_i) {
    u8_bits |= static_cast<std::uint64_t>(u1_at(sp, st_off + st_i))
               << (8 * st_i);
  }
  return std::bit_cast<double>(u8_bits);
}

auto OutBytes::u1(std::uint8_t u1_v) -> OutBytes& {
  vec.push_back(static_cast<std::byte>(u1_v));
  return *this;
}

auto OutBytes::u2(std::uint16_t u2_v) -> OutBytes& {
  return u1(static_cast<std::uint8_t>(u2_v))
      .u1(static_cast<std::uint8_t>(u2_v >> 8));
}

auto OutBytes::u4(std::uint32_t u4_v) -> OutBytes& {
  return u2(static_cast<std::uint16_t>(u4_v))
      .u2(static_cast<std::uint16_t>(u4_v >> 16));
}

auto OutBytes::u8(std::uint64_t u8_v) -> OutBytes& {
  return u4(static_cast<std::uint32_t>(u8_v))
      .u4(static_cast<std::uint32_t>(u8_v >> 32));
}

auto OutBytes::f8(double fp8_v) -> OutBytes& {
  return u8(std::bit_cast<std::uint64_t>(fp8_v));
}

auto OutBytes::raw(std::string_view str_v) -> OutBytes& {
  for (const char ch : str_v) {
    vec.push_back(static_cast<std::byte>(ch));
  }
  return *this;
}

auto OutBytes::u16s(std::u16string_view str16_v) -> OutBytes& {
  for (const char16_t ch : str16_v) {
    u2(static_cast<std::uint16_t>(ch));
  }
  return *this;
}

auto OutBytes::bytes(std::span<const std::byte> sp) -> OutBytes& {
  vec.insert(vec.end(), sp.begin(), sp.end());
  return *this;
}

auto OutBytes::pad_to(std::size_t st_len) -> OutBytes& {
  while (vec.size() < st_len) {
    vec.push_back(static_cast<std::byte>(0));
  }
  return *this;
}

}
