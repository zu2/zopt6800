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
  BASE_UNKNOWN,
  BASE_CONST,
  BASE_SYMBOL,
  BASE_INPUT,
  BASE_SYMBOL_HIGH,
  BASE_SYMBOL_LOW,
  BASE_UNUSED,
} ExprBase;

typedef struct {
  const char *symbol;
  size_t len;
  uint16_t offset;
  ExprBase base;
  unsigned base_id;
  uint16_t high_offset;
} Expr;

typedef struct {
  Expr addr;
  int size;
} MemoryRange;

typedef unsigned ValueId;

typedef enum {
  VALUE_PLAIN, VALUE_ADD, VALUE_SUB, VALUE_ROL, VALUE_ROR,
  VALUE_BIT0, VALUE_BIT7, VALUE_CCR,
} ValueKind;

typedef struct {
  Expr relation;
  Bits bits;
  ValueId high, low; // Observed bytes of a word.
  bool word;
  ValueKind kind;
  union {
    struct {
      ValueId lhs, rhs, carry;
    } arithmetic;
    ValueId source;
  };
} Value;

typedef struct {
  ValueId addr, value;
} MemoryByte;

typedef enum { CMP_NONE, CMP_BYTE, CMP_WORD, CMP_BIT } Compare;
typedef struct {
  ValueId a, b, x, sp, c;
  ValueId n, z; // Values tested by N and Z.
  ValueId cmp_lhs, cmp_rhs;
  Value *values;
  unsigned nvalues, last_base_id;
  MemoryByte *memory;
  unsigned nmemory;
  Conditions ccr;
  Compare cmp;
  int cmp_flags;
} CpuState;

static CpuState initial_state;

static void *checked_realloc(void *ptr, size_t size)
{
  if (!size) {
    free(ptr);
    return NULL;
  }
  void *p = realloc(ptr, size);
  if (!p) {
    perror("realloc");
    exit(1);
  }
  return p;
}

static void free_state(CpuState *regs)
{
  free(regs->values);
  free(regs->memory);
}

static void copy_state(CpuState *dst, const CpuState *src)
{
  CpuState copy = *src;
  assert(src->nvalues);
  size_t size = (src->nvalues + 1) * sizeof(Value);
  copy.values = checked_realloc(NULL, size);
  memcpy(copy.values, src->values, size);
  size = src->nmemory * sizeof(MemoryByte);
  copy.memory = checked_realloc(NULL, size);
  if (size) {
    memcpy(copy.memory, src->memory, size);
  }
  free_state(dst);
  *dst = copy;
}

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
  unsigned scan_pos;  // Current list position, not the input line number
  bool entry;    // Control can enter with unknown register values
  const CpuState *before;
  CpuState after;
  int changes;   // CpuState, flags and memory that may change

  // Backward liveness analysis
  int live;  // CpuState and flags live after execution

  // Instruction replacement
  int dirty;  // Registers and flags that may differ on entry
  Opcode replacement;
  int replacement_changes;

  // Calling convention checks
  const Call *call;  // Convention of an exported label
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

