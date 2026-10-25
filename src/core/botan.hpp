#pragma once

#include <stddef.h>
#include <stdint.h>

namespace cppxls::core::botanc {

[[nodiscard]] void* md5_new();
void md5_free(void* p_ctx);
void md5_update(void* p_ctx, const uint8_t* p_data, size_t st_len);
void md5_final(void* p_ctx, uint8_t* p_out16);

[[nodiscard]] void* sha1_new();
void sha1_free(void* p_ctx);
void sha1_update(void* p_ctx, const uint8_t* p_data, size_t st_len);
void sha1_final(void* p_ctx, uint8_t* p_out20);

[[nodiscard]] void* rc4_new(const uint8_t* p_key, size_t st_key_len);
void rc4_free(void* p_ctx);
void rc4_keystream(void* p_ctx, uint8_t* p_out, size_t st_len);
[[nodiscard]] uint8_t rc4_next(void* p_ctx);

}
