/*
 * asmdef.c - shared infrastructure for the Z80 and AVR backends.
 *
 * Defines the unified name table, code address map, deferred '$' markers,
 * data capture structures, and operand-resolution helpers used by both
 * z80asm.c (Z80 backend) and avrasm.c (AVR backend).  All functions and
 * globals here are external (declared in asmdef.h) so both backends can
 * link against them.
 */

#include "plm.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>

byte asmBuf[1280];

/* zvisited / zvisitedN / zvisitedC are defined below but used by
   z80_mark_visited / z80_is_visited earlier in this file. */
extern word *zvisited;
extern size_t zvisitedN, zvisitedC;

/* ---- shared module name ---- */
char z80mod[40];           /* sanitized module name for private labels */
char z80modRaw[36];        /* module name as written, for the header */

/* ---- string / name helpers ---- */
char *z80_strdup(const char *s)
{
    size_t n = strlen(s) + 1;
    char *p = malloc(n);
    if (p)
        memcpy(p, s, n);
    return p;
}

/* copy the symbol of curInfoP to a malloc'd NUL string; NULL if anonymous */
char *z80_symname(void)
{
    offset_t s = GetSymbol();
    byte n;
    char *p;
    if (s == 0)
        return NULL;
    n = SymbolP(s)->name[0];
    p = malloc((size_t)n + 1);
    if (!p)
        return NULL;
    memcpy(p, &SymbolP(s)->name[1], n);
    p[n] = 0;
    return p;
}

void z80_hex(char *dst, word v)
{
    /* Intel-style hex with leading digit, e.g. 0FFH */
    byte tmp[10];
    byte n = Num2Asc(v, 0, -16, tmp);
    memcpy(dst, tmp, n);
    dst[n] = 0;
}

/* plain sanitizer: alnum + _ . kept, '$' -> '_', else '_' */
void z80_san_plain(const char *src, char *dst, size_t dstsz)
{
    size_t i = 0, o = 0;
    char c;
    while ((c = src[i++]) != 0) {
        char m = c == '$' ? '_' : c;
        if ((m >= 'A' && m <= 'Z') || (m >= 'a' && m <= 'z') ||
            (m >= '0' && m <= '9') || m == '_' || m == '.') {
            if (o == 0 && m >= '0' && m <= '9') {
                if (o + 1 < dstsz)
                    dst[o++] = '_';
            }
            if (o + 1 < dstsz)
                dst[o++] = m;
        } else if (o + 1 < dstsz)
            dst[o++] = '_';
    }
    dst[o] = 0;
}

/* full sanitizer for emitted names (input must already be trimmed) */
void z80_sanname(const char *src, char *dst, size_t dstsz)
{
    if (src[0] == '@') {
        if (strncmp(src, "@STACK$ORIGIN", 13) == 0) {
            snprintf(dst, dstsz, "%s_STACK_ORIGIN", z80mod[0] ? z80mod : "STACK");
            return;
        }
        if (src[1] == 'P') {
            /* helper entry: numeric id identifies it */
            size_t i = 2, o = 0;
            char c;
            if (o + 1 < dstsz)
                dst[o++] = 'P';
            while ((c = src[i++]) != 0) {
                if (c < '0' || c > '9')
                    break;
                if (o + 1 < dstsz)
                    dst[o++] = c;
            }
            dst[o] = 0;
            return;
        }
        if (src[1] >= '0' && src[1] <= '9') {
            size_t i = 1, o = 0;
            char c;
            if (o + 2 < dstsz) {
                dst[o++] = '.';
                dst[o++] = 'L';
            }
            while ((c = src[i++]) != 0) {
                if (c < '0' || c > '9')
                    break;
                if (o + 1 < dstsz)
                    dst[o++] = c;
            }
            dst[o] = 0;
            return;
        }
        {
            char tmp[64];
            size_t i = 1, o = 0;
            char c;
            if (o + 1 < sizeof tmp)
                tmp[o++] = '_';
            while ((c = src[i++]) != 0 && o + 1 < sizeof tmp) {
                char m = c == '$' ? '_' : c;
                if ((m >= 'A' && m <= 'Z') || (m >= 'a' && m <= 'z') ||
                    (m >= '0' && m <= '9') || m == '_' || m == '.')
                    tmp[o++] = m;
                else
                    tmp[o++] = '_';
            }
            tmp[o] = 0;
            snprintf(dst, dstsz, "%s", tmp);
            return;
        }
    }
    z80_san_plain(src, dst, dstsz);
}

