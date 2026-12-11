module cppxls.core;

import std;

namespace cppxls::core {

namespace {

template <typename T>
[[nodiscard]] auto fn_load_le(std::span<const std::byte> sp_source) -> T {
  std::array<std::byte, sizeof(T)> arr_bytes{};
  std::ranges::copy(sp_source, arr_bytes.begin());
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

auto u1_at(std::span<const std::byte> sp_source, std::size_t st_off)
    -> std::uint8_t {
  return static_cast<std::uint8_t>(sp_source[st_off]);
}

auto u2_at(std::span<const std::byte> sp_source, std::size_t st_off)
    -> std::uint16_t {
  return fn_load_le<std::uint16_t>(
      sp_source.subspan(st_off, sizeof(std::uint16_t)));
}

auto u4_at(std::span<const std::byte> sp_source, std::size_t st_off)
    -> std::uint32_t {
  return fn_load_le<std::uint32_t>(
      sp_source.subspan(st_off, sizeof(std::uint32_t)));
}

auto u8_at(std::span<const std::byte> sp_source, std::size_t st_off)
    -> std::uint64_t {
  return fn_load_le<std::uint64_t>(
      sp_source.subspan(st_off, sizeof(std::uint64_t)));
}

auto f8_at(std::span<const std::byte> sp_source, std::size_t st_off) -> double {
  return std::bit_cast<double>(u8_at(sp_source, st_off));
}

auto u1_put(OutBytes& ob_target, std::uint8_t u1_v) -> void {
  ob_target.vec_bytes.push_back(static_cast<std::byte>(u1_v));
}

auto u2_put(OutBytes& ob_target, std::uint16_t u2_v) -> void {
  for (const std::byte byte_out : fn_store_le(u2_v)) {
    ob_target.vec_bytes.push_back(byte_out);
  }
}

auto u4_put(OutBytes& ob_target, std::uint32_t u4_v) -> void {
  for (const std::byte byte_out : fn_store_le(u4_v)) {
    ob_target.vec_bytes.push_back(byte_out);
  }
}

auto u8_put(OutBytes& ob_target, std::uint64_t u8_v) -> void {
  for (const std::byte byte_out : fn_store_le(u8_v)) {
    ob_target.vec_bytes.push_back(byte_out);
  }
}

auto f8_put(OutBytes& ob_target, double fp8_v) -> void {
  u8_put(ob_target, std::bit_cast<std::uint64_t>(fp8_v));
}

auto raw_put(OutBytes& ob_target, std::string_view str_v) -> void {
  for (const char ch_in : str_v) {
    ob_target.vec_bytes.push_back(static_cast<std::byte>(ch_in));
  }
}

auto u16s_put(OutBytes& ob_target, std::u16string_view str16_v) -> void {
  for (const char16_t ch_in : str16_v) {
    u2_put(ob_target, static_cast<std::uint16_t>(ch_in));
  }
}

auto bytes_put(OutBytes& ob_target, std::span<const std::byte> sp_source)
    -> void {
  ob_target.vec_bytes.insert(ob_target.vec_bytes.end(), sp_source.begin(),
                             sp_source.end());
}

auto pad_to(OutBytes& ob_target, std::size_t st_len) -> void {
  while (ob_target.vec_bytes.size() < st_len) {
    ob_target.vec_bytes.push_back(static_cast<std::byte>(0));
  }
}

}
