/* ssh.c -- the ssh library: other computers reached over SSH. Commands
 * run there, and their files copied, listed, made and removed (SFTP).
 *
 * It's libssh's (LGPL 2.1), loaded as it's first needed: the system's
 * (libssh on Arch, libssh-4 on Debian, Homebrew's libssh on a Mac). Only
 * what's used of its header is copied here, so Cabby builds without it.
 *
 * Kept safe, as OpenSSH keeps it, with nothing to turn it off:
 *  - the server's key is checked against ~/.ssh/known_hosts (OpenSSH's
 *    own, so a host trusted by ssh is trusted here, and the other way);
 *  - a key that has changed is refused: the connection closed, and why
 *    said (someone in between, or a server reinstalled);
 *  - a host not known yet isn't logged in to until the program trusts it
 *    (ssh.connection's trust_host, after showing its fingerprint);
 *  - a password is given to libssh and not kept; keys are libssh's to
 *    read (the agent's first, then ~/.ssh's), never Cabby's.
 *
 * Each connection is behind a lock of its own, and what's said back is
 * the thread's own, so a worker can copy while a window lists. */

#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>

void rt_panic(const char *file, int line, int col, const char *fmt, ...);

/* ---- libssh's, as its 0.10 headers have them */

typedef struct ssh_session_struct *ssh_session;
typedef struct ssh_channel_struct *ssh_channel;
typedef struct ssh_key_struct *ssh_key;
typedef struct sftp_session_struct *sftp_session;
typedef struct sftp_file_struct *sftp_file;
typedef struct sftp_dir_struct *sftp_dir;
typedef struct ssh_string_struct *ssh_string;

struct sftp_attributes_struct {
	char *name;
	char *longname;
	uint32_t flags;
	uint8_t type;
	uint64_t size;
	uint32_t uid;
	uint32_t gid;
	char *owner;
	char *group;
	uint32_t permissions;
	uint64_t atime64;
	uint32_t atime;
	uint32_t atime_nseconds;
	uint64_t createtime;
	uint32_t createtime_nseconds;
	uint64_t mtime64;
	uint32_t mtime;
	uint32_t mtime_nseconds;
	ssh_string acl;
	uint32_t extended_count;
	ssh_string extended_type;
	ssh_string extended_data;
};
typedef struct sftp_attributes_struct *sftp_attributes;

enum {
	SSH_OPTIONS_HOST = 0,
	SSH_OPTIONS_PORT = 1,
	SSH_OPTIONS_USER = 4,
	SSH_OPTIONS_SSH_DIR = 5,
	SSH_OPTIONS_ADD_IDENTITY = 7,
	SSH_OPTIONS_KNOWNHOSTS = 8,
	SSH_OPTIONS_TIMEOUT = 9,
	SSH_OPTIONS_LOG_VERBOSITY = 13,
	SSH_OPTIONS_PROCESS_CONFIG = 38,
};
enum {
	SSH_KNOWN_HOSTS_ERROR = -2,
	SSH_KNOWN_HOSTS_NOT_FOUND = -1,
	SSH_KNOWN_HOSTS_UNKNOWN = 0,
	SSH_KNOWN_HOSTS_OK = 1,
	SSH_KNOWN_HOSTS_CHANGED = 2,
	SSH_KNOWN_HOSTS_OTHER = 3,
};
enum { SSH_AUTH_SUCCESS = 0, SSH_AUTH_DENIED = 1, SSH_AUTH_PARTIAL = 2, SSH_AUTH_AGAIN = 4, SSH_AUTH_ERROR = -1 };
#define SSH_AUTH_METHOD_PASSWORD 0x0002u
#define SSH_AUTH_METHOD_PUBLICKEY 0x0004u
#define SSH_AUTH_METHOD_INTERACTIVE 0x0010u
#define SSH_OK 0
#define SSH_PUBLICKEY_HASH_SHA256 2
#define SSH_FILEXFER_TYPE_REGULAR 1
#define SSH_FILEXFER_TYPE_DIRECTORY 2
#define SSH_FILEXFER_TYPE_SYMLINK 3
#define SSH_FX_NO_SUCH_FILE 2
#define SSH_FX_PERMISSION_DENIED 3
#define SSH_FX_NO_SUCH_PATH 10
#define SSH_FX_FILE_ALREADY_EXISTS 11

