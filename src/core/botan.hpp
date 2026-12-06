#pragma once

#include <stddef.h>
#include <stdint.h>
#include <span>

namespace cppxls::core::botanc {

[[nodiscard]] void* md5_new();
void md5_free(void* p_ctx);
void md5_update(void* p_ctx, const uint8_t* p_data, size_t st_len);
void md5_final(void* p_ctx, uint8_t* p_out16);

[[nodiscard]] void* sha1_new();
void sha1_free(void* p_ctx);
void sha1_update(void* p_ctx, const uint8_t* p_data, size_t st_len);
void sha1_final(void* p_ctx, uint8_t* p_out20);

[[nodiscard]] void* sha256_new();
void sha256_free(void* p_ctx);
void sha256_update(void* p_ctx, const uint8_t* p_data, size_t st_len);
void sha256_final(void* p_ctx, uint8_t* p_out32);

[[nodiscard]] void* sha512_new();
void sha512_free(void* p_ctx);
void sha512_update(void* p_ctx, const uint8_t* p_data, size_t st_len);
void sha512_final(void* p_ctx, uint8_t* p_out64);

[[nodiscard]] void* aes_new(const uint8_t* p_key, size_t st_key_len);
void aes_free(void* p_ctx);
void aes_ecb_dec(void* p_ctx, const uint8_t* p_in, uint8_t* p_out,
                 size_t st_blocks);
void aes_ecb_enc(void* p_ctx, const uint8_t* p_in, uint8_t* p_out,
                 size_t st_blocks);

[[nodiscard]] void* rc4_new(const uint8_t* p_key, size_t st_key_len);
void rc4_free(void* p_ctx);
void rc4_keystream(void* p_ctx, std::span<uint8_t> sp_out);
[[nodiscard]] uint8_t rc4_next(void* p_ctx);

}
