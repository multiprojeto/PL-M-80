/*
 * avrasm.c - AVR/ATmega328P assembly output for the PL/M-80 compiler.
 *
 * Generates avr-gas compatible assembly.  Code goes into .text, initialized
 * data into .data, uninitialized reservations into .bss.  The @Pnnn PL/M
 * helper bodies are suppressed (their inline 8080 translations are skipped);
 * CALL DIV16/MOD16/MUL16 etc. resolve to the avrrt.o runtime library at link
 * time.
 */

#include "avrasm.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>

/* ---------------- AVR backend state ---------------- */
static bool avrActive = false;
static bool avrHaveMain = false;
static bool avrEntryPlaced = false;
static word avrMainAddr = 0;
static word avrCodeBase = 0;
static word avrCodePos = 0;
static word avrDataBytes = 0;
static char avrMod[40];
static char avrModRaw[36];
static word avrStackNeed = 16;
static bool avr_in_helper = false;   /* true while skipping @Pnnn inline helper bodies for AVR */
static bool avr_pending_mvi255 = false; /* true when MVI A,255 seen, awaiting flag-test jump */
static bool avr_pending_sub = false;    /* true when the next SUB A should be suppressed */

/* interrupt vectors collected during code generation, emitted at the start
 * of .text in AVR_End.  Each vector is a 2-word (4-byte) jmp to the handler. */
#define AVR_MAX_VECS 32
typedef struct { word addr; word target; } avrVec_t;
static avrVec_t avrVecs[AVR_MAX_VECS];
static int avrVecN = 0;

/* Map compiler-generated P-nnn helper names to intuitive, programmer-friendly
 * names for AVR output.  The PL/M-80 runtime library uses DIV16/MOD16/etc.
 * which are mapped from compiler-generated P0029/P0030/etc.
 * which are cryptic; these are mapped to descriptive names that match the
 * procedure definitions in avrrt.plm / avrrt.inc. */
static const char *avr_helper_name(const char *name)
{
    static const struct { const char *pnnn; const char *friendly; } map[] = {
        {"P0029", "DIV16"},
        {"P0030", "MOD16"},
        {"P0034", "MUL16"},
        {"P0075", "MINUS16"},
        {"P0095", "SUB16"},
        {"P0098", "CMP16"},
        {"P0101", "NZ16"},
        {"P0105", "TIME"},
        {"P0007", "PLUS16"},
    };
    size_t i;
    for (i = 0; i < sizeof map / sizeof map[0]; i++)
        if (strcmp(name, map[i].pnnn) == 0)
            return map[i].friendly;
    return name;
}

/* Return true if `name` names an AVR runtime helper, either in its
 * compiler-generated P-nnn form (e.g. "P0105") or its friendly form
 * (e.g. "TIME").  Used so CALLs to helpers emit an unprefixed name that
 * matches the local $INCLUDEd runtime-library definition in the same
 * compilation unit. */
static bool avr_is_helper_name(const char *name)
{
    static const struct { const char *pnnn; const char *friendly; } map[] = {
        {"P0029", "DIV16"},
        {"P0030", "MOD16"},
        {"P0034", "MUL16"},
        {"P0075", "MINUS16"},
        {"P0095", "SUB16"},
        {"P0098", "CMP16"},
        {"P0101", "NZ16"},
        {"P0105", "TIME"},
        {"P0007", "PLUS16"},
    };
    size_t i;
    for (i = 0; i < sizeof map / sizeof map[0]; i++)
        if (strcmp(name, map[i].pnnn) == 0 || strcmp(name, map[i].friendly) == 0)
            return true;
    return false;
}

static char *avrout = NULL;
static size_t avroutLen = 0, avroutCap = 0;
static bool avrFailed = false;

/* literal pool for LXI rp,symbol address loads.
 * avr-gas has no low()/high() operator, so a 16-bit symbol address cannot be
 * split into two LDI immediates.  Instead we emit a .word <symbol> entry in a
 * literal pool and reconstruct the address with two LDS instructions. */
#define AVR_POOL_MAX 256
typedef struct { char label[32]; char expr[128]; } avrPoolEnt_t;
static avrPoolEnt_t avrPool[AVR_POOL_MAX];
static int avrPoolN = 0;
static unsigned avrPoolSeq = 0;

/* Resolve a LXI symbol operand (possibly with a +disp) to the prefixed,
 * radix-stripped expression used for the literal pool, e.g.
 *   "VAL+1H" -> "AVRRT_VAL+1"    "OP2" -> "AVRRT_OP2"
 * The name part is looked up via z80_ref so the AVRRT_ module prefix is
 * applied; the displacement is kept verbatim (H radix suffix stripped) so
 * avr-gas can evaluate the .word expression.  Returns false on overflow. */
static bool avr_pool_symbol(const char *imm, char *out, size_t outsz)
{
    char tmp[128], name[96], disp[32] = "";
    size_t n, i, split = 0;
    if (strlen(imm) >= sizeof tmp)
        return false;
    strcpy(tmp, imm);
    /* strip 8080 hex radix suffix on a trailing number, e.g. "VAL+1H" -> "VAL+1" */
    n = strlen(tmp);
    if (n > 1 && (tmp[n - 1] == 'H' || tmp[n - 1] == 'h') &&
        ((tmp[n - 2] >= '0' && tmp[n - 2] <= '9') ||
         (tmp[n - 2] >= 'A' && tmp[n - 2] <= 'F') ||
         (tmp[n - 2] >= 'a' && tmp[n - 2] <= 'f')))
        tmp[--n] = 0;
    /* split name+disp on the first + or - after the first char */
    for (i = 1; i < n; i++) {
        if (tmp[i] == '+' || tmp[i] == '-') { split = i; break; }
    }
    if (split > 0) {
        if (split >= sizeof name)
            return false;
        strncpy(name, tmp, split); name[split] = 0;
        sprintf(disp, "%s", tmp + split);
    } else {
        strncpy(name, tmp, sizeof name - 1);
        name[sizeof name - 1] = 0;
    }
    /* resolve the name part to its prefixed label (applies the AVRRT_ prefix) */
    {
        char ref[128];
        size_t rlen, dlen, need;
        z80_ref(name, 0, 0, ref, sizeof ref);
        rlen = strlen(ref);
        dlen = strlen(disp);
        need = rlen + dlen + 1;   /* +1 for the NUL terminator */
        if (need > outsz)
            return false;
        memcpy(out, ref, rlen);
        memcpy(out + rlen, disp, dlen + 1);   /* copies disp incl. its NUL */
    }
    return true;
}

static const char *avr_pool_add(const char *expr)
{
    int i;
    char norm[128];
    size_t n = strlen(expr);
    if (n >= sizeof norm)
        n = sizeof norm - 1;
    memcpy(norm, expr, n);
    norm[n] = 0;
    /* strip 8080 hex radix suffix on a numeric offset, e.g. "FOO+1H" -> "FOO+1" */
    if (n > 1 && (norm[n - 1] == 'H' || norm[n - 1] == 'h') &&
        ((norm[n - 2] >= '0' && norm[n - 2] <= '9') ||
         (norm[n - 2] >= 'A' && norm[n - 2] <= 'F') ||
         (norm[n - 2] >= 'a' && norm[n - 2] <= 'f')))
        norm[--n] = 0;
    for (i = 0; i < avrPoolN; i++)
        if (strcmp(avrPool[i].expr, norm) == 0)
            return avrPool[i].label;
    if (avrPoolN >= AVR_POOL_MAX)
        return NULL;
    sprintf(avrPool[avrPoolN].label, ".Lavrpool%u", avrPoolSeq++);
    strcpy(avrPool[avrPoolN].expr, norm);
    return avrPool[avrPoolN++].label;
}

static void avr_putn(const char *s, size_t n)
{
    char *p;
    size_t need;
    if (avrFailed || n == 0)
        return;
    need = avroutLen + n + 1;
    if (need > avroutCap) {
        size_t nc = avroutCap ? avroutCap * 2 : 4096;
        while (nc < need)
            nc *= 2;
        p = realloc(avrout, nc);
        if (!p) {
            avrFailed = true;
            return;
        }
        avrout = p;
        avroutCap = nc;
    }
    memcpy(avrout + avroutLen, s, n);
    avroutLen += n;
}

static void avr_put(const char *s)
{
    avr_putn(s, strlen(s));
}

static void avr_putf(const char *fmt, ...)
{
    char tmp[256];
    va_list ap;
    va_start(ap, fmt);
    vsprintf(tmp, fmt, ap);
    va_end(ap);
    avr_put(tmp);
}