/* trim trailing blanks, tabs and CR (NOT colons: label definitions need them) */
void z80_trim(char *s)
{
    size_t n = strlen(s);
    while (n > 0 && (s[n - 1] == ' ' || s[n - 1] == '\t' || s[n - 1] == '\r'))
        s[--n] = 0;
}

/* trim trailing blanks, tabs, colons and CR (for names, not code lines) */
void z80_trim_name(char *s)
{
    size_t n = strlen(s);
    while (n > 0 && (s[n - 1] == ' ' || s[n - 1] == '\t' ||
                     s[n - 1] == ':' || s[n - 1] == '\r'))
        s[--n] = 0;
}

/* ---------------- unified name table ---------------- */
typedef struct zent_s {
    char *raw;      /* PL/M name as written (malloc'd) */
    char *san;      /* sanitized base (malloc'd) */
    char *label;    /* assigned asm label (malloc'd), NULL until assigned */
    word addr;      /* compiler address */
    byte space;     /* 0 = code, 1 = cseg data, 2 = dseg data, 3 = absolute/equ */
    word size;      /* DS reservations */
    word base;      /* EQU: base info offset (valid when hasBase) */
    bool hasBase;
    bool pub, ext;
    bool isCode;
    bool addrKnown;
    bool done;      /* already emitted to the output */
} zent_t;

zent_t *zents = NULL;
size_t zentsN = 0, zentsC = 0;

zent_t *z80_ent_new(const char *raw)
{
    zent_t *e;
    char san[96];
    char tmp[96];
    if (zentsN >= zentsC) {
        size_t nc = zentsC ? zentsC * 2 : 64;
        zent_t *p = realloc(zents, nc * sizeof *p);
        if (!p)
            return NULL;
        zents = p;
        zentsC = nc;
    }
    e = &zents[zentsN++];
    memset(e, 0, sizeof *e);
    e->raw = z80_strdup(raw ? raw : "");
    snprintf(tmp, sizeof tmp, "%s", raw ? raw : "");
    z80_trim_name(tmp);
    z80_sanname(tmp, san, sizeof san);
    e->san = z80_strdup(san);
    return e;
}

/* shared label assignment rule:
 *   PUBLIC/EXTERNAL -> plain sanitized name
 *   otherwise       -> <mod>_<name>
 * on collision with an assigned label -> suffix _2, _3, ...
 */
void z80_assign(zent_t *e)
{
    char base[128];
    int suffix = 1;
    if (e->label || !e->san)
        return;
    if (e->pub || e->ext)
        snprintf(base, sizeof base, "%s", e->san);
    else
        snprintf(base, sizeof base, "%s_%s", z80mod[0] ? z80mod : "M", e->san);
    for (;;) {
        char cand[160];
        bool taken = false;
        size_t k;
        if (suffix == 1)
            snprintf(cand, sizeof cand, "%s", base);
        else
            snprintf(cand, sizeof cand, "%s_%d", base, suffix);
        for (k = 0; k < zentsN; k++) {
            if (&zents[k] != e && zents[k].label &&
                strcmp(zents[k].label, cand) == 0) {
                taken = true;
                break;
            }
        }
        if (!taken) {
            e->label = z80_strdup(cand);
            return;
        }
        suffix++;
    }
}

size_t z80_find(const char *san, zent_t **out, size_t outsz)
{
    size_t i, n = 0;
    for (i = 0; i < zentsN && n < outsz; i++) {
        if (zents[i].san && strcmp(zents[i].san, san) == 0)
            out[n++] = &zents[i];
    }
    return n;
}

/* find the code entry with a sanitized name (code labels never shadow) */
zent_t *z80_find_code(const char *san)
{
    size_t i;
    for (i = 0; i < zentsN; i++) {
        if (zents[i].isCode && zents[i].san && strcmp(zents[i].san, san) == 0)
            return &zents[i];
    }
    return NULL;
}

/* ---------------- code address map (compiler addr -> new addr) ---------------- */
typedef struct {
    word caddr;
    word naddr;
    word len;
} z80map_t;

z80map_t *z80map = NULL;
size_t z80mapN = 0, z80mapC = 0;

void z80_map_add(word caddr, word len, word naddr)
{
    z80map_t *p;
    if (len == 0)
        return;
    if (z80mapN >= z80mapC) {
        size_t nc = z80mapC ? z80mapC * 2 : 128;
        z80map_t *p2 = realloc(z80map, nc * sizeof *p2);
        if (!p2)
            return;
        z80map = p2;
        z80mapC = nc;
    }
    p = &z80map[z80mapN++];
    p->caddr = caddr;
    p->naddr = naddr;
    p->len = len;
}

