/* İfadeler (Pratt ayrıştırıcı) */
#include "compiler.h"

typedef enum {
  PREC_NONE, PREC_OR, PREC_AND, PREC_NOT, PREC_CMP, PREC_RANGE,
  PREC_TERM, PREC_FACTOR, PREC_UNARY, PREC_POW, PREC_CALL
} Prec;

static void precedence(Prec p);

static int infix_prec(TokenType t) {
  switch (t) {
    case T_VEYA: return PREC_OR;
    case T_VE: return PREC_AND;
    case T_EQ: case T_NE: case T_LT: case T_LE: case T_GT: case T_GE:
    case T_ICINDE: return PREC_CMP;
    case T_DOTDOT: return PREC_RANGE;
    case T_PLUS: case T_MINUS: return PREC_TERM;
    case T_STAR: case T_SLASH: case T_PERCENT: return PREC_FACTOR;
    case T_CARET: return PREC_POW;
    case T_DOT: case T_LPAREN: case T_LBRACKET: return PREC_CALL;
    default: return PREC_NONE;
  }
}

void expression(void) {
  if (++P.nesting > 200) { error("ifade çok derin iç içe"); P.nesting--; return; }
  precedence(PREC_OR);
  P.nesting--;
}

/* ---- metinler ve ara değer yerleştirme ---- */
static void emit_string(const char *s, int len) {
  emit_op16(OP_CONST, constant(OBJ_VAL(str_copy(s, len))));
}

static void interpolation(const char *src, int len, int line) {
  char *code = malloc(len + 1);
  memcpy(code, src, len);
  code[len] = 0;
  Lexer lexer = P.lexer;
  Token cur = P.cur, prev = P.prev;
  lexer_init(&P.lexer, code, line);
  advance();
  expression();
  if (!check(T_EOF)) error_at(&P.cur, "metin içindeki {ifade} geçersiz");
  P.lexer = lexer;
  P.cur = cur;
  P.prev = prev;
  free(code);
}

static void string(void) {
  Token t = P.prev;
  const char *s = t.start + 1, *end = t.start + t.len - 1;
  bool braces = t.start[0] == '"';
  char *buf = malloc(t.len + 1);
  int n = 0, parts = 0;
#define FLUSH_PART() do { if (parts++) emit(OP_ADD); } while (0)
  while (s < end) {
    if (*s == '\\') {
      s++;
      char c = *s++;
      buf[n++] = c == 'n' ? '\n' : c == 't' ? '\t' : c == 'r' ? '\r' : c == '0' ? '\0' : c;
    } else if (*s == '{' && braces) {
      const char *p = ++s;
      int depth = 1;
      char inner = 0;
      for (; p < end; p++) {
        if (inner) { if (*p == '\\') p++; else if (*p == inner) inner = 0; }
        else if (*p == '"' || *p == '\'') inner = *p;
        else if (*p == '{') depth++;
        else if (*p == '}' && --depth == 0) break;
      }
      if (p >= end) { error("metindeki '{' kapatılmamış (düz '{' için \\{ yazın)"); break; }
      if (n || !parts) { emit_string(buf, n); FLUSH_PART(); n = 0; }
      interpolation(s, (int)(p - s), t.line);
      emit(OP_TOSTR);
      FLUSH_PART();
      s = p + 1;
    } else {
      buf[n++] = *s++;
    }
  }
  if (n || !parts) { emit_string(buf, n); FLUSH_PART(); }
#undef FLUSH_PART
  free(buf);
}

static void number(void) {
  char buf[64];
  int n = 0;
  for (int i = 0; i < P.prev.len && n < 63; i++)
    if (P.prev.start[i] != '_') buf[n++] = P.prev.start[i];
  buf[n] = 0;
  emit_op16(OP_CONST, constant(NUM_VAL(strtod(buf, NULL))));
}

