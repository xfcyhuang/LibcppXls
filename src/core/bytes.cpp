import std;

#include "core/bytes.hpp"

namespace cppxls::core {

namespace {

template <typename T>
[[nodiscard]] auto fn_load_le(std::span<const std::byte> sp) -> T {
  std::array<std::byte, sizeof(T)> arr_bytes{};
  std::ranges::copy(sp, arr_bytes.begin());
  T t_v{std::bit_cast<T>(arr_bytes)};
  if constexpr (std::endian::native != std::endian::little) {
    t_v = std::byteswap(t_v);
  }
  return t_v;
}

template <typename T>
[[nodiscard]] auto fn_store_le(T t_v) -> std::array<std::byte, sizeof(T)> {
  if constexpr (std::endian::native != std::endian::little) {
    t_v = std::byteswap(t_v);
  }
  return std::bit_cast<std::array<std::byte, sizeof(T)>>(t_v);
}

}

auto u1_at(std::span<const std::byte> sp, std::size_t st_off)
    -> std::uint8_t {
  return static_cast<std::uint8_t>(sp[st_off]);
}

auto u2_at(std::span<const std::byte> sp, std::size_t st_off)
    -> std::uint16_t {
  return fn_load_le<std::uint16_t>(sp.subspan(st_off, sizeof(std::uint16_t)));
}

auto u4_at(std::span<const std::byte> sp, std::size_t st_off)
    -> std::uint32_t {
  return fn_load_le<std::uint32_t>(sp.subspan(st_off, sizeof(std::uint32_t)));
}

auto u8_at(std::span<const std::byte> sp, std::size_t st_off)
    -> std::uint64_t {
  return fn_load_le<std::uint64_t>(sp.subspan(st_off, sizeof(std::uint64_t)));
}

auto f8_at(std::span<const std::byte> sp, std::size_t st_off) -> double {
  return std::bit_cast<double>(u8_at(sp, st_off));
}

auto OutBytes::u1(std::uint8_t u1_v) -> OutBytes& {
  vec.push_back(static_cast<std::byte>(u1_v));
  return *this;
}

auto OutBytes::u2(std::uint16_t u2_v) -> OutBytes& {
  return bytes(fn_store_le(u2_v));
}

auto OutBytes::u4(std::uint32_t u4_v) -> OutBytes& {
  return bytes(fn_store_le(u4_v));
}

auto OutBytes::u8(std::uint64_t u8_v) -> OutBytes& {
  return bytes(fn_store_le(u8_v));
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
