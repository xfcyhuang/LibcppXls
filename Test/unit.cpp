import std;

#include "args.hpp"
#include "unit_cases.hpp"

namespace cppxls::test::unit {

namespace {

struct CaseEntry {
  std::string_view str_name{};
  std::function<int()> fn_run{};
};

const CaseEntry kArrCases[]{
    {"label_oob", [] { return case_label_oob(); }},
    {"font_oob", [] { return case_font_oob(); }},
    {"boundsheet_oob", [] { return case_boundsheet_oob(); }},
    {"format_oob", [] { return case_format_oob(); }},
    {"sst_cont_flag", [] { return case_sst_cont_flag(); }},
    {"dir_surrogate", [] { return case_dir_surrogate(); }},
    {"formula_nan", [] { return case_formula_nan(); }},
    {"masked_error", [] { return case_masked_error(); }},
    {"dims_extent", [] { return case_dims_extent(); }},
    {"grid_sparse", [] { return case_grid_sparse(); }},
    {"merged_underflow", [] { return case_merged_underflow(); }},
    {"bof_check", [] { return case_bof_check(); }},
    {"hostile_fat", [] { return case_hostile_fat(); }},
    {"sst_continue_oob", [] { return case_sst_continue_oob(); }},
    {"biff5_formula_string", [] { return case_biff5_formula_string(); }},
    {"datemode", [] { return case_datemode(); }},
    {"sst_richrun_continue", [] { return case_sst_richrun_continue(); }},
    {"sst_phonetic_continue", [] { return case_sst_phonetic_continue(); }},
    {"sst_astral", [] { return case_sst_astral(); }},
    {"merge_fullcol", [] { return case_merge_fullcol(); }},
    {"merge_fullrow", [] { return case_merge_fullrow(); }},
    {"blank_cell", [] { return case_blank_cell(); }},
    {"globals_nobof", [] { return case_globals_nobof(); }},
    {"sheet_type_gate", [] { return case_sheet_type_gate(); }},
    {"sst_flag_only_cont", [] { return case_sst_flag_only_cont(); }},
    {"sst_lone_hi_surrogate", [] { return case_sst_lone_hi_surrogate(); }},
    {"truncated_record", [] { return case_truncated_record(); }},
    {"sheet_bof_dt", [] { return case_sheet_bof_dt(); }},
    {"sst_count_mismatch", [] { return case_sst_count_mismatch(); }},
    {"biff5_cp1252", [] { return case_biff5_cp1252(); }},
    {"small_stream", [] { return case_small_stream(); }},
    {"bool_err_cell", [] { return case_bool_err_cell(); }},
    {"rstring_cell", [] { return case_rstring_cell(); }},
    {"biff8_formula_string", [] { return case_biff8_formula_string(); }},
    {"meta_fields", [] { return case_meta_fields(); }},
    {"cell_overwrite", [] { return case_cell_overwrite(); }},
    {"boundsheet5_empty_name", [] { return case_boundsheet5_empty_name(); }},
    {"font5_empty_name", [] { return case_font5_empty_name(); }},
    {"format5_empty_name", [] { return case_format5_empty_name(); }},
    {"fast_open_parity", [] { return case_fast_open_parity(); }},
    {"fast_sst_intact", [] { return case_fast_sst_intact(); }},
    {"fast_truncated", [] { return case_fast_truncated(); }},
    {"biff8_latin1_compressed", [] { return case_biff8_latin1_compressed(); }},
    {"empty_sheet", [] { return case_empty_sheet(); }},
    {"formula_string_interleave",
     [] { return case_formula_string_interleave(); }},
    {"biff5_nocodepage_latin1", [] { return case_biff5_nocodepage_latin1(); }},
    {"formula_string_missing", [] { return case_formula_string_missing(); }},
    {"write_merge_roundtrip", [] { return case_write_merge_roundtrip(); }},
    {"write_merge_split", [] { return case_write_merge_split(); }},
    {"write_merge_inverted", [] { return case_write_merge_inverted(); }},
    {"write_validation", [] { return case_write_validation(); }},
    {"write_container_paths", [] { return case_write_container_paths(); }},
    {"write_cell_last_wins", [] { return case_write_cell_last_wins(); }},
    {"write_sheet_offsets", [] { return case_write_sheet_offsets(); }},
    {"write_utf16_content", [] { return case_write_utf16_content(); }},
    {"write_cfb_minifat_count", [] { return case_write_cfb_minifat_count(); }},
    {"write_window_records", [] { return case_write_window_records(); }},
    {"cfb_name_validation", [] { return case_cfb_name_validation(); }},
    {"cell_descending_row", [] { return case_cell_descending_row(); }},
    {"cell_deferred_semantics", [] { return case_cell_deferred_semantics(); }},
    {"deferred_string_wins", [] { return case_deferred_string_wins(); }},
    {"write_fast_parity", [] { return case_write_fast_parity(); }},
    {"write_fast_unsorted", [] { return case_write_fast_unsorted(); }},
    {"write_fast_no_validate", [] { return case_write_fast_no_validate(); }},
    {"font_attrs", [] { return case_font_attrs(); }},
    {"write_font_roundtrip", [] { return case_write_font_roundtrip(); }},
    {"write_font_default", [] { return case_write_font_default(); }},
    {"write_font_validation", [] { return case_write_font_validation(); }},
    {"write_font_fast_clamp", [] { return case_write_font_fast_clamp(); }},
    {"write_font_many", [] { return case_write_font_many(); }},
    {"formula_rpn_roundtrip", [] { return case_formula_rpn_roundtrip(); }},
    {"formula_encode_invalid", [] { return case_formula_encode_invalid(); }},
    {"formula_read_basic", [] { return case_formula_read_basic(); }},
    {"formula_read_shared", [] { return case_formula_read_shared(); }},
    {"formula_read_array", [] { return case_formula_read_array(); }},
    {"formula_write_read", [] { return case_formula_write_read(); }},
    {"formula_write_invalid", [] { return case_formula_write_invalid(); }},
    {"formula_depth_limit", [] { return case_formula_depth_limit(); }},
    {"formula_mem_token", [] { return case_formula_mem_token(); }},
    {"formula_shared_overwrite",
     [] { return case_formula_shared_overwrite(); }},
    {"crypt_vectors", [] { return case_crypt_vectors(); }},
    {"crypt_roundtrip", [] { return case_crypt_roundtrip(); }},
    {"crypt_errors", [] { return case_crypt_errors(); }},
    {"xor_even_password", [] { return case_xor_even_password(); }},
    {"rc4_salt_clamp", [] { return case_rc4_salt_clamp(); }},
    {"formula_long_chain", [] { return case_formula_long_chain(); }},
    {"formula_rel_flags", [] { return case_formula_rel_flags(); }},
    {"merge_span_coords", [] { return case_merge_span_coords(); }},
    {"write_formula_nan", [] { return case_write_formula_nan(); }},
    {"label_continue", [] { return case_label_continue(); }},
    {"string_continue", [] { return case_string_continue(); }},
    {"fs_atomic_write", [] { return case_fs_atomic_write(); }},
    {"formula_attr_choose", [] { return case_formula_attr_choose(); }},
    {"formula_ptg_space", [] { return case_formula_ptg_space(); }},
    {"formula_array_const", [] { return case_formula_array_const(); }},
    {"formula_roundtrip_gaps", [] { return case_formula_roundtrip_gaps(); }},
    {"formula_nonfinite", [] { return case_formula_nonfinite(); }},
    {"crypt_idempotent", [] { return case_crypt_idempotent(); }},
    {"write_merge_overlap", [] { return case_write_merge_overlap(); }},
    {"shrfmla_member_shift", [] { return case_shrfmla_member_shift(); }},
    {"biff5_ref_tokens", [] { return case_biff5_ref_tokens(); }},
    {"biff5_ptgstr_codepage", [] { return case_biff5_ptgstr_codepage(); }},
    {"formula_continue_rgce", [] { return case_formula_continue_rgce(); }},
    {"sheet_name_bad_chars", [] { return case_sheet_name_bad_chars(); }},
    {"row_reserved3_flag", [] { return case_row_reserved3_flag(); }},
    {"zip_eocd_truncated", [] { return case_zip_eocd_truncated(); }},
    {"zip_bad_method", [] { return case_zip_bad_method(); }},
    {"zip_crc_fail", [] { return case_zip_crc_fail(); }},
    {"zip_missing_entry", [] { return case_zip_missing_entry(); }},
    {"xlsx_minimal", [] { return case_xlsx_minimal(); }},
    {"xlsx_sst_shared", [] { return case_xlsx_sst_shared(); }},
    {"xlsx_sst_rich", [] { return case_xlsx_sst_rich(); }},
    {"xlsx_inline", [] { return case_xlsx_inline(); }},
    {"xlsx_bool_err", [] { return case_xlsx_bool_err(); }},
    {"xlsx_formula_text", [] { return case_xlsx_formula_text(); }},
    {"xlsx_formula_shared", [] { return case_xlsx_formula_shared(); }},
    {"xlsx_merge_span", [] { return case_xlsx_merge_span(); }},
    {"xlsx_sparse", [] { return case_xlsx_sparse(); }},
    {"xlsx_row_1m", [] { return case_xlsx_row_1m(); }},
    {"xlsx_col_xfd", [] { return case_xlsx_col_xfd(); }},
    {"xlsx_hidden", [] { return case_xlsx_hidden(); }},
    {"xlsx_active_tab", [] { return case_xlsx_active_tab(); }},
    {"xlsx_date1904", [] { return case_xlsx_date1904(); }},
    {"xlsx_fonts", [] { return case_xlsx_fonts(); }},
    {"xlsx_empty", [] { return case_xlsx_empty(); }},
    {"xlsx_bad_xml", [] { return case_xlsx_bad_xml(); }},
    {"xlsx_password_unsupported",
     [] { return case_xlsx_password_unsupported(); }},
    {"xlsx_relup", [] { return case_xlsx_relup(); }},
    {"xlsx_sniff", [] { return case_xlsx_sniff(); }},
    {"xlsx_agile_kat", [] { return case_xlsx_agile_kat(); }},
    {"xlsx_std_kat", [] { return case_xlsx_std_kat(); }},
    {"xlsx_agile_roundtrip", [] { return case_xlsx_agile_roundtrip(); }},
    {"xlsx_agile_wrong_pw", [] { return case_xlsx_agile_wrong_pw(); }},
    {"xlsx_agile_no_pw", [] { return case_xlsx_agile_no_pw(); }},
    {"xlsx_std_roundtrip", [] { return case_xlsx_std_roundtrip(); }},
    {"xlsx_enc_bad_version", [] { return case_xlsx_enc_bad_version(); }},
    {"xlsx_seq_basic", [] { return case_xlsx_seq_basic(); }},
    {"xlsx_seq_types", [] { return case_xlsx_seq_types(); }},
    {"xlsx_seq_multisheet", [] { return case_xlsx_seq_multisheet(); }},
    {"xlsx_seq_encrypted", [] { return case_xlsx_seq_encrypted(); }},
    {"xlsx_seq_bad", [] { return case_xlsx_seq_bad(); }},
    {"xlsx_dup_lastwins", [] { return case_xlsx_dup_lastwins(); }},
    {"seq_value_long", [] { return case_seq_value_long(); }},
    {"xlsx_agile_bad_fields", [] { return case_xlsx_agile_bad_fields(); }},
    {"xlsx_agile_long_secret", [] { return case_xlsx_agile_long_secret(); }},
    {"xlsx_col_width_edge", [] { return case_xlsx_col_width_edge(); }},
    {"xlsx_worksheet_bad_idx", [] { return case_xlsx_worksheet_bad_idx(); }},
    {"write_fast_long_label", [] { return case_write_fast_long_label(); }},
    {"xlsx_write_roundtrip", [] { return case_xlsx_write_roundtrip(); }},
    {"xlsx_write_types", [] { return case_xlsx_write_types(); }},
    {"xlsx_write_structure", [] { return case_xlsx_write_structure(); }},
    {"xlsx_write_invalid", [] { return case_xlsx_write_invalid(); }},
    {"xlsx_write_crossfmt", [] { return case_xlsx_write_crossfmt(); }},
    {"xlsx_write_file", [] { return case_xlsx_write_file(); }},
    {"bench_corpus", [] { return case_bench_corpus(); }},
    {"xml_scan_gates", [] { return case_xml_scan_gates(); }},
    {"xlsx_unsorted_grid", [] { return case_xlsx_unsorted_grid(); }},
    {"xls_sst_mixed_ascii", [] { return case_xls_sst_mixed_ascii(); }},
    {"write_row_limit", [] { return case_write_row_limit(); }},
    {"write_utf8_gates", [] { return case_write_utf8_gates(); }},
    {"utf8_valid", [] { return case_utf8_valid(); }},
    {"write_sheet_name_case_dup",
     [] { return case_write_sheet_name_case_dup(); }},
    {"crypt_pw_length_codes", [] { return case_crypt_pw_length_codes(); }},
    {"write_font_empty_index", [] { return case_write_font_empty_index(); }},
    {"write_col_limit", [] { return case_write_col_limit(); }},
    {"write_formula_utf8", [] { return case_write_formula_utf8(); }},
    {"crypt_read_pw_utf8", [] { return case_crypt_read_pw_utf8(); }},
    {"xlsx_open_entries", [] { return case_xlsx_open_entries(); }},
    {"xlsx_open_pw_utf8", [] { return case_xlsx_open_pw_utf8(); }},
    {"xml_depth_limit", [] { return case_xml_depth_limit(); }},
    {"xml_scan_conformance", [] { return case_xml_scan_conformance(); }},
    {"xml_scan_surface", [] { return case_xml_scan_surface(); }},
    {"xlsx_read_semantics", [] { return case_xlsx_read_semantics(); }},
    {"biff5_codepage", [] { return case_biff5_codepage(); }},
    {"xls_sst_compressed_batch",
     [] { return case_xls_sst_compressed_batch(); }},
    {"xls_dims_mismatch", [] { return case_xls_dims_mismatch(); }},
    {"formula_percent_depth", [] { return case_formula_percent_depth(); }},
    {"xlsx_write_zip_overflow", [] { return case_xlsx_write_zip_overflow(); }},
    {"xlsx_write_eol_roundtrip",
     [] { return case_xlsx_write_eol_roundtrip(); }},
    {"xlsx_seq_part_missing", [] { return case_xlsx_seq_part_missing(); }},
    {"xlsx_seq_empty_row", [] { return case_xlsx_seq_empty_row(); }},
    {"formula_deep_syntax_error",
     [] { return case_formula_deep_syntax_error(); }},
    {"xlsx_write_xml_char", [] { return case_xlsx_write_xml_char(); }},
    {"xlsx_workbook_move", [] { return case_xlsx_workbook_move(); }},
    {"xls_parse_no_dispatch", [] { return case_xls_parse_no_dispatch(); }},
    {"xls_worksheet_bad_idx", [] { return case_xls_worksheet_bad_idx(); }},
    {"xlsx_empty_part_name", [] { return case_xlsx_empty_part_name(); }},
    {"xlsx_percent_part", [] { return case_xlsx_percent_part(); }},
    {"xlsx_err_table", [] { return case_xlsx_err_table(); }},
    {"xlsx_readonly_parity", [] { return case_xlsx_readonly_parity(); }},
    {"xlsx_readonly_entries", [] { return case_xlsx_readonly_entries(); }},
    {"xlsx_readonly_early_stop",
     [] { return case_xlsx_readonly_early_stop(); }},
    {"xlsx_readonly_views_stable",
     [] { return case_xlsx_readonly_views_stable(); }},
    {"xlsx_readonly_encrypted", [] { return case_xlsx_readonly_encrypted(); }},
    {"xlsx_readonly_errors", [] { return case_xlsx_readonly_errors(); }},
    {"xlsx_readonly_sheet_kinds",
     [] { return case_xlsx_readonly_sheet_kinds(); }},
    {"xlsx_readonly_numbers", [] { return case_xlsx_readonly_numbers(); }},
};

[[nodiscard]] auto fn_case_find(std::string_view str_name)
    -> const CaseEntry* {
  for (const CaseEntry& centry_cur : kArrCases) {
    if (centry_cur.str_name == str_name) {
      return &centry_cur;
    }
  }
  return nullptr;
}

}

}

