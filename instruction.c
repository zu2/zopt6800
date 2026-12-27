#include <assert.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include "instruction.h"

// Both arrays use inherent, immediate, direct, indexed, extended, relative.
// WAI counts cycles up to the wait. Jxx counts the 5-byte form, not taken.
const Instruction instructions[OP_COUNT] = {
  //            name    size           cycles         read         write
  [OP_NONE] = {.name = ""},
  [OP_LABEL] = {.name = ""},
  [OP_NOP]  = {"nop",  {1,0,0,0,0,0}, {2,0,0,0,0,0}, 0,           0},
  [OP_TAP]  = {"tap",  {1,0,0,0,0,0}, {2,0,0,0,0,0}, A,           CCR},
  [OP_TPA]  = {"tpa",  {1,0,0,0,0,0}, {2,0,0,0,0,0}, CCR,         A},
  [OP_INX]  = {"inx",  {1,0,0,0,0,0}, {4,0,0,0,0,0}, X,           X | Z},
  [OP_DEX]  = {"dex",  {1,0,0,0,0,0}, {4,0,0,0,0,0}, X,           X | Z},
  [OP_CLV]  = {"clv",  {1,0,0,0,0,0}, {2,0,0,0,0,0}, 0,           V, .clear = V},
  [OP_SEV]  = {"sev",  {1,0,0,0,0,0}, {2,0,0,0,0,0}, 0,           V, .set = V},
  [OP_CLC]  = {"clc",  {1,0,0,0,0,0}, {2,0,0,0,0,0}, 0,           C, .clear = C},
  [OP_SEC]  = {"sec",  {1,0,0,0,0,0}, {2,0,0,0,0,0}, 0,           C, .set = C},
  [OP_CLI]  = {"cli",  {1,0,0,0,0,0}, {2,0,0,0,0,0}, 0,           I, .clear = I},
  [OP_SEI]  = {"sei",  {1,0,0,0,0,0}, {2,0,0,0,0,0}, 0,           I, .set = I},
  [OP_SBA]  = {"sba",  {1,0,0,0,0,0}, {2,0,0,0,0,0}, A | B,       A | NZVC},
  [OP_CBA]  = {"cba",  {1,0,0,0,0,0}, {2,0,0,0,0,0}, A | B,       NZVC},
  [OP_TAB]  = {"tab",  {1,0,0,0,0,0}, {2,0,0,0,0,0}, A,           B | NZV, .clear = V},
  [OP_TBA]  = {"tba",  {1,0,0,0,0,0}, {2,0,0,0,0,0}, B,           A | NZV, .clear = V},
  [OP_DAA]  = {"daa",  {1,0,0,0,0,0}, {2,0,0,0,0,0}, A | H | C,   A | NZVC},
  [OP_ABA]  = {"aba",  {1,0,0,0,0,0}, {2,0,0,0,0,0}, A | B,       A | HNZVC},
  [OP_BRA]  = {"bra",  {0,0,0,0,0,2}, {0,0,0,0,0,4}, 0,           0, JUMP},
  [OP_BHI]  = {"bhi",  {0,0,0,0,0,2}, {0,0,0,0,0,4}, C | Z,       0, BXX},
  [OP_BLS]  = {"bls",  {0,0,0,0,0,2}, {0,0,0,0,0,4}, C | Z,       0, BXX},
  [OP_BCC]  = {"bcc",  {0,0,0,0,0,2}, {0,0,0,0,0,4}, C,           0, BXX},
  [OP_BCS]  = {"bcs",  {0,0,0,0,0,2}, {0,0,0,0,0,4}, C,           0, BXX},
  [OP_BNE]  = {"bne",  {0,0,0,0,0,2}, {0,0,0,0,0,4}, Z,           0, BXX},
  [OP_BEQ]  = {"beq",  {0,0,0,0,0,2}, {0,0,0,0,0,4}, Z,           0, BXX},
  [OP_BVC]  = {"bvc",  {0,0,0,0,0,2}, {0,0,0,0,0,4}, V,           0, BXX},
  [OP_BVS]  = {"bvs",  {0,0,0,0,0,2}, {0,0,0,0,0,4}, V,           0, BXX},
  [OP_BPL]  = {"bpl",  {0,0,0,0,0,2}, {0,0,0,0,0,4}, N,           0, BXX},
  [OP_BMI]  = {"bmi",  {0,0,0,0,0,2}, {0,0,0,0,0,4}, N,           0, BXX},
  [OP_BGE]  = {"bge",  {0,0,0,0,0,2}, {0,0,0,0,0,4}, N | V,       0, BXX},
  [OP_BLT]  = {"blt",  {0,0,0,0,0,2}, {0,0,0,0,0,4}, N | V,       0, BXX},
  [OP_BGT]  = {"bgt",  {0,0,0,0,0,2}, {0,0,0,0,0,4}, N | V | Z,   0, BXX},
  [OP_BLE]  = {"ble",  {0,0,0,0,0,2}, {0,0,0,0,0,4}, N | V | Z,   0, BXX},
  [OP_TSX]  = {"tsx",  {1,0,0,0,0,0}, {4,0,0,0,0,0}, S,           X},
  [OP_INS]  = {"ins",  {1,0,0,0,0,0}, {4,0,0,0,0,0}, S,           S},
  [OP_PULA] = {"pula", {1,0,0,0,0,0}, {4,0,0,0,0,0}, S,           A | S},
  [OP_PULB] = {"pulb", {1,0,0,0,0,0}, {4,0,0,0,0,0}, S,           B | S},
  [OP_DES]  = {"des",  {1,0,0,0,0,0}, {4,0,0,0,0,0}, S,           S},
  [OP_TXS]  = {"txs",  {1,0,0,0,0,0}, {4,0,0,0,0,0}, X,           S},
  [OP_PSHA] = {"psha", {1,0,0,0,0,0}, {4,0,0,0,0,0}, A | S,       S | MEM},
  [OP_PSHB] = {"pshb", {1,0,0,0,0,0}, {4,0,0,0,0,0}, B | S,       S | MEM},
  [OP_RTS]  = {"rts",  {1,0,0,0,0,0}, {5,0,0,0,0,0}, S,           S, RETURN},
  [OP_RTI]  = {"rti",  {1,0,0,0,0,0}, {10,0,0,0,0,0}, S,           ALL, RETURN},
  [OP_WAI]  = {"wai",  {1,0,0,0,0,0}, {9,0,0,0,0,0}, ALL,         S | MEM, INTERRUPT},
  [OP_SWI]  = {"swi",  {1,0,0,0,0,0}, {12,0,0,0,0,0}, ALL,         S | I | MEM, INTERRUPT, .set = I},
  [OP_NEGA] = {"nega", {1,0,0,0,0,0}, {2,0,0,0,0,0}, A,           A | NZVC},
  [OP_COMA] = {"coma", {1,0,0,0,0,0}, {2,0,0,0,0,0}, A,           A | NZVC, .clear = V, .set = C},
  [OP_LSRA] = {"lsra", {1,0,0,0,0,0}, {2,0,0,0,0,0}, A,           A | NZVC, .clear = N},
  [OP_RORA] = {"rora", {1,0,0,0,0,0}, {2,0,0,0,0,0}, A | C,       A | NZVC},
  [OP_ASRA] = {"asra", {1,0,0,0,0,0}, {2,0,0,0,0,0}, A,           A | NZVC},
  [OP_ASLA] = {"asla", {1,0,0,0,0,0}, {2,0,0,0,0,0}, A,           A | NZVC},
  [OP_ROLA] = {"rola", {1,0,0,0,0,0}, {2,0,0,0,0,0}, A | C,       A | NZVC},
  [OP_DECA] = {"deca", {1,0,0,0,0,0}, {2,0,0,0,0,0}, A,           A | NZV},
  [OP_INCA] = {"inca", {1,0,0,0,0,0}, {2,0,0,0,0,0}, A,           A | NZV},
  [OP_TSTA] = {"tsta", {1,0,0,0,0,0}, {2,0,0,0,0,0}, A,           NZVC, .clear = V | C},
  [OP_CLRA] = {"clra", {1,0,0,0,0,0}, {2,0,0,0,0,0}, 0,           A | NZVC, .clear = N | V | C, .set = Z},
  [OP_NEGB] = {"negb", {1,0,0,0,0,0}, {2,0,0,0,0,0}, B,           B | NZVC},
  [OP_COMB] = {"comb", {1,0,0,0,0,0}, {2,0,0,0,0,0}, B,           B | NZVC, .clear = V, .set = C},
  [OP_LSRB] = {"lsrb", {1,0,0,0,0,0}, {2,0,0,0,0,0}, B,           B | NZVC, .clear = N},
  [OP_RORB] = {"rorb", {1,0,0,0,0,0}, {2,0,0,0,0,0}, B | C,       B | NZVC},
  [OP_ASRB] = {"asrb", {1,0,0,0,0,0}, {2,0,0,0,0,0}, B,           B | NZVC},
  [OP_ASLB] = {"aslb", {1,0,0,0,0,0}, {2,0,0,0,0,0}, B,           B | NZVC},
  [OP_ROLB] = {"rolb", {1,0,0,0,0,0}, {2,0,0,0,0,0}, B | C,       B | NZVC},
  [OP_DECB] = {"decb", {1,0,0,0,0,0}, {2,0,0,0,0,0}, B,           B | NZV},
  [OP_INCB] = {"incb", {1,0,0,0,0,0}, {2,0,0,0,0,0}, B,           B | NZV},
  [OP_TSTB] = {"tstb", {1,0,0,0,0,0}, {2,0,0,0,0,0}, B,           NZVC, .clear = V | C},
  [OP_CLRB] = {"clrb", {1,0,0,0,0,0}, {2,0,0,0,0,0}, 0,           B | NZVC, .clear = N | V | C, .set = Z},
  [OP_NEG]  = {"neg",  {0,0,0,2,3,0}, {0,0,0,7,6,0}, 0,           NZVC | MEM},
  [OP_COM]  = {"com",  {0,0,0,2,3,0}, {0,0,0,7,6,0}, 0,           NZVC | MEM, .clear = V, .set = C},
  [OP_LSR]  = {"lsr",  {0,0,0,2,3,0}, {0,0,0,7,6,0}, 0,           NZVC | MEM, .clear = N},
  [OP_ROR]  = {"ror",  {0,0,0,2,3,0}, {0,0,0,7,6,0}, C,           NZVC | MEM},
  [OP_ASR]  = {"asr",  {0,0,0,2,3,0}, {0,0,0,7,6,0}, 0,           NZVC | MEM},
  [OP_ASL]  = {"asl",  {0,0,0,2,3,0}, {0,0,0,7,6,0}, 0,           NZVC | MEM},
  [OP_ROL]  = {"rol",  {0,0,0,2,3,0}, {0,0,0,7,6,0}, C,           NZVC | MEM},
  [OP_DEC]  = {"dec",  {0,0,0,2,3,0}, {0,0,0,7,6,0}, 0,           NZV | MEM},
  [OP_INC]  = {"inc",  {0,0,0,2,3,0}, {0,0,0,7,6,0}, 0,           NZV | MEM},
  [OP_TST]  = {"tst",  {0,0,0,2,3,0}, {0,0,0,7,6,0}, 0,           NZVC, .clear = V | C},
  [OP_JMP]  = {"jmp",  {0,0,0,2,3,0}, {0,0,0,4,3,0}, 0,           0, JUMP},
  [OP_CLR]  = {"clr",  {0,0,0,2,3,0}, {0,0,0,7,6,0}, 0,           NZVC | MEM, .clear = N | V | C, .set = Z},
  [OP_SUBA] = {"suba", {0,2,2,2,3,0}, {0,2,3,5,4,0}, A,           A | NZVC},
  [OP_CMPA] = {"cmpa", {0,2,2,2,3,0}, {0,2,3,5,4,0}, A,           NZVC},
  [OP_SBCA] = {"sbca", {0,2,2,2,3,0}, {0,2,3,5,4,0}, A | C,       A | NZVC},
  [OP_ANDA] = {"anda", {0,2,2,2,3,0}, {0,2,3,5,4,0}, A,           A | NZV, .clear = V},
  [OP_BITA] = {"bita", {0,2,2,2,3,0}, {0,2,3,5,4,0}, A,           NZV, .clear = V},
  [OP_LDAA] = {"ldaa", {0,2,2,2,3,0}, {0,2,3,5,4,0}, 0,           A | NZV, .clear = V},
  [OP_EORA] = {"eora", {0,2,2,2,3,0}, {0,2,3,5,4,0}, A,           A | NZV, .clear = V},
  [OP_ADCA] = {"adca", {0,2,2,2,3,0}, {0,2,3,5,4,0}, A | C,       A | HNZVC},
  [OP_ORAA] = {"oraa", {0,2,2,2,3,0}, {0,2,3,5,4,0}, A,           A | NZV, .clear = V},
  [OP_ADDA] = {"adda", {0,2,2,2,3,0}, {0,2,3,5,4,0}, A,           A | HNZVC},
  [OP_CPX]  = {"cpx",  {0,3,2,2,3,0}, {0,3,4,6,5,0}, X,           NZV},
  [OP_BSR]  = {"bsr",  {0,0,0,0,0,2}, {0,0,0,0,0,8}, S,           S | MEM, CALL},
  [OP_LDS]  = {"lds",  {0,3,2,2,3,0}, {0,3,4,6,5,0}, 0,           S | NZV, .clear = V},
  [OP_STAA] = {"staa", {0,0,2,2,3,0}, {0,0,4,6,5,0}, A,           NZV | MEM, .clear = V},
  [OP_STS]  = {"sts",  {0,0,2,2,3,0}, {0,0,5,7,6,0}, S,           NZV | MEM, .clear = V},
  [OP_JSR]  = {"jsr",  {0,0,0,2,3,0}, {0,0,0,8,9,0}, S,           S | MEM, CALL},
  [OP_SUBB] = {"subb", {0,2,2,2,3,0}, {0,2,3,5,4,0}, B,           B | NZVC},
  [OP_CMPB] = {"cmpb", {0,2,2,2,3,0}, {0,2,3,5,4,0}, B,           NZVC},
  [OP_SBCB] = {"sbcb", {0,2,2,2,3,0}, {0,2,3,5,4,0}, B | C,       B | NZVC},
  [OP_ANDB] = {"andb", {0,2,2,2,3,0}, {0,2,3,5,4,0}, B,           B | NZV, .clear = V},
  [OP_BITB] = {"bitb", {0,2,2,2,3,0}, {0,2,3,5,4,0}, B,           NZV, .clear = V},
  [OP_LDAB] = {"ldab", {0,2,2,2,3,0}, {0,2,3,5,4,0}, 0,           B | NZV, .clear = V},
  [OP_EORB] = {"eorb", {0,2,2,2,3,0}, {0,2,3,5,4,0}, B,           B | NZV, .clear = V},
  [OP_ADCB] = {"adcb", {0,2,2,2,3,0}, {0,2,3,5,4,0}, B | C,       B | HNZVC},
  [OP_ORAB] = {"orab", {0,2,2,2,3,0}, {0,2,3,5,4,0}, B,           B | NZV, .clear = V},
  [OP_ADDB] = {"addb", {0,2,2,2,3,0}, {0,2,3,5,4,0}, B,           B | HNZVC},
  [OP_LDX]  = {"ldx",  {0,3,2,2,3,0}, {0,3,4,6,5,0}, 0,           X | NZV, .clear = V},
  [OP_STAB] = {"stab", {0,0,2,2,3,0}, {0,0,4,6,5,0}, B,           NZV | MEM, .clear = V},
  [OP_STX]  = {"stx",  {0,0,2,2,3,0}, {0,0,5,7,6,0}, X,           NZV | MEM, .clear = V},
  [OP_JHI]  = {"jhi",  {0,0,0,0,0,5}, {0,0,0,0,0,4}, C | Z,       0, JXX},
  [OP_JLS]  = {"jls",  {0,0,0,0,0,5}, {0,0,0,0,0,4}, C | Z,       0, JXX},
  [OP_JCC]  = {"jcc",  {0,0,0,0,0,5}, {0,0,0,0,0,4}, C,           0, JXX},
  [OP_JCS]  = {"jcs",  {0,0,0,0,0,5}, {0,0,0,0,0,4}, C,           0, JXX},
  [OP_JNE]  = {"jne",  {0,0,0,0,0,5}, {0,0,0,0,0,4}, Z,           0, JXX},
  [OP_JEQ]  = {"jeq",  {0,0,0,0,0,5}, {0,0,0,0,0,4}, Z,           0, JXX},
  [OP_JVC]  = {"jvc",  {0,0,0,0,0,5}, {0,0,0,0,0,4}, V,           0, JXX},
  [OP_JVS]  = {"jvs",  {0,0,0,0,0,5}, {0,0,0,0,0,4}, V,           0, JXX},
  [OP_JPL]  = {"jpl",  {0,0,0,0,0,5}, {0,0,0,0,0,4}, N,           0, JXX},
  [OP_JMI]  = {"jmi",  {0,0,0,0,0,5}, {0,0,0,0,0,4}, N,           0, JXX},
  [OP_JGE]  = {"jge",  {0,0,0,0,0,5}, {0,0,0,0,0,4}, N | V,       0, JXX},
  [OP_JLT]  = {"jlt",  {0,0,0,0,0,5}, {0,0,0,0,0,4}, N | V,       0, JXX},
  [OP_JGT]  = {"jgt",  {0,0,0,0,0,5}, {0,0,0,0,0,4}, N | V | Z,   0, JXX},
  [OP_JLE]  = {"jle",  {0,0,0,0,0,5}, {0,0,0,0,0,4}, N | V | Z,   0, JXX},

  [OP_BYTE]       = {".byte",       .flow = DIRECTIVE},
  [OP_WORD]       = {".word",       .flow = DIRECTIVE},
  [OP_DS]         = {".ds",         .flow = DIRECTIVE},
  [OP_ASCII]      = {".ascii",      .flow = DIRECTIVE},
  [OP_ORG]        = {".org",        .flow = DIRECTIVE},
  [OP_EQU]        = {".equ",        .flow = DIRECTIVE},
  [OP_EXPORT]     = {".export",     .flow = DIRECTIVE},
  [OP_ABS]        = {".abs",        .flow = DIRECTIVE},
  [OP_CODE]       = {".code",       .flow = DIRECTIVE},
  [OP_DATA]       = {".data",       .flow = DIRECTIVE},
  [OP_BSS]        = {".bss",        .flow = DIRECTIVE},
  [OP_DISCARD]    = {".discard",    .flow = DIRECTIVE},
  [OP_COMMON]     = {".common",     .flow = DIRECTIVE},
  [OP_ZP]         = {".zp",         .flow = DIRECTIVE},
  [OP_LITERAL]    = {".literal",    .flow = DIRECTIVE},
  [OP_COMMONDATA] = {".commondata", .flow = DIRECTIVE},
  [OP_BUFFERS]    = {".buffers",    .flow = DIRECTIVE},
  [OP_SETCPU]     = {".setcpu",     .flow = DIRECTIVE},
};