static struct {
	int tried, ok;
	ssh_session (*new_session)(void);
	void (*free_session)(ssh_session);
	int (*options_set)(ssh_session, int, const void *);
	int (*connect)(ssh_session);
	void (*disconnect)(ssh_session);
	const char *(*get_error)(void *);
	int (*is_known_server)(ssh_session);
	int (*update_known_hosts)(ssh_session);
	int (*get_server_publickey)(ssh_session, ssh_key *);
	int (*get_publickey_hash)(ssh_key, int, unsigned char **, size_t *);
	char *(*get_fingerprint_hash)(int, unsigned char *, size_t);
	void (*clean_pubkey_hash)(unsigned char **);
	void (*string_free_char)(char *);
	void (*key_free)(ssh_key);
	int (*key_type)(ssh_key);
	const char *(*key_type_to_char)(int);
	int (*userauth_none)(ssh_session, const char *);
	int (*userauth_list)(ssh_session, const char *);
	int (*userauth_publickey_auto)(ssh_session, const char *, const char *);
	int (*userauth_password)(ssh_session, const char *, const char *);
	ssh_channel (*channel_new)(ssh_session);
	int (*channel_open_session)(ssh_channel);
	int (*channel_request_exec)(ssh_channel, const char *);
	int (*channel_read_timeout)(ssh_channel, void *, uint32_t, int, int);
	int (*channel_write)(ssh_channel, const void *, uint32_t);
	int (*channel_send_eof)(ssh_channel);
	int (*channel_is_eof)(ssh_channel);
	int (*channel_get_exit_status)(ssh_channel);
	int (*channel_close)(ssh_channel);
	void (*channel_free)(ssh_channel);
	sftp_session (*sftp_new)(ssh_session);
	int (*sftp_init)(sftp_session);
	void (*sftp_free)(sftp_session);
	int (*sftp_get_error)(sftp_session);
	sftp_file (*sftp_open)(sftp_session, const char *, int, mode_t);
	int (*sftp_close)(sftp_file);
	ssize_t (*sftp_read)(sftp_file, void *, size_t);
	ssize_t (*sftp_write)(sftp_file, const void *, size_t);
	int (*sftp_seek64)(sftp_file, uint64_t);
	sftp_dir (*sftp_opendir)(sftp_session, const char *);
	sftp_attributes (*sftp_readdir)(sftp_session, sftp_dir);
	int (*sftp_dir_eof)(sftp_dir);
	int (*sftp_closedir)(sftp_dir);
	sftp_attributes (*sftp_stat)(sftp_session, const char *);
	void (*sftp_attributes_free)(sftp_attributes);
	int (*sftp_mkdir)(sftp_session, const char *, mode_t);
	int (*sftp_rmdir)(sftp_session, const char *);
	int (*sftp_unlink)(sftp_session, const char *);
	int (*sftp_rename)(sftp_session, const char *, const char *);
	int (*sftp_chmod)(sftp_session, const char *, mode_t);
	int (*sftp_utimes)(sftp_session, const char *, const struct timeval *);
} lib;