long z80_map_lookup(word caddr)
{
    size_t i;
    for (i = 0; i < z80mapN; i++) {
        if (caddr >= z80map[i].caddr && caddr < z80map[i].caddr + z80map[i].len)
            return (long)z80map[i].naddr + (caddr - z80map[i].caddr);
    }
    return -1;
}

/* ---------------- deferred '$' markers ---------------- */
typedef struct {
    word caddr;
    size_t pos;
} zmark_t;

#define ZMARK_LEN 10   /* "@@@HHHH@@@" */

zmark_t *zmarks = NULL;
size_t zmarksN = 0, zmarksC = 0;

void z80_mark_add(word caddr, size_t pos)
{
    zmark_t *p;
    if (zmarksN >= zmarksC) {
        size_t nc = zmarksC ? zmarksC * 2 : 16;
        zmark_t *p2 = realloc(zmarks, nc * sizeof *p2);
        if (!p2)
            return;
        zmarks = p2;
        zmarksC = nc;
    }
    zmarks[zmarksN].caddr = caddr;
    zmarks[zmarksN].pos = pos;
    zmarksN++;
}

/* label (if any) defined exactly at a compiler code address */
const char *z80_label_at(word caddr)
{
    size_t i;
    for (i = 0; i < zentsN; i++) {
        if (zents[i].isCode && zents[i].addrKnown &&
            zents[i].addr == caddr && zents[i].label)
            return zents[i].label;
    }
    return NULL;
}

/* Format a `$` target: label when known, number when mapped,
 * otherwise a marker for patching at End.  Sets *mark when deferred. */
void z80_abs_text(word caddr, char *out, size_t outsz, bool *mark)
{
    const char *lab = z80_label_at(caddr);
    long na = z80_map_lookup(caddr);
    char h[16];
    *mark = false;
    if (lab) {
        snprintf(out, outsz, "%s", lab);
        return;
    }
    if (na >= 0) {
        z80_hex(h, (word)na);
        snprintf(out, outsz, "%s", h);
        return;
    }
    snprintf(out, outsz, "@@@%04X@@@", (unsigned)caddr);
    *mark = true;
}

/* ---------------- AT base prescan ---------------- */
typedef struct {
    word varInfo, baseInfo;
} zat_t;

zat_t *zats = NULL;
size_t zatsN = 0, zatsC = 0;

bool z80_at_base(word varInfo, word *base)
{
    size_t i;
    for (i = 0; i < zatsN; i++) {
        if (zats[i].varInfo == varInfo) {
            *base = zats[i].baseInfo;
            return true;
        }
    }
    return false;
}

/* ---------------- data capture (Start3) ---------------- */
typedef struct {
    byte kind;      /* 0 = raw byte, 1 = symbolic word */
    byte b0;
    char *sym;      /* kind 1: raw target name */
    word disp;      /* kind 1: +disp */
    word num;       /* kind 1 fallback value when sym is anonymous */
    word taddr;     /* kind 1: target compiler address */
    byte tspace;    /* kind 1: target space (0=code,1=cseg,2=dseg) */
    bool ext;       /* kind 1: external target */
} zitem_t;

typedef struct {
    word info;      /* normalized info offset */
    byte seg;
    word addr;
    word size;
    char *name;     /* raw name or NULL */
    bool pub, ext;
    zitem_t *items;
    size_t nItems, cItems;
    struct zent_s *ent;   /* table entry, linked at flush */
} zvar_t;

zvar_t *zvars = NULL;
size_t zvarsN = 0, zvarsC = 0;

word z80_elem_size(void)
{
    byte t = GetType();
    if (t == BYTE_T)
        return 1;
    if (t == ADDRESS_T)
        return 2;
    if (t == STRUCT_T)
        return GetParentOffset();
    return 0;
}

word z80_var_size(void)
{
    word s = z80_elem_size();
    if (TestInfoFlag(F_ARRAY))
        s *= GetDimension();
    return s;
}

static void z80_mark_visited(word info)
{
    word *p;
    size_t i;
    for (i = 0; i < zvisitedN; i++) {
        if (zvisited[i] == info)
            return;
    }
    if (zvisitedN >= zvisitedC) {
        size_t nc = zvisitedC ? zvisitedC * 2 : 64;
        word *p2 = realloc(zvisited, nc * sizeof *p2);
        if (!p2)
            return;
        zvisited = p2;
        zvisitedC = nc;
    }
    zvisited[zvisitedN++] = info;
}

