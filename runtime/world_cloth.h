/* world_cloth.h: cloth (part of world.c, included after world_fluid.h)
 *
 * A cloth is a grid of points, ten centimetres apart, each held to those
 * beside it, across from it and two along (so it hangs, keeps its shape,
 * and folds rather than crumpling), as Thomas Jakobsen's Hitman cloth
 * was: each frame each point goes on as it was going (Verlet), is pulled
 * down and blown by the wind, then each pair is put back as far apart as
 * they were made, eight times over; and each point is put out of what's
 * solid, as a drop is. Points pinned stay where they were put, or go
 * where a shape carries them (a cape on a hero, a flag on a pole that
 * moves). Drawn, it's one mesh, both sides, made again each frame. */

typedef struct Cloth {
	int world, alive;
	int nx, ny;           /* points across, and down */
	D3 *x, *old;          /* each point now, and a frame ago */
	D3 *laid;             /* (and where it was made: how far apart they are, laid flat) */
	char *pinned;
	D3 *pin_at;           /* (where a pinned point's held: in its shape's own frame, or the world) */
	int *pin_slot;        /* (the shape carrying it: -1, the world) */
	uint32_t *pin_gen;
	int (*pair)[2];       /* which points are held together */
	double *rest;         /* and how far apart */
	int npairs;
	double stiffness;     /* 0 to 1 */
	D3 wind;
	int64_t drawn;
	int made;             /* (its mesh made: after, only moved) */
} Cloth;

static Cloth *cloths;
static int ncloths;

#define CLOTH_GAP 0.1
#define CLOTH_R 0.03      /* how close a point comes to what's solid */

static Cloth *cloth(int64_t id)
{
	if (id < 1 || id > ncloths || !cloths[id - 1].alive)
		fail("%s", "that cloth has been removed");
	return &cloths[id - 1];
}

static void cloth_pair(Cloth *c, int a, int b)
{
	c->pair = realloc(c->pair, sizeof *c->pair * (size_t)(c->npairs + 1));
	c->rest = realloc(c->rest, sizeof *c->rest * (size_t)(c->npairs + 1));
	c->pair[c->npairs][0] = a, c->pair[c->npairs][1] = b;
	c->rest[c->npairs] = d3_len(d3_sub(c->x[a], c->x[b]));
	c->npairs++;
}

/* a cloth Width by Height, its middle at x, y, z: upright (facing z), or
 * lying flat (Height its depth, along z) */
static int64_t new_cloth(int64_t id, double w, double h, const char *col, double x, double y, double z, int flat)
{
	if (!(w > 0 && h > 0))
		fail("%s", "a cloth's width and height are more than 0");
	int nx = (int)ceil(w / CLOTH_GAP) + 1, ny = (int)ceil(h / CLOTH_GAP) + 1;
	if (nx > 65)
		nx = 65;
	if (ny > 65)
		ny = 65;
	cloths = realloc(cloths, sizeof *cloths * (size_t)(ncloths + 1));
	Cloth *c = &cloths[ncloths++];
	memset(c, 0, sizeof *c);
	c->world = (int)id;
	c->alive = 1;
	c->nx = nx, c->ny = ny;
	c->stiffness = 0.9;
	int n = nx * ny;
	c->x = malloc(sizeof *c->x * (size_t)n);
	c->old = malloc(sizeof *c->old * (size_t)n);
	c->laid = malloc(sizeof *c->laid * (size_t)n);
	c->pinned = calloc((size_t)n, 1);
	c->pin_at = calloc((size_t)n, sizeof *c->pin_at);
	c->pin_slot = malloc(sizeof *c->pin_slot * (size_t)n);
	c->pin_gen = calloc((size_t)n, sizeof *c->pin_gen);
	for (int j = 0; j < ny; j++)
		for (int i = 0; i < nx; i++) {
			double u = -w / 2 + w * i / (nx - 1), v = h / 2 - h * j / (ny - 1);
			D3 p = flat ? (D3){ x + u, y, z - v } : (D3){ x + u, y + v, z };
			c->x[j * nx + i] = c->old[j * nx + i] = c->laid[j * nx + i] = p;
			c->pin_slot[j * nx + i] = -1;
		}
	for (int j = 0; j < ny; j++)
		for (int i = 0; i < nx; i++) {
			int k = j * nx + i;
			if (i + 1 < nx)
				cloth_pair(c, k, k + 1);
			if (j + 1 < ny)
				cloth_pair(c, k, k + nx);
			if (i + 1 < nx && j + 1 < ny) {
				cloth_pair(c, k, k + nx + 1);   /* (across: it keeps its shape) */
				cloth_pair(c, k + 1, k + nx);
			}
			if (i + 2 < nx)
				cloth_pair(c, k, k + 2);        /* (two along: it folds, not crumples) */
			if (j + 2 < ny)
				cloth_pair(c, k, k + 2 * nx);
		}
	c->drawn = new_shape(id, MESH_BOX, 1, 1, 1, col && *col ? col : "#c0392b", 0, 0, 0);
	Shape *s = shape(c->drawn);
	s->own = mesh_new();
	s->own->two_sided = 1;
	s->solid = 0;
	return ncloths;
}