static void avr_hex(char *dst, word v)
{
    byte tmp[10];
    byte n = Num2Asc(v, 0, -16, tmp);
    memcpy(dst, tmp, n);
    dst[n] = 0;
}

/* decimal rendering of an 8-bit value (for .byte data emission) */
static void avr_dec(char *dst, word v)
{
    byte tmp[10];
    byte n = Num2Asc(v, 0, 10, tmp);
    memcpy(dst, tmp, n);
    dst[n] = 0;
}

/* ---------------- AVR-specific variable state ---------------- */
static bool avrVarHave = false;
static zvar_t avrVarCur;

static void avr_item_add(zitem_t it)
{
    if (!avrVarHave)
        return;
    if (avrVarCur.nItems >= avrVarCur.cItems) {
        size_t nc = avrVarCur.cItems ? avrVarCur.cItems * 2 : 16;
        zitem_t *p2 = realloc(avrVarCur.items, nc * sizeof *p2);
        if (!p2)
            return;
        avrVarCur.items = p2;
        avrVarCur.cItems = nc;
    }
    avrVarCur.items[avrVarCur.nItems++] = it;
}

static word avrOrgAddr(void)
{
    return z80orgSet ? z80orgAddr : 0;
}

/* ---------------- register mapping ---------------- */
/* map a single 8080 register to AVR (ATmega328P working registers) */
static const char *avr_reg(const char *s)
{
    if (strcmp(s, "A") == 0) return "r16";
    if (strcmp(s, "B") == 0) return "r27";
    if (strcmp(s, "C") == 0) return "r26";
    if (strcmp(s, "D") == 0) return "r31";
    if (strcmp(s, "E") == 0) return "r30";
    if (strcmp(s, "H") == 0) return "r29";
    if (strcmp(s, "L") == 0) return "r28";
    if (strcmp(s, "M") == 0) return "Y";        /* (hl) -> Y */
    if (strcmp(s, "SP") == 0) return "SP";
    if (strcmp(s, "PSW") == 0) return "r16";    /* flags live in SREG */
    return NULL;
}

/* parse an 8080 numeric constant (optional H/B/O/Q/D suffix) into *val.
 * returns true on success, false if the operand is not a plain number
 * (e.g. a symbolic label address). */
static bool avr_parse_num(const char *s, word *val)
{
    size_t len = strlen(s);
    size_t dlen = len;
    byte radix = 10;
    word v = 0;
    size_t i;
    if (len == 0)
        return false;
    switch (s[len - 1]) {
    case 'H': case 'h': radix = 16; dlen = len - 1; break;
    case 'B': case 'b': radix = 2;  dlen = len - 1; break;
    case 'O': case 'o': radix = 8;  dlen = len - 1; break;
    case 'Q': case 'q': radix = 8;  dlen = len - 1; break;
    case 'D': case 'd': radix = 10; dlen = len - 1; break;
    default:            radix = 10; dlen = len;     break;
    }
    for (i = 0; i < dlen; i++) {
        char c = s[i];
        byte digit;
        if (c >= '0' && c <= '9') digit = c - '0';
        else if (c >= 'A' && c <= 'F') digit = c - 'A' + 10;
        else if (c >= 'a' && c <= 'f') digit = c - 'a' + 10;
        else return false;
        if (digit >= radix)
            return false;
        v = (word)(v * radix + digit);
    }
    *val = v;
    return true;
}

/* ---------------- AVR entry points ---------------- */

void AVR_Begin(void)
{
    char tmp[NAME_SLOT + 8];
    size_t i = 0, dot = 0;
    bool haveDot = false;
    word status;
    if (!OBJECT)
        return;
    avrHaveMain = haveModuleLevelUnit ? true : false;
    while (objFile.fNam[i] != 0 && objFile.fNam[i] != ' ' &&
           i < sizeof tmp - 5) {
        char c = (char)objFile.fNam[i];
        tmp[i] = c;
        if (c == '.') {
            dot = i;
            haveDot = true;
        }
        i++;
    }
    if (haveDot)
        i = dot;
    tmp[i] = 0;
    sprintf(tmp + i, ".asm");
    InitF(&asmFile, (pointer)"ASM   ", (pointer)tmp);
    Open(&asmFile.aftn, asmFile.fNam, 2, 0, &status);
    if (status != 0) {
        fprintf(stderr, "warning: cannot create %s, avr output disabled\n", tmp);
        return;
    }
    CreatF(&asmFile, asmBuf, sizeof asmBuf, 2);
    avrActive = true;
    avrCodeBase = avrOrgAddr() + (avrHaveMain ? 2 : 0);
    avrCodePos = 0;
    avrStackNeed = 16;
}

void AVR_AtPrescan(void)
{
    byte t;
    if (!avrActive)
        return;
    Rewind(&atFile);
    for (;;) {
        Fread(&atFile, &t, 1);
        if (t == 0) {
            byte b[12];
            word v, base;
            size_t i;
            Fread(&atFile, b, 12);
            v = (word)(b[0] | (b[1] << 8));
            base = (word)(b[4] | (b[5] << 8));
            if (v == 0)
                continue;
            for (i = 0; i < zatsN; i++) {
                if (zats[i].varInfo == v) {
                    zats[i].baseInfo = base;
                    break;
                }
            }
            if (i >= zatsN) {
                if (zatsN >= zatsC) {
                    size_t nc = zatsC ? zatsC * 2 : 16;
                    zat_t *p2 = realloc(zats, nc * sizeof *p2);
                    if (!p2)
                        break;
                    zats = p2;
                    zatsC = nc;
                }
                zats[zatsN].varInfo = v;
                zats[zatsN].baseInfo = base;
                zatsN++;
            }
        } else if (t == 1) {
            byte b[8];
            Fread(&atFile, b, 4);
            for (;;) {
                Fread(&atFile, &t, 1);
                if (t == 2) {
                    Fread(&atFile, b, 2);
                } else if (t == 3) {
                    word len;
                    Fread(&atFile, (pointer)&len, 2);
                    while (len > 0) {
                        word chunk = len > sizeof b ? sizeof b : len;
                        Fread(&atFile, b, chunk);
                        len -= chunk;
                    }
                } else if (t == 4) {
                    Fread(&atFile, b, 8);
                } else {
                    break;
                }
            }
            if (t == 6)
                break;
        } else if (t == 6) {
            break;
        } else if (t == 5) {
            continue;
        } else {
            break;
        }
    }
    Rewind(&atFile);
    ReadF(&atFile, atFile.bufP, atFile.bsize, &atFile.actual);
    atFile.curoff = 0;
}

void AVR_DataVarBegin(word seg, word addr, bool emit, word infoNorm)
{
    offset_t saveInfo, saveSym;
    if (!avrActive)
        return;
    if (avrVarHave)
        AVR_DataVarEnd();
    if (!emit)
        return;
    saveInfo = curInfoP;
    saveSym = curSymbolP;
    memset(&avrVarCur, 0, sizeof avrVarCur);
    avrVarCur.info = infoNorm;
    avrVarCur.seg = (byte)seg;
    avrVarCur.addr = addr;
    curInfoP = (offset_t)infoNorm + botInfo;
    avrVarCur.name = z80_symname();
    avrVarCur.pub = TestInfoFlag(F_PUBLIC) ? true : false;
    avrVarCur.ext = TestInfoFlag(F_EXTERNAL) ? true : false;
    avrVarCur.size = z80_var_size();
    avrVarHave = true;
    curInfoP = saveInfo;
    curSymbolP = saveSym;
}

void AVR_DataValue(word val)
{
    zitem_t it;
    if (!avrActive || !avrVarHave)
        return;
    if (GetType() == BYTE_T) {
        it.kind = 0;
        it.b0 = (byte)(val & 0xff);
        it.sym = NULL;
        it.disp = 0;
        it.num = 0;
        it.ext = false;
        avr_item_add(it);
    } else {
        it.kind = 0;
        it.b0 = (byte)(val & 0xff);
        it.sym = NULL;
        it.disp = 0;
        it.num = 0;
        it.ext = false;
        avr_item_add(it);
        it.b0 = (byte)((val >> 8) & 0xff);
        avr_item_add(it);
    }
}

void AVR_DataSymRef(bool isExt, word val)
{
    char *nm;
    if (!avrActive || !avrVarHave)
        return;
    nm = z80_symname();
    if (zsymName)
        free(zsymName);
    zsymName = nm;
    zsymNum = val;
    if (isExt) {
        zsymDisp = val;
        zsymExt = true;
        zsymSpace = 0;
    } else {
        word link = GetLinkVal();
        byte t = GetType();
        zsymDisp = (word)(val - link);
        zsymExt = false;
        if (t == PROC_T || t == LABEL_T)
            zsymSpace = 0;
        else if (TestInfoFlag(F_DATA))
            zsymSpace = 1;
        else
            zsymSpace = 2;
    }
    zsymPending = true;
}