bool z80_is_visited(word info)
{
    size_t i;
    for (i = 0; i < zvisitedN; i++) {
        if (zvisited[i] == info)
            return true;
    }
    return false;
}

/* pending symbolic word: set by Z80_DataSymRef/AVR_DataSymRef,
   consumed by Z80_DataValue/AVR_DataValue */
bool zsymPending = false;
char *zsymName = NULL;
word zsymDisp = 0;
word zsymNum = 0;
bool zsymExt = false;
byte zsymSpace = 2;

/* visited-info tracking (used by both Z80_DataWalk and AVR_DataWalk) */
word *zvisited = NULL;
size_t zvisitedN = 0, zvisitedC = 0;

/* ---------------- operand resolution (shared) ---------------- */
/* Resolve a 16-bit symbolic operand to its asm label.
 * target = compiler address from opBytes (for shadowed names),
 * dstRec = fixup kind (5 = external: keep the plain name). */
void z80_ref(const char *raw, word target, byte dstRec, char *out, size_t outsz)
{
    char tmp[96], san[96];
    zent_t *found[16];
    size_t i, nf;
    snprintf(tmp, sizeof tmp, "%s", raw);
    z80_trim(tmp);
    if (tmp[0] == 0) {
        snprintf(out, outsz, "0");
        return;
    }
    if (tmp[0] >= '0' && tmp[0] <= '9') {
        /* numeric literal (Intel hex like 0FFH, decimal): as-is */
        snprintf(out, outsz, "%s", tmp);
        return;
    }
    if (tmp[0] == '@') {
        /* standalone helper bodies/calls are module scoped, external
           helper references stay global (provided by the library) */
        if (tmp[1] == 'P') {
            size_t k = 2, o = 0;
            char num[16], c;
            while ((c = tmp[k++]) != 0) {
                if (c < '0' || c > '9')
                    break;
                if (o + 1 < sizeof num)
                    num[o++] = c;
            }
            num[o] = 0;
            /* For AVR, @Pnnn helpers are global runtime-library symbols,
               not module-scoped. Always use the unqualified name so that
               CALLs from any module match the helper's definition label
               (which AVR's label-definition handler emits as P%s via
               z80_sanname). Z80 keeps its existing module-scoped behavior. */
            if (machineTarget == MACHINE_AVR || dstRec == 5) {
                snprintf(out, outsz, "P%s", num);
                return;
            } else {
                /* table first (collision-safe), else construct */
                char psan[32];
                zent_t *found[8];
                size_t nf, i;
                snprintf(psan, sizeof psan, "P%s", num);
                nf = z80_find(psan, found, 8);
                for (i = 0; i < nf; i++) {
                    if (found[i]->isCode && found[i]->label) {
                        snprintf(out, outsz, "%s", found[i]->label);
                        return;
                    }
                }
                snprintf(out, outsz, "%s_P%s", z80mod[0] ? z80mod : "M", num);
                return;
            }
        }
        z80_sanname(tmp, out, outsz);
        return;
    }
    /* split name+disp on the first + or - after the first char */
    {
        size_t k = 1;
        char c;
        size_t split = 0;
        while ((c = tmp[k]) != 0) {
            if (c == '+' || c == '-') {
                split = k;
                break;
            }
            k++;
        }
        if (split > 0) {
            char disp[32];
            snprintf(disp, sizeof disp, "%s", tmp + split);
            /* avr-gas labels cannot contain '+' or '-': sanitize displacement
               (e.g. "$+5H" -> "_5H", "$-14H" -> "_14H") so the resulting
               label reference is a valid assembler identifier. */
            {
                char *dp = disp;
                while (*dp) {
                    if (*dp == '+' || *dp == '-')
                        *dp = '_';
                    dp++;
                }
            }
            tmp[split] = 0;
            z80_sanname(tmp, san, sizeof san);
            nf = z80_find(san, found, 16);
            if (nf == 1 && found[0]->label) {
                snprintf(out, outsz, "%s%s", found[0]->label, disp);
                return;
            }
            if (nf > 1) {
                for (i = 0; i < nf; i++) {
                    if (found[i]->addrKnown && found[i]->addr == target &&
                        found[i]->label && dstRec != 5) {
                        snprintf(out, outsz, "%s%s", found[i]->label, disp);
                        return;
                    }
                }
            }
            if (nf == 0 || dstRec == 5) {
                /* "$+5H" resolves san="_" and disp="_5H"; avoid "__5H" by
                   using disp directly when san is just the "$" placeholder. */
                if (san[0] == '_' && san[1] == 0)
                    snprintf(out, outsz, "%s", disp);
                else
                    snprintf(out, outsz, "%s%s", san, disp);
                return;
            }
            for (i = 0; i < nf; i++) {
                if (!found[i]->isCode && found[i]->label) {
                    snprintf(out, outsz, "%s%s", found[i]->label, disp);
                    return;
                }
            }
            if (found[0]->label)
                snprintf(out, outsz, "%s%s", found[0]->label, disp);
            else
                snprintf(out, outsz, "%s%s", san, disp);
            return;
        }
    }
    z80_sanname(tmp, san, sizeof san);
    nf = z80_find(san, found, 16);
    if (nf == 0 || dstRec == 5) {
        snprintf(out, outsz, "%s", san);
        return;
    }
    if (nf == 1) {
        if (found[0]->label)
            snprintf(out, outsz, "%s", found[0]->label);
        else
            snprintf(out, outsz, "%s", san);
        return;
    }
    /* shadowed name: match by address, preferring the matching space */
    for (i = 0; i < nf; i++) {
        if (found[i]->addrKnown && found[i]->addr == target &&
            found[i]->label && dstRec != 5) {
            if ((dstRec == 1) == (found[i]->isCode ? true : false)) {
                snprintf(out, outsz, "%s", found[i]->label);
                return;
            }
        }
    }
    for (i = 0; i < nf; i++) {
        if (found[i]->addrKnown && found[i]->addr == target && found[i]->label) {
            snprintf(out, outsz, "%s", found[i]->label);
            return;
        }
    }
    for (i = 0; i < nf; i++) {
        if (found[i]->label) {
            snprintf(out, outsz, "%s", found[i]->label);
            return;
        }
    }
    snprintf(out, outsz, "%s", san);
}

