/* shares.c -- the shares library: folders shared over a network (SMB:
 * Windows', a NAS's, Samba's), reached directly, with no mount: their
 * folders listed, files copied down and up (in pieces, for a program to
 * show how far it's got), made, renamed and removed.
 *
 * It's libsmb2's (Ronnie Sahlberg's, LGPL 2.1), loaded as it's first
 * needed: the system's (libsmb2 on Arch and Debian; on a Mac, which has no
 * package of it, tools/build-libsmb2.sh builds it into /usr/local), or the
 * one a phone's app carries (tools/build-android.sh builds it). Only what's
 * used of its header is copied here, so Cabby builds without it.
 *
 * Each share is a connection of its own, behind a lock: a program may
 * list a folder on its window's thread while a worker copies. */

#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <netdb.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <ctype.h>

void rt_panic(const char *file, int line, int col, const char *fmt, ...);

/* ---- libsmb2's, as its 6.x header has it */

struct smb2_context;
struct smb2dir;
struct smb2fh;

#define SMB2_TYPE_FILE 0x00000000
#define SMB2_TYPE_DIRECTORY 0x00000001

struct smb2_stat_64 {
	uint32_t smb2_type;
	uint32_t smb2_nlink;
	uint64_t smb2_ino;
	uint64_t smb2_size;
	uint64_t smb2_atime;
	uint64_t smb2_atime_nsec;
	uint64_t smb2_mtime;
	uint64_t smb2_mtime_nsec;
	uint64_t smb2_ctime;
	uint64_t smb2_ctime_nsec;
	uint64_t smb2_btime;
	uint64_t smb2_btime_nsec;
};

struct smb2dirent {
	const char *name;
	struct smb2_stat_64 st;
};

struct smb2_url {
	const char *domain;
	const char *user;
	const char *server;
	const char *share;
	const char *path;
};

struct dcerpc_utf16 {
	uint32_t max_count, offset, actual_count;
	void *utf16;
	const char *utf8;
};

struct srvsvc_SHARE_INFO_1 {
	struct dcerpc_utf16 netname;
	uint32_t type;
	struct dcerpc_utf16 remark;
};

struct srvsvc_SHARE_INFO_1_carray {
	uint32_t max_count;
	struct srvsvc_SHARE_INFO_1 *share_info_1;
};

struct srvsvc_NetrShareEnum_rep {
	uint32_t status;
	struct {
		uint32_t Level;
		struct {
			uint32_t Level;
			union {
				struct {
					uint32_t EntriesRead;
					void *Buffer;
				} Level0;
				struct {
					uint32_t EntriesRead;
					struct srvsvc_SHARE_INFO_1_carray *Buffer;
				} Level1;
			};
		} ShareInfo;
	} ses;
	uint32_t total_entries;
	uint32_t resume_handle;
};

typedef void (*smb2_command_cb)(struct smb2_context *, int, void *, void *);

static struct {
	int tried, ok;
	struct smb2_context *(*init_context)(void);
	void (*destroy_context)(struct smb2_context *);
	void (*set_user)(struct smb2_context *, const char *);
	void (*set_password)(struct smb2_context *, const char *);
	void (*set_domain)(struct smb2_context *, const char *);
	void (*set_security_mode)(struct smb2_context *, uint16_t);
	void (*set_timeout)(struct smb2_context *, int);
	int (*connect_share)(struct smb2_context *, const char *, const char *, const char *);
	int (*disconnect_share)(struct smb2_context *);
	const char *(*get_error)(struct smb2_context *);
	struct smb2_url *(*parse_url)(struct smb2_context *, const char *);
	void (*destroy_url)(struct smb2_url *);
	struct smb2dir *(*opendir)(struct smb2_context *, const char *);
	struct smb2dirent *(*readdir)(struct smb2_context *, struct smb2dir *);
	void (*closedir)(struct smb2_context *, struct smb2dir *);
	int (*stat)(struct smb2_context *, const char *, struct smb2_stat_64 *);
	struct smb2fh *(*open)(struct smb2_context *, const char *, int);
	int (*close)(struct smb2_context *, struct smb2fh *);
	int (*pread)(struct smb2_context *, struct smb2fh *, uint8_t *, uint32_t, uint64_t);
	int (*pwrite)(struct smb2_context *, struct smb2fh *, const uint8_t *, uint32_t, uint64_t);
	uint32_t (*max_read)(struct smb2_context *);
	uint32_t (*max_write)(struct smb2_context *);
	int (*mkdir)(struct smb2_context *, const char *);
	int (*rmdir)(struct smb2_context *, const char *);
	int (*unlink)(struct smb2_context *, const char *);
	int (*rename)(struct smb2_context *, const char *, const char *);
	int (*share_enum_async)(struct smb2_context *, int, smb2_command_cb, void *);
	int (*get_fd)(struct smb2_context *);
	int (*which_events)(struct smb2_context *);
	int (*service)(struct smb2_context *, int);
	void (*free_data)(struct smb2_context *, void *);
} lib;

