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

typedef struct {
  Mode mode;
  int move_tsx;
} Options;

static Options options = {
  .mode = MODE_OPTIMIZE,
  .move_tsx = 1,
};

static Options command_options = {
  .move_tsx = -1,
};

static bool set_option(Options *opts, const char *name, const char *value)
{
  if (strcmp(name, "move-tsx")) {
    return false;
  }
  if (!strcmp(value, "on")) {
    opts->move_tsx = 1;
  } else if (!strcmp(value, "off")) {
    opts->move_tsx = 0;
  } else {
    return false;
  }
  return true;
}

typedef struct Line Line;
typedef struct Call Call;

typedef enum {
  BASE_NONE,
  BASE_SYMBOL,
  BASE_SP,
} ExprBase;

typedef struct {
  const char *symbol;
  size_t len;
  uint16_t value;
  ExprBase base;
} WordExpr;

typedef struct {
  WordExpr expr;
  bool indexed;
} Address;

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
  Address addr;
  int size;
} MemoryRange;

typedef struct {
  enum { SAVE_NONE, SAVE_REG, SAVE_MEM, SAVE_UNKNOWN } kind;
  int reg;
  MemoryRange memory;
} Saved;

#define MAX_VALUES 10
#define MAX_LOCATIONS 16

typedef struct {
  uint8_t clear;
  uint8_t set;
} Bits;

typedef struct {
  int regs;  // Registers holding this byte.
  ByteExpr expr;
  Bits bits;
  int nz;  // N/Z matching this byte
  int nlocations;
  Address locations[MAX_LOCATIONS];
} Value;

typedef struct {
  Value values[MAX_VALUES];
  int z_words;  // Z matching X or SP
  Conditions conditions;
  const Line *cmp;
  int cmp_flags;  // Flags from cmp with unchanged operands
} Registers;

