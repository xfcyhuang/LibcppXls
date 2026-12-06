module cppxls.core;

import std;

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

auto u1_put(OutBytes& ob, std::uint8_t u1_v) -> void {
  ob.vec.push_back(static_cast<std::byte>(u1_v));
}

auto u2_put(OutBytes& ob, std::uint16_t u2_v) -> void {
  bytes_put(ob, fn_store_le(u2_v));
}

auto u4_put(OutBytes& ob, std::uint32_t u4_v) -> void {
  bytes_put(ob, fn_store_le(u4_v));
}

auto u8_put(OutBytes& ob, std::uint64_t u8_v) -> void {
  bytes_put(ob, fn_store_le(u8_v));
}

auto f8_put(OutBytes& ob, double fp8_v) -> void {
  u8_put(ob, std::bit_cast<std::uint64_t>(fp8_v));
}

auto raw_put(OutBytes& ob, std::string_view str_v) -> void {
  for (const char ch : str_v) {
    ob.vec.push_back(static_cast<std::byte>(ch));
  }
}

auto u16s_put(OutBytes& ob, std::u16string_view str16_v) -> void {
  for (const char16_t ch : str16_v) {
    u2_put(ob, static_cast<std::uint16_t>(ch));
  }
}

auto bytes_put(OutBytes& ob, std::span<const std::byte> sp) -> void {
  ob.vec.insert(ob.vec.end(), sp.begin(), sp.end());
}

auto pad_to(OutBytes& ob, std::size_t st_len) -> void {
  while (ob.vec.size() < st_len) {
    ob.vec.push_back(static_cast<std::byte>(0));
  }
}

}
