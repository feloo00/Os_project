#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>

#define LSH_TOK_BUFSIZE 64
#define LSH_TOK_DELIM " \t\r\n\a"
#define MAX_HISTORY 100
#define SHELL_NAME "felo&rosa_Shell"

// ================= HISTORY =================
char *history[MAX_HISTORY];
int history_count = 0;

// ================= BUILTIN DECLARATIONS =================
int lsh_cd(char **args);
int lsh_help(char **args);
int lsh_exit(char **args);
int lsh_pwd(char **args);
int lsh_echo(char **args);
int lsh_history(char **args);
int lsh_env(char **args);

// ================= BUILTIN LIST =================
char *builtin_str[] = {
  "cd",
  "help",
  "exit",
  "pwd",
  "echo",
  "history",
  "env"
};

int (*builtin_func[]) (char **) = {
  &lsh_cd,
  &lsh_help,
  &lsh_exit,
  &lsh_pwd,
  &lsh_echo,
  &lsh_history,
  &lsh_env
};

int lsh_num_builtins() {
  return sizeof(builtin_str) / sizeof(char *);
}

// ================= BUILTIN FUNCTIONS =================
int lsh_cd(char **args)
{
  if (args[1] == NULL) {
    fprintf(stderr, SHELL_NAME ": cd: missing directory argument\n");
  } else {
    if (chdir(args[1]) != 0) {
      fprintf(stderr, SHELL_NAME ": cd: '%s': ", args[1]);
      perror("");
    }
  }
  return 1;
}

int lsh_help(char **args)
{
  printf(SHELL_NAME " - Available built-in commands:\n\n");
  for (int i = 0; i < lsh_num_builtins(); i++) {
    printf("  %-10s\n", builtin_str[i]);
  }
  printf("\nFor external commands, PATH is searched.\n");
  return 1;
}

int lsh_exit(char **args)
{
  printf("Goodbye from " SHELL_NAME "!\n");
  return 0;
}

int lsh_pwd(char **args)
{
  char cwd[1024];
  if (getcwd(cwd, sizeof(cwd)) != NULL) {
    printf("%s\n", cwd);
  } else {
    fprintf(stderr, SHELL_NAME ": pwd: failed to get current directory\n");
    perror("");
  }
  return 1;
}

int lsh_echo(char **args)
{
  if (args[1] == NULL) {
    printf("\n");
    return 1;
  }
  for (int i = 1; args[i] != NULL; i++) {
    if (i > 1) printf(" ");
    printf("%s", args[i]);
  }
  printf("\n");
  return 1;
}

int lsh_history(char **args)
{
  if (history_count == 0) {
    printf(SHELL_NAME ": history: no commands in history\n");
    return 1;
  }
  for (int i = 0; i < history_count; i++) {
    printf("  %3d  %s\n", i + 1, history[i]);
  }
  return 1;
}

extern char **environ;

int lsh_env(char **args)
{
  if (environ == NULL) {
    fprintf(stderr, SHELL_NAME ": env: environment is empty\n");
    return 1;
  }
  for (char **env = environ; *env != NULL; env++) {
    printf("%s\n", *env);
  }
  return 1;
}

// ================= EXECUTION =================
int lsh_launch(char **args)
{
  pid_t pid;
  int status;

  pid = fork();
  if (pid == 0) {
    if (execvp(args[0], args) == -1) {
      fprintf(stderr, SHELL_NAME ": '%s': command not found\n", args[0]);
      exit(EXIT_FAILURE);
    }
  } else if (pid < 0) {
    fprintf(stderr, SHELL_NAME ": failed to fork process\n");
    perror("");
  } else {
    do {
      waitpid(pid, &status, WUNTRACED);
    } while (!WIFEXITED(status) && !WIFSIGNALED(status));
  }

  return 1;
}

int lsh_execute(char **args)
{
  if (args[0] == NULL) {
    return 1;
  }

  for (int i = 0; i < lsh_num_builtins(); i++) {
    if (strcmp(args[0], builtin_str[i]) == 0) {
      return (*builtin_func[i])(args);
    }
  }

  return lsh_launch(args);
}

// ================= INPUT =================
char *lsh_read_line(void)
{
  char *line = NULL;
  size_t bufsize = 0;

  if (getline(&line, &bufsize, stdin) == -1) {
    free(line);
    if (feof(stdin)) {
      printf("\nGoodbye from " SHELL_NAME "!\n");
      exit(EXIT_SUCCESS);
    } else {
      fprintf(stderr, SHELL_NAME ": error reading input\n");
      exit(EXIT_FAILURE);
    }
  }

  line[strcspn(line, "\n")] = '\0';
  return line;
}

char **lsh_split_line(char *line)
{
  int bufsize = LSH_TOK_BUFSIZE, position = 0;
  char **tokens = malloc(bufsize * sizeof(char *));
  char *token;

  if (!tokens) {
    fprintf(stderr, SHELL_NAME ": memory allocation failed\n");
    exit(EXIT_FAILURE);
  }

  token = strtok(line, LSH_TOK_DELIM);
  while (token != NULL) {
    tokens[position++] = token;

    if (position >= bufsize) {
      bufsize += LSH_TOK_BUFSIZE;
      char **new_tokens = realloc(tokens, bufsize * sizeof(char *));
      if (!new_tokens) {
        fprintf(stderr, SHELL_NAME ": memory reallocation failed\n");
        free(tokens);
        exit(EXIT_FAILURE);
      }
      tokens = new_tokens;
    }

    token = strtok(NULL, LSH_TOK_DELIM);
  }

  tokens[position] = NULL;
  return tokens;
}

// ================= HISTORY HELPERS =================
void add_to_history(const char *line)
{
  if (strlen(line) == 0) return;

  if (history_count < MAX_HISTORY) {
    history[history_count] = strdup(line);
    if (!history[history_count]) {
      fprintf(stderr, SHELL_NAME ": failed to save command to history\n");
      return;
    }
    history_count++;
  } else {
    free(history[0]);
    memmove(history, history + 1, (MAX_HISTORY - 1) * sizeof(char *));
    history[MAX_HISTORY - 1] = strdup(line);
    if (!history[MAX_HISTORY - 1]) {
      fprintf(stderr, SHELL_NAME ": failed to save command to history\n");
    }
  }
}

void free_history(void)
{
  for (int i = 0; i < history_count; i++) {
    free(history[i]);
    history[i] = NULL;
  }
  history_count = 0;
}

// ================= LOOP =================
void lsh_loop(void)
{
  char *line;
  char **args;
  int status;

  do {
    printf(SHELL_NAME "> ");
    fflush(stdout);

    line = lsh_read_line();
    add_to_history(line);

    args = lsh_split_line(line);
    status = lsh_execute(args);

    free(line);
    free(args);
  } while (status);
}

// ================= MAIN =================
int main(int argc, char **argv)
{
  lsh_loop();
  free_history();
  return EXIT_SUCCESS;
}