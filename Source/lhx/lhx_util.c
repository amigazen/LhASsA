/*
 * SPDX-License-Identifier: BSD-2-Clause
 *
 * Copyright (c) 2026 amigazen project
 *
 * lhx_util.c - AmigaDOS / utility.library helpers for LhX.
 */

#include <exec/types.h>
#include <exec/execbase.h>
#include <exec/memory.h>
#include <exec/tasks.h>
#include <dos/dos.h>
#include <dos/dosasl.h>
#include <dos/datetime.h>
#include <proto/exec.h>
#include <proto/dos.h>
#include <proto/utility.h>
#include <string.h>

#include "lhx_internal.h"

extern struct ExecBase *SysBase;
extern struct DosLibrary *DOSBase;
extern struct Library *UtilityBase;

#define LHX_PATTERN_BUF 512
#ifndef ERROR_BREAK
#define ERROR_BREAK 304
#endif

static BPTR lhx_dbg_out(void)
{
    BPTR fh;

    fh = ErrorOutput();
    if (fh == (BPTR)NULL) {
        fh = Output();
    }
    return fh;
}

void lhx_dbg_s(STRPTR label, STRPTR value)
{
#if LHX_DEBUG
    BPTR fh;

    fh = lhx_dbg_out();
    Printf("LhX DBG: %s=", (LONG)label);
    if (value) {
        Printf("%s\n", (LONG)value);
    } else {
        Printf("(null)\n", 0);
    }
    Flush(fh);
#else
    (void)label;
    (void)value;
#endif
}

void lhx_dbg_l(STRPTR label, LONG value)
{
#if LHX_DEBUG
    BPTR fh;

    fh = lhx_dbg_out();
    Printf("LhX DBG: %s=%ld\n", (LONG)label, value);
    Flush(fh);
#else
    (void)label;
    (void)value;
#endif
}

void lhx_dbg_ll(STRPTR label, LONG a, LONG b)
{
#if LHX_DEBUG
    BPTR fh;

    fh = lhx_dbg_out();
    Printf("LhX DBG: %s %ld %ld\n", (LONG)label, a, b);
    Flush(fh);
#else
    (void)label;
    (void)a;
    (void)b;
#endif
}

void lhx_dbg_dump_args(struct LhxArgs *args)
{
#if LHX_DEBUG
    LONG i;

    if (!args) {
        lhx_dbg_s((STRPTR)"args", (STRPTR)"(null)");
        return;
    }
    lhx_dbg_s((STRPTR)"dump", (STRPTR)"--- args ---");
    lhx_dbg_s((STRPTR)"archive", args->archive);
    lhx_dbg_s((STRPTR)"destdir", args->destdir);
    lhx_dbg_l((STRPTR)"list", (LONG)args->list);
    lhx_dbg_l((STRPTR)"extract", (LONG)args->extract);
    lhx_dbg_l((STRPTR)"extractflat", (LONG)args->extractflat);
    lhx_dbg_l((STRPTR)"test", (LONG)args->test);
    lhx_dbg_l((STRPTR)"print", (LONG)args->print);
    lhx_dbg_l((STRPTR)"add", (LONG)args->add);
    lhx_dbg_l((STRPTR)"quiet", (LONG)args->quiet);
    lhx_dbg_l((STRPTR)"force", (LONG)args->force);
    lhx_dbg_l((STRPTR)"nopaths", (LONG)args->nopaths);
    if (!args->files) {
        lhx_dbg_s((STRPTR)"files", (STRPTR)"(null, match all)");
    } else if (!args->files[0]) {
        lhx_dbg_s((STRPTR)"files", (STRPTR)"(empty, match all)");
    } else {
        for (i = 0; args->files[i] != NULL; i++) {
            lhx_dbg_s((STRPTR)"files[]", args->files[i]);
        }
    }
    lhx_dbg_s((STRPTR)"dump", (STRPTR)"--- end ---");
#else
    (void)args;
#endif
}