int cby_ssh_can_use(void)
{
	if (!lib.tried) {
		lib.tried = 1;
		static const char *const names[] = { "libssh.so.4", "libssh.so", "libssh.4.dylib", "libssh.dylib",
						      "/opt/homebrew/lib/libssh.4.dylib", "/usr/local/lib/libssh.4.dylib", NULL };
		void *h = NULL;
		const char *own = getenv("CABBY_LIBSSH");   /* (one of its own: a test's, say) */
		if (own && *own)
			h = dlopen(own, RTLD_NOW | RTLD_LOCAL);
		for (int i = 0; names[i] && !h; i++)
			h = dlopen(names[i], RTLD_NOW | RTLD_LOCAL);
		if (h) {
#define LOAD(field, name) do { void *p_ = dlsym(h, name); memcpy(&lib.field, &p_, sizeof p_); } while (0)
			LOAD(new_session, "ssh_new");
			LOAD(free_session, "ssh_free");
			LOAD(options_set, "ssh_options_set");
			LOAD(connect, "ssh_connect");
			LOAD(disconnect, "ssh_disconnect");
			LOAD(get_error, "ssh_get_error");
			LOAD(is_known_server, "ssh_session_is_known_server");
			LOAD(update_known_hosts, "ssh_session_update_known_hosts");
			LOAD(get_server_publickey, "ssh_get_server_publickey");
			LOAD(get_publickey_hash, "ssh_get_publickey_hash");
			LOAD(get_fingerprint_hash, "ssh_get_fingerprint_hash");
			LOAD(clean_pubkey_hash, "ssh_clean_pubkey_hash");
			LOAD(string_free_char, "ssh_string_free_char");
			LOAD(key_free, "ssh_key_free");
			LOAD(key_type, "ssh_key_type");
			LOAD(key_type_to_char, "ssh_key_type_to_char");
			LOAD(userauth_none, "ssh_userauth_none");
			LOAD(userauth_list, "ssh_userauth_list");
			LOAD(userauth_publickey_auto, "ssh_userauth_publickey_auto");
			LOAD(userauth_password, "ssh_userauth_password");
			LOAD(channel_new, "ssh_channel_new");
			LOAD(channel_open_session, "ssh_channel_open_session");
			LOAD(channel_request_exec, "ssh_channel_request_exec");
			LOAD(channel_read_timeout, "ssh_channel_read_timeout");
			LOAD(channel_write, "ssh_channel_write");
			LOAD(channel_send_eof, "ssh_channel_send_eof");
			LOAD(channel_is_eof, "ssh_channel_is_eof");
			LOAD(channel_get_exit_status, "ssh_channel_get_exit_status");
			LOAD(channel_close, "ssh_channel_close");
			LOAD(channel_free, "ssh_channel_free");
			LOAD(sftp_new, "sftp_new");
			LOAD(sftp_init, "sftp_init");
			LOAD(sftp_free, "sftp_free");
			LOAD(sftp_get_error, "sftp_get_error");
			LOAD(sftp_open, "sftp_open");
			LOAD(sftp_close, "sftp_close");
			LOAD(sftp_read, "sftp_read");
			LOAD(sftp_write, "sftp_write");
			LOAD(sftp_seek64, "sftp_seek64");
			LOAD(sftp_opendir, "sftp_opendir");
			LOAD(sftp_readdir, "sftp_readdir");
			LOAD(sftp_dir_eof, "sftp_dir_eof");
			LOAD(sftp_closedir, "sftp_closedir");
			LOAD(sftp_stat, "sftp_stat");
			LOAD(sftp_attributes_free, "sftp_attributes_free");
			LOAD(sftp_mkdir, "sftp_mkdir");
			LOAD(sftp_rmdir, "sftp_rmdir");
			LOAD(sftp_unlink, "sftp_unlink");
			LOAD(sftp_rename, "sftp_rename");
			LOAD(sftp_chmod, "sftp_chmod");
			LOAD(sftp_utimes, "sftp_utimes");
#undef LOAD
			lib.ok = lib.new_session && lib.free_session && lib.options_set && lib.connect && lib.disconnect &&
				 lib.get_error && lib.is_known_server && lib.update_known_hosts && lib.get_server_publickey &&
				 lib.get_publickey_hash && lib.get_fingerprint_hash && lib.clean_pubkey_hash &&
				 lib.string_free_char && lib.key_free && lib.userauth_none && lib.userauth_list &&
				 lib.userauth_publickey_auto && lib.userauth_password && lib.channel_new &&
				 lib.channel_open_session && lib.channel_request_exec && lib.channel_read_timeout &&
				 lib.channel_write && lib.channel_send_eof && lib.channel_is_eof && lib.channel_get_exit_status &&
				 lib.channel_close && lib.channel_free && lib.sftp_new && lib.sftp_init && lib.sftp_free &&
				 lib.sftp_get_error && lib.sftp_open && lib.sftp_close && lib.sftp_read && lib.sftp_write &&
				 lib.sftp_seek64 && lib.sftp_opendir && lib.sftp_readdir && lib.sftp_dir_eof &&
				 lib.sftp_closedir && lib.sftp_stat && lib.sftp_attributes_free && lib.sftp_mkdir &&
				 lib.sftp_rmdir && lib.sftp_unlink && lib.sftp_rename && lib.sftp_chmod && lib.sftp_utimes;
		}
	}
	return lib.ok;
}

static void need_lib(void)
{
	if (!cby_ssh_can_use())
		rt_panic(NULL, 0, 0, "the ssh library needs libssh: install the 'libssh' package (Arch, and Homebrew on a Mac; "
				     "libssh-4 on Debian) and try again (ssh.can_use says first)");
}

/* ---- text given back, the thread's own (a length, then the text) */

static _Thread_local char **said;
static _Thread_local int nsaid, capsaid;
static _Thread_local char problem[1024];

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

static void say_n(const char *s, size_t n)
{
	char *c = malloc(n + 1);
	memcpy(c, s, n);
	c[n] = 0;
	say(c);
	free(c);
}

int64_t cby_ssh_said(void) { return nsaid; }
int64_t cby_ssh_said_length(int64_t i) { return i >= 0 && i < nsaid ? (int64_t)strlen(said[i]) : 0; }
void cby_ssh_said_take(int64_t i, char *dst)
{
	if (i >= 0 && i < nsaid)
		memcpy(dst, said[i], strlen(said[i]));
}

int64_t cby_ssh_problem(void)
{
	say_clear();
	say(problem);
	return 1;
}

/* ---- connections */

enum { HOST_KNOWN = 1, HOST_NEW = 2, HOST_TRUSTED = 3 };

typedef struct {
	ssh_session s;
	sftp_session sftp;
	pthread_mutex_t lock;
	int host;        /* HOST_KNOWN, HOST_NEW (not to be logged in to), HOST_TRUSTED */
	int logged_in;
	char *host_name, *user;
	char fingerprint[128];
	char key_type[32];
} Conn;

static Conn **conns;
static int nconns;
static pthread_mutex_t table = PTHREAD_MUTEX_INITIALIZER;

static Conn *conn(int64_t id)
{
	pthread_mutex_lock(&table);
	Conn *c = id >= 1 && id <= nconns ? conns[id - 1] : NULL;
	pthread_mutex_unlock(&table);
	if (!c)
		rt_panic(NULL, 0, 0, "that SSH connection is closed (or was never made)");
	return c;
}

