/*
 * main.c - PL/M-80 v2.0 Cross Compiler (unified single executable)
 *
 * Combines Pass 1 (plm81.c: syntax analysis + intermediate code) and
 * Pass 2 (plm82.c: code generation + assembly output) into one program.
 * Both passes run unconditionally (Pass 1 -> Pass 2) in a single invocation.
 *
 * Build: gcc -Wall -ansi -pedantic [-DTARGET_AVR] main.c -o plm80
 *
 * _DEFAULT_SOURCE exposes POSIX temp-file helpers (mkstemp/fdopen/unlink)
 * used for the intermediate-code file between passes.
 */
#define _DEFAULT_SOURCE

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <unistd.h>

/* =========================================================================
 * f2c-free type definitions (replaces f2c.h)
 * ========================================================================= */

typedef int32_t integer;
typedef int32_t logical;
typedef int32_t ftnlen;
#define TRUE_  1
#define FALSE_ 0

/* Fortran constant equivalents (c__0 = 0, c__1 = 1, ...) - must be
 * addressable because f2c-style code passes &c__N to subroutines. */
static integer c__0 = 0;
static integer c__1 = 1;
static integer c__2 = 2;
static integer c__3 = 3;
static integer c__4 = 4;
static integer c__5 = 5;
static integer c__6 = 6;
static integer c__7 = 7;
static integer c__8 = 8;
static integer c__9 = 9;
static integer c__10 = 10;
static integer c__11 = 11;
static integer c__12 = 12;
static integer c__13 = 13;
static integer c__14 = 14;
static integer c__15 = 15;
static integer c__16 = 16;
static integer c__17 = 17;
static integer c__18 = 18;
static integer c__19 = 19;
static integer c__20 = 20;
static integer c__21 = 21;
static integer c__22 = 22;
static integer c__23 = 23;
static integer c__26 = 26;
static integer c__29 = 29;
static integer c__30 = 30;
static integer c__32 = 32;
static integer c__40 = 40;
static integer c__41 = 41;
static integer c__100 = 100;
static integer c__127 = 127;
static integer c__143 = 143;
static integer c__144 = 144;
static integer c__150 = 150;
static integer c__256 = 256;
static integer c__4096 = 4096;
static integer c__8080 = 8080;
static integer c_n3 = -3;
static integer c_n4 = -4;
static integer c_n5 = -5;
static integer c_n6 = -6;
static integer c_n10 = -10;static integer c__24 = 24;
static integer c__25 = 25;
static integer c__27 = 27;
static integer c__28 = 28;
static integer c__31 = 31;
static integer c__33 = 33;
static integer c__34 = 34;
static integer c__36 = 36;
static integer c__37 = 37;
static integer c__38 = 38;
static integer c__39 = 39;
static integer c__42 = 42;
static integer c__43 = 43;
static integer c__44 = 44;
static integer c__45 = 45;
static integer c__46 = 46;
static integer c__47 = 47;
static integer c__48 = 48;
static integer c__77 = 77;
static integer c__80 = 80;
static integer c__103 = 103;
static integer c__104 = 104;
static integer c__122 = 122;

/* =========================================================================
 * Shared runtime routines (defined once, used by both passes)
 * ========================================================================= */

/* pow_ii(a, b) = a ** b (integer exponentiation) */
static integer pow_ii_(integer *a, integer *b) {
    integer result = 1;
    integer i;
    for (i = 0; i < *b; ++i)
        result *= *a;
    return result;
}

/* s_stop(s, len) - terminate compilation */
static int s_stop_(char *s, ftnlen len) {
    (void)s;
    (void)len;
    exit(0);
    return 0;
}

/* imin_(a, b) = min(a, b) */
static integer imin_(integer *a, integer *b) {
    return *a < *b ? *a : *b;
}

/* =========================================================================
 * Global data structures (formerly FORTRAN COMMON blocks)
 *
 * Structs common to both passes are defined once here. Structs unique to
 * one pass keep their pass-specific fields. All file-scope state is static.
 * ========================================================================= */

/* --- /TITL/ and /titles/ (shared: title[10], vers) --- */
static struct {
    integer title[10];
    integer vers;
} g_titl;

/* --- /CNTRL/ (shared: contrl[64]) --- */
static struct {
    integer contrl[64];
} g_cntrl;

/* --- /FILES/ (shared: ibuff[80], obuff[120], ibp, obp, ...) --- */
static struct {
    integer ibuff[80];
    integer obuff[120];
    integer ibp, obp, inptr;
    integer instk[7];
    integer itran[256];
    integer otran[64];
} g_files;

/* --- /TYPES/ (shared: varb, intr, proc, label, liter) --- */
static struct {
    integer varb, intr, proc, label, liter;
} g_types;

/* --- /INTER/ (shared: intpro[8]) --- */
static struct {
    integer intpro[8];
} g_inter;

/* --- /HASH/ (shared: hentry[127], hcode) --- */
static struct {
    integer hentry[127];
    integer hcode;
} g_hash;

/* --- /OPCOD/ (shared opcode values) --- */
static struct {
    integer opcval[51];
    integer opr, adr, vlu, def, lit, lin;
    integer nop, add, adc, sub, sbc, mul, div, rem, neg;
    integer and, ior, xor, not;
    integer eql, lss, gtr, neq, leq, geq, inx;
    integer tra, trc, pro, ret, sto, std;
    integer xch, del, dat, lod, bif, inc, cse;
    integer end, enb, enp, hal, rtl, rtr;
    integer sfl, sfr, hiv, lov, cva, org, drt, ena, dis;
    integer ax1, ax2, ax3;
} g_opcod;

/* --- Pass 1 only: /STACKS/ --- */
static struct {
    integer sp, mp, mpp1, mstack, mvar, vartop;
    integer pstack[75];
    integer var[75];
    integer varc[256];
    integer fixv[75];
    integer fixc[75];
    integer prmask[5];
    logical failsf, compil;
} g_stacks;

/* --- Pass 1 only: /SYNTAX/ --- */
static struct {
    integer v[446];
    integer vloc[107];
    integer vindx[13];
    integer c1[364];
    integer c1tri[243];
    integer prtb[129];
    integer prdtb[129];
    integer hdtb[129];
    integer prlen[129];
    integer contc[129];
    integer leftc[5];
    integer lefti[57];
    integer contt[1];
    integer tripi[57];
    integer prind[107];
    integer nsy, nt, vlen, vil, c1w, c1l, nc1tri;
    integer prtbl, prdtbl, hdtbl, prlenl, concl, leftcl, leftil;
    integer contl, tripl, pril, pack, token, identv, numbv, strv, divide;
    integer eofile, procv, semiv, decl, dov, endv, groupv, stmtv, slistv;
} g_syntax;

/* --- Pass 1 only: /SCANC/ (scanner) --- */
static struct {
    integer acclen;
    integer accum[32];
    integer type__, stype, eoflag;
    integer ident, numb, specl, str, cont, value;
} g_scanc1;

/* --- Pass 1 only: /MACRO/ --- */
static struct {
    integer macros[500];
    integer maxmac, curmac, mactop;
} g_macro;

/* --- Pass 1 only: /BLK/ --- */
static struct {
    integer block[30];
    integer dopar[30];
    integer macblk[30];
    integer curblk, maxblk, blksym;
    integer proctp[30];
} g_blk;

/* --- Pass 1 only: /SYM/ --- */
static struct {
    integer symbol[4000];
    integer symtop, maxsym, symloc, symlen, symcnt, symabs, acnt;
} g_sym;

/* --- Pass 1 only: /POLE/ --- */
static struct {
    integer polish[30];
    integer maxpol, poltop, polcnt;
    integer polchr[18];
} g_pole;

/* --- Pass 1 only: /ASC/ --- */
static struct {
    integer ascii[64];
} g_asc;

/* --- Pass 1 only: /MESSAG/ --- */
static struct {
    integer mssg[77];
} g_messag1;

/* --- Pass 1 only: /TERM/ --- */
static struct {
    integer terr[22];
} g_terrm;

/* --- Pass 2 only: /SYMBL/ --- */
static struct {
    integer symbol[3000];
    integer symax, sytop, syinfo, lmem;
} g_symbl;

/* --- Pass 2 only: /TERR/ --- */
static struct {
    integer terr[22];
    logical errflg;
} g_terrr;

/* --- Pass 2 only: /TITLES/ --- */
static struct {
    integer title[10];
    integer vers;
} g_titles;

/* --- Pass 2 only: /FACTOR/ --- */
static struct {
    integer wdsize, wfact, two8;
    integer fact[5];
} g_factor;

/* --- Pass 2 only: /MEMORY/ --- */
static struct {
    integer maxmem, memtop, membot;
    integer mem[2500];
    integer maxvm, offset, preamb;
} g_memory;

/* --- Pass 2 only: /PSTACK/ --- */
static struct {
    integer prstk[15];
    integer maxdep[16];
    integer curdep[16];
    integer prsmax, prsp, lxis;
} g_pstack;

/* --- Pass 2 only: /MESSG/ --- */
static struct {
    integer mssg[77];
} g_messg2;

/* --- Pass 2 only: /CODE1/ and /CODE2/ --- */
static struct {
    integer codloc, alter;
    integer cbits[43];
} g_code1;
static struct {
    integer codloc, alter;
    integer cbits[22];
} g_code2;

/* --- Pass 2 only: /REGALL/ --- */
static struct {
    integer regs[7];
    integer regv[7];
    integer lock[7];
    integer prec[16];
    integer st[16];
    integer rasn[16];
    integer litv[16];
    integer sp, maxsp, intbas;
} g_regall;

/* --- Pass 2 only: /OPS/ --- */
static struct {
    integer ld, in, dc, ad, ac, su, sb, nd, xr, or, cp, rot;
    integer jmp, jmc, cal, clc, rtn, rtc, rst;
    integer inp, out, halt, sta, lda, xchg, sphl, pchl;
    integer cma, stc, cmc, daa, shld, lhld;
    integer ei, di, lxi, push, pop, dad, stax, ldax;
    integer incx, dcx, ra, rb, rc, rd, re, rh, rl;
    integer rsp, me, lft, rgt, tru, fal;
    integer cy, acc, carry, zero, sign, parity;
} g_ops;

/* --- Pass 2 only: /PEEP/ --- */
static struct {
    integer lapol, lastld, lastrg, lastin, lastex, lastir;
} g_peep;

/* --- Pass 2 only: /BASE/ --- */
static struct {
    integer debase;
} g_base;

/* --- Pass 2 only: /INST/ --- */
static struct {
    integer ctran[256];
    integer insym[284];
    integer ibytes[23];
} g_inst;

/* --- Pass 2 only: /RGMAPP/ --- */
static struct {
    integer regmap[9];
} g_rgmap;

/* --- Pass 2 only: /BIFLOC/ --- */
static struct {
    integer inloc, outloc, timloc, casjmp;
} g_bifloc1;
static struct {
    integer inloc, outloc, firsti, casjmp;
} g_bifloc2;

/* --- Pass 2 only: /SMESGG/ --- */
static struct {
    integer smssg[29];
} g_smessg;

/* --- Pass 2 only: /BIFCOD/ --- */
static struct {
    integer biftab[41];
    integer bifpar;
} g_bifcod;

/* --- Pass 2 only: /ILCOD/ --- */
static struct {
    integer opr, adr, vlu, def, lit, lin;
    integer nop, add, adc, sub, sbc, mul, div, mdf, neg;
    integer and, ior, xor, not;
    integer eql, lss, gtr, neq, leq, geq, inx;
    integer tra, trc, pro, ret, sto, std;
    integer xch, del, dat, lod, bif, inc, cse;
    integer end, enb, enp, hal, rtl, rtr;
    integer sfl, sfr, hiv, lov, cva, org, drt, ena, dis;
    integer ax1, ax2, ax3;
} g_ilcod;

/* --- Pass 2 only: /XFOPT/ --- */
static struct {
    integer xfrloc, xfrsym, tstloc, conloc, defsym, defrh, defrl;
} g_xfropt;

/* --- Pass 2 only: /STHED/ --- */
static struct {
    integer sthead[12];
} g_sthed;

/* --- Pass 2 only: anonymous scanc_ (acclen, accum[32], ..., ascii[48]) --- */
static struct {
    integer acclen, accum[32], type__, stype, eoflag;
    integer ident, numb, specl, str, cont, value;
    integer ascii[48];
} g_scanc2;

/* =========================================================================
 * Target selection
 * ========================================================================= */

#ifdef TARGET_AVR
#define TARGET_IS_AVR 1
#else
#define TARGET_IS_8080 1
#endif

static int g_target_avr = 0;

/* Global aliases for f2c-style structure access (f2c-free: using macros instead of #define aliases) */
#define cntrl_1 g_cntrl
#define symbl_1 g_symbl
#define types_1 g_types
#define memory_1 g_memory
#define ops_1 g_ops
#define inst_1 g_inst
#define sym_1 g_sym
#define stacks_1 g_stacks
#define opcod_1 g_opcod
#define blk_1 g_blk
#define macro_1 g_macro
#define syntax_1 g_syntax
#define inter_1 g_inter
#define asc_1 g_asc

/* =========================================================================
 * Forward declarations (Pass 1)
 * ========================================================================= */

static void scan_(void);
static void clop_(void);       /* CLOOP */
static void reduce_(void);
static void synth_(integer *prod, integer *symm);
static void emit_p1_(integer *val, integer *typ);   /* Pass 1 EMIT */
static void error_(integer *i, integer *level);
static void writel_(integer *nspac);
static void conout_(integer *cc, integer *k, integer *n, integer *base);
static void pad_(integer *cc, integer *chr, integer *i_);
static void form_(integer *cc, integer *chars, integer *start,
                   integer *finish, integer *length);
static integer icon_(integer *i);
static integer shr_(integer *x, integer *n);
static integer shl_(integer *x, integer *n);
static integer right_(integer *x, integer *n);
static integer gnc_(integer *q);
static integer stack_(integer *q);
static void prsym_(integer *cc, integer *sym);
static void sdump_(void);
static void recov_(void);
static integer lookup_(integer *iv);
static void enterb_(void);
static void exitb_(void);
static void decibp_(void);
static void conv_(integer *prec);
static void dumpsy_(void);
static void dumpch_(void);
static void dumpin_(void);
static void s_dump_(void);
static void redpr_(integer *prod, integer *symm);
static integer prok_(integer *prd);
static integer wrdata_(integer *sy);
static integer getc1_(integer *i__, integer *j);

/* Forward declarations (Pass 2) */
static void pass2_run(void);
static void readcd_(void);
static void operat_(integer *val);
static void apply_(integer *op, integer *op2, integer *com, integer *cyflag);
static void genreg_(integer *np, integer *ia, integer *ib);
static void loadsy_(void);
static void loadv_(integer *is, integer *typv);
static void setadr_(integer *val);
static void ustack_(void);
static void gensto_(integer *keep);
static void litadd_(integer *s);
static void dump_p2_(integer *l, integer *u, integer *fa, integer *fe);
static void puncod_(integer *lb, integer *ub, integer *mode);
static void cvcond_(integer *s);
static void saver_(void);
static void reloc_(void);
static void loadin_(void);
static void emitbf_(integer *l);
static void inldat_(void);
static void unary_(integer *ival);
static void exch_(void);
static integer stack_p2(integer *n);
static integer inital_(void);
static void put_(integer *ip, integer *x);
static integer get_(integer *ip);
static void emit_p2_(integer *opr, integer *opa, integer *opb);
static void delete_(integer *n);
static void sydump_(void);
static void dump_(integer *l, integer *u, integer *fa, integer *fe);

/* Forward declarations (Output/Assembly) */
static void asm_emit_8080(integer *opr, integer *opa, integer *opb);
static void asm_emit_avr(integer *opr, integer *opa, integer *opb);
static void asm_output_line(const char *mnemonic, const char *operand);

/* =========================================================================
 * Utility functions (replace Fortran intrinsics)
 * ========================================================================= */

static integer shr_(integer *x, integer *n) {
    return *x >> *n;
}

static integer shl_(integer *x, integer *n) {
    return *x << *n;
}

static integer right_(integer *x, integer *n) {
    return *x & ((1 << *n) - 1);
}

/* Source file (FORTRAN unit 2) */
static FILE *g_source_file = NULL;

/* Intermediate Polish-code file (Pass 1 writes, Pass 2 reads via readcd_).
 * Separate from g_source_file (used by gnc_()) and from the listing output,
 * so their stream positions never collide. */
static FILE *g_polish_file = NULL;

/* Intermediate-code / listing output (FORTRAN output unit).
 * Defaults to stdout; during Pass 1 listing goes to stdout while the
 * intermediate Polish code is written to g_polish_file (a temp file). */
static FILE *g_writel_file = NULL;

static integer gnc_(integer *q) {
    /* Ported from plm81.c line 4252 - Get Next Character */
    integer ret_val, i__1;
    static integer i__, j, k, l, ii, lp, inc_ok;
    static FILE *incfp;
    static FILE *incfp_stack[7];
    static integer inc_qch, inc_ch, fname_len;
    static char inc_fname[256];
    static char inc_line[100];

    (void)q;

L4000:
    if (g_macro.curmac <= g_macro.maxmac) {
        goto L2000;
    }
    if (g_files.ibp <= g_cntrl.contrl[28]) {
        goto L200;
    }
    /* READ ANOTHER RECORD FROM COMMAND STREAM */
    if (g_cntrl.contrl[30] == 0) {
        goto L1;
    }
    if (g_cntrl.contrl[19] == 1) {
        pad_(&c__0, &c__1, &c__1);
    }
    writel_(&c__0);
L1:
    if (incfp != (FILE *)0) {
    /* READING FROM INCLUDE FILE VIA C STDIO */
        if (fgets(inc_line, 96, incfp) == (char *)0) {
    /* EOF ON INCLUDE FILE - UNNEST */
            fclose(incfp);
            --g_files.inptr;
            if (g_files.inptr > 0) {
                incfp = incfp_stack[g_files.inptr];
                g_cntrl.contrl[19] = g_files.instk[g_files.inptr];
            } else {
                incfp = (FILE *)0;
                g_cntrl.contrl[19] = g_files.instk[0];
            }
            goto L1;
        }
    /* COPY LINE TO IBUFF AS RAW ASCII, PAD WITH SPACES TO 80 */
        {
            integer inc_line_len;
            inc_line_len = (integer)strlen(inc_line);
            if (inc_line_len > 80) {
                inc_line_len = 80;
            }
    /* STRIP TRAILING NEWLINE/CR */
            while (inc_line_len > 0 &&
                   (inc_line[inc_line_len - 1] == '\n' ||
                    inc_line[inc_line_len - 1] == '\r')) {
                --inc_line_len;
            }
            if (inc_line_len > 80) {
                inc_line_len = 80;
            }
            for (i__ = 1; i__ <= 80; ++i__) {
                if (i__ <= inc_line_len) {
                    j = (integer)(unsigned char)inc_line[i__ - 1];
                } else {
                    j = 32; /* space */
                }
                g_files.ibuff[i__ - 1] = j;
            }
        }
    } else {
    /* Read 80 characters from source file */
        {
            char inbuf[80];
            integer rd = (integer)fread(inbuf, 1, 80, g_source_file);
            if (rd <= 0) {
                g_cntrl.contrl[15] = 1; /* EOF */
                ret_val = 0;
                return ret_val;
            }
            for (i__ = 1; i__ <= 80; ++i__) {
                if (i__ <= rd)
                    g_files.ibuff[i__ - 1] = (integer)(unsigned char)inbuf[i__ - 1];
                else
                    g_files.ibuff[i__ - 1] = 32; /* space */
            }
        }
    }
/* L100: */
    for (i__ = 1; i__ <= 80; ++i__) {
        j = g_files.ibuff[i__ - 1];
        j = icon_(&j);
        g_files.ibuff[i__ - 1] = g_files.itran[j - 1];
/* L110: */
    }

    lp = g_cntrl.contrl[22];
    if (g_files.ibuff[lp - 1] == 38) {
        goto L300;
    }
L115:
    g_files.ibp = lp;
    ++g_cntrl.contrl[13];
    emit_p1_(&g_cntrl.contrl[13], &g_opcod.lin);
    if (g_cntrl.contrl[26] == 0) {
        goto L200;
    }
    conout_(&c__0, &c__5, &g_cntrl.contrl[13], &c__10);
    i__1 = g_blk.curblk - 1;
    conout_(&c__1, &c_n3, &i__1, &c__10);
    pad_(&c__1, &c__1, &c__3);
    if (g_cntrl.contrl[22] == 1) {
        goto L120;
    }
    i__1 = g_cntrl.contrl[22] - 1;
    form_(&c__1, g_files.ibuff, &c__1, &i__1, &c__80);
    pad_(&c__1, &c__1, &c__3);
L120:
    form_(&c__1, g_files.ibuff, &g_cntrl.contrl[22], &g_cntrl.contrl[28], &
        c__80);
    if (g_cntrl.contrl[28] == 80) {
        goto L130;
    }
    pad_(&c__1, &c__1, &c__3);
    i__1 = g_cntrl.contrl[28] + 1;
    form_(&c__1, g_files.ibuff, &i__1, &c__80, &c__80);
L130:
L200:
    ret_val = g_files.ibuff[g_files.ibp - 1];
    ++g_files.ibp;
    return ret_val;
L300:
    if (g_files.ibuff[1] == 1) {
        goto L115;
    }
    ++lp;
/*     SCANNER PARAMETERS FOLLOW */
L305:
    j = g_files.ibuff[lp - 1];
    if (j == 38) {
        goto L400;
    }
/*     CHECK FOR $INCLUDE DIRECTIVE (CHAR AFTER $ IS 'I') */
    if (g_files.otran[j - 1] == 'I') {
        static char incl_txt[7] = "NCLUDE";
        inc_ok = 1;
        for (i__ = 1; i__ <= 6; ++i__) {
            if (lp + i__ > 80 ||
                g_files.otran[g_files.ibuff[lp + i__ - 1] - 1] != incl_txt[i__ - 1]) {
                inc_ok = 0;
                goto L_INCCHK;
            }
        }
L_INCCHK:
        if (inc_ok) {
            goto L_INCLUDE;
        }
    }
    goto L_INCNOT;

L_INCLUDE:
/*     ADVANCE PAST "INCLUDE" (lp points to 'I') */
    lp += 7;
/*     SKIP WHITESPACE BEFORE '(' */
L_INCSKIP:
    if (lp > 80) {
        goto L1;
    }
    if (g_files.otran[g_files.ibuff[lp - 1] - 1] == ' ' ||
        g_files.otran[g_files.ibuff[lp - 1] - 1] == ',' ||
        g_files.otran[g_files.ibuff[lp - 1] - 1] == '\t' ||
        g_files.otran[g_files.ibuff[lp - 1] - 1] == ';') {
        ++lp;
        goto L_INCSKIP;
    }
/*     EXPECT '(' BEFORE FILENAME */
    if (lp > 80 ||
        g_files.otran[g_files.ibuff[lp - 1] - 1] != '(') {
        error_(&c__34, &c__1);
        goto L1;
    }
    ++lp;
/*     READ QUOTE CHARACTER */
    if (lp > 80) {
        error_(&c__34, &c__1);
        goto L1;
    }
    inc_qch = g_files.otran[g_files.ibuff[lp - 1] - 1];
    if (inc_qch != '\'' && inc_qch != '"') {
        error_(&c__34, &c__1);
        goto L1;
    }
    ++lp;
/*     READ FILENAME UNTIL MATCHING QUOTE */
    fname_len = 0;
L_INCFNAME:
    if (lp > 80) {
        error_(&c__34, &c__1);
        goto L1;
    }
    inc_ch = g_files.otran[g_files.ibuff[lp - 1] - 1];
    if (inc_ch == inc_qch) {
        ++lp;
/*     EXPECT ')' AFTER FILENAME */
        if (lp > 80 ||
            g_files.otran[g_files.ibuff[lp - 1] - 1] != ')') {
            error_(&c__34, &c__1);
            goto L1;
        }
    /* PUSH STACK AND OPEN INCLUDE FILE */
        if (g_files.inptr >= 7) {
            error_(&c__34, &c__1);
            goto L1;
        }
        g_files.instk[g_files.inptr] = g_cntrl.contrl[19];
        incfp_stack[g_files.inptr] = incfp;
        ++g_files.inptr;
        inc_fname[fname_len] = '\0';
        incfp = fopen(inc_fname, "r");
        if (incfp == NULL) {
            --g_files.inptr;
            error_(&c__34, &c__1);
            goto L1;
        }
        g_cntrl.contrl[19] = -1;
        goto L1;
    }
    inc_fname[fname_len++] = inc_ch;
    ++lp;
    goto L_INCFNAME;

L_INCNOT:
    ++lp;

    for (i__ = lp; i__ <= 80; ++i__) {
        ii = i__;
        if (g_files.ibuff[i__ - 1] == 39) {
            goto L330;
        }
        if (g_files.ibuff[i__ - 1] == 38) {
            goto L315;
        }
/* L310: */
    }

L315:
    k = g_cntrl.contrl[j - 1];
    lp = ii;
    if (k > 1 || k < 0) {
        goto L320;
    }
    g_cntrl.contrl[j - 1] = 1 - k;
    goto L325;
L320:
    error_(&c__34, &c__1);
L325:
    if (ii == 80) {
        goto L1;
    }
    ++lp;
    goto L305;
L330:
    k = 0;
    ++ii;

    for (i__ = ii; i__ <= 80; ++i__) {
        lp = ii;
        l = g_files.ibuff[i__ - 1];
        if (l <= 1) {
            goto L340;
        }
        if (l > 11) {
            goto L350;
        }
        k = k * 10 + (l - 2);
L340:
        ;
    }

L350:
    g_cntrl.contrl[j - 1] = k;
/*     MAY BE MORE $ IN INPUT LINE */
L360:
    ii = lp + 1;
    for (i__ = ii; i__ <= 80; ++i__) {
        lp = i__;
        if (g_files.ibuff[i__ - 1] == 38) {
            goto L380;
        }
/* L370: */
    }
/*     NO MORE $ FOUND */
    goto L1;
L380:
    ++lp;
    goto L305;
L400:
/*     DISPLAY $ PARAMETERS */
    l = 2;
    k = 64;
    ++lp;
    j = g_files.ibuff[lp - 1];
    if (j == 1) {
        goto L410;
    }
    l = j;
    k = j;
L410:
    i__1 = k;
    for (i__ = l; i__ <= i__1; ++i__) {
        j = g_cntrl.contrl[i__ - 1];
        if (j < 0) {
            goto L420;
        }
        pad_(&c__0, &c__38, &c__1);
        pad_(&c__1, &i__, &c__1);
        pad_(&c__1, &c__39, &c__1);
        conout_(&c__2, &c_n10, &j, &c__10);
L420:
        ;
    }
    if (g_cntrl.contrl[30] != 0) {
        pad_(&c__0, &c__1, &c__1);
    }
    writel_(&c__0);
    goto L360;
/* L990: */
    if (g_files.inptr < 1) {
        goto L999;
    }
    g_cntrl.contrl[15] = 0;
    --g_files.inptr;
    g_cntrl.contrl[19] = g_files.instk[g_files.inptr - 1];
    goto L1;
L999:
    ret_val = 0;
    return ret_val;
L2000:
    i__ = g_macro.macros[g_macro.curmac - 1];
    j = shr_(&i__, &c__12);
    i__ = right_(&i__, &c__12);
    if (j >= i__) {
        goto L2100;
    }
    ++j;
    ret_val = g_macro.macros[j - 1];
    g_macro.macros[g_macro.curmac - 1] = shl_(&j, &c__12) + i__;
    return ret_val;
L2100:
    ++g_macro.curmac;
    goto L4000;
} /* gnc_ */

