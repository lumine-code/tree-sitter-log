#include "tree_sitter/parser.h"

enum TokenType { CHROMIUM_OPEN };

static bool consume(TSLexer *lexer, int32_t character) {
  if (lexer->lookahead != character) return false;
  lexer->advance(lexer, false);
  return true;
}

static bool is_digit(int32_t character) {
  return character >= '0' && character <= '9';
}

static size_t consume_digits(TSLexer *lexer) {
  size_t count = 0;
  while (is_digit(lexer->lookahead)) {
    lexer->advance(lexer, false);
    ++count;
  }
  return count;
}

static bool consume_literal(TSLexer *lexer, const char *literal) {
  while (*literal) {
    if (!consume(lexer, *literal++)) return false;
  }
  return true;
}

static bool consume_level(TSLexer *lexer) {
  switch (lexer->lookahead) {
    case 'I': return consume_literal(lexer, "INFO");
    case 'W': return consume_literal(lexer, "WARNING");
    case 'E': return consume_literal(lexer, "ERROR");
    case 'F': return consume_literal(lexer, "FATAL");
    case 'V': return consume_literal(lexer, "VERBOSE") && consume_digits(lexer) > 0;
    default: return false;
  }
}

static bool is_file_character(int32_t character) {
  return character > ' ' && character != ':' && character != '(' &&
         character != ')' && character != '[' && character != ']';
}

static size_t consume_file_characters(TSLexer *lexer) {
  size_t length = 0;
  while (is_file_character(lexer->lookahead)) {
    lexer->advance(lexer, false);
    ++length;
  }
  return length;
}

static bool consume_location(TSLexer *lexer) {
  int32_t first = lexer->lookahead;
  size_t length = consume_file_characters(lexer);
  if (!length) return false;

  bool colon = consume(lexer, ':');
  bool drive_letter = (first >= 'A' && first <= 'Z') || (first >= 'a' && first <= 'z');
  if (colon && length == 1 && drive_letter &&
      (consume(lexer, '/') || consume(lexer, '\\'))) {
    if (!consume_file_characters(lexer)) return false;
    colon = consume(lexer, ':');
  }

  return colon ? consume_digits(lexer) > 0 && consume(lexer, ']')
               : consume(lexer, '(') && consume_digits(lexer) > 0 &&
                 consume(lexer, ')') && consume(lexer, ']');
}

static bool is_ascii_lowercase(int32_t character) {
  return character >= 'a' && character <= 'z';
}

static bool is_chromium_header(TSLexer *lexer) {
  if (is_ascii_lowercase(lexer->lookahead)) {
    do {
      lexer->advance(lexer, false);
    } while (is_ascii_lowercase(lexer->lookahead));
    if (!consume(lexer, ':')) return false;
  }

  size_t date_length = consume_digits(lexer);
  for (size_t id = 0; id < 2 && date_length && consume(lexer, ':'); ++id) {
    date_length = consume_digits(lexer);
  }
  if (date_length != 4 || !consume(lexer, '/') || consume_digits(lexer) != 6 ||
      !consume(lexer, '.')) return false;

  size_t fraction_length = consume_digits(lexer);
  if ((fraction_length != 3 && fraction_length != 6) || !consume(lexer, ':')) return false;

  if (is_digit(lexer->lookahead)) {
    consume_digits(lexer);
    if (!consume(lexer, ':')) return false;
  }

  return consume_level(lexer) && consume(lexer, ':') && consume_location(lexer);
}

void *tree_sitter_log_external_scanner_create(void) { return NULL; }
void tree_sitter_log_external_scanner_destroy(void *payload) { (void)payload; }
unsigned tree_sitter_log_external_scanner_serialize(void *payload, char *buffer) {
  (void)payload;
  (void)buffer;
  return 0;
}
void tree_sitter_log_external_scanner_deserialize(void *payload, const char *buffer, unsigned length) {
  (void)payload;
  (void)buffer;
  (void)length;
}

static bool is_space(int32_t character) {
  return character == ' ' || (character >= '\t' && character <= '\r');
}

bool tree_sitter_log_external_scanner_scan(void *payload, TSLexer *lexer,
                                         const bool *valid_symbols) {
  (void)payload;
  if (!valid_symbols[CHROMIUM_OPEN] ||
      (lexer->lookahead != '[' && !is_space(lexer->lookahead))) return false;

  bool line_start = lexer->is_at_included_range_start(lexer);
  size_t indentation = 0;
  while (is_space(lexer->lookahead)) {
    if (lexer->lookahead == '\n' || lexer->lookahead == '\r') line_start = true;
    ++indentation;
    lexer->advance(lexer, true);
  }
  if (lexer->lookahead != '[' || (!line_start && lexer->get_column(lexer) != indentation))
    return false;
  lexer->advance(lexer, false);

  // Only commit the opening bracket after seeing a complete header. The
  // grammar then tokenizes its fields without the generic number token.
  lexer->mark_end(lexer);
  if (!is_chromium_header(lexer)) return false;

  lexer->result_symbol = CHROMIUM_OPEN;
  return true;
}
