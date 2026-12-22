/* packages.h — what the system needs for Cabby's libraries, and getting it
 * (packages.c): cabby --missing and cabby --get, and the interactive
 * session's cabby.missing and cabby.get. */
#ifndef CABBY_PACKAGES_H
#define CABBY_PACKAGES_H

/* a table of what's here and what isn't, for the program's libraries
 * (prog: NULL for all of them); 1 if something's missing */
int packages_missing(const char *prog, const char *const *lib_dirs);

/* what's missing installed, after asking (yes: without), for a program
 * (what[0] a .cby file), or the needs or libraries named (none: all but
 * the optional ones); then Cabby built again, if a library built into it
 * needed it */
int packages_get(const char *const *what, int n, const char *const *lib_dirs, int yes);

#endif