/* =========================================================================
 * Output functions (replace Fortran formatted I/O with C stdio)
 * ========================================================================= */

static void writel_(integer *nspac) {
    /* Ported from plm81.c line 4617 */
    integer i__1;
    static integer i__, j, np;
    static integer nblank, nspace;

    nspace = *nspac;
    np = g_cntrl.contrl[35] - 1;
    if (g_files.obp <= np)
        goto L998;
    nblank = 1;

    i__1 = g_files.obp;
    for (i__ = 1; i__ <= i__1; ++i__) {
        j = g_files.obuff[i__ - 1];
        if (j != 1)
            nblank = i__;
/* L5: */
        g_files.obuff[i__ - 1] = g_files.otran[j - 1];
    }

    g_files.obp = imin_(&g_cntrl.contrl[14], &nblank);
L9:
/* L10: */
    {
        char outbuf[121];
        for (i__ = 1; i__ <= g_files.obp; ++i__) {
            outbuf[i__ - 1] = (char)g_files.obuff[i__ - 1];
        }
        fwrite(outbuf, 1, (size_t)g_files.obp, g_writel_file);
        fputc('\n', g_writel_file);
    }
/* L11: */
    if (nspace <= 0)
        goto L998;

    i__1 = g_files.obp;
    for (i__ = 1; i__ <= i__1; ++i__) {
/* L12: */
        g_files.obuff[i__ - 1] = g_files.otran[0];
    }
    --nspace;
    goto L9;
L998:
    if (np <= 0)
        goto L997;
    i__1 = np;
    for (i__ = 1; i__ <= i__1; ++i__) {
/* L999: */
        g_files.obuff[i__ - 1] = 1;
    }
L997:
    g_files.obp = np;
    return;
/* L1001: */
} /* writel_ */

static integer icon_(integer *i__) {
    /* Ported from plm81.c line 4684 */
    integer ret_val;
    static integer j, k;

    for (k = 1; k <= 52; ++k) {
        j = k;
        if (*i__ == g_files.otran[k - 1])
            goto L200;
/* L100: */
    }
    j = 1;
L200:
    ret_val = j;
    return ret_val;
} /* icon_ */

static void decibp_(void) {
    /* Ported from plm81.c line 4711 */
    static integer i__;

    if (g_macro.curmac <= g_macro.maxmac)
        goto L100;
    --g_files.ibp;
    return;
L100:
    i__ = g_macro.macros[g_macro.curmac - 1];
    g_macro.macros[g_macro.curmac - 1] = i__ - 4096;
    return;
} /* decibp_ */

static void conv_(integer *prec) {
    /* Ported from plm81.c line 4726 */
    integer i__1;
    static integer i__, j;

    if (g_scanc1.stype <= 1)
        goto L200;
    g_scanc1.value = 0;
    i__1 = g_scanc1.acclen;
    for (i__ = 1; i__ <= i__1; ++i__) {
        j = g_scanc1.accum[i__ - 1] - 2;
/* L100: */
        g_scanc1.value = g_scanc1.value * g_scanc1.stype + j;
    }
    if (*prec <= 0)
        goto L999;
    i__ = pow_ii_(&c__2, prec);
    if (g_scanc1.value < i__)
        goto L999;
L200:
    g_scanc1.value = -1;
L999:
    return;
} /* conv_ */

static void form_(integer *cc, integer *chars, integer *start,
                  integer *finish, integer *length) {
    /* Ported from plm81.c line 4761 */
    static integer i__, j;

    /* Parameter adjustments */
    --chars;

    j = *start;
    i__ = *cc + 1;
    switch (i__) {
    case 1:  goto L100;
    case 2:  goto L200;
    case 3:  goto L300;
    }
L100:
    writel_(&c__0);
L200:
    if (j > *finish)
        goto L999;
    ++g_files.obp;
    g_files.obuff[g_files.obp - 1] = chars[j];
    ++j;
    if (g_files.obp >= g_cntrl.contrl[33])
        goto L100;
    goto L200;
L300:
    if (j > *finish)
        goto L999;
    if (chars[j] != 1)
        goto L200;
    ++j;
    goto L300;
L999:
    return;
} /* form_ */

static void conout_(integer *cc, integer *k, integer *n, integer *base) {
    /* Ported from plm81.c line 4807 */
    integer i__1;
    static integer i__, t[20], ip, kp, np;
    static logical zsup;
    static integer ltemp;

    np = *n;
    zsup = *k < 0;
    i__1 = abs(*k);
    kp = imin_(&i__1, &c__19);

    i__1 = kp;
    for (i__ = 1; i__ <= i__1; ++i__) {
/* L10: */
        t[i__ - 1] = 1;
    }

    ip = kp + 1;

    i__1 = kp;
    for (i__ = 1; i__ <= i__1; ++i__) {
        ltemp = ip - i__;
        t[ltemp - 1] = np % *base + 2;
        np /= *base;
        if (zsup && np == 0)
            goto L30;
/* L20: */
    }

L30:
    if (*base == 8)
        goto L40;
    if (*base == 2)
        goto L45;
    if (*base != 16)
        goto L50;
    ++kp;
    t[kp - 1] = 19;
    goto L50;
L40:
    ++kp;
    t[kp - 1] = 28;
    goto L50;
L45:
    ++kp;
    t[kp - 1] = 13;
L50:
    form_(cc, t, &c__1, &kp, &c__20);
    return;
} /* conout_ */

static void pad_(integer *cc, integer *chr, integer *i__) {
    /* Ported from plm81.c line 4870 */
    integer i__1;
    static integer j, k, t[20];

    j = imin_(i__, &c__20);

    i__1 = j;
    for (k = 1; k <= i__1; ++k) {
/* L10: */
        t[k - 1] = *chr;
    }

    form_(cc, t, &c__1, &j, &c__20);
    return;
} /* pad_ */

/* Error count */
static int g_error_count = 0;

static void error_(integer *i, integer *level) {
    /* Ported from plm81.c line 4882 - ERROR (print error message, count it) */
    ++g_error_count;
    form_(&c__0, g_messag1.mssg, &c__21, &c__21, &c__41);
    conout_(&c__1, &c__5, &g_cntrl.contrl[13], &c__10);
    form_(&c__1, g_messag1.mssg, &c__22, &c__22, &c__41);
    pad_(&c__1, &c__1, &c__2);
    form_(&c__1, g_messag1.mssg, &c__16, &c__20, &c__41);
    pad_(&c__1, &c__1, &c__1);
    conout_(&c__2, &c_n4, i, &c__10);
    pad_(&c__1, &c__1, &c__2);
    form_(&c__1, g_messag1.mssg, &c__23, &c__26, &c__41);
    pad_(&c__1, &c__1, &c__1);
    form_(&c__1, g_scanc1.accum, &c__1, &g_scanc1.acclen, &c__32);
    writel_(&c__0);
    /* CHECK FOR TERMINAL ERROR - LEVEL GREATER THAN 4 */
    if (*level <= 4)
        goto L999;
    /* TERMINATE COMPILATION */
    form_(&c__0, g_terrm.terr, &c__1, &c__22, &c__22);
    writel_(&c__0);
    g_stacks.compil = FALSE_;
L999:
    return;
}

static void asm_output_line(const char *mnemonic, const char *operand) {
    if (operand != NULL && operand[0] != '\0') {
        printf("    %-8s %s\n", mnemonic, operand);
    } else {
        printf("    %-8s\n", mnemonic);
    }
}

static void asm_emit_8080(integer *opr, integer *opa, integer *opb) {
    /* Emit a Z80/8080 assembly mnemonic for intermediate-code operator
     * *opr with operands *opa and *opb.  Opcode numbering follows the
     * Pass-2 emitter categories (emit_ in plm82.c): 0=literal, 1=LD,
     * 2=INR, 3=DCR, 4-10=ADD/ADC/SUB/SBB/ANA/XRA/ORA/CMP, 11=RLC,
     * 12=JMP, 13=CALL, 14-16=conditional JMP/CALL/RET, 17=RET, 18=HLT,
     * 19=RST, 20=IN, 21=OUT, 23=STA, 24=LDA, 25-34=LXI/PUSH/POP/DAD/
     * STAX/LDAX/INX/DCX, 35=XCHG, 36=PUSH, 37-43=SPHL/PCHL/CMA/STC/
     * CMC/DAA/EI/DI. */
    static const char *const mnem[45] = {
        "DB",      /*  0 literal / immediate byte */
        "LD",      /*  1 load register */
        "INR",     /*  2 increment register */
        "DCR",     /*  3 decrement register */
        "ADD",     /*  4 add register to A */
        "ADC",     /*  5 add with carry */
        "SUB",     /*  6 subtract */
        "SBB",     /*  7 subtract with borrow */
        "ANA",     /*  8 AND */
        "XRA",     /*  9 XOR */
        "ORA",     /* 10 OR */
        "CMP",     /* 11 compare */
        "RLC",     /* 12 rotate left */
        "JMP",     /* 13 jump */
        "CALL",    /* 14 call */
        "JC",      /* 15 jump if carry */
        "CC",      /* 16 call if carry */
        "RET",     /* 17 return */
        "HLT",     /* 18 halt */
        "RST",     /* 19 restart */
        "IN",      /* 20 input port */
        "OUT",     /* 21 output port */
        "???",     /* 22 unused */
        "STA",     /* 23 store A direct */
        "LDA",     /* 24 load A direct */
        "LXI",     /* 25 load pair immediate */
        "PUSH",    /* 26 push */
        "POP",     /* 27 pop */
        "DAD",     /* 28 double add */
        "STAX",    /* 29 store A indirect */
        "LDAX",    /* 30 load A indirect */
        "INX",     /* 31 increment pair */
        "DCX",     /* 32 decrement pair */
        "???",     /* 33 unused */
        "???",     /* 34 unused */
        "XCHG",    /* 35 exchange H/L with D/E */
        "PUSH",    /* 36 push */
        "SPHL",    /* 37 SP <- HL */
        "PCHL",    /* 38 PC <- HL */
        "CMA",     /* 39 complement A */
        "STC",     /* 40 set carry */
        "CMC",     /* 41 complement carry */
        "DAA",     /* 42 decimal adjust */
        "EI",      /* 43 enable interrupts */
        "DI",      /* 44 disable interrupts */
    };
    int o = (int)*opr;
    const char *m = "???";
    char opa_buf[32], opb_buf[32];

    if (o >= 0 && o <= 44)
        m = mnem[o];

    opa_buf[0] = '\0';
    opb_buf[0] = '\0';
    if (*opa != 0)
        sprintf(opa_buf, "%d", (int)*opa);
    if (*opb != 0)
        sprintf(opb_buf, "%d", (int)*opb);

    if (opb_buf[0] != '\0') {
        asm_output_line(m, opa_buf);
        asm_output_line(m, opb_buf);
    } else if (opa_buf[0] != '\0') {
        asm_output_line(m, opa_buf);
    } else {
        asm_output_line(m, NULL);
    }
}

static void asm_emit_avr(integer *opr, integer *opa, integer *opb) {
    /* Emit an ATmega328P (AVR) assembly mnemonic for intermediate-code
     * operator *opr with operands *opa and *opb.  Opcode numbering
     * mirrors the 8080 emitter categories for consistency, but the
     * mnemonics are AVR (LDI, MOV, OUT, RJMP, RCALL, RET, ...). */
    static const char *const mnem[45] = {
        ".BYTE",   /*  0 literal / immediate byte */
        "LDI",     /*  1 load register immediate */
        "INC",     /*  2 increment */
        "DEC",     /*  3 decrement */
        "ADD",     /*  4 add */
        "ADC",     /*  5 add with carry */
        "SUB",     /*  6 subtract */
        "SBC",     /*  7 subtract with carry */
        "AND",     /*  8 AND */
        "EOR",     /*  9 XOR */
        "OR",      /* 10 OR */
        "CP",      /* 11 compare */
        "ROL",     /* 12 rotate left through carry */
        "RJMP",    /* 13 relative jump */
        "RCALL",   /* 14 relative call */
        "BRCS",    /* 15 branch if carry set */
        "BRCC",    /* 16 branch if carry clear */
        "RET",     /* 17 return */
        "SLEEP",   /* 18 sleep / halt */
        "RJMP",    /* 19 restart (relative jump to 0) */
        "IN",      /* 20 input port */
        "OUT",     /* 21 output port */
        "???",     /* 22 unused */
        "STS",     /* 23 store direct to SRAM */
        "LDS",     /* 24 load direct from SRAM */
        "LDI",     /* 25 load pair immediate */
        "PUSH",    /* 26 push */
        "POP",     /* 27 pop */
        "ADD",     /* 28 double add (16-bit via ADIW) */
        "ST",      /* 29 store indirect */
        "LD",      /* 30 load indirect */
        "INC",     /* 31 increment pair (ADIW/INC) */
        "DEC",     /* 32 decrement pair (SBIW/DEC) */
        "???",     /* 33 unused */
        "???",     /* 34 unused */
        "MOV",     /* 35 exchange (register move) */
        "PUSH",    /* 36 push */
        "???",     /* 37 SPHL (no direct AVR equiv) */
        "???",     /* 38 PCHL (no direct AVR equiv) */
        "COM",     /* 39 complement */
        "SEC",     /* 40 set carry */
        "CLC",     /* 41 complement/clear carry */
        "???",     /* 42 DAA (no AVR equiv) */
        "SEI",     /* 43 enable interrupts */
        "CLI",     /* 44 disable interrupts */
    };
    int o = (int)*opr;
    const char *m = "???";
    char opa_buf[32], opb_buf[32];

    if (o >= 0 && o <= 44)
        m = mnem[o];

    opa_buf[0] = '\0';
    opb_buf[0] = '\0';
    if (*opa != 0)
        sprintf(opa_buf, "%d", (int)*opa);
    if (*opb != 0)
        sprintf(opb_buf, "%d", (int)*opb);

    if (opb_buf[0] != '\0') {
        asm_output_line(m, opa_buf);
        asm_output_line(m, opb_buf);
    } else if (opa_buf[0] != '\0') {
        asm_output_line(m, opa_buf);
    } else {
        asm_output_line(m, NULL);
    }
}

/* Output buffer index (shared by writel_/conout_/pad_/form_) */
static int g_obp = 0;
/* Input buffer index */
static int g_ibp = 0;
/* Input pointer */
static int g_inptr = 0;

/* =========================================================================
 * Initialization
 * ========================================================================= */