static void parse_line(Program *prog, char *text, int lineno)
{
  Line *line = new_line(lineno);
  append_line(prog, line);
  char *p = skip_space(text);

  while (*p && *p != ';') {
    if (line->op == OP_LABEL) {
      line = new_line(lineno);
      append_line(prog, line);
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
      return;
    }

    line->mode = address_mode(op, line->operand);
    if (line->mode == INVALID_MODE) {
      fprintf(stderr, "line %d: invalid addressing mode: %s %s\n",
              lineno, instructions[op].name, line->operand);
      exit(1);
    }
    return;
  }

  line->comment = p;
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
    parse_line(&prog, text, lineno++);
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
    if (flow == CALL) {
      line->target = label;
    }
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
        Opcode op = branch_opcode(~ins->condition);
        if (ins->flow == JXX) {
          op = instructions[op].long_op;
        }
        printf("|%s", instructions[op].name);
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
  if (!*line->operand || *skip_symbol(line->operand)) {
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
static const char *parse_expr(const char *p, Expr *expr)
{
  *expr = (Expr){.base = BASE_CONST};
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
      expr->offset += subtract ? -n : n;
      p = end;
    } else {
      // At most one symbol, with a positive sign.
      const char *end = skip_symbol((char *)p);
      if (end == p || subtract || expr->base != BASE_CONST) {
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

static bool same_base(Expr a, Expr b)
{
  if (a.base != b.base) {
    return false;
  }
  if (a.base == BASE_UNKNOWN || a.base == BASE_INPUT) {
    return a.base_id == b.base_id;
  }
  if (a.base == BASE_SYMBOL_HIGH && a.high_offset != b.high_offset) return false;
  if (a.base != BASE_SYMBOL && a.base != BASE_SYMBOL_HIGH && a.base != BASE_SYMBOL_LOW) {
    return true;
  }
  return a.len == b.len && !memcmp(a.symbol, b.symbol, a.len);
}

static bool same_expr(Expr a, Expr b)
{
  return a.offset == b.offset && same_base(a, b);
}


static Expr projection(Expr word, bool high)
{
  if (word.base == BASE_CONST) {
    word.offset = high ? word.offset >> 8 : (uint8_t)word.offset;
  } else if (word.base == BASE_SYMBOL) {
    word.base = high ? BASE_SYMBOL_HIGH : BASE_SYMBOL_LOW;
    word.high_offset = high ? word.offset : 0;
    word.offset = high ? 0 : (uint8_t)word.offset;
  } else {
    word = (Expr){0};
  }
  return word;
}

static bool parse_imm8(const Line *line, Expr *expr)
{
  if (line->mode != IMMEDIATE) {
    return false;
  }

  const char *p = line->operand + 1;
  char prefix = *p;
  if (prefix == '<' || prefix == '>') {
    p++;
  }
  Expr word;
  const char *end = parse_expr(p, &word);
  if (!end || *end) {
    return false;
  }

  *expr = projection(word, prefix == '>');
  return true;
}

static bool parse_imm16(const Line *line, Expr *expr)
{
  if (line->mode != IMMEDIATE) {
    return false;
  }
  const char *end = parse_expr(line->operand + 1, expr);
  return end && !*end;
}

// Memory addresses and access sizes

static bool parse_address(const Line *line, Expr *addr)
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
    if (addr->base != BASE_CONST || addr->offset > 255 || strcasecmp(end, ",x")) {
      return false;
    }
    return true;
  }
  return !*end;
}

static Expr next_byte(Expr addr)
{
  addr.offset++;
  return addr;
}

// Register values
// TAB shares one Value between A and B. INCB separates B from A.

static Bits bits_of(uint8_t value)
{
  return (Bits){(uint8_t)~value, value};
}

static void record_bits(Bits *v, Bits bits)
{
  v->clear |= bits.clear;
  v->set |= bits.set;
}

static int number_of(Bits bits)
{
  return (bits.clear ^ bits.set) == 255 ? bits.set : -1;
}

static int bit_value(Bits bits, int mask)
{
  if (bits.set & mask) return 1;
  if (bits.clear & mask) return 0;
  return -1;
}

static Value *value_at(CpuState *regs, ValueId id)
{
  assert(regs->values[id].relation.base != BASE_UNUSED);
  return &regs->values[id];
}

static const Value *value_at_const(const CpuState *regs, ValueId id)
{
  static const Value unknown;
  if (!id) return &unknown;
  assert(regs->values[id].relation.base != BASE_UNUSED);
  return &regs->values[id];
}

static ValueId high_part(const CpuState *regs, ValueId id)
{
  return value_at_const(regs, id)->high;
}

static ValueId low_part(const CpuState *regs, ValueId id)
{
  const Value *v = value_at_const(regs, id);
  return v->high ? v->low : id;
}

static ValueId reg_value(const CpuState *regs, int reg)
{
  switch (reg) {
  case A: return regs->a;
  case B: return regs->b;
  case C: return regs->c;
  case XH: return high_part(regs, regs->x);
  case XL: return low_part(regs, regs->x);
  case SH: return high_part(regs, regs->sp);
  case SL: return low_part(regs, regs->sp);
  default: abort();
  }
}

static const Value *value_of(const CpuState *regs, int reg)
{
  return value_at_const(regs, reg_value(regs, reg));
}

static Expr new_unknown_expr(CpuState *regs)
{
  return (Expr){.base = BASE_UNKNOWN, .base_id = ++regs->last_base_id};
}

static ValueId append_value(CpuState *regs, Value value)
{
  regs->values = checked_realloc(regs->values, (regs->nvalues + 2) * sizeof(Value));
  if (!regs->nvalues) {
    regs->values[0] = (Value){0};
  }
  regs->values[++regs->nvalues] = value;
  return regs->nvalues;
}

static ValueId make_byte(CpuState *regs, Value value)
{
  int n = number_of(value.bits);
  if (n >= 0) {
    value.relation = (Expr){.base = BASE_CONST, .offset = n};
  } else if (value.relation.base == BASE_CONST) {
    value.bits = bits_of(value.relation.offset);
  } else if (value.relation.base == BASE_UNKNOWN && !value.relation.base_id) {
    value.relation = new_unknown_expr(regs);
    return append_value(regs, value);
  }
  for (ValueId i = 1; i <= regs->nvalues; i++) {
    Value *v = &regs->values[i];
    if (!v->word && same_expr(v->relation, value.relation)) {
      // Creating an observation does not refine existing values yet.
      return i;
    }
  }
  return append_value(regs, value);
}

static Expr join_bytes(Expr hi, Expr lo)
{
  if (hi.base == BASE_CONST && lo.base == BASE_CONST) {
    return (Expr){.base = BASE_CONST, .offset = (hi.offset << 8) | lo.offset};
  }
  if (hi.base == BASE_SYMBOL_HIGH && !hi.offset && lo.base == BASE_SYMBOL_LOW
      && hi.len == lo.len && !memcmp(hi.symbol, lo.symbol, hi.len)
      && (uint8_t)hi.high_offset == lo.offset) {
    return (Expr){.base = BASE_SYMBOL, .symbol = hi.symbol, .len = hi.len, .offset = hi.high_offset};
  }
  return (Expr){.base = BASE_UNKNOWN};
}

static ValueId make_word(CpuState *regs, Expr relation, ValueId hi, ValueId lo)
{
  Expr joined = join_bytes(value_at_const(regs, hi)->relation, value_at_const(regs, lo)->relation);
  if (joined.base == BASE_CONST || (relation.base == BASE_UNKNOWN && joined.base == BASE_SYMBOL)) {
    relation = joined;
  }
  for (ValueId i = 1; i <= regs->nvalues; i++) {
    Value *v = &regs->values[i];
    if (v->word && ((v->high == hi && v->low == lo)
        || same_expr(v->relation, relation))) {
      if (!v->high) {
        v->high = hi;
        v->low = lo;
      }
      return i;
    }
  }
  if (relation.base == BASE_UNKNOWN && !relation.base_id) {
    relation = new_unknown_expr(regs);
  }
  return append_value(regs, (Value){.relation = relation, .high = hi, .low = lo, .word = true});
}

static ValueId find_word(const CpuState *regs, Expr relation)
{
  for (ValueId i = 1; i <= regs->nvalues; i++) {
    const Value *v = &regs->values[i];
    if (v->word && same_expr(v->relation, relation)) return i;
  }
  return 0;
}

static ValueId word_from_expr(CpuState *regs, Expr relation)
{
  ValueId id = find_word(regs, relation);
  if (id && high_part(regs, id)) return id;
  ValueId hi = make_byte(regs, (Value){.relation = projection(relation, true)});
  ValueId lo = make_byte(regs, (Value){.relation = projection(relation, false)});
  return make_word(regs, relation, hi, lo);
}

// Addresses need no byte projections until used as word values.
static ValueId address_value(CpuState *regs, Expr addr)
{
  ValueId id = find_word(regs, addr);
  if (id) return id;
  return append_value(regs, (Value){.relation = addr, .word = true});
}

static ValueId carry_value(CpuState *regs, Conditions ccr)
{
  Bits bits = {.clear = 0xfe};
  if (!ccr) return make_byte(regs, (Value){.bits = bits});
  if (!(ccr & CC_C)) {
    bits.clear |= 1;
  }
  if (!(ccr & ~CC_C)) {
    bits.set = 1;
  }
  return make_byte(regs, (Value){.bits = bits});
}

static void init_state(void)
{
  CpuState *regs = &initial_state;
  regs->a = make_byte(regs, (Value){0});
  regs->b = make_byte(regs, (Value){0});
  regs->x = word_from_expr(regs, (Expr){0});
  regs->sp = word_from_expr(regs, (Expr){0});
  regs->ccr = UINT64_MAX;
  regs->c = carry_value(regs, regs->ccr);
}

static Expr rebase(Expr v, Expr from, Expr to)
{
  to.offset += v.offset - from.offset;
  return to;
}

static void replace_value_id(CpuState *regs, ValueId from, ValueId to)
{
  ValueId *refs[] = {&regs->a, &regs->b, &regs->x, &regs->sp,
                    &regs->c, &regs->n, &regs->z, &regs->cmp_lhs, &regs->cmp_rhs};
  for (unsigned i = 0; i < sizeof(refs) / sizeof(*refs); i++) {
    if (*refs[i] == from) {
      *refs[i] = to;
    }
  }
  for (ValueId i = 1; i <= regs->nvalues; i++) {
    if (regs->values[i].high == from) {
      regs->values[i].high = to;
    }
    if (regs->values[i].low == from) {
      regs->values[i].low = to;
    }
    Value *v = &regs->values[i];
    switch (v->kind) {
    case VALUE_ADD: case VALUE_SUB: case VALUE_ROL: case VALUE_ROR:
      if (v->arithmetic.lhs == from) {
        v->arithmetic.lhs = to;
      }
      if (v->arithmetic.rhs == from) {
        v->arithmetic.rhs = to;
      }
      if (v->arithmetic.carry == from) {
        v->arithmetic.carry = to;
      }
      break;
    case VALUE_BIT0: case VALUE_BIT7: case VALUE_CCR:
      if (v->source == from) {
        v->source = to;
      }
      break;
    default:
      break;
    }
  }
  for (unsigned i = 0; i < regs->nmemory; i++) {
    if (regs->memory[i].addr == from) {
      regs->memory[i].addr = to;
    }
    if (regs->memory[i].value == from) {
      regs->memory[i].value = to;
    }
  }
  if (regs->values[from].word && !regs->values[to].high) {
    regs->values[to].high = regs->values[from].high;
    regs->values[to].low = regs->values[from].low;
  }
  regs->values[from] = (Value){.relation = {.base = BASE_UNUSED}};
}

static void unify_values(CpuState *regs, ValueId a, ValueId b);

// Rebase a word class and its addresses.
static void merge_word_class(CpuState *regs, Expr from, Expr to)
{
  for (ValueId i = 1; i <= regs->nvalues; i++) {
    Value *v = &regs->values[i];
    if (!v->word || !same_base(v->relation, from)) continue;
    v->relation = rebase(v->relation, from, to);
    if (v->high && v->relation.base == BASE_CONST) {
      Bits h = value_at_const(regs, v->high)->bits;
      Bits l = value_at_const(regs, v->low)->bits;
      int n = v->relation.offset;
      if ((((h.clear << 8) | l.clear) & n)
          || (((h.set << 8) | l.set) & ~n)) {
        regs->ccr = 0;
        return;
      }
      ValueId hi = make_byte(regs, (Value){.bits = bits_of(n >> 8)});
      ValueId lo = make_byte(regs, (Value){.bits = bits_of(n)});
      v = &regs->values[i];
      v->high = hi;
      v->low = lo;
    }
    for (ValueId j = 1; j <= regs->nvalues; j++) {
      const Value *w = &regs->values[j];
      if (i != j && w->word && same_expr(v->relation, w->relation)) {
        replace_value_id(regs, i, j);
        break;
      }
    }
  }
  unsigned n = 0;
  for (unsigned i = 0; i < regs->nmemory; i++) {
    MemoryByte m = regs->memory[i];
    Expr addr = value_at_const(regs, m.addr)->relation;
    if (addr.base == BASE_CONST) continue;
    unsigned j;
    for (j = 0; j < n; j++) {
      if (m.addr == regs->memory[j].addr) break;
    }
    if (j == n) {
      regs->memory[n++] = m;
    }
  }
  regs->nmemory = n;
  // Equivalence of derived word bytes and coincident memory values is not propagated yet.
}

// Rebase a byte class and update observed words.
static void merge_byte_class(CpuState *regs, Expr from, Expr to)
{
  for (ValueId i = 1; i <= regs->nvalues; i++) {
    Value *v = &regs->values[i];
    if (v->word || !same_base(v->relation, from)) continue;
    v->relation = rebase(v->relation, from, to);
    v->relation.offset &= 255;
    if (v->relation.base == BASE_CONST) {
      record_bits(&v->bits, bits_of(v->relation.offset));
    }
    if (v->bits.clear & v->bits.set) {
      regs->ccr = 0;
    }
    for (ValueId j = 1; j <= regs->nvalues; j++) {
      Value *w = &regs->values[j];
      if (i == j || w->word || !same_expr(v->relation, w->relation)) continue;
      record_bits(&w->bits, v->bits);
      if (w->bits.clear & w->bits.set) {
        regs->ccr = 0;
      }
      replace_value_id(regs, i, j);
      break;
    }
  }
  if (to.base != BASE_CONST) {
    for (ValueId i = 1; i <= regs->nvalues; i++) {
      Value *v = &regs->values[i];
      if (v->word || !same_base(v->relation, to)) continue;
      int n = number_of(v->bits);
      if (n >= 0) {
        merge_byte_class(regs, v->relation, (Expr){.base = BASE_CONST, .offset = n});
        return;
      }
    }
  }
  for (ValueId i = 1; i <= regs->nvalues; i++) {
    Value *v = &regs->values[i];
    if (!v->high) continue;
    Expr h = value_at_const(regs, v->high)->relation;
    Expr l = value_at_const(regs, v->low)->relation;
    if (!same_base(h, to) && !same_base(l, to)) continue;
    if (v->relation.base != BASE_CONST && h.base == BASE_CONST && l.base == BASE_CONST) {
      merge_word_class(regs, v->relation, join_bytes(h, l));
      continue;
    }
    for (ValueId j = 1; j < i; j++) {
      const Value *w = &regs->values[j];
      if (v->high != w->high || v->low != w->low) continue;
      unify_values(regs, i, j);
      v = &regs->values[i];
      if (!v->high || !regs->ccr) break;
    }
  }
}

// Unify only observed values.
static void unify_values(CpuState *regs, ValueId a, ValueId b)
{
  if (a == b) return;
  Value *v = value_at(regs, a), *w = value_at(regs, b);
  assert(v->word == w->word);
  Expr x = v->relation, y = w->relation;
  if (same_base(x, y)) {
    if (x.offset != y.offset) {
      regs->ccr = 0;
    }
    return;
  }
  if (y.base != BASE_UNKNOWN) {
    // Different named symbols are not assumed to be distinct.
    if (x.base != BASE_UNKNOWN) return;
    Expr tmp = x;
    x = y;
    y = tmp;
  }
  if (v->word) {
    merge_word_class(regs, y, x);
  } else {
    merge_byte_class(regs, y, x);
  }
}

static void restrict_value(CpuState *regs, ValueId id, Bits bits)
{
  Value *v = value_at(regs, id);
  record_bits(&v->bits, bits);
  if (v->bits.clear & v->bits.set) {
    regs->ccr = 0;
    return;
  }
  int n = number_of(v->bits);
  if (n >= 0 && v->relation.base != BASE_CONST) {
    merge_byte_class(regs, v->relation, (Expr){.base = BASE_CONST, .offset = n});
  }
}

// Conditions and the carry Value describe the same bit.
static void record_carry(CpuState *regs)
{
  if (!regs->ccr || !regs->c) return;
  Bits bits = value_at_const(regs, regs->c)->bits;
  if (bits.clear & 1) {
    regs->ccr &= ~CC_C;
  }
  if (bits.set & 1) {
    regs->ccr &= CC_C;
  }
  if (!regs->ccr) return;
  Bits known = {.clear = !(regs->ccr & CC_C) ? 1 : 0,
                .set = !(regs->ccr & ~CC_C) ? 1 : 0};
  if (known.clear || known.set) {
    Value carry = *value_at_const(regs, regs->c);
    if (carry.kind == VALUE_BIT0 || carry.kind == VALUE_BIT7) {
      unsigned bit = carry.kind == VALUE_BIT0 ? 1 : 128;
      restrict_value(regs, carry.source, (Bits){.clear = known.clear ? bit : 0,
                                               .set = known.set ? bit : 0});
    }
    if (regs->ccr) {
      restrict_value(regs, regs->c, known);
    }
  }
}

// Word expressions and indexed addresses

static bool parse_location(const Line *line, const CpuState *regs, Expr *addr)
{
  if (!parse_address(line, addr)) return false;
  if (line->mode == INDEXED) {
    if (!regs->x) return false;
    Expr x = value_at_const(regs, regs->x)->relation;
    x.offset += addr->offset;
    *addr = x;
  }
  // Leave numeric absolute addresses alone.
  return addr->base != BASE_CONST;
}

static bool parse_memory_range(const Line *line, const CpuState *regs, MemoryRange *range)
{
  const Instruction *ins = &instructions[line->op];
  if (!parse_location(line, regs, &range->addr)) return false;
  range->size = (ins->read_mask | ins->write_mask) & (X | S) ? 2 : 1;
  return true;
}

static bool stack_offset(Expr addr, const CpuState *regs, int *offset)
{
  Expr sp = value_at_const(regs, regs->sp)->relation;
  if (!same_base(addr, sp)) return false;
  *offset = (int16_t)(addr.offset - sp.offset);
  return true;
}

static bool get_x_sp_offset(const CpuState *regs, int *offset)
{
  if (!regs->x || !regs->sp) return false;
  return stack_offset(value_at_const(regs, regs->x)->relation, regs, offset);
}

static bool x_is_sp_plus_1(const CpuState *regs)
{
  int offset;
  return get_x_sp_offset(regs, &offset) && offset == 1;
}

static bool is_stack_address(Expr addr, const CpuState *regs)
{
  int offset;
  return addr.base != BASE_SYMBOL && addr.base != BASE_CONST
      && stack_offset(addr, regs, &offset) && offset >= 1;
}


static bool may_overlap(MemoryRange first, MemoryRange second, const CpuState *regs)
{
  Expr a = first.addr;
  Expr b = second.addr;
  if (same_base(a, b)) {
    // STX _a-1 also writes _a.
    return (uint16_t)(b.offset - a.offset) < first.size
        || (uint16_t)(a.offset - b.offset) < second.size;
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
static int find_location(const CpuState *regs, Expr addr)
{
  for (unsigned i = 0; i < regs->nmemory; i++) {
    if (same_expr(value_at_const(regs, regs->memory[i].addr)->relation, addr)) {
      return i;
    }
  }
  return -1;
}

static void add_location(CpuState *regs, Expr addr, ValueId value)
{
  int offset;
  if (stack_offset(addr, regs, &offset) && offset < 1) {
    return;
  }
  regs->memory = checked_realloc(regs->memory, (regs->nmemory + 1) * sizeof(MemoryByte));
  regs->memory[regs->nmemory++] = (MemoryByte){address_value(regs, addr), value};
}

static ValueId read_location(CpuState *regs, Expr addr)
{
  int i = find_location(regs, addr);
  if (i >= 0) {
    return regs->memory[i].value;
  }
  ValueId v = make_byte(regs, (Value){0});
  add_location(regs, addr, v);
  return v;
}

static ValueId byte_operand(CpuState *regs, const Line *line)
{
  Expr expr, addr;
  if (parse_imm8(line, &expr)) {
    return make_byte(regs, (Value){.relation = expr});
  }
  if (parse_location(line, line->before, &addr)) return read_location(regs, addr);
  return make_byte(regs, (Value){0});
}

static bool pair_relation(const CpuState *regs, ValueId hi, ValueId lo, Expr *relation)
{
  *relation = join_bytes(value_at_const(regs, hi)->relation, value_at_const(regs, lo)->relation);
  if (relation->base != BASE_UNKNOWN) return true;
  for (ValueId i = 1; i <= regs->nvalues; i++) {
    const Value *v = &regs->values[i];
    if (v->high == hi && v->low == lo) {
      *relation = v->relation;
      return true;
    }
  }
  return false;
}

// Combine two arithmetic results whose carry is shared.
static bool word_arithmetic(const CpuState *regs, ValueId hi, ValueId lo, Expr *result)
{
  for (ValueId i = 1; i <= regs->nvalues; i++) {
    const Value *upper = &regs->values[i];
    if (upper->low != hi || (upper->kind != VALUE_ADD && upper->kind != VALUE_SUB)) continue;
    for (ValueId j = 1; j <= regs->nvalues; j++) {
      const Value *lower = &regs->values[j];
      if (lower->low != lo || lower->kind != upper->kind
          || lower->high != upper->arithmetic.carry) {
        continue;
      }
      int carry = number_of(value_at_const(regs, lower->arithmetic.carry)->bits);
      if (carry < 0) continue;
      Expr lhs, rhs;
      if (!pair_relation(regs, upper->arithmetic.lhs, lower->arithmetic.lhs, &lhs)
          || !pair_relation(regs, upper->arithmetic.rhs, lower->arithmetic.rhs, &rhs)) {
        continue;
      }
      if (upper->kind == VALUE_ADD) {
        if (lhs.base != BASE_CONST && rhs.base != BASE_CONST) continue;
        *result = lhs.base != BASE_CONST ? lhs : rhs;
        result->offset = lhs.offset + rhs.offset + carry;
      } else {
        if (rhs.base != BASE_CONST && !same_base(lhs, rhs)) continue;
        if (rhs.base == BASE_CONST) {
          *result = lhs;
        } else {
          *result = (Expr){.base = BASE_CONST};
        }
        result->offset = lhs.offset - rhs.offset - carry;
      }
      return true;
    }
  }
  return false;
}

static ValueId word_operand(CpuState *regs, const Line *line)
{
  Expr expr, addr;
  if (parse_imm16(line, &expr)) return word_from_expr(regs, expr);
  ValueId hi, lo;
  if (parse_location(line, line->before, &addr)) {
    hi = read_location(regs, addr);
    lo = read_location(regs, next_byte(addr));
  } else {
    hi = make_byte(regs, (Value){0});
    lo = make_byte(regs, (Value){0});
  }
  Expr relation = {0};
  word_arithmetic(regs, hi, lo, &relation);
  return make_word(regs, relation, hi, lo);
}

static void release_stack(CpuState *regs)
{
  unsigned n = 0;
  for (unsigned i = 0; i < regs->nmemory; i++) {
    MemoryByte m = regs->memory[i];
    int offset;
    if (stack_offset(value_at_const(regs, m.addr)->relation, regs, &offset)) {
      if (offset <= 1) continue;
    } else {
      if (value_at_const(regs, m.addr)->relation.base != BASE_SYMBOL) continue;
    }
    regs->memory[n++] = m;
  }
  regs->nmemory = n;
}

static void replace_stack(CpuState *regs, const CpuState *before)
{
  unsigned n = 0;
  for (unsigned i = 0; i < regs->nmemory; i++) {
    MemoryByte m = regs->memory[i];
    int offset;
    if (stack_offset(value_at_const(regs, m.addr)->relation, regs, &offset)) {
      if (offset < 1) continue;
    } else if (stack_offset(value_at_const(regs, m.addr)->relation, before, &offset)) {
      continue;
    }
    regs->memory[n++] = m;
  }
  regs->nmemory = n;
}


static bool store_range(CpuState *regs, MemoryRange store, ValueId value)
{
  ValueId hi = high_part(regs, value), lo = low_part(regs, value);
  Expr low_addr = store.addr;
  int high = -1;
  if (store.size == 2) {
    low_addr = next_byte(store.addr);
    high = find_location(regs, store.addr);
  }
  int low = find_location(regs, low_addr);
  if (low >= 0 && regs->memory[low].value == lo
      && (store.size == 1 || (high >= 0 && regs->memory[high].value == hi))) {
    return false;
  }
  unsigned n = 0;
  for (unsigned i = 0; i < regs->nmemory; i++) {
    MemoryByte m = regs->memory[i];
    if (!may_overlap(store, (MemoryRange){value_at_const(regs, m.addr)->relation, 1}, regs)) {
      regs->memory[n++] = m;
    }
  }
  regs->nmemory = n;
  if (store.size == 2) {
    add_location(regs, store.addr, hi);
  }
  add_location(regs, low_addr, lo);
  return true;
}

static bool store_memory(CpuState *regs, const Line *line, ValueId value)
{
  MemoryRange store;
  if (!parse_memory_range(line, line->before, &store)) {
    regs->nmemory = 0;
    return true;
  }
  return store_range(regs, store, value);
}

// Recover the relation of an observed pair.
// Reconstruct an observed word, not a sequence of opcodes.
static void record_word_pair(CpuState *regs, ValueId *high, ValueId *low)
{
  Expr relation;
  if (!word_arithmetic(regs, *high, *low, &relation)) return;
  ValueId word;
  if (relation.base == BASE_UNKNOWN) {
    word = make_word(regs, relation, *high, *low);
  } else {
    word = word_from_expr(regs, relation);
  }
  ValueId hi = high_part(regs, word), lo = low_part(regs, word);
  if (regs->n == *high) {
    regs->n = hi;
  } else if (regs->n == *low) {
    regs->n = lo;
  }
  if (regs->z == *high) {
    regs->z = hi;
  } else if (regs->z == *low) {
    regs->z = lo;
  }
  *high = hi;
  *low = lo;
}

// HIGH relations across offsets are not inferred.

typedef struct {
  Value value;
  Conditions ccr;
} ByteResult;

static Conditions nz_conditions(Bits bits)
{
  Conditions values = ~(CC_N & CC_Z);
  if (bits.clear & 0x80) {
    values &= ~CC_N;
  }
  if (bits.set & 0x80) {
    values &= CC_N;
  }
  if (bits.clear == 255) {
    values &= CC_Z;
  }
  if (bits.set) {
    values &= ~CC_Z;
  }
  return values;
}

static ByteResult alu_bits(Bits bits)
{
  return (ByteResult){.value = {.bits = bits}, .ccr = nz_conditions(bits)};
}

static ByteResult merge_alu(ByteResult a, ByteResult b)
{
  return (ByteResult){.value = {.bits = {a.value.bits.clear & b.value.bits.clear,
                                       a.value.bits.set & b.value.bits.set}},
                      .ccr = a.ccr | b.ccr};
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

static ByteResult add8_bits(Bits a, Bits b, int carry)
{
  if (carry < 0) {
    return merge_alu(add8_bits(a, b, 0), add8_bits(a, b, 1));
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

  ByteResult r = alu_bits(bits);
  int h = carry_out(a, b, 15, carry);
  int c = carry_out(a, b, 255, carry);
  if (h == 0) {
    r.ccr &= ~CC_H;
  } else if (h == 1) {
    r.ccr &= CC_H;
  }
  if (c == 0) {
    r.ccr &= ~CC_C;
  } else if (c == 1) {
    r.ccr &= CC_C;
  }

  int lo = signed_min(a) + signed_min(b) + carry;
  int hi = signed_max(a) + signed_max(b) + carry;
  if (lo >= -128 && hi <= 127) {
    r.ccr &= ~CC_V;
  } else if (hi < -128 || lo > 127) {
    r.ccr &= CC_V;
  }

  lo = a.set + b.set + carry;
  hi = (255 & ~a.clear) + (255 & ~b.clear) + carry;
  if ((lo > 0 && hi < 256) || lo > 256) {
    r.ccr &= ~CC_Z;
  }
  return r;
}

static ByteResult sub8(const Value *lhs, const Value *rhs, int borrow)
{
  if (borrow < 0) {
    return merge_alu(sub8(lhs, rhs, 0), sub8(lhs, rhs, 1));
  }

  Bits a = lhs->bits, b = rhs->bits;
  if (lhs == rhs) {
    a = b = bits_of(0);
  }
  ByteResult r = add8_bits(a, (Bits){b.set, b.clear}, 1 - borrow);
  // Carry -> borrow.
  r.ccr = ((r.ccr & CC_C) >> C) | ((r.ccr & ~CC_C) << C);

  if (!borrow) {
    r.ccr &= ~(CC_Z & (CC_N | CC_V | CC_C));
    if ((a.clear & b.set) || (a.set & b.clear)) {
      r.ccr &= ~CC_Z;
    }
  }

  Expr left = lhs->relation, right = rhs->relation;
  if (same_base(left, right)) {
    r.value.bits = bits_of(left.offset - right.offset - borrow);
  } else if (right.base == BASE_CONST) {
    r.value.relation = left;
    r.value.relation.offset = (uint8_t)(left.offset - right.offset - borrow);
  }
  r.ccr &= nz_conditions(r.value.bits);
  return r;
}

static ByteResult shift_result(Bits bits, int carry)
{
  ByteResult r = alu_bits(bits);
  if (carry == 0) {
    r.ccr &= ~CC_C;
  }
  if (carry == 1) {
    r.ccr &= CC_C;
  }
  r.ccr &= ~(CC_N ^ CC_V ^ CC_C);
  return r;
}

static ByteResult shift_left8(Bits a, int low)
{
  Bits bits = {a.clear << 1, a.set << 1};
  if (low == 0) {
    bits.clear |= 1;
  } else if (low == 1) {
    bits.set |= 1;
  }
  return shift_result(bits, bit_value(a, 0x80));
}

static ByteResult shift_right8(Bits a, int high)
{
  Bits bits = {a.clear >> 1, a.set >> 1};
  if (high == 0) {
    bits.clear |= 0x80;
  } else if (high == 1) {
    bits.set |= 0x80;
  }
  return shift_result(bits, bit_value(a, 1));
}

static ByteResult add8(const Value *lhs, const Value *rhs, int carry)
{
  ByteResult r;
  if (lhs == rhs) {
    r = shift_left8(lhs->bits, carry);
    int h = bit_value(lhs->bits, 8);
    if (h == 0) {
      r.ccr &= ~CC_H;
    }
    if (h == 1) {
      r.ccr &= CC_H;
    }
  } else {
    r = add8_bits(lhs->bits, rhs->bits, carry);
  }

  if (carry >= 0) {
    Expr a = lhs->relation;
    Expr b = rhs->relation;
    if (b.base == BASE_CONST) {
      r.value.relation = a;
      r.value.relation.offset = (uint8_t)(a.offset + b.offset + carry);
    } else if (a.base == BASE_CONST) {
      r.value.relation = b;
      r.value.relation.offset = (uint8_t)(a.offset + b.offset + carry);
    }
  }
  return r;
}

static ValueId word_step(CpuState *regs, ValueId word, bool inc)
{
  Expr relation = value_at_const(regs, word)->relation;
  relation.offset += inc ? 1 : -1;
  if (relation.base == BASE_CONST) return word_from_expr(regs, relation);
  ValueId id = find_word(regs, relation);
  if (id && high_part(regs, id)) return id;
  const Value *h = value_at_const(regs, high_part(regs, word));
  const Value *l = value_at_const(regs, low_part(regs, word));
  const Value one = {.relation = {.base = BASE_CONST, .offset = 1}, .bits = bits_of(1)};
  ByteResult low;
  if (inc) {
    low = add8(l, &one, 0);
  } else {
    low = sub8(l, &one, 0);
  }
  int carry = -1;
  if (!(low.ccr & ~CC_C)) {
    carry = 1;
  } else if (!(low.ccr & CC_C)) {
    carry = 0;
  }
  const Value zero = {.relation = {.base = BASE_CONST}, .bits = bits_of(0)};
  ByteResult high;
  if (inc) {
    high = add8(h, &zero, carry);
  } else {
    high = sub8(h, &zero, carry);
  }
  ValueId hi = high_part(regs, word);
  if (carry != 0) {
    hi = make_byte(regs, (Value){.bits = high.value.bits, .relation = projection(relation, true)});
  }
  ValueId lo = make_byte(regs, low.value);
  return make_word(regs, relation, hi, lo);
}


typedef struct {
  ValueId value, carry;
  Conditions ccr;
} AluResult;

static ValueId bit_projection(CpuState *regs, ValueId source, ValueKind kind)
{
  const Value *v = value_at_const(regs, source);
  if (kind == VALUE_BIT0 && v->kind == VALUE_CCR) return v->source;
  int bit = kind == VALUE_BIT0 ? 1 : 128;
  int known = bit_value(v->bits, bit);
  if (known >= 0) return make_byte(regs, (Value){.bits = bits_of(known)});
  for (ValueId i = 1; i <= regs->nvalues; i++) {
    const Value *p = &regs->values[i];
    if (p->kind == kind && p->source == source) return i;
  }
  return make_byte(regs, (Value){.bits = {.clear = 0xfe}, .kind = kind, .source = source});
}

// The upper byte of an arithmetic pair contains the carry or borrow bit.
// For subtraction, lhs - rhs - carry = low - 256 * high.
static AluResult byte_alu(CpuState *regs, Opcode op, ValueId lhs, ValueId rhs)
{
  const Instruction *ins = &instructions[op];
  Bits a = value_at_const(regs, lhs)->bits;
  Bits b = value_at_const(regs, rhs)->bits;
  int c = 0;
  if (ins->read_mask & C) {
    c = bit_value(value_at_const(regs, regs->c)->bits, 1);
  }
  ByteResult byte;
  ValueKind kind = VALUE_PLAIN;
  switch (op) {
  case OP_TAP:
    return (AluResult){.ccr = ccr_values(a.clear & CCR, a.set & CCR),
                       .carry = bit_projection(regs, lhs, VALUE_BIT0)};
  case OP_TPA: {
    Bits value = ccr_bits(regs->ccr);
    value.set |= 0xc0;
    return (AluResult){.ccr = UINT64_MAX,
                       .value = make_byte(regs, (Value){.bits = value, .kind = VALUE_CCR, .source = regs->c})};
  }
  case OP_ADDA: case OP_ADDB: case OP_ADCA: case OP_ADCB: case OP_ABA:
    kind = VALUE_ADD;
    byte = add8(value_at_const(regs, lhs), value_at_const(regs, rhs), c);
    break;
  case OP_SUBA: case OP_SUBB: case OP_SBCA: case OP_SBCB: case OP_SBA:
  case OP_CMPA: case OP_CMPB: case OP_CBA:
    kind = VALUE_SUB;
    byte = sub8(value_at_const(regs, lhs), value_at_const(regs, rhs), c);
    break;
  case OP_INCA: case OP_INCB: case OP_INC:
    rhs = make_byte(regs, (Value){.bits = bits_of(1)});
    kind = VALUE_ADD;
    byte = add8(value_at_const(regs, lhs), value_at_const(regs, rhs), 0);
    break;
  case OP_DECA: case OP_DECB: case OP_DEC:
    rhs = make_byte(regs, (Value){.bits = bits_of(1)});
    kind = VALUE_SUB;
    byte = sub8(value_at_const(regs, lhs), value_at_const(regs, rhs), 0);
    break;
  case OP_NEGA: case OP_NEGB: case OP_NEG:
    rhs = lhs;
    lhs = make_byte(regs, (Value){.bits = bits_of(0)});
    kind = VALUE_SUB;
    byte = sub8(value_at_const(regs, lhs), value_at_const(regs, rhs), 0);
    break;
  case OP_ROLA: case OP_ROLB: case OP_ROL:
  case OP_ASLA: case OP_ASLB: case OP_ASL:
    kind = VALUE_ROL;
    byte = shift_left8(a, c);
    break;
  case OP_RORA: case OP_RORB: case OP_ROR:
  case OP_LSRA: case OP_LSRB: case OP_LSR:
    kind = VALUE_ROR;
    byte = shift_right8(a, c);
    break;
  case OP_ASRA: case OP_ASRB: case OP_ASR:
    kind = VALUE_ROR;
    byte = shift_right8(a, bit_value(a, 0x80));
    break;
  case OP_COMA: case OP_COMB: case OP_COM:
    byte = alu_bits((Bits){a.set, a.clear});
    break;
  case OP_CLRA: case OP_CLRB: case OP_CLR:
    byte = alu_bits(bits_of(0));
    break;
  case OP_ANDA: case OP_ANDB: case OP_BITA: case OP_BITB:
    byte = alu_bits((Bits){a.clear | b.clear, a.set & b.set});
    break;
  case OP_ORAA: case OP_ORAB:
    byte = alu_bits((Bits){a.clear & b.clear, a.set | b.set});
    break;
  case OP_EORA: case OP_EORB:
    if (lhs == rhs) {
      byte = alu_bits(bits_of(0));
    } else {
      byte = alu_bits((Bits){(a.clear & b.clear) | (a.set & b.set),
                             (a.clear & b.set) | (a.set & b.clear)});
    }
    break;
  default:
    byte = (ByteResult){.ccr = UINT64_MAX};
    break;
  }

  AluResult result = {.ccr = byte.ccr};
  ValueId carry = 0;
  if (kind == VALUE_ROL || kind == VALUE_ROR) {
    if (ins->read_mask & C) {
      carry = regs->c;
    } else {
      carry = make_byte(regs, (Value){.bits = bits_of(0)});
    }
    if (op == OP_ASRA || op == OP_ASRB || op == OP_ASR) {
      carry = bit_projection(regs, lhs, VALUE_BIT7);
    }
    // A left rotation and its right inverse recover both inputs.
    ValueKind inverse = kind == VALUE_ROL ? VALUE_ROR : VALUE_ROL;
    for (ValueId i = 1; i <= regs->nvalues; i++) {
      const Value *v = &regs->values[i];
      if (v->kind == inverse && v->low == lhs && v->high == carry) {
        result.value = v->arithmetic.lhs;
        result.carry = v->arithmetic.carry;
        result.ccr &= shift_result(value_at_const(regs, result.value)->bits,
                                  bit_value(value_at_const(regs, result.carry)->bits, 1)).ccr;
        return result;
      }
    }
  }

  result.value = make_byte(regs, byte.value);
  result.ccr &= nz_conditions(value_at_const(regs, result.value)->bits);
  if (kind == VALUE_PLAIN || !(ins->write_mask & C)) return result;

  if (kind == VALUE_ADD || kind == VALUE_SUB) {
    if (ins->read_mask & C) {
      carry = regs->c;
    } else {
      carry = make_byte(regs, (Value){.bits = bits_of(0)});
    }
    result.carry = carry_value(regs, result.ccr);
  } else {
    ValueKind bit = kind == VALUE_ROL ? VALUE_BIT7 : VALUE_BIT0;
    result.carry = bit_projection(regs, lhs, bit);
    result.ccr &= shift_result(value_at_const(regs, result.value)->bits,
                              bit_value(value_at_const(regs, result.carry)->bits, 1)).ccr;
    rhs = 0;
  }

  ValueId word = make_word(regs, (Expr){0}, result.carry, result.value);
  Value *v = value_at(regs, word);
  if (!v->kind) {
    v->kind = kind;
    v->arithmetic.lhs = lhs;
    v->arithmetic.rhs = rhs;
    v->arithmetic.carry = carry;
  }
  return result;
}

typedef struct {
  Value high, low;
  Conditions ccr;
} WordResult;

static WordResult cpx_alu(const CpuState *regs, ValueId lhs, ValueId rhs)
{
  ByteResult h = sub8(value_at_const(regs, high_part(regs, lhs)),
                      value_at_const(regs, high_part(regs, rhs)), 0);
  ByteResult l = sub8(value_at_const(regs, low_part(regs, lhs)),
                      value_at_const(regs, low_part(regs, rhs)), 0);
  Conditions values = h.ccr;
  if (l.ccr & ~CC_Z) {
    values |= (values & CC_Z) >> Z;
  }
  if (!(l.ccr & CC_Z)) {
    values &= ~CC_Z;
  }
  Expr a = value_at_const(regs, lhs)->relation;
  Expr b = value_at_const(regs, rhs)->relation;
  if (same_base(a, b) && a.offset != b.offset) {
    values &= ~CC_Z;
  }
  return (WordResult){h.value, l.value, values};
}

static void keep_ccr(CpuState *regs, int keeps)
{
  regs->ccr = keep_conditions(regs->ccr, keeps);
  if (!(keeps & N)) {
    regs->n = 0;
  }
  if (!(keeps & Z)) {
    regs->z = 0;
  }
}

static void keep_compare(CpuState *regs, int keeps)
{
  regs->cmp_flags &= keeps;
  if (!regs->cmp_flags) {
    regs->cmp = CMP_NONE;
    regs->cmp_lhs = 0;
    regs->cmp_rhs = 0;
  }
}

static void record_nz(CpuState *regs)
{
  ValueId n = regs->n;
  ValueId z = regs->z;
  ValueId hi = high_part(regs, z), lo = low_part(regs, z);
  if (n) {
    regs->ccr &= keep_conditions(nz_conditions(value_at_const(regs, n)->bits), N);
  }
  if (!lo) {
    return;
  }
  Bits low = value_at_const(regs, lo)->bits;
  if (low.set || value_at_const(regs, hi)->bits.set) {
    regs->ccr &= ~CC_Z;
  }
  if (low.clear == 255 && (!hi || value_at_const(regs, hi)->bits.clear == 255)) {
    regs->ccr &= CC_Z;
  }
  if (n && (n == hi || n == lo)) {
    regs->ccr &= ~(CC_N & CC_Z);
  }
}

static void restrict_nz(CpuState *regs)
{
  if (regs->n) {
    Bits sign = {!(regs->ccr & CC_N) ? 0x80 : 0,
                 !(regs->ccr & ~CC_N) ? 0x80 : 0};
    restrict_value(regs, regs->n, sign);
  }
  if (regs->z && regs->ccr && !(regs->ccr & ~CC_Z)) {
    restrict_value(regs, low_part(regs, regs->z), bits_of(0));
    if (high_part(regs, regs->z)) {
      restrict_value(regs, high_part(regs, regs->z), bits_of(0));
    }
  }
}

static void execute(CpuState *regs, Line *line)
{
  const CpuState *before = line->before;
  const Instruction *ins = &instructions[line->op];
  int changes = ins->write_mask;
  if (!changes) {
    line->changes = 0;
    return;
  }

  record_carry(regs);
  ValueId nz_value = 0, lhs = 0, rhs = 0;
  Compare cmp = CMP_NONE;
  AluResult alu = {.ccr = UINT64_MAX};
  switch (line->op) {
  case OP_LDX:
  case OP_LDS:
    nz_value = word_operand(regs, line);
    if (line->op == OP_LDX) {
      regs->x = nz_value;
    } else {
      regs->sp = nz_value;
    }
    break;
  case OP_STX:
  case OP_STS:
    nz_value = line->op == OP_STX ? regs->x : regs->sp;
    if (!store_memory(regs, line, nz_value)) {
      changes &= ~MEM;
    }
    break;
  case OP_LDAA:
  case OP_LDAB:
    nz_value = byte_operand(regs, line);
    if (line->op == OP_LDAA) {
      regs->a = nz_value;
    } else {
      regs->b = nz_value;
    }
    break;
  case OP_STAA:
  case OP_STAB:
    nz_value = line->op == OP_STAA ? regs->a : regs->b;
    if (!store_memory(regs, line, nz_value)) {
      changes &= ~MEM;
    }
    break;
  case OP_TAB:
    nz_value = regs->b = regs->a;
    break;
  case OP_TBA:
    nz_value = regs->a = regs->b;
    break;
  case OP_TSTA:
    nz_value = regs->a;
    break;
  case OP_TSTB:
    nz_value = regs->b;
    break;
  case OP_TST:
    nz_value = byte_operand(regs, line);
    break;
  case OP_TSX:
    regs->x = word_step(regs, regs->sp, true);
    break;
  case OP_TXS:
    regs->sp = word_step(regs, regs->x, false);
    break;
  case OP_INX:
  case OP_DEX: {
    bool inc = line->op == OP_INX;
    const Value *h = value_of(before, XH), *l = value_of(before, XL);
    if (inc) {
      if (h->bits.clear || l->bits.clear) {
        alu.ccr &= ~CC_Z;
      }
    } else if (h->bits.set || (l->bits.set & 0xfe) || (l->bits.clear & 1) || h == l) {
      alu.ccr &= ~CC_Z;
    }
    nz_value = regs->x = word_step(regs, regs->x, inc);
    break;
  }
  case OP_DES:
    regs->sp = word_step(regs, regs->sp, false);
    break;
  case OP_PSHA:
  case OP_PSHB: {
    Expr addr = value_at_const(regs, regs->sp)->relation;
    ValueId value = line->op == OP_PSHA ? regs->a : regs->b;
    // The pushed byte becomes active after SP decreases.
    regs->sp = word_step(regs, regs->sp, false);
    if (addr.base == BASE_CONST) {
      regs->nmemory = 0;
    } else {
      store_range(regs, (MemoryRange){addr, 1}, value);
    }
    break;
  }
  case OP_INS:
  case OP_PULA:
  case OP_PULB:
    if (line->op != OP_INS) {
      Expr addr = next_byte(value_at_const(regs, regs->sp)->relation);
      ValueId value;
      if (addr.base == BASE_CONST) {
        value = make_byte(regs, (Value){0});
      } else {
        value = read_location(regs, addr);
      }
      if (line->op == OP_PULA) {
        regs->a = value;
      } else {
        regs->b = value;
      }
    }
    release_stack(regs);
    regs->sp = word_step(regs, regs->sp, true);
    break;
  case OP_CPX: {
    lhs = regs->x;
    rhs = word_operand(regs, line);
    WordResult result = cpx_alu(regs, lhs, rhs);
    alu.ccr = result.ccr;
    ValueId hi = make_byte(regs, result.high);
    ValueId lo = make_byte(regs, result.low);
    nz_value = make_word(regs, (Expr){0}, hi, lo);
    cmp = CMP_WORD;
    break;
  }
  default:
    if (line->mode != INHERENT) {
      rhs = byte_operand(regs, line);
    }
    if ((ins->read_mask & (A | B)) == (A | B)) {
      rhs = regs->b;
    }
    if (ins->read_mask & A) {
      lhs = regs->a;
    } else if (ins->read_mask & B) {
      lhs = regs->b;
    } else {
      lhs = rhs;
    }
    alu = byte_alu(regs, line->op, lhs, rhs);
    nz_value = alu.value;
    switch (line->op) {
    case OP_CMPA:
    case OP_CMPB:
    case OP_CBA:
      cmp = CMP_BYTE;
      break;
    case OP_BITA:
    case OP_BITB:
      cmp = CMP_BIT;
      break;
    default:
      if (ins->write_mask & (A | B | MEM)) {
        if (ins->write_mask & A) {
          regs->a = nz_value;
        }
        if (ins->write_mask & B) {
          regs->b = nz_value;
        }
        if (ins->write_mask & MEM && !store_memory(regs, line, nz_value)) {
          changes &= ~MEM;
        }
      }
      break;
    }
    break;
  }

  for (int reg = A; reg >= SL; reg >>= 1) {
    if (reg_value(regs, reg) == reg_value(before, reg)) {
      changes &= ~reg;
    }
  }
  if ((line->op == OP_LDS || line->op == OP_TXS) && (changes & S)) {
    replace_stack(regs, before);
  }

  ValueId n = high_part(regs, nz_value);
  if (!n) {
    n = nz_value;
  }
  if (n && n == before->n) {
    changes &= ~N;
  }
  if (nz_value && nz_value == before->z) {
    changes &= ~Z;
  }
  if (cmp && cmp == before->cmp
      && lhs == before->cmp_lhs
      && rhs == before->cmp_rhs) {
    changes &= ~before->cmp_flags;
  }

  if (alu.carry && alu.carry == before->c && !((ins->clear | ins->set) & C)) {
    changes &= ~C;
  }
  keep_ccr(regs, ~changes);
  if (ins->write_mask & N) {
    regs->n = n;
  }
  if (ins->write_mask & Z) {
    regs->z = nz_value;
  }
  if (cmp) {
    regs->cmp = cmp;
    regs->cmp_flags = ins->write_mask & CCR;
    regs->cmp_lhs = lhs;
    regs->cmp_rhs = rhs;
  }
  regs->ccr &= keep_conditions(alu.ccr, ins->write_mask);
  regs->ccr &= ccr_values(ins->clear, ins->set);
  if (ins->write_mask & C) {
    if ((ins->clear | ins->set) & C || !alu.carry) {
      regs->c = carry_value(regs, regs->ccr);
    } else {
      regs->c = alu.carry;
    }
  }
  record_carry(regs);
  if (alu.value && alu.carry) {
    if (ins->write_mask & A) {
      record_word_pair(regs, &regs->a, &regs->b);
    }
    if (ins->write_mask & B) {
      record_word_pair(regs, &regs->b, &regs->a);
    }
  }
  record_nz(regs);
  Bits unchanged = ccr_bits(before->ccr | regs->ccr);
  line->changes = changes & ~(unchanged.clear | unchanged.set);
  if (!cmp) {
    keep_compare(regs, ~line->changes);
  }
}


typedef struct {
  ValueId previous, incoming;
} ValuePair;

// Reconstruct a shared relation from the two path bases and differences.
static bool merge_relation(const CpuState *out, const ValuePair *pairs,
                           const CpuState *previous, const CpuState *incoming,
                           Expr old_expr, Expr incoming_expr, bool word, Expr *result)
{
  if (old_expr.base != BASE_UNKNOWN && same_expr(old_expr, incoming_expr)) {
    *result = old_expr;
    return true;
  }
  unsigned mask = word ? 65535 : 255;
  for (ValueId i = 1; i <= out->nvalues; i++) {
    const Value *v = &out->values[i];
    if (v->word != word) continue;
    Expr old_base = value_at_const(previous, pairs[i].previous)->relation;
    Expr incoming_base = value_at_const(incoming, pairs[i].incoming)->relation;
    if (same_base(old_base, old_expr) && same_base(incoming_base, incoming_expr)
        && ((old_expr.offset - old_base.offset) & mask) == ((incoming_expr.offset - incoming_base.offset) & mask)) {
      *result = v->relation;
      result->offset = (result->offset + old_expr.offset - old_base.offset) & mask;
      return true;
    }
  }
  return false;
}

static ValueId merge_value(CpuState *out, ValuePair **pairs,
                           const CpuState *previous, const CpuState *incoming,
                           ValueId previous_id, ValueId incoming_id)
{
  if (!previous_id || !incoming_id) return 0;
  const Value *previous_value = value_at_const(previous, previous_id);
  const Value *incoming_value = value_at_const(incoming, incoming_id);
  if (previous_value->word != incoming_value->word) return 0;
  bool word = previous_value->word;
  for (ValueId i = 1; i <= out->nvalues; i++) {
    if ((*pairs)[i].previous == previous_id && (*pairs)[i].incoming == incoming_id) return i;
  }
  Value value = {.word = word};
  if (word && previous_value->high && incoming_value->high) {
    value.high = merge_value(out, pairs, previous, incoming, previous_value->high, incoming_value->high);
    value.low = merge_value(out, pairs, previous, incoming, previous_value->low, incoming_value->low);
  } else {
    value.bits.clear = previous_value->bits.clear & incoming_value->bits.clear;
    value.bits.set = previous_value->bits.set & incoming_value->bits.set;
  }
  Expr previous_expr = previous_value->relation;
  Expr incoming_expr = incoming_value->relation;
  if (!merge_relation(out, *pairs, previous, incoming, previous_expr, incoming_expr, word, &value.relation)) {
    value.relation = previous_expr;
    if (previous_expr.base != BASE_UNKNOWN) {
      value.relation = new_unknown_expr(out);
    } else {
      // Keep the old basis for one part of a split class.
      for (ValueId i = 1; i <= out->nvalues; i++) {
        if (same_base(out->values[i].relation, previous_expr)) {
          value.relation = new_unknown_expr(out);
          break;
        }
      }
    }
  }
  ValueId id = append_value(out, value);
  *pairs = checked_realloc(*pairs, (id + 1) * sizeof(ValuePair));
  (*pairs)[id] = (ValuePair){previous_id, incoming_id};
  return id;
}

// Unreferenced word pairs and operation histories are not retained across joins.
// Common arithmetic definitions are not reconstructed yet.

static bool merge_registers(Line *label, const CpuState *src)
{
  if (!src->ccr) return false;
  CpuState *regs = &label->after;
  if (!regs->ccr) {
    copy_state(regs, is_register_barrier(label) ? &initial_state : src);
    return true;
  }
  CpuState out = {.ccr = regs->ccr | src->ccr,
                   .last_base_id = regs->last_base_id};
  ValuePair *pairs = NULL;
  out.memory = checked_realloc(NULL, regs->nmemory * sizeof(MemoryByte));
  out.cmp_flags = regs->cmp == src->cmp ? regs->cmp_flags & src->cmp_flags : 0;
  if (out.cmp_flags) {
    out.cmp = regs->cmp;
  }
  bool changed = out.ccr != regs->ccr || out.cmp_flags != regs->cmp_flags;
  for (ValueId i = 1; i <= regs->nvalues; i++) {
    if (regs->values[i].kind) {
      changed = true;
      break;
    }
  }
  out.a = merge_value(&out, &pairs, regs, src, regs->a, src->a);
  out.b = merge_value(&out, &pairs, regs, src, regs->b, src->b);
  out.c = merge_value(&out, &pairs, regs, src, regs->c, src->c);
  out.x = merge_value(&out, &pairs, regs, src, regs->x, src->x);
  out.sp = merge_value(&out, &pairs, regs, src, regs->sp, src->sp);
  out.n = merge_value(&out, &pairs, regs, src, regs->n, src->n);
  out.z = merge_value(&out, &pairs, regs, src, regs->z, src->z);
  if (out.cmp_flags) {
    out.cmp_lhs = merge_value(&out, &pairs, regs, src, regs->cmp_lhs, src->cmp_lhs);
    out.cmp_rhs = merge_value(&out, &pairs, regs, src, regs->cmp_rhs, src->cmp_rhs);
  }
  changed |= !!out.n != !!regs->n || !!out.z != !!regs->z;
  for (unsigned i = 0; i < regs->nmemory; i++) {
    MemoryByte m = regs->memory[i];
    for (unsigned j = 0; j < src->nmemory; j++) {
      Expr addr;
      Expr old_addr = value_at_const(regs, m.addr)->relation;
      Expr new_addr = value_at_const(src, src->memory[j].addr)->relation;
      if (!merge_relation(&out, pairs, regs, src, old_addr, new_addr, true, &addr)
          || addr.base == BASE_CONST) continue;
      changed |= !same_expr(old_addr, addr);
      m.addr = merge_value(&out, &pairs, regs, src, m.addr, src->memory[j].addr);
      m.value = merge_value(&out, &pairs, regs, src, m.value, src->memory[j].value);
      out.memory[out.nmemory++] = m;
      break;
    }
  }
  changed |= out.nmemory != regs->nmemory;
  for (ValueId i = 1; i <= out.nvalues; i++) {
    const Value *v = &out.values[i], *old = value_at_const(regs, pairs[i].previous);
    changed |= !!v->high != !!old->high;
    changed |= v->bits.clear != old->bits.clear || v->bits.set != old->bits.set;
    changed |= !same_expr(old->relation, v->relation);
  }
  free(pairs);
  free_state(regs);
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
        || line->export_line || line->has_other_refs)) {
      line->entry = true;
    }
    if (is_register_barrier(line)) {
      if (line->target) {
        line->target->entry = true;
      }
      Flow flow = instructions[line->op].flow;
      if (line->op != OP_LABEL && line->next && flow != JUMP && flow != RETURN) {
        line->next->entry = true;
      }
    }
  }
}

static void record_bit_test(CpuState *regs)
{
  Bits a = value_at_const(regs, regs->cmp_lhs)->bits;
  Bits b = value_at_const(regs, regs->cmp_rhs)->bits;
  Conditions known = keep_conditions(regs->ccr, regs->cmp_flags);
  if (!(known & ~CC_Z)) {
    record_bits(&a, (Bits){.clear = b.set});
    record_bits(&b, (Bits){.clear = a.set});
  } else if (!(known & CC_Z)) {
    int mask = number_of(b);
    if (mask > 0 && !(mask & (mask - 1))) {
      record_bits(&a, (Bits){.set = mask});
    }
    mask = number_of(a);
    if (mask > 0 && !(mask & (mask - 1))) {
      record_bits(&b, (Bits){.set = mask});
    }
  }
  Bits sign = {!(known & CC_N) ? 0x80 : 0,
               !(known & ~CC_N) ? 0x80 : 0};
  if ((b.set & 0x80) || sign.set) {
    record_bits(&a, sign);
  }
  if ((a.set & 0x80) || sign.set) {
    record_bits(&b, sign);
  }
  restrict_value(regs, regs->cmp_lhs, a);
  restrict_value(regs, regs->cmp_rhs, b);
  Bits bits = {a.clear | b.clear, a.set & b.set};
  regs->ccr &= keep_conditions(nz_conditions(bits), regs->cmp_flags);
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

static bool record_order(Bits *lhs, Bits *rhs, Conditions known)
{
  Bits a = *lhs;
  Bits b = *rhs;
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

  *lhs = flip_sign(a);
  *rhs = flip_sign(b);
  return true;
}

static void record_compare(CpuState *regs)
{
  if (!regs->ccr || !regs->cmp_flags) return;
  if (regs->cmp == CMP_BIT) {
    record_bit_test(regs);
    return;
  }
  ValueId lhs = regs->cmp_lhs, rhs = regs->cmp_rhs;
  bool word = regs->cmp == CMP_WORD;
  Conditions known = keep_conditions(regs->ccr, regs->cmp_flags);
  if (!(known & ~CC_Z)) {
    if (word) {
      unify_values(regs, high_part(regs, lhs), high_part(regs, rhs));
      unify_values(regs, low_part(regs, regs->cmp_lhs), low_part(regs, regs->cmp_rhs));
    }
    unify_values(regs, regs->cmp_lhs, regs->cmp_rhs);
    lhs = regs->cmp_lhs;
    rhs = regs->cmp_rhs;
  }
  if (!regs->ccr) return;
  if (known == UINT64_MAX) return;
  ValueId lh = high_part(regs, lhs), rh = high_part(regs, rhs);
  ValueId ll = low_part(regs, lhs), rl = low_part(regs, rhs);
  if (word) {
    ByteResult low = sub8(value_at_const(regs, ll), value_at_const(regs, rl), 0);
    if (!(low.ccr & CC_Z)) {
      known = keep_conditions(known & ~CC_Z, ~Z);
    } else if (low.ccr & ~CC_Z) {
      known |= (known & ~CC_Z) << Z;
    }
    if (!known) {
      regs->ccr = 0;
      return;
    }
  }
  Bits a = value_at_const(regs, word ? lh : ll)->bits;
  Bits b = value_at_const(regs, word ? rh : rl)->bits;
  if (!record_order(&a, &b, known)) {
    regs->ccr = 0;
    return;
  }
  Conditions values;
  if (word) {
    restrict_value(regs, high_part(regs, regs->cmp_lhs), a);
    restrict_value(regs, high_part(regs, regs->cmp_rhs), b);
    values = cpx_alu(regs, regs->cmp_lhs, regs->cmp_rhs).ccr;
  } else {
    restrict_value(regs, regs->cmp_lhs, a);
    restrict_value(regs, regs->cmp_rhs, b);
    values = sub8(value_at_const(regs, regs->cmp_lhs), value_at_const(regs, regs->cmp_rhs), 0).ccr;
  }
  regs->ccr &= keep_conditions(values, regs->cmp_flags);
}


static void record_branch(CpuState *regs, Conditions condition)
{
  regs->ccr &= condition;
  if (!regs->ccr) {
    return;
  }
  record_carry(regs);
  if (!regs->ccr) return;
  restrict_nz(regs);
  record_compare(regs);
  if (regs->ccr) {
    record_nz(regs);
    record_carry(regs);
  }
}

static void execute_call(CpuState *regs, const CpuState *before, const Call *call)
{
  int keeps = call ? call->keeps : 0;
  if (!keeps) {
    copy_state(regs, &initial_state);
    return;
  }
  copy_state(regs, before);
  keep_ccr(regs, keeps);
  keep_compare(regs, keeps);
  if (!(keeps & C)) {
    regs->c = carry_value(regs, regs->ccr);
  }
  if (!(keeps & A)) {
    regs->a = make_byte(regs, (Value){0});
  }
  if (!(keeps & B)) {
    regs->b = make_byte(regs, (Value){0});
  }
  if (!(keeps & X)) {
    regs->x = word_from_expr(regs, (Expr){0});
  }
  regs->sp = word_from_expr(regs, (Expr){0});
  regs->nmemory = 0;
}


static const CpuState unreachable_state = {0};

static bool analyze_lines(Line *head)
{
  const CpuState *regs = &unreachable_state;
  bool changed = false;

  for (Line *line = head; line; line = line->next) {
    if (line->op == OP_LABEL) {
      changed |= merge_registers(line, regs);
      regs = &line->after;
      continue;
    }

    if (line->entry) {
      regs = &initial_state;
    }
    if (!regs->ccr) {
      continue;
    }
    line->before = regs;
    if (is_register_barrier(line)) {
      regs = &unreachable_state;
      continue;
    }

    bool target_changed = false;
    Flow flow = instructions[line->op].flow;
    switch (flow) {
    case NORMAL:
      copy_state(&line->after, regs);
      execute(&line->after, line);
      break;
    case CALL:
      execute_call(&line->after, regs, call_for_line(line));
      break;
    case INTERRUPT:
      copy_state(&line->after, &initial_state);
      break;
    case JUMP:
    case RETURN:
      if (line->target) {
        target_changed = merge_registers(line->target, regs);
      }
      free_state(&line->after);
      line->after = unreachable_state;
      break;
    case BXX:
    case JXX:
      copy_state(&line->after, regs);
      if (line->target) {
        CpuState target = {0};
        copy_state(&target, regs);
        record_branch(&target, instructions[line->op].condition);
        target_changed = merge_registers(line->target, &target);
        free_state(&target);
      }
      record_branch(&line->after, ~instructions[line->op].condition);
      break;
    case DIRECTIVE:
      abort();
    }
    changed |= target_changed;
    // Revisit the loop with the newly merged input.
    if (target_changed && line->target->scan_pos < line->scan_pos) {
      line = line->target;
    }
    regs = &line->after;
  }
  return changed;
}

static void reset_registers(Line *head)
{
  unsigned pos = 0;
  for (Line *line = head; line; line = line->next) {
    line->scan_pos = pos++;
    free_state(&line->after);
    line->after = unreachable_state;
    if (line->entry && line->op == OP_LABEL) {
      copy_state(&line->after, &initial_state);
    }
    line->before = &line->after;
    line->changes = ALL | MEM;
  }
}

static void analyze_registers(Line *head)
{
  mark_entries(head);
  reset_registers(head);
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
      } else {
        live = live_at_call(line, live_at_return, unknown);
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

// Check calling conventions

static bool preserved(const CpuState *initial, const CpuState *regs, int reg)
{
  if (reg & CCR) {
    return !(regs->ccr & ~initial->ccr);
  }
  for (int r = A; r >= SL; r >>= 1) {
    if ((reg & r) && !same_expr(value_of(initial, r)->relation, value_of(regs, r)->relation)) {
      return false;
    }
  }
  return true;
}

static bool lint_preserved(Line *head, Line *entry, const CpuState *initial, int reg)
{
  reset_registers(head);
  copy_state(&entry->after, initial);
  while (analyze_lines(head)) {
    // Repeat until label inputs stop changing.
  }

  for (Line *line = head; line; line = line->next) {
    const CpuState *regs = line->before;
    if (!regs->ccr) {
      continue;
    }
    Flow flow = instructions[line->op].flow;
    if (is_register_barrier(line) || flow == INTERRUPT || line->op == OP_RTI) {
      return false;
    }
    if (line->op == OP_RTS && !preserved(initial, regs, reg)) {
      return false;
    }
    if (flow == JUMP && !line->target) {
      CpuState result = {0};
      execute_call(&result, regs, call_for_line(line));
      bool ok = preserved(initial, &result, reg);
      free_state(&result);
      if (!ok) {
        return false;
      }
    }
    if ((flow == BXX || flow == JXX) && !line->target
        && (regs->ccr & instructions[line->op].condition)) {
      return false;
    }
    if (!line->next && line->after.ccr) {
      return false;
    }
  }
  return true;
}

static void lint_keeps(Program *prog)
{
  for (Line *line = prog->head; line; line = line->next) {
    line->entry = false;
  }

  CpuState initial = {0};
  copy_state(&initial, &initial_state);
  for (ValueId i = 1; i <= initial.nvalues; i++) {
    if (i != initial.c) {
      initial.values[i].relation.base = BASE_INPUT;
    }
  }

  for (size_t i = 0; i < sizeof(register_names) / sizeof(register_names[0]); i++) {
    int reg = register_names[i].mask;
    for (Line *line = prog->head; line; line = line->next) {
      if (!line->call || !(line->call->keeps & reg)) {
        continue;
      }
      initial.ccr = ccr_values(reg & CCR, 0);
      bool ok = lint_preserved(prog->head, line, &initial, reg);
      if (ok && (reg & CCR)) {
        initial.ccr = ccr_values(0, reg);
        ok = lint_preserved(prog->head, line, &initial, reg);
      }
      if (!ok) {
        fprintf(stderr, "line %d: warning: %s: ", line->export_line->lineno, line->label);
        dump_register_mask(stderr, reg);
        fprintf(stderr, " may not be preserved\n");
      }
    }
  }
  free_state(&initial);
}

static int lint(Program *prog)
{
  int status = collect_calls(prog->head);
  for (Line *entry = prog->head; entry; entry = entry->next) {
    const Call *call = entry->call;
    if (!call) {
      continue;
    }
    analyze_liveness(prog->tail, S | call->out);
    int missing = entry->live & (A | B | X | HNZVC) & ~call->in;
    if (missing) {
      fprintf(stderr, "line %d: warning: %s: missing input ",
              entry->export_line->lineno, call->name);
      dump_register_mask(stderr, missing);
      fputc('\n', stderr);
    }
  }
  lint_keeps(prog);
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
    int size = instructions[p->op].size[p->mode];
    if (size > limit) {
      return false;
    }
    limit -= size;
  }
  return true;
}

static bool is_branch_in_range(const Line *from, const Line *to)
{
  if (!to) return false;

  // A backward displacement includes the two bytes of the branch itself.
  return fits_in_bytes(from->next, to, 127)
      || fits_in_bytes(to, from, 126);
}

static bool short_branches_in_range(const Program *prog)
{
  for (const Line *line = prog->head; line; line = line->next) {
    if (line->mode == RELATIVE && instructions[line->op].flow != JXX
        && !is_branch_in_range(line, line->target)) {
      return false;
    }
  }
  return true;
}

// Branch simplification

// BRA L / L: -> L:
static bool remove_branches_to_next(Program *prog)
{
  bool changed = false;
  Line *prev;
  for (Line *line = prog->tail; line; line = prev) {
    prev = line->prev;
    if (!line->target || is_register_barrier(line)
        || instructions[line->op].flow == CALL) {
      continue;
    }
    for (Line *p = line->next; p && !p->locked
         && (p->op == OP_NONE || p->op == OP_LABEL); p = p->next) {
      if (p == line->target) {
        remove_instruction(prog, line);
        changed = true;
        break;
      }
    }
  }
  return changed;
}

static Line *jump_target(Line *label)
{
  for (Line *p = label; p && !is_register_barrier(p); p = p->next) {
    if (p->op != OP_NONE && p->op != OP_LABEL) {
      return instructions[p->op].flow == JUMP ? p->target : NULL;
    }
  }
  return NULL;
}

// Bxx L1 / ... / L1: BRA L2 -> Bxx L2
static Line *follow_jumps(Line *label)
{
  Line *fast = label;
  Line *target;
  while ((target = jump_target(label))) {
    label = target;
    fast = jump_target(jump_target(fast));
    if (label == fast) {
      return NULL;
    }
  }
  return label;
}

static bool resolve_jump_chains(Program *prog)
{
  bool changed = false;
  for (Line *line = prog->head; line; line = line->next) {
    Flow flow = instructions[line->op].flow;
    if (is_register_barrier(line) || !line->target || flow == CALL) {
      continue;
    }
    Line *dest = follow_jumps(line->target);
    if (!dest || dest == line->target) {
      continue;
    }
    if (line->mode == RELATIVE && !is_branch_in_range(line, dest)) {
      continue;
    }
    if (flow == JXX) {
      line->op = branch_opcode(instructions[line->op].condition);
    }
    line->operand = dest->label;
    line->target = dest;
    changed = true;
  }
  return changed;
}

static bool try_merge_branches(Program *prog, Line *second)
{
  Line *first = second->prev;
  if (!second->target || !first || !first->target
      || is_register_barrier(first) || is_register_barrier(second)
      || instructions[second->op].flow == CALL) {
    return false;
  }
  Flow flow = instructions[first->op].flow;
  if (flow != BXX && flow != JXX) {
    return false;
  }

  bool long_form = instructions[second->op].long_op == second->op;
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
    if (!((cmp->op == OP_CMPA && op->op == OP_SUBA)
          || (cmp->op == OP_CMPB && op->op == OP_SUBB)
          || (cmp->op == OP_BITA && op->op == OP_ANDA)
          || (cmp->op == OP_BITB && op->op == OP_ANDB))) {
      continue;
    }

    Expr a, b;
    if (!parse_imm8(cmp, &a) || !parse_imm8(op, &b) || !same_expr(a, b)) {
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
    next = line->next;
    changed |= try_merge_branches(prog, line);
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
    if (is_register_barrier(line) || line->op == OP_LABEL || line->op == OP_NONE) {
      continue;
    }
    if (!line->before->ccr) {
      remove_instruction(prog, line);
      changed = true;
      continue;
    }
    if ((flow != BXX && flow != JXX) || !line->target) {
      continue;
    }

    Opcode op = simplify_branch(line->op, line->before->ccr);
    if (op == line->op) {
      continue;
    }
    // Jxx may have been assembled as a two-byte branch.
    if (op == OP_JMP && !short_branches_in_range(prog)) {
      if (!is_branch_in_range(line, line->target)) {
        continue;
      }
      op = OP_BRA;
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
        || line->has_other_refs || is_register_barrier(line)) {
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
static bool shorten_jumps(Program *prog)
{
  bool changed = false;
  for (Line *line = prog->head; line; line = line->next) {
    if (line->op != OP_JMP || !line->target
        || is_register_barrier(line) || is_register_barrier(line->target)) {
      continue;
    }
    if (is_branch_in_range(line, line->target)) {
      line->op = OP_BRA;
      line->mode = RELATIVE;
      changed = true;
    }
  }
  return changed;
}

// Redundant instructions
// LDAB foo / LDAB foo -> LDAB foo

// A store is dead if every byte is overwritten before it can be read.
static bool overwritten_store(const Line *line, bool retained_only)
{
  MemoryRange store;
  if (!parse_memory_range(line, line->before, &store)) return false;

  int remaining = (1 << store.size) - 1;
  for (const Line *p = line->next; p; p = p->next) {
    const Instruction *ins = &instructions[p->op];
    if (p->op == OP_LABEL || is_register_barrier(p)
        || ins->flow != NORMAL || (ins->write_mask & S)) return false;
    if (p->mode == INHERENT || p->mode == IMMEDIATE) continue;
    MemoryRange range;
    if (!parse_memory_range(p, p->before, &range)) return false;

    bool store_only = p->op == OP_STAA || p->op == OP_STAB
        || p->op == OP_STX || p->op == OP_STS || p->op == OP_CLR;
    for (int i = 0; i < store.size; i++) {
      if (!(remaining & (1 << i))) continue;
      Expr addr = store.addr;
      addr.offset += i;
      if (!may_overlap((MemoryRange){addr, 1}, range, p->before)) continue;
      if (!store_only) return false;
      if (retained_only && p->replacement == OP_NONE) continue;
      if (same_base(addr, range.addr)
          && (uint16_t)(addr.offset - range.addr.offset) < range.size) {
        remaining &= ~(1 << i);
      }
    }
    if (!remaining) return true;
  }
  return false;
}

static bool optimizable_instruction(const Line *line)
{
  const Instruction *ins = &instructions[line->op];
  Expr addr;
  return !is_register_barrier(line) && !strpbrk(line->operand, ".*")
      && ins->flow == NORMAL && ins->write_mask && !(ins->write_mask & I)
      && (line->mode == INHERENT || line->mode == IMMEDIATE || parse_location(line, line->before, &addr));
}

// ADDB #1 -> INCB
static Opcode shorter_alu(const Line *line)
{
  static const struct {
    Opcode op;
    int value;
    Opcode replacement;
  } rules[] = {
    {OP_CMPA,   0, OP_TSTA},
    {OP_CMPB,   0, OP_TSTB},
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

  const CpuState *regs = line->before;
  Expr value;
  if (!parse_imm8(line, &value)) {
    Expr addr;
    if (!parse_location(line, regs, &addr)) return INVALID_OPCODE;
    int i = find_location(regs, addr);
    if (i < 0) return INVALID_OPCODE;
    value = value_at_const(regs, regs->memory[i].value)->relation;
  }
  if (value.base != BASE_CONST) return INVALID_OPCODE;

  for (size_t i = 0; i < sizeof(rules) / sizeof(rules[0]); i++) {
    if (rules[i].op == line->op && rules[i].value == value.offset) {
      return rules[i].replacement;
    }
  }
  return INVALID_OPCODE;
}

static int replacement_changes(const Line *line, Opcode op)
{
  CpuState regs = {0};
  copy_state(&regs, line->before);
  Line replacement = {.op = op, .mode = INHERENT, .operand = "", .before = line->before};
  execute(&regs, &replacement);
  Bits same = ccr_bits(line->after.ccr | regs.ccr);
  free_state(&regs);
  return (line->changes | replacement.changes) & ~(same.clear | same.set);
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
  int dirty_mask = 0;
  for (Line *line = prog->head; line; line = line->next) {
    line->dirty = 0;
    if (line->replacement == INVALID_OPCODE) continue;
    if (line->replacement == OP_NONE) {
      // MEM: prove overwrite without deleted stores.
      if ((line->changes & MEM) && !overwritten_store(line, true)) {
        line->replacement = INVALID_OPCODE;
        continue;
      }
      // Reg/CCR: live unchanged results.
      dirty_mask |= instructions[line->op].write_mask & line->live & ~line->changes & ALL;
    } else {
      dirty_mask = ~0;
    }
    if (!first) {
      first = line;
    }
  }
  if (!first) {
    return false;
  }

  // Assume all candidates are replaced.
  for (Line *line = first; line; line = line->next) {
    if (line->replacement != INVALID_OPCODE) {
      mark_dirty(line->next, line->replacement_changes & dirty_mask);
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
    line->replacement = INVALID_OPCODE;
    if (!optimizable_instruction(line) || (line->changes & S)) {
      continue;
    }
    if ((instructions[line->op].write_mask & MEM) && !overwritten_store(line, false)) {
      line->live |= MEM;
    }
    if (line->changes & line->live) {
      continue;
    }
    line->replacement = OP_NONE;
    line->replacement_changes = line->changes;
    prefer_unchanged |= !(line->changes & ~CCR);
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
static bool can_move_tsx(const Program *prog, const Line *label)
{
  // Forward branches
  for (const Line *p = label->prev; p; p = p->prev) {
    if (p->target != label) {
      continue;
    }
    if (!x_is_sp_plus_1(p->before)) {
      return false;
    }
    // Moving TSX adds one byte to the forward displacement.
    if (instructions[p->op].flow == JXX) {
      if (!short_branches_in_range(prog)) {
        return false;
      }
    } else if (p->mode == RELATIVE && !fits_in_bytes(p->next, label, 126)) {
      return false;
    }
  }

  // Backward branches
  for (const Line *p = label->next; p; p = p->next) {
    if (p->target == label && !x_is_sp_plus_1(p->before)) {
      return false;
    }
  }
  return true;
}

// A private loop label can follow an implicit entry rather than name it.
static bool is_implicit_entry_label(const Program *prog, const Line *label)
{
  const Line *prev = label->prev;
  if (prev && ((prev->op != OP_EXPORT && prev->op != OP_CODE)
      || prev->locked || prev->unsupported || !strncmp(prev->comment, ";@", 2))) {
    return false;
  }
  if (!label->branch_count || label->export_line || label->has_other_refs) {
    return false;
  }
  for (const Line *p = prog->head; p; p = p->next) {
    if ((p->op == OP_JMP && p->mode == INDEXED)
        || (p->target == label && is_register_barrier(p))) {
      return false;
    }
  }
  return true;
}

static bool move_tsx_before_label(Program *prog)
{
  for (Line *tsx = prog->head; tsx; tsx = tsx->next) {
    if (tsx->op != OP_TSX || is_register_barrier(tsx) || !tsx->changes) {
      continue;
    }
    Line *label = tsx->prev;
    if (!label || label->op != OP_LABEL || is_register_barrier(label)) {
      continue;
    }
    Line *prev = label->prev;
    if (label->entry) {
      if (!is_implicit_entry_label(prog, label)) {
        continue;
      }
    } else if (!prev || is_register_barrier(prev) || !prev->after.ccr) {
      continue;
    }
    if (!can_move_tsx(prog, label)) {
      continue;
    }
    unlink_line(prog, tsx);
    tsx->prev = prev;
    tsx->next = label;
    if (prev) {
      prev->next = tsx;
    } else {
      prog->head = tsx;
    }
    label->prev = tsx;
    return true;
  }
  return false;
}

static Line *find_x_adjustment_end(Line *line, int delta)
{
  for (Line *p = line->next; p; p = p->next) {
    const Instruction *ins = &instructions[p->op];
    if (p->op == OP_LABEL || is_register_barrier(p) || ins->flow != NORMAL) {
      return NULL;
    }
    // STX and CPX read X itself, even in indexed mode.
    if (ins->read_mask & X) {
      return NULL;
    }
    if (p->mode == INDEXED) {
      Expr addr;
      if (!parse_address(p, &addr)) {
        return NULL;
      }
      int offset = addr.offset + delta;
      if (offset < 0 || offset > 255) {
        return NULL;
      }
    }
    if ((ins->write_mask & X) || !(p->live & X)) {
      return p;
    }
  }
  return NULL;
}

// Cancel X adjustments when X is not used in between and Z is dead.
static bool cancel_x_adjustments(Program *prog, Line *line)
{
  if (line->op != OP_INX && line->op != OP_DEX) return false;
  if (!optimizable_instruction(line) || (line->live & Z)) return false;

  int delta = line->op == OP_INX ? 1 : -1;
  for (Line *p = line->next; p; p = p->next) {
    const Instruction *ins = &instructions[p->op];
    if (p->op == OP_LABEL || is_register_barrier(p) || ins->flow != NORMAL) {
      return false;
    }
    if (p->op == OP_INX || p->op == OP_DEX) {
      if (!optimizable_instruction(p) || (p->live & Z)) return false;
      delta += p->op == OP_INX ? 1 : -1;
      if (delta != 0) continue;

      Line *end = p->next;
      for (Line *q = line; q != end; ) {
        Line *next = q->next;
        if (q->op == OP_INX || q->op == OP_DEX) {
          remove_instruction(prog, q);
        }
        q = next;
      }
      return true;
    }
    if (((ins->read_mask | ins->write_mask) & X) || p->mode == INDEXED) {
      return false;
    }
  }
  return false;
}

// INX / LDAB 0,X / LDX #foo -> LDAB 1,X / LDX #foo
static bool remove_x_adjustment(Program *prog)
{
  for (Line *line = prog->head; line; line = line->next) {
    if (cancel_x_adjustments(prog, line)) return true;
    int live_changes = line->changes & line->live;
    if (!live_changes || (live_changes & ~X)
        || (instructions[line->op].write_mask & ~(X | CCR))
        || !optimizable_instruction(line)) {
      continue;
    }
    Expr before = value_at_const(line->before, line->before->x)->relation;
    Expr after = value_at_const(&line->after, line->after.x)->relation;
    if (!same_base(before, after)) continue;
    int delta = (int16_t)(after.offset - before.offset);
    Line *end = find_x_adjustment_end(line, delta);
    if (!end) {
      continue;
    }

    // Absorb the X adjustment into the indexed operands.
    for (Line *p = line->next; p != end->next; p = p->next) {
      if (p->mode != INDEXED) {
        continue;
      }
      Expr addr;
      if (!parse_address(p, &addr)) {
        abort();
      }
      char buf[16];
      snprintf(buf, sizeof(buf), "%d,x", addr.offset + delta);
      p->operand = strdup(buf);
      if (!p->operand) {
        perror("strdup");
        exit(1);
      }
    }
    remove_instruction(prog, line);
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
    Expr addr = value_at_const(push->before, push->before->sp)->relation;
    if (!is_stack_address(addr, load->before)) {
      continue;
    }
    if (load->mode != IMMEDIATE) {
      MemoryRange range;
      if (!parse_memory_range(load, load->before, &range)
          || may_overlap((MemoryRange){addr, 1}, range, load->before)) {
        continue;
      }
    }

    Line *dst = push->prev;
    if (dst && dst->op == src && !is_register_barrier(dst)) {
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
static Opcode transfer_store(const Line *store, const Line *p)
{
  const CpuState *before = &p->after;
  Expr value = value_of(store->before, instructions[store->op].read_mask)->relation;
  for (int reg = A; reg >= B; reg >>= 1) {
    if (!same_expr(value_of(before, reg)->relation, value)) continue;
    CpuState regs = {0};
    copy_state(&regs, before);
    Line replacement = {.op = reg == A ? OP_STAA : OP_STAB,
                        .mode = store->mode, .operand = store->operand,
                        .before = before};
    execute(&regs, &replacement);
    free_state(&regs);
    if (!(replacement.changes & p->live & CCR)) return replacement.op;
  }
  return INVALID_OPCODE;
}

static bool move_transfer(Program *prog)
{
  for (Line *load = prog->head; load && load->next; load = load->next) {
    Line *store = load->next;
    if (!((load->op == OP_LDAA && store->op == OP_STAA)
          || (load->op == OP_LDAB && store->op == OP_STAB))) {
      continue;
    }
    if (!optimizable_instruction(load) || is_register_barrier(store)
        || !(load->changes & (A | B))
        || (store->live & (load->changes | store->changes))) {
      continue;
    }
    Expr addr;
    MemoryRange to;
    if (!parse_memory_range(store, store->before, &to)) {
      continue;
    }

    for (Line *p = load->prev; p; p = p->prev) {
      if (is_register_barrier(p) || p->op == OP_LABEL
          || instructions[p->op].flow != NORMAL) {
        break;
      }
      Opcode op = parse_location(store, &p->after, &addr) && same_expr(addr, to.addr)
          ? transfer_store(store, p) : INVALID_OPCODE;
      if (op != INVALID_OPCODE) {
        store->op = op;
        unlink_line(prog, store);
        store->prev = p;
        store->next = p->next;
        p->next->prev = store;
        p->next = store;
        remove_instruction(prog, load);
        return true;
      }
      if (p->changes & S) {
        break;
      }
      if (p->mode == INHERENT || p->mode == IMMEDIATE) {
        continue;
      }
      MemoryRange range;
      if (!parse_memory_range(p, p->before, &range)
          || may_overlap(range, to, p->before)) {
        break;
      }
    }
  }
  return false;
}

// Instruction shortening

static bool shorten_instructions(Program *prog)
{
  for (Line *line = prog->head; line; line = line->next) {
    line->replacement = INVALID_OPCODE;
    const Instruction *ins = &instructions[line->op];
    if (!optimizable_instruction(line) || ins->size[line->mode] <= 1
        || (ins->write_mask & ~(A | B | CCR))) {
      continue;
    }
    Opcode op = shorter_alu(line);
    if (op != INVALID_OPCODE) {
      int changes = replacement_changes(line, op)
          & ~(ins->write_mask & instructions[op].write_mask);
      if (!(changes & line->live)) {
        line->replacement = op;
        line->replacement_changes = changes;
        continue;
      }
    }
    if (!(ins->write_mask & (A | B))) {
      continue;
    }
    const CpuState *regs = &line->after;
    bool to_a = ins->write_mask & A;
    int dst = to_a ? A : B;
    Expr result = value_of(regs, dst)->relation;
    Expr input = value_of(line->before, dst)->relation;
    int value = result.base == BASE_CONST ? result.offset : -1;
    int prev = input.base == BASE_CONST ? input.offset : -1;
    Opcode ops[] = {
      value == 0 ? (to_a ? OP_CLRA : OP_CLRB) : INVALID_OPCODE,
      reg_value(regs, dst) == reg_value(regs, to_a ? B : A)
          ? (to_a ? OP_TBA : OP_TAB) : INVALID_OPCODE,
      value >= 0 && prev >= 0 && (uint8_t)(prev + 1) == value
          ? (to_a ? OP_INCA : OP_INCB) : INVALID_OPCODE,
      value >= 0 && prev >= 0 && (uint8_t)(prev - 1) == value
          ? (to_a ? OP_DECA : OP_DECB) : INVALID_OPCODE,
      value >= 0 && prev >= 0 && (prev ^ 255) == value
          ? (to_a ? OP_COMA : OP_COMB) : INVALID_OPCODE,
    };
    for (size_t i = 0; i < sizeof(ops) / sizeof(*ops); i++) {
      if (ops[i] != INVALID_OPCODE) {
        int changes = replacement_changes(line, ops[i]) & ~(A | B | N | Z);
        if (!(changes & line->live)) {
          line->replacement = ops[i];
          line->replacement_changes = changes;
          break;
        }
      }
    }
  }
  return apply_replacements(prog);
}

// LDX #foo / LDAB 1,X -> LDAB foo+1
static bool resolve_indexed_addresses(Program *prog)
{
  bool changed = false;
  for (Line *line = prog->head; line; line = line->next) {
    const Instruction *ins = &instructions[line->op];
    Expr addr;
    if (line->mode != INDEXED || ins->flow != NORMAL
        || is_register_barrier(line)
        || !parse_location(line, line->before, &addr)
        || addr.base != BASE_SYMBOL) {
      continue;
    }

    line->mode = EXTENDED;
    if (!short_branches_in_range(prog)) {
      line->mode = INDEXED;
      continue;
    }

    char *operand = malloc(addr.len + 16);
    if (!operand) {
      perror("malloc");
      exit(1);
    }
    memcpy(operand, addr.symbol, addr.len);
    operand[addr.len] = '\0';
    if (addr.offset) {
      snprintf(operand + addr.len, 16, "%+d", (int16_t)addr.offset);
    }
    line->operand = operand;
    changed = true;
  }
  return changed;
}

// Optimization

static void optimize(Program *prog)
{
  int live_at_return = ALL;
  if (default_call) {
    live_at_return = S | default_call->out | default_call->keeps;
  }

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

    if (resolve_indexed_addresses(prog)) {
      continue;
    }

    if (move_tsx && move_tsx_before_label(prog)) {
      continue;
    }

    // Preserve transfer and indexed-addressing patterns until rewritten.
    if (remove_stack_transfer(prog)) {
      continue;
    }
    if (move_transfer(prog)) {
      continue;
    }
    if (remove_x_adjustment(prog)) {
      continue;
    }
    if (remove_redundant_instructions(prog)) {
      continue;
    }
    if (shorten_instructions(prog)) {
      continue;
    }
    if (shorten_jumps(prog)) {
      continue;
    }
    break;
  }
}

// Output

static void dump_register_state(const Line *line)
{
  for (; line; line = line->next) {
    const CpuState *regs = line->before;
    printf("%d|%s|%s", line->lineno, instructions[line->op].name, line->operand);
    const Value *list[] = {
      value_of(regs, A), value_of(regs, B),
      value_of(regs, XH), value_of(regs, XL),
      value_of(regs, SH), value_of(regs, SL),
    };
    const char *names[] = {"A", "B", "XH", "XL", "SH", "SL"};
    for (int i = 0; i < 6; i++) {
      const char *name = names[i];
      Expr value = list[i]->relation;
      if (value.base == BASE_CONST) {
        printf("|%s=%u", name, (unsigned)value.offset);
      }
      for (int j = (int)regs->nmemory - 1; j >= 0; j--) {
        if (reg_value(regs, A >> i) != regs->memory[j].value) {
          continue;
        }
        Expr loc = value_at_const(regs, regs->memory[j].addr)->relation;
        int offset;
        Expr x = value_at_const(regs, regs->x)->relation;
        if (loc.base == BASE_UNKNOWN && same_base(x, loc)
            && (int16_t)(loc.offset - x.offset) >= 0) {
          printf("|%s=[%u,x]", name, (unsigned)(uint16_t)(loc.offset - x.offset));
        } else if (loc.base == BASE_UNKNOWN && stack_offset(loc, regs, &offset)) {
          printf("|%s=[%d,sp]", name, offset);
        } else if (loc.base == BASE_SYMBOL) {
          printf("|%s=[%.*s", name, (int)loc.len, loc.symbol);
          if (loc.offset) {
            printf("%+d", (int16_t)loc.offset);
          }
          putchar(']');
        }
      }
    }
    if (regs->a && regs->a == regs->b) {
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
  init_state();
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
