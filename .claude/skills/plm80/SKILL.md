---
name: plm80
description: Write, read, review and debug PL/M-80 source code (Intel 8080 / CP/M systems language, a small PL/I-style language). Covers syntax, data types, operators and precedence, statements, declarations, procedures, built-in functions and pre-defined variables. Use when the user mentions PL/M, PL/M-80, .PLM files, or asks for code or fixes in that language.
---

# PL/M-80

PL/M-80 is a small block-structured language for i8080 systems, derived mainly from PL/I. This skill summarizes the dialect described in the z80pack CP/M PL/M documentation (http://www.autometer.de/unix4fun/z80pack/doc_cpm_plm.html, archived 2016-06-10). It is a summary, not a complete grammar. When a construct is not listed here, say so and check the target compiler's behavior instead of guessing.

## Rules that cause the most mistakes

1. **Semicolons terminate** every statement. They are not separators as in Pascal.
2. **Only two types:** `BYTE` (8 bits) and `ADDRESS` (16 bits), plus arrays and pointers (`BASED`) of either. All arithmetic is **unsigned**; every number must fit in 16 bits.
3. **Arrays are 0-based.** `DECLARE A(10) BYTE;` gives `A(0)` to `A(9)`. `LAST(A)` = `LENGTH(A)` - 1.
4. **Define before use.** Procedures must be declared before they are called. Procedures **cannot be recursive**.
5. **Booleans:** relational operators return `0FFH` (true) or `00H` (false). `DO WHILE` tests only the **rightmost bit** of the expression, so use explicit comparisons rather than arbitrary values.
6. **Hex constants must start with a digit:** write `0FFH`, not `FFH`.
7. **`=` is both assignment and equality.** In a statement it assigns; inside an expression it compares. Use `:=` for assignment inside an expression.
8. **Write source in upper case.** The documented character set has only upper-case letters; other characters are treated as spaces.
9. **Shifts and rotates** (`ROL ROR SCL SCR SHL SHR`) must not be given a count of 0 and the count must be a `BYTE`.
10. **Multiply and divide always yield `ADDRESS`.** Other arithmetic yields `BYTE` only if both operands are `BYTE`.

## Lexical elements

* **Characters:** `A`-`Z`, `0`-`9`, and the specials `$ = . / ( ) + - ' * , < > : ;` plus space. Anything else counts as a space.
* **Identifiers:** 1 to 31 characters, first character alphabetic, rest alphabetic or numeric. Embedded `$` is ignored, so `LINE$COUNT` and `LINECOUNT` are the same name.
* **Reserved words** (cannot be identifiers): `ADDRESS AND BASED BY BYTE CALL CASE DATA DECLARE DISABLE DO ELSE ENABLE END EOF GO GOTO HALT IF INITIAL INTERRUPT LABEL LITERALLY MINUS MOD NOT OR PLUS PROCEDURE RETURN THEN TO WHILE XOR`.
* **Numbers:** suffix selects the radix: `B` binary, `O` or `Q` octal, `D` decimal, `H` hex. No suffix means decimal. `$` may be embedded (`1111$0000B`).
* **Strings:** in apostrophes; a doubled apostrophe is a literal apostrophe (`'It''s'`). 7-bit ASCII. A 1-character string is a `BYTE` value, a 2-character string is an `ADDRESS` value, longer strings are only useful with the dot operator.
* **Comments:** `/* ... */`.

## Expressions

Arithmetic (unsigned, on `BYTE` or `ADDRESS`):

| Op | Meaning |
|----|---------|
| `+` | addition |
| `-` | subtraction, or unary negation |
| `PLUS` | addition with carry |
| `MINUS` | subtraction with carry |
| `*` | multiplication (result `ADDRESS`) |
| `/` | division (result `ADDRESS`) |
| `MOD` | remainder |

Boolean (bitwise; `BYTE` result if both operands are `BYTE`, otherwise `ADDRESS` with the shorter operand zero-extended): `NOT` (unary), `AND`, `OR`, `XOR`.

Relational (result `0FFH` or `00H`): `<  <=  =  >=  >  <>`.

Dot operator (unary, yields the memory address of its operand):

```
.variable
.constant
.(constant)
.(constant, ...)
```

`.(08H, 'Message', 0DH)` is the address of a nine-element `BYTE` array.

Precedence, highest to lowest (parentheses override):

```
.
*  /  MOD
+  -  PLUS  MINUS
<  <=  =  >=  >  <>
NOT
AND
OR  XOR
```

(The source document writes `=>` in this list; the operator is `>=`.)

Embedded assignment is allowed in expressions: `(variable := expression)`.

## Statements

```
/* comment */

variable = expression;
variable, variable, ... = expression;       /* multiple assignment */

DO;                                          /* grouping */
   statement; ...
END;

DO WHILE expression;                         /* loops while rightmost bit = 1 */
   statement; ...
END;

DO variable = expression1 TO expression2;    /* iterative */
   statement; ...
END;

DO CASE expression;                          /* runs statement number expression, from 0 */
   statement0;
   statement1;
END;

IF expression THEN statement;
IF expression THEN statement; ELSE statement;

GO TO label;                                 /* GO TO and GOTO are synonyms */
GO TO number;                                /* absolute address */
GO TO variable;                              /* absolute address held in variable */

CALL procedure(arg, ...);
RETURN;
RETURN expression;
DISABLE;                                     /* disable interrupts */
ENABLE;                                      /* enable interrupts */
```

`BY` is a reserved word (iterative DO step), but the summary does not document it. Check the target compiler before using `DO I = 0 TO 10 BY 2;`.

## Declarations

```
DECLARE identifier type;                      /* single */
DECLARE (id1, id2, ...) type;                 /* group */
DECLARE identifier (constant) type;           /* array of constant elements */
DECLARE id1 type, id2 type, ...;              /* multiple */
```

Attributes:

* **`INITIAL(v, ...)`**: preset at program load time only (not reset on each procedure call). May supply fewer values than elements.
  `DECLARE A(10) BYTE INITIAL(10,11,12,13,14,15,16,17,18,19);`
* **`DATA(...)`**: read-only storage constant. No type or size is given; `BYTE` is assumed and the size comes from the data. Never modify it.
  `DECLARE GREETINGS DATA ('Hello, world.');`
* **`LITERALLY 'text'`**: macro-style substitution of the text wherever the identifier appears.
  `DECLARE FOREVER LITERALLY 'WHILE TRUE';` then `DO FOREVER;`
  Note that `TRUE` is not a reserved word, so declare it yourself, for example `DECLARE TRUE LITERALLY '0FFH', FALSE LITERALLY '0';`.
* **`BASED`**: location comes from another variable.
  `DECLARE A$PTR ADDRESS, A BASED A$PTR BYTE;` places `A` at the address held in `A$PTR`.
* **`LABEL`**: declares a label. Labels are used as `NAME: statement;`. An undeclared label is implicitly declared where it appears, but because of scope rules an earlier `GO TO` to it may be flagged as an error. Declare labels explicitly when jumping forward.

## Procedures

```
name: PROCEDURE (arg, ...) type;
   statement; ...
END name;
```

* Omit `type` if no value is returned. The name appears at both the start and the `END`.
* Return is implicit after the last statement (no value), or explicit with `RETURN;` / `RETURN expression;`.
* Invoke with `CALL name(arg, ...);` or inside an expression as `name(arg, ...)`.
* `INTERRUPT n` (n from 0 to 7) as the type makes the procedure the handler for the matching `RST` instruction. Interrupts are re-enabled on return.
* Not recursive. Must be declared before use.

## Built-in procedures

| Call | Result |
|------|--------|
| `INPUT(n)` | `BYTE` read from I/O port `n` |
| `OUTPUT(n) = expr;` | writes the `BYTE` value of `expr` to port `n` |
| `LENGTH(arr)` | number of elements |
| `LAST(arr)` | highest subscript (`LENGTH - 1`) |
| `LOW(expr)` / `HIGH(expr)` | low / high byte |
| `DOUBLE(expr)` | `ADDRESS` equal to `expr` (zero-padded if `BYTE`) |
| `ROL(a,b)` / `ROR(a,b)` | rotate `a` left/right by `b` bits; both `BYTE`; `b` not 0 |
| `SCL(a,b)` / `SCR(a,b)` | rotate through the carry flag; `b` is `BYTE`, `a` is `BYTE` or `ADDRESS`; result has the type of `a`; `b` not 0 |
| `SHL(a,b)` / `SHR(a,b)` | shift; last bit shifted out goes to carry; same typing as `SCL`; `b` not 0 |
| `CALL TIME(expr)` | delay of 100 microseconds times the `BYTE` value (standard i8080 timing) |
| `DEC(a + b)` / `DEC(a PLUS b)` | decimal-adjusted BCD addition; operands must be unsubscripted variables, constants or BCD expressions |

## Pre-defined variables

* `CARRY`, `ZERO`, `SIGN`, `PARITY`: current CPU flag values.
* `MEMORY`: assigned to the first memory location after the PL/M program (start of free memory).
* `STACKPTR`: current value of the SP register; assignable to change the stack.

## Example

Uses only features described above. The module wrapper (`name: DO; ... END name;` followed by `EOF`) is standard PL/M-80 but is not described in the summary, so confirm it against the target compiler.

```
SUMDEMO: DO;
   DECLARE NUMS(5) BYTE INITIAL (3, 1, 4, 1, 5);
   DECLARE TOTAL ADDRESS;

   ADD$UP: PROCEDURE (N) ADDRESS;
      DECLARE N BYTE;
      DECLARE (I, SUM) ADDRESS;
      SUM = 0;
      DO I = 0 TO N - 1;
         SUM = SUM + NUMS(I);
      END;
      RETURN SUM;
   END ADD$UP;

   TOTAL = ADD$UP(LENGTH(NUMS));
   OUTPUT(0FFH) = LOW(TOTAL);
END SUMDEMO;
EOF
```

## Working guidelines

* Keep to features listed here. Avoid inventing syntax from other PL/M dialects or PL/I (no structures, recursion, signed types, floating point, or string types).
* When translating from C or Pascal: map `char`/`unsigned char` to `BYTE`, 16-bit unsigned to `ADDRESS`, `&x` to `.x`, `while (c)` to a comparison inside `DO WHILE`, and replace recursion with loops and explicit stacks.
* Watch for overflow: `BYTE + BYTE` is a `BYTE` and wraps at 256. Declare the destination or an operand as `ADDRESS` (or use `DOUBLE`) when the sum can exceed 255.
* When reviewing code, check in this order: missing semicolons, procedure declared before use, hex constants starting with a digit, array bounds (0-based), `BYTE` overflow, shift counts of 0, and uses of `=` that may be assignment vs comparison.
