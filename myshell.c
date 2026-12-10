#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#include "parser.h"

#define MAX_LINE 1024
#define PATH_MAX_LEN 4096
#define MAX_JOBS 64
#define MAX_CMD_LEN 256
#define _POSIX_C_SOURCE 200809L

typedef struct {
    int active;
    int id;
    pid_t pgid;
    int stopped;
    char cmd[MAX_CMD_LEN];
} job_t;

static job_t jobs[MAX_JOBS];
static volatile sig_atomic_t sigint_flag = 0;
static volatile sig_atomic_t sigtstp_flag = 0;

static void on_sigint(int sig)
{
    (void)sig;
    sigint_flag = 1;
}

static void on_sigtstp(int sig)
{
    (void)sig;
    sigtstp_flag = 1;
}

static void setup_signals(void)
{
    struct sigaction sa;

    memset(&sa, 0, sizeof(sa));
    sigemptyset(&sa.sa_mask);

    sa.sa_handler = on_sigint;
    sigaction(SIGINT, &sa, NULL);

    sa.sa_handler = on_sigtstp;
    sigaction(SIGTSTP, &sa, NULL);

    sa.sa_handler = SIG_IGN;
    sigaction(SIGTTOU, &sa, NULL);
    sigaction(SIGTTIN, &sa, NULL);
}

static void add_job(pid_t pgid, int stopped, const char *cmd)
{
    int i;
    int next_id;

    next_id = 1;
    for (i = 0; i < MAX_JOBS; i++) {
        if (jobs[i].active && jobs[i].id >= next_id) {
            next_id = jobs[i].id + 1;
        }
    }

    for (i = 0; i < MAX_JOBS; i++) {
        if (!jobs[i].active) {
            jobs[i].active = 1;
            jobs[i].id = next_id;
            jobs[i].pgid = pgid;
            jobs[i].stopped = stopped;
            jobs[i].cmd[0] = '\0';
            if (cmd != NULL) {
                strncpy(jobs[i].cmd, cmd, MAX_CMD_LEN - 1);
                jobs[i].cmd[MAX_CMD_LEN - 1] = '\0';
            }
            return;
        }
    }
}

static void refresh_jobs(void)
{
    int i;
    int status;
    pid_t r;

    for (i = 0; i < MAX_JOBS; i++) {
        if (!jobs[i].active) {
            continue;
        }
        r = waitpid(-jobs[i].pgid, &status, WNOHANG | WUNTRACED);
        if (r > 0 && WIFSTOPPED(status)) {
            jobs[i].stopped = 1;
        } else if (waitpid(-jobs[i].pgid, &status, WNOHANG) < 0 && errno == ECHILD) {
            jobs[i].active = 0;
        }
    }
}

static void builtin_jobs(void)
{
    int i;
    int last_id;

    refresh_jobs();
    last_id = -1;
    for (i = 0; i < MAX_JOBS; i++) {
        if (jobs[i].active) {
            last_id = jobs[i].id;
        }
    }

    for (i = 0; i < MAX_JOBS; i++) {
        if (jobs[i].active) {
            printf("[%d]%c %-9s %s\n",
                   jobs[i].id,
                   (jobs[i].id == last_id) ? '+' : '-',
                   jobs[i].stopped ? "Stopped" : "Running",
                   jobs[i].cmd);
        }
    }
}

static void builtin_bg(tcommand *cmd)
{
    int i;
    int target;
    char *end;
    long val;

    refresh_jobs();
    target = -1;

    if (cmd->argc == 1) {
        for (i = 0; i < MAX_JOBS; i++) {
            if (jobs[i].active && jobs[i].stopped) {
                target = i;
            }
        }
    } else if (cmd->argc == 2) {
        errno = 0;
        end = NULL;
        val = strtol(cmd->argv[1], &end, 10);
        if (errno != 0 || end == cmd->argv[1] || *end != '\0' || val <= 0) {
            fprintf(stderr, "bg: identificador no valido\n");
            return;
        }
        for (i = 0; i < MAX_JOBS; i++) {
            if (jobs[i].active && jobs[i].id == (int)val && jobs[i].stopped) {
                target = i;
                break;
            }
        }
    } else {
        fprintf(stderr, "bg: demasiados argumentos\n");
        return;
    }

    if (target >= 0) {
        jobs[target].stopped = 0;
        printf("[%d] %s &\n", jobs[target].id, jobs[target].cmd);
        kill(-jobs[target].pgid, SIGCONT);
    }
}

