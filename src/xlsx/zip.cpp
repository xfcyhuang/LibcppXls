module;
#include <zlib.h>

module cppxls.xlsx;

import std;
import cppxls.core;

namespace cppxls::xlsx {

namespace {

constexpr std::uint32_t kU4SigLocal{0x04034B50};
constexpr std::uint32_t kU4SigCentral{0x02014B50};
constexpr std::uint32_t kU4SigEocd{0x06054B50};
constexpr std::size_t kStEocdFixed{22};
constexpr std::size_t kStCentralFixed{46};
constexpr std::size_t kStLocalFixed{30};
constexpr std::size_t kStMaxScan{65557};
constexpr std::size_t kStMaxPart{512u * 1024 * 1024};

[[nodiscard]] auto fn_find_eocd(std::span<const std::byte> sp_pkg)
    -> core::Result<std::size_t> {
  const std::size_t st_max{
      sp_pkg.size() < kStEocdFixed ? 0 : sp_pkg.size() - kStEocdFixed + 1};
  const std::size_t st_min{
      sp_pkg.size() > kStMaxScan ? sp_pkg.size() - kStMaxScan : 0};
  for (std::size_t st_pos{st_max}; st_pos-- > st_min;) {
    if (core::u4_at(sp_pkg, st_pos) == kU4SigEocd) {
      return st_pos;
    }
  }
  return core::fail(core::ErrorCode::kParse, "zip: eocd not found");
}

[[nodiscard]] auto fn_check_crc(std::span<const std::byte> sp_pkg,
                                std::uint32_t u4_want)
    -> core::Result<void> {
  const std::uint32_t u4_got{crc32(
      crc32(0L, Z_NULL, 0),
      reinterpret_cast<const Bytef*>(sp_pkg.data()),
      static_cast<uInt>(sp_pkg.size()))};
  if (u4_got != u4_want) {
    return core::fail(core::ErrorCode::kParse, "zip: crc mismatch");
  }
  return {};
}

}

auto zip_open_owned(std::vector<std::byte> vec_data) -> core::Result<ZipFile> {
  if (vec_data.size() < kStEocdFixed) {
    return core::fail(core::ErrorCode::kParse, "zip: truncated archive");
  }
  ZipFile zf_out{};
  const std::span<const std::byte> sp_pkg{vec_data};
  const auto res_eocd{fn_find_eocd(sp_pkg)};
  if (!res_eocd) {
    return std::unexpected(res_eocd.error());
  }
  const std::size_t st_eocd{*res_eocd};
  const std::uint16_t u2_count{core::u2_at(sp_pkg, st_eocd + 10)};
  const std::uint32_t u4_cd_off{core::u4_at(sp_pkg, st_eocd + 16)};
  if (u2_count == 0xFFFF || u4_cd_off == 0xFFFFFFFF) {
    return core::fail(core::ErrorCode::kParse, "zip: zip64 unsupported");
  }
  std::size_t st_pos{u4_cd_off};
  zf_out.vec_entries.reserve(u2_count);
  for (std::uint16_t u2_i{0}; u2_i < u2_count; ++u2_i) {
    if (st_pos + kStCentralFixed > sp_pkg.size() ||
        core::u4_at(sp_pkg, st_pos) != kU4SigCentral) {
      return core::fail(core::ErrorCode::kParse, "zip: bad central directory");
    }
    const std::uint16_t u2_name_len{core::u2_at(sp_pkg, st_pos + 28)};
    const std::uint16_t u2_extra_len{core::u2_at(sp_pkg, st_pos + 30)};
    const std::uint16_t u2_comment_len{core::u2_at(sp_pkg, st_pos + 32)};
    const std::size_t st_next{st_pos + kStCentralFixed + u2_name_len +
                              u2_extra_len + u2_comment_len};
    if (st_next > sp_pkg.size()) {
      return core::fail(core::ErrorCode::kParse, "zip: entry overruns file");
    }
    ZipEntry entry_out{};
    entry_out.e_method =
        static_cast<ZipMethod>(core::u2_at(sp_pkg, st_pos + 10));
    entry_out.u4_crc = core::u4_at(sp_pkg, st_pos + 16);
    entry_out.u4_size_comp = core::u4_at(sp_pkg, st_pos + 20);
    entry_out.u4_size_uncomp = core::u4_at(sp_pkg, st_pos + 24);
    entry_out.u4_local_off = core::u4_at(sp_pkg, st_pos + 42);
    const std::span<const std::byte> sp_name{
        sp_pkg.subspan(st_pos + kStCentralFixed, u2_name_len)};
    entry_out.str_name.assign(reinterpret_cast<const char*>(sp_name.data()),
                              u2_name_len);
    if (entry_out.u4_size_comp == 0xFFFFFFFF ||
        entry_out.u4_size_uncomp == 0xFFFFFFFF ||
        entry_out.u4_local_off == 0xFFFFFFFF) {
      return core::fail(core::ErrorCode::kParse, "zip: zip64 unsupported");
    }
    zf_out.vec_entries.push_back(std::move(entry_out));
    st_pos = st_next;
  }
  zf_out.vec_lower.reserve(zf_out.vec_entries.size());
  for (const ZipEntry& entry_cur : zf_out.vec_entries) {
    std::string str_low{};
    str_low.reserve(entry_cur.str_name.size());
    for (const char ch_in : entry_cur.str_name) {
      str_low.push_back(ch_in >= 'A' && ch_in <= 'Z'
                            ? static_cast<char>(ch_in - 'A' + 'a')
                            : ch_in);
    }
    zf_out.vec_lower.push_back(std::move(str_low));
  }
  zf_out.vec_data = std::move(vec_data);
  return zf_out;
}

auto zip_find(const ZipFile& zf_source, std::string_view str_name)
    -> const ZipEntry* {
  for (const ZipEntry& entry_cur : zf_source.vec_entries) {
    if (entry_cur.str_name == str_name) {
      return &entry_cur;
    }
  }
  return nullptr;
}

auto zip_read(const ZipFile& zf_source, const ZipEntry& entry_source)
    -> core::Result<std::vector<std::byte>> {
  const std::span<const std::byte> sp_pkg{zf_source.vec_data};
  const std::size_t st_local{entry_source.u4_local_off};
  if (st_local + kStLocalFixed > sp_pkg.size() ||
      core::u4_at(sp_pkg, st_local) != kU4SigLocal) {
    return core::fail(core::ErrorCode::kParse, "zip: bad local header");
  }
  const std::uint16_t u2_name_len{core::u2_at(sp_pkg, st_local + 26)};
  const std::uint16_t u2_extra_len{core::u2_at(sp_pkg, st_local + 28)};
  const std::size_t st_data{st_local + kStLocalFixed + u2_name_len +
                            u2_extra_len};
  if (st_data + entry_source.u4_size_comp > sp_pkg.size()) {
    return core::fail(core::ErrorCode::kParse, "zip: entry data truncated");
  }
  if (entry_source.u4_size_uncomp > kStMaxPart) {
    return core::fail(core::ErrorCode::kParse, "zip: part too large");
  }
  const std::span<const std::byte> sp_comp{
      sp_pkg.subspan(st_data, entry_source.u4_size_comp)};
  std::vector<std::byte> vec_out(entry_source.u4_size_uncomp);
  const std::span<const std::byte> sp_out{vec_out};
  if (entry_source.e_method == ZipMethod::kStore) {
    if (entry_source.u4_size_comp != entry_source.u4_size_uncomp) {
      return core::fail(core::ErrorCode::kParse,
                        "zip: stored size mismatch");
    }
    std::copy(sp_comp.begin(), sp_comp.end(), vec_out.begin());
  } else if (entry_source.e_method == ZipMethod::kDeflate) {
    z_stream stm_inflate{};
    stm_inflate.next_in =
        reinterpret_cast<Bytef*>(const_cast<std::byte*>(sp_comp.data()));
    stm_inflate.avail_in = static_cast<uInt>(sp_comp.size());
    stm_inflate.next_out = reinterpret_cast<Bytef*>(vec_out.data());
    stm_inflate.avail_out = static_cast<uInt>(vec_out.size());
    if (inflateInit2(&stm_inflate, -MAX_WBITS) != Z_OK) {
      return core::fail(core::ErrorCode::kParse, "zip: inflate init failed");
    }
    const int i4_res{inflate(&stm_inflate, Z_FINISH)};
    const uLongf u8_got{
        static_cast<uLongf>(vec_out.size() - stm_inflate.avail_out)};
    inflateEnd(&stm_inflate);
    if (i4_res != Z_STREAM_END || u8_got != vec_out.size()) {
      return core::fail(core::ErrorCode::kParse, "zip: inflate failed");
    }
  } else {
    return core::fail(core::ErrorCode::kParse, "zip: unsupported method");
  }
  if (const auto res_crc{fn_check_crc(sp_out, entry_source.u4_crc)}; !res_crc) {
    return std::unexpected(res_crc.error());
  }
  return vec_out;
}

auto zip_read_named(const ZipFile& zf_source, std::string_view str_name)
    -> core::Result<std::vector<std::byte>> {
  const ZipEntry* p_entry{zip_find(zf_source, str_name)};
  if (p_entry == nullptr) {
    return core::fail(core::ErrorCode::kStreamNotFound,
                      "zip: entry not found: " + std::string{str_name});
  }
  return zip_read(zf_source, *p_entry);
}

}
