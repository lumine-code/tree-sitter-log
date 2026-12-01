#include "tree_sitter/parser.h"

enum TokenType { CHROMIUM_OPEN, HEX_ADDRESS };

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

static bool is_hex_digit(int32_t character) {
  return is_digit(character) || (character >= 'A' && character <= 'F') ||
         (character >= 'a' && character <= 'f');
}

typedef struct {
  size_t width;
  bool ipv4_octet;
} HexGroup;

static HexGroup consume_hex_group(TSLexer *lexer) {
  size_t width = 0;
  unsigned value = 0;
  bool decimal = true;
  while (width < 13 && is_hex_digit(lexer->lookahead)) {
    if (!is_digit(lexer->lookahead)) decimal = false;
    if (decimal && width < 3) value = value * 10 + lexer->lookahead - '0';
    ++width;
    lexer->advance(lexer, false);
  }
  return (HexGroup){width, decimal && width && width <= 3 && value <= 255};
}

static bool at_number_boundary(TSLexer *lexer) {
  int32_t character = lexer->lookahead;
  if (lexer->eof(lexer) || is_space(character)) return true;
  switch (character) {
    case '(': case ')': case '[': case ']': case '{': case '}':
    case '=': case '"': case '\'': case ',': case ':': case ';':
    case '/': case '-': case '.': case '%':
      return true;
    default:
      return false;
  }
}

static bool consume_ipv4_tail(TSLexer *lexer) {
  for (size_t octet = 0; octet < 3; ++octet) {
    if (!consume(lexer, '.') || !consume_hex_group(lexer).ipv4_octet) return false;
  }
  return at_number_boundary(lexer);
}

static bool ipv6_width(size_t groups, bool compressed) {
  return compressed ? groups < 8 : groups == 8;
}

static bool scan_colon_address(TSLexer *lexer, HexGroup first) {
  size_t groups = first.width ? 1 : 0;
  bool compressed = false, mac = first.width == 2, found = false;
  if (first.width > 4) return false;

  while (groups < 8 && consume(lexer, ':')) {
    if (consume(lexer, ':')) {
      if (compressed) break;
      compressed = true;
      if (at_number_boundary(lexer)) {
        lexer->mark_end(lexer);
        found = true;
      }
    } else if (!groups) {
      return false;
    }

    HexGroup group = consume_hex_group(lexer);
    if (!group.width || group.width > 4 || !at_number_boundary(lexer)) break;
    ++groups;
    mac &= group.width == 2;
    if (lexer->lookahead == '.' && group.ipv4_octet &&
        ipv6_width(groups + 1, compressed)) {
      // An embedded IPv4 address occupies two IPv6 groups.
      if (consume_ipv4_tail(lexer)) {
        lexer->mark_end(lexer);
        found = true;
      }
      break;
    }
    if (ipv6_width(groups, compressed) || (!compressed && mac && groups == 6)) {
      lexer->mark_end(lexer);
      found = true;
    }
  }

  if (found && consume(lexer, '/') && consume_digits(lexer) && at_number_boundary(lexer))
    lexer->mark_end(lexer);
  return found;
}

static bool scan_dash_address(TSLexer *lexer, HexGroup first) {
  static const size_t uuid_widths[] = {8, 4, 4, 4, 12};
  bool uuid = first.width == uuid_widths[0], mac = first.width == 2;
  bool dashed_ipv6 = first.width > 0 && first.width <= 4, found = false;
  for (size_t part = 1; part < 8 && (uuid || mac || dashed_ipv6) && consume(lexer, '-'); ++part) {
    HexGroup group = consume_hex_group(lexer);
    if (!group.width || !at_number_boundary(lexer)) break;
    uuid &= part < sizeof(uuid_widths) / sizeof(*uuid_widths) && group.width == uuid_widths[part];
    mac &= group.width == 2;
    dashed_ipv6 &= group.width <= 4;
    if ((uuid && part == 4) || (mac && part == 5) || (dashed_ipv6 && part == 7)) {
      lexer->mark_end(lexer);
      found = true;
    }
  }
  return found;
}

static bool scan_hex_address(TSLexer *lexer) {
  HexGroup first = consume_hex_group(lexer);
  if (lexer->lookahead == ':') return scan_colon_address(lexer, first);
  if (lexer->lookahead == '-') return scan_dash_address(lexer, first);
  return false;
}

bool tree_sitter_log_external_scanner_scan(void *payload, TSLexer *lexer,
                                         const bool *valid_symbols) {
  (void)payload;
  if (!valid_symbols[CHROMIUM_OPEN] && !valid_symbols[HEX_ADDRESS]) return false;

  bool line_start = lexer->is_at_included_range_start(lexer);
  size_t indentation = 0;
  while (is_space(lexer->lookahead)) {
    if (lexer->lookahead == '\n' || lexer->lookahead == '\r') line_start = true;
    ++indentation;
    lexer->advance(lexer, true);
  }

  if (valid_symbols[CHROMIUM_OPEN] && lexer->lookahead == '[' &&
      (line_start || lexer->get_column(lexer) == indentation)) {
    lexer->advance(lexer, false);
    // Validate the full header before replacing the ordinary opening bracket.
    lexer->mark_end(lexer);
    if (!is_chromium_header(lexer)) return false;
    lexer->result_symbol = CHROMIUM_OPEN;
    return true;
  }

  if (valid_symbols[HEX_ADDRESS] &&
      (is_hex_digit(lexer->lookahead) || lexer->lookahead == ':') &&
      scan_hex_address(lexer)) {
    lexer->result_symbol = HEX_ADDRESS;
    return true;
  }
  return false;
}