static const Opcode *find_branch(Opcode op, int *col)
{
  static const Opcode branches[][4] = {
    // Bxx     !Bxx     Jxx     !Jxx
    {OP_BHI,  OP_BLS,  OP_JHI,  OP_JLS},  // !bhi -> bls, !jhi -> jls
    {OP_BCC,  OP_BCS,  OP_JCC,  OP_JCS},
    {OP_BNE,  OP_BEQ,  OP_JNE,  OP_JEQ},
    {OP_BVC,  OP_BVS,  OP_JVC,  OP_JVS},
    {OP_BPL,  OP_BMI,  OP_JPL,  OP_JMI},
    {OP_BGE,  OP_BLT,  OP_JGE,  OP_JLT},
    {OP_BGT,  OP_BLE,  OP_JGT,  OP_JLE},
    {OP_BRA,  OP_NONE, OP_JMP,  OP_NONE},
  };

  if (op == OP_NONE) {
    return NULL;
  }
  for (size_t i = 0; i < sizeof(branches) / sizeof(branches[0]); i++) {
    for (int j = 0; j < 4; j++) {
      if (branches[i][j] == op) {
        *col = j;
        return branches[i];
      }
    }
  }
  return NULL;
}

Opcode invert_branch(Opcode op)
{
  if (op == OP_NONE) {
    return OP_BRA;
  }
  int col;
  const Opcode *row = find_branch(op, &col);
  return row ? row[col ^ 1] : INVALID_OPCODE;
}

