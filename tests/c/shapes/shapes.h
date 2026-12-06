#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

struct wl_list { struct wl_list *prev, *next; };
struct wl_listener;
typedef void (*wl_notify_func_t)(struct wl_listener *listener, void *data);
struct wl_listener { struct wl_list link; wl_notify_func_t notify; };
struct wl_signal { struct wl_list listener_list; };

struct opaque_backend;

enum shape_kind { SHAPE_BOX, SHAPE_BALL = 4, SHAPE_CONE };

typedef struct { int32_t x, y; } point_t;

struct shape {
	const char *name;
	enum shape_kind kind;
	point_t at;
	double size[3];
	bool visible;
	unsigned int dirty : 1, fresh : 1;
	uint8_t layer;
	struct {
		struct wl_signal destroy;
		struct wl_signal moved;
	} events;
	union { int64_t id; double weight; } tag;
	struct opaque_backend *backend;
	int (*measure)(struct shape *s, double scale);
	struct shape **children;
	char label[16];
	uint16_t flags;
};

struct shape *shape_create(const char *name, enum shape_kind kind);
void shape_destroy(struct shape *s);
double shape_area(const struct shape *s);
void shape_move(struct shape *s, point_t to);
int shape_log(const char *fmt, ...);
static inline int shape_twice(int x) { return 2 * x; }

/* a node knows its tree; a tree is a node with children (as wlroots' scene) */
struct scene_tree;
struct scene_node { struct scene_tree *parent; int x, y; };
struct scene_tree { struct scene_node node; struct wl_list children; };
void scene_node_set_position(struct scene_node *node, int x, int y);
struct scene_tree *scene_tree_create(struct scene_tree *parent);

/* names C keeps for itself or writes in capitals, and a callback that
 * gives an unsigned int */
struct _LOUD {
	int A_B;
	struct { int x; } WLR_PRIVATE;
	unsigned int (*count)(struct _LOUD *l);
};
void loud_reset(struct _LOUD *l);

/* a struct and a function of one name (as wlr_xdg_toplevel_configure) */
struct scene_configure { int serial; };
void scene_configure(struct scene_configure *c);
