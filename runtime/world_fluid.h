/* world_fluid.h: water, and fluids (part of world.c, included after
 * world_tumble.h)
 *
 * Water (add_pool) is a box of it, lined up with the world: see-through,
 * its top in waves. What falls into it is held up by as much water as it
 * puts aside (Archimedes: lighter than water, a crate floats, half under
 * if it's half as dense; stone sinks), slowed as it moves through it, and
 * a shape that tumbles is held up at each part of it under the water, so
 * it rights itself and rocks with the waves.
 *
 * A fluid (add_fluid) is water in drops: thousands of small balls that
 * flow, pour, splash and fill what holds them. They're kept as dense as
 * water is, each step (Macklin and Müller's position-based fluids: each
 * drop moved until those near it are as close as water's), meet what's
 * solid as balls do, and push what falls or tumbles as they hit it. They
 * cling, to each other and to what they touch. Drawn, it's one smooth
 * surface round them (below). */

/* ---- water */

#define WATER_DENSITY 1000.0

#define RIPPLE_GAP 0.25    /* metres between the points of water's top */

static int water_grid(const Shape *wa, int *nx, int *nz);

/* how high its ripples are at x, z (between its grid's points) */
static double ripple_at(const Shape *wa, double x, double z)
{
	if (!wa->ripple)
		return 0;
	int nx, nz;
	water_grid(wa, &nx, &nz);
	double w = wa->w * wa->scale, d = wa->d * wa->scale;
	double u = (x - (wa->x - w / 2)) / w * nx, v = (z - (wa->z - d / 2)) / d * nz;
	u = fmax(0, fmin(nx - 1e-9, u)), v = fmax(0, fmin(nz - 1e-9, v));
	int i = (int)u, j = (int)v;
	double fu = u - i, fv = v - j;
	const float *h = wa->ripple;
	int r = nx + 1;
	return (h[j * r + i] * (1 - fu) + h[j * r + i + 1] * fu) * (1 - fv) +
	       (h[(j + 1) * r + i] * (1 - fu) + h[(j + 1) * r + i + 1] * fu) * fv;
}

/* its top pushed at x, z (a circle r across), its speed changed by dv
 * (down, less than 0): something falling in, wading through, a drop */
static void ripple_push(Shape *wa, double x, double z, double r, double dv)
{
	if (!wa->ripple)
		return;
	int nx, nz;
	int n = water_grid(wa, &nx, &nz);
	double w = wa->w * wa->scale, d = wa->d * wa->scale;
	double gx = w / nx, gz = d / nz;
	float *v = wa->ripple + n;
	int i0 = (int)floor((x - r - (wa->x - w / 2)) / gx), i1 = (int)ceil((x + r - (wa->x - w / 2)) / gx);
	int j0 = (int)floor((z - r - (wa->z - d / 2)) / gz), j1 = (int)ceil((z + r - (wa->z - d / 2)) / gz);
	for (int j = j0 < 0 ? 0 : j0; j <= j1 && j <= nz; j++)
		for (int i = i0 < 0 ? 0 : i0; i <= i1 && i <= nx; i++) {
			double px = wa->x - w / 2 + i * gx - x, pz = wa->z - d / 2 + j * gz - z;
			double near = 1 - (px * px + pz * pz) / ((r + gx) * (r + gx));
			if (near > 0)
				v[j * (nx + 1) + i] += (float)(dv * near);
		}
}

/* its ripples, a step on: each point pulled toward those beside it (the
 * wave equation), slowly calmed, its edges walls they come back from */
static void ripple_step(Shape *wa, double dt)
{
	int nx, nz;
	int n = water_grid(wa, &nx, &nz);
	if (!wa->ripple)
		wa->ripple = calloc((size_t)n * 2, sizeof *wa->ripple);
	float *h = wa->ripple, *v = h + n;
	double gx = wa->w * wa->scale / nx, gz = wa->d * wa->scale / nz;
	double c2 = 1.6 * 1.6;   /* (how fast they go, squared: metres a second) */
	double calm = exp(-0.6 * dt);
	int r = nx + 1;
	for (int j = 0; j <= nz; j++)
		for (int i = 0; i <= nx; i++) {
			int k = j * r + i;
			double hl = h[i > 0 ? k - 1 : k], hr = h[i < nx ? k + 1 : k];
			double hd = h[j > 0 ? k - r : k], hu = h[j < nz ? k + r : k];
			double lap = (hl + hr - 2 * h[k]) / (gx * gx) + (hd + hu - 2 * h[k]) / (gz * gz);
			v[k] = (float)((v[k] + c2 * lap * dt) * calm);
		}
	/* (pushed down in one place, it rises in the rest: as much water as
	 * there was, its level as it was) */
	double hm = 0, vm = 0;
	for (int k = 0; k < n; k++)
		hm += h[k] + v[k] * dt, vm += v[k];
	hm /= n, vm /= n;
	for (int k = 0; k < n; k++) {
		double y = h[k] + v[k] * dt - hm;
		v[k] = (float)(v[k] - vm);
		h[k] = (float)fmax(-0.4, fmin(0.4, y));
	}
}

/* how high a water's top is at x, z now (its waves, and its ripples) */
static double water_top(const Shape *wa, double x, double z, double t)
{
	double top = wa->y + wa->h * wa->scale / 2 + ripple_at(wa, x, z);
	double a = wa->waves;
	if (a <= 0)
		return top;
	x -= wa->flow_x * t, z -= wa->flow_z * t;   /* (carried along by its current) */
	return top + a * (0.55 * sin(0.9 * x + 1.4 * t) + 0.3 * sin(1.3 * z - 1.1 * t + 0.7) +
			  0.15 * sin(0.6 * (x + z) + 2.1 * t));
}

static int in_water_box(const Shape *wa, double x, double z)
{
	double hw = wa->w * wa->scale / 2, hd = wa->d * wa->scale / 2;
	return x >= wa->x - hw && x <= wa->x + hw && z >= wa->z - hd && z <= wa->z + hd;
}

/* the water's mesh: its top (a grid of points, moved by the waves), its
 * sides and its bottom; built once, its top moved each frame */
static int water_grid(const Shape *wa, int *nx, int *nz)
{
	double w = wa->w * wa->scale, d = wa->d * wa->scale;
	*nx = (int)ceil(w / RIPPLE_GAP), *nz = (int)ceil(d / RIPPLE_GAP);
	if (*nx < 1)
		*nx = 1;
	if (*nz < 1)
		*nz = 1;
	if (*nx > 128)
		*nx = 128;
	if (*nz > 128)
		*nz = 128;
	return (*nx + 1) * (*nz + 1);
}

static void water_build(Shape *wa)
{
	Mesh *m = wa->own;
	free(m->v);
	free(m->ix);
	m->v = NULL, m->ix = NULL, m->nv = m->ni = m->capv = m->capi = 0;
	int nx, nz;
	water_grid(wa, &nx, &nz);
	float hw = (float)(wa->w / 2), hh = (float)(wa->h / 2), hd = (float)(wa->d / 2);
	for (int j = 0; j <= nz; j++)
		for (int i = 0; i <= nx; i++)
			mesh_vertex(m, -hw + 2 * hw * (float)i / (float)nx, hh, -hd + 2 * hd * (float)j / (float)nz, 0, 1, 0,
				    (float)i / (float)nx, (float)j / (float)nz);
	for (int j = 0; j < nz; j++)
		for (int i = 0; i < nx; i++) {
			uint32_t a = (uint32_t)(j * (nx + 1) + i), b = a + 1, c = a + (uint32_t)(nx + 1), d = c + 1;
			mesh_triangle(m, a, c, b);
			mesh_triangle(m, b, c, d);
		}
	/* (its sides and bottom: flat, and a centimetre in, so a pond's walls
	 * and floor, just where they are, don't flicker with them) */
	V3 corner[8];
	float in = (float)(0.01 / wa->scale);
	for (int k = 0; k < 8; k++)
		corner[k] = v3(k & 1 ? hw - in : -hw + in, k & 2 ? hh : -hh + in, k & 4 ? hd - in : -hd + in);
	int faces[5][4] = { { 0, 1, 3, 2 }, { 5, 4, 6, 7 }, { 4, 0, 2, 6 }, { 1, 5, 7, 3 }, { 4, 5, 1, 0 } };
	V3 normals[5] = { v3(0, 0, -1), v3(0, 0, 1), v3(-1, 0, 0), v3(1, 0, 0), v3(0, -1, 0) };
	for (int f = 0; f < 5; f++) {
		uint32_t base = (uint32_t)m->nv;
		for (int k = 0; k < 4; k++) {
			V3 p = corner[faces[f][k]];
			mesh_vertex(m, p.x, p.y, p.z, normals[f].x, normals[f].y, normals[f].z, k == 1 || k == 2, k >= 2);
		}
		mesh_triangle(m, base, base + 1, base + 2);
		mesh_triangle(m, base, base + 2, base + 3);
	}
	mesh_bounds(m);
	m->remade = 1;
}