void lhx_print_error(STRPTR msg, LONG code)
{
    if (!msg) {
        return;
    }
    if (code) {
        Printf("LhX: %s (IoErr %ld)\n", (LONG)msg, code);
    } else {
        Printf("LhX: %s\n", (LONG)msg);
    }
    Flush(Output());
}

void lhx_print_usage(void)
{
    /* Never dump a short synopsis; full text is LhX HELP (.help file). */
    Printf("LhX: type LhX HELP for documentation.\n", 0);
    Flush(Output());
}

/*
 * True when pattern contains AmigaDOS wildcards (ParsePatternNoCase > 0).
 */
int lhx_is_wild_pattern(STRPTR pattern)
{
    UBYTE parsed[LHX_PATTERN_BUF];
    LONG wild;

    if (!pattern || !pattern[0]) {
        return 0;
    }
    wild = ParsePatternNoCase(pattern, parsed, (LONG)sizeof(parsed));
    return (wild > 0) ? 1 : 0;
}

static void lhx_format_prot(LONG prot, char *out)
{
    static const char tpl[9] = "hsparwed";
    LONG i;

    for (i = 0; i < 8; i++) {
        out[i] = tpl[i];
    }
    out[8] = '\0';
    for (i = 0; i < 8; i++) {
        if ((prot & (1L << (7 - i))) ==
            ((i < 4) ? 0L : (1L << (7 - i)))) {
            out[i] = '-';
        }
    }
}

void lhx_list_entry(struct LhxArgs *args, struct FileInfoBlock *fib)
{
    char datebuf[16];
    char timebuf[16];
    char prot[9];
    struct DateTime dt;

    if (!fib) {
        return;
    }
    if (args && args->quiet) {
        Printf("%s\n", (LONG)fib->fib_FileName);
        return;
    }
    lhx_format_prot(fib->fib_Protection, prot);
    datebuf[0] = '\0';
    timebuf[0] = '\0';
    dt.dat_Stamp = fib->fib_Date;
    dt.dat_Format = FORMAT_DOS;
    dt.dat_Flags = 0;
    dt.dat_StrDay = NULL;
    dt.dat_StrDate = datebuf;
    dt.dat_StrTime = timebuf;
    if (!DateToStr(&dt)) {
        Strncpy((STRPTR)datebuf, (STRPTR)"<invalid>", (LONG)sizeof(datebuf));
        Strncpy((STRPTR)timebuf, (STRPTR)"<invalid>", (LONG)sizeof(timebuf));
    }
    if (fib->fib_DirEntryType > 0) {
        Printf("%-24s %7s %s %-9s %s",
            (LONG)fib->fib_FileName, (LONG)"Dir", (LONG)prot,
            (LONG)datebuf, (LONG)timebuf);
    } else if (fib->fib_Size == 0) {
        Printf("%-24s %7s %s %-9s %s",
            (LONG)fib->fib_FileName, (LONG)"empty", (LONG)prot,
            (LONG)datebuf, (LONG)timebuf);
    } else {
        Printf("%-24s %7ld %s %-9s %s",
            (LONG)fib->fib_FileName, fib->fib_Size, (LONG)prot,
            (LONG)datebuf, (LONG)timebuf);
    }
    if (fib->fib_Comment[0]) {
        Printf("\n: %s", (LONG)fib->fib_Comment);
    }
    Printf("\n", 0);
}

void lhx_list_total(LONG files, LONG blocks)
{
    Printf("\nTOTAL: %ld ", files);
    if (files == 1) {
        Printf("file - ", 0);
    } else {
        Printf("files - ", 0);
    }
    Printf("%ld ", blocks);
    if (blocks == 1) {
        Printf("block used\n", 0);
    } else {
        Printf("blocks used\n", 0);
    }
    Flush(Output());
}

void lhx_work_start(struct LhxArgs *args, STRPTR name)
{
    if (!args || args->quiet || !name) {
        return;
    }
    Printf("%s\t- ", (LONG)name);
    Flush(Output());
}

