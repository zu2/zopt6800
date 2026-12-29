#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <ctype.h>
#include <errno.h>
#include <getopt.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>
#include "instruction.h"

typedef enum {
  MODE_OPTIMIZE,
  MODE_DUMP,
  MODE_DUMP_REGISTERS,
  MODE_LINT,
} Mode;

static Mode mode = MODE_OPTIMIZE;
static bool move_tsx = true;

typedef struct Line Line;
typedef struct Call Call;

typedef enum {
  BASE_NONE,
  BASE_SYMBOL,
  BASE_SP,
  BASE_X,
} ExprBase;

typedef struct {
  const char *symbol;
  size_t len;
  uint16_t value;
  ExprBase base;
} WordExpr;

typedef enum {
  BYTE_NONE,
  BYTE_VALUE,
  BYTE_HIGH,
  BYTE_LOW,
} BytePart;

typedef struct {
  WordExpr word;
  BytePart part;
} ByteExpr;

typedef struct {
  WordExpr addr;
  int size;
} MemoryRange;

typedef struct {
  enum { SAVE_NONE, SAVE_REG, SAVE_MEM, SAVE_UNKNOWN } kind;
  int reg;
  MemoryRange memory;
} Saved;

#define MAX_MEMORY 32
#define MAX_VALUES (MAX_MEMORY + 24)

typedef unsigned ValueId;

typedef struct {
  ByteExpr expr;
  Bits bits;
} Value;

typedef struct {
  ValueId high, low; // high == 0 for a byte
} Operand;

typedef struct {
  WordExpr addr;
  ValueId value;
} Memory;

enum { RA, RB, RXH, RXL, RSH, RSL, N_VALUE, Z_HIGH, Z_LOW,
       CMP_LH, CMP_LL, CMP_RH, CMP_RL, REF_COUNT };

typedef struct {
  ValueId refs[REF_COUNT];
  Value values[MAX_VALUES];
  unsigned nvalues;
  Memory memory[MAX_MEMORY];
  unsigned nmemory;
  Conditions conditions;
  Opcode cmp;
  int cmp_flags;
} Registers;

static const Registers initial_registers = {
  .refs = {1, 2, 3, 4, 5, 6},
  .nvalues = 6,
  .conditions = UINT64_MAX,
};

struct Line {
  // Line list
  Line *prev;
  Line *next;

  // Input
  int lineno;
  bool unsupported;
  bool locked;

  // Instruction and operands
  Opcode op;
  AddrMode mode;
  char *label;
  char *operand;
  char *comment;

  // Branch targets and label references
  Line *target;
  Line *export_line;
  int branch_count;
  bool has_other_refs;

  // Forward register analysis
  bool entry;    // Control can enter with unknown register values
  bool reached;  // Label reached by register analysis
  Registers before;
  int changes;   // Registers, flags and memory that may change

  // Backward liveness analysis
  int live;  // Registers and flags live after execution

  // Instruction replacement
  int dirty;  // Registers and flags that may differ on entry
  Opcode replacement;

  // Consecutive labels
  Line *representative;  // L1: L2: -> L2

  // JMP chains: L1: JMP L2 / L2: JMP L3
  bool visited;
  Line *jump_target;   // L1 -> L2
  Line *final_target;  // L1 -> L3

  // Calling convention checks
  const Call *call;  // Convention of an exported label
  Saved saved;       // Backward tracking for keeps
};

typedef struct {
  Line *head;
  Line *tail;
} Program;

static char *read_input(FILE *fp, const char *path)
{
  char *buf;
  size_t len;
  FILE *out = open_memstream(&buf, &len);
  if (!out) {
    perror("open_memstream");
    exit(1);
  }

  char block[4096];
  size_t n;

  while ((n = fread(block, 1, sizeof(block), fp)) > 0) {
    if (fwrite(block, 1, n, out) != n) {
      perror("open_memstream");
      exit(1);
    }
  }
  if (ferror(fp)) {
    perror(path);
    exit(1);
  }
  if (fclose(out) == EOF) {
    perror("fclose");
    exit(1);
  }
  return buf;
}

static char *skip_space(char *p)
{
  return p + strspn(p, " \t");
}

static char *skip_string(char *p, int lineno)
{
  char delimiter = *p;

  p++;
  while (*p && *p != delimiter) {
    p++;
  }
  if (!*p) {
    fprintf(stderr, "line %d: missing closing %c\n", lineno, delimiter);
    exit(1);
  }
  return p + 1;
}

static void parse_operand(Line *line, char *p)
{
  if (!*p) {
    return;
  }

  char *start = p;
  char *end;

  if (line->op == OP_ASCII) {
    end = skip_string(p, line->lineno);
    p = skip_space(end);
  } else {
    end = p;
  }

  while (*p && *p != ';') {
    if (p != end) {
      line->unsupported = true;
    }
    if (*p == '\'') {
      end = skip_string(p, line->lineno);
    } else {
      end = p + strcspn(p, " \t';");
    }
    p = skip_space(end);
  }

  line->operand = strndup(start, end - start);
  line->comment = p;
  if (!strcasecmp(line->operand, ",x")) {
    line->unsupported = true;
  }
  if (line->unsupported) {
    fprintf(stderr, "line %d: warning: unsupported operand: %s\n",
            line->lineno, line->operand);
  }
}

static Line *new_line(int lineno)
{
  Line *line = calloc(1, sizeof(Line));

  line->lineno = lineno;
  line->label = "";
  line->operand = "";
  line->comment = "";
  return line;
}

static Line *parse_line(char *text, int lineno)
{
  Line *first = new_line(lineno);
  Line *line = first;
  char *p = skip_space(text);

  while (*p && *p != ';') {
    if (line->op == OP_LABEL) {
      line->next = new_line(lineno);
      line->next->prev = line;
      line = line->next;
    }

    char *start = p;
    p += strcspn(p, " \t:;");
    char *word = strndup(start, p - start);
    p = skip_space(p);

    if (*p == ':' && *word) {
      line->op = OP_LABEL;
      line->label = word;
      p = skip_space(p + 1);
      continue;
    }

    Opcode op = lookup_opcode(word);
    if (op == OP_EQU) {
      fprintf(stderr, "line %d: missing symbol before %s\n", lineno, word);
      exit(1);
    }

    // name equ value
    if (op == INVALID_OPCODE) {
      size_t len = strcspn(p, " \t;");
      char *equ = strndup(p, len);
      if (lookup_opcode(equ) != OP_EQU) {
        fprintf(stderr, "line %d: unknown instruction: %s\n", lineno, word);
        exit(1);
      }
      line->label = word;
      word = equ;
      op = OP_EQU;
      p = skip_space(p + len);
    }

    free(word);
    line->op = op;
    parse_operand(line, p);
    if (line->unsupported || instructions[op].flow == DIRECTIVE) {
      return first;
    }

    line->mode = address_mode(op, line->operand);
    if (line->mode == INVALID_MODE) {
      fprintf(stderr, "line %d: invalid addressing mode: %s %s\n",
              lineno, instructions[op].name, line->operand);
      exit(1);
    }
    return first;
  }

  line->comment = p;
  return first;
}

static void append_line(Program *prog, Line *line)
{
  line->prev = prog->tail;
  line->next = NULL;
  if (prog->tail) {
    prog->tail->next = line;
  } else {
    prog->head = line;
  }
  prog->tail = line;
}

static char *next_line(char **input)
{
  char *text = *input;
  char *p = text + strcspn(text, "\r\n");
  if (*p == '\r') {
    *p++ = '\0';
  }
  if (*p == '\n') {
    *p++ = '\0';
  }
  *input = p;
  return text;
}

static Program read_lines(char *p)
{
  Program prog = {0};
  int lineno = 1;

  while (*p) {
    char *text = next_line(&p);
    Line *line = parse_line(text, lineno++);
    while (line) {
      Line *next = line->next;
      append_line(&prog, line);
      line = next;
    }
  }
  return prog;
}

#define MAX_RULE_PASSES 8

typedef struct RuleLine RuleLine;
struct RuleLine {
  RuleLine *next;
  int lineno;
  Opcode op;
  char *operand;
};

typedef struct {
  RuleLine *head;
  RuleLine *tail;
} RulePart;

typedef struct Rule Rule;
struct Rule {
  Rule *next;
  const char *path;
  int lineno;
  RulePart pattern;
  RulePart replacement;
};

typedef struct {
  const char *start;
  size_t len;
} Capture;

static void rule_error(Rule *rule, int lineno, const char *message)
{
  fprintf(stderr, "%s:%d: %s (rule at line %d)\n",
          rule->path, lineno, message, rule->lineno);
  exit(1);
}

static char *read_rule_line(char **input, int *lineno)
{
  while (**input) {
    (*lineno)++;
    char *p = skip_space(next_line(input));
    if (*p == '#') {
      continue;
    }
    size_t len = strlen(p);
    while (len && (p[len - 1] == ' ' || p[len - 1] == '\t')) {
      p[--len] = '\0';
    }
    return p;
  }
  return NULL;
}

static void add_rule_line(Rule *rule, RulePart *part, char *p, int lineno, bool *bound)
{
  size_t len = strcspn(p, " \t");
  char *word = strndup(p, len);
  Opcode op = lookup_opcode(word);
  free(word);
  if (op == INVALID_OPCODE || instructions[op].flow == DIRECTIVE) {
    rule_error(rule, lineno, "expected instruction");
  }

  char *operand = skip_space(p + len);
  if (strpbrk(operand, " \t;") || !strcasecmp(operand, ",x")) {
    rule_error(rule, lineno, "invalid operand");
  }
  char *var = strchr(operand, '%');
  if (var) {
    if (var[1] < '1' || var[1] > '9' || strchr(var + 2, '%')) {
      rule_error(rule, lineno, "expected one variable per operand");
    }
    int n = var[1] - '0';
    if (part == &rule->pattern) {
      bound[n] = true;
    } else if (!bound[n]) {
      rule_error(rule, lineno, "undefined variable");
    }
  }
  if (!var && address_mode(op, operand) == INVALID_MODE) {
    rule_error(rule, lineno, "invalid addressing mode");
  }
  RuleLine *line = calloc(1, sizeof(RuleLine));
  line->lineno = lineno;
  line->op = op;
  line->operand = operand;
  if (part->tail) {
    part->tail->next = line;
  } else {
    part->head = line;
  }
  part->tail = line;
}

struct Call {
  Call *next;
  const char *name;
  int in;
  int out;
  int keeps;
};

static const char *noalias_prefix;
static Call *calls;
static Call *default_call;

static char *skip_symbol(char *p)
{
  unsigned char c = *p;
  if (!isalpha(c) && c != '_' && c < 128) {
    return p;
  }
  do {
    c = *++p;
  } while (isalnum(c) || c == '_' || c == '\'' || c >= 128);
  return p;
}

static Call *find_call(const char *name)
{
  for (Call *c = calls; c; c = c->next) {
    if (!strcmp(c->name, name)) {
      return c;
    }
  }
  return NULL;
}

static bool parse_call(Call *call, char *p)
{
  const char *sep = " \t,";
  int *list = NULL;
  bool empty = false;

  call->in = call->out = call->keeps = -1;
  for (char *word = strtok(p, sep); word; word = strtok(NULL, sep)) {
    int *field = NULL;
    if (!strcmp(word, "in")) {
      field = &call->in;
    } else if (!strcmp(word, "out")) {
      field = &call->out;
    } else if (!strcmp(word, "keeps")) {
      field = &call->keeps;
    }
    if (field) {
      if (empty || *field != -1) {
        return false;
      }
      list = field;
      *list = 0;
      empty = true;
      continue;
    }
    if (!list) {
      return false;
    }
    if (!strcmp(word, "none")) {
      if (!empty) {
        return false;
      }
      list = NULL;
    } else if (*word == '@') {
      // Accept memory names without tracking their values.
      if (!word[1] || *skip_symbol(word + 1)) {
        return false;
      }
    } else {
      int bit;
      if (word[1]) {
        return false;
      }
      switch (*word) {
      case 'A': bit = A; break;
      case 'B': bit = B; break;
      case 'X': bit = X; break;
      case 'H': bit = H; break;
      case 'N': bit = N; break;
      case 'Z': bit = Z; break;
      case 'V': bit = V; break;
      case 'C': bit = C; break;
      default: return false;
      }
      if (*list & bit) {
        return false;
      }
      *list |= bit;
    }
    empty = false;
  }
  if (call->keeps == -1) {
    call->keeps = 0;
  }
  return !empty && call->in != -1 && call->out != -1 && !(call->out & call->keeps);
}

static bool read_call(char *p)
{
  char *name = skip_space(p);
  char *end = skip_symbol(name);
  if (end == name || (*end != ' ' && *end != '\t')) {
    return false;
  }
  *end++ = '\0';
  Call *call = calloc(1, sizeof(Call));
  call->name = name;
  if (!parse_call(call, end)) {
    return false;
  }
  if (!strcmp(name, "default")) {
    if (default_call) {
      return false;
    }
    default_call = call;
  } else {
    if (find_call(name)) {
      return false;
    }
    call->next = calls;
    calls = call;
  }
  return true;
}

static void read_directive(char *p, const char *path, int lineno)
{
  if (!strncmp(p, ";@noalias", 9) && (!p[9] || p[9] == ' ' || p[9] == '\t')) {
    char *prefix = skip_space(p + 9);
    size_t len = strlen(prefix);
    if (noalias_prefix || len < 3 || prefix[0] != '"' || prefix[len - 1] != '"'
        || skip_symbol(prefix + 1) != prefix + len - 1) {
      fprintf(stderr, "%s:%d: invalid noalias directive\n", path, lineno);
      exit(1);
    }
    prefix[len - 1] = '\0';
    noalias_prefix = prefix + 1;
    return;
  }
  if (!strncmp(p, ";@call", 6) && (p[6] == ' ' || p[6] == '\t')) {
    if (!read_call(p + 6)) {
      fprintf(stderr, "%s:%d: invalid call directive\n", path, lineno);
      exit(1);
    }
    return;
  }
  char *directive = strtok(p, " \t");
  char *value = strtok(NULL, " \t");
  if (!strcmp(directive, ";@move-tsx") && value && !strtok(NULL, " \t")) {
    if (!strcmp(value, "on")) {
      move_tsx = true;
      return;
    }
    if (!strcmp(value, "off")) {
      move_tsx = false;
      return;
    }
  }
  fprintf(stderr, "%s:%d: invalid flag directive\n", path, lineno);
  exit(1);
}