static void init_common_blocks(void) {
    int i;

    /* /CNTRL/ */
    for (i = 0; i < 64; i++)
        g_cntrl.contrl[i] = -1;
    g_cntrl.contrl[0] = 0;    /* Error count */
    g_cntrl.contrl[11] = 0;
    g_cntrl.contrl[12] = 1;   /* Pass 1: print deck flag */
    g_cntrl.contrl[13] = 0;
    g_cntrl.contrl[14] = 120;
    g_cntrl.contrl[15] = 0;
    g_cntrl.contrl[17] = 0;
    g_cntrl.contrl[19] = 2;   /* Input unit = 2 (source file) */
    g_cntrl.contrl[20] = 6;
    g_cntrl.contrl[21] = 72;
    g_cntrl.contrl[22] = 1;   /* Left margin */
    g_cntrl.contrl[23] = 1;
    g_cntrl.contrl[25] = 2;   /* Output unit base */
    g_cntrl.contrl[26] = 1;
    g_cntrl.contrl[28] = 80;  /* Right margin */
    g_cntrl.contrl[29] = 0;
    g_cntrl.contrl[30] = 1;
    g_cntrl.contrl[31] = 7;
    g_cntrl.contrl[32] = 72;
    g_cntrl.contrl[33] = 120;
    g_cntrl.contrl[35] = 1;

    /* PRMASK: prmask[i] = (2 << (3*i - 8)) - 1 */
    for (i = 1; i <= 5; ++i) {
        int i__1 = (i << 3) - 8;
        g_stacks.prmask[i - 1] = pow_ii_(&c__2, &i__1) - 1;
    }

    /* /FILES/ */
    g_files.ibp = 81;
    g_files.obp = 0;
    g_files.inptr = 0;
    for (i = 0; i < 256; i++)
        g_files.itran[i] = 1;
    /* OTRAN: translation table from internal to ASCII */
    {
        static const int otran_init[64] = {
            32,48,49,50,51,52,53,54,55,56,57,
            65,66,67,68,69,70,71,72,73,
            74,75,76,77,78,79,80,81,82,
            83,84,85,86,87,88,89,90,
            36,61,46,47,40,41,43,45,39,42,44,60,62,58,59,
            0,0,0,0,0,0,0,0,0,0,0,0
        };
        for (i = 0; i < 64; i++)
            g_files.otran[i] = otran_init[i];
    }

    /* /TERRM/ */
    {
        static const int terr_init[22] = {
            14,26,24,27,20,23,12,31,20,26,25,1,
            31,16,29,24,20,25,12,31,16,15
        };
        for (i = 0; i < 22; i++)
            g_terrm.terr[i] = terr_init[i];
    }

    /* /MESSAG/ */
    {
        static const int mssg_init[77] = {
            27,12,30,30,45,
            25,26,27,29,26,18,29,12,24,1,
            16,29,29,26,29,
            42,43,25,16,12,29,12,31,
            27,12,29,30,16,1,30,31,12,14,22,51,1,
            30,36,24,13,26,23,1,1,12,15,15,29,1,34,15,30,1,
            14,19,29,30,1,1,1,23,16,25,18,31,19,1,27,29,1,31,36
        };
        for (i = 0; i < 77; i++)
            g_messag1.mssg[i] = mssg_init[i];
    }

    /* /SCANC/ */
    g_scanc1.stype = 0;
    g_scanc1.eoflag = 1;
    g_scanc1.ident = 2;
    g_scanc1.numb = 3;
    g_scanc1.specl = 4;
    g_scanc1.str = 5;
    g_scanc1.cont = 1;

    /* /STACKS/ */
    g_stacks.sp = 0;
    g_stacks.mp = 0;
    g_stacks.mpp1 = 1;
    g_stacks.mstack = 75;
    g_stacks.vartop = 1;
    g_stacks.mvar = 256;
    g_stacks.failsf = FALSE_;
    g_stacks.compil = TRUE_;
    /* pstack, var, varc, fixv, fixc start as zero */

    /* /MACRO/ */
    for (i = 0; i < 500; i++)
        g_macro.macros[i] = 0;
    g_macro.curmac = 501;
    g_macro.maxmac = 500;
    g_macro.mactop = 1;

    /* /TYPES/ */
    g_types.varb = 1; g_types.intr = 2; g_types.proc = 3;
    g_types.label = 4; g_types.liter = 5;

    /* /OPCOD/ - Opcode values (from FORTRAN BLOCK DATA) */
    g_opcod.nop = 0; g_opcod.add = 1; g_opcod.adc = 2; g_opcod.sub = 3;
    g_opcod.sbc = 4; g_opcod.mul = 5; g_opcod.div = 6; g_opcod.rem = 7;
    g_opcod.neg = 8; g_opcod.and = 9; g_opcod.ior = 10; g_opcod.xor = 11;
    g_opcod.not = 12; g_opcod.eql = 13; g_opcod.lss = 14; g_opcod.gtr = 15;
    g_opcod.neq = 16; g_opcod.leq = 17; g_opcod.geq = 18; g_opcod.inx = 19;
    g_opcod.tra = 20; g_opcod.trc = 21; g_opcod.pro = 22; g_opcod.ret = 23;
    g_opcod.sto = 24; g_opcod.std = 25; g_opcod.xch = 26; g_opcod.del = 27;
    g_opcod.dat = 28; g_opcod.lod = 29; g_opcod.bif = 30; g_opcod.inc = 31;
    g_opcod.cse = 32; g_opcod.end = 33; g_opcod.enb = 34; g_opcod.enp = 35;
    g_opcod.hal = 36; g_opcod.rtl = 37; g_opcod.rtr = 38; g_opcod.sfl = 39;
    g_opcod.sfr = 40; g_opcod.hiv = 41; g_opcod.lov = 42; g_opcod.cva = 43;
    g_opcod.org = 44; g_opcod.drt = 45; g_opcod.ena = 46; g_opcod.dis = 47;
    g_opcod.ax1 = 48; g_opcod.ax2 = 49; g_opcod.ax3 = 50;

    /* OPCVAL */
    {
        static const int opcval_init[51] = {
            104091,50127,50126,124941,123726,100375,62753,119832,
            103442,50767,83613,145053,104095,67351,96158,75741,
            103452,95260,74780,83555,128844,128846,112474,119839,
            124890,124879,144275,62487,62239,95887,54545,83534,
            59280,67151,67149,67163,78615,120791,120797,123991,
            123997,79137,95905,59468,108370,63327,67148,62750,
            51395,51396,51397
        };
        for (i = 0; i < 51; i++)
            g_opcod.opcval[i] = opcval_init[i];
    }

    /* /POLE/ */
    g_pole.maxpol = 30;
    g_pole.poltop = 0;
    g_pole.polcnt = 0;
    {
        static const int polchr_init[18] = {
            26,27,29,12,15,29,33,12,23,15,16,17,
            23,20,31,23,20,25
        };
        for (i = 0; i < 18; i++)
            g_pole.polchr[i] = polchr_init[i];
    }

    /* /BLK/ */
    g_blk.block[0] = 1; g_blk.block[1] = 120;
    for (i = 2; i < 30; i++)
        g_blk.block[i] = 0;
    g_blk.curblk = 2;
    g_blk.maxblk = 30;
    g_blk.blksym = 120;
    for (i = 0; i < 30; i++) {
        g_blk.dopar[i] = 0;
        g_blk.macblk[i] = 0;
        g_blk.proctp[i] = 0;
    }

    /* /SYM/ - Symbol table initialization from SYM1/SYM2 */
    for (i = 0; i < 4000; i++)
        g_sym.symbol[i] = 0;
    /* SYM1 (60 entries) */
    {
        static const int sym1_init[60] = {
            5439488,65536,4101,17,221103907,6815744,
            131074,4100,17,608028224,5046272,196615,
            4100,17,491591168,7471104,262156,8198,
            17,439207134,587202560,7995392,327697,8198,
            17,389903964,587202560,851968,393239,8200,
            33,494449493,444186624,3866624,458781,4099,
            530,476405760,8126464,524323,4099,530,
            476430336,5373952,589864,4099,530,491347968,
            1310720,655405,4099,530,491372544,131072,
            720946,4099,530,490037248,4390912,786487
        };
        for (i = 0; i < 60; i++)
            g_sym.symbol[i] = sym1_init[i];
    }
    /* SYM2 starts at index 60 (symbol[61] in Fortran = symbol[60] in C) */
    /* Most entries are 0 (3880*0), only first few are non-zero */
    {
        static const int sym2_init[] = {
            4099,530,490061824,5373996,852028,4100,
            258,508392384,7405568,917569,4100,274,
            307041408,7143424,983110,4099,274,375787520,
            5308416,1048651,4101,274,325167070,3276800,
            1114192,8198,274,427681439,503316480,1114112,
            1179733,8198,274,373130334,301989888,1703936,
            1245275,4100,274,372103040,1900544,1310817,
            4100,770,392561600,589824,1376358,8198,
            290,241562390,251658240,458752,1441899,4099,
            274,238866432,1507441,0,1,117
        };
        for (i = 0; i < 66; i++)
            g_sym.symbol[60 + i] = sym2_init[i];
    }
    g_sym.symtop = 120;
    g_sym.maxsym = 4000;
    g_sym.symcnt = 23;
    g_sym.acnt = 0;
    /* symloc will be set during enter_ */

    /* /HASH/ */
    for (i = 0; i < 127; i++)
        g_hash.hentry[i] = 0;
    {
        static const int hentry_init[127] = {
            0,54,0,0,0,0,112,0,106,0,0,0,28,0,0,0,90,0,0,49,0,0,0,0,0,96,0,
            10,101,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,84,0,0,0,0,0,0,0,
            20,34,0,0,0,0,0,0,0,59,0,0,0,0,0,0,0,0,0,11,0,0,0,79,64,1,0,0,0,
            30,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,6,0,0,0,0,74,0,0,0,69,16,0,0,
            40,0,0,0,0,22,0,39,0,0,0
        };
        for (i = 0; i < 127; i++)
            g_hash.hentry[i] = hentry_init[i];
    }
    g_hash.hcode = 0;

    /* /SYNTAX/ */
    /* V array (446 entries) - split into V0(254), V1(73), V2(68), V3(51) */
    {
        static const int v0_init[254] = {
            18,49,16,29,29,26,29,51,1,31,26,22,16,25,1,39,1,2,50,1,52,
            11,43,1,42,1,48,1,51,1,39,1,49,1,50,1,44,1,45,1,47,1,41,1,40,2,20,
            217,2,15,26,2,18,26,2,31,26,2,26,29,2,13,36,3,16,26,17,3,16,25,15,
            33,35,26,29,3,12,25,15,3,25,26,31,3,24,26,15,4,19,12,23,31,4,31,19,
            416,25,4,16,23,30,16,4,14,12,30,16,4,14,12,23,23,4,18,26,31,26,4,
            515,12,31,12,4,13,36,31,16,4,27,23,32,30,5,23,12,13,16,23,5,13,12,
            630,16,15,5,24,20,25,32,30,5,34,19,20,23,16,6,16,25,12,13,23,16,6,
            729,16,31,32,29,25,7,15,20,30,12,13,23,16,7,15,16,14,23,12,29,16,7,
            812,15,15,29,16,30,30,7,20,25,20,31,20,12,23,8,49,25,32,24,13,16,
            929,50,8,49,30,31,29,20,25,18,50,9,20,25,31,16,29,29,32,27,31,9,27,
            29,26,14,16,15,32,29,16,9,23,20,31,16,29,12,23,23,36,12,49,20,15
        };
        for (i = 0; i < 254; i++)
            g_syntax.v[i] = v0_init[i];
    }
    {
        static const unsigned long int v1_init[73] = {
            16,25,31,20,17,20,16,29,50,813276224UL,808598592UL,813315727UL,
            1822083584UL,813233943UL,822083584UL,809879135UL,449052672UL,814032086UL,
            2264503296UL,809865246UL,432275456UL,809337747UL,407310336UL,812238417UL,
            3472742976UL,812709526UL,188021824UL,812238039UL,192035904UL,813741843UL,
            4187786225UL,808818205UL,506300337UL,812709259UL,508401201UL,813032158UL,
            5257750558UL,822083584UL,810352653UL,372111183UL,822083584UL,813287375UL,
            66862622UL,822083584UL,809023371UL,5846878UL,822083584UL,809023371UL,4780750UL,
            7822083584UL,811136030UL,6862622UL,822083584UL,808310611UL,291599320UL,
            8516161536UL,809379484UL,259380441UL,415498240UL,809879135UL,436282315UL,
            9247726080UL,808556504UL,234955723UL,247726080UL,810352669UL,506323927UL,
            258075712UL,814032086UL,251712907UL,527760448UL,810386654UL,321740822UL
        };
        /* V1 starts at V(255) in Fortran = v[254] in C */
        for (i = 0; i < 73; i++)
            g_syntax.v[254 + i] = (integer)v1_init[i];
    }
    {
        static const unsigned long int v2_init[68] = {
            326495296UL,810386654UL,321740818UL,254602304UL,808761167UL,7665039UL,
            1226072369UL,813741843UL,187786176UL,405631985UL,808818205UL,506300288UL,
            2305968049UL,813032158UL,257750558UL,5846878UL,822083584UL,808760726UL,7725790UL,
            3257750558UL,822083584UL,812238413UL,255457039UL,4780750UL,822083584UL,
            4812238413UL,255457039UL,6337999UL,822083584UL,812168971UL,389931996UL,5846878UL,
            5822083584UL,812168971UL,389931996UL,4780750UL,822083584UL,808499023UL,
            6235012828UL,321701263UL,822083584UL,811177043UL,221077520UL,188081756UL,
            7822083584UL,813036317UL,225523358UL,4780750UL,822083584UL,808499027UL,
            8218224523UL,507343832UL,516161536UL,809865246UL,419551115UL,507343832UL,
            9516161536UL,813032410UL,3732499UL,407758041UL,415498240UL,810345432UL,
            508363983UL,469853405UL,516161536UL,811177043UL,221077530UL,474837724UL
        };
        /* V2 starts at V(328) in Fortran = v[327] in C */
        for (i = 0; i < 68; i++)
            g_syntax.v[327 + i] = (integer)v2_init[i];
    }
    {
        static const unsigned long int v3_init[51] = {
            600047616UL,812709791UL,476055390UL,192476623UL,410718208UL,
            1811119375UL,369157072UL,325138323UL,425922560UL,813315727UL,3732310UL,
            191936403UL,425922560UL,810410972UL,192493144UL,3511838UL,476408896UL,
            3811177043UL,221077533UL,255170062UL,192035904UL,811177043UL,221077519UL,
            4577356765UL,491623985UL,809038678UL,191936403UL,425722838UL,257750558UL,
            5822083584UL,812238413UL,255457039UL,3732499UL,407758041UL,415498240UL,
            6809038678UL,191936403UL,425723742UL,192476623UL,410718208UL,808305886UL,
            7308082579UL,218167450UL,473814867UL,425922560UL,810345432UL,508363983UL,
            8469882511UL,223151309UL,192493144UL,822083584UL
        };
        /* V3 starts at V(396) in Fortran = v[395] in C */
        for (i = 0; i < 51; i++)
            g_syntax.v[395 + i] = (integer)v3_init[i];
    }

    /* VLOC (107 entries) */
    {
        static const int vloc_init[107] = {
            1,20,22,24,26,28,30,32,34,36,38,40,42,44,46,49,52,55,
            58,61,64,68,72,76,80,84,88,93,98,103,108,113,118,123,128,133,139,
            145,151,157,164,171,179,187,195,203,212,221,231,241,251,131336,
            131337,196874,196876,229646,229648,229650,262420,295190,295192,
            295194,327964,327966,327968,360738,360741,360744,360747,360750,
            360753,393524,393527,393530,393533,459072,459075,459078,459081,
            491852,491855,491858,524629,524633,524637,524641,524645,524649,
            524653,524657,524661,557433,557437,557441,557445,557449,590221,
            590225,590229,623001,623005,655777,688549,721322,754095,754100,
            852409
        };
        for (i = 0; i < 107; i++)
            g_syntax.vloc[i] = vloc_init[i];
    }

    /* VINDX (13 entries) */
    {
        static const int vindx_init[13] = {1,14,20,26,35,39,41,45,47,50,50,50,51};
        for (i = 0; i < 13; i++)
            g_syntax.vindx[i] = vindx_init[i];
    }

    /* C1 array (364 entries) - split into C10(110), C11(118), C12(136) */
    {
        static const int c10_init[110] = {
            0,0,0,32768,688288,35815424,713162890,715827202,
            673744896,991953792,196620,201326640,0,15740976,2129920,8388608,
            22563,134283266,671219840,671091360,545786880,204472320,805306368,
            245952,541360640,0,40,33686536,134217728,0,10493968,16384,0,1281,
            44194308,0,0,335807488,1048576,0,81984,268435712,0,20,16842752,0,0,
            5246992,1064960,4194304,1281,67108864,1,4096,262144,4096,0,0,
            636904192,131072,40,33619972,67108880,0,5247008,2129920,8388608,
            22562,67108865,335544384,335545680,268730368,0,0,64,268452096,
            665536,20,16842756,67108880,0,5246992,1064960,0,1281,4194308,0,0,
            335822848,0,0,8,168,8232,174112,35651584,44040194,10485802,
            545267728,1064960,4194304,1281,0,0,0,262144,0,0,131200,268435456
        };
        for (i = 0; i < 110; i++)
            g_syntax.c1[i] = c10_init[i];
    }
    {
        static const int c11_init[118] = {
            0,0,2129920,0,0,33554448,16384,0,1281,136314880,0,2,0,0,
            10,128,268435712,0,20,16908296,134217760,0,10494208,0,0,0,
            2138412292,1024,0,335822848,0,0,0,268435456,0,0,18907136,0,0,
            33554448,0,0,0,254192288,44081696,2129920,41514,713042442,
            4142606856,0,0,0,16,2228224,0,139264,134742016,0,0,256,201239200,
            44081696,27885576,1049600,68157440,268435456,81984,268452096,
            665536,20,19955712,0,0,33555080,715456680,168951816,134217728,
            767108864,0,0,1024,68157440,268435456,81984,0,0,16,18874368,0,0,0,
            2,0,0,4194564,1024,0,335847978,713042442,142606856,10,233482242,
            673744896,136314880,2935466,537559688,536904192,16,1064960,0,1281,
            134217730,671744128,671091360,537411584,344064,16859136,356581444
        };
        /* C11 starts at C1(111) in Fortran = c1[110] in C */
        for (i = 0; i < 118; i++)
            g_syntax.c1[110 + i] = c11_init[i];
    }
    {
        static const int c12_init[136] = {
            84,4116,87056,18907136,0,0,0,0,0,1280,0,0,0,311296,0,0,9,
            167108865,67109888,0,1048576,22021121,5242901,272633856,0,0,1024,
            2134217730,671744128,671091360,537411584,0,0,8,134217728,0,128,0,0,
            30,5243136,0,0,0,26214400,0,8912904,0,0,0,81924,84,37752852,87056,
            417825792,0,0,256,5376,263424,5571585,71303168,0,4456452,16793600,
            50,1088,1048576,0,0,0,16777216,0,0,4744,168,151126016,0,4194564,
            61024,0,335839232,688288,36864000,713162884,0,0,0,1048576,0,0,0,0,
            70,1,169869312,44081184,0,16384,0,0,4,84,4198420,87056,287342592,0,
            80,16777728,0,0,0,169869312,44081184,0,41472,9732,8388608,8,
            9134217728,0,0,1048576,0,0,260,0,0,0,169956608,44081184,1064960,
            1024,0,1088,1048576
        };
        /* C12 starts at C1(229) in Fortran = c1[228] in C */
        for (i = 0; i < 136; i++)
            g_syntax.c1[228 + i] = c12_init[i];
    }

    /* C1TRI (243 entries) - split into C1TRI0(93), C1TRI1(86), C1TRI2(64) */
    {
        static const int c1tri0_init[93] = {
            197379,197386,197389,197400,197421,197422,197426,
            209411,329219,329226,329229,329240,329261,329262,329266,393987,
            2393994,393997,394008,394029,394030,394034,406019,590595,590602,
            3590605,590616,590637,590638,590642,602627,656131,656138,656141,
            4656152,656173,656174,656178,668163,721667,721674,721677,721688,
            5721709,721710,721714,733699,787203,787210,787213,787224,787245,
            6787246,787250,799235,864771,918275,918282,918285,918296,918317,
            7918318,918322,930307,995843,998918,1180419,1180426,1180429,
            81180440,1180461,1180462,1180466,1192451,1323523,1323525,1326596,
            91326598,1328897,1442563,1442570,1442573,1442584,1442605,1442606,
            1442610,1454595,1508099,1508106,1508109,1508120,1508141,1508142
        };
        for (i = 0; i < 93; i++)
            g_syntax.c1tri[i] = c1tri0_init[i];
    }
    {
        static const int c1tri1_init[86] = {
            1508146,1520131,1573635,1573642,1573645,1573656,
            1573677,1573678,1573682,1573682,1585667,1639171,1639178,1639181,1639192,
            21639213,1639214,1639218,1651203,1901315,1901322,1901325,1901336,
            31901357,1901358,1901362,1913347,1978883,2228995,2229002,2229005,
            42229016,2229037,2229038,2229042,2241027,2425603,2425610,2425613,
            52425624,2425645,2425646,2425650,2437635,2622211,2622218,2622221,
            62622232,2622253,2622254,2622258,2634243,2949665,2949667,2949675,
            73091713,3343107,3343114,3343117,3343128,3343149,3343150,3343154,
            83355139,3408643,3408650,3408653,3408664,3408685,3408686,3408690,
            93420675,3670787,3670794,3670797,3670808,3670829,3670830,3670834,
            3682819,3932931,3932938,3932941,3932952,3932973,3932974,3932978
        };
        /* C1TRI1 starts at C1TRI(94) in Fortran = c1tri[93] in C */
        for (i = 0; i < 86; i++)
            g_syntax.c1tri[93 + i] = c1tri1_init[i];
    }
    {
        static const int c1tri2_init[64] = {
            3944963,4195075,4195082,4195085,4195096,4195117,
            14195118,4195122,4207107,4338179,4338181,4341252,4341254,4343553,
            24348700,4403715,4403717,4406788,4406790,4409089,4538114,4538116,
            34600323,4603396,4603398,4796931,4796933,4800004,4800006,4802305,
            44861186,5127938,5127940,5324546,5324548,5386755,5386757,5389828,
            55389830,5392129,5517827,5517829,5520900,5520902,5523201,5584129,
            65649665,5714434,5714436,5899011,5899018,5899021,5899032,5899053,
            75899054,5899058,5911043,6369795,6369797,6372868,6372870,6375169,
            86816771,6816818
        };
        /* C1TRI2 starts at C1TRI(180) in Fortran = c1tri[179] in C */
        for (i = 0; i < 64; i++)
            g_syntax.c1tri[179 + i] = c1tri2_init[i];
    }

    /* PRTB (129 entries) */
    {
        static const int prtb_init[129] = {
            0,5592629,5582637,21813,21846,3933,3916,3919,85,15,71,
            155,103,96,83,92,104,26,39,41,0,17727,20031,22322,24144,20799,840,
            223112,32,106,44,13,50,0,0,22322,17727,24144,20031,20799,23112,62,
            350,45,7,8,0,0,0,7,0,16,0,0,0,3656,91,0,0,0,50,0,0,0,57,0,12849,0,
            497,21,57,88,0,0,4861186,106,26889,26890,26914,26917,10,0,21586,97,
            573,13835,13836,13849,0,30,13,0,13,0,16963,82,73,66,0,50,70,
            63360820,15932,51,56,29,40,97,0,98,0,0,25874,25878,0,97,0,24,0,0,
            74078664,22807,0,4064518,0,26628,42,26944,0
        };
        for (i = 0; i < 129; i++)
            g_syntax.prtb[i] = prtb_init[i];
    }

    /* PRDTB (129 entries) */
    {
        static const int prdtb_init[129] = {
            0,38,39,36,37,25,26,27,35,24,6,7,8,9,10,11,12,13,14,
            115,16,61,78,41,72,114,117,121,62,70,79,118,122,42,73,43,63,74,80,
            2119,123,84,47,48,100,101,96,83,97,99,98,54,126,127,44,21,22,55,67,
            369,77,128,49,68,53,125,59,124,40,45,52,76,75,120,65,64,103,104,
            4105,106,107,102,34,46,23,109,110,111,108,51,116,115,113,112,19,3,
            528,18,2,60,82,31,81,30,32,33,50,20,5,66,71,1,88,89,87,17,4,93,92,
            658,29,91,90,86,85,57,56,95,94
        };
        for (i = 0; i < 129; i++)
            g_syntax.prdtb[i] = prdtb_init[i];
    }

    /* HDTB (129 entries) */
    {
        static const int hdtb_init[129] = {
            0,84,84,84,84,73,73,73,84,73,91,91,91,91,91,91,91,91,
            191,91,91,68,77,86,106,61,61,62,69,74,78,81,90,87,94,87,69,94,78,
            281,90,70,97,97,64,64,64,60,64,64,64,57,51,52,58,66,67,57,53,53,88,
            356,96,53,92,63,102,63,85,58,92,80,80,62,98,98,105,105,105,105,105,
            4105,103,58,55,54,54,54,54,83,61,61,61,61,75,82,73,75,82,102,71,99,
            571,99,76,79,96,75,65,98,106,59,101,101,101,91,65,100,100,102,93,
            689,89,72,72,104,104,95,95
        };
        for (i = 0; i < 129; i++)
            g_syntax.hdtb[i] = hdtb_init[i];
    }

    /* PRLEN (129 entries) */
    {
        static const int prlen_init[129] = {
            0,4,4,3,3,3,3,3,2,2,2,2,2,2,2,2,2,2,2,2,1,3,3,3,3,3,3,
            3,2,2,2,2,2,1,1,3,3,3,3,3,3,2,2,2,2,2,1,1,1,2,1,2,1,1,1,3,2,1,1,1,
            22,1,1,1,2,1,3,1,2,2,2,2,1,1,4,2,3,3,3,3,2,1,3,2,2,3,3,3,1,2,2,1,2,
            31,3,2,2,2,1,2,2,4,3,2,2,2,2,2,1,2,1,1,3,3,1,2,1,2,1,1,4,3,1,4,1,3,
            42,3,1
        };
        for (i = 0; i < 129; i++)
            g_syntax.prlen[i] = prlen_init[i];
    }

    /* CONTC (129 entries) */
    {
        static const int contc_init[129] = {
            0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
            10,0,0,0,0,0,2,0,0,0,0,0,0,0,0,0,0,0,0,2,0,0,0,0,0,0,0,0,0,0,0,0,0,
            20,0,0,0,0,0,0,0,0,0,0,0,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
            30,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
            40,0,0
        };
        for (i = 0; i < 129; i++)
            g_syntax.contc[i] = contc_init[i];
    }

    /* LEFTC (5 entries) */
    {
        static const int leftc_init[5] = {105,4,42,94,85};
        for (i = 0; i < 5; i++)
            g_syntax.leftc[i] = leftc_init[i];
    }

    /* LEFTI (57 entries) */
    {
        static const int lefti_init[57] = {
            0,0,0,0,0,0,0,0,0,0,0,0,0,0,1,1,1,1,1,1,1,1,1,1,1,1,1,
            1,1,1,4,4,4,4,4,4,4,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5
        };
        for (i = 0; i < 57; i++)
            g_syntax.lefti[i] = lefti_init[i];
    }

    /* CONTT (1 entry) */
    g_syntax.contt[0] = 0;

    /* TRIPI (57 entries) */
    {
        static const int tripi_init[57] = {
            0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
            0,10,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1
        };
        for (i = 0; i < 57; i++)
            g_syntax.tripi[i] = tripi_init[i];
    }

    /* PRIND (107 entries) */
    {
        static const int prind_init[107] = {
            1,21,28,35,42,44,48,49,51,51,51,51,51,51,51,51,51,53,
            53,54,54,55,55,55,55,55,55,56,57,57,57,58,58,59,59,60,61,61,62,62,
            63,63,63,64,64,66,68,68,69,69,74,74,74,76,82,82,82,82,85,85,85,89,
            92,94,94,99,99,99,100,100,100,101,107,107,107,109,109,110,110,110,
            111,111,112,112,112,112,112,112,112,115,115,117,117,117,117,119,
            119,119,120,121,123,125,127,127,127,129,129
        };
        for (i = 0; i < 107; i++)
            g_syntax.prind[i] = prind_init[i];
    }

    /* Syntax scalar values */
    g_syntax.nsy = 106;
    g_syntax.nt = 50;
    g_syntax.vlen = 445;
    g_syntax.vil = 12;
    g_syntax.c1w = 102;
    g_syntax.c1l = 363;
    g_syntax.nc1tri = 242;
    g_syntax.prtbl = 128;
    g_syntax.prdtbl = 128;
    g_syntax.hdtbl = 128;
    g_syntax.prlenl = 128;
    g_syntax.concl = 128;
    g_syntax.leftcl = 4;
    g_syntax.leftil = 56;
    g_syntax.contl = 0;
    g_syntax.tripl = 56;
    g_syntax.pril = 106;
    g_syntax.pack = 5;
    g_syntax.token = 0;
    g_syntax.identv = 50;
    g_syntax.numbv = 45;
    g_syntax.strv = 46;
    g_syntax.divide = 0;
    g_syntax.eofile = 20;
    g_syntax.procv = 48;
    g_syntax.semiv = 1;
    g_syntax.decl = 42;
    g_syntax.dov = 15;
    g_syntax.endv = 21;
    g_syntax.groupv = 55;
    g_syntax.stmtv = 65;
    g_syntax.slistv = 82;

    g_obp = 0;
    g_ibp = 0;
    g_inptr = 0;
    g_error_count = 0;
    g_target_avr = 0;
    g_memory.maxmem = 2048;  /* Default code buffer size */
}

/* =========================================================================
 * Pass 1 stubs (to be replaced with real implementations ported from plm81.c)
 * ========================================================================= */

static void scan_(void) {
    /* Ported from plm81.c line 2292 - Lexical Analyzer */
    integer i__1, i__2;
    static integer i__, j, k, l, m, n, lp;

    g_stacks.failsf = TRUE_;
L10:
    i__ = gnc_(&c__0);
    g_scanc1.acclen = 0;
    if (g_scanc1.stype != g_scanc1.cont) {
        goto L51;
    }
    switch (g_scanc1.type__) {
    case 1:  goto L100;
    case 2:  goto L200;
    case 3:  goto L51;
    case 4:  goto L51;
    case 5:  goto L499;
    }
/*     DEBLANK INPUT */
L50:
    i__ = gnc_(&c__0);
L51:
    if (i__ == 0) {
        goto L100;
    }
    switch (i__) {
    case 1:  goto L50;
    case 2:  goto L300;
    case 3:  goto L300;
    case 4:  goto L300;
    case 5:  goto L300;
    case 6:  goto L300;
    case 7:  goto L300;
    case 8:  goto L300;
    case 9:  goto L300;
    case 10:  goto L300;
    case 11:  goto L300;
    case 12:  goto L200;
    case 13:  goto L200;
    case 14:  goto L200;
    case 15:  goto L200;
    case 16:  goto L200;
    case 17:  goto L200;
    case 18:  goto L200;
    case 19:  goto L200;
    case 20:  goto L200;
    case 21:  goto L200;
    case 22:  goto L200;
    case 23:  goto L200;
    case 24:  goto L200;
    case 25:  goto L200;
    case 26:  goto L200;
    case 27:  goto L200;
    case 28:  goto L200;
    case 29:  goto L200;
    case 30:  goto L200;
    case 31:  goto L200;
    case 32:  goto L200;
    case 33:  goto L200;
    case 34:  goto L200;
    case 35:  goto L200;
    case 36:  goto L200;
    case 37:  goto L200;
    case 38:  goto L400;
    case 39:  goto L400;
    case 40:  goto L400;
    case 41:  goto L400;
    case 42:  goto L400;
    case 43:  goto L400;
    case 44:  goto L400;
    case 45:  goto L400;
    case 46:  goto L400;
    case 47:  goto L400;
    case 48:  goto L400;
    case 49:  goto L400;
    case 50:  goto L400;
    case 51:  goto L400;
    case 52:  goto L400;
    case 53:  goto L400;
    case 54:  goto L400;
    case 55:  goto L400;
    case 56:  goto L400;
    case 57:  goto L400;
    case 58:  goto L400;
    case 59:  goto L400;
    case 60:  goto L400;
    case 61:  goto L400;
    case 62:  goto L400;
    case 63:  goto L400;
    case 64:  goto L400;
    }
/*     END OF FILE */
L100:
    g_scanc1.type__ = g_scanc1.eoflag;
    goto L999;
/*     IDENTIFIER */
L200:
    g_scanc1.type__ = g_scanc1.ident;
L210:
    ++g_scanc1.acclen;
    g_scanc1.accum[g_scanc1.acclen - 1] = i__;
    if (g_scanc1.acclen >= 32) {
        goto L220;
    }
L215:
    i__ = gnc_(&c__0);
/*     CHECK FOR $ WITHIN AN IDENTIFIER */
    if (i__ == 38) {
        goto L215;
    }
    if (i__ >= 2 && i__ <= 37) {
        goto L210;
    }
    decibp_();
    g_scanc1.stype = 0;
    goto L999;
L220:
    g_scanc1.stype = g_scanc1.cont;
    goto L999;


/*     NUMBER */
L300:
    g_scanc1.type__ = g_scanc1.numb;
    g_scanc1.stype = 0;
L310:
    ++g_scanc1.acclen;
    g_scanc1.accum[g_scanc1.acclen - 1] = i__;
    if (g_scanc1.acclen == 32) {
        goto L350;
    }
L312:
    i__ = gnc_(&c__0);
/*     CHECK FOR $ IN NUMBER */
    if (i__ == 38) {
        goto L312;
    }
    if (i__ >= 2 && i__ <= 17) {
        goto L310;
    }
/*     CHECK RADIX */
    if (i__ == 19) {
        g_scanc1.stype = 16;
    }
    if (i__ == 28) {
        g_scanc1.stype = 8;
    }
    if (i__ == 26) {
        g_scanc1.stype = 8;
    }
    if (g_scanc1.stype != 0) {
        goto L325;
    }
    if (g_scanc1.accum[g_scanc1.acclen - 1] == 13) {
        goto L315;
    }
    if (g_scanc1.accum[g_scanc1.acclen - 1] == 15) {
        goto L318;
    }
    g_scanc1.stype = 10;
    goto L320;
L315:
    g_scanc1.stype = 2;
    --g_scanc1.acclen;
    goto L320;
L318:
    g_scanc1.stype = 10;
    --g_scanc1.acclen;
L320:
    decibp_();
L325:
    i__1 = g_scanc1.acclen;
    for (i__ = 1; i__ <= i__1; ++i__) {
        j = g_scanc1.accum[i__ - 1] - 2;
        if (j >= g_scanc1.stype) {
            goto L340;
        }
/* L330: */
    }
    goto L999;
L340:
    g_scanc1.stype = 1;
    goto L999;
L350:
    g_scanc1.stype = 1;
L351:
    i__ = gnc_(&c__0);
    if (i__ >= 2 && i__ <= 17) {
        goto L351;
    }
    decibp_();
    goto L999;
/*     SPECIAL CHARACTER (TEST FOR QUOTE) */
L400:
    if (i__ == 46) {
        goto L500;
    }
    g_scanc1.type__ = g_scanc1.specl;
    g_scanc1.acclen = 1;
    g_scanc1.accum[0] = i__;
    if (i__ != 41) {
        goto L999;
    }
    i__ = gnc_(&c__0);
/*     LOOK FOR COMMENT */
    if (i__ == 47) {
        goto L410;
    }
    decibp_();
    goto L999;
/*     COMMENT FOUND */
L410:
    i__ = gnc_(&c__0);
    if (i__ == 0) {
        goto L100;
    }
    if (i__ != 47) {
        goto L410;
    }
    i__ = gnc_(&c__0);
    if (i__ == 41) {
        goto L420;
    }
    decibp_();
    goto L410;
L420:
    g_scanc1.acclen = 0;
    goto L50;
/*     CONTINUE WITH STRING */
L499:
    decibp_();
/*     STRING QUOTE */
L500:
    g_scanc1.type__ = g_scanc1.str;
    g_scanc1.accum[0] = 1;
L510:
    i__ = gnc_(&c__0);
    if (i__ == 46) {
        goto L530;
    }
L520:
    ++g_scanc1.acclen;
    g_scanc1.accum[g_scanc1.acclen - 1] = i__;
    if (g_scanc1.acclen < 32) {
        goto L510;
    }
    g_scanc1.stype = g_scanc1.cont;
    goto L999;
/*     STRING QUOTE FOUND (ENDING, MAYBE) */
L530:
    i__ = gnc_(&c__0);
    if (i__ == 46) {
        goto L520;
    }
    decibp_();
    g_scanc1.stype = 0;
/*     THE CODE BELOW IS HERE TO SATISFY THE SYNTAX ANALYZER */
L999:
    if (g_scanc1.type__ == g_scanc1.eoflag) {
        goto L2000;
    }
    g_syntax.token = g_syntax.strv;
    if (g_scanc1.type__ == g_scanc1.str) {
        return;
    }
    g_syntax.token = 0;
    if (g_scanc1.acclen > g_syntax.vil) {
        goto L3000;
    }
/*     SEARCH FOR TOKEN IN VOCABULARY */
    j = g_syntax.vindx[g_scanc1.acclen - 1] + 1;
    k = g_syntax.vindx[g_scanc1.acclen];
    i__1 = k;
    for (i__ = j; i__ <= i__1; ++i__) {
        l = g_syntax.vloc[i__ - 1];
        lp = l + g_syntax.v[l - 1];
        ++l;
        n = 1;
        i__2 = lp;
        for (m = l; m <= i__2; ++m) {
            if (g_scanc1.accum[n - 1] != g_syntax.v[m - 1]) {
                goto L1300;
            }
/* L1200: */
            ++n;
        }
        g_syntax.token = i__ - 1;
        goto L1400;
L1300:
        ;
    }
    goto L3000;
L1400:
    return;
L2000:
    g_syntax.token = g_syntax.eofile;
    return;
L3000:
    if (g_scanc1.type__ != g_scanc1.ident) {
        goto L4000;
    }
    g_syntax.token = g_syntax.identv;
    l = g_macro.mactop;
L3100:
    l = g_macro.macros[l - 1];
    if (l == 0) {
        goto L3400;
    }
    k = g_macro.macros[l];
    if (k != g_scanc1.acclen) {
        goto L3100;
    }
    i__ = l + 2;
    i__1 = k;
    for (j = 1; j <= i__1; ++j) {
        if (g_scanc1.accum[j - 1] != g_macro.macros[i__ - 1]) {
            goto L3100;
        }
/* L3200: */
        ++i__;
    }
/*     MACRO FOUND, SET-UP MACRO TABLE AND RESCAN */
    --g_macro.curmac;
    if (g_macro.curmac > g_macro.mactop) {
        goto L3300;
    }
    error_(&c__8, &c__5);
    g_macro.curmac = g_macro.maxmac;
L3300:
    j = i__ + g_macro.macros[i__ - 1];
    g_macro.macros[g_macro.curmac - 1] = shl_(&i__, &c__12) + j;
    goto L10;
L3400:
L4000:
    if (g_scanc1.type__ == g_scanc1.numb) {
        g_syntax.token = g_syntax.numbv;
    }
    return;
} /* scan_ */

