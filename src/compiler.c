/* Derleyici altyapısı: hata, kod üretimi, kapsam ve ad çözümleme */
#include "compiler.h"

Parser P;

void error_at(Token *t, const char *msg) {
  if (P.panic) return;
  P.panic = true;
  P.had_error = true;
  if (t->type == T_EOF) P.incomplete = true;
  if (vm.repl && P.incomplete) return;
  fprintf(stderr, "[%s, satır %d] sözdizimi hatası: %s",
          P.module->name->chars, t->line, msg);
  if (t->type == T_EOF) fprintf(stderr, " (dosya sonunda)\n");
  else if (t->type == T_ERROR) fprintf(stderr, "\n");
  else fprintf(stderr, " ('%.*s' yakınında)\n", t->len, t->start);
}

void error(const char *msg) { error_at(&P.prev, msg); }

void advance(void) {
  P.prev = P.cur;
  for (;;) {
    P.cur = lexer_next(&P.lexer);
    if (P.cur.type != T_ERROR) break;
    if (strstr(P.cur.start, "kapatılmamış")) P.incomplete = true;
    error_at(&P.cur, P.cur.start);
  }
}

bool check(TokenType t) { return P.cur.type == t; }

bool match(TokenType t) {
  if (!check(t)) return false;
  advance();
  return true;
}

void expect(TokenType t, const char *msg) {
  if (check(t)) advance();
  else error_at(&P.cur, msg);
}

Token synthetic(const char *name) {
  Token t = { T_NAME, name, (int)strlen(name), P.prev.line, false };
  return t;
}

/* ---- kod üretimi ---- */
void emit(uint8_t b) {
  ObjFunc *f = P.unit->fn;
  if (f->len >= f->cap) {
    int cap = f->cap ? f->cap * 2 : 64;
    f->code = mem_resize(f->code, f->cap, cap);
    f->lines = mem_resize(f->lines, f->cap * sizeof(int), cap * sizeof(int));
    f->cap = cap;
  }
  f->code[f->len] = b;
  f->lines[f->len++] = P.prev.line;
}

void emit16(int v) { emit((v >> 8) & 0xff); emit(v & 0xff); }
void emit_op16(uint8_t op, int v) { emit(op); emit16(v); }
int emit_jump(uint8_t op) { emit(op); emit16(0xffff); return P.unit->fn->len - 2; }

void patch_jump(int at) {
  int off = P.unit->fn->len - at - 2;
  if (off > 0xffff) error("atlanacak kod çok uzun");
  P.unit->fn->code[at] = (off >> 8) & 0xff;
  P.unit->fn->code[at + 1] = off & 0xff;
}

void emit_loop(int start) {
  emit(OP_LOOP);
  int off = P.unit->fn->len - start + 2;
  if (off > 0xffff) error("döngü gövdesi çok uzun");
  emit16(off);
}

int constant(Value v) {
  ObjFunc *f = P.unit->fn;
  for (int i = 0; i < f->nconst; i++)
    if (f->consts[i] == v) return i;
  if (f->nconst >= f->ccap) {
    int cap = f->ccap ? f->ccap * 2 : 16;
    f->consts = mem_resize(f->consts, f->ccap * sizeof(Value), cap * sizeof(Value));
    f->ccap = cap;
  }
  if (f->nconst >= 0xffff) { error("çok fazla sabit değer"); return 0; }
  f->consts[f->nconst] = v;
  return f->nconst++;
}

int name_constant(Token *t) { return constant(OBJ_VAL(str_copy(t->start, t->len))); }

/* ---- birimler ve kapsamlar ---- */
void unit_begin(Unit *u, FuncKind kind, ObjStr *name) {
  memset(u, 0, sizeof *u);
  u->outer = P.unit;
  u->kind = kind;
  u->fn = func_new(P.module);
  u->fn->name = name;
  P.unit = u;
  /* 0. yuva: çağrılan işlev ya da 'ben' */
  Local *l = &u->locals[u->nlocal++];
  l->name = synthetic(kind == F_METHOD || kind == F_INIT ? "ben" : "");
  l->depth = 0;
  l->captured = false;
  l->is_const = true;
}

ObjFunc *unit_end(void) {
  if (P.unit->kind == F_INIT) { emit(OP_GETL); emit(0); }
  else emit(OP_NIL);
  emit(OP_RET);
  ObjFunc *fn = P.unit->fn;
  P.unit = P.unit->outer;
  return fn;
}

void scope_begin(void) { P.unit->depth++; }

void scope_end(void) {
  Unit *u = P.unit;
  u->depth--;
  while (u->nlocal && u->locals[u->nlocal - 1].depth > u->depth)
    emit(u->locals[--u->nlocal].captured ? OP_CLOSE : OP_POP);
}

