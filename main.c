/* main.c — cabby: the Cabby compiler and interpreter driver. */
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#ifdef __APPLE__
#include <mach-o/dyld.h>
#endif
#include <unistd.h>

#include "version.h"
#include "license.h"
#include "arena.h"
#include "codegen.h"
#include "diag.h"
#include "interpreter.h"
#include "lexer.h"
#include "parser.h"
#include "repl.h"
#include "packages.h"
#include "sema.h"
#include "style.h"
#include "util.h"

typedef enum { MODE_NONE, MODE_TOKENS, MODE_AST, MODE_CHECK, MODE_STYLE, MODE_INTERPRET, MODE_COMPILE } Mode;

static void usage(FILE *f)
{
	fprintf(f,
		"usage: cabby                            start an interactive session\n"
		"       cabby <file.cby> [arguments...]  run a program (arguments go to main)\n"
		"       cabby <mode> <file.cby>\n"
		"       cabby bind <header.h>...          a C library's headers, as Cabby declarations\n"
		"                                         (cabby bind --help says more)\n"
		"\n"
		"modes:\n"
		"  -c, --compile <file>  build a native executable via LLVM\n"
		"                          -o <output>   name the executable (default: the file name without .cby)\n"
		"                          -O0 .. -O3    optimization level (default -O2)\n"
		"                          --emit-llvm   write the LLVM IR instead\n"
		"                          --checked     with AddressSanitizer: reading past the end, use after\n"
		"                                        free and (on Linux) memory never freed, said where\n"
		"                          --wasm        build WebAssembly (prog.wasm), to run in a browser\n"
		"                          --android     build an Android app (prog.apk; android/README.md)\n"
		"                            --app-name <name>  its name on the phone (default: the file's, Hello)\n"
		"                            --app-id <id>      its id (default: org.cabby.<file's name>)\n"
		"                            --app-version <v>  its version (default: 1.0.0)\n"
		"                            --release          signed with your own key ($CABBY_ANDROID_KEYSTORE)\n"
		"                            --app-opens <types> offered in \"Open with\" for those files (\"application/pdf\",\n"
		"                                               \"image/*\"; a space between): the file is its first argument\n"
		"                            --app-shared <types> offered in Android's Share list for those files (\"*/*\":\n"
		"                                               any): each shared file's an argument\n"
		"                            --app-all-files    it may see every file on the phone (a file browser: Android\n"
		"                                               asks the person first, in its settings)\n"
		"                            --app-home         a home screen: offered as the phone's Home, seeing every app\n"
		"                            --app-browser      a web browser: opens web addresses, and can be the phone's\n"
		"                                               default browser (the address is its first argument)\n"
		"                            --app-sms          a messages app: can be the phone's default SMS app, texts\n"
		"                                               received kept and told (the messages library)\n"
		"                            --app-link         the phone's texts and calls reached from a computer on the\n"
		"                                               same Wi-Fi (the link library: CabMessage on the desktop)\n"
		"                            --app-dialer       a phone app: can be the phone's default, and then shows\n"
		"                                               its own call screen (calls.in_call, calls.answer...)\n"
		"                            --library          a library of the file's functions and objects, compiled,\n"
		"                                               for other programs and the interpreter: libcabby<name>.so,\n"
		"                                               .a and <name>.hby, in the folder -o names (or lib)\n"
		"                            --app-assist       an assistant: can be the phone's digital assistant app,\n"
		"                                               opened by holding Home\n"
		"                            --app-installer    an installer: offered for an .apk (its first argument),\n"
		"                                               which it may install (desktop.install), Android asking\n"
		"  --check <file>        type- and ownership-check only\n"
		"  --missing [file]      what Cabby's libraries need that isn't installed (a program's, or all),\n"
		"                        and the package for each\n"
		"  --get [file | name...] [-y]\n"
		"                        install it with the system's package manager (asked first; -y: not),\n"
		"                        then build Cabby again if a library built into it needs that\n"
		"  --style <file>        check, then list names that don't follow STYLE.md\n"
		"  --dump-ast <file>     print the parsed syntax tree\n"
		"  --dump-tokens <file>  print the token stream\n"
		"  --help                show this message\n"
		"  --version             say which Cabby this is\n"
		"  --license             show Cabby's license (MIT)\n"
		"\n"
		"use <name> looks in $CABBY_LIB, then the lib directory next to cabby.\n"
		"--compile needs clang (or $CABBY_CC) and finds libcabbyrt.a the same way.\n");
}