static void said_ssh(Conn *c, const char *what)
{
	const char *why = c && c->s ? lib.get_error(c->s) : "";
	snprintf(problem, sizeof problem, "%s%s%s", what, why && *why ? ": " : "", why ? why : "");
}

/* the server's key: its fingerprint, as ssh shows it ("SHA256:..."), and kind */
static void read_fingerprint(Conn *c)
{
	ssh_key key = NULL;
	c->fingerprint[0] = c->key_type[0] = 0;
	if (lib.get_server_publickey(c->s, &key) != SSH_OK || !key)
		return;
	unsigned char *hash = NULL;
	size_t len = 0;
	if (lib.get_publickey_hash(key, SSH_PUBLICKEY_HASH_SHA256, &hash, &len) == SSH_OK && hash) {
		char *f = lib.get_fingerprint_hash(SSH_PUBLICKEY_HASH_SHA256, hash, len);
		if (f) {
			snprintf(c->fingerprint, sizeof c->fingerprint, "%s", f);
			lib.string_free_char(f);
		}
		lib.clean_pubkey_hash(&hash);
	}
	if (lib.key_type && lib.key_type_to_char) {
		const char *t = lib.key_type_to_char(lib.key_type(key));
		snprintf(c->key_type, sizeof c->key_type, "%s", t ? t : "");
	}
	lib.key_free(key);
}

static void free_conn(Conn *c)
{
	if (c->sftp)
		lib.sftp_free(c->sftp);
	if (c->s) {
		lib.disconnect(c->s);
		lib.free_session(c->s);
	}
	free(c->host_name);
	free(c->user);
	pthread_mutex_destroy(&c->lock);
	free(c);
}

/* connected to host (as ~/.ssh/config has it, an alias too), on port (0:
 * its own, or 22), as user ("": its own, or the config's), its key
 * checked: its id (above 0), or -1 (problem says why). A host whose key
 * has changed is refused; one not known yet is connected, not logged in
 * to (cby_ssh_host says so), until it's trusted. */
int64_t cby_ssh_connect(const char *host, int64_t port, const char *user, int64_t timeout)
{
	need_lib();
	problem[0] = 0;
	Conn *c = calloc(1, sizeof *c);
	pthread_mutex_init(&c->lock, NULL);
	c->host_name = strdup(host);
	c->user = strdup(user ? user : "");
	c->s = lib.new_session();
	if (!c->s) {
		snprintf(problem, sizeof problem, "libssh couldn't start a connection");
		free_conn(c);
		return -1;
	}
	int quiet = 0;
	long secs = timeout > 0 ? (long)timeout : 15;
	lib.options_set(c->s, SSH_OPTIONS_LOG_VERBOSITY, &quiet);
	lib.options_set(c->s, SSH_OPTIONS_HOST, host);
	if (port > 0) {
		unsigned int p = (unsigned int)port;
		lib.options_set(c->s, SSH_OPTIONS_PORT, &p);
	}
	if (user && *user)
		lib.options_set(c->s, SSH_OPTIONS_USER, user);
	lib.options_set(c->s, SSH_OPTIONS_TIMEOUT, &secs);
	/* (another folder for ~/.ssh: its known_hosts, keys and config; a
	 * test's, so this computer's own aren't touched) */
	const char *dir = getenv("CABBY_SSH_DIR");
	if (dir && *dir) {
		/* (its known_hosts and keys named too: a newer libssh works
		 * those out from ~/.ssh as the session's made, before this) */
		char path[4096];
		lib.options_set(c->s, SSH_OPTIONS_SSH_DIR, dir);
		snprintf(path, sizeof path, "%s/known_hosts", dir);
		lib.options_set(c->s, SSH_OPTIONS_KNOWNHOSTS, path);
		static const char *const keys[] = { "id_ed25519", "id_ecdsa", "id_rsa" };
		for (size_t k = 0; k < sizeof keys / sizeof *keys; k++) {
			snprintf(path, sizeof path, "%s/%s", dir, keys[k]);
			if (access(path, R_OK) == 0)
				lib.options_set(c->s, SSH_OPTIONS_ADD_IDENTITY, path);
		}
	}
	if (lib.connect(c->s) != SSH_OK) {
		said_ssh(c, "couldn't connect");
		free_conn(c);
		return -1;
	}
	read_fingerprint(c);
	int known = lib.is_known_server(c->s);
	if (known == SSH_KNOWN_HOSTS_OK) {
		c->host = HOST_KNOWN;
	} else if (known == SSH_KNOWN_HOSTS_UNKNOWN || known == SSH_KNOWN_HOSTS_NOT_FOUND) {
		c->host = HOST_NEW;
	} else if (known == SSH_KNOWN_HOSTS_CHANGED || known == SSH_KNOWN_HOSTS_OTHER) {
		/* (refused, always: this is what the check is for) */
		char named[300];
		if (port > 0 && port != 22)
			snprintf(named, sizeof named, "'[%s]:%lld'", host, (long long)port);
		else
			snprintf(named, sizeof named, "%s", host);
		snprintf(problem, sizeof problem,
			 "%s's key isn't the one trusted before (it's now %s%s%s). Someone may be in between: not "
			 "connected. If the server was reinstalled, take its line out of ~/.ssh/known_hosts "
			 "(ssh-keygen -R %s) and connect again",
			 host, c->fingerprint[0] ? c->fingerprint : "another", c->key_type[0] ? ", " : "", c->key_type, named);
		free_conn(c);
		return -1;
	} else {
		said_ssh(c, "couldn't check the server's key against ~/.ssh/known_hosts");
		free_conn(c);
		return -1;
	}
	pthread_mutex_lock(&table);
	conns = realloc(conns, sizeof *conns * (size_t)(nconns + 1));
	conns[nconns++] = c;
	int64_t id = nconns;
	pthread_mutex_unlock(&table);
	return id;
}

