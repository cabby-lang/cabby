/* world_break.h: shapes that shatter (part of world.c, included after
 * world_cloth.h)
 *
 * A shape that breaks (set_breaks: the speed, in metres a second, of a
 * blow it shatters at) is hit at least that hard, by something that
 * falls or tumbles into it or it into something: it's gone, hidden and no
 * longer solid (broken: true), and in its place are pieces of it, its
 * box cut at uneven places each way (a window's pane into shards a hand
 * across, a vase into a dozen), each a box that tumbles, sent on as it
 * was going and outward from the blow, spinning. What hit it goes on
 * through, as if it weren't there. Breaking is put off to the end of the
 * frame (its pieces are new shapes, and the shapes are being gone
 * through), and the pieces don't break again. */

typedef struct Break {
	int slot;
	uint32_t gen;
	D3 at;                /* where it was hit */
	D3 v;                 /* how fast what hit it was going (into it) */
} Break;

static Break *breaks_due;
static int nbreaks_due, cap_breaks_due;

/* it's hit, at p, by something going v into it (n: the way out of it, to
 * what hit it), as fast along n as speed: due to break, if that's enough */
static int break_due(Shape *s, D3 p, D3 v, double speed)
{
	if (s->breaks <= 0 || s->broken || speed < s->breaks)
		return 0;
	for (int k = 0; k < nbreaks_due; k++)
		if (breaks_due[k].slot == (int)(s - shapes) && breaks_due[k].gen == s->gen)
			return 1;
	if (nbreaks_due == cap_breaks_due)
		breaks_due = realloc(breaks_due, sizeof *breaks_due * (size_t)(cap_breaks_due = cap_breaks_due * 2 + 8));
	breaks_due[nbreaks_due++] = (Break){ (int)(s - shapes), s->gen, p, v };
	return 1;
}

/* (the same pieces each time a shape breaks the same way) */
static uint32_t break_seed;
static double break_random(void)
{
	break_seed = break_seed * 1664525u + 1013904223u;
	return (double)(break_seed >> 8) / 16777216.0;
}

/* cuts across a length into n pieces, uneven: their n + 1 edges (0 to 1) */
static void break_cuts(int n, double *cut)
{
	cut[0] = 0, cut[n] = 1;
	for (int i = 1; i < n; i++)
		cut[i] = ((double)i + (break_random() - 0.5) * 0.6) / n;
}

static int break_count(double len, double piece)
{
	int n = (int)ceil(len / piece);
	return n < 1 ? 1 : n > 5 ? 5 : n;
}