void lhx_work_done(struct LhxArgs *args, LONG test_mode)
{
    if (!args || args->quiet) {
        return;
    }
    if (test_mode) {
        Printf("Tested  \n", 0);
    } else {
        Printf("Melted  \n", 0);
    }
    Flush(Output());
}

void lhx_add_line(struct LhxArgs *args, STRPTR name)
{
    if (!args || args->quiet || !name) {
        return;
    }
    Printf("ADD %s\n", (LONG)name);
    Flush(Output());
}

int lhx_name_matches(STRPTR pattern, STRPTR name)
{
    UBYTE parsed[LHX_PATTERN_BUF];
    LONG wild;
    LONG matched;
    STRPTR leaf;

    if (!name) {
#if LHX_DEBUG
        lhx_dbg_s((STRPTR)"match", (STRPTR)"name is null");
#endif
        return 0;
    }
    if (!pattern || !pattern[0]) {
#if LHX_DEBUG
        lhx_dbg_s((STRPTR)"match", (STRPTR)"no pattern, accept");
#endif
        return 1;
    }
    /* Match-all patterns; ParsePatternNoCase treats '*' differently by OS rev. */
    if ((pattern[0] == '*' && pattern[1] == '\0')
        || (pattern[0] == '#' && pattern[1] == '?' && pattern[2] == '\0')) {
#if LHX_DEBUG
        lhx_dbg_s((STRPTR)"match-all", pattern);
#endif
        return 1;
    }
    if (Stricmp(pattern, name) == 0) {
#if LHX_DEBUG
        lhx_dbg_s((STRPTR)"match Stricmp", name);
#endif
        return 1;
    }
    leaf = FilePart(name);
    if (leaf != NULL && leaf != name && Stricmp(pattern, leaf) == 0) {
        return 1;
    }
    wild = ParsePatternNoCase(pattern, parsed, (LONG)sizeof(parsed));
    if (wild == -1) {
#if LHX_DEBUG
        lhx_dbg_s((STRPTR)"ParsePatternNoCase fail pat", pattern);
        lhx_dbg_s((STRPTR)"ParsePatternNoCase fail name", name);
#endif
        return 0;
    }
    matched = MatchPatternNoCase(parsed, name) ? 1 : 0;
    if (!matched && leaf != NULL && leaf != name) {
        matched = MatchPatternNoCase(parsed, leaf) ? 1 : 0;
    }
#if LHX_DEBUG
    if (!matched) {
        lhx_dbg_s((STRPTR)"no match pat", pattern);
        lhx_dbg_s((STRPTR)"no match name", name);
    } else {
        lhx_dbg_s((STRPTR)"matched", name);
    }
#endif
    return matched;
}

int lhx_any_selected(STRPTR name, STRPTR *patterns)
{
    LONG i;

    if (!patterns || !patterns[0]) {
        return 1;
    }
    for (i = 0; patterns[i] != NULL; i++) {
        if (lhx_name_matches(patterns[i], name)) {
            return 1;
        }
    }
#if LHX_DEBUG
    lhx_dbg_s((STRPTR)"any_selected reject", name);
#endif
    return 0;
}

int lhx_check_break(void)
{
    if (SetSignal(0L, SIGBREAKF_CTRL_C) & SIGBREAKF_CTRL_C) {
        return 1;
    }
    return 0;
}

/*
 * Growable, NULL-terminated list of heap-allocated path strings used by
 * lhx_expand_file_args.  ptrs[cap] is always reserved for the terminator
 * (the array is allocated MEMF_CLEAR so unused slots are NULL).
 */
struct lhx_flist {
    STRPTR *ptrs;
    LONG n;
    LONG cap;
};

/* Deepest drawer nesting we will descend into (guards link cycles). */
#define LHX_MAX_DEPTH 48

