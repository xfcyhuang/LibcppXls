export module cppxls.formula;

import std;
import cppxls.core;

export namespace cppxls::formula {

struct RpnText {
  std::string str_formula{};
  std::uint32_t u4_base_row{0};
  std::uint32_t u4_base_col{0};
  bool b_shared{false};
};

[[nodiscard]] auto decode_rpn(std::span<const std::byte> sp_rpn,
                              std::uint32_t u4_row, std::uint32_t u4_col,
                              bool b_biff5,
                              std::span<const std::byte> sp_array = {},
                              std::uint16_t u2_codepage = 0)
    -> std::optional<RpnText>;

[[nodiscard]] auto decode_rpn_member(
    std::span<const std::byte> sp_rpn, std::uint32_t u4_row,
    std::uint32_t u4_col, std::uint32_t u4_base_row,
    std::uint32_t u4_base_col, bool b_biff5, std::uint16_t u2_codepage,
    std::span<const std::byte> sp_array = {}) -> std::optional<RpnText>;

[[nodiscard]] auto encode_rpn(std::string_view str_formula)
    -> core::Result<std::vector<std::byte>>;

[[nodiscard]] auto function_name(std::uint16_t u2_index)
    -> std::optional<std::string_view>;

[[nodiscard]] auto function_index(std::string_view str_name)
    -> std::optional<std::uint16_t>;
}
