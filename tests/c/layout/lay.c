#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
struct inner { char c; double d; };
struct outer { bool b; struct inner in; int32_t arr[3]; uint8_t small; void *p; float f; };
long off_in(void) { return offsetof(struct outer, in); }
long off_arr(void) { return offsetof(struct outer, arr); }
long off_small(void) { return offsetof(struct outer, small); }
long off_p(void) { return offsetof(struct outer, p); }
long off_f(void) { return offsetof(struct outer, f); }
long size_outer(void) { return sizeof(struct outer); }
void fill(struct outer *o) { o->in.d = 2.5; o->arr[2] = 7; o->f = 1.5f; o->small = 200; }
