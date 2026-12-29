/* sound_drums.h — drums, and the sequencer that plays them (included by
 * sound.c, after its events and synthesizer: it uses their lock, `now`,
 * the SoundFont and clips).
 *
 * Drums are General MIDI's (36 the bass drum, 38 the snare, 42 the closed
 * hi-hat ...). With a SoundFont they're its drum kit; without one (a
 * phone has none) they're made here, each drum its own little recipe of
 * sines, noise and metal (the way the old drum machines made theirs). A
 * drum can also be a sound file of one's own: a sample.
 *
 * The sequencer plays patterns of steps: so many steps a bar, each drum
 * a row of them, each step off (0) or a hit as loud as its level. It's
 * run by the mix itself (sound.c's mix stops at each step, as it stops at
 * each event), so every hit is at its exact frame, however busy the
 * program is: on a phone as on a computer. Bars follow an order of
 * patterns, round and round; there can be a count-in before, and a click
 * on each beat. Changes are heard as they're made.
 *
 * A sequencer can also be put into a WAV file, the same hits mixed as
 * fast as they can be, with drums of its own (a copy of the SoundFont). */

/* ------------------------------------------------------------- drums of our own */

enum { DR_KICK, DR_SNARE, DR_STICK, DR_CLAP, DR_HAT, DR_TOM, DR_CYMBAL, DR_BELL, DR_COWBELL,
       DR_TAMBOURINE, DR_SHAKER, DR_BLOCK, DR_TRIANGLE, DR_HAND, DR_TONE };

typedef struct DrumVoice {
	int alive, key, kind;
	float vel;
	uint64_t age;              /* frames since it was hit */
	double phase[6];
	float hp_x, hp_y, lp;      /* (the noise's filters) */
	double decay, freq;        /* (seconds; Hz) */
	uint32_t rng;
} DrumVoice;

typedef struct SampleVoice {
	int alive, clip;
	uint64_t pos;
	float vel;
} SampleVoice;

/* what's sounding: drums of our own, and samples */
typedef struct DrumBox {
	DrumVoice d[48];
	SampleVoice s[64];
} DrumBox;

static DrumBox live_box;       /* (the device's: with the lock) */

/* the kind of drum a General MIDI drum is, with how long it rings and its pitch */
static void drum_recipe(int key, int *kind, double *decay, double *freq)
{
	*freq = 440.0 * pow(2, (key - 69) / 12.0);
	switch (key) {
	case 35: case 36: *kind = DR_KICK; *decay = key == 35 ? 0.34 : 0.28; break;
	case 38: case 40: *kind = DR_SNARE; *decay = key == 40 ? 0.1 : 0.13; break;
	case 37: *kind = DR_STICK; *decay = 0.02; break;
	case 39: *kind = DR_CLAP; *decay = 0.13; break;
	case 42: *kind = DR_HAT; *decay = 0.045; break;
	case 44: *kind = DR_HAT; *decay = 0.075; break;
	case 46: *kind = DR_HAT; *decay = 0.36; break;
	case 41: *kind = DR_TOM; *decay = 0.36; *freq = 82; break;
	case 43: *kind = DR_TOM; *decay = 0.34; *freq = 96; break;
	case 45: *kind = DR_TOM; *decay = 0.32; *freq = 112; break;
	case 47: *kind = DR_TOM; *decay = 0.3; *freq = 132; break;
	case 48: *kind = DR_TOM; *decay = 0.28; *freq = 156; break;
	case 50: *kind = DR_TOM; *decay = 0.26; *freq = 184; break;
	case 49: case 57: *kind = DR_CYMBAL; *decay = 1.1; *freq = 1; break;
	case 52: *kind = DR_CYMBAL; *decay = 0.8; *freq = 0.8; break;
	case 55: *kind = DR_CYMBAL; *decay = 0.45; *freq = 1.3; break;
	case 51: case 59: *kind = DR_CYMBAL; *decay = 0.9; *freq = 0; break;   /* (freq 0: a ride) */
	case 53: *kind = DR_BELL; *decay = 0.7; *freq = 740; break;
	case 56: *kind = DR_COWBELL; *decay = 0.16; break;
	case 54: *kind = DR_TAMBOURINE; *decay = 0.2; break;
	case 69: case 70: case 82: *kind = DR_SHAKER; *decay = key == 69 ? 0.07 : 0.05; break;
	case 75: *kind = DR_BLOCK; *decay = 0.03; *freq = 2500; break;
	case 76: *kind = DR_BLOCK; *decay = 0.045; *freq = 1250; break;
	case 77: *kind = DR_BLOCK; *decay = 0.05; *freq = 880; break;
	case 80: *kind = DR_TRIANGLE; *decay = 0.12; *freq = 4200; break;
	case 81: *kind = DR_TRIANGLE; *decay = 1.2; *freq = 4200; break;
	case 60: *kind = DR_HAND; *decay = 0.12; *freq = 420; break;
	case 61: *kind = DR_HAND; *decay = 0.14; *freq = 320; break;
	case 62: *kind = DR_HAND; *decay = 0.08; *freq = 300; break;
	case 63: *kind = DR_HAND; *decay = 0.2; *freq = 250; break;
	case 64: *kind = DR_HAND; *decay = 0.24; *freq = 190; break;
	default: *kind = DR_TONE; *decay = 0.18; break;
	}
}