/* its top, moved by the waves (and its sides' tops with it) */
static void water_move(Shape *wa, double t)
{
	Mesh *m = wa->own;
	if (!m->nv)
		return;
	int nx, nz;
	int n = water_grid(wa, &nx, &nz);
	double k = wa->scale;
	for (int v = 0; v < n && v < m->nv; v++) {
		float *p = m->v + VERT * v;
		double x = wa->x + p[0] * k, z = wa->z + p[2] * k;
		double y = (water_top(wa, x, z, t) - wa->y) / k;
		double e = 0.05;
		double dx = (water_top(wa, x + e, z, t) - water_top(wa, x - e, z, t)) / (2 * e);
		double dz = (water_top(wa, x, z + e, t) - water_top(wa, x, z - e, t)) / (2 * e);
		double len = sqrt(dx * dx + 1 + dz * dz);
		p[1] = (float)y;
		p[3] = (float)(-dx / len), p[4] = (float)(1 / len), p[5] = (float)(-dz / len);
	}
	m->changed = 1;
}

/* how much of a box is under a water's top (0 to 1), where it is */
static double under_water(const Shape *wa, D3 lo, D3 hi, double t)
{
	double cx = (lo.x + hi.x) / 2, cz = (lo.z + hi.z) / 2;
	if (!in_water_box(wa, cx, cz))
		return 0;
	double bottom = wa->y - wa->h * wa->scale / 2;
	double top = water_top(wa, cx, cz, t);
	double from = fmax(lo.y, bottom), to = fmin(hi.y, top);
	double tall = hi.y - lo.y;
	if (to <= from || tall <= 0)
		return 0;
	return (to - from) / tall;
}

/* each frame, before the rest: the water's waves, and what's in it held
 * up and slowed */
static void water_step(int64_t world_id, double gravity, double t)
{
	int any = 0;
	for (int i = 0; i < nshapes; i++) {
		Shape *wa = &shapes[i];
		if (wa->world == world_id && wa->alive && wa->water) {
			ripple_step(wa, PHYSICS_DT);
			water_move(wa, t);
			any = 1;
		}
	}
	if (!any)
		return;
	double dt = PHYSICS_DT;
	for (int i = 0; i < nshapes; i++) {
		Shape *s = &shapes[i];
		if (s->world != world_id || !s->alive || !s->falls || s->joined || s->water)
			continue;
		s->wet = 0;
		V3 vlo, vhi;
		shape_box(s, &vlo, &vhi);
		D3 lo = { vlo.x, vlo.y, vlo.z }, hi = { vhi.x, vhi.y, vhi.z };
		double mass = shape_mass(s);
		for (int k = 0; k < nshapes; k++) {
			Shape *wa = &shapes[k];
			if (wa->world != world_id || !wa->alive || !wa->water)
				continue;
			double f = under_water(wa, lo, hi, t);
			if (f <= 0)
				continue;
			s->wet = fmax(s->wet, f);
			if (f < 1) {
				/* (at its top: what falls in pushes it down, as fast as it's
				 * going; what moves through it, a wake) */
				double r = fmin(hi.x - lo.x, hi.z - lo.z) / 2;
				double speed = sqrt(s->vx * s->vx + s->vz * s->vz);
				ripple_push(wa, (lo.x + hi.x) / 2, (lo.z + hi.z) / 2, r, (fmin(s->vy, 0) * 0.5 - speed * 0.08) * PHYSICS_DT * 8);
			}
			if (!s->tumbles) {
				/* (held up by the water it puts aside: the box round it) */
				double v = (hi.x - lo.x) * (hi.y - lo.y) * (hi.z - lo.z);
				s->vy += WATER_DENSITY * v * f * gravity / mass * dt;
				double slow = exp(-1.5 * f * dt);
				s->vx = wa->flow_x + (s->vx - wa->flow_x) * slow, s->vy *= exp(-2.5 * f * dt),
				s->vz = wa->flow_z + (s->vz - wa->flow_z) * slow;
				/* (and carried by its current, as deep as it's in it: a hero
				 * its script moves each frame, wading, as well) */
				s->x += wa->flow_x * f * 0.5 * dt, s->z += wa->flow_z * f * 0.5 * dt;
				continue;
			}
			/* a shape that tumbles: held up at 27 points through it, each
			 * under the water pushing up there (and slowed there) */
			Rigid *r = rigid_of(s);
			double R[3][3];
			q_matrix(r->q, R);
			D3 mid = d3_add((D3){ s->x, s->y, s->z }, m3_apply(R, r->off));
			int ball = s->model < 0 && s->mesh == MESH_BALL;
			double rad = s->w / 2 * s->scale;
			D3 h = ball ? (D3){ rad * 0.6, rad * 0.6, rad * 0.6 } : r->half;
			double vol = ball ? 4.0 / 3.0 * M_PI * rad * rad * rad : 8 * r->half.x * r->half.y * r->half.z;
			TBody t1;
			memset(&t1, 0, sizeof t1);
			t1.r = r;
			memcpy(t1.R, R, sizeof R);
			t1.x = mid;
			t1.inv_mass = 1 / mass;
			t1.inv_inertia = ball ? (D3){ 1 / (0.4 * mass * rad * rad), 1 / (0.4 * mass * rad * rad), 1 / (0.4 * mass * rad * rad) }
					      : (D3){ 3 / (mass * (h.y * h.y + h.z * h.z)), 3 / (mass * (h.x * h.x + h.z * h.z)),
						      3 / (mass * (h.x * h.x + h.y * h.y)) };
			D3 v0 = { s->vx, s->vy, s->vz };
			t1.v = v0;
			int wet = 0;
			for (int a = -1; a <= 1; a++)
				for (int b = -1; b <= 1; b++)
					for (int c = -1; c <= 1; c++) {
						D3 p = d3_add(mid, m3_apply(R, (D3){ a * h.x * 2 / 3, b * h.y * 2 / 3, c * h.z * 2 / 3 }));
						if (!in_water_box(wa, p.x, p.z) || p.y > water_top(wa, p.x, p.z, t) ||
						    p.y < wa->y - wa->h * wa->scale / 2)
							continue;
						wet++;
						D3 up = { 0, WATER_DENSITY * vol / 27 * gravity * dt, 0 };
						D3 vp = d3_add(t1.v, d3_cross(r->spin, d3_sub(p, mid)));
						vp.x -= wa->flow_x, vp.z -= wa->flow_z;   /* (dragged as its current goes) */
						D3 drag = d3_scale(vp, -mass / 27 * (1 - exp(-2.0 * dt)));
						D3 j = d3_add(up, drag);
						t1.v = d3_add(t1.v, d3_scale(j, t1.inv_mass));
						r->spin = d3_add(r->spin, inv_inertia_times(&t1, d3_cross(d3_sub(p, mid), j)));
					}
			s->vx = t1.v.x, s->vy = t1.v.y, s->vz = t1.v.z;
			if (wet)
				r->quiet = 0;   /* (it bobs: never asleep in the water) */
		}
	}
}

