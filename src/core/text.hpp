#pragma once

import std;

namespace cppxls::core {

auto utf8_push(std::string& str_out, std::uint32_t u4_cp) -> void;

auto latin1_push(std::string& str_out, std::uint8_t u1_ch) -> void;

auto ansi_push(std::string& str_out, std::uint8_t u1_ch,
               std::uint16_t u2_codepage) -> void;

[[nodiscard]] auto decode_utf16_span(std::span<const std::byte> sp_raw)
    -> std::string;

[[nodiscard]] auto decode_latin1_span(std::span<const std::byte> sp_raw)
    -> std::string;

[[nodiscard]] auto decode_8bit_span(std::span<const std::byte> sp_raw,
                                    std::uint16_t u2_codepage)
    -> std::string;

[[nodiscard]] auto encode_utf16(std::string_view str_in) -> std::u16string;

auto encode_utf16_to(std::u16string& str16_out, std::string_view str_in)
    -> void;

[[nodiscard]] auto utf8_valid(std::string_view str_in) -> bool;

auto strip_trailing_nulls(std::string& str_io) -> void;

}