static void drum_hit(DrumBox *b, int key, float vel)
{
	int kind;
	double decay, freq;
	drum_recipe(key, &kind, &decay, &freq);
	/* a closed or pedal hi-hat stops an open one ringing, as a real one does */
	if (key == 42 || key == 44)
		for (int i = 0; i < 48; i++)
			if (b->d[i].alive && b->d[i].key == 46)
				b->d[i].alive = 0;
	int free = -1;
	for (int i = 0; i < 48 && free < 0; i++)
		if (!b->d[i].alive)
			free = i;
	if (free < 0) {   /* all ringing: the oldest makes way */
		free = 0;
		for (int i = 1; i < 48; i++)
			if (b->d[i].age > b->d[free].age)
				free = i;
	}
	static uint32_t seed = 22222;
	seed = seed * 1664525u + 1013904223u;
	b->d[free] = (DrumVoice){ .alive = 1, .key = key, .kind = kind, .vel = vel, .decay = decay, .freq = freq,
				  .rng = seed | 1 };
}

static float noise(DrumVoice *v)
{
	v->rng ^= v->rng << 13;
	v->rng ^= v->rng >> 17;
	v->rng ^= v->rng << 5;
	return (float)((int32_t)v->rng) / 2147483648.0f;
}

/* (noise with its low part taken out: the hiss of cymbals and snares) */
static float high(DrumVoice *v, float x, float a)
{
	v->hp_y = a * (v->hp_y + x - v->hp_x);
	v->hp_x = x;
	return v->hp_y;
}

/* six square waves out of tune with each other: a cymbal's metal (the
 * frequencies the old drum machines used) */
static float metal(DrumVoice *v, double scale)
{
	static const double f[6] = { 205.3, 304.4, 369.6, 522.7, 540.0, 800.0 };
	float m = 0;
	for (int i = 0; i < 6; i++) {
		v->phase[i] += f[i] * scale * 2.5 / RATE;
		if (v->phase[i] >= 1)
			v->phase[i] -= 1;
		m += v->phase[i] < 0.5 ? 1 : -1;
	}
	return m / 6;
}

static double ring(DrumVoice *v, int i, double f)
{
	v->phase[i] += f / RATE;
	if (v->phase[i] >= 1)
		v->phase[i] -= 1;
	return sin(2 * M_PI * v->phase[i]);
}