/* ---------------- symbolic data text (shared by both backends' DataFlush) ---------------- */
void z80_dsym_text(zitem_t *it, char *out, size_t outsz)
{
    char san[96], h[16];
    zent_t *found[16];
    size_t nf, i;
    if ((it->sym == NULL || it->sym[0] == 0) && !it->ext) {
        z80_hex(h, (word)(it->num & 0xffff));
        snprintf(out, outsz, "%s", h);
        return;
    }
    z80_sanname(it->sym ? it->sym : "", san, sizeof san);
    if (it->ext) {
        if (it->disp != 0) {
            z80_hex(h, it->disp);
            snprintf(out, outsz, "%s+%s", san, h);
        } else
            snprintf(out, outsz, "%s", san);
        return;
    }
    nf = z80_find(san, found, 16);
    for (i = 0; i < nf; i++) {
        if (found[i]->addrKnown && found[i]->addr == it->taddr &&
            found[i]->space == it->tspace && found[i]->label) {
            if (it->disp != 0) {
                z80_hex(h, it->disp);
                snprintf(out, outsz, "%s+%s", found[i]->label, h);
            } else
                snprintf(out, outsz, "%s", found[i]->label);
            return;
        }
    }
    for (i = 0; i < nf; i++) {
        if (!found[i]->isCode && found[i]->addrKnown &&
            found[i]->addr == it->taddr && found[i]->label) {
            if (it->disp != 0) {
                z80_hex(h, it->disp);
                snprintf(out, outsz, "%s+%s", found[i]->label, h);
            } else
                snprintf(out, outsz, "%s", found[i]->label);
            return;
        }
    }
    for (i = 0; i < nf; i++) {
        if (found[i]->addrKnown && found[i]->addr == it->taddr && found[i]->label) {
            if (it->disp != 0) {
                z80_hex(h, it->disp);
                snprintf(out, outsz, "%s+%s", found[i]->label, h);
            } else
                snprintf(out, outsz, "%s", found[i]->label);
            return;
        }
    }
    if (nf == 1 && found[0]->label) {
        if (it->disp != 0) {
            z80_hex(h, it->disp);
            snprintf(out, outsz, "%s+%s", found[0]->label, h);
        } else
            snprintf(out, outsz, "%s", found[0]->label);
        return;
    }
    for (i = 0; i < nf; i++) {
        if (found[i]->label) {
            if (it->disp != 0) {
                z80_hex(h, it->disp);
                snprintf(out, outsz, "%s+%s", found[i]->label, h);
            } else
                snprintf(out, outsz, "%s", found[i]->label);
            return;
        }
    }
    if (it->disp != 0) {
        z80_hex(h, it->disp);
        snprintf(out, outsz, "%s+%s", san, h);
    } else
        snprintf(out, outsz, "%s", san);
}
