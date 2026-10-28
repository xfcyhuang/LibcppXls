#pragma once

#include <stddef.h>

namespace cppxls::core::xmlc {

void* reader_new(const void* p_data, size_t st_len);
void reader_free(void* p_reader);
int reader_read(void* p_reader);
int reader_node_type(void* p_reader);
int reader_depth(void* p_reader);
int reader_is_empty(void* p_reader);
const char* reader_local_name(void* p_reader);
const char* reader_value(void* p_reader);
const char* reader_last_error(void* p_reader);
int reader_has_error(void* p_reader);
void* reader_get_attr(void* p_reader, const char* p_name);
void attr_free(void* p_value);
int reader_attr_view(void* p_reader, const char* p_name,
                     const char** pp_out);
int reader_attr_pick3(void* p_reader, const char* p_n1, const char* p_n2,
                      const char* p_n3, const char** pp_o1,
                      const char** pp_o2, const char** pp_o3);

}