static int dump_tokens(Arena *a, const char *path)
{
	char *src = read_file(path, NULL);
	if (!src)
		return 1;
	Lexer L;
	diag_set_source(path, src);
	lexer_init(&L, a, path, src);
	for (;;) {
		Token t = lexer_next(&L);
		printf("%d:%d\t%s%s", t.line, t.col, t.bol ? "^" : "", token_kind_name(t.kind));
		if (t.bol)
			printf("[%d]", t.indent);
		if (t.kind == TOK_IDENT || t.kind == TOK_INT || t.kind == TOK_FLOAT ||
		    t.kind == TOK_STRING || t.kind == TOK_CHAR || t.kind == TOK_USE)
			printf("\t%.*s", t.length, t.start);
		putchar('\n');
		if (t.kind == TOK_EOF)
			break;
	}
	free(src);
	return diag_error_count() ? 1 : 0;
}

static bool is_dir(const char *p)
{
	struct stat st;
	return stat(p, &st) == 0 && S_ISDIR(st.st_mode);
}

/* Library search path: $CABBY_LIB, <exe dir>/lib, <exe dir>/../lib/cabby,
 * then the usual install prefixes. */
static const char **library_dirs(Arena *a)
{
	const char **dirs = arena_alloc(a, sizeof(char *) * 10);
	int n = 0;
	const char *env = getenv("CABBY_LIB");
	if (env && *env)
		dirs[n++] = env;
	char exe[PATH_MAX];
	ssize_t len = -1;
#ifdef __APPLE__
	/* (a Mac has no /proc: the system says where the program is, and
	 * Homebrew's bin/cabby is a link to its Cellar) */
	char here[PATH_MAX];
	uint32_t size = sizeof here;
	if (_NSGetExecutablePath(here, &size) == 0 && realpath(here, exe))
		len = (ssize_t)strlen(exe);
#else
	len = readlink("/proc/self/exe", exe, sizeof exe - 1);
#endif
	if (len > 0) {
		exe[len] = '\0';
		char *slash = strrchr(exe, '/');
		if (slash) {
			*slash = '\0';
			char buf[PATH_MAX + 32];
			snprintf(buf, sizeof buf, "%s/lib", exe);
			if (is_dir(buf))
				dirs[n++] = arena_strndup(a, buf, strlen(buf));
			snprintf(buf, sizeof buf, "%s/../lib/cabby", exe);
			if (is_dir(buf))
				dirs[n++] = arena_strndup(a, buf, strlen(buf));
		}
	}
#ifdef CABBY_PREFIX
	/* where `make install` put it (PREFIX), if it's moved since */
	if (is_dir(CABBY_PREFIX "/lib/cabby"))
		dirs[n++] = CABBY_PREFIX "/lib/cabby";
#endif
	if (is_dir("/usr/local/lib/cabby"))
		dirs[n++] = "/usr/local/lib/cabby";
	if (is_dir("/usr/lib/cabby"))
		dirs[n++] = "/usr/lib/cabby";
	dirs[n] = NULL;
	return dirs;
}

int bind_main(int argc, char **argv);   /* bind.c: cabby bind */