/* a drum's next frame (and whether it's still ringing) */
static float drum_frame(DrumVoice *v)
{
	double t = (double)v->age / RATE, d = v->decay, e = exp(-t / d), x = 0;
	switch (v->kind) {
	case DR_KICK: {
		double f = 46 + 120 * exp(-t / 0.028);
		x = ring(v, 0, f) * e * 1.1 + noise(v) * exp(-t / 0.0025) * 0.35;
		break;
	}
	case DR_SNARE:
		x = ring(v, 0, 186) * exp(-t / 0.05) * 0.45 + ring(v, 1, 334) * exp(-t / 0.03) * 0.25
		    + high(v, noise(v), 0.75f) * e * 0.8;
		break;
	case DR_STICK:
		x = ring(v, 0, 1700) * e * 0.55 + ring(v, 1, 430) * exp(-t / 0.03) * 0.3
		    + noise(v) * exp(-t / 0.003) * 0.4;
		break;
	case DR_CLAP: {
		/* three quick slaps, then the room */
		double s = t < 0.011 ? t : t < 0.022 ? t - 0.011 : t < 0.033 ? t - 0.022 : -1;
		double env = s >= 0 ? exp(-s / 0.004) : exp(-(t - 0.033) / d) * 0.7;
		x = high(v, noise(v), 0.6f) * env * 0.9;
		break;
	}
	case DR_HAT:
		x = high(v, metal(v, 1) * 0.6f + noise(v) * 0.5f, 0.35f) * e * 0.55 * (t < 0.001 ? t / 0.001 : 1);
		break;
	case DR_TOM: {
		double f = v->freq * (1 + 0.5 * exp(-t / 0.05));
		x = ring(v, 0, f) * e * 0.9 + noise(v) * exp(-t / 0.004) * 0.2;
		break;
	}
	case DR_CYMBAL: {
		int ride = v->freq == 0;
		double sc = ride ? 0.9 : v->freq;
		float m = metal(v, sc) * (ride ? 0.5f : 0.45f) + noise(v) * (ride ? 0.15f : 0.55f);
		x = high(v, m, 0.4f) * e * (ride ? 0.35 : 0.5) + (ride ? ring(v, 0, 3100) * exp(-t / 0.3) * 0.08 : 0);
		x *= t < 0.002 ? t / 0.002 : 1;
		break;
	}
	case DR_BELL:
		x = (ring(v, 0, v->freq) + 0.6 * ring(v, 1, v->freq * 1.51) + 0.4 * ring(v, 2, v->freq * 2.32)) * e * 0.25;
		break;
	case DR_COWBELL: {
		/* two square waves, softened: the clank, then the ring */
		double a = (ring(v, 0, 540) >= 0 ? 1 : -1), b = (ring(v, 1, 800) >= 0 ? 1 : -1);
		double env = t < 0.02 ? exp(-t / 0.02) * 0.6 + 0.4 : 0.4 * exp(-(t - 0.02) / d);
		v->lp += 0.35f * ((float)((a + b) * 0.5) - v->lp);
		x = v->lp * env * 0.5;
		break;
	}
	case DR_TAMBOURINE:
		x = high(v, noise(v), 0.2f) * e * 0.5 * (1 + 0.5 * ring(v, 0, 32)) + ring(v, 1, 6800) * e * 0.05;
		break;
	case DR_SHAKER:
		x = high(v, noise(v), 0.25f) * e * 0.45 * (t < 0.008 ? t / 0.008 : 1);
		break;
	case DR_BLOCK:
		x = ring(v, 0, v->freq) * e * 0.6 + ring(v, 1, v->freq * 2.7) * exp(-t / (d / 3)) * 0.15;
		break;
	case DR_TRIANGLE:
		x = (ring(v, 0, v->freq) * 0.6 + ring(v, 1, v->freq * 2.76) * 0.25) * e * 0.3;
		break;
	case DR_HAND: {
		double f = v->freq * (1 + 0.25 * exp(-t / 0.02));
		x = ring(v, 0, f) * e * 0.7 + noise(v) * exp(-t / 0.003) * 0.2;
		break;
	}
	default:
		x = ring(v, 0, v->freq) * e * 0.4;
		break;
	}
	v->age++;
	if (t > d * 9 || (t > 0.05 && e < 0.0005))
		v->alive = 0;
	return (float)(x * v->vel);
}

/* each kind's loudness, so a kit sounds even: hiss needs more than a thud
 * to be heard as loud */
static const float drum_gain[] = {
	[DR_KICK] = 0.5f, [DR_SNARE] = 0.5f, [DR_STICK] = 0.5f, [DR_CLAP] = 0.6f, [DR_HAT] = 1.7f,
	[DR_TOM] = 0.5f, [DR_CYMBAL] = 1.5f, [DR_BELL] = 0.8f, [DR_COWBELL] = 0.9f, [DR_TAMBOURINE] = 1.4f,
	[DR_SHAKER] = 1.8f, [DR_BLOCK] = 0.7f, [DR_TRIANGLE] = 1.1f, [DR_HAND] = 0.7f, [DR_TONE] = 0.7f,
};