static Rule *read_rule_file(const char *path)
{
  FILE *fp = fopen(path, "r");
  if (!fp) {
    perror(path);
    exit(1);
  }

  char *input = read_input(fp, path);
  fclose(fp);

  Rule *head = NULL;
  Rule **next = &head;
  int lineno = 0;
  char *p;
  while ((p = read_rule_line(&input, &lineno))) {
    if (!*p) {
      continue;
    }

    if (!strncmp(p, ";@", 2)) {
      read_directive(p, path, lineno);
      continue;
    }

    Rule *rule = calloc(1, sizeof(Rule));
    rule->path = path;
    rule->lineno = lineno;
    bool bound[10] = {false};
    while (strcmp(p, "=")) {
      add_rule_line(rule, &rule->pattern, p, lineno, bound);
      p = read_rule_line(&input, &lineno);
      if (!p || !*p) {
        rule_error(rule, lineno, "expected '='");
      }
    }
    if (!rule->pattern.head) {
      rule_error(rule, lineno, "empty pattern");
    }

    while ((p = read_rule_line(&input, &lineno)) && *p) {
      add_rule_line(rule, &rule->replacement, p, lineno, bound);
    }
    *next = rule;
    next = &rule->next;
  }
  return head;
}

static bool match_operand(const char *pattern, const char *operand, Capture *vars)
{
  const char *p = strchr(pattern, '%');
  if (!p) {
    return !strcmp(pattern, operand);
  }

  size_t prefix = p - pattern;
  size_t suffix = strlen(p + 2);
  size_t len = strlen(operand);
  if (len <= prefix + suffix || strncmp(pattern, operand, prefix)
      || strcmp(p + 2, operand + len - suffix)) {
    return false;
  }

  Capture *v = &vars[p[1] - '0'];
  operand += prefix;
  len -= prefix + suffix;
  if (v->start) {
    return v->len == len && !strncmp(v->start, operand, len);
  }
  *v = (Capture){operand, len};
  return true;
}

static char *expand_operand(char *operand, Capture *vars)
{
  char *p = strchr(operand, '%');
  if (!p) {
    return operand;
  }

  Capture v = vars[p[1] - '0'];
  size_t prefix = p - operand;
  char *buf = malloc(prefix + v.len + strlen(p + 2) + 1);
  if (!buf) {
    perror("malloc");
    exit(1);
  }
  memcpy(buf, operand, prefix);
  memcpy(buf + prefix, v.start, v.len);
  strcpy(buf + prefix + v.len, p + 2);
  return buf;
}

static bool apply_rules(Program *prog, Rule *rules)
{
  bool changed = false;
  Program result = {0};
  Line *line = prog->head;
  while (line) {
    Rule *rule;
    Line *end = NULL;
    Capture vars[10];
    for (rule = rules; rule; rule = rule->next) {
      memset(vars, 0, sizeof(vars));
      end = line;
      RuleLine *p = rule->pattern.head;
      while (p && end && !end->locked && !end->unsupported
             && p->op == end->op && strncmp(end->comment, ";@", 2)
             && match_operand(p->operand, end->operand, vars)) {
        p = p->next;
        end = end->next;
      }
      if (!p) {
        break;
      }
    }
    if (!rule) {
      Line *next = line->next;
      append_line(&result, line);
      line = next;
      continue;
    }

    changed = true;
    for (RuleLine *p = rule->replacement.head; p; p = p->next) {
      Line *out = new_line(line->lineno);
      out->operand = expand_operand(p->operand, vars);
      out->op = p->op;
      out->mode = address_mode(out->op, out->operand);
      if (out->mode == INVALID_MODE || !strcasecmp(out->operand, ",x")) {
        fprintf(stderr, "line %d: invalid addressing mode: %s %s\n",
                out->lineno, instructions[out->op].name, out->operand);
        rule_error(rule, p->lineno, "invalid replacement");
      }
      append_line(&result, out);
    }
    while (line != end) {
      if (*line->comment) {
        Line *out = new_line(line->lineno);
        out->comment = line->comment;
        append_line(&result, out);
      }
      line = line->next;
    }
  }
  *prog = result;
  return changed;
}

static void mark_locked_lines(Line *line)
{
  int off_line = 0;

  for (; line; line = line->next) {
    line->locked = off_line != 0;
    if (line->op != OP_NONE) {
      continue;
    }
    char *p = line->comment;
    if (strncmp(p, ";@opt", 5) || (p[5] && p[5] != ' ' && p[5] != '\t')) {
      continue;
    }

    p = skip_space(p + 5);
    if (!strncmp(p, "off", 3) && !*skip_space(p + 3)) {
      if (off_line) {
        fprintf(stderr, "line %d: nested ;@opt off\n", line->lineno);
        exit(1);
      }
      off_line = line->lineno;
      line->locked = true;
    } else if (!strncmp(p, "on", 2) && !*skip_space(p + 2)) {
      if (!off_line) {
        fprintf(stderr, "line %d: unexpected ;@opt on\n", line->lineno);
        exit(1);
      }
      off_line = 0;
    } else {
      fprintf(stderr, "line %d: expected ;@opt off or ;@opt on\n", line->lineno);
      exit(1);
    }
  }
  if (off_line) {
    fprintf(stderr, "line %d: missing ;@opt on\n", off_line);
    exit(1);
  }
}

static int compare_labels(const void *a, const void *b)
{
  Line *const *left = a;
  Line *const *right = b;

  return strcmp((*left)->label, (*right)->label);
}

static int compare_label_name(const void *name, const void *entry)
{
  Line *const *label = entry;

  return strcmp(name, (*label)->label);
}

static bool is_resolvable_label(Line *line)
{
  return line->op == OP_LABEL && !*skip_symbol(line->label);
}

static void resolve_reference(Line *line, Line *label)
{
  Flow flow = instructions[line->op].flow;

  if (line->op == OP_EXPORT) {
    label->export_line = line;
  } else if (flow == BXX || flow == JXX || flow == JUMP) {
    line->target = label;
    label->branch_count++;
  } else {
    label->has_other_refs = true;
  }
}

static void mark_references(Line *line, Line **labels, size_t count)
{
  char *p = line->operand;
  while (*p) {
    if (*p == '\'') {
      p = skip_string(p, line->lineno);
      continue;
    }
    if (*p == '$' || isdigit((unsigned char)*p)) {
      p++;
      while (isalnum((unsigned char)*p)) {
        p++;
      }
      continue;
    }
    if (*p == ',' && line->mode == INDEXED && !strcasecmp(p, ",x")) {
      break;
    }

    char *end = skip_symbol(p);
    if (end == p) {
      p++;
      continue;
    }
    char saved = *end;
    *end = '\0';
    Line **found = bsearch(p, labels, count, sizeof(*labels), compare_label_name);
    *end = saved;
    if (found) {
      if (p == line->operand && !*end && !line->unsupported) {
        resolve_reference(line, *found);
      } else {
        (*found)->has_other_refs = true;
      }
    }
    p = end;
  }
}

static void resolve_labels(Line *head)
{
  size_t count = 0;
  for (Line *line = head; line; line = line->next) {
    line->target = NULL;
    line->branch_count = 0;
    line->has_other_refs = false;
    line->export_line = NULL;
    if (is_resolvable_label(line)) {
      count++;
    }
  }
  if (!count) {
    return;
  }

  Line **labels = calloc(count, sizeof(*labels));
  if (!labels) {
    perror("calloc");
    exit(1);
  }
  size_t n = 0;
  for (Line *line = head; line; line = line->next) {
    if (is_resolvable_label(line)) {
      labels[n++] = line;
    }
  }
  qsort(labels, count, sizeof(*labels), compare_labels);
  for (size_t i = 1; i < count; i++) {
    if (!compare_labels(&labels[i - 1], &labels[i])) {
      Line *a = labels[i - 1];
      Line *b = labels[i];
      Line *later = a->lineno > b->lineno ? a : b;
      fprintf(stderr, "line %d: duplicate label: %s\n", later->lineno, later->label);
      exit(1);
    }
  }

  for (Line *line = head; line; line = line->next) {
    if (line->op != OP_ASCII) {
      mark_references(line, labels, count);
    }
  }
  free(labels);
}

static bool lint_call(const Line *line)
{
  const Call *rule = find_call(line->operand);
  const char *p = line->comment;
  if (strncmp(p, ";@call", 6) || (p[6] && p[6] != ' ' && p[6] != '\t')) {
    if (!rule) {
      fprintf(stderr, "line %d: warning: missing @call for %s\n", line->lineno, line->operand);
    }
    return true;
  }

  Call call = {0};
  char *args = strdup(p + 6);
  if (!args) {
    perror("strdup");
    exit(1);
  }
  bool valid = parse_call(&call, args);
  free(args);
  if (!valid) {
    fprintf(stderr, "line %d: invalid @call for %s\n", line->lineno, line->operand);
    return false;
  }

  if (!rule) {
    Call *c = malloc(sizeof(Call));
    if (!c) {
      perror("malloc");
      exit(1);
    }
    *c = call;
    c->name = line->operand;
    c->next = calls;
    calls = c;
  } else if (rule->in != call.in || rule->out != call.out || rule->keeps != call.keeps) {
    fprintf(stderr, "line %d: warning: conflicting @call for %s\n", line->lineno, line->operand);
  }
  return true;
}

static int collect_calls(Line *head)
{
  bool code = false;
  int status = 0;
  for (Line *line = head; line; line = line->next) {
    switch (line->op) {
    case OP_CODE:
      code = true;
      break;
    case OP_ABS:
    case OP_DATA:
    case OP_BSS:
    case OP_DISCARD:
    case OP_COMMON:
    case OP_ZP:
    case OP_LITERAL:
    case OP_COMMONDATA:
    case OP_BUFFERS:
      code = false;
      break;
    case OP_LABEL:
      if (code && line->export_line) {
        if (!lint_call(line->export_line)) {
          status = 1;
          break;
        }
        line->call = find_call(line->label);
      }
      break;
    default:
      break;
    }
  }
  return status;
}

static const struct {
  int mask;
  char name;
} register_names[] = {
  {A, 'A'},
  {B, 'B'},
  {X, 'X'},
  {S, 'S'},
  {H, 'H'},
  {I, 'I'},
  {N, 'N'},
  {Z, 'Z'},
  {V, 'V'},
  {C, 'C'},
};

static void dump_register_mask(FILE *fp, int mask)
{
  for (size_t i = 0; i < sizeof(register_names) / sizeof(register_names[0]); i++) {
    if (mask & register_names[i].mask) {
      fputc(register_names[i].name, fp);
    }
  }
}

static int registers_read(const Line *line)
{
  return instructions[line->op].read_mask | (line->mode == INDEXED ? X : 0);
}

static void dump(Line *line)
{
  static const char *modes[] = {"inh", "imm", "dir", "idx", "ext", "rel"};
  static const char *flows[] = {"normal", "bxx", "jxx", "jump", "call", "return", "interrupt"};

  for (; line; line = line->next) {
    const Instruction *ins = &instructions[line->op];
    printf("%d|%s|%s|%s|%s", line->lineno, line->label,
           ins->name, line->operand, line->comment);

    if (ins->flow == DIRECTIVE) {
      printf("|%s", ins->name);
    } else if (line->op != OP_NONE && line->op != OP_LABEL && !line->unsupported) {
      AddrMode mode = line->mode;
      printf("|%s|%s|%d|%d", ins->name, modes[mode], ins->size[mode], ins->cycles[mode]);
      if (ins->flow == JXX) {
        printf("/%d", ins->cycles[mode] + instructions[OP_JMP].cycles[EXTENDED]);
      }
      putchar('|');
      dump_register_mask(stdout, registers_read(line));
      putchar('|');
      dump_register_mask(stdout, ins->write_mask);
      printf("|%s", flows[ins->flow]);
      if (ins->flow == BXX || ins->flow == JXX) {
        printf("|%s", instructions[ins->inverse].name);
      }
    }
    if (line->export_line) {
      printf("|exported");
    }
    if (line->target) {
      printf("|target=%d:%s", line->target->lineno, line->target->label);
    }
    if (line->branch_count) {
      printf("|branches=%d", line->branch_count);
    }
    if (line->has_other_refs) {
      printf("|referenced");
    }
    if (line->locked) {
      printf("|locked");
    }
    putchar('\n');
  }
}

// Line operations

static void unlink_line(Program *prog, Line *line)
{
  if (line->prev) {
    line->prev->next = line->next;
  } else {
    prog->head = line->next;
  }
  if (line->next) {
    line->next->prev = line->prev;
  } else {
    prog->tail = line->prev;
  }
}

static void remove_instruction(Program *prog, Line *line)
{
  assert(!line->locked && !line->unsupported);
  assert(line->op != OP_NONE && line->op != OP_LABEL);
  assert(instructions[line->op].flow != DIRECTIVE);

  line->target = NULL;
  if (*line->comment) {
    line->operand = "";
    line->op = OP_NONE;
    line->mode = INHERENT;
    return;
  }

  unlink_line(prog, line);
}

static const Call *call_for_line(const Line *line)
{
  if (line->mode == INDEXED || !*line->operand || *skip_symbol(line->operand)) {
    return NULL;
  }
  const Call *call = find_call(line->operand);
  if (!call && instructions[line->op].flow == CALL) {
    call = default_call;
  }
  return call;
}

static int live_at_call(const Line *line, int live, int unknown)
{
  const Call *call = call_for_line(line);
  if (!call) {
    return registers_read(line) | unknown;
  }
  return S | call->in | (live & call->keeps);
}

static bool is_register_barrier(const Line *line)
{
  return line->locked || line->unsupported
      || instructions[line->op].flow == DIRECTIVE || !strncmp(line->comment, ";@", 2);
}

// Expressions and immediate operands

// $ff81+5+_a -> _a + $ff86
// Return the first character after the expression, or NULL on error.
static const char *parse_expr(const char *p, WordExpr *expr)
{
  *expr = (WordExpr){0};
  bool subtract = false;
  for (;;) {
    if (!subtract && *p == '-') {
      subtract = true;
      p++;
    }
    if (isdigit((unsigned char)*p) || *p == '$') {
      // Decimal, octal, 0xhex or $hex.
      int base = 0;
      if (*p == '$') {
        base = 16;
        p++;
        if (!isxdigit((unsigned char)*p)) {
          return NULL;
        }
      }
      char *end;
      errno = 0;
      unsigned long n = strtoul(p, &end, base);
      if (errno == ERANGE) {
        return NULL;
      }
      expr->value += subtract ? -n : n;
      p = end;
    } else {
      // At most one symbol, with a positive sign.
      const char *end = skip_symbol((char *)p);
      if (end == p || subtract || expr->base != BASE_NONE) {
        return NULL;
      }
      expr->base = BASE_SYMBOL;
      expr->symbol = p;
      expr->len = end - p;
      p = end;
    }

    if (*p != '+' && *p != '-') {
      return p;
    }
    subtract = *p++ == '-';
  }
}