/* a place in the world, in a matrix's own frame (back through it) */
static D3 m_back_point(const M4 *a, D3 p)
{
	double M[3][3] = { { a->m[0], a->m[4], a->m[8] }, { a->m[1], a->m[5], a->m[9] }, { a->m[2], a->m[6], a->m[10] } };
	D3 d = { p.x - a->m[12], p.y - a->m[13], p.z - a->m[14] };
	double det = M[0][0] * (M[1][1] * M[2][2] - M[1][2] * M[2][1]) - M[0][1] * (M[1][0] * M[2][2] - M[1][2] * M[2][0]) +
		     M[0][2] * (M[1][0] * M[2][1] - M[1][1] * M[2][0]);
	if (fabs(det) < 1e-12)
		return d;
	double r[3] = { d.x, d.y, d.z }, o[3];
	for (int c = 0; c < 3; c++) {
		double N[3][3];
		memcpy(N, M, sizeof N);
		for (int k = 0; k < 3; k++)
			N[k][c] = r[k];
		o[c] = (N[0][0] * (N[1][1] * N[2][2] - N[1][2] * N[2][1]) - N[0][1] * (N[1][0] * N[2][2] - N[1][2] * N[2][0]) +
			N[0][2] * (N[1][0] * N[2][1] - N[1][1] * N[2][0])) / det;
	}
	return (D3){ o[0], o[1], o[2] };
}

/* where a pinned point's held now */
static D3 pin_place(const Cloth *c, int k)
{
	int slot = c->pin_slot[k];
	if (slot < 0 || slot >= nshapes || shapes[slot].gen != c->pin_gen[k] || !shapes[slot].alive)
		return c->pin_at[k];
	M4 m = shape_matrix(&shapes[slot]);
	D3 l = c->pin_at[k];
	V3 p = m_point(&m, v3((float)l.x, (float)l.y, (float)l.z));
	return (D3){ p.x, p.y, p.z };
}