/* mixes what's sounding into out */
static void box_render(DrumBox *b, float *out, uint32_t frames)
{
	for (int i = 0; i < 48; i++) {
		DrumVoice *v = &b->d[i];
		float gain = drum_gain[v->kind];
		for (uint32_t f = 0; f < frames && v->alive; f++) {
			float x = drum_frame(v) * gain;
			out[f * 2] += x;
			out[f * 2 + 1] += x;
		}
	}
	for (int i = 0; i < 64; i++) {
		SampleVoice *s = &b->s[i];
		if (!s->alive)
			continue;
		Clip *c = &clips[s->clip];
		uint64_t left = c->frames - s->pos, n = left < frames ? left : frames;
		for (uint64_t f = 0; f < n * CHANNELS; f++)
			out[f] += c->pcm[s->pos * CHANNELS + f] * s->vel;
		s->pos += n;
		if (s->pos >= c->frames)
			s->alive = 0;
	}
}

static int box_busy(const DrumBox *b)
{
	for (int i = 0; i < 48; i++)
		if (b->d[i].alive)
			return 1;
	for (int i = 0; i < 64; i++)
		if (b->s[i].alive)
			return 1;
	return 0;
}

static void box_sample(DrumBox *b, int clip, float vel)
{
	int free = 0;
	for (int i = 0; i < 64; i++)
		if (!b->s[i].alive) {
			free = i;
			break;
		} else if (b->s[i].pos > b->s[free].pos)
			free = i;   /* (all playing: the one furthest on makes way) */
	b->s[free] = (SampleVoice){ 1, clip, 0, vel };
}

/* a drum, hit: the SoundFont's, if there's one (f), else our own */
static void drum_strike(DrumBox *b, tsf *f, int key, float vel)
{
	if (vel <= 0)
		return;
	if (f)
		tsf_channel_note_on(f, 9, key, vel > 1 ? 1 : vel);
	else
		drum_hit(b, key, vel);
}

/* ------------------------------------------------------------- drum names */

static const struct { const char *name; int key; } drum_names[] = {
	{ "kick", 36 }, { "bass drum", 36 }, { "acoustic kick", 35 }, { "snare", 38 }, { "electric snare", 40 },
	{ "rim", 37 }, { "side stick", 37 }, { "clap", 39 }, { "hi-hat", 42 }, { "closed hi-hat", 42 },
	{ "pedal hi-hat", 44 }, { "open hi-hat", 46 }, { "floor tom", 41 }, { "high floor tom", 43 },
	{ "low tom", 45 }, { "mid tom", 47 }, { "high mid tom", 48 }, { "high tom", 50 }, { "crash", 49 },
	{ "crash 2", 57 }, { "ride", 51 }, { "ride 2", 59 }, { "ride bell", 53 }, { "china", 52 },
	{ "splash", 55 }, { "tambourine", 54 }, { "cowbell", 56 }, { "high bongo", 60 }, { "low bongo", 61 },
	{ "muted conga", 62 }, { "high conga", 63 }, { "low conga", 64 }, { "cabasa", 69 }, { "shaker", 70 },
	{ "maracas", 70 }, { "claves", 75 }, { "high wood block", 76 }, { "low wood block", 77 },
	{ "muted triangle", 80 }, { "triangle", 81 },
};

/* a drum's General MIDI number, from its name ("snare") or a number (27 to 87) */
int cby_sound_drum_key(const char *name)
{
	for (size_t i = 0; i < sizeof drum_names / sizeof *drum_names; i++)
		if (strcasecmp(drum_names[i].name, name) == 0)
			return drum_names[i].key;
	char *end;
	long n = strtol(name, &end, 10);
	if (*name && !*end && n >= 27 && n <= 87)
		return (int)n;
	fail("'%s' isn't a drum sound knows: try \"kick\", \"snare\", \"hi-hat\", \"open hi-hat\", \"crash\", "
	     "\"ride\", \"low tom\" (sound.md has them all), or a General MIDI drum's number, from 27 to 87", name);
}

/* the names, one by one (for sound.drums): "" after the last */
static _Thread_local char drum_name_buf[32];
int64_t cby_sound_drum_name_length(int64_t i)
{
	if (i < 0 || i >= (int64_t)(sizeof drum_names / sizeof *drum_names))
		return -1;
	snprintf(drum_name_buf, sizeof drum_name_buf, "%s", drum_names[i].name);
	return (int64_t)strlen(drum_name_buf);
}

char cby_sound_drum_name_char(int64_t i)
{
	return drum_name_buf[i];
}

/* ------------------------------------------------------------- the sequencer */

#define SEQS 8
#define SEQ_TRACKS 24
#define SEQ_STEPS 64
#define SEQ_PATTERNS 32
#define SEQ_ORDER 256