static bool same_word_base(WordExpr a, WordExpr b)
{
  if (a.base != b.base) {
    return false;
  }
  if (a.base != BASE_SYMBOL) {
    return true;
  }
  return a.len == b.len && !memcmp(a.symbol, b.symbol, a.len);
}

static bool same_word_expr(WordExpr a, WordExpr b)
{
  return a.value == b.value && same_word_base(a, b);
}

static bool same_byte_expr(ByteExpr a, ByteExpr b)
{
  return a.part == b.part && same_word_expr(a.word, b.word);
}

static ByteExpr high_byte(WordExpr word)
{
  if (word.base != BASE_NONE) {
    return (ByteExpr){word, BYTE_HIGH};
  }
  word.value >>= 8;
  return (ByteExpr){word, BYTE_VALUE};
}

static ByteExpr low_byte(WordExpr word)
{
  if (word.base != BASE_NONE) {
    return (ByteExpr){word, BYTE_LOW};
  }
  word.value &= 0xff;
  return (ByteExpr){word, BYTE_VALUE};
}

static bool parse_imm8(const Line *line, ByteExpr *expr)
{
  if (line->mode != IMMEDIATE || instructions[line->op].size[IMMEDIATE] != 2) {
    return false;
  }

  const char *p = line->operand + 1;
  char prefix = *p;
  if (prefix == '<' || prefix == '>') {
    p++;
  }
  WordExpr word;
  const char *end = parse_expr(p, &word);
  if (!end || *end) {
    return false;
  }

  // Select the byte after evaluating the whole expression.
  if (prefix == '>') {
    *expr = high_byte(word);
  } else if (prefix == '<' || word.base == BASE_NONE) {
    *expr = low_byte(word);
  } else {
    *expr = (ByteExpr){word, BYTE_VALUE};
  }
  return true;
}

static bool parse_imm16(const Line *line, WordExpr *expr)
{
  if (line->mode != IMMEDIATE || instructions[line->op].size[IMMEDIATE] != 3) {
    return false;
  }
  const char *end = parse_expr(line->operand + 1, expr);
  return end && !*end;
}

// Memory addresses and access sizes

static bool parse_address(const Line *line, WordExpr *addr)
{
  const char *p = line->operand;
  if (line->mode != INDEXED && line->mode != DIRECT && line->mode != EXTENDED) {
    return false;
  }
  if (line->mode == DIRECT && *p == '@') {
    p++;
  }

  const char *end = parse_expr(p, addr);
  if (!end) {
    return false;
  }
  if (line->mode == INDEXED) {
    if (addr->base != BASE_NONE || addr->value > 255 || strcasecmp(end, ",x")) {
      return false;
    }
    addr->base = BASE_X;
    return true;
  }
  return !*end;
}

static WordExpr next_byte(WordExpr addr)
{
  addr.value++;
  return addr;
}

// Register values
// TAB shares one Value between A and B. INCB separates B from A.

static Bits bits_of(uint8_t value)
{
  return (Bits){(uint8_t)~value, value};
}

static void record_bits(Value *v, Bits bits)
{
  v->bits.clear |= bits.clear;
  v->bits.set |= bits.set;
}

static int number_of(Bits bits)
{
  return (bits.clear ^ bits.set) == 255 ? bits.set : -1;
}

static int bit_value(Bits bits, int mask)
{
  return (bits.set & mask) ? 1 : (bits.clear & mask) ? 0 : -1;
}

static unsigned reg_index(int reg)
{
  switch (reg) {
  case A:
    return RA;
  case B:
    return RB;
  case XH:
    return RXH;
  case XL:
    return RXL;
  case SH:
    return RSH;
  case SL:
    return RSL;
  default: abort();
  }
}

static ValueId reg_value(const Registers *regs, int reg)
{
  return regs->refs[reg_index(reg)];
}

static const Value *value_of(const Registers *regs, int reg)
{
  return &regs->values[reg_value(regs, reg)];
}

static bool get_word_expr(const Value *h, const Value *l, WordExpr *expr)
{
  int high = number_of(h->bits);
  int low = number_of(l->bits);
  if (high >= 0 && low >= 0) {
    *expr = (WordExpr){.value = (high << 8) | low};
    return true;
  }
  if (h->expr.part == BYTE_HIGH && l->expr.part == BYTE_LOW
      && same_word_expr(h->expr.word, l->expr.word)) {
    *expr = h->expr.word;
    return true;
  }
  return false;
}

// Resolve a relative expression against the current SP when possible.
static Value normalize_value(const Registers *regs, Value value)
{
  ByteExpr expr = value.expr;
  if (expr.word.base == BASE_SP) {
    WordExpr sp;
    if (get_word_expr(value_of(regs, SH), value_of(regs, SL), &sp)
        && sp.base != BASE_SP) {
      sp.value += expr.word.value;
      expr = expr.part == BYTE_HIGH ? high_byte(sp) : low_byte(sp);
    }
  }
  if (expr.part != BYTE_NONE && expr.word.base == BASE_NONE) {
    record_bits(&value, bits_of(expr.word.value));
    expr = (ByteExpr){0};
  }
  value.expr = expr;
  return value;
}

static bool equal_values(const Value *a, const Value *b)
{
  int number = number_of(a->bits);
  return a == b || (number >= 0 && number == number_of(b->bits))
      || (a->expr.part != BYTE_NONE && same_byte_expr(a->expr, b->expr));
}

static ValueId find_value(const Registers *regs, const Value *value)
{
  ByteExpr expr = value->expr;
  if (expr.word.base == BASE_SP && !expr.word.value) {
    return regs->refs[expr.part == BYTE_HIGH ? RSH : RSL];
  }
  for (ValueId i = 1; i <= regs->nvalues; i++) {
    if (equal_values(value, &regs->values[i])) {
      return i;
    }
  }
  return 0;
}

static void combine_value(Value *v, const Value *w)
{
  record_bits(v, w->bits);
  if (v->expr.part == BYTE_NONE) {
    v->expr = w->expr;
  }
}

static ValueId new_value(Registers *regs, Value value)
{
  value = normalize_value(regs, value);
  ValueId id = find_value(regs, &value);
  if (id) {
    combine_value(&regs->values[id], &value);
    return id;
  }
  assert(regs->nvalues + 1 < MAX_VALUES);
  regs->values[++regs->nvalues] = value;
  return regs->nvalues;
}

static void unify_values(Registers *regs, ValueId a, ValueId b)
{
  if (a == b) {
    return;
  }
  combine_value(&regs->values[a], &regs->values[b]);
  for (unsigned i = 0; i < REF_COUNT; i++) {
    if (regs->refs[i] == b) {
      regs->refs[i] = a;
    }
  }
  for (unsigned i = 0; i < regs->nmemory; i++) {
    if (regs->memory[i].value == b) {
      regs->memory[i].value = a;
    }
  }
  regs->values[b] = (Value){0};
}

static Operand operand_at(const Registers *regs, unsigned high)
{
  return (Operand){regs->refs[high], regs->refs[high + 1]};
}

static bool same_byte(const Registers *regs, ValueId a, ValueId b)
{
  return a == b || (a && b && equal_values(&regs->values[a], &regs->values[b]));
}

static bool same_value(const Registers *regs, Operand a, Operand b)
{
  return same_byte(regs, a.high, b.high) && same_byte(regs, a.low, b.low);
}

static void set_operand(Registers *regs, unsigned high, Operand word)
{
  regs->refs[high] = word.high;
  regs->refs[high + 1] = word.low;
}

// Word expressions and indexed addresses

static bool get_x_sp_offset(const Registers *regs, int *offset)
{
  if (same_value(regs, operand_at(regs, RXH), operand_at(regs, RSH))) {
    *offset = 0;
    return true;
  }
  WordExpr x, sp;
  if (!get_word_expr(value_of(regs, XH), value_of(regs, XL), &x)) {
    return false;
  }
  if (x.base == BASE_SP) {
    *offset = (int16_t)x.value;
    return true;
  }
  if (get_word_expr(value_of(regs, SH), value_of(regs, SL), &sp)
      && same_word_base(x, sp)) {
    *offset = (int16_t)(uint16_t)(x.value - sp.value);
    return true;
  }
  return false;
}

static bool x_is_sp_plus_1(const Registers *regs)
{
  int offset;
  return get_x_sp_offset(regs, &offset) && offset == 1;
}

static WordExpr resolve_address(WordExpr addr, const Registers *regs)
{
  // LDX #_a-1, LDAB 1,X -> _a
  WordExpr x;
  if (addr.base == BASE_X
      && get_word_expr(value_of(regs, XH), value_of(regs, XL), &x)
      && x.base != BASE_SP) {
    x.value += addr.value;
    return x;
  }
  return addr;
}

static bool parse_location(const Line *line, WordExpr *addr)
{
  if (!parse_address(line, addr)) {
    return false;
  }
  WordExpr resolved = resolve_address(*addr, &line->before);
  // Leave numeric absolute addresses alone.
  return resolved.base == BASE_X || resolved.base == BASE_SYMBOL;
}

static bool parse_memory_range(const Line *line, MemoryRange *range)
{
  if (!parse_location(line, &range->addr)) {
    return false;
  }

  switch (line->op) {
  case OP_LDX:
  case OP_STX:
  case OP_LDS:
  case OP_STS:
  case OP_CPX:
    range->size = 2;
    break;
  default:
    range->size = 1;
    break;
  }
  return true;
}

static bool is_stack_address(WordExpr addr, const Registers *regs)
{
  int offset;
  return addr.base == BASE_X && get_x_sp_offset(regs, &offset)
      && (int16_t)(offset + addr.value) >= 1;
}

static bool may_overlap(MemoryRange first, MemoryRange second, const Registers *regs)
{
  WordExpr a = resolve_address(first.addr, regs);
  WordExpr b = resolve_address(second.addr, regs);
  if (same_word_base(a, b)) {
    // STX _a-1 also writes _a.
    return (uint16_t)(b.value - a.value) < first.size
        || (uint16_t)(a.value - b.value) < second.size;
  }

  if ((a.base == BASE_SYMBOL && is_stack_address(b, regs))
      || (b.base == BASE_SYMBOL && is_stack_address(a, regs))) {
    return false;
  }

  if (a.base != BASE_SYMBOL || b.base != BASE_SYMBOL || !noalias_prefix) {
    return true;
  }
  size_t len = strlen(noalias_prefix);
  return strncmp(a.symbol, noalias_prefix, len)
      && strncmp(b.symbol, noalias_prefix, len);
}

// Memory maps addresses to values, not the reverse.
static int find_location(const Registers *regs, WordExpr addr)
{
  for (unsigned i = 0; i < regs->nmemory; i++) {
    if (same_word_expr(regs->memory[i].addr, addr)) {
      return i;
    }
  }
  return -1;
}

static void add_location(Registers *regs, WordExpr addr, ValueId value)
{
  int offset;
  if (addr.base == BASE_X && get_x_sp_offset(regs, &offset)
      && (int16_t)(offset + addr.value) < 1) {
    return;
  }
  int i = find_location(regs, addr);
  if (i >= 0) {
    regs->memory[i].value = value;
  } else if (regs->nmemory < MAX_MEMORY) {
    regs->memory[regs->nmemory++] = (Memory){addr, value};
  }
}

static ValueId read_location(Registers *regs, WordExpr addr)
{
  int i = find_location(regs, addr);
  if (i >= 0) {
    return regs->memory[i].value;
  }
  ValueId v = new_value(regs, (Value){0});
  add_location(regs, addr, v);
  return v;
}

static ValueId expr_value(Registers *regs, ByteExpr expr)
{
  return new_value(regs, (Value){.expr = expr});
}

static ValueId byte_value(Registers *regs, const Line *line)
{
  ByteExpr expr;
  WordExpr addr;
  if (parse_imm8(line, &expr)) {
    return expr_value(regs, expr);
  }
  if (parse_location(line, &addr)) {
    return read_location(regs, addr);
  }
  return new_value(regs, (Value){0});
}

static Operand word_value(Registers *regs, const Line *line)
{
  WordExpr expr, addr;
  if (parse_imm16(line, &expr)) {
    return (Operand){expr_value(regs, high_byte(expr)),
                     expr_value(regs, low_byte(expr))};
  }
  if (parse_location(line, &addr)) {
    return (Operand){read_location(regs, addr),
                     read_location(regs, next_byte(addr))};
  }
  ValueId hi = new_value(regs, (Value){0});
  ValueId lo = new_value(regs, (Value){0});
  return (Operand){hi, lo};
}

static void invalidate_indexed(Registers *regs)
{
  unsigned n = 0;
  for (unsigned i = 0; i < regs->nmemory; i++) {
    if (regs->memory[i].addr.base != BASE_X) {
      regs->memory[n++] = regs->memory[i];
    }
  }
  regs->nmemory = n;
}

static void release_stack(Registers *regs)
{
  int offset;
  if (!get_x_sp_offset(regs, &offset)) {
    invalidate_indexed(regs);
    return;
  }
  unsigned n = 0;
  for (unsigned i = 0; i < regs->nmemory; i++) {
    Memory m = regs->memory[i];
    if (m.addr.base != BASE_X || (int16_t)(offset + m.addr.value) > 1) {
      regs->memory[n++] = m;
    }
  }
  regs->nmemory = n;
}

static bool store_memory(Registers *regs, const Line *line, Operand value)
{
  MemoryRange store;
  if (!parse_memory_range(line, &store)) {
    regs->nmemory = 0;
    return true;
  }
  int low = find_location(regs, store.size == 2 ? next_byte(store.addr) : store.addr);
  int high = store.size == 2 ? find_location(regs, store.addr) : -1;
  if (low >= 0 && same_byte(regs, regs->memory[low].value, value.low)
      && (store.size == 1 || (high >= 0 && same_byte(regs, regs->memory[high].value, value.high)))) {
    return false;
  }
  unsigned n = 0;
  for (unsigned i = 0; i < regs->nmemory; i++) {
    Memory m = regs->memory[i];
    if (!may_overlap(store, (MemoryRange){m.addr, 1}, &line->before)) {
      regs->memory[n++] = m;
    }
  }
  regs->nmemory = n;
  if (store.size == 2) {
    add_location(regs, store.addr, value.high);
  }
  add_location(regs, store.size == 2 ? next_byte(store.addr) : store.addr, value.low);
  return true;
}

static void record_word_expr(Registers *regs, unsigned high, WordExpr word)
{
  ValueId h = expr_value(regs, high_byte(word));
  unify_values(regs, h, regs->refs[high]);
  ValueId l = expr_value(regs, low_byte(word));
  unify_values(regs, l, regs->refs[high + 1]);
}

