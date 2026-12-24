/* Deyimler */
#include "compiler.h"

void block(void) {
  while (!check(T_SON) && !check(T_DEGILSE) && !check(T_YAKALA) && !check(T_EOF)) {
    statement();
    if (P.panic) return;
  }
}

static void scoped_block(void) {
  scope_begin();
  block();
  scope_end();
}

static void variable(bool is_const) {
  expect(T_NAME, "değişken adı bekleniyordu");
  Token name = P.prev;
  int global = declare_name(name, is_const);
  if (match(T_ASSIGN)) expression();
  else if (is_const) error("sabite değer verilmeli");
  else emit(OP_NIL);
  define_name(name, global, is_const);
}

static void if_statement(void) {
  expression();
  match(T_ISE);
  int skip = emit_jump(OP_JF);
  scoped_block();
  if (match(T_DEGILSE)) {
    int end = emit_jump(OP_JMP);
    patch_jump(skip);
    if (check(T_EGER) && !P.cur.newline_before) {
      advance();
      if_statement();   /* 'son' zincirin sonunda bir kez yazılır */
    } else {
      scoped_block();
      expect(T_SON, "'son' bekleniyordu");
    }
    patch_jump(end);
  } else {
    patch_jump(skip);
    expect(T_SON, "'eğer' bloğunu kapatmak için 'son' bekleniyordu");
  }
}

static void loop_body(Loop *loop) {
  scoped_block();
  expect(T_SON, "döngüyü kapatmak için 'son' bekleniyordu");
  emit_loop(loop->start);
}

static void loop_enter(Loop *loop) {
  loop->outer = P.unit->loop;
  loop->start = P.unit->fn->len;
  loop->depth = P.unit->depth;
  loop->try_depth = P.unit->try_depth;
  loop->nbreak = 0;
  P.unit->loop = loop;
}

static void loop_leave(Loop *loop) {
  for (int i = 0; i < loop->nbreak; i++) patch_jump(loop->breaks[i]);
  P.unit->loop = loop->outer;
}

/* start: koşulun kodunun başladığı yer; koşul derlenmiş durumda */
static void while_tail(int start) {
  Loop loop;
  loop_enter(&loop);
  loop.start = start;
  int exit = emit_jump(OP_JF);
  loop_body(&loop);
  patch_jump(exit);
  loop_leave(&loop);
}

/* iken koşul */
static void while_statement(void) {
  int start = P.unit->fn->len;
  expression();
  while_tail(start);
}

/* Koleksiyon ya da aralık yığında derlenmiş durumda; gerisini kurar */
static void for_tail(Token name, bool range) {
  if (range) P.unit->fn->len--;      /* liste üretmeden say */
  else emit_op16(OP_CONST, constant(NUM_VAL(0)));
  add_local(synthetic(" a"), true);
  add_local(synthetic(" b"), true);
  int base = P.unit->nlocal - 2;

  Loop loop;
  loop_enter(&loop);
  emit(range ? OP_FORRANGE : OP_FORITER);
  emit((uint8_t)base);
  emit16(0xffff);
  int exit = P.unit->fn->len - 2;
  scope_begin();
  add_local(name, false);
  block();
  expect(T_SON, "döngüyü kapatmak için 'son' bekleniyordu");
  scope_end();
  emit_loop(loop.start);
  patch_jump(exit);
  loop_leave(&loop);
  scope_end();
}

static bool ends_with_range(void) {
  ObjFunc *f = P.unit->fn;
  return f->len > 0 && f->code[f->len - 1] == OP_RANGE;
}

/* her x içinde a..b   |   her x içinde koleksiyon */
static void for_statement(void) {
  expect(T_NAME, "döngü değişkeni bekleniyordu");
  Token name = P.prev;
  expect(T_ICINDE, "'içinde' bekleniyordu");
  scope_begin();
  expression();
  for_tail(name, ends_with_range());
}