int64_t cby_world_add_water(int64_t id, double w, double h, double d, const char *c, double x, double y, double z)
{
	if (!(w > 0 && h > 0 && d > 0))
		fail("%s", "water's width, depth and length are more than 0");
	int64_t sid = new_shape(id, MESH_BOX, w, h, d, c && *c ? c : "#2f7fd8a0", x, y, z);
	Shape *s = shape(sid);
	s->own = mesh_new();
	s->own->two_sided = 1;
	s->water = 1;
	s->solid = 0;
	s->waves = 0.04;
	s->shine = 0.8;
	water_build(s);
	return sid;
}

void cby_world_shape_set_waves(int64_t id, double a)
{
	Shape *s = shape(id);
	if (!s->water)
		fail("%s", "waves are water's (add_pool)");
	if (!(a >= 0))
		fail("%s", "waves are 0 (still) or a height, in metres");
	s->waves = a;
	if (a == 0)
		water_build(s);   /* (flat again) */
}

double cby_world_shape_in_water(int64_t id) { return shape(id)->wet; }

/* water's current: what's in it carried along (a river, a stream to a
 * waterfall), its waves with it */
void cby_world_shape_set_current(int64_t id, double vx, double vz)
{
	Shape *s = shape(id);
	if (!s->water)
		fail("%s", "a current is water's (add_pool)");
	s->flow_x = vx, s->flow_z = vz;
}
double cby_world_shape_current_x(int64_t id) { return shape(id)->flow_x; }

/* how high water's top is at x, z now: its waves and ripples (a boat's
 * bob, a splash's) */
double cby_world_shape_top_at(int64_t id, double x, double z)
{
	Shape *s = shape(id);
	if (!s->water)
		fail("%s", "top_at is water's (add_pool)");
	return water_top(s, x, z, world(s->world)->frames * PHYSICS_DT);
}
double cby_world_shape_current_z(int64_t id) { return shape(id)->flow_z; }

/* ---- fluids: drops */

typedef struct Fluid {
	int world, alive;
	int n, cap;
	D3 *x, *v, *p;        /* each drop's place, velocity, and where it's going this step */
	double *lambda;
	unsigned char *near;  /* (how many drops are near each, last step: few, it's spray) */
	Color color;
	double viscosity;     /* 0 to 1: water 0.05, honey 0.6 */
	double size;          /* metres between its drops, at rest */
	double stick;         /* how much its drops cling to each other and to what they touch, 0 to 1 */
	int smooth;           /* drawn as one surface (to begin with), not a ball each */
	uint32_t soak_seed;   /* (which drops are soaked up: the same each time) */
	int64_t drawn;        /* its shape (a mesh) */
} Fluid;

static Fluid *fluids;
static int nfluids;

#define DROP_SIZE 0.05    /* metres between drops, at rest, to begin with */
#define DROP_MAX 20000     /* drops in a fluid */

/* the fluid being worked on's: metres between its drops at rest, a drop's
 * radius (meeting what's solid), how near drops push each other */
static double drop_d = DROP_SIZE, drop_r = DROP_SIZE / 2, drop_h = DROP_SIZE * 1.8;
static double drop_rest;   /* how dense drops are at rest, as counted (for drop_d) */

static double k_poly6, k_spiky;   /* (the kernels' constants, worked out once) */

static double poly6(double r2)
{
	double h2 = drop_h * drop_h;
	if (r2 >= h2)
		return 0;
	double d = h2 - r2;
	return k_poly6 * d * d * d;
}

/* the gradient of the spiky kernel, along d (of length r) */
static D3 spiky_grad(D3 d, double r)
{
	if (r <= 1e-9 || r >= drop_h)
		return (D3){ 0, 0, 0 };
	double f = k_spiky * (drop_h - r) * (drop_h - r) / r;
	return d3_scale(d, f);
}

/* (the sizes that go with f's drops, for what follows) */
static void drop_sizes(const Fluid *f)
{
	drop_d = f->size, drop_r = f->size / 2, drop_h = f->size * 1.8;
}

static Fluid *fluid(int64_t id)
{
	if (id < 1 || id > nfluids || !fluids[id - 1].alive)
		fail("%s", "that fluid has been removed");
	drop_sizes(&fluids[id - 1]);
	return &fluids[id - 1];
}

static void fluid_room(Fluid *f, int more)
{
	if (f->n + more > DROP_MAX) {
		char msg[120];
		snprintf(msg, sizeof msg, "a fluid has at most %d drops", DROP_MAX);
		fail("%s", msg);
	}
	if (f->n + more <= f->cap)
		return;
	f->cap = (f->n + more) * 2;
	if (f->cap > DROP_MAX)
		f->cap = DROP_MAX;
	f->x = realloc(f->x, sizeof *f->x * (size_t)f->cap);
	f->v = realloc(f->v, sizeof *f->v * (size_t)f->cap);
	f->p = realloc(f->p, sizeof *f->p * (size_t)f->cap);
	f->lambda = realloc(f->lambda, sizeof *f->lambda * (size_t)f->cap);
	f->near = realloc(f->near, (size_t)f->cap);
}

static void add_drop(Fluid *f, D3 x, D3 v)
{
	fluid_room(f, 1);
	f->x[f->n] = x;
	f->v[f->n] = v;
	f->p[f->n] = x;
	f->lambda[f->n] = 0;
	f->near[f->n] = 0;
	f->n++;
}

/* (drops near each other: a grid of cells drop_h across, hashed; each
 * cell's drops together in order, sorted by cell) */
static int *cell_start, *cell_count, *sorted;
static int cap_sorted;
#define CELLS 32768

static unsigned cell_hash(int x, int y, int z)
{
	return ((unsigned)x * 73856093u ^ (unsigned)y * 19349663u ^ (unsigned)z * 83492791u) & (CELLS - 1);
}

static void cell_of(D3 p, int *cx, int *cy, int *cz)
{
	*cx = (int)floor(p.x / drop_h), *cy = (int)floor(p.y / drop_h), *cz = (int)floor(p.z / drop_h);
}

static void drops_sort(Fluid *f)
{
	if (!cell_start) {
		cell_start = malloc(sizeof *cell_start * CELLS);
		cell_count = malloc(sizeof *cell_count * CELLS);
	}
	if (f->n > cap_sorted)
		sorted = realloc(sorted, sizeof *sorted * (size_t)(cap_sorted = f->n * 2));
	memset(cell_count, 0, sizeof *cell_count * CELLS);
	for (int i = 0; i < f->n; i++) {
		int cx, cy, cz;
		cell_of(f->p[i], &cx, &cy, &cz);
		cell_count[cell_hash(cx, cy, cz)]++;
	}
	int sum = 0;
	for (int c = 0; c < CELLS; c++) {
		cell_start[c] = sum;
		sum += cell_count[c];
		cell_count[c] = 0;
	}
	for (int i = 0; i < f->n; i++) {
		int cx, cy, cz;
		cell_of(f->p[i], &cx, &cy, &cz);
		unsigned h = cell_hash(cx, cy, cz);
		sorted[cell_start[h] + cell_count[h]++] = i;
	}
}