static void record_word_arithmetic(Registers *regs, const Line *line)
{
  const Line *prev = line->prev;
  bool add = line->op == OP_ADCA;
  if (!prev || line->entry || is_register_barrier(prev)
      || prev->op != (add ? OP_ADDB : OP_SUBB)) {
    return;
  }

  // A:B before ADDB/ADCA or SUBB/SBCA.
  const Registers *before = &prev->before;
  WordExpr lhs, rhs;
  if (!get_word_expr(value_of(before, A), value_of(before, B), &lhs)) {
    return;
  }
  Registers old = *before, current = line->before;
  Value low = old.values[byte_value(&old, prev)];
  Value high = current.values[byte_value(&current, line)];
  if (!get_word_expr(&high, &low, &rhs)) {
    return;
  }

  WordExpr result;
  if (add) {
    if (lhs.base != BASE_NONE && rhs.base != BASE_NONE) {
      return;
    }
    result = lhs.base != BASE_NONE ? lhs : rhs;
    result.value = lhs.value + rhs.value;
  } else {
    if (rhs.base != BASE_NONE && !same_word_base(lhs, rhs)) {
      return;
    }
    result = rhs.base != BASE_NONE ? (WordExpr){0} : lhs;
    result.value = lhs.value - rhs.value;
  }
  record_word_expr(regs, RA, result);
}

// SP-relative expressions
// PSH decreases SP by one and increases each SP-relative offset by one.
// TSX / PSHB: X == SP+2

static void adjust_sp(Registers *regs, int delta)
{
  Value *h = &regs->values[regs->refs[RSH]];
  Value *l = &regs->values[regs->refs[RSL]];
  WordExpr sp;
  if (h != l && !get_word_expr(h, l, &sp)) {
    sp = (WordExpr){.base = BASE_SP};
    h->expr = high_byte(sp);
    l->expr = low_byte(sp);
  }

  for (unsigned i = 1; i <= regs->nvalues; i++) {
    Value *v = &regs->values[i];
    if (v->expr.word.base == BASE_SP) {
      v->expr.word.value += delta;
    }
  }
}

// LDS and TXS replace SP. Discard expressions based on the old SP.
static void invalidate_sp(Registers *regs)
{
  for (unsigned i = 1; i <= regs->nvalues; i++) {
    Value *v = &regs->values[i];
    if (v->expr.word.base == BASE_SP) {
      v->expr = (ByteExpr){0};
    }
  }
}

// TXS: X = SP+1.
static void record_x_sp_offset(Registers *regs, int offset)
{
  int known;
  if (get_x_sp_offset(regs, &known) && known == offset) {
    return;
  }
  Value *h = &regs->values[regs->refs[RXH]];
  Value *l = &regs->values[regs->refs[RXL]];
  // One Value cannot hold both HIGH and LOW expressions.
  if (h == l) {
    return;
  }
  h->expr = (ByteExpr){0};
  l->expr = (ByteExpr){0};
  record_word_expr(regs, RXH,
                   (WordExpr){.base = BASE_SP, .value = offset});
}

typedef struct {
  Bits bits;
  Conditions conditions;
} AluResult;

static Conditions nz_conditions(Bits bits)
{
  Conditions values = ~(CC_N & CC_Z);
  if (bits.clear & 0x80) values &= ~CC_N;
  if (bits.set & 0x80) values &= CC_N;
  if (bits.clear == 255) values &= CC_Z;
  if (bits.set) values &= ~CC_Z;
  return values;
}

static AluResult alu_bits(Bits bits)
{
  return (AluResult){bits, nz_conditions(bits)};
}

static AluResult merge_alu(AluResult a, AluResult b)
{
  return (AluResult){{a.bits.clear & b.bits.clear, a.bits.set & b.bits.set},
                     a.conditions | b.conditions};
}

static int carry_out(Bits a, Bits b, int mask, int carry)
{
  int lo = (a.set & mask) + (b.set & mask) + carry;
  int hi = (mask & ~a.clear) + (mask & ~b.clear) + carry;
  if (lo > mask) {
    return 1;
  }
  if (hi <= mask) {
    return 0;
  }
  return -1;
}

static int signed_min(Bits a)
{
  return (a.set & 127) - ((a.clear & 128) ? 0 : 128);
}

static int signed_max(Bits a)
{
  return (~a.clear & 127) - ((a.set & 128) ? 128 : 0);
}

static AluResult add8(Bits a, Bits b, int carry)
{
  if (carry < 0) {
    return merge_alu(add8(a, b, 0), add8(a, b, 1));
  }

  Bits bits = {0};
  for (int bit = 1; bit <= 128; bit <<= 1) {
    int x = bit_value(a, bit);
    int y = bit_value(b, bit);
    int c = carry_out(a, b, bit - 1, carry);
    if (x < 0 || y < 0 || c < 0) {
      continue;
    }
    if (x ^ y ^ c) {
      bits.set |= bit;
    } else {
      bits.clear |= bit;
    }
  }

  AluResult r = alu_bits(bits);
  int h = carry_out(a, b, 15, carry);
  int c = carry_out(a, b, 255, carry);
  if (h == 0) {
    r.conditions &= ~CC_H;
  } else if (h == 1) {
    r.conditions &= CC_H;
  }
  if (c == 0) {
    r.conditions &= ~CC_C;
  } else if (c == 1) {
    r.conditions &= CC_C;
  }

  int lo = signed_min(a) + signed_min(b) + carry;
  int hi = signed_max(a) + signed_max(b) + carry;
  if (lo >= -128 && hi <= 127) {
    r.conditions &= ~CC_V;
  } else if (hi < -128 || lo > 127) {
    r.conditions &= CC_V;
  }

  lo = a.set + b.set + carry;
  hi = (255 & ~a.clear) + (255 & ~b.clear) + carry;
  if ((lo > 0 && hi < 256) || lo > 256) {
    r.conditions &= ~CC_Z;
  }
  return r;
}

static AluResult sub8(Bits a, Bits b, int borrow)
{
  if (borrow < 0) {
    return merge_alu(sub8(a, b, 0), sub8(a, b, 1));
  }

  AluResult r = add8(a, (Bits){b.set, b.clear}, 1 - borrow);
  // Carry -> borrow.
  r.conditions = ((r.conditions & CC_C) >> C)
               | ((r.conditions & ~CC_C) << C);

  if (!borrow) {
    r.conditions &= ~(CC_Z & (CC_N | CC_V | CC_C));
    if ((a.clear & b.set) || (a.set & b.clear)) {
      r.conditions &= ~CC_Z;
    }
  }
  return r;
}

static AluResult sub8_value(const Value *lhs, const Value *rhs, int borrow)
{
  if (equal_values(lhs, rhs)) {
    return sub8(bits_of(0), bits_of(0), borrow);
  }
  return sub8(lhs->bits, rhs->bits, borrow);
}

static AluResult shift_result(Bits bits, int carry)
{
  AluResult r = alu_bits(bits);
  if (carry == 0) r.conditions &= ~CC_C;
  if (carry == 1) r.conditions &= CC_C;
  r.conditions &= ~(CC_N ^ CC_V ^ CC_C);
  return r;
}

static AluResult shift_left8(Bits a, int low)
{
  Bits bits = {a.clear << 1, a.set << 1};
  if (low == 0) {
    bits.clear |= 1;
  } else if (low == 1) {
    bits.set |= 1;
  }
  return shift_result(bits, bit_value(a, 0x80));
}

static AluResult shift_right8(Bits a, int high)
{
  Bits bits = {a.clear >> 1, a.set >> 1};
  if (high == 0) {
    bits.clear |= 0x80;
  } else if (high == 1) {
    bits.set |= 0x80;
  }
  return shift_result(bits, bit_value(a, 1));
}

static void step_word(Bits word[2], Bits high, Bits low, bool inc)
{
  AluResult l = inc ? add8(low, bits_of(1), 0) : sub8(low, bits_of(1), 0);
  int carry = !(l.conditions & ~CC_C) ? 1
      : !(l.conditions & CC_C) ? 0 : -1;
  word[1] = l.bits;
  word[0] = (inc ? add8(high, bits_of(0), carry)
                 : sub8(high, bits_of(0), carry)).bits;
}

static Operand word_step(Registers *regs, Operand word, bool inc)
{
  const Value *h = &regs->values[word.high];
  const Value *l = &regs->values[word.low];
  Bits result[2];
  step_word(result, h->bits, l->bits, inc);
  Value high = {.bits = result[0]}, low = {.bits = result[1]};
  WordExpr expr;
  if (get_word_expr(h, l, &expr)) {
    expr.value += inc ? 1 : -1;
    high.expr = high_byte(expr);
    low.expr = low_byte(expr);
  } else if (same_value(regs, word, operand_at(regs, RSH))) {
    expr = (WordExpr){.base = BASE_SP, .value = inc ? 1 : -1};
    high.expr = high_byte(expr);
    low.expr = low_byte(expr);
  }
  ValueId hi = new_value(regs, high);
  ValueId lo = new_value(regs, low);
  return (Operand){hi, lo};
}

static AluResult byte_alu(const Registers *regs, Opcode op, ValueId lhs, ValueId rhs)
{
  const Instruction *ins = &instructions[op];
  Bits a = regs->values[lhs].bits;
  Bits b = regs->values[rhs].bits;
  bool same = lhs && same_byte(regs, lhs, rhs);
  int carry = 0;
  if (ins->read_mask & C) {
    carry = !(regs->conditions & ~CC_C) ? 1 : !(regs->conditions & CC_C) ? 0 : -1;
  }

  switch (op) {
  case OP_TAP:
    return (AluResult){.conditions = ccr_values(a.clear & CCR, a.set & CCR)};
  case OP_TPA: {
    Bits bits = ccr_bits(regs->conditions);
    bits.set |= 0xc0;
    return (AluResult){.bits = bits, .conditions = UINT64_MAX};
  }
  case OP_INCA:
  case OP_INCB:
  case OP_INC:
    return add8(a, bits_of(1), 0);
  case OP_DECA:
  case OP_DECB:
  case OP_DEC:
    return sub8(a, bits_of(1), 0);
  case OP_NEGA:
  case OP_NEGB:
  case OP_NEG:
    return sub8(bits_of(0), a, 0);
  case OP_COMA:
  case OP_COMB:
  case OP_COM:
    return alu_bits((Bits){a.set, a.clear});
  case OP_ASLA:
  case OP_ASLB:
  case OP_ASL:
  case OP_ROLA:
  case OP_ROLB:
  case OP_ROL:
    return shift_left8(a, carry);
  case OP_LSRA:
  case OP_LSRB:
  case OP_LSR:
    return shift_right8(a, 0);
  case OP_ASRA:
  case OP_ASRB:
  case OP_ASR:
    return shift_right8(a, bit_value(a, 0x80));
  case OP_RORA:
  case OP_RORB:
  case OP_ROR:
    return shift_right8(a, carry);
  case OP_LDAA:
  case OP_LDAB:
  case OP_TSTA:
  case OP_TSTB:
  case OP_TST:
    return alu_bits(a);
  case OP_CLRA:
  case OP_CLRB:
  case OP_CLR:
    return alu_bits(bits_of(0));
  case OP_ADDA:
  case OP_ADDB:
  case OP_ADCA:
  case OP_ADCB:
  case OP_ABA:
    if (same) {
      AluResult r = shift_left8(a, carry);
      int h = bit_value(a, 8);
      if (h == 0) {
        r.conditions &= ~CC_H;
      } else if (h == 1) {
        r.conditions &= CC_H;
      }
      return r;
    }
    return add8(a, b, carry);
  case OP_SUBA:
  case OP_SUBB:
  case OP_CMPA:
  case OP_CMPB:
  case OP_SBCA:
  case OP_SBCB:
  case OP_SBA:
  case OP_CBA:
    return sub8_value(&regs->values[lhs], &regs->values[rhs], carry);
  case OP_ANDA:
  case OP_ANDB:
  case OP_BITA:
  case OP_BITB:
    return alu_bits((Bits){a.clear | b.clear, a.set & b.set});
  case OP_ORAA:
  case OP_ORAB:
    return alu_bits((Bits){a.clear & b.clear, a.set | b.set});
  case OP_EORA:
  case OP_EORB:
    if (same) {
      return alu_bits(bits_of(0));
    }
    return alu_bits((Bits){(a.clear & b.clear) | (a.set & b.set),
                           (a.clear & b.set) | (a.set & b.clear)});
  default:
    return (AluResult){.conditions = UINT64_MAX};
  }
}

static AluResult cpx_alu(const Registers *regs, Operand lhs, Operand rhs)
{
  AluResult h = sub8_value(&regs->values[lhs.high], &regs->values[rhs.high], 0);
  AluResult l = sub8_value(&regs->values[lhs.low], &regs->values[rhs.low], 0);
  Conditions values = h.conditions;
  if (l.conditions & ~CC_Z) values |= (values & CC_Z) >> Z;
  if (!(l.conditions & CC_Z)) values &= ~CC_Z;
  return (AluResult){.conditions = values};
}

static void keep_ccr(Registers *regs, int keeps)
{
  regs->conditions = keep_conditions(regs->conditions, keeps);
  if (!(keeps & N)) {
    regs->refs[N_VALUE] = 0;
  }
  if (!(keeps & Z)) {
    set_operand(regs, Z_HIGH, (Operand){0});
  }
}

static void keep_compare(Registers *regs, int keeps)
{
  regs->cmp_flags &= keeps;
  if (!regs->cmp_flags) {
    regs->cmp = OP_NONE;
    set_operand(regs, CMP_LH, (Operand){0});
    set_operand(regs, CMP_RH, (Operand){0});
  }
}

static void record_nz(Registers *regs)
{
  ValueId n = regs->refs[N_VALUE];
  Operand z = operand_at(regs, Z_HIGH);
  if (n) {
    regs->conditions &= keep_conditions(nz_conditions(regs->values[n].bits), N);
  }
  if (!z.low) {
    return;
  }
  Bits low = regs->values[z.low].bits;
  if (low.set || (z.high && regs->values[z.high].bits.set)) {
    regs->conditions &= ~CC_Z;
  }
  if (low.clear == 255 && (!z.high || regs->values[z.high].bits.clear == 255)) {
    regs->conditions &= CC_Z;
  }
  if (n && (same_byte(regs, n, z.high) || same_byte(regs, n, z.low))) {
    regs->conditions &= ~(CC_N & CC_Z);
  }
}

static void restrict_nz(Registers *regs)
{
  ValueId n = regs->refs[N_VALUE];
  Operand z = operand_at(regs, Z_HIGH);
  if (n) {
    Bits sign = {!(regs->conditions & CC_N) ? 0x80 : 0,
                 !(regs->conditions & ~CC_N) ? 0x80 : 0};
    record_bits(&regs->values[n], sign);
  }
  if (z.low && !(regs->conditions & ~CC_Z)) {
    record_bits(&regs->values[z.low], bits_of(0));
    if (z.high) {
      record_bits(&regs->values[z.high], bits_of(0));
    }
  }
}

