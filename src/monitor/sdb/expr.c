/***************************************************************************************
* Copyright (c) 2014-2024 Zihao Yu, Nanjing University
*
* NEMU is licensed under Mulan PSL v2.
* You can use this software according to the terms and conditions of the Mulan PSL v2.
* You may obtain a copy of Mulan PSL v2 at:
*          http://license.coscl.org.cn/MulanPSL2
*
* THIS SOFTWARE IS PROVIDED ON AN "AS IS" BASIS, WITHOUT WARRANTIES OF ANY KIND,
* EITHER EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO NON-INFRINGEMENT,
* MERCHANTABILITY OR FIT FOR A PARTICULAR PURPOSE.
*
* See the Mulan PSL v2 for more details.
***************************************************************************************/

#include <isa.h>
#include <memory/paddr.h>

/* We use the POSIX regex functions to process regular expressions.
 * Type 'man regex' for more information about POSIX regex functions.
 */
#include <regex.h>

enum {
  TK_NOTYPE = 256, TK_EQ, TK_NUM, TK_REG, TK_HEX,
  TK_NEQ, TK_AND, TK_OR, TK_NOT, TK_DEREF, TK_NEG,
};

static struct rule {
  const char *regex;
  int token_type;
} rules[] = {
  {" +", TK_NOTYPE},
  {"\\+", '+'},
  {"-", '-'},
  {"\\*", '*'},
  {"/", '/'},
  {"==", TK_EQ},
  {"!=", TK_NEQ},
  {"&&", TK_AND},
  {"\\|\\|", TK_OR},
  {"!", TK_NOT},
  {"\\$[a-zA-Z0-9]+", TK_REG},
  {"0x[0-9a-fA-F]+", TK_HEX},
  {"[0-9]+", TK_NUM},
  {"\\(", '('},
  {"\\)", ')'},
};

#define NR_REGEX ARRLEN(rules)

static regex_t re[NR_REGEX] = {};

void init_regex() {
  int i;
  char error_msg[128];
  int ret;

  for (i = 0; i < NR_REGEX; i ++) {
    ret = regcomp(&re[i], rules[i].regex, REG_EXTENDED);
    if (ret != 0) {
      regerror(ret, &re[i], error_msg, 128);
      panic("regex compilation failed: %s\n%s", error_msg, rules[i].regex);
    }
  }
}

typedef struct token {
  int type;
  char str[32];
} Token;

static Token tokens[32] __attribute__((used)) = {};
static int nr_token __attribute__((used))  = 0;

static bool is_binary_operator(int type) {
  switch (type) {
    case '+':
    case '-':
    case '*':
    case '/':
    case TK_EQ:
    case TK_NEQ:
    case TK_AND:
    case TK_OR:
      return true;
    default:
      return false;
  }
}

static int precedence(int type) {
  switch (type) {
    case TK_OR: return 1;
    case TK_AND: return 2;
    case TK_EQ:
    case TK_NEQ: return 3;
    case '+':
    case '-': return 4;
    case '*':
    case '/': return 5;
    default: return 0;
  }
}

static bool make_token(char *e) {
  int position = 0;
  int i;
  regmatch_t pmatch;

  nr_token = 0;

  while (e[position] != '\0') {
    for (i = 0; i < NR_REGEX; i ++) {
      if (regexec(&re[i], e + position, 1, &pmatch, 0) == 0 && pmatch.rm_so == 0) {
        char *substr_start = e + position;
        int substr_len = pmatch.rm_eo;

        Log("match rules[%d] = \"%s\" at position %d with len %d: %.*s",
            i, rules[i].regex, position, substr_len, substr_len, substr_start);

        position += substr_len;
        if (rules[i].token_type != TK_NOTYPE && nr_token >= ARRLEN(tokens)) {
          printf("too many tokens in expression\n");
          return false;
        }

        switch (rules[i].token_type) {
          case TK_NOTYPE:
            break;
          case TK_REG:
            if (substr_len - 1 >= (int)sizeof(tokens[nr_token].str)) {
              printf("register token is too long\n");
              return false;
            }
            tokens[nr_token].type = rules[i].token_type;
            strncpy(tokens[nr_token].str, substr_start + 1, substr_len - 1);
            tokens[nr_token].str[substr_len - 1] = '\0';
            nr_token++;
            break;
          default:
            if (substr_len >= (int)sizeof(tokens[nr_token].str)) {
              printf("token is too long\n");
              return false;
            }
            tokens[nr_token].type = rules[i].token_type;
            strncpy(tokens[nr_token].str, substr_start, substr_len);
            tokens[nr_token].str[substr_len] = '\0';
            nr_token++;
            break;
        }

        break;
      }
    }

    if (i == NR_REGEX) {
      printf("no match at position %d\n%s\n%*.s^\n", position, e, position, "");
      return false;
    }
  }

  return true;
}

