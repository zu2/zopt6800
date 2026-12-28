#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include "instruction.h"

// Both arrays use inherent, immediate, direct, indexed, extended, relative.
// WAI counts cycles up to the wait. Jxx counts the 5-byte form, not taken.
const Instruction instructions[OP_COUNT] = {
  //            name    size           cycles         read mask    write mask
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
  [OP_BRA]  = {"bra",  {0,0,0,0,0,2}, {0,0,0,0,0,4}, 0,           0, JUMP, .long_op = OP_JMP, .condition = UINT64_MAX},
  [OP_BHI]  = {"bhi",  {0,0,0,0,0,2}, {0,0,0,0,0,4}, C | Z,       0, BXX, .inverse = OP_BLS, .long_op = OP_JHI, .condition = ~(CC_C | CC_Z)},
  [OP_BLS]  = {"bls",  {0,0,0,0,0,2}, {0,0,0,0,0,4}, C | Z,       0, BXX, .inverse = OP_BHI, .long_op = OP_JLS, .condition = CC_C | CC_Z},
  [OP_BCC]  = {"bcc",  {0,0,0,0,0,2}, {0,0,0,0,0,4}, C,           0, BXX, .inverse = OP_BCS, .long_op = OP_JCC, .condition = ~CC_C},
  [OP_BCS]  = {"bcs",  {0,0,0,0,0,2}, {0,0,0,0,0,4}, C,           0, BXX, .inverse = OP_BCC, .long_op = OP_JCS, .condition = CC_C},
  [OP_BNE]  = {"bne",  {0,0,0,0,0,2}, {0,0,0,0,0,4}, Z,           0, BXX, .inverse = OP_BEQ, .long_op = OP_JNE, .condition = ~CC_Z},
  [OP_BEQ]  = {"beq",  {0,0,0,0,0,2}, {0,0,0,0,0,4}, Z,           0, BXX, .inverse = OP_BNE, .long_op = OP_JEQ, .condition = CC_Z},
  [OP_BVC]  = {"bvc",  {0,0,0,0,0,2}, {0,0,0,0,0,4}, V,           0, BXX, .inverse = OP_BVS, .long_op = OP_JVC, .condition = ~CC_V},
  [OP_BVS]  = {"bvs",  {0,0,0,0,0,2}, {0,0,0,0,0,4}, V,           0, BXX, .inverse = OP_BVC, .long_op = OP_JVS, .condition = CC_V},
  [OP_BPL]  = {"bpl",  {0,0,0,0,0,2}, {0,0,0,0,0,4}, N,           0, BXX, .inverse = OP_BMI, .long_op = OP_JPL, .condition = ~CC_N},
  [OP_BMI]  = {"bmi",  {0,0,0,0,0,2}, {0,0,0,0,0,4}, N,           0, BXX, .inverse = OP_BPL, .long_op = OP_JMI, .condition = CC_N},
  [OP_BGE]  = {"bge",  {0,0,0,0,0,2}, {0,0,0,0,0,4}, N | V,       0, BXX, .inverse = OP_BLT, .long_op = OP_JGE, .condition = ~(CC_N ^ CC_V)},
  [OP_BLT]  = {"blt",  {0,0,0,0,0,2}, {0,0,0,0,0,4}, N | V,       0, BXX, .inverse = OP_BGE, .long_op = OP_JLT, .condition = CC_N ^ CC_V},
  [OP_BGT]  = {"bgt",  {0,0,0,0,0,2}, {0,0,0,0,0,4}, N | V | Z,   0, BXX, .inverse = OP_BLE, .long_op = OP_JGT, .condition = ~((CC_N ^ CC_V) | CC_Z)},
  [OP_BLE]  = {"ble",  {0,0,0,0,0,2}, {0,0,0,0,0,4}, N | V | Z,   0, BXX, .inverse = OP_BGT, .long_op = OP_JLE, .condition = (CC_N ^ CC_V) | CC_Z},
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
  [OP_JMP]  = {"jmp",  {0,0,0,2,3,0}, {0,0,0,4,3,0}, 0,           0, JUMP, .long_op = OP_JMP, .condition = UINT64_MAX},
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
  [OP_JHI]  = {"jhi",  {0,0,0,0,0,5}, {0,0,0,0,0,4}, C | Z,       0, JXX, .inverse = OP_JLS, .long_op = OP_JHI, .condition = ~(CC_C | CC_Z)},
  [OP_JLS]  = {"jls",  {0,0,0,0,0,5}, {0,0,0,0,0,4}, C | Z,       0, JXX, .inverse = OP_JHI, .long_op = OP_JLS, .condition = CC_C | CC_Z},
  [OP_JCC]  = {"jcc",  {0,0,0,0,0,5}, {0,0,0,0,0,4}, C,           0, JXX, .inverse = OP_JCS, .long_op = OP_JCC, .condition = ~CC_C},
  [OP_JCS]  = {"jcs",  {0,0,0,0,0,5}, {0,0,0,0,0,4}, C,           0, JXX, .inverse = OP_JCC, .long_op = OP_JCS, .condition = CC_C},
  [OP_JNE]  = {"jne",  {0,0,0,0,0,5}, {0,0,0,0,0,4}, Z,           0, JXX, .inverse = OP_JEQ, .long_op = OP_JNE, .condition = ~CC_Z},
  [OP_JEQ]  = {"jeq",  {0,0,0,0,0,5}, {0,0,0,0,0,4}, Z,           0, JXX, .inverse = OP_JNE, .long_op = OP_JEQ, .condition = CC_Z},
  [OP_JVC]  = {"jvc",  {0,0,0,0,0,5}, {0,0,0,0,0,4}, V,           0, JXX, .inverse = OP_JVS, .long_op = OP_JVC, .condition = ~CC_V},
  [OP_JVS]  = {"jvs",  {0,0,0,0,0,5}, {0,0,0,0,0,4}, V,           0, JXX, .inverse = OP_JVC, .long_op = OP_JVS, .condition = CC_V},
  [OP_JPL]  = {"jpl",  {0,0,0,0,0,5}, {0,0,0,0,0,4}, N,           0, JXX, .inverse = OP_JMI, .long_op = OP_JPL, .condition = ~CC_N},
  [OP_JMI]  = {"jmi",  {0,0,0,0,0,5}, {0,0,0,0,0,4}, N,           0, JXX, .inverse = OP_JPL, .long_op = OP_JMI, .condition = CC_N},
  [OP_JGE]  = {"jge",  {0,0,0,0,0,5}, {0,0,0,0,0,4}, N | V,       0, JXX, .inverse = OP_JLT, .long_op = OP_JGE, .condition = ~(CC_N ^ CC_V)},
  [OP_JLT]  = {"jlt",  {0,0,0,0,0,5}, {0,0,0,0,0,4}, N | V,       0, JXX, .inverse = OP_JGE, .long_op = OP_JLT, .condition = CC_N ^ CC_V},
  [OP_JGT]  = {"jgt",  {0,0,0,0,0,5}, {0,0,0,0,0,4}, N | V | Z,   0, JXX, .inverse = OP_JLE, .long_op = OP_JGT, .condition = ~((CC_N ^ CC_V) | CC_Z)},
  [OP_JLE]  = {"jle",  {0,0,0,0,0,5}, {0,0,0,0,0,4}, N | V | Z,   0, JXX, .inverse = OP_JGT, .long_op = OP_JLE, .condition = (CC_N ^ CC_V) | CC_Z},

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

Conditions ccr_values(int clear, int set)
{
  Conditions values = UINT64_MAX;

  if (clear & H) values &= ~CC_H;
  if (clear & I) values &= ~CC_I;
  if (clear & N) values &= ~CC_N;
  if (clear & Z) values &= ~CC_Z;
  if (clear & V) values &= ~CC_V;
  if (clear & C) values &= ~CC_C;

  if (set & H) values &= CC_H;
  if (set & I) values &= CC_I;
  if (set & N) values &= CC_N;
  if (set & Z) values &= CC_Z;
  if (set & V) values &= CC_V;
  if (set & C) values &= CC_C;

  return values;
}

Bits ccr_bits(Conditions values)
{
  Bits bits = {0};

  if (!(values & CC_H)) bits.clear |= H;
  if (!(values & CC_I)) bits.clear |= I;
  if (!(values & CC_N)) bits.clear |= N;
  if (!(values & CC_Z)) bits.clear |= Z;
  if (!(values & CC_V)) bits.clear |= V;
  if (!(values & CC_C)) bits.clear |= C;

  if (!(values & ~CC_H)) bits.set |= H;
  if (!(values & ~CC_I)) bits.set |= I;
  if (!(values & ~CC_N)) bits.set |= N;
  if (!(values & ~CC_Z)) bits.set |= Z;
  if (!(values & ~CC_V)) bits.set |= V;
  if (!(values & ~CC_C)) bits.set |= C;

  return bits;
}

Conditions keep_conditions(Conditions values, int keeps)
{
  if (!(keeps & H)) values |= ((values & CC_H) >> H) | ((values & ~CC_H) << H);
  if (!(keeps & I)) values |= ((values & CC_I) >> I) | ((values & ~CC_I) << I);
  if (!(keeps & N)) values |= ((values & CC_N) >> N) | ((values & ~CC_N) << N);
  if (!(keeps & Z)) values |= ((values & CC_Z) >> Z) | ((values & ~CC_Z) << Z);
  if (!(keeps & V)) values |= ((values & CC_V) >> V) | ((values & ~CC_V) << V);
  if (!(keeps & C)) values |= ((values & CC_C) >> C) | ((values & ~CC_C) << C);
  return values;
}

Opcode branch_opcode(Conditions condition)
{
  if (!condition) {
    return OP_NONE;
  }
  if (condition == UINT64_MAX) {
    return OP_BRA;
  }
  for (Opcode op = OP_BHI; op <= OP_BLE; op++) {
    if (instructions[op].condition == condition) {
      return op;
    }
  }
  return INVALID_OPCODE;
}

Opcode simplify_branch(Opcode op, Conditions values)
{
  const Instruction *ins = &instructions[op];
  Conditions taken = values & ins->condition;
  if (!taken) {
    return OP_NONE;
  }
  if (taken == values) {
    return ins->flow == JXX ? OP_JMP : OP_BRA;
  }

  Opcode result = op;
  for (Opcode p = OP_BHI; p <= OP_BLE; p++) {
    int mask = instructions[p].read_mask;
    int current = instructions[result].read_mask;
    if (mask == current || (mask & ~current)) {
      continue;
    }
    if ((values & instructions[p].condition) == taken) {
      result = p;
    }
  }
  return ins->flow == JXX ? instructions[result].long_op : result;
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
