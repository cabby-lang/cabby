struct listener { void *prev, *next; void (*notify)(struct listener *, void *); long tag; };
void fire(struct listener *l, void *data) { l->notify(l, data); }
