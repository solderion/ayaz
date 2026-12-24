/* Yorumlayıcı döngüsü */
#include "vm.h"

VM vm;

void vm_init(void) {
  memset(&vm, 0, sizeof vm);
  vm.stack = malloc(sizeof(Value) * STACK_MAX);
  if (!vm.stack) exit(70);
  vm.sp = vm.stack;
  vm.next_gc = 32u << 20;
  vm.error = VAL_NIL;
  vm.s_init = str_cstr("kur");
  builtins_init();
  methods_init();
}

static void build_trace(void) {
  int n = 0;
  vm.trace[0] = 0;
  for (int i = vm.frame_count - 1; i >= 0 && n < (int)sizeof vm.trace - 256; i--) {
    if (vm.frame_count - 1 - i == 8) {
      n += snprintf(vm.trace + n, sizeof vm.trace - n, "  ...\n");
      break;
    }
    Frame *f = &vm.frames[i];
    ObjFunc *fn = f->closure->fn;
    int at = (int)(f->ip - fn->code) - 1;
    n += snprintf(vm.trace + n, sizeof vm.trace - n, "  %s, satır %d (%s)\n",
                  fn->module->name->chars, fn->lines[at < 0 ? 0 : at],
                  fn->name ? fn->name->chars : "ana program");
  }
}

void vm_report(void) {
  fflush(stdout);
  fprintf(stderr, "Hata: %s\n%s", value_to_str(vm.error)->chars, vm.trace);
  vm.has_error = false;
  vm.error = VAL_NIL;
  vm.trace[0] = 0;
}

/* base_frames: bu çalıştırmanın başladığı çerçeve derinliği */
static bool run(int base_frames) {
  Frame *frame;
  register uint8_t *ip;
  register Value *sp;
  Value *slots, *consts;
  ObjModule *module;

#define SAVE() (frame->ip = ip, vm.sp = sp)
#define LOAD() (frame = &vm.frames[vm.frame_count - 1], ip = frame->ip, sp = vm.sp, \
                slots = frame->slots, consts = frame->closure->fn->consts, \
                module = frame->closure->fn->module)
#define BYTE() (*ip++)
#define SHORT() (ip += 2, (uint16_t)((ip[-2] << 8) | ip[-1]))
#define PUSH(v) (*sp++ = (v))
#define POP() (*--sp)
#define PEEK(n) (sp[-1 - (n)])
#define FAIL(...) do { SAVE(); vm_error(__VA_ARGS__); goto failed; } while (0)
#define CHECK(expr) do { SAVE(); if (!(expr)) goto failed; } while (0)
#define GC_POINT() do { if (vm.gc_pending) { SAVE(); gc_collect(); } } while (0)

  static void *dispatch[] = {
#define X(n) &&L_##n,
    OPCODES(X)
#undef X
  };
#define CASE(n) L_##n:
#define NEXT() goto *dispatch[*ip++]

  LOAD();
  NEXT();

  CASE(CONST) { PUSH(consts[SHORT()]); NEXT(); }
  CASE(NIL) { PUSH(VAL_NIL); NEXT(); }
  CASE(TRUE) { PUSH(VAL_TRUE); NEXT(); }
  CASE(FALSE) { PUSH(VAL_FALSE); NEXT(); }
  CASE(POP) { sp--; NEXT(); }
  CASE(DUP) { Value v = PEEK(0); PUSH(v); NEXT(); }
  CASE(DUP2) { sp[0] = sp[-2]; sp[1] = sp[-1]; sp += 2; NEXT(); }
  CASE(ECHO) {
    Value v = POP();
    if (v != VAL_NIL) printf("%s\n", value_to_str(v)->chars);
    NEXT();
  }
  CASE(GETL) { PUSH(slots[BYTE()]); NEXT(); }
  CASE(SETL) { slots[BYTE()] = PEEK(0); NEXT(); }
  CASE(GETG) {
    int i = SHORT();
    Value v = module->slots[i];
    if (v == VAL_UNDEF) FAIL("tanımsız ad: '%s'", module->slot_names[i]->chars);
    PUSH(v);
    NEXT();
  }
  CASE(SETG) {
    int i = SHORT();
    if (module->slots[i] == VAL_UNDEF)
      FAIL("'%s' tanımlanmamış (önce 'değişken %s' yazın)",
           module->slot_names[i]->chars, module->slot_names[i]->chars);
    module->slots[i] = PEEK(0);
    NEXT();
  }
  CASE(DEFG) { int i = SHORT(); module->slots[i] = POP(); NEXT(); }
  CASE(GETU) { PUSH(*frame->closure->upvals[BYTE()]->location); NEXT(); }
  CASE(SETU) { *frame->closure->upvals[BYTE()]->location = PEEK(0); NEXT(); }

  CASE(GETPROP) {
    ObjStr *name = AS_STR(consts[SHORT()]);
    Value v;
    CHECK(get_property(PEEK(0), name, &v));
    PEEK(0) = v;
    NEXT();
  }
  CASE(SETPROP) {
    Value name = consts[SHORT()];
    if (!IS_TYPE(PEEK(1), O_INSTANCE)) FAIL("'%s' türünde alan değiştirilemez", type_name(PEEK(1)));
    table_set(&((ObjInstance *)AS_OBJ(PEEK(1)))->fields, name, PEEK(0));
    sp[-2] = sp[-1];
    sp--;
    NEXT();
  }
  CASE(GETIDX) {
    Value obj = PEEK(1), key = PEEK(0), v;
    if (IS_TYPE(obj, O_LIST) && IS_NUM(key)) {   /* hızlı yol */
      double d = AS_NUM(key);
      int i = (int)d;
      if (i == d && i >= 0 && i < AS_LIST(obj)->count) {
        sp--;
        PEEK(0) = AS_LIST(obj)->items[i];
        NEXT();
      }
    }
    CHECK(get_index(obj, key, &v));
    sp--;
    PEEK(0) = v;
    NEXT();
  }
  CASE(SETIDX) {
    CHECK(set_index(PEEK(2), PEEK(1), PEEK(0)));
    sp[-3] = sp[-1];
    sp -= 2;
    NEXT();
  }

  CASE(EQ) { Value b = POP(); PEEK(0) = BOOL_VAL(values_equal(PEEK(0), b)); NEXT(); }
  CASE(NE) { Value b = POP(); PEEK(0) = BOOL_VAL(!values_equal(PEEK(0), b)); NEXT(); }