static bool same_operand(const Line *a, const Line *b)
{
  if (a->mode == INHERENT) {
    return b->mode == INHERENT;
  }
  if (a->mode == IMMEDIATE) {
    if (a->op == OP_CPX) {
      WordExpr x, y;
      return parse_imm16(a, &x) && parse_imm16(b, &y) && same_word_expr(x, y);
    }
    ByteExpr x, y;
    return parse_imm8(a, &x) && parse_imm8(b, &y) && same_byte_expr(x, y);
  }
  WordExpr x, y;
  return parse_location(a, &x) && parse_location(b, &y) && same_word_expr(x, y);
}

static void compact_values(Registers *regs);

static bool execute(Registers *regs, Line *line)
{
  const Registers before = *regs;
  const Instruction *ins = &instructions[line->op];
  int changes = ins->write_mask;
  if (!changes || ((line->op == OP_TSX || line->op == OP_TXS)
                   && x_is_sp_plus_1(regs))) {
    line->changes = 0;
    return regs->conditions != 0;
  }

  Operand n_z = {0}, lhs = {0}, rhs = {0};
  Opcode cmp = OP_NONE;
  AluResult alu = {.conditions = UINT64_MAX};
  switch (line->op) {
  case OP_LDX:
  case OP_LDS:
    rhs = word_value(regs, line);
    set_operand(regs, line->op == OP_LDX ? RXH : RSH, rhs);
    n_z = rhs;
    if (line->op == OP_LDS && !same_value(regs, rhs, operand_at(&before, RSH))) {
      invalidate_sp(regs);
      invalidate_indexed(regs);
      n_z = operand_at(regs, RSH);
    }
    break;
  case OP_STX:
  case OP_STS:
    n_z = operand_at(regs, line->op == OP_STX ? RXH : RSH);
    if (!store_memory(regs, line, n_z)) {
      changes &= ~MEM;
    }
    break;
  case OP_LDAA:
  case OP_LDAB:
    n_z.low = byte_value(regs, line);
    regs->refs[line->op == OP_LDAA ? RA : RB] = n_z.low;
    break;
  case OP_STAA:
  case OP_STAB:
    n_z.low = regs->refs[line->op == OP_STAA ? RA : RB];
    if (!store_memory(regs, line, n_z)) {
      changes &= ~MEM;
    }
    break;
  case OP_TAB:
    n_z.low = regs->refs[RB] = regs->refs[RA];
    break;
  case OP_TBA:
    n_z.low = regs->refs[RA] = regs->refs[RB];
    break;
  case OP_TSX:
    set_operand(regs, RXH, word_step(regs, operand_at(regs, RSH), true));
    break;
  case OP_TXS: {
    Operand sp = word_step(regs, operand_at(regs, RXH), false);
    invalidate_sp(regs);
    set_operand(regs, RSH, sp);
    record_x_sp_offset(regs, 1);
    break;
  }
  case OP_INX:
  case OP_DEX: {
    bool inc = line->op == OP_INX;
    const Value *h = value_of(&before, XH), *l = value_of(&before, XL);
    // INX: X == $FFFF, DEX: X == $0001.
    if (inc ? h->bits.clear || l->bits.clear
            : h->bits.set || (l->bits.set & 0xfe) || (l->bits.clear & 1) || h == l) {
      alu.conditions &= ~CC_Z;
    }
    n_z = word_step(regs, operand_at(regs, RXH), inc);
    set_operand(regs, RXH, n_z);
    break;
  }
  case OP_DES:
  case OP_PSHA:
  case OP_PSHB: {
    Operand sp = word_step(regs, operand_at(regs, RSH), false);
    adjust_sp(regs, 1);
    set_operand(regs, RSH, sp);
    break;
  }
  case OP_INS:
  case OP_PULA:
  case OP_PULB: {
    release_stack(regs);
    Operand sp = word_step(regs, operand_at(regs, RSH), true);
    adjust_sp(regs, -1);
    set_operand(regs, RSH, sp);
    if (line->op != OP_INS) {
      regs->refs[line->op == OP_PULA ? RA : RB] = new_value(regs, (Value){0});
    }
    break;
  }
  case OP_RTI:
    for (unsigned i = RA; i <= RSL; i++) {
      regs->refs[i] = new_value(regs, (Value){0});
    }
    regs->nmemory = 0;
    break;
  case OP_CPX:
    lhs = operand_at(regs, RXH);
    rhs = word_value(regs, line);
    alu = cpx_alu(regs, lhs, rhs);
    cmp = OP_CPX;
    if (number_of(regs->values[rhs.high].bits) == 0
        && number_of(regs->values[rhs.low].bits) == 0) {
      n_z = lhs;
    }
    break;
  default:
    if (line->mode != INHERENT && ins->flow == NORMAL) {
      rhs.low = byte_value(regs, line);
    }
    if ((ins->read_mask & (A | B)) == (A | B)) {
      rhs.low = regs->refs[RB];
    }
    lhs.low = (ins->read_mask & A) ? regs->refs[RA]
        : (ins->read_mask & B) ? regs->refs[RB] : rhs.low;
    alu = byte_alu(regs, line->op, lhs.low, rhs.low);
    switch (line->op) {
    case OP_CMPA:
    case OP_CMPB:
    case OP_CBA:
      cmp = line->op;
      break;
    case OP_BITA:
    case OP_BITB:
      cmp = line->op;
      break;
    case OP_TSTA:
    case OP_TSTB:
    case OP_TST:
      n_z = lhs;
      break;
    default:
      if (ins->write_mask & (A | B | MEM)) {
        n_z.low = new_value(regs, (Value){.bits = alu.bits});
        if (ins->write_mask & A) {
          regs->refs[RA] = n_z.low;
        }
        if (ins->write_mask & B) {
          regs->refs[RB] = n_z.low;
        }
        if (ins->write_mask & MEM && !store_memory(regs, line, n_z)) {
          changes &= ~MEM;
        }
      }
      break;
    }
    if (line->op == OP_ADCA || line->op == OP_SBCA) {
      record_word_arithmetic(regs, line);
      n_z.low = regs->refs[RA];
    }
    break;
  }

  for (int reg = A; reg >= SL; reg >>= 1) {
    if (same_byte(regs, reg_value(regs, reg), reg_value(&before, reg))) {
      changes &= ~reg;
    }
  }
  if (changes & X) {
    invalidate_indexed(regs);
  }

  ValueId n = n_z.high ? n_z.high : n_z.low;
  if (n && same_byte(regs, n, before.refs[N_VALUE])) {
    changes &= ~N;
  }
  if (n_z.low && same_value(regs, n_z, operand_at(&before, Z_HIGH))) {
    changes &= ~Z;
  }
  if (cmp && cmp == before.cmp
      && same_value(regs, lhs, operand_at(&before, CMP_LH))
      && same_value(regs, rhs, operand_at(&before, CMP_RH))) {
    changes &= ~before.cmp_flags;
  }

  keep_ccr(regs, ~changes);
  if (ins->write_mask & N) {
    regs->refs[N_VALUE] = n;
  }
  if (ins->write_mask & Z) {
    set_operand(regs, Z_HIGH, n_z);
  }
  if (cmp) {
    regs->cmp = cmp;
    regs->cmp_flags = ins->write_mask & CCR;
    set_operand(regs, CMP_LH, lhs);
    set_operand(regs, CMP_RH, rhs);
  }
  regs->conditions &= keep_conditions(alu.conditions, ins->write_mask);
  regs->conditions &= ccr_values(ins->clear, ins->set);
  record_nz(regs);
  Bits unchanged = ccr_bits(before.conditions | regs->conditions);
  line->changes = changes & ~(unchanged.clear | unchanged.set);
  if (!cmp) {
    keep_compare(regs, ~line->changes);
  }
  compact_values(regs);
  return regs->conditions != 0;
}

// Copy only referenced values, preserving equality classes.
static ValueId copy_value(Registers *to, const Registers *from, ValueId *map, ValueId id)
{
  if (id && !map[id]) {
    map[id] = ++to->nvalues;
    to->values[map[id]] = from->values[id];
  }
  return map[id];
}

static void compact_values(Registers *regs)
{
  if (regs->nvalues < MAX_VALUES - 8) {
    return;
  }
  Registers out = *regs;
  out.nvalues = 0;
  ValueId map[MAX_VALUES] = {0};
  for (unsigned i = 0; i < REF_COUNT; i++) {
    out.refs[i] = copy_value(&out, regs, map, regs->refs[i]);
  }
  for (unsigned i = 0; i < regs->nmemory; i++) {
    out.memory[i].value = copy_value(&out, regs, map, regs->memory[i].value);
  }
  *regs = out;
}

typedef struct {
  ValueId a, b;
} ValuePair;

static ValueId merge_value(Registers *out, ValuePair *pairs,
                           const Registers *a, const Registers *b,
                           ValueId lhs, ValueId rhs)
{
  if (!lhs || !rhs) {
    return 0;
  }
  for (ValueId i = 1; i <= out->nvalues; i++) {
    if (same_byte(a, pairs[i].a, lhs) && same_byte(b, pairs[i].b, rhs)) {
      return i;
    }
  }
  Value v = a->values[lhs];
  const Value *w = &b->values[rhs];
  if (!same_byte_expr(v.expr, w->expr)) {
    v.expr = (ByteExpr){0};
  }
  v.bits.clear &= w->bits.clear;
  v.bits.set &= w->bits.set;
  out->values[++out->nvalues] = v;
  pairs[out->nvalues] = (ValuePair){lhs, rhs};
  return out->nvalues;
}

static bool same_value_facts(Value a, Value b)
{
  return a.bits.clear == b.bits.clear && a.bits.set == b.bits.set
      && same_byte_expr(a.expr, b.expr);
}

static bool merge_values(Registers *regs, const Registers *src)
{
  Registers out = {.conditions = regs->conditions | src->conditions};
  ValuePair pairs[MAX_VALUES] = {0};
  out.cmp_flags = regs->cmp == src->cmp ? regs->cmp_flags & src->cmp_flags : 0;
  if (out.cmp_flags) {
    out.cmp = regs->cmp;
  }
  bool same_z_width = !!regs->refs[Z_HIGH] == !!src->refs[Z_HIGH];
  for (unsigned i = 0; i < REF_COUNT; i++) {
    if ((i == Z_HIGH || i == Z_LOW) && !same_z_width) {
      continue;
    }
    if (i >= CMP_LH && !out.cmp_flags) {
      continue;
    }
    out.refs[i] = merge_value(&out, pairs, regs, src, regs->refs[i], src->refs[i]);
  }
  bool changed = out.conditions != regs->conditions || out.cmp_flags != regs->cmp_flags;
  for (unsigned i = 0; i < regs->nmemory; i++) {
    Memory m = regs->memory[i];
    int j = find_location(src, m.addr);
    if (j < 0) {
      continue;
    }
    m.value = merge_value(&out, pairs, regs, src, m.value, src->memory[j].value);
    changed |= !same_value_facts(out.values[m.value],
                                 regs->values[regs->memory[i].value]);
    out.memory[out.nmemory++] = m;
  }
  changed |= out.nmemory != regs->nmemory;
  for (unsigned i = 0; i < REF_COUNT; i++) {
    changed |= !!out.refs[i] != !!regs->refs[i]
        || !same_value_facts(out.values[out.refs[i]], regs->values[regs->refs[i]]);
  }
  bool seen[MAX_VALUES] = {0};
  for (ValueId i = 1; i <= out.nvalues; i++) {
    ValueId old = pairs[i].a;
    changed |= seen[old];
    seen[old] = true;
  }
  *regs = out;
  return changed;
}

// Forward register analysis

static void mark_entries(Line *head)
{
  bool indirect = false;
  for (Line *line = head; line; line = line->next) {
    line->entry = line == head;
    if (line->op == OP_JMP && line->mode == INDEXED) {
      indirect = true;
    }
  }

  for (Line *line = head; line; line = line->next) {
    if (line->op == OP_LABEL && (indirect || !line->branch_count
        || line->export_line || line->has_other_refs || !is_resolvable_label(line))) {
      line->entry = true;
    }
    if (line->target && is_register_barrier(line)) {
      line->target->entry = true;
    }
    Flow flow = instructions[line->op].flow;
    if ((flow == JUMP || flow == RETURN) && line->next && line->next->op != OP_LABEL) {
      line->next->entry = true;
    }
  }
}

static bool merge_registers(Line *label, const Registers *src)
{
  Registers *regs = &label->before;
  if (!label->reached) {
    label->reached = true;
    if (!is_register_barrier(label)) {
      *regs = *src;
    }
    return true;
  }
  return merge_values(regs, src);
}

static void record_bit_test(Registers *regs)
{
  Value *a = &regs->values[regs->refs[CMP_LL]];
  Value *bp = &regs->values[regs->refs[CMP_RL]];
  Value b = *bp;
  Conditions known = keep_conditions(regs->conditions, regs->cmp_flags);
  if (!(known & ~CC_Z)) {
    record_bits(a, (Bits){.clear = b.bits.set});
    record_bits(&b, (Bits){.clear = a->bits.set});
  } else if (!(known & CC_Z)) {
    int mask = number_of(b.bits);
    if (mask > 0 && !(mask & (mask - 1))) {
      record_bits(a, (Bits){.set = mask});
    }
    mask = number_of(a->bits);
    if (mask > 0 && !(mask & (mask - 1))) {
      record_bits(&b, (Bits){.set = mask});
    }
  }
  Bits sign = {!(known & CC_N) ? 0x80 : 0,
               !(known & ~CC_N) ? 0x80 : 0};
  if ((b.bits.set & 0x80) || sign.set) {
    record_bits(a, sign);
  }
  if ((a->bits.set & 0x80) || sign.set) {
    record_bits(&b, sign);
  }
  record_bits(bp, b.bits);
  AluResult r = byte_alu(regs, regs->cmp, regs->refs[CMP_LL], regs->refs[CMP_RL]);
  regs->conditions &= keep_conditions(r.conditions, regs->cmp_flags);
}

// Restrict a <= b (strict: a < b).
static bool restrict_le(Bits *a, Bits *b, int strict)
{
  int lo = a->set;
  int hi = 255 & ~b->clear;
  if (lo + strict > hi) {
    return false;
  }
  for (int bit = 1; bit <= 128; bit <<= 1) {
    if ((lo | bit) + strict > hi) {
      a->clear |= bit;
    }
    if (lo + strict > (hi & ~bit)) {
      b->set |= bit;
    }
  }
  return true;
}

static Bits flip_sign(Bits a)
{
  return (Bits){(a.clear & 127) | (a.set & 128),
                (a.set & 127) | (a.clear & 128)};
}

