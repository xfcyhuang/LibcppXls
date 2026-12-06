module;
#include <zlib.h>

module cppxls.xlsx;

import std;
import cppxls.core;

namespace cppxls::xlsx {

namespace {

constexpr std::uint32_t ku4_sig_local{0x04034B50};
constexpr std::uint32_t ku4_sig_central{0x02014B50};
constexpr std::uint32_t ku4_sig_eocd{0x06054B50};
constexpr std::size_t kSt_eocd_fixed{22};
constexpr std::size_t kSt_central_fixed{46};
constexpr std::size_t kSt_local_fixed{30};
constexpr std::size_t kSt_max_scan{65557};
constexpr std::size_t kSt_max_part{512u * 1024 * 1024};

[[nodiscard]] auto fn_u2(std::span<const std::byte> sp, std::size_t st_off)
    -> std::uint16_t {
  return core::u2_at(sp, st_off);
}

[[nodiscard]] auto fn_u4(std::span<const std::byte> sp, std::size_t st_off)
    -> std::uint32_t {
  return core::u4_at(sp, st_off);
}

[[nodiscard]] auto fn_find_eocd(std::span<const std::byte> sp)
    -> core::Result<std::size_t> {
  const std::size_t st_max{sp.size() < kSt_eocd_fixed
                                ? 0
                                : sp.size() - kSt_eocd_fixed + 1};
  const std::size_t st_min{sp.size() > kSt_max_scan ? sp.size() - kSt_max_scan
                                                    : 0};
  for (std::size_t st_pos{st_max}; st_pos-- > st_min;) {
    if (fn_u4(sp, st_pos) == ku4_sig_eocd) {
      return st_pos;
    }
  }
  return core::fail(core::ErrorCode::kParse, "zip: eocd not found");
}

[[nodiscard]] auto fn_check_crc(std::span<const std::byte> sp,
                                std::uint32_t u4_want)
    -> core::Result<void> {
  const std::uint32_t u4_got{crc32(
      crc32(0L, Z_NULL, 0),
      reinterpret_cast<const Bytef*>(sp.data()),
      static_cast<uInt>(sp.size()))};
  if (u4_got != u4_want) {
    return core::fail(core::ErrorCode::kParse, "zip: crc mismatch");
  }
  return {};
}

}

auto zip_open_owned(std::vector<std::byte> vec_data) -> core::Result<ZipFile> {
  if (vec_data.size() < kSt_eocd_fixed) {
    return core::fail(core::ErrorCode::kParse, "zip: truncated archive");
  }
  ZipFile zf;
  const std::span<const std::byte> sp{vec_data};
  const auto res_eocd{fn_find_eocd(sp)};
  if (!res_eocd) {
    return std::unexpected(res_eocd.error());
  }
  const std::size_t st_eocd{*res_eocd};
  const std::uint16_t u2_count{fn_u2(sp, st_eocd + 10)};
  const std::uint32_t u4_cd_off{fn_u4(sp, st_eocd + 16)};
  if (u2_count == 0xFFFF || u4_cd_off == 0xFFFFFFFF) {
    return core::fail(core::ErrorCode::kParse, "zip: zip64 unsupported");
  }
  std::size_t st_pos{u4_cd_off};
  zf.vec_entries.reserve(u2_count);
  for (std::uint16_t u2_i{0}; u2_i < u2_count; ++u2_i) {
    if (st_pos + kSt_central_fixed > sp.size() ||
        fn_u4(sp, st_pos) != ku4_sig_central) {
      return core::fail(core::ErrorCode::kParse, "zip: bad central directory");
    }
    const std::uint16_t u2_name_len{fn_u2(sp, st_pos + 28)};
    const std::uint16_t u2_extra_len{fn_u2(sp, st_pos + 30)};
    const std::uint16_t u2_comment_len{fn_u2(sp, st_pos + 32)};
    const std::size_t st_next{st_pos + kSt_central_fixed + u2_name_len +
                              u2_extra_len + u2_comment_len};
    if (st_next > sp.size()) {
      return core::fail(core::ErrorCode::kParse, "zip: entry overruns file");
    }
    ZipEntry entry;
    entry.e_method = static_cast<ZipMethod>(fn_u2(sp, st_pos + 10));
    entry.u4_crc = fn_u4(sp, st_pos + 16);
    entry.u4_size_comp = fn_u4(sp, st_pos + 20);
    entry.u4_size_uncomp = fn_u4(sp, st_pos + 24);
    entry.u4_local_off = fn_u4(sp, st_pos + 42);
    const std::span<const std::byte> ksp_name{
        sp.subspan(st_pos + kSt_central_fixed, u2_name_len)};
    entry.str_name.assign(reinterpret_cast<const char*>(ksp_name.data()),
                          u2_name_len);
    if (entry.u4_size_comp == 0xFFFFFFFF ||
        entry.u4_size_uncomp == 0xFFFFFFFF ||
        entry.u4_local_off == 0xFFFFFFFF) {
      return core::fail(core::ErrorCode::kParse, "zip: zip64 unsupported");
    }
    zf.vec_entries.push_back(std::move(entry));
    st_pos = st_next;
  }
  zf.vec_lower.reserve(zf.vec_entries.size());
  for (const ZipEntry& entry : zf.vec_entries) {
    std::string str_low;
    str_low.reserve(entry.str_name.size());
    for (const char ch : entry.str_name) {
      str_low.push_back(ch >= 'A' && ch <= 'Z'
                            ? static_cast<char>(ch - 'A' + 'a')
                            : ch);
    }
    zf.vec_lower.push_back(std::move(str_low));
  }
  zf.vec_data = std::move(vec_data);
  return zf;
}

auto zip_find(const ZipFile& zf, std::string_view str_name)
    -> const ZipEntry* {
  for (const ZipEntry& entry : zf.vec_entries) {
    if (entry.str_name == str_name) {
      return &entry;
    }
  }
  return nullptr;
}

auto zip_read(const ZipFile& zf, const ZipEntry& entry)
    -> core::Result<std::vector<std::byte>> {
  const std::span<const std::byte> sp{zf.vec_data};
  const std::size_t st_local{entry.u4_local_off};
  if (st_local + kSt_local_fixed > sp.size() ||
      fn_u4(sp, st_local) != ku4_sig_local) {
    return core::fail(core::ErrorCode::kParse, "zip: bad local header");
  }
  const std::uint16_t u2_name_len{fn_u2(sp, st_local + 26)};
  const std::uint16_t u2_extra_len{fn_u2(sp, st_local + 28)};
  const std::size_t st_data{st_local + kSt_local_fixed + u2_name_len +
                            u2_extra_len};
  if (st_data + entry.u4_size_comp > sp.size()) {
    return core::fail(core::ErrorCode::kParse, "zip: entry data truncated");
  }
  if (entry.u4_size_uncomp > kSt_max_part) {
    return core::fail(core::ErrorCode::kParse, "zip: part too large");
  }
  const std::span<const std::byte> sp_comp{
      sp.subspan(st_data, entry.u4_size_comp)};
  std::vector<std::byte> vec_out(entry.u4_size_uncomp);
  const std::span<const std::byte> sp_out{vec_out};
  if (entry.e_method == ZipMethod::kStore) {
    if (entry.u4_size_comp != entry.u4_size_uncomp) {
      return core::fail(core::ErrorCode::kParse,
                        "zip: stored size mismatch");
    }
    std::copy(sp_comp.begin(), sp_comp.end(), vec_out.begin());
  } else if (entry.e_method == ZipMethod::kDeflate) {
    z_stream stm{};
    stm.next_in = reinterpret_cast<Bytef*>(
        const_cast<std::byte*>(sp_comp.data()));
    stm.avail_in = static_cast<uInt>(sp_comp.size());
    stm.next_out = reinterpret_cast<Bytef*>(vec_out.data());
    stm.avail_out = static_cast<uInt>(vec_out.size());
    if (inflateInit2(&stm, -MAX_WBITS) != Z_OK) {
      return core::fail(core::ErrorCode::kParse, "zip: inflate init failed");
    }
    const int i_res{inflate(&stm, Z_FINISH)};
    const uLongf st_got{static_cast<uLongf>(vec_out.size() - stm.avail_out)};
    inflateEnd(&stm);
    if (i_res != Z_STREAM_END || st_got != vec_out.size()) {
      return core::fail(core::ErrorCode::kParse, "zip: inflate failed");
    }
  } else {
    return core::fail(core::ErrorCode::kParse, "zip: unsupported method");
  }
  if (const auto res_crc{fn_check_crc(sp_out, entry.u4_crc)}; !res_crc) {
    return std::unexpected(res_crc.error());
  }
  return vec_out;
}

auto zip_read_named(const ZipFile& zf, std::string_view str_name)
    -> core::Result<std::vector<std::byte>> {
  const ZipEntry* p_entry{zip_find(zf, str_name)};
  if (p_entry == nullptr) {
    return core::fail(core::ErrorCode::kStreamNotFound,
                      "zip: entry not found: " + std::string{str_name});
  }
  return zip_read(zf, *p_entry);
}

}