typedef struct SeqTrack {
	int key;                   /* its General MIDI drum (a sample's, for MIDI files) */
	int clip;                  /* a sample (-1: the drum) */
	float volume;
	int muted;
} SeqTrack;

typedef struct Seq {
	int used, ntracks;
	SeqTrack tracks[SEQ_TRACKS];
	float grid[SEQ_PATTERNS][SEQ_TRACKS][SEQ_STEPS];
	int steps, per_beat;
	double tempo, swing;       /* beats a minute; how late the off steps are, 0 to 0.5 of a step */
	float volume;
	int order[SEQ_ORDER], norder;
	int count_in, click;       /* beats; a click each beat (1) */
	/* playing */
	int playing;
	int64_t n;                 /* steps played (the count-in's too): the next one's number */
	double anchor_at;          /* the frame step `anchor_step` is (or was) due, swing aside */
	int64_t anchor_step;
	int counting;              /* count-in steps still to come */
	int bar, pos;              /* where the next step is */
	int heard_bar, heard_pos, heard_count, heard_pattern;   /* the last played: -1 not yet */
} Seq;

static Seq *seqs[SEQS];

static Seq *seq_of(int64_t id)
{
	Seq *s = id >= 1 && id <= SEQS ? seqs[id - 1] : NULL;
	if (!s) {
		pthread_mutex_unlock(&lock);
		fail("%s", "this sequencer has gone (sound.new_sequencer makes one)");
	}
	return s;
}

static double step_frames(const Seq *s)
{
	return RATE * 60.0 / (s->tempo * s->per_beat);
}

/* the frame step n is due (every other step a little late, swung) */
static double step_at(const Seq *s, int64_t n)
{
	double at = s->anchor_at + (double)(n - s->anchor_step) * step_frames(s);
	if (s->swing > 0 && n % 2 != 0)
		at += s->swing * step_frames(s);
	return at;
}

static int seq_pattern(const Seq *s, int bar)
{
	if (!s->norder)
		return 0;
	return s->order[bar % s->norder];
}

static void click(DrumBox *b, tsf *f, int first)
{
	drum_strike(b, f, first ? 76 : 77, first ? 0.9f : 0.65f);
}

/* the next step: its hits, and on */
static void seq_step(Seq *s, DrumBox *b, tsf *f)
{
	if (s->counting > 0) {
		int all = s->count_in * s->per_beat, k = all - s->counting;
		if (k % s->per_beat == 0)
			click(b, f, k == 0);
		s->heard_count = (s->counting + s->per_beat - 1) / s->per_beat;
		s->counting--;
		s->n++;
		return;
	}
	int p = seq_pattern(s, s->bar);
	s->heard_bar = s->bar;
	s->heard_pos = s->pos;
	s->heard_count = 0;
	s->heard_pattern = p;
	for (int t = 0; t < s->ntracks; t++) {
		float level = s->grid[p][t][s->pos];
		SeqTrack *tr = &s->tracks[t];
		if (level <= 0 || tr->muted)
			continue;
		float v = level * tr->volume * s->volume;
		if (tr->clip >= 0)
			box_sample(b, tr->clip, v);
		else
			drum_strike(b, f, tr->key, v);
	}
	if (s->click && s->pos % s->per_beat == 0)
		click(b, f, s->pos == 0);
	s->n++;
	if (++s->pos >= s->steps) {
		s->pos = 0;
		s->bar++;
	}
}

/* Steps due by frame `at` played; how many frames until the next is due
 * (UINT32_MAX: none playing). (With the lock.) */
static uint32_t seqs_run(uint64_t at)
{
	uint64_t next = UINT64_MAX;
	for (int i = 0; i < SEQS; i++) {
		Seq *s = seqs[i];
		if (!s || !s->playing)
			continue;
		while (step_at(s, s->n) <= (double)at)
			seq_step(s, &live_box, font);
		uint64_t due = (uint64_t)ceil(step_at(s, s->n));
		if (due < next)
			next = due;
	}
	if (next == UINT64_MAX)
		return UINT32_MAX;
	return next - at > UINT32_MAX ? UINT32_MAX : (uint32_t)(next - at);
}

static uint64_t soon(void);
static void ready_for_notes(void);

/* (the SoundFont's channel 9 is its drums) */
static void drums_ready(void)
{
	ready_for_notes();
	if (font)
		tsf_channel_set_presetnumber(font, 9, 0, 1);
}

