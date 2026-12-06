#include "shapes.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <stdarg.h>
static int measure(struct shape *s, double scale) { return (int)(s->size[0] * scale); }
struct shape *shape_create(const char *name, enum shape_kind kind) {
	struct shape *s = calloc(1, sizeof *s);
	s->name = strdup(name); s->kind = kind; s->at.x = 3; s->at.y = -4;
	s->size[0] = 1.5; s->size[2] = 9.25; s->visible = true; s->dirty = 1; s->layer = 7;
	s->tag.weight = 2.5; s->measure = measure; strcpy(s->label, "hello"); s->flags = 0xBEEF;
	s->events.moved.listener_list.prev = s->events.moved.listener_list.next = &s->events.moved.listener_list;
	return s;
}
void shape_destroy(struct shape *s) { free((char *)s->name); free(s); }
double shape_area(const struct shape *s) { return s->size[0] * s->size[2]; }
void shape_move(struct shape *s, point_t to) { s->at = to; }
int shape_log(const char *fmt, ...) { va_list ap; va_start(ap, fmt); int n = vprintf(fmt, ap); va_end(ap); return n; }

void loud_reset(struct _LOUD *l) { l->A_B = 0; l->WLR_PRIVATE.x = 0; }
void scene_configure(struct scene_configure *c) { c->serial++; }