int cby_shares_can_use(void)
{
	if (!lib.tried) {
		lib.tried = 1;
		static const char *const names[] = { "libsmb2.so.6", "libsmb2.so.5", "libsmb2.so.4", "libsmb2.so.1", "libsmb2.so",
						      "libsmb2.6.dylib", "libsmb2.dylib", "/opt/homebrew/lib/libsmb2.dylib",
						      "/usr/local/lib/libsmb2.dylib", NULL };
		void *h = NULL;
		const char *own = getenv("CABBY_LIBSMB2");   /* (one of its own: the tests', say) */
		if (own && *own)
			h = dlopen(own, RTLD_NOW | RTLD_LOCAL);
		for (int i = 0; names[i] && !h; i++)
			h = dlopen(names[i], RTLD_NOW | RTLD_LOCAL);
		if (h) {
#define LOAD(field, name) do { void *p_ = dlsym(h, name); memcpy(&lib.field, &p_, sizeof p_); } while (0)
			LOAD(init_context, "smb2_init_context");
			LOAD(destroy_context, "smb2_destroy_context");
			LOAD(set_user, "smb2_set_user");
			LOAD(set_password, "smb2_set_password");
			LOAD(set_domain, "smb2_set_domain");
			LOAD(set_security_mode, "smb2_set_security_mode");
			LOAD(set_timeout, "smb2_set_timeout");
			LOAD(connect_share, "smb2_connect_share");
			LOAD(disconnect_share, "smb2_disconnect_share");
			LOAD(get_error, "smb2_get_error");
			LOAD(parse_url, "smb2_parse_url");
			LOAD(destroy_url, "smb2_destroy_url");
			LOAD(opendir, "smb2_opendir");
			LOAD(readdir, "smb2_readdir");
			LOAD(closedir, "smb2_closedir");
			LOAD(stat, "smb2_stat");
			LOAD(open, "smb2_open");
			LOAD(close, "smb2_close");
			LOAD(pread, "smb2_pread");
			LOAD(pwrite, "smb2_pwrite");
			LOAD(max_read, "smb2_get_max_read_size");
			LOAD(max_write, "smb2_get_max_write_size");
			LOAD(mkdir, "smb2_mkdir");
			LOAD(rmdir, "smb2_rmdir");
			LOAD(unlink, "smb2_unlink");
			LOAD(rename, "smb2_rename");
			LOAD(share_enum_async, "smb2_share_enum_async");
			LOAD(get_fd, "smb2_get_fd");
			LOAD(which_events, "smb2_which_events");
			LOAD(service, "smb2_service");
			LOAD(free_data, "smb2_free_data");
#undef LOAD
			lib.ok = lib.init_context && lib.destroy_context && lib.set_user && lib.set_password &&
				 lib.set_domain && lib.connect_share && lib.disconnect_share && lib.get_error && lib.parse_url &&
				 lib.destroy_url && lib.opendir && lib.readdir && lib.closedir && lib.stat && lib.open &&
				 lib.close && lib.pread && lib.pwrite && lib.max_read && lib.max_write && lib.mkdir &&
				 lib.rmdir && lib.unlink && lib.rename;
		}
	}
	return lib.ok;
}

static void need_lib(void)
{
	if (!cby_shares_can_use())
		rt_panic(NULL, 0, 0, "the shares library needs libsmb2: install the 'libsmb2' package (Arch; "
				     "libsmb2-6 or libsmb2-4 on Debian; on a Mac, Cabby's tools/build-libsmb2.sh builds it) "
				     "and try again (shares.can_use says first)");
}

/* ---- text given back: the archives library's way (a length, then the text) */

static char **said;
static int nsaid, capsaid;

static void say_clear(void)
{
	for (int i = 0; i < nsaid; i++)
		free(said[i]);
	nsaid = 0;
}

static void say(const char *s)
{
	if (nsaid == capsaid) {
		capsaid = capsaid ? capsaid * 2 : 64;
		said = realloc(said, sizeof *said * (size_t)capsaid);
	}
	said[nsaid++] = strdup(s ? s : "");
}

int64_t cby_shares_said(void) { return nsaid; }
int64_t cby_shares_said_length(int64_t i) { return i >= 0 && i < nsaid ? (int64_t)strlen(said[i]) : 0; }
void cby_shares_said_take(int64_t i, char *dst)
{
	if (i >= 0 && i < nsaid)
		memcpy(dst, said[i], strlen(said[i]));
}

/* ---- shares, connected */