static bool record_order(Value *lhs, Value *rhs, Conditions known)
{
  Bits a = lhs->bits;
  Bits b = rhs->bits;
  if ((a.clear & a.set) || (b.clear & b.set)) {
    return false;
  }

  if (!(known & (CC_C | CC_Z)) && !restrict_le(&b, &a, 1)) return false;
  if (!(known & ~(CC_C | CC_Z)) && !restrict_le(&a, &b, 0)) return false;
  if (!(known & CC_C) && !restrict_le(&b, &a, 0)) return false;
  if (!(known & ~CC_C) && !restrict_le(&a, &b, 1)) return false;

  a = flip_sign(a);
  b = flip_sign(b);
  Conditions lt = CC_N ^ CC_V;
  Conditions le = lt | CC_Z;

  if (!(known & lt) && !restrict_le(&b, &a, 0)) return false;
  if (!(known & ~lt) && !restrict_le(&a, &b, 1)) return false;
  if (!(known & le) && !restrict_le(&b, &a, 1)) return false;
  if (!(known & ~le) && !restrict_le(&a, &b, 0)) return false;

  lhs->bits = flip_sign(a);
  rhs->bits = flip_sign(b);
  return true;
}

static bool record_compare(Registers *regs)
{
  if (!regs->cmp_flags) {
    return true;
  }
  if (regs->cmp == OP_BITA || regs->cmp == OP_BITB) {
    record_bit_test(regs);
    return true;
  }
  Operand lhs = operand_at(regs, CMP_LH), rhs = operand_at(regs, CMP_RH);
  Conditions known = keep_conditions(regs->conditions, regs->cmp_flags);
  if (!(known & ~CC_Z)) {
    unify_values(regs, lhs.low, rhs.low);
    if (lhs.high) {
      unify_values(regs, regs->refs[CMP_LH], regs->refs[CMP_RH]);
    }
    lhs = operand_at(regs, CMP_LH);
    rhs = operand_at(regs, CMP_RH);
  }
  if (known == UINT64_MAX) {
    return true;
  }
  if (lhs.high) {
    AluResult low = sub8_value(&regs->values[lhs.low], &regs->values[rhs.low], 0);
    if (!(low.conditions & CC_Z)) {
      known = keep_conditions(known & ~CC_Z, ~Z);
    } else if (low.conditions & ~CC_Z) {
      known |= (known & ~CC_Z) << Z;
    }
    if (!known) return false;
  }
  Value *a = &regs->values[lhs.high ? lhs.high : lhs.low];
  Value *b = &regs->values[rhs.high ? rhs.high : rhs.low];
  Value copy = *b;
  if (!record_order(a, &copy, known)) {
    return false;
  }
  record_bits(b, copy.bits);
  AluResult r = lhs.high ? cpx_alu(regs, lhs, rhs)
      : byte_alu(regs, regs->cmp, lhs.low, rhs.low);
  regs->conditions &= keep_conditions(r.conditions, regs->cmp_flags);
  return true;
}

static bool record_branch(Registers *regs, Conditions condition)
{
  regs->conditions &= condition;
  if (!regs->conditions) {
    return false;
  }
  restrict_nz(regs);
  if (!record_compare(regs)) {
    return false;
  }
  for (ValueId i = 1; i <= regs->nvalues; i++) {
    const Value *v = &regs->values[i];
    if (v->bits.clear & v->bits.set) {
      return false;
    }
  }
  record_nz(regs);
  compact_values(regs);
  return regs->conditions != 0;
}

static void execute_call(Registers *regs, const Call *call)
{
  int keeps = call ? call->keeps : 0;
  if (!keeps) {
    *regs = initial_registers;
    return;
  }
  keep_ccr(regs, keeps);
  keep_compare(regs, keeps);
  for (int reg = A; reg >= SL; reg >>= 1) {
    if (!(keeps & reg)) {
      regs->refs[reg_index(reg)] = new_value(regs, (Value){0});
    }
  }
  regs->nmemory = 0;
  invalidate_sp(regs);
  compact_values(regs);
}

static bool analyze_lines(Line *head)
{
  Registers regs = initial_registers;
  bool reached = false;
  bool changed = false;

  for (Line *line = head; line; line = line->next) {
    if (line->op == OP_LABEL) {
      if (reached) {
        changed |= merge_registers(line, &regs);
      }
      reached = line->reached;
      regs = line->before;
      if (reached && !is_register_barrier(line)) {
        line->changes = 0;
      }
      continue;
    }

    if (line->entry) {
      reached = true;
      regs = initial_registers;
    }
    if (!reached) {
      continue;
    }

    Flow flow = instructions[line->op].flow;
    reached = flow != JUMP && flow != RETURN;
    if (is_register_barrier(line)) {
      regs = initial_registers;
      continue;
    }

    line->before = regs;
    if (flow == CALL) {
      execute_call(&regs, call_for_line(line));
      reached = regs.conditions != 0;
      continue;
    }
    if (flow == INTERRUPT) {
      regs = initial_registers;
      continue;
    }
    if (!execute(&regs, line)) {
      reached = false;
      continue;
    }

    bool conditional = flow == BXX || flow == JXX;
    if (line->target) {
      Registers target = regs;
      if (!conditional || record_branch(&target, instructions[line->op].condition)) {
        changed |= merge_registers(line->target, &target);
      }
    }
    if (conditional) {
      reached = record_branch(&regs, ~instructions[line->op].condition);
    }
  }
  return changed;
}

static void analyze_registers(Line *head)
{
  mark_entries(head);
  for (Line *line = head; line; line = line->next) {
    line->before = initial_registers;
    line->changes = ALL | MEM;
    line->reached = line->entry;
  }

  while (analyze_lines(head)) {
    // Repeat until label inputs stop changing.
  }
}

// Backward liveness analysis

static bool analyze_liveness_lines(Line *tail, int live_at_return)
{
  int unknown = mode == MODE_LINT ? 0 : ALL;
  int live = unknown;
  bool changed = false;

  for (Line *line = tail; line; line = line->prev) {
    const Instruction *ins = &instructions[line->op];
    bool barrier = is_register_barrier(line) || ins->flow == INTERRUPT;
    if (barrier || ins->flow == RETURN) {
      live = unknown;
    } else if (ins->flow == JUMP) {
      if (line->target) {
        live = line->target->live;
      } else if (line->op == OP_JMP) {
        live = live_at_call(line, live_at_return, unknown);
      } else {
        live = unknown;
      }
    } else if (ins->flow == BXX || ins->flow == JXX) {
      live |= line->target ? line->target->live : unknown;
    }
    if (line->op == OP_LABEL && line->live != live) {
      changed = true;
    }
    line->live = live;

    if (barrier || line->op == OP_RTI) {
      continue;
    }
    if (line->op == OP_RTS) {
      live = live_at_return;
    } else if (ins->flow == CALL) {
      live = live_at_call(line, live, unknown);
    } else {
      live = registers_read(line) | (live & ~ins->write_mask);
    }
  }
  return changed;
}

static void analyze_liveness(Line *tail, int live_at_return)
{
  for (Line *line = tail; line; line = line->prev) {
    line->live = 0;
  }

  while (analyze_liveness_lines(tail, live_at_return)) {
    // Repeat until label inputs stop changing.
  }
}

static const Saved unknown_saved = { .kind = SAVE_UNKNOWN };

// Check calling conventions

static bool same_saved(Saved a, Saved b)
{
  if (a.kind != b.kind) {
    return false;
  }
  if (a.kind == SAVE_MEM) {
    return a.memory.size == b.memory.size && same_word_expr(a.memory.addr, b.memory.addr);
  }
  return a.reg == b.reg;
}

static Saved merge_saved(Saved a, Saved b)
{
  if (a.kind == SAVE_NONE) {
    return b;
  }
  if (b.kind == SAVE_NONE || same_saved(a, b)) {
    return a;
  }
  return unknown_saved;
}

static Saved saved_at_call(const Line *line, Saved saved)
{
  if (saved.kind == SAVE_NONE) {
    return saved;
  }
  const Call *call = call_for_line(line);
  if (call && saved.kind == SAVE_REG && (call->keeps & saved.reg)) {
    return saved;
  }
  return unknown_saved;
}

// STX @tmp1 ... LDX @tmp1: trace X back through @tmp1 to X.
static Saved saved_before(const Line *line, Saved saved)
{
  Opcode op = line->op;
  int write_mask = instructions[op].write_mask;
  if (saved.kind == SAVE_MEM) {
    if (!(write_mask & MEM) || op == OP_PSHA || op == OP_PSHB) {
      return saved;
    }
    MemoryRange store;
    if (!parse_memory_range(line, &store)) {
      return unknown_saved;
    }
    if (!may_overlap(store, saved.memory, &line->before)) {
      return saved;
    }
    if (store.size == saved.memory.size && same_word_expr(store.addr, saved.memory.addr)
        && (op == OP_STAA || op == OP_STAB || op == OP_STX)) {
      return (Saved){ .kind = SAVE_REG, .reg = instructions[op].read_mask };
    }
    return unknown_saved;
  }

  if (saved.kind != SAVE_REG || !(write_mask & saved.reg)) {
    return saved;
  }
  if (saved.reg & (A | B | X)) {
    if (op == OP_TAB || op == OP_TBA) {
      saved.reg = instructions[op].read_mask;
      return saved;
    }
    if ((op == OP_LDAA || op == OP_LDAB || op == OP_LDX) && line->mode == DIRECT
        && parse_memory_range(line, &saved.memory)) {
      saved.kind = SAVE_MEM;
      return saved;
    }
  }
  return unknown_saved;
}

static bool analyze_saved_lines(Line *tail, int reg)
{
  Saved result = { .kind = SAVE_REG, .reg = reg };
  Saved saved = unknown_saved;
  bool changed = false;

  for (Line *line = tail; line; line = line->prev) {
    Flow flow = instructions[line->op].flow;
    if (is_register_barrier(line) || flow == INTERRUPT || line->op == OP_RTI) {
      saved = unknown_saved;
    } else if (line->op == OP_RTS) {
      saved = result;
    } else if (flow == JUMP) {
      if (line->target) {
        saved = line->target->saved;
      } else if (line->op == OP_JMP) {
        saved = saved_at_call(line, result);
      } else {
        saved = unknown_saved;
      }
    } else if (flow == BXX || flow == JXX) {
      saved = line->target ? merge_saved(saved, line->target->saved) : unknown_saved;
    } else if (flow == CALL) {
      saved = saved_at_call(line, saved);
    } else {
      saved = saved_before(line, saved);
    }
    if (line->op == OP_LABEL && !same_saved(line->saved, saved)) {
      line->saved = saved;
      changed = true;
    }
  }
  return changed;
}

static void lint_keeps(Program *prog, int keeps)
{
  analyze_registers(prog->head);
  for (size_t i = 0; i < sizeof(register_names) / sizeof(register_names[0]); i++) {
    int reg = register_names[i].mask;
    if (!(keeps & reg)) {
      continue;
    }
    for (Line *line = prog->head; line; line = line->next) {
      line->saved = (Saved){0};
    }
    while (analyze_saved_lines(prog->tail, reg)) {
      // Repeat until label inputs stop changing.
    }
    for (Line *line = prog->head; line; line = line->next) {
      if (!line->call || !(line->call->keeps & reg)) {
        continue;
      }
      if (line->saved.kind != SAVE_REG || line->saved.reg != reg) {
        fprintf(stderr, "line %d: warning: %s: ", line->export_line->lineno, line->label);
        dump_register_mask(stderr, reg);
        fprintf(stderr, " may not be preserved\n");
      }
    }
  }
}

static int lint(Program *prog)
{
  int keeps = 0;
  int status = collect_calls(prog->head);
  for (Line *entry = prog->head; entry; entry = entry->next) {
    const Call *call = entry->call;
    if (!call) {
      continue;
    }
    keeps |= call->keeps;
    analyze_liveness(prog->tail, S | call->out);
    int missing = entry->live & (A | B | X | HNZVC) & ~call->in;
    if (missing) {
      fprintf(stderr, "line %d: warning: %s: missing input ",
              entry->export_line->lineno, call->name);
      dump_register_mask(stderr, missing);
      fputc('\n', stderr);
    }
  }
  if (keeps) {
    lint_keeps(prog, keeps);
  }
  return status;
}

// Branch distances

// Count [first, end) using the maximum size of each Jxx.
static bool fits_in_bytes(const Line *first, const Line *end, int limit)
{
  for (const Line *p = first; p != end; p = p->next) {
    if (!p || is_register_barrier(p)) {
      return false;
    }
    if (p->op == OP_NONE || p->op == OP_LABEL) {
      continue;
    }
    int size = instructions[p->op].size[p->mode];
    if (!size || size > limit) {
      return false;
    }
    limit -= size;
  }
  return true;
}

static bool is_branch_in_range(const Line *line)
{
  // A backward displacement includes the two bytes of BRA itself.
  return fits_in_bytes(line->next, line->target, 127)
      || fits_in_bytes(line->target, line, 126);
}

// Branch simplification

// BRA L / L: -> L:
static bool remove_branches_to_next(Program *prog)
{
  bool changed = false;
  Line *last = NULL;

  for (Line *line = prog->head; line; line = line->next) {
    line->representative = NULL;
  }

  Line *prev;
  for (Line *line = prog->tail; line; line = prev) {
    prev = line->prev;
    if (line->locked || line->unsupported) {
      last = NULL;
      continue;
    }
    if (line->op == OP_NONE) {
      continue;
    }
    if (line->op == OP_LABEL) {
      if (!last) {
        last = line;
      }
      line->representative = last;
      continue;
    }

    // Do not turn a trailing ;@ comment into a directive.
    if (last && line->target && line->target->representative == last
        && strncmp(line->comment, ";@", 2)) {
      remove_instruction(prog, line);
      changed = true;
      continue;
    }
    last = NULL;
  }
  return changed;
}

// JMP L1 / ... / L1: JMP L2 -> JMP L2
static Line *follow_jumps(Line *label)
{
  Line *p = label;
  while (p->jump_target && !p->visited) {
    p->visited = true;
    p = p->jump_target;
  }

  // A visited label without a final target leads to a cycle.
  Line *dest = p->visited ? p->final_target : p;
  if (!dest) {
    return NULL;
  }
  while (label->jump_target && !label->final_target) {
    label->final_target = dest;
    label = label->jump_target;
  }
  return dest;
}

static void redirect_jump(Line *line, Line *target)
{
  line->operand = target->label;
  line->target = target;
}

