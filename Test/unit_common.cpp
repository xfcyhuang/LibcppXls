import std;
import cppxls.core;
import cppxls.xls;
import cppxls.xlsx;
import cppxls.test.fixture;
import cppxls.test.corpus;

#include "unit_common.hpp"

namespace cppxls::test::unit {

inline namespace detail {

namespace {

auto cells_equal(const cppxls::core::Cell& cell_a,
                 const cppxls::core::Cell& cell_b) -> bool {
  return cell_a.e_id == cell_b.e_id && cell_a.u4_row == cell_b.u4_row
         && cell_a.u4_col == cell_b.u4_col && cell_a.u2_xf == cell_b.u2_xf
         && cell_a.opt_str == cell_b.opt_str
         && cell_a.u4_sst == cell_b.u4_sst
         && cell_a.fp8_value == cell_b.fp8_value
         && cell_a.u4_colspan == cell_b.u4_colspan
         && cell_a.u4_rowspan == cell_b.u4_rowspan
         && cell_a.b_bool == cell_b.b_bool && cell_a.b_err == cell_b.b_err
         && cell_a.e_errcode == cell_b.e_errcode;
}

auto t_u32b(std::uint32_t u4_v) -> std::vector<std::byte> {
  return {static_cast<std::byte>(u4_v & 0xFF),
          static_cast<std::byte>((u4_v >> 8) & 0xFF),
          static_cast<std::byte>((u4_v >> 16) & 0xFF),
          static_cast<std::byte>((u4_v >> 24) & 0xFF)};
}

auto t_sha(cppxls::core::HashKind e_kind, std::span<const std::byte> sp_a,
           std::span<const std::byte> sp_b = {}) -> std::vector<std::byte> {
  cppxls::core::HashHandle up_h{cppxls::core::hash_new(e_kind)};
  cppxls::core::hash_update(*up_h, sp_a);
  if (!sp_b.empty()) {
    cppxls::core::hash_update(*up_h, sp_b);
  }
  cppxls::core::HashDigest dig_buf{};
  cppxls::core::hash_final(*up_h, dig_buf);
  const std::span<const std::byte> sp_out{
      std::span<const std::byte>{dig_buf.arr_bytes}.first(dig_buf.st_size)};
  return {sp_out.begin(), sp_out.end()};
}

auto t_ecb(bool b_enc, std::span<const std::byte> sp_key,
           std::span<const std::byte> sp_in) -> std::vector<std::byte> {
  cppxls::core::AesHandle up_a{cppxls::core::aes_new(sp_key)};
  std::vector<std::byte> vec_out(sp_in.size());
  if (b_enc) {
    cppxls::core::aes_ecb_enc(*up_a, sp_in, vec_out);
  } else {
    cppxls::core::aes_ecb_dec(*up_a, sp_in, vec_out);
  }
  return vec_out;
}

auto t_cbc_enc(std::span<const std::byte> sp_key,
               std::span<const std::byte> sp_iv,
               std::span<const std::byte> sp_data) -> std::vector<std::byte> {
  std::vector<std::byte> vec_prev{sp_iv.begin(), sp_iv.end()};
  std::vector<std::byte> vec_out{};
  for (std::size_t st_off{0}; st_off < sp_data.size(); st_off += 16) {
    std::vector<std::byte> vec_block{
        sp_data.begin() + static_cast<std::ptrdiff_t>(st_off),
        sp_data.begin() +
            static_cast<std::ptrdiff_t>(std::min(st_off + 16, sp_data.size()))};
    vec_block.resize(16, std::byte{0});
    std::transform(vec_block.begin(), vec_block.end(), vec_prev.begin(),
                   vec_block.begin(), std::bit_xor<std::byte>{});
    const std::vector<std::byte> vec_ct{t_ecb(true, sp_key, vec_block)};
    vec_out.insert(vec_out.end(), vec_ct.begin(), vec_ct.end());
    vec_prev = vec_ct;
  }
  return vec_out;
}

auto t_b64(std::span<const std::byte> sp_in) -> std::string {
  constexpr std::string_view str_t{
      "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/"};
  std::string str_out{};
  for (std::size_t st_i{0}; st_i < sp_in.size(); st_i += 3) {
    const std::uint32_t u4_word{
        (static_cast<std::uint32_t>(sp_in[st_i]) << 16) |
        (st_i + 1 < sp_in.size()
             ? (static_cast<std::uint32_t>(sp_in[st_i + 1]) << 8)
             : 0U) |
        (st_i + 2 < sp_in.size() ? static_cast<std::uint32_t>(sp_in[st_i + 2])
                                 : 0U)};
    str_out.push_back(str_t[(u4_word >> 18) & 63]);
    str_out.push_back(str_t[(u4_word >> 12) & 63]);
    str_out.push_back(st_i + 1 < sp_in.size() ? str_t[(u4_word >> 6) & 63]
                                              : '=');
    str_out.push_back(st_i + 2 < sp_in.size() ? str_t[u4_word & 63] : '=');
  }
  return str_out;
}

auto t_pw16(std::string_view str_pw) -> std::vector<std::byte> {
  const std::u16string str16_pw{cppxls::core::encode_utf16(str_pw)};
  std::vector<std::byte> vec_out{};
  for (const char16_t ch_in : str16_pw) {
    vec_out.push_back(static_cast<std::byte>(ch_in & 0xFF));
    vec_out.push_back(static_cast<std::byte>((ch_in >> 8) & 0xFF));
  }
  return vec_out;
}

constexpr std::array<std::byte, 8> kTBlkVerIn{
    std::byte{0xFE}, std::byte{0xA7}, std::byte{0xD2}, std::byte{0x76},
    std::byte{0x3B}, std::byte{0x4B}, std::byte{0x9E}, std::byte{0x79}};

constexpr std::array<std::byte, 8> kTBlkVerVal{
    std::byte{0xD7}, std::byte{0xAA}, std::byte{0x0F}, std::byte{0x6D},
    std::byte{0x30}, std::byte{0x61}, std::byte{0x34}, std::byte{0x4E}};

constexpr std::array<std::byte, 8> kTBlkKeyVal{
    std::byte{0x14}, std::byte{0x6E}, std::byte{0x0B}, std::byte{0xE7},
    std::byte{0xAB}, std::byte{0xAC}, std::byte{0xD0}, std::byte{0xD6}};

auto t_spin(std::span<const std::byte> sp_pw,
            std::span<const std::byte> sp_salt, std::uint32_t u4_spin)
    -> std::vector<std::byte> {
  std::vector<std::byte> vec_h{
      t_sha(cppxls::core::HashKind::kSha512, sp_salt, sp_pw)};
  for (std::uint32_t u4_i{0}; u4_i < u4_spin; ++u4_i) {
    vec_h = t_sha(cppxls::core::HashKind::kSha512, t_u32b(u4_i), vec_h);
  }
  return vec_h;
}

}

auto globals_then(std::vector<std::byte> vec_tail) -> std::vector<std::byte> {
  const std::uint32_t u4_pos{
      static_cast<std::uint32_t>(bof_globals().size() + 13 + 4 + (kStPad + 4))};
  return join({bof_globals(), boundsheet(u4_pos), eof_rec(), pad_rec(kStPad),
               std::move(vec_tail)});
}

auto open_wb(const std::vector<std::byte>& vec_ole)
    -> cppxls::core::Result<cppxls::core::Workbook> {
  auto res_open{cppxls::xls::open_workbook_buffer(vec_ole)};
  if (!res_open) {
    std::println("open_workbook_buffer failed: {}",
                 res_open.error().str_message);
  }
  return res_open;
}

auto sheet_cell(const cppxls::core::Worksheet& ws_source, std::uint32_t u4_row,
                std::uint32_t u4_col) -> const cppxls::core::Cell* {
  if (u4_row >= ws_source.vec_rows.size()) {
    return nullptr;
  }
  for (const cppxls::core::Cell& cell_cur :
       ws_source.vec_rows[u4_row].vec_cells) {
    if (cell_cur.u4_col == u4_col) {
      return &cell_cur;
    }
    if (cell_cur.u4_col > u4_col) {
      return nullptr;
    }
  }
  return nullptr;
}

auto open_wb_mode(const std::vector<std::byte>& vec_ole,
                  cppxls::core::OpenMode e_mode)
    -> cppxls::core::Result<cppxls::core::Workbook> {
  auto res_open{cppxls::xls::open_workbook_buffer(vec_ole, e_mode)};
  if (!res_open) {
    std::println("open_workbook_buffer failed: {}",
                 res_open.error().str_message);
  }
  return res_open;
}

auto worksheets_equal(const cppxls::core::Worksheet& ws_a,
                      const cppxls::core::Worksheet& ws_b) -> bool {
  if (ws_a.u4_maxcol != ws_b.u4_maxcol
      || ws_a.u2_defcolwidth != ws_b.u2_defcolwidth
      || ws_a.vec_merges.size() != ws_b.vec_merges.size()
      || ws_a.vec_colinfo.size() != ws_b.vec_colinfo.size()
      || ws_a.vec_rows.size() != ws_b.vec_rows.size()) {
    return false;
  }
  for (std::size_t st_i{0}; st_i < ws_a.vec_merges.size(); ++st_i) {
    const cppxls::core::MergeRange& range_ra{ws_a.vec_merges[st_i]};
    const cppxls::core::MergeRange& range_rb{ws_b.vec_merges[st_i]};
    if (range_ra.u4_r1 != range_rb.u4_r1 || range_ra.u4_r2 != range_rb.u4_r2 ||
        range_ra.u4_c1 != range_rb.u4_c1 || range_ra.u4_c2 != range_rb.u4_c2) {
      return false;
    }
  }
  for (std::size_t st_i{0}; st_i < ws_a.vec_colinfo.size(); ++st_i) {
    const cppxls::core::ColInfoRec& col_ca{ws_a.vec_colinfo[st_i]};
    const cppxls::core::ColInfoRec& col_cb{ws_b.vec_colinfo[st_i]};
    if (col_ca.u2_first != col_cb.u2_first ||
        col_ca.u2_last != col_cb.u2_last ||
        col_ca.u2_width != col_cb.u2_width || col_ca.u2_xf != col_cb.u2_xf ||
        col_ca.e_flags != col_cb.e_flags) {
      return false;
    }
  }
  for (std::size_t st_r{0}; st_r < ws_a.vec_rows.size(); ++st_r) {
    const cppxls::core::RowData& row_a{ws_a.vec_rows[st_r]};
    const cppxls::core::RowData& row_b{ws_b.vec_rows[st_r]};
    if (row_a.u4_index != row_b.u4_index
        || row_a.vec_cells.size() != row_b.vec_cells.size()) {
      return false;
    }
    for (std::size_t st_c{0}; st_c < row_a.vec_cells.size(); ++st_c) {
      if (!cells_equal(row_a.vec_cells[st_c], row_b.vec_cells[st_c])) {
        return false;
      }
    }
  }
  return true;
}

auto write_ok(const cppxls::xls::WriteWorkbook& wwb_source)
    -> cppxls::core::Result<std::vector<std::byte>> {
  auto res_write{cppxls::xls::write_workbook_bytes(wwb_source)};
  if (!res_write) {
    std::println("write failed: {}", res_write.error().str_message);
  }
  return res_write;
}

auto open_xlsx_wb(const std::vector<std::byte>& vec_zip)
    -> cppxls::core::Result<cppxls::core::Workbook> {
  auto res_open{cppxls::xlsx::open_xlsx_owned(
      std::vector<std::byte>{vec_zip}, cppxls::core::OpenMode::kFull, {})};
  if (!res_open) {
    std::println("open_xlsx_owned failed: {}", res_open.error().str_message);
  }
  return res_open;
}

auto fn_xl_hex(const std::string& str_v) -> std::string {
  constexpr std::string_view str_digits{"0123456789ABCDEF"};
  std::string str_out{};
  for (const char ch_in : str_v) {
    const std::uint8_t u1_b{static_cast<std::uint8_t>(ch_in)};
    str_out += str_digits[u1_b >> 4];
    str_out += str_digits[u1_b & 0x0F];
  }
  return str_out;
}

auto t_hex(std::string_view str_hex) -> std::vector<std::byte> {
  std::vector<std::byte> vec_out{};
  for (std::size_t st_i{0}; st_i + 1 < str_hex.size(); st_i += 2) {
    const std::string_view str_pair{str_hex.substr(st_i, 2)};
    std::uint8_t u1_v{0};
    std::from_chars(str_pair.data(), std::to_address(str_pair.end()), u1_v, 16);
    vec_out.push_back(static_cast<std::byte>(u1_v));
  }
  return vec_out;
}

auto t_agile_ole(std::span<const std::byte> sp_zip, std::string_view str_pw,
                 std::uint32_t u4_spin, std::size_t st_secret_units)
    -> std::vector<std::byte> {
  const std::vector<std::byte> vec_pw_salt{
      t_hex("000102030405060708090a0b0c0d0e0f")};
  const std::vector<std::byte> vec_key_salt{
      t_hex("101112131415161718191a1b1c1d1e1f")};
  const std::vector<std::byte> vec_ver_in{t_hex(
      "202122232425262728292a2b2c2d2e2f")};
  std::vector<std::byte> vec_secret{};
  for (std::size_t st_i{0}; st_i < st_secret_units; ++st_i) {
    vec_secret.push_back(static_cast<std::byte>(0x30 + st_i));
  }
  const std::vector<std::byte> vec_h{
      t_spin(t_pw16(str_pw), vec_pw_salt, u4_spin)};
  const std::vector<std::byte> vec_k1{
      t_sha(cppxls::core::HashKind::kSha512, vec_h,
            std::span<const std::byte>{kTBlkVerIn})};
  const std::vector<std::byte> vec_k2{
      t_sha(cppxls::core::HashKind::kSha512, vec_h,
            std::span<const std::byte>{kTBlkVerVal})};
  const std::vector<std::byte> vec_k3{
      t_sha(cppxls::core::HashKind::kSha512, vec_h,
            std::span<const std::byte>{kTBlkKeyVal})};
  const std::vector<std::byte> vec_enc_in{t_cbc_enc(
      std::span<const std::byte>{vec_k1}.first(32), vec_pw_salt, vec_ver_in)};
  const std::vector<std::byte> vec_enc_val{
      t_cbc_enc(std::span<const std::byte>{vec_k2}.first(32), vec_pw_salt,
                t_sha(cppxls::core::HashKind::kSha512, vec_ver_in))};
  const std::vector<std::byte> vec_enc_key{t_cbc_enc(
      std::span<const std::byte>{vec_k3}.first(32), vec_pw_salt, vec_secret)};

  ByteBuilder bb_pkg{};
  for (std::size_t st_i{0}; st_i < 8; ++st_i) {
    fn_bb_u1(bb_pkg, static_cast<std::uint8_t>(
                      (static_cast<std::uint64_t>(sp_zip.size()) >>
                       (8 * st_i)) & 0xFF));
  }
  for (std::size_t st_off{0}; st_off < sp_zip.size(); st_off += 4096) {
    const std::vector<std::byte> vec_iv{
        t_sha(cppxls::core::HashKind::kSha512, vec_key_salt,
              t_u32b(static_cast<std::uint32_t>(st_off / 4096)))};
    fn_bb_raw(
        bb_pkg,
        t_cbc_enc(std::span<const std::byte>{vec_secret}.first(
                      std::min<std::size_t>(vec_secret.size(), 32)),
                  std::span<const std::byte>{vec_iv}.first(16),
                  sp_zip.subspan(st_off, std::min<std::size_t>(
                                             4096, sp_zip.size() - st_off))));
  }
  while (bb_pkg.vec_bytes.size() < 4200) {
    fn_bb_u1(bb_pkg, 0);
  }

  const std::string str_xml{
      "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
      "<encryption xmlns=\"http://schemas.microsoft.com/office/2006/encryption\">"
      "<keyData saltSize=\"16\" blockSize=\"16\" keyBits=\"256\" hashSize=\"64\" "
      "cipherAlgorithm=\"AES\" cipherChaining=\"ChainingModeCBC\" "
      "hashAlgorithm=\"SHA512\" saltValue=\"" +
      t_b64(vec_key_salt) + "\"/>"
      "<keyEncryptors><keyEncryptor uri=\"http://schemas.microsoft.com/"
      "office/2006/keyEncryptor/password\"><p:encryptedKey xmlns:p=\"http://schemas.microsoft.com/office/2006/keyEncryptor/password\" spinCount=\"" +
      cppxls::test::corpus_u32_text(u4_spin) +
      "\" saltSize=\"16\" blockSize=\"16\" keyBits=\"256\" hashSize=\"64\" "
      "cipherAlgorithm=\"AES\" cipherChaining=\"ChainingModeCBC\" "
      "hashAlgorithm=\"SHA512\" saltValue=\"" +
      t_b64(vec_pw_salt) + "\" encryptedVerifierHashInput=\"" +
      t_b64(vec_enc_in) + "\" encryptedVerifierHashValue=\"" +
      t_b64(vec_enc_val) + "\" encryptedKeyValue=\"" + t_b64(vec_enc_key) +
      "\"/></keyEncryptor></keyEncryptors></encryption> "};
  std::vector<std::byte> vec_info{std::byte{4}, std::byte{0}, std::byte{4},
                                  std::byte{0}, std::byte{0x40}, std::byte{0},
                                  std::byte{0}, std::byte{0}};
  for (const char ch_in : str_xml) {
    vec_info.push_back(static_cast<std::byte>(ch_in));
  }
  while (vec_info.size() < 4200) {
    vec_info.push_back(std::byte{' '});
  }
  return cppxls::test::make_ole2("EncryptionInfo", vec_info, "EncryptedPackage",
                                 fn_bb_take(bb_pkg));
}

auto t_std_ole(std::span<const std::byte> sp_zip, std::string_view str_pw)
    -> cppxls::core::Result<std::vector<std::byte>> {
  const std::vector<std::byte> vec_salt{
      t_hex("505152535455565758595a5b5c5d5e5f")};
  const std::vector<std::byte> vec_ver{t_hex(
      "606162636465666768696a6b6c6d6e6f")};
  const auto res_key{cppxls::core::ooxml_standard_key(vec_salt, 128, str_pw)};
  if (!res_key) {
    std::println("standard key failed: {}", res_key.error().str_message);
    return std::unexpected{res_key.error()};
  }
  const std::vector<std::byte> vec_key{*res_key};
  const std::vector<std::byte> vec_enc_ver{t_ecb(true, vec_key, vec_ver)};
  std::vector<std::byte> vec_hash{
      t_sha(cppxls::core::HashKind::kSha1, vec_ver)};
  vec_hash.resize(32, std::byte{0});
  const std::vector<std::byte> vec_enc_hash{t_ecb(true, vec_key, vec_hash)};

  ByteBuilder bb_pkg{};
  fn_bb_u4(bb_pkg, static_cast<std::uint32_t>(sp_zip.size()));
  fn_bb_u4(bb_pkg, 0);
  std::vector<std::byte> vec_pad_zip{sp_zip.begin(), sp_zip.end()};
  while (vec_pad_zip.size() % 16 != 0) {
    vec_pad_zip.push_back(std::byte{0});
  }
  fn_bb_raw(bb_pkg, t_ecb(true, vec_key, vec_pad_zip));
  while (bb_pkg.vec_bytes.size() < 4200) {
    fn_bb_u1(bb_pkg, 0);
  }

  ByteBuilder bb_info{};
  fn_bb_u2(bb_info, 3);
  fn_bb_u2(bb_info, 2);
  fn_bb_u4(bb_info, 0x24);
  fn_bb_u4(bb_info, 0);
  fn_bb_u4(bb_info, 0x660E);
  fn_bb_u4(bb_info, 0x8004);
  fn_bb_u4(bb_info, 128);
  fn_bb_u4(bb_info, 0x18);
  fn_bb_u4(bb_info, 0);
  fn_bb_u4(bb_info, 0);
  fn_bb_u2(bb_info, 'A');
  fn_bb_u2(bb_info, 0);
  fn_bb_u4(bb_info, 16);
  fn_bb_raw(bb_info, vec_salt);
  fn_bb_raw(bb_info, vec_enc_ver);
  fn_bb_u4(bb_info, 20);
  fn_bb_raw(bb_info, vec_enc_hash);
  while (bb_info.vec_bytes.size() < 4200) {
    fn_bb_u1(bb_info, 0);
  }
  return cppxls::test::make_ole2("EncryptionInfo", fn_bb_take(bb_info),
                                 "EncryptedPackage", fn_bb_take(bb_pkg));
}

[[nodiscard]] auto fn_scan_trace_esc(std::string_view str_in) -> std::string {
  constexpr std::string_view str_hex{"0123456789abcdef"};
  std::string str_out{};
  for (const char ch_in : str_in) {
    const unsigned char u1_c{static_cast<unsigned char>(ch_in)};
    if (u1_c >= 0x20 && u1_c < 0x7F) {
      str_out.push_back(ch_in);
      continue;
    }
    str_out += "\\x";
    str_out.push_back(str_hex[u1_c >> 4]);
    str_out.push_back(str_hex[u1_c & 0x0F]);
  }
  return str_out;
}

}

}