/* each drop near drop i (in the 27 cells round it): fn(j) */
#define FOR_NEAR(f, i, j, body)                                                                                  \
	do {                                                                                                     \
		int cx_, cy_, cz_;                                                                               \
		cell_of((f)->p[i], &cx_, &cy_, &cz_);                                                           \
		for (int dx_ = -1; dx_ <= 1; dx_++)                                                              \
			for (int dy_ = -1; dy_ <= 1; dy_++)                                                      \
				for (int dz_ = -1; dz_ <= 1; dz_++) {                                            \
					unsigned h_ = cell_hash(cx_ + dx_, cy_ + dy_, cz_ + dz_);                \
					for (int k_ = 0; k_ < cell_count[h_]; k_++) {                            \
						int j = sorted[cell_start[h_] + k_];                             \
						body                                                             \
					}                                                                        \
				}                                                                                \
	} while (0)

/* how dense drops are at rest: counted round one drop of a block of them */
static void count_rest(void)
{
	static double counted_for;
	if (drop_rest > 0 && counted_for == drop_d)
		return;
	counted_for = drop_d;
	k_poly6 = 315.0 / (64.0 * M_PI * pow(drop_h, 9));
	k_spiky = -45.0 / (M_PI * pow(drop_h, 6));
	double sum = 0;
	for (int a = -3; a <= 3; a++)
		for (int b = -3; b <= 3; b++)
			for (int c = -3; c <= 3; c++)
				sum += poly6((a * a + b * b + c * c) * drop_d * drop_d);
	drop_rest = sum;
}

/* what's solid, near the fluid this frame (slots), and each one's body */
static int *near_solid;
static Body *near_body;
static char *near_exact;   /* (solid where its triangles are, and not tumbling) */
static int cap_near_solid, nnear_solid;

/* a drop at p, out of what's solid it went into; its velocity v, along
 * what it meets (and what falls or tumbles pushed by it) */
static double drop_soak;   /* (the last drop_meets: how fast what it met soaks it up) */
static double drop_band;   /* (how near a drop clings to what's solid: 0, it doesn't) */
static double drop_pull;   /* (and how much it's drawn onto it, each step, 0 to 1) */

static void drop_meets(int64_t world_id, D3 from, D3 *p, D3 *v, double rad, int push)
{
	drop_soak = 0;
	/* (gone further than its size this step: stopped where it first met
	 * something, so it can't go through a thin wall, or the ground) */
	D3 way = d3_sub(*p, from);
	double far = d3_len(way);
	if (far > rad * 0.5) {
		D3 dir = d3_scale(way, 1 / far);
		double first = far;
		D3 r3 = { rad, rad, rad };
		for (int k = 0; k < nnear_solid; k++) {
			Shape *o = &shapes[near_solid[k]];
			D3 n;
			double t;
			if (near_exact[k]) {
				t = ray_exact(o, from, dir, first, &n) - rad;
			} else {
				Body b = near_body[k];
				if (b.ball && !o->tumbles)
					continue;   /* (a ball: met below) */
				t = ray_box(from, dir, d3_sub(b.lo, r3), d3_add(b.hi, r3), &n);
				if (from.x > b.lo.x - rad && from.x < b.hi.x + rad && from.y > b.lo.y - rad &&
				    from.y < b.hi.y + rad && from.z > b.lo.z - rad && from.z < b.hi.z + rad)
					continue;   /* (it was in it, or touching it: met below) */
			}
			if (t >= 0 && t < first)
				first = t;
		}
		if (first < far)
			*p = d3_add(from, d3_scale(dir, fmax(first - 0.001, 0)));
	}
	/* (met as a ball a little bigger, if it clings: near enough, it's
	 * drawn onto what's there, rather than pushed out of it) */
	double band = drop_band, reach = rad + band;
	Body d = { 1, *p, reach, d3_sub(*p, (D3){ reach, reach, reach }), d3_add(*p, (D3){ reach, reach, reach }) };
	/* (what moves first, then what doesn't: a hero standing in it can't
	 * push a drop down into the floor, the floor having had its say) */
	for (int pass = 0; pass < 2; pass++)
	for (int k = 0; k < nnear_solid; k++) {
		int j = near_solid[k];
		Shape *o = &shapes[j];
		if ((o->falls || o->tumbles) != (pass == 0))
			continue;
		D3 n;
		double depth = 0;
		if (near_exact[k]) {
			Exact *e = exact_of(o);
			if (!e)
				continue;
			int nf = exact_near(e, d.lo, d.hi);
			for (int f = 0; f < nf; f++) {
				D3 w;
				double in = ball_into_tri(&d, &e->tri[near_found[f]], &w);
				if (in > depth)
					depth = in, n = w;
			}
		} else if (o->tumbles && o->model < 0 && o->mesh != MESH_BALL) {
			Rigid *r = rigid_of(o);
			TBody t;
			memset(&t, 0, sizeof t);
			t.r = r;
			q_matrix(r->q, t.R);
			t.x = d3_add((D3){ o->x, o->y, o->z }, m3_apply(t.R, r->off));
			D3 q = nearest_in_box(&t, d.c);
			D3 dd = d3_sub(d.c, q);
			double len = d3_len(dd);
			if (len < reach && len > 1e-9) {
				depth = reach - len, n = d3_scale(dd, 1 / len);
			} else if (len <= 1e-9) {
				D3 out;
				double in;
				if (inside_box(&t, d.c, &out, &in))
					depth = in + reach, n = out;
			}
		} else {
			Body b = near_body[k];
			if (b.lo.x > d.hi.x || b.hi.x < d.lo.x || b.lo.y > d.hi.y || b.hi.y < d.lo.y || b.lo.z > d.hi.z ||
			    b.hi.z < d.lo.z)
				continue;
			int nparts = solid_parts(o);
			for (int pk = 0; pk < (nparts ? nparts : 1); pk++) {
				Body bb = b;
				if (nparts) {
					V3 lo, hi;
					part_box(o, pk, &lo, &hi);
					bb.ball = 0;
					bb.lo = (D3){ lo.x, lo.y, lo.z }, bb.hi = (D3){ hi.x, hi.y, hi.z };
				}
				D3 w;
				double in;
				if (contact(&d, &bb, o->model < 0 && o->mesh == MESH_PLANE, &w, &in) && in > depth)
					depth = in, n = w;
			}
		}
		if (depth <= 0)
			continue;
		drop_soak = fmax(drop_soak, o->soaks);
		depth -= band;
		if (depth <= 0) {
			/* (near it, not in it: it clings, drawn onto it a little, and
			 * slowed along it, moving as it does) */
			*p = d3_add(*p, d3_scale(n, depth * drop_pull));
			D3 vo = { o->vx, o->vy, o->vz };
			D3 rel = d3_sub(d3_sub(*p, from), d3_scale(vo, PHYSICS_DT));
			D3 along = d3_sub(rel, d3_scale(n, d3_dot(rel, n)));
			*p = d3_sub(*p, d3_scale(along, drop_pull * 0.6));
			continue;
		}
		*p = d3_add(*p, d3_scale(n, depth));
		d.c = *p;
		d.lo = d3_sub(*p, (D3){ reach, reach, reach }), d.hi = d3_add(*p, (D3){ reach, reach, reach });
		/* (its velocity into it gone, and slowed along it a little) */
		D3 vo = { o->vx, o->vy, o->vz };
		D3 rel = d3_sub(*v, vo);
		double vn = d3_dot(rel, n);
		if (vn < 0) {
			D3 along = d3_sub(rel, d3_scale(n, vn));
			D3 now = d3_add(vo, d3_scale(along, 0.9));
			if (o->falls && push) {
				/* (it pushes what falls: a drop's a kilogram) */
				double m = shape_mass(o);
				double drop_mass = WATER_DENSITY * drop_d * drop_d * drop_d;
				D3 j = d3_scale(n, vn * drop_mass);
				o->vx += j.x / m, o->vy += j.y / m, o->vz += j.z / m;
				if (o->tumbles)
					rigid_of(o)->quiet = 0;
			}
			*v = now;
		}
	}
}

