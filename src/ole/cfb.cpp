module cppxls.ole;

import std;
import cppxls.core;

namespace cppxls::ole {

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

auto dir_entry(std::u16string_view str16_name, OleEntryKind e_type,
               std::uint32_t u4_child, std::uint32_t u4_start,
               std::uint64_t u8_size) -> std::vector<std::byte> {
  OutBytes ent;
  for (const char16_t ch : str16_name) {
    core::u2_put(ent, static_cast<std::uint16_t>(ch));
  }
  core::u2_put(ent, 0);
  ent.vec.resize(kst_dir_name_area);
  core::u2_put(ent, static_cast<std::uint16_t>((str16_name.size() + 1) * 2));
  core::u1_put(ent, static_cast<std::uint8_t>(e_type));
  core::u1_put(ent, 1);
  core::u4_put(ent, ku4Free);
  core::u4_put(ent, ku4Free);
  core::u4_put(ent, u4_child);
  ent.vec.resize(kst_dir_start_field);
  core::u4_put(ent, u4_start);
  core::u8_put(ent, u8_size);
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

struct CfbLayout {
  std::size_t st_stream{0};
  bool b_mini{false};
  std::size_t st_mini_units{0};
  std::size_t st_mini_bytes{0};
  std::size_t st_store{0};
  std::size_t st_mini{0};
  std::size_t st_dir{0};
  std::size_t st_minifat{0};
  std::size_t st_fat{0};
  std::size_t st_difat{0};
  std::uint32_t u4_dir_start{0};
  std::uint32_t u4_minifat_start{0};
  std::uint32_t u4_store_start{0};
  std::uint32_t u4_difat_start{0};
  std::uint32_t u4_fat_start{0};
};

auto fn_cfb_layout(std::size_t st_stream) -> CfbLayout {
  const bool b_mini{st_stream < ku8Cutoff};
  const std::size_t kst_mini_units{
      b_mini ? std::max<std::size_t>(1, (st_stream + kStMini - 1) / kStMini)
             : 0};
  const std::size_t kst_mini_bytes{kst_mini_units * kStMini};
  const std::size_t kst_store{
      b_mini ? (kst_mini_bytes + kStSector - 1) / kStSector
             : (st_stream + kStSector - 1) / kStSector};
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
  return CfbLayout{.st_stream = st_stream,
                   .b_mini = b_mini,
                   .st_mini_units = kst_mini_units,
                   .st_mini_bytes = kst_mini_bytes,
                   .st_store = kst_store,
                   .st_mini = kst_mini,
                   .st_dir = kst_dir,
                   .st_minifat = kst_minifat,
                   .st_fat = kst_fat,
                   .st_difat = kst_difat,
                   .u4_dir_start = ku4_dir_start,
                   .u4_minifat_start = ku4_minifat_start,
                   .u4_store_start = ku4_store_start,
                   .u4_difat_start = ku4_difat_start,
                   .u4_fat_start = ku4_fat_start};
}

auto fn_cfb_fat(const CfbLayout& layout) -> std::vector<std::uint32_t> {
  std::vector<std::uint32_t> vec_fat(layout.st_fat * kst_fat_per_sector,
                                     ku4Free);
  chain_into(vec_fat, layout.u4_dir_start, layout.st_dir);
  if (layout.st_minifat > 0) {
    chain_into(vec_fat, layout.u4_minifat_start, layout.st_minifat);
  }
  if (layout.st_store > 0) {
    chain_into(vec_fat, layout.u4_store_start, layout.st_store);
  }
  for (std::size_t st_i{0}; st_i < layout.st_difat; ++st_i) {
    vec_fat[layout.u4_difat_start + static_cast<std::uint32_t>(st_i)] = ku4Dif;
  }
  for (std::size_t st_i{0}; st_i < layout.st_fat; ++st_i) {
    vec_fat[layout.u4_fat_start + static_cast<std::uint32_t>(st_i)] = ku4Fat;
  }
  return vec_fat;
}

auto fn_cfb_dir(const CfbLayout& layout, const std::u16string& str16_name)
    -> std::vector<std::byte> {
  OutBytes dir;
  core::bytes_put(dir, dir_entry(u"Root Entry", OleEntryKind::kRoot, 1,
                                 layout.b_mini ? layout.u4_store_start : ku4End,
                                 layout.b_mini ? layout.st_store * kStSector
                                               : 0));
  core::bytes_put(dir, dir_entry(str16_name, OleEntryKind::kStream, ku4Free,
                                 layout.b_mini ? 0U : layout.u4_store_start,
                                 layout.st_stream));
  core::pad_to(dir, layout.st_dir * kStSector);
  return std::move(dir.vec);
}

auto fn_cfb_minifat(const CfbLayout& layout) -> std::vector<std::byte> {
  std::vector<std::byte> vec_minifat;
  if (layout.st_minifat > 0) {
    OutBytes mini;
    for (std::size_t st_i{0}; st_i < layout.st_mini; ++st_i) {
      core::u4_put(mini, st_i + 1 < layout.st_mini
                             ? static_cast<std::uint32_t>(st_i + 1)
                             : ku4End);
    }
    core::pad_to(mini, layout.st_minifat * kStSector);
    vec_minifat = std::move(mini.vec);
  }
  return vec_minifat;
}

auto fn_cfb_head(const CfbLayout& layout) -> OutBytes {
  OutBytes head;
  const std::array<std::uint8_t, 8> karr_sig{0xD0, 0xCF, 0x11, 0xE0,
                                             0xA1, 0xB1, 0x1A, 0xE1};
  for (const std::uint8_t u1_b : karr_sig) {
    core::u1_put(head, u1_b);
  }
  head.vec.resize(24);
  core::u2_put(head, 0x003E);
  core::u2_put(head, 0x0003);
  core::u1_put(head, 0xFE);
  core::u1_put(head, 0xFF);
  core::u2_put(head, 9);
  core::u2_put(head, 6);
  head.vec.resize(44);
  core::u4_put(head, static_cast<std::uint32_t>(layout.st_fat));
  core::u4_put(head, layout.u4_dir_start);
  core::u4_put(head, 0);
  core::u4_put(head, 4096);
  core::u4_put(head, layout.st_minifat > 0 ? layout.u4_minifat_start
                                           : ku4End);
  core::u4_put(head, static_cast<std::uint32_t>(layout.st_minifat));
  head.vec.resize(68);
  core::u4_put(head, layout.st_difat > 0 ? layout.u4_difat_start : ku4End);
  core::u4_put(head, static_cast<std::uint32_t>(layout.st_difat));
  const std::size_t kst_head_difat{
      std::min(layout.st_fat, kst_difat_in_header)};
  for (std::size_t st_i{0}; st_i < kst_difat_in_header; ++st_i) {
    core::u4_put(head, st_i < kst_head_difat
                             ? layout.u4_fat_start +
                                   static_cast<std::uint32_t>(st_i)
                             : ku4Free);
  }
  core::pad_to(head, kStSector);
  return head;
}

auto fn_cfb_difat(const CfbLayout& layout) -> std::vector<std::byte> {
  std::vector<std::byte> vec_difat;
  if (layout.st_difat > 0) {
    OutBytes dif;
    for (std::size_t st_i{0}; st_i < layout.st_difat; ++st_i) {
      const std::size_t kst_first{
          kst_difat_in_header + st_i * kst_difat_per_sector};
      const std::size_t kst_take{
          std::min(layout.st_fat - kst_first, kst_difat_per_sector)};
      for (std::size_t st_j{0}; st_j < kst_difat_per_sector; ++st_j) {
        core::u4_put(dif, st_j < kst_take
                                ? layout.u4_fat_start +
                                      static_cast<std::uint32_t>(kst_first + st_j)
                                : ku4Free);
      }
      core::u4_put(dif, st_i + 1 < layout.st_difat
                                ? layout.u4_difat_start +
                                      static_cast<std::uint32_t>(st_i + 1)
                                : ku4End);
    }
    vec_difat = std::move(dif.vec);
  }
  return vec_difat;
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
  const CfbLayout layout{fn_cfb_layout(vec_stream.size())};
  const std::vector<std::uint32_t> vec_fat{fn_cfb_fat(layout)};
  const std::vector<std::byte> vec_dir{fn_cfb_dir(layout, str16_name)};
  const std::vector<std::byte> vec_minifat{fn_cfb_minifat(layout)};
  const OutBytes head{fn_cfb_head(layout)};
  const std::vector<std::byte> vec_difat{fn_cfb_difat(layout)};

  OutBytes fat_bytes;
  for (const std::uint32_t u4_entry : vec_fat) {
    core::u4_put(fat_bytes, u4_entry);
  }

  const std::size_t kst_total{
      512 * (1 + layout.st_dir + layout.st_minifat + layout.st_store +
             layout.st_difat + layout.st_fat)};
  OutBytes out;
  out.vec.reserve(kst_total);
  core::bytes_put(out, head.vec);
  core::bytes_put(out, vec_dir);
  core::bytes_put(out, vec_minifat);
  const std::size_t kst_store_base{out.vec.size()};
  core::bytes_put(out, vec_stream);
  if (layout.b_mini) {
    core::pad_to(out, kst_store_base + layout.st_mini_bytes);
  }
  core::pad_to(out, kst_store_base + layout.st_store * kStSector);
  core::bytes_put(out, vec_difat);
  core::bytes_put(out, fat_bytes.vec);
  return std::move(out.vec);
}

}