/* Append a copy of path to the list.  Returns 1 on success, 0 if no memory. */
static int lhx_flist_add(struct lhx_flist *fl, STRPTR path)
{
    STRPTR copy;
    STRPTR *grown;
    LONG ncap;
    LONG len;
    LONG j;

    if (fl->n >= fl->cap) {
        ncap = (fl->cap == 0) ? 64 : fl->cap * 2;
        grown = (STRPTR *)AllocVec(
            (ULONG)(ncap + 1) * (ULONG)sizeof(STRPTR),
            MEMF_PUBLIC | MEMF_CLEAR);
        if (grown == NULL) {
            return 0;
        }
        for (j = 0; j < fl->n; j++) {
            grown[j] = fl->ptrs[j];
        }
        if (fl->ptrs != NULL) {
            FreeVec(fl->ptrs);
        }
        fl->ptrs = grown;
        fl->cap = ncap;
    }
    len = 0;
    while (path[len] != '\0') {
        len++;
    }
    copy = (STRPTR)AllocVec((ULONG)len + 1UL, MEMF_PUBLIC);
    if (copy == NULL) {
        return 0;
    }
    CopyMem((APTR)path, (APTR)copy, (ULONG)len + 1UL);
    fl->ptrs[fl->n] = copy;
    fl->n++;
    fl->ptrs[fl->n] = NULL;
    return 1;
}

/* Release a list returned by lhx_expand_file_args.  NULL is ignored. */
void lhx_free_file_list(STRPTR *list)
{
    LONG i;

    if (list == NULL) {
        return;
    }
    for (i = 0; list[i] != NULL; i++) {
        FreeVec(list[i]);
    }
    FreeVec(list);
}

/*
 * Return 1 if path names a drawer (or volume root) we may descend into.
 * Soft links are not followed.
 */
static int lhx_is_drawer(STRPTR path, struct FileInfoBlock *fib)
{
    BPTR lock;
    int result;

    result = 0;
    lock = Lock(path, ACCESS_READ);
    if (lock != (BPTR)NULL) {
        if (Examine(lock, fib) && fib->fib_DirEntryType > 0 &&
                fib->fib_DirEntryType != ST_SOFTLINK) {
            result = 1;
        }
        UnLock(lock);
    }
    return result;
}

/*
 * Recursively add every file under drawer dir (depth-first, directory
 * order).  Child paths are built as dir/name so the stored member names
 * keep the folder the user typed.  Buffers live on the heap because the
 * Amiga stack is small.  Returns 1 to continue, 0 on a fatal condition
 * (out of memory or Ctrl-C), with *err set.  Unreadable drawers are
 * reported and skipped.
 */
static int lhx_walk_drawer(struct lhx_flist *fl, STRPTR dir, LONG depth,
    LONG *err)
{
    BPTR lock;
    struct FileInfoBlock *fib;
    STRPTR child;
    LONG more;
    int rc;

    if (depth > LHX_MAX_DEPTH) {
        lhx_print_error((STRPTR)"drawers nested too deeply", 0);
        return 1;
    }
    lock = Lock(dir, ACCESS_READ);
    if (lock == (BPTR)NULL) {
        lhx_print_error(dir, IoErr());
        return 1;
    }
    fib = (struct FileInfoBlock *)AllocMem(
        (ULONG)sizeof(struct FileInfoBlock), MEMF_PUBLIC | MEMF_CLEAR);
    child = (STRPTR)AllocVec((ULONG)LHX_PATH_LEN, MEMF_PUBLIC);
    if (fib == NULL || child == NULL) {
        if (fib != NULL) {
            FreeMem(fib, (ULONG)sizeof(struct FileInfoBlock));
        }
        if (child != NULL) {
            FreeVec(child);
        }
        UnLock(lock);
        *err = ERROR_NO_FREE_STORE;
        return 0;
    }

    rc = 1;
    if (Examine(lock, fib) && fib->fib_DirEntryType > 0) {
        more = ExNext(lock, fib);
        while (more) {
            if (lhx_check_break()) {
                *err = ERROR_BREAK;
                rc = 0;
                break;
            }
            if (!lhx_path_join(child, LHX_PATH_LEN, dir,
                    (STRPTR)fib->fib_FileName)) {
                lhx_print_error((STRPTR)fib->fib_FileName,
                    ERROR_BUFFER_OVERFLOW);
            } else if (fib->fib_DirEntryType < 0) {
                if (!lhx_flist_add(fl, child)) {
                    *err = ERROR_NO_FREE_STORE;
                    rc = 0;
                    break;
                }
            } else if (fib->fib_DirEntryType == ST_USERDIR) {
                if (!lhx_walk_drawer(fl, child, depth + 1, err)) {
                    rc = 0;
                    break;
                }
            }
            more = ExNext(lock, fib);
        }
    }

    FreeVec(child);
    FreeMem(fib, (ULONG)sizeof(struct FileInfoBlock));
    UnLock(lock);
    return rc;
}

