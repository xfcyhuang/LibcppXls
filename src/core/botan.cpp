module;
#include "botan_all.h"
#include <algorithm>
#include <array>
#include <memory>
#include <string_view>

module cppxls.core;

import std;

namespace cppxls::core {

struct HashCtx {
  std::unique_ptr<Botan::HashFunction> up{};
};

namespace {

struct HashSpec {
  std::string_view str_name{};
  std::size_t st_size{0};
};

constexpr std::array karr_hash_spec{
    HashSpec{"MD5", 16}, HashSpec{"SHA-1", 20}, HashSpec{"SHA-256", 32},
    HashSpec{"SHA-512", 64}};

static_assert(karr_hash_spec.size() ==
              static_cast<std::size_t>(HashKind::kSha512) + 1);

[[nodiscard]] auto fn_hash_spec(HashKind e_kind) -> const HashSpec& {
  return karr_hash_spec[static_cast<std::size_t>(e_kind)];
}

}

auto HashCtxFree::operator()(HashCtx* p_ctx) const noexcept -> void {
  delete p_ctx;
}

auto hash_size(HashKind e_kind) -> std::size_t {
  return fn_hash_spec(e_kind).st_size;
}

auto hash_new(HashKind e_kind) -> HashHandle {
  return HashHandle{new HashCtx{
      Botan::HashFunction::create_or_throw(fn_hash_spec(e_kind).str_name)}};
}

auto hash_update(HashCtx& ctx, std::span<const std::byte> sp_data) -> void {
  ctx.up->update(reinterpret_cast<const std::uint8_t*>(sp_data.data()),
                 sp_data.size());
}

auto hash_final(HashCtx& ctx, HashDigest& dig) -> void {
  dig.st_size = ctx.up->output_length();
  ctx.up->final(reinterpret_cast<std::uint8_t*>(dig.arr.data()));
}

struct AesCtx {
  std::unique_ptr<Botan::BlockCipher> up{};
};

struct Rc4Ctx {
  std::unique_ptr<Botan::StreamCipher> up{};
};

auto AesCtxFree::operator()(AesCtx* p_ctx) const noexcept -> void {
  delete p_ctx;
}

auto Rc4CtxFree::operator()(Rc4Ctx* p_ctx) const noexcept -> void {
  delete p_ctx;
}

auto aes_new(std::span<const std::byte> sp_key) -> AesHandle {
  if (sp_key.size() != 16 && sp_key.size() != 24 && sp_key.size() != 32) {
    return AesHandle{};
  }
  AesHandle up_ctx{new AesCtx{
      sp_key.size() == 16
          ? Botan::BlockCipher::create("AES-128")
          : (sp_key.size() == 24 ? Botan::BlockCipher::create("AES-192")
                                 : Botan::BlockCipher::create("AES-256"))}};
  if (up_ctx->up == nullptr) {
    return AesHandle{};
  }
  up_ctx->up->set_key(reinterpret_cast<const std::uint8_t*>(sp_key.data()),
                      sp_key.size());
  return up_ctx;
}

auto aes_ecb_dec(AesCtx& ctx, std::span<const std::byte> sp_in,
                 std::span<std::byte> sp_out) -> void {
  ctx.up->decrypt_n(reinterpret_cast<const std::uint8_t*>(sp_in.data()),
                    reinterpret_cast<std::uint8_t*>(sp_out.data()),
                    sp_in.size() / 16);
}

auto aes_ecb_enc(AesCtx& ctx, std::span<const std::byte> sp_in,
                 std::span<std::byte> sp_out) -> void {
  ctx.up->encrypt_n(reinterpret_cast<const std::uint8_t*>(sp_in.data()),
                    reinterpret_cast<std::uint8_t*>(sp_out.data()),
                    sp_in.size() / 16);
}

auto rc4_new(std::span<const std::byte> sp_key) -> Rc4Handle {
  Rc4Handle up_ctx{new Rc4Ctx{Botan::StreamCipher::create_or_throw("RC4")}};
  up_ctx->up->set_key(reinterpret_cast<const std::uint8_t*>(sp_key.data()),
                      sp_key.size());
  return up_ctx;
}

auto rc4_keystream(Rc4Ctx& ctx, std::span<std::uint8_t> sp_out) -> void {
  constexpr std::size_t kst_chunk{1024};
  while (!sp_out.empty()) {
    const std::size_t st_take{std::min(sp_out.size(), kst_chunk)};
    const std::span<std::uint8_t> sp_chunk{sp_out.first(st_take)};
    std::fill(sp_chunk.begin(), sp_chunk.end(), 0);
    ctx.up->cipher1(sp_chunk.data(), st_take);
    sp_out = sp_out.subspan(st_take);
  }
}

auto rc4_next(Rc4Ctx& ctx) -> std::uint8_t {
  std::uint8_t u1_v{0};
  ctx.up->cipher1(&u1_v, 1);
  return u1_v;
}

}