typedef struct {
	struct smb2_context *ctx;
	char *root;            /* "smb://server/share", as it's said */
	char *base;            /* the folder within the share it was opened at ("": the top) */
	pthread_mutex_t lock;
	int open;
	/* (what it was connected with: to connect again, when the connection's
	 * gone, as a phone's app finds after it's been behind another) */
	char *server, *name, *user, *password, *domain;
} Share;

static Share **shares;
static int nshares;
static char problem[1024];

static Share *share(int64_t id)
{
	if (id < 1 || id > nshares || !shares[id - 1])
		rt_panic(NULL, 0, 0, "that share has been closed");
	return shares[id - 1];
}

static void said_problem(Share *s, const char *what)
{
	snprintf(problem, sizeof problem, "%s: %s", what, s && s->ctx ? lib.get_error(s->ctx) : "not connected");
}

static struct smb2_context *new_context(const char *user, const char *password, const char *domain);
static const char *reachable(const char *server, char *buf, size_t room);

/* whether a failure may be the connection gone, not the server's answer.
 * The server's answers name a status ("STATUS_OBJECT_NAME_NOT_FOUND"); a
 * connection gone doesn't ("Read from socket failed"), and comes as -1,
 * as permission refused would (r: libsmb2's -errno; 1 for a call that
 * gives no number, as open's NULL) */
static int maybe_lost(Share *s, int r)
{
	if (r >= 0)
		return 0;
	const char *said = s->ctx ? lib.get_error(s->ctx) : NULL;
	return !said || !strstr(said, "STATUS_");
}

/* connected again, as it was (its lock held): 1 if it is. Its old
 * connection, gone, let go of. (A phone's app behind another for a while,
 * the server ended the connection, or the phone did: listing a folder
 * then said there was no such folder.) */
static int connect_again(Share *s)
{
	if (!s->server || !s->name)
		return 0;
	struct smb2_context *ctx = new_context(s->user, s->password, s->domain);
	if (!ctx)
		return 0;
	char found[300];
	const char *server = reachable(s->server, found, sizeof found);
	if (lib.connect_share(ctx, server, s->name, s->user && *s->user ? s->user : NULL) < 0) {
		snprintf(problem, sizeof problem, "lost the connection to %s, and couldn't connect again: %s", s->root, lib.get_error(ctx));
		lib.destroy_context(ctx);
		return 0;
	}
	if (s->ctx)
		lib.destroy_context(s->ctx);
	s->ctx = ctx;
	return 1;
}

/* a path within the share: Base, then Path, its slashes as SMB's ("a/b"), no leading one */
static char *within(Share *s, const char *path)
{
	size_t n = strlen(s->base) + strlen(path) + 2;
	char *out = malloc(n);
	snprintf(out, n, "%s%s%s", s->base, *s->base && *path ? "/" : "", path);
	/* (no slash at the start, or doubled, or at the end) */
	char *w = out;
	for (char *r = out; *r; r++) {
		if (*r == '\\')
			*r = '/';
		if (*r == '/' && (w == out || w[-1] == '/'))
			continue;
		*w++ = *r;
	}
	while (w > out && w[-1] == '/')
		w--;
	*w = 0;
	return out;
}

/* ---- a server's name, found on the network itself: a phone (and a
 * computer with no Samba of its own) can't look up a NAS's own name, as
 * Windows does by NetBIOS and a Mac by mDNS (nas, or nas.local). So, when
 * the name isn't one the system knows: asked of the network both ways, its
 * address the answer. */

/* (one question sent, one answer waited for: the reply, or 0 bytes) */
static int ask_udp(const unsigned char *q, size_t qn, const char *to, int port, int broadcast,
		   unsigned char *reply, size_t room, int wait_ms)
{
	int fd = socket(AF_INET, SOCK_DGRAM, 0);
	if (fd < 0)
		return 0;
	int one = 1;
	if (broadcast)
		setsockopt(fd, SOL_SOCKET, SO_BROADCAST, &one, sizeof one);
	struct sockaddr_in a = { 0 };
	a.sin_family = AF_INET;
	a.sin_port = htons((uint16_t)port);
	inet_pton(AF_INET, to, &a.sin_addr);
	int got = 0;
	if (sendto(fd, q, qn, 0, (struct sockaddr *)&a, sizeof a) == (ssize_t)qn) {
		struct pollfd p = { .fd = fd, .events = POLLIN };
		if (poll(&p, 1, wait_ms) > 0) {
			ssize_t n = recv(fd, reply, room, 0);
			got = n > 0 ? (int)n : 0;
		}
	}
	close(fd);
	return got;
}