/* what's solid near a box (a metre round it), for drops and cloth */
static void gather_solids(int64_t world_id, D3 lo, D3 hi)
{
	D3 m = { 1, 1, 1 };
	lo = d3_sub(lo, m), hi = d3_add(hi, m);
	nnear_solid = 0;
	for (int j = 0; j < nshapes; j++) {
		Shape *o = &shapes[j];
		if (o->world != world_id || !o->alive || !o->solid || o->water)
			continue;
		V3 a, b;
		shape_box(o, &a, &b);
		if (a.x > hi.x || b.x < lo.x || a.y > hi.y || b.y < lo.y || a.z > hi.z || b.z < lo.z)
			continue;
		if (nnear_solid == cap_near_solid) {
			cap_near_solid = cap_near_solid * 2 + 16;
			near_solid = realloc(near_solid, sizeof *near_solid * (size_t)cap_near_solid);
			near_body = realloc(near_body, sizeof *near_body * (size_t)cap_near_solid);
			near_exact = realloc(near_exact, (size_t)cap_near_solid);
		}
		body_of(o, &near_body[nnear_solid]);
		near_exact[nnear_solid] = (char)(is_exact(o) && !o->tumbles);
		near_solid[nnear_solid++] = j;
	}
}

static int *nbr, *nbr_at;
static int cap_nbr, cap_nbr_at;

static void fluid_step(int64_t world_id, Fluid *f, double gravity)
{
	if (!f->n)
		return;
	drop_sizes(f);
	count_rest();
	/* what's solid near it */
	D3 lo = { 1e300, 1e300, 1e300 }, hi = { -1e300, -1e300, -1e300 };
	for (int i = 0; i < f->n; i++)
		lo = d3_lo(lo, f->x[i]), hi = d3_hi(hi, f->x[i]);
	gather_solids(world_id, lo, hi);
	double dt = PHYSICS_DT;
	for (int i = 0; i < f->n; i++) {
		f->v[i].y -= gravity * dt;
		f->p[i] = d3_add(f->x[i], d3_scale(f->v[i], dt));
	}
	drops_sort(f);
	/* each drop's near ones, found once (they hardly move in a step) */
	if (f->n * 48 > cap_nbr) {
		cap_nbr = f->n * 64;
		nbr = realloc(nbr, sizeof *nbr * (size_t)cap_nbr);
	}
	if (f->n + 1 > cap_nbr_at)
		nbr_at = realloc(nbr_at, sizeof *nbr_at * (size_t)(cap_nbr_at = (f->n + 1) * 2));
	int nn = 0;
	for (int i = 0; i < f->n; i++) {
		nbr_at[i] = nn;
		FOR_NEAR(f, i, j, {
			if (j != i) {
				D3 d = d3_sub(f->p[i], f->p[j]);
				if (d3_dot(d, d) < drop_h * drop_h * 1.21) {
					if (nn == cap_nbr)
						nbr = realloc(nbr, sizeof *nbr * (size_t)(cap_nbr = cap_nbr * 2));
					nbr[nn++] = j;
				}
			}
		});
	}
	nbr_at[f->n] = nn;
	for (int i = 0; i < f->n; i++) {
		int c = nbr_at[i + 1] - nbr_at[i];
		f->near[i] = (unsigned char)(c > 255 ? 255 : c);
	}
	double eps = 600.0 / (drop_rest * drop_rest) * 1e-4;
	double corr_w = poly6(0.04 * drop_h * drop_h);
	for (int it = 0; it < 3; it++) {
		for (int i = 0; i < f->n; i++) {
			double rho = poly6(0), sum2 = 0;
			D3 gi = { 0, 0, 0 };
			for (int q = nbr_at[i]; q < nbr_at[i + 1]; q++) {
				int j = nbr[q];
				D3 d = d3_sub(f->p[i], f->p[j]);
				double r2 = d3_dot(d, d);
				if (r2 < drop_h * drop_h) {
					rho += poly6(r2);
					D3 g = d3_scale(spiky_grad(d, sqrt(r2)), 1 / drop_rest);
					sum2 += d3_dot(g, g);
					gi = d3_add(gi, g);
				}
			}
			double C = rho / drop_rest - 1;
			if (C < 0)
				C = 0;   /* (only pushed apart: a spray isn't pulled together) */
			sum2 += d3_dot(gi, gi);
			f->lambda[i] = -C / (sum2 + eps);
		}
		for (int i = 0; i < f->n; i++) {
			D3 dp = { 0, 0, 0 };
			for (int q = nbr_at[i]; q < nbr_at[i + 1]; q++) {
				int j = nbr[q];
				D3 d = d3_sub(f->p[i], f->p[j]);
				double r2 = d3_dot(d, d);
				if (r2 < drop_h * drop_h) {
					double w = poly6(r2) / corr_w;
					double s_corr = -0.001 * w * w * w * w;
					dp = d3_add(dp, d3_scale(spiky_grad(d, sqrt(r2)), f->lambda[i] + f->lambda[j] + s_corr));
				}
			}
			dp = d3_scale(dp, 1 / drop_rest);
			f->p[i] = d3_add(f->p[i], dp);
			if (it == 2) {
				/* (out of what's solid: at the end of the step's pushing) */
				D3 vel = d3_scale(d3_sub(f->p[i], f->x[i]), 1 / dt);
				drop_band = f->stick > 0 ? drop_d * 0.5 : 0, drop_pull = f->stick * 0.5;
				drop_meets(world_id, f->x[i], &f->p[i], &vel, drop_r, 1);
				drop_band = drop_pull = 0;
				if (drop_soak > 0) {
					/* (on ground that soaks it up: now and then, gone) */
					f->soak_seed = f->soak_seed * 1664525u + 1013904223u;
					if ((double)(f->soak_seed >> 8) / 16777216.0 < drop_soak * dt)
						f->p[i].y = -1e9;   /* (gone, below; too far for those near it to feel) */
				}
			}
		}
	}
	/* their velocities, from how far they went; and thickened (each moving
	 * as those near it do, as much as the fluid's viscous) */
	for (int i = 0; i < f->n; i++) {
		/* (put out of something that came into it, a hero jumping in,
		 * deep among them, a drop isn't given all the speed of going
		 * there at once, or they're shot out every way: a little faster
		 * each step, at most) */
		D3 v = d3_scale(d3_sub(f->p[i], f->x[i]), 1 / dt);
		double was = d3_len(f->v[i]), now = d3_len(v), most = was + 300 * dt;
		if (now > most)
			v = d3_scale(v, most / now);
		f->v[i] = v;
	}
	/* drawn together (cohesion, as Akinci, Akinci and Teschner have it):
	 * each drop pulled toward those a little way off, pushed from those
	 * very near, so drops gather into beads and a body of it holds
	 * together at its top, as water's does */
	if (f->stick > 0) {
		double h = drop_h, h6 = pow(h, 6) / 64, gam = f->stick * 3;
		for (int i = 0; i < f->n; i++) {
			D3 a = { 0, 0, 0 };
			for (int q = nbr_at[i]; q < nbr_at[i + 1]; q++) {
				int j = nbr[q];
				D3 d = d3_sub(f->p[j], f->p[i]);
				double r = d3_len(d);
				if (r >= h || r < 1e-9)
					continue;
				double c3 = (h - r) * (h - r) * (h - r) * r * r * r;
				double k = (r > h / 2 ? c3 : 2 * c3 - h6) / h6;
				a = d3_add(a, d3_scale(d, k / r));
			}
			f->v[i] = d3_add(f->v[i], d3_scale(a, gam * dt));
		}
	}
	double c = f->viscosity;
	if (c > 0) {
		D3 *was = malloc(sizeof *was * (size_t)f->n);
		memcpy(was, f->v, sizeof *was * (size_t)f->n);
		for (int i = 0; i < f->n; i++) {
			D3 dv = { 0, 0, 0 };
			double wsum = 0;
			for (int q = nbr_at[i]; q < nbr_at[i + 1]; q++) {
				int j = nbr[q];
				D3 d = d3_sub(f->p[i], f->p[j]);
				double w = poly6(d3_dot(d, d));
				dv = d3_add(dv, d3_scale(d3_sub(was[j], was[i]), w));
				wsum += w;
			}
			if (wsum > 0)
				f->v[i] = d3_add(was[i], d3_scale(dv, c / wsum));
		}
		free(was);
	}
	/* moved there; and gone, fallen out of the world, or into water (a
	 * waterfall into a pool: it joins it) */
	static int *pools, cap_pools;
	int npools = 0;
	for (int k = 0; k < nshapes; k++)
		if (shapes[k].world == world_id && shapes[k].alive && shapes[k].water) {
			if (npools == cap_pools)
				pools = realloc(pools, sizeof *pools * (size_t)(cap_pools = cap_pools * 2 + 4));
			pools[npools++] = k;
		}
	int kept = 0;
	for (int i = 0; i < f->n; i++) {
		double speed = d3_len(f->v[i]);
		if (speed > 30)
			f->v[i] = d3_scale(f->v[i], 30 / speed);   /* (never faster than this: steady) */
		if (f->p[i].y < -100)
			continue;
		int joined = 0;
		for (int k = 0; k < npools && !joined; k++) {
			Shape *wa = &shapes[pools[k]];
			joined = in_water_box(wa, f->p[i].x, f->p[i].z) && f->p[i].y < wa->y + wa->h * wa->scale / 2 - drop_r &&
				 f->p[i].y > wa->y - wa->h * wa->scale / 2;
			if (joined)
				ripple_push(wa, f->p[i].x, f->p[i].z, drop_d, fmin(f->v[i].y, 0) * drop_d * 0.4);
		}
		if (joined)
			continue;
		f->x[kept] = f->p[i];
		f->v[kept] = f->v[i];
		f->p[kept] = f->p[i];
		f->near[kept] = f->near[i];
		kept++;
	}
	f->n = kept;
}