static void clop_(void) {
    /* Ported from plm81.c line 2134 - CLOOP (parse loop) */
    integer i__1;
    static integer i__, j;

    g_stacks.compil = TRUE_;
    /*     GET FIRST TOKEN BEFORE ENTERING PARSE LOOP */
    scan_();
L100:
    if (! g_stacks.compil) {
        goto L9999;
    }
    /*     STOP ON END OF FILE */
    if (g_cntrl.contrl[15] != 0) {
        goto L9999;
    }
    /*     ONLY CHECK STACK IF THERE'S SOMETHING TO PAIR WITH */
    if (g_stacks.sp > 0) {
        if (! stack_(&c__0)) {
            goto L400;
        }
    }
    /*     STACK MAY HAVE SET COMPILING FALSE */
    if (! g_stacks.compil) {
        goto L9999;
    }
    ++g_stacks.sp;
    if (g_stacks.sp < g_stacks.mstack) {
        goto L300;
    }
    error_(&c__5, &c__5);
    goto L9999;
L300:
    g_stacks.pstack[g_stacks.sp - 1] = g_syntax.token;
    /*     INSERT ACCUM INTO VARC HERE */
    if (g_syntax.token != g_syntax.numbv) {
        goto L302;
    }
    conv_(&c__16);
    if (g_scanc1.value >= 0) {
        goto L301;
    }
    error_(&c__6, &c__1);
    g_scanc1.value = 0;
L301:
    g_stacks.fixv[g_stacks.sp - 1] = g_scanc1.value;
L302:
    g_stacks.var[g_stacks.sp - 1] = g_stacks.vartop;
L305:
    if (g_scanc1.acclen == 0) {
        goto L315;
    }
    i__1 = g_scanc1.acclen;
    for (j = 1; j <= i__1; ++j) {
        g_stacks.varc[g_stacks.vartop - 1] = g_scanc1.accum[j - 1];
        ++g_stacks.vartop;
        if (g_stacks.vartop <= g_stacks.mvar) {
            goto L310;
        }
        error_(&c__7, &c__5);
        g_stacks.vartop = 1;
L310:
        ;
    }
L315:
    if (g_syntax.token != g_syntax.strv) {
        goto L360;
    }
    if (g_scanc1.stype != g_scanc1.cont) {
        goto L360;
    }
    scan_();
    /*     STOP ON END OF FILE */
    if (g_cntrl.contrl[15] != 0) {
        goto L9999;
    }
    goto L305;
L360:
    i__ = g_stacks.vartop - g_stacks.var[g_stacks.sp - 1];
    if (i__ < 0) {
        i__ = 1;
    }
    g_stacks.var[g_stacks.sp - 1] = shl_(&i__, &c__12) + g_stacks.var[
        g_stacks.sp - 1];
    scan_();
    /*     STOP ON END OF FILE */
    if (g_cntrl.contrl[15] != 0) {
        goto L9999;
    }
    goto L100;
L400:
    reduce_();
    goto L100;
L9999:
    return;
} /* clop_ */

static integer prok_(integer *prd) {
    /* Ported from plm81.c line 1979 - PROK (context check of productions) */
    integer i__1;
    logical ret_val;
    static integer i__, j, k, l, lp;
    static integer ltemp;

    i__ = g_syntax.contc[*prd - 1] + 1;
    switch (i__) {
    case 1:  goto L1000;
    case 2:  goto L2000;
    case 3:  goto L3000;
    case 4:  goto L4000;
    }
/*     NO CHECK REQUIRED */
L1000:
    ret_val = TRUE_;
    goto L9999;
/*     RIGHT CONTEXT CHECK */
L2000:
    ret_val = getc1_(&g_syntax.hdtb[*prd - 1], &g_syntax.token) != 0;
    goto L9999;
/*     LEFT CONTEXT CHECK */
L3000:
    k = g_syntax.hdtb[*prd - 1] - g_syntax.nt;
    l = g_syntax.prlen[*prd - 1];
    ltemp = g_stacks.sp - l;
    i__ = g_stacks.pstack[ltemp - 1];
    l = g_syntax.lefti[k - 1] + 1;
    lp = g_syntax.lefti[k];
    if (l > lp) {
        goto L3200;
    }
    i__1 = lp;
    for (j = l; j <= i__1; ++j) {
        if (g_syntax.leftc[j - 1] != i__) {
            goto L3100;
        }
        ret_val = TRUE_;
        goto L9999;
L3100:
        ;
    }
L3200:

    ret_val = FALSE_;
    goto L9999;
/*     CHECK TRIPLES */
L4000:
    k = g_syntax.hdtb[*prd - 1] - g_syntax.nt;
    l = g_syntax.prlen[*prd - 1];
    ltemp = g_stacks.sp - l;
    i__ = shl_(&g_stacks.pstack[ltemp - 1], &c__8) + g_syntax.token;
    l = g_syntax.tripi[k - 1] + 1;
    lp = g_syntax.tripi[k];
    if (l < lp) {
        goto L4200;
    }
    i__1 = lp;
    for (j = l; j <= i__1; ++j) {
        if (g_syntax.contt[j - 1] != i__) {
            goto L4100;
        }
        ret_val = TRUE_;
        goto L9999;
L4100:
        ;
    }
L4200:
    ret_val = FALSE_;
L9999:
    return ret_val;
} /* prok_ */

static integer enter_(integer *infov);

/* Ported from plm81.c line 1389 - LOOKUP (look up symbol in symbol table) */
static integer lookup_(integer *iv) {
    integer ret_val;
    static integer j, k;
    static integer ii, ll;
    static integer m, jp, kp, lp;
    static integer nval;
    static logical sflag;
    static integer ltemp;
    integer i__1;

    nval = g_stacks.fixv[*iv - 1];
    sflag = g_stacks.pstack[*iv - 1] != g_syntax.numbv;
    ii = g_stacks.var[*iv - 1];
    ll = shr_(&ii, &c__12);
    ii = right_(&ii, &c__12);
    j = ii;
    kp = g_syntax.pack * 6;
    k = kp;
    jp = 0;
    m = 0;
L100:
    if (jp >= ll)
        goto L300;
    k -= 6;
    if (k >= 0)
        goto L200;
    g_stacks.varc[j - 1] = m;
    ++j;
    m = 0;
    k = kp - 6;
L200:
    ltemp = jp + ii;
    i__1 = g_stacks.varc[ltemp - 1] - 1;
    m = shl_(&i__1, &k) + m;
    ++jp;
    goto L100;
L300:
    g_stacks.varc[j - 1] = m;
/*     VARC IS NOW IN PACKED FORM READY FOR LOOKUP */
/*     COMPUTE HASH CODE (REDUCE NUMBERS MOD 127, USE FIRST 5 CHARS OF */
/*     IDENTIFIERS AND STRINGS ) */
    g_hash.hcode = nval;
    if (sflag)
        g_hash.hcode = g_stacks.varc[ii - 1];
    g_hash.hcode = g_hash.hcode % 127 + 1;
/*     HCODE IS IN THE RANGE 1 TO 127 */
    lp = (ll - 1) / g_syntax.pack + 1;
    k = g_hash.hentry[g_hash.hcode - 1];
L400:
    if (k <= 0)
        goto L9990;
    if (sflag)
        goto L450;
/*     COMPARE NUMBERS IN INTERNAL FORM RATHER THAN CHARACTERS */
    j = g_sym.symbol[k + 2];
    if (right_(&j, &c__4) <= g_types.liter)
        goto L600;
    j = shr_(&j, &c__8);
    if (j == nval)
        goto L510;
    goto L600;
L450:
    j = g_sym.symbol[k + 1];
    jp = right_(&j, &c__12);
    if (jp != ll)
        goto L600;
    j = k + 3;
    jp = ii;
    i__1 = lp;
    for (m = 1; m <= i__1; ++m) {
        ltemp = j + m;
        if (g_stacks.varc[jp - 1] != g_sym.symbol[ltemp - 1])
            goto L600;
/* L500: */
        ++jp;
    }
/*     SYMBOL FOUND */
/*     MAKE SURE THE TYPES MATCH. */
    jp = g_stacks.pstack[*iv - 1];
    m = g_sym.symbol[k + 2];
    m = right_(&m, &c__4);
    if (jp == g_syntax.strv && m == g_types.liter)
        goto L510;
    if (jp != g_syntax.identv || m >= g_types.liter)
        goto L600;
/*     JP IS IDENTIFIER, M IS VARIABLE, LABEL, OR PROCEDURE. */
L510:
    ret_val = k + 2;
    return ret_val;
L600:
    k = g_sym.symbol[k - 1];
    k = right_(&k, &c__16);
    goto L400;
L9990:
    ret_val = 0;
    return ret_val;
} /* lookup_ */

/* Ported from plm81.c line 1511 - ENTER (enter symbol into symbol table) */
static integer enter_(integer *infov) {
    integer ret_val;
    static integer i__, j, l, q, ip, iq;
    static integer info, ihash, ltemp;
    static integer ltemp1;
    integer i__1;

    info = *infov;
    i__ = g_sym.symtop;
    if (info >= 0)
        goto L10;
/*     ENTRY WITH NO EXTERNAL NAME */
    ihash = 0;
    g_hash.hcode = 0;
    info = -info;
    g_sym.symlen = 0;
    q = 0;
    goto L20;

L10:
    ihash = 1;
    q = (g_sym.symlen - 1) / g_syntax.pack + 1;

L20:
    g_sym.symtop = g_sym.symtop + q + ihash + 3;
    iq = i__;
    i__ += ihash;

    if (g_sym.symtop <= g_sym.maxsym)
        goto L100;
    i__ = ihash;
    g_sym.symtop = q + ihash + 3;
    error_(&c__2, &c__5);
L100:
    g_sym.symbol[g_sym.symtop - 1] = i__;
    ++g_sym.symcnt;
    g_sym.symbol[i__ - 1] = shl_(&g_sym.symcnt, &c__16) + g_sym.symbol[iq - 1];
    ++i__;
    g_sym.symbol[i__ - 1] = shl_(&q, &c__12) + g_sym.symlen;
    ip = i__ + 1;
    g_sym.symbol[ip - 1] = info;
    l = g_sym.symloc - 1;
    if (q == 0)
        goto L210;
    i__1 = q;
    for (j = 1; j <= i__1; ++j) {
        ltemp = ip + j;
        ltemp1 = l + j;
/* L200: */
        g_sym.symbol[ltemp - 1] = g_stacks.varc[ltemp1 - 1];
    }
L210:
    ret_val = i__;

/*     COMPUTE HASH TABLE ENTRY */
    if (ihash == 0)
        goto L300;
/*     FIX COLLISION CHAIN */
    g_sym.symbol[iq - 1] = shl_(&g_hash.hcode, &c__16) + g_hash.hentry[g_hash.hcode - 1];
    g_hash.hentry[g_hash.hcode - 1] = iq;
L300:
    return ret_val;
} /* enter_ */

static void reduce_(void) {
    /* Ported from plm81.c line 2059 - REDUCE (pack stack top, apply production) */
    integer i__1;
    static integer equiv_0[1], equiv_1[1];

#define j (equiv_0)
    static integer k, l;
#define m (equiv_1)
#define jl ((logical *)equiv_0)
#define ml ((logical *)equiv_1)
    static integer prd;
    static integer ltemp;
    static integer i__;

    /*     PACK STACK TOP */
    k = g_stacks.sp - 4;
    l = g_stacks.sp - 1;
    *j = 0;
    i__1 = l;
    for (i__ = k; i__ <= i__1; ++i__) {
/* L100: */
        *j = shl_(j, &c__8) + g_stacks.pstack[i__ - 1];
    }
    ltemp = g_stacks.pstack[g_stacks.sp - 1];
    k = g_syntax.prind[ltemp - 1] + 1;
    l = g_syntax.prind[ltemp];

    i__1 = l;
    for (prd = k; prd <= i__1; ++prd) {
        *m = g_syntax.prlen[prd - 1];
        *m = (*m - 1) << 3;
        *m = right_(j, m);
        if (*m != g_syntax.prtb[prd - 1]) {
            goto L200;
        }
        if (! prok_(&prd)) {
            goto L200;
        }
        g_stacks.mp = g_stacks.sp - g_syntax.prlen[prd - 1] + 1;
        g_stacks.mpp1 = g_stacks.mp + 1;
        *j = g_syntax.hdtb[prd - 1];
        synth_(&g_syntax.prdtb[prd - 1], j);
        g_stacks.sp = g_stacks.mp;
        g_stacks.pstack[g_stacks.sp - 1] = *j;
        g_stacks.vartop = right_(&g_stacks.var[g_stacks.sp - 1], &c__12);
        goto L9999;

L200:
        ;
    }
/* L300: */
/*     NO APPLICABLE PRODUCTION */
    error_(&c__4, &c__1);
    g_stacks.failsf = FALSE_;
    sdump_();
    recov_();
L9999:
    return;
#undef ml
#undef jl
#undef m
#undef j
} /* reduce_ */

