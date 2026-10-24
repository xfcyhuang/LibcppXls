import std;

#include "core/bytes.hpp"
#include "core/text.hpp"
#include "writer/cfb.hpp"

namespace cppxls::writer {

namespace {

using core::OutBytes;

constexpr std::size_t kStSector = 512;
constexpr std::size_t kStMini = 64;
constexpr std::size_t kStDirEntry = 128;
constexpr std::uint32_t ku4End = 0xFFFFFFFE;
constexpr std::uint32_t ku4Free = 0xFFFFFFFF;
constexpr std::uint32_t ku4Fat = 0xFFFFFFFD;
constexpr std::uint32_t ku4Dif = 0xFFFFFFFC;
constexpr std::uint64_t ku8Cutoff = 4096;
constexpr std::size_t kst_fat_per_sector = kStSector / 4;
constexpr std::size_t kst_difat_in_header = 109;
constexpr std::size_t kst_difat_per_sector = kStSector / 4 - 1;
constexpr std::size_t kst_dir_name_area = 64;
constexpr std::size_t kst_dir_start_field = 116;
constexpr std::size_t kst_name_units_max = 31;

auto dir_entry(std::u16string_view str16_name, std::uint8_t u1_type,
               std::uint32_t u4_child, std::uint32_t u4_start,
               std::uint64_t u8_size) -> std::vector<std::byte> {
  OutBytes ent;
  for (const char16_t ch : str16_name) {
    ent.u2(static_cast<std::uint16_t>(ch));
  }
  ent.u2(0);
  ent.vec.resize(kst_dir_name_area);
  ent.u2(static_cast<std::uint16_t>((str16_name.size() + 1) * 2))
      .u1(u1_type)
      .u1(1)
      .u4(ku4Free)
      .u4(ku4Free)
      .u4(u4_child);
  ent.vec.resize(kst_dir_start_field);
  ent.u4(u4_start).u8(u8_size);
  ent.vec.resize(kStDirEntry);
  return std::move(ent.vec);
}

auto chain_into(std::vector<std::uint32_t>& vec_fat, std::uint32_t u4_first,
                std::size_t kst_count) -> void {
  for (std::size_t st_i{0}; st_i < kst_count; ++st_i) {
    vec_fat[u4_first + static_cast<std::uint32_t>(st_i)] =
        st_i + 1 < kst_count
            ? u4_first + static_cast<std::uint32_t>(st_i + 1)
            : ku4End;
  }
}

}

auto build_cfb(std::string_view str_stream_name,
               std::vector<std::byte> vec_stream)
    -> core::Result<std::vector<std::byte>> {
  const std::u16string str16_name{core::encode_utf16(str_stream_name)};
  if (str16_name.empty() || str16_name.size() > kst_name_units_max) {
    return core::fail(core::ErrorCode::kInvalid,
                      "stream name length out of range");
  }
  const std::size_t kst_stream{vec_stream.size()};
  const bool b_mini{kst_stream < ku8Cutoff};
  const std::size_t kst_mini_units{
      b_mini ? std::max<std::size_t>(1, (kst_stream + kStMini - 1) / kStMini)
             : 0};
  const std::size_t kst_mini_bytes{kst_mini_units * kStMini};
  const std::size_t kst_store{
      b_mini ? (kst_mini_bytes + kStSector - 1) / kStSector
             : (kst_stream + kStSector - 1) / kStSector};
  const std::size_t kst_mini{
      b_mini ? kst_store * (kStSector / kStMini) : 0};

  const std::size_t kst_dir{1};
  std::size_t kst_minifat{0};
  if (b_mini) {
    kst_minifat = (kst_mini * 4 + kStSector - 1) / kStSector;
  }

  std::size_t kst_fat{1};
  std::size_t kst_difat{0};
  while (true) {
    const std::size_t kst_total{
        kst_dir + kst_minifat + kst_store + kst_difat + kst_fat};
    const std::size_t kst_need_fat{
        (kst_total + kst_fat_per_sector - 1) / kst_fat_per_sector};
    const std::size_t kst_need_difat{
        kst_need_fat > kst_difat_in_header
            ? (kst_need_fat - kst_difat_in_header + kst_difat_per_sector - 1) /
                  kst_difat_per_sector
            : 0};
    if (kst_need_fat == kst_fat && kst_need_difat == kst_difat) {
      break;
    }
    kst_fat = kst_need_fat;
    kst_difat = kst_need_difat;
  }

  const std::uint32_t ku4_dir_start{0};
  const std::uint32_t ku4_minifat_start{static_cast<std::uint32_t>(kst_dir)};
  const std::uint32_t ku4_store_start{
      static_cast<std::uint32_t>(kst_dir + kst_minifat)};
  const std::uint32_t ku4_difat_start{
      static_cast<std::uint32_t>(kst_dir + kst_minifat + kst_store)};
  const std::uint32_t ku4_fat_start{static_cast<std::uint32_t>(
      kst_dir + kst_minifat + kst_store + kst_difat)};

  std::vector<std::uint32_t> vec_fat(kst_fat * kst_fat_per_sector, ku4Free);
  chain_into(vec_fat, ku4_dir_start, kst_dir);
  if (kst_minifat > 0) {
    chain_into(vec_fat, ku4_minifat_start, kst_minifat);
  }
  if (kst_store > 0) {
    chain_into(vec_fat, ku4_store_start, kst_store);
  }
  for (std::size_t st_i{0}; st_i < kst_difat; ++st_i) {
    vec_fat[ku4_difat_start + static_cast<std::uint32_t>(st_i)] = ku4Dif;
  }
  for (std::size_t st_i{0}; st_i < kst_fat; ++st_i) {
    vec_fat[ku4_fat_start + static_cast<std::uint32_t>(st_i)] = ku4Fat;
  }

  OutBytes dir;
  dir.bytes(dir_entry(u"Root Entry", 5, 1,
                      b_mini ? ku4_store_start : ku4End,
                      b_mini ? kst_store * kStSector : 0));
  dir.bytes(dir_entry(str16_name, 2, ku4Free,
                      b_mini ? 0U : ku4_store_start, kst_stream));
  dir.pad_to(kst_dir * kStSector);

  std::vector<std::byte> vec_minifat;
  if (kst_minifat > 0) {
    OutBytes mini;
    for (std::size_t st_i{0}; st_i < kst_mini; ++st_i) {
      mini.u4(st_i + 1 < kst_mini ? static_cast<std::uint32_t>(st_i + 1)
                                  : ku4End);
    }
    mini.pad_to(kst_minifat * kStSector);
    vec_minifat = std::move(mini.vec);
  }

  OutBytes head;
  const std::array<std::uint8_t, 8> karr_sig{0xD0, 0xCF, 0x11, 0xE0,
                                             0xA1, 0xB1, 0x1A, 0xE1};
  for (const std::uint8_t u1_b : karr_sig) {
    head.u1(u1_b);
  }
  head.vec.resize(24);
  head.u2(0x003E).u2(0x0003).u1(0xFE).u1(0xFF).u2(9).u2(6);
  head.vec.resize(44);
  head.u4(static_cast<std::uint32_t>(kst_fat)).u4(ku4_dir_start);
  head.u4(0).u4(4096);
  head.u4(kst_minifat > 0 ? ku4_minifat_start : ku4End)
      .u4(static_cast<std::uint32_t>(kst_minifat));
  head.vec.resize(68);
  head.u4(kst_difat > 0 ? ku4_difat_start : ku4End);
  head.u4(static_cast<std::uint32_t>(kst_difat));
  const std::size_t kst_head_difat{std::min(kst_fat, kst_difat_in_header)};
  for (std::size_t st_i{0}; st_i < kst_difat_in_header; ++st_i) {
    head.u4(st_i < kst_head_difat
                ? ku4_fat_start + static_cast<std::uint32_t>(st_i)
                : ku4Free);
  }
  head.pad_to(kStSector);

  std::vector<std::byte> vec_difat;
  if (kst_difat > 0) {
    OutBytes dif;
    for (std::size_t st_i{0}; st_i < kst_difat; ++st_i) {
      const std::size_t kst_first{
          kst_difat_in_header + st_i * kst_difat_per_sector};
      const std::size_t kst_take{
          std::min(kst_fat - kst_first, kst_difat_per_sector)};
      for (std::size_t st_j{0}; st_j < kst_difat_per_sector; ++st_j) {
        dif.u4(st_j < kst_take
                   ? ku4_fat_start +
                         static_cast<std::uint32_t>(kst_first + st_j)
                   : ku4Free);
      }
      dif.u4(st_i + 1 < kst_difat
                 ? ku4_difat_start + static_cast<std::uint32_t>(st_i + 1)
                 : ku4End);
    }
    vec_difat = std::move(dif.vec);
  }

  OutBytes fat_bytes;
  for (const std::uint32_t u4_entry : vec_fat) {
    fat_bytes.u4(u4_entry);
  }

  const std::size_t kst_total{
      512 * (1 + kst_dir + kst_minifat + kst_store + kst_difat + kst_fat)};
  OutBytes out;
  out.vec.reserve(kst_total);
  out.bytes(head.vec)
      .bytes(dir.vec)
      .bytes(vec_minifat);
  const std::size_t kst_store_base{out.vec.size()};
  out.bytes(vec_stream);
  if (b_mini) {
    out.pad_to(kst_store_base + kst_mini_bytes);
  }
  out.pad_to(kst_store_base + kst_store * kStSector);
  out.bytes(vec_difat)
      .bytes(fat_bytes.vec);
  return std::move(out.vec);
}

}