/* 1: its key was known; 2: it's new (not trusted yet); 3: new, and trusted */
int64_t cby_ssh_host(int64_t id) { return conn(id)->host; }

/* its fingerprint ("SHA256:..."), then its kind ("ssh-ed25519") */
int64_t cby_ssh_fingerprint(int64_t id)
{
	Conn *c = conn(id);
	say_clear();
	say(c->fingerprint);
	say(c->key_type);
	return 2;
}

/* a new host trusted: its key kept in ~/.ssh/known_hosts (1), or not (0) */
int cby_ssh_trust_host(int64_t id)
{
	Conn *c = conn(id);
	pthread_mutex_lock(&c->lock);
	int ok = c->host == HOST_KNOWN || c->host == HOST_TRUSTED;
	if (!ok) {
		ok = lib.update_known_hosts(c->s) == SSH_OK;
		if (ok)
			c->host = HOST_TRUSTED;
		else
			said_ssh(c, "couldn't keep its key in ~/.ssh/known_hosts");
	}
	pthread_mutex_unlock(&c->lock);
	return ok;
}

static int trusted(Conn *c)
{
	if (c->host == HOST_NEW) {
		snprintf(problem, sizeof problem, "%s isn't trusted yet: its key is %s (check it, then trust_host)",
			 c->host_name, c->fingerprint);
		return 0;
	}
	return 1;
}

/* logged in with keys: the agent's, then ~/.ssh's (1), or not (0) */
int cby_ssh_log_in(int64_t id)
{
	Conn *c = conn(id);
	pthread_mutex_lock(&c->lock);
	int ok = c->logged_in;
	if (!ok && trusted(c)) {
		int r = lib.userauth_none(c->s, NULL);
		if (r != SSH_AUTH_SUCCESS)
			r = lib.userauth_publickey_auto(c->s, NULL, NULL);
		ok = r == SSH_AUTH_SUCCESS;
		if (ok) {
			c->logged_in = 1;
		} else if (r == SSH_AUTH_ERROR) {
			said_ssh(c, "couldn't log in");
		} else {
			int m = lib.userauth_list(c->s, NULL);
			snprintf(problem, sizeof problem, "no key of yours was taken (ssh-agent's, or ~/.ssh's)%s",
				 (m & SSH_AUTH_METHOD_PASSWORD) ? ": log in with a password instead" : "");
		}
	}
	pthread_mutex_unlock(&c->lock);
	return ok;
}

/* logged in with a password (1), or not (0); it isn't kept */
int cby_ssh_log_in_password(int64_t id, const char *password)
{
	Conn *c = conn(id);
	pthread_mutex_lock(&c->lock);
	int ok = c->logged_in;
	if (!ok && trusted(c)) {
		int r = lib.userauth_password(c->s, NULL, password);
		ok = r == SSH_AUTH_SUCCESS;
		if (ok)
			c->logged_in = 1;
		else if (r == SSH_AUTH_ERROR)
			said_ssh(c, "couldn't log in");
		else
			snprintf(problem, sizeof problem, "that name or password wasn't taken");
	}
	pthread_mutex_unlock(&c->lock);
	return ok;
}

int cby_ssh_logged_in(int64_t id) { return conn(id)->logged_in; }

void cby_ssh_close(int64_t id)
{
	pthread_mutex_lock(&table);
	Conn *c = id >= 1 && id <= nconns ? conns[id - 1] : NULL;
	if (c)
		conns[id - 1] = NULL;
	pthread_mutex_unlock(&table);
	if (!c)
		return;
	pthread_mutex_lock(&c->lock);
	pthread_mutex_unlock(&c->lock);
	free_conn(c);
}

static int ready(Conn *c)
{
	if (!c->logged_in) {
		snprintf(problem, sizeof problem, "not logged in (log_in first)");
		return 0;
	}
	return 1;
}

/* ---- commands */

/* a command run there, with input given it (NULL: none): said back its
 * output, then what it said on stderr; its exit status (0 to 255), or -1
 * if it couldn't be run (problem says why) */
