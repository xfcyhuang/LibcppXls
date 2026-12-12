#pragma once

import std;

namespace cppxls::test::unit {

auto case_fs_atomic_write() -> int;
auto case_utf8_valid() -> int;

auto case_crypt_vectors() -> int;
auto case_crypt_roundtrip() -> int;
auto case_crypt_errors() -> int;
auto case_xor_even_password() -> int;
auto case_rc4_salt_clamp() -> int;
auto case_crypt_idempotent() -> int;
auto case_crypt_pw_length_codes() -> int;
auto case_crypt_read_pw_utf8() -> int;

auto case_xml_scan_gates() -> int;
auto case_xml_depth_limit() -> int;
auto case_xml_scan_conformance() -> int;
auto case_xml_scan_surface() -> int;

auto case_dir_surrogate() -> int;
auto case_masked_error() -> int;
auto case_hostile_fat() -> int;
auto case_cfb_name_validation() -> int;

auto case_formula_nan() -> int;
auto case_biff5_formula_string() -> int;
auto case_biff8_formula_string() -> int;
auto case_formula_string_missing() -> int;
auto case_formula_string_interleave() -> int;
auto case_formula_rpn_roundtrip() -> int;
auto case_formula_encode_invalid() -> int;
auto case_formula_depth_limit() -> int;
auto case_formula_mem_token() -> int;
auto case_formula_read_basic() -> int;
auto case_formula_read_shared() -> int;
auto case_shrfmla_member_shift() -> int;
auto case_biff5_ref_tokens() -> int;
auto case_biff5_ptgstr_codepage() -> int;
auto case_formula_continue_rgce() -> int;
auto case_formula_shared_overwrite() -> int;
auto case_formula_read_array() -> int;
auto case_formula_write_read() -> int;
auto case_formula_write_invalid() -> int;
auto case_formula_long_chain() -> int;
auto case_formula_percent_depth() -> int;
auto case_formula_deep_syntax_error() -> int;
auto case_formula_rel_flags() -> int;
auto case_write_formula_nan() -> int;
auto case_formula_attr_choose() -> int;
auto case_formula_ptg_space() -> int;
auto case_formula_array_const() -> int;
auto case_formula_roundtrip_gaps() -> int;
auto case_formula_nonfinite() -> int;
auto case_write_formula_utf8() -> int;

auto case_label_oob() -> int;
auto case_font_oob() -> int;
auto case_boundsheet_oob() -> int;
auto case_format_oob() -> int;
auto case_dims_extent() -> int;
auto case_grid_sparse() -> int;
auto case_merged_underflow() -> int;
auto case_bof_check() -> int;
auto case_datemode() -> int;
auto case_merge_fullcol() -> int;
auto case_merge_fullrow() -> int;
auto case_blank_cell() -> int;
auto case_globals_nobof() -> int;
auto case_sheet_type_gate() -> int;
auto case_truncated_record() -> int;
auto case_sheet_bof_dt() -> int;
auto case_small_stream() -> int;
auto case_bool_err_cell() -> int;
auto case_rstring_cell() -> int;
auto case_meta_fields() -> int;
auto case_cell_overwrite() -> int;
auto case_boundsheet5_empty_name() -> int;
auto case_font5_empty_name() -> int;
auto case_format5_empty_name() -> int;
auto case_fast_open_parity() -> int;
auto case_fast_sst_intact() -> int;
auto case_fast_truncated() -> int;
auto case_empty_sheet() -> int;
auto case_cell_descending_row() -> int;
auto case_cell_deferred_semantics() -> int;
auto case_deferred_string_wins() -> int;
auto case_font_attrs() -> int;
auto case_merge_span_coords() -> int;
auto case_xls_worksheet_bad_idx() -> int;
auto case_xls_parse_no_dispatch() -> int;
auto case_xls_dims_mismatch() -> int;

auto case_sst_cont_flag() -> int;
auto case_sst_continue_oob() -> int;
auto case_sst_richrun_continue() -> int;
auto case_sst_phonetic_continue() -> int;
auto case_sst_astral() -> int;
auto case_sst_flag_only_cont() -> int;
auto case_sst_lone_hi_surrogate() -> int;
auto case_sst_count_mismatch() -> int;
auto case_biff5_cp1252() -> int;
auto case_biff8_latin1_compressed() -> int;
auto case_biff5_nocodepage_latin1() -> int;
auto case_biff5_codepage() -> int;
auto case_label_continue() -> int;
auto case_string_continue() -> int;
auto case_xls_sst_compressed_batch() -> int;
auto case_xls_sst_mixed_ascii() -> int;

auto case_write_merge_roundtrip() -> int;
auto case_write_merge_split() -> int;
auto case_write_merge_inverted() -> int;
auto case_write_validation() -> int;
auto case_write_container_paths() -> int;
auto case_write_cfb_minifat_count() -> int;
auto case_write_window_records() -> int;
auto case_write_cell_last_wins() -> int;
auto case_write_sheet_offsets() -> int;
auto case_write_utf16_content() -> int;
auto case_write_fast_parity() -> int;
auto case_write_fast_unsorted() -> int;
auto case_write_font_roundtrip() -> int;
auto case_write_font_default() -> int;
auto case_write_font_validation() -> int;
auto case_write_font_fast_clamp() -> int;
auto case_write_font_many() -> int;
auto case_write_fast_no_validate() -> int;
auto case_sheet_name_bad_chars() -> int;
auto case_row_reserved3_flag() -> int;
auto case_write_merge_overlap() -> int;
auto case_write_fast_long_label() -> int;
auto case_write_row_limit() -> int;
auto case_write_utf8_gates() -> int;
auto case_write_sheet_name_case_dup() -> int;
auto case_write_font_empty_index() -> int;
auto case_write_col_limit() -> int;

auto case_xlsx_minimal() -> int;
auto case_xlsx_sst_shared() -> int;
auto case_xlsx_sst_rich() -> int;
auto case_xlsx_unsorted_grid() -> int;
auto case_xlsx_inline() -> int;
auto case_xlsx_bool_err() -> int;
auto case_xlsx_formula_text() -> int;
auto case_xlsx_formula_shared() -> int;
auto case_xlsx_merge_span() -> int;
auto case_xlsx_sparse() -> int;
auto case_xlsx_row_1m() -> int;
auto case_xlsx_col_xfd() -> int;
auto case_xlsx_hidden() -> int;
auto case_xlsx_active_tab() -> int;
auto case_xlsx_date1904() -> int;
auto case_xlsx_fonts() -> int;
auto case_xlsx_empty() -> int;
auto case_xlsx_bad_xml() -> int;
auto case_xlsx_password_unsupported() -> int;
auto case_xlsx_relup() -> int;
auto case_xlsx_sniff() -> int;
auto case_xlsx_dup_lastwins() -> int;
auto case_xlsx_col_width_edge() -> int;
auto case_xlsx_worksheet_bad_idx() -> int;
auto case_xlsx_empty_part_name() -> int;
auto case_xlsx_percent_part() -> int;
auto case_xlsx_err_table() -> int;
auto case_xlsx_workbook_move() -> int;
auto case_xlsx_open_entries() -> int;
auto case_xlsx_open_pw_utf8() -> int;
auto case_xlsx_read_semantics() -> int;

auto case_xlsx_seq_basic() -> int;
auto case_xlsx_seq_types() -> int;
auto case_xlsx_seq_multisheet() -> int;
auto case_xlsx_seq_encrypted() -> int;
auto case_xlsx_seq_bad() -> int;
auto case_seq_value_long() -> int;
auto case_xlsx_seq_part_missing() -> int;
auto case_xlsx_seq_empty_row() -> int;

auto case_xlsx_readonly_parity() -> int;
auto case_xlsx_readonly_entries() -> int;
auto case_xlsx_readonly_early_stop() -> int;
auto case_xlsx_readonly_views_stable() -> int;
auto case_xlsx_readonly_encrypted() -> int;
auto case_xlsx_readonly_errors() -> int;
auto case_xlsx_readonly_sheet_kinds() -> int;
auto case_xlsx_readonly_numbers() -> int;

auto case_xlsx_write_roundtrip() -> int;
auto case_xlsx_write_types() -> int;
auto case_xlsx_write_structure() -> int;
auto case_xlsx_write_invalid() -> int;
auto case_xlsx_write_crossfmt() -> int;
auto case_xlsx_write_file() -> int;
auto case_xlsx_write_zip_overflow() -> int;
auto case_xlsx_write_eol_roundtrip() -> int;
auto case_xlsx_write_xml_char() -> int;

auto case_xlsx_agile_kat() -> int;
auto case_xlsx_std_kat() -> int;
auto case_xlsx_agile_roundtrip() -> int;
auto case_xlsx_agile_wrong_pw() -> int;
auto case_xlsx_agile_no_pw() -> int;
auto case_xlsx_std_roundtrip() -> int;
auto case_xlsx_enc_bad_version() -> int;
auto case_xlsx_agile_bad_fields() -> int;
auto case_xlsx_agile_long_secret() -> int;

auto case_zip_eocd_truncated() -> int;
auto case_zip_bad_method() -> int;
auto case_zip_crc_fail() -> int;
auto case_zip_missing_entry() -> int;

auto case_bench_corpus() -> int;

}