void AVR_DataVarEnd(void)
{
    zvar_t *v;
    if (!avrActive || !avrVarHave)
        return;
    if (zvarsN >= zvarsC) {
        size_t nc = zvarsC ? zvarsC * 2 : 16;
        zvar_t *p2 = realloc(zvars, nc * sizeof *p2);
        if (!p2)
            return;
        zvars = p2;
        zvarsC = nc;
    }
    v = &zvars[zvarsN++];
    *v = avrVarCur;
    memset(&avrVarCur, 0, sizeof avrVarCur);
    avrVarHave = false;
    zsymPending = false;
}

void AVR_DataWalk(void)
{
    offset_t saveInfo, saveSym;
    if (!avrActive)
        return;
    saveInfo = curInfoP;
    saveSym = curSymbolP;
    curInfoP = botInfo + 2;
    while (curInfoP != 0) {
        byte t = GetType();
        if ((t == BYTE_T || t == ADDRESS_T || t == STRUCT_T) && GetSymbol() != 0 &&
            !TestInfoFlag(F_MEMBER) && !TestInfoFlag(F_BASED) &&
            !TestInfoFlag(F_EXTERNAL)) {
            word norm = (word)(curInfoP - botInfo);
            if (!z80_is_visited(norm)) {
                char *nm = z80_symname();
                zent_t *e = z80_ent_new(nm);
                if (e) {
                    e->isCode = false;
                    e->space = (TestInfoFlag(F_DATA) || TestInfoFlag(F_INITIAL)) ? 1 : 2;
                    e->pub = TestInfoFlag(F_PUBLIC) ? true : false;
                    e->ext = false;
                    e->addr = GetLinkVal();
                    e->addrKnown = true;
                    e->size = z80_var_size();
                }
                if (nm)
                    free(nm);
            }
        }
        AdvNxtInfo();
    }
    curInfoP = saveInfo;
    curSymbolP = saveSym;
}

void AVR_DataFlush(void)
{
    offset_t saveInfo, saveSym;
    size_t i;
    word p;

    if (!avrActive)
        return;

    curInfoP = (offset_t)procInfo[1] + botInfo;
    curSymbolP = GetSymbol();
    if (curSymbolP != 0) {
        byte n = SymbolP(curSymbolP)->name[0];
        char tmp[36];
        if (n >= sizeof tmp)
            n = sizeof tmp - 1;
        memcpy(tmp, &SymbolP(curSymbolP)->name[1], n);
        tmp[n] = 0;
        sprintf(avrModRaw,  tmp);
        z80_san_plain(tmp, avrMod, sizeof avrMod);
        sprintf(z80mod,  avrMod);
    }
    avrMainAddr = GetLinkVal();
    avrStackNeed = 16;
    for (p = 1; p <= procCnt; p++) {
        word need;
        curInfoP = (offset_t)procInfo[p] + botInfo;
        if (GetType() != PROC_T || TestInfoFlag(F_EXTERNAL))
            continue;
        need = GetBaseVal();
        if (need > avrStackNeed)
            avrStackNeed = need;
    }

    /* prescan code labels */
    saveInfo = curInfoP;
    saveSym = curSymbolP;
    curInfoP = botInfo + 2;
    while (curInfoP != 0) {
        byte t = GetType();
        if ((t == LABEL_T || t == PROC_T) && GetSymbol() != 0) {
            char *nm = z80_symname();
            if (nm) {
                zent_t *e = z80_ent_new(nm);
                if (e) {
                    e->isCode = true;
                    e->pub = TestInfoFlag(F_PUBLIC) ? true : false;
                    e->ext = TestInfoFlag(F_EXTERNAL) ? true : false;
                    e->addrKnown = true;
                    e->addr = GetLinkVal();
                }
                free(nm);
            }
        }
        AdvNxtInfo();
    }
    curInfoP = saveInfo;
    curSymbolP = saveSym;

    /* pre-register helper entries */
    {
        static const char *hnames[] = {
            "AH", "APH", "B", "BBA", "BPH", "D", "DA", "DB", "DBP",
            "DH", "DHP", "DPH", "H", "PB", "PD", "PDA", "PDB", "PDH", "PH"
        };
        int h;
        for (h = 0; h <= 116; h++) {
            char tmp[16];
            zent_t *e;
            sprintf(tmp, "P%d", h);
            e = z80_ent_new(tmp);
            if (e) {
                e->isCode = true;
                e->pub = false;
                e->ext = false;
                e->addrKnown = false;
            }
        }
        for (h = 0; h < 19; h++) {
            zent_t *e = z80_ent_new(hnames[h]);
            if (e) {
                e->isCode = true;
                e->pub = false;
                e->ext = false;
                e->addrKnown = false;
            }
        }
    }

    /* initialize all variable entries.
     * Reuse an existing zent entry with the same sanitized name (created by
     * AVR_DataWalk) instead of allocating a duplicate: two entries for the
     * same variable would collide in z80_assign and the second would get a
     * spurious "_2" suffix, making the data-section label disagree with what
     * z80_ref resolves references to. */
    for (i = 0; i < zvarsN; i++) {
        zvar_t *v = &zvars[i];
        zent_t *e;
        v->ent = NULL;
        if (!v->name)
            continue;
        {
            char vsan[96];
            zent_t *found[8];
            size_t nf, k;
            z80_sanname(v->name, vsan, sizeof vsan);
            nf = z80_find(vsan, found, 8);
            e = NULL;
            for (k = 0; k < nf; k++) {
                if (!found[k]->isCode) {
                    e = found[k];
                    break;
                }
            }
        }
        if (!e) {
            e = z80_ent_new(v->name);
            if (!e)
                continue;
        }
        e->isCode = false;
        e->space = v->seg == 1 ? 1 : 2;
        e->pub = v->pub;
        e->ext = v->ext;
        e->addr = v->addr;
        e->addrKnown = true;
        e->size = v->size;
        v->ent = (struct zent_s *)e;
    }

    /* assign labels */
    for (i = 0; i < zentsN; i++) {
        if (!zents[i].label && (zents[i].pub || zents[i].ext))
            z80_assign(&zents[i]);
    }
    for (i = 0; i < zentsN; i++) {
        if (!zents[i].label)
            z80_assign(&zents[i]);
    }

    /* ---- data section ---- */
    avr_put("\n.section .data\n");
    avr_put("; ---- data ----\n");
    for (i = 0; i < zvarsN; i++) {
        zvar_t *v = &zvars[i];
        zent_t *e = (zent_t *)v->ent;
        size_t k;
        if (!v->name) {
            avr_put("; anonymous data:\n");
            for (k = 0; k < v->nItems; k++) {
                if (v->items[k].kind == 1) {
                    char ref[128];
                    z80_dsym_text(&v->items[k], ref, sizeof ref);
                    avr_putf("\t.word\t%s\n", ref);
                    avrDataBytes += 2;
                } else {
                    char h2[16];
                    avr_dec(h2, v->items[k].b0);
                    avr_putf("\t.byte\t%s\n", h2);
                    avrDataBytes++;
                }
            }
            continue;
        }
        if (!e)
            continue;
        /* uninitialized variables (no data items) go to .bss, not .data */
        if (v->nItems == 0)
            continue;
        z80_assign(e);
        if (!e->label)
            continue;
        avr_putf("%s:\n", e->label);
        for (k = 0; k < v->nItems; k++) {
            if (v->items[k].kind == 1) {
                char ref[128];
                z80_dsym_text(&v->items[k], ref, sizeof ref);
                avr_putf("\t.word\t%s\n", ref);
                avrDataBytes += 2;
            } else {
                char h2[16];
                avr_dec(h2, v->items[k].b0);
                avr_putf("\t.byte\t%s\n", h2);
                avrDataBytes++;
            }
        }
        e->done = true;
    }

    /* ---- bss section ---- */
    avr_put("\n.section .bss\n");
    avr_put("; ---- bss ----\n");
    for (i = 0; i < zentsN; i++) {
        zent_t *e = &zents[i];
        if (e->isCode || e->space != 2 || e->done)
            continue;
        if (!e->pub && !e->ext && e->label) {
            free(e->label);
            e->label = NULL;
        }
        if (!e->label)
            z80_assign(e);
        if (!e->label)
            continue;
        if (e->size == 0)
            e->size = 1;
        avr_putf("%s:\n\t.space\t%u\n", e->label, (unsigned)e->size);
        avrDataBytes += e->size;
        e->done = true;
    }

    /* ---- aliases ---- */
    avr_put("; ---- aliases ----\n");
    for (i = 0; i < zentsN; i++) {
        zent_t *e = &zents[i];
        char h[16];
        if (e->isCode || e->space != 3 || e->done)
            continue;
        if (!e->label)
            z80_assign(e);
        if (!e->label)
            continue;
        if (e->hasBase && e->base != 0) {
            offset_t svI = curInfoP, svS = curSymbolP;
            char *bn = NULL;
            word blink = 0;
            word disp;
            curInfoP = (offset_t)e->base + botInfo;
            while (GetType() != 0 && TestInfoFlag(F_MEMBER))
                curInfoP = GetParentOffset();
            bn = z80_symname();
            blink = GetLinkVal();
            curInfoP = svI;
            curSymbolP = svS;
            if (bn && bn[0]) {
                char san[96];
                zent_t *found[8];
                size_t nf, k;
                const char *bl;
                z80_sanname(bn, san, sizeof san);
                bl = san;
                nf = z80_find(san, found, 8);
                for (k = 0; k < nf; k++) {
                    if (found[k]->label && !found[k]->isCode) {
                        bl = found[k]->label;
                        break;
                    }
                }
                disp = (word)(e->addr - blink);
                if (disp != 0) {
                    avr_hex(h, disp);
                    avr_putf("%s:\t.equ\t%s+%s\n", e->label, bl, h);
                } else
                    avr_putf("%s:\t.equ\t%s\n", e->label, bl);
                free(bn);
            } else {
                if (bn)
                    free(bn);
                avr_hex(h, e->addr);
                avr_putf("%s:\t.equ\t%s\n", e->label, h);
            }
        } else {
            avr_hex(h, e->addr);
            avr_putf("%s:\t.equ\t%s\n", e->label, h);
        }
        e->done = true;
    }

    curInfoP = saveInfo;
    curSymbolP = saveSym;
    avrCodeBase += avrDataBytes;
}

