#ifndef INSTRUCTION_H
#define INSTRUCTION_H

#include <stdbool.h>
#include <stdint.h>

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

// Bit n: possible CCR value n.
typedef uint64_t Conditions;

#define CC_H UINT64_C(0xffffffff00000000)
#define CC_I UINT64_C(0xffff0000ffff0000)
#define CC_N UINT64_C(0xff00ff00ff00ff00)
#define CC_Z UINT64_C(0xf0f0f0f0f0f0f0f0)
#define CC_V UINT64_C(0xcccccccccccccccc)
#define CC_C UINT64_C(0xaaaaaaaaaaaaaaaa)

typedef struct {
  uint8_t clear;
  uint8_t set;
} Bits;

typedef struct {
  const char *name;
  int size[MODE_COUNT];
  int cycles[MODE_COUNT];
  int read_mask;
  int write_mask;
  Flow flow;
  int clear;  // CCR bits always cleared
  int set;    // CCR bits always set
  Opcode inverse;
  Opcode long_op;
  Conditions condition;
} Instruction;

extern const Instruction instructions[OP_COUNT];
Conditions ccr_values(int clear, int set);
Bits ccr_bits(Conditions values);
Conditions keep_conditions(Conditions values, int keeps);
Opcode branch_opcode(Conditions condition);
Opcode simplify_branch(Opcode op, Conditions values);
Opcode lookup_opcode(const char *name);
AddrMode address_mode(Opcode op, const char *operand);

#endif