/*
 * Expand FILES args with AmigaDOS wildcards (MatchFirst/MatchNext).
 * Non-wild paths are kept as given.  When recurse is non-zero, a drawer
 * named literally (SYS/C) or matched by a wildcard (SYS/#?) is replaced
 * by every file beneath it; otherwise drawers are skipped.  Returns a
 * NULL-terminated list the caller must release with lhx_free_file_list,
 * or NULL on failure (*err set).
 */
STRPTR *lhx_expand_file_args(STRPTR *patterns, LONG recurse, LONG *err)
{
    struct lhx_flist fl;
    LONG i;
    LONG wild;
    LONG merr;
    LONG type;
    LONG werr;
    int ok;
    UBYTE parsed[LHX_PATTERN_BUF];
    struct AnchorPath *ap;
    struct FileInfoBlock *fib;
    STRPTR name;
    ULONG apsize;

    if (err) {
        *err = 0;
    }
    fl.ptrs = NULL;
    fl.n = 0;
    fl.cap = 0;
    werr = 0;
    if (!patterns) {
        return (STRPTR *)AllocVec((ULONG)sizeof(STRPTR),
            MEMF_PUBLIC | MEMF_CLEAR);
    }

    apsize = (ULONG)sizeof(struct AnchorPath) + (ULONG)LHX_PATH_LEN;
    ap = (struct AnchorPath *)AllocVec(apsize, MEMF_PUBLIC | MEMF_CLEAR);
    fib = (struct FileInfoBlock *)AllocMem(
        (ULONG)sizeof(struct FileInfoBlock), MEMF_PUBLIC | MEMF_CLEAR);
    if (ap == NULL || fib == NULL) {
        if (ap != NULL) {
            FreeVec(ap);
        }
        if (fib != NULL) {
            FreeMem(fib, (ULONG)sizeof(struct FileInfoBlock));
        }
        if (err) {
            *err = ERROR_NO_FREE_STORE;
        }
        lhx_print_error((STRPTR)"out of memory", 0);
        return NULL;
    }
    ap->ap_BreakBits = SIGBREAKF_CTRL_C;
    ap->ap_Strlen = (WORD)LHX_PATH_LEN;

    ok = 1;
    for (i = 0; ok && patterns[i] != NULL; i++) {
        if (lhx_check_break()) {
            werr = ERROR_BREAK;
            ok = 0;
            break;
        }

        wild = ParsePatternNoCase(patterns[i], parsed, (LONG)sizeof(parsed));
        if (wild <= 0) {
            /* Literal path (or parse error treated as literal). */
            if (recurse && lhx_is_drawer(patterns[i], fib)) {
                if (!lhx_walk_drawer(&fl, patterns[i], 0, &werr)) {
                    ok = 0;
                }
            } else if (!lhx_flist_add(&fl, patterns[i])) {
                werr = ERROR_NO_FREE_STORE;
                ok = 0;
            }
            continue;
        }

        merr = MatchFirst(patterns[i], ap);
        while (ok && merr == 0) {
            if (lhx_check_break()) {
                werr = ERROR_BREAK;
                ok = 0;
                break;
            }
            if (ap->ap_Buf[0] != '\0') {
                name = (STRPTR)ap->ap_Buf;
            } else {
                name = (STRPTR)ap->ap_Info.fib_FileName;
            }
            type = ap->ap_Info.fib_DirEntryType;
            if (type < 0) {
                if (!lhx_flist_add(&fl, name)) {
                    werr = ERROR_NO_FREE_STORE;
                    ok = 0;
                    break;
                }
            } else if (recurse && type > 0 && type != ST_SOFTLINK) {
                if (!lhx_walk_drawer(&fl, name, 0, &werr)) {
                    ok = 0;
                    break;
                }
            }
            merr = MatchNext(ap);
        }
        MatchEnd(ap);
        if (ok && merr != ERROR_NO_MORE_ENTRIES && merr != 0) {
            /*
             * No match for this pattern is a warning for ADD; keep going
             * so other patterns still expand.
             */
            if (merr != ERROR_OBJECT_NOT_FOUND) {
                lhx_print_error(patterns[i], merr);
            }
        }
        /* Reset anchor for next pattern. */
        memset(ap, 0, (size_t)apsize);
        ap->ap_BreakBits = SIGBREAKF_CTRL_C;
        ap->ap_Strlen = (WORD)LHX_PATH_LEN;
    }

    FreeVec(ap);
    FreeMem(fib, (ULONG)sizeof(struct FileInfoBlock));

    if (!ok) {
        lhx_free_file_list(fl.ptrs);
        if (err) {
            *err = werr;
        }
        if (werr == ERROR_BREAK) {
            Printf("LhX: *** Break\n", 0);
            Flush(Output());
        } else if (werr == ERROR_NO_FREE_STORE) {
            lhx_print_error((STRPTR)"out of memory", 0);
        }
        return NULL;
    }
    if (fl.n == 0) {
        lhx_free_file_list(fl.ptrs);
        if (err) {
            *err = ERROR_OBJECT_NOT_FOUND;
        }
        lhx_print_error((STRPTR)"no files matched", 0);
        return NULL;
    }
    return fl.ptrs;
}

