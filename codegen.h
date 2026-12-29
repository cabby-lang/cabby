/* codegen.h — LLVM IR generation for `cabby --compile`.
 *
 * The program (already checked by sema) is lowered to one textual LLVM IR
 * module, which clang then compiles and links with the Cabby runtime
 * (libcabbyrt.a) and libm.
 *
 * Lowering
 *  - Scalars (bool, integers, floats, borrows, object handles) live in SSA
 *    registers; bool is i1 in registers and i8 in memory.
 *  - str = { ptr data, i64 len } with bit 62 of len marking a static
 *    literal; slice = { ptr data, i64 len }; structs are LLVM structs with C
 *    layout; unions are byte blobs; arrays are [N x T]. These aggregates live
 *    in memory and are moved/copied with memcpy.
 *  - An object is a pointer to a heap block { ptr classinfo, B0, B1, ... }
 *    with one sub-struct per class in its layout, so a class's fields have
 *    the same offsets inside every subclass. classinfo = { vtable, block
 *    offsets, size }: virtual calls index the vtable, and field access
 *    through a borrow of a base class adds the dynamic block offset.
 *  - Every local that needs dropping has a drop flag. Every exit from a
 *    scope (falling off, return, break, continue, goto) emits the drops for
 *    the scopes it leaves. Statement temporaries are dropped at the end of
 *    their statement. Each object class has a drop function that runs the
 *    destructors from most derived to base-most, drops the fields, and
 *    frees the block.
 *  - Failure checks (division, shifts, bounds) are inline compares whose
 *    cold path calls the same runtime check the interpreter uses, so panic
 *    messages are identical.
 */
#ifndef CODEGEN_H
#define CODEGEN_H

#include <stdbool.h>
#include <stdio.h>

#include "sema.h"

typedef struct CompileOptions {
	const char *output;            /* executable (or .ll with emit_llvm) */
	bool emit_llvm;                /* write the IR instead of building */
	int opt_level;                 /* passed to clang as -O<n> */
	const char *const *lib_dirs;   /* where libcabbyrt.a lives */
	bool checked;                  /* --checked: built with AddressSanitizer */
	bool wasm;                     /* --wasm: built for WebAssembly (a .wasm, for a browser) */
	bool android;                  /* --android: an Android app (a .apk) */
	const char *app_name;          /* --app-name: the app's name on the phone */
	const char *app_id;            /* --app-id: its id (org.cabby.hello) */
	const char *app_version;       /* --app-version: 1.2.0 (versionName; versionCode 10200) */
	bool release;                  /* --release: signed with a key of one's own, not the debug key */
	const char *app_opens;         /* --app-opens: the kinds of file it opens ("application/pdf"), for "Open with" */
	bool app_all_files;            /* --app-all-files: it may see every file on the phone (a file browser) */
	const char *app_shared;        /* --app-shared: the kinds of file it takes from Android's Share (photos, or every kind), one or several */
	bool app_home;                 /* --app-home: a home screen (Android's launcher), offered when Home's pressed */
	bool app_browser;              /* --app-browser: a web browser, which can be the phone's default */
	bool app_sms;                  /* --app-sms: a messages app, which can be the phone's default SMS app */
	bool app_installer;            /* --app-installer: offered for an .apk, and it may install it (desktop.install) */
	bool app_link;                 /* --app-link: a computer on the same Wi-Fi reaches its texts and calls (the link library) */
	bool app_dialer;               /* --app-dialer: can be the phone's default phone app, with its own call screen (CabbyInCall) */
	bool app_assist;               /* --app-assist: can be the phone's digital assistant app (opened by holding Home) */
	bool library;                  /* --library: a library of the program's functions (libcabby<name>.so, .a, <name>.hby) */
} CompileOptions;

/* Writes the LLVM IR module for the program. */
void codegen_emit(Sema *S, FILE *out);

/* (android.c) the program as an Android app, out_name */
int compile_android(Sema *S, const char *src_path, const CompileOptions *opt, const char *out_name);

/* Generates IR and builds an executable. Returns 0 on success. */
int compile_program(Sema *S, const char *src_path, const CompileOptions *opt);

#endif
