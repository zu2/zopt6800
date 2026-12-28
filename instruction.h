#ifndef INSTRUCTION_H
#define INSTRUCTION_H

#include <stdbool.h>

typedef enum {
  INVALID_OPCODE = -1,
  OP_NONE = 0,
  OP_LABEL,
  OP_NOP,
  OP_TAP,
  OP_TPA,
  OP_INX,
  OP_DEX,
  OP_CLV,
  OP_SEV,
  OP_CLC,
  OP_SEC,
  OP_CLI,
  OP_SEI,
  OP_SBA,
  OP_CBA,
  OP_TAB,
  OP_TBA,
  OP_DAA,
  OP_ABA,
  OP_BRA,
  OP_BHI,
  OP_BLS,
  OP_BCC,
  OP_BCS,
  OP_BNE,
  OP_BEQ,
  OP_BVC,
  OP_BVS,
  OP_BPL,
  OP_BMI,
  OP_BGE,
  OP_BLT,
  OP_BGT,
  OP_BLE,
  OP_TSX,
  OP_INS,
  OP_PULA,
  OP_PULB,
  OP_DES,
  OP_TXS,
  OP_PSHA,
  OP_PSHB,
  OP_RTS,
  OP_RTI,
  OP_WAI,
  OP_SWI,
  OP_NEGA,
  OP_COMA,
  OP_LSRA,
  OP_RORA,
  OP_ASRA,
  OP_ASLA,
  OP_ROLA,
  OP_DECA,
  OP_INCA,
  OP_TSTA,
  OP_CLRA,
  OP_NEGB,
  OP_COMB,
  OP_LSRB,
  OP_RORB,
  OP_ASRB,
  OP_ASLB,
  OP_ROLB,
  OP_DECB,
  OP_INCB,
  OP_TSTB,
  OP_CLRB,
  OP_NEG,
  OP_COM,
  OP_LSR,
  OP_ROR,
  OP_ASR,
  OP_ASL,
  OP_ROL,
  OP_DEC,
  OP_INC,
  OP_TST,
  OP_JMP,
  OP_CLR,
  OP_SUBA,
  OP_CMPA,
  OP_SBCA,
  OP_ANDA,
  OP_BITA,
  OP_LDAA,
  OP_EORA,
  OP_ADCA,
  OP_ORAA,
  OP_ADDA,
  OP_CPX,
  OP_BSR,
  OP_LDS,
  OP_STAA,
  OP_STS,
  OP_JSR,
  OP_SUBB,
  OP_CMPB,
  OP_SBCB,
  OP_ANDB,
  OP_BITB,
  OP_LDAB,
  OP_EORB,
  OP_ADCB,
  OP_ORAB,
  OP_ADDB,
  OP_LDX,
  OP_STAB,
  OP_STX,
  OP_JHI,
  OP_JLS,
  OP_JCC,
  OP_JCS,
  OP_JNE,
  OP_JEQ,
  OP_JVC,
  OP_JVS,
  OP_JPL,
  OP_JMI,
  OP_JGE,
  OP_JLT,
  OP_JGT,
  OP_JLE,
  OP_BYTE,
  OP_WORD,
  OP_DS,
  OP_ASCII,
  OP_ORG,
  OP_EQU,
  OP_EXPORT,
  OP_ABS,
  OP_CODE,
  OP_DATA,
  OP_BSS,
  OP_DISCARD,
  OP_COMMON,
  OP_ZP,
  OP_LITERAL,
  OP_COMMONDATA,
  OP_BUFFERS,
  OP_SETCPU,
  OP_COUNT
} Opcode;

typedef enum {
  INVALID_MODE = -1,
  INHERENT, IMMEDIATE, DIRECT, INDEXED, EXTENDED, RELATIVE, MODE_COUNT
} AddrMode;

typedef enum {
  NORMAL, BXX, JXX, JUMP, CALL, RETURN, INTERRUPT, DIRECTIVE
} Flow;

enum {
  MEM = 1 << 14,
  A = 1 << 13,
  B = 1 << 12,
  XH = 1 << 11,
  XL = 1 << 10,
  SH = 1 << 9,
  SL = 1 << 8,

  X = XH | XL,
  S = SH | SL,

  H = 1 << 5,
  I = 1 << 4,
  N = 1 << 3,
  Z = 1 << 2,
  V = 1 << 1,
  C = 1 << 0,

  NZV = N | Z | V,
  NZVC = NZV | C,
  HNZVC = H | NZVC,
  CCR = HNZVC | I,
  ALL = A | B | X | S | CCR
};

typedef struct {
  const char *name;
  int size[MODE_COUNT];
  int cycles[MODE_COUNT];
  int read;
  int write;
  Flow flow;
  int clear;  // CCR bits always cleared
  int set;    // CCR bits always set
} Instruction;

typedef struct {
  int clear, set;
  unsigned branches;  // BHI/BLS, BGE/BLT, BGT/BLE
} Conditions;

extern const Instruction instructions[OP_COUNT];
Opcode invert_branch(Opcode op);
Opcode to_short_branch(Opcode op);
Opcode to_long_branch(Opcode op);
Opcode or_branch_conditions(Opcode lhs, Opcode rhs);
unsigned branch_bit(Opcode op);
unsigned known_conditions(const Conditions *c);
unsigned keep_branches(unsigned known, int keeps);
void keep_conditions(Conditions *c, int keeps);
bool record_conditions(Conditions *c, unsigned known);
Opcode simplify_branch(Opcode op, unsigned known);
Opcode lookup_opcode(const char *name);
AddrMode address_mode(Opcode op, const char *operand);

#endif