void AVR_Label(void)
{
    char raw[40], san[96];
    size_t n;
    if (!avrActive)
        return;
    n = locLabStr[0];
    if (n >= sizeof raw)
        n = sizeof raw - 1;
    memcpy(raw, &locLabStr[1], n);
    raw[n] = 0;
    z80_trim(raw);
    z80_sanname(raw, san, sizeof san);
    if (machineTarget == MACHINE_AVR) {
        if (raw[0] == '@' && raw[1] == 'P') {
            /* @Pnnn helper label: skip its definition; CALLs resolve to avrrt.o */
            avr_in_helper = true;
            return;
        }
        if (avr_in_helper) {
            /* skip local/skip labels inside helper body */
            if (san[0] == '.' || strncmp(san, "skip__", 6) == 0)
                return;
            avr_in_helper = false;
        }
    }
    if (san[0] == '.') {
        avr_putf("%s:\n", san);
        return;
    }
    {
        zent_t *found[8];
        size_t nf = z80_find(san, found, 8);
        size_t i;
        zent_t *e = NULL;
        for (i = 0; i < nf; i++) {
            if (found[i]->isCode) {
                e = found[i];
                break;
            }
        }
        if (!e) {
            e = z80_ent_new(raw);
            if (e) {
                e->isCode = true;
                e->pub = false;
                e->ext = false;
                z80_assign(e);
            }
        }
        if (e && e->label) {
            e->addr = baseAddr;
            e->addrKnown = true;
            if (e->pub)
                /* PUBLIC entry points must be visible across objects so
                 * CALL MUL16 from a program module resolves to avrrt.o. */
                avr_putf(".global %s\n", e->label);
            avr_putf("%s:\n", e->label);
            return;
        }
        avr_putf("%s:\n", san);
    }
}

/* ---- 8080 -> AVR instruction translation ---- */

static bool avr_op16(const char *operand, word target, byte dstRec,
                     char *out, size_t outsz, word *mark)
{
    char ref[128];
    z80_ref(operand, target, dstRec, ref, sizeof ref);
    if (ref[0] == '@') {
        *mark = target;
        sprintf(out, "%u", (unsigned)target);
    } else {
        sprintf(out,  ref);
    }
    return ref[0] != '@';
}

/* map 8080 condition code to AVR branch (inverse: skip when condition false) */
static const char *avr_br_inv(const char *cc)
{
    if (strcmp(cc, "C") == 0) return "brcc";     /* jump if C -> skip if NC */
    if (strcmp(cc, "NC") == 0) return "brcs";    /* jump if NC -> skip if C */
    if (strcmp(cc, "Z") == 0) return "brne";     /* jump if Z -> skip if NZ */
    if (strcmp(cc, "NZ") == 0) return "breq";    /* jump if NZ -> skip if Z */
    if (strcmp(cc, "M") == 0) return "brpl";     /* jump if M(neg) -> skip if pos */
    if (strcmp(cc, "P") == 0) return "brmi";     /* jump if P(pos) -> skip if neg */
    if (strcmp(cc, "PE") == 0) return "brpe";    /* parity even - handled inline */
    if (strcmp(cc, "PO") == 0) return "brpo";    /* parity odd  - handled inline */
    return NULL;
}

/* Generate code to test a flag variable and set r16 to 255 if the condition
 * holds, 0 otherwise.  Reads SREG (I/O 0x3F) and tests bit `bit`.
 *   inverted=false: condition true when bit is SET  (Z, M, PE, C)
 *   inverted=true : condition true when bit is CLEAR (NZ, P, PO, NC) */
static void avr_flag_test(char *out, size_t outsz, byte bit, bool inverted,
                          word skipLabel)
{
    char lbl[32];
    sprintf(lbl, "skip%u", (unsigned)skipLabel);
    if (inverted) {
        /* Condition true when bit CLEAR: SBRC skips RJMP if bit clear */
        sprintf(out,
            "IN r17,0x3F\n"
            "LDI r16,0\n"
            "SBRC r17,%u\n"
            "RJMP %s\n"
            "LDI r16,255\n"
            "%s:",
            (unsigned)bit, lbl, lbl);
    } else {
        /* Condition true when bit SET: SBRS skips RJMP if bit set */
        sprintf(out,
            "IN r17,0x3F\n"
            "LDI r16,0\n"
            "SBRS r17,%u\n"
            "RJMP %s\n"
            "LDI r16,255\n"
            "%s:",
            (unsigned)bit, lbl, lbl);
    }
}

/* Generate code to test the parity flag variable: compute parity of r16
 * (the accumulator) into r17 bit 0 (0=even, 1=odd), then set r16 to 255 if
 * the condition holds, 0 otherwise.
 *   inverted=false: PE - condition true when parity even (bit=0)
 *   inverted=true : PO - condition true when parity odd  (bit=1) */
static void avr_parity_test(char *out, size_t outsz, bool inverted,
                            word skipLabel)
{
    char lbl[32];
    sprintf(lbl, "skip%u", (unsigned)skipLabel);
    /* Parity fold: XOR-fold r16 down to bit 0 (0=even, 1=odd) */
    sprintf(out,
        "MOV r17,r16\n"
        "LSR r17\n"
        "EOR r16,r17\n"
        "MOV r17,r16\n"
        "LSR r17\n"
        "EOR r16,r17\n"
        "MOV r17,r16\n"
        "LSR r17\n"
        "EOR r16,r17\n"
        "ANDI r16,1\n"
        "MOV r17,r16\n"
        "LDI r16,0\n"
        /* PE: SBRC skips if bit=0 (even) -> fall to LDI 255.
         * PO: SBRS skips if bit=1 (odd)  -> fall to LDI 255. */
        "%s r17,0\n"
        "RJMP %s\n"
        "LDI r16,255\n"
        "%s:",
        inverted ? "SBRS" : "SBRC", lbl, lbl);
}

static bool avr_translate(char *line, byte *opBytes, byte opByteCnt,
                          word baseAddr, byte dstRec, char *out, size_t outsz,
                          word *markTarget);

