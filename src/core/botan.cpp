module;
#include "botan_all.h"
#include <algorithm>
#include <memory>

module cppxls.core;

import std;

namespace cppxls::core::botanc {

namespace {

using HashPtr = std::unique_ptr<Botan::HashFunction>;
using StreamPtr = std::unique_ptr<Botan::StreamCipher>;
using AesPtr = std::unique_ptr<Botan::BlockCipher>;

}

void* sha256_new() {
  return new HashPtr{Botan::HashFunction::create_or_throw("SHA-256")};
}

void sha256_free(void* p_ctx) {
  delete static_cast<HashPtr*>(p_ctx);
}

void sha256_update(void* p_ctx, const uint8_t* p_data, size_t st_len) {
  (*static_cast<HashPtr*>(p_ctx))->update(p_data, st_len);
}

void sha256_final(void* p_ctx, uint8_t* p_out32) {
  const Botan::secure_vector<uint8_t> vec_out{
      (*static_cast<HashPtr*>(p_ctx))->final()};
  std::copy(vec_out.begin(), vec_out.end(), p_out32);
}

void* sha512_new() {
  return new HashPtr{Botan::HashFunction::create_or_throw("SHA-512")};
}

void sha512_free(void* p_ctx) {
  delete static_cast<HashPtr*>(p_ctx);
}

void sha512_update(void* p_ctx, const uint8_t* p_data, size_t st_len) {
  (*static_cast<HashPtr*>(p_ctx))->update(p_data, st_len);
}

void sha512_final(void* p_ctx, uint8_t* p_out64) {
  const Botan::secure_vector<uint8_t> vec_out{
      (*static_cast<HashPtr*>(p_ctx))->final()};
  std::copy(vec_out.begin(), vec_out.end(), p_out64);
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

void* md5_new() {
  return new HashPtr{Botan::HashFunction::create_or_throw("MD5")};
}

void md5_free(void* p_ctx) {
  delete static_cast<HashPtr*>(p_ctx);
}

void md5_update(void* p_ctx, const uint8_t* p_data, size_t st_len) {
  (*static_cast<HashPtr*>(p_ctx))->update(p_data, st_len);
}

void md5_final(void* p_ctx, uint8_t* p_out16) {
  const Botan::secure_vector<uint8_t> vec_out{
      (*static_cast<HashPtr*>(p_ctx))->final()};
  std::copy(vec_out.begin(), vec_out.end(), p_out16);
}

void* sha1_new() {
  return new HashPtr{Botan::HashFunction::create_or_throw("SHA-1")};
}

void sha1_free(void* p_ctx) {
  delete static_cast<HashPtr*>(p_ctx);
}

void sha1_update(void* p_ctx, const uint8_t* p_data, size_t st_len) {
  (*static_cast<HashPtr*>(p_ctx))->update(p_data, st_len);
}

void sha1_final(void* p_ctx, uint8_t* p_out20) {
  const Botan::secure_vector<uint8_t> vec_out{
      (*static_cast<HashPtr*>(p_ctx))->final()};
  std::copy(vec_out.begin(), vec_out.end(), p_out20);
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
