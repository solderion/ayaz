#include <string.h>
#include "lexer.h"

static const struct { const char *word; TokenType type; } KEYWORDS[] = {
  {"değişken", T_DEGISKEN}, {"sabit", T_SABIT}, {"eğer", T_EGER}, {"ise", T_ISE},
  {"değilse", T_DEGILSE}, {"son", T_SON}, {"iken", T_IKEN}, {"her", T_HER},
  {"içinde", T_ICINDE}, {"işlev", T_ISLEV}, {"döndür", T_DONDUR}, {"sınıf", T_SINIF},
  {"ben", T_BEN}, {"üst", T_UST}, {"doğru", T_DOGRU}, {"yanlış", T_YANLIS},
  {"boş", T_BOS}, {"ve", T_VE}, {"veya", T_VEYA}, {"değil", T_DEGIL}, {"kır", T_KIR},
  {"devam", T_DEVAM}, {"dene", T_DENE}, {"yakala", T_YAKALA}, {"fırlat", T_FIRLAT},
  {"kullan", T_KULLAN}, {"olarak", T_OLARAK}, {"içindeki", T_ICINDEKI}, {"için", T_ICIN},
};

void lexer_init(Lexer *l, const char *source, int line) {
  if (strncmp(source, "\xEF\xBB\xBF", 3) == 0) source += 3;
  l->cur = source;
  l->line = line;
}

static int is_digit(char c) { return c >= '0' && c <= '9'; }
/* ASCII dışı her bayt harf sayılır: Türkçe adlar doğrudan kullanılabilir */
static int is_alpha(char c) {
  return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' || (unsigned char)c >= 0x80;
}

static Token make(Lexer *l, TokenType type, const char *start, int newline) {
  Token t = { type, start, (int)(l->cur - start), l->line, newline != 0 };
  return t;
}

static Token error(Lexer *l, const char *msg, int newline) {
  Token t = { T_ERROR, msg, (int)strlen(msg), l->line, newline != 0 };
  return t;
}

Token lexer_next(Lexer *l) {
  int nl = 0;
  for (;;) {
    char c = *l->cur;
    if (c == ' ' || c == '\t' || c == '\r') l->cur++;
    else if (c == '\n') { l->cur++; l->line++; nl = 1; }
    else if (c == '#') { while (*l->cur && *l->cur != '\n') l->cur++; }
    else break;
  }
  const char *s = l->cur;
  if (!*s) return make(l, T_EOF, s, 1);
  char c = *l->cur++;

  if (is_alpha(c)) {
    while (is_alpha(*l->cur) || is_digit(*l->cur)) l->cur++;
    int len = (int)(l->cur - s);
    for (size_t i = 0; i < sizeof KEYWORDS / sizeof *KEYWORDS; i++)
      if ((int)strlen(KEYWORDS[i].word) == len && memcmp(KEYWORDS[i].word, s, len) == 0)
        return make(l, KEYWORDS[i].type, s, nl);
    return make(l, T_NAME, s, nl);
  }
  if (is_digit(c)) {
    while (is_digit(*l->cur) || *l->cur == '_') l->cur++;
    if (*l->cur == '.' && is_digit(l->cur[1])) {
      l->cur++;
      while (is_digit(*l->cur)) l->cur++;
    }
    if ((*l->cur == 'e' || *l->cur == 'E') &&
        (is_digit(l->cur[1]) || ((l->cur[1] == '-' || l->cur[1] == '+') && is_digit(l->cur[2])))) {
      l->cur += 2;
      while (is_digit(*l->cur)) l->cur++;
    }
    return make(l, T_NUMBER, s, nl);
  }
  if (c == '"' || c == '\'') {
    /* {ifade} içindeki tırnaklar metni bitirmez */
    int depth = 0, line = l->line;
    char inner = 0;
    while (*l->cur) {
      char d = *l->cur;
      if (d == '\\' && l->cur[1]) { l->cur += 2; continue; }
      if (inner) { if (d == inner) inner = 0; }
      else if (depth > 0) {
        if (d == '"' || d == '\'') inner = d;
        else if (d == '{') depth++;
        else if (d == '}') depth--;
      } else if (d == c) break;
      else if (d == '{' && c == '"') depth++;
      if (d == '\n') l->line++;
      l->cur++;
    }
    if (!*l->cur) return error(l, "metin kapatılmamış", nl);
    l->cur++;
    Token t = make(l, T_STRING, s, nl);
    t.line = line;
    return t;
  }

#define TWO(next, a, b) (*l->cur == next ? (l->cur++, make(l, a, s, nl)) : make(l, b, s, nl))
  switch (c) {
    case '(': return make(l, T_LPAREN, s, nl);
    case ')': return make(l, T_RPAREN, s, nl);
    case '[': return make(l, T_LBRACKET, s, nl);
    case ']': return make(l, T_RBRACKET, s, nl);
    case '{': return make(l, T_LBRACE, s, nl);
    case '}': return make(l, T_RBRACE, s, nl);
    case ',': return make(l, T_COMMA, s, nl);
    case ':': return make(l, T_COLON, s, nl);
    case ';': return make(l, T_SEMI, s, nl);
    case '%': return make(l, T_PERCENT, s, nl);
    case '^': return make(l, T_CARET, s, nl);
    case '.': return TWO('.', T_DOTDOT, T_DOT);
    case '+': return TWO('=', T_PLUSEQ, T_PLUS);
    case '-': return TWO('=', T_MINUSEQ, T_MINUS);
    case '*': return TWO('=', T_STAREQ, T_STAR);
    case '/': return TWO('=', T_SLASHEQ, T_SLASH);
    case '=': return TWO('=', T_EQ, T_ASSIGN);
    case '<': return TWO('=', T_LE, T_LT);
    case '>': return TWO('=', T_GE, T_GT);
    case '!': if (*l->cur == '=') { l->cur++; return make(l, T_NE, s, nl); } break;
  }
#undef TWO
  return error(l, "beklenmeyen karakter", nl);
}