int64_t cby_ssh_run(int64_t id, const char *command, const char *input, int has_input, int64_t timeout)
{
	Conn *c = conn(id);
	say_clear();
	pthread_mutex_lock(&c->lock);
	if (!ready(c)) {
		pthread_mutex_unlock(&c->lock);
		return -1;
	}
	ssh_channel ch = lib.channel_new(c->s);
	if (!ch || lib.channel_open_session(ch) != SSH_OK || lib.channel_request_exec(ch, command) != SSH_OK) {
		said_ssh(c, "couldn't run it");
		if (ch)
			lib.channel_free(ch);
		pthread_mutex_unlock(&c->lock);
		return -1;
	}
	if (has_input && input) {
		size_t len = strlen(input), done = 0;
		while (done < len) {
			int w = lib.channel_write(ch, input + done, (uint32_t)(len - done > 32768 ? 32768 : len - done));
			if (w <= 0)
				break;
			done += (size_t)w;
		}
	}
	lib.channel_send_eof(ch);
	size_t cap[2] = { 4096, 1024 }, len[2] = { 0, 0 };
	char *buf[2] = { malloc(cap[0]), malloc(cap[1]) };
	long wait_ms = timeout > 0 ? (long)timeout * 1000 : -1;
	struct timespec began;
	clock_gettime(CLOCK_MONOTONIC, &began);
	int timed_out = 0, ended = 0;
	while (!ended && !lib.channel_is_eof(ch)) {
		int got_any = 0;
		for (int e = 0; e < 2; e++) {
			char chunk[8192];
			int n = lib.channel_read_timeout(ch, chunk, sizeof chunk, e, e ? 0 : 200);
			if (n > 0) {
				if (len[e] + (size_t)n >= cap[e]) {
					while (len[e] + (size_t)n >= cap[e])
						cap[e] *= 2;
					buf[e] = realloc(buf[e], cap[e]);
				}
				memcpy(buf[e] + len[e], chunk, (size_t)n);
				len[e] += (size_t)n;
				got_any = 1;
			} else if (n < 0) {
				/* (the channel closed by the other side: what's left of
				 * both is still read, below, stderr's too) */
				ended = 1;
			}
		}
		if (wait_ms >= 0 && !got_any) {
			struct timespec now;
			clock_gettime(CLOCK_MONOTONIC, &now);
			long gone = (long)(now.tv_sec - began.tv_sec) * 1000 + (now.tv_nsec - began.tv_nsec) / 1000000;
			if (gone > wait_ms) {
				timed_out = 1;
				break;
			}
		}
	}
	/* (what's left, after its end) */
	for (int e = 0; e < 2; e++) {
		char chunk[8192];
		int n;
		while ((n = lib.channel_read_timeout(ch, chunk, sizeof chunk, e, 0)) > 0) {
			if (len[e] + (size_t)n >= cap[e]) {
				while (len[e] + (size_t)n >= cap[e])
					cap[e] *= 2;
				buf[e] = realloc(buf[e], cap[e]);
			}
			memcpy(buf[e] + len[e], chunk, (size_t)n);
			len[e] += (size_t)n;
		}
	}
	int status = timed_out ? -1 : lib.channel_get_exit_status(ch);
	lib.channel_close(ch);
	lib.channel_free(ch);
	pthread_mutex_unlock(&c->lock);
	say_n(buf[0], len[0]);
	say_n(buf[1], len[1]);
	free(buf[0]);
	free(buf[1]);
	if (timed_out) {
		snprintf(problem, sizeof problem, "it didn't finish within %lld seconds", (long long)timeout);
		return -1;
	}
	return status < 0 ? 255 : status;
}

/* ---- files (SFTP): the connection's one SFTP session, made as it's first needed */

static int sftp_ready(Conn *c)
{
	if (!ready(c))
		return 0;
	if (c->sftp)
		return 1;
	c->sftp = lib.sftp_new(c->s);
	if (!c->sftp || lib.sftp_init(c->sftp) != SSH_OK) {
		said_ssh(c, "its files can't be reached (no SFTP there?)");
		if (c->sftp)
			lib.sftp_free(c->sftp);
		c->sftp = NULL;
		return 0;
	}
	return 1;
}

static void said_sftp(Conn *c, const char *what, const char *path)
{
	int e = c->sftp ? lib.sftp_get_error(c->sftp) : 0;
	const char *why = e == SSH_FX_NO_SUCH_FILE || e == SSH_FX_NO_SUCH_PATH ? "there's no such file or folder"
			  : e == SSH_FX_PERMISSION_DENIED                      ? "it isn't yours to change or read"
			  : e == SSH_FX_FILE_ALREADY_EXISTS                    ? "it's there already"
									       : NULL;
	if (why)
		snprintf(problem, sizeof problem, "%s '%s': %s", what, path, why);
	else
		said_ssh(c, what);
}

/* a folder's entries: said as name, kind ("d", "f" or "l"), size,
 * modified (seconds), mode (its permissions), each; how many, or -1 */
