# ssh — other computers, reached over SSH

```cabby
use ssh
```

Another computer reached over SSH, as `ssh`, `scp` and `sftp` reach it: commands run there, and its files copied down and up (whole, or a piece at a time to show how far it's got), listed, made, renamed and removed.

```cabby
use ssh

int main {
	ssh.connection Server = ssh.connect "thomas@homeserv"
	if Server.host_is_new {
		// never seen before: its key shown, to check, before it's trusted
		println "homeserv's key is", Server.fingerprint
		Server.trust_host
	}
	if !Server.log_in {
		println Server.problem
		return 1
	}
	ssh.result Said = Server.run "df -h /"
	println Said.Output
	Server.upload "notes.txt", "notes.txt"
	Server.download "backups/latest.tar", "latest.tar"
	for E in Server.entries("Music") {
		println E.Name, E.Folder ? "(a folder)" : E.Size.text + " bytes"
	}
	return 0
}
```

Where a computer is can be said as `ssh` says it: `"homeserv"`, `"thomas@homeserv"`, or a name in `~/.ssh/config` (its `HostName`, `User`, `Port` and `IdentityFile` are used, as ssh uses them). `ssh.connect_to` takes its port and user apart.

## Kept safe

SSH is only as safe as the checking of the server's key, so it's done as OpenSSH does it, and nothing turns it off:

- **Known hosts.** The server's key is checked against `~/.ssh/known_hosts`, ssh's own: a host trusted by `ssh` is trusted here, and one trusted here is trusted by `ssh`.
- **A changed key is refused.** If a server's key isn't the one trusted before, the connection is closed and `problem` says so. Someone may be in between, pretending to be the server. If the server has really been reinstalled, its old line is taken out of `known_hosts` (`ssh-keygen -R homeserv`, which the problem names) and it's connected to again.
- **A new host isn't logged in to until it's trusted.** `host_is_new` says it's one `known_hosts` hasn't got. Its `fingerprint` (`SHA256:...`, as `ssh` shows it) is to be checked against the server's own (`ssh-keygen -lf /etc/ssh/ssh_host_ed25519_key.pub`, there) before `trust_host` keeps it. Until then, `log_in` says no.
- **Keys and passwords.** `log_in` uses your keys as ssh does: `ssh-agent`'s first, then `~/.ssh`'s (`id_ed25519` and the rest). Cabby never reads them itself. A password given to `log_in_with_password` goes to libssh and isn't kept.

It's libssh's (under the LGPL), loaded as it's first needed: `libssh` on Arch and Homebrew, `libssh-4` on Debian. `ssh.can_use` says whether it's there; `CABBY_LIBSSH` can name a file of its own, and `CABBY_SSH_DIR` another folder for `~/.ssh` (a test's, so a computer's own `known_hosts` isn't touched).

## Functions

| Function | What it does |
|---|---|
| `bool ssh.can_use` | Whether SSH can be used here: libssh is there. |
| `ssh.connection ssh.connect const str &Where` | Connects to `"host"` or `"user@host"` (or a name in `~/.ssh/config`), its key checked. Not logged in yet. |
| `ssh.connection ssh.connect_to const str &Host, int Port, const str &User` | The same, on `Port` (`0`: its own, or 22), as `User` (`""`: yours, or the config's). |

## ssh.connection

A connection, closed as it's dropped. One program can use it from its window's thread and a worker at once; each thing asked of it waits its turn.

| Member | What it does |
|---|---|
| `bool ok const` | Whether it's connected and trusted. |
| `str problem const` | Why the last thing asked of it didn't work (`""` if it did). |
| `str host const` | The computer, as it was asked for. |
| `bool host_is_new const` | Whether its key wasn't in `known_hosts`: it isn't logged in to until it's trusted. |
| `str fingerprint const`, `str key_kind const` | Its key's fingerprint (`SHA256:...`) and kind (`ssh-ed25519`), to check. |
| `bool trust_host` | A new host trusted: its key kept in `known_hosts`. |
| `bool log_in` | Logged in with your keys (the agent's, then `~/.ssh`'s). |
| `bool log_in_with_password const str &Password` | Logged in with a password, which isn't kept. |
| `bool logged_in const` | Whether it's logged in. |
| `ssh.result run const str &Command` | A command run there, by its login shell: what it printed, what it said on stderr, and its exit status. |
| `ssh.result run_with_input const str &Command, const str &Input` | The same, given `Input`. |
| `ssh.result run_within const str &Command, int Seconds` | The same, stopped if it hasn't finished in `Seconds` (its status `-1`). |
| `list ssh.entry entries const str &Folder` | What's in a folder there (`""`: the home folder): folders first, then files, each by name. |
| `bool exists const str &Path`, `bool is_folder const str &Path` | Whether something's there, and whether it's a folder. |
| `long size_of const str &Path`, `long modified const str &Path` | A file's size in bytes, and when it was last changed (seconds since 1970); `-1` if it isn't there. |
| `bool download const str &From, const str &To` | A file there copied to `To` here, made with its permissions. |
| `bool upload const str &From, const str &To` | A file here copied to `To` there, made with its permissions (replacing what's there). |
| `bool download_keeping`, `bool upload_keeping` | The same, its time kept too (as `scp -p`). |
| `long download_piece const str &From, const str &To, long Offset, long Count` | `Count` bytes from `Offset` (`-1`: the rest): how many were copied, `0` at its end, `-1` if it went wrong. From `0` the file here is made again; after, it's added to. |
| `long upload_piece ...` | The same, up. |
| `bool make_folder const str &Path` | A folder made there. |
| `bool remove const str &Path`, `bool remove_folder const str &Path` | A file removed; an empty folder removed. |
| `bool rename const str &From, const str &To` | Something renamed, or moved, there. |

Paths there are from the home folder (`"notes.txt"`), or from the top (`"/srv/music"`).

## ssh.result

| Field | |
|---|---|
| `str Output` | What it printed. |
| `str Errors` | What it said on stderr. |
| `int Status` | Its exit status: `0` if it worked; `-1` if it couldn't be run, or didn't finish in time. |

## ssh.entry

| Field | |
|---|---|
| `str Name` | Its name. |
| `bool Folder`, `bool Link` | A folder, or a link (not followed). |
| `long Size` | Its size in bytes. |
| `long Modified` | When it was last changed (seconds since 1970). |
| `int Mode` | Its permissions (`420`, which is `0o644`). |