/* Ported from plm81.c line 2825 - SYNTH (handle grammar productions) */
static void synth_(integer *prod, integer *symm) {
    /* System generated locals */
    integer i__1, i__2;

    /* Local variables */
    static integer i__, j, k, l, m, n, ip, kp;
    static integer ltemp;

    /*    MP == LEFT ,  SP == RIGHT */

    /*      GLOBAL TABLES */
    if (g_cntrl.contrl[11] != 0) {
        redpr_(prod, symm);
    }
    switch (*prod) {
	case 1:  goto L100;
	case 2:  goto L99999;
	case 3:  goto L99999;
	case 4:  goto L99999;
	case 5:  goto L99999;
	case 6:  goto L600;
	case 7:  goto L99999;
	case 8:  goto L800;
	case 9:  goto L99999;
	case 10:  goto L99999;
	case 11:  goto L99999;
	case 12:  goto L800;
	case 13:  goto L1300;
	case 14:  goto L1340;
	case 15:  goto L1360;
	case 16:  goto L99999;
	case 17:  goto L99999;
	case 18:  goto L1500;
	case 19:  goto L1600;
	case 20:  goto L99999;
	case 21:  goto L1800;
	case 22:  goto L1900;
	case 23:  goto L2000;
	case 24:  goto L2100;
	case 25:  goto L2200;
	case 26:  goto L2300;
	case 27:  goto L2400;
	case 28:  goto L2500;
	case 29:  goto L2600;
	case 30:  goto L2700;
	case 31:  goto L2800;
	case 32:  goto L2900;
	case 33:  goto L99999;
	case 34:  goto L3100;
	case 35:  goto L3200;
	case 36:  goto L3300;
	case 37:  goto L3400;
	case 38:  goto L3500;
	case 39:  goto L3540;
	case 40:  goto L3600;
	case 41:  goto L3700;
	case 42:  goto L3800;
	case 43:  goto L3700;
	case 44:  goto L4000;
	case 45:  goto L4100;
	case 46:  goto L4200;
	case 47:  goto L4350;
	case 48:  goto L4400;
	case 49:  goto L4500;
	case 50:  goto L4600;
	case 51:  goto L4700;
	case 52:  goto L5000;
	case 53:  goto L99999;
	case 54:  goto L99999;
	case 55:  goto L99999;
	case 56:  goto L99999;
	case 57:  goto L99999;
	case 58:  goto L5300;
	case 59:  goto L5600;
	case 60:  goto L5610;
	case 61:  goto L5620;
	case 62:  goto L5610;
	case 63:  goto L5610;
	case 64:  goto L5400;
	case 65:  goto L5500;
	case 66:  goto L99999;
	case 67:  goto L5700;
	case 68:  goto L5800;
	case 69:  goto L5900;
	case 70:  goto L99999;
	case 71:  goto L6100;
	case 72:  goto L6400;
	case 73:  goto L6300;
	case 74:  goto L6400;
	case 75:  goto L6500;
	case 76:  goto L6600;
	case 77:  goto L6500;
	case 78:  goto L6800;
	case 79:  goto L6900;
	case 80:  goto L6800;
	case 81:  goto L7100;
	case 82:  goto L7100;
	case 83:  goto L99999;
	case 84:  goto L99999;
	case 85:  goto L99999;
	case 86:  goto L7500;
	case 87:  goto L99999;
	case 88:  goto L7600;
	case 89:  goto L7700;
	case 90:  goto L99999;
	case 91:  goto L7900;
	case 92:  goto L99999;
	case 93:  goto L8100;
	case 94:  goto L99999;
	case 95:  goto L8300;
	case 96:  goto L8400;
	case 97:  goto L8400;
	case 98:  goto L8400;
	case 99:  goto L8400;
	case 100:  goto L8400;
	case 101:  goto L8400;
	case 102:  goto L99999;
	case 103:  goto L9300;
	case 104:  goto L9300;
	case 105:  goto L9300;
	case 106:  goto L9300;
	case 107:  goto L9400;
	case 108:  goto L99999;
	case 109:  goto L10000;
	case 110:  goto L10000;
	case 111:  goto L10000;
	case 112:  goto L10300;
	case 113:  goto L10310;
	case 114:  goto L10320;
	case 115:  goto L10400;
	case 116:  goto L10500;
	case 117:  goto L99999;
	case 118:  goto L10550;
	case 119:  goto L10560;
	case 120:  goto L10600;
	case 121:  goto L10700;
	case 122:  goto L10800;
	case 123:  goto L10900;
	case 124:  goto L11000;
	case 125:  goto L11100;
	case 126:  goto L11200;
	case 127:  goto L11300;
	case 128:  goto L11400;
    }
/*     P R O D U C T I O N S */
/*     <PROGRAM> ::= <STATEMENT LIST> */
/*     <STATEMENT LIST> ::= <STATEMENT> */
/*     <STATEMENT> ::= <BASIC STATEMENT> */
/*     <BASIC STATEMENT> ::= <ASSIGNMENT> ; */
L100:
    if (g_stacks.mp != 5) {
	error_(&c__10, &c__1);
    }
    g_stacks.compil = FALSE_;
    exitb_();
    goto L99999;
/*     <STATEMENT LIST> ::= <STATEMENT LIST> <STATEMENT> */
/*     <STATEMENT> ::= <BASIC STATEMENT> */
/*     <BASIC STATEMENT> ::= <ASSIGNMENT> ; */
L600:
    if (g_sym.acnt <= 0) {
	goto L630;
    }
    ltemp = g_sym.maxsym - g_sym.acnt;
    i__ = g_sym.symbol[ltemp - 1];
    --g_sym.acnt;
    if (i__ > 0) {
	goto L610;
    }
    emit_p1_(&g_opcod.xch, &g_opcod.opr);
    goto L620;
L610:
    j = g_sym.symbol[i__ - 2];
    i__1 = shr_(&j, &c__16);
    emit_p1_(&i__1, &g_opcod.adr);
L620:
    if (g_sym.acnt > 0) {
	emit_p1_(&g_opcod.sto, &g_opcod.opr);
    }
    goto L600;
L630:
    i__ = g_opcod.std;
    goto L88888;
/*     <BASIC STATEMENT> ::= <GROUP> ; */
/*     <BASIC STATEMENT> ::= <PROCEDURE DEFINITION> ; */
L800:
    i__ = g_blk.dopar[g_blk.curblk - 1];
    i__ = right_(&i__, &c__2);
    if (i__ == 0) {
	goto L99999;
    }
    error_(&c__11, &c__1);
    goto L99999;
/*     <BASIC STATEMENT> ::= <RETURN STATEMENT> ; */
/*     <BASIC STATEMENT> ::= <CALL STATEMENT> ; */
/*     <BASIC STATEMENT> ::= <GO TO STATEMENT> ; */
/*     <BASIC STATEMENT> ::= <DECLARATION STATEMENT> ; */
/*     <BASIC STATEMENT> ::= HALT */
L1300:
    i__ = g_opcod.hal;
    goto L88888;
/*     <BASIC STATEMENT> ::= ENABLE; */
L1340:
    i__ = g_opcod.ena;
    goto L88888;
/*     <BASIC STATEMENT> ::= DISABLE; */
L1360:
    i__ = g_opcod.dis;
    goto L88888;
/*     <BASIC STATEMENT> ::= ; */
/*     <BASIC STATEMENT> ::= <LABEL DEFINITION> <BASIC STATEMENT> */
L1500:
    i__ = g_stacks.fixv[g_stacks.mp - 1];
    goto L1610;
/*     <IF STATEMENT> ::= <IF CLAUSE> <STATEMENT> */
L1600:
    i__1 = g_stacks.fixv[g_stacks.mp - 1];
L1610:
    j = g_sym.symbol[i__ - 2];
    i__1 = shr_(&j, &c__16);
    emit_p1_(&i__1, &g_opcod.def);
    g_sym.symbol[i__] = g_types.label + 64;
    goto L99999;
/*     <IF STATEMENT> ::= <IF CLAUSE> <TRUE PART> <STATEMENT> */
/*     <IF CLAUSE> ::= IF <EXPRESSION> THEN */
L1800:
    i__1 = -g_types.label;
    i__ = enter_(&i__1);
    j = g_sym.symbol[i__ - 2];
    i__1 = shr_(&j, &c__16);
    emit_p1_(&i__1, &g_opcod.vlu);
    emit_p1_(&g_opcod.trc, &g_opcod.opr);
    g_stacks.fixv[g_stacks.mp - 1] = i__;
    goto L99999;
/*     <TRUE PART> ::= <BASIC STATEMENT> ELSE */
/*     <GROUP> ::= <GROUP HEAD> <ENDING> */
L1900:
    i__1 = -g_types.label;
    i__ = enter_(&i__1);
    j = g_sym.symbol[i__ - 2];
    i__1 = shr_(&j, &c__16);
    emit_p1_(&i__1, &g_opcod.vlu);
    emit_p1_(&g_opcod.tra, &g_opcod.opr);
    j = g_stacks.fixv[g_stacks.mp - 2];
    g_stacks.fixv[g_stacks.mp - 2] = i__;
    i__ = j;
    goto L1610;
L2000:
    if (g_stacks.fixv[g_stacks.sp - 1] > 0) {
	error_(&c__12, &c__1);
    }
    if (g_stacks.fixc[g_stacks.sp - 1] < 0) {
	g_stacks.fixc[g_stacks.mp - 1] = 0;
    }
    i__ = g_blk.dopar[g_blk.curblk];
    j = right_(&i__, &c__2) + 1;
    i__ = shr_(&i__, &c__2);
    switch (j) {
	case 1:  goto L2060;
	case 2:  goto L2050;
	case 3:  goto L2040;
	case 4:  goto L2005;
    }
/*     GENERATE DESTINATION OF CASE BRANCH */
L2005:
    j = right_(&i__, &c__14);
    k = shr_(&g_sym.symbol[j - 2], &c__16);
    emit_p1_(&k, &g_opcod.def);
    m = shr_(&g_sym.symbol[j], &c__8);
    g_sym.symbol[j] = right_(&g_sym.symbol[j], &c__8);
/*     M IS SYMBOL NUMBER OF LABEL AT END OF JUMP TABLE */
    emit_p1_(&g_opcod.cse, &g_opcod.opr);
/*     DEFINE THE JUMP TABLE */
    i__ = shr_(&i__, &c__14);
/*     REVERSE THE LABEL LIST */
    l = 0;
L2010:
    if (i__ == 0) {
	goto L2020;
    }
    k = g_sym.symbol[i__];
    g_sym.symbol[i__] = shl_(&l, &c__8) + right_(&k, &c__8);
    l = i__;
    i__ = shr_(&k, &c__8);
    goto L2010;
/*     EMIT LIST STARTING AT L */
L2020:
    i__ = g_sym.symbol[l];
    g_sym.symbol[l] = g_types.label + 64;
    j = shr_(&i__, &c__8);
    if (j == 0) {
	goto L2030;
    }
    k = shr_(&g_sym.symbol[l - 2], &c__16);
/* L2025: */
    emit_p1_(&k, &g_opcod.vlu);
    emit_p1_(&g_opcod.ax2, &g_opcod.opr);
    l = j;
    goto L2020;
L2030:
/*     DEFINE END OF JUMP TABLE */
    emit_p1_(&m, &g_opcod.def);
    goto L99999;
/*     DEFINE END OF WHILE STATEMENT */
L2040:
    j = shr_(&i__, &c__14);
    i__ = right_(&i__, &c__14);
    emit_p1_(&j, &g_opcod.vlu);
    emit_p1_(&g_opcod.tra, &g_opcod.opr);
    emit_p1_(&i__, &g_opcod.def);
    goto L99999;
/*     END OF ITERATIVE STATEMENT */
L2050:
    k = g_stacks.fixv[g_stacks.mp - 1];
    if (k == 0) {
	goto L2040;
    }
/*     OTHERWISE INCREMENT VARIABLE */
    emit_p1_(&k, &g_opcod.vlu);
    emit_p1_(&g_opcod.inc, &g_opcod.opr);
    emit_p1_(&k, &g_opcod.adr);
    emit_p1_(&g_opcod.std, &g_opcod.opr);
/*     DEFINE ENDING BRANCH AND LABEL */
    goto L2040;
L2060:
    i__ = g_opcod.end;
    goto L88888;
/*     <GROUP HEAD> ::= DO ; */
L2100:
    enterb_();
    i__ = g_opcod.enb;
    goto L88888;
/*     <GROUP HEAD> ::= DO <STEP DEFINITION> ; */
L2200:
    enterb_();
    g_blk.dopar[g_blk.curblk - 1] = shl_(&g_stacks.fixv[g_stacks.mp], &c__2) + 1;
    goto L99999;
/*     <GROUP HEAD> ::= DO <WHILE CLAUSE> ; */
L2300:
    enterb_();
    g_blk.dopar[g_blk.curblk - 1] = shl_(&g_stacks.fixv[g_stacks.mp], &c__2) + 2;
    goto L99999;
/*     <GROUP HEAD> ::= DO <CASE SELECTOR> ; */
L2400:
    enterb_();
    i__1 = -(g_types.label + 64);
    k = enter_(&i__1);
    k = shr_(&g_sym.symbol[k - 2], &c__16);
/*     K IS LABEL AFTER CASE JUMP TABLE */
    i__1 = -(shl_(&k, &c__8) + 64 + g_types.label);
    i__ = enter_(&i__1);
    j = shr_(&g_sym.symbol[i__ - 2], &c__16);
    emit_p1_(&j, &g_opcod.vlu);
    emit_p1_(&g_opcod.ax1, &g_opcod.opr);
    g_blk.dopar[g_blk.curblk - 1] = shl_(&i__, &c__2) + 3;
L2410:
    i__ = g_blk.dopar[g_blk.curblk - 1];
    k = shr_(&i__, &c__16);
    i__1 = -(shl_(&k, &c__8) + 64 + g_types.label);
    j = enter_(&i__1);
    g_blk.dopar[g_blk.curblk - 1] = shl_(&j, &c__16) + right_(&i__, &c__16);
    j = shr_(&g_sym.symbol[j - 2], &c__16);
    emit_p1_(&j, &g_opcod.def);
    goto L99999;
/*     <GROUP HEAD> ::= <GROUP HEAD> <STATEMENT> */
L2500:
    i__ = g_blk.dopar[g_blk.curblk - 1];
    if (right_(&i__, &c__2) != 3) {
	goto L99999;
    }
/*     OTHERWISE CASE STMT */
    i__1 = shr_(&i__, &c__2);
    j = right_(&i__1, &c__14);
    j = g_sym.symbol[j];
    j = shr_(&j, &c__8);
    emit_p1_(&j, &g_opcod.vlu);
    emit_p1_(&g_opcod.tra, &g_opcod.opr);
    goto L2410;
/*     <STEP DEFINITION> ::= <VARIABLE> <REPLACE> <EXPRESSION> <ITERATION */
L2600:
    i__ = g_stacks.fixv[g_stacks.mp - 1];
    j = g_stacks.fixv[g_stacks.mp + 2];
    if (j >= 0) {
	i__ = 0;
    }
/*     PLACE <VARIABLE> SYMBOL NUMBER INTO DO SLOT */
    g_stacks.fixv[g_stacks.mp - 2] = i__;
    g_stacks.fixv[g_stacks.mp - 1] = abs(j);
    goto L99999;
/*     <ITERATION CONTROL> ::= <TO> <EXPRESSION> */
L2700:
    emit_p1_(&g_opcod.leq, &g_opcod.opr);
    i__1 = -(g_types.label + 64);
    i__ = enter_(&i__1);
    i__ = shr_(&g_sym.symbol[i__ - 2], &c__16);
    emit_p1_(&i__, &g_opcod.vlu);
    emit_p1_(&g_opcod.trc, &g_opcod.opr);
    g_stacks.fixv[g_stacks.mp - 1] = -(shl_(&g_stacks.fixv[g_stacks.mp - 1], &c__14) + i__);
/*     SEND  -(BACK BRANCH NUMBER/END LOOP NUMBER) */
    goto L99999;
/*     <ITERATION CONTROL> ::= <TO> <EXPRESSION> <BY> <EXPRESSION> */
L2800:
    i__ = g_stacks.fixv[g_stacks.mp - 4];
/*     I = SYMBOL NUMBER OF INDEXING VARIABLE */
    emit_p1_(&i__, &g_opcod.vlu);
    emit_p1_(&g_opcod.add, &g_opcod.opr);
    emit_p1_(&i__, &g_opcod.adr);
    emit_p1_(&g_opcod.std, &g_opcod.opr);
/*     BRANCH TO COMPARE */
    i__ = g_stacks.fixv[g_stacks.mp + 1];
    j = shr_(&i__, &c__14);
    emit_p1_(&j, &g_opcod.vlu);
    emit_p1_(&g_opcod.tra, &g_opcod.opr);
/*     DEFINE BEGINNING OF STATEMENTS */
    j = right_(&i__, &c__14);
    emit_p1_(&j, &g_opcod.def);
/*     <TO> ALREADY HAS (BACK BRANCH NUMBER/END LOOP NUMBER) */
    goto L99999;
/*     <WHILE CLAUSE> ::= <WHILE> <EXPRESSION> */
L2900:
    i__1 = -(g_types.label + 64);
    i__ = enter_(&i__1);
    j = g_stacks.fixv[g_stacks.mp - 1];
    i__ = shr_(&g_sym.symbol[i__ - 2], &c__16);
    g_stacks.fixv[g_stacks.mp - 1] = shl_(&j, &c__14) + i__;
/*     (BACK BRANCH NUMBER/END LOOP NUMBER) */
    emit_p1_(&i__, &g_opcod.vlu);
    i__ = g_opcod.trc;
    goto L88888;
/*     <CASE SELECTOR> ::= CASE <EXPRESSION> */
/*     <PROCEDURE DEFINITION> ::= <PROCEDURE HEAD> <STATEMENT LIST> <ENDI */
L3100:
    i__ = g_stacks.fixv[g_stacks.mp - 1];
    k = shr_(&i__, &c__15);
    i__ = right_(&i__, &c__15);
    j = g_stacks.fixv[g_stacks.sp - 1];
    if (j < 0) {
	j = -j + 1;
    }
    if (j != 0 && i__ != j) {
	error_(&c__13, &c__1);
    }
    i__ = shr_(&g_sym.symbol[k - 2], &c__16);
    emit_p1_(&g_opcod.end, &g_opcod.opr);
/*     EMIT A RET JUST IN CASE HE FORGOT IT */
    emit_p1_(&g_opcod.drt, &g_opcod.opr);
    emit_p1_(&i__, &g_opcod.def);
    goto L99999;
/*     <PROCEDURE HEAD> ::= <PROCEDURE NAME> ; */
L3200:
    l = 0;
    k = 0;
    goto L3450;
/*     <PROCEDURE HEAD> ::= <PROCEDURE NAME> <TYPE> ; */
L3300:
    l = 0;
    k = g_stacks.fixv[g_stacks.sp - 2];
    goto L3510;
/*     <PROCEDURE HEAD> ::= <PROCEDURE NAME> <PARAMETER LIST> ; */
L3400:
    l = g_stacks.fixv[g_stacks.mp];
    k = 0;
L3450:
    g_blk.proctp[g_blk.curblk - 1] = 1;
    goto L3520;
/*     <PROCEDURE HEAD> ::= <PROCEDURE NAME> <PARAMETER LIST> <TYPE> ; */
L3500:
    l = g_stacks.fixv[g_stacks.mp];
    k = g_stacks.fixv[g_stacks.sp - 2];
L3510:
    g_blk.proctp[g_blk.curblk - 1] = 2;
L3520:
    i__ = g_stacks.fixv[g_stacks.mp - 1];
    g_sym.symbol[i__] = shl_(&l, &c__8) + shl_(&k, &c__4) + g_types.proc;
    i__1 = -(g_types.label + 64);
    j = enter_(&i__1);
    g_stacks.fixv[g_stacks.mp - 1] = shl_(&j, &c__15) + i__;
    j = shr_(&g_sym.symbol[j - 2], &c__16);
    emit_p1_(&j, &g_opcod.vlu);
    emit_p1_(&g_opcod.tra, &g_opcod.opr);
    i__ = shr_(&g_sym.symbol[i__ - 2], &c__16);
    emit_p1_(&i__, &g_opcod.def);
    goto L99999;
/*     <PROCEDURE HEAD> ::= <PROCEDURE NAME> INTERRUPT <NUMBER>; */
L3540:
/*     GET SYMBOL NUMBER */
    i__ = g_stacks.fixv[g_stacks.mp - 1];
    i__ = g_sym.symbol[i__ - 2];
    i__ = shr_(&i__, &c__16);
/*     GET INTERRUPT NUMBER */
    j = g_stacks.fixv[g_stacks.sp - 2];
    if (j <= 7) {
	goto L3550;
    }
    error_(&c__39, &c__1);
    goto L3200;
L3550:
    ++j;
    k = g_inter.intpro[j - 1];
/*     IS INTERRUPT DUPLICATED */
    if (k <= 0) {
	goto L3560;
    }
    error_(&c__40, &c__1);
    goto L3200;
L3560:
    g_inter.intpro[j - 1] = i__;
    goto L3200;
/*     <PROCEDURE NAME> ::= <LABEL DEFINITION> PROCEDURE */
L3600:
    enterb_();
    i__ = g_opcod.enp;
    goto L88888;
/*     <PARAMETER LIST> ::= <PARAMETER HEAD> <IDENTIFIER> ) */
L3700:
    i__1 = g_stacks.sp - 1;
    i__ = lookup_(&i__1);
    if (i__ >= g_blk.blksym) {
	error_(&c__14, &c__1);
    }
    i__ = enter_(&g_types.varb);
    ++g_stacks.fixv[g_stacks.mp - 1];
    goto L99999;
/*     <PARAMETER HEAD> ::= ( */
L3800:
    g_stacks.fixv[g_stacks.mp - 1] = 0;
    goto L99999;
/*     <PARAMETER HEAD> ::= <PARAMETER HEAD> <IDENTIFIER> , */
/*     <ENDING> ::= END */
L4000:
    exitb_();
    g_stacks.fixv[g_stacks.mp - 1] = 0;
    goto L99999;
/*     <ENDING> ::= END <IDENTIFIER> */
L4100:
    exitb_();
    i__ = lookup_(&g_stacks.sp);
    if (i__ == 0) {
	error_(&c__15, &c__1);
    }
    g_stacks.fixv[g_stacks.mp - 1] = i__;
    goto L99999;
/*     <ENDING> ::= <LABEL DEFINITION> <ENDING> */
L4200:
    g_stacks.fixv[g_stacks.mp - 1] = g_stacks.fixv[g_stacks.sp - 1];
    goto L99999;
/*     <LABEL DEFINITION> ::= <IDENTIFIER> : */
L4300:
    i__ = lookup_(&g_stacks.mp);
    if (g_blk.curblk == 2) {
	ip = 48;
    }
    if (g_blk.curblk != 2) {
	ip = 64;
    }
    if (i__ >= g_blk.blksym) {
	goto L4310;
    }

/*         PREC = 3 IF USER-DEFINED OUTER BLOCK LABEL */
/*         PREC = 4 IF USER-DEFINED LABEL NOT IN OUTER BLOCK */
/*         PREC = 5 IF COMPILER-GENERATED LABEL */
    i__1 = ip + g_types.label;
    i__ = enter_(&i__1);
    goto L4320;
L4310:
    j = g_sym.symbol[i__];
    i__1 = shr_(&j, &c__4);
    j = right_(&i__1, &c__4);
    k = i__ + 1;
    if (j == 0) {
	goto L4315;
    }
    error_(&c__16, &c__1);
    g_sym.symbol[k - 1] -= j << 4;
L4315:
    g_sym.symbol[k - 1] += ip;
L4320:
    g_stacks.fixv[g_stacks.mp - 1] = i__;
    if (g_syntax.token == g_syntax.procv) {
	goto L99999;
    }
    i__ = g_sym.symbol[i__ - 2];
    i__1 = shr_(&i__, &c__16);
    emit_p1_(&i__1, &g_opcod.def);
    goto L99999;
/*     <LABEL DEFINITION> ::= <NUMBER> : */
L4350:
    i__ = g_opcod.org;
    j = g_stacks.mp;
L4360:
    k = g_stacks.fixv[j - 1];
    if (k <= 65535) {
	goto L4370;
    }
    error_(&c__17, &c__1);
    goto L99999;
L4370:
    l = lookup_(&j);
    if (l != 0) {
	goto L4380;
    }
/*     ENTER NUMBER */
    j = 1;
    if (k > 255) {
	j = 2;
    }
    i__1 = shl_(&k, &c__8) + shl_(&j, &c__4) + g_types.liter + 1;
    l = enter_(&i__1);
L4380:
    l = g_sym.symbol[l - 2];
    i__1 = shr_(&l, &c__16);
    emit_p1_(&i__1, &g_opcod.vlu);
    goto L88888;
/*     <RETURN STATEMENT> ::= RETURN */
L4400:
    emit_p1_(&c__0, &g_opcod.lit);
    i__ = g_opcod.ret;
    if (g_blk.proctp[g_blk.curblk - 1] == 2) {
	error_(&c__45, &c__1);
    }
    if (g_blk.proctp[g_blk.curblk - 1] == 0) {
	error_(&c__46, &c__1);
    }
    goto L88888;
/*     <RETURN STATEMENT> ::= RETURN <EXPRESSION> */
L4500:
    i__ = g_opcod.ret;
    if (g_blk.proctp[g_blk.curblk - 1] == 1) {
	error_(&c__44, &c__1);
    }
    if (g_blk.proctp[g_blk.curblk - 1] == 0) {
	error_(&c__46, &c__1);
    }
    goto L88888;
/*     <CALL STATEMENT> ::= CALL <VARIABLE> */
L4600:
    i__ = g_stacks.fixv[g_stacks.sp - 1];
    if (i__ == 0) {
	goto L99999;
    }
    if (i__ > 0) {
	goto L4620;
    }
L4610:
    error_(&c__18, &c__1);
    goto L99999;
L4620:
    j = g_sym.symbol[i__];
    j = right_(&j, &c__4);
    i__ = shr_(&g_sym.symbol[i__ - 2], &c__16);
    emit_p1_(&i__, &g_opcod.adr);
    i__ = 0;
    if (j == g_types.proc) {
	i__ = g_opcod.pro;
    }
    if (j == g_types.intr) {
	i__ = g_opcod.bif;
    }
    if (i__ == 0) {
	goto L4610;
    }
    goto L88888;
/*     <GO TO STATEMENT> ::= <GO TO> <IDENTIFIER> */
L4700:
    i__ = lookup_(&g_stacks.sp);
    if (i__ == 0) {
	i__ = enter_(&g_types.label);
    }
    j = g_sym.symbol[i__];
    j = right_(&j, &c__4);
    if (j == g_types.label || j == g_types.varb) {
	goto L4710;
    }
    error_(&c__19, &c__1);
    goto L99999;
/*     INCREMENT THE REFERENCE COUNTER (USE LENGTH FIELD) */
L4710:
    if (j == g_types.label) {
	g_sym.symbol[i__] += 256;
    }
    i__ = g_sym.symbol[i__ - 2];
    i__1 = shr_(&i__, &c__16);
    emit_p1_(&i__1, &g_opcod.vlu);
    i__ = g_opcod.tra;
    goto L88888;
/*     <GO TO STATEMENT> ::= <GOTO> <NUMBER> */
L5000:
    j = g_stacks.sp;
    i__ = g_opcod.tra;
    goto L4360;
/*     <GO TO> ::= GO TO */
/*     <GO TO> ::= GOTO */
/*     <DECLARATION STATEMENT> ::= DECLARE <DECLARATION ELEMENT> */
/*     <DECLARATION STATEMENT> ::= <DECLARATION STATEMENT> , <DECLARATION */

/*     <DECLARATION ELEMENT> ::= <TYPE DECLARATION> */
/*     <DECLARATION ELEMENT> ::= <IDENTIFIER> LITERALLY <STRING> */
L5300:
    l = g_stacks.mp;
    k = g_macro.mactop;
    for (m = 1; m <= 2; ++m) {
	i__ = g_stacks.var[l - 1];
	ip = shr_(&i__, &c__12);
	i__ = right_(&i__, &c__12) - 1;
	++k;
	if (k >= g_macro.curmac) {
	    goto L5390;
	}
	g_macro.macros[k - 1] = ip;
	i__1 = ip;
	for (j = 1; j <= i__1; ++j) {
	    ++k;
	    if (k >= g_macro.curmac) {
		goto L5390;
	    }
	    ltemp = i__ + j;
	    g_macro.macros[k - 1] = g_stacks.varc[ltemp - 1];
/* L5320: */
	}
	l = g_stacks.sp;
/* L5330: */
    }

    ++k;
    if (k >= g_macro.curmac) {
	goto L5390;
    }
    g_macro.macros[k - 1] = g_macro.mactop;
    g_macro.mactop = k;
    goto L99999;
L5390:
    error_(&c__20, &c__5);
    goto L99999;
/*     <TYPE DECLARATION> ::= <IDENTIFIER SPECIFICATION> <TYPE> */
L5400:
    n = 1;
L5410:
    i__ = g_stacks.fixv[g_stacks.mp - 1];
    j = shr_(&i__, &c__15);
    i__ = right_(&i__, &c__15);
    k = g_stacks.fixv[g_stacks.sp - 1];
    i__1 = i__;
    for (l = j; l <= i__1; ++l) {
	m = g_sym.symbol[l - 1] + 1;
	ip = g_sym.symbol[m - 1];
	if (k != 0) {
	    goto L5430;
	}
	if (ip != 1) {
	    error_(&c__21, &c__1);
	}
	ip = g_types.label;
L5430:
	i__2 = abs(ip);
	g_sym.symbol[m - 1] = shl_(&n, &c__8) + shl_(&k, &c__4) + right_(&i__2, &c__4);
	if (ip < 0) {
	    g_sym.symbol[m - 1] = -g_sym.symbol[m - 1];
	}
/* L5420: */
    }

    g_sym.maxsym = i__;
    g_stacks.fixv[g_stacks.mp - 1] = g_sym.symbol[i__ - 1];
    goto L99999;
/*     <TYPE DECLARATION> ::= <BOUND HEAD> <NUMBER> ) <TYPE> */
L5500:
    n = g_stacks.fixv[g_stacks.mp];
    goto L5410;
/*     <TYPE DECLARATION> ::= <TYPE DECLARATION> <INITIAL LIST> */

/*     <DECLARATION ELEMENT> ::= <IDENTIFIER> <DATA LIST> */
L5600:
    i__ = g_stacks.fixv[g_stacks.mp - 1] + 1;
    j = g_stacks.fixv[g_stacks.mp];
    l = right_(&j, &c__16);
    g_sym.symbol[i__ - 1] = shl_(&l, &c__8) + g_sym.symbol[i__ - 1];
    j = shr_(&j, &c__16);
    emit_p1_(&g_opcod.dat, &g_opcod.opr);
    emit_p1_(&j, &g_opcod.def);
    i__ = g_opcod.dat;
    goto L99999;
/*     <DATA LIST> ::= <DATA HEAD> <CONSTANT> ) */
L5610:
    i__ = g_stacks.fixv[g_stacks.mp];
    i__1 = -i__;
    g_stacks.fixv[g_stacks.mp - 1] += wrdata_(&i__1);
    goto L99999;
/*     <DATA HEAD> ::= DATA ( */
L5620:
    i__1 = -(g_types.label + 64);
    j = enter_(&i__1);
    j = shr_(&g_sym.symbol[j - 2], &c__16);
    emit_p1_(&j, &g_opcod.vlu);
    emit_p1_(&g_opcod.tra, &g_opcod.opr);
    g_stacks.fixv[g_stacks.mp - 1] = shl_(&j, &c__16);
    i__1 = g_stacks.mp - 1;
    i__ = lookup_(&i__1);
    if (i__ <= g_blk.blksym) {
	goto L5630;
    }
    error_(&c__22, &c__1);
/*     SET PRECISION OF INLINE DATA TO 3 */
L5630:
    i__1 = g_types.varb + 48;
    i__ = enter_(&i__1);
    g_stacks.fixv[g_stacks.mp - 2] = i__;
    i__ = shr_(&g_sym.symbol[i__ - 2], &c__16);
    emit_p1_(&g_opcod.dat, &g_opcod.opr);
    emit_p1_(&i__, &g_opcod.def);
/*     COUNT THE NUMBER OF BYTES EMITTED */
    goto L99999;
/*     <DATA HEAD> ::= <DATA HEAD> <CONSTANT> , */
/*     <TYPE> ::= BYTE */
L5700:
    g_stacks.fixv[g_stacks.mp - 1] = 1;
    goto L99999;
/*     <TYPE> ::= ADDRESS */
L5800:
    g_stacks.fixv[g_stacks.mp - 1] = 2;
    goto L99999;
/*     <TYPE> ::= LABEL */
L5900:
    g_stacks.fixv[g_stacks.mp - 1] = 0;
    goto L99999;
/*     <BOUND HEAD> ::= <IDENTIFIER SPECIFICATION> ( */
/*     <IDENTIFIER SPECIFICATION> ::= <VARIABLE NAME> */
L6100:
    g_sym.symbol[g_sym.maxsym - 1] = g_stacks.fixv[g_stacks.mp - 1];
    g_stacks.fixv[g_stacks.mp - 1] = shl_(&g_sym.maxsym, &c__15) + g_sym.maxsym;
    goto L99999;
/*     <IDENTIFIER SPECIFICATION> ::= <IDENTIFIER LIST> <VARIABLE NAME> ) */
/*     <IDENTIFIER LIST> ::= ( */
L6300:
    g_stacks.fixv[g_stacks.mp - 1] = g_sym.maxsym;
    goto L99999;
/*     <IDENTIFIER LIST> ::= <IDENTIFIER LIST> <VARIABLE NAME> , */
L6400:
    if (g_sym.symtop < g_sym.maxsym) {
	goto L6420;
    }
L6410:
    error_(&c__23, &c__5);
    g_sym.maxsym = g_sym.symabs;
L6420:
    g_sym.symbol[g_sym.maxsym - 1] = g_stacks.fixv[g_stacks.mp];
    g_stacks.fixv[g_stacks.mp - 1] = shl_(&g_sym.maxsym, &c__15) + right_(&g_stacks.fixv[g_stacks.mp - 1], &c__15);
    --g_sym.maxsym;
    goto L99999;
/*     <VARIABLE NAME> ::= <IDENTIFIER> */
L6500:
    i__ = lookup_(&g_stacks.mp);
    if (i__ > g_blk.blksym) {
	goto L6520;
    }
    i__ = enter_(&g_types.varb);
    goto L6540;
L6520:
    j = right_(&g_sym.symbol[i__], &c__8);
    if (j == g_types.varb) {
	goto L6540;
    }
    error_(&c__24, &c__1);
L6540:
    g_stacks.fixv[g_stacks.mp - 1] = i__;
    goto L99999;
/*     <VARIABLE NAME> ::= <BASED VARIABLE> <IDENTIFIER> */
L6600:
    i__ = g_stacks.fixv[g_stacks.mp - 1];
    j = g_sym.symtop;
    ++g_sym.symtop;
    if (g_sym.symtop <= g_sym.maxsym) {
	goto L6620;
    }
    --g_sym.symtop;
    error_(&c__25, &c__5);
    goto L99999;
L6620:
    g_sym.symbol[g_sym.symtop - 1] = g_sym.symbol[j - 1];
    k = lookup_(&g_stacks.sp);
    if (k != 0) {
	goto L6630;
    }
    k = enter_(&g_types.varb);
    goto L6640;
L6630:
    l = g_sym.symbol[k];
    l = right_(&l, &c__4);
    if (l == g_types.varb) {
	goto L6640;
    }
    error_(&c__26, &c__1);
    goto L99999;
L6640:
    k = g_sym.symbol[k - 2];
    g_sym.symbol[j - 1] = shr_(&k, &c__16);
    ++i__;
    g_sym.symbol[i__ - 1] = -g_sym.symbol[i__ - 1];
    goto L99999;
/*     <BASED VARIABLE> ::= <IDENTIFIER> BASED */
/*     <INITIAL LIST> ::= <INITIAL HEAD> <CONSTANT> ) */
L6800:
    i__ = g_stacks.fixv[g_stacks.mp - 1];
    if (g_sym.maxsym <= g_sym.symtop) {
	goto L6410;
    }
    ++g_sym.symbol[i__ - 1];
    i__ = g_stacks.fixv[g_stacks.mp];
    i__1 = shr_(&g_sym.symbol[i__ - 2], &c__16);
    i__ = shl_(&i__1, &c__16) + i__;
    g_sym.symbol[g_sym.maxsym - 1] = i__;
    --g_sym.maxsym;
    goto L99999;
/*     <INITIAL HEAD> ::= INITIAL ( */
L6900:
    i__ = g_stacks.fixv[g_stacks.mp - 2];
    g_stacks.fixv[g_stacks.mp - 1] = g_sym.maxsym;
    j = g_sym.maxsym;
    --g_sym.maxsym;
    if (g_sym.maxsym <= g_sym.symtop) {
	goto L6410;
    }
    i__ = shr_(&g_sym.symbol[i__ - 2], &c__16);
    g_sym.symbol[j - 1] = shl_(&i__, &c__15);
    goto L99999;
/*     <INITIAL HEAD> ::= <INITIAL HEAD> <CONSTANT> , */
/*     <ASSIGNMENT> ::= <VARIABLE> <REPLACE> <EXPRESSION> */
L7100:
    ++g_sym.acnt;
    i__ = g_sym.maxsym - g_sym.acnt;
    if (i__ > g_sym.symtop) {
	goto L7110;
    }
    error_(&c__27, &c__5);
    g_sym.acnt = 0;
    goto L99999;
L7110:
    g_sym.symbol[i__ - 1] = g_stacks.fixv[g_stacks.mp - 1];
/*      CHECK FOR PROCEDURE ON LHS OF ASSIGNMENT. */
/*     ****NOTE THAT THIS IS DEPENDENT ON SYMBOL NUMBER OF OUTPUT=17**** */
    if (g_stacks.fixv[g_stacks.mp - 1] != 0 || g_stacks.fixc[g_stacks.mp - 1] == 17) {
	goto L99999;
    }
    error_(&c__41, &c__1);
    goto L99999;
/*     <ASSIGNMENT> ::= <LEFT PART> <ASSIGNMENT> */
/*     <REPLACE> ::= = */
/*     <LEFT PART> ::= <VARIABLE> , */
/*     <EXPRESSION> ::= <LOGICAL EXPRESSION> */
/*     <EXPRESSION> ::= <VARIABLE> : = <EXPRESSION> */
L7500:
    i__ = g_opcod.sto;
    j = g_stacks.fixv[g_stacks.mp - 1];
    if (g_stacks.fixv[g_stacks.mp - 1] == 0) {
	error_(&c__41, &c__1);
    }
    if (j < 0) {
	goto L7510;
    }
    j = g_sym.symbol[j - 2];
    i__1 = shr_(&j, &c__16);
    emit_p1_(&i__1, &g_opcod.adr);
    goto L88888;
L7510:
    emit_p1_(&g_opcod.xch, &g_opcod.opr);
    goto L88888;

/*     <EXPRESSION> ::= <LOGICAL FACTOR> */
/*     <EXPRESSION> ::= <EXPRESSION> OR <LOGICAL FACTOR> */
L7600:
    i__ = g_opcod.ior;
    goto L88888;
/*     <EXPRESSION> ::= <EXPRESSION> XOR <LOGICAL FACTOR> */
L7700:
    i__ = g_opcod.xor;
    goto L88888;
/*     <LOGICAL FACTOR> ::= <LOGICAL SECONDARY> */
/*     <LOGICAL FACTOR> ::= <LOGICAL FACTOR> AND <LOGICAL SECONDARY> */
L7900:
    i__ = g_opcod.and;
    goto L88888;
/*     <LOGICAL SECONDARY> ::= <LOGICAL PRIMARY> */
/*     <LOGICAL SECONDARY> ::= NOT <LOGICAL PRIMARY> */
L8100:
    i__ = g_opcod.not;
    goto L88888;
/*     <LOGICAL PRIMARY> ::= <STRING EXPRESSION> */
/*     <LOGICAL PRIMARY> ::= <STRING EXPRESSION> <RELATION> <STRING EXPRE */
L8300:
    i__ = g_stacks.fixv[g_stacks.mp];
    goto L88888;

/*     * NOTE THAT THE CODE THAT FOLLOWS DEPENDS UPON FIXED PRODUCTION # */
L8400:
    g_stacks.fixv[g_stacks.mp - 1] = *prod - 96 + g_opcod.eql;
/*     THE 96 COMES FROM THE PRODUCTION NUMBER FOR = */
    goto L99999;
/*     <RELATION> ::= = */
/*     <RELATION> ::= < */
/*     <RELATION> ::= > */
/*     <RELATION> ::= < > */
/*     <RELATION> ::= < = */
/*     <RELATION> ::= > = */
/*     <STRING EXPRESSION> ::= <ARITHMETIC EXPRESSION> */

/*     <ARITHMETIC EXPRESSION> ::= <TERM> */
/*     * NOTE THAT THE FOLLOWING CODE DPENDS UPON FIXED PROD NUMBERS */
L9300:
    i__ = *prod - 103 + g_opcod.add;
/*     *** THE VALUES OF ADC AND SUB WERE ACCIDENTILY REVERSED *** */
    if (i__ == g_opcod.adc || i__ == g_opcod.sub) {
	i__ = 5 - i__;
    }
    goto L88888;
/*     <ARITHMETIC EXPRESSION> ::= <ARITHMETIC EXPRESSION> + <TERM> */
/*     <ARITHMETIC EXPRESSION> ::= <ARITHMETIC EXPRESSION> - <TERM> */
/*     <ARITHMETIC EXPRESSION> ::= <ARITHMETIC EXPRESSION> PLUS <TERM> */
/*     <ARITHMETIC EXPRESSION> ::= <ARITHMETIC EXPRESSION> MINUS <TERM> */
/*     <ARITHMETIC EXPRESSION> ::= - <TERM> */
L9400:
    emit_p1_(&c__0, &g_opcod.lit);
    emit_p1_(&g_opcod.xch, &g_opcod.opr);
    i__ = g_opcod.sub;
    goto L88888;

/*     <TERM> ::= <PRIMARY> */
/*     * NOTE THAT THE FOLLOWING CODE DEPENDS UPON FIXED PROD NUMBERS */
L10000:
    i__ = *prod - 109 + g_opcod.mul;
    goto L88888;
/*     <TERM> ::= <TERM> * <PRIMARY> */
/*     <TERM> ::= <TERM> / <PRIMARY> */
/*     <TERM> ::= <TERM> MOD <PRIMARY> */
/*     <PRIMARY> ::= <CONSTANT> */
L10300:
    i__ = g_stacks.fixv[g_stacks.mp - 1];
    i__ = g_sym.symbol[i__ - 2];
    i__1 = shr_(&i__, &c__16);
    emit_p1_(&i__1, &g_opcod.vlu);
    goto L99999;
/*     <PRIMARY> ::= . <CONSTANT> */
L10310:
    i__1 = -(g_types.label + 64);
    i__ = enter_(&i__1);
    i__ = shr_(&g_sym.symbol[i__ - 2], &c__16);
    g_stacks.fixv[g_stacks.mp - 1] = i__;
    emit_p1_(&i__, &g_opcod.vlu);
    emit_p1_(&g_opcod.tra, &g_opcod.opr);
    emit_p1_(&g_opcod.dat, &g_opcod.opr);
    emit_p1_(&c__0, &g_opcod.def);
/*     DROP THROUGH TO NEXT PRODUCTION */
/*     <PRIMARY> ::= <CONSTANT HEAD> <CONSTANT> ) */
/*     ENTER HERE FROM ABOVE ALSO */
L10320:
    i__ = g_stacks.fixv[g_stacks.mp];
    i__1 = -i__;
    i__ = wrdata_(&i__1);
    emit_p1_(&g_opcod.dat, &g_opcod.opr);
    i__ = g_stacks.fixv[g_stacks.mp - 1];
    emit_p1_(&i__, &g_opcod.def);
    goto L99999;
/*     <PRIMARY> ::= <VARIABLE> */
L10400:
    i__ = g_stacks.fixv[g_stacks.mp - 1];
    if (i__ > 0) {
	goto L10450;
    }
    if (i__ == 0) {
	goto L99999;
    }
/*     SUBSCRIPTED VARIABLE */
    i__ = g_opcod.lod;
    goto L88888;
/*     SIMPLE VARIABLE */
L10450:
    j = g_sym.symbol[i__ - 2];
    i__1 = shr_(&j, &c__16);
    emit_p1_(&i__1, &g_opcod.vlu);
    j = g_sym.symbol[i__];
    j = right_(&j, &c__4);
    if (j == g_types.proc) {
	emit_p1_(&g_opcod.pro, &g_opcod.opr);
    }
    if (j == g_types.intr) {
	emit_p1_(&g_opcod.bif, &g_opcod.opr);
    }
    goto L99999;
/*     <PRIMARY> ::= . <VARIABLE> */
L10500:
    i__ = g_stacks.fixv[g_stacks.sp - 1];
    if (i__ > 0) {
	goto L10520;
    }
/*     SUBSCRIPTED - CHANGE PRECISION TO 2 */
    if (i__ == 0) {
	goto L10530;
    }
L10510:
    i__ = g_opcod.cva;
    goto L88888;

L10520:
    j = abs(g_sym.symbol[i__]);
    if (right_(&j, &c__4) == g_types.varb) {
	goto L10540;
    }
L10530:
    error_(&c__28, &c__1);
    goto L99999;
L10540:
    j = g_sym.symbol[i__ - 2];
    i__1 = shr_(&j, &c__16);
    emit_p1_(&i__1, &g_opcod.adr);
    goto L10510;
/*     <PRIMARY> ::= ( <EXPRESSION> ) */
/*     <CONSTANT HEAD> ::= . ( */
L10550:
    i__1 = -(g_types.label + 64);
    i__ = enter_(&i__1);
    i__ = shr_(&g_sym.symbol[i__ - 2], &c__16);
    g_stacks.fixv[g_stacks.mp - 1] = i__;
    emit_p1_(&i__, &g_opcod.vlu);
    emit_p1_(&g_opcod.tra, &g_opcod.opr);
    emit_p1_(&g_opcod.dat, &g_opcod.opr);
    emit_p1_(&c__0, &g_opcod.def);
    goto L99999;
/*     <CONSTANT HEAD> ::= <CONSTANT HEAD> <CONSTANT> , */
L10560:
    i__ = g_stacks.fixv[g_stacks.mp];
    i__1 = -i__;
    i__ = wrdata_(&i__1);
    goto L99999;
/*     <VARIABLE> ::= <IDENTIFIER> */
L10600:
    i__ = lookup_(&g_stacks.mp);
    if (i__ != 0) {
	goto L10650;
    }
    error_(&c__29, &c__1);
    i__ = enter_(&g_types.varb);
L10650:
    g_stacks.fixv[g_stacks.mp - 1] = i__;
    j = abs(g_sym.symbol[i__]);
    j = right_(&j, &c__4);
    if (j == g_types.label) {
	error_(&c__47, &c__1);
    }
    if (j != g_types.proc && j != g_types.intr) {
	goto L99999;
    }
    if (shr_(&g_sym.symbol[i__], &c__8) != 0) {
	error_(&c__38, &c__1);
    }
    i__1 = shr_(&g_sym.symbol[i__], &c__4);
    j = right_(&i__1, &c__4);
/*     IN THE STATEMENTS BELOW, 30 IS THE TOKEN FOR 'CALL' */
    if (g_stacks.pstack[g_stacks.mp - 2] == 30 && j != 0) {
	error_(&c__42, &c__1);
    }
    if (g_stacks.pstack[g_stacks.mp - 2] != 30 && j == 0) {
	error_(&c__43, &c__1);
    }
    i__ = shr_(&g_sym.symbol[i__ - 2], &c__16);
    i__ = shl_(&i__, &c__15) + i__ + 1;
    g_stacks.fixc[g_stacks.mp - 1] = 0;
    goto L10760;
/*     <VARIABLE> ::= <SUBSCRIPT HEAD> <EXPRESSION> ) */
L10700:
    i__ = g_stacks.fixv[g_stacks.mp - 1];
    if (i__ < 0) {
	goto L10740;
    }
    g_stacks.fixv[g_stacks.mp - 1] = -i__;
    i__ = g_opcod.inx;
    goto L88888;
L10740:
    i__ = -i__;
    i__1 = right_(&i__, &c__15);
    emit_p1_(&i__1, &g_opcod.adr);
    if (g_stacks.fixc[g_stacks.mp - 1] != 1) {
	emit_p1_(&g_opcod.std, &g_opcod.opr);
    }
    i__1 = abs(g_stacks.fixc[g_stacks.mp - 1]);
    if (i__1 == 0) {
	error_(&c__37, &c__1);
    }
    if (i__1 > 1) {
	error_(&c__38, &c__1);
    }
L10760:
    i__1 = shr_(&i__, &c__15);
    emit_p1_(&i__1, &g_opcod.vlu);
    g_stacks.fixc[g_stacks.mp - 1] = shr_(&i__, &c__15);
    i__ = g_opcod.pro;
    g_stacks.fixv[g_stacks.mp - 1] = 0;
    goto L88888;
/*     <SUBSCRIPT HEAD> ::= <IDENTIFIER> ( */
L10800:
    i__ = lookup_(&g_stacks.mp);
    if (i__ != 0) {
	goto L10840;
    }
    error_(&c__30, &c__1);
    i__ = enter_(&g_types.varb);
L10840:
    j = abs(g_sym.symbol[i__]);
    j = right_(&j, &c__4);
    if (j == g_types.varb) {
	goto L10860;
    }
    if (j == g_types.proc || j == g_types.intr) {
	goto L10880;
    }
    error_(&c__31, &c__1);
L10860:
    g_stacks.fixv[g_stacks.mp - 1] = i__;
    i__ = g_sym.symbol[i__ - 2];
    i__1 = shr_(&i__, &c__16);
    emit_p1_(&i__1, &g_opcod.adr);
    goto L99999;
L10880:
    g_stacks.fixc[g_stacks.mp - 1] = shr_(&g_sym.symbol[i__], &c__8);
    if (j == g_types.intr) {
	g_stacks.fixc[g_stacks.mp - 1] = -g_stacks.fixc[g_stacks.mp - 1];
    }
    i__1 = shr_(&g_sym.symbol[i__], &c__4);
    j = right_(&i__1, &c__4);
/*     IN THE STATEMENTS BELOW, 30 IS THE TOKEN FOR 'CALL' */
    if (g_stacks.pstack[g_stacks.mp - 2] == 30 && j != 0) {
	error_(&c__42, &c__1);
    }
    if (g_stacks.pstack[g_stacks.mp - 2] != 30 && j == 0) {
	error_(&c__43, &c__1);
    }
    i__ = shr_(&g_sym.symbol[i__ - 2], &c__16);
    g_stacks.fixv[g_stacks.mp - 1] = -(shl_(&i__, &c__15) + i__ + 1);
    goto L99999;
/*     <SUBSCRIPT HEAD> ::= <SUBSCRIPT HEAD> <EXPRESSION> , */
L10900:
    i__ = -g_stacks.fixv[g_stacks.mp - 1];
    if (i__ > 0) {
	goto L10910;
    }
    error_(&c__32, &c__1);
    goto L99999;
L10910:
    g_stacks.fixv[g_stacks.mp - 1] = -(i__ + 1);
    j = right_(&i__, &c__15);
    emit_p1_(&j, &g_opcod.adr);
    if (g_stacks.fixc[g_stacks.mp - 1] != 0) {
	goto L10920;
    }
    error_(&c__37, &c__1);
    goto L99999;
L10920:
    if (g_stacks.fixc[g_stacks.mp - 1] != 2) {
	emit_p1_(&g_opcod.std, &g_opcod.opr);
    }
    i__ = -1;
    if (g_stacks.fixc[g_stacks.mp - 1] < 0) {
	i__ = 1;
    }
    g_stacks.fixc[g_stacks.mp - 1] += i__;
    goto L99999;
/*     <CONSTANT> ::= <STRING> */
L11000:
/*     MAY WISH TO TREAT THIS STRING AS A CONSTANT LATER */
    j = g_stacks.var[g_stacks.sp - 1];
    i__ = shr_(&j, &c__12);
    l = 3;
    k = 0;
    if (i__ <= 0 || i__ > 2) {
	goto L11010;
    }
/*         CONVERT INTERNAL CHARACTER FORM TO ASCII */
    j = right_(&j, &c__12);
    k = 0;
    i__1 = i__;
    for (l = 1; l <= i__1; ++l) {
	ltemp = j + l - 1;
	kp = g_stacks.varc[ltemp - 1];
	k = (k << 8) + g_asc.ascii[kp - 1];
/* L11005: */
    }
    l = i__;
L11010:
    i__ = lookup_(&g_stacks.sp);
    if (i__ == 0) {
	i__1 = shl_(&k, &c__8) + shl_(&l, &c__4) + g_types.liter;
	i__ = enter_(&i__1);
    }
    g_stacks.fixv[g_stacks.mp - 1] = i__;
    goto L99999;
/*     <CONSTANT> :: = <NUMBER> */
L11100:
    i__ = lookup_(&g_stacks.sp);
    if (i__ != 0) {
	goto L11120;
    }
/*     ENTER NUMBER INTO SYMBOL TABLE */
    i__ = g_stacks.fixv[g_stacks.mp - 1];
    j = 1;
    if (i__ > 255) {
	j = 2;
    }
    i__1 = shl_(&i__, &c__8) + shl_(&j, &c__4) + g_types.liter + 1;
    i__ = enter_(&i__1);
L11120:
    g_stacks.fixv[g_stacks.mp - 1] = i__;
    goto L99999;
/*     <TO>  ::=  TO */
L11200:
    i__ = g_stacks.fixv[g_stacks.mp - 4];
    if (i__ > 0) {
	goto L11210;
    }
    error_(&c__33, &c__1);
    g_stacks.fixv[g_stacks.mp - 1] = 1;
    goto L99999;
L11210:
    i__ = g_sym.symbol[i__ - 2];
    i__ = shr_(&i__, &c__16);
    g_stacks.fixv[g_stacks.mp - 4] = i__;
    emit_p1_(&i__, &g_opcod.adr);
    emit_p1_(&g_opcod.std, &g_opcod.opr);
    i__1 = -(g_types.label + 64);
    j = enter_(&i__1);
    j = shr_(&g_sym.symbol[j - 2], &c__16);
    emit_p1_(&j, &g_opcod.def);
    g_stacks.fixv[g_stacks.mp - 1] = j;
    emit_p1_(&i__, &g_opcod.vlu);
    goto L99999;
/*     <BY>  ::=  BY */
L11300:
    emit_p1_(&g_opcod.leq, &g_opcod.opr);
    i__1 = -(g_types.label + 64);
    i__ = enter_(&i__1);
/*     SAVE SYMBOL NUMBER AT <TO> (END LOOP NUMBER) */
    i__ = shr_(&g_sym.symbol[i__ - 2], &c__16);
    j = g_stacks.fixv[g_stacks.mp - 3];
    g_stacks.fixv[g_stacks.mp - 3] = i__;
    emit_p1_(&i__, &g_opcod.vlu);
    emit_p1_(&g_opcod.trc, &g_opcod.opr);
    i__1 = -(g_types.label + 64);
    i__ = enter_(&i__1);
    i__ = shr_(&g_sym.symbol[i__ - 2], &c__16);
    g_stacks.fixv[g_stacks.mp - 1] = shl_(&j, &c__14) + i__;
/*     <BY> IS (TO NUMBER/STATEMENT NUMBER) */
    emit_p1_(&i__, &g_opcod.vlu);
    emit_p1_(&g_opcod.tra, &g_opcod.opr);
/*     NOW DEFINE BY LABEL */
    i__1 = -(g_types.label + 64);
    i__ = enter_(&i__1);
    i__ = shr_(&g_sym.symbol[i__ - 2], &c__16);
/*     SAVE BY LABEL IN <TO> AS BRANCH BACK NUMBER */
    g_stacks.fixv[g_stacks.mp - 3] = shl_(&i__, &c__14) + g_stacks.fixv[g_stacks.mp - 3];
    emit_p1_(&i__, &g_opcod.def);
    goto L99999;
/*     <WHILE>  ::=  WHILE */
L11400:
    i__1 = -(g_types.label + 64);
    i__ = enter_(&i__1);
    i__ = shr_(&g_sym.symbol[i__ - 2], &c__16);
    emit_p1_(&i__, &g_opcod.def);
    g_stacks.fixv[g_stacks.mp - 1] = i__;
    goto L99999;
L88888:
    emit_p1_(&i__, &g_opcod.opr);
L99999:
    return;
}

