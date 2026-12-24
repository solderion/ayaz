/* Sözcük çözümleyici */
#ifndef LEXER_H
#define LEXER_H
#include <stdbool.h>

typedef enum {
  T_EOF, T_ERROR, T_NUMBER, T_STRING, T_NAME,
  T_LPAREN, T_RPAREN, T_LBRACKET, T_RBRACKET, T_LBRACE, T_RBRACE,
  T_COMMA, T_DOT, T_DOTDOT, T_COLON, T_SEMI,
  T_PLUS, T_MINUS, T_STAR, T_SLASH, T_PERCENT, T_CARET,
  T_ASSIGN, T_PLUSEQ, T_MINUSEQ, T_STAREQ, T_SLASHEQ,
  T_EQ, T_NE, T_LT, T_LE, T_GT, T_GE,
  /* anahtar sözcükler */
  T_DEGISKEN, T_SABIT, T_EGER, T_ISE, T_DEGILSE, T_SON, T_IKEN, T_HER, T_ICINDE,
  T_ISLEV, T_DONDUR, T_SINIF, T_BEN, T_UST, T_DOGRU, T_YANLIS, T_BOS,
  T_VE, T_VEYA, T_DEGIL, T_KIR, T_DEVAM, T_DENE, T_YAKALA, T_FIRLAT,
  T_KULLAN, T_OLARAK, T_ICINDEKI, T_ICIN
} TokenType;

typedef struct {
  TokenType type;
  const char *start;
  int len, line;
  bool newline_before;
} Token;

typedef struct { const char *cur; int line; } Lexer;

void lexer_init(Lexer *l, const char *source, int line);
Token lexer_next(Lexer *l);

#endif
