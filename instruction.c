#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include "instruction.h"

// Both arrays use inherent, immediate, direct, indexed, extended, relative.
// WAI counts cycles up to the wait. Jxx counts the 5-byte form, not taken.
const Instruction instructions[OP_COUNT] = {
  //            name    size           cycles         read         write
  [OP_NOP]  = {"nop",  {1,0,0,0,0,0}, {2,0,0,0,0,0}, 0,           0},
  [OP_TAP]  = {"tap",  {1,0,0,0,0,0}, {2,0,0,0,0,0}, A,           CCR},
  [OP_TPA]  = {"tpa",  {1,0,0,0,0,0}, {2,0,0,0,0,0}, CCR,         A},
  [OP_INX]  = {"inx",  {1,0,0,0,0,0}, {4,0,0,0,0,0}, X,           X | Z},
  [OP_DEX]  = {"dex",  {1,0,0,0,0,0}, {4,0,0,0,0,0}, X,           X | Z},
  [OP_CLV]  = {"clv",  {1,0,0,0,0,0}, {2,0,0,0,0,0}, 0,           V},
  [OP_SEV]  = {"sev",  {1,0,0,0,0,0}, {2,0,0,0,0,0}, 0,           V},
  [OP_CLC]  = {"clc",  {1,0,0,0,0,0}, {2,0,0,0,0,0}, 0,           C},
  [OP_SEC]  = {"sec",  {1,0,0,0,0,0}, {2,0,0,0,0,0}, 0,           C},
  [OP_CLI]  = {"cli",  {1,0,0,0,0,0}, {2,0,0,0,0,0}, 0,           I},
  [OP_SEI]  = {"sei",  {1,0,0,0,0,0}, {2,0,0,0,0,0}, 0,           I},
  [OP_SBA]  = {"sba",  {1,0,0,0,0,0}, {2,0,0,0,0,0}, A | B,       A | NZVC},
  [OP_CBA]  = {"cba",  {1,0,0,0,0,0}, {2,0,0,0,0,0}, A | B,       NZVC},
  [OP_TAB]  = {"tab",  {1,0,0,0,0,0}, {2,0,0,0,0,0}, A,           B | NZV},
  [OP_TBA]  = {"tba",  {1,0,0,0,0,0}, {2,0,0,0,0,0}, B,           A | NZV},
  [OP_DAA]  = {"daa",  {1,0,0,0,0,0}, {2,0,0,0,0,0}, A | H | C,   A | NZVC},
  [OP_ABA]  = {"aba",  {1,0,0,0,0,0}, {2,0,0,0,0,0}, A | B,       A | HNZVC},
  [OP_BRA]  = {"bra",  {0,0,0,0,0,2}, {0,0,0,0,0,4}, 0,           0, JUMP},
  [OP_BHI]  = {"bhi",  {0,0,0,0,0,2}, {0,0,0,0,0,4}, C | Z,       0, BXX, OP_BLS},
  [OP_BLS]  = {"bls",  {0,0,0,0,0,2}, {0,0,0,0,0,4}, C | Z,       0, BXX, OP_BHI},
  [OP_BCC]  = {"bcc",  {0,0,0,0,0,2}, {0,0,0,0,0,4}, C,           0, BXX, OP_BCS},
  [OP_BCS]  = {"bcs",  {0,0,0,0,0,2}, {0,0,0,0,0,4}, C,           0, BXX, OP_BCC},
  [OP_BNE]  = {"bne",  {0,0,0,0,0,2}, {0,0,0,0,0,4}, Z,           0, BXX, OP_BEQ},
  [OP_BEQ]  = {"beq",  {0,0,0,0,0,2}, {0,0,0,0,0,4}, Z,           0, BXX, OP_BNE},
  [OP_BVC]  = {"bvc",  {0,0,0,0,0,2}, {0,0,0,0,0,4}, V,           0, BXX, OP_BVS},
  [OP_BVS]  = {"bvs",  {0,0,0,0,0,2}, {0,0,0,0,0,4}, V,           0, BXX, OP_BVC},
  [OP_BPL]  = {"bpl",  {0,0,0,0,0,2}, {0,0,0,0,0,4}, N,           0, BXX, OP_BMI},
  [OP_BMI]  = {"bmi",  {0,0,0,0,0,2}, {0,0,0,0,0,4}, N,           0, BXX, OP_BPL},
  [OP_BGE]  = {"bge",  {0,0,0,0,0,2}, {0,0,0,0,0,4}, N | V,       0, BXX, OP_BLT},
  [OP_BLT]  = {"blt",  {0,0,0,0,0,2}, {0,0,0,0,0,4}, N | V,       0, BXX, OP_BGE},
  [OP_BGT]  = {"bgt",  {0,0,0,0,0,2}, {0,0,0,0,0,4}, N | V | Z,   0, BXX, OP_BLE},
  [OP_BLE]  = {"ble",  {0,0,0,0,0,2}, {0,0,0,0,0,4}, N | V | Z,   0, BXX, OP_BGT},
  [OP_TSX]  = {"tsx",  {1,0,0,0,0,0}, {4,0,0,0,0,0}, S,           X},
  [OP_INS]  = {"ins",  {1,0,0,0,0,0}, {4,0,0,0,0,0}, S,           S},
  [OP_PULA] = {"pula", {1,0,0,0,0,0}, {4,0,0,0,0,0}, S,           A | S},
  [OP_PULB] = {"pulb", {1,0,0,0,0,0}, {4,0,0,0,0,0}, S,           B | S},
  [OP_DES]  = {"des",  {1,0,0,0,0,0}, {4,0,0,0,0,0}, S,           S},
  [OP_TXS]  = {"txs",  {1,0,0,0,0,0}, {4,0,0,0,0,0}, X,           S},
  [OP_PSHA] = {"psha", {1,0,0,0,0,0}, {4,0,0,0,0,0}, A | S,       S},
  [OP_PSHB] = {"pshb", {1,0,0,0,0,0}, {4,0,0,0,0,0}, B | S,       S},
  [OP_RTS]  = {"rts",  {1,0,0,0,0,0}, {5,0,0,0,0,0}, S,           S, RETURN},
  [OP_RTI]  = {"rti",  {1,0,0,0,0,0}, {10,0,0,0,0,0}, S,           ALL, RETURN},
  [OP_WAI]  = {"wai",  {1,0,0,0,0,0}, {9,0,0,0,0,0}, ALL,         S, INTERRUPT},
  [OP_SWI]  = {"swi",  {1,0,0,0,0,0}, {12,0,0,0,0,0}, ALL,         S | I, INTERRUPT},
  [OP_NEGA] = {"nega", {1,0,0,0,0,0}, {2,0,0,0,0,0}, A,           A | NZVC},
  [OP_COMA] = {"coma", {1,0,0,0,0,0}, {2,0,0,0,0,0}, A,           A | NZVC},
  [OP_LSRA] = {"lsra", {1,0,0,0,0,0}, {2,0,0,0,0,0}, A,           A | NZVC},
  [OP_RORA] = {"rora", {1,0,0,0,0,0}, {2,0,0,0,0,0}, A | C,       A | NZVC},
  [OP_ASRA] = {"asra", {1,0,0,0,0,0}, {2,0,0,0,0,0}, A,           A | NZVC},
  [OP_ASLA] = {"asla", {1,0,0,0,0,0}, {2,0,0,0,0,0}, A,           A | NZVC},
  [OP_ROLA] = {"rola", {1,0,0,0,0,0}, {2,0,0,0,0,0}, A | C,       A | NZVC},
  [OP_DECA] = {"deca", {1,0,0,0,0,0}, {2,0,0,0,0,0}, A,           A | NZV},
  [OP_INCA] = {"inca", {1,0,0,0,0,0}, {2,0,0,0,0,0}, A,           A | NZV},
  [OP_TSTA] = {"tsta", {1,0,0,0,0,0}, {2,0,0,0,0,0}, A,           NZVC},
  [OP_CLRA] = {"clra", {1,0,0,0,0,0}, {2,0,0,0,0,0}, 0,           A | NZVC},
  [OP_NEGB] = {"negb", {1,0,0,0,0,0}, {2,0,0,0,0,0}, B,           B | NZVC},
  [OP_COMB] = {"comb", {1,0,0,0,0,0}, {2,0,0,0,0,0}, B,           B | NZVC},
  [OP_LSRB] = {"lsrb", {1,0,0,0,0,0}, {2,0,0,0,0,0}, B,           B | NZVC},
  [OP_RORB] = {"rorb", {1,0,0,0,0,0}, {2,0,0,0,0,0}, B | C,       B | NZVC},
  [OP_ASRB] = {"asrb", {1,0,0,0,0,0}, {2,0,0,0,0,0}, B,           B | NZVC},
  [OP_ASLB] = {"aslb", {1,0,0,0,0,0}, {2,0,0,0,0,0}, B,           B | NZVC},
  [OP_ROLB] = {"rolb", {1,0,0,0,0,0}, {2,0,0,0,0,0}, B | C,       B | NZVC},
  [OP_DECB] = {"decb", {1,0,0,0,0,0}, {2,0,0,0,0,0}, B,           B | NZV},
  [OP_INCB] = {"incb", {1,0,0,0,0,0}, {2,0,0,0,0,0}, B,           B | NZV},
  [OP_TSTB] = {"tstb", {1,0,0,0,0,0}, {2,0,0,0,0,0}, B,           NZVC},
  [OP_CLRB] = {"clrb", {1,0,0,0,0,0}, {2,0,0,0,0,0}, 0,           B | NZVC},
  [OP_NEG]  = {"neg",  {0,0,0,2,3,0}, {0,0,0,7,6,0}, 0,           NZVC},
  [OP_COM]  = {"com",  {0,0,0,2,3,0}, {0,0,0,7,6,0}, 0,           NZVC},
  [OP_LSR]  = {"lsr",  {0,0,0,2,3,0}, {0,0,0,7,6,0}, 0,           NZVC},
  [OP_ROR]  = {"ror",  {0,0,0,2,3,0}, {0,0,0,7,6,0}, C,           NZVC},
  [OP_ASR]  = {"asr",  {0,0,0,2,3,0}, {0,0,0,7,6,0}, 0,           NZVC},
  [OP_ASL]  = {"asl",  {0,0,0,2,3,0}, {0,0,0,7,6,0}, 0,           NZVC},
  [OP_ROL]  = {"rol",  {0,0,0,2,3,0}, {0,0,0,7,6,0}, C,           NZVC},
  [OP_DEC]  = {"dec",  {0,0,0,2,3,0}, {0,0,0,7,6,0}, 0,           NZV},
  [OP_INC]  = {"inc",  {0,0,0,2,3,0}, {0,0,0,7,6,0}, 0,           NZV},
  [OP_TST]  = {"tst",  {0,0,0,2,3,0}, {0,0,0,7,6,0}, 0,           NZVC},
  [OP_JMP]  = {"jmp",  {0,0,0,2,3,0}, {0,0,0,4,3,0}, 0,           0, JUMP},
  [OP_CLR]  = {"clr",  {0,0,0,2,3,0}, {0,0,0,7,6,0}, 0,           NZVC},
  [OP_SUBA] = {"suba", {0,2,2,2,3,0}, {0,2,3,5,4,0}, A,           A | NZVC},
  [OP_CMPA] = {"cmpa", {0,2,2,2,3,0}, {0,2,3,5,4,0}, A,           NZVC},
  [OP_SBCA] = {"sbca", {0,2,2,2,3,0}, {0,2,3,5,4,0}, A | C,       A | NZVC},
  [OP_ANDA] = {"anda", {0,2,2,2,3,0}, {0,2,3,5,4,0}, A,           A | NZV},
  [OP_BITA] = {"bita", {0,2,2,2,3,0}, {0,2,3,5,4,0}, A,           NZV},
  [OP_LDAA] = {"ldaa", {0,2,2,2,3,0}, {0,2,3,5,4,0}, 0,           A | NZV},
  [OP_EORA] = {"eora", {0,2,2,2,3,0}, {0,2,3,5,4,0}, A,           A | NZV},
  [OP_ADCA] = {"adca", {0,2,2,2,3,0}, {0,2,3,5,4,0}, A | C,       A | HNZVC},
  [OP_ORAA] = {"oraa", {0,2,2,2,3,0}, {0,2,3,5,4,0}, A,           A | NZV},
  [OP_ADDA] = {"adda", {0,2,2,2,3,0}, {0,2,3,5,4,0}, A,           A | HNZVC},
  [OP_CPX]  = {"cpx",  {0,3,2,2,3,0}, {0,3,4,6,5,0}, X,           NZV},
  [OP_BSR]  = {"bsr",  {0,0,0,0,0,2}, {0,0,0,0,0,8}, S,           S, CALL},
  [OP_LDS]  = {"lds",  {0,3,2,2,3,0}, {0,3,4,6,5,0}, 0,           S | NZV},
  [OP_STAA] = {"staa", {0,0,2,2,3,0}, {0,0,4,6,5,0}, A,           NZV},
  [OP_STS]  = {"sts",  {0,0,2,2,3,0}, {0,0,5,7,6,0}, S,           NZV},
  [OP_JSR]  = {"jsr",  {0,0,0,2,3,0}, {0,0,0,8,9,0}, S,           S, CALL},
  [OP_SUBB] = {"subb", {0,2,2,2,3,0}, {0,2,3,5,4,0}, B,           B | NZVC},
  [OP_CMPB] = {"cmpb", {0,2,2,2,3,0}, {0,2,3,5,4,0}, B,           NZVC},
  [OP_SBCB] = {"sbcb", {0,2,2,2,3,0}, {0,2,3,5,4,0}, B | C,       B | NZVC},
  [OP_ANDB] = {"andb", {0,2,2,2,3,0}, {0,2,3,5,4,0}, B,           B | NZV},
  [OP_BITB] = {"bitb", {0,2,2,2,3,0}, {0,2,3,5,4,0}, B,           NZV},
  [OP_LDAB] = {"ldab", {0,2,2,2,3,0}, {0,2,3,5,4,0}, 0,           B | NZV},
  [OP_EORB] = {"eorb", {0,2,2,2,3,0}, {0,2,3,5,4,0}, B,           B | NZV},
  [OP_ADCB] = {"adcb", {0,2,2,2,3,0}, {0,2,3,5,4,0}, B | C,       B | HNZVC},
  [OP_ORAB] = {"orab", {0,2,2,2,3,0}, {0,2,3,5,4,0}, B,           B | NZV},
  [OP_ADDB] = {"addb", {0,2,2,2,3,0}, {0,2,3,5,4,0}, B,           B | HNZVC},
  [OP_LDX]  = {"ldx",  {0,3,2,2,3,0}, {0,3,4,6,5,0}, 0,           X | NZV},
  [OP_STAB] = {"stab", {0,0,2,2,3,0}, {0,0,4,6,5,0}, B,           NZV},
  [OP_STX]  = {"stx",  {0,0,2,2,3,0}, {0,0,5,7,6,0}, X,           NZV},
  [OP_JHI]  = {"jhi",  {0,0,0,0,0,5}, {0,0,0,0,0,4}, C | Z,       0, JXX, OP_JLS},
  [OP_JLS]  = {"jls",  {0,0,0,0,0,5}, {0,0,0,0,0,4}, C | Z,       0, JXX, OP_JHI},
  [OP_JCC]  = {"jcc",  {0,0,0,0,0,5}, {0,0,0,0,0,4}, C,           0, JXX, OP_JCS},
  [OP_JCS]  = {"jcs",  {0,0,0,0,0,5}, {0,0,0,0,0,4}, C,           0, JXX, OP_JCC},
  [OP_JNE]  = {"jne",  {0,0,0,0,0,5}, {0,0,0,0,0,4}, Z,           0, JXX, OP_JEQ},
  [OP_JEQ]  = {"jeq",  {0,0,0,0,0,5}, {0,0,0,0,0,4}, Z,           0, JXX, OP_JNE},
  [OP_JVC]  = {"jvc",  {0,0,0,0,0,5}, {0,0,0,0,0,4}, V,           0, JXX, OP_JVS},
  [OP_JVS]  = {"jvs",  {0,0,0,0,0,5}, {0,0,0,0,0,4}, V,           0, JXX, OP_JVC},
  [OP_JPL]  = {"jpl",  {0,0,0,0,0,5}, {0,0,0,0,0,4}, N,           0, JXX, OP_JMI},
  [OP_JMI]  = {"jmi",  {0,0,0,0,0,5}, {0,0,0,0,0,4}, N,           0, JXX, OP_JPL},
  [OP_JGE]  = {"jge",  {0,0,0,0,0,5}, {0,0,0,0,0,4}, N | V,       0, JXX, OP_JLT},
  [OP_JLT]  = {"jlt",  {0,0,0,0,0,5}, {0,0,0,0,0,4}, N | V,       0, JXX, OP_JGE},
  [OP_JGT]  = {"jgt",  {0,0,0,0,0,5}, {0,0,0,0,0,4}, N | V | Z,   0, JXX, OP_JLE},
  [OP_JLE]  = {"jle",  {0,0,0,0,0,5}, {0,0,0,0,0,4}, N | V | Z,   0, JXX, OP_JGT},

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

Opcode lookup(const char *name)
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
  return OP_NONE;
}