#define COMPARE(op) do { \
    Value b = PEEK(0), a = PEEK(1); \
    if (IS_NUM(a) && IS_NUM(b)) { sp--; PEEK(0) = BOOL_VAL(AS_NUM(a) op AS_NUM(b)); } \
    else if (IS_STR(a) && IS_STR(b)) { sp--; PEEK(0) = BOOL_VAL(str_compare(AS_STR(a), AS_STR(b)) op 0); } \
    else FAIL("%s ile %s karşılaştırılamaz", type_name(a), type_name(b)); \
    NEXT(); } while (0)
  CASE(LT) { COMPARE(<); }
  CASE(LE) { COMPARE(<=); }
  CASE(GT) { COMPARE(>); }
  CASE(GE) { COMPARE(>=); }

#define ARITH(expr) do { \
    Value vb = PEEK(0), va = PEEK(1); \
    if (!IS_NUM(va) || !IS_NUM(vb)) FAIL("bu işlem sayı gerektirir (%s, %s)", type_name(va), type_name(vb)); \
    double a = AS_NUM(va), b = AS_NUM(vb); \
    sp--; PEEK(0) = NUM_VAL(expr); \
    NEXT(); } while (0)

  CASE(ADD) {
    Value b = PEEK(0), a = PEEK(1);
    if (IS_NUM(a) && IS_NUM(b)) { sp--; PEEK(0) = NUM_VAL(AS_NUM(a) + AS_NUM(b)); NEXT(); }
    if (IS_STR(a) && IS_STR(b)) {
      int la = AS_STR(a)->len, lb = AS_STR(b)->len;
      char *buf = malloc((size_t)la + lb + 1);
      if (!buf) FAIL("bellek tükendi");
      memcpy(buf, AS_CSTR(a), la);
      memcpy(buf + la, AS_CSTR(b), lb);
      Value r = OBJ_VAL(str_copy(buf, la + lb));
      free(buf);
      sp--;
      PEEK(0) = r;
      GC_POINT();
      NEXT();
    }
    if (IS_TYPE(a, O_LIST) && IS_TYPE(b, O_LIST)) {
      ObjList *r = list_new();
      for (int i = 0; i < AS_LIST(a)->count; i++) list_push(r, AS_LIST(a)->items[i]);
      for (int i = 0; i < AS_LIST(b)->count; i++) list_push(r, AS_LIST(b)->items[i]);
      sp--;
      PEEK(0) = OBJ_VAL(r);
      GC_POINT();
      NEXT();
    }
    FAIL("'+' %s ile %s için kullanılamaz (metne çevirmek için \"{x}\" yazın)", type_name(a), type_name(b));
  }
  CASE(SUB) { ARITH(a - b); }
  CASE(MUL) { ARITH(a * b); }
  CASE(DIV) {
    if (PEEK(0) == NUM_VAL(0)) FAIL("sıfıra bölme");
    ARITH(a / b);
  }
  CASE(MOD) {
    if (PEEK(0) == NUM_VAL(0)) FAIL("sıfıra bölme");
    ARITH(fmod(a, b));
  }
  CASE(POW) { ARITH(pow(a, b)); }
  CASE(ADDK) {
    Value k = consts[SHORT()];
    if (IS_NUM(PEEK(0))) { PEEK(0) = NUM_VAL(AS_NUM(PEEK(0)) + AS_NUM(k)); NEXT(); }
    FAIL("'+' %s ile sayı için kullanılamaz", type_name(PEEK(0)));
  }
  CASE(SUBK) {
    Value k = consts[SHORT()];
    if (IS_NUM(PEEK(0))) { PEEK(0) = NUM_VAL(AS_NUM(PEEK(0)) - AS_NUM(k)); NEXT(); }
    FAIL("'-' %s ile sayı için kullanılamaz", type_name(PEEK(0)));
  }
  CASE(NEG) {
    if (!IS_NUM(PEEK(0))) FAIL("'-' yalnızca sayılarda kullanılır");
    PEEK(0) = NUM_VAL(-AS_NUM(PEEK(0)));
    NEXT();
  }
  CASE(NOT) { PEEK(0) = BOOL_VAL(FALSY(PEEK(0))); NEXT(); }
  CASE(IN) {
    bool r;
    CHECK(contains(PEEK(1), PEEK(0), &r));
    sp--;
    PEEK(0) = BOOL_VAL(r);
    NEXT();
  }

  CASE(JMP) { int off = SHORT(); ip += off; NEXT(); }
  CASE(JF) { int off = SHORT(); Value v = POP(); if (FALSY(v)) ip += off; NEXT(); }
  CASE(JF_KEEP) { int off = SHORT(); if (FALSY(PEEK(0))) ip += off; NEXT(); }
  CASE(JT_KEEP) { int off = SHORT(); if (!FALSY(PEEK(0))) ip += off; NEXT(); }
  CASE(LOOP) { int off = SHORT(); ip -= off; GC_POINT(); NEXT(); }

  CASE(CALL) {
    int argc = BYTE();
    GC_POINT();
    CHECK(call_value(PEEK(argc), argc));
    LOAD();
    NEXT();
  }
  CASE(INVOKE) {
    ObjStr *name = AS_STR(consts[SHORT()]);
    int argc = BYTE();
    GC_POINT();
    CHECK(invoke(name, argc));
    LOAD();
    NEXT();
  }
  CASE(SUPER_INVOKE) {
    ObjStr *name = AS_STR(consts[SHORT()]);
    int argc = BYTE();
    ObjClass *super = (ObjClass *)AS_OBJ(POP());
    Value m;
    if (!table_get(&super->methods, OBJ_VAL(name), &m)) FAIL("üst sınıfta '%s' yöntemi yok", name->chars);
    CHECK(call_value(m, argc));
    LOAD();
    NEXT();
  }
  CASE(CLOSURE) {
    ObjFunc *fn = (ObjFunc *)AS_OBJ(consts[SHORT()]);
    ObjClosure *c = (ObjClosure *)obj_alloc(sizeof *c + fn->nupvals * sizeof(ObjUpval *), O_CLOSURE);
    c->fn = fn;
    PUSH(OBJ_VAL(c));
    for (int i = 0; i < fn->nupvals; i++) {
      int is_local = BYTE(), index = BYTE();
      c->upvals[i] = is_local ? capture_upval(slots + index) : frame->closure->upvals[index];
    }
    GC_POINT();
    NEXT();
  }
  CASE(CLOSE) { close_upvals(sp - 1); sp--; NEXT(); }
  CASE(RET) {
    Value result = POP();
    close_upvals(slots);
    while (vm.handler_count && vm.handlers[vm.handler_count - 1].frame_count >= vm.frame_count)
      vm.handler_count--;
    vm.frame_count--;
    sp = slots;
    PUSH(result);
    vm.sp = sp;
    if (vm.frame_count == base_frames) return true;
    LOAD();
    NEXT();
  }

  CASE(CLASS) {
    ObjStr *name = AS_STR(consts[SHORT()]);
    ObjClass *k = (ObjClass *)obj_alloc(sizeof *k, O_CLASS);
    k->name = name;
    PUSH(OBJ_VAL(k));
    NEXT();
  }
  CASE(INHERIT) {
    if (!IS_TYPE(PEEK(1), O_CLASS)) FAIL("üst sınıf bir sınıf olmalı");
    Table *from = &((ObjClass *)AS_OBJ(PEEK(1)))->methods;
    Table *to = &((ObjClass *)AS_OBJ(PEEK(0)))->methods;
    for (int i = 0; i < from->used; i++)
      if (from->entries[i].key != VAL_UNDEF) table_set(to, from->entries[i].key, from->entries[i].val);
    sp--;
    NEXT();
  }
  CASE(METHOD) {
    Value name = consts[SHORT()];
    table_set(&((ObjClass *)AS_OBJ(PEEK(1)))->methods, name, PEEK(0));
    sp--;
    NEXT();
  }
  CASE(LIST) {
    int n = SHORT();
    ObjList *l = list_new();
    for (Value *v = sp - n; v < sp; v++) list_push(l, *v);
    sp -= n;
    PUSH(OBJ_VAL(l));
    GC_POINT();
    NEXT();
  }
  CASE(MAP) {
    int n = SHORT();
    ObjMap *m = map_new();
    for (Value *v = sp - 2 * n; v < sp; v += 2) table_set(&m->table, v[0], v[1]);
    sp -= 2 * n;
    PUSH(OBJ_VAL(m));
    GC_POINT();
    NEXT();
  }
  CASE(RANGE) {
    Value b = PEEK(0), a = PEEK(1);
    if (!IS_NUM(a) || !IS_NUM(b)) FAIL("'..' iki sayı gerektirir");
    double from = AS_NUM(a), to = AS_NUM(b);
    if (to - from > 1e7) FAIL("aralık listeye dönüştürmek için çok büyük");
    ObjList *l = list_new();
    for (double d = from; d <= to; d += 1) list_push(l, NUM_VAL(d));
    sp--;
    PEEK(0) = OBJ_VAL(l);
    GC_POINT();
    NEXT();
  }
  CASE(TOSTR) { PEEK(0) = OBJ_VAL(value_to_str(PEEK(0))); NEXT(); }
  CASE(FORRANGE) {
    Value *s = slots + BYTE();
    int off = SHORT();
    if (!IS_NUM(s[0]) || !IS_NUM(s[1])) FAIL("'..' iki sayı gerektirir");
    double i = AS_NUM(s[0]);
    if (i > AS_NUM(s[1])) ip += off;
    else { s[0] = NUM_VAL(i + 1); PUSH(NUM_VAL(i)); }
    NEXT();
  }
  CASE(FORITER) {
    Value *s = slots + BYTE();
    int off = SHORT();
    Value item = VAL_NIL;
    bool done;
    CHECK(iterate(s[0], &s[1], &item, &done));
    if (done) ip += off;
    else PUSH(item);
    GC_POINT();
    NEXT();
  }
  CASE(TRY) {
    int off = SHORT();
    if (vm.handler_count >= TRY_MAX) FAIL("çok fazla iç içe 'dene'");
    vm.handlers[vm.handler_count++] = (Handler){ vm.frame_count, ip + off, sp };
    NEXT();
  }
  CASE(ENDTRY) { vm.handler_count--; NEXT(); }
  CASE(THROW) {
    vm.error = POP();
    vm.has_error = true;
    SAVE();
    goto failed;
  }
  CASE(IMPORT) {
    ObjStr *path = AS_STR(consts[SHORT()]);
    Value v;
    CHECK(vm_import(path, module, &v));
    LOAD();
    PUSH(v);
    NEXT();
  }