/* ---- drawn: one smooth surface round its drops, as water's is (the
 * drops are balls of a "density" that fades from each one's middle to
 * twice its size; summed on a grid of points, made only where drops are;
 * its surface is where that sum is 0.75, found in each cube of the grid
 * cut in six tetrahedra, Bloomenthal's and Wyvill's metaballs, its
 * normals the way the sum falls away; on a grid round the fluid, a
 * little over half a drop apart). A drop alone is a bead, near
 * others it runs into them. Or (set_smooth false) a small ball each. */

#define SPRAY 2              /* (a drop with fewer near it than this: spray, a bead) */

static float *dense;          /* (the drops' sum at each point of a grid round them) */
static size_t cap_dense;
/* (each edge of the grid the surface crosses: its point in the mesh, made
 * once, shared by the triangles round it) */
static int64_t *edge_key;
static uint32_t *edge_at;
static int cap_edges, nedges;

/* where the surface crosses from a (inside) to b: its place and normal
 * (the way the sum falls, worked out from the points beside each) */
static void surface_point(const float *F, int nx, int ny, int nz, double g, D3 o, int a, int b, float iso, float *out)
{
	int ax = a % nx, ay = a / nx % ny, az = a / (nx * ny), bx = b % nx, by = b / nx % ny, bz = b / (nx * ny);
	float fa = F[a], fb = F[b];
	float t = (fa - iso) / (fa - fb);
	out[0] = (float)(o.x + (ax + (bx - ax) * t) * g);
	out[1] = (float)(o.y + (ay + (by - ay) * t) * g);
	out[2] = (float)(o.z + (az + (bz - az) * t) * g);
	float ga[3], gb[3];
	int pts[2][3] = { { ax, ay, az }, { bx, by, bz } };
	for (int w = 0; w < 2; w++) {
		int x = pts[w][0], y = pts[w][1], z = pts[w][2];
		float *gr = w ? gb : ga;
		gr[0] = F[(size_t)(z * ny + y) * nx + (x + 1 < nx ? x + 1 : x)] - F[(size_t)(z * ny + y) * nx + (x > 0 ? x - 1 : x)];
		gr[1] = F[(size_t)(z * ny + (y + 1 < ny ? y + 1 : y)) * nx + x] - F[(size_t)(z * ny + (y > 0 ? y - 1 : y)) * nx + x];
		gr[2] = F[(size_t)((z + 1 < nz ? z + 1 : z) * ny + y) * nx + x] - F[(size_t)((z > 0 ? z - 1 : z) * ny + y) * nx + x];
	}
	float n[3], len = 0;
	for (int k = 0; k < 3; k++) {
		n[k] = -(ga[k] + (gb[k] - ga[k]) * t);   /* (out: the way it falls) */
		len += n[k] * n[k];
	}
	len = sqrtf(len);
	for (int k = 0; k < 3; k++)
		out[3 + k] = len > 1e-9f ? n[k] / len : (k == 1);
}

/* the mesh's point where the surface crosses the edge from a to b (a
 * before b in the grid), made the first time */
static uint32_t surface_vertex(Mesh *m, const float *F, int nx, int ny, int nz, double g, D3 o, int a, int b, float iso)
{
	int lo = a < b ? a : b, hi = a < b ? b : a;
	/* (which way it goes from lo: along x, y and z, or some of them) */
	int lx = lo % nx, ly = lo / nx % ny, hx = hi % nx, hy = hi / nx % ny;
	int kind = (hx != lx) | (hy != ly) << 1 | ((lo / (nx * ny)) != (hi / (nx * ny))) << 2;
	int64_t key = (int64_t)lo * 8 + kind;
	if (nedges * 2 >= cap_edges) {
		/* (more room: put again) */
		int was = cap_edges;
		int64_t *ok = edge_key;
		uint32_t *oa = edge_at;
		cap_edges = was ? was * 2 : 4096;
		edge_key = calloc((size_t)cap_edges, sizeof *edge_key);
		edge_at = malloc(sizeof *edge_at * (size_t)cap_edges);
		for (int k = 0; k < was; k++)
			if (ok[k]) {
				uint64_t h = (uint64_t)ok[k] * 0x9E3779B97F4A7C15ull;
				int at = (int)(h >> 33) & (cap_edges - 1);
				while (edge_key[at])
					at = (at + 1) & (cap_edges - 1);
				edge_key[at] = ok[k], edge_at[at] = oa[k];
			}
		free(ok), free(oa);
	}
	uint64_t h = (uint64_t)(key + 1) * 0x9E3779B97F4A7C15ull;
	int at = (int)(h >> 33) & (cap_edges - 1);
	while (edge_key[at]) {
		if (edge_key[at] == key + 1)
			return edge_at[at];
		at = (at + 1) & (cap_edges - 1);
	}
	float pt[6];
	surface_point(F, nx, ny, nz, g, o, F[a] > iso ? a : b, F[a] > iso ? b : a, iso, pt);
	uint32_t v = (uint32_t)m->nv;
	mesh_vertex(m, pt[0], pt[1], pt[2], pt[3], pt[4], pt[5], 0, 0);
	edge_key[at] = key + 1, edge_at[at] = v;
	nedges++;
	return v;
}

/* a triangle of the mesh's points, turned to face the way their normals do */
static void surface_tri(Mesh *m, uint32_t a, uint32_t b, uint32_t c)
{
	const float *pa = m->v + VERT * a, *pb = m->v + VERT * b, *pc = m->v + VERT * c;
	float e1[3] = { pb[0] - pa[0], pb[1] - pa[1], pb[2] - pa[2] }, e2[3] = { pc[0] - pa[0], pc[1] - pa[1], pc[2] - pa[2] };
	float fn[3] = { e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2], e1[0] * e2[1] - e1[1] * e2[0] };
	float d = fn[0] * (pa[3] + pb[3] + pc[3]) + fn[1] * (pa[4] + pb[4] + pc[4]) + fn[2] * (pa[5] + pb[5] + pc[5]);
	if (a == b || b == c || a == c)
		return;
	if (d < 0)
		mesh_triangle(m, a, c, b);
	else
		mesh_triangle(m, a, b, c);
}