static void builtin_cd(tcommand *cmd)
{
    const char *dir;
    char cwd[PATH_MAX_LEN];

    if (cmd->argc == 1) {
        dir = getenv("HOME");
        if (dir == NULL || dir[0] == '\0') {
            fprintf(stderr, "cd: HOME no definida\n");
            return;
        }
    } else if (cmd->argc == 2) {
        dir = cmd->argv[1];
    } else {
        fprintf(stderr, "cd: demasiados argumentos\n");
        return;
    }

    if (chdir(dir) != 0) {
        fprintf(stderr, "cd: %s: %s\n", dir, strerror(errno));
        return;
    }

    if (getcwd(cwd, sizeof(cwd)) != NULL) {
        printf("%s\n", cwd);
    }
}

static void builtin_umask(tcommand *cmd)
{
    mode_t cur;
    char *end;
    long val;

    if (cmd->argc == 1) {
        cur = umask(0);
        umask(cur);
        printf("%04o\n", (unsigned int)cur);
    } else if (cmd->argc == 2) {
        errno = 0;
        end = NULL;
        val = strtol(cmd->argv[1], &end, 8);
        if (errno != 0 || end == cmd->argv[1] || *end != '\0' || val < 0) {
            fprintf(stderr, "umask: valor octal no valido\n");
            return;
        }
        umask((mode_t)val);
    } else {
        fprintf(stderr, "umask: demasiados argumentos\n");
    }
}

static int apply_redirects(const tline *line, int idx)
{
    int fd;

    if (idx == 0 && line->redirect_input != NULL) {
        fd = open(line->redirect_input, O_RDONLY);
        if (fd < 0) {
            fprintf(stderr, "%s: Error. %s\n", line->redirect_input, strerror(errno));
            return -1;
        }
        dup2(fd, STDIN_FILENO);
        close(fd);
    }

    if (idx == line->ncommands - 1) {
        if (line->redirect_output != NULL) {
            fd = open(line->redirect_output, O_WRONLY | O_CREAT | O_TRUNC, 0666);
            if (fd < 0) {
                fprintf(stderr, "%s: Error. %s\n", line->redirect_output, strerror(errno));
                return -1;
            }
            dup2(fd, STDOUT_FILENO);
            close(fd);
        }
        if (line->redirect_error != NULL) {
            fd = open(line->redirect_error, O_WRONLY | O_CREAT | O_TRUNC, 0666);
            if (fd < 0) {
                fprintf(stderr, "%s: Error. %s\n", line->redirect_error, strerror(errno));
                return -1;
            }
            dup2(fd, STDERR_FILENO);
            close(fd);
        }
    }

    return 0;
}