void AVR_Code(void)
{
    char text[96], out[300];
    size_t m;
    size_t tlen;
    word markTarget = 0;
    bool ok;
    (void)baseAddr;
    if (!avrActive)
        return;
    m = line[0];
    if (m >= sizeof text)
        m = sizeof text - 1;
    memcpy(text, &line[1], m);
    text[m] = 0;
    z80_trim(text);
    tlen = strlen(text);
    if (machineTarget == MACHINE_AVR) {
        if (avr_in_helper) {
            /* Inside an inline @Pnnn helper body: skip instructions and
             * local labels, but detect the end of the body at a
             * non-@Pnnn label definition and resume emitting code.
             * CALLs to DIV16/MOD16/MUL16 resolve to avrrt.o at link time. */
            if (text[0] == '@' && text[1] == 'P')
                return;           /* still inside helper body */
            if (text[0] == '.' || strncmp(text, "skip__", 6) == 0)
                return;           /* local label inside helper body */
            if (tlen > 0 && text[tlen - 1] == ':') {
                avr_in_helper = false;  /* label ends helper body, resume */
            } else {
                return;           /* skip inline helper body instruction */
            }
        } else if (text[0] == '@' && text[1] == 'P') {
            /* Detect @Pnnn helper body entry for AVR: once inside, skip
             * all inline helper body instructions; CALLs resolve to
             * avrrt.o at link time. */
            avr_in_helper = true;
            return;
        }
    }
    if (baseAddr == avrMainAddr && avrHaveMain && !avrEntryPlaced) {
        avr_put(".global ASM_START\nASM_START:\n");
        avrEntryPlaced = true;
    }
    /* emit .section .text on first code emission */
    if (avrCodePos == 0)
        avr_put("\n.section .text\n");
    ok = avr_translate(text, NULL, 0, baseAddr, dstRec,
        out, sizeof out, &markTarget);
    if (ok) {
        avr_put(out);
        avr_put("\n");
    } else {
        avr_putf("\t; WARNING: untranslated 8080 '%s'\n", text);
    }
    avrCodePos += m > 0 ? 1 : 0;
    if (m > 0)
        avrCodePos++;  /* rough estimate */
}

/* split a line into whitespace-separated tokens (up to 8) */
static int avr_split(char *line, char *tok[], int maxtok)
{
    int nt = 0;
    char *p = line;
    while (*p && nt < maxtok) {
        while (*p == ' ' || *p == '\t' || *p == ',')
            p++;
        if (*p == 0 || *p == ';')
            break;
        tok[nt++] = p;
        while (*p && *p != ' ' && *p != '\t' && *p != ',' && *p != ';')
            p++;
        if (*p) {
            *p++ = 0;
        }
    }
    return nt;
}