int64_t cby_sound_seq_new(void)
{
	setup();
	Seq *s = calloc(1, sizeof *s);
	s->used = 1;
	s->steps = 16;
	s->per_beat = 4;
	s->tempo = 100;
	s->volume = 1;
	s->heard_bar = s->heard_pos = s->heard_pattern = -1;
	pthread_mutex_lock(&lock);
	drums_ready();
	int i = 0;
	while (i < SEQS && seqs[i])
		i++;
	if (i == SEQS) {
		pthread_mutex_unlock(&lock);
		free(s);
		fail("%s", "there can be 8 sequencers at once, and there are already");
	}
	seqs[i] = s;
	pthread_mutex_unlock(&lock);
	return i + 1;
}

void cby_sound_seq_close(int64_t id)
{
	pthread_mutex_lock(&lock);
	Seq *s = id >= 1 && id <= SEQS ? seqs[id - 1] : NULL;
	if (s) {
		seqs[id - 1] = NULL;
		free(s);
	}
	pthread_mutex_unlock(&lock);
}

static int clip(const char *path);

/* a track: a drum (key), or a sample (path) played as that drum; its number */
static int seq_add(int64_t id, int key, const char *path)
{
	int c = path ? clip(path) : -1;   /* (loaded first: outside the lock) */
	pthread_mutex_lock(&lock);
	Seq *s = seq_of(id);
	if (s->ntracks == SEQ_TRACKS) {
		pthread_mutex_unlock(&lock);
		fail("%s", "a sequencer has 24 tracks at most");
	}
	int t = s->ntracks++;
	s->tracks[t] = (SeqTrack){ key, c, 1, 0 };
	pthread_mutex_unlock(&lock);
	return t;
}

int cby_sound_seq_add_drum(int64_t id, const char *drum)
{
	return seq_add(id, cby_sound_drum_key(drum), NULL);
}

int cby_sound_seq_add_sample(int64_t id, const char *path, const char *drum)
{
	int key = cby_sound_drum_key(drum);
	return seq_add(id, key, path);
}

/* (the lock held, and let go before a panic) */
static void seq_check(Seq *s, int64_t pattern, int64_t track, int64_t step)
{
	const char *why = pattern < 0 || pattern >= SEQ_PATTERNS ? "a pattern is from 0 to 31"
			: track < 0 || track >= s->ntracks ? "there's no such track: add_drum gives them, from 0"
			: step < 0 || step >= SEQ_STEPS ? "a step is from 0 to 63" : NULL;
	if (why) {
		pthread_mutex_unlock(&lock);
		fail("%s", why);
	}
}

void cby_sound_seq_set(int64_t id, int64_t pattern, int64_t track, int64_t step, double level)
{
	pthread_mutex_lock(&lock);
	Seq *s = seq_of(id);
	seq_check(s, pattern, track, step);
	s->grid[pattern][track][step] = (float)(level < 0 ? 0 : level > 1 ? 1 : level);
	pthread_mutex_unlock(&lock);
}

double cby_sound_seq_level(int64_t id, int64_t pattern, int64_t track, int64_t step)
{
	pthread_mutex_lock(&lock);
	Seq *s = seq_of(id);
	seq_check(s, pattern, track, step);
	double v = s->grid[pattern][track][step];
	pthread_mutex_unlock(&lock);
	return v;
}

void cby_sound_seq_clear(int64_t id, int64_t pattern)
{
	pthread_mutex_lock(&lock);
	Seq *s = seq_of(id);
	if (pattern >= 0 && pattern < SEQ_PATTERNS)
		memset(s->grid[pattern], 0, sizeof s->grid[pattern]);
	pthread_mutex_unlock(&lock);
}

/* the tempo changed as it plays: from the next step on (the steps before
 * stay where they were) */
static void seq_reanchor(Seq *s)
{
	if (!s->playing)
		return;
	double swing = s->swing;
	s->swing = 0;
	s->anchor_at = step_at(s, s->n);
	s->anchor_step = s->n;
	s->swing = swing;
}

void cby_sound_seq_set_tempo(int64_t id, double tempo)
{
	pthread_mutex_lock(&lock);
	Seq *s = seq_of(id);
	seq_reanchor(s);
	s->tempo = tempo < 20 ? 20 : tempo > 400 ? 400 : tempo;
	pthread_mutex_unlock(&lock);
}