/* koleksiyon içindeki her x için */
static void for_suffix(void) {
  bool range = ends_with_range();
  expect(T_HER, "'içindeki' sonrasında 'her' bekleniyordu");
  expect(T_NAME, "döngü değişkeni bekleniyordu");
  Token name = P.prev;
  expect(T_ICIN, "döngü değişkeninden sonra 'için' bekleniyordu");
  scope_begin();
  for_tail(name, range);
}

static void jump_out(bool is_break) {
  Loop *loop = P.unit->loop;
  if (!loop) { error(is_break ? "'kır' döngü dışında" : "'devam' döngü dışında"); return; }
  for (int i = P.unit->try_depth; i > loop->try_depth; i--) emit(OP_ENDTRY);
  for (int i = P.unit->nlocal - 1; i >= 0 && P.unit->locals[i].depth > loop->depth; i--)
    emit(P.unit->locals[i].captured ? OP_CLOSE : OP_POP);
  if (!is_break) emit_loop(loop->start);
  else if (loop->nbreak < 256) loop->breaks[loop->nbreak++] = emit_jump(OP_JMP);
  else error("bir döngüde çok fazla 'kır' var");
}

static void function_statement(void) {
  expect(T_NAME, "işlev adı bekleniyordu");
  Token name = P.prev;
  int global = declare_name(name, false);
  if (global < 0) {          /* özyineleme için önce adı tanımla */
    add_local(name, false);
    function_body(F_FUNCTION, str_copy(name.start, name.len));
  } else {
    function_body(F_FUNCTION, str_copy(name.start, name.len));
    define_name(name, global, false);
  }
}

static void class_statement(void) {
  expect(T_NAME, "sınıf adı bekleniyordu");
  Token name = P.prev;
  int global = declare_name(name, false);
  emit_op16(OP_CLASS, name_constant(&name));
  define_name(name, global, false);

  ClassCtx ctx = { P.klass, false };
  P.klass = &ctx;
  if (match(T_COLON)) {
    expect(T_NAME, "üst sınıf adı bekleniyordu");
    if (P.prev.len == name.len && !memcmp(P.prev.start, name.start, name.len))
      error("sınıf kendinden türeyemez");
    load_name(P.prev);
    scope_begin();
    add_local(synthetic("üst"), true);
    load_name(name);
    emit(OP_INHERIT);
    ctx.has_super = true;
  }
  load_name(name);
  while (match(T_ISLEV)) {
    expect(T_NAME, "yöntem adı bekleniyordu");
    Token m = P.prev;
    int c = name_constant(&m);
    bool init = m.len == 3 && !memcmp(m.start, "kur", 3);
    function_body(init ? F_INIT : F_METHOD, str_copy(m.start, m.len));
    emit_op16(OP_METHOD, c);
  }
  expect(T_SON, "sınıfı kapatmak için 'son' bekleniyordu");
  emit(OP_POP);
  if (ctx.has_super) scope_end();
  P.klass = ctx.outer;
}

static void try_statement(void) {
  int handler = emit_jump(OP_TRY);
  P.unit->try_depth++;
  scoped_block();
  P.unit->try_depth--;
  emit(OP_ENDTRY);
  int end = emit_jump(OP_JMP);
  patch_jump(handler);
  expect(T_YAKALA, "'yakala' bekleniyordu");
  scope_begin();
  if (check(T_NAME) && !P.cur.newline_before) {
    advance();
    add_local(P.prev, false);
  } else {
    add_local(synthetic(" hata"), true);
  }
  block();
  scope_end();
  expect(T_SON, "'dene' bloğunu kapatmak için 'son' bekleniyordu");
  patch_jump(end);
}