/*
 * Last path component of an Amiga or archive path.  Scans '/', '\\', and
 * ':' itself -- FilePart() ignores '\\', so MS-DOS LHA names would keep
 * their full path under NOPATHS/EXTRACTFLAT if we relied on it alone.
 */
int lhx_basename(STRPTR path, STRPTR out, LONG outlen)
{
    STRPTR p;
    STRPTR start;
    STRPTR end;
    LONG i;
    LONG n;

    if (!path || !out || outlen <= 0) {
        return 0;
    }
    end = path;
    while (end[0] != '\0') {
        end++;
    }
    while (end > path && (end[-1] == '/' || end[-1] == '\\')) {
        end--;
    }
    if (end == path) {
        out[0] = '\0';
        return 1;
    }
    start = path;
    for (p = path; p < end; p++) {
        if (*p == '/' || *p == '\\' || *p == ':') {
            start = p + 1;
        }
    }
    n = (LONG)(end - start);
    if (n >= outlen) {
        n = outlen - 1;
    }
    for (i = 0; i < n; i++) {
        out[i] = start[i];
    }
    out[n] = '\0';
    return 1;
}

/*
 * Count Amiga path components (split on '/' and ':').
 */
static LONG lhx_component_count(STRPTR path)
{
    LONG n;
    LONG in_comp;
    STRPTR p;

    n = 0;
    in_comp = 0;
    if (!path) {
        return 0;
    }
    for (p = path; *p != '\0'; p++) {
        if (*p == '/' || *p == ':') {
            if (in_comp) {
                n++;
                in_comp = 0;
            }
        } else {
            in_comp = 1;
        }
    }
    if (in_comp) {
        n++;
    }
    return n;
}

/*
 * True if path names a volume (contains ':').
 */