namespace {

using cppxls::test::unit::CaseEntry;
using cppxls::test::unit::kArrCases;

}

auto main(int i4_argc, char** p_argv) -> int {
  if (i4_argc != 2) {
    std::println("usage: xls_unit <case>|--list|--all");
    return 2;
  }
  const std::vector<std::string_view> vec_args{
      cppxls::test::fn_args(i4_argc, p_argv)};
  const std::string_view str_case{vec_args[1]};
  if (str_case == "--list") {
    for (const CaseEntry& centry_cur : kArrCases) {
      std::println("{}", centry_cur.str_name);
    }
    return 0;
  }
  if (str_case == "--all") {
    std::size_t st_bad{0};
    for (const CaseEntry& centry_cur : kArrCases) {
      const int i4_rc{centry_cur.fn_run()};
      if (i4_rc != 0) {
        std::println("FAIL {} rc {}", centry_cur.str_name, i4_rc);
        st_bad += 1;
      }
    }
    std::println("cases {} failed {}", std::size(kArrCases), st_bad);
    return st_bad == 0 ? 0 : 1;
  }
  const CaseEntry* p_entry{cppxls::test::unit::fn_case_find(str_case)};
  if (p_entry == nullptr) {
    std::println("unknown case: {}", str_case);
    return 2;
  }
  return p_entry->fn_run();
}
