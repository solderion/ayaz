/* Derleyicinin iç arayüzü: tek geçişte kaynak -> bayt kodu */
#ifndef COMPILER_H
#define COMPILER_H
#include "ayaz.h"
#include "lexer.h"

typedef struct { Token name; int depth; bool captured, is_const; } Local;
typedef struct { uint8_t index; bool is_local, is_const; } UpvalRef;

typedef struct Loop {
  struct Loop *outer;
  int start, depth, try_depth;
  int breaks[256], nbreak;
} Loop;

typedef enum { F_SCRIPT, F_FUNCTION, F_METHOD, F_INIT } FuncKind;

typedef struct Unit {
  struct Unit *outer;
  ObjFunc *fn;
  FuncKind kind;
  Local locals[256]; int nlocal;
  UpvalRef upvals[256];
  int depth, try_depth;
  Loop *loop;
} Unit;

typedef struct ClassCtx { struct ClassCtx *outer; bool has_super; } ClassCtx;

typedef struct {
  Lexer lexer;
  Token cur, prev;
  bool had_error, panic, incomplete;
  ObjModule *module;
  Unit *unit;
  ClassCtx *klass;
  int nesting;
} Parser;

extern Parser P;

void error_at(Token *t, const char *msg);
void error(const char *msg);
void advance(void);
bool check(TokenType t);
bool match(TokenType t);
void expect(TokenType t, const char *msg);
Token synthetic(const char *name);
void emit(uint8_t b);
void emit16(int v);
void emit_op16(uint8_t op, int v);
int emit_jump(uint8_t op);
void patch_jump(int at);
void emit_loop(int start);
int constant(Value v);
int name_constant(Token *t);
void unit_begin(Unit *u, FuncKind kind, ObjStr *name);
ObjFunc *unit_end(void);
void scope_begin(void);
void scope_end(void);
void add_local(Token name, bool is_const);
void load_name(Token name);
int declare_name(Token name, bool is_const);
void define_name(Token name, int global, bool is_const);

/* expr.c */
void expression(void);
void named(Token name, bool can_assign);
void function_body(FuncKind kind, ObjStr *name);
void argument_list(int *argc);

/* stmt.c */
void statement(void);
void block(void);

#endif