int64_t cby_ssh_list(int64_t id, const char *folder)
{
	Conn *c = conn(id);
	say_clear();
	pthread_mutex_lock(&c->lock);
	if (!sftp_ready(c)) {
		pthread_mutex_unlock(&c->lock);
		return -1;
	}
	sftp_dir d = lib.sftp_opendir(c->sftp, *folder ? folder : ".");
	if (!d) {
		said_sftp(c, "couldn't open the folder", folder);
		pthread_mutex_unlock(&c->lock);
		return -1;
	}
	int64_t n = 0;
	sftp_attributes a;
	char num[64];
	while ((a = lib.sftp_readdir(c->sftp, d))) {
		if (a->name && strcmp(a->name, ".") != 0 && strcmp(a->name, "..") != 0) {
			say(a->name);
			say(a->type == SSH_FILEXFER_TYPE_DIRECTORY ? "d" : a->type == SSH_FILEXFER_TYPE_SYMLINK ? "l" : "f");
			snprintf(num, sizeof num, "%llu", (unsigned long long)a->size);
			say(num);
			snprintf(num, sizeof num, "%llu", (unsigned long long)(a->mtime64 ? a->mtime64 : a->mtime));
			say(num);
			snprintf(num, sizeof num, "%u", (unsigned)(a->permissions & 07777));
			say(num);
			n++;
		}
		lib.sftp_attributes_free(a);
	}
	lib.sftp_closedir(d);
	pthread_mutex_unlock(&c->lock);
	return n;
}

/* what's there: 0 nothing, 1 a file, 2 a folder; its size, time and mode after */
static _Thread_local int64_t last_size, last_time, last_mode;

int cby_ssh_kind(int64_t id, const char *path)
{
	Conn *c = conn(id);
	pthread_mutex_lock(&c->lock);
	int kind = 0;
	if (sftp_ready(c)) {
		sftp_attributes a = lib.sftp_stat(c->sftp, path);
		if (a) {
			kind = a->type == SSH_FILEXFER_TYPE_DIRECTORY ? 2 : 1;
			last_size = (int64_t)a->size;
			last_time = (int64_t)(a->mtime64 ? a->mtime64 : a->mtime);
			last_mode = (int64_t)(a->permissions & 07777);
			lib.sftp_attributes_free(a);
		}
	}
	pthread_mutex_unlock(&c->lock);
	return kind;
}

int64_t cby_ssh_last_size(void) { return last_size; }
int64_t cby_ssh_last_time(void) { return last_time; }
int64_t cby_ssh_last_mode(void) { return last_mode; }

int cby_ssh_make_folder(int64_t id, const char *path)
{
	Conn *c = conn(id);
	pthread_mutex_lock(&c->lock);
	int ok = sftp_ready(c) && lib.sftp_mkdir(c->sftp, path, 0755) == 0;
	if (!ok && c->sftp)
		said_sftp(c, "couldn't make the folder", path);
	pthread_mutex_unlock(&c->lock);
	return ok;
}

int cby_ssh_remove(int64_t id, const char *path, int folder)
{
	Conn *c = conn(id);
	pthread_mutex_lock(&c->lock);
	int ok = sftp_ready(c) && (folder ? lib.sftp_rmdir(c->sftp, path) : lib.sftp_unlink(c->sftp, path)) == 0;
	if (!ok && c->sftp)
		said_sftp(c, folder ? "couldn't remove the folder" : "couldn't remove", path);
	pthread_mutex_unlock(&c->lock);
	return ok;
}

int cby_ssh_rename(int64_t id, const char *from, const char *to)
{
	Conn *c = conn(id);
	pthread_mutex_lock(&c->lock);
	int ok = sftp_ready(c) && lib.sftp_rename(c->sftp, from, to) == 0;
	if (!ok && c->sftp)
		said_sftp(c, "couldn't rename", from);
	pthread_mutex_unlock(&c->lock);
	return ok;
}

#define PIECE 65536

/* a file copied down, from offset, count bytes (-1: to its end): how many
 * were copied, or -1 (problem says why). From offset 0, the file here is
 * made again; after, it's added to. keep: its mode and time kept too
 * (once it's all there). */