void cby_sound_seq_set_steps(int64_t id, int64_t steps, int64_t per_beat)
{
	pthread_mutex_lock(&lock);
	Seq *s = seq_of(id);
	if (steps < 1 || steps > SEQ_STEPS || per_beat < 1 || per_beat > 16) {
		pthread_mutex_unlock(&lock);
		fail("%s", "a pattern is 1 to 64 steps, and a beat 1 to 16 of them");
	}
	seq_reanchor(s);
	s->steps = (int)steps;
	s->per_beat = (int)per_beat;
	if (s->pos >= s->steps) {
		s->pos = 0;
		s->bar++;
	}
	pthread_mutex_unlock(&lock);
}

/* swing as drum machines have it: 50 (percent) straight, 66 a triplet's
 * lilt, 75 as far as it goes */
void cby_sound_seq_set_swing(int64_t id, double percent)
{
	pthread_mutex_lock(&lock);
	Seq *s = seq_of(id);
	double p = percent < 50 ? 50 : percent > 75 ? 75 : percent;
	s->swing = 2 * p / 100 - 1;
	pthread_mutex_unlock(&lock);
}

void cby_sound_seq_set_volume(int64_t id, double v)
{
	pthread_mutex_lock(&lock);
	seq_of(id)->volume = (float)(v < 0 ? 0 : v > 2 ? 2 : v);
	pthread_mutex_unlock(&lock);
}

void cby_sound_seq_set_track(int64_t id, int64_t track, double volume, int muted)
{
	pthread_mutex_lock(&lock);
	Seq *s = seq_of(id);
	seq_check(s, 0, track, 0);
	s->tracks[track].volume = (float)(volume < 0 ? 0 : volume > 2 ? 2 : volume);
	s->tracks[track].muted = muted;
	pthread_mutex_unlock(&lock);
}

/* the order the patterns go in, bar by bar, sent one at a time after a reset */
void cby_sound_seq_order(int64_t id, int64_t pattern)
{
	pthread_mutex_lock(&lock);
	Seq *s = seq_of(id);
	if (pattern < 0)
		s->norder = 0;
	else if (pattern < SEQ_PATTERNS && s->norder < SEQ_ORDER)
		s->order[s->norder++] = (int)pattern;
	pthread_mutex_unlock(&lock);
}

void cby_sound_seq_set_count_in(int64_t id, int64_t beats, int click_on)
{
	pthread_mutex_lock(&lock);
	Seq *s = seq_of(id);
	s->count_in = beats < 0 ? 0 : beats > 16 ? 16 : (int)beats;
	s->click = click_on;
	pthread_mutex_unlock(&lock);
}

static uint64_t quiet_from;    /* (no device: when the first sequencer started, and the frame) */
static double quiet_wall;

static double wall_seconds(void)
{
	struct timespec ts;
	clock_gettime(CLOCK_MONOTONIC, &ts);
	return (double)ts.tv_sec + ts.tv_nsec / 1e9;
}

void cby_sound_seq_play(int64_t id, int64_t from_bar)
{
	pthread_mutex_lock(&lock);
	Seq *s = seq_of(id);
	if (quiet && !quiet_wall) {
		quiet_wall = wall_seconds();
		quiet_from = now;
	}
	s->playing = 1;
	s->n = 0;
	s->anchor_step = 0;
	s->anchor_at = (double)soon();
	s->counting = s->count_in * s->per_beat;
	s->bar = from_bar < 0 ? 0 : (int)from_bar;
	s->pos = 0;
	s->heard_bar = s->heard_pos = s->heard_pattern = -1;
	s->heard_count = s->count_in;
	pthread_mutex_unlock(&lock);
}

void cby_sound_seq_stop(int64_t id)
{
	pthread_mutex_lock(&lock);
	Seq *s = seq_of(id);
	s->playing = 0;
	s->heard_bar = s->heard_pos = s->heard_pattern = -1;
	s->heard_count = 0;
	pthread_mutex_unlock(&lock);
}

static void mix(float *out, uint32_t frames);

/* No device (a test, or a computer with no sound): the mix is caught up
 * with the clock, so a sequencer still goes on as time passes. */
static void catch_up(void)
{
	if (!quiet || !quiet_wall)
		return;
	uint64_t want = quiet_from + (uint64_t)((wall_seconds() - quiet_wall) * RATE);
	float buf[1024 * CHANNELS];
	for (int k = 0; now < want && k < 600; k++) {   /* (13 seconds at most a time) */
		uint64_t n = want - now;
		mix(buf, n < 1024 ? (uint32_t)n : 1024);
	}
}