static bool avr_translate(char *line, byte *opBytes, byte opByteCnt,
                          word baseAddr, byte dstRec, char *out, size_t outsz,
                          word *markTarget)
{
    char *tok[8];
    int nt;
    const char *r1, *r2;
    char a1[128];
    word target = 0;
    static word skipLabel = 0;
    char skip[32];
    (void)baseAddr;
    (void)opBytes;
    (void)opByteCnt;
    *markTarget = 0;

    /* "; PROC name" -> "name:" label */
    if (line[0] == ';' && strncmp(line, "; PROC", 6) == 0) {
        char *nm;
        char san[96];
        nm = line + 6;
        while (*nm == ' ' || *nm == '\t')
            nm++;
        z80_sanname(nm, san, sizeof san);
        {
            size_t n = strlen(san);
            while (n > 0 && (san[n - 1] == ' ' || san[n - 1] == '\t' || san[n - 1] == ','))
                san[--n] = 0;
        }
        {
            /* PUBLIC procedure entry points must be visible across objects so
             * CALL MUL16 from a program module resolves to avrrt.o at link time. */
            zent_t *e = z80_find_code(san);
            char tmp[256];
            if (e && e->pub) {
                sprintf(tmp, ".global %s\n%s:", san, san);
                sprintf(out, "%s", tmp);
            } else
                sprintf(out, "%s:", san);
        }
        return true;
    }

    nt = avr_split(line, tok, 8);
    if (nt == 0)
        return false;

    /* separate trailing comment tokens */
    {
        int i;
        for (i = 1; i < nt; i++) {
            if (tok[i][0] == ';') {
                nt = i;
                break;
            }
        }
    }

#define OP(i) (i < nt ? tok[i] : "")

    /* label definitions: "NAME:" */
    {
        size_t L = strlen(line);
        if (L > 0 && line[L - 1] == ':') {
            char san[96];
            z80_sanname(line, san, sizeof san);
            {
                size_t n = strlen(san);
                while (n > 0 && (san[n - 1] == ':' || san[n - 1] == ' ' || san[n - 1] == '\t'))
                    san[--n] = 0;
            }
            sprintf(out, "%s:", san);
            return true;
        }
    }

    /* plain comment line */
    if (line[0] == ';') {
        sprintf(out, "%s", line);
        return true;
    }

    /* ---- 8080 -> AVR instruction translation ---- */

    /* MOV r1,r2 / MOV r,M / MOV M,r */
    if (strcmp(tok[0], "MOV") == 0 && nt == 3 &&
        (r1 = avr_reg(OP(1))) != NULL && (r2 = avr_reg(OP(2))) != NULL) {
        if (strcmp(r1, "Y") == 0) {
            /* MOV M,r2: store r2 to memory[HL] */
            sprintf(out, "ST Y,%s", r2);
        } else if (strcmp(r2, "Y") == 0) {
            /* MOV r1,M: load memory[HL] into r1 */
            sprintf(out, "LD %s,Y", r1);
        } else {
            sprintf(out, "MOV %s,%s", r1, r2);
        }
        return true;
    }

    /* MVI r,imm / MVI M,imm */
    if (strcmp(tok[0], "MVI") == 0 && nt == 3 && (r1 = avr_reg(OP(1))) != NULL) {
        word val;
        if (!avr_parse_num(OP(2), &val))
            return false;
        /* Flag variable pattern: MVI A,255 (LDI r16,255) followed by
         * J cc,addr / SUB A.  Under AVR we defer emitting LDI r16,255
         * until we see the J cc, so we can read SREG first and test the
         * actual flag bit instead of clobbering SREG with LDI. */
        if (machineTarget == MACHINE_AVR && strcmp(r1, "r16") == 0 && val == 255) {
            avr_pending_mvi255 = true;
            return true;
        }
        if (strcmp(r1, "Y") == 0) {
            /* MVI M,imm: materialize in r17, then store */
            sprintf(out, "LDI r17,%u\nST Y,r17", (unsigned)(val & 0xff));
        } else {
            sprintf(out, "LDI %s,%u", r1, (unsigned)(val & 0xff));
        }
        return true;
    }

    /* LDA addr: A = mem[addr] */
    if (strcmp(tok[0], "LDA") == 0 && nt == 2) {
        word mk = 0;
        if (!avr_op16(OP(1), target, dstRec, a1, sizeof a1, &mk))
            *markTarget = mk;
        sprintf(out, "LDS r16,%s", a1);
        return true;
    }

    /* STA addr: mem[addr] = A */
    if (strcmp(tok[0], "STA") == 0 && nt == 2) {
        word mk = 0;
        if (!avr_op16(OP(1), target, dstRec, a1, sizeof a1, &mk))
            *markTarget = mk;
        sprintf(out, "STS %s,r16", a1);
        return true;
    }

    /* LHLD addr: HL = mem[addr:addr+1] */
    if (strcmp(tok[0], "LHLD") == 0 && nt == 2) {
        word mk = 0;
        if (!avr_op16(OP(1), target, dstRec, a1, sizeof a1, &mk))
            *markTarget = mk;
        sprintf(out, "LDS r28,%s\nLDS r29,%s+1", a1, a1);
        return true;
    }

    /* SHLD addr: mem[addr:addr+1] = HL */
    if (strcmp(tok[0], "SHLD") == 0 && nt == 2) {
        word mk = 0;
        if (!avr_op16(OP(1), target, dstRec, a1, sizeof a1, &mk))
            *markTarget = mk;
        sprintf(out, "STS %s,r28\nSTS %s+1,r29", a1, a1);
        return true;
    }

    /* LXI rp,imm */
    if (strcmp(tok[0], "LXI") == 0 && nt == 3) {
        const char *rp = OP(1);
        const char *imm = OP(2);
        const char *lo = NULL;
        const char *hi = NULL;
        word val;
        if (strcmp(rp, "SP") == 0 && strncmp(imm, "@STACK", 6) == 0) {
            /* LXI SP,@STACK / @STACK$ORIGIN: initialise the stack pointer.
             * AVR hardware resets SP to RAMEND, which sits above all program
             * data, so no explicit reload is required for small programs.
             * avr-gas cannot split a symbol address into two LDIs, so emit a
             * comment rather than a bare (non-label) symbol. */
            sprintf(out, "; LXI SP,%s  (SP left at hardware-reset RAMEND)", imm);
            return true;
        }
        if (strcmp(rp, "B") == 0) { lo = "r26"; hi = "r27"; }
        else if (strcmp(rp, "D") == 0) { lo = "r30"; hi = "r31"; }
        else if (strcmp(rp, "H") == 0 || strcmp(rp, "Y") == 0) { lo = "r28"; hi = "r29"; }
        else if (strcmp(rp, "SP") == 0) { lo = "r28"; hi = "r29"; }
        else
            return false;
        if (!avr_parse_num(imm, &val)) {
            /* LXI rp,symbol: load the 16-bit symbol address via a literal
             * pool entry (avr-gas has no low()/high() operator).  SP is not
             * supported here (it would also need __SP_L__/__SP_H__). */
            if (strcmp(rp, "SP") == 0)
                return false;
            {
                char poolExpr[128];
                const char *label;
                if (!avr_pool_symbol(imm, poolExpr, sizeof poolExpr))
                    return false;
                label = avr_pool_add(poolExpr);
                if (label == NULL)
                    return false;
                sprintf(out, "LDS %s,%s\nLDS %s,%s+1", lo, label, hi, label);
                return true;
            }
        }
        sprintf(out, "LDI %s,%u\nLDI %s,%u",
                lo, (unsigned)(val & 0xff), hi, (unsigned)(val >> 8));
        return true;
    }

    /* XCHG: swap DE(Z) with HL(Y) via r17 */
    if (strcmp(tok[0], "XCHG") == 0 && nt == 1) {
        sprintf(out, "MOV r17,r30\nMOV r30,r28\nMOV r28,r17\nMOV r17,r31\nMOV r31,r29\nMOV r29,r17");
        return true;
    }

    /* INX rp / DCX rp */
    if ((strcmp(tok[0], "INX") == 0 || strcmp(tok[0], "DCX") == 0) && nt == 2) {
        const char *lo = NULL;
        if (strcmp(OP(1), "B") == 0) lo = "r26";
        else if (strcmp(OP(1), "D") == 0) lo = "r30";
        else if (strcmp(OP(1), "H") == 0) lo = "r28";
        else
            return false;
        if (strcmp(tok[0], "INX") == 0)
            sprintf(out, "ADIW %s,1", lo);
        else
            sprintf(out, "SBIW %s,1", lo);
        return true;
    }

    /* PUSH rp */
    if (strcmp(tok[0], "PUSH") == 0 && nt == 2) {
        if (strcmp(OP(1), "B") == 0)
            sprintf(out, "PUSH r27\nPUSH r26");
        else if (strcmp(OP(1), "D") == 0)
            sprintf(out, "PUSH r31\nPUSH r30");
        else if (strcmp(OP(1), "H") == 0)
            sprintf(out, "PUSH r29\nPUSH r28");
        else if (strcmp(OP(1), "PSW") == 0)
            sprintf(out, "PUSH r16");
        else
            return false;
        return true;
    }

    /* POP rp */
    if (strcmp(tok[0], "POP") == 0 && nt == 2) {
        if (strcmp(OP(1), "B") == 0)
            sprintf(out, "POP r26\nPOP r27");
        else if (strcmp(OP(1), "D") == 0)
            sprintf(out, "POP r30\nPOP r31");
        else if (strcmp(OP(1), "H") == 0)
            sprintf(out, "POP r28\nPOP r29");
        else if (strcmp(OP(1), "PSW") == 0)
            sprintf(out, "POP r16");
        else
            return false;
        return true;
    }

    /* SPHL: SP = HL */
    if (strcmp(tok[0], "SPHL") == 0 && nt == 1) {
        sprintf(out, "OUT __SP_L__,r28\nOUT __SP_H__,r29");
        return true;
    }

    /* PCHL: PC = HL via Z */
    if (strcmp(tok[0], "PCHL") == 0 && nt == 1) {
        sprintf(out, "MOV r30,r28\nMOV r31,r29\nIJMP");
        return true;
    }

    /* 8-bit ALU with register: ADD / ADC / SUB / SBB / ANA / XRA / ORA / CMP */
    if (nt == 2 && (r1 = avr_reg(OP(1))) != NULL) {
        if (strcmp(tok[0], "ADD") == 0) {
            if (strcmp(r1, "Y") == 0)
                sprintf(out, "LD r17,Y\nADD r16,r17");
            else
                sprintf(out, "ADD r16,%s", r1);
            return true;
        }
        if (strcmp(tok[0], "ADC") == 0) {
            sprintf(out, "ADC r16,%s", r1);
            return true;
        }
        if (strcmp(tok[0], "SUB") == 0) {
            if (avr_pending_sub && strcmp(r1, "r16") == 0) {
                /* Flag-variable pattern: SUB A follows MVI A,255 / J cc,addr.
                 * The flag test code already set A=0 or A=255 correctly,
                 * so suppress this SUB (it would wrongly zero A when flag set). */
                avr_pending_sub = false;
                out[0] = 0;
                return true;
            }
            if (strcmp(r1, "Y") == 0)
                sprintf(out, "LD r17,Y\nSUB r16,r17");
            else
                sprintf(out, "SUB r16,%s", r1);
            return true;
        }
        if (strcmp(tok[0], "SBB") == 0) {
            sprintf(out, "SBC r16,%s", r1);
            return true;
        }
        if (strcmp(tok[0], "ANA") == 0) {
            if (strcmp(r1, "Y") == 0)
                sprintf(out, "LD r17,Y\nAND r16,r17");
            else
                sprintf(out, "AND r16,%s", r1);
            return true;
        }
        if (strcmp(tok[0], "XRA") == 0) {
            if (strcmp(r1, "Y") == 0)
                sprintf(out, "LD r17,Y\nEOR r16,r17");
            else
                sprintf(out, "EOR r16,%s", r1);
            return true;
        }
        if (strcmp(tok[0], "ORA") == 0) {
            if (strcmp(r1, "Y") == 0)
                sprintf(out, "LD r17,Y\nOR r16,r17");
            else
                sprintf(out, "OR r16,%s", r1);
            return true;
        }
        if (strcmp(tok[0], "CMP") == 0) {
            if (strcmp(r1, "Y") == 0)
                sprintf(out, "LD r17,Y\nCP r16,r17");
            else
                sprintf(out, "CP r16,%s", r1);
            return true;
        }
    }

    /* 8-bit ALU immediate: ADI / SUI / SBI / ANI / XRI / ORI / CPI.
     * Guard on the opcode so other nt==2 instructions (CALL addr, JMP addr,
     * INR r, DCR r, â¦) fall through to their own handlers instead of being
     * rejected here when the operand is a symbolic label rather than a number. */
    if (nt == 2 &&
        (strcmp(tok[0], "ADI") == 0 || strcmp(tok[0], "SUI") == 0 ||
         strcmp(tok[0], "SBI") == 0 || strcmp(tok[0], "ANI") == 0 ||
         strcmp(tok[0], "XRI") == 0 || strcmp(tok[0], "ORI") == 0 ||
         strcmp(tok[0], "CPI") == 0)) {
        word val;
        if (!avr_parse_num(OP(1), &val))
            return false;
        if (strcmp(tok[0], "ADI") == 0) {
            /* no ADI in AVR: materialize then add */
            sprintf(out, "LDI r17,%u\nADD r16,r17", (unsigned)(val & 0xff));
            return true;
        }
        if (strcmp(tok[0], "SUI") == 0) {
            sprintf(out, "SUBI r16,%u", (unsigned)(val & 0xff));
            return true;
        }
        if (strcmp(tok[0], "SBI") == 0) {
            sprintf(out, "SBCI r16,%u", (unsigned)(val & 0xff));
            return true;
        }
        if (strcmp(tok[0], "ANI") == 0) {
            sprintf(out, "ANDI r16,%u", (unsigned)(val & 0xff));
            return true;
        }
        if (strcmp(tok[0], "ORI") == 0) {
            sprintf(out, "ORI r16,%u", (unsigned)(val & 0xff));
            return true;
        }
        if (strcmp(tok[0], "XRI") == 0) {
            sprintf(out, "LDI r17,%u\nEOR r16,r17", (unsigned)(val & 0xff));
            return true;
        }
        if (strcmp(tok[0], "CPI") == 0) {
            sprintf(out, "CPI r16,%u", (unsigned)(val & 0xff));
            return true;
        }
    }

    /* INR r / DCR r */
    if (nt == 2 && (r1 = avr_reg(OP(1))) != NULL) {
        if (strcmp(tok[0], "INR") == 0) {
            if (strcmp(r1, "Y") == 0)
                sprintf(out, "LD r17,Y\nSUBI r17,255\nST Y,r17");
            else
                sprintf(out, "LDI r17,1\nADD %s,r17", r1);
            return true;
        }
        if (strcmp(tok[0], "DCR") == 0) {
            if (strcmp(r1, "Y") == 0)
                sprintf(out, "LD r17,Y\nSUBI r17,1\nST Y,r17");
            else
                sprintf(out, "LDI r17,1\nSUB %s,r17", r1);
            return true;
        }
    }

    /* DAD rp: HL = HL + rp */
    if (strcmp(tok[0], "DAD") == 0 && nt == 2) {
        const char *lo = NULL;
        const char *hi = NULL;
        if (strcmp(OP(1), "B") == 0) { lo = "r26"; hi = "r27"; }
        else if (strcmp(OP(1), "D") == 0) { lo = "r30"; hi = "r31"; }
        else if (strcmp(OP(1), "H") == 0) { lo = "r28"; hi = "r29"; }
        else if (strcmp(OP(1), "SP") == 0) {
            /* DAD SP: load stack pointer (SPL=0x3D=61, SPH=0x3E=62) into Y. */
            sprintf(out, "IN r28,61\nIN r29,62");
            return true;
        }
        else
            return false;
        sprintf(out, "ADD r28,%s\nADC r29,%s", lo, hi);
        return true;
    }

    /* DAA: decimal adjust accumulator after an 8-bit addition.
     * The ADD that precedes DAA leaves flags in SREG; we capture them
     * with IN r17,0x3F before any arithmetic clobbers them, then adjust
     * the BCD result in r16 using r18 as scratch. */
    if (strcmp(tok[0], "DAA") == 0 && nt == 1) {
        char lbl[32];
        sprintf(lbl, "daa%u", skipLabel);
        skipLabel++;
        sprintf(out,
            "IN r17,0x3F\n"        /* save SREG (flags from preceding ADD) */
            "SBRC r17,5\n"         /* AC clear: skip to low-nibble check */
            "RJMP %s_do_low\n"     /* AC set: adjust low nibble */
            "MOV r18,r16\n"
            "ANDI r18,0x0F\n"
            "CPI r18,10\n"
            "BRLO %s_skip_low\n"   /* low nibble <= 9 */
            "%s_do_low:\n"
            "LDI r18,6\n"
            "ADD r16,r18\n"        /* add 6 */
            "%s_skip_low:\n"
            "SBRC r17,0\n"         /* original carry clear: check low-add carry */
            "RJMP %s_do_high\n"    /* original carry set: adjust high nibble */
            "BRCC %s_high_chk\n"   /* no carry from low add: check high nibble */
            "RJMP %s_do_high\n"    /* carry from low add: adjust high */
            "%s_high_chk:\n"
            "MOV r18,r16\n"
            "SWAP r18\n"
            "ANDI r18,0x0F\n"
            "CPI r18,10\n"
            "BRLO %s_done\n"       /* high nibble <= 9 */
            "%s_do_high:\n"
            "LDI r18,96\n"
            "ADD r16,r18\n"        /* add 0x60 */
            "%s_done:\n",
            lbl, lbl, lbl, lbl, lbl, lbl, lbl, lbl, lbl, lbl, lbl);
        return true;
    }

    /* LDAX rp / STAX rp: indirect via BC(X) or DE(Z) */
    if (nt == 2) {
        if (strcmp(tok[0], "LDAX") == 0) {
            if (strcmp(OP(1), "B") == 0)
                sprintf(out, "LD r16,X");
            else if (strcmp(OP(1), "D") == 0)
                sprintf(out, "LD r16,Z");
            else
                return false;
            return true;
        }
        if (strcmp(tok[0], "STAX") == 0) {
            if (strcmp(OP(1), "B") == 0)
                sprintf(out, "ST X,r16");
            else if (strcmp(OP(1), "D") == 0)
                sprintf(out, "ST Z,r16");
            else
                return false;
            return true;
        }
    }

    /* DW addr: 16-bit jump-table entry used by DO CASE.
     * Emit .word <addr> so the computed jump can load it into Z and IJMP.
     * DW targets are case-body labels defined before the table, so they
     * always resolve as backward references. */
    if (strcmp(tok[0], "DW") == 0 && nt == 2) {
        char ref[128];
        z80_ref(OP(1), target, dstRec, ref, sizeof ref);
        if (ref[0] == '@') {
            *markTarget = target;
            sprintf(out, ".word %u", (unsigned)target);
        } else {
            sprintf(out, ".word %s", ref);
        }
        return true;
    }

    /* CALL addr */
    if (strcmp(tok[0], "CALL") == 0 && nt == 2) {
        word mk = 0;
        const char *raw = OP(1);
        if (raw[0] == '@')
            raw++;    /* compiler-generated helper refs carry a leading '@' */
        if (machineTarget == MACHINE_AVR && avr_is_helper_name(raw)) {
            /* AVR runtime helper: emit an unprefixed CALL to the friendly
             * name.  The $INCLUDEd runtime library defines the same
             * unprefixed label in this compilation unit, so the reference
             * resolves locally at link time (no separate avrrt.o needed). */
            sprintf(out, "CALL %s", avr_helper_name(raw));
            return true;
        }
        if (machineTarget == MACHINE_AVR) {
            /* Local procedures are defined with their unprefixed sanitized
             * name (see the "; PROC" label handler in avr_translate).  Emit
             * an unprefixed CALL so the reference matches the local
             * definition; helpers are handled above.  markTarget is not used
             * for direct CALLs to procedure labels. */
            char san[96];
            z80_sanname(raw, san, sizeof san);
            sprintf(out, "CALL %s", san);
            return true;
        }
        if (!avr_op16(raw, target, dstRec, a1, sizeof a1, &mk))
            *markTarget = mk;
        sprintf(out, "CALL %s", avr_helper_name(a1));
        return true;
    }

    /* RET */
    if (strcmp(tok[0], "RET") == 0 && nt == 1) {
        sprintf(out, "RET");
        return true;
    }

    /* JMP addr */
    if (strcmp(tok[0], "JMP") == 0 && nt == 2) {
        word mk = 0;
        if (!avr_op16(OP(1), target, dstRec, a1, sizeof a1, &mk))
            *markTarget = mk;
        sprintf(out, "JMP %s", a1);
        return true;
    }

    /* Conditional jumps JC/JNC/JZ/JNZ/JM/JP/JPE/JPO: skip + jmp pattern */
    {
        const char *cc = NULL;
        if (strcmp(tok[0], "JC") == 0) cc = "C";
        else if (strcmp(tok[0], "JNC") == 0) cc = "NC";
        else if (strcmp(tok[0], "JZ") == 0) cc = "Z";
        else if (strcmp(tok[0], "JNZ") == 0) cc = "NZ";
        else if (strcmp(tok[0], "JM") == 0) cc = "M";
        else if (strcmp(tok[0], "JP") == 0) cc = "P";
        else if (strcmp(tok[0], "JPE") == 0) cc = "PE";
        else if (strcmp(tok[0], "JPO") == 0) cc = "PO";
        if (cc != NULL && nt == 2) {
            /* Flag-variable pattern: MVI A,255 / J cc,addr / SUB A.
             * If we saw MVI A,255 (deferred LDI r16,255), this J cc is the
             * flag test. Generate SREG-based flag code instead of a branch. */
            if (avr_pending_mvi255 && machineTarget == MACHINE_AVR) {
                avr_pending_mvi255 = false;
                avr_pending_sub = true;   /* suppress the following SUB A */
                word lbl = skipLabel++;
                byte bit = 0; bool inverted = false;
                if (strcmp(cc, "C") == 0) { bit = 0; inverted = false; }
                else if (strcmp(cc, "NC") == 0) { bit = 0; inverted = true; }
                else if (strcmp(cc, "Z") == 0) { bit = 1; inverted = false; }
                else if (strcmp(cc, "NZ") == 0) { bit = 1; inverted = true; }
                else if (strcmp(cc, "M") == 0) { bit = 7; inverted = false; }
                else if (strcmp(cc, "P") == 0) { bit = 7; inverted = true; }
                else if (strcmp(cc, "PE") == 0) {
                    avr_parity_test(out, outsz, false, lbl);
                    return true;
                }
                else if (strcmp(cc, "PO") == 0) {
                    avr_parity_test(out, outsz, true, lbl);
                    return true;
                }
                else { return false; }
                avr_flag_test(out, outsz, bit, inverted, lbl);
                return true;
            }
            const char *br = avr_br_inv(cc);
            word mk = 0;
            if (br == NULL)
                return false;
            if (!avr_op16(OP(1), target, dstRec, a1, sizeof a1, &mk))
                *markTarget = mk;
            sprintf(skip, "skip%u", (unsigned)skipLabel);
            skipLabel++;
            sprintf(out, "%s %s\nJMP %s\n%s:", br, skip, a1, skip);
            return true;
        }
    }

    /* J cc,addr: conditional jump with explicit condition */
    if (strcmp(tok[0], "J") == 0 && nt == 3) {
        /* Flag-variable pattern: MVI A,255 / J cc,addr / SUB A.
         * If we saw MVI A,255 (deferred LDI r16,255), this J cc is the
         * flag test. Generate SREG-based flag code instead of a branch. */
        if (avr_pending_mvi255 && machineTarget == MACHINE_AVR) {
            avr_pending_mvi255 = false;
            avr_pending_sub = true;   /* suppress the following SUB A */
            const char *cc = OP(1);
            word lbl = skipLabel++;
            byte bit = 0; bool inverted = false;
            if (strcmp(cc, "C") == 0) { bit = 0; inverted = false; }
            else if (strcmp(cc, "NC") == 0) { bit = 0; inverted = true; }
            else if (strcmp(cc, "Z") == 0) { bit = 1; inverted = false; }
            else if (strcmp(cc, "NZ") == 0) { bit = 1; inverted = true; }
            else if (strcmp(cc, "M") == 0) { bit = 7; inverted = false; }
            else if (strcmp(cc, "P") == 0) { bit = 7; inverted = true; }
            else if (strcmp(cc, "PE") == 0) {
                avr_parity_test(out, outsz, false, lbl);
                return true;
            }
            else if (strcmp(cc, "PO") == 0) {
                avr_parity_test(out, outsz, true, lbl);
                return true;
            }
            else { return false; }
            avr_flag_test(out, outsz, bit, inverted, lbl);
            return true;
        }
        const char *br = avr_br_inv(OP(1));
        word mk = 0;
        if (br == NULL)
            return false;
        if (!avr_op16(OP(2), target, dstRec, a1, sizeof a1, &mk))
            *markTarget = mk;
        sprintf(skip, "skip%u", (unsigned)skipLabel);
        skipLabel++;
        sprintf(out, "%s %s\nJMP %s\n%s:", br, skip, a1, skip);
        return true;
    }

    /* IN port / OUT port */
    if (nt == 2) {
        word val;
        if (!avr_parse_num(OP(1), &val))
            val = 0;
        if (strcmp(tok[0], "IN") == 0) {
            if (val <= 0x3f)
                sprintf(out, "IN r16,%u", (unsigned)val);
            else
                sprintf(out, "LDS r16,%u", (unsigned)val);
            return true;
        }
        if (strcmp(tok[0], "OUT") == 0) {
            if (val <= 0x3f)
                sprintf(out, "OUT %u,r16", (unsigned)val);
            else
                sprintf(out, "STS %u,r16", (unsigned)val);
            return true;
        }
    }

    /* CMA: complement accumulator */
    if (strcmp(tok[0], "CMA") == 0 && nt == 1) {
        sprintf(out, "COM r16");
        return true;
    }
    /* NEG: negate accumulator */
    if (strcmp(tok[0], "NEG") == 0 && nt == 1) {
        sprintf(out, "NEG r16");
        return true;
    }
    /* RAL / RAR: rotate through carry */
    if (strcmp(tok[0], "RAL") == 0 && nt == 1) {
        sprintf(out, "ROL r16");
        return true;
    }
    if (strcmp(tok[0], "RAR") == 0 && nt == 1) {
        sprintf(out, "ROR r16");
        return true;
    }
    /* RLC / RRC: rotate */
    if (strcmp(tok[0], "RLC") == 0 && nt == 1) {
        sprintf(out, "ROL r16");
        return true;
    }
    if (strcmp(tok[0], "RRC") == 0 && nt == 1) {
        sprintf(out, "ROR r16");
        return true;
    }
    /* NOP */
    if (strcmp(tok[0], "NOP") == 0 && nt == 1) {
        sprintf(out, "NOP");
        return true;
    }
    /* HLT: halt (infinite loop) */
    if (strcmp(tok[0], "HLT") == 0 && nt == 1) {
        sprintf(out, "RJMP .-2");
        return true;
    }
    /* DI: disable interrupts */
    if (strcmp(tok[0], "DI") == 0 && nt == 1) {
        sprintf(out, "CLI");
        return true;
    }
    /* EI: enable interrupts */
    if (strcmp(tok[0], "EI") == 0 && nt == 1) {
        sprintf(out, "SEI");
        return true;
    }

    return false;
}

