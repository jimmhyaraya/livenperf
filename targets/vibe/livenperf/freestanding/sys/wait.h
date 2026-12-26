#pragma once
#include <unistd.h>
int waitpid(pid_t p, int *s, int o);
#define WIFEXITED(s) 1
#define WEXITSTATUS(s) 0
#define WIFSIGNALED(s) 0
#define WTERMSIG(s) 0