failed: {
    if (!vm.trace[0]) build_trace();
    if (vm.handler_count && vm.handlers[vm.handler_count - 1].frame_count > base_frames) {
      Handler h = vm.handlers[--vm.handler_count];
      close_upvals(h.sp);
      vm.frame_count = h.frame_count;
      vm.sp = h.sp;
      *vm.sp++ = vm.error;
      vm.error = VAL_NIL;
      vm.has_error = false;
      vm.trace[0] = 0;
      vm.frames[vm.frame_count - 1].ip = h.ip;
      LOAD();
      NEXT();
    }
    close_upvals(vm.frames[base_frames].slots);
    vm.sp = vm.frames[base_frames].slots;
    vm.frame_count = base_frames;
    return false;
  }
}

/* yerel kodun Ayaz işlevi çağırması (sırala, eşle, modül yükleme...) */
bool vm_call(Value callee, int argc, Value *argv, Value *result) {
  static int depth;
  if (depth > 200 || vm.sp - vm.stack > STACK_MAX - 1024) {
    vm_error("yığın taştı (çok derin özyineleme)");
    return false;
  }
  Value *base = vm.sp;
  *vm.sp++ = callee;
  for (int i = 0; i < argc; i++) *vm.sp++ = argv[i];
  int frames = vm.frame_count;
  bool ok = call_value(callee, argc);
  if (ok && vm.frame_count > frames) {
    depth++;
    ok = run(frames);
    depth--;
  }
  *result = ok ? vm.sp[-1] : VAL_NIL;
  vm.sp = base;
  return ok;
}

int vm_interpret(ObjFunc *fn) {
  ObjClosure *c = (ObjClosure *)obj_alloc(sizeof *c, O_CLOSURE);
  c->fn = fn;
  Value result;
  vm.handler_count = 0;
  if (vm_call(OBJ_VAL(c), 0, NULL, &result)) return 0;
  if (!vm.trace[0]) vm.trace[0] = 0;
  vm_report();
  return 1;
}