static void fluid_surface(Fluid *f, Mesh *m)
{
	if (!f->n)
		return;
	double R = drop_d * 2;               /* (how far a drop's density reaches) */
	float iso = 0.6f;
	D3 lo = { 1e300, 1e300, 1e300 }, hi = { -1e300, -1e300, -1e300 };
	int body = 0;
	for (int i = 0; i < f->n; i++)
		if (f->near[i] >= SPRAY)
			lo = d3_lo(lo, f->x[i]), hi = d3_hi(hi, f->x[i]), body++;
	if (!body)
		return;
	lo = d3_sub(lo, (D3){ R, R, R }), hi = d3_add(hi, (D3){ R, R, R });
	/* (the grid: most of a drop apart; coarser, spread far) */
	double g = drop_d * 0.8;
	for (;;) {
		double cells = ((hi.x - lo.x) / g + 2) * ((hi.y - lo.y) / g + 2) * ((hi.z - lo.z) / g + 2);
		if (cells <= 3e6)
			break;
		g *= 1.25;
	}
	int nx = (int)ceil((hi.x - lo.x) / g) + 2, ny = (int)ceil((hi.y - lo.y) / g) + 2, nz = (int)ceil((hi.z - lo.z) / g) + 2;
	size_t n = (size_t)nx * ny * nz;
	if (n > cap_dense) {
		free(dense);
		cap_dense = n + n / 2;
		dense = malloc(sizeof *dense * cap_dense);
	}
	float *F = dense;
	memset(F, 0, sizeof *F * n);
	if (edge_key)
		memset(edge_key, 0, sizeof *edge_key * (size_t)cap_edges);
	nedges = 0;
	int reach = (int)ceil(R / g);
	double r2 = R * R;
	for (int i = 0; i < f->n; i++) {
		if (f->near[i] < SPRAY)
			continue;   /* (spray: a bead of its own) */
		D3 p = d3_sub(f->x[i], lo);
		int cx = (int)floor(p.x / g), cy = (int)floor(p.y / g), cz = (int)floor(p.z / g);
		for (int z = cz - reach + 1; z <= cz + reach; z++) {
			if (z < 0 || z >= nz)
				continue;
			double dz = z * g - p.z;
			for (int y = cy - reach + 1; y <= cy + reach; y++) {
				if (y < 0 || y >= ny)
					continue;
				double dy = y * g - p.y, dyz = dy * dy + dz * dz;
				if (dyz >= r2)
					continue;
				float *row = F + (size_t)(z * ny + y) * nx;
				double xr = sqrt(r2 - dyz);
				int x0 = (int)ceil((p.x - xr) / g), x1 = (int)floor((p.x + xr) / g);
				if (x0 < 0)
					x0 = 0;
				if (x1 >= nx)
					x1 = nx - 1;
				(void)cx;
				for (int x = x0; x <= x1; x++) {
					double dx = x * g - p.x;
					double q = 1 - (dx * dx + dyz) / r2;
					if (q > 0)
						row[x] += (float)(q * q * q);
				}
			}
		}
	}
	/* each cube cut in six tetrahedra, along its long diagonal (the same
	 * way in each, so they meet) */
	static const int tet[6][4] = { { 0, 1, 3, 7 }, { 0, 3, 2, 7 }, { 0, 2, 6, 7 }, { 0, 6, 4, 7 }, { 0, 4, 5, 7 }, { 0, 5, 1, 7 } };
	size_t sx = 1, sy = (size_t)nx, sz = (size_t)nx * ny;
	for (int z = 0; z + 1 < nz; z++)
		for (int y = 0; y + 1 < ny; y++)
			for (int x = 0; x + 1 < nx; x++) {
				size_t base = z * sz + y * sy + x;
				int c[8];
				int in = 0;
				for (int b = 0; b < 8; b++) {
					c[b] = (int)(base + ((b & 1) ? sx : 0) + ((b & 2) ? sy : 0) + ((b & 4) ? sz : 0));
					in += F[c[b]] > iso;
				}
				if (in == 0 || in == 8)
					continue;
				for (int t = 0; t < 6; t++) {
					const int *q = tet[t];
					int ins[4], outs[4], ni = 0, no = 0;
					for (int a = 0; a < 4; a++) {
						if (F[c[q[a]]] > iso)
							ins[ni++] = c[q[a]];
						else
							outs[no++] = c[q[a]];
					}
					if (ni == 0 || ni == 4)
						continue;
					uint32_t vt[4];
					if (ni == 1 || ni == 3) {
						/* (one corner apart from the rest: a triangle round it) */
						int lone = ni == 1 ? ins[0] : outs[0];
						int *rest = ni == 1 ? outs : ins;
						for (int e = 0; e < 3; e++)
							vt[e] = surface_vertex(m, F, nx, ny, nz, g, lo, lone, rest[e], iso);
						surface_tri(m, vt[0], vt[1], vt[2]);
					} else {
						/* (two and two: a four-sided piece, two triangles) */
						vt[0] = surface_vertex(m, F, nx, ny, nz, g, lo, ins[0], outs[0], iso);
						vt[1] = surface_vertex(m, F, nx, ny, nz, g, lo, ins[0], outs[1], iso);
						vt[2] = surface_vertex(m, F, nx, ny, nz, g, lo, ins[1], outs[1], iso);
						vt[3] = surface_vertex(m, F, nx, ny, nz, g, lo, ins[1], outs[0], iso);
						surface_tri(m, vt[0], vt[1], vt[2]);
						surface_tri(m, vt[0], vt[2], vt[3]);
					}
				}
			}
}

static void fluid_draw(Fluid *f)
{
	drop_sizes(f);
	Shape *s = &shapes[slot_of(f->drawn)];
	if (!s->alive || !s->own)
		return;
	Mesh *m = s->own;
	m->nv = m->ni = 0;
	if (f->smooth)
		fluid_surface(f, m);
	/* (and a ball for each drop: a bead, as big as a drop of it is, for
	 * spray; or, not smooth, a ball for every drop, a little bigger than
	 * it, so they run together) */
	static const float ico[12][3] = { { -1, 1.618f, 0 }, { 1, 1.618f, 0 }, { -1, -1.618f, 0 }, { 1, -1.618f, 0 },
					  { 0, -1, 1.618f }, { 0, 1, 1.618f }, { 0, -1, -1.618f }, { 0, 1, -1.618f },
					  { 1.618f, 0, -1 }, { 1.618f, 0, 1 }, { -1.618f, 0, -1 }, { -1.618f, 0, 1 } };
	static const int tri[20][3] = { { 0, 11, 5 }, { 0, 5, 1 }, { 0, 1, 7 }, { 0, 7, 10 }, { 0, 10, 11 },
					{ 1, 5, 9 }, { 5, 11, 4 }, { 11, 10, 2 }, { 10, 7, 6 }, { 7, 1, 8 },
					{ 3, 9, 4 }, { 3, 4, 2 }, { 3, 2, 6 }, { 3, 6, 8 }, { 3, 8, 9 },
					{ 4, 9, 5 }, { 2, 4, 11 }, { 6, 2, 10 }, { 8, 6, 7 }, { 9, 8, 1 } };
	float big = (float)(drop_d * (f->smooth ? 0.62 : 0.475)) / 1.902f;   /* (its corners are 1.902 from its middle) */
	for (int i = 0; i < f->n; i++) {
		if (f->smooth && f->near[i] >= SPRAY)
			continue;
		uint32_t base = (uint32_t)m->nv;
		D3 c = f->x[i];
		for (int k = 0; k < 12; k++) {
			float nx = ico[k][0] / 1.902f, ny = ico[k][1] / 1.902f, nz = ico[k][2] / 1.902f;
			mesh_vertex(m, (float)c.x + ico[k][0] * big, (float)c.y + ico[k][1] * big, (float)c.z + ico[k][2] * big, nx, ny,
				    nz, 0, 0);
		}
		for (int k = 0; k < 20; k++)
			mesh_triangle(m, base + (uint32_t)tri[k][0], base + (uint32_t)tri[k][1], base + (uint32_t)tri[k][2]);
	}
	mesh_bounds(m);
	if (!m->nv)
		m->lo = m->hi = v3(0, 0, 0);
	m->remade = 1;
}