int64_t cby_ssh_download(int64_t id, const char *from, const char *to, int64_t offset, int64_t count, int keep)
{
	Conn *c = conn(id);
	pthread_mutex_lock(&c->lock);
	if (!sftp_ready(c)) {
		pthread_mutex_unlock(&c->lock);
		return -1;
	}
	sftp_attributes a = lib.sftp_stat(c->sftp, from);
	if (!a) {
		said_sftp(c, "couldn't copy", from);
		pthread_mutex_unlock(&c->lock);
		return -1;
	}
	if (a->type == SSH_FILEXFER_TYPE_DIRECTORY) {
		lib.sftp_attributes_free(a);
		snprintf(problem, sizeof problem, "'%s' is a folder", from);
		pthread_mutex_unlock(&c->lock);
		return -1;
	}
	uint64_t size = a->size;
	mode_t mode = (mode_t)(a->permissions & 0777);
	uint64_t mtime = a->mtime64 ? a->mtime64 : a->mtime;
	lib.sftp_attributes_free(a);
	sftp_file f = lib.sftp_open(c->sftp, from, O_RDONLY, 0);
	if (!f) {
		said_sftp(c, "couldn't open", from);
		pthread_mutex_unlock(&c->lock);
		return -1;
	}
	if (offset > 0)
		lib.sftp_seek64(f, (uint64_t)offset);
	int fd = open(to, O_WRONLY | O_CREAT | (offset > 0 ? 0 : O_TRUNC), mode ? mode : 0644);
	if (fd < 0) {
		snprintf(problem, sizeof problem, "couldn't write '%s': %s", to, strerror(errno));
		lib.sftp_close(f);
		pthread_mutex_unlock(&c->lock);
		return -1;
	}
	if (offset > 0)
		lseek(fd, (off_t)offset, SEEK_SET);
	char *buf = malloc(PIECE);
	int64_t done = 0;
	int bad = 0;
	while (count < 0 || done < count) {
		size_t want = PIECE;
		if (count >= 0 && (int64_t)want > count - done)
			want = (size_t)(count - done);
		ssize_t n = lib.sftp_read(f, buf, want);
		if (n < 0) {
			said_sftp(c, "couldn't read", from);
			bad = 1;
			break;
		}
		if (n == 0)
			break;
		ssize_t w = 0;
		while (w < n) {
			ssize_t k = write(fd, buf + w, (size_t)(n - w));
			if (k <= 0) {
				snprintf(problem, sizeof problem, "couldn't write '%s': %s", to, strerror(errno));
				bad = 1;
				break;
			}
			w += k;
		}
		if (bad)
			break;
		done += n;
	}
	free(buf);
	close(fd);
	lib.sftp_close(f);
	pthread_mutex_unlock(&c->lock);
	if (bad)
		return -1;
	if (keep && (uint64_t)(offset + done) >= size) {
		chmod(to, mode);
		struct timeval t[2] = { { (time_t)mtime, 0 }, { (time_t)mtime, 0 } };
		utimes(to, t);
	}
	return done;
}

/* a file copied up, as cby_ssh_download copies down: made there with the
 * file here's mode; keep: its time kept too */
int64_t cby_ssh_upload(int64_t id, const char *from, const char *to, int64_t offset, int64_t count, int keep)
{
	Conn *c = conn(id);
	struct stat st;
	if (stat(from, &st) != 0) {
		snprintf(problem, sizeof problem, "couldn't read '%s': %s", from, strerror(errno));
		return -1;
	}
	if (S_ISDIR(st.st_mode)) {
		snprintf(problem, sizeof problem, "'%s' is a folder", from);
		return -1;
	}
	int fd = open(from, O_RDONLY);
	if (fd < 0) {
		snprintf(problem, sizeof problem, "couldn't read '%s': %s", from, strerror(errno));
		return -1;
	}
	pthread_mutex_lock(&c->lock);
	if (!sftp_ready(c)) {
		pthread_mutex_unlock(&c->lock);
		close(fd);
		return -1;
	}
	sftp_file f = lib.sftp_open(c->sftp, to, O_WRONLY | O_CREAT | (offset > 0 ? 0 : O_TRUNC), st.st_mode & 0777);
	if (!f) {
		said_sftp(c, "couldn't write", to);
		pthread_mutex_unlock(&c->lock);
		close(fd);
		return -1;
	}
	if (offset > 0) {
		lib.sftp_seek64(f, (uint64_t)offset);
		lseek(fd, (off_t)offset, SEEK_SET);
	}
	char *buf = malloc(PIECE);
	int64_t done = 0;
	int bad = 0;
	while (count < 0 || done < count) {
		size_t want = PIECE;
		if (count >= 0 && (int64_t)want > count - done)
			want = (size_t)(count - done);
		ssize_t n = read(fd, buf, want);
		if (n < 0) {
			snprintf(problem, sizeof problem, "couldn't read '%s': %s", from, strerror(errno));
			bad = 1;
			break;
		}
		if (n == 0)
			break;
		ssize_t w = 0;
		while (w < n) {
			ssize_t k = lib.sftp_write(f, buf + w, (size_t)(n - w));
			if (k <= 0) {
				said_sftp(c, "couldn't write", to);
				bad = 1;
				break;
			}
			w += k;
		}
		if (bad)
			break;
		done += n;
	}
	free(buf);
	close(fd);
	lib.sftp_close(f);
	if (!bad && keep && offset + done >= (int64_t)st.st_size) {
		lib.sftp_chmod(c->sftp, to, st.st_mode & 0777);
		struct timeval t[2] = { { st.st_atime, 0 }, { st.st_mtime, 0 } };
		lib.sftp_utimes(c->sftp, to, t);
	}
	pthread_mutex_unlock(&c->lock);
	return bad ? -1 : done;
}
