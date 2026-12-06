#include "core/ooxml_crypt.hpp"

#include "core/botan.hpp"
#include "core/bytes.hpp"
#include "core/text.hpp"
#include "core/xml.hpp"

namespace cppxls::core {

namespace {

enum class HKind : std::uint8_t {
  eSha1,
  eSha256,
  eSha512,
};

constexpr std::size_t kSt_block{16};
constexpr std::size_t kSt_segment{4096};
constexpr std::uint32_t ku4_std_spin{50000};

constexpr std::array<std::byte, 8> karr_blk_ver_in{
    std::byte{0xFE}, std::byte{0xA7}, std::byte{0xD2}, std::byte{0x76},
    std::byte{0x3B}, std::byte{0x4B}, std::byte{0x9E}, std::byte{0x79}};
constexpr std::array<std::byte, 8> karr_blk_ver_val{
    std::byte{0xD7}, std::byte{0xAA}, std::byte{0x0F}, std::byte{0x6D},
    std::byte{0x30}, std::byte{0x61}, std::byte{0x34}, std::byte{0x4E}};
constexpr std::array<std::byte, 8> karr_blk_key_val{
    std::byte{0x14}, std::byte{0x6E}, std::byte{0x0B}, std::byte{0xE7},
    std::byte{0xAB}, std::byte{0xAC}, std::byte{0xD0}, std::byte{0xD6}};

struct HashFree {
  HKind e_kind{HKind::eSha1};