static int lhx_path_has_volume(STRPTR path)
{
    STRPTR p;

    if (!path) {
        return 0;
    }
    for (p = path; *p != '\0'; p++) {
        if (*p == ':') {
            return 1;
        }
    }
    return 0;
}

/*
 * Replace the first ':' with '/' (archive member names cannot use ':').
 */
static void lhx_colon_to_slash(STRPTR s)
{
    LONG i;

    if (!s) {
        return;
    }
    for (i = 0; s[i] != '\0'; i++) {
        if (s[i] == ':') {
            s[i] = '/';
            return;
        }
    }
}

/*
 * Pointer to the start of the last n '/' -separated components, or path
 * if there are fewer than n-1 separators.
 */
static STRPTR lhx_tail_components(STRPTR path, LONG n)
{
    LONG count;
    STRPTR p;
    LONG len;

    if (!path || n <= 0) {
        return path;
    }
    len = 0;
    while (path[len] != '\0') {
        len++;
    }
    count = 0;
    p = path + len;
    while (p > path) {
        p--;
        if (*p == '/') {
            count++;
            if (count == n) {
                return p + 1;
            }
        }
    }
    return path;
}

/*
 * Fallback when Lock/NameFromLock fails: keep typed spelling, only
 * normalise volume ':' to '/'.
 */
static int lhx_arcname_fallback(STRPTR path, STRPTR out, LONG outlen,
    LONG nopaths)
{
    if (nopaths) {
        return lhx_basename(path, out, outlen);
    }
    Strncpy(out, path, outlen);
    out[outlen - 1] = '\0';
    lhx_colon_to_slash(out);
    return 1;
}

/*
 * Build the archive member name for ADD.
 * Default: path as given (volume ':' -> '/'), with each component's
 * capitalisation taken from the filesystem via NameFromLock.
 * Relative paths keep a relative shape (volume prefix from NameFromLock
 * is stripped to match the component count of the input).
 * NOPATHS: on-disk basename only.
 */
int lhx_make_arcname(STRPTR path, STRPTR out, LONG outlen, LONG nopaths)
{
    BPTR lock;
    char full[LHX_PATH_LEN];
    STRPTR use;
    LONG ncomp;

    if (!path || !out || outlen <= 0) {
        return 0;
    }

    lock = Lock(path, ACCESS_READ);
    if (lock == (BPTR)NULL) {
        return lhx_arcname_fallback(path, out, outlen, nopaths);
    }
    if (!NameFromLock(lock, (STRPTR)full, (LONG)sizeof(full))) {
        UnLock(lock);
        return lhx_arcname_fallback(path, out, outlen, nopaths);
    }
    UnLock(lock);

    lhx_colon_to_slash(full);

    if (lhx_path_has_volume(path)) {
        use = (STRPTR)full;
    } else {
        /* Relative input: keep the same number of trailing components. */
        ncomp = lhx_component_count(path);
        use = lhx_tail_components((STRPTR)full, ncomp);
    }

    if (nopaths) {
        return lhx_basename(use, out, outlen);
    }
    Strncpy(out, use, outlen);
    out[outlen - 1] = '\0';
    return 1;
}

/*
 * Join dest dir + relative member name.  Unlike AddPart(), accepts a
 * multi-component relative name (dir/file) so EXTRACT can recreate
 * stored paths under TO=; NOPATHS callers pass a basename only.
 */