int main(int argc, char **argv)
{
	if (argc > 1 && strcmp(argv[1], "bind") == 0)
		return bind_main(argc - 1, argv + 1);   /* cabby bind: a C library's headers, as Cabby declarations */
	Mode mode = MODE_NONE;
	const char *path = NULL;
	const char *output = NULL;
	bool emit_llvm = false;
	int opt_level = 2;
	bool checked = false;
	bool wasm = false;
	bool android = false;
	const char *app_name = NULL, *app_id = NULL, *app_version = NULL, *app_opens = NULL, *app_shared = NULL;
	bool app_all_files = false, app_home = false, app_browser = false, app_sms = false, app_installer = false, app_link = false, app_dialer = false, app_assist = false, library = false;
	bool release = false;
	int prog_argc = 0;
	char **prog_argv = NULL;

#ifdef __wasi__
	/* (WebAssembly has no folder it was started in: the page, or
	 * wasm/run-node.mjs, says which, for relative paths) */
	const char *here = getenv("CABBY_CWD");
	if (here && *here && chdir(here) != 0)
		fprintf(stderr, "cabby: can't change to '%s'\n", here);
#endif
	/* what Cabby's libraries need from the system, and getting it */
	if (argc >= 2 && strcmp(argv[1], "--missing") == 0) {
		Arena pa;
		arena_init(&pa);
		int rc = packages_missing(argc >= 3 ? argv[2] : NULL, library_dirs(&pa));
		arena_free(&pa);
		return rc;
	}
	if (argc >= 2 && strcmp(argv[1], "--get") == 0) {
		Arena pa;
		arena_init(&pa);
		const char **names = arena_alloc(&pa, sizeof(char *) * (size_t)(argc + 1));
		int n = 0, yes = 0;
		for (int i = 2; i < argc; i++) {
			if (strcmp(argv[i], "-y") == 0 || strcmp(argv[i], "--yes") == 0)
				yes = 1;
			else
				names[n++] = argv[i];
		}
		int rc = packages_get(names, n, library_dirs(&pa), yes);
		arena_free(&pa);
		return rc;
	}
	for (int i = 1; i < argc; i++) {
		const char *a = argv[i];
		Mode m = MODE_NONE;
		if (mode == MODE_COMPILE && strcmp(a, "-o") == 0 && i + 1 < argc) {
			output = argv[++i];
			continue;
		}
		if (mode == MODE_COMPILE && strcmp(a, "--emit-llvm") == 0) {
			emit_llvm = true;
			continue;
		}
		if (mode == MODE_COMPILE && strcmp(a, "--checked") == 0) {
			checked = true;
			continue;
		}
		if (mode == MODE_COMPILE && strcmp(a, "--wasm") == 0) {
			wasm = true;
			type_ptr_size = 4;   /* (wasm32: before the program is checked, which lays out its structs) */
			continue;
		}
		if (mode == MODE_COMPILE && strcmp(a, "--android") == 0) {
			android = true;
			parsing_for_android = true;
			continue;
		}
		if (mode == MODE_COMPILE && strcmp(a, "--app-name") == 0 && i + 1 < argc) {
			app_name = argv[++i];
			continue;
		}
		if (mode == MODE_COMPILE && strcmp(a, "--app-id") == 0 && i + 1 < argc) {
			app_id = argv[++i];
			continue;
		}
		if (mode == MODE_COMPILE && strcmp(a, "--app-version") == 0 && i + 1 < argc) {
			app_version = argv[++i];
			continue;
		}
		if (mode == MODE_COMPILE && strcmp(a, "--app-all-files") == 0) {
			app_all_files = true;
			continue;
		}
		if (mode == MODE_COMPILE && strcmp(a, "--app-opens") == 0 && i + 1 < argc) {
			app_opens = argv[++i];
			continue;
		}
		if (mode == MODE_COMPILE && strcmp(a, "--app-home") == 0) {
			app_home = true;
			continue;
		}
		if (mode == MODE_COMPILE && strcmp(a, "--app-browser") == 0) {
			app_browser = true;
			continue;
		}
		if (mode == MODE_COMPILE && strcmp(a, "--app-sms") == 0) {
			app_sms = true;
			continue;
		}
		if (mode == MODE_COMPILE && strcmp(a, "--app-link") == 0) {
			app_link = true;
			continue;
		}
		if (strcmp(a, "--library") == 0) {
			library = true;
			sema_library = true;
			continue;
		}
		if (mode == MODE_COMPILE && strcmp(a, "--app-assist") == 0) {
			app_assist = true;
			continue;
		}
		if (mode == MODE_COMPILE && strcmp(a, "--app-dialer") == 0) {
			app_dialer = true;
			continue;
		}
		if (mode == MODE_COMPILE && strcmp(a, "--app-installer") == 0) {
			app_installer = true;
			continue;
		}
		if (mode == MODE_COMPILE && strcmp(a, "--app-shared") == 0 && i + 1 < argc) {
			app_shared = argv[++i];
			continue;
		}
		if (mode == MODE_COMPILE && strcmp(a, "--release") == 0) {
			release = true;
			continue;
		}
		if (mode == MODE_COMPILE && a[0] == '-' && a[1] == 'O' && a[2] >= '0' && a[2] <= '3' && !a[3]) {
			opt_level = a[2] - '0';
			continue;
		}
		if (path) {
			/* everything after the source file belongs to the program */
			prog_argc = argc - i;
			prog_argv = argv + i;
			break;
		}
		if (strcmp(a, "--help") == 0 || strcmp(a, "-h") == 0) {
			usage(stdout);
			return 0;
		} else if (strcmp(a, "--version") == 0 || strcmp(a, "-v") == 0) {
			printf("Cabby %s (%s)\n%s\n%s; \"cabby --license\" for details.\n",
			       CABBY_VERSION, CABBY_VERSION_DATE, CABBY_COPYRIGHT, CABBY_WARRANTY);
			return 0;
		} else if (strcmp(a, "--license") == 0) {
			fputs(CABBY_LICENSE_TEXT, stdout);
			return 0;
		} else if (strcmp(a, "--interpret") == 0) m = MODE_INTERPRET;   /* the default; still accepted */
		else if (strcmp(a, "--compile") == 0 || strcmp(a, "-c") == 0) m = MODE_COMPILE;
		else if (strcmp(a, "--check") == 0)       m = MODE_CHECK;
		else if (strcmp(a, "--style") == 0)       m = MODE_STYLE;
		else if (strcmp(a, "--dump-ast") == 0)    m = MODE_AST;
		else if (strcmp(a, "--dump-tokens") == 0) m = MODE_TOKENS;
		else if (strcmp(a, "-o") == 0 && i + 1 < argc) {
			output = argv[++i];
			continue;
		} else if (a[0] == '-' && a[1]) {
			fprintf(stderr, "cabby: unknown option '%s'\n", a);
			usage(stderr);
			return 2;
		} else {
			path = a;
			continue;
		}
		if (mode != MODE_NONE) {
			fprintf(stderr, "cabby: choose exactly one mode\n");
			return 2;
		}
		mode = m;
	}
	if (!path) {
		if (mode != MODE_NONE || output) {
			usage(stderr);
			return 2;
		}
		Arena la;
		arena_init(&la);
		int rc = repl_main(library_dirs(&la));
		arena_free(&la);
		return rc;
	}
	if (mode == MODE_NONE)
		mode = MODE_INTERPRET;

	Arena arena;
	arena_init(&arena);
	int rc = 0;
	Program *prog = NULL;

	if (mode == MODE_TOKENS) {
		rc = dump_tokens(&arena, path);
		goto done;
	}

	prog = parse_program(&arena, path, library_dirs(&arena));
	if (library && !diag_error_count())
		parse_add_library_makers(prog);
	if (diag_error_count()) {
		rc = 1;
		goto done;
	}
	if (mode == MODE_AST) {
		ast_print_program(stdout, prog);
		goto done;
	}

	/* (before the checker, which rewrites calls) */
	int bad_calls = mode == MODE_STYLE ? style_calls(prog) : 0;

	Sema sema;
	if (!sema_check(&arena, prog, &sema)) {
		rc = 1;
		goto done;
	}

	switch (mode) {
	case MODE_CHECK:
		break;
	case MODE_STYLE: {
		int n = style_check(prog);
		if (n && bad_calls)
			fprintf(stderr, "%d name%s and %d call%s to change\n", n, n == 1 ? "" : "s", bad_calls,
				bad_calls == 1 ? "" : "s");
		else if (n)
			fprintf(stderr, "%d name%s to change\n", n, n == 1 ? "" : "s");
		else if (bad_calls)
			fprintf(stderr, "%d call%s to change\n", bad_calls, bad_calls == 1 ? "" : "s");
		rc = n || bad_calls ? 1 : 0;
		break;
	}
	case MODE_INTERPRET: {
		/* the program sees its source path as argv[0], then its own arguments */
		char **pv = malloc(sizeof(char *) * (size_t)(prog_argc + 2));
		pv[0] = (char *)path;
		for (int i = 0; i < prog_argc; i++)
			pv[i + 1] = prog_argv[i];
		pv[prog_argc + 1] = NULL;
		rc = interpret(&sema, prog_argc + 1, pv);
		free(pv);
		break;
	}
	case MODE_COMPILE: {
		CompileOptions co = { output, emit_llvm, opt_level, library_dirs(&arena), checked, wasm, android, app_name, app_id, app_version, release, app_opens, app_all_files, app_shared, app_home, app_browser, app_sms, app_installer, app_link, app_dialer, app_assist, library };
		rc = compile_program(&sema, path, &co);
		break;
	}
	default:
		break;
	}

done:
	if (diag_error_count() > 0)
		fprintf(stderr, "%d error%s\n", diag_error_count(), diag_error_count() == 1 ? "" : "s");
	if (prog)
		for (int i = 0; i < prog->files.len; i++)
			free(prog->files.items[i].src);
	arena_free(&arena);
	return rc;
}
