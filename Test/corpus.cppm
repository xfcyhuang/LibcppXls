export module cppxls.test.corpus;

import std;
import cppxls.core;
import cppxls.test.fixture;

export namespace cppxls::test {

enum class CorpusShape : std::uint8_t {
  kDense,
  kSst,
  kSparse,
  kRich,
};

enum class CorpusScale : std::uint8_t {
  kS,
  kM,
  kL,
};

struct CorpusParams {
  std::size_t st_unique{0};
  std::size_t st_runs{8};
  std::size_t st_rows{0};
  std::size_t st_cells{0};
  std::uint32_t u4_row_max{0};
  std::size_t st_cols{8};
};

auto corpus_params(CorpusShape e_shape, CorpusScale e_scale, bool b_xlsx)
    -> CorpusParams;
auto corpus_padded_num(std::size_t st_v, int i4_width) -> std::string;
auto corpus_text_sst(std::size_t st_index) -> std::string;
auto corpus_text_run(std::size_t st_index, std::size_t st_run) -> std::string;

auto corpus_strings(const CorpusParams& params_source, bool b_rich)
    -> std::vector<std::string>;

struct CorpusCell {
  std::uint32_t u4_row{0};
  std::uint32_t u4_col{0};
  std::size_t st_sst{0};
  double fp8_value{0.0};
  bool b_text{false};
};

auto corpus_cells(CorpusShape e_shape, const CorpusParams& params_source)
    -> std::vector<CorpusCell>;
auto corpus_num_text(double fp8_v) -> std::string;
auto corpus_u32_text(std::uint32_t u4_v) -> std::string;
auto corpus_col_name(std::uint32_t u4_col) -> std::string;

auto make_corpus_xlsx(CorpusShape e_shape, const CorpusParams& params_source)
    -> std::vector<std::byte>;

auto corpus_xl_entry(const std::string& str_s, std::size_t st_runs)
    -> std::vector<std::byte>;

auto make_corpus_xls(CorpusShape e_shape, const CorpusParams& params_source)
    -> core::Result<std::vector<std::byte>>;

}