int lhx_path_join(STRPTR out, LONG outlen, STRPTR dir, STRPTR name)
{
    LONG dlen;
    LONG nlen;
    LONG i;
    LONG need_slash;

    if (!out || outlen <= 0 || !name) {
        return 0;
    }
    if (!dir || !dir[0]) {
        Strncpy(out, name, outlen);
        out[outlen - 1] = '\0';
        return 1;
    }
    /* Absolute name (vol:...) replaces the directory. */
    for (i = 0; name[i] != '\0'; i++) {
        if (name[i] == ':' && i > 0) {
            Strncpy(out, name, outlen);
            out[outlen - 1] = '\0';
            return 1;
        }
    }
    dlen = 0;
    while (dir[dlen] != '\0') {
        dlen++;
    }
    nlen = 0;
    while (name[nlen] != '\0') {
        nlen++;
    }
    need_slash = 0;
    if (dlen > 0 && dir[dlen - 1] != ':' && dir[dlen - 1] != '/') {
        need_slash = 1;
    }
    if (dlen + need_slash + nlen + 1 > outlen) {
        return 0;
    }
    for (i = 0; i < dlen; i++) {
        out[i] = dir[i];
    }
    if (need_slash) {
        out[dlen] = '/';
        dlen++;
    }
    for (i = 0; i < nlen; i++) {
        out[dlen + i] = name[i];
    }
    out[dlen + nlen] = '\0';
    return 1;
}

static int lhx_mkdir_chain(STRPTR dirpath)
{
    char buf[512];
    char *p;
    BPTR lock;

    if (!dirpath || !dirpath[0]) {
        return 1;
    }
    Strncpy((STRPTR)buf, dirpath, (LONG)sizeof(buf));
    for (p = buf + 1; *p; p++) {
        if (*p == '/' || *p == '\\') {
            *p = '\0';
            lock = CreateDir((STRPTR)buf);
            if (lock == (BPTR)NULL && IoErr() != ERROR_OBJECT_EXISTS) {
                return 0;
            }
            if (lock != (BPTR)NULL) {
                UnLock(lock);
            }
            *p = '/';
        }
    }
    lock = CreateDir((STRPTR)buf);
    if (lock == (BPTR)NULL && IoErr() != ERROR_OBJECT_EXISTS) {
        return 0;
    }
    if (lock != (BPTR)NULL) {
        UnLock(lock);
    }
    return 1;
}

int lhx_ensure_parent_dir(STRPTR path)
{
    char buf[512];
    STRPTR pp;
    STRPTR p;

    if (!path || !path[0]) {
        return 0;
    }
    Strncpy((STRPTR)buf, path, (LONG)sizeof(buf));
    pp = PathPart((STRPTR)buf);
    if (!pp || pp == (STRPTR)buf) {
        return 1;
    }
    *pp = '\0';
    if (buf[0] == '\0') {
        return 1;
    }
    /*
     * PathPart("vol:file") leaves parent "vol:"; the volume root already
     * exists and CreateDir() on it fails (see dos.doc PathPart example).
     */
    p = (STRPTR)buf;
    while (*p) {
        p++;
    }
    if (p > (STRPTR)buf && *(p - 1) == ':') {
        return 1;
    }
    return lhx_mkdir_chain((STRPTR)buf);
}

LONG lhx_read_file(STRPTR path, APTR *data, LONG *len)
{
    BPTR fh;
    LONG size;
    LONG got;
    APTR buf;

    if (!path || !data || !len) {
        return DOSFALSE;
    }
    *data = NULL;
    *len = 0;
    fh = Open(path, MODE_OLDFILE);
    if (fh == (BPTR)NULL) {
        return DOSFALSE;
    }
    /*
     * AmigaDOS Seek returns the previous position, not the new one.
     * Seek to end, then Seek to start — the second call's return is the size.
     */
    if (Seek(fh, 0L, OFFSET_END) < 0) {
        Close(fh);
        return DOSFALSE;
    }
    size = Seek(fh, 0L, OFFSET_BEGINNING);
    if (size < 0) {
        Close(fh);
        return DOSFALSE;
    }
    if (size == 0) {
        Close(fh);
        *data = NULL;
        *len = 0;
        return DOSTRUE;
    }
    buf = AllocMem((ULONG)size, MEMF_ANY);
    if (!buf) {
        Close(fh);
        return DOSFALSE;
    }
    got = Read(fh, buf, size);
    Close(fh);
    if (got != size) {
        FreeMem(buf, (ULONG)size);
        return DOSFALSE;
    }
    *data = buf;
    *len = size;
    return DOSTRUE;
}