static const Registers initial_registers = {
  .values = {
    {.regs = A},
    {.regs = B},
    {.regs = XH},
    {.regs = XL},
    {.regs = SH},
    {.regs = SL},
  },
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
  if (!value || strtok(NULL, " \t") || !set_option(&options, directive + 2, value)) {
    fprintf(stderr, "%s:%d: invalid flag directive\n", path, lineno);
    exit(1);
  }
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

static void set_target(Line *line, Line *target)
{
  if (line->target) {
    line->target->branch_count--;
  }
  line->target = target;
  if (target) {
    target->branch_count++;
  }
}

static void resolve_reference(Line *line, Line *label)
{
  Flow flow = instructions[line->op].flow;

  if (line->op == OP_EXPORT) {
    label->export_line = line;
  } else if (flow == BXX || flow == JXX || flow == JUMP) {
    set_target(line, label);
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
        printf("|%s", instructions[invert_branch(line->op)].name);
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

  set_target(line, NULL);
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

static bool parse_address(const Line *line, Address *addr)
{
  const char *p = line->operand;
  addr->indexed = line->mode == INDEXED;
  if (!addr->indexed && line->mode != DIRECT && line->mode != EXTENDED) {
    return false;
  }
  if (line->mode == DIRECT && *p == '@') {
    p++;
  }

  const char *end = parse_expr(p, &addr->expr);
  if (!end) {
    return false;
  }
  if (addr->indexed) {
    return addr->expr.base == BASE_NONE && addr->expr.value <= 255 && !strcasecmp(end, ",x");
  }
  return !*end;
}

static Address next_byte(Address addr)
{
  addr.expr.value++;
  return addr;
}

static bool same_base(Address a, Address b)
{
  return a.indexed == b.indexed && same_word_base(a.expr, b.expr);
}

static bool same_address(Address a, Address b)
{
  return a.indexed == b.indexed && same_word_expr(a.expr, b.expr);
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

static int value_index(const Registers *regs, int reg)
{
  for (int i = 0; i < MAX_VALUES; i++) {
    if (regs->values[i].regs & reg) {
      return i;
    }
  }
  abort();
}

static const Value *value_of(const Registers *regs, int reg)
{
  return &regs->values[value_index(regs, reg)];
}

static Value *mutable_value(Registers *regs, int reg)
{
  return &regs->values[value_index(regs, reg)];
}

static bool value_used(const Value *v)
{
  return v->regs || v->nlocations;
}

static Value *alloc_value(Registers *regs)
{
  for (int i = 0; i < MAX_VALUES; i++) {
    if (!value_used(&regs->values[i])) {
      return &regs->values[i];
    }
  }

  // Discard a memory-only value.
  for (int i = 0; i < MAX_VALUES; i++) {
    if (!regs->values[i].regs) {
      return &regs->values[i];
    }
  }
  abort();
}

static void new_values(Registers *regs, int mask)
{
  for (int reg = A; reg >= SL; reg >>= 1) {
    if (mask & reg) {
      mutable_value(regs, reg)->regs &= ~reg;
      *alloc_value(regs) = (Value){.regs = reg};
    }
  }
}

static void copy_register(Registers *regs, int dst, int src)
{
  Value *v = mutable_value(regs, src);
  mutable_value(regs, dst)->regs &= ~dst;
  v->regs |= dst;
}

// Each immediate or location belongs to at most one Value.
static void unify_values(Value *dst, Value *src)
{
  if (dst == src) {
    return;
  }
  dst->regs |= src->regs;
  dst->nz |= src->nz;
  dst->bits.clear |= src->bits.clear;
  dst->bits.set |= src->bits.set;
  if (dst->expr.part == BYTE_NONE) {
    dst->expr = src->expr;
  }
  for (int i = 0; i < src->nlocations && dst->nlocations < MAX_LOCATIONS; i++) {
    dst->locations[dst->nlocations++] = src->locations[i];
  }
  *src = (Value){0};
}

// Word expressions and indexed addresses

static bool get_word_expr(const Value *h, const Value *l, WordExpr *expr)
{
  if (h->expr.part == BYTE_HIGH && l->expr.part == BYTE_LOW
      && same_word_expr(h->expr.word, l->expr.word)) {
    *expr = h->expr.word;
    return true;
  }
  int high = number_of(h->bits);
  int low = number_of(l->bits);
  if (high >= 0 && low >= 0) {
    *expr = (WordExpr){.value = (high << 8) | low};
    return true;
  }
  return false;
}

static bool get_x_sp_offset(const Registers *regs, int *offset)
{
  WordExpr x;
  if (!get_word_expr(value_of(regs, XH), value_of(regs, XL), &x)
      || x.base != BASE_SP) {
    return false;
  }
  *offset = (int16_t)x.value;
  return true;
}

static bool x_is_sp_plus_1(const Registers *regs)
{
  int offset;
  return get_x_sp_offset(regs, &offset) && offset == 1;
}

static Address resolve_address(Address addr, const Registers *regs)
{
  // LDX #_a-1, LDAB 1,X -> _a
  WordExpr x;
  if (addr.indexed
      && get_word_expr(value_of(regs, XH), value_of(regs, XL), &x)
      && x.base != BASE_SP) {
    x.value += addr.expr.value;
    addr.expr = x;
    addr.indexed = false;
  }
  return addr;
}

static bool parse_location(const Line *line, Address *addr)
{
  if (!parse_address(line, addr)) {
    return false;
  }
  Address resolved = resolve_address(*addr, &line->before);
  // Leave numeric absolute addresses alone.
  return resolved.indexed || resolved.expr.base == BASE_SYMBOL;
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

static bool is_stack_address(Address addr, const Registers *regs)
{
  int offset;
  return addr.indexed && get_x_sp_offset(regs, &offset)
      && (int16_t)(offset + addr.expr.value) >= 1;
}

static bool may_overlap(MemoryRange first, MemoryRange second, const Registers *regs)
{
  Address a = resolve_address(first.addr, regs);
  Address b = resolve_address(second.addr, regs);
  if (same_base(a, b)) {
    // STX _a-1 also writes _a.
    return (uint16_t)(b.expr.value - a.expr.value) < first.size
        || (uint16_t)(a.expr.value - b.expr.value) < second.size;
  }

  if ((a.expr.base == BASE_SYMBOL && is_stack_address(b, regs))
      || (b.expr.base == BASE_SYMBOL && is_stack_address(a, regs))) {
    return false;
  }

  if (a.expr.base != BASE_SYMBOL || b.expr.base != BASE_SYMBOL || !noalias_prefix) {
    return true;
  }
  size_t len = strlen(noalias_prefix);
  return strncmp(a.expr.symbol, noalias_prefix, len)
      && strncmp(b.expr.symbol, noalias_prefix, len);
}

// Immediate values and memory locations
// LDAB #1 / STAB foo: B == 1 == [foo]

static bool has_byte_expr(const Value *v, ByteExpr expr)
{
  if (expr.word.base != BASE_NONE) {
    return same_byte_expr(v->expr, expr);
  }
  return number_of(v->bits) == expr.word.value;
}

static bool has_location(const Value *v, Address addr)
{
  for (int i = 0; i < v->nlocations; i++) {
    if (same_address(v->locations[i], addr)) {
      return true;
    }
  }
  return false;
}

static int find_byte_expr(const Registers *regs, ByteExpr expr)
{
  for (int i = 0; i < MAX_VALUES; i++) {
    const Value *v = &regs->values[i];
    if (value_used(v) && has_byte_expr(v, expr)) {
      return i;
    }
  }
  return -1;
}

static int find_location(const Registers *regs, Address addr)
{
  for (int i = 0; i < MAX_VALUES; i++) {
    const Value *v = &regs->values[i];
    if (has_location(v, addr)) {
      return i;
    }
  }
  return -1;
}

static void add_byte_expr(Value *v, ByteExpr expr)
{
  if (expr.word.base != BASE_NONE) {
    if (v->expr.part == BYTE_NONE) {
      v->expr = expr;
    }
  } else {
    Bits bits = bits_of(expr.word.value);
    v->bits.clear |= bits.clear;
    v->bits.set |= bits.set;
  }
}

static void add_location(Value *v, Address addr, const Registers *before)
{
  if (v->nlocations == MAX_LOCATIONS || has_location(v, addr)) {
    return;
  }
  int offset;
  if (addr.indexed && get_x_sp_offset(before, &offset)
      && (int16_t)(offset + addr.expr.value) < 1) {
    return;
  }
  v->locations[v->nlocations++] = addr;
}

static Value location_value(const Registers *regs, Address addr)
{
  int i = find_location(regs, addr);
  if (i >= 0) {
    return regs->values[i];
  }
  Value v = {0};
  add_location(&v, addr, regs);
  return v;
}

// Operand values before execution

static Value expr_value(const Registers *regs, ByteExpr expr)
{
  int i = find_byte_expr(regs, expr);
  if (i >= 0) {
    return regs->values[i];
  }
  Value v = {0};
  add_byte_expr(&v, expr);
  return v;
}

static Value byte_value(const Registers *regs, const Line *line)
{
  if (line->mode == IMMEDIATE) {
    ByteExpr imm;
    if (parse_imm8(line, &imm)) {
      return expr_value(regs, imm);
    }
  } else {
    Address addr;
    if (parse_location(line, &addr)) {
      return location_value(regs, addr);
    }
  }
  return (Value){0};
}

static void word_value(const Registers *regs, const Line *line, Value word[2])
{
  if (line->mode == IMMEDIATE) {
    WordExpr expr;
    if (parse_imm16(line, &expr)) {
      word[0] = expr_value(regs, high_byte(expr));
      word[1] = expr_value(regs, low_byte(expr));
      return;
    }
  } else {
    Address addr;
    if (parse_location(line, &addr)) {
      word[0] = location_value(regs, addr);
      word[1] = location_value(regs, next_byte(addr));
      return;
    }
  }
  word[0] = word[1] = (Value){0};
}

static bool word_in_registers(const Value word[2], int high_reg, int low_reg)
{
  return (word[0].regs & high_reg) && (word[1].regs & low_reg);
}

static bool is_cpx_zero(const Line *line)
{
  if (line->op != OP_CPX) {
    return false;
  }
  WordExpr imm;
  return parse_imm16(line, &imm) && imm.base == BASE_NONE && imm.value == 0;
}

// Data writes that leave their destination unchanged.
static int unchanged_values(const Registers *regs, const Line *line)
{
  int data_mask = instructions[line->op].write_mask & (A | B | X | S | MEM);
  switch (line->op) {
  case OP_CLRA:
  case OP_CLRB:
    return number_of(value_of(regs, data_mask)->bits) == 0 ? data_mask : 0;
  case OP_LDAA:
  case OP_STAA:
    return (byte_value(regs, line).regs & A) ? data_mask : 0;
  case OP_LDAB:
  case OP_STAB:
    return (byte_value(regs, line).regs & B) ? data_mask : 0;
  case OP_LDX:
  case OP_STX:
  case OP_LDS:
  case OP_STS: {
    Value word[2];
    word_value(regs, line, word);
    if (line->op == OP_LDX || line->op == OP_STX) {
      return word_in_registers(word, XH, XL) ? data_mask : 0;
    }
    return word_in_registers(word, SH, SL) ? data_mask : 0;
  }
  case OP_TAB:
  case OP_TBA:
    return value_of(regs, A) == value_of(regs, B) ? data_mask : 0;
  case OP_TSX:
  case OP_TXS:
    return x_is_sp_plus_1(regs) ? data_mask : 0;
  default:
    return 0;
  }
}

// Invalidate and update memory locations

static void invalidate_indexed(Value *v)
{
  int n = 0;
  for (int i = 0; i < v->nlocations; i++) {
    Address loc = v->locations[i];
    if (!loc.indexed) {
      v->locations[n++] = loc;
    }
  }
  v->nlocations = n;
}

static void release_stack(Value *v, const Registers *before)
{
  int offset;
  if (!get_x_sp_offset(before, &offset)) {
    invalidate_indexed(v);
    return;
  }

  int n = 0;
  for (int i = 0; i < v->nlocations; i++) {
    Address loc = v->locations[i];
    // INS and PUL release the byte at the old SP + 1.
    if (loc.indexed && (int16_t)(offset + loc.expr.value) <= 1) {
      continue;
    }
    v->locations[n++] = loc;
  }
  v->nlocations = n;
}

static void invalidate_store(Value *v, MemoryRange store,
                             const Registers *before)
{
  int n = 0;
  for (int i = 0; i < v->nlocations; i++) {
    MemoryRange loc = {v->locations[i], 1};
    if (may_overlap(store, loc, before)) {
      continue;
    }
    v->locations[n++] = loc.addr;
  }
  v->nlocations = n;
}

static Value *record_memory(Registers *regs, Address addr, Bits bits)
{
  int i = find_location(regs, addr);
  if (i >= 0) {
    Value *v = &regs->values[i];
    record_bits(v, bits);
    return v;
  }
  int number = number_of(bits);
  if (number >= 0) {
    i = find_byte_expr(regs, (ByteExpr){.word.value = number});
    if (i >= 0) {
      add_location(&regs->values[i], addr, regs);
      return &regs->values[i];
    }
  }
  Value v = {.bits = bits};
  add_location(&v, addr, regs);
  if (!value_used(&v)) {
    return NULL;
  }
  Value *dst = alloc_value(regs);
  *dst = v;
  return dst;
}

static void store_memory(Registers *regs, const Line *line, Bits bits)
{
  MemoryRange store;
  if (!parse_memory_range(line, &store)) {
    for (int i = 0; i < MAX_VALUES; i++) {
      regs->values[i].nlocations = 0;
    }
    return;
  }

  for (int i = 0; i < MAX_VALUES; i++) {
    invalidate_store(&regs->values[i], store, regs);
  }

  switch (line->op) {
  case OP_STAA:
    add_location(mutable_value(regs, A), store.addr, regs);
    break;
  case OP_STAB:
    add_location(mutable_value(regs, B), store.addr, regs);
    break;
  case OP_STX:
    add_location(mutable_value(regs, XH), store.addr, regs);
    add_location(mutable_value(regs, XL), next_byte(store.addr), regs);
    break;
  case OP_STS:
    add_location(mutable_value(regs, SH), store.addr, regs);
    add_location(mutable_value(regs, SL), next_byte(store.addr), regs);
    break;
  default:
    if (store.size == 1 && (instructions[line->op].write_mask & (N | Z))) {
      Value *v = record_memory(regs, store.addr, bits);
      if (v) {
        v->nz |= instructions[line->op].write_mask & (N | Z);
      }
    }
    break;
  }
}

// Record register values
// LDAB foo or CMPB foo with Z == 1: B == [foo]

static void unify_numbers(Registers *regs)
{
  for (int i = 0; i < MAX_VALUES; i++) {
    Value *v = &regs->values[i];
    int number = number_of(v->bits);
    if (!value_used(v) || number < 0) {
      continue;
    }

    for (int j = 0; j < i; j++) {
      Value *other = &regs->values[j];
      if (value_used(other) && number_of(other->bits) == number) {
        unify_values(other, v);
        break;
      }
    }
  }
}

static void record_byte_expr(Registers *regs, int reg, ByteExpr expr)
{
  Value *v = mutable_value(regs, reg);
  if (expr.word.base != BASE_NONE) {
    int i = find_byte_expr(regs, expr);
    if (i >= 0) {
      unify_values(&regs->values[i], v);
      return;
    }
  }
  add_byte_expr(v, expr);
}

static void record_location(Registers *regs, int reg, Address addr)
{
  Value *v = mutable_value(regs, reg);
  int i = find_location(regs, addr);
  if (i >= 0) {
    unify_values(&regs->values[i], v);
  } else {
    add_location(v, addr, regs);
  }
}

static void record_byte(Registers *regs, int reg, const Line *line)
{
  if (line->mode == IMMEDIATE) {
    ByteExpr imm;
    if (parse_imm8(line, &imm)) {
      record_byte_expr(regs, reg, imm);
    }
    return;
  }

  Address addr;
  if (parse_location(line, &addr)) {
    record_location(regs, reg, addr);
  }
}

static void record_word_expr(Registers *regs, int high_reg, int low_reg, WordExpr word)
{
  record_byte_expr(regs, high_reg, high_byte(word));
  record_byte_expr(regs, low_reg, low_byte(word));
}

static void record_word(Registers *regs, int high_reg, int low_reg, const Line *line)
{
  if (line->mode == IMMEDIATE) {
    WordExpr word;
    if (parse_imm16(line, &word)) {
      record_word_expr(regs, high_reg, low_reg, word);
    }
    return;
  }

  Address addr;
  if (parse_location(line, &addr)) {
    record_location(regs, high_reg, addr);
    record_location(regs, low_reg, next_byte(addr));
  }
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
  Value low = byte_value(before, prev);
  Value high = byte_value(&line->before, line);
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
  record_word_expr(regs, A, B, result);
}

// SP-relative expressions
// PSH decreases SP by one and increases each SP-relative offset by one.
// TSX / PSHB: X == SP+2

static void adjust_sp(Registers *regs, int delta)
{
  for (int i = 0; i < MAX_VALUES; i++) {
    Value *v = &regs->values[i];
    if (value_used(v) && v->expr.word.base == BASE_SP) {
      v->expr.word.value += delta;
    }
  }
}

// LDS and TXS replace SP. Discard expressions based on the old SP.
static void invalidate_sp(Registers *regs)
{
  for (int i = 0; i < MAX_VALUES; i++) {
    Value *v = &regs->values[i];
    if (value_used(v) && v->expr.word.base == BASE_SP) {
      v->expr = (ByteExpr){0};
    }
  }
}

// TXS: X = SP+1, LDX addr / LDS addr: X = SP.
static void record_x_sp_offset(Registers *regs, int offset)
{
  Value *h = mutable_value(regs, XH);
  Value *l = mutable_value(regs, XL);
  // One Value cannot hold both HIGH and LOW expressions.
  if (h == l) {
    return;
  }
  h->expr = (ByteExpr){0};
  l->expr = (ByteExpr){0};
  record_word_expr(regs, XH, XL,
                   (WordExpr){.base = BASE_SP, .value = offset});
}

typedef struct {
  Bits bits;
  int clear;
  int set;
} AluResult;

static AluResult alu_bits(Bits bits)
{
  AluResult r = {.bits = bits};
  if (bits.clear & 0x80) {
    r.clear |= N;
  }
  if (bits.set & 0x80) {
    r.set |= N;
  }
  if (bits.clear == 255) {
    r.set |= Z;
  }
  if (bits.set) {
    r.clear |= Z;
  }
  return r;
}

static AluResult merge_alu(AluResult a, AluResult b)
{
  return (AluResult){{a.bits.clear & b.bits.clear, a.bits.set & b.bits.set},
                     a.clear & b.clear, a.set & b.set};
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
    r.clear |= H;
  } else if (h == 1) {
    r.set |= H;
  }
  if (c == 0) {
    r.clear |= C;
  } else if (c == 1) {
    r.set |= C;
  }

  int lo = signed_min(a) + signed_min(b) + carry;
  int hi = signed_max(a) + signed_max(b) + carry;
  if (lo >= -128 && hi <= 127) {
    r.clear |= V;
  } else if (hi < -128 || lo > 127) {
    r.set |= V;
  }

  lo = a.set + b.set + carry;
  hi = (255 & ~a.clear) + (255 & ~b.clear) + carry;
  if ((lo > 0 && hi < 256) || lo > 256) {
    r.clear |= Z;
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
  int clear = r.clear;
  r.clear = (r.clear & ~(H | C)) | (r.set & C);
  r.set = (r.set & ~(H | C)) | (clear & C);

  if (!borrow && ((a.clear & b.set) || (a.set & b.clear))) {
    r.clear |= Z;
  }
  return r;
}

static AluResult sub8_value(const Value *lhs, const Value *rhs, int borrow)
{
  if (lhs->regs & rhs->regs) {
    return sub8(bits_of(0), bits_of(0), borrow);
  }
  return sub8(lhs->bits, rhs->bits, borrow);
}

static AluResult shift_result(Bits bits, int carry)
{
  AluResult r = alu_bits(bits);
  if (carry >= 0) {
    if (carry) {
      r.set |= C;
    } else {
      r.clear |= C;
    }
    int n = bit_value(bits, 0x80);
    if (n >= 0) {
      if (n != carry) {
        r.set |= V;
      } else {
        r.clear |= V;
      }
    }
  }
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

static void step_word(AluResult word[2], Bits high, Bits low, bool inc)
{
  word[1] = inc ? add8(low, bits_of(1), 0) : sub8(low, bits_of(1), 0);
  int carry = (word[1].set & C) ? 1 : (word[1].clear & C) ? 0 : -1;
  word[0] = inc ? add8(high, bits_of(0), carry) : sub8(high, bits_of(0), carry);
}

static void record_sp_step(Registers *regs, const Registers *before,
                           int high_reg, int low_reg, bool inc)
{
  const Value *h = value_of(before, high_reg);
  const Value *l = value_of(before, low_reg);
  WordExpr word;
  if (get_word_expr(h, l, &word)) {
    // BASE_SP refers to SP before execution.
    if (word.base == BASE_SP) {
      WordExpr sp;
      if (get_word_expr(value_of(before, SH), value_of(before, SL), &sp)
          && sp.base != BASE_SP) {
        sp.value += word.value;
        word = sp;
      }
    }
    if (word.base != BASE_SP) {
      word.value += inc ? 1 : -1;
      record_word_expr(regs, SH, SL, word);
    }
  }
  AluResult result[2];
  step_word(result, h->bits, l->bits, inc);
  record_bits(mutable_value(regs, SH), result[0].bits);
  record_bits(mutable_value(regs, SL), result[1].bits);
}

static AluResult byte_alu(const Registers *regs, const Line *line)
{
  const Instruction *ins = &instructions[line->op];
  Value rhs = (ins->read_mask & (A | B)) == (A | B)
      ? *value_of(regs, B)
      : byte_value(regs, line);
  Value lhs = (ins->read_mask & A) ? *value_of(regs, A)
      : (ins->read_mask & B) ? *value_of(regs, B) : rhs;
  Bits a = lhs.bits;
  Bits b = rhs.bits;
  bool same = lhs.regs & rhs.regs;
  int carry = 0;
  if (ins->read_mask & C) {
    carry = (regs->conditions.set & C) ? 1 : (regs->conditions.clear & C) ? 0 : -1;
  }

  switch (line->op) {
  case OP_TAP:
    return (AluResult){.clear = a.clear & CCR, .set = a.set & CCR};
  case OP_TPA:
    return (AluResult){.bits = {
      .clear = regs->conditions.clear & CCR,
      .set = (regs->conditions.set & CCR) | 0xc0,
    }};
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
        r.clear |= H;
      } else if (h == 1) {
        r.set |= H;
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
    return sub8_value(&lhs, &rhs, carry);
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
    return (AluResult){0};
  }
}

static AluResult cpx_alu(const Registers *regs, const Line *line)
{
  Value rhs[2];
  word_value(regs, line, rhs);

  // MC6800: N/V from XH - operand high, Z from both bytes.
  AluResult h = sub8_value(value_of(regs, XH), &rhs[0], 0);
  AluResult l = sub8_value(value_of(regs, XL), &rhs[1], 0);
  return (AluResult){.clear = (h.clear & (N | V)) | ((h.clear | l.clear) & Z),
                     .set = (h.set & (N | V)) | (h.set & l.set & Z)};
}

static void keep_ccr(Registers *regs, int keeps)
{
  regs->conditions.clear &= keeps;
  regs->conditions.set &= keeps;
  regs->conditions.branches = keep_branches(regs->conditions.branches, keeps);

  for (int i = 0; i < MAX_VALUES; i++) {
    regs->values[i].nz &= keeps;
  }
  regs->z_words &= (keeps & Z) ? keeps : 0;
}

// Z tests both bytes, or one byte if the other is zero.
static bool record_word_nz(Registers *regs, int high_reg, int low_reg)
{
  int reg = high_reg | low_reg;
  Value *h = mutable_value(regs, high_reg);
  Value *l = mutable_value(regs, low_reg);
  bool high_zero = number_of(h->bits) == 0;
  bool low_zero = number_of(l->bits) == 0;
  if (regs->z_words & reg) {
    if (h == l || low_zero) {
      h->nz |= Z;
    }
    if (h == l || high_zero) {
      l->nz |= Z;
    }
  }
  if (((h->nz | l->nz) & Z)
      && (high_zero || (h->nz & Z))
      && (low_zero || (l->nz & Z))) {
    regs->z_words |= reg;
  }
  if (regs->z_words & reg) {
    if (h->bits.set || l->bits.set) {
      regs->conditions.clear |= Z;
    }
    if (h->bits.clear == 255 && l->bits.clear == 255) {
      regs->conditions.set |= Z;
    }
  }
  return (regs->z_words & reg) && (h->nz & N);
}

static void record_nz(Registers *regs)
{
  if (regs->z_words
      && value_of(regs, XH) == value_of(regs, SH)
      && value_of(regs, XL) == value_of(regs, SL)) {
    regs->z_words |= X | S;
  }
  bool same_nz = record_word_nz(regs, XH, XL);
  same_nz |= record_word_nz(regs, SH, SL);
  for (int i = 0; i < MAX_VALUES; i++) {
    const Value *v = &regs->values[i];
    if (value_used(v) && v->nz) {
      AluResult r = alu_bits(v->bits);
      regs->conditions.clear |= r.clear & v->nz;
      regs->conditions.set |= r.set & v->nz;
      same_nz |= (v->nz & (N | Z)) == (N | Z);
    }
  }
  if (same_nz) {
    if (regs->conditions.set & N) {
      regs->conditions.clear |= Z;
    }
    if (regs->conditions.set & Z) {
      regs->conditions.clear |= N;
    }
  }
}

static int unchanged_nz(const Registers *before, const Registers *regs, int changes)
{
  int nz = (before->z_words & regs->z_words & ~changes) ? Z : 0;
  for (int i = 0; i < MAX_VALUES; i++) {
    const Value *v = &regs->values[i];
    if (!v->nz) {
      continue;
    }

    for (int reg = A; reg >= SL; reg >>= 1) {
      if (v->regs & ~changes & reg) {
        nz |= v->nz & value_of(before, reg)->nz;
      }
    }

    if (changes & MEM) {
      continue;
    }

    for (int j = 0; j < v->nlocations; j++) {
      Address addr = v->locations[j];
      if (addr.indexed && (changes & (X | S))) {
        continue;
      }
      int k = find_location(before, addr);
      if (k >= 0) {
        nz |= v->nz & before->values[k].nz;
      }
    }
  }
  return nz;
}

static void restrict_nz(Registers *regs)
{
  Bits sign = {(regs->conditions.clear & N) ? 0x80 : 0,
               (regs->conditions.set & N) ? 0x80 : 0};
  Bits zero = bits_of(0);
  for (int i = 0; i < MAX_VALUES; i++) {
    Value *v = &regs->values[i];
    if (!value_used(v)) {
      continue;
    }
    if (v->nz & N) {
      record_bits(v, sign);
    }
    if (v->nz & regs->conditions.set & Z) {
      record_bits(v, zero);
    }
  }
  if (regs->conditions.set & Z) {
    if (regs->z_words & X) {
      record_bits(mutable_value(regs, XH), zero);
      record_bits(mutable_value(regs, XL), zero);
    }
    if (regs->z_words & S) {
      record_bits(mutable_value(regs, SH), zero);
      record_bits(mutable_value(regs, SL), zero);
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
  Address x, y;
  return parse_location(a, &x) && parse_location(b, &y) && same_address(x, y);
}

static bool same_compare(const Registers *regs, const Line *line)
{
  return regs->cmp && regs->cmp->op == line->op
      && same_operand(regs->cmp, line);
}

static void update_compare(Registers *regs, const Line *line)
{
  switch (line->op) {
  case OP_CMPA:
  case OP_CMPB:
  case OP_CBA:
  case OP_CPX:
  case OP_BITA:
  case OP_BITB:
  case OP_TST:
    regs->cmp = line;
    regs->cmp_flags = instructions[line->op].write_mask & CCR;
    return;
  default:
    break;
  }

  const Line *cmp = regs->cmp;
  if (!cmp) {
    return;
  }

  int dependency_mask = registers_read(cmp);
  if (cmp->mode != IMMEDIATE && cmp->mode != INHERENT) {
    dependency_mask |= MEM;
  }
  if (cmp->mode == INDEXED) {
    dependency_mask |= S;
  }

  if (line->changes & dependency_mask) {
    regs->cmp_flags = 0;
  } else {
    regs->cmp_flags &= ~line->changes;
  }
  if (!regs->cmp_flags) {
    regs->cmp = NULL;
  }
}

// Return false on inconsistent CCR.
static bool execute(Registers *regs, Line *line)
{
  const Registers before = *regs;
  const Instruction *ins = &instructions[line->op];
  int write_mask = ins->write_mask;
  int changes = write_mask & ~unchanged_values(&before, line);
  if (write_mask && !changes) {
    line->changes = 0;
    return record_conditions(&regs->conditions, 0);
  }
  if (same_compare(&before, line)) {
    changes &= ~before.cmp_flags;
  }

  keep_ccr(regs, ~changes);

  // Separate changed registers from shared values.
  new_values(regs, changes);

  // Indexed locations depend on the old X.
  if (changes & X) {
    for (int i = 0; i < MAX_VALUES; i++) {
      invalidate_indexed(&regs->values[i]);
    }
  }

  // Release stack locations before adjusting SP.
  if (line->op == OP_INS || line->op == OP_PULA || line->op == OP_PULB) {
    for (int i = 0; i < MAX_VALUES; i++) {
      release_stack(&regs->values[i], &before);
    }
  }

  AluResult alu = line->op == OP_CPX
      ? cpx_alu(&before, line)
      : byte_alu(&before, line);

  // PSHA and PSHB write below the live stack.
  if ((changes & MEM) && !(write_mask & S)) {
    store_memory(regs, line, alu.bits);
  }

  // Record instruction results.
  switch (line->op) {
  case OP_TAB:
    copy_register(regs, B, A);
    break;
  case OP_TBA:
    copy_register(regs, A, B);
    break;
  case OP_TSX: {
    AluResult word[2];
    step_word(word, value_of(&before, SH)->bits,
              value_of(&before, SL)->bits, true);
    record_word_expr(regs, XH, XL, (WordExpr){.base = BASE_SP, .value = 1});
    record_bits(mutable_value(regs, XH), word[0].bits);
    record_bits(mutable_value(regs, XL), word[1].bits);
    break;
  }
  case OP_TXS:
    invalidate_sp(regs);
    record_sp_step(regs, &before, XH, XL, false);
    record_x_sp_offset(regs, 1);
    break;
  case OP_ADCA:
  case OP_SBCA:
    record_word_arithmetic(regs, line);
    break;
  case OP_INX:
  case OP_DEX: {
    bool inc = line->op == OP_INX;
    const Value *h = value_of(&before, XH);
    const Value *l = value_of(&before, XL);
    WordExpr word;
    if (get_word_expr(h, l, &word)) {
      word.value += inc ? 1 : -1;
      record_word_expr(regs, XH, XL, word);
    }

    AluResult result[2];
    step_word(result, h->bits, l->bits, inc);
    record_bits(mutable_value(regs, XH), result[0].bits);
    record_bits(mutable_value(regs, XL), result[1].bits);

    alu.clear |= result[1].clear & Z;
    // INX: X == $FFFF, DEX: X == $0001.
    if (inc ? h->bits.clear : h->bits.set) {
      alu.clear |= Z;
    }
    if (!inc && h == l) {
      alu.clear |= Z;
    }
    break;
  }
  case OP_DES:
  case OP_PSHA:
  case OP_PSHB:
    adjust_sp(regs, 1);
    record_sp_step(regs, &before, SH, SL, false);
    break;
  case OP_INS:
  case OP_PULA:
  case OP_PULB:
    adjust_sp(regs, -1);
    record_sp_step(regs, &before, SH, SL, true);
    break;
  case OP_LDAA:
    record_byte(regs, A, line);
    break;
  case OP_LDAB:
    record_byte(regs, B, line);
    break;
  case OP_LDX:
  case OP_LDS: {
    int high_reg = (write_mask & X) ? XH : SH;
    int low_reg = (write_mask & X) ? XL : SL;

    Value word[2];
    word_value(&before, line, word);
    // Indexed locations refer to old X.
    if (line->mode != INDEXED || !(changes & X)) {
      record_word(regs, high_reg, low_reg, line);
    }
    record_bits(mutable_value(regs, high_reg), word[0].bits);
    record_bits(mutable_value(regs, low_reg), word[1].bits);

    if (changes & S) {
      invalidate_sp(regs);
      // LDS may discard stack frame.
      for (int i = 0; i < MAX_VALUES; i++) {
        invalidate_indexed(&regs->values[i]);
      }
    }
    if ((write_mask & S) && line->mode != IMMEDIATE
        && word_in_registers(word, XH, XL)) {
      record_x_sp_offset(regs, 0);
    }
    break;
  }
  default:
    break;
  }

  if (write_mask & A) {
    record_bits(mutable_value(regs, A), alu.bits);
  }
  if (write_mask & B) {
    record_bits(mutable_value(regs, B), alu.bits);
  }

  // Registers matching N/Z.
  int nz_regs = write_mask & (A | B | X | S);
  switch (line->op) {
  case OP_TSTA:
  case OP_TSTB:
  case OP_STAA:
  case OP_STAB:
  case OP_STX:
  case OP_STS:
    nz_regs |= ins->read_mask & (A | B | X | S);
    break;
  case OP_CPX:
    if (is_cpx_zero(line)) {
      nz_regs = X;
    }
    break;
  case OP_RTI:
    nz_regs = 0;
    break;
  default:
    break;
  }
  int nz_flags = write_mask & (N | Z);
  if (nz_regs & A) {
    mutable_value(regs, A)->nz |= nz_flags;
  }
  if (nz_regs & B) {
    mutable_value(regs, B)->nz |= nz_flags;
  }
  if (nz_regs & X) {
    mutable_value(regs, XH)->nz |= nz_flags & N;
  }
  if (nz_regs & S) {
    mutable_value(regs, SH)->nz |= nz_flags & N;
  }
  if (nz_flags & Z) {
    regs->z_words |= nz_regs & (X | S);
  }
  if (line->op == OP_TST) {
    Address addr;
    if (parse_location(line, &addr)) {
      Value *v = record_memory(regs, addr, (Bits){0});
      if (v) {
        v->nz |= nz_flags;
      }
    }
  }

  unify_numbers(regs);
  int alu_flag_mask = write_mask & CCR & ~(ins->clear | ins->set);
  regs->conditions.clear |= ins->clear | (alu.clear & alu_flag_mask);
  regs->conditions.set |= ins->set | (alu.set & alu_flag_mask);
  record_nz(regs);

  // N/Z may still describe an unchanged Value.
  if (changes & (N | Z)) {
    changes &= ~unchanged_nz(&before, regs, changes);
  }
  line->changes = changes;
  if (!record_conditions(&regs->conditions, 0)) {
    return false;
  }
  // Exclude flags known to be unchanged.
  line->changes &= ~(before.conditions.clear & regs->conditions.clear);
  line->changes &= ~(before.conditions.set & regs->conditions.set);

  update_compare(regs, line);
  return true;
}

// Merge register values at labels

static bool merge_value(Value *dst, const Value *src)
{
  bool changed = (dst->nz & ~src->nz) != 0;
  dst->nz &= src->nz;
  if (dst->expr.part != BYTE_NONE && !same_byte_expr(dst->expr, src->expr)) {
    dst->expr = (ByteExpr){0};
    changed = true;
  }
  if ((dst->bits.clear & ~src->bits.clear)
      || (dst->bits.set & ~src->bits.set)) {
    dst->bits.clear &= src->bits.clear;
    dst->bits.set &= src->bits.set;
    changed = true;
  }
  int n = 0;
  for (int i = 0; i < dst->nlocations; i++) {
    if (has_location(src, dst->locations[i])) {
      dst->locations[n++] = dst->locations[i];
    }
  }
  changed |= n != dst->nlocations;
  dst->nlocations = n;
  return changed;
}

// A=B on both paths keeps A and B in one Value.
static bool merge_values(Registers *regs, const Registers *src)
{
  Value values[MAX_VALUES] = {0};
  bool unchanged[MAX_VALUES] = {0};
  int n = 0;

  // Merge values with registers first.
  for (int pass = 0; pass < 2; pass++) {
    for (int i = 0; i < MAX_VALUES; i++) {
      const Value *a = &regs->values[i];
      if (!value_used(a)) {
        continue;
      }

      for (int j = 0; j < MAX_VALUES; j++) {
        const Value *b = &src->values[j];
        if (!value_used(b)) {
          continue;
        }

        int common_regs = a->regs & b->regs;
        if (!!common_regs != (pass == 0)) {
          continue;
        }

        Value v = *a;
        v.regs = common_regs;
        bool reduced = merge_value(&v, b);
        if (!value_used(&v) || n == MAX_VALUES) {
          continue;
        }

        values[n++] = v;
        if (common_regs == a->regs && !reduced) {
          unchanged[i] = true;
        }
      }
    }
  }

  bool changed = false;
  for (int i = 0; i < MAX_VALUES; i++) {
    if (value_used(&regs->values[i]) && !unchanged[i]) {
      changed = true;
    }
  }
  memcpy(regs->values, values, sizeof(values));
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

static bool merge_conditions(Conditions *dst, const Conditions *src)
{
  bool changed = (dst->clear & ~src->clear)
              || (dst->set & ~src->set)
              || (dst->branches & ~src->branches);
  dst->clear &= src->clear;
  dst->set &= src->set;
  dst->branches &= src->branches;
  return changed;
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
  bool changed = merge_values(regs, src);
  changed |= merge_conditions(&regs->conditions, &src->conditions);
  int cmp_flags = regs->cmp == src->cmp ? regs->cmp_flags & src->cmp_flags : 0;
  if (regs->cmp_flags != cmp_flags) {
    regs->cmp_flags = cmp_flags;
    if (!cmp_flags) {
      regs->cmp = NULL;
    }
    changed = true;
  }
  if (regs->z_words & ~src->z_words) {
    regs->z_words &= src->z_words;
    changed = true;
  }
  return changed;
}

static void record_equal(Registers *regs)
{
  const Line *cmp = regs->cmp;
  const Instruction *ins = &instructions[cmp->op];
  switch (cmp->op) {
  case OP_CMPA:
  case OP_CMPB:
    record_byte(regs, (ins->read_mask & A) ? A : B, cmp);
    break;
  case OP_CBA:
    unify_values(mutable_value(regs, A),
                 mutable_value(regs, B));
    break;
  case OP_CPX:
    record_word(regs, XH, XL, cmp);
    break;
  case OP_BITA:
  case OP_BITB:
  case OP_TST:
    break;
  default:
    return;
  }

  regs->conditions.clear |= regs->cmp_flags & (N | V | C);
}

// Record bits in a snapshot of the operand.
static void record_operand(Registers *regs, const Value *v)
{
  if (v->regs) {
    record_bits(mutable_value(regs, v->regs), v->bits);
  } else if (v->nlocations && (v->bits.clear || v->bits.set)) {
    record_memory(regs, v->locations[0], v->bits);
  }
}

static void record_bit_test(Registers *regs)
{
  const Line *cmp = regs->cmp;
  Value *a = mutable_value(regs, cmp->op == OP_BITA ? A : B);
  Value b = byte_value(regs, cmp);
  int clear = regs->conditions.clear & regs->cmp_flags;
  int set = regs->conditions.set & regs->cmp_flags;
  if (set & Z) {
    record_bits(a, (Bits){.clear = b.bits.set});
    record_bits(&b, (Bits){.clear = a->bits.set});
  } else if (clear & Z) {
    int mask = number_of(b.bits);
    if (mask > 0 && !(mask & (mask - 1))) {
      record_bits(a, (Bits){.set = mask});
    }
    mask = number_of(a->bits);
    if (mask > 0 && !(mask & (mask - 1))) {
      record_bits(&b, (Bits){.set = mask});
    }
  }
  Bits sign = {(clear & N) ? 0x80 : 0,
               (set & N) ? 0x80 : 0};
  if ((b.bits.set & 0x80) || sign.set) {
    record_bits(a, sign);
  }
  if ((a->bits.set & 0x80) || sign.set) {
    record_bits(&b, sign);
  }
  record_operand(regs, &b);
  AluResult r = byte_alu(regs, cmp);
  regs->conditions.clear |= r.clear & regs->cmp_flags;
  regs->conditions.set |= r.set & regs->cmp_flags;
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

static bool record_order(Value *lhs, Value *rhs, Opcode op)
{
  Bits a = lhs->bits;
  Bits b = rhs->bits;
  if ((a.clear & a.set) || (b.clear & b.set)) {
    return false;
  }
  bool signed_cmp = op == OP_BLT || op == OP_BLE
                 || op == OP_BGE || op == OP_BGT;
  if (signed_cmp) {
    a = flip_sign(a);
    b = flip_sign(b);
  }

  bool ok;
  switch (op) {
  case OP_BCS:
  case OP_BLT:
    ok = restrict_le(&a, &b, 1);
    break;
  case OP_BLS:
  case OP_BLE:
    ok = restrict_le(&a, &b, 0);
    break;
  case OP_BCC:
  case OP_BGE:
    ok = restrict_le(&b, &a, 0);
    break;
  case OP_BHI:
  case OP_BGT:
    ok = restrict_le(&b, &a, 1);
    break;
  default:
    return true;
  }

  if (signed_cmp) {
    a = flip_sign(a);
    b = flip_sign(b);
  }
  lhs->bits = a;
  rhs->bits = b;
  return ok;
}

static bool record_compare(Registers *regs)
{
  const Line *cmp = regs->cmp;
  if (!cmp) {
    return true;
  }

  if (cmp->op == OP_BITA || cmp->op == OP_BITB) {
    record_bit_test(regs);
    return true;
  }

  unsigned known = keep_branches(known_conditions(&regs->conditions), regs->cmp_flags);
  if (!known) {
    return true;
  }

  Value *lhs;
  Value rhs;
  switch (cmp->op) {
  case OP_CMPA:
  case OP_CMPB:
    lhs = mutable_value(regs, cmp->op == OP_CMPA ? A : B);
    rhs = byte_value(regs, cmp);
    break;
  case OP_CBA:
    lhs = mutable_value(regs, A);
    rhs = *value_of(regs, B);
    break;
  case OP_CPX: {
    Value word[2];
    word_value(regs, cmp, word);
    AluResult low = sub8_value(value_of(regs, XL), &word[1], 0);
    // CPX: N/V compare XH, Z compares XH:XL.
    if (!(low.set & Z)) {
      known &= ~branch_bit(OP_BGT);
    }
    if ((known & branch_bit(OP_BLE))
        && ((low.clear | regs->conditions.clear) & Z)) {
      known |= branch_bit(OP_BLT);
    }
    lhs = mutable_value(regs, XH);
    rhs = word[0];
    break;
  }
  default:
    return true;
  }
  for (Opcode op = OP_BHI; op <= OP_BLE; op++) {
    if ((known & branch_bit(op)) && !record_order(lhs, &rhs, op)) {
      return false;
    }
  }
  record_operand(regs, &rhs);

  AluResult r = cmp->op == OP_CPX
      ? cpx_alu(regs, cmp)
      : byte_alu(regs, cmp);
  regs->conditions.clear |= r.clear & regs->cmp_flags;
  regs->conditions.set |= r.set & regs->cmp_flags;
  return true;
}

static bool record_branch(Registers *regs, Opcode op)
{
  if (!record_conditions(&regs->conditions, branch_bit(to_short_branch(op)))) {
    return false;
  }

  if (regs->cmp_flags & regs->conditions.set & Z) {
    record_equal(regs);
  }
  record_nz(regs);
  if (!record_conditions(&regs->conditions, 0)) {
    return false;
  }
  restrict_nz(regs);
  if (!record_compare(regs)) {
    return false;
  }
  for (int i = 0; i < MAX_VALUES; i++) {
    const Value *v = &regs->values[i];
    if (value_used(v) && (v->bits.clear & v->bits.set)) {
      return false;
    }
  }
  unify_numbers(regs);
  record_nz(regs);
  return record_conditions(&regs->conditions, 0);
}

static void execute_call(Registers *regs, const Call *call)
{
  int keeps = call ? call->keeps : 0;
  if (!keeps) {
    *regs = initial_registers;
    return;
  }

  keep_ccr(regs, keeps);
  new_values(regs, ~keeps);
  for (int i = 0; i < MAX_VALUES; i++) {
    regs->values[i].nlocations = 0;
  }
  invalidate_sp(regs);
  regs->cmp = NULL;
  regs->cmp_flags = 0;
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
      reached = record_conditions(&regs.conditions, 0);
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
      if (!conditional || record_branch(&target, line->op)) {
        changed |= merge_registers(line->target, &target);
      }
    }
    if (conditional) {
      reached = record_branch(&regs, invert_branch(line->op));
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
  int unknown = options.mode == MODE_LINT ? 0 : ALL;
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
    return a.memory.size == b.memory.size && same_address(a.memory.addr, b.memory.addr);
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
    if (store.size == saved.memory.size && same_address(store.addr, saved.memory.addr)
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
  set_target(line, target);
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
  Opcode p = to_short_branch(first->op);
  Opcode q = to_short_branch(second->op);
  Opcode op;
  if (first->target == second->target) {
    op = or_branch_conditions(p, q);
    if (op == INVALID_OPCODE) {
      return false;
    }
  } else if (first->target == second->next) {
    // !p && q == !(p || !q)
    op = invert_branch(or_branch_conditions(p, invert_branch(q)));
    if (op == INVALID_OPCODE) {
      return false;
    }
    if (op == OP_NONE) {
      remove_instruction(prog, first);
      remove_instruction(prog, second);
      return true;
    }
  } else {
    if (q == OP_BRA) {
      return false;
    }
    op = or_branch_conditions(p, q);
    if (op == p) {
      remove_instruction(prog, second);
      return true;
    }
    // JMP may be one byte longer than Jxx.
    if (op != OP_BRA || (long_form && !is_branch_in_range(second))) {
      return false;
    }
    second->op = OP_BRA;
    return true;
  }

  if (long_form) {
    op = to_long_branch(op);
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
  if (resolve_jump_chains(prog)) {
    remove_branches_to_next(prog);
    changed = true;
  }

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

    Opcode op = simplify_branch(line->op, known_conditions(&line->before.conditions));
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
      Address addr = store.addr;
      addr.expr.value += i;
      if (!may_overlap((MemoryRange){addr, 1}, range, regs)) continue;
      if (!store_only) return false;
      Address a = resolve_address(addr, regs);
      Address b = resolve_address(range.addr, regs);
      if (same_base(a, b) && (uint16_t)(a.expr.value - b.expr.value) < range.size) {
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

  Address addr;
  return line->mode == INHERENT
      || line->mode == IMMEDIATE
      || parse_location(line, &addr);
}

// Replacements must produce equal results for common writes.
static int replacement_changes(const Line *line, Opcode op)
{
  const Instruction *from = &instructions[line->op];
  const Instruction *to = &instructions[op];
  const Conditions *cc = &line->before.conditions;

  int changes = from->write_mask & ~to->write_mask & line->changes;
  changes |= to->write_mask & ~from->write_mask
           & ~((to->clear & cc->clear) | (to->set & cc->set));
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
      Address addr;
      if (!parse_address(p, &addr)) {
        return NULL;
      }
      int offset = addr.expr.value + delta;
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
      Address addr;
      if (!parse_address(p, &addr)) {
        abort();
      }
      char buf[16];
      snprintf(buf, sizeof(buf), "%d,x", addr.expr.value + delta);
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
  Address from = resolve_address(src.addr, regs);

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
        && same_address(resolve_address(range.addr, regs), from)) {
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
static Opcode shorter_load(const Line *line, const Value *src)
{
  bool to_a = line->op == OP_LDAA;
  int new_value = number_of(src->bits);
  if (new_value == 0) {
    Opcode op = to_a ? OP_CLRA : OP_CLRB;
    if (!(replacement_changes(line, op) & line->live)) {
      return op;
    }
  }

  if (src->regs & (to_a ? B : A)) {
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
    Value src;
    switch (line->op) {
    case OP_LDAA:
    case OP_LDAB:
      src = byte_value(&line->before, line);
      op = shorter_load(line, &src);
      break;
    case OP_ADDA:
    case OP_ADDB:
    case OP_SUBA:
    case OP_SUBB:
    case OP_EORA:
    case OP_EORB:
      src = byte_value(&line->before, line);
      op = shorter_alu(line, number_of(src.bits));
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
    bool changed = simplify_branches(prog);
    changed |= remove_unused_labels(prog);
    if (changed) {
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

    if (options.move_tsx) {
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
      for (int j = list[i]->nlocations - 1; j >= 0; j--) {
        Address loc = list[i]->locations[j];
        if (loc.indexed) {
          printf("|%s=[%u,x]", name, (unsigned)loc.expr.value);
        } else {
          printf("|%s=[%.*s", name, (int)loc.expr.len, loc.expr.symbol);
          if (loc.expr.value) {
            printf("%+d", (int16_t)loc.expr.value);
          }
          putchar(']');
        }
      }
    }
    if (value_of(regs, A) == value_of(regs, B)) {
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

static void parse_options(int argc, char **argv)
{
  static const struct option long_options[] = {
    {"dump-registers", no_argument, NULL, 'R'},
    {"lint", no_argument, NULL, 'l'},
    {"dump", no_argument, NULL, 'd'},
    {NULL, 0, NULL, 0}
  };

  bool conflict = false;
  int c;
  while ((c = getopt_long(argc, argv, "f:", long_options, NULL)) != -1) {
    Mode mode;
    switch (c) {
    case 'l':
      mode = MODE_LINT;
      break;
    case 'R':
      mode = MODE_DUMP_REGISTERS;
      break;
    case 'd':
      mode = MODE_DUMP;
      break;
    case 'f': {
      const char *name = optarg;
      const char *value = "on";
      if (!strncmp(name, "no-", 3)) {
        name += 3;
        value = "off";
      }
      if (!set_option(&command_options, name, value)) {
        usage();
      }
      continue;
    }
    default:
      usage();
    }
    if (options.mode != MODE_OPTIMIZE && options.mode != mode) {
      conflict = true;
    }
    options.mode = mode;
  }
  if (conflict) {
    usage();
  }
}

int main(int argc, char **argv)
{
  parse_options(argc, argv);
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
    if (!rules || options.mode == MODE_LINT) {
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
  if (command_options.move_tsx != -1) {
    options.move_tsx = command_options.move_tsx;
  }
  resolve_labels(prog.head);

  switch (options.mode) {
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