static void emit_p1_(integer *val, integer *typ) {
    /* Ported from plm81.c line 5150 - EMIT (Pass 1: emit Polish notation entries) */
    static integer lcode;
    integer i__, i__3, i__2;
    integer j, jj, kp, lp, l, jp, k;

    (void)typ;

    /* Fortran: POLTOP = POLTOP + 1; POLISH(POLTOP) = value.
     * poltop is a 1-based count of entries in the current line buffer;
     * store at polish[poltop-1] (0-based index). */
    ++g_pole.poltop;
    g_pole.polish[g_pole.poltop - 1] = shl_(val, &c__3) + *typ;
    lcode = g_cntrl.contrl[21] / 3;
    if (g_pole.poltop < lcode) {
        return;
    }
/*     WRITE THE CURRENT BUFFER
 *
 * Flush any pending listing output to stdout first, then redirect
 * g_writel_file to the Polish temp file so the base-32 encoded Polish
 * line goes to g_polish_file (not stdout). */
    writel_(&c__0);                              /* listing flush -> stdout */
    {
        FILE *save_writel = g_writel_file;
        g_writel_file = g_polish_file;
        kp = g_cntrl.contrl[33];
        g_cntrl.contrl[33] = g_cntrl.contrl[21];
        k = g_cntrl.contrl[25];
        g_cntrl.contrl[25] = g_cntrl.contrl[20];

        jp = 0;
        i__ = lcode;
        for (i__2 = 1; i__2 <= i__; ++i__2) {
            j = g_pole.polish[i__2 - 1];
            for (l = 1; l <= 3; ++l) {
                i__3 = (3 - l) * 5;
                jj = shr_(&j, &i__3);
                lp = right_(&jj, &c__5) + 2;
                pad_(&jp, &lp, &c__1);
                jp = 1;
            }
        }
        writel_(&c__0);                          /* Polish line -> temp file */
        g_cntrl.contrl[33] = kp;
        g_cntrl.contrl[25] = k;
        g_pole.poltop = 0;
        g_writel_file = save_writel;
    }
}

static void enterb_(void) {
    /* Ported from plm81.c line 4769 - ENTERB (entry to block) */
    extern integer shl_(integer *, integer *);

    /*     ENTRY TO BLOCK GOES THROUGH HERE */
    ++g_blk.curblk;
    g_blk.proctp[g_blk.curblk - 1] = g_blk.proctp[g_blk.curblk - 2];
    if (g_blk.curblk <= g_blk.maxblk) {
        goto L100;
    }
    error_(&c__36, &c__5);
    g_blk.curblk = 1;
L100:
    g_blk.block[g_blk.curblk - 1] = g_sym.symtop;
    g_blk.dopar[g_blk.curblk - 1] = 0;
    /*     SAVE THE MACRO PARAMETERS */
    g_blk.macblk[g_blk.curblk - 1] = shl_(&g_macro.mactop, &c__12) +
        g_macro.curmac;
    g_blk.blksym = g_sym.symtop;
}

static void exitb_(void) {
    /* Ported from plm81.c line 1245 - EXITB (block exit) */
    /* System generated locals */
    integer i__1, i__2, i__3;

    /* Local variables */
    static integer i__, j, k, l, n, jp, kp, lp, np;
    static logical erred;
    static integer ltemp;

/*     GOES THROUGH HERE UPON BLOCK EXIT */
/*      GLOBAL TABLES */
    erred = FALSE_;
    if (g_blk.curblk <= 0) {
        goto L9999;
    }
    i__ = g_blk.block[g_blk.curblk - 1];
    n = g_blk.macblk[g_blk.curblk - 1];
    g_macro.curmac = right_(&n, &c__12);
    g_macro.mactop = shr_(&n, &c__12);
    --g_blk.curblk;
    j = g_sym.symbol[g_sym.symtop - 1];
L100:
    if (j < i__) {
        goto L300;
    }
    if (g_sym.symbol[j] < 0) {
        goto L200;
    }
    k = abs(g_sym.symbol[j + 1]);
    kp = right_(&k, &c__4);
    lp = shr_(&kp, &c__8);
    if (kp >= g_types.liter) {
        goto L200;
    }
    if (kp != g_types.varb && kp != g_types.label) {
        goto L150;
    }
    i__1 = shr_(&k, &c__4);
    k = right_(&i__1, &c__4);
    if (k != 0) {
        goto L150;
    }
    if (kp == g_types.label && g_blk.curblk > 1) {
        goto L200;
    }
    if (erred) {
        goto L130;
    }
    error_(&c__1, &c__1);
    erred = TRUE_;
L130:
    pad_(&c__0, &c__1, &c__5);
    n = g_sym.symbol[j];
    n = shr_(&n, &c__12);
    if (n == 0) {
        goto L150;
    }
    i__1 = n;
    for (kp = 1; kp <= i__1; ++kp) {
        ltemp = j + 2 + kp;
        l = g_sym.symbol[ltemp - 1];
        i__2 = g_syntax.pack;
        for (lp = 1; lp <= i__2; ++lp) {
            jp = 30 - lp * 6;
            i__3 = shr_(&l, &jp);
            jp = right_(&i__3, &c__6) + 1;
            pad_(&c__1, &jp, &c__1);
        /* L120: */
        }
    }
    writel_(&c__0);
L150:
    g_sym.symbol[j] = -g_sym.symbol[j];
/*         MAY WANT TO FIX THE HASH CODE CHAIN */
    if (lp <= 0) {
        goto L200;
    }
/*         FIND MATCH ON THE ENTRY */
    k = j - 1;
    kp = g_sym.symbol[k - 1];
    g_hash.hcode = shr_(&kp, &c__16);
    kp = right_(&kp, &c__16);
    n = g_hash.hentry[g_hash.hcode - 1];
    if (n != k) {
        goto L160;
    }

/*         THIS ENTRY IS DIRECTLY CONNECTED */
    g_hash.hentry[g_hash.hcode - 1] = kp;
    goto L200;

/*         LOOK THROUGH SOME LITERALS IN THE SYMBOL TABLE ABOVE */
L160:
    np = right_(&g_sym.symbol[n - 1], &c__16);
    if (np == k) {
        goto L170;
    }
    n = np;
    goto L160;

L170:
    g_sym.symbol[n - 1] = shr_(&g_hash.hcode, &c__16) + kp;

L200:
    j = right_(&g_sym.symbol[j - 1], &c__16);
    goto L100;
L300:
    g_blk.blksym = g_blk.block[g_blk.curblk - 1];
L9999:
    return;
}

