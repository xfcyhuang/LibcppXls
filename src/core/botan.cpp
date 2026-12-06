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
  const Botan::secure_vector<std::uint8_t> vec_out{ctx.up->final()};
  std::ranges::transform(vec_out, dig.arr.begin(),
                         [](std::uint8_t u1_v) -> std::byte {
                           return static_cast<std::byte>(u1_v);
                         });
  dig.st_size = vec_out.size();
}

}

namespace cppxls::core::botanc {

namespace {

using StreamPtr = std::unique_ptr<Botan::StreamCipher>;
using AesPtr = std::unique_ptr<Botan::BlockCipher>;

}

void* aes_new(const uint8_t* p_key, size_t st_key_len) {
  if (st_key_len != 16 && st_key_len != 24 && st_key_len != 32) {
    return nullptr;
  }
  AesPtr p_cipher{st_key_len == 16
                      ? Botan::BlockCipher::create("AES-128")
                      : (st_key_len == 24
                             ? Botan::BlockCipher::create("AES-192")
                             : Botan::BlockCipher::create("AES-256"))};
  if (p_cipher == nullptr) {
    return nullptr;
  }
  p_cipher->set_key(p_key, st_key_len);
  return new AesPtr{std::move(p_cipher)};
}

void aes_free(void* p_ctx) {
  delete static_cast<AesPtr*>(p_ctx);
}

void aes_ecb_dec(void* p_ctx, const uint8_t* p_in, uint8_t* p_out,
                 size_t st_blocks) {
  (*static_cast<AesPtr*>(p_ctx))->decrypt_n(p_in, p_out, st_blocks);
}

void aes_ecb_enc(void* p_ctx, const uint8_t* p_in, uint8_t* p_out,
                 size_t st_blocks) {
  (*static_cast<AesPtr*>(p_ctx))->encrypt_n(p_in, p_out, st_blocks);
}

void* rc4_new(const uint8_t* p_key, size_t st_key_len) {
  StreamPtr p_cipher{Botan::StreamCipher::create_or_throw("RC4")};
  p_cipher->set_key(p_key, st_key_len);
  return new StreamPtr{std::move(p_cipher)};
}

void rc4_free(void* p_ctx) {
  delete static_cast<StreamPtr*>(p_ctx);
}

void rc4_keystream(void* p_ctx, std::span<uint8_t> sp_out) {
  constexpr size_t kst_chunk{1024};
  StreamPtr& p_cipher{*static_cast<StreamPtr*>(p_ctx)};
  while (!sp_out.empty()) {
    const size_t st_take{std::min(sp_out.size(), kst_chunk)};
    const std::span sp_chunk{sp_out.first(st_take)};
    std::fill(sp_chunk.begin(), sp_chunk.end(), 0);
    p_cipher->cipher1(sp_chunk.data(), st_take);
    sp_out = sp_out.subspan(st_take);
  }
}

uint8_t rc4_next(void* p_ctx) {
  uint8_t u1_v{0};
  (*static_cast<StreamPtr*>(p_ctx))->cipher1(&u1_v, 1);
  return u1_v;
}

}