Opcode to_short_branch(Opcode op)
{
  if (op == OP_NONE) {
    return OP_NONE;
  }
  int col;
  const Opcode *row = find_branch(op, &col);
  return row ? row[col & ~2] : INVALID_OPCODE;
}

Opcode to_long_branch(Opcode op)
{
  if (op == OP_NONE) {
    return OP_NONE;
  }
  int col;
  const Opcode *row = find_branch(op, &col);
  return row ? row[col | 2] : INVALID_OPCODE;
}

// BCS L / BEQ L -> BLS L
Opcode or_branch_conditions(Opcode lhs, Opcode rhs)
{
  static const struct {
    Opcode a, b, result;
  } rules[] = {
    // unsigned
    // (x < y) || (x == y) -> x <= y
    {OP_BCS, OP_BEQ, OP_BLS},
    {OP_BCS, OP_BLS, OP_BLS},
    {OP_BEQ, OP_BLS, OP_BLS},
    {OP_BCC, OP_BHI, OP_BCC},
    {OP_BNE, OP_BHI, OP_BNE},
    {OP_BCC, OP_BLS, OP_BRA},
    {OP_BNE, OP_BLS, OP_BRA},

    // signed
    {OP_BLT, OP_BEQ, OP_BLE},
    {OP_BLT, OP_BLE, OP_BLE},
    {OP_BEQ, OP_BLE, OP_BLE},
    {OP_BGE, OP_BGT, OP_BGE},
    {OP_BNE, OP_BGT, OP_BNE},
    {OP_BGE, OP_BLE, OP_BRA},
    {OP_BNE, OP_BLE, OP_BRA},
  };

  if (lhs == INVALID_OPCODE || rhs == INVALID_OPCODE) {
    return INVALID_OPCODE;
  }
  if (lhs == OP_NONE || lhs == rhs) {
    return rhs;
  }
  if (rhs == OP_NONE) {
    return lhs;
  }
  if (lhs == OP_BRA || rhs == OP_BRA || lhs == invert_branch(rhs)) {
    return OP_BRA;
  }
  for (size_t i = 0; i < sizeof(rules) / sizeof(rules[0]); i++) {
    Opcode a = rules[i].a;
    Opcode b = rules[i].b;
    if ((lhs == a && rhs == b) || (lhs == b && rhs == a)) {
      return rules[i].result;
    }
  }
  return INVALID_OPCODE;
}