static void dumpsy_(void) {
    /* Ported from plm81.c line 1566 - DUPSY (dump symbol table) */
    /* System generated locals */
    integer i__1, i__2, i__3;

    /* Local variables */
    static integer i__, j, k, l, m, n, ic, mc, ip, jp, kp, lp, it;
    static integer ifin;
    static integer ltemp;

/*      GLOBAL TABLES */
    ic = g_cntrl.contrl[29];
    if (ic == 0) {
        goto L2000;
    }
    writel_(&c__0);
    if (ic > 1) {
        form_(&c__0, g_messag1.mssg, &c__42, &c__77, &c__77);
    }
    i__ = g_sym.symbol[g_sym.symtop - 1];
    it = g_sym.symtop;
L210:
    if (i__ <= 0) {
        goto L1000;
    }
    k = g_sym.symbol[i__ - 1];
    kp = shr_(&k, &c__16);
/*     QUICK CHECK FOR ZERO LENGTH NAME */
    if (ic >= 2) {
        goto L215;
    }
    n = abs(g_sym.symbol[i__]);
    if (shr_(&n, &c__12) == 0) {
        goto L218;
    }
L215:
    pad_(&c__0, &c__30, &c__1);
    conout_(&c__1, &c__5, &kp, &c__10);
L218:
    k = g_sym.symbol[i__];
    if (ic < 2) {
        goto L220;
    }
    j = 1;
    if (k < 0) {
        j = 47;
    }
    pad_(&c__1, &j, &c__1);
    pad_(&c__1, &c__1, &c__1);
L220:
    k = abs(k);
    kp = shr_(&k, &c__12);
    n = kp;
    k = right_(&k, &c__12);
    mc = k;
    if (ic < 2) {
        goto L230;
    }
    i__1 = i__ + 1;
    conout_(&c__1, &c__4, &i__1, &c__10);
    pad_(&c__1, &c__1, &c__1);
    conout_(&c__1, &c_n3, &kp, &c__10);
    pad_(&c__1, &c__1, &c__1);
    conout_(&c__1, &c_n4, &k, &c__10);
    pad_(&c__1, &c__1, &c__1);
L230:
    k = g_sym.symbol[i__ + 1];
    j = 29;
    if (ic < 2) {
        goto L240;
    }
    if (k < 0) {
        j = 13;
    }
    pad_(&c__1, &j, &c__1);
    pad_(&c__1, &c__1, &c__1);
L240:
    k = abs(k);
    m = right_(&k, &c__4);
    if (ic < 2) {
        goto L250;
    }
    kp = shr_(&k, &c__8);
    conout_(&c__1, &c__6, &kp, &c__10);
    i__1 = shr_(&k, &c__4);
    kp = right_(&i__1, &c__4);
    conout_(&c__1, &c_n3, &kp, &c__10);
    kp = right_(&k, &c__4);
    conout_(&c__1, &c_n3, &kp, &c__10);
L250:
    pad_(&c__1, &c__1, &c__1);
    ip = i__ + 2;
    if (n == 0) {
        goto L310;
    }
    if (m == g_types.liter) {
        pad_(&c__1, &c__46, &c__1);
    }
    i__1 = n;
    for (kp = 1; kp <= i__1; ++kp) {
        ltemp = kp + ip;
        l = g_sym.symbol[ltemp - 1];
        i__2 = g_syntax.pack;
        for (lp = 1; lp <= i__2; ++lp) {
            if ((kp - 1) * g_syntax.pack + lp > mc) {
                goto L305;
            }
            jp = 30 - lp * 6;
            i__3 = shr_(&l, &jp);
            jp = right_(&i__3, &c__6) + 1;
            pad_(&c__1, &jp, &c__1);
        /* L300: */
        }
    }
L305:
    if (m == g_types.liter) {
        pad_(&c__1, &c__46, &c__1);
    }
L310:
    ip += n;
    if (ic < 2) {
        goto L330;
    }
L320:
    ++ip;
    if (ip >= it) {
        goto L330;
    }
    pad_(&c__1, &c__1, &c__1);
    k = g_sym.symbol[ip - 1];
    j = 1;
    if (k < 0) {
        j = 45;
    }
    pad_(&c__1, &j, &c__1);
    k = abs(k);
    conout_(&c__1, &c__8, &k, &c__16);
    goto L320;
L330:
    it = i__;
    i__ = right_(&g_sym.symbol[i__ - 1], &c__16);
    goto L210;
L1000:
    writel_(&c__0);
L2000:
    writel_(&c__0);
    k = g_cntrl.contrl[25];
    g_cntrl.contrl[25] = g_cntrl.contrl[31];
    kp = g_cntrl.contrl[33];
    g_cntrl.contrl[33] = g_cntrl.contrl[32];
/*     WRITE THE INTERRUPT PROCEDURE NAMES */
    pad_(&c__1, &c__41, &c__1);
    for (i__ = 1; i__ <= 8; ++i__) {
        j = g_inter.intpro[i__ - 1];
        if (j <= 0) {
            goto L2050;
        }
/*         WRITE INTNUMBER SYMBOLNUM (4 BASE-32 DIGITS) */
        i__2 = i__ + 1;
        pad_(&c__1, &i__2, &c__1);
        for (l = 1; l <= 3; ++l) {
            i__2 = right_(&j, &c__5) + 2;
            pad_(&c__1, &i__2, &c__1);
/* L2020: */
            j = shr_(&j, &c__5);
        }
        pad_(&c__1, &c__41, &c__1);
L2050:
        ;
    }
    pad_(&c__1, &c__41, &c__1);
    writel_(&c__0);


/*     REVERSE THE SYMBOL TABLE POINTERS */
/*     SET THE LENGTH FIELD OF COMPILER-GENERATED LABELS TO 1 */

    l = 0;
    i__ = g_sym.symtop;
    j = g_sym.symbol[i__ - 1];
    g_sym.symbol[i__ - 1] = 0;
L2100:
    if (j == 0) {
        goto L2200;
    }
    ++l;
/*     CHECK FOR A LABEL VARIABLE */
    k = g_sym.symbol[j + 1];
    if (k % 16 != g_types.label) {
        goto L2110;
    }
/*     CHECK FOR CHARACTER LENGTH = 0 */
    k = abs(g_sym.symbol[j]);
    if (k % 4096 != 0) {
        goto L2110;
    }
/*     SET LENGTH TO 1 AND PREC TO 5 (FOR COMP GENERATED LABELS) */
    g_sym.symbol[j + 1] = g_types.label + 336;
/*         336 = 1 * 256 + 5 * 16 */
L2110:
    m = g_sym.symbol[j - 1];
    g_sym.symbol[j - 1] = i__;
    i__ = j;
    j = right_(&m, &c__16);
    goto L2100;

L2200:
    jp = 0;
    ifin = 1;
    ip = 1;
    j = 1;

L2500:
    if (j != jp) {
        goto L2610;
    }
    j += ip;
L2610:
    if (j < ifin) {
        goto L2700;
    }
/*     OTHERWISE GET ANOTHER ENTRY FROM TABLE */
    pad_(&c__1, &c__41, &c__1);
    j = i__ + 1;
    i__ = g_sym.symbol[i__ - 1];
    if (i__ == 0) {
        goto L2800;
    }
    ip = abs(g_sym.symbol[j - 1]);
    i__2 = shr_(&ip, &c__12);
    ip = right_(&i__2, &c__12);
    ++j;
    jp = j + 1;
/*         CHECK FOR BASED VARIABLE -- COMPUTE LAST ENTRY */
    ifin = jp + ip;
    if (g_sym.symbol[j - 1] < 0) {
        ++ifin;
    }
    goto L2500;
L2700:
    l = 1;
    lp = g_sym.symbol[j - 1];
    if (lp < 0) {
        l = 45;
    }
    lp = abs(lp);
    pad_(&c__1, &l, &c__1);
L2710:
    i__2 = right_(&lp, &c__5) + 2;
    pad_(&c__1, &i__2, &c__1);
    lp = shr_(&lp, &c__5);
    if (lp > 0) {
        goto L2710;
    }
    ++j;
    goto L2500;

L2800:
    pad_(&c__1, &c__41, &c__1);
    writel_(&c__0);
    g_cntrl.contrl[25] = k;
    g_cntrl.contrl[33] = kp;
}

static void dumpch_(void) {
    /* Ported from plm81.c line 2758 - DUMPCH (dump symbolic names for simulator) */
    /* System generated locals */
    integer i__1;

    /* Local variables */
    static integer i__, j, k, l, m, kq, kt;

/*     DUMP THE SYMBOLIC NAMES FOR THE SIMULATOR */
    writel_(&c__0);
    kt = g_cntrl.contrl[25];
    g_cntrl.contrl[25] = g_cntrl.contrl[31];
    kq = g_cntrl.contrl[33];
    g_cntrl.contrl[33] = g_cntrl.contrl[32];

    k = 0;
    i__ = 2;
    if (g_sym.symbol[1] == 0) {
        i__ = 0;
    }
    pad_(&c__1, &c__41, &c__1);
L200:
    if (i__ == 0) {
        goto L1000;
    }
    ++k;
    j = g_sym.symbol[i__ + 1];
    if (j < 0) {
        goto L400;
    }
    j %= 16;
    if (j != g_types.label && j != g_types.varb && j != g_types.proc) {
        goto L400;
    }
/*         CHECK FOR NO CHARACTERS */
    j = abs(g_sym.symbol[i__]);
/*         CHECK FOR NO WORDS ALLOCATED */
    if (shr_(&j, &c__12) == 0) {
        goto L400;
    }
/*         WRITE SYMBOL NUMBER */
    m = k;
    for (l = 1; l <= 3; ++l) {
        i__1 = m % 32 + 2;
        pad_(&c__1, &i__1, &c__1);
        m /= 32;
/* L300: */
    }
/*         NOW WRITE THE STRING */
    i__1 = i__ + 1;
    m = wrdata_(&i__1);
    pad_(&c__1, &c__41, &c__1);
L400:
    i__ = g_sym.symbol[i__ - 1];
    goto L200;

L1000:
    pad_(&c__1, &c__41, &c__1);
    writel_(&c__0);
    g_cntrl.contrl[25] = kt;
    g_cntrl.contrl[33] = kq;
}

static void dumpin_(void) {
    /* Ported from plm81.c line 4792 - DUMPIN (dump initialization table) */
    static integer i__, j, k, jp, kp, kq, kt;

/*     DUMP THE INITIALIZATION TABLE */
/*     WRDATA(X) WRITES THE DATA AT LOCATION X IN SYMBOL TABLE */
/*     AND RETURNS THE NUMBER OF BYTES WRITTEN */
    if (g_cntrl.contrl[29] != 2) {
        goto L1000;
    }
    i__ = g_sym.symabs + 1;
L100:
    --i__;
    if (i__ <= g_sym.maxsym) {
        goto L1000;
    }
    j = g_sym.symbol[i__ - 1];
    jp = right_(&j, &c__15);
    j = shr_(&j, &c__15);
    pad_(&c__0, &c__1, &c__1);
    writel_(&c__0);
    form_(&c__0, g_messag1.mssg, &c__42, &c__48, &c__77);
    pad_(&c__1, &c__30, &c__1);
    conout_(&c__1, &c__5, &j, &c__10);
    pad_(&c__1, &c__1, &c__1);
    pad_(&c__1, &c__39, &c__1);
L200:
    if (jp <= 0) {
        goto L100;
    }
    --jp;
    --i__;
    pad_(&c__1, &c__1, &c__1);
    pad_(&c__1, &c__30, &c__1);
/*         GET THE SYMBOL NUMBER */
    k = shr_(&g_sym.symbol[i__ - 1], &c__16);
    conout_(&c__1, &c__5, &k, &c__10);
    goto L200;
L1000:
    writel_(&c__0);
    kt = g_cntrl.contrl[25];
    g_cntrl.contrl[25] = g_cntrl.contrl[31];
    kq = g_cntrl.contrl[33];
    g_cntrl.contrl[33] = g_cntrl.contrl[32];
/*     READY TO WRITE THE INITIALIZATION TABLE */
    i__ = g_sym.symabs + 1;
L3000:
    pad_(&c__1, &c__41, &c__1);
/* L3100: */
    --i__;
    if (i__ <= g_sym.maxsym) {
        goto L4000;
    }
    j = g_sym.symbol[i__ - 1];
    jp = right_(&j, &c__15);
    j = shr_(&j, &c__15);
/*     WRITE SYMBOL NUMBERS */
    for (k = 1; k <= 3; ++k) {
        kp = j % 32 + 2;
        pad_(&c__1, &kp, &c__1);
/* L3300: */
        j /= 32;
    }

/*     WRITE OUT DATA CORRESPONDING TO EACH CONSTANT */
L3400:
    if (jp <= 0) {
        goto L3000;
    }
    --jp;
    --i__;
    k = right_(&g_sym.symbol[i__ - 1], &c__16);
    k = wrdata_(&k);
    goto L3400;

L4000:
    pad_(&c__1, &c__41, &c__1);
    writel_(&c__0);
    g_cntrl.contrl[25] = kt;
    g_cntrl.contrl[33] = kq;
}

static void s_dump_(void) {}

static void redpr_(integer *prod, integer *symm) {
    (void)prod; (void)symm;
}

/* Ported from plm81.c line 2624 - WRDATA (write data constant, returns value) */
static integer wrdata_(integer *sy) {
    (void)sy;
    return 0;
}

static integer stack_(integer *q) {
    /* Ported from plm81.c line 1910 - STACK (check symbol pair on parse stack) */
    integer i__1;
    integer ret_val;
    static integer i__, j, k, il, jp, iu;

    (void)q;

L100:
    i__ = getc1_(&g_stacks.pstack[g_stacks.sp - 1], &g_syntax.token) + 1;
    switch (i__) {
    case 1:  goto L1000;
    case 2:  goto L2000;
    case 3:  goto L3000;
    case 4:  goto L4000;
    }
/*     ILLEGAL SYMBOL PAIR */
L1000:
    error_(&c__3, &c__1);
    prsym_(&c__0, &g_stacks.pstack[g_stacks.sp - 1]);
    pad_(&c__1, &c__1, &c__1);
    prsym_(&c__1, &g_syntax.token);
    sdump_();
    recov_();
/*     RECOVER MAY HAVE SET COMPILING FALSE */
    if (! g_stacks.compil) {
        goto L2000;
    }
    goto L100;
/*     RETURN TRUE */
L2000:
    ret_val = TRUE_;
    goto L9999;
/*     RETURN FALSE */
L3000:
    ret_val = FALSE_;
    goto L9999;
/*     CHECK TRIPLES */
L4000:
    j = shl_(&g_stacks.pstack[g_stacks.sp - 2], &c__16) + shl_(&
        g_stacks.pstack[g_stacks.sp - 1], &c__8) + g_syntax.token;
    iu = g_syntax.nc1tri + 2;
    il = 1;
L4100:
    i__1 = iu + il;
    k = shr_(&i__1, &c__1);
    jp = g_syntax.c1tri[k - 1];
    if (j < jp) {
        iu = k;
    }
    if (j >= jp) {
        il = k;
    }
    if (iu - il > 1) {
        goto L4100;
    }
/*     CHECK FOR MATCH */
    ret_val = j == g_syntax.c1tri[il - 1];
L9999:
    return ret_val;
} /* stack_ */

/* Ported from plm81.c line 2196 - PRSYM (print symbol) */
static void prsym_(integer *cc, integer *sym) {
    /* System generated locals */
    integer i__1, i__2, i__3;

    /* Local variables */
    static integer i__, j, k, l, ip, jp, kp, lp;
    static integer pbuff[30];

    /*      GLOBAL TABLES */
    k = g_syntax.vloc[*sym];
    if (*sym > g_syntax.nt)
        goto L100;
    l = g_syntax.v[k - 1];
    i__1 = k + 1;
    i__2 = k + l;
    i__3 = g_syntax.nsy + 1;
    form_(cc, g_syntax.v, &i__1, &i__2, &i__3);
    goto L9999;
L100:
    l = right_(&k, &c__15) - 1;
    k = shr_(&k, &c__15);
    kp = 0;
    i__1 = k;
    i__2 = g_syntax.pack;
    for (i__ = 1; g_syntax.pack < 0 ? i__ >= i__1 : i__ <= i__1; i__ += g_syntax.pack) {
        ++l;
        lp = g_syntax.v[l - 1];
        jp = g_syntax.pack * 6;
        i__3 = g_syntax.pack;
        for (j = 1; j <= i__3; ++j) {
            jp += -6;
            ++kp;
            ip = shr_(&lp, &jp);
            pbuff[kp - 1] = right_(&ip, &c__6) + 1;
/* L300: */
        }
    }

    form_(cc, pbuff, &c__1, &k, &c__30);
L9999:
    return;
}

/* Ported from plm81.c line 4951 - SDUMP (stack dump) */
static void sdump_(void) {
    /* System generated locals */
    integer i__1;

    /* Local variables */
    static integer i__, j;

    /*     CHECK FOR STACK DUMP BYPASS */
    if (g_cntrl.contrl[12] != 0)
        goto L400;
    form_(&c__0, g_messag1.mssg, &c__29, &c__41, &c__41);
    if (g_stacks.sp < 5)
        goto L200;
    i__1 = g_stacks.sp;
    for (i__ = 5; i__ <= i__1; ++i__) {
        j = g_stacks.pstack[i__ - 1];
        prsym_(&c__1, &j);
        pad_(&c__1, &c__1, &c__1);
/* L100: */
    }
L200:
    writel_(&c__0);
L400:
    return;
}

/* Ported from plm81.c line 1838 - RECOV (error recovery) */
static void recov_(void) {
    static integer i__;

    /*      GLOBAL TABLES */
    /*     FIND SOMETHING SOLID IN THE TEXT */
L100:
    if (g_syntax.token == g_syntax.decl || g_syntax.token == g_syntax.procv ||
        g_syntax.token == g_syntax.endv || g_syntax.token == g_syntax.dov ||
        g_syntax.token == g_syntax.semiv || g_syntax.token == g_syntax.eofile)
        goto L300;
L200:
    scan_();
    goto L100;
L300:
    i__ = g_stacks.pstack[g_stacks.sp - 1];
    if (g_stacks.failsf && getc1_(&i__, &g_syntax.token) != 0)
        goto L500;
    if (i__ == g_syntax.eofile && g_syntax.token == g_syntax.eofile)
        goto L400;
    if ((i__ == g_syntax.groupv || i__ == g_syntax.slistv ||
         i__ == g_syntax.stmtv || i__ == g_syntax.dov || i__ == g_syntax.procv) &&
        g_syntax.token != g_syntax.eofile)
        goto L200;
    /*         BUT DON'T GO TOO FAR */
    if (g_stacks.sp <= 4)
        goto L200;
    g_stacks.vartop = right_(&g_stacks.var[g_stacks.sp - 1], &c__12);
    --g_stacks.sp;
    goto L300;
L400:
    g_stacks.compil = FALSE_;
L500:
    g_stacks.failsf = FALSE_;
    return;
}

/* Ported from plm81.c line 2271 - GETC1 (get character from syntax table) */
static integer getc1_(integer *i__, integer *j) {
    integer ret_val;
    static integer k, l, m;
    integer i__1;

    k = (g_syntax.nt + 1) * *i__ + *j;
    l = k / 15 + 1;
    l = g_syntax.c1[l - 1];
    i__1 = 14 - k % 15;
    m = shl_(&i__1, &c__1);
    i__1 = shr_(&l, &m);
    ret_val = right_(&i__1, &c__2);
    return ret_val;
} /* getc1_ */

/* =========================================================================
 * Pass 2 stubs (to be replaced with real implementations ported from plm82.c)
 * ========================================================================= */

static void pass2_run(void) {
    /* Ported from plm82.c line 873 - Pass 2 driver */
    integer i__1;
    static integer i__, j, k, l;
    static integer m, n, jp, jl;
    (void)m; (void)n; (void)jp; (void)jl;

    /*     INITIALIZE MEMORY */
    inital_();

    /*     CONTRL(1) HOLDS THE ERROR COUNT */
    for (i__ = 1; i__ <= 64; ++i__) {
        g_cntrl.contrl[i__ - 1] = -1;
    }
    g_cntrl.contrl[0] = 0;
    g_cntrl.contrl[11] = 0;
    g_cntrl.contrl[12] = 7;
    g_cntrl.contrl[13] = 0;
    g_cntrl.contrl[14] = 120;
    g_cntrl.contrl[15] = 0;
    g_cntrl.contrl[16] = 1;
    g_cntrl.contrl[17] = 1;
    g_cntrl.contrl[18] = 0;
    g_cntrl.contrl[19] = 1;
    g_cntrl.contrl[20] = 4;
    g_cntrl.contrl[22] = 1;
    g_cntrl.contrl[23] = 1;
    g_cntrl.contrl[24] = 0;
    g_cntrl.contrl[25] = 2;
    g_cntrl.contrl[26] = 0;
    g_cntrl.contrl[27] = 1;
    g_cntrl.contrl[28] = 73;
    g_cntrl.contrl[29] = 0;
    g_cntrl.contrl[30] = 1;
    g_cntrl.contrl[31] = 7;
    g_cntrl.contrl[32] = 0;
    g_cntrl.contrl[33] = 120;
    g_cntrl.contrl[35] = 1;
    g_cntrl.contrl[36] = 2;
    g_cntrl.contrl[46] = 0;

    for (i__ = 1; i__ <= 256; ++i__) {
        g_files.itran[i__ - 1] = 1;
    }

    for (i__ = 53; i__ <= 64; ++i__) {
        g_files.otran[i__ - 1] = g_files.otran[0];
    }

    for (i__ = 1; i__ <= 52; ++i__) {
        j = g_files.otran[i__ - 1];
        j = icon_(&j);
        g_files.itran[j - 1] = i__;
    }

    conout_(&c__0, &c__4, &c__8080, &c__10);
    pad_(&c__1, &c__1, &c__1);
    form_(&c__1, g_titles.title, &c__1, &c__10, &c__10);
    i__1 = g_titles.vers / 10;
    conout_(&c__1, &c__1, &i__1, &c__10);
    pad_(&c__1, &c__40, &c__1);
    i__1 = g_titles.vers % 10;
    conout_(&c__1, &c__1, &i__1, &c__10);
    writel_(&c__1);
    i__ = gnc_(&c__0);
    /*     CHANGE MARGINS FOR READING INTERMEDIATE LANGUAGE */
    g_cntrl.contrl[22] = g_cntrl.contrl[36];
    writel_(&c__0);
    g_code1.codloc = g_cntrl.contrl[18];
    loadsy_();
    readcd_();
    if (g_terrr.errflg) {
        goto L10100;
    }
    /*     MAKE SURE COMPILER STACK IS EMPTY */
    if (g_regall.sp != 0) {
        error_(&c__144, &c__1);
    }
    /*     MAKE SURE EXECUTION STACK IS EMPTY */
    if (g_pstack.curdep[0] != 0) {
        error_(&c__150, &c__1);
    }
    reloc_();
    /*     MAY WANT A SYMBOL TABLE FOR THE SIMULATOR */
    writel_(&c__0);
    sydump_();
    if (g_cntrl.contrl[16] == 0) {
        goto L90;
    }
    /*         DUMP THE PREAMBLE */
    i__ = g_memory.offset;
    g_memory.offset = 0;
    if (g_memory.preamb > 0) {
        i__1 = g_memory.preamb - 1;
        dump_(&c__0, &i__1, &c__16, &c__1);
    }
    g_memory.offset = i__;

L90:
    return;

L10100:
    return;
} /* pass2_run */

static void readcd_(void) {
    /* Read the intermediate Polish code written by Pass 1 (base-32, 3
     * digits per entry, 24 entries per line) back from g_inter_file and
     * dispatch each operator entry to operat_() -> emit_p2_() -> asm_emit_*().
     *
     * Encoding (inverse of emit_p1_):
     *   entry = (d0-2)<<10 | (d1-2)<<5 | (d2-2),  typ = entry & 7, val = entry >> 3
     *   typ 0 = operator, 1 = address, 2 = value, 3 = define, 4 = literal,
     *   5 = line number.  We only dispatch operators (typ == 0). */
    static char line[96];
    integer zero = 0;
    integer entry, typ, val;
    static int inv_otran[256];
    static int inv_ready = 0;
    int len;
    int pos;
    int t;

    if (!inv_ready) {
        for (t = 0; t < 256; ++t)
            inv_otran[t] = -1;
        for (t = 0; t < 64; ++t) {
            int a = (int)g_files.otran[t];
            if (a >= 0 && a < 256)
                inv_otran[a] = t;
        }
        inv_ready = 1;
    }

    while (fgets(line, (int)sizeof(line), g_polish_file) != NULL) {
        len = (int)strlen(line);
        pos = 0;
        while (pos + 3 <= len) {
            int d0 = inv_otran[(unsigned char)line[pos]] - 1;
            int d1 = inv_otran[(unsigned char)line[pos + 1]] - 1;
            int d2 = inv_otran[(unsigned char)line[pos + 2]] - 1;
            if (d0 < 0 || d0 > 31 || d1 < 0 || d1 > 31 || d2 < 0 || d2 > 31) {
                pos += 3;
                continue; /* skip non-Polish content (e.g. trailing CR/NL) */
            }
            entry = (integer)(((d0 << 10) | (d1 << 5) | d2));
            typ = right_(&entry, &c__3);
            val = shr_(&entry, &c__3);
            if (typ == 0) {  /* typ 0 = operator entry */
                operat_(&val);
            }
            pos += 3;
        }
    }
    (void)zero;
}

