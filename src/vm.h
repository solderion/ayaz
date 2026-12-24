/* Yorumlayıcının yardımcıları */
#ifndef VM_H
#define VM_H
#include "ayaz.h"

/* başarıda true; hata durumunda vm_error ayarlanmış olur */
bool call_value(Value callee, int argc);
bool invoke(ObjStr *name, int argc);
bool get_property(Value obj, ObjStr *name, Value *out);
bool get_index(Value obj, Value key, Value *out);
bool set_index(Value obj, Value key, Value val);
bool contains(Value item, Value coll, bool *out);
bool iterate(Value coll, Value *cursor, Value *item, bool *done);
ObjUpval *capture_upval(Value *local);
void close_upvals(Value *last);
int utf8_len(const char *s);
int str_offset(ObjStr *s, int index);
int str_compare(ObjStr *a, ObjStr *b);

#endif