static void cloth_step(int64_t world_id, Cloth *c, double gravity)
{
	int n = c->nx * c->ny;
	double dt = PHYSICS_DT;
	D3 lo = { 1e300, 1e300, 1e300 }, hi = { -1e300, -1e300, -1e300 };
	/* on as it was going, pulled down, and blown (the wind pushing each
	 * part as much as it faces it) */
	for (int k = 0; k < n; k++) {
		if (c->pinned[k]) {
			c->old[k] = c->x[k];
			c->x[k] = pin_place(c, k);
			continue;
		}
		D3 v = d3_scale(d3_sub(c->x[k], c->old[k]), 0.99);
		c->old[k] = c->x[k];
		D3 push = { 0, -gravity, 0 };
		if (c->wind.x || c->wind.y || c->wind.z) {
			int i = k % c->nx, j = k / c->nx;
			int r = i + 1 < c->nx ? k + 1 : k - 1, d = j + 1 < c->ny ? k + c->nx : k - c->nx;
			D3 nrm = d3_cross(d3_sub(c->x[r], c->x[k]), d3_sub(c->x[d], c->x[k]));
			double len = d3_len(nrm);
			if (len > 1e-12) {
				nrm = d3_scale(nrm, 1 / len);
				/* (the wind, as it moves past the cloth, on its face) */
				D3 rel = d3_sub(c->wind, d3_scale(v, 1 / dt));
				push = d3_add(push, d3_scale(nrm, d3_dot(rel, nrm) * 1.5));
			}
		}
		c->x[k] = d3_add(c->x[k], d3_add(v, d3_scale(push, dt * dt)));
		lo = d3_lo(lo, c->x[k]), hi = d3_hi(hi, c->x[k]);
	}
	gather_solids(world_id, lo, hi);
	double k_stiff = c->stiffness;
	for (int it = 0; it < 8; it++) {
		for (int p = 0; p < c->npairs; p++) {
			int a = c->pair[p][0], b = c->pair[p][1];
			D3 d = d3_sub(c->x[b], c->x[a]);
			double len = d3_len(d);
			if (len < 1e-12)
				continue;
			double wa = c->pinned[a] ? 0 : 1, wb = c->pinned[b] ? 0 : 1;
			if (wa + wb == 0)
				continue;
			D3 move = d3_scale(d, (len - c->rest[p]) / len * k_stiff / (wa + wb));
			c->x[a] = d3_add(c->x[a], d3_scale(move, wa));
			c->x[b] = d3_sub(c->x[b], d3_scale(move, wb));
		}
		if (it == 3 || it == 7)
			for (int k = 0; k < n; k++) {
				if (c->pinned[k])
					continue;
				D3 v = { 0, 0, 0 };
				D3 was = c->x[k];
				drop_meets(world_id, c->old[k], &c->x[k], &v, CLOTH_R, 0);
				if (c->x[k].x != was.x || c->x[k].y != was.y || c->x[k].z != was.z) {
					/* (on what it meets, it stays: slowed along it) */
					D3 moved = d3_sub(c->x[k], c->old[k]);
					c->old[k] = d3_add(c->old[k], d3_scale(moved, 0.3));
				}
			}
	}
	/* tethered: a point no further from each pin than it is across the
	 * cloth (and a little), so caught on an edge, a cape dragged on by its
	 * hero, it's pulled free rather than stretched */
	static int *pins, cap_pins;
	int npins = 0;
	for (int k = 0; k < n; k++)
		if (c->pinned[k]) {
			if (npins == cap_pins)
				pins = realloc(pins, sizeof *pins * (size_t)(cap_pins = cap_pins * 2 + 16));
			pins[npins++] = k;
		}
	for (int k = 0; k < n && npins; k++) {
		if (c->pinned[k])
			continue;
		for (int q = 0; q < npins; q++) {
			int pk = pins[q];
			double most = d3_len(d3_sub(c->laid[k], c->laid[pk])) * 1.08;
			D3 d = d3_sub(c->x[k], c->x[pk]);
			double len = d3_len(d);
			if (len > most && len > 1e-12) {
				D3 back = d3_scale(d, most / len - 1);
				c->x[k] = d3_add(c->x[k], back);
				c->old[k] = d3_add(c->old[k], back);
			}
		}
	}
	for (int k = 0; k < n; k++)
		if (c->x[k].y < -100)
			c->x[k].y = -100, c->old[k] = c->x[k];
}

/* drawn: one mesh, its points the cloth's, its normals from those beside */
static void cloth_draw(Cloth *c)
{
	Shape *s = &shapes[slot_of(c->drawn)];
	if (!s->alive || !s->own)
		return;
	Mesh *m = s->own;
	int nx = c->nx, ny = c->ny;
	if (!c->made) {
		m->nv = m->ni = 0;
		for (int k = 0; k < nx * ny; k++)
			mesh_vertex(m, 0, 0, 0, 0, 0, 1, (float)(k % nx) / (float)(nx - 1), (float)(k / nx) / (float)(ny - 1));
		for (int j = 0; j + 1 < ny; j++)
			for (int i = 0; i + 1 < nx; i++) {
				uint32_t a = (uint32_t)(j * nx + i), b = a + 1, d = a + (uint32_t)nx, e = d + 1;
				mesh_triangle(m, a, d, b);
				mesh_triangle(m, b, d, e);
			}
		c->made = 1;
		m->remade = 1;
	} else {
		m->changed = 1;
	}
	for (int j = 0; j < ny; j++)
		for (int i = 0; i < nx; i++) {
			int k = j * nx + i;
			int l = i > 0 ? k - 1 : k, r = i + 1 < nx ? k + 1 : k, u = j > 0 ? k - nx : k, d = j + 1 < ny ? k + nx : k;
			D3 nrm = d3_cross(d3_sub(c->x[r], c->x[l]), d3_sub(c->x[d], c->x[u]));
			double len = d3_len(nrm);
			if (len > 1e-12)
				nrm = d3_scale(nrm, -1 / len);
			else
				nrm = (D3){ 0, 0, 1 };
			float *v = m->v + VERT * k;
			v[0] = (float)c->x[k].x, v[1] = (float)c->x[k].y, v[2] = (float)c->x[k].z;
			v[3] = (float)nrm.x, v[4] = (float)nrm.y, v[5] = (float)nrm.z;
		}
	mesh_bounds(m);
}

