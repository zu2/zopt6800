#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <ctype.h>
#include <getopt.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include "instruction.h"

#define MAX_FLAG_LIVENESS_LIMIT 128

static int flag_liveness_limit = MAX_FLAG_LIVENESS_LIMIT;

typedef struct Line Line;

struct Line {
  Line *prev;
  Line *next;
  int lineno;
  bool unsupported;
  bool exported;
  bool referenced;
  int branches;
  bool locked;
  Line *target;
  Line *representative;
  Line *jump_target;
  Line *destination;
  bool visited;
  Opcode op;
  AddrMode mode;
  const char *text;  // Original input line
  char *label;
  const char *opcode;
  char *operand;
  char *comment;
};

typedef struct {
  Line *head;
  Line *tail;
} Program;

static char *read_input(void)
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

  while ((n = fread(block, 1, sizeof(block), stdin)) > 0) {
    if (fwrite(block, 1, n, out) != n) {
      perror("open_memstream");
      exit(1);
    }
  }
  if (ferror(stdin)) {
    perror("stdin");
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

static Line *new_line(char *text, int lineno)
{
  Line *line = calloc(1, sizeof(Line));

  line->lineno = lineno;
  line->text = text;
  line->label = "";
  line->opcode = "";
  line->operand = "";
  line->comment = "";
  return line;
}

static Line *parse_line(char *text, int lineno)
{
  Line *first = new_line(text, lineno);
  Line *line = first;
  char *p = skip_space(text);

  while (*p && *p != ';') {
    if (line->op == OP_LABEL) {
      line->next = new_line(text, lineno);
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

    Opcode op = lookup(word);
    if (op == OP_EQU) {
      fprintf(stderr, "line %d: missing symbol before %s\n", lineno, word);
      exit(1);
    }

    // name equ value
    if (op == OP_NONE) {
      size_t len = strcspn(p, " \t;");
      char *equ = strndup(p, len);
      if (lookup(equ) != OP_EQU) {
        fprintf(stderr, "line %d: unknown instruction: %s\n", lineno, word);
        exit(1);
      }
      line->label = word;
      word = equ;
      op = OP_EQU;
      p = skip_space(p + len);
    }

    line->opcode = word;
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

static Program read_lines(char *p)
{
  Line *head = NULL;
  Line *tail = NULL;
  int lineno = 1;

  while (*p) {
    char *text = p;

    p += strcspn(p, "\r\n");
    if (*p == '\r') {
      *p++ = '\0';
    }
    if (*p == '\n') {
      *p++ = '\0';
    }

    Line *line = parse_line(text, lineno++);
    if (tail) {
      tail->next = line;
    } else {
      head = line;
    }
    line->prev = tail;
    tail = line;
    while (tail->next) {
      tail = tail->next;
    }
  }
  return (Program){head, tail};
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

static int compare_labels(const void *a, const void *b)
{
  Line *const *left = a;
  Line *const *right = b;

  return strcmp((*left)->label, (*right)->label);
}

static int compare_name(const void *name, const void *entry)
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
    line->target->branches--;
  }
  line->target = target;
  if (target) {
    target->branches++;
  }
}

static void resolve_reference(Line *line, Line *label)
{
  Flow flow = instructions[line->op].flow;

  if (line->op == OP_EXPORT) {
    label->exported = true;
  } else if (flow == BXX || flow == JXX || flow == JUMP) {
    set_target(line, label);
  } else {
    label->referenced = true;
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
    Line **found = bsearch(p, labels, count, sizeof(*labels), compare_name);
    *end = saved;
    if (found) {
      if (p == line->operand && !*end && !line->unsupported) {
        resolve_reference(line, *found);
      } else {
        (*found)->referenced = true;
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

static void dump_registers(int mask)
{
  const char *names = "ABSXHNZVCI";
  const int bits[] = {A, B, S, X, H, N, Z, V, C, I};

  for (int i = 0; names[i]; i++) {
    if (mask & bits[i]) {
      putchar(names[i]);
    }
  }
}

static int registers_read(const Line *line)
{
  return instructions[line->op].read | (line->mode == INDEXED ? X : 0);
}

static void dump(Line *line)
{
  static const char *modes[] = {"inh", "imm", "dir", "idx", "ext", "rel"};
  static const char *flows[] = {"normal", "bxx", "jxx", "jump", "call", "return", "interrupt"};

  for (; line; line = line->next) {
    printf("%d|%s|%s|%s|%s", line->lineno, line->label,
           line->opcode, line->operand, line->comment);

    const Instruction *ins = &instructions[line->op];
    if (ins->flow == DIRECTIVE) {
      printf("|%s", ins->name);
    } else if (line->op != OP_NONE && line->op != OP_LABEL && !line->unsupported) {
      AddrMode mode = line->mode;
      printf("|%s|%s|%d|%d", ins->name, modes[mode], ins->size[mode], ins->cycles[mode]);
      if (ins->flow == JXX) {
        printf("/%d", ins->cycles[mode] + instructions[OP_JMP].cycles[EXTENDED]);
      }
      putchar('|');
      dump_registers(registers_read(line));
      putchar('|');
      dump_registers(ins->write);
      printf("|%s", flows[ins->flow]);
      if (ins->inverse) {
        printf("|%s", instructions[ins->inverse].name);
      }
    }
    if (line->exported) {
      printf("|exported");
    }
    if (line->target) {
      printf("|target=%d:%s", line->target->lineno, line->target->label);
    }
    if (line->branches) {
      printf("|branches=%d", line->branches);
    }
    if (line->referenced) {
      printf("|referenced");
    }
    if (line->locked) {
      printf("|locked");
    }
    putchar('\n');
  }
}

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
    line->opcode = "";
    line->operand = "";
    line->op = OP_NONE;
    line->mode = INHERENT;
    return;
  }

  unlink_line(prog, line);
}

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

static Line *follow_jumps(Line *label)
{
  Line *p = label;
  while (p->jump_target && !p->visited) {
    p->visited = true;
    p = p->jump_target;
  }

  // A visited label without a destination leads to a cycle.
  Line *dest = p->visited ? p->destination : p;
  if (!dest) {
    return NULL;
  }
  while (label->jump_target && !label->destination) {
    label->destination = dest;
    label = label->jump_target;
  }
  return dest;
}

static void redirect_jump(Line *line, Line *target)
{
  line->operand = target->label;
  set_target(line, target);
}

static bool shorten_jumps(Program *prog)
{
  Line *target = NULL;
  for (Line *line = prog->tail; line; line = line->prev) {
    if (line->locked || line->unsupported) {
      target = NULL;
    } else if (line->op == OP_LABEL) {
      line->jump_target = target;
      line->visited = false;
      line->destination = NULL;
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

static bool remove_cpx_zero(Program *prog, Line *line)
{
  // On the MC6800, LDX and STX set N, Z and V just like CPX #0.
  if (line->op != OP_LDX && line->op != OP_STX) {
    return false;
  }

  Line *p = line->next;
  if (!p || p->locked || p->unsupported) {
    return false;
  }
  if (p->op != OP_CPX || strcmp(p->operand, "#0")) {
    return false;
  }
  if (!strncmp(p->comment, ";@", 2)) {
    return false;
  }

  remove_instruction(prog, p);
  return true;
}

static bool invert_branch(Program *prog, Line *line)
{
  const Instruction *ins = &instructions[line->op];
  if (ins->flow != JXX || !line->target) {
    return false;
  }

  Line *jump = line->next;
  if (!jump || jump->locked || jump->unsupported) {
    return false;
  }
  if (jump->op != OP_JMP || !jump->target) {
    return false;
  }
  if (jump->next != line->target || !strncmp(jump->comment, ";@", 2)) {
    return false;
  }

  line->op = ins->inverse;
  line->opcode = instructions[line->op].name;
  redirect_jump(line, jump->target);
  assert(line->mode == address_mode(line->op, line->operand));
  remove_instruction(prog, jump);
  return true;
}

static bool remove_unreachable(Program *prog, Line *line)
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

// Both paths share the limit, but each has its own set of flags.
static bool flags_dead(Line *line, int flags, int *remaining)
{
  while (line && *remaining > 0) {
    (*remaining)--;
    if (line->locked || line->unsupported || (registers_read(line) & flags)) {
      return false;
    }

    switch (instructions[line->op].flow) {
    case NORMAL:
      flags &= ~instructions[line->op].write;
      if (!flags) {
        return true;
      }
      break;
    case JUMP:
      line = line->target;
      continue;
    case BXX:
    case JXX:
      if (!flags_dead(line->target, flags, remaining)) {
        return false;
      }
      break;
    default:
      return false;
    }
    line = line->next;
  }
  return false;
}

static bool remove_tst(Program *prog, Line *line)
{
  Line *p = line->next;
  if (!p || p->locked || p->unsupported) {
    return false;
  }

  // These instructions set N, Z and V like TST, but leave C unchanged.
  Opcode op = line->op;
  if (p->op == OP_TSTA) {
    if (op != OP_LDAA && op != OP_STAA && op != OP_ANDA
        && op != OP_ORAA && op != OP_EORA) {
      return false;
    }
  } else if (p->op == OP_TSTB) {
    if (op != OP_LDAB && op != OP_STAB && op != OP_ANDB
        && op != OP_ORAB && op != OP_EORB) {
      return false;
    }
  } else {
    return false;
  }

  int remaining = flag_liveness_limit;
  if (!strncmp(p->comment, ";@", 2) || !flags_dead(p->next, C, &remaining)) {
    return false;
  }
  remove_instruction(prog, p);
  return true;
}

static bool peephole(Program *prog)
{
  bool changed = false;
  Line *line = prog->head;
  while (line) {
    if (!line->locked && !line->unsupported) {
      if (remove_cpx_zero(prog, line) || invert_branch(prog, line)
          || remove_unreachable(prog, line)
          || (flag_liveness_limit && remove_tst(prog, line))) {
        changed = true;
        continue;
      }
    }
    line = line->next;
  }
  return changed;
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
      printf("%s\t%s", line->label, line->opcode);
      break;
    default:
      printf("\t%s", line->opcode);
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
  fprintf(stderr, "usage: zopt6800 [--dump] [--flag-liveness-limit 0..%d]\n",
          MAX_FLAG_LIVENESS_LIMIT);
  exit(2);
}

int main(int argc, char **argv)
{
  static const struct option options[] = {
    {"dump", no_argument, NULL, 'd'},
    {"flag-liveness-limit", required_argument, NULL, 'f'},
    {NULL, 0, NULL, 0}
  };

  bool show = false;
  int c;
  while ((c = getopt_long(argc, argv, "", options, NULL)) != -1) {
    switch (c) {
    case 'd':
      show = true;
      break;
    case 'f': {
      char *end;
      long limit = strtol(optarg, &end, 10);
      if (!isdigit((unsigned char)*optarg) || *end || limit > MAX_FLAG_LIVENESS_LIMIT) {
        usage();
      }
      flag_liveness_limit = limit;
      break;
    }
    default:
      usage();
    }
  }
  if (optind != argc) {
    usage();
  }

  char *input = read_input();
  Program prog = read_lines(input);

  mark_locked_lines(prog.head);
  resolve_labels(prog.head);
  if (show) {
    dump(prog.head);
  } else {
    do {
      remove_branches_to_next(&prog);
      if (shorten_jumps(&prog)) {
        remove_branches_to_next(&prog);
      }
    } while (peephole(&prog));
    output(prog.head);
  }

  fflush(stdout);
  if (ferror(stdout)) {
    return 1;
  }
  return 0;
}