static bool resolve_jump_chains(Program *prog)
{
  Line *target = NULL;
  for (Line *line = prog->tail; line; line = line->prev) {
    if (line->locked || line->unsupported) {
      target = NULL;
    } else if (line->op == OP_LABEL) {
      line->jump_target = target;
      line->visited = false;
      line->final_target = NULL;
    } else if (line->op != OP_NONE) {
      target = line->op == OP_JMP ? line->target : NULL;
    }
  }

  bool changed = false;
  for (Line *line = prog->head; line; line = line->next) {
    if (line->locked || line->op != OP_JMP || !line->target) {
      continue;
    }
    Line *dest = follow_jumps(line->target);
    if (dest && dest != line->target) {
      redirect_jump(line, dest);
      changed = true;
    }
  }
  return changed;
}

static bool try_merge_branches(Program *prog, Line *second)
{
  Line *first = second->prev;
  if (!second->target || !first || !first->target
      || first->locked || first->unsupported
      || !strncmp(first->comment, ";@", 2) || !strncmp(second->comment, ";@", 2)) {
    return false;
  }
  Flow flow = instructions[first->op].flow;
  if (flow != BXX && flow != JXX) {
    return false;
  }

  bool long_form = instructions[second->op].flow == JXX || second->op == OP_JMP;
  Conditions p = instructions[first->op].condition;
  Conditions q = instructions[second->op].condition;
  Conditions condition;
  if (first->target == second->target) {
    condition = p | q;
  } else if (first->target == second->next) {
    condition = ~p & q;
  } else {
    return false;
  }

  Opcode op = branch_opcode(condition);
  if (op == INVALID_OPCODE) {
    return false;
  }
  if (op == OP_NONE) {
    remove_instruction(prog, first);
    remove_instruction(prog, second);
    return true;
  }
  if (long_form) {
    op = instructions[op].long_op;
  }
  second->op = op;
  second->mode = address_mode(op, second->operand);
  remove_instruction(prog, first);
  return true;
}

static bool try_remove_unreachable(Program *prog, Line *line)
{
  Flow flow = instructions[line->op].flow;
  if (flow != JUMP && flow != RETURN) {
    return false;
  }

  Line *p = line->next;
  if (!p || p->locked || p->unsupported) {
    return false;
  }
  if (p->op == OP_NONE || p->op == OP_LABEL
      || instructions[p->op].flow == DIRECTIVE) {
    return false;
  }
  if (!strncmp(p->comment, ";@", 2)) {
    return false;
  }

  remove_instruction(prog, p);
  return true;
}

// Compare instructions

// CMPB #n / Bxx / SUBB #n -> SUBB #n / Bxx
// BITB #n / Bxx / ANDB #n -> ANDB #n / Bxx
static bool merge_compares(Program *prog)
{
  bool changed = false;
  for (Line *branch = prog->head; branch; branch = branch->next) {
    Flow flow = instructions[branch->op].flow;
    if (!branch->target || (flow != BXX && flow != JXX)) {
      continue;
    }
    Line *cmp = branch->prev;
    Line *op = branch->next;
    if (!cmp || !op || is_register_barrier(cmp) || is_register_barrier(branch)
        || is_register_barrier(op)) {
      continue;
    }
    if (cmp->mode != IMMEDIATE || op->mode != IMMEDIATE) {
      continue;
    }
    if (!((cmp->op == OP_CMPA && op->op == OP_SUBA)
          || (cmp->op == OP_CMPB && op->op == OP_SUBB)
          || (cmp->op == OP_BITA && op->op == OP_ANDA)
          || (cmp->op == OP_BITB && op->op == OP_ANDB))) {
      continue;
    }

    if (!same_operand(cmp, op)) {
      continue;
    }

    // Only the taken path loses the old accumulator value.
    if (branch->target->live & instructions[cmp->op].read_mask) {
      continue;
    }

    cmp->op = op->op;
    remove_instruction(prog, op);
    changed = true;
  }
  return changed;
}

static bool simplify_branches(Program *prog)
{
  bool changed = remove_branches_to_next(prog);
  changed |= resolve_jump_chains(prog);

  Line *next;
  for (Line *line = prog->head; line; line = next) {
    if (line->locked || line->unsupported) {
      next = line->next;
      continue;
    }
    while (try_remove_unreachable(prog, line)) {
      changed = true;
    }
    next = line->next;
    if (try_merge_branches(prog, line)) {
      changed = true;
    }
  }
  return changed;
}

static bool simplify_known_branches(Program *prog)
{
  bool changed = false;
  Line *next;
  for (Line *line = prog->head; line; line = next) {
    next = line->next;
    Flow flow = instructions[line->op].flow;
    if ((flow != BXX && flow != JXX) || !line->target || is_register_barrier(line)) {
      continue;
    }

    Opcode op = simplify_branch(line->op, line->before.conditions);
    if (op == line->op) {
      continue;
    }
    if (op == OP_NONE) {
      remove_instruction(prog, line);
    } else {
      line->op = op;
      line->mode = address_mode(op, line->operand);
    }
    changed = true;
  }
  return changed;
}

static bool remove_unused_labels(Program *prog)
{
  bool changed = false;
  Line *next;
  for (Line *line = prog->head; line; line = next) {
    next = line->next;
    if (!is_resolvable_label(line) || line->branch_count || line->export_line
        || line->has_other_refs || line->locked || !strncmp(line->comment, ";@", 2)) {
      continue;
    }
    if (*line->comment) {
      line->op = OP_NONE;
      line->label = "";
    } else {
      unlink_line(prog, line);
    }
    changed = true;
  }
  return changed;
}

// JMP -> BRA
static void shorten_jumps(Program *prog)
{
  bool changed;
  do {
    changed = false;
    for (Line *line = prog->head; line; line = line->next) {
      if (line->op != OP_JMP || line->mode != EXTENDED || !line->target
          || is_register_barrier(line) || is_register_barrier(line->target)) {
        continue;
      }
      if (is_branch_in_range(line)) {
        line->op = OP_BRA;
        line->mode = RELATIVE;
        changed = true;
      }
    }
  } while (changed);
}

// Redundant instructions
// LDAB foo / LDAB foo -> LDAB foo

// A store is dead if every byte is overwritten before it can be read.
static bool overwritten_store(const Line *line)
{
  MemoryRange store;
  if (!parse_memory_range(line, &store)) return false;

  const Registers *regs = &line->before;
  int remaining = (1 << store.size) - 1;
  for (const Line *p = line->next; p; p = p->next) {
    const Instruction *ins = &instructions[p->op];
    if (p->entry || p->op == OP_LABEL || is_register_barrier(p)
        || ins->flow != NORMAL || (ins->write_mask & (X | S))) return false;
    if (p->mode == INHERENT || p->mode == IMMEDIATE) continue;
    MemoryRange range;
    if (strpbrk(p->operand, ".*") || !parse_memory_range(p, &range)) return false;

    bool store_only = p->op == OP_STAA || p->op == OP_STAB
        || p->op == OP_STX || p->op == OP_STS || p->op == OP_CLR;
    for (int i = 0; i < store.size; i++) {
      if (!(remaining & (1 << i))) continue;
      WordExpr addr = store.addr;
      addr.value += i;
      if (!may_overlap((MemoryRange){addr, 1}, range, regs)) continue;
      if (!store_only) return false;
      WordExpr a = resolve_address(addr, regs);
      WordExpr b = resolve_address(range.addr, regs);
      if (same_word_base(a, b) && (uint16_t)(a.value - b.value) < range.size) {
        remaining &= ~(1 << i);
      }
    }
    if (!remaining) return true;
  }
  return false;
}

static bool is_redundant_instruction(const Line *line)
{
  const Instruction *ins = &instructions[line->op];

  if (is_register_barrier(line) || strpbrk(line->operand, ".*")) {
    return false;
  }
  if (ins->flow != NORMAL || !ins->write_mask || (ins->write_mask & I)) {
    return false;
  }
  if (line->changes & (S | line->live)) {
    return false;
  }

  WordExpr addr;
  return line->mode == INHERENT
      || line->mode == IMMEDIATE
      || parse_location(line, &addr);
}

// Replacements must produce equal results for common writes.
static int replacement_changes(const Line *line, Opcode op)
{
  const Instruction *from = &instructions[line->op];
  const Instruction *to = &instructions[op];
  Bits cc = ccr_bits(line->before.conditions);

  int changes = from->write_mask & ~to->write_mask & line->changes;
  changes |= to->write_mask & ~from->write_mask
           & ~((to->clear & cc.clear) | (to->set & cc.set));
  return changes;
}

// Track changes caused by replacements until overwritten.
static void mark_dirty(Line *line, int dirty)
{
  while (line && dirty) {
    // Propagate each register or flag once per instruction.
    dirty &= ~line->dirty;
    if (!dirty || is_register_barrier(line)) {
      return;
    }
    line->dirty |= dirty;

    switch (instructions[line->op].flow) {
    case NORMAL: {
      int overwrite_mask = instructions[line->op].write_mask;
      if (line->replacement != INVALID_OPCODE) {
        overwrite_mask &= instructions[line->replacement].write_mask;
      }
      dirty &= ~(overwrite_mask & ~MEM);
      break;
    }
    case CALL: {
      const Call *call = call_for_line(line);
      dirty &= (call ? call->keeps : 0) | MEM;
      break;
    }
    case JUMP:
      line = line->target;
      continue;
    case BXX:
    case JXX:
      mark_dirty(line->target, dirty);
      break;
    default:
      return;
    }
    line = line->next;
  }
}

static bool can_replace(const Line *line)
{
  const Instruction *from = &instructions[line->op];
  const Instruction *to = &instructions[line->replacement];
  return !(line->dirty &
           (to->read_mask | (from->write_mask & ~to->write_mask & line->live)));
}

static void replace_instruction(Program *prog, Line *line)
{
  if (line->replacement == OP_NONE) {
    remove_instruction(prog, line);
  } else {
    line->op = line->replacement;
    line->operand = "";
    line->mode = INHERENT;
  }
}

static bool apply_replacements(Program *prog)
{
  Line *first = NULL;
  for (Line *line = prog->head; line; line = line->next) {
    line->dirty = 0;
    if (!first && line->replacement != INVALID_OPCODE) {
      first = line;
    }
  }
  if (!first) {
    return false;
  }

  // Assume all candidates are replaced.
  for (Line *line = first; line; line = line->next) {
    if (line->replacement != INVALID_OPCODE) {
      mark_dirty(line->next, replacement_changes(line, line->replacement));
    }
  }

  // Keep instructions that restore live values or need dirty inputs.
  bool changed = false;
  Line *next;
  for (Line *line = first; line; line = next) {
    next = line->next;
    if (line->replacement == INVALID_OPCODE || !can_replace(line)) {
      continue;
    }
    replace_instruction(prog, line);
    changed = true;
  }
  // A loop may mark every candidate dirty. Replacing one alone is safe.
  if (!changed) {
    replace_instruction(prog, first);
  }
  return true;
}

// CMPB #3 / TSTB / TSTB / BEQ L1: either TSTB can be removed, but not both.
static bool remove_redundant_instructions(Program *prog)
{
  // Prefer instructions that leave registers unchanged.
  bool prefer_unchanged = false;
  for (Line *line = prog->head; line; line = line->next) {
    if (instructions[line->op].write_mask & MEM) {
      if (!overwritten_store(line)) {
        line->live |= MEM;
      }
    }
    line->replacement = is_redundant_instruction(line) ? OP_NONE : INVALID_OPCODE;
    if (line->replacement == OP_NONE && !(line->changes & ~CCR)) {
      prefer_unchanged = true;
    }
  }

  if (prefer_unchanged) {
    for (Line *line = prog->head; line; line = line->next) {
      if (line->changes & ~CCR) {
        line->replacement = INVALID_OPCODE;
      }
    }
  }
  return apply_replacements(prog);
}

// TSX

// L: TSX -> TSX / L:
static bool can_move_tsx(const Line *label)
{
  // Forward branches
  for (const Line *p = label->prev; p; p = p->prev) {
    if (p->target != label) {
      continue;
    }
    if (!x_is_sp_plus_1(&p->before)) {
      return false;
    }
    // Moving TSX adds one byte to the forward displacement.
    if (p->op != OP_JMP && instructions[p->op].flow != JXX
        && !fits_in_bytes(p->next, label, 126)) {
      return false;
    }
  }

  // Backward branches
  for (const Line *p = label->next; p; p = p->next) {
    if (p->target == label && !x_is_sp_plus_1(&p->before)) {
      return false;
    }
  }
  return true;
}

static Line *find_movable_tsx(Line *head)
{
  for (Line *label = head; label; label = label->next) {
    if (label->op != OP_LABEL || label->entry || !label->reached || is_register_barrier(label)) {
      continue;
    }
    if (!label->prev || is_register_barrier(label->prev)) {
      continue;
    }
    Flow flow = instructions[label->prev->op].flow;
    if (flow == JUMP || flow == RETURN) {
      continue;
    }
    Line *tsx = label->next;
    if (!tsx || tsx->op != OP_TSX || is_register_barrier(tsx) || x_is_sp_plus_1(&tsx->before)) {
      continue;
    }

    if (can_move_tsx(label)) {
      return tsx;
    }
  }
  return NULL;
}

static void move_tsx_before_label(Program *prog, Line *tsx)
{
  Line *label = tsx->prev;
  unlink_line(prog, tsx);
  tsx->prev = label->prev;
  tsx->next = label;
  label->prev->next = tsx;
  label->prev = tsx;
}

static Line *find_tsx_end(Line *tsx, int delta)
{
  bool indexed = false;
  for (Line *p = tsx->next; p; p = p->next) {
    const Instruction *ins = &instructions[p->op];
    if (p->entry || p->op == OP_LABEL || is_register_barrier(p) || ins->flow != NORMAL) {
      return NULL;
    }
    // STX and CPX read X itself, even in indexed mode.
    if (ins->read_mask & X) {
      return NULL;
    }
    if (p->mode == INDEXED) {
      WordExpr addr;
      if (!parse_address(p, &addr)) {
        return NULL;
      }
      int offset = addr.value + delta;
      if (offset < 0 || offset > 255) {
        return NULL;
      }
      indexed = true;
    }
    if ((ins->write_mask & X) || !(p->live & X)) {
      return indexed ? p : NULL;
    }
  }
  return NULL;
}

// INS / TSX / LDX 0,X -> INS / LDX 1,X
static bool remove_tsx(Program *prog)
{
  for (Line *tsx = prog->head; tsx; tsx = tsx->next) {
    int offset;
    if (tsx->op != OP_TSX || is_register_barrier(tsx)
        || !get_x_sp_offset(&tsx->before, &offset) || offset == 1) {
      continue;
    }
    int delta = 1 - offset;
    Line *end = find_tsx_end(tsx, delta);
    if (!end) {
      continue;
    }

    // The difference between the two X values stays fixed even if SP moves.
    for (Line *p = tsx->next; p != end->next; p = p->next) {
      if (p->mode != INDEXED) {
        continue;
      }
      WordExpr addr;
      if (!parse_address(p, &addr)) {
        abort();
      }
      char buf[16];
      snprintf(buf, sizeof(buf), "%d,x", addr.value + delta);
      p->operand = strdup(buf);
      if (!p->operand) {
        perror("strdup");
        exit(1);
      }
    }
    remove_instruction(prog, tsx);
    return true;
  }
  return false;
}