/* NetBIOS (Samba's nmbd, Windows): a name query, broadcast */
static int netbios_lookup(const char *name, char *ip, size_t room)
{
	size_t n = strlen(name);
	if (n == 0 || n > 15 || strchr(name, '.'))
		return 0;
	unsigned char q[50] = { 0 };
	unsigned id = (unsigned)time(NULL) & 0xffff;
	q[0] = (unsigned char)(id >> 8), q[1] = (unsigned char)id;
	q[2] = 0x01, q[3] = 0x10;              /* (recursion wanted, broadcast) */
	q[5] = 1;                              /* (one question) */
	q[12] = 0x20;
	unsigned char padded[16];
	for (int i = 0; i < 15; i++)
		padded[i] = (unsigned char)(i < (int)n ? toupper((unsigned char)name[i]) : ' ');
	padded[15] = 0x20;                     /* (a file server) */
	for (int i = 0; i < 16; i++) {
		q[13 + i * 2] = (unsigned char)('A' + (padded[i] >> 4));
		q[14 + i * 2] = (unsigned char)('A' + (padded[i] & 0x0f));
	}
	q[45] = 0;
	q[46] = 0x00, q[47] = 0x20;            /* (NB) */
	q[48] = 0x00, q[49] = 0x01;            /* (IN) */
	unsigned char r[600];
	int got = ask_udp(q, sizeof q, "255.255.255.255", 137, 1, r, sizeof r, 1500);
	/* header, the name (34), type, class, ttl, length, flags, then its address */
	if (got < 62 || r[0] != q[0] || r[1] != q[1] || (r[7] == 0))
		return 0;
	snprintf(ip, room, "%u.%u.%u.%u", r[58], r[59], r[60], r[61]);
	return 1;
}

/* (a DNS name in a reply, skipped: its labels, or a pointer to them) */
static int skip_dns_name(const unsigned char *r, int n, int at)
{
	while (at < n) {
		if (r[at] == 0)
			return at + 1;
		if ((r[at] & 0xc0) == 0xc0)
			return at + 2;
		at += r[at] + 1;
	}
	return n;
}

/* mDNS (a Mac, Avahi on Linux, most NASes): NAME.local's address, the
 * answer asked for straight back (not multicast) */
static int mdns_lookup(const char *name, char *ip, size_t room)
{
	char host[256];
	snprintf(host, sizeof host, "%s", name);
	size_t hn = strlen(host);
	if (hn > 6 && !strcasecmp(host + hn - 6, ".local"))
		host[hn - 6] = 0;
	if (!*host || strchr(host, '.'))
		return 0;
	unsigned char q[300] = { 0 };
	size_t at = 12;
	q[5] = 1;
	size_t l = strlen(host);
	q[at++] = (unsigned char)l;
	memcpy(q + at, host, l), at += l;
	q[at++] = 5;
	memcpy(q + at, "local", 5), at += 5;
	q[at++] = 0;
	q[at++] = 0x00, q[at++] = 0x01;        /* (A) */
	q[at++] = 0x80, q[at++] = 0x01;        /* (IN, answer me straight back) */
	unsigned char r[1500];
	int got = ask_udp(q, at, "224.0.0.251", 5353, 0, r, sizeof r, 1500);
	if (got < 12)
		return 0;
	int qd = (r[4] << 8) | r[5], an = (r[6] << 8) | r[7];
	int p = 12;
	for (int i = 0; i < qd; i++)
		p = skip_dns_name(r, got, p) + 4;
	for (int i = 0; i < an && p < got; i++) {
		p = skip_dns_name(r, got, p);
		if (p + 10 > got)
			return 0;
		int type = (r[p] << 8) | r[p + 1];
		int len = (r[p + 8] << 8) | r[p + 9];
		p += 10;
		if (type == 1 && len == 4 && p + 4 <= got) {
			snprintf(ip, room, "%u.%u.%u.%u", r[p], r[p + 1], r[p + 2], r[p + 3]);
			return 1;
		}
		p += len;
	}
	return 0;
}

/* a server's name as it can be reached: itself, if the system knows it;
 * else its address, found on the network (NetBIOS, then mDNS); else
 * itself (and the connection says it can't find it) */
static const char *reachable(const char *server, char *buf, size_t room)
{
	if (!server || !*server)
		return server;
	const char *only = server;
	struct addrinfo hints = { 0 }, *res = NULL;
	hints.ai_socktype = SOCK_STREAM;
	if (getaddrinfo(only, "445", &hints, &res) == 0) {
		freeaddrinfo(res);
		return server;
	}
	char name[256];
	snprintf(name, sizeof name, "%s", only);
	char *colon = strchr(name, ':');   /* (a port: not the name's) */
	if (colon)
		*colon = 0;
	char ip[64];
	if (netbios_lookup(name, ip, sizeof ip) || mdns_lookup(name, ip, sizeof ip)) {
		snprintf(buf, room, "%s%s", ip, colon ? strchr(server, ':') : "");
		return buf;
	}
	return server;
}