static void shatter(int64_t world_id, const Break *b)
{
	Shape *s = &shapes[b->slot];
	if (!s->alive || s->gen != b->gen || s->broken)
		return;
	break_seed = (uint32_t)(b->slot * 2654435761u + s->gen);
	/* its box, its own way, and its place and turn */
	Rigid *r = s->tumbles ? rigid_of(s) : NULL;
	double q[4], R[3][3];
	if (r)
		memcpy(q, r->q, sizeof q);
	else
		q_of_angles(s->yaw, s->pitch, s->roll, q);
	q_matrix(q, R);
	double k = s->scale;
	V3 lo, hi;
	double sx = k, sy = k, sz = k;
	if (s->model >= 0) {
		lo = models[s->model].lo, hi = models[s->model].hi;
	} else {
		const Mesh *me = s->own ? s->own : &meshes[s->mesh];
		lo = me->lo, hi = me->hi;
		if (!s->own)
			sx = s->w * k, sy = (s->mesh == MESH_PLANE ? 0.01 : s->h) * k, sz = s->d * k;
	}
	D3 size = { (hi.x - lo.x) * sx, (hi.y - lo.y) * sy, (hi.z - lo.z) * sz };
	D3 mid = { (hi.x + lo.x) / 2 * sx, (hi.y + lo.y) / 2 * sy, (hi.z + lo.z) / 2 * sz };
	D3 place = { s->x, s->y, s->z };
	D3 middle = d3_add(place, m3_apply(R, mid));
	double piece = fmax(fmax(size.x, fmax(size.y, size.z)) / 4, 0.08);
	int nx = break_count(size.x, piece), ny = break_count(size.y, piece), nz = break_count(size.z, piece);
	double cx[6], cy[6], cz[6];
	break_cuts(nx, cx), break_cuts(ny, cy), break_cuts(nz, cz);
	D3 v0 = { s->vx, s->vy, s->vz };
	D3 spin = r ? r->spin : (D3){ 0, 0, 0 };
	Color col = s->color;
	char *group = strdup(s->group);
	double density = s->density, bounce = s->bounce, friction = s->friction;
	uint32_t gen = s->gen;
	int slot = b->slot;
	/* gone: hidden, not solid, still (its pieces go on) */
	s->broken = 1;
	s->visible = 0;
	s->solid = 0;
	s->falls = 0;
	s->tumbles = 0;
	double blow = d3_len(b->v);
	for (int i = 0; i < nx; i++)
		for (int j = 0; j < ny; j++)
			for (int l = 0; l < nz; l++) {
				D3 a = { (cx[i] - 0.5) * size.x, (cy[j] - 0.5) * size.y, (cz[l] - 0.5) * size.z };
				D3 e = { (cx[i + 1] - 0.5) * size.x, (cy[j + 1] - 0.5) * size.y, (cz[l + 1] - 0.5) * size.z };
				D3 c = d3_scale(d3_add(a, e), 0.5), d = d3_sub(e, a);
				D3 at = d3_add(middle, m3_apply(R, c));
				int64_t id = new_shape(world_id, MESH_BOX, fmax(d.x, 0.01), fmax(d.y, 0.01), fmax(d.z, 0.01), "white",
						       at.x, at.y, at.z);
				Shape *p = shape(id);
				s = &shapes[slot];   /* (shapes may have moved) */
				(void)gen;
				p->color = col;
				free(p->group);
				p->group = strdup(group);
				p->density = density, p->bounce = bounce, p->friction = friction;
				p->falls = 1;
				p->tumbles = 1;
				Rigid *pr = rigid_of(p);
				memcpy(pr->q, q, sizeof q);
				angles_of_q(q, &p->yaw, &p->pitch, &p->roll);
				pr->yaw = p->yaw, pr->pitch = p->pitch, pr->roll = p->roll;
				/* sent on, the way it was going, the way the blow went (less,
				 * further from it), and outward from it */
				D3 from = d3_sub(at, b->at);
				double far = d3_len(from);
				D3 out = far > 1e-9 ? d3_scale(from, 1 / far) : (D3){ 0, 1, 0 };
				double near = 1 / (1 + far * 3);
				D3 v = d3_add(v0, d3_add(d3_scale(b->v, 0.4 * near), d3_scale(out, 0.15 * blow * near + 0.3)));
				p->vx = v.x, p->vy = v.y, p->vz = v.z;
				pr->spin = d3_add(spin, (D3){ (break_random() - 0.5) * 8, (break_random() - 0.5) * 8,
							      (break_random() - 0.5) * 8 });
			}
	free(group);
}

/* at the end of a frame: what's due to break, broken */
static void breaks_step(int64_t world_id)
{
	int n = nbreaks_due;
	nbreaks_due = 0;
	for (int k = 0; k < n; k++) {
		Break b = breaks_due[k];
		if (shapes[b.slot].world == world_id)
			shatter(world_id, &b);
	}
}

void cby_world_shape_set_breaks(int64_t id, double speed)
{
	if (!(speed >= 0))
		fail("%s", "a shape breaks at a speed, in metres a second, of what hits it (0: never)");
	shape(id)->breaks = speed;
}

int cby_world_shape_broken(int64_t id) { return shape(id)->broken; }

/* break it now, as if hit at its middle */
void cby_world_shape_shatter(int64_t id)
{
	Shape *s = shape(id);
	if (s->broken)
		return;
	Break b = { (int)(s - shapes), s->gen, { s->x, s->y, s->z }, { 0, 0, 0 } };
	shatter(s->world, &b);
}