/* where it's up to: what = 0 playing, 1 the bar, 2 the step, 3 the pattern,
 * 4 the count-in's beats still to come (the last step heard) */
int cby_sound_seq_where(int64_t id, int64_t what)
{
	pthread_mutex_lock(&lock);
	catch_up();
	Seq *s = seq_of(id);
	int v = what == 0 ? s->playing : what == 1 ? s->heard_bar : what == 2 ? s->heard_pos
		  : what == 3 ? s->heard_pattern : s->heard_count;
	pthread_mutex_unlock(&lock);
	return v;
}

/* a drum, hit now (a pad, tapped) */
void cby_sound_play_drum(const char *drum, double volume)
{
	int key = cby_sound_drum_key(drum);
	setup();
	pthread_mutex_lock(&lock);
	drums_ready();
	catch_up();
	drum_strike(&live_box, font, key, (float)(volume < 0 ? 0 : volume > 1 ? 1 : volume));
	pthread_mutex_unlock(&lock);
}

/* ---- the sequencer, put into a WAV file */

static void put_le(FILE *f, uint32_t v, int size)
{
	for (int i = 0; i < size; i++)
		fputc((int)(v >> (8 * i)) & 0xFF, f);
}

/* `bars` bars (from the first, after no count-in), and the last hits
 * ringing out */
void cby_sound_seq_save_wav(int64_t id, const char *path, int64_t bars)
{
	setup();
	Seq *s = malloc(sizeof *s);
	pthread_mutex_lock(&lock);
	drums_ready();
	*s = *seq_of(id);
	tsf *f = font ? tsf_copy(font) : NULL;
	pthread_mutex_unlock(&lock);
	if (f) {
		tsf_set_output(f, TSF_STEREO_INTERLEAVED, RATE, 0);
		f->maxVoiceNum = 0;   /* (a copy has no voices yet: room for them) */
		tsf_set_max_voices(f, 128);
		tsf_channel_set_presetnumber(f, 9, 0, 1);
	}
	DrumBox *b = calloc(1, sizeof *b);
	s->playing = 1;
	s->n = s->anchor_step = 0;
	s->anchor_at = 0;
	s->counting = 0;
	s->bar = s->pos = 0;
	if (bars < 1)
		bars = 1;
	uint64_t end = (uint64_t)ceil(step_at(s, bars * s->steps)), tail = RATE * 3;
	size_t total = (size_t)(end + tail);
	float *pcm = calloc(total * CHANNELS, sizeof *pcm);
	uint64_t at = 0;
	while (at < total) {
		while (s->bar < bars && step_at(s, s->n) <= (double)at)
			seq_step(s, b, f);
		uint64_t part = total - at;
		if (s->bar < bars) {
			uint64_t due = (uint64_t)ceil(step_at(s, s->n));
			if (due - at < part)
				part = due - at;
		}
		if (part > 1024)
			part = 1024;
		if (part == 0)
			part = 1;
		if (f)
			tsf_render_float(f, pcm + at * CHANNELS, (int)part, 1);
		box_render(b, pcm + at * CHANNELS, (uint32_t)part);
		at += part;
		if (s->bar >= bars && at >= end && !box_busy(b) && !(f && tsf_active_voice_count(f) > 0)) {
			total = at;
			break;
		}
	}
	if (f)
		tsf_close(f);
	free(b);
	free(s);
	FILE *o = fopen(path, "wb");
	if (!o) {
		free(pcm);
		fail("can't save '%s': its folder isn't there, or can't be written to", path);
	}
	uint32_t data = (uint32_t)(total * CHANNELS * 2);
	fwrite("RIFF", 1, 4, o);
	put_le(o, 36 + data, 4);
	fwrite("WAVEfmt ", 1, 8, o);
	put_le(o, 16, 4);
	put_le(o, 1, 2);
	put_le(o, CHANNELS, 2);
	put_le(o, RATE, 4);
	put_le(o, RATE * CHANNELS * 2, 4);
	put_le(o, CHANNELS * 2, 2);
	put_le(o, 16, 2);
	fwrite("data", 1, 4, o);
	put_le(o, data, 4);
	for (size_t i = 0; i < total * CHANNELS; i++) {
		float v = pcm[i];
		v = v > 1 ? 1 : v < -1 ? -1 : v;
		put_le(o, (uint32_t)(int32_t)lrintf(v * 32767), 2);
	}
	fclose(o);
	free(pcm);
}