void AVR_Stmt(void)
{
    if (!avrActive)
        return;
    avr_putf("\t; STATEMENT # %u\n", (unsigned)stmtNo);
}

void AVR_IntVec(word addr, word target)
{
    if (!avrActive)
        return;
    /* Collect the interrupt vector for emission at the end of compilation.
     * The target label isn't resolved yet (code labels get addresses in
     * AVR_DataFlush, which runs after this), so store raw values and
     * resolve them in AVR_End. */
    if (avrVecN < AVR_MAX_VECS) {
        avrVecs[avrVecN].addr = addr;
        avrVecs[avrVecN].target = target;
        avrVecN++;
    }
}

void AVR_End(void)
{
    char hdr[512];
    size_t hlen, off;
    if (!avrActive) {
        avrActive = false;
        return;
    }
    avrActive = false;
    if (errorLevel != 0 || avrFailed) {
        CloseF(&asmFile);
        DeletF(&asmFile);
        return;
    }
    /* stack reservation */
    avr_putf("\n; ---- stack ----\n%s_STACK:\n\t.space\t%u\n.equ\t%s_STACK_ORIGIN,%s_STACK+%u\n",
        avrMod[0] ? avrMod : "M", (unsigned)avrStackNeed,
        avrMod[0] ? avrMod : "M", avrMod[0] ? avrMod : "M", (unsigned)avrStackNeed);
    /* header */
    off = 0;
    off += (size_t)sprintf(hdr + off,
        "; %s.asm  PL/M-80 AVR output, MCU=%s\n",
        avrModRaw[0] ? avrModRaw : "out",
        avrMcu);
    if (z80orgSet) {
        char orghex[16];
        avr_hex(orghex, z80orgAddr);
        off += (size_t)sprintf(hdr + off, "; ORG %s\n", orghex);
    }
    if (avrHaveMain && avrEntryPlaced)
        off += (size_t)sprintf(hdr + off, "; entry: main\n");
    hlen = off;
    Fwrite(&asmFile, (pointer)hdr, (word)hlen);
    /* interrupt vectors: placed at the start of .text so the AVR hardware
     * vector table can reach them.  Each vector is an rjmp to its handler,
     * laid out sequentially starting at address 0x0000.  Written directly to
     * the file (before avrout) so they precede all translated code.
     * Resolved here (in AVR_End) rather than in AVR_IntVec because code label
     * addresses aren't assigned until AVR_DataFlush, which runs after
     * Sub_46B7 calls AVR_IntVec.  We iterate procInfo for INTERRUPT
     * procedures and read the handler name directly via z80_symname(). */
    if (avrVecN > 0) {
        char vec[128];
        int vlen;
        word j;
        vlen = sprintf(vec, "\n.section .text\n\t.org 0x0000\n");
        Fwrite(&asmFile, (pointer)vec, (word)vlen);
        for (j = 1; j <= procCnt; j++) {
            curInfoP = procInfo[j] + botInfo;
            if (TestInfoFlag(F_INTERRUPT)) {
                char *nm = z80_symname();
                const char *label = NULL;
                if (nm) {
                    char san[96];
                    z80_sanname(nm, san, sizeof san);
                    label = san;
                    free(nm);
                }
                if (label == NULL)
                    label = "ASM_START";
                vlen = sprintf(vec, "\trjmp\t%s\n", label);
                Fwrite(&asmFile, (pointer)vec, (word)vlen);
            }
        }
    }
    /* literal pool: .word <symbol> entries for LXI rp,symbol address loads.
     * Appended here (in a .section .data block) so the LDS instructions
     * emitted earlier in .text can reference the linker-resolved addresses. */
    if (avrPoolN > 0) {
        int i;
        avr_putf("\n.section .data\n; ---- literal pool ----\n");
        for (i = 0; i < avrPoolN; i++)
            avr_putf("%s:\n\t.word\t%s\n", avrPool[i].label, avrPool[i].expr);
        avr_putf(".section .text\n");
    }
    off = 0;
    while (off < avroutLen) {
        word chunk = (word)((avroutLen - off > 4096) ? 4096 : avroutLen - off);
        Fwrite(&asmFile, (pointer)(avrout + off), chunk);
        off += chunk;
    }
    Fflush(&asmFile);
    CloseF(&asmFile);
}