static struct smb2_context *new_context(const char *user, const char *password, const char *domain)
{
	struct smb2_context *ctx = lib.init_context();
	if (!ctx)
		return NULL;
	if (lib.set_security_mode)
		lib.set_security_mode(ctx, 0x0001);   /* (signing allowed, as Windows' and Samba's want) */
	if (lib.set_timeout)
		lib.set_timeout(ctx, 20);
	if (user && *user)
		lib.set_user(ctx, user);
	if (password && *password)
		lib.set_password(ctx, password);
	if (domain && *domain)
		lib.set_domain(ctx, domain);
	return ctx;
}

/* why a connection to a server failed, said plainly: what libsmb2 said,
 * the common ones put in words (and its own words after, in parentheses);
 * what it ends with that isn't a character (a newline) left off */
static void connect_problem(const char *to, const char *lib_said)
{
	char raw[400];
	snprintf(raw, sizeof raw, "%s", lib_said ? lib_said : "");
	size_t n = strlen(raw);
	while (n > 0 && ((unsigned char)raw[n - 1] < ' ' || raw[n - 1] == ' '))
		raw[--n] = 0;
	const char *why = NULL;
	if (strstr(raw, "failed with 111") || strstr(raw, "refused"))
		why = "nothing answered there: is the server's file sharing (SMB) turned on, and the address right?";
	else if (strstr(raw, "failed with 110") || strstr(raw, "imed out") || strstr(raw, "imeout"))
		why = "no answer: is the server on, and on this network?";
	else if (strstr(raw, "failed with 113") || strstr(raw, "failed with 101") || strstr(raw, "unreachable"))
		why = "it can't be reached from this network (is this on Wi-Fi at home?)";
	else if (strstr(raw, "LOGON_FAILURE") || strstr(raw, "WRONG_PASSWORD"))
		why = "the name or password didn't work";
	else if (strstr(raw, "ACCESS_DENIED"))
		why = "that name isn't let in to it";
	else if (strstr(raw, "BAD_NETWORK_NAME"))
		why = "the server has no share by that name (the part after its address)";
	else if (strstr(raw, "ACCOUNT_DISABLED") || strstr(raw, "ACCOUNT_LOCKED"))
		why = "that account is turned off or locked on the server";
	else if (strstr(raw, "NOT_SUPPORTED") || strstr(raw, "negotiate") || strstr(raw, "Negotiate"))
		why = "the server and this disagree on how to talk (its SMB settings)";
	if (why)
		snprintf(problem, sizeof problem, "couldn't connect to %s: %s (%s)", to, why, raw);
	else
		snprintf(problem, sizeof problem, "couldn't connect to %s: %s", to, raw);
}

/* "smb://[domain;][user@]server[:port]/share[/folder]": a share connected
 * (its id), or 0 (shares_problem says why) */
int64_t cby_shares_connect(const char *address, const char *user, const char *password)
{
	need_lib();
	problem[0] = 0;
	struct smb2_context *ctx = new_context(NULL, password, NULL);
	if (!ctx) {
		snprintf(problem, sizeof problem, "couldn't start a connection");
		return 0;
	}
	struct smb2_url *url = lib.parse_url(ctx, address);
	if (!url || !url->server || !url->share || !*url->share) {
		snprintf(problem, sizeof problem, "'%s' isn't a share's address: smb://server/share", address);
		if (url)
			lib.destroy_url(url);
		lib.destroy_context(ctx);
		return 0;
	}
	const char *who = user && *user ? user : url->user;
	if (who && *who)
		lib.set_user(ctx, who);
	if (url->domain && *url->domain)
		lib.set_domain(ctx, url->domain);
	char found[300];
	const char *server = reachable(url->server, found, sizeof found);
	if (lib.connect_share(ctx, server, url->share, who && *who ? who : NULL) < 0) {
		connect_problem(address, lib.get_error(ctx));
		lib.destroy_url(url);
		lib.destroy_context(ctx);
		return 0;
	}
	Share *s = calloc(1, sizeof *s);
	s->ctx = ctx;
	s->server = strdup(url->server);
	s->name = strdup(url->share);
	s->user = who && *who ? strdup(who) : NULL;
	s->password = password && *password ? strdup(password) : NULL;
	s->domain = url->domain && *url->domain ? strdup(url->domain) : NULL;
	size_t n = strlen(url->server) + strlen(url->share) + 8;
	s->root = malloc(n);
	snprintf(s->root, n, "smb://%s/%s", url->server, url->share);
	s->base = strdup("");
	char *b = within(s, url->path ? url->path : "");
	free(s->base);
	s->base = b;
	pthread_mutex_init(&s->lock, NULL);
	s->open = 1;
	lib.destroy_url(url);
	shares = realloc(shares, sizeof *shares * (size_t)(nshares + 1));
	shares[nshares++] = s;
	return nshares;
}