static bool check_parentheses(int p, int q) {
  if (tokens[p].type != '(' || tokens[q].type != ')') {
    return false;
  }

  int level = 0;
  for (int i = p; i <= q; i++) {
    if (tokens[i].type == '(') level++;
    if (tokens[i].type == ')') level--;
    if (level == 0 && i < q) {
      return false;
    }
    if (level < 0) {
      return false;
    }
  }

  return level == 0;
}

static int find_main_operator(int p, int q) {
  int level = 0;
  int op = -1;
  int best_precedence = 0x7fffffff;

  for (int i = p; i <= q; i++) {
    if (tokens[i].type == '(') {
      level++;
      continue;
    }
    if (tokens[i].type == ')') {
      level--;
      continue;
    }

    if (level != 0 || !is_binary_operator(tokens[i].type)) {
      continue;
    }

    int current = precedence(tokens[i].type);
    if (current <= best_precedence) {
      best_precedence = current;
      op = i;
    }
  }

  return op;
}

static word_t eval(int p, int q, bool *success) {
  if (p > q) {
    *success = false;
    return 0;
  }

  if (p == q) {
    switch (tokens[p].type) {
      case TK_NUM:
      case TK_HEX:
        *success = true;
        return (word_t)strtoull(tokens[p].str, NULL, 0);
      case TK_REG:
        return isa_reg_str2val(tokens[p].str, success);
      default:
        *success = false;
        return 0;
    }
  }

  if (check_parentheses(p, q)) {
    return eval(p + 1, q - 1, success);
  }

  int op = find_main_operator(p, q);
  if (op < 0) {
    if (tokens[p].type == TK_NEG) {
      word_t value = eval(p + 1, q, success);
      return *success ? (word_t)(-(sword_t)value) : 0;
    }
    if (tokens[p].type == TK_NOT) {
      word_t value = eval(p + 1, q, success);
      return *success ? !value : 0;
    }
    if (tokens[p].type == TK_DEREF) {
      word_t addr = eval(p + 1, q, success);
      return *success ? paddr_read((paddr_t)addr, 4) : 0;
    }

    *success = false;
    return 0;
  }

  word_t lhs = eval(p, op - 1, success);
  if (!*success) {
    return 0;
  }
  word_t rhs = eval(op + 1, q, success);
  if (!*success) {
    return 0;
  }

  switch (tokens[op].type) {
    case '+': return lhs + rhs;
    case '-': return lhs - rhs;
    case '*': return lhs * rhs;
    case '/':
      if (rhs == 0) {
        *success = false;
        return 0;
      }
      return lhs / rhs;
    case TK_EQ: return lhs == rhs;
    case TK_NEQ: return lhs != rhs;
    case TK_AND: return lhs && rhs;
    case TK_OR: return lhs || rhs;
    default:
      *success = false;
      return 0;
  }
}

word_t expr(char *e, bool *success) {
  if (!make_token(e)) {
    *success = false;
    return 0;
  }

  for (int i = 0; i < nr_token; i++) {
    if (tokens[i].type == '*') {
      if (i == 0 || tokens[i - 1].type == '(' || is_binary_operator(tokens[i - 1].type) ||
          tokens[i - 1].type == TK_NOT || tokens[i - 1].type == TK_DEREF || tokens[i - 1].type == TK_NEG) {
        tokens[i].type = TK_DEREF;
      }
    } else if (tokens[i].type == '-') {
      if (i == 0 || tokens[i - 1].type == '(' || is_binary_operator(tokens[i - 1].type) ||
          tokens[i - 1].type == TK_NOT || tokens[i - 1].type == TK_DEREF || tokens[i - 1].type == TK_NEG) {
        tokens[i].type = TK_NEG;
      }
    }
  }

  return eval(0, nr_token - 1, success);
}