void argument_list(int *argc) {
  int n = 0;
  if (!check(T_RPAREN)) {
    do {
      if (check(T_RPAREN)) break;
      expression();
      if (++n > 255) error("en fazla 255 bağımsız değişken olabilir");
    } while (match(T_COMMA));
  }
  expect(T_RPAREN, "')' bekleniyordu");
  *argc = n;
}

void function_body(FuncKind kind, ObjStr *name) {
  Unit u;
  unit_begin(&u, kind, name);
  scope_begin();
  expect(T_LPAREN, "'(' bekleniyordu");
  if (!check(T_RPAREN)) {
    do {
      expect(T_NAME, "parametre adı bekleniyordu");
      add_local(P.prev, false);
      if (++u.fn->arity > 255) error("en fazla 255 parametre olabilir");
    } while (match(T_COMMA));
  }
  expect(T_RPAREN, "')' bekleniyordu");
  block();
  expect(T_SON, "işlevi kapatmak için 'son' bekleniyordu");
  ObjFunc *fn = unit_end();
  emit_op16(OP_CLOSURE, constant(OBJ_VAL(fn)));
  for (int i = 0; i < fn->nupvals; i++) {
    emit(u.upvals[i].is_local);
    emit(u.upvals[i].index);
  }
}

static void super_call(void) {
  if (!P.klass || !P.klass->has_super) error("'üst' yalnızca kalıtım alan sınıfta kullanılabilir");
  expect(T_DOT, "'üst' sonrasında '.' bekleniyordu");
  expect(T_NAME, "üst sınıf yöntem adı bekleniyordu");
  int name = name_constant(&P.prev);
  load_name(synthetic("ben"));
  expect(T_LPAREN, "'(' bekleniyordu");
  int argc;
  argument_list(&argc);
  load_name(synthetic("üst"));
  emit_op16(OP_SUPER_INVOKE, name);
  emit((uint8_t)argc);
}

static void prefix(bool can_assign) {
  advance();
  switch (P.prev.type) {
    case T_NUMBER: number(); break;
    case T_STRING: string(); break;
    case T_DOGRU: emit(OP_TRUE); break;
    case T_YANLIS: emit(OP_FALSE); break;
    case T_BOS: emit(OP_NIL); break;
    case T_NAME: named(P.prev, can_assign); break;
    case T_BEN:
      if (!P.klass) error("'ben' yalnızca sınıf içinde kullanılabilir");
      load_name(synthetic("ben"));
      break;
    case T_UST: super_call(); break;
    case T_ISLEV: function_body(F_FUNCTION, NULL); break;
    case T_MINUS: precedence(PREC_UNARY); emit(OP_NEG); break;
    case T_DEGIL: precedence(PREC_NOT); emit(OP_NOT); break;
    case T_LPAREN:
      expression();
      expect(T_RPAREN, "')' bekleniyordu");
      break;
    case T_LBRACKET: {
      int n = 0;
      while (!check(T_RBRACKET) && !check(T_EOF)) {
        expression();
        n++;
        if (!match(T_COMMA)) break;
      }
      expect(T_RBRACKET, "']' bekleniyordu");
      if (n > 0xffff) error("liste çok uzun");
      emit_op16(OP_LIST, n);
      break;
    }
    case T_LBRACE: {
      int n = 0;
      while (!check(T_RBRACE) && !check(T_EOF)) {
        expression();
        expect(T_COLON, "sözlükte ':' bekleniyordu");
        expression();
        n++;
        if (!match(T_COMMA)) break;
      }
      expect(T_RBRACE, "'}' bekleniyordu");
      if (n > 0xffff) error("sözlük çok uzun");
      emit_op16(OP_MAP, n);
      break;
    }
    default: error("ifade bekleniyordu");
  }
}

static bool compound_assign(void) {
  return match(T_PLUSEQ) || match(T_MINUSEQ) || match(T_STAREQ) || match(T_SLASHEQ);
}

static void emit_compound(TokenType op) {
  expression();
  emit(op == T_PLUSEQ ? OP_ADD : op == T_MINUSEQ ? OP_SUB : op == T_STAREQ ? OP_MUL : OP_DIV);
}