/* the address a server's name reaches (shares.address): itself, if the
 * system knows it; else found on the network; "" if it can't be found */
int64_t cby_shares_address(const char *server)
{
	char found[300];
	const char *r = reachable(server, found, sizeof found);
	say_clear();
	struct addrinfo hints = { 0 }, *res = NULL;
	hints.ai_socktype = SOCK_STREAM;
	if (r == server && getaddrinfo(server, "445", &hints, &res) != 0) {
		say("");
		return 1;
	}
	if (res)
		freeaddrinfo(res);
	say(r);
	return 1;
}

int64_t cby_shares_problem(void)
{
	say_clear();
	say(problem);
	return 1;
}

void cby_shares_close(int64_t id)
{
	if (id < 1 || id > nshares || !shares[id - 1])
		return;
	Share *s = shares[id - 1];
	pthread_mutex_lock(&s->lock);
	if (s->open) {
		lib.disconnect_share(s->ctx);
		lib.destroy_context(s->ctx);
		s->open = 0;
	}
	pthread_mutex_unlock(&s->lock);
	free(s->root);
	free(s->base);
	free(s->server);
	free(s->name);
	free(s->user);
	if (s->password) {
		memset(s->password, 0, strlen(s->password));
		free(s->password);
	}
	free(s->domain);
	pthread_mutex_destroy(&s->lock);
	free(s);
	shares[id - 1] = NULL;
}

/* a folder's entries: said as name, then "d" or "f", size, modified (seconds), each */
int64_t cby_shares_list(int64_t id, const char *folder)
{
	Share *s = share(id);
	say_clear();
	char *p = within(s, folder);
	pthread_mutex_lock(&s->lock);
	/* (asked first whether it's a folder: libsmb2's opendir gives back
	 * what it freed, for one that isn't there) */
	struct smb2_stat_64 st;
	struct smb2dir *d = NULL;
	int r = *p ? lib.stat(s->ctx, p, &st) : 0;
	int again = 0;
	if (maybe_lost(s, r)) {
		/* (the connection gone: connected again, and asked again) */
		again = connect_again(s);
		if (again)
			r = lib.stat(s->ctx, p, &st);
	}
	if (r == 0 && (*p == 0 || st.smb2_type == SMB2_TYPE_DIRECTORY)) {
		d = lib.opendir(s->ctx, p);
		if (!d && !again && maybe_lost(s, -1) && connect_again(s))
			d = lib.opendir(s->ctx, p);
	}
	if (!d) {
		if (r == -ENOENT || r == -ENOTDIR || (r == 0 && *p && st.smb2_type != SMB2_TYPE_DIRECTORY))
			snprintf(problem, sizeof problem, "there's no folder '%s' in %s", folder, s->root);
		else if (r < 0 && !again && strstr(problem, "lost the connection"))
			;   /* (said: lost, and not connected again) */
		else
			said_problem(s, "couldn't open the folder");
		pthread_mutex_unlock(&s->lock);
		free(p);
		return -1;
	}
	struct smb2dirent *e;
	char num[64];
	while ((e = lib.readdir(s->ctx, d))) {
		if (!strcmp(e->name, ".") || !strcmp(e->name, ".."))
			continue;
		say(e->name);
		say(e->st.smb2_type == SMB2_TYPE_DIRECTORY ? "d" : "f");
		snprintf(num, sizeof num, "%llu", (unsigned long long)e->st.smb2_size);
		say(num);
		snprintf(num, sizeof num, "%llu", (unsigned long long)e->st.smb2_mtime);
		say(num);
	}
	lib.closedir(s->ctx, d);
	pthread_mutex_unlock(&s->lock);
	free(p);
	return nsaid / 4;
}

/* what's there: 0 nothing, 1 a file, 2 a folder; its size and time with it */
static int64_t last_size, last_time;

int cby_shares_kind(int64_t id, const char *path)
{
	Share *s = share(id);
	char *p = within(s, path);
	struct smb2_stat_64 st;
	pthread_mutex_lock(&s->lock);
	int r = lib.stat(s->ctx, p, &st);
	if (maybe_lost(s, r) && connect_again(s))
		r = lib.stat(s->ctx, p, &st);
	pthread_mutex_unlock(&s->lock);
	free(p);
	if (r < 0)
		return 0;
	last_size = (int64_t)st.smb2_size;
	last_time = (int64_t)st.smb2_mtime;
	return st.smb2_type == SMB2_TYPE_DIRECTORY ? 2 : 1;
}