static Opcode xor_branch_conditions(Opcode lhs, Opcode rhs)
{
  if (lhs == OP_NONE) {
    return rhs;
  }
  if (rhs == OP_NONE) {
    return lhs;
  }
  if (lhs == OP_BRA) {
    return invert_branch(rhs);
  }
  if (rhs == OP_BRA) {
    return invert_branch(lhs);
  }
  return INVALID_OPCODE;
}

unsigned branch_bit(Opcode op)
{
  assert(op >= OP_BHI && op <= OP_BLE);
  return 1u << (op - OP_BHI);
}

unsigned known_conditions(const Conditions *c)
{
  unsigned known = c->branches;
  for (Opcode op = OP_BCC; op <= OP_BPL; op += 2) {
    int flag = instructions[op].read;
    if (c->clear & flag) {
      known |= branch_bit(op);
    }
    if (c->set & flag) {
      known |= branch_bit(invert_branch(op));
    }
  }
  return known;
}

unsigned keep_branches(unsigned known, int keeps)
{
  for (Opcode op = OP_BHI; op <= OP_BLE; op++) {
    if (instructions[op].read & ~keeps) {
      known &= ~branch_bit(op);
    }
  }
  return known;
}

void keep_conditions(Conditions *c, int keeps)
{
  c->clear &= keeps;
  c->set &= keeps;
  c->branches = keep_branches(c->branches, keeps);
}

