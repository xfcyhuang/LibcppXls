cmake_minimum_required(VERSION 3.24)

project(LibcppXls LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 26)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
  if(CMAKE_CXX_COMPILER_VERSION VERSION_LESS 21)
    message(FATAL_ERROR "LibcppXls requires Clang 21+, found "
            "${CMAKE_CXX_COMPILER_VERSION}")
  endif()
elseif(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
  if(CMAKE_CXX_COMPILER_VERSION VERSION_LESS 16)
    message(FATAL_ERROR "LibcppXls requires GCC 16+, found "
            "${CMAKE_CXX_COMPILER_VERSION}")
  endif()
  message(WARNING "GCC toolchain: std.cppm discovery assumes llvm-mingw libc++ layout")
elseif(CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
  message(FATAL_ERROR "LibcppXls does not support MSVC; "
          "use Clang 21+ (llvm-mingw) or GCC 16+")
endif()

option(CPPXLS_ASAN "address+undefined sanitizer orchestration" OFF)
option(CPPXLS_HARDENED "hardened flag-level orchestration" OFF)

set(CPPXLS_PRESET base)
set(CPPXLS_COMMON_FLAGS -fwrapv -fno-strict-aliasing -O2 -DNDEBUG
  -ffunction-sections -fdata-sections)
set(CPPXLS_WARN_FLAGS -Wall -Wextra -Wpedantic)
include(CheckCXXCompilerFlag)
check_cxx_compiler_flag(-Wunsafe-buffer-usage CPPXLS_HAS_UNSAFE_BUFFER_USAGE)
if(CPPXLS_HAS_UNSAFE_BUFFER_USAGE)
  list(APPEND CPPXLS_WARN_FLAGS -Wunsafe-buffer-usage)
else()
  message(WARNING
    "Compiler lacks -Wunsafe-buffer-usage: unsafe-buffer baseline not enforced")
endif()
set(CPPXLS_LINK_FLAGS -Wl,--gc-sections)
set(CPPXLS_PCM_FLAGS -w ${CPPXLS_COMMON_FLAGS})
if(CPPXLS_ASAN)
  set(CPPXLS_PRESET asan)
  list(APPEND CPPXLS_COMMON_FLAGS -fsanitize=address,undefined
    -fno-omit-frame-pointer)
  list(APPEND CPPXLS_LINK_FLAGS -fsanitize=address,undefined)
  list(APPEND CPPXLS_PCM_FLAGS -fsanitize=address,undefined
    -fno-omit-frame-pointer)
elseif(CPPXLS_HARDENED)
  set(CPPXLS_PRESET hard)
  list(APPEND CPPXLS_COMMON_FLAGS -D_FORTIFY_SOURCE=3
    -fstack-protector-strong -fPIE
    -D_LIBCPP_HARDENING_MODE=_LIBCPP_HARDENING_MODE_EXTENSIVE)
  list(APPEND CPPXLS_PCM_FLAGS -fstack-protector-strong
    -D_LIBCPP_HARDENING_MODE=_LIBCPP_HARDENING_MODE_EXTENSIVE)
  list(APPEND CPPXLS_LINK_FLAGS -Wl,--dynamicbase,--nxcompat)
endif()

get_filename_component(CPPXLS_BIN_DIR ${CMAKE_CXX_COMPILER} DIRECTORY)
find_file(CPPXLS_STD_CPPM std.cppm
  HINTS ${CPPXLS_BIN_DIR}/../share/libc++/v1
        ${CPPXLS_BIN_DIR}/../include/c++/v1
  REQUIRED)

set(CPPXLS_STD_PCM ${CMAKE_BINARY_DIR}/std-${CPPXLS_PRESET}.pcm)
add_custom_command(
  OUTPUT ${CPPXLS_STD_PCM}
  COMMAND ${CMAKE_CXX_COMPILER} -std=c++26 ${CPPXLS_PCM_FLAGS}
          --precompile ${CPPXLS_STD_CPPM} -o ${CPPXLS_STD_PCM}
  DEPENDS ${CPPXLS_STD_CPPM})
add_custom_target(cppxls_std_pcm DEPENDS ${CPPXLS_STD_PCM})

set(CPPXLS_COMPILE_FLAGS ${CPPXLS_WARN_FLAGS} ${CPPXLS_COMMON_FLAGS}
  -fmodule-file=std=${CPPXLS_STD_PCM})

add_library(cppxls_botan STATIC src/third_party/botan/botan_all.cpp)
set_target_properties(cppxls_botan PROPERTIES CXX_STANDARD 20)
target_include_directories(cppxls_botan SYSTEM PUBLIC src/third_party/botan)
target_compile_options(cppxls_botan PRIVATE -w ${CPPXLS_COMMON_FLAGS})
if(CPPXLS_ASAN)
  target_compile_options(cppxls_botan PRIVATE -fsanitize=address,undefined
    -fno-omit-frame-pointer)
elseif(CPPXLS_HARDENED)
  target_compile_options(cppxls_botan PRIVATE -D_FORTIFY_SOURCE=3
    -fstack-protector-strong)
endif()

add_library(cppxls_zlib STATIC
  src/third_party/zlib/adler32.c
  src/third_party/zlib/compress.c
  src/third_party/zlib/crc32.c
  src/third_party/zlib/deflate.c
  src/third_party/zlib/gzclose.c
  src/third_party/zlib/gzlib.c
  src/third_party/zlib/gzread.c
  src/third_party/zlib/gzwrite.c
  src/third_party/zlib/inflate.c
  src/third_party/zlib/infback.c
  src/third_party/zlib/inftrees.c
  src/third_party/zlib/inffast.c
  src/third_party/zlib/trees.c
  src/third_party/zlib/uncompr.c
  src/third_party/zlib/zutil.c)
set_target_properties(cppxls_zlib PROPERTIES LINKER_LANGUAGE C)
target_include_directories(cppxls_zlib PUBLIC src/third_party/zlib)
target_compile_options(cppxls_zlib PRIVATE -w ${CPPXLS_COMMON_FLAGS})
if(CPPXLS_ASAN)
  target_compile_options(cppxls_zlib PRIVATE -fsanitize=address,undefined
    -fno-omit-frame-pointer)
elseif(CPPXLS_HARDENED)
  target_compile_options(cppxls_zlib PRIVATE -D_FORTIFY_SOURCE=3
    -fstack-protector-strong)
endif()

set(CPPXLS_XML_SRC ${CMAKE_CURRENT_SOURCE_DIR}/src/third_party/libxml2)
set(CPPXLS_XML_GEN ${CMAKE_BINARY_DIR}/libxml2-gen)
set(VERSION 2.16.0)
set(LIBXML_VERSION_NUMBER 21600)
set(LIBXML_VERSION_EXTRA "")
set(MODULE_EXTENSION "")
set(WITH_THREADS 1)
set(WITH_THREAD_ALLOC 0)
set(WITH_OUTPUT 1)
set(WITH_PUSH 1)
set(WITH_READER 1)
set(WITH_ISO8859X 1)
set(WITH_HTML 0)
set(WITH_SAX1 0)
set(WITH_VALID 0)
set(WITH_PATTERN 0)
set(WITH_WRITER 0)
set(WITH_HTTP 0)
set(WITH_C14N 0)
set(WITH_CATALOG 0)
set(WITH_WINPATH 0)
set(WITH_XPATH 0)
set(WITH_XPTR 0)
set(WITH_XINCLUDE 0)
set(WITH_ICONV 0)
set(WITH_ICU 0)
set(WITH_DEBUG 0)
set(WITH_REGEXPS 0)
set(WITH_RELAXNG 0)
set(WITH_SCHEMAS 0)
set(WITH_SCHEMATRON 0)
set(WITH_MODULES 0)
set(WITH_ZLIB 0)
set(HAVE_STDINT_H 1)
set(HAVE_DECL_GETENTROPY 0)
set(HAVE_DECL_GLOB 0)
set(HAVE_DECL_MMAP 0)
configure_file(${CPPXLS_XML_SRC}/config.h.cmake.in ${CPPXLS_XML_GEN}/config.h)
configure_file(${CPPXLS_XML_SRC}/include/libxml/xmlversion.h.in
  ${CPPXLS_XML_GEN}/libxml/xmlversion.h)
add_library(cppxls_xml STATIC
  src/third_party/libxml2/buf.c
  src/third_party/libxml2/chvalid.c
  src/third_party/libxml2/dict.c
  src/third_party/libxml2/encoding.c
  src/third_party/libxml2/entities.c
  src/third_party/libxml2/error.c
  src/third_party/libxml2/globals.c
  src/third_party/libxml2/hash.c
  src/third_party/libxml2/list.c
  src/third_party/libxml2/parser.c
  src/third_party/libxml2/parserInternals.c
  src/third_party/libxml2/SAX2.c
  src/third_party/libxml2/threads.c
  src/third_party/libxml2/tree.c
  src/third_party/libxml2/uri.c
  src/third_party/libxml2/valid.c
  src/third_party/libxml2/xmlIO.c
  src/third_party/libxml2/xmlmemory.c
  src/third_party/libxml2/xmlstring.c
  src/third_party/libxml2/xmlreader.c
  src/third_party/libxml2/xmlsave.c)
set_target_properties(cppxls_xml PROPERTIES LINKER_LANGUAGE C)
target_include_directories(cppxls_xml PUBLIC
  ${CPPXLS_XML_GEN} ${CPPXLS_XML_SRC} ${CPPXLS_XML_SRC}/include)
target_compile_definitions(cppxls_xml PUBLIC LIBXML_STATIC)
target_compile_options(cppxls_xml PRIVATE -w ${CPPXLS_COMMON_FLAGS})
if(WIN32)
  target_link_libraries(cppxls_xml PUBLIC bcrypt)
endif()
if(CPPXLS_ASAN)
  target_compile_options(cppxls_xml PRIVATE -fsanitize=address,undefined
    -fno-omit-frame-pointer)
elseif(CPPXLS_HARDENED)
  target_compile_options(cppxls_xml PRIVATE -D_FORTIFY_SOURCE=3
    -fstack-protector-strong)
endif()

add_library(cppxls STATIC
  src/core/botan.cpp
  src/core/bytes.cpp
  src/core/crypt.cpp
  src/core/ooxml_crypt.cpp
  src/core/error.cpp
  src/core/fs.cpp
  src/core/text.cpp
  src/core/xml.cpp
  src/core/xmllib.cpp
  src/formula/rpn.cpp
  src/xls/ole.cpp
  src/xls/reader.cpp
  src/xlsx/zip.cpp
  src/xlsx/reader.cpp
  src/xlsx/seq.cpp
  src/xlsx/writer.cpp
  src/xls/cfb.cpp
  src/xls/writer.cpp)
add_dependencies(cppxls cppxls_std_pcm cppxls_botan)
target_link_libraries(cppxls PUBLIC cppxls_botan cppxls_zlib cppxls_xml)
target_include_directories(cppxls PUBLIC src)
target_compile_options(cppxls PRIVATE ${CPPXLS_COMPILE_FLAGS})

add_executable(xls_csv_dump Test/csv_dump.cpp)
add_dependencies(xls_csv_dump cppxls_std_pcm)
target_link_libraries(xls_csv_dump PRIVATE cppxls)
target_compile_options(xls_csv_dump PRIVATE ${CPPXLS_COMPILE_FLAGS})
target_link_options(xls_csv_dump PRIVATE ${CPPXLS_LINK_FLAGS})

add_executable(xls_unit Test/unit.cpp)
add_dependencies(xls_unit cppxls_std_pcm)
target_link_libraries(xls_unit PRIVATE cppxls)
target_compile_options(xls_unit PRIVATE ${CPPXLS_COMPILE_FLAGS})
target_link_options(xls_unit PRIVATE ${CPPXLS_LINK_FLAGS})

add_executable(xls_bench Test/bench_open.cpp)
add_dependencies(xls_bench cppxls_std_pcm)
target_link_libraries(xls_bench PRIVATE cppxls)
target_compile_options(xls_bench PRIVATE ${CPPXLS_COMPILE_FLAGS})
target_link_options(xls_bench PRIVATE ${CPPXLS_LINK_FLAGS})

add_executable(xls_write_demo Test/write_demo.cpp)
add_dependencies(xls_write_demo cppxls_std_pcm)
target_link_libraries(xls_write_demo PRIVATE cppxls)
target_compile_options(xls_write_demo PRIVATE ${CPPXLS_COMPILE_FLAGS})
target_link_options(xls_write_demo PRIVATE ${CPPXLS_LINK_FLAGS})

add_executable(xls_xlsx_write_demo Test/xlsx_write_demo.cpp)
add_dependencies(xls_xlsx_write_demo cppxls_std_pcm)
target_link_libraries(xls_xlsx_write_demo PRIVATE cppxls)
target_compile_options(xls_xlsx_write_demo PRIVATE ${CPPXLS_COMPILE_FLAGS})
target_link_options(xls_xlsx_write_demo PRIVATE ${CPPXLS_LINK_FLAGS})

add_executable(xls_bench_xlsx Test/bench_xlsx.cpp)
add_dependencies(xls_bench_xlsx cppxls_std_pcm)
target_link_libraries(xls_bench_xlsx PRIVATE cppxls)
target_compile_options(xls_bench_xlsx PRIVATE ${CPPXLS_COMPILE_FLAGS})
target_link_options(xls_bench_xlsx PRIVATE ${CPPXLS_LINK_FLAGS})

add_executable(xls_bench_save Test/bench_save.cpp)
add_dependencies(xls_bench_save cppxls_std_pcm)
target_link_libraries(xls_bench_save PRIVATE cppxls)
target_compile_options(xls_bench_save PRIVATE ${CPPXLS_COMPILE_FLAGS})
target_link_options(xls_bench_save PRIVATE ${CPPXLS_LINK_FLAGS})

add_executable(xls_fuzz_xml_trunc Test/fuzz_xml_truncate.cpp)
add_dependencies(xls_fuzz_xml_trunc cppxls_std_pcm)
target_link_libraries(xls_fuzz_xml_trunc PRIVATE cppxls)
target_compile_options(xls_fuzz_xml_trunc PRIVATE ${CPPXLS_COMPILE_FLAGS})
target_link_options(xls_fuzz_xml_trunc PRIVATE ${CPPXLS_LINK_FLAGS})

enable_testing()

foreach(CPPXLS_CASE IN ITEMS label_oob font_oob boundsheet_oob format_oob
    sst_cont_flag dir_surrogate formula_nan masked_error dims_extent
    grid_sparse merged_underflow bof_check hostile_fat sst_continue_oob
    biff5_formula_string datemode sst_richrun_continue sst_phonetic_continue
    sst_astral merge_fullcol merge_fullrow blank_cell globals_nobof
    sheet_type_gate sst_flag_only_cont sst_lone_hi_surrogate truncated_record
    sheet_bof_dt sst_count_mismatch biff5_cp1252 small_stream bool_err_cell
    rstring_cell biff8_formula_string meta_fields cell_overwrite
    boundsheet5_empty_name
    font5_empty_name format5_empty_name
    fast_open_parity fast_sst_intact fast_truncated
    biff8_latin1_compressed empty_sheet formula_string_interleave
    biff5_nocodepage_latin1 formula_string_missing
    write_merge_roundtrip write_merge_split write_merge_inverted
    write_validation write_container_paths write_cell_last_wins
    write_sheet_offsets write_utf16_content write_cfb_minifat_count
    write_window_records
    cfb_name_validation cell_descending_row cell_deferred_semantics
    deferred_string_wins
    write_fast_parity write_fast_unsorted write_fast_no_validate
    font_attrs write_font_roundtrip write_font_default
    write_font_validation write_font_fast_clamp write_font_many
    formula_rpn_roundtrip formula_encode_invalid formula_read_basic
    formula_read_shared formula_read_array formula_write_read
    formula_write_invalid formula_depth_limit formula_mem_token
    formula_shared_overwrite
    crypt_vectors crypt_roundtrip crypt_errors
    xor_even_password rc4_salt_clamp formula_long_chain
    formula_rel_flags merge_span_coords write_formula_nan
    label_continue fs_atomic_write
    zip_eocd_truncated zip_bad_method zip_crc_fail zip_missing_entry
    xlsx_minimal xlsx_sst_shared xlsx_sst_rich xlsx_inline xlsx_bool_err
    xlsx_formula_text xlsx_formula_shared xlsx_merge_span xlsx_sparse
    xlsx_row_1m xlsx_col_xfd xlsx_hidden xlsx_active_tab xlsx_date1904
    xlsx_fonts xlsx_empty xlsx_bad_xml xlsx_password_unsupported xlsx_relup
    xlsx_sniff
    xlsx_agile_kat xlsx_std_kat xlsx_agile_roundtrip xlsx_agile_wrong_pw
    xlsx_agile_no_pw xlsx_std_roundtrip xlsx_enc_bad_version
    xlsx_seq_basic xlsx_seq_types xlsx_seq_multisheet xlsx_seq_encrypted
    xlsx_seq_bad xlsx_dup_lastwins
    seq_value_long xlsx_agile_bad_fields xlsx_agile_long_secret
    xlsx_col_width_edge xlsx_worksheet_bad_idx write_fast_long_label xlsx_write_roundtrip xlsx_write_types xlsx_write_structure xlsx_write_invalid xlsx_write_crossfmt xlsx_write_file bench_corpus
    write_row_limit write_utf8_gates utf8_valid write_sheet_name_case_dup
    crypt_pw_length_codes write_font_empty_index write_col_limit
    write_formula_utf8 crypt_read_pw_utf8 xlsx_open_entries
    xlsx_open_pw_utf8 xml_depth_limit xml_scan_conformance xml_scan_surface
    xlsx_read_semantics biff5_codepage xls_sst_compressed_batch
    xls_dims_mismatch formula_percent_depth xlsx_write_zip_overflow
    xlsx_write_eol_roundtrip xlsx_seq_part_missing
    formula_deep_syntax_error xlsx_write_xml_char)
  add_test(NAME ${CPPXLS_CASE} COMMAND xls_unit ${CPPXLS_CASE})
endforeach()

add_test(NAME unit_all COMMAND xls_unit --all)

add_test(NAME fuzz_xml_truncate COMMAND xls_fuzz_xml_trunc)
set_tests_properties(fuzz_xml_truncate PROPERTIES TIMEOUT 300)

find_package(Python3 COMPONENTS Interpreter QUIET)
if(Python3_Interpreter_FOUND)
  add_test(NAME cross_check_xlrd
    COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/Script/cross_check_xlrd.py
            --dump=$<TARGET_FILE:xls_csv_dump>)
  add_test(NAME cross_check_synth
    COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/Script/check_synth.py
            $<TARGET_FILE:xls_csv_dump>)
  add_test(NAME cross_check_xlsx
    COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/Script/check_xlsx_openpyxl.py
            $<TARGET_FILE:xls_csv_dump>)
  add_test(NAME cross_check_xlsx_encrypted
    COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/Script/check_xlsx_encrypted.py
            $<TARGET_FILE:xls_csv_dump>)
  add_test(NAME cross_check_xlsx_write
    COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/Script/check_xlsx_write.py
            $<TARGET_FILE:xls_xlsx_write_demo>)
  add_test(NAME cross_check_write
    COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/Script/check_write_xlrd.py
            $<TARGET_FILE:xls_write_demo> $<TARGET_FILE:xls_csv_dump>)
  add_test(NAME cross_check_encrypted
    COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/Script/check_encrypted.py
            $<TARGET_FILE:xls_write_demo> $<TARGET_FILE:xls_csv_dump>)
  set_tests_properties(cross_check_xlrd cross_check_synth cross_check_xlsx cross_check_xlsx_encrypted cross_check_xlsx_write
                       cross_check_write cross_check_encrypted
    PROPERTIES
    ENVIRONMENT PYTHONIOENCODING=utf-8
    SKIP_RETURN_CODE 77)
else()
  message(WARNING "Python3 not found, cross-check tests skipped")
endif()