static bool same_name(Token *a, Token *b) {
  return a->len == b->len && memcmp(a->start, b->start, a->len) == 0;
}

void add_local(Token name, bool is_const) {
  Unit *u = P.unit;
  if (u->nlocal >= 256) { error("bir işlevde çok fazla yerel değişken var"); return; }
  Local *l = &u->locals[u->nlocal++];
  l->name = name;
  l->depth = u->depth;
  l->captured = false;
  l->is_const = is_const;
}

static int find_local(Unit *u, Token *name) {
  for (int i = u->nlocal - 1; i >= 0; i--)
    if (same_name(&u->locals[i].name, name)) return i;
  return -1;
}

static int add_upval(Unit *u, uint8_t index, bool is_local, bool is_const) {
  for (int i = 0; i < u->fn->nupvals; i++)
    if (u->upvals[i].index == index && u->upvals[i].is_local == is_local) return i;
  if (u->fn->nupvals >= 255) { error("çok fazla dış değişken yakalandı"); return 0; }
  u->upvals[u->fn->nupvals] = (UpvalRef){ index, is_local, is_const };
  return u->fn->nupvals++;
}

static int find_upval(Unit *u, Token *name) {
  if (!u->outer) return -1;
  int i = find_local(u->outer, name);
  if (i >= 0) {
    u->outer->locals[i].captured = true;
    return add_upval(u, (uint8_t)i, true, u->outer->locals[i].is_const);
  }
  i = find_upval(u->outer, name);
  if (i >= 0) return add_upval(u, (uint8_t)i, false, u->outer->upvals[i].is_const);
  return -1;
}

static void emit_access(Token name, bool set) {
  int i = find_local(P.unit, &name);
  if (i >= 0) {
    if (set && P.unit->locals[i].is_const && i != 0) error("sabit değiştirilemez");
    if (set && i == 0) error("'ben' değiştirilemez");
    emit(set ? OP_SETL : OP_GETL); emit((uint8_t)i);
    return;
  }
  i = find_upval(P.unit, &name);
  if (i >= 0) {
    if (set && P.unit->upvals[i].is_const) error("sabit değiştirilemez");
    emit(set ? OP_SETU : OP_GETU); emit((uint8_t)i);
    return;
  }
  i = module_slot(P.module, str_copy(name.start, name.len));
  if (set && P.module->is_const[i]) error("sabit değiştirilemez");
  emit_op16(set ? OP_SETG : OP_GETG, i);
}

void load_name(Token name) { emit_access(name, false); }

void named(Token name, bool can_assign) {
  if (can_assign && match(T_ASSIGN)) {
    expression();
    emit_access(name, true);
  } else if (can_assign && (check(T_PLUSEQ) || check(T_MINUSEQ) || check(T_STAREQ) || check(T_SLASHEQ))) {
    advance();
    TokenType op = P.prev.type;
    emit_access(name, false);
    expression();
    emit(op == T_PLUSEQ ? OP_ADD : op == T_MINUSEQ ? OP_SUB : op == T_STAREQ ? OP_MUL : OP_DIV);
    emit_access(name, true);
  } else {
    emit_access(name, false);
  }
}

static bool top_level(void) { return P.unit->kind == F_SCRIPT && P.unit->depth == 0; }

/* Bildirim: genel adsa sıra numarasını, yerelse -1 döndürür */
int declare_name(Token name, bool is_const) {
  if (top_level()) {
    int i = module_slot(P.module, str_copy(name.start, name.len));
    if (P.module->is_const[i] && !vm.repl) error("sabit yeniden tanımlanamaz");
    return i;
  }
  for (int i = P.unit->nlocal - 1; i >= 0 && P.unit->locals[i].depth == P.unit->depth; i--)
    if (same_name(&P.unit->locals[i].name, &name)) error("bu ad bu kapsamda zaten tanımlı");
  (void)is_const;
  return -1;
}

void define_name(Token name, int global, bool is_const) {
  if (global >= 0) {
    emit_op16(OP_DEFG, global);
    P.module->is_const[global] = is_const;
  } else {
    add_local(name, is_const);
  }
}

static void synchronize(void) {
  P.panic = false;
  while (!check(T_EOF)) {
    advance();
    if (P.cur.newline_before) return;
  }
}

ObjFunc *compile(const char *source, ObjModule *module, bool *incomplete) {
  Parser saved = P;
  memset(&P, 0, sizeof P);
  P.module = module;
  lexer_init(&P.lexer, source, 1);
  Unit unit;
  unit_begin(&unit, F_SCRIPT, NULL);
  advance();
  while (!check(T_EOF)) {
    statement();
    if (P.panic) synchronize();
  }
  ObjFunc *fn = unit_end();
  bool failed = P.had_error;
  if (incomplete) *incomplete = P.incomplete;
  P = saved;
  return failed ? NULL : fn;
}