static void fluids_step(int64_t world_id, double gravity)
{
	for (int i = 0; i < nfluids; i++) {
		Fluid *f = &fluids[i];
		if (!f->alive || f->world != world_id)
			continue;
		fluid_step(world_id, f, gravity);
		fluid_draw(f);
	}
}

int64_t cby_world_add_fluid(int64_t id, double w, double h, double d, const char *c, double x, double y, double z)
{
	World *wo = world(id);
	(void)wo;
	fluids = realloc(fluids, sizeof *fluids * (size_t)(nfluids + 1));
	Fluid *f = &fluids[nfluids++];
	memset(f, 0, sizeof *f);
	f->world = (int)id;
	f->alive = 1;
	f->viscosity = 0.05;
	f->color = color(c && *c ? c : "#3b82e0c0");
	f->drawn = new_shape(id, MESH_BOX, 1, 1, 1, c && *c ? c : "#3b82e0c0", 0, 0, 0);
	Shape *s = shape(f->drawn);
	s->own = mesh_new();
	s->solid = 0;
	f->size = DROP_SIZE;
	f->smooth = 1;
	f->stick = 0.3;
	s->shine = 0.8;
	drop_sizes(f);
	/* a block of drops, drop_d apart */
	int nx = (int)floor(w / drop_d), ny = (int)floor(h / drop_d), nz = (int)floor(d / drop_d);
	if ((double)nx * ny * nz > DROP_MAX)
		fail("%s", "that much fluid is more than 20000 drops (a drop is 5 cm across): a smaller block");
	for (int a = 0; a < nx; a++)
		for (int b = 0; b < ny; b++)
			for (int k = 0; k < nz; k++)
				add_drop(f, (D3){ x - w / 2 + (a + 0.5) * drop_d, y - h / 2 + (b + 0.5) * drop_d, z - d / 2 + (k + 0.5) * drop_d },
					 (D3){ 0, 0, 0 });
	fluid_draw(f);
	return nfluids;
}

/* up to n more drops, from x, y, z (a tap: a round of 7 at a time, a drop
 * apart, rounds above each other), moving at vx, vy, vz; a place a drop
 * is already at (the last pour's, not gone yet) skipped. How many came. */
int64_t cby_world_fluid_pour(int64_t id, double x, double y, double z, double vx, double vy, double vz, int64_t n)
{
	Fluid *f = fluid(id);
	if (n < 0)
		n = 0;
	fluid_room(f, (int)n);
	int64_t came = 0;
	for (int64_t i = 0; i < n; i++) {
		double a = (double)(i % 7 - 1) * M_PI / 3 + (double)(i / 7) * 0.5;
		D3 at = { x, y + (double)(i / 7) * drop_d, z };
		if (i % 7)
			at.x += drop_d * cos(a), at.z += drop_d * sin(a);
		int clear = 1;
		for (int k = 0; k < f->n && clear; k++) {
			D3 d = d3_sub(f->x[k], at);
			clear = d3_dot(d, d) >= drop_d * drop_d * 0.8;
		}
		/* (nor inside something solid: a crate floating by a tap, its
		 * drops would be shot out of it) */
		for (int k = 0; k < nshapes && clear; k++) {
			Shape *o = &shapes[k];
			if (o->world != f->world || !o->alive || !o->solid || (o->model < 0 && o->mesh == MESH_PLANE))
				continue;
			V3 lo, hi;
			shape_box(o, &lo, &hi);
			Body b = { 0, { 0, 0, 0 }, 0, { lo.x, lo.y, lo.z }, { hi.x, hi.y, hi.z } };
			clear = !(at.x > b.lo.x - drop_r && at.x < b.hi.x + drop_r && at.y > b.lo.y - drop_r &&
				  at.y < b.hi.y + drop_r && at.z > b.lo.z - drop_r && at.z < b.hi.z + drop_r);
		}
		if (!clear)
			continue;
		add_drop(f, at, (D3){ vx, vy, vz });
		came++;
	}
	return came;
}

int64_t cby_world_fluid_count(int64_t id) { return fluid(id)->n; }

/* how many drops are in a box (to see how full a glass is) */
int64_t cby_world_fluid_count_in(int64_t id, double x0, double y0, double z0, double x1, double y1, double z1)
{
	Fluid *f = fluid(id);
	int64_t n = 0;
	for (int i = 0; i < f->n; i++)
		n += f->x[i].x >= fmin(x0, x1) && f->x[i].x <= fmax(x0, x1) && f->x[i].y >= fmin(y0, y1) &&
		     f->x[i].y <= fmax(y0, y1) && f->x[i].z >= fmin(z0, z1) && f->x[i].z <= fmax(z0, z1);
	return n;
}

void cby_world_fluid_set_viscosity(int64_t id, double v)
{
	if (!(v >= 0 && v <= 1))
		fail("%s", "a viscosity is from 0 (runs freely) to 1 (thick as honey, and more)");
	fluid(id)->viscosity = v;
}

/* metres between its drops (5 cm to begin with): smaller, finer but more
 * of them for as much fluid, and slower */
void cby_world_fluid_set_drop_size(int64_t id, double m)
{
	if (!(m >= 0.02 && m <= 0.5))
		fail("%s", "a drop's size is from 0.02 to 0.5 metres");
	fluid(id)->size = m;
}
double cby_world_fluid_drop_size(int64_t id) { return fluid(id)->size; }

/* how much its drops cling, to each other and to what they touch: 0 (not
 * at all) to 1; 0.3, water, to begin with */
void cby_world_fluid_set_stickiness(int64_t id, double k)
{
	if (!(k >= 0 && k <= 1))
		fail("%s", "a stickiness is from 0 (drops don't cling) to 1 (they cling hard)");
	fluid(id)->stick = k;
}
double cby_world_fluid_stickiness(int64_t id) { return fluid(id)->stick; }

/* drawn as one smooth surface round its drops (to begin with), or a ball
 * each */
void cby_world_fluid_set_smooth(int64_t id, int on) { fluid(id)->smooth = on; }
int cby_world_fluid_smooth(int64_t id) { return fluid(id)->smooth; }

void cby_world_fluid_set_color(int64_t id, const char *c)
{
	Fluid *f = fluid(id);
	f->color = color(c);
	shape(f->drawn)->color = f->color;
}

void cby_world_fluid_remove(int64_t id)
{
	Fluid *f = fluid(id);
	f->alive = 0;
	free(f->x), free(f->v), free(f->p), free(f->lambda), free(f->near);
	f->x = f->v = f->p = NULL;
	f->lambda = NULL;
	f->n = f->cap = 0;
	cby_world_shape_remove(f->drawn);
}

double cby_world_fluid_drop_x(int64_t id, int64_t i) { Fluid *f = fluid(id); return i >= 0 && i < f->n ? f->x[i].x : 0; }
double cby_world_fluid_drop_y(int64_t id, int64_t i) { Fluid *f = fluid(id); return i >= 0 && i < f->n ? f->x[i].y : 0; }
double cby_world_fluid_drop_z(int64_t id, int64_t i) { Fluid *f = fluid(id); return i >= 0 && i < f->n ? f->x[i].z : 0; }