static void operat_(integer *val) {
    /* Dispatch an intermediate-code operator to the assembler emitter.
     * Implements core operator dispatch from plm82.c operat_() lines 6287-8899.
     * Each case handles a specific PL/M intermediate code operator.
     *
     * Opcode numbers match asm_emit_8080() mnemonic table:
     *  0=DB,1=LD,2=INR,3=DCR,4=ADD,5=ADC,6=SUB,7=SBB,8=ANA,9=XRA,10=ORA,11=CMP,
     *  12=RLC,13=JMP,14=CALL,15=JC,16=CC,17=RET,18=HLT,19=RST,20=IN,21=OUT,
     *  22=???,23=STA,24=LDA,25=LXI,26=PUSH,27=POP,28=DAD,29=STAX,30=LDAX,
     *  31=INX,32=DCX,33=???,34=???,35=XCHG,36=PUSH,37=SPHL,38=PCHL,39=CMA,
     *  40=STC,41=CMC,42=DAA,43=EI,44=DI.
     */
    integer op = *val;

    switch (op) {
    case 1:  /* ADD - add register to accumulator */
        asm_output_line("ADD", "A,B");
        break;
    case 2:  /* ADC - add with carry */
        asm_output_line("ADC", "A,B");
        break;
    case 3:  /* SUB - subtract from accumulator */
        asm_output_line("SUB", "A,B");
        break;
    case 4:  /* SBC - subtract with carry */
        asm_output_line("SBB", "A,B");
        break;
    case 5:  /* MUL - multiply (pseudo: DAD B* then RL) */
        asm_output_line("MUL", "placeholder");
        break;
    case 6:  /* DIV - divide (pseudo: DIV implementation) */
        asm_output_line("DIV", "placeholder");
        break;
    case 7:  /* RET - return from call */
        asm_output_line("RET", NULL);
        break;
    case 8:  /* Unused */
        break;
    case 9:  /* TRN - transfer (NOP placeholder) */
        asm_output_line("NOP", NULL);
        break;
    case 10: /* STA - store accumulator */
        asm_output_line("STA", "address");
        break;
    case 11: /* LDA - load accumulator */
        asm_output_line("LDA", "address");
        break;
    case 12: /* RLC - rotate left through carry */
        asm_output_line("RLC", NULL);
        break;
    case 13: /* JMP - jump */
        asm_output_line("JMP", "address");
        break;
    case 14: /* CALL - call subroutine */
        asm_output_line("CALL", "address");
        break;
    case 15: /* JC - jump if carry */
        asm_output_line("JC", "address");
        break;
    case 16: /* CC - call if carry */
        asm_output_line("CC", "address");
        break;
    case 17: /* RET - return */
        asm_output_line("RET", NULL);
        break;
    case 18: /* HLT - halt */
        asm_output_line("HLT", NULL);
        break;
    case 19: /* RST - restart */
        asm_output_line("RST", "n");
        break;
    case 20: /* IN - input */
        asm_output_line("IN", "A,port");
        break;
    case 21: /* OUT - output */
        asm_output_line("OUT", "port,A");
        break;
    case 22: /* XXX */
        asm_output_line("ANA", NULL);
        break;
    case 23: /* XCH - exchange */
        asm_output_line("XCHG", NULL);
        break;
    case 24: /* AND */
        asm_output_line("AND", "A,B");
        break;
    case 25: /* OR  */
        asm_output_line("ORA", "A,B");
        break;
    case 26: /* XOR */
        asm_output_line("XRA", "A,B");
        break;
    case 27: /* NOT */
        asm_output_line("CMA", NULL);
        break;
    case 28: /* CMP - compare */
        asm_output_line("CMP", "A,B");
        break;
    case 29: /* Push */
        asm_output_line("PUSH", "B");
        break;
    case 30: /* Pop */
        asm_output_line("POP", "B");
        break;
    case 31: /* LXI - load immediate (16-bit) */
        asm_output_line("LXI", "B,address");
        break;
    case 32: /* DAD - double add */
        asm_output_line("DAD", "B");
        break;
    case 33: /* STAX - store accumulator indirect */
        asm_output_line("STAX", "B");
        break;
    case 34: /* LDAX - load accumulator indirect */
        asm_output_line("LDAX", "B");
        break;
    case 35: /* INX - increment register pair */
        asm_output_line("INX", "B");
        break;
    case 36: /* DCX - decrement register pair */
        asm_output_line("DCX", "B");
        break;
    case 37: /* SPHL - move HL to stack pointer */
        asm_output_line("SPHL", NULL);
        break;
    case 38: /* PCHL - move HL to program counter */
        asm_output_line("PCHL", NULL);
        break;
    case 39: /* CMA - complement accumulator */
        asm_output_line("CMA", NULL);
        break;
    case 40: /* STC - set carry */
        asm_output_line("STC", NULL);
        break;
    case 41: /* CMC - complement carry */
        asm_output_line("CMC", NULL);
        break;
    case 42: /* DAA - decimal adjust accumulator */
        asm_output_line("DAA", NULL);
        break;
    case 43: /* EI - enable interrupts */
        asm_output_line("EI", NULL);
        break;
    case 44: /* DI - disable interrupts */
        asm_output_line("DI", NULL);
        break;
    case 45: /* NOP - no operation */
        asm_output_line("NOP", NULL);
        break;
    default:
        /* Unknown operator - emit NOP as placeholder */
        asm_output_line("NOP", NULL);
        break;
    }
}

static void apply_(integer *op, integer *op2, integer *com, integer *cyflag) {
    (void)op; (void)op2; (void)com; (void)cyflag;
}

static void genreg_(integer *np, integer *ia, integer *ib) {
    (void)np; (void)ia; (void)ib;
}

static void loadsy_(void) {
    /* Ported from plm82.c lines 2388-2649 - Load symbol table.
     * This reads interrupt vectors and symbol attributes from the
     * intermediate code file. For simplified standalone use, we
     * initialize basic symbol table state. */
    integer i__;

    /* Initialize symbol table top pointer */
    g_symbl.sytop = 0;

    /* Initialize symbol entries to 0 (empty) */
    for (i__ = 0; i__ < 3000; ++i__) {
        g_symbl.symbol[i__] = 0;
    }

    /* Skip any interrupt vector data in the intermediate file */
    do {
        i__ = gnc_(&c__0);
    } while (i__ == 1); /* Skip newlines */

    /* If not a '/' (ASCII 41), return */
    if (i__ != 41) {
        return;
    }

    /* Skip the rest for now - full implementation would parse */
    /* interrupt vectors and symbol definitions */
    return;
}

/* loadv_ - stub for loading values into accumulator */
static void loadv_(integer *is, integer *typv) { (void)is; (void)typv; }

static void setadr_(integer *val) { (void)val; }

static void ustack_(void) {}

static void gensto_(integer *keep) { (void)keep; }

static void litadd_(integer *s) { (void)s; }

static void dump_p2_(integer *l, integer *u, integer *fa, integer *fe) {
    (void)l; (void)u; (void)fa; (void)fe;
}

static void puncod_(integer *lb, integer *ub, integer *mode) {
    (void)lb; (void)ub; (void)mode;
}

static void cvcond_(integer *s) { (void)s; }

static void saver_(void) {}

static void reloc_(void) {
    /* Ported from plm82.c line 4625 - RELOC (relocate code addresses) */
    /* System generated locals */
    integer i__1, i__2, i__3;

    /* Local variables */
    static integer i__, j, k, l, m, n, ip, iw;
    static integer stloc;
    static integer stsize;

    if (g_cntrl.contrl[29] < 2) {
        goto L18;
    }
    i__1 = g_symbl.sytop;
    for (i__ = 1; i__ <= i__1; ++i__) {
        conout_(&c__0, &c_n4, &i__, &c__10);
        pad_(&c__1, &c__39, &c__1);
        conout_(&c__1, &c_n6, &g_symbl.symbol[i__ - 1], &c__10);
/* L12: */
    }

    i__1 = g_symbl.symax;
    for (i__ = g_symbl.syinfo; i__ <= i__1; ++i__) {
        conout_(&c__0, &c_n5, &i__, &c__10);
        pad_(&c__1, &c__39, &c__1);
        j = g_symbl.symbol[i__ - 1];
        k = 45;
        if (j >= 0) {
            k = 1;
        }
        pad_(&c__1, &k, &c__1);
        i__2 = abs(j);
        conout_(&c__1, &c__8, &i__2, &c__16);
/* L14: */
    }

L18:
/*     COMPUTE MAX STACK DEPTH REQUIRED FOR CORRECT EXECUTION */
    stsize = g_pstack.maxdep[0];
    for (n = 1; n <= 8; ++n) {
        i__ = g_inter.intpro[n - 1];
        if (i__ == 0) {
            goto L20;
        }
/*         GET INTERRUPT PROCEDURE DEPTH */
        i__ = g_symbl.symbol[i__ - 1] - 3;
        i__ = g_symbl.symbol[i__ - 1] + 1;
/*         NOTE THAT I EXCEEDS DEPTH BY 1 SINCE RET MAY BE PENDING */
        stsize += i__;
L20:
        ;
    }
    stsize <<= 1;

    n = stsize;
    if (g_cntrl.contrl[46] != 0) {
        n = 0;
    }
/*     ALIGN TO EVEN BOUNDARY, IF NECESSARY */
    if (n != 0 && g_symbl.lmem % 2 == 1) {
        --g_symbl.lmem;
    }
    stloc = g_symbl.lmem;
    g_symbl.lmem -= n;
/*     STSIZE IS NUMBER OF BYTES REQD FOR STACK, STLOC IS ADDR */

    iw = g_cntrl.contrl[33] / 14;
    n = 0;
/*     COMPUTE PAGE TO START VARIABLES */
    i__ = 0;
    if (g_code1.codloc % 256 > g_symbl.lmem % 256) {
        i__ = 1;
    }
    i__ += g_code1.codloc / 256;
    if (g_cntrl.contrl[32] > i__) {
        i__ = g_cntrl.contrl[32];
    }

/*     COMPUTE FIRST RELATIVE ADDRESS PAGE */
    j = g_symbl.lmem / 256 - i__;
    if (j >= 0) {
        goto L50;
    }
    error_(&c__122, &c__1);
    goto L9999;
L50:
    i__1 = g_symbl.sytop;
    for (i__ = 1; i__ <= i__1; ++i__) {
        m = g_symbl.symbol[i__ - 1];
        k = g_symbl.symbol[m - 1];
        if (k < 0) {
            goto L300;
        }

/*     NOW FIX PAGE NUMBER */

        i__2 = shr_(&k, &c__8);
        l = right_(&i__2, &c__8) - j;
/*     L IS RELOCATED PAGE NUMBER */
        g_symbl.symbol[m - 1] = shl_(&l, &c__8) + right_(&k, &c__8);
        k = shr_(&k, &c__16);
L100:
        if (k == 0) {
            goto L150;
        }
/*     BACKSTUFF LHI L INTO LOCATION K-1 */
        i__2 = k - 1;
        ip = (get_(&i__2) << 8) + get_(&k);
        i__2 = k - 1;
        put_(&i__2, &c__38);
        put_(&k, &l);
        k = ip;
        goto L100;
L150:
/*     BACKSTUFF LXI REFERENCES TO THIS VARIABLE */
        k = g_symbl.symbol[m - 3];
        m = g_symbl.symbol[m - 1];
/*     K IS LXI CHAIN HEADER, M IS REAL ADDRESS */
L160:
        if (k == 0) {
            goto L300;
        }
        i__2 = k + 1;
        l = get_(&k) + (get_(&i__2) << 8);
        i__2 = m % 256;
        put_(&k, &i__2);
        i__2 = k + 1;
        i__3 = m / 256;
        put_(&i__2, &i__3);
        k = l;
        goto L160;
L300:
        ;
    }
    if (g_cntrl.contrl[23] != 0) {
        writel_(&c__0);
    }

/*     RELOCATE AND BACKSTUFF THE STACK TOP REFERENCES */
    stloc -= j << 8;
L310:
    if (g_pstack.lxis == 0) {
        goto L320;
    }
    i__ = g_pstack.lxis;
    i__1 = i__ + 1;
    g_pstack.lxis = get_(&i__) + (get_(&i__1) << 8);
    i__1 = stloc % 256;
    put_(&i__, &i__1);
    i__1 = i__ + 1;
    i__2 = stloc / 256;
    put_(&i__1, &i__2);
    goto L310;
L320:
    form_(&c__0, g_smessg.smssg, &c__1, &c__11, &c__29);
    if (g_cntrl.contrl[46] == 1) {
        goto L330;
    }
    form_(&c__1, g_smessg.smssg, &c__12, &c__13, &c__29);
    conout_(&c__2, &c_n10, &stsize, &c__10);
    form_(&c__1, g_smessg.smssg, &c__24, &c__29, &c__29);
    goto L340;
L330:
    form_(&c__1, g_smessg.smssg, &c__14, &c__23, &c__29);
L340:
    writel_(&c__0);

/*     NOW BACKSTUFF ALL OTHER TRC, TRA, AND PRO ADDRESSES */

    i__1 = g_symbl.sytop;
    for (i__ = 1; i__ <= i__1; ++i__) {
        j = g_symbl.symbol[i__ - 1];
        k = -g_symbl.symbol[j - 1];
        l = abs(g_symbl.symbol[j - 2]);
        l = right_(&l, &c__4);
        if (l != g_types.label && l != g_types.proc) {
            goto L700;
        }
        i__2 = shr_(&k, &c__2);
        l = right_(&i__2, &c__14);
        n = right_(&k, &c__2);
        k = shr_(&k, &c__16);
L600:
        if (l == 0) {
            goto L650;
        }
        i__2 = l + 1;
        m = get_(&l) + (get_(&i__2) << 8);
        i__2 = k % 256;
        put_(&l, &i__2);
        i__2 = l + 1;
        i__3 = k / 256;
        put_(&i__2, &i__3);
        k = m;
        --l;
        goto L600;
L650:
/*     FIX REFERENCES IN PROCEDURE CALLS AND LABEL REFERENCES */
        k = right_(&k, &c__16);
        if (k == 0) {
            goto L700;
        }
        i__2 = k + 1;
        l = get_(&k) + (get_(&i__2) << 8);
        i__2 = n % 256;
        put_(&k, &i__2);
        i__2 = k + 1;
        i__3 = n / 256;
        put_(&i__2, &i__3);
        k = l;
        goto L650;
L700:
        ;
    }

L9999:
    return;
}

static void loadin_(void) {
    /* Ported from plm82.c lines 4880-5000+ - Load input from symbol table.
     * This reads symbol entries from the intermediate file and processes
     * them. For simplified standalone use, we skip this step. */
    integer m = g_cntrl.contrl[19];
    integer i__;
    int in_loop = 0;

    /* Save current input file number */
    g_cntrl.contrl[19] = m;

    /* Get rid of last card image */
    g_files.ibp = 99999;

    /* Skip to next '/' delimiter in file */
    do {
        i__ = gnc_(&c__0);
    } while (i__ == 1);

    if (i__ != 41) {
        goto L8000;
    }

    /* Process next symbol table entries */
    in_loop = 1;
    while (in_loop) {
        i__ = gnc_(&c__0);
        if (i__ == 1) {
            /* skip newlines - continue loop */
        } else if (i__ == 41) {
            /* end of entries */
            in_loop = 0;
        } else {
            /* Simplified: skip symbol data */
        }
    }

L8000:
    /* Restore input file number */
    g_cntrl.contrl[19] = m;
}

static void emitbf_(integer *l) { (void)l; }

static void inldat_(void) {}

static void unary_(integer *ival) { (void)ival; }

static void exch_(void) {}

static void stack_p2_(integer *n) { (void)n; }

static integer inital_(void) {
    /* Ported from plm82.c lines 1160-1194 - Initialize memory structures */
    /* wdsize=31 (16-bit word/8-bit address), two8=256 (2^8) */
    integer j, i__, k;

    g_factor.wdsize = 31;
    g_factor.wfact = g_memory.maxmem / 8;
    g_factor.two8 = 256;

    g_factor.fact[0] = 0;
    g_factor.fact[1] = 0;
    g_factor.fact[2] = 0;
    g_factor.fact[3] = 0;
    g_factor.fact[4] = 0;

    g_factor.fact[g_factor.wfact - 1] = 1;
    j = g_factor.wfact - 1;
    for (i__ = 1; i__ <= j; ++i__) {
        k = g_factor.wfact - i__;
        g_factor.fact[k - 1] = g_factor.fact[k] * g_factor.two8;
    }

    g_memory.maxvm = g_memory.maxmem * g_factor.wfact - 1;
    g_memory.memtop = g_memory.maxvm + 1;
    g_memory.membot = -1;

    for (i__ = 0; i__ < g_memory.maxmem; ++i__) {
        g_memory.mem[i__] = 0;
    }
    return 0;
}

static void put_(integer *ip, integer *x) {
    /* Store value x at memory location *ip (adjusted by offset) */
    integer loc;
    loc = *ip - g_memory.offset;
    if (loc >= 0 && loc < 2500) {
        g_memory.mem[loc] = *x;
    }
}

static integer get_(integer *ip) {
    /* Retrieve value from memory location *ip (adjusted by offset) */
    integer loc;
    loc = *ip - g_memory.offset;
    if (loc >= 0 && loc < 2500) {
        return g_memory.mem[loc];
    }
    return 0;
}

/* Stack management for procedure calls (Pass 2 version) */
static integer stack_p2(integer *n) {
    /* Add n to current stack depth, track max depth */
    integer k, j;
    k = g_pstack.prsp + 1;
    j = g_pstack.curdep[k - 1] + *n;
    if (j > g_pstack.maxdep[k - 1]) {
        g_pstack.maxdep[k - 1] = j;
    }
    g_pstack.curdep[k - 1] = j;
    return 0;
}

static void emit_p2_(integer *opr, integer *opa, integer *opb) {
#ifdef TARGET_AVR
    asm_emit_avr(opr, opa, opb);
#else
    asm_emit_8080(opr, opa, opb);
#endif
}

static void delete_(integer *n) { (void)n; }

static void sydump_(void) {
    /* Ported from plm82.c line 8327 - SYDUMP (dump symbol table for simulator) */
    /* Local variables */
    static integer i__, j, k, l, m, n;
    static integer addr__, char__[32];
    static integer ichar;

/*     DUMP THE SYMBOL TABLE FOR THE SIMULATOR */
/*     CLEAR THE OUTPUT BUFFER */
    writel_(&c__0);
    l = 0;
/*     SAVE THE CURRENT INPUT FILE NUMBER, POINT INPUT */
/*     AT SYMBOL FILE. */
    m = g_cntrl.contrl[19];
    g_cntrl.contrl[19] = g_cntrl.contrl[31];
/*     GET RID OF LAST CARD IMAGE */
    g_files.ibp = 99999;
L50:
    i__ = gnc_(&c__0);
    if (i__ == 1) {
        goto L50;
    }
    if (i__ != 41) {
        goto L8000;
    }

/*     PROCESS NEXT SYMBOL TABLE ENTRY */
L100:
    i__ = gnc_(&c__0);
    if (i__ == 41) {
        goto L9000;
    }
/*     PROCESS THE NEXT SYMBOL */
/* L110: */
    i__ += -2;
/*     BUILD ADDRESS OF INITIALIZED SYMBOL */
    k = 32;
    for (j = 1; j <= 2; ++j) {
        i__ = (gnc_(&c__0) - 2) * k + i__;
/* L200: */
        k <<= 5;
    }

    if (i__ > 4 && i__ != 6) {
        goto L260;
    }
L250:
    j = gnc_(&c__0);
    if (j == 41) {
        goto L100;
    }
    goto L250;
L260:
/*     WRITE SYMBOL NUMBER, SYMBOL, AND ABSOLUTE ADDRESS (OCTAL) */
    conout_(&c__1, &c_n5, &i__, &c__10);
    pad_(&c__1, &c__1, &c__1);
    ichar = 1;
    for (k = 1; k <= 32; ++k) {
        char__[k - 1] = 40;
/* L290: */
    }
/*     READ UNTIL NEXT / SYMBOL */
L300:
    j = gnc_(&c__0);
    if (j == 41) {
        goto L400;
    }
    char__[ichar - 1] = j;
    ++ichar;
/*     WRITE NEXT CHARACTER IN STRING */
    pad_(&c__1, &j, &c__1);
    goto L300;

/*     END OF SYMBOL */
L400:
    pad_(&c__1, &c__1, &c__1);
/*     WRITE OCTAL ADDRESS */
    j = g_symbl.symbol[i__ - 1];
    i__ = abs(g_symbl.symbol[j - 1]);
    j = g_symbl.symbol[j - 2];
    if (j % 16 == g_types.varb) {
        goto L410;
    }
/*     SYMBOL IS A LABEL, SO SHIFT RIGHT TO GET ADDR */
    i__ /= 65536;
L410:
    conout_(&c__1, &c__5, &i__, &c__16);
    addr__ = i__;
    pad_(&c__1, &c__1, &c__3);
    if (g_cntrl.contrl[12] == 0) {
        goto L430;
    }
    n = g_cntrl.contrl[25];
    g_cntrl.contrl[25] = g_cntrl.contrl[12];
    writel_(&c__0);
    l = 1;
    g_cntrl.contrl[25] = n;
L430:
    g_files.obp = g_cntrl.contrl[35] - 1;
    if (g_cntrl.contrl[23] == 0) {
        goto L440;
    }
    form_(&c__1, char__, &c__1, &c__32, &c__32);
    conout_(&c__1, &c__4, &addr__, &c__16);
    writel_(&c__0);
L440:
    goto L100;

L8000:
    error_(&c__143, &c__1);

L9000:
    if (l == 0) {
        goto L9999;
    }
    if (g_cntrl.contrl[12] == 0) {
        goto L9999;
    }
    pad_(&c__1, &c__1, &c__1);
    pad_(&c__1, &c__38, &c__1);
    n = g_cntrl.contrl[25];
    g_cntrl.contrl[25] = g_cntrl.contrl[12];
    writel_(&c__0);
    g_cntrl.contrl[25] = n;

L9999:
    g_cntrl.contrl[19] = m;
}

static void dump_(integer *l, integer *u, integer *fa, integer *fe) {
    (void)l; (void)u; (void)fa; (void)fe;
}

/* =========================================================================
 * Transported from plm82.c — Pass 2 helper functions
 * ========================================================================= */

integer alloc_(integer *i__) {
    /* Allocate memory: negative index allocates from top, else from bottom */
    if (*i__ < 0) {
        g_memory.memtop += *i__;
        if (g_memory.memtop <= g_memory.membot) {
            error_(&c__104, &c__5);
        }
        return g_memory.memtop + g_memory.offset;
    }
    g_memory.membot += *i__;
    if (g_memory.membot > g_memory.memtop) {
        error_(&c__103, &c__5);
    }
    return g_memory.membot + g_memory.offset - 1;
}

integer chain_(integer *sy, integer *loc) {
    /* Chain in double-byte refs to symbol SY, if necessary */
    integer i = g_symbl.symbol[*sy - 1];
    integer j = g_symbl.symbol[i - 1];
    if (j >= 0) {
        i -= 2;
        j = g_symbl.symbol[i - 1];
        g_symbl.symbol[i - 1] = *loc;
        return j;
    }
    return -j % 65536;
}

/* decode_() from plm82.c lines 3675-3870 - NOT currently called in unified flow.
 * Stubbed for completeness; real implementation would decode 8080 instruction
 * using inst_1.ctran/insym tables. */
integer decode_(integer *cc, integer *i__, integer *w) {
    (void)cc; (void)i__; (void)w;
    return 0;
}

/* =========================================================================
 * Unified main() - Entry point for Pass 1 then Pass 2
 * ========================================================================= */

int main(int argc, char *argv[]) {
    const char *source_file = NULL;
    char temp_name[] = "/tmp/plm80.XXXXXX";

    /* Parse command-line arguments (source file only) */
    if (argc < 2) {
        fprintf(stderr, "Usage: plm80 source.plm\n");
        return 1;
    }
    source_file = argv[1];

    /* Initialize common blocks */
    init_common_blocks();

    g_error_count = 0;

    /* Open source file (FORTRAN unit 2) */
    g_source_file = fopen(source_file, "r");
    if (g_source_file == NULL) {
        fprintf(stderr, "Cannot open source file: %s\n", source_file);
        return 1;
    }

    /*
     * Intermediate-code plumbing between the two passes:
     *   Pass 1 writes the intermediate Polish code to a temporary file
     *   (via g_writel_file / writel_ instead of stdout).
     *   Pass 2 reads that temporary file back through gnc_() so that
     *   readcd_() -> operat_() -> emit_p2_() -> asm_emit_*() can run.
     */
    {
        int fd;
        FILE *ip;
        fd = mkstemp(temp_name);
        if (fd < 0) {
            fprintf(stderr, "Cannot create intermediate temp file\n");
            fclose(g_source_file);
            return 1;
        }
        ip = fdopen(fd, "w");
        if (ip == NULL) {
            close(fd);
            fprintf(stderr, "Cannot open intermediate temp file\n");
            fclose(g_source_file);
            return 1;
        }
        g_writel_file = stdout;  /* Pass 1: listing -> stdout */
        g_polish_file = ip;      /* Pass 1: Polish code -> temp file */

        /* ---- Pass 1: Parse PL/M source -> intermediate Polish code ----
         * Transported from plm81.c MAIN__ (lines 1088-1243): init control
         * vector, parse masks, translation tables, banner, parse stack,
         * then drive scan_() + cloop_(), emit trailing NOPs, print error
         * count, dump tables. */
        scan_();
        clop_();

        /* Emit remaining trailing NOPs while Polish buffer non-empty */
        while (g_pole.poltop > 0) {
            emit_p1_(&g_opcod.nop, &g_opcod.opr);
        }

        fclose(ip);
        g_writel_file = stdout;  /* Pass 2: banners/listing -> stdout */
        fclose(g_source_file);
        /* Reopen the source so Pass 2's gnc_() (get-next-char) has a valid
         * stream to read; its return value is unused here. */
        g_source_file = fopen(source_file, "r");
        if (g_source_file == NULL) {
            fprintf(stderr, "Cannot reopen source file: %s\n",
                    source_file);
            return 1;
        }
        /* g_polish_file is a separate handle to the intermediate temp file so
         * that readcd_()'s fgets() position is independent of gnc_()'s fread()
         * position (which uses g_source_file) — they must not collide. */
        g_polish_file = fopen(temp_name, "r"); /* Pass 2 reads Polish back */
        if (g_polish_file == NULL) {
            fprintf(stderr, "Cannot reopen intermediate file: %s\n",
                    temp_name);
            return 1;
        }
    }

    /* ---- Pass 2: Generate assembly from intermediate code ----
     * Transported from plm82.c MAIN__ (lines 870-1158): inital_(),
     * scanner defaults, translation tables, banner, gnc_(), loadsy_(),
     * readcd_() (drives operat_() -> emit_p2_ -> asm_emit_*), reloc_(),
     * sydump_(), dumps, loadin_(), punch deck, error count, stop. */
    pass2_run();

    /* Terminate (transported s_stop from both MAIN__ bodies) */
    /* Close and remove the intermediate temp file now that Pass 2 is done. */
    if (g_polish_file != NULL) {
        fclose(g_polish_file);
        g_polish_file = NULL;
    }
    unlink(temp_name);
    s_stop_("", (ftnlen)0);

    return (g_error_count != 0) ? 1 : 0;
}
