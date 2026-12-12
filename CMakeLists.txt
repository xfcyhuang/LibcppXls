cmake_minimum_required(VERSION 3.28)

project(LibcppXls LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 26)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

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
set(CPPXLS_CRASH_DIR ${CMAKE_BINARY_DIR}/crash)
file(MAKE_DIRECTORY ${CPPXLS_CRASH_DIR})
list(APPEND CPPXLS_COMPILE_FLAGS
  -fcrash-diagnostics-dir=${CPPXLS_CRASH_DIR})

function(cppxls_use_std CPPXLS_TARGET)
  add_dependencies(${CPPXLS_TARGET} cppxls_std_pcm)
  target_compile_options(${CPPXLS_TARGET} PRIVATE ${CPPXLS_COMPILE_FLAGS})
  get_target_property(CPPXLS_SOURCES ${CPPXLS_TARGET} SOURCES)
  if(CPPXLS_SOURCES)
    set_property(SOURCE ${CPPXLS_SOURCES} APPEND PROPERTY
      OBJECT_DEPENDS ${CPPXLS_STD_PCM})
  endif()
endfunction()

add_library(cppxls_botan STATIC src/third_party/botan/botan_all.cpp)
set_target_properties(cppxls_botan PROPERTIES CXX_STANDARD 20)
target_include_directories(cppxls_botan SYSTEM PUBLIC src/third_party/botan)
target_compile_options(cppxls_botan PRIVATE -w ${CPPXLS_COMMON_FLAGS})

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

set_property(SOURCE src/core/core.cppm src/formula/formula.cppm
  src/ole/ole.cppm src/xls/xls.cppm src/xlsx/xlsx.cppm APPEND PROPERTY
  OBJECT_DEPENDS ${CPPXLS_STD_PCM})
add_library(cppxls STATIC
  src/core/botan.cpp
  src/core/bytes.cpp
  src/core/crypt.cpp
  src/core/ooxml_crypt.cpp
  src/core/error.cpp
  src/core/fs.cpp
  src/core/model.cpp
  src/core/text.cpp
  src/core/xml.cpp
  src/core/xml_cursor.cpp
  src/formula/decode.cpp
  src/formula/emit.cpp
  src/formula/func_table.cpp
  src/formula/lex.cpp
  src/formula/parse.cpp
  src/ole/ole.cpp
  src/xls/reader_globals.cpp
  src/xls/reader_sheet.cpp
  src/xls/reader_stream.cpp
  src/xlsx/zip.cpp
  src/xlsx/reader_sheet.cpp
  src/xlsx/reader_workbook.cpp
  src/xlsx/reader_common.cpp
  src/xlsx/seq.cpp
  src/xlsx/readonly.cpp
  src/xlsx/writer.cpp
  src/ole/cfb.cpp
  src/xls/writer.cpp)
target_sources(cppxls PUBLIC FILE_SET cxx_modules TYPE CXX_MODULES FILES
  src/core/core.cppm
  src/formula/formula.cppm
  src/ole/ole.cppm
  src/xls/xls.cppm
  src/xlsx/xlsx.cppm)
cppxls_use_std(cppxls)
target_link_libraries(cppxls PUBLIC cppxls_botan cppxls_zlib)

add_library(cppxls_test_support STATIC
  Test/fixture.cpp
  Test/corpus.cpp)
target_sources(cppxls_test_support PUBLIC FILE_SET cxx_modules TYPE CXX_MODULES FILES
  Test/fixture.cppm
  Test/corpus.cppm)
set_property(SOURCE Test/fixture.cppm Test/corpus.cppm APPEND PROPERTY
  OBJECT_DEPENDS ${CPPXLS_STD_PCM})
cppxls_use_std(cppxls_test_support)
target_link_libraries(cppxls_test_support PUBLIC cppxls)

add_executable(xls_csv_dump Test/csv_dump.cpp)
target_link_libraries(xls_csv_dump PRIVATE cppxls)
cppxls_use_std(xls_csv_dump)
target_link_options(xls_csv_dump PRIVATE ${CPPXLS_LINK_FLAGS})

file(GLOB CPPXLS_UNIT_CASE_SOURCES CONFIGURE_DEPENDS
  "${CMAKE_CURRENT_SOURCE_DIR}/Test/case_*.cpp")
add_executable(xls_unit
  Test/unit.cpp
  Test/unit_common.cpp
  ${CPPXLS_UNIT_CASE_SOURCES})