static void cloths_step(int64_t world_id, double gravity)
{
	for (int i = 0; i < ncloths; i++) {
		Cloth *c = &cloths[i];
		if (!c->alive || c->world != world_id)
			continue;
		cloth_step(world_id, c, gravity);
		cloth_draw(c);
	}
}

int64_t cby_world_add_cloth(int64_t id, double w, double h, const char *col, double x, double y, double z)
{
	world(id);
	int64_t c = new_cloth(id, w, h, col, x, y, z, 0);
	cloth_draw(&cloths[c - 1]);
	return c;
}

int64_t cby_world_add_cloth_flat(int64_t id, double w, double d, const char *col, double x, double y, double z)
{
	world(id);
	int64_t c = new_cloth(id, w, d, col, x, y, z, 1);
	cloth_draw(&cloths[c - 1]);
	return c;
}

/* the point nearest a place */
static int cloth_nearest(const Cloth *c, D3 p)
{
	int best = 0;
	double near = 1e300;
	for (int k = 0; k < c->nx * c->ny; k++) {
		double d = d3_len(d3_sub(c->x[k], p));
		if (d < near)
			near = d, best = k;
	}
	return best;
}

/* the nearest point to x, y, z held there (by the world), or carried by a
 * shape (to: its id), where it is in it now */
void cby_world_cloth_pin(int64_t id, int64_t to, double x, double y, double z)
{
	Cloth *c = cloth(id);
	int k = cloth_nearest(c, (D3){ x, y, z });
	c->pinned[k] = 1;
	c->pin_slot[k] = -1;
	c->pin_at[k] = c->x[k];
	if (to) {
		Shape *s = shape(to);
		M4 m = shape_matrix(s);
		/* (its place in the shape: back through the shape's matrix) */
		c->pin_at[k] = m_back_point(&m, c->x[k]);
		c->pin_slot[k] = (int)(s - shapes);
		c->pin_gen[k] = s->gen;
	}
}

/* the top row (an upright cloth's) or the back row (a flat one's), held */
void cby_world_cloth_pin_top(int64_t id, int64_t to)
{
	Cloth *c = cloth(id);
	for (int i = 0; i < c->nx; i++) {
		D3 p = c->x[i];
		cby_world_cloth_pin(id, to, p.x, p.y, p.z);
	}
}

void cby_world_cloth_unpin(int64_t id)
{
	Cloth *c = cloth(id);
	memset(c->pinned, 0, (size_t)(c->nx * c->ny));
}

void cby_world_cloth_set_wind(int64_t id, double x, double y, double z) { cloth(id)->wind = (D3){ x, y, z }; }

void cby_world_cloth_set_stiffness(int64_t id, double k)
{
	if (!(k > 0 && k <= 1))
		fail("%s", "a cloth's stiffness is more than 0, up to 1 (1: it hardly stretches)");
	cloth(id)->stiffness = k;
}

int64_t cby_world_cloth_count(int64_t id) { Cloth *c = cloth(id); return c->nx * c->ny; }
double cby_world_cloth_point_x(int64_t id, int64_t k) { Cloth *c = cloth(id); return k >= 0 && k < c->nx * c->ny ? c->x[k].x : 0; }
double cby_world_cloth_point_y(int64_t id, int64_t k) { Cloth *c = cloth(id); return k >= 0 && k < c->nx * c->ny ? c->x[k].y : 0; }
double cby_world_cloth_point_z(int64_t id, int64_t k) { Cloth *c = cloth(id); return k >= 0 && k < c->nx * c->ny ? c->x[k].z : 0; }

void cby_world_cloth_set_color(int64_t id, const char *col) { shape(cloth(id)->drawn)->color = color(col); }

void cby_world_cloth_remove(int64_t id)
{
	Cloth *c = cloth(id);
	c->alive = 0;
	free(c->x), free(c->old), free(c->laid), free(c->pinned), free(c->pin_at), free(c->pin_slot), free(c->pin_gen), free(c->pair),
		free(c->rest);
	c->x = c->old = c->laid = c->pin_at = NULL;
	c->pinned = NULL, c->pin_slot = NULL, c->pin_gen = NULL, c->pair = NULL, c->rest = NULL;
	cby_world_shape_remove(c->drawn);
}
