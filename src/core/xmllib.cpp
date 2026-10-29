#include "core/xmllib.hpp"

#include <libxml/xmlreader.h>

#include <climits>
#include <cstring>
#include <string>

namespace cppxls::core::xmlc {

namespace {

struct ReaderBox {
  xmlTextReaderPtr p_reader{nullptr};
  std::string str_err;
};

void fn_error(void* p_ctx, const char* p_msg,
              xmlParserSeverities i_severity,
              xmlTextReaderLocatorPtr p_locator) {
  if (p_ctx == nullptr) {
    return;
  }
  ReaderBox* p_box{static_cast<ReaderBox*>(p_ctx)};
  if (p_msg != nullptr && p_box->str_err.size() < 256) {
    if (!p_box->str_err.empty()) {
      p_box->str_err.push_back(' ');
    }
    p_box->str_err.append(p_msg);
  }
  if (p_locator != nullptr && i_severity == XML_PARSER_SEVERITY_ERROR) {
    p_box->str_err += " (line " +
                      std::to_string(xmlTextReaderLocatorLineNumber(
                          p_locator)) +
                      ")";
  }
}

ReaderBox* fn_box(void* p_reader) {
  return static_cast<ReaderBox*>(p_reader);
}

}

void* reader_new(const void* p_data, size_t st_len) {
  if (p_data == nullptr || st_len == 0 ||
      st_len > static_cast<size_t>(INT_MAX)) {
    return nullptr;
  }
  ReaderBox* p_box{new ReaderBox{}};
  p_box->p_reader =
      xmlReaderForMemory(static_cast<const char*>(p_data),
                         static_cast<int>(st_len), nullptr, nullptr,
                         XML_PARSE_NOENT | XML_PARSE_NONET);
  if (p_box->p_reader == nullptr) {
    delete p_box;
    return nullptr;
  }
  xmlTextReaderSetErrorHandler(p_box->p_reader, fn_error, p_box);
  return p_box;
}

void reader_free(void* p_reader) {
  if (p_reader == nullptr) {
    return;
  }
  ReaderBox* p_box{fn_box(p_reader)};
  if (p_box->p_reader != nullptr) {
    xmlFreeTextReader(p_box->p_reader);
  }
  delete p_box;
}

int reader_read(void* p_reader) {
  ReaderBox* p_box{fn_box(p_reader)};
  p_box->str_err.clear();
  return xmlTextReaderRead(p_box->p_reader);
}

int reader_node_type(void* p_reader) {
  return xmlTextReaderNodeType(fn_box(p_reader)->p_reader);
}

int reader_depth(void* p_reader) {
  return xmlTextReaderDepth(fn_box(p_reader)->p_reader);
}

int reader_is_empty(void* p_reader) {
  return xmlTextReaderIsEmptyElement(fn_box(p_reader)->p_reader);
}

const char* reader_local_name(void* p_reader) {
  const xmlChar* p_name{
      xmlTextReaderConstLocalName(fn_box(p_reader)->p_reader)};
  return p_name == nullptr ? "" : reinterpret_cast<const char*>(p_name);
}

const char* reader_value(void* p_reader) {
  const xmlChar* p_value{xmlTextReaderConstValue(fn_box(p_reader)->p_reader)};
  return p_value == nullptr ? "" : reinterpret_cast<const char*>(p_value);
}

const char* reader_last_error(void* p_reader) {
  return fn_box(p_reader)->str_err.c_str();
}

int reader_has_error(void* p_reader) {
  return fn_box(p_reader)->str_err.empty() ? 0 : 1;
}

void* reader_get_attr(void* p_reader, const char* p_name) {
  ReaderBox* p_box{fn_box(p_reader)};
  if (p_name == nullptr) {
    return nullptr;
  }
  if (xmlTextReaderMoveToFirstAttribute(p_box->p_reader) != 1) {
    return nullptr;
  }
  void* p_found{nullptr};
  do {
    const xmlChar* p_attr{xmlTextReaderConstLocalName(p_box->p_reader)};
    if (p_attr != nullptr &&
        xmlStrcmp(p_attr, reinterpret_cast<const xmlChar*>(p_name)) == 0) {
      p_found = xmlTextReaderValue(p_box->p_reader);
      break;
    }
  } while (xmlTextReaderMoveToNextAttribute(p_box->p_reader) == 1);
  xmlTextReaderMoveToElement(p_box->p_reader);
  return p_found;
}

int reader_attr_view(void* p_reader, const char* p_name,
                     const char** pp_out) {
  ReaderBox* p_box{fn_box(p_reader)};
  if (p_name == nullptr) {
    return 0;
  }
  if (xmlTextReaderMoveToFirstAttribute(p_box->p_reader) != 1) {
    return 0;
  }
  int i_found{0};
  do {
    const xmlChar* p_attr{xmlTextReaderConstLocalName(p_box->p_reader)};
    if (p_attr != nullptr &&
        xmlStrcmp(p_attr, reinterpret_cast<const xmlChar*>(p_name)) == 0) {
      const xmlChar* p_val{xmlTextReaderConstValue(p_box->p_reader)};
      if (p_val != nullptr) {
        *pp_out = reinterpret_cast<const char*>(p_val);
        i_found = 1;
      }
      break;
    }
  } while (xmlTextReaderMoveToNextAttribute(p_box->p_reader) == 1);
  xmlTextReaderMoveToElement(p_box->p_reader);
  return i_found;
}

int reader_attr_pick3(void* p_reader, const char* p_n1, const char* p_n2,
                      const char* p_n3, const char** pp_o1,
                      const char** pp_o2, const char** pp_o3) {
  ReaderBox* p_box{fn_box(p_reader)};
  *pp_o1 = nullptr;
  *pp_o2 = nullptr;
  *pp_o3 = nullptr;
  if (xmlTextReaderMoveToFirstAttribute(p_box->p_reader) != 1) {
    return 0;
  }
  int i_found{0};
  do {
    const xmlChar* p_attr{xmlTextReaderConstLocalName(p_box->p_reader)};
    if (p_attr == nullptr) {
      continue;
    }
    const char* p_val{reinterpret_cast<const char*>(
        xmlTextReaderConstValue(p_box->p_reader))};
    if (p_val == nullptr) {
      p_val = "";
    }
    if (p_n1 != nullptr && *pp_o1 == nullptr &&
        xmlStrcmp(p_attr, reinterpret_cast<const xmlChar*>(p_n1)) == 0) {
      *pp_o1 = p_val;
      ++i_found;
    } else if (p_n2 != nullptr && *pp_o2 == nullptr &&
               xmlStrcmp(p_attr, reinterpret_cast<const xmlChar*>(p_n2)) ==
                   0) {
      *pp_o2 = p_val;
      ++i_found;
    } else if (p_n3 != nullptr && *pp_o3 == nullptr &&
               xmlStrcmp(p_attr, reinterpret_cast<const xmlChar*>(p_n3)) ==
                   0) {
      *pp_o3 = p_val;
      ++i_found;
    }
    if ((*pp_o1 != nullptr || p_n1 == nullptr) &&
        (*pp_o2 != nullptr || p_n2 == nullptr) &&
        (*pp_o3 != nullptr || p_n3 == nullptr)) {
      break;
    }
  } while (xmlTextReaderMoveToNextAttribute(p_box->p_reader) == 1);
  xmlTextReaderMoveToElement(p_box->p_reader);
  return i_found;
}

void attr_free(void* p_value) {
  if (p_value != nullptr) {
    xmlFree(p_value);
  }
}

}