// Simplify the odd-numbered branch condition first.
static Opcode simplify_condition(Opcode op, unsigned known)
{
  if (known & branch_bit(op)) {
    return OP_BRA;
  }
  if (known & branch_bit(invert_branch(op))) {
    return OP_NONE;
  }

  Opcode result;
  switch (op) {
  case OP_BLS:
    result = or_branch_conditions(simplify_condition(OP_BCS, known),
                                  simplify_condition(OP_BEQ, known));
    break;
  case OP_BLT:
    result = xor_branch_conditions(simplify_condition(OP_BMI, known),
                                   simplify_condition(OP_BVS, known));
    break;
  case OP_BLE:
    result = or_branch_conditions(simplify_condition(OP_BEQ, known),
                                  simplify_condition(OP_BLT, known));
    break;
  default:
    return op;
  }
  return result == INVALID_OPCODE ? op : result;
}

Opcode simplify_branch(Opcode op, unsigned known)
{
  int col;
  const Opcode *row = find_branch(op, &col);
  if (!row || row[1] == OP_NONE) {
    return op;
  }

  Opcode result = simplify_condition(row[1], known);
  if (!(col & 1)) {
    result = invert_branch(result);
  }
  return col & 2 ? to_long_branch(result) : result;
}

// Test each condition against all other known conditions.
static bool consistent_conditions(unsigned known)
{
  for (Opcode op = OP_BHI; op <= OP_BLE; op++) {
    unsigned bit = branch_bit(op);
    if ((known & bit)
        && simplify_branch(op, known & ~bit) == OP_NONE) {
      return false;
    }
  }
  return true;
}

