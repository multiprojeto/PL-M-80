/* AVR Runtime Library include file for PL/M-80
 * Use with: $INCLUDE (avrrt.inc)
 *
 * Provides helper procedures for 16-bit arithmetic operations.
 * No module wrapper — intended to be $INCLUDEd into a program module.
 * No PUBLIC qualifier needed — all in one compilation unit.
 */

/* NZ16: test if 16-bit value <> 0, returns 0FFH/00H in Y. */
NZ16: PROCEDURE(VAL) ADDRESS;
    DECLARE VAL ADDRESS;
    DECLARE R ADDRESS;
    DECLARE VAL_LO BYTE;
    DECLARE VAL_HI BYTE;

    VAL_LO = LOW(VAL);
    VAL_HI = HIGH(VAL);
    IF VAL_LO <> 0 THEN R = 255;
    ELSE IF VAL_HI <> 0 THEN R = 255;
    ELSE R = 0;
    RETURN R;
END NZ16;

/* CMP16: 16-bit compare/subtract, X=op1 Y=op2, result in Y.
   Implements OP1 - OP2 using BYTE-level ops. */
CMP16: PROCEDURE(OP1, OP2) ADDRESS;
    DECLARE OP1 ADDRESS;
    DECLARE OP2 ADDRESS;
    DECLARE OP1_LO BYTE;
    DECLARE OP1_HI BYTE;
    DECLARE OP2_LO BYTE;
    DECLARE OP2_HI BYTE;
    DECLARE RES_LO BYTE;
    DECLARE RES_HI BYTE;
    DECLARE RESULT ADDRESS;
    DECLARE R_PTR ADDRESS;
    DECLARE R_BYTE BASED R_PTR BYTE;
    DECLARE T BYTE;

    OP1_LO = LOW(OP1);
    OP1_HI = HIGH(OP1);
    OP2_LO = LOW(OP2);
    OP2_HI = HIGH(OP2);

    RES_LO = OP1_LO - OP2_LO;
    RES_HI = OP1_HI - OP2_HI;

    RESULT = 0;
    R_PTR = .RESULT;
    R_BYTE = RES_LO;
    R_PTR = R_PTR + 1;
    R_BYTE = RES_HI;

    IF OP1_HI < OP2_HI THEN T = 0 - 1;
    ELSE IF OP1_HI > OP2_HI THEN T = 1 - 0;
    ELSE IF OP1_LO < OP2_LO THEN T = 0 - 1;
    ELSE T = 1 - 0;

    RETURN RESULT;
END CMP16;

/* DIV16: 16-bit divide, X=dividend Y=divisor, quotient returned in Y. */
DIV16: PROCEDURE(DIVIDEND, DIVISOR) ADDRESS;
    DECLARE DIVIDEND ADDRESS;
    DECLARE DIVISOR ADDRESS;
    DECLARE QUOTIENT ADDRESS;
    DECLARE REMAINDER ADDRESS;

    QUOTIENT = 0;
    REMAINDER = DIVIDEND;

    DO WHILE REMAINDER >= DIVISOR;
        REMAINDER = REMAINDER - DIVISOR;
        QUOTIENT = QUOTIENT + 1;
    END;

    RETURN QUOTIENT;
END DIV16;

/* MOD16: 16-bit modulo, X=dividend Y=divisor, remainder returned in Y. */
MOD16: PROCEDURE(DIVIDEND, DIVISOR) ADDRESS;
    DECLARE DIVIDEND ADDRESS;
    DECLARE DIVISOR ADDRESS;
    DECLARE REMAINDER ADDRESS;

    REMAINDER = DIVIDEND;

    DO WHILE REMAINDER >= DIVISOR;
        REMAINDER = REMAINDER - DIVISOR;
    END;

    RETURN REMAINDER;
END MOD16;

/* MUL16: 16-bit multiply, X=multiplicand Y=multiplier, product in Y. */
MUL16: PROCEDURE(M1, M2) ADDRESS;
    DECLARE M1 ADDRESS;
    DECLARE M2 ADDRESS;
    DECLARE R ADDRESS;

    R = 0;
    DO WHILE M2 <> 0;
        R = R + M1;
        M2 = M2 + 65535;
    END;

    RETURN R;
END MUL16;

/* SUB16: 16-bit subtraction, X - Y -> result in Y. */
SUB16: PROCEDURE(X, Y) ADDRESS;
    DECLARE X ADDRESS;
    DECLARE Y ADDRESS;
    RETURN X - Y;
END SUB16;

/* PLUS16: 16-bit add-with-carry, X + carry -> result in Y.
   Uses the CARRY built-in (0 or 255) as the carry-in. */
PLUS16: PROCEDURE(X) ADDRESS;
    DECLARE X ADDRESS;
    DECLARE R ADDRESS;
    R = X;
    IF CARRY <> 0 THEN R = R + 1;
    RETURN R;
END PLUS16;

/* MINUS16: 16-bit subtract-with-borrow, X - carry -> result in Y.
   Uses the CARRY built-in (0 or 255) as the borrow-in. */
MINUS16: PROCEDURE(X) ADDRESS;
    DECLARE X ADDRESS;
    DECLARE R ADDRESS;
    R = X;
    IF CARRY <> 0 THEN R = R - 1;
    RETURN R;
END MINUS16;

/* MIN: Return minimum of two 16-bit values. */
MIN: PROCEDURE(X, Y) ADDRESS;
    DECLARE X ADDRESS;
    DECLARE Y ADDRESS;
    IF X > Y THEN X = Y;
    RETURN X;
END MIN;

/* MAX: Return maximum of two 16-bit values. */
MAX: PROCEDURE(X, Y) ADDRESS;
    DECLARE X ADDRESS;
    DECLARE Y ADDRESS;
    IF X < Y THEN X = Y;
    RETURN X;
END MAX;

/* TIME: delay of 100 microseconds times the BYTE value N.
   Busy-wait loop using only BYTE arithmetic (no *, /, MOD) so it
   does not recursively call the arithmetic helpers. */
TIME: PROCEDURE(N);
    DECLARE N BYTE;
    DECLARE COUNT BYTE;

    DO WHILE N <> 0;
        COUNT = 200;
        DO WHILE COUNT <> 0;
            COUNT = COUNT - 1;
        END;
        N = N - 1;
    END;
END TIME;
