#pragma once

import std;

#include "core/cell.hpp"
#include "core/error.hpp"
#include "ro/value.hpp"
#include "xls/reader.hpp"
#include "xlsx/seq.hpp"

namespace cppxls::ro {

enum class SheetKind : std::uint8_t {
  eWork,
  eDialog,
  eMacro,
  eChart,
  eOther,
};

enum class SheetVisible : std::uint8_t {
  eVisible,
  eHidden,
  eVeryHidden,
};

struct SheetMeta {
  std::string_view str_name{};
  SheetKind e_kind{SheetKind::eWork};
  SheetVisible e_visible{SheetVisible::eVisible};
};

struct ReadOpts {
  bool b_skip_empty_area{true};
  std::optional<std::size_t> opt_nrows{};
  bool b_formulas{false};
};

struct SheetGrid {
  std::uint32_t u4_r0{0};
  std::uint32_t u4_c0{0};
  std::uint32_t u4_r1{0};
  std::uint32_t u4_c1{0};
  std::vector<std::vector<CellValue>> vec_rows{};
  std::vector<core::MergeRange> vec_merges{};
  std::vector<std::vector<std::string>> vec_formulas{};

  [[nodiscard]] auto height() const -> std::size_t {
    return vec_rows.size();
  }

  [[nodiscard]] auto width() const -> std::size_t {
    return vec_rows.empty() ? std::size_t{0} : vec_rows.front().size();
  }

  // 前置条件：st_row < height() 且 st_col < width()（越界为调用方契约违约，
  // 走受检 at() 抛出而非返回错误码）
  [[nodiscard]] auto cell(std::size_t st_row, std::size_t st_col) const
      -> const CellValue& {
    return vec_rows.at(st_row).at(st_col);
  }
};

class RowIter {
public:
  RowIter(RowIter&&) noexcept = default;
  RowIter& operator=(RowIter&&) noexcept = default;
  RowIter(const RowIter&) = delete;
  RowIter& operator=(const RowIter&) = delete;

  [[nodiscard]] auto next()
      -> core::Result<std::optional<std::span<const CellValue>>>;

  [[nodiscard]] auto row_index() const -> std::uint32_t {
    return u4_row_index;
  }

private:
  friend class Reader;
  RowIter() = default;

  std::optional<xlsx::SeqStream> opt_stream{};
  std::vector<CellValue> vec_row{};
  CellValue val_pending{};
  std::uint32_t u4_pending_row{0};
  std::uint32_t u4_pending_col{0};
  std::uint32_t u4_row_cur{0};
  std::uint32_t u4_row_next{0};
  std::uint32_t u4_row_index{0};
  bool b_pending{false};
  bool b_active{false};
  bool b_flush{false};
  bool b_done{false};
};

// read()/iter_rows() 逻辑上为只读，但首次访问按惰性缓存写入（mutable
// vec_cache_）——同一 Reader 实例的并发调用无同步，为数据竞争（UB）；
// 跨线程须各自持有 Reader 或外部串行化。
class Reader {
public:
  Reader(Reader&&) noexcept = default;
  Reader& operator=(Reader&&) noexcept = default;
  Reader(const Reader&) = delete;
  Reader& operator=(const Reader&) = delete;

  [[nodiscard]] static auto open_file(const std::filesystem::path& pth_file,
                                      std::string_view str_password = {})
      -> core::Result<Reader>;

  [[nodiscard]] static auto open_buffer(std::span<const std::byte> sp_data,
                                        std::string_view str_password = {})
      -> core::Result<Reader>;

  [[nodiscard]] static auto open_owned(std::vector<std::byte> vec_data,
                                       std::string_view str_password = {})
      -> core::Result<Reader>;

  [[nodiscard]] auto sheet_count() const -> std::size_t {
    return wb_.vec_sheets.size();
  }

  [[nodiscard]] auto sheet_names() const -> std::vector<std::string_view>;

  [[nodiscard]] auto sheets_metadata() const -> std::vector<SheetMeta>;

  [[nodiscard]] auto sheet_by_name(std::string_view str_name) const
      -> core::Result<std::size_t>;

  [[nodiscard]] auto active_sheet() const -> std::size_t {
    return wb_.u2_active_sheet;
  }

  [[nodiscard]] auto b_xlsx() const -> bool { return wb_.b_xlsx; }

  [[nodiscard]] auto read(std::size_t st_idx,
                          const ReadOpts& opts = {}) const
      -> core::Result<SheetGrid>;

  [[nodiscard]] auto iter_rows(std::size_t st_idx) const
      -> core::Result<RowIter>;

private:
  explicit Reader(xls::Workbook wb);

  [[nodiscard]] auto fn_ensure(std::size_t st_idx) const
      -> core::Result<const xls::Worksheet*>;

  xls::Workbook wb_{};
  mutable std::vector<std::optional<xls::Worksheet>> vec_cache_{};
};

}
