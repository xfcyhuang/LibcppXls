module cppxls.ole;

import std;
import cppxls.core;

namespace cppxls::ole {

namespace {

using core::OutBytes;

constexpr std::size_t kStSector = 512;
constexpr std::size_t kStMini = 64;
constexpr std::size_t kStDirEntry = 128;
constexpr std::uint32_t kU4EndOfChain = 0xFFFFFFFE;
constexpr std::uint32_t kU4FreeSect = 0xFFFFFFFF;
constexpr std::uint32_t kU4FatSect = 0xFFFFFFFD;
constexpr std::uint32_t kU4DifSect = 0xFFFFFFFC;
constexpr std::uint64_t kU8Cutoff = 4096;
constexpr std::size_t kStFatPerSector = kStSector / 4;
constexpr std::size_t kStDifatInHeader = 109;
constexpr std::size_t kStDifatPerSector = kStSector / 4 - 1;
constexpr std::size_t kStDirNameArea = 64;
constexpr std::size_t kStDirStartField = 116;
constexpr std::size_t kStNameUnitsMax = 31;

auto dir_entry(std::u16string_view str16_name, OleEntryKind e_type,
               std::uint32_t u4_child, std::uint32_t u4_start,
               std::uint64_t u8_size) -> std::vector<std::byte> {
  OutBytes ob_entry{};
  for (const char16_t ch_name : str16_name) {
    core::u2_put(ob_entry, static_cast<std::uint16_t>(ch_name));
  }
  core::u2_put(ob_entry, 0);
  ob_entry.vec_bytes.resize(kStDirNameArea);
  core::u2_put(ob_entry,
               static_cast<std::uint16_t>((str16_name.size() + 1) * 2));
  core::u1_put(ob_entry, static_cast<std::uint8_t>(e_type));
  core::u1_put(ob_entry, 1);
  core::u4_put(ob_entry, kU4FreeSect);
  core::u4_put(ob_entry, kU4FreeSect);
  core::u4_put(ob_entry, u4_child);
  ob_entry.vec_bytes.resize(kStDirStartField);
  core::u4_put(ob_entry, u4_start);
  core::u8_put(ob_entry, u8_size);
  ob_entry.vec_bytes.resize(kStDirEntry);
  return std::move(ob_entry.vec_bytes);
}

auto chain_into(std::vector<std::uint32_t>& vec_fat, std::uint32_t u4_first,
                std::size_t st_count) -> void {
  for (std::size_t st_i{0}; st_i < st_count; ++st_i) {
    vec_fat[u4_first + static_cast<std::uint32_t>(st_i)] =
        st_i + 1 < st_count ? u4_first + static_cast<std::uint32_t>(st_i + 1)
                            : kU4EndOfChain;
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
  const bool b_mini{st_stream < kU8Cutoff};
  const std::size_t st_mini_units{
      b_mini ? std::max<std::size_t>(1, (st_stream + kStMini - 1) / kStMini)
             : 0};
  const std::size_t st_mini_bytes{st_mini_units * kStMini};
  const std::size_t st_store{b_mini
                                 ? (st_mini_bytes + kStSector - 1) / kStSector
                                 : (st_stream + kStSector - 1) / kStSector};
  const std::size_t st_mini{b_mini ? st_store * (kStSector / kStMini) : 0};

  const std::size_t st_dir{1};
  std::size_t st_minifat{0};
  if (b_mini) {
    st_minifat = (st_mini * 4 + kStSector - 1) / kStSector;
  }

  std::size_t st_fat{1};
  std::size_t st_difat{0};
  while (true) {
    const std::size_t st_total{st_dir + st_minifat + st_store + st_difat +
                               st_fat};
    const std::size_t st_need_fat{(st_total + kStFatPerSector - 1) /
                                  kStFatPerSector};
    const std::size_t st_need_difat{
        st_need_fat > kStDifatInHeader
            ? (st_need_fat - kStDifatInHeader + kStDifatPerSector - 1) /
                  kStDifatPerSector
            : 0};
    if (st_need_fat == st_fat && st_need_difat == st_difat) {
      break;
    }
    st_fat = st_need_fat;
    st_difat = st_need_difat;
  }

  const std::uint32_t u4_dir_start{0};
  const std::uint32_t u4_minifat_start{static_cast<std::uint32_t>(st_dir)};
  const std::uint32_t u4_store_start{
      static_cast<std::uint32_t>(st_dir + st_minifat)};
  const std::uint32_t u4_difat_start{
      static_cast<std::uint32_t>(st_dir + st_minifat + st_store)};
  const std::uint32_t u4_fat_start{
      static_cast<std::uint32_t>(st_dir + st_minifat + st_store + st_difat)};
  return CfbLayout{.st_stream = st_stream,
                   .b_mini = b_mini,
                   .st_mini_units = st_mini_units,
                   .st_mini_bytes = st_mini_bytes,
                   .st_store = st_store,
                   .st_mini = st_mini,
                   .st_dir = st_dir,
                   .st_minifat = st_minifat,
                   .st_fat = st_fat,
                   .st_difat = st_difat,
                   .u4_dir_start = u4_dir_start,
                   .u4_minifat_start = u4_minifat_start,
                   .u4_store_start = u4_store_start,
                   .u4_difat_start = u4_difat_start,
                   .u4_fat_start = u4_fat_start};
}

auto fn_cfb_fat(const CfbLayout& layout_source) -> std::vector<std::uint32_t> {
  std::vector<std::uint32_t> vec_fat(layout_source.st_fat * kStFatPerSector,
                                     kU4FreeSect);
  chain_into(vec_fat, layout_source.u4_dir_start, layout_source.st_dir);
  if (layout_source.st_minifat > 0) {
    chain_into(vec_fat, layout_source.u4_minifat_start,
               layout_source.st_minifat);
  }
  if (layout_source.st_store > 0) {
    chain_into(vec_fat, layout_source.u4_store_start, layout_source.st_store);
  }
  for (std::size_t st_i{0}; st_i < layout_source.st_difat; ++st_i) {
    vec_fat[layout_source.u4_difat_start + static_cast<std::uint32_t>(st_i)] =
        kU4DifSect;
  }
  for (std::size_t st_i{0}; st_i < layout_source.st_fat; ++st_i) {
    vec_fat[layout_source.u4_fat_start + static_cast<std::uint32_t>(st_i)] =
        kU4FatSect;
  }
  return vec_fat;
}

auto fn_cfb_dir(const CfbLayout& layout_source,
                const std::u16string& str16_name)
    -> std::vector<std::byte> {
  OutBytes ob_dir{};
  core::bytes_put(
      ob_dir,
      dir_entry(u"Root Entry", OleEntryKind::kRoot, 1,
                layout_source.b_mini ? layout_source.u4_store_start
                                     : kU4EndOfChain,
                layout_source.b_mini ? layout_source.st_store * kStSector : 0));
  core::bytes_put(
      ob_dir,
      dir_entry(str16_name, OleEntryKind::kStream, kU4FreeSect,
                layout_source.b_mini ? 0U : layout_source.u4_store_start,
                layout_source.st_stream));
  core::pad_to(ob_dir, layout_source.st_dir * kStSector);
  return std::move(ob_dir.vec_bytes);
}

auto fn_cfb_minifat(const CfbLayout& layout_source) -> std::vector<std::byte> {
  std::vector<std::byte> vec_minifat{};
  if (layout_source.st_minifat > 0) {
    OutBytes ob_minifat{};
    for (std::size_t st_i{0}; st_i < layout_source.st_mini; ++st_i) {
      core::u4_put(ob_minifat, st_i + 1 < layout_source.st_mini
                                   ? static_cast<std::uint32_t>(st_i + 1)
                                   : kU4EndOfChain);
    }
    core::pad_to(ob_minifat, layout_source.st_minifat * kStSector);
    vec_minifat = std::move(ob_minifat.vec_bytes);
  }
  return vec_minifat;
}

auto fn_cfb_head(const CfbLayout& layout_source) -> OutBytes {
  OutBytes ob_head{};
  const std::array<std::uint8_t, 8> arr_sig{0xD0, 0xCF, 0x11, 0xE0,
                                            0xA1, 0xB1, 0x1A, 0xE1};
  for (const std::uint8_t u1_b : arr_sig) {
    core::u1_put(ob_head, u1_b);
  }
  ob_head.vec_bytes.resize(24);
  core::u2_put(ob_head, 0x003E);
  core::u2_put(ob_head, 0x0003);
  core::u1_put(ob_head, 0xFE);
  core::u1_put(ob_head, 0xFF);
  core::u2_put(ob_head, 9);
  core::u2_put(ob_head, 6);
  ob_head.vec_bytes.resize(44);
  core::u4_put(ob_head, static_cast<std::uint32_t>(layout_source.st_fat));
  core::u4_put(ob_head, layout_source.u4_dir_start);
  core::u4_put(ob_head, 0);
  core::u4_put(ob_head, 4096);
  core::u4_put(ob_head, layout_source.st_minifat > 0
                            ? layout_source.u4_minifat_start
                            : kU4EndOfChain);
  core::u4_put(ob_head, static_cast<std::uint32_t>(layout_source.st_minifat));
  ob_head.vec_bytes.resize(68);
  core::u4_put(ob_head, layout_source.st_difat > 0
                            ? layout_source.u4_difat_start
                            : kU4EndOfChain);
  core::u4_put(ob_head, static_cast<std::uint32_t>(layout_source.st_difat));
  const std::size_t st_head_difat{
      std::min(layout_source.st_fat, kStDifatInHeader)};
  for (std::size_t st_i{0}; st_i < kStDifatInHeader; ++st_i) {
    core::u4_put(ob_head, st_i < st_head_difat
                              ? layout_source.u4_fat_start +
                                    static_cast<std::uint32_t>(st_i)
                              : kU4FreeSect);
  }
  core::pad_to(ob_head, kStSector);
  return ob_head;
}

auto fn_cfb_difat(const CfbLayout& layout_source) -> std::vector<std::byte> {
  std::vector<std::byte> vec_difat{};
  if (layout_source.st_difat > 0) {
    OutBytes ob_difat{};
    for (std::size_t st_i{0}; st_i < layout_source.st_difat; ++st_i) {
      const std::size_t st_first{kStDifatInHeader + st_i * kStDifatPerSector};
      const std::size_t st_take{
          std::min(layout_source.st_fat - st_first, kStDifatPerSector)};
      for (std::size_t st_j{0}; st_j < kStDifatPerSector; ++st_j) {
        core::u4_put(ob_difat, st_j < st_take ? layout_source.u4_fat_start +
                                                    static_cast<std::uint32_t>(
                                                        st_first + st_j)
                                              : kU4FreeSect);
      }
      core::u4_put(ob_difat, st_i + 1 < layout_source.st_difat
                                 ? layout_source.u4_difat_start +
                                       static_cast<std::uint32_t>(st_i + 1)
                                 : kU4EndOfChain);
    }
    vec_difat = std::move(ob_difat.vec_bytes);
  }
  return vec_difat;
}

}

auto build_cfb(std::string_view str_stream_name,
               std::vector<std::byte> vec_stream)
    -> core::Result<std::vector<std::byte>> {
  const std::u16string str16_name{core::encode_utf16(str_stream_name)};
  if (str16_name.empty() || str16_name.size() > kStNameUnitsMax) {
    return core::fail(core::ErrorCode::kInvalid,
                      "stream name length out of range");
  }
  const CfbLayout layout_image{fn_cfb_layout(vec_stream.size())};
  const std::vector<std::uint32_t> vec_fat{fn_cfb_fat(layout_image)};
  const std::vector<std::byte> vec_dir{fn_cfb_dir(layout_image, str16_name)};
  const std::vector<std::byte> vec_minifat{fn_cfb_minifat(layout_image)};
  const OutBytes ob_head{fn_cfb_head(layout_image)};
  const std::vector<std::byte> vec_difat{fn_cfb_difat(layout_image)};

  OutBytes ob_fat{};
  for (const std::uint32_t u4_entry : vec_fat) {
    core::u4_put(ob_fat, u4_entry);
  }

  const std::size_t st_total{512 *
                             (1 + layout_image.st_dir +
                              layout_image.st_minifat + layout_image.st_store +
                              layout_image.st_difat + layout_image.st_fat)};
  OutBytes ob_out{};
  ob_out.vec_bytes.reserve(st_total);
  core::bytes_put(ob_out, ob_head.vec_bytes);
  core::bytes_put(ob_out, vec_dir);
  core::bytes_put(ob_out, vec_minifat);
  const std::size_t st_store_base{ob_out.vec_bytes.size()};
  core::bytes_put(ob_out, vec_stream);
  if (layout_image.b_mini) {
    core::pad_to(ob_out, st_store_base + layout_image.st_mini_bytes);
  }
  core::pad_to(ob_out, st_store_base + layout_image.st_store * kStSector);
  core::bytes_put(ob_out, vec_difat);
  core::bytes_put(ob_out, ob_fat.vec_bytes);
  return std::move(ob_out.vec_bytes);
}

}