bool record_conditions(Conditions *c, unsigned known)
{
  known |= known_conditions(c);
  if (c->clear & c->set) {
    return false;
  }
  if (!known) {
    return true;
  }
  if (!consistent_conditions(known)) {
    return false;
  }

  unsigned before;
  do {
    before = known;
    for (Opcode op = OP_BHI; op <= OP_BLE; op += 2) {
      unsigned a = branch_bit(op);
      unsigned b = branch_bit(invert_branch(op));
      if (known & (a | b)) {
        continue;
      }
      if (!consistent_conditions(known | a)) {
        known |= b;
      } else if (!consistent_conditions(known | b)) {
        known |= a;
      }
    }
    if (!consistent_conditions(known)) {
      return false;
    }
  } while (known != before);

  for (Opcode op = OP_BCC; op <= OP_BPL; op += 2) {
    unsigned a = branch_bit(op);
    unsigned b = branch_bit(invert_branch(op));
    int flag = instructions[op].read;
    if (known & a) {
      c->clear |= flag;
    }
    if (known & b) {
      c->set |= flag;
    }
    known &= ~(a | b);
  }
  c->branches = known;
  return true;
}

Opcode lookup_opcode(const char *name)
{
  static const struct {
    const char *name;
    Opcode op;
  } aliases[] = {
    {"bhs", OP_BCC}, {"blo", OP_BCS},
    {"jhs", OP_JCC}, {"jlo", OP_JCS},
    {"lsl", OP_ASL}, {"lsla", OP_ASLA}, {"lslb", OP_ASLB},
    {"lda", OP_LDAA}, {"ldb", OP_LDAB},
    {"sta", OP_STAA}, {"stb", OP_STAB},
    {"ora", OP_ORAA}, {"orb", OP_ORAB},
    {"defb", OP_BYTE}, {"defw", OP_WORD},
    {"defs", OP_DS}, {".blkb", OP_DS}, {"defm", OP_ASCII},
    {"org", OP_ORG}, {"equ", OP_EQU}, {"export", OP_EXPORT},
    {"abs", OP_ABS}, {"code", OP_CODE}, {"data", OP_DATA},
    {"bss", OP_BSS}, {"discard", OP_DISCARD},
    {"common", OP_COMMON}, {"zp", OP_ZP},
  };

  for (int i = OP_NOP; i < OP_COUNT; i++) {
    if (!strcasecmp(name, instructions[i].name)) {
      return i;
    }
  }
  for (size_t i = 0; i < sizeof(aliases) / sizeof(aliases[0]); i++) {
    if (!strcasecmp(name, aliases[i].name)) {
      return aliases[i].op;
    }
  }
  return INVALID_OPCODE;
}

static int is_direct_address(const char *p)
{
  if (*p == '@') {
    return 1;
  }

  int base = 0;
  if (*p == '$') {
    p++;
    base = 16;
  }
  char *end;
  unsigned long value = strtoul(p, &end, base);
  return end != p && !*end && value < 256;
}

AddrMode address_mode(Opcode op, const char *operand)
{
  const Instruction *ins = &instructions[op];
  size_t len = strlen(operand);
  AddrMode mode;

  if (!len) {
    mode = INHERENT;
  } else if (*operand == '#') {
    mode = IMMEDIATE;
  } else if (len > 2 && !strcasecmp(operand + len - 2, ",x")) {
    mode = INDEXED;
  } else if (ins->size[RELATIVE]) {
    mode = RELATIVE;
  } else if (ins->size[DIRECT] && is_direct_address(operand)) {
    mode = DIRECT;
  } else {
    mode = EXTENDED;
  }
  return ins->size[mode] ? mode : INVALID_MODE;
}
