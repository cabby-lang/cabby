# shares — folders shared over a network (SMB)

```cabby
use shares
```

The folders a NAS, a Windows computer or Samba shares, reached directly, with nothing mounted. It works the same on a computer and on a phone, which can't mount them. You can list a share's folders, copy files down to the computer and up to the share (whole, or a piece at a time to show how far it's got), make folders, and rename and remove things.

```cabby
use shares
use files

int main {
	shares.share Nas = shares.connect("smb://nas/Music", "thomas", files.read("password.txt").trim)
	if !Nas.ok {
		println Nas.problem
		return 1
	}
	for E in Nas.entries("Albums") {
		println E.Name, E.Folder ? "(a folder)" : E.Size.text + " bytes"
	}
	Nas.download "Albums/song.flac", "song.flac"
	Nas.upload "notes.txt", "Albums/notes.txt"
	println shares.on_server("nas", "thomas", "...")     // [Music, Photos, ...]
	return 0
}
```

A share's address is `smb://server/share`. The server can be a name or an address (`nas`, `192.168.1.20`), with a port if it isn't the usual (`nas:4445`). A folder after the share (`smb://nas/Music/Albums`) is the share's top as far as the program's concerned. Paths in a share are from its top, with `/` between folders: `"Albums/song.flac"`. `""` is the top.

It's libsmb2's (Ronnie Sahlberg's, under the LGPL), loaded as it's first needed:

- **On a computer:** the system's: `libsmb2` on Arch, `libsmb2-6` (or `-4`) on Debian. A Mac has no package of it (Homebrew hasn't one): `tools/build-libsmb2.sh`, in Cabby's source, builds it and installs it in `/usr/local`, where it's found. `CABBY_LIBSMB2` can name a file of its own.
- **On a phone:** the app's own, which `make android` builds.

`shares.can_use` says whether it's there.

## Functions

| Function | What it does |
|---|---|
| `bool shares.can_use` | Whether shares can be reached here: libsmb2 is there. |
| `shares.share shares.connect const str &Address, const str &User, const str &Password` | Connects to a share, as `User` with `Password` (`""` and `""`: as a guest). Its `ok` says whether it worked, its `problem` why not. |
| `list str shares.on_server const str &Server, const str &User, const str &Password` | The shares a server has, sorted. These are its folders, not its printers or the hidden ones ending in `$`. Nothing if it couldn't say; `shares.problem` says why. |
| `str shares.problem` | Why the last `connect` or `on_server` didn't work. |
| `str shares.address const str &Server` | The address a server's name reaches: the name itself if the computer knows it, else its address asked of the network (NetBIOS, as Windows and Samba answer; then mDNS, as a Mac or a NAS does, `nas.local`), `""` if nothing answers. A phone can't find a NAS by its name through the system, so `connect` and `on_server` do this by themselves. |

## shares.share

A connection to a share, let go of as it's dropped. One program can use it from its window's thread and a worker at once (listing a folder while a file copies). Each thing it's asked waits its turn.

| Member | What it does |
|---|---|
| `bool ok const` | Whether it's connected. |
| `str problem const` | Why the last thing asked of it didn't work (`""` if it did). |
| `list shares.entry entries const str &Folder` | What's in a folder: folders first, then files, each by name (big and small letters alike). Nothing (and a `problem`) if the folder isn't there. |
| `bool exists const str &Path`, `bool is_folder const str &Path` | Whether something's there, and whether it's a folder. |
| `long size const str &Path` | A file's size in bytes (`-1` if it isn't there). |
| `bool download const str &From, const str &To` | The share's file `From`, copied whole to the computer's `To`. |
| `bool upload const str &From, const str &To` | The computer's file `From`, copied whole to the share's `To` (replacing what's there). |
| `long download_part const str &From, const str &To, long Offset, long Count` | `Count` bytes (`0`: to its end) of the share's `From`, from `Offset`, written at `Offset` in the computer's `To` (made new at `0`). Gives how many came: `0` at the end, `-1` if it went wrong. |
| `long upload_part const str &From, const str &To, long Offset, long Count` | The same, up. |
| `bool make_folder const str &Path` | A folder made (its own folder must be there). |
| `bool remove const str &Path`, `bool remove_folder const str &Path` | A file removed; an empty folder removed. |
| `bool rename const str &From, const str &To` | Renamed, or moved within the share. |

Each that gives a `bool` says `true` if it worked; if not, `problem` says why.

## shares.entry

| Field | |
|---|---|
| `str Name` | its name |
| `bool Folder` | a folder (or a file) |
| `long Size` | a file's size, in bytes |
| `long Modified` | when it last changed, in seconds since 1970 |

## A big file, a piece at a time

```cabby
long Done = 0
long Got = Nas.download_part("film.mkv", "film.mkv", 0, 4000000)
while Got > 0 {
	Done += Got
	println Done * 100 / Nas.size("film.mkv"), "%"
	Got = Nas.download_part("film.mkv", "film.mkv", Done, 4000000)
}
```

In a worker (the threads library), a window stays free while it copies.