static int direct_address(const char *p)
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

static AddrMode address_mode(const Instruction *ins, const char *operand)
{
  if (!*operand) {
    return INHERENT;
  }
  if (*operand == '#') {
    return IMMEDIATE;
  }

  size_t len = strlen(operand);
  if (len > 2 && !strcasecmp(operand + len - 2, ",x")) {
    return INDEXED;
  }
  if (ins->size[RELATIVE]) {
    return RELATIVE;
  }
  if (ins->size[DIRECT] && direct_address(operand)) {
    return DIRECT;
  }
  return EXTENDED;
}

Decoded decode(Opcode op, const char *operand, int lineno)
{
  Decoded d = {0};

  d.op = op;
  const Instruction *ins = &instructions[op];
  d.mode = address_mode(ins, operand);
  d.size = ins->size[d.mode];
  if (!d.size) {
    fprintf(stderr, "line %d: invalid addressing mode: %s %s\n",
            lineno, ins->name, operand);
    exit(1);
  }

  d.cycles = ins->cycles[d.mode];
  d.taken_cycles = d.cycles;
  if (ins->flow == JXX) {
    d.taken_cycles += instructions[OP_JMP].cycles[EXTENDED];
  }
  d.read = ins->read;
  d.write = ins->write;
  if (d.mode == INDEXED) {
    d.read |= X;
  }
  return d;
}