int64_t cby_shares_last_size(void) { return last_size; }
int64_t cby_shares_last_time(void) { return last_time; }

static int done(Share *s, int r, const char *what)
{
	if (r < 0)
		said_problem(s, what);
	pthread_mutex_unlock(&s->lock);
	return r >= 0;
}

int cby_shares_make_folder(int64_t id, const char *path)
{
	Share *s = share(id);
	char *p = within(s, path);
	pthread_mutex_lock(&s->lock);
	int r = lib.mkdir(s->ctx, p);
	if (maybe_lost(s, r) && connect_again(s))
		r = lib.mkdir(s->ctx, p);
	int ok = done(s, r, "couldn't make the folder");
	free(p);
	return ok;
}

int cby_shares_remove(int64_t id, const char *path, int folder)
{
	Share *s = share(id);
	char *p = within(s, path);
	pthread_mutex_lock(&s->lock);
	int r = folder ? lib.rmdir(s->ctx, p) : lib.unlink(s->ctx, p);
	if (maybe_lost(s, r) && connect_again(s))
		r = folder ? lib.rmdir(s->ctx, p) : lib.unlink(s->ctx, p);
	int ok = done(s, r, "couldn't remove it");
	free(p);
	return ok;
}

int cby_shares_rename(int64_t id, const char *from, const char *to)
{
	Share *s = share(id);
	char *a = within(s, from), *b = within(s, to);
	pthread_mutex_lock(&s->lock);
	int r = lib.rename(s->ctx, a, b);
	if (maybe_lost(s, r) && connect_again(s))
		r = lib.rename(s->ctx, a, b);
	int ok = done(s, r, "couldn't rename it");
	free(a);
	free(b);
	return ok;
}

/* Count bytes of the share's From, from Offset, into the computer's To
 * (made at Offset 0; written at Offset after): how many came (0 at its
 * end), or -1 (shares_problem says why). A program copies a big file a
 * piece at a time, saying how far it's got. */
int64_t cby_shares_download(int64_t id, const char *from, const char *to, int64_t offset, int64_t count)
{
	Share *s = share(id);
	char *p = within(s, from);
	FILE *out = fopen(to, offset == 0 ? "wb" : "r+b");
	if (!out) {
		snprintf(problem, sizeof problem, "couldn't write '%s'", to);
		free(p);
		return -1;
	}
	if (offset > 0 && fseeko(out, offset, SEEK_SET) != 0) {
		fclose(out);
		free(p);
		snprintf(problem, sizeof problem, "couldn't write '%s' there", to);
		return -1;
	}
	pthread_mutex_lock(&s->lock);
	struct smb2fh *fh = lib.open(s->ctx, p, O_RDONLY);
	if (!fh && maybe_lost(s, -1) && connect_again(s))
		fh = lib.open(s->ctx, p, O_RDONLY);
	free(p);
	if (!fh) {
		said_problem(s, "couldn't open the file");
		pthread_mutex_unlock(&s->lock);
		fclose(out);
		return -1;
	}
	uint32_t piece = lib.max_read(s->ctx);
	if (piece == 0 || piece > 1024 * 1024)
		piece = 1024 * 1024;
	uint8_t *buf = malloc(piece);
	int64_t got = 0;
	while (count <= 0 || got < count) {
		uint32_t want = piece;
		if (count > 0 && (int64_t)want > count - got)
			want = (uint32_t)(count - got);
		int n = lib.pread(s->ctx, fh, buf, want, (uint64_t)(offset + got));
		if (n < 0) {
			said_problem(s, "couldn't read the file");
			got = -1;
			break;
		}
		if (n == 0)
			break;
		if (fwrite(buf, 1, (size_t)n, out) != (size_t)n) {
			snprintf(problem, sizeof problem, "couldn't write '%s': is the disk full?", to);
			got = -1;
			break;
		}
		got += n;
	}
	lib.close(s->ctx, fh);
	pthread_mutex_unlock(&s->lock);
	free(buf);
	if (fclose(out) != 0 && got >= 0) {
		snprintf(problem, sizeof problem, "couldn't write '%s'", to);
		got = -1;
	}
	return got;
}

/* the computer's From, Count bytes from Offset, into the share's To (made
 * at Offset 0): how many went, or -1 */