// Register and memory transfers

// PSHB / LDAB foo / PULA -> TBA / LDAB foo
static bool remove_stack_transfer(Program *prog)
{
  for (Line *push = prog->head; push; push = push->next) {
    if (push->op != OP_PSHB && push->op != OP_PSHA) {
      continue;
    }
    bool from_b = push->op == OP_PSHB;
    Opcode src = from_b ? OP_LDAB : OP_LDAA;
    Line *load = push->next;
    if (!load || load->op != src) {
      continue;
    }
    Line *pull = load->next;
    if (!pull || pull->op != (from_b ? OP_PULA : OP_PULB)) {
      continue;
    }
    if (is_register_barrier(push) || is_register_barrier(load) || is_register_barrier(pull)
        || strpbrk(load->operand, ".*")) {
      continue;
    }
    // With X = SP + 1 before the push, the saved byte is at X - 1.
    if (load->mode == INDEXED && !x_is_sp_plus_1(&push->before)) {
      continue;
    }

    Line *dst = push->prev;
    if (dst && dst->op == src && !is_register_barrier(dst)
        && !strpbrk(dst->operand, ".*")) {
      Line *next = pull->next;
      // Load the tested register last. Leave carry handling to TSTA/TSTB.
      if (next && next->op == (from_b ? OP_TSTA : OP_TSTB) && !is_register_barrier(next)) {
        char *operand = dst->operand;
        AddrMode mode = dst->mode;
        dst->operand = load->operand;
        dst->mode = load->mode;
        load->operand = operand;
        load->mode = mode;
        dst = load;
      }
      dst->op = from_b ? OP_LDAA : OP_LDAB;
      remove_instruction(prog, push);
    } else {
      push->op = from_b ? OP_TBA : OP_TAB;
    }
    remove_instruction(prog, pull);
    return true;
  }
  return false;
}

// STAB foo / ... / LDAB foo / STAB bar -> STAB foo / STAB bar / ...
static Line *find_transfer_source(Line *load, MemoryRange src, MemoryRange dst)
{
  const Registers *regs = &load->before;
  WordExpr from = resolve_address(src.addr, regs);

  for (Line *p = load->prev; p; p = p->prev) {
    const Instruction *ins = &instructions[p->op];
    if (is_register_barrier(p) || p->op == OP_LABEL || ins->flow != NORMAL
        || ((ins->read_mask | ins->write_mask) & S) || (ins->write_mask & X)) {
      break;
    }
    if (p->mode == INHERENT || p->mode == IMMEDIATE) {
      continue;
    }

    MemoryRange range;
    if (!parse_memory_range(p, &range)) {
      break;
    }
    if ((p->op == OP_LDAA || p->op == OP_LDAB || p->op == OP_STAA || p->op == OP_STAB)
        && same_word_expr(resolve_address(range.addr, regs), from)) {
      return p;
    }
    if ((ins->write_mask & MEM) && may_overlap(range, src, regs)) {
      break;
    }
    if (may_overlap(range, dst, regs)) {
      break;
    }
  }
  return NULL;
}

static bool move_transfer(Program *prog)
{
  for (Line *load = prog->head; load && load->next; load = load->next) {
    Line *store = load->next;
    if (!((load->op == OP_LDAA && store->op == OP_STAA)
          || (load->op == OP_LDAB && store->op == OP_STAB))) {
      continue;
    }
    if (load->mode == IMMEDIATE || is_register_barrier(load) || is_register_barrier(store)) {
      continue;
    }
    MemoryRange from, to;
    if (!parse_memory_range(load, &from) || !parse_memory_range(store, &to)
        || may_overlap(from, to, &load->before)) {
      continue;
    }
    Line *src = find_transfer_source(load, from, to);
    if (!src) {
      continue;
    }
    if (store->live & instructions[load->op].write_mask) {
      continue;
    }
    if (src->op == OP_LDAA || src->op == OP_STAA) {
      store->op = OP_STAA;
    } else {
      store->op = OP_STAB;
    }
    unlink_line(prog, store);
    store->prev = src;
    store->next = src->next;
    src->next->prev = store;
    src->next = store;
    remove_instruction(prog, load);
    return true;
  }
  return false;
}

// Instruction shortening

// ANDB #0 -> LDAB #0
// CMPB #0 -> TSTB
static void simplify_immediate_zero(Program *prog)
{
  for (Line *line = prog->head; line; line = line->next) {
    if (is_register_barrier(line) || line->mode != IMMEDIATE) {
      continue;
    }
    ByteExpr imm;
    if (!parse_imm8(line, &imm) || imm.word.base != BASE_NONE || imm.word.value) {
      continue;
    }

    switch (line->op) {
    case OP_ANDA:
      line->op = OP_LDAA;
      break;
    case OP_ANDB:
      line->op = OP_LDAB;
      break;
    case OP_CMPA:
    case OP_CMPB:
      line->op = line->op == OP_CMPA ? OP_TSTA : OP_TSTB;
      line->mode = INHERENT;
      line->operand = "";
      break;
    default:
      break;
    }
  }
}

// LDAB #0 -> CLRB if C is unchanged or dead
// LDAB foo -> TAB if A == [foo]
static Opcode shorter_load(const Line *line, const Registers *regs, ValueId id)
{
  bool to_a = line->op == OP_LDAA;
  int new_value = number_of(regs->values[id].bits);
  if (new_value == 0) {
    Opcode op = to_a ? OP_CLRA : OP_CLRB;
    if (!(replacement_changes(line, op) & line->live)) {
      return op;
    }
  }

  if (same_byte(regs, id, reg_value(regs, to_a ? B : A))) {
    return to_a ? OP_TBA : OP_TAB;
  }

  int old_value = number_of(value_of(&line->before, to_a ? A : B)->bits);
  if (new_value < 0 || old_value < 0) {
    return INVALID_OPCODE;
  }
  // INC from 127 and DEC from 128 set V. A load clears V.
  if (old_value != 127 && (uint8_t)(old_value + 1) == new_value) {
    return to_a ? OP_INCA : OP_INCB;
  }
  if (old_value != 128 && (uint8_t)(old_value - 1) == new_value) {
    return to_a ? OP_DECA : OP_DECB;
  }
  return INVALID_OPCODE;
}

// ADDB #1 -> INCB
static Opcode shorter_alu(const Line *line, int value)
{
  static const struct {
    Opcode op;
    int value;
    Opcode replacement;
  } rules[] = {
    {OP_ADDA,   1, OP_INCA},
    {OP_ADDB,   1, OP_INCB},
    {OP_SUBA,   1, OP_DECA},
    {OP_SUBB,   1, OP_DECB},
    {OP_ADDA, 255, OP_DECA},
    {OP_ADDB, 255, OP_DECB},
    {OP_SUBA, 255, OP_INCA},
    {OP_SUBB, 255, OP_INCB},
    {OP_EORA, 255, OP_COMA},
    {OP_EORB, 255, OP_COMB},
  };

  for (size_t i = 0; i < sizeof(rules) / sizeof(rules[0]); i++) {
    if (rules[i].op == line->op && rules[i].value == value) {
      return rules[i].replacement;
    }
  }
  return INVALID_OPCODE;
}

static bool shorten_instructions(Program *prog)
{
  for (Line *line = prog->head; line; line = line->next) {
    line->replacement = INVALID_OPCODE;
    if (is_register_barrier(line) || strpbrk(line->operand, ".*")) {
      continue;
    }

    Opcode op;
    Registers regs = line->before;
    ValueId src;
    switch (line->op) {
    case OP_LDAA:
    case OP_LDAB:
      src = byte_value(&regs, line);
      op = shorter_load(line, &regs, src);
      break;
    case OP_ADDA:
    case OP_ADDB:
    case OP_SUBA:
    case OP_SUBB:
    case OP_EORA:
    case OP_EORB:
      src = byte_value(&regs, line);
      op = shorter_alu(line, number_of(regs.values[src].bits));
      break;
    default:
      continue;
    }

    if (op != INVALID_OPCODE && !(replacement_changes(line, op) & line->live)) {
      line->replacement = op;
    }
  }
  return apply_replacements(prog);
}

// Optimization

static void optimize(Program *prog)
{
  int live_at_return = ALL;
  if (default_call) {
    live_at_return = S | default_call->out | default_call->keeps;
  }
  simplify_immediate_zero(prog);

  // Repeat analysis after each transformation.
  for (;;) {
    // Simplify branches before data flow analysis.
    resolve_labels(prog->head);
    if (simplify_branches(prog) || remove_unused_labels(prog)) {
      continue;
    }

    // Backward: live registers and flags.
    analyze_liveness(prog->tail, live_at_return);
    if (merge_compares(prog)) {
      continue;
    }

    // Forward: register values and flags.
    analyze_registers(prog->head);
    if (simplify_known_branches(prog)) {
      continue;
    }

    if (move_tsx) {
      Line *tsx = find_movable_tsx(prog->head);
      if (tsx) {
        move_tsx_before_label(prog, tsx);
        continue;
      }
    }

    // Preserve transfer and indexed-addressing patterns until rewritten.
    if (remove_stack_transfer(prog)) {
      continue;
    }
    if (move_transfer(prog)) {
      continue;
    }
    if (remove_tsx(prog)) {
      continue;
    }
    if (remove_redundant_instructions(prog)) {
      continue;
    }
    if (shorten_instructions(prog)) {
      continue;
    }
    break;
  }

  // Shorten jumps after all other transformations.
  shorten_jumps(prog);
}

// Output

static void dump_register_state(const Line *line)
{
  for (; line; line = line->next) {
    const Registers *regs = &line->before;
    printf("%d|%s|%s", line->lineno, instructions[line->op].name, line->operand);
    const Value *list[] = {
      value_of(regs, A), value_of(regs, B),
      value_of(regs, XH), value_of(regs, XL),
      value_of(regs, SH), value_of(regs, SL),
    };
    const char *names[] = {"A", "B", "XH", "XL", "SH", "SL"};
    for (int i = 0; i < 6; i++) {
      const char *name = names[i];
      int value = number_of(list[i]->bits);
      if (value >= 0) {
        printf("|%s=%u", name, (unsigned)value);
      }
      for (int j = (int)regs->nmemory - 1; j >= 0; j--) {
        if (!same_byte(regs, regs->refs[i], regs->memory[j].value)) {
          continue;
        }
        WordExpr loc = regs->memory[j].addr;
        if (loc.base == BASE_X) {
          printf("|%s=[%u,x]", name, (unsigned)loc.value);
        } else {
          printf("|%s=[%.*s", name, (int)loc.len, loc.symbol);
          if (loc.value) {
            printf("%+d", (int16_t)loc.value);
          }
          putchar(']');
        }
      }
    }
    if (same_byte(regs, reg_value(regs, A), reg_value(regs, B))) {
      printf("|A=B");
    }
    int offset;
    if (get_x_sp_offset(regs, &offset)) {
      printf("|X=SP%+d", offset);
    }
    printf("\n");
  }
}

static void output(Line *line)
{
  for (; line; line = line->next) {
    switch (line->op) {
    case OP_NONE:
      break;
    case OP_LABEL:
      printf("%s:", line->label);
      break;
    case OP_EQU:
      printf("%s\t%s", line->label, instructions[line->op].name);
      break;
    default:
      printf("\t%s", instructions[line->op].name);
      break;
    }
    if (*line->operand) {
      printf("\t%s", line->operand);
    }
    if (*line->comment) {
      printf("\t%s", line->comment);
    }
    printf("\n");
  }
}

static void usage(void)
{
  fprintf(stderr, "usage: zopt6800 [--dump | --dump-registers | --lint] "
                  "[-f[no-]move-tsx] [rules ...]\n");
  exit(2);
}

static int parse_options(int argc, char **argv)
{
  static const struct option long_options[] = {
    {"dump-registers", no_argument, NULL, 'R'},
    {"lint", no_argument, NULL, 'l'},
    {"dump", no_argument, NULL, 'd'},
    {NULL, 0, NULL, 0}
  };

  bool conflict = false;
  int move_tsx_option = -1;
  int c;
  while ((c = getopt_long(argc, argv, "f:", long_options, NULL)) != -1) {
    Mode selected;
    switch (c) {
    case 'l':
      selected = MODE_LINT;
      break;
    case 'R':
      selected = MODE_DUMP_REGISTERS;
      break;
    case 'd':
      selected = MODE_DUMP;
      break;
    case 'f':
      if (!strcmp(optarg, "move-tsx")) {
        move_tsx_option = 1;
      } else if (!strcmp(optarg, "no-move-tsx")) {
        move_tsx_option = 0;
      } else {
        usage();
      }
      continue;
    default:
      usage();
    }
    if (mode != MODE_OPTIMIZE && mode != selected) {
      conflict = true;
    }
    mode = selected;
  }
  if (conflict) {
    usage();
  }
  return move_tsx_option;
}

int main(int argc, char **argv)
{
  int move_tsx_option = parse_options(argc, argv);
  for (int i = optind; i < argc; i++) {
    if (access(argv[i], R_OK) < 0) {
      perror(argv[i]);
      exit(1);
    }
  }

  char *input = read_input(stdin, "stdin");
  Program prog = read_lines(input);

  mark_locked_lines(prog.head);
  for (int i = optind; i < argc; i++) {
    Rule *rules = read_rule_file(argv[i]);
    if (!rules || mode == MODE_LINT) {
      continue;
    }
    int pass = 0;
    while (apply_rules(&prog, rules)) {
      if (++pass >= MAX_RULE_PASSES) {
        fprintf(stderr, "%s: external rules did not converge after %d passes\n", argv[i], pass);
        exit(1);
      }
    }
  }
  if (move_tsx_option != -1) {
    move_tsx = move_tsx_option;
  }
  if (mode != MODE_OPTIMIZE) {
    resolve_labels(prog.head);
  }

  switch (mode) {
  case MODE_LINT:
    return lint(&prog);
  case MODE_DUMP_REGISTERS:
    analyze_registers(prog.head);
    dump_register_state(prog.head);
    break;
  case MODE_DUMP:
    dump(prog.head);
    break;
  case MODE_OPTIMIZE:
    optimize(&prog);
    output(prog.head);
    break;
  }

  fflush(stdout);
  if (ferror(stdout)) {
    return 1;
  }
  return 0;
}