target_link_libraries(xls_unit PRIVATE cppxls cppxls_test_support)
cppxls_use_std(xls_unit)
target_link_options(xls_unit PRIVATE ${CPPXLS_LINK_FLAGS})

add_executable(xls_bench Test/bench_open.cpp)
target_link_libraries(xls_bench PRIVATE cppxls)
cppxls_use_std(xls_bench)
target_link_options(xls_bench PRIVATE ${CPPXLS_LINK_FLAGS})

add_executable(xls_write_demo Test/write_demo.cpp)
target_link_libraries(xls_write_demo PRIVATE cppxls)
cppxls_use_std(xls_write_demo)
target_link_options(xls_write_demo PRIVATE ${CPPXLS_LINK_FLAGS})

add_executable(xls_xlsx_write_demo Test/xlsx_write_demo.cpp)
target_link_libraries(xls_xlsx_write_demo PRIVATE cppxls)
cppxls_use_std(xls_xlsx_write_demo)
target_link_options(xls_xlsx_write_demo PRIVATE ${CPPXLS_LINK_FLAGS})

add_executable(xls_bench_xlsx Test/bench_xlsx.cpp)
target_link_libraries(xls_bench_xlsx PRIVATE cppxls cppxls_test_support)
cppxls_use_std(xls_bench_xlsx)
target_link_options(xls_bench_xlsx PRIVATE ${CPPXLS_LINK_FLAGS})

add_executable(xls_bench_save Test/bench_save.cpp)
target_link_libraries(xls_bench_save PRIVATE cppxls)
cppxls_use_std(xls_bench_save)
target_link_options(xls_bench_save PRIVATE ${CPPXLS_LINK_FLAGS})

add_executable(xls_fuzz_xml_trunc Test/fuzz_xml_truncate.cpp)
target_link_libraries(xls_fuzz_xml_trunc PRIVATE cppxls cppxls_test_support)
cppxls_use_std(xls_fuzz_xml_trunc)
target_link_options(xls_fuzz_xml_trunc PRIVATE ${CPPXLS_LINK_FLAGS})

enable_testing()

find_package(Python3 COMPONENTS Interpreter QUIET)
if(NOT Python3_Interpreter_FOUND)
  message(WARNING
    "Python3 not found: per-case unit tests and cross-check tests skipped")
endif()

set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
  Test/unit.cpp Test/unit_cases.hpp Script/gen_unit_cases.py
  ${CPPXLS_UNIT_CASE_SOURCES})
if(Python3_Interpreter_FOUND)
  execute_process(
    COMMAND ${Python3_EXECUTABLE}
            ${CMAKE_CURRENT_SOURCE_DIR}/Script/gen_unit_cases.py
            ${CMAKE_CURRENT_SOURCE_DIR}
    RESULT_VARIABLE CPPXLS_UNIT_CASES_RC
    OUTPUT_VARIABLE CPPXLS_UNIT_CASES
    ERROR_VARIABLE CPPXLS_UNIT_CASES_ERR
    OUTPUT_STRIP_TRAILING_WHITESPACE)
  if(NOT CPPXLS_UNIT_CASES_RC EQUAL 0)
    message(FATAL_ERROR
      "unit case registry rejected:\n${CPPXLS_UNIT_CASES_ERR}")
  endif()
  string(REPLACE "\n" ";" CPPXLS_UNIT_CASE_LIST "${CPPXLS_UNIT_CASES}")
  foreach(CPPXLS_CASE IN LISTS CPPXLS_UNIT_CASE_LIST)
    add_test(NAME ${CPPXLS_CASE} COMMAND xls_unit ${CPPXLS_CASE})
  endforeach()
  add_test(NAME unit_registry
    COMMAND ${Python3_EXECUTABLE}
            ${CMAKE_CURRENT_SOURCE_DIR}/Script/check_unit_cases.py
            $<TARGET_FILE:xls_unit>)
  set_tests_properties(unit_registry PROPERTIES
    ENVIRONMENT PYTHONIOENCODING=utf-8)
endif()

add_test(NAME unit_all COMMAND xls_unit --all)

add_test(NAME fuzz_xml_truncate COMMAND xls_fuzz_xml_trunc)
set_tests_properties(fuzz_xml_truncate PROPERTIES TIMEOUT 300)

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
endif()
