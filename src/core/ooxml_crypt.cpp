module cppxls.core;

import std;

namespace cppxls::core {

namespace {

constexpr std::size_t kStAesBlock{16};
constexpr std::size_t kStSegment{4096};
constexpr std::uint32_t kU4StdSpin{50000};

constexpr std::array<std::byte, 8> kArrBlkVerIn{
    std::byte{0xFE}, std::byte{0xA7}, std::byte{0xD2}, std::byte{0x76},
    std::byte{0x3B}, std::byte{0x4B}, std::byte{0x9E}, std::byte{0x79}};
constexpr std::array<std::byte, 8> kArrBlkVerVal{
    std::byte{0xD7}, std::byte{0xAA}, std::byte{0x0F}, std::byte{0x6D},
    std::byte{0x30}, std::byte{0x61}, std::byte{0x34}, std::byte{0x4E}};
constexpr std::array<std::byte, 8> kArrBlkKeyVal{
    std::byte{0x14}, std::byte{0x6E}, std::byte{0x0B}, std::byte{0xE7},
    std::byte{0xAB}, std::byte{0xAC}, std::byte{0xD0}, std::byte{0xD6}};

auto fn_final_into(HashCtx& hash_ctx, std::vector<std::byte>& vec_out) -> void {
  HashDigest dig_buf{};
  hash_final(hash_ctx, dig_buf);
  const std::span<const std::byte> sp_digest{
      std::span<const std::byte>{dig_buf.arr_bytes}.first(dig_buf.st_size)};
  if (vec_out.size() != sp_digest.size()) {
    vec_out.resize(sp_digest.size());
  }
  std::ranges::copy(sp_digest, vec_out.begin());
}

auto fn_hash(HashKind e_kind, std::span<const std::byte> sp_a,
             std::span<const std::byte> sp_b = {})
    -> std::vector<std::byte> {
  HashHandle up_box{hash_new(e_kind)};
  hash_update(*up_box, sp_a);
  if (!sp_b.empty()) {
    hash_update(*up_box, sp_b);
  }
  std::vector<std::byte> vec_out{};
  fn_final_into(*up_box, vec_out);
  return vec_out;
}

[[nodiscard]] auto fn_cbc_dec_box(AesCtx& aes_ctx,
                                  std::span<const std::byte> sp_iv,
                                  std::span<const std::byte> sp_data)
    -> std::vector<std::byte> {
  if (sp_data.size() % kStAesBlock != 0) {
    return {};
  }
  std::vector<std::byte> vec_dec(sp_data.size());
  if (!sp_data.empty()) {
    aes_ecb_dec(aes_ctx, sp_data, vec_dec);
  }
  std::vector<std::byte> vec_out{};
  vec_out.reserve(sp_data.size());
  std::span<const std::byte> sp_prev{sp_iv};
  for (std::size_t st_off{0}; st_off < sp_data.size(); st_off += kStAesBlock) {
    const std::span<const std::byte> sp_cipher{
        sp_data.subspan(st_off, kStAesBlock)};
    const std::span<const std::byte> sp_plain{
        std::span<const std::byte>{vec_dec}.subspan(st_off, kStAesBlock)};
    std::ranges::transform(sp_plain, sp_prev, std::back_inserter(vec_out),
                           std::bit_xor<std::byte>{});
    sp_prev = sp_cipher;
  }
  return vec_out;
}

[[nodiscard]] auto fn_cbc_dec(std::span<const std::byte> sp_key,
                              std::span<const std::byte> sp_iv,
                              std::span<const std::byte> sp_data)
    -> std::vector<std::byte> {
  AesHandle up_aes{aes_new(sp_key)};
  if (up_aes == nullptr) {
    return {};
  }
  return fn_cbc_dec_box(*up_aes, sp_iv, sp_data);
}

[[nodiscard]] auto fn_pw16(std::string_view str_pw) -> std::vector<std::byte> {
  return fn_pw16_units(encode_utf16(str_pw));
}

[[nodiscard]] auto fn_u32(std::uint32_t u4_val) -> std::array<std::byte, 4> {
  return {static_cast<std::byte>(u4_val & 0xFF),
          static_cast<std::byte>((u4_val >> 8) & 0xFF),
          static_cast<std::byte>((u4_val >> 16) & 0xFF),
          static_cast<std::byte>((u4_val >> 24) & 0xFF)};
}

[[nodiscard]] auto fn_b64_value(char ch_in) -> int {
  if (ch_in >= 'A' && ch_in <= 'Z') {
    return ch_in - 'A';
  }
  if (ch_in >= 'a' && ch_in <= 'z') {
    return ch_in - 'a' + 26;
  }
  if (ch_in >= '0' && ch_in <= '9') {
    return ch_in - '0' + 52;
  }
  if (ch_in == '+') {
    return 62;
  }
  if (ch_in == '/') {
    return 63;
  }
  return -1;
}

[[nodiscard]] auto fn_b64_decode(std::string_view str_in)
    -> std::optional<std::vector<std::byte>> {
  std::string str_clean{};
  str_clean.reserve(str_in.size());
  for (const char ch_in : str_in) {
    if (ch_in != '\n' && ch_in != '\r' && ch_in != ' ' && ch_in != '\t') {
      str_clean.push_back(ch_in);
    }
  }
  if (str_clean.size() % 4 != 0) {
    return std::nullopt;
  }
  std::vector<std::byte> vec_out{};
  vec_out.reserve(str_clean.size() / 4 * 3);
  for (std::size_t st_i{0}; st_i < str_clean.size(); st_i += 4) {
    const int i4_a{fn_b64_value(str_clean[st_i])};
    const int i4_b{fn_b64_value(str_clean[st_i + 1])};
    const bool b_pad_c{str_clean[st_i + 2] == '='};
    const bool b_pad_d{str_clean[st_i + 3] == '='};
    const int i4_c{b_pad_c ? 0 : fn_b64_value(str_clean[st_i + 2])};
    const int i4_d{b_pad_d ? 0 : fn_b64_value(str_clean[st_i + 3])};
    if (i4_a < 0 || i4_b < 0 || i4_c < 0 || i4_d < 0) {
      return std::nullopt;
    }
    const std::uint32_t u4_word{(static_cast<std::uint32_t>(i4_a) << 18) |
                                (static_cast<std::uint32_t>(i4_b) << 12) |
                                (static_cast<std::uint32_t>(i4_c) << 6) |
                                static_cast<std::uint32_t>(i4_d)};
    vec_out.push_back(static_cast<std::byte>(u4_word >> 16));
    if (!b_pad_c) {
      vec_out.push_back(static_cast<std::byte>((u4_word >> 8) & 0xFF));
    }
    if (!b_pad_d) {
      vec_out.push_back(static_cast<std::byte>(u4_word & 0xFF));
    }
  }
  return vec_out;
}

struct AgilePlan {
  HashKind e_hash{HashKind::kSha512};
  std::uint32_t u4_spin{0};
  std::uint32_t u4_keybits{256};
  std::vector<std::byte> vec_pw_salt{};
  std::vector<std::byte> vec_key_salt{};
  std::vector<std::byte> vec_ver_in{};
  std::vector<std::byte> vec_ver_val{};
  std::vector<std::byte> vec_key_val{};
};

[[nodiscard]] auto fn_hash_kind(std::string_view str_name,
                                HashKind& e_out) -> bool {
  if (str_name == "SHA1") {
    e_out = HashKind::kSha1;
  } else if (str_name == "SHA256") {
    e_out = HashKind::kSha256;
  } else if (str_name == "SHA512") {
    e_out = HashKind::kSha512;
  } else {
    return false;
  }
  return true;
}

[[nodiscard]] auto fn_parse_agile(XmlCursor& cur_scan, AgilePlan& aplan_out)
    -> Result<void> {
  bool b_key{false};
  while (true) {
    const auto res_kind{xml_next(cur_scan)};
    if (!res_kind) {
      return std::unexpected{res_kind.error()};
    }
    if (*res_kind == XmlKind::kEnd) {
      break;
    }
    if (*res_kind != XmlKind::kElem) {
      continue;
    }
    const std::string_view str_name{xml_local_name(cur_scan)};
    if (str_name == "encryptedKey") {
      const auto opt_spin{xml_attr(cur_scan, "spinCount")};
      const auto opt_bits{xml_attr(cur_scan, "keyBits")};
      const auto opt_hash{xml_attr(cur_scan, "hashAlgorithm")};
      const auto opt_cipher{xml_attr(cur_scan, "cipherAlgorithm")};
      const auto opt_chain{xml_attr(cur_scan, "cipherChaining")};
      const auto opt_salt{xml_attr(cur_scan, "saltValue")};
      const auto opt_ver_in{xml_attr(cur_scan, "encryptedVerifierHashInput")};
      const auto opt_ver_val{xml_attr(cur_scan, "encryptedVerifierHashValue")};
      const auto opt_key_val{xml_attr(cur_scan, "encryptedKeyValue")};
      if (!opt_spin || !opt_bits || !opt_hash || !opt_salt || !opt_ver_in ||
          !opt_ver_val || !opt_key_val) {
        return fail(ErrorCode::kParse, "agile: encryptedKey attrs missing");
      }
      if (opt_cipher && *opt_cipher != "AES") {
        return fail(ErrorCode::kUnsupportedEncryption,
                    "agile: only AES supported");
      }
      if (opt_chain && *opt_chain != "ChainingModeCBC") {
        return fail(ErrorCode::kUnsupportedEncryption,
                    "agile: only CBC chaining supported");
      }
      if (!fn_hash_kind(*opt_hash, aplan_out.e_hash)) {
        return fail(ErrorCode::kUnsupportedEncryption,
                    "agile: hash algorithm unsupported");
      }
      const auto res_bits{std::from_chars(opt_bits->data(),
                                          std::to_address(opt_bits->end()),
                                          aplan_out.u4_keybits)};
      const auto res_spin{std::from_chars(opt_spin->data(),
                                          std::to_address(opt_spin->end()),
                                          aplan_out.u4_spin)};
      if (res_bits.ec != std::errc{} || res_spin.ec != std::errc{} ||
          (aplan_out.u4_keybits != 128 && aplan_out.u4_keybits != 192 &&
           aplan_out.u4_keybits != 256) ||
          hash_size(aplan_out.e_hash) < aplan_out.u4_keybits / 8 ||
          aplan_out.u4_spin > 10000000) {
        return fail(ErrorCode::kParse, "agile: bad spin/keyBits");
      }
      const auto opt_salt_raw{fn_b64_decode(*opt_salt)};
      const auto opt_ver_in_raw{fn_b64_decode(*opt_ver_in)};
      const auto opt_ver_val_raw{fn_b64_decode(*opt_ver_val)};
      const auto opt_key_val_raw{fn_b64_decode(*opt_key_val)};
      if (!opt_salt_raw || opt_salt_raw->size() != kStAesBlock ||
          !opt_ver_in_raw || !opt_ver_val_raw || !opt_key_val_raw ||
          opt_ver_in_raw->size() % kStAesBlock != 0 ||
          opt_ver_val_raw->size() % kStAesBlock != 0 ||
          opt_key_val_raw->size() % kStAesBlock != 0) {
        return fail(ErrorCode::kParse, "agile: bad base64 field");
      }
      aplan_out.vec_pw_salt = std::move(*opt_salt_raw);
      aplan_out.vec_ver_in = std::move(*opt_ver_in_raw);
      aplan_out.vec_ver_val = std::move(*opt_ver_val_raw);
      aplan_out.vec_key_val = std::move(*opt_key_val_raw);
      b_key = true;
    } else if (str_name == "keyData") {
      const auto opt_salt{xml_attr(cur_scan, "saltValue")};
      if (opt_salt) {
        const auto opt_salt_raw{fn_b64_decode(*opt_salt)};
        if (opt_salt_raw && opt_salt_raw->size() == kStAesBlock) {
          aplan_out.vec_key_salt = std::move(*opt_salt_raw);
        }
      }
    }
  }
  if (!b_key || aplan_out.vec_key_salt.empty()) {
    return fail(ErrorCode::kParse, "agile: descriptor incomplete");
  }
  return {};
}

struct StdPlan {
  std::uint32_t u4_keybits{128};
  std::vector<std::byte> vec_salt{};
  std::vector<std::byte> vec_verifier{};
  std::vector<std::byte> vec_ver_hash{};
};

[[nodiscard]] auto fn_parse_standard(std::span<const std::byte> sp_info,
                                     StdPlan& splan_out) -> Result<void> {
  if (sp_info.size() < 4 + 32 + 4 + 16 + 4 + 16 + 4 + 32) {
    return fail(ErrorCode::kParse, "standard: encryptioninfo short");
  }
  std::size_t st_pos{4};
  st_pos += 4;
  st_pos += 4;
  const std::uint32_t u4_alg_id{u4_at(sp_info, st_pos)};
  st_pos += 4;
  const std::uint32_t u4_alg_hash{u4_at(sp_info, st_pos)};
  st_pos += 4;
  const std::uint32_t u4_key_size{u4_at(sp_info, st_pos)};
  st_pos += 4 + 4 + 4 + 4;
  if (u4_alg_hash != 0x8004) {
    return fail(ErrorCode::kUnsupportedEncryption,
                "standard: only SHA-1 supported");
  }
  if (u4_alg_id == 0x660E) {
    splan_out.u4_keybits = 128;
  } else if (u4_alg_id == 0x660F) {
    splan_out.u4_keybits = 192;
  } else if (u4_alg_id == 0x6610) {
    splan_out.u4_keybits = 256;
  } else {
    return fail(ErrorCode::kUnsupportedEncryption,
                "standard: only AES supported");
  }
  if (u4_key_size != 0) {
    if (u4_key_size != 128 && u4_key_size != 192 && u4_key_size != 256) {
      return fail(ErrorCode::kUnsupportedEncryption,
                  "standard: bad key size");
    }
    splan_out.u4_keybits = u4_key_size;
  }
  while (st_pos + 2 <= sp_info.size() &&
         !(sp_info[st_pos] == std::byte{0} &&
           sp_info[st_pos + 1] == std::byte{0})) {
    st_pos += 2;
  }
  st_pos += 2;
  const std::size_t st_verifier{4 + 16 + 16 + 4 + 32};
  if (st_pos + st_verifier > sp_info.size()) {
    return fail(ErrorCode::kParse, "standard: verifier short");
  }
  const std::uint32_t u4_salt_size{u4_at(sp_info, st_pos)};
  if (u4_salt_size != 16) {
    return fail(ErrorCode::kParse, "standard: bad salt size");
  }
  splan_out.vec_salt.assign(
      sp_info.begin() + static_cast<std::ptrdiff_t>(st_pos) + 4,
      sp_info.begin() + static_cast<std::ptrdiff_t>(st_pos) + 4 + 16);
  splan_out.vec_verifier.assign(
      sp_info.begin() + static_cast<std::ptrdiff_t>(st_pos) + 20,
      sp_info.begin() + static_cast<std::ptrdiff_t>(st_pos) + 36);
  splan_out.vec_ver_hash.assign(
      sp_info.begin() + static_cast<std::ptrdiff_t>(st_pos) + 40,
      sp_info.begin() + static_cast<std::ptrdiff_t>(st_pos) + 72);
  return {};
}

[[nodiscard]] auto fn_spin_hash(HashKind e_hash, std::span<const std::byte> sp_pw,
                                std::span<const std::byte> sp_salt,
                                std::uint32_t u4_spin)
    -> std::vector<std::byte> {
  HashHandle up_box{hash_new(e_hash)};
  hash_update(*up_box, sp_salt);
  hash_update(*up_box, sp_pw);
  HashDigest dig_buf{};
  hash_final(*up_box, dig_buf);
  for (std::uint32_t u4_i{0}; u4_i < u4_spin; ++u4_i) {
    const auto arr_i{fn_u32(u4_i)};
    hash_update(*up_box, arr_i);
    hash_update(*up_box, std::span<const std::byte>{dig_buf.arr_bytes}.first(
                             dig_buf.st_size));
    hash_final(*up_box, dig_buf);
  }
  const std::span<const std::byte> sp_digest{
      std::span<const std::byte>{dig_buf.arr_bytes}.first(dig_buf.st_size)};
  return std::vector<std::byte>{sp_digest.begin(), sp_digest.end()};
}

[[nodiscard]] auto fn_block_key(HashKind e_hash,
                                std::span<const std::byte> sp_h,
                                std::size_t st_key,
                                std::span<const std::byte> sp_blk)
    -> std::vector<std::byte> {
  std::vector<std::byte> vec_k{fn_hash(e_hash, sp_h, sp_blk)};
  vec_k.resize(std::min(vec_k.size(), st_key));
  return vec_k;
}

[[nodiscard]] auto fn_agile_decrypt(const AgilePlan& aplan_source,
                                    std::span<const std::byte> sp_pkg,
                                    std::span<const std::byte> sp_pw16)
    -> Result<std::vector<std::byte>> {
  const std::vector<std::byte> vec_h{fn_spin_hash(aplan_source.e_hash, sp_pw16,
                                                  aplan_source.vec_pw_salt,
                                                  aplan_source.u4_spin)};
  const std::size_t st_key{aplan_source.u4_keybits / 8};

  const std::vector<std::byte> vec_ver_in{
      fn_cbc_dec(fn_block_key(aplan_source.e_hash, vec_h, st_key, kArrBlkVerIn),
                 aplan_source.vec_pw_salt, aplan_source.vec_ver_in)};
  const std::vector<std::byte> vec_hash_calc{
      fn_hash(aplan_source.e_hash, vec_ver_in)};
  const std::vector<std::byte> vec_ver_val{fn_cbc_dec(
      fn_block_key(aplan_source.e_hash, vec_h, st_key, kArrBlkVerVal),
      aplan_source.vec_pw_salt, aplan_source.vec_ver_val)};
  if (!std::ranges::equal(vec_hash_calc, vec_ver_val)) {
    return fail(ErrorCode::kWrongPassword, "xlsx: wrong password");
  }
  const std::vector<std::byte> vec_secret{fn_cbc_dec(
      fn_block_key(aplan_source.e_hash, vec_h, st_key, kArrBlkKeyVal),
      aplan_source.vec_pw_salt, aplan_source.vec_key_val)};

  if (sp_pkg.size() < 8) {
    return fail(ErrorCode::kParse, "agile: package header short");
  }
  std::uint64_t u8_total{0};
  for (std::size_t st_i{0}; st_i < 8; ++st_i) {
    u8_total |= static_cast<std::uint64_t>(
                    static_cast<std::uint8_t>(sp_pkg[st_i]))
                << (8 * st_i);
  }
  const std::span<const std::byte> sp_body{sp_pkg.subspan(8)};
  if (u8_total > sp_body.size() || sp_body.size() % kStAesBlock != 0) {
    return fail(ErrorCode::kParse, "agile: package length mismatch");
  }
  std::vector<std::byte> vec_out{};
  vec_out.reserve(u8_total);
  std::uint64_t u8_remaining{u8_total};
  AesHandle up_secret{aes_new(vec_secret)};
  if (up_secret == nullptr) {
    return fail(ErrorCode::kParse, "agile: bad decrypted key length");
  }
  for (std::size_t st_off{0}; st_off < sp_body.size(); st_off += kStSegment) {
    const std::size_t st_take{std::min(kStSegment, sp_body.size() - st_off)};
    const auto arr_idx{fn_u32(st_off / kStSegment)};
    const std::vector<std::byte> vec_iv_raw{
        fn_hash(aplan_source.e_hash, aplan_source.vec_key_salt, arr_idx)};
    const std::vector<std::byte> vec_plain{fn_cbc_dec_box(
        *up_secret, std::span<const std::byte>{vec_iv_raw}.first(kStAesBlock),
        sp_body.subspan(st_off, st_take))};
    const std::size_t st_keep{
        static_cast<std::size_t>(std::min<std::uint64_t>(u8_remaining,
                                                         vec_plain.size()))};
    vec_out.insert(vec_out.end(), vec_plain.begin(),
                   vec_plain.begin() + static_cast<std::ptrdiff_t>(st_keep));
    u8_remaining -= st_keep;
    if (u8_remaining == 0) {
      break;
    }
  }
  if (vec_out.size() != u8_total) {
    return fail(ErrorCode::kParse, "agile: package truncated");
  }
  return vec_out;
}

[[nodiscard]] auto fn_std_x2_expand(const std::vector<std::byte>& vec_hfinal,
                                    std::size_t st_key_len)
    -> std::vector<std::byte> {
  std::vector<std::byte> vec_x(64, std::byte{0x36});
  std::transform(vec_hfinal.begin(), vec_hfinal.end(), vec_x.begin(),
                 vec_x.begin(), std::bit_xor<std::byte>{});
  const std::vector<std::byte> vec_x1{fn_hash(HashKind::kSha1, vec_x)};
  std::vector<std::byte> vec_y(64, std::byte{0x5C});
  std::transform(vec_hfinal.begin(), vec_hfinal.end(), vec_y.begin(),
                 vec_y.begin(), std::bit_xor<std::byte>{});
  const std::vector<std::byte> vec_x2{fn_hash(HashKind::kSha1, vec_y)};
  std::vector<std::byte> vec_key{vec_x1};
  vec_key.insert(vec_key.end(), vec_x2.begin(), vec_x2.end());
  vec_key.resize(st_key_len);
  return vec_key;
}

[[nodiscard]] auto fn_std_key(std::span<const std::byte> sp_pw16,
                              std::span<const std::byte> sp_salt,
                              std::uint32_t u4_keybits)
    -> std::vector<std::byte> {
  const std::vector<std::byte> vec_h{
      fn_spin_hash(HashKind::kSha1, sp_pw16, sp_salt, kU4StdSpin)};
  const auto arr_zero{fn_u32(0)};
  const std::vector<std::byte> vec_hfinal{
      fn_hash(HashKind::kSha1, vec_h, arr_zero)};
  return fn_std_x2_expand(vec_hfinal, u4_keybits / 8);
}

[[nodiscard]] auto fn_standard_decrypt(const StdPlan& splan_source,
                                       std::span<const std::byte> sp_pkg,
                                       std::span<const std::byte> sp_pw16)
    -> Result<std::vector<std::byte>> {
  const std::vector<std::byte> vec_key{
      fn_std_key(sp_pw16, splan_source.vec_salt, splan_source.u4_keybits)};

  AesHandle up_aes{aes_new(vec_key)};
  if (up_aes == nullptr) {
    return fail(ErrorCode::kParse, "standard: bad key length");
  }
  std::vector<std::byte> vec_verifier(kStAesBlock);
  aes_ecb_dec(*up_aes, splan_source.vec_verifier, vec_verifier);
  const std::vector<std::byte> vec_hash_calc{
      fn_hash(HashKind::kSha1, vec_verifier)};
  std::vector<std::byte> vec_ver_hash(splan_source.vec_ver_hash.size());
  aes_ecb_dec(*up_aes, splan_source.vec_ver_hash, vec_ver_hash);
  if (!std::ranges::equal(
          vec_hash_calc,
          std::span<const std::byte>{vec_ver_hash}.first(20))) {
    return fail(ErrorCode::kWrongPassword, "xlsx: wrong password");
  }

  if (sp_pkg.size() < 8) {
    return fail(ErrorCode::kParse, "standard: package header short");
  }
  const std::uint32_t u4_total{u4_at(sp_pkg, 0)};
  const std::span<const std::byte> sp_body{sp_pkg.subspan(8)};
  if (u4_total > sp_body.size() || sp_body.size() % kStAesBlock != 0) {
    return fail(ErrorCode::kParse, "standard: package length mismatch");
  }
  std::vector<std::byte> vec_out(sp_body.size());
  aes_ecb_dec(*up_aes, sp_body, vec_out);
  vec_out.resize(u4_total);
  return vec_out;
}

}

auto ooxml_probe_kind(std::span<const std::byte> sp_info)
    -> Result<OoxmlCryptKind> {
  if (sp_info.size() < 8) {
    return fail(ErrorCode::kParse, "encryptioninfo short");
  }
  const std::uint16_t u2_major{u2_at(sp_info, 0)};
  const std::uint16_t u2_minor{u2_at(sp_info, 2)};
  if (u2_major == 4 && u2_minor == 4) {
    return OoxmlCryptKind::kAgile;
  }
  if ((u2_major == 3 || u2_major == 4) && u2_minor == 2) {
    return OoxmlCryptKind::kStandard;
  }
  std::array<char, 8> arr_major{};
  std::array<char, 8> arr_minor{};
  const auto res_major{std::to_chars(arr_major.data(),
                                      std::to_address(arr_major.end()),
                                      u2_major)};
  const auto res_minor{std::to_chars(arr_minor.data(),
                                      std::to_address(arr_minor.end()),
                                      u2_minor)};
  std::string str_ver{arr_major.data(),
                      static_cast<std::size_t>(res_major.ptr -
                                               arr_major.data())};
  str_ver.push_back('.');
  str_ver.append(arr_minor.data(),
                 static_cast<std::size_t>(res_minor.ptr - arr_minor.data()));
  return fail(ErrorCode::kUnsupportedEncryption,
              "unsupported EncryptionInfo version " + str_ver);
}

auto ooxml_decrypt(std::span<const std::byte> sp_info,
                   std::span<const std::byte> sp_pkg,
                   std::string_view str_password)
    -> Result<std::vector<std::byte>> {
  const auto res_kind{ooxml_probe_kind(sp_info)};
  if (!res_kind) {
    return std::unexpected{res_kind.error()};
  }
  if (str_password.empty()) {
    return fail(ErrorCode::kUnsupportedEncryption,
                "workbook is encrypted, password required");
  }
  const std::vector<std::byte> vec_pw{fn_pw16(str_password)};
  if (*res_kind == OoxmlCryptKind::kAgile) {
    const std::span<const std::byte> sp_xml{sp_info.subspan(8)};
    auto res_cur{xml_open(sp_xml)};
    if (!res_cur) {
      return std::unexpected{res_cur.error()};
    }
    AgilePlan aplan_info{};
    if (const auto res_walk{fn_parse_agile(*res_cur, aplan_info)}; !res_walk) {
      return std::unexpected{res_walk.error()};
    }
    return fn_agile_decrypt(aplan_info, sp_pkg, vec_pw);
  }
  StdPlan splan_info{};
  if (const auto res_parse{fn_parse_standard(sp_info, splan_info)};
      !res_parse) {
    return std::unexpected{res_parse.error()};
  }
  return fn_standard_decrypt(splan_info, sp_pkg, vec_pw);
}

auto ooxml_agile_key(std::span<const std::byte> sp_pw_salt,
                     std::string_view str_hash_name, std::uint32_t u4_spin,
                     std::uint32_t u4_keybits,
                     std::span<const std::byte> sp_enc_key_value,
                     std::string_view str_password)
    -> Result<std::vector<std::byte>> {
  HashKind e_hash{HashKind::kSha512};
  if (!fn_hash_kind(str_hash_name, e_hash)) {
    return fail(ErrorCode::kUnsupportedEncryption,
                "agile: hash algorithm unsupported");
  }
  if (u4_keybits != 128 && u4_keybits != 192 && u4_keybits != 256) {
    return fail(ErrorCode::kParse, "agile: bad keyBits");
  }
  if (hash_size(e_hash) < u4_keybits / 8) {
    return fail(ErrorCode::kParse, "agile: hash too short for keyBits");
  }
  if (sp_enc_key_value.size() % 16 != 0) {
    return fail(ErrorCode::kParse, "agile: bad encryptedKeyValue length");
  }
  if (str_password.empty()) {
    return fail(ErrorCode::kUnsupportedEncryption, "password required");
  }
  const std::vector<std::byte> vec_pw{fn_pw16(str_password)};
  const std::vector<std::byte> vec_h{fn_spin_hash(e_hash, vec_pw, sp_pw_salt,
                                                  u4_spin)};
  return fn_cbc_dec(
      fn_block_key(e_hash, vec_h, u4_keybits / 8, kArrBlkKeyVal),
      sp_pw_salt, sp_enc_key_value);
}

auto ooxml_standard_key(std::span<const std::byte> sp_salt,
                        std::uint32_t u4_keybits, std::string_view str_password)
    -> Result<std::vector<std::byte>> {
  if (u4_keybits != 128 && u4_keybits != 192 && u4_keybits != 256) {
    return fail(ErrorCode::kParse, "standard: bad key size");
  }
  if (str_password.empty()) {
    return fail(ErrorCode::kUnsupportedEncryption, "password required");
  }
  const std::vector<std::byte> vec_pw{fn_pw16(str_password)};
  return fn_std_key(vec_pw, sp_salt, u4_keybits);
}

}