  auto operator()(void* p_ctx) const noexcept -> void {
    switch (e_kind) {
      case HKind::eSha256:
        botanc::sha256_free(p_ctx);
        break;
      case HKind::eSha512:
        botanc::sha512_free(p_ctx);
        break;
      case HKind::eSha1:
        botanc::sha1_free(p_ctx);
        break;
    }
  }
};

struct HashBox {
  std::unique_ptr<void, HashFree> up{};
  HKind e_kind{HKind::eSha1};
  std::size_t st_size{20};
};

[[nodiscard]] constexpr auto fn_hash_size(HKind e_kind) -> std::size_t {
  switch (e_kind) {
    case HKind::eSha256:
      return 32;
    case HKind::eSha512:
      return 64;
    case HKind::eSha1:
      break;
  }
  return 20;
}

[[nodiscard]] auto fn_hash_new(HKind e_kind) -> HashBox {
  HashBox box;
  box.e_kind = e_kind;
  switch (e_kind) {
    case HKind::eSha256:
      box.up = {botanc::sha256_new(), HashFree{HKind::eSha256}};
      box.st_size = 32;
      break;
    case HKind::eSha512:
      box.up = {botanc::sha512_new(), HashFree{HKind::eSha512}};
      box.st_size = 64;
      break;
    case HKind::eSha1:
      box.up = {botanc::sha1_new(), HashFree{HKind::eSha1}};
      break;
  }
  return box;
}

auto fn_hash_update(HashBox& box, std::span<const std::byte> sp_data)
    -> void {
  switch (box.e_kind) {
    case HKind::eSha1:
      botanc::sha1_update(box.up.get(),
                          reinterpret_cast<const std::uint8_t*>(sp_data.data()),
                          sp_data.size());
      break;
    case HKind::eSha256:
      botanc::sha256_update(box.up.get(),
                            reinterpret_cast<const std::uint8_t*>(
                                sp_data.data()),
                            sp_data.size());
      break;
    case HKind::eSha512:
      botanc::sha512_update(box.up.get(),
                            reinterpret_cast<const std::uint8_t*>(
                                sp_data.data()),
                            sp_data.size());
      break;
  }
}

[[nodiscard]] auto fn_hash_final(HashBox& box) -> std::vector<std::byte> {
  std::vector<std::byte> vec_out(box.st_size);
  switch (box.e_kind) {
    case HKind::eSha1:
      botanc::sha1_final(box.up.get(),
                         reinterpret_cast<std::uint8_t*>(vec_out.data()));
      break;
    case HKind::eSha256:
      botanc::sha256_final(box.up.get(),
                           reinterpret_cast<std::uint8_t*>(vec_out.data()));
      break;
    case HKind::eSha512:
      botanc::sha512_final(box.up.get(),
                           reinterpret_cast<std::uint8_t*>(vec_out.data()));
      break;
  }
  return vec_out;
}

[[nodiscard]] auto fn_hash(HKind e_kind,
                           std::span<const std::byte> sp_a,
                           std::span<const std::byte> sp_b = {})
    -> std::vector<std::byte> {
  HashBox box{fn_hash_new(e_kind)};
  fn_hash_update(box, sp_a);
  if (!sp_b.empty()) {
    fn_hash_update(box, sp_b);
  }
  return fn_hash_final(box);
}

struct AesFree {
  auto operator()(void* p_ctx) const noexcept -> void {
    botanc::aes_free(p_ctx);
  }
};

struct AesBox {
  std::unique_ptr<void, AesFree> up{};
};

[[nodiscard]] auto fn_aes_new(std::span<const std::byte> sp_key) -> AesBox {
  return AesBox{std::unique_ptr<void, AesFree>{
      botanc::aes_new(reinterpret_cast<const std::uint8_t*>(sp_key.data()),
                      sp_key.size())}};
}

auto fn_ecb_dec(AesBox& box, std::span<const std::byte> sp_in,
                std::byte* p_out) -> void {
  botanc::aes_ecb_dec(box.up.get(),
                      reinterpret_cast<const std::uint8_t*>(sp_in.data()),
                      reinterpret_cast<std::uint8_t*>(p_out),
                      sp_in.size() / kSt_block);
}

[[nodiscard]] auto fn_cbc_dec_box(AesBox& box,
                                  std::span<const std::byte> sp_iv,
                                  std::span<const std::byte> sp_data)
    -> std::vector<std::byte> {
  if (sp_data.size() % kSt_block != 0) {
    return {};
  }
  std::vector<std::byte> vec_dec(sp_data.size());
  if (!sp_data.empty()) {
    fn_ecb_dec(box, sp_data, vec_dec.data());
  }
  std::vector<std::byte> vec_out;
  vec_out.reserve(sp_data.size());
  std::span<const std::byte> sp_prev{sp_iv};
  for (std::size_t st_off{0}; st_off < sp_data.size(); st_off += kSt_block) {
    const std::span<const std::byte> sp_cipher{
        sp_data.subspan(st_off, kSt_block)};
    const std::span<const std::byte> sp_plain{
        std::span<const std::byte>{vec_dec}.subspan(st_off, kSt_block)};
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
  AesBox box{fn_aes_new(sp_key)};
  if (box.up == nullptr) {
    return {};
  }
  return fn_cbc_dec_box(box, sp_iv, sp_data);
}

[[nodiscard]] auto fn_pw16(std::string_view str_pw) -> std::vector<std::byte> {
  const std::u16string str16{encode_utf16(str_pw)};
  std::vector<std::byte> vec_out;
  vec_out.reserve(str16.size() * 2);
  for (const char16_t ch : str16) {
    vec_out.push_back(static_cast<std::byte>(ch & 0xFF));
    vec_out.push_back(static_cast<std::byte>((ch >> 8) & 0xFF));
  }
  return vec_out;
}

[[nodiscard]] auto fn_u32(std::uint32_t u4_val) -> std::array<std::byte, 4> {
  return {static_cast<std::byte>(u4_val & 0xFF),
          static_cast<std::byte>((u4_val >> 8) & 0xFF),
          static_cast<std::byte>((u4_val >> 16) & 0xFF),
          static_cast<std::byte>((u4_val >> 24) & 0xFF)};
}

[[nodiscard]] auto fn_b64_value(char ch) -> int {
  if (ch >= 'A' && ch <= 'Z') {
    return ch - 'A';
  }
  if (ch >= 'a' && ch <= 'z') {
    return ch - 'a' + 26;
  }
  if (ch >= '0' && ch <= '9') {
    return ch - '0' + 52;
  }
  if (ch == '+') {
    return 62;
  }
  if (ch == '/') {
    return 63;
  }
  return -1;
}

[[nodiscard]] auto fn_b64_decode(std::string_view str_in)
    -> std::optional<std::vector<std::byte>> {
  std::string str_clean;
  str_clean.reserve(str_in.size());
  for (const char ch : str_in) {
    if (ch != '\n' && ch != '\r' && ch != ' ' && ch != '\t') {
      str_clean.push_back(ch);
    }
  }
  if (str_clean.size() % 4 != 0) {
    return std::nullopt;
  }
  std::vector<std::byte> vec_out;
  vec_out.reserve(str_clean.size() / 4 * 3);
  for (std::size_t st_i{0}; st_i < str_clean.size(); st_i += 4) {
    const int i_a{fn_b64_value(str_clean[st_i])};
    const int i_b{fn_b64_value(str_clean[st_i + 1])};
    const bool b_pad_c{str_clean[st_i + 2] == '='};
    const bool b_pad_d{str_clean[st_i + 3] == '='};
    const int i_c{b_pad_c ? 0 : fn_b64_value(str_clean[st_i + 2])};
    const int i_d{b_pad_d ? 0 : fn_b64_value(str_clean[st_i + 3])};
    if (i_a < 0 || i_b < 0 || i_c < 0 || i_d < 0) {
      return std::nullopt;
    }
    const std::uint32_t ku4_word{(static_cast<std::uint32_t>(i_a) << 18) |
                                 (static_cast<std::uint32_t>(i_b) << 12) |
                                 (static_cast<std::uint32_t>(i_c) << 6) |
                                 static_cast<std::uint32_t>(i_d)};
    vec_out.push_back(static_cast<std::byte>(ku4_word >> 16));
    if (!b_pad_c) {
      vec_out.push_back(static_cast<std::byte>((ku4_word >> 8) & 0xFF));
    }
    if (!b_pad_d) {
      vec_out.push_back(static_cast<std::byte>(ku4_word & 0xFF));
    }
  }
  return vec_out;
}

struct AgilePlan {
  HKind e_hash{HKind::eSha512};
  std::uint32_t u4_spin{0};
  std::uint32_t u4_keybits{256};
  std::vector<std::byte> vec_pw_salt;
  std::vector<std::byte> vec_key_salt;
  std::vector<std::byte> vec_ver_in;
  std::vector<std::byte> vec_ver_val;
  std::vector<std::byte> vec_key_val;
};

[[nodiscard]] auto fn_hash_kind(std::string_view str_name,
                                HKind& e_out) -> bool {
  if (str_name == "SHA1") {
    e_out = HKind::eSha1;
  } else if (str_name == "SHA256") {
    e_out = HKind::eSha256;
  } else if (str_name == "SHA512") {
    e_out = HKind::eSha512;
  } else {
    return false;
  }
  return true;
}

[[nodiscard]] auto fn_parse_agile(XmlCursor& cur, AgilePlan& plan)
    -> Result<void> {
  bool b_key{false};
  while (true) {
    const auto res_kind{xml_next(cur)};
    if (!res_kind) {
      return std::unexpected{res_kind.error()};
    }
    if (*res_kind == XmlKind::eEnd) {
      break;
    }
    if (*res_kind != XmlKind::eElem) {
      continue;
    }
    const std::string_view str_name{xml_local_name(cur)};
    if (str_name == "encryptedKey") {
      const auto opt_spin{xml_attr(cur, "spinCount")};
      const auto opt_bits{xml_attr(cur, "keyBits")};
      const auto opt_hash{xml_attr(cur, "hashAlgorithm")};
      const auto opt_cipher{xml_attr(cur, "cipherAlgorithm")};
      const auto opt_chain{xml_attr(cur, "cipherChaining")};
      const auto opt_salt{xml_attr(cur, "saltValue")};
      const auto opt_ver_in{xml_attr(cur, "encryptedVerifierHashInput")};
      const auto opt_ver_val{xml_attr(cur, "encryptedVerifierHashValue")};
      const auto opt_key_val{xml_attr(cur, "encryptedKeyValue")};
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
      if (!fn_hash_kind(*opt_hash, plan.e_hash)) {
        return fail(ErrorCode::kUnsupportedEncryption,
                    "agile: hash algorithm unsupported");
      }
      const auto res_bits{std::from_chars(opt_bits->data(),
                                          std::to_address(opt_bits->end()),
                                          plan.u4_keybits)};
      const auto res_spin{std::from_chars(opt_spin->data(),
                                          std::to_address(opt_spin->end()),
                                          plan.u4_spin)};
      if (res_bits.ec != std::errc{} || res_spin.ec != std::errc{} ||
          (plan.u4_keybits != 128 && plan.u4_keybits != 192 &&
           plan.u4_keybits != 256) ||
          fn_hash_size(plan.e_hash) < plan.u4_keybits / 8 ||
          plan.u4_spin > 10000000) {
        return fail(ErrorCode::kParse, "agile: bad spin/keyBits");
      }
      const auto vec_salt{fn_b64_decode(*opt_salt)};
      const auto vec_ver_in{fn_b64_decode(*opt_ver_in)};
      const auto vec_ver_val{fn_b64_decode(*opt_ver_val)};
      const auto vec_key_val{fn_b64_decode(*opt_key_val)};
      if (!vec_salt || vec_salt->size() != kSt_block || !vec_ver_in ||
          !vec_ver_val || !vec_key_val ||
          vec_ver_in->size() % kSt_block != 0 ||
          vec_ver_val->size() % kSt_block != 0 ||
          vec_key_val->size() % kSt_block != 0) {
        return fail(ErrorCode::kParse, "agile: bad base64 field");
      }
      plan.vec_pw_salt = std::move(*vec_salt);
      plan.vec_ver_in = std::move(*vec_ver_in);
      plan.vec_ver_val = std::move(*vec_ver_val);
      plan.vec_key_val = std::move(*vec_key_val);
      b_key = true;
    } else if (str_name == "keyData") {
      const auto opt_salt{xml_attr(cur, "saltValue")};
      if (opt_salt) {
        const auto vec_salt{fn_b64_decode(*opt_salt)};
        if (vec_salt && vec_salt->size() == kSt_block) {
          plan.vec_key_salt = std::move(*vec_salt);
        }
      }
    }
  }
  if (!b_key || plan.vec_key_salt.empty()) {
    return fail(ErrorCode::kParse, "agile: descriptor incomplete");
  }
  return {};
}

struct StdPlan {
  std::uint32_t u4_keybits{128};
  std::vector<std::byte> vec_salt;
  std::vector<std::byte> vec_verifier;
  std::vector<std::byte> vec_ver_hash;
};

[[nodiscard]] auto fn_parse_standard(std::span<const std::byte> sp_info,
                                     StdPlan& plan) -> Result<void> {
  if (sp_info.size() < 4 + 32 + 4 + 16 + 4 + 16 + 4 + 32) {
    return fail(ErrorCode::kParse, "standard: encryptioninfo short");
  }
  std::size_t st_pos{4};
  st_pos += 4;
  st_pos += 4;
  const std::uint32_t ku4_alg_id{u4_at(sp_info, st_pos)};
  st_pos += 4;
  const std::uint32_t ku4_alg_hash{u4_at(sp_info, st_pos)};
  st_pos += 4;
  const std::uint32_t ku4_key_size{u4_at(sp_info, st_pos)};
  st_pos += 4 + 4 + 4 + 4;
  if (ku4_alg_hash != 0x8004) {
    return fail(ErrorCode::kUnsupportedEncryption,
                "standard: only SHA-1 supported");
  }
  if (ku4_alg_id == 0x660E) {
    plan.u4_keybits = 128;
  } else if (ku4_alg_id == 0x660F) {
    plan.u4_keybits = 192;
  } else if (ku4_alg_id == 0x6610) {
    plan.u4_keybits = 256;
  } else {
    return fail(ErrorCode::kUnsupportedEncryption,
                "standard: only AES supported");
  }
  if (ku4_key_size != 0) {
    if (ku4_key_size != 128 && ku4_key_size != 192 && ku4_key_size != 256) {
      return fail(ErrorCode::kUnsupportedEncryption,
                  "standard: bad key size");
    }
    plan.u4_keybits = ku4_key_size;
  }
  while (st_pos + 2 <= sp_info.size() &&
         !(sp_info[st_pos] == std::byte{0} &&
           sp_info[st_pos + 1] == std::byte{0})) {
    st_pos += 2;
  }
  st_pos += 2;
  const std::size_t kst_verifier{4 + 16 + 16 + 4 + 32};
  if (st_pos + kst_verifier > sp_info.size()) {
    return fail(ErrorCode::kParse, "standard: verifier short");
  }
  const std::uint32_t ku4_salt_size{u4_at(sp_info, st_pos)};
  if (ku4_salt_size != 16) {
    return fail(ErrorCode::kParse, "standard: bad salt size");
  }
  plan.vec_salt.assign(sp_info.begin() + static_cast<std::ptrdiff_t>(st_pos) + 4,
                       sp_info.begin() + static_cast<std::ptrdiff_t>(st_pos) +
                           4 + 16);
  plan.vec_verifier.assign(
      sp_info.begin() + static_cast<std::ptrdiff_t>(st_pos) + 20,
      sp_info.begin() + static_cast<std::ptrdiff_t>(st_pos) + 36);
  plan.vec_ver_hash.assign(
      sp_info.begin() + static_cast<std::ptrdiff_t>(st_pos) + 40,
      sp_info.begin() + static_cast<std::ptrdiff_t>(st_pos) + 72);
  return {};
}

auto fn_final_into(HashBox& box, std::vector<std::byte>& vec_out) -> void {
  if (vec_out.size() != box.st_size) {
    vec_out.resize(box.st_size);
  }
  switch (box.e_kind) {
    case HKind::eSha1:
      botanc::sha1_final(box.up.get(),
                         reinterpret_cast<std::uint8_t*>(vec_out.data()));
      break;
    case HKind::eSha256:
      botanc::sha256_final(box.up.get(),
                           reinterpret_cast<std::uint8_t*>(vec_out.data()));
      break;
    case HKind::eSha512:
      botanc::sha512_final(box.up.get(),
                           reinterpret_cast<std::uint8_t*>(vec_out.data()));
      break;
  }
}

[[nodiscard]] auto fn_spin_hash(HKind e_hash, std::span<const std::byte> sp_pw,
                                std::span<const std::byte> sp_salt,
                                std::uint32_t u4_spin)
    -> std::vector<std::byte> {
  HashBox box{fn_hash_new(e_hash)};
  fn_hash_update(box, sp_salt);
  fn_hash_update(box, sp_pw);
  std::vector<std::byte> vec_h{fn_hash_final(box)};
  std::vector<std::byte> vec_buf{vec_h};
  for (std::uint32_t u4_i{0}; u4_i < u4_spin; ++u4_i) {
    const auto arr_i{fn_u32(u4_i)};
    fn_hash_update(box, arr_i);
    fn_hash_update(box, vec_h);
    fn_final_into(box, vec_buf);
    vec_h.swap(vec_buf);
  }
  return vec_h;
}

[[nodiscard]] auto fn_key_bytes(std::span<const std::byte> sp_key,
                                std::size_t st_want) -> std::span<const std::byte> {
  return sp_key.first(std::min(sp_key.size(), st_want));
}

[[nodiscard]] auto fn_agile_decrypt(const AgilePlan& plan,
                                    std::span<const std::byte> sp_pkg,
                                    std::span<const std::byte> sp_pw16)
    -> Result<std::vector<std::byte>> {
  const std::vector<std::byte> vec_h{
      fn_spin_hash(plan.e_hash, sp_pw16, plan.vec_pw_salt, plan.u4_spin)};
  const std::size_t kst_key{plan.u4_keybits / 8};

  const std::vector<std::byte> vec_k1{fn_hash(
      plan.e_hash, vec_h, std::span<const std::byte>{karr_blk_ver_in})};
  const std::vector<std::byte> vec_ver_in{fn_cbc_dec(
      fn_key_bytes(vec_k1, kst_key), plan.vec_pw_salt, plan.vec_ver_in)};
  const std::vector<std::byte> vec_hash_calc{
      fn_hash(plan.e_hash, vec_ver_in)};
  const std::vector<std::byte> vec_k2{fn_hash(
      plan.e_hash, vec_h, std::span<const std::byte>{karr_blk_ver_val})};
  const std::vector<std::byte> vec_ver_val{fn_cbc_dec(
      fn_key_bytes(vec_k2, kst_key), plan.vec_pw_salt, plan.vec_ver_val)};
  if (!std::ranges::equal(vec_hash_calc, vec_ver_val)) {
    return fail(ErrorCode::kWrongPassword, "xlsx: wrong password");
  }
  const std::vector<std::byte> vec_k3{fn_hash(
      plan.e_hash, vec_h, std::span<const std::byte>{karr_blk_key_val})};
  const std::vector<std::byte> vec_secret{fn_cbc_dec(
      fn_key_bytes(vec_k3, kst_key), plan.vec_pw_salt, plan.vec_key_val)};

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
  if (u8_total > sp_body.size() || sp_body.size() % kSt_block != 0) {
    return fail(ErrorCode::kParse, "agile: package length mismatch");
  }
  std::vector<std::byte> vec_out;
  vec_out.reserve(u8_total);
  std::uint64_t u8_remaining{u8_total};
  AesBox box_secret{fn_aes_new(vec_secret)};
  if (box_secret.up == nullptr) {
    return fail(ErrorCode::kParse, "agile: bad decrypted key length");
  }
  for (std::size_t st_off{0}; st_off < sp_body.size(); st_off += kSt_segment) {
    const std::size_t kst_take{
        std::min(kSt_segment, sp_body.size() - st_off)};
    const auto arr_idx{fn_u32(st_off / kSt_segment)};
    const std::vector<std::byte> vec_iv_raw{
        fn_hash(plan.e_hash, plan.vec_key_salt, arr_idx)};
    const std::vector<std::byte> vec_plain{fn_cbc_dec_box(
        box_secret, std::span<const std::byte>{vec_iv_raw}.first(kSt_block),
        sp_body.subspan(st_off, kst_take))};
    const std::size_t kst_keep{
        static_cast<std::size_t>(std::min<std::uint64_t>(u8_remaining,
                                                         vec_plain.size()))};
    vec_out.insert(vec_out.end(), vec_plain.begin(),
                   vec_plain.begin() + static_cast<std::ptrdiff_t>(kst_keep));
    u8_remaining -= kst_keep;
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
  const std::vector<std::byte> vec_x1{fn_hash(HKind::eSha1, vec_x)};
  std::vector<std::byte> vec_y(64, std::byte{0x5C});
  std::transform(vec_hfinal.begin(), vec_hfinal.end(), vec_y.begin(),
                 vec_y.begin(), std::bit_xor<std::byte>{});
  const std::vector<std::byte> vec_x2{fn_hash(HKind::eSha1, vec_y)};
  std::vector<std::byte> vec_key{vec_x1};
  vec_key.insert(vec_key.end(), vec_x2.begin(), vec_x2.end());
  vec_key.resize(st_key_len);
  return vec_key;
}

[[nodiscard]] auto fn_standard_decrypt(const StdPlan& plan,
                                       std::span<const std::byte> sp_pkg,
                                       std::span<const std::byte> sp_pw16)
    -> Result<std::vector<std::byte>> {
  const std::vector<std::byte> vec_h{fn_spin_hash(
      HKind::eSha1, sp_pw16, plan.vec_salt, ku4_std_spin)};
  const auto arr_zero{fn_u32(0)};
  const std::vector<std::byte> vec_hfinal{
      fn_hash(HKind::eSha1, vec_h, arr_zero)};
  const std::vector<std::byte> vec_key{
      fn_std_x2_expand(vec_hfinal, plan.u4_keybits / 8)};

  AesBox box{fn_aes_new(vec_key)};
  if (box.up == nullptr) {
    return fail(ErrorCode::kParse, "standard: bad key length");
  }
  std::vector<std::byte> vec_verifier(kSt_block);
  fn_ecb_dec(box, plan.vec_verifier, vec_verifier.data());
  const std::vector<std::byte> vec_hash_calc{fn_hash(HKind::eSha1, vec_verifier)};
  std::vector<std::byte> vec_ver_hash(plan.vec_ver_hash.size());
  fn_ecb_dec(box, plan.vec_ver_hash, vec_ver_hash.data());
  if (!std::ranges::equal(
          vec_hash_calc,
          std::span<const std::byte>{vec_ver_hash}.first(20))) {
    return fail(ErrorCode::kWrongPassword, "xlsx: wrong password");
  }

  if (sp_pkg.size() < 8) {
    return fail(ErrorCode::kParse, "standard: package header short");
  }
  const std::uint32_t ku4_total{u4_at(sp_pkg, 0)};
  const std::span<const std::byte> sp_body{sp_pkg.subspan(8)};
  if (ku4_total > sp_body.size() || sp_body.size() % kSt_block != 0) {
    return fail(ErrorCode::kParse, "standard: package length mismatch");
  }
  std::vector<std::byte> vec_out(sp_body.size());
  fn_ecb_dec(box, sp_body, vec_out.data());
  vec_out.resize(ku4_total);
  return vec_out;
}

}

auto ooxml_probe_kind(std::span<const std::byte> sp_info)
    -> Result<OoxmlCryptKind> {
  if (sp_info.size() < 8) {
    return fail(ErrorCode::kParse, "encryptioninfo short");
  }
  const std::uint16_t ku2_major{u2_at(sp_info, 0)};
  const std::uint16_t ku2_minor{u2_at(sp_info, 2)};
  if (ku2_major == 4 && ku2_minor == 4) {
    return OoxmlCryptKind::eAgile;
  }
  if ((ku2_major == 3 || ku2_major == 4) && ku2_minor == 2) {
    return OoxmlCryptKind::eStandard;
  }
  std::array<char, 8> arr_major{};
  std::array<char, 8> arr_minor{};
  const auto res_major{std::to_chars(arr_major.data(),
                                      std::to_address(arr_major.end()),
                                      ku2_major)};
  const auto res_minor{std::to_chars(arr_minor.data(),
                                      std::to_address(arr_minor.end()),
                                      ku2_minor)};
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
  if (*res_kind == OoxmlCryptKind::eAgile) {
    const std::span<const std::byte> sp_xml{sp_info.subspan(8)};
    auto res_cur{xml_open(sp_xml)};
    if (!res_cur) {
      return std::unexpected{res_cur.error()};
    }
    AgilePlan plan;
    if (const auto res_walk{fn_parse_agile(*res_cur, plan)}; !res_walk) {
      return std::unexpected{res_walk.error()};
    }
    return fn_agile_decrypt(plan, sp_pkg, vec_pw);
  }
  StdPlan plan;
  if (const auto res_parse{fn_parse_standard(sp_info, plan)}; !res_parse) {
    return std::unexpected{res_parse.error()};
  }
  return fn_standard_decrypt(plan, sp_pkg, vec_pw);
}

auto ooxml_agile_key(std::span<const std::byte> sp_pw_salt,
                     std::string_view str_hash_name, std::uint32_t u4_spin,
                     std::uint32_t u4_keybits,
                     std::span<const std::byte> sp_enc_key_value,
                     std::string_view str_password)
    -> Result<std::vector<std::byte>> {
  HKind e_hash{HKind::eSha512};
  if (!fn_hash_kind(str_hash_name, e_hash)) {
    return fail(ErrorCode::kUnsupportedEncryption,
                "agile: hash algorithm unsupported");
  }
  if (u4_keybits != 128 && u4_keybits != 192 && u4_keybits != 256) {
    return fail(ErrorCode::kParse, "agile: bad keyBits");
  }
  if (fn_hash_size(e_hash) < u4_keybits / 8) {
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
  const std::size_t kst_key{u4_keybits / 8};
  const std::vector<std::byte> vec_k3{fn_hash(
      e_hash, vec_h, std::span<const std::byte>{karr_blk_key_val})};
  return fn_cbc_dec(fn_key_bytes(vec_k3, kst_key), sp_pw_salt,
                    sp_enc_key_value);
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
  const std::vector<std::byte> vec_h{
      fn_spin_hash(HKind::eSha1, vec_pw, sp_salt, ku4_std_spin)};
  const auto arr_zero{fn_u32(0)};
  const std::vector<std::byte> vec_hfinal{
      fn_hash(HKind::eSha1, vec_h, arr_zero)};
  return fn_std_x2_expand(vec_hfinal, u4_keybits / 8);
}

}
