module cppxls.ole;

import std;
import cppxls.core;

namespace cppxls::ole {

namespace {

using core::u1_at;
using core::u2_at;
using core::u4_at;
using core::u8_at;

constexpr std::uint32_t kU4EndOfChain = 0xFFFFFFFE;
constexpr std::uint32_t kU4FreeSect = 0xFFFFFFFF;
constexpr std::uint32_t kU4FatSect = 0xFFFFFFFD;
constexpr std::uint32_t kU4DifSect = 0xFFFFFFFC;
constexpr std::uint64_t kU8Cutoff = 4096;
constexpr std::size_t kStDirEntry = 128;

[[nodiscard]] auto sector_span(const OleFile& ole_source, std::uint32_t u4_id)
    -> std::span<const std::byte> {
  const std::uint64_t u8_off =
      (static_cast<std::uint64_t>(u4_id) + 1) * ole_source.st_sector;
  if (u8_off + ole_source.st_sector > ole_source.vec_data.size()) {
    return {};
  }
  return std::span<const std::byte>{ole_source.vec_data}.subspan(
      static_cast<std::size_t>(u8_off), ole_source.st_sector);
}

[[nodiscard]] auto fat_chain(const std::vector<std::uint32_t>& vec_table,
                             std::uint32_t u4_start)
    -> core::Result<std::vector<std::uint32_t>> {
  std::vector<std::uint32_t> vec_ids{};
  std::uint32_t u4_cur{u4_start};
  while (u4_cur != kU4EndOfChain && u4_cur != kU4FreeSect) {
    if (u4_cur == kU4FatSect || u4_cur == kU4DifSect ||
        u4_cur >= vec_table.size() ||
        vec_ids.size() >= vec_table.size() + 1) {
      return core::fail(core::ErrorCode::kParse, "broken fat chain");
    }
    vec_ids.push_back(u4_cur);
    u4_cur = vec_table[u4_cur];
  }
  return vec_ids;
}

[[nodiscard]] auto concat_sectors(const OleFile& ole_source,
                                  const std::vector<std::uint32_t>& vec_ids)
    -> std::vector<std::byte> {
  std::vector<std::byte> vec_out{};
  vec_out.reserve(vec_ids.size() * ole_source.st_sector);
  for (const std::uint32_t u4_id : vec_ids) {
    const std::span<const std::byte> sp_sec{sector_span(ole_source, u4_id)};
    vec_out.insert(vec_out.end(), sp_sec.begin(), sp_sec.end());
  }
  return vec_out;
}

[[nodiscard]] auto fold_ascii(char ch_source) -> char {
  return (ch_source >= 'A' && ch_source <= 'Z')
             ? static_cast<char>(ch_source - 'A' + 'a')
             : ch_source;
}

[[nodiscard]] auto names_equal_ci(std::string_view str_a,
                                  std::string_view str_b) -> bool {
  return std::ranges::equal(str_a, str_b, {}, fold_ascii, fold_ascii);
}

[[nodiscard]] auto load_ole(OleFile& ole_target) -> core::Result<void> {
  const std::span<const std::byte> sp_data{ole_target.vec_data};
  if (sp_data.size() < 512) {
    return core::fail(core::ErrorCode::kParse, "ole header missing");
  }
  const std::array<std::uint8_t, 8> arr_sig{0xD0, 0xCF, 0x11, 0xE0,
                                            0xA1, 0xB1, 0x1A, 0xE1};
  for (std::size_t st_i{0}; st_i < arr_sig.size(); ++st_i) {
    if (u1_at(sp_data, st_i) != arr_sig[st_i]) {
      return core::fail(core::ErrorCode::kParse, "not an ole2 compound file");
    }
  }

  const std::uint16_t u2_sector_shift{u2_at(sp_data, 30)};
  const std::uint16_t u2_mini_shift{u2_at(sp_data, 32)};
  if (u2_sector_shift < 7 || u2_sector_shift > 20 || u2_mini_shift < 6 ||
      u2_mini_shift > u2_sector_shift) {
    return core::fail(core::ErrorCode::kParse, "bad ole sector shift");
  }
  ole_target.st_sector = std::size_t{1} << u2_sector_shift;
  ole_target.st_mini = std::size_t{1} << u2_mini_shift;

  const std::uint32_t u4_fat_count{u4_at(sp_data, 44)};
  const std::uint32_t u4_dir_start{u4_at(sp_data, 48)};
  const std::uint32_t u4_minifat_start{u4_at(sp_data, 60)};
  const std::uint32_t u4_difat_start{u4_at(sp_data, 68)};
  const std::uint32_t u4_difat_count{u4_at(sp_data, 72)};
  const std::uint64_t u8_sectors{
      (static_cast<std::uint64_t>(sp_data.size()) - 512) /
      ole_target.st_sector};
  if (u4_fat_count > u8_sectors) {
    return core::fail(core::ErrorCode::kParse, "fat sector count out of range");
  }

  std::vector<std::uint32_t> vec_difat{};
  vec_difat.reserve(u4_fat_count);
  for (std::uint32_t u4_i{0}; u4_i < 109 && vec_difat.size() < u4_fat_count;
       ++u4_i) {
    const std::uint32_t u4_entry{u4_at(sp_data, 76 + u4_i * 4)};
    if (u4_entry == kU4FreeSect) {
      continue;
    }
    vec_difat.push_back(u4_entry);
  }

  std::uint32_t u4_dif_cur{u4_difat_start};
  std::uint64_t u8_dif_seen{0};
  const std::uint64_t u8_dif_limit{std::min<std::uint64_t>(
      static_cast<std::uint64_t>(u4_difat_count) + 2, u8_sectors + 1)};
  while (u4_dif_cur != kU4EndOfChain && u4_dif_cur != kU4FreeSect &&
         vec_difat.size() < u4_fat_count && u8_dif_seen < u8_dif_limit) {
    const std::span<const std::byte> sp_dif{
        sector_span(ole_target, u4_dif_cur)};
    if (sp_dif.empty()) {
      return core::fail(core::ErrorCode::kParse, "bad difat sector");
    }
    ++u8_dif_seen;
    const std::size_t st_per{ole_target.st_sector / 4};
    for (std::size_t st_i{0};
         st_i + 1 < st_per && vec_difat.size() < u4_fat_count; ++st_i) {
      const std::uint32_t u4_entry{u4_at(sp_dif, st_i * 4)};
      if (u4_entry == kU4FreeSect) {
        continue;
      }
      vec_difat.push_back(u4_entry);
    }
    u4_dif_cur = u4_at(sp_dif, (st_per - 1) * 4);
  }

  const std::size_t st_fat_entries{ole_target.st_sector / 4};
  ole_target.vec_fat.assign(
      static_cast<std::size_t>(u4_fat_count) * st_fat_entries, kU4FreeSect);
  for (std::size_t st_s{0}; st_s < vec_difat.size(); ++st_s) {
    const std::span<const std::byte> sp_fat{
        sector_span(ole_target, vec_difat[st_s])};
    if (sp_fat.empty()) {
      return core::fail(core::ErrorCode::kParse, "bad fat sector");
    }
    const std::size_t st_base{st_s * st_fat_entries};
    const std::size_t st_copy{
        std::min(st_fat_entries, ole_target.vec_fat.size() - st_base)};
    for (std::size_t st_i{0}; st_i < st_copy; ++st_i) {
      ole_target.vec_fat[st_base + st_i] = u4_at(sp_fat, st_i * 4);
    }
  }
  if (ole_target.vec_fat.size() > static_cast<std::size_t>(u8_sectors)) {
    ole_target.vec_fat.resize(static_cast<std::size_t>(u8_sectors));
  }

  auto res_dir{fat_chain(ole_target.vec_fat, u4_dir_start)};
  if (!res_dir) {
    return std::unexpected{res_dir.error()};
  }
  const std::vector<std::byte> vec_dir{concat_sectors(ole_target, *res_dir)};
  for (std::size_t st_off{0}; st_off + kStDirEntry <= vec_dir.size();
       st_off += kStDirEntry) {
    const std::span<const std::byte> sp_ent{
        std::span<const std::byte>{vec_dir}.subspan(st_off, kStDirEntry)};
    const OleEntryKind e_type{static_cast<OleEntryKind>(u1_at(sp_ent, 66))};
    const std::uint16_t u2_name_len{u2_at(sp_ent, 64)};
    const std::uint8_t u1_type{static_cast<std::uint8_t>(e_type)};
    if (u1_type < 1 || u1_type > 5) {
      continue;
    }
    if (e_type == OleEntryKind::kRoot) {
      ole_target.u4_root_start = u4_at(sp_ent, 116);
      ole_target.u8_root_size = u8_at(sp_ent, 120);
    }
    if (u2_name_len < 4 || u2_name_len > 64) {
      continue;
    }
    OleEntry oentry_dir{};
    oentry_dir.str_name = core::decode_utf16_span(
        sp_ent.first(static_cast<std::size_t>(u2_name_len - 2)));
    core::strip_trailing_nulls(oentry_dir.str_name);
    oentry_dir.e_type = e_type;
    oentry_dir.u4_start = u4_at(sp_ent, 116);
    oentry_dir.u8_size = u8_at(sp_ent, 120);
    ole_target.vec_entries.push_back(std::move(oentry_dir));
  }

  auto res_mini{fat_chain(ole_target.vec_fat, u4_minifat_start)};
  if (res_mini) {
    const std::vector<std::byte> vec_mini{
        concat_sectors(ole_target, *res_mini)};
    ole_target.vec_minifat.resize(vec_mini.size() / 4);
    for (std::size_t st_i{0}; st_i < ole_target.vec_minifat.size(); ++st_i) {
      ole_target.vec_minifat[st_i] =
          u4_at(std::span<const std::byte>{vec_mini}, st_i * 4);
    }
  }
  return {};
}

}

auto open_buffer(std::span<const std::byte> sp_data) -> core::Result<OleFile> {
  return open_owned(
      std::vector<std::byte>{sp_data.begin(), sp_data.end()});
}

auto open_owned(std::vector<std::byte> vec_data) -> core::Result<OleFile> {
  OleFile ole_out{};
  ole_out.vec_data = std::move(vec_data);
  auto res_load{load_ole(ole_out)};
  if (!res_load) {
    return std::unexpected{res_load.error()};
  }
  return std::move(ole_out);
}

auto read_stream(const OleFile& ole_source, std::string_view str_name)
    -> core::Result<std::vector<std::byte>> {
  const OleEntry* p_entry{nullptr};
  for (const OleEntry& oentry_dir : ole_source.vec_entries) {
    if (oentry_dir.e_type == OleEntryKind::kStream &&
        names_equal_ci(oentry_dir.str_name, str_name)) {
      p_entry = &oentry_dir;
      break;
    }
  }
  if (p_entry == nullptr) {
    return core::fail(core::ErrorCode::kStreamNotFound, "ole stream not found");
  }

  if (p_entry->u8_size >= kU8Cutoff) {
    auto res_ids{fat_chain(ole_source.vec_fat, p_entry->u4_start)};
    if (!res_ids) {
      return std::unexpected{res_ids.error()};
    }
    const std::uint64_t u8_need_sectors{
        p_entry->u8_size / ole_source.st_sector +
        (p_entry->u8_size % ole_source.st_sector != 0 ? 1 : 0)};
    std::vector<std::byte> vec_out{};
    vec_out.reserve(static_cast<std::size_t>(std::min<std::uint64_t>(
                        res_ids->size(), u8_need_sectors)) *
                    ole_source.st_sector);
    for (const std::uint32_t u4_id : *res_ids) {
      const std::span<const std::byte> sp_sec{sector_span(ole_source, u4_id)};
      vec_out.insert(vec_out.end(), sp_sec.begin(), sp_sec.end());
      if (vec_out.size() >= p_entry->u8_size) {
        break;
      }
    }
    if (vec_out.size() < p_entry->u8_size) {
      return core::fail(core::ErrorCode::kParse, "stream truncated");
    }
    vec_out.resize(p_entry->u8_size);
    return vec_out;
  }

  auto res_root{fat_chain(ole_source.vec_fat, ole_source.u4_root_start)};
  if (!res_root) {
    return std::unexpected{res_root.error()};
  }
  std::vector<std::byte> vec_root{concat_sectors(ole_source, *res_root)};
  if (ole_source.u8_root_size > 0 &&
      vec_root.size() > ole_source.u8_root_size) {
    vec_root.resize(static_cast<std::size_t>(ole_source.u8_root_size));
  }
  auto res_ids{fat_chain(ole_source.vec_minifat, p_entry->u4_start)};
  if (!res_ids) {
    return std::unexpected{res_ids.error()};
  }
  const std::uint64_t u8_need_sectors{
      p_entry->u8_size / ole_source.st_mini +
      (p_entry->u8_size % ole_source.st_mini != 0 ? 1 : 0)};
  std::vector<std::byte> vec_out{};
  vec_out.reserve(static_cast<std::size_t>(std::min<std::uint64_t>(
                      res_ids->size(), u8_need_sectors)) *
                  ole_source.st_mini);
  for (const std::uint32_t u4_id : *res_ids) {
    const std::uint64_t u8_off{static_cast<std::uint64_t>(u4_id) *
                               ole_source.st_mini};
    if (u8_off + ole_source.st_mini > vec_root.size()) {
      return core::fail(core::ErrorCode::kParse, "ministream truncated");
    }
    vec_out.insert(
        vec_out.end(), vec_root.begin() + static_cast<std::ptrdiff_t>(u8_off),
          vec_root.begin() +
              static_cast<std::ptrdiff_t>(u8_off + ole_source.st_mini));
    if (vec_out.size() >= p_entry->u8_size) {
      break;
    }
  }
  if (vec_out.size() < p_entry->u8_size) {
    return core::fail(core::ErrorCode::kParse, "stream truncated");
  }
  vec_out.resize(p_entry->u8_size);
  return vec_out;
}

}
