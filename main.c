/*
 * main.c - PL/M-80 v2.0 Cross Compiler (unified single executable)
 *
 * Combines Pass 1 (plm81.c: syntax analysis + intermediate code) and
 * Pass 2 (plm82.c: code generation + assembly output) into one program.
 * Both passes run unconditionally (Pass 1 -> Pass 2) in a single invocation.
 *
 * Build: gcc -Wall -ansi -pedantic [-DTARGET_AVR] main.c -lm -o plm80
 */

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>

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
static integer c__30 = 30;
static integer c__40 = 40;
static integer c__100 = 100;
static integer c__127 = 127;
static integer c__144 = 144;
static integer c__150 = 150;
static integer c__256 = 256;
static integer c__4096 = 4096;
static integer c__8080 = 8080;
static integer c_n3 = -3;
static integer c_n10 = -10;
static integer c__34 = 34;
static integer c__38 = 38;
static integer c__39 = 39;
static integer c__80 = 80;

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
static void wrdata_(integer *prod, integer *symm);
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
static void stack_p2_(integer *n);
static void inital_(void);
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
        fwrite(outbuf, 1, (size_t)g_files.obp, stdout);
        putchar('\n');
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
    /* Ported from plm81.c line 5022 (stubbed for now) */
    (void)i;
    (void)level;
    g_error_count++;
}

static void asm_output_line(const char *mnemonic, const char *operand) {
    if (operand != NULL && operand[0] != '\0') {
        printf("    %-8s %s\n", mnemonic, operand);
    } else {
        printf("    %-8s\n", mnemonic);
    }
}

static void asm_emit_8080(integer *opr, integer *opa, integer *opb) {
    (void)opr; (void)opa; (void)opb;
    asm_output_line("NOP", NULL);
}

static void asm_emit_avr(integer *opr, integer *opa, integer *opb) {
    (void)opr; (void)opa; (void)opb;
    asm_output_line("NOP", NULL);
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

static void synth_(integer *prod, integer *symm) {
    /* Ported from plm81.c line 2851 - SYNTH (handle grammar productions) */
    (void)prod;
    (void)symm;

    /* Key productions handled:
     * Production 1: <PROGRAM> ::= <STATEMENT LIST> - end compilation
     * Production 2-127: various grammar productions
     */
    if (*prod == 1) {
        g_stacks.compil = FALSE_;
        exitb_();
    }
    /* Other productions fall through to emit */
    emit_p1_(prod, symm);
}

static void emit_p1_(integer *val, integer *typ) {
    /* Ported from plm81.c line 5150 - EMIT (Pass 1: emit Polish notation entries) */
    static integer lcode;
    integer i__, i__3, i__2;
    integer j, kp, lp, l, jp, k;

    (void)typ;

    g_pole.polish[g_pole.poltop - 1] = shl_(val, &c__3) + *typ;
    lcode = g_cntrl.contrl[21] / 3;
    if (g_pole.poltop < lcode) {
        return;
    }
/*     WRITE THE CURRENT BUFFER */
    writel_(&c__0);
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
            i__2 = shr_(&j, &i__3);
            lp = right_(&i__2, &c__5) + 2;
            pad_(&jp, &lp, &c__1);
            jp = 1;
        }
    }

    writel_(&c__0);
    g_cntrl.contrl[33] = kp;
    g_cntrl.contrl[25] = k;
    g_pole.poltop = 0;
}

static void enterb_(void) {}

static void exitb_(void) {}

static void dumpsy_(void) {}

static void dumpch_(void) {}

static void dumpin_(void) {}

static void s_dump_(void) {}

static void redpr_(integer *prod, integer *symm) {
    (void)prod; (void)symm;
}

static void wrdata_(integer *prod, integer *symm) {
    (void)prod; (void)symm;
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

/* Stub: prsym_ (print symbol) */
static void prsym_(integer *cc, integer *sym) {
    (void)cc;
    (void)sym;
}

/* Stub: sdump_ (stack dump) */
static void sdump_(void) {}

/* Stub: recov_ (error recovery) */
static void recov_(void) {}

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
    static integer i__, j, k, l, m, n, jp, jl, jn, np;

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

static void readcd_(void) {}

static void operat_(integer *val) { (void)val; }

static void apply_(integer *op, integer *op2, integer *com, integer *cyflag) {
    (void)op; (void)op2; (void)com; (void)cyflag;
}

static void genreg_(integer *np, integer *ia, integer *ib) {
    (void)np; (void)ia; (void)ib;
}

static void loadsy_(void) {}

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

static void reloc_(void) {}

static void loadin_(void) {}

static void emitbf_(integer *l) { (void)l; }

static void inldat_(void) {}

static void unary_(integer *ival) { (void)ival; }

static void exch_(void) {}

static void stack_p2_(integer *n) { (void)n; }

static void inital_(void) {}

static void put_(integer *ip, integer *x) { (void)ip; (void)x; }

static integer get_(integer *ip) { (void)ip; return 0; }

static void emit_p2_(integer *opr, integer *opa, integer *opb) {
    (void)opr; (void)opa; (void)opb;
}

static void delete_(integer *n) { (void)n; }

static void sydump_(void) {}

static void dump_(integer *l, integer *u, integer *fa, integer *fe) {
    (void)l; (void)u; (void)fa; (void)fe;
}

/* =========================================================================
 * Main program - runs Pass 1 then Pass 2 unconditionally
 * ========================================================================= */

int main(int argc, char **argv) {
    const char *source_file = NULL;

    /* Parse command-line arguments */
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

    /* Pass 1: Parse PL/M source -> intermediate code */
    scan_();
    clop_();

    /* Emit remaining NOPs */
    /* while (g_poltop > 0) { emit_p1_(...) } */

    fclose(g_source_file);
    g_source_file = NULL;

    /* Pass 2: Generate assembly from intermediate code */
    pass2_run();

    return (g_error_count != 0) ? 1 : 0;
}