/* kullan "yol" [olarak ad]   |   kullan matematik */
static void import_statement(void) {
  Token path;
  if (match(T_STRING)) {
    path = P.prev;
    path.start++;
    path.len -= 2;
  } else {
    expect(T_NAME, "modül adı veya dosya yolu bekleniyordu");
    path = P.prev;
  }
  Token name = path;
  for (int i = name.len - 1; i >= 0; i--)
    if (name.start[i] == '/' || name.start[i] == '\\') {
      name.start += i + 1;
      name.len -= i + 1;
      break;
    }
  for (int i = 0; i < name.len; i++)
    if (name.start[i] == '.') { name.len = i; break; }
  if (match(T_OLARAK)) {
    expect(T_NAME, "'olarak' sonrasında ad bekleniyordu");
    name = P.prev;
  }
  int global = declare_name(name, false);
  emit_op16(OP_IMPORT, constant(OBJ_VAL(str_copy(path.start, path.len))));
  define_name(name, global, false);
}

static void return_statement(void) {
  if (P.unit->kind == F_SCRIPT) error("'döndür' yalnızca işlev içinde kullanılabilir");
  bool empty = P.cur.newline_before || check(T_SON) || check(T_SEMI) ||
               check(T_DEGILSE) || check(T_YAKALA);
  if (empty) {
    if (P.unit->kind == F_INIT) { emit(OP_GETL); emit(0); }
    else emit(OP_NIL);
  } else {
    if (P.unit->kind == F_INIT) error("'kur' içinden değer döndürülemez");
    expression();
  }
  emit(OP_RET);
}

static void expression_statement(void) {
  int start = P.unit->fn->len;
  bool assignment = false;
  if (check(T_NAME)) {
    Lexer peek = P.lexer;
    TokenType t = lexer_next(&peek).type;
    assignment = t >= T_ASSIGN && t <= T_SLASHEQ;
  }
  expression();
  /* Türkçe diziliş: "koşul iken", "koleksiyon içindeki her x için" */
  if ((check(T_IKEN) || check(T_ICINDEKI)) && !P.cur.newline_before) {
    if (assignment) error_at(&P.cur, "atamadan sonra döngü kurulamaz");
    advance();
    if (P.prev.type == T_IKEN) while_tail(start);
    else for_suffix();
    return;
  }
  ObjFunc *f = P.unit->fn;
  if (f->len >= start + 1 && (f->code[f->len - 1] == OP_SETIDX)) assignment = true;
  if (f->len >= start + 3 && f->code[f->len - 3] == OP_SETPROP) assignment = true;
  emit(vm.repl && P.unit->kind == F_SCRIPT && P.unit->depth == 0 && !assignment ? OP_ECHO : OP_POP);
}

void statement(void) {
  if (match(T_SEMI)) return;
  if (++P.nesting > 200) { error_at(&P.cur, "bloklar çok derin iç içe"); advance(); P.nesting--; return; }
  switch (P.cur.type) {
    case T_DEGISKEN: advance(); variable(false); break;
    case T_SABIT: advance(); variable(true); break;
    case T_EGER: advance(); if_statement(); break;
    case T_IKEN: advance(); while_statement(); break;
    case T_HER: advance(); for_statement(); break;
    case T_KIR: advance(); jump_out(true); break;
    case T_DEVAM: advance(); jump_out(false); break;
    case T_SINIF: advance(); class_statement(); break;
    case T_DENE: advance(); try_statement(); break;
    case T_FIRLAT: advance(); expression(); emit(OP_THROW); break;
    case T_KULLAN: advance(); import_statement(); break;
    case T_DONDUR: advance(); return_statement(); break;
    case T_ISLEV: {
      Lexer peek = P.lexer;
      if (lexer_next(&peek).type == T_NAME) { advance(); function_statement(); }
      else expression_statement();
      break;
    }
    case T_SON: case T_DEGILSE: case T_YAKALA:
      advance();
      error("fazladan blok sözcüğü");
      break;
    default: expression_statement(); break;
  }
  P.nesting--;
  if (!P.panic && !check(T_EOF) && !check(T_SEMI) && !P.cur.newline_before &&
      !check(T_SON) && !check(T_DEGILSE) && !check(T_YAKALA))
    error_at(&P.cur, "deyim sonunda yeni satır bekleniyordu");
}