static void infix(bool can_assign) {
  TokenType op = P.prev.type;
  switch (op) {
    case T_VE: case T_VEYA: {
      int end = emit_jump(op == T_VE ? OP_JF_KEEP : OP_JT_KEEP);
      emit(OP_POP);
      precedence((Prec)(infix_prec(op) + 1));
      patch_jump(end);
      return;
    }
    case T_DOT: {
      expect(T_NAME, "'.' sonrasında ad bekleniyordu");
      int name = name_constant(&P.prev);
      if (can_assign && match(T_ASSIGN)) {
        expression();
        emit_op16(OP_SETPROP, name);
      } else if (can_assign && compound_assign()) {
        TokenType c = P.prev.type;
        emit(OP_DUP);
        emit_op16(OP_GETPROP, name);
        emit_compound(c);
        emit_op16(OP_SETPROP, name);
      } else if (check(T_LPAREN) && !P.cur.newline_before) {
        advance();
        int argc;
        argument_list(&argc);
        emit_op16(OP_INVOKE, name);
        emit((uint8_t)argc);
      } else {
        emit_op16(OP_GETPROP, name);
      }
      return;
    }
    case T_LPAREN: {
      int argc;
      argument_list(&argc);
      emit(OP_CALL);
      emit((uint8_t)argc);
      return;
    }
    case T_LBRACKET:
      expression();
      expect(T_RBRACKET, "']' bekleniyordu");
      if (can_assign && match(T_ASSIGN)) {
        expression();
        emit(OP_SETIDX);
      } else if (can_assign && compound_assign()) {
        TokenType c = P.prev.type;
        emit(OP_DUP2);
        emit(OP_GETIDX);
        emit_compound(c);
        emit(OP_SETIDX);
      } else {
        emit(OP_GETIDX);
      }
      return;
    case T_CARET:  /* sağdan birleşir */
      precedence(PREC_UNARY);
      emit(OP_POW);
      return;
    default: break;
  }
  int start = P.unit->fn->len;
  precedence((Prec)(infix_prec(op) + 1));
  /* sağ taraf tek bir sayı sabitiyse hızlı komut kullan */
  ObjFunc *f = P.unit->fn;
  if ((op == T_PLUS || op == T_MINUS) && f->len - start == 3 && f->code[start] == OP_CONST &&
      IS_NUM(f->consts[(f->code[start + 1] << 8) | f->code[start + 2]])) {
    f->code[start] = op == T_PLUS ? OP_ADDK : OP_SUBK;
    return;
  }
  switch (op) {
    case T_EQ: emit(OP_EQ); break;
    case T_NE: emit(OP_NE); break;
    case T_LT: emit(OP_LT); break;
    case T_LE: emit(OP_LE); break;
    case T_GT: emit(OP_GT); break;
    case T_GE: emit(OP_GE); break;
    case T_ICINDE: emit(OP_IN); break;
    case T_DOTDOT: emit(OP_RANGE); break;
    case T_PLUS: emit(OP_ADD); break;
    case T_MINUS: emit(OP_SUB); break;
    case T_STAR: emit(OP_MUL); break;
    case T_SLASH: emit(OP_DIV); break;
    case T_PERCENT: emit(OP_MOD); break;
    default: break;
  }
}

static void precedence(Prec p) {
  bool can_assign = p <= PREC_OR;
  prefix(can_assign);
  for (;;) {
    TokenType t = P.cur.type;
    if (infix_prec(t) < (int)p) break;
    /* yeni satırdaki '(' veya '[' yeni bir deyim başlatır */
    if ((t == T_LPAREN || t == T_LBRACKET) && P.cur.newline_before) break;
    advance();
    infix(can_assign);
  }
  if (can_assign && (check(T_ASSIGN) || check(T_PLUSEQ) || check(T_MINUSEQ))) {
    advance();
    error("buraya atama yapılamaz");
  }
}