static void run_external(const tline *line, const char *raw_cmd)
{
    int n;
    int i;
    int j;
    int (*p)[2];
    pid_t *pids;
    pid_t pgid;
    int alive;
    int status;
    int stopped;

    n = line->ncommands;
    for (i = 0; i < n; i++) {
        if (line->commands[i].filename == NULL) {
            fprintf(stderr, "%s: No se encuentra el mandato\n", line->commands[i].argv[0]);
            return;
        }
    }

    p = NULL;
    if (n > 1) {
        p = (int (*)[2])malloc((size_t)(n - 1) * sizeof(int[2]));
        if (p == NULL) {
            return;
        }
        for (i = 0; i < n - 1; i++) {
            if (pipe(p[i]) < 0) {
                perror("pipe");
                free(p);
                return;
            }
        }
    }

    pids = (pid_t *)malloc((size_t)n * sizeof(pid_t));
    if (pids == NULL) {
        free(p);
        return;
    }

    pgid = 0;
    for (i = 0; i < n; i++) {
        pids[i] = fork();
        if (pids[i] < 0) {
            perror("fork");
            break;
        }
        if (pids[i] == 0) {
            if (pgid == 0) {
                pgid = getpid();
            }
            setpgid(0, pgid);

            if (line->background) {
                signal(SIGINT, SIG_IGN);
                signal(SIGTSTP, SIG_IGN);
            } else {
                signal(SIGINT, SIG_DFL);
                signal(SIGTSTP, SIG_DFL);
            }

            if (n > 1) {
                if (i > 0) {
                    dup2(p[i - 1][0], STDIN_FILENO);
                }
                if (i < n - 1) {
                    dup2(p[i][1], STDOUT_FILENO);
                }
                for (j = 0; j < n - 1; j++) {
                    close(p[j][0]);
                    close(p[j][1]);
                }
            }

            if (apply_redirects(line, i) < 0) {
                _exit(1);
            }

            execv(line->commands[i].filename, line->commands[i].argv);
            _exit(1);
        }

        if (i == 0) {
            pgid = pids[i];
        }
        setpgid(pids[i], pgid);
    }

    if (p != NULL) {
        for (i = 0; i < n - 1; i++) {
            close(p[i][0]);
            close(p[i][1]);
        }
        free(p);
    }

    if (pgid > 0) {
        if (line->background) {
            printf("[%d]\n", (int)pgid);
            add_job(pgid, 0, raw_cmd);
        } else {
            alive = n;
            stopped = 0;
            while (alive > 0 && !stopped) {
                if (sigtstp_flag) {
                    sigtstp_flag = 0;
                    kill(-pgid, SIGTSTP);
                }
                if (waitpid(-pgid, &status, WUNTRACED) < 0) {
                    if (errno == EINTR) {
                        continue;
                    }
                    break;
                }
                if (WIFSTOPPED(status)) {
                    stopped = 1;
                } else if (WIFEXITED(status) || WIFSIGNALED(status)) {
                    alive--;
                }
            }
            sigint_flag = 0;
            sigtstp_flag = 0;
            if (stopped) {
                printf("\n");
                add_job(pgid, 1, raw_cmd);
            }
        }
    }

    free(pids);
}

int main(void)
{
    char buf[MAX_LINE];
    char clean_cmd[MAX_CMD_LEN];
    size_t len;
    tline *line;
    const char *name;

    memset(jobs, 0, sizeof(jobs));
    setup_signals();

    while (1) {
        refresh_jobs();

        if (sigint_flag) {
            sigint_flag = 0;
            printf("\n");
            continue;
        }
        if (sigtstp_flag) {
            sigtstp_flag = 0;
            continue;
        }

        printf("msh> ");
        fflush(stdout);

        if (fgets(buf, sizeof(buf), stdin) == NULL) {
            if (sigint_flag || sigtstp_flag) {
                sigint_flag = 0;
                sigtstp_flag = 0;
                clearerr(stdin);
                printf("\n");
                continue;
            }
            printf("\n");
            break;
        }

        len = strlen(buf);
        if (len > 0 && buf[len - 1] == '\n') {
            buf[len - 1] = '\0';
        }
        if (buf[0] == '\0') {
            continue;
        }

        strncpy(clean_cmd, buf, MAX_CMD_LEN - 1);
        clean_cmd[MAX_CMD_LEN - 1] = '\0';

        line = tokenize(buf);
        if (line == NULL || line->ncommands <= 0) {
            continue;
        }

        if (line->ncommands == 1 && line->commands[0].argv[0] != NULL) {
            name = line->commands[0].argv[0];
            if (strcmp(name, "exit") == 0) {
                break;
            }
            if (strcmp(name, "cd") == 0) {
                builtin_cd(&(line->commands[0]));
                continue;
            }
            if (strcmp(name, "umask") == 0) {
                builtin_umask(&(line->commands[0]));
                continue;
            }
            if (strcmp(name, "jobs") == 0) {
                builtin_jobs();
                continue;
            }
            if (strcmp(name, "bg") == 0) {
                builtin_bg(&(line->commands[0]));
                continue;
            }
        }

        run_external(line, clean_cmd);
    }

    return 0;
}