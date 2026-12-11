module cppxls.test.corpus;

import std;
import cppxls.core;
import cppxls.ole;
import cppxls.test.fixture;

namespace cppxls::test {

auto corpus_params(CorpusShape e_shape, CorpusScale e_scale, bool b_xlsx)
    -> CorpusParams {
  CorpusParams params_out{};
  switch (e_shape) {
    case CorpusShape::kDense:
      params_out.st_rows = e_scale == CorpusScale::kS  ? 2500
                       : e_scale == CorpusScale::kM ? 10000
                                                    : 40000;
      break;
    case CorpusShape::kSst:
      params_out.st_unique = e_scale == CorpusScale::kS   ? 4096
                             : e_scale == CorpusScale::kM ? 32768
                                                          : 262144;
      params_out.st_rows = params_out.st_unique / 4;
      break;
    case CorpusShape::kSparse:
      params_out.st_cells = e_scale == CorpusScale::kS  ? 16
                        : e_scale == CorpusScale::kM ? 64
                                                     : 256;
      params_out.u4_row_max =
          e_scale == CorpusScale::kS  ? 16384
          : e_scale == CorpusScale::kM ? (b_xlsx ? 262144u : 65536u)
                                       : (b_xlsx ? 1048576u : 65536u);
      break;
    case CorpusShape::kRich:
      params_out.st_unique = e_scale == CorpusScale::kS   ? 512
                             : e_scale == CorpusScale::kM ? 4096
                                                          : 32768;
      params_out.st_rows = params_out.st_unique / 8;
      break;
  }
  return params_out;
}

auto corpus_padded_num(std::size_t st_v, int i4_width) -> std::string {
  std::array<char, 24> arr_buf{};
  const auto res_fmt{std::to_chars(arr_buf.data(),
                                   std::to_address(arr_buf.end()), st_v)};
  std::string str_v{arr_buf.data(), res_fmt.ptr};
  if (str_v.size() < static_cast<std::size_t>(i4_width)) {
    str_v.insert(0, static_cast<std::size_t>(i4_width) - str_v.size(), '0');
  }
  return str_v;
}

auto corpus_text_sst(std::size_t st_index) -> std::string {
  return "S-" + corpus_padded_num(st_index, 6) + "-abcdefghijklmnop";
}

auto corpus_text_run(std::size_t st_index, std::size_t st_run) -> std::string {
  return "R" + corpus_padded_num(st_run, 2) + corpus_padded_num(st_index, 6);
}

auto corpus_strings(const CorpusParams& params_source, bool b_rich)
    -> std::vector<std::string> {
  std::vector<std::string> vec_out{};
  vec_out.reserve(params_source.st_unique);
  for (std::size_t st_i{0}; st_i < params_source.st_unique; ++st_i) {
    std::string str_s{};
    if (b_rich) {
      for (std::size_t st_r{0}; st_r < params_source.st_runs; ++st_r) {
        str_s += corpus_text_run(st_i, st_r);
      }
    } else {
      str_s = corpus_text_sst(st_i);
    }
    vec_out.push_back(std::move(str_s));
  }
  return vec_out;
}

auto corpus_cells(CorpusShape e_shape, const CorpusParams& params_source)
    -> std::vector<CorpusCell> {
  std::vector<CorpusCell> vec_out{};
  if (e_shape == CorpusShape::kSparse) {
    vec_out.reserve(params_source.st_cells);
    for (std::size_t st_i{0}; st_i < params_source.st_cells; ++st_i) {
      CorpusCell ccell_out{};
      ccell_out.u4_row =
          params_source.st_cells == 1
              ? params_source.u4_row_max - 1
              : static_cast<std::uint32_t>(
                    st_i *
                    (static_cast<std::uint64_t>(params_source.u4_row_max) - 1) /
                    (params_source.st_cells - 1));
      ccell_out.u4_col =
          static_cast<std::uint32_t>(st_i % params_source.st_cols);
      ccell_out.fp8_value = static_cast<double>(st_i) + 0.5;
      vec_out.push_back(ccell_out);
    }
    return vec_out;
  }
  vec_out.reserve(params_source.st_rows * params_source.st_cols);
  for (std::size_t st_r{0}; st_r < params_source.st_rows; ++st_r) {
    for (std::size_t st_c{0}; st_c < params_source.st_cols; ++st_c) {
      CorpusCell ccell_out{};
      ccell_out.u4_row = static_cast<std::uint32_t>(st_r);
      ccell_out.u4_col = static_cast<std::uint32_t>(st_c);
      if (e_shape == CorpusShape::kSst || e_shape == CorpusShape::kRich) {
        ccell_out.st_sst =
            (st_r * params_source.st_cols + st_c) % params_source.st_unique;
        ccell_out.b_text = true;
      } else {
        ccell_out.fp8_value =
            static_cast<double>(st_r * params_source.st_cols + st_c) + 0.5;
      }
      vec_out.push_back(ccell_out);
    }
  }
  return vec_out;
}

auto corpus_num_text(double fp8_v) -> std::string {
  std::array<char, 32> arr_buf{};
  const auto res_fmt{std::to_chars(arr_buf.data(),
                                   std::to_address(arr_buf.end()), fp8_v)};
  return std::string{arr_buf.data(), res_fmt.ptr};
}

auto corpus_u32_text(std::uint32_t u4_v) -> std::string {
  std::array<char, 16> arr_buf{};
  const auto res_fmt{std::to_chars(arr_buf.data(),
                                   std::to_address(arr_buf.end()), u4_v)};
  return std::string{arr_buf.data(), res_fmt.ptr};
}

auto corpus_col_name(std::uint32_t u4_col) -> std::string {
  return std::string{static_cast<char>('A' + u4_col)};
}

auto make_corpus_xlsx(CorpusShape e_shape, const CorpusParams& params_source)
    -> std::vector<std::byte> {
  const std::vector<CorpusCell> vec_cells{corpus_cells(e_shape, params_source)};
  std::string str_data{"<sheetData>"};
  std::uint32_t u4_row_prev{static_cast<std::uint32_t>(-1)};
  for (const CorpusCell& ccell_cur : vec_cells) {
    if (ccell_cur.u4_row != u4_row_prev) {
      if (u4_row_prev != static_cast<std::uint32_t>(-1)) {
        str_data += "</row>";
      }
      str_data += "<row r=\"" + corpus_u32_text(ccell_cur.u4_row + 1) + "\">";
      u4_row_prev = ccell_cur.u4_row;
    }
    str_data +=
        "<c r=\"" + corpus_col_name(ccell_cur.u4_col) +
        corpus_u32_text(ccell_cur.u4_row + 1) + "\"" +
        (ccell_cur.b_text ? " t=\"s\"" : "") + "><v>" +
        (ccell_cur.b_text
             ? corpus_u32_text(static_cast<std::uint32_t>(ccell_cur.st_sst))
             : corpus_num_text(ccell_cur.fp8_value)) +
        "</v></c>";
  }
  if (u4_row_prev != static_cast<std::uint32_t>(-1)) {
    str_data += "</row>";
  }
  str_data += "</sheetData>";

  XlsxSpec spec_out{};
  spec_out.b_deflate = true;
  spec_out.str_sheet1 = std::move(str_data);
  if (e_shape == CorpusShape::kSst || e_shape == CorpusShape::kRich) {
    const bool b_rich{e_shape == CorpusShape::kRich};
    const std::vector<std::string> vec_sst{
        corpus_strings(params_source, b_rich)};
    std::string str_sst{};
    for (std::size_t st_i{0}; st_i < vec_sst.size(); ++st_i) {
      if (!b_rich) {
        str_sst += "<si><t>" + vec_sst[st_i] + "</t></si>";
        continue;
      }
      str_sst += "<si>";
      const std::size_t st_run_len{vec_sst[st_i].size() /
                                   params_source.st_runs};
      for (std::size_t st_r{0}; st_r < params_source.st_runs; ++st_r) {
        str_sst += "<r><rPr b=\"1\"/><t>" +
                   vec_sst[st_i].substr(st_r * st_run_len, st_run_len) +
                   "</t></r>";
      }
      str_sst += "</si>";
    }
    spec_out.str_sst = std::move(str_sst);
  }
  return make_xlsx(spec_out);
}

auto corpus_xl_entry(const std::string& str_s, std::size_t st_runs)
    -> std::vector<std::byte> {
  const std::u16string str16_s{cppxls::core::encode_utf16(str_s)};
  bool b_latin1{true};
  for (const char16_t ch_in : str16_s) {
    b_latin1 = b_latin1 && ch_in <= 0xFF;
  }
  const bool b_rich{st_runs > 0};
  ByteBuilder bb_entry{};
  fn_bb_u2(bb_entry, static_cast<std::uint16_t>(str16_s.size()));
  fn_bb_u1(bb_entry, static_cast<std::uint8_t>(b_rich ? 0x08 : 0x00) |
                         static_cast<std::uint8_t>(b_latin1 ? 0x00 : 0x01));
  if (b_rich) {
    fn_bb_u2(bb_entry, static_cast<std::uint16_t>(st_runs));
  }
  if (b_latin1) {
    for (const char16_t ch_ch : str16_s) {
      fn_bb_u1(bb_entry, static_cast<std::uint8_t>(ch_ch));
    }
  } else {
    fn_bb_utf16(bb_entry, str16_s);
  }
  if (b_rich) {
    const std::size_t st_run_len{str16_s.size() / st_runs};
    for (std::size_t st_r{0}; st_r < st_runs; ++st_r) {
      fn_bb_u2(bb_entry, static_cast<std::uint16_t>(st_r * st_run_len));
      fn_bb_u2(bb_entry, 1);
    }
  }
  return fn_bb_take(bb_entry);
}

auto make_corpus_xls(CorpusShape e_shape, const CorpusParams& params_source)
    -> core::Result<std::vector<std::byte>> {
  const bool b_text_shape{e_shape == CorpusShape::kSst ||
                          e_shape == CorpusShape::kRich};
  const bool b_rich{e_shape == CorpusShape::kRich};

  std::vector<std::vector<std::byte>> vec_sst_recs{};
  if (b_text_shape) {
    const std::vector<std::string> vec_sst{
        corpus_strings(params_source, b_rich)};
    ByteBuilder bb_body{};
    fn_bb_u4(bb_body, static_cast<std::uint32_t>(params_source.st_rows *
                                                 params_source.st_cols));
    fn_bb_u4(bb_body, static_cast<std::uint32_t>(vec_sst.size()));
    const std::size_t st_first_cap{kStRecBodyMax - 8};
    for (std::size_t st_i{0}; st_i < vec_sst.size(); ++st_i) {
      const std::vector<std::byte> vec_entry{
          corpus_xl_entry(vec_sst[st_i], b_rich ? params_source.st_runs : 0)};
      const std::size_t st_cap{vec_sst_recs.empty() ? st_first_cap
                                                    : kStRecBodyMax};
      if (bb_body.vec_bytes.size() + vec_entry.size() > st_cap) {
        vec_sst_recs.push_back(
            rec(vec_sst_recs.empty() ? kU2RecSst : kU2RecContinue,
                fn_bb_take(bb_body)));
        bb_body = ByteBuilder{};
      }
      fn_bb_raw(bb_body, vec_entry);
    }
    if (!bb_body.vec_bytes.empty()) {
      vec_sst_recs.push_back(
          rec(vec_sst_recs.empty() ? kU2RecSst : kU2RecContinue,
              fn_bb_take(bb_body)));
    }
  }
  std::size_t st_sst_bytes{0};
  for (const std::vector<std::byte>& vec_r : vec_sst_recs) {
    st_sst_bytes += vec_r.size();
  }

  std::vector<std::vector<std::byte>> vec_cell_recs{};
  for (const CorpusCell& ccell_cur : corpus_cells(e_shape, params_source)) {
    ByteBuilder bb_one{};
    if (ccell_cur.b_text) {
      fn_bb_u2(bb_one, static_cast<std::uint16_t>(ccell_cur.u4_row));
      fn_bb_u2(bb_one, static_cast<std::uint16_t>(ccell_cur.u4_col));
      fn_bb_u2(bb_one, 0);
      fn_bb_u4(bb_one, static_cast<std::uint32_t>(ccell_cur.st_sst));
      vec_cell_recs.push_back(rec(kU2RecLabelSst, fn_bb_take(bb_one)));
    } else {
      fn_bb_u2(bb_one, static_cast<std::uint16_t>(ccell_cur.u4_row));
      fn_bb_u2(bb_one, static_cast<std::uint16_t>(ccell_cur.u4_col));
      fn_bb_u2(bb_one, 0);
      fn_bb_f8(bb_one, ccell_cur.fp8_value);
      vec_cell_recs.push_back(rec(kU2RecNumber, fn_bb_take(bb_one)));
    }
  }

  const std::uint32_t u4_sheet_pos{
      static_cast<std::uint32_t>(bof_globals().size() + 13 + st_sst_bytes + 4)};
  std::vector<std::vector<std::byte>> vec_parts{};
  vec_parts.push_back(bof_globals());
  vec_parts.push_back(boundsheet(u4_sheet_pos));
  for (std::vector<std::byte>& vec_r : vec_sst_recs) {
    vec_parts.push_back(std::move(vec_r));
  }
  vec_parts.push_back(eof_rec());
  vec_parts.push_back(bof_sheet());
  for (std::vector<std::byte>& vec_r : vec_cell_recs) {
    vec_parts.push_back(std::move(vec_r));
  }
  vec_parts.push_back(eof_rec());
  return cppxls::ole::build_cfb("Workbook", join(std::move(vec_parts)));
}

}