int64_t cby_shares_upload(int64_t id, const char *from, const char *to, int64_t offset, int64_t count)
{
	Share *s = share(id);
	FILE *in = fopen(from, "rb");
	if (!in) {
		snprintf(problem, sizeof problem, "couldn't read '%s'", from);
		return -1;
	}
	if (offset > 0 && fseeko(in, offset, SEEK_SET) != 0) {
		fclose(in);
		snprintf(problem, sizeof problem, "couldn't read '%s' there", from);
		return -1;
	}
	char *p = within(s, to);
	pthread_mutex_lock(&s->lock);
	int how = offset == 0 ? (O_WRONLY | O_CREAT | O_TRUNC) : O_WRONLY;
	struct smb2fh *fh = lib.open(s->ctx, p, how);
	if (!fh && maybe_lost(s, -1) && connect_again(s))
		fh = lib.open(s->ctx, p, how);
	free(p);
	if (!fh) {
		said_problem(s, "couldn't make the file");
		pthread_mutex_unlock(&s->lock);
		fclose(in);
		return -1;
	}
	uint32_t piece = lib.max_write(s->ctx);
	if (piece == 0 || piece > 1024 * 1024)
		piece = 1024 * 1024;
	uint8_t *buf = malloc(piece);
	int64_t sent = 0;
	while (count <= 0 || sent < count) {
		size_t want = piece;
		if (count > 0 && (int64_t)want > count - sent)
			want = (size_t)(count - sent);
		size_t n = fread(buf, 1, want, in);
		if (n == 0)
			break;
		size_t off = 0;
		while (off < n) {
			int w = lib.pwrite(s->ctx, fh, buf + off, (uint32_t)(n - off), (uint64_t)(offset + sent + (int64_t)off));
			if (w <= 0) {
				said_problem(s, "couldn't write the file");
				sent = -1;
				break;
			}
			off += (size_t)w;
		}
		if (sent < 0)
			break;
		sent += (int64_t)n;
	}
	lib.close(s->ctx, fh);
	pthread_mutex_unlock(&s->lock);
	free(buf);
	fclose(in);
	return sent;
}

/* ---- the shares a server has (its disks: not its printers, or IPC$),
 * asked of its IPC$ */

static int enum_done, enum_status;

static void enumerated(struct smb2_context *ctx, int status, void *data, void *mine)
{
	(void)mine;
	enum_status = status;
	if (status == 0 && data) {
		struct srvsvc_NetrShareEnum_rep *rep = data;
		uint32_t n = rep->ses.ShareInfo.Level1.EntriesRead;
		for (uint32_t i = 0; i < n && rep->ses.ShareInfo.Level1.Buffer; i++) {
			struct srvsvc_SHARE_INFO_1 *si = &rep->ses.ShareInfo.Level1.Buffer->share_info_1[i];
			const char *name = si->netname.utf8;
			/* (disks only: type 0, and not hidden ones ending in $) */
			if (name && (si->type & 3) == 0 && name[strlen(name) - 1] != '$')
				say(name);
		}
		lib.free_data(ctx, rep);
	}
	enum_done = 1;
}

int64_t cby_shares_on_server(const char *server, const char *user, const char *password)
{
	need_lib();
	say_clear();
	problem[0] = 0;
	if (!lib.share_enum_async || !lib.get_fd || !lib.which_events || !lib.service || !lib.free_data) {
		snprintf(problem, sizeof problem, "this libsmb2 can't list a server's shares");
		return -1;
	}
	struct smb2_context *ctx = new_context(user, password, NULL);
	const char *host = server;
	if (!strncmp(host, "smb://", 6))
		host += 6;
	char h[512];
	snprintf(h, sizeof h, "%s", host);
	char *slash = strchr(h, '/');
	if (slash)
		*slash = 0;
	char *at = strchr(h, '@');   /* (user@server: the user) */
	const char *only = at ? at + 1 : h;
	if (at) {
		*at = 0;
		lib.set_user(ctx, h);
	}
	char found[300];
	const char *reach = reachable(only, found, sizeof found);
	if (lib.connect_share(ctx, reach, "IPC$", at ? h : (user && *user ? user : NULL)) < 0) {
		connect_problem(only, lib.get_error(ctx));
		lib.destroy_context(ctx);
		return -1;
	}
	enum_done = 0;
	enum_status = 0;
	if (lib.share_enum_async(ctx, 1, enumerated, NULL) != 0) {
		snprintf(problem, sizeof problem, "couldn't ask %s for its shares: %s", only, lib.get_error(ctx));
		lib.disconnect_share(ctx);
		lib.destroy_context(ctx);
		return -1;
	}
	for (int waited = 0; !enum_done && waited < 200; waited++) {
		struct pollfd pfd = { .fd = lib.get_fd(ctx), .events = (short)lib.which_events(ctx) };
		if (poll(&pfd, 1, 100) < 0)
			break;
		if (pfd.revents && lib.service(ctx, pfd.revents) < 0)
			break;
	}
	int64_t n = enum_done && enum_status == 0 ? nsaid : -1;
	if (n < 0)
		snprintf(problem, sizeof problem, "%s didn't say what it shares: %s", only, lib.get_error(ctx));
	lib.disconnect_share(ctx);
	lib.destroy_context(ctx);
	return n;
}
