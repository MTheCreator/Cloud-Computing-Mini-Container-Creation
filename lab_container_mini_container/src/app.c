#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <dirent.h>
#include <ctype.h>
#include <time.h>
#include <sys/wait.h>

static void info(void) {
    char h[64]; gethostname(h, sizeof h);
    printf("hostname : %s\n", h);
    printf("my pid   : %d\n", getpid());
    printf("parent   : %d\n", getppid());
    printf("processes visible in /proc:\n");
    DIR *d = opendir("/proc"); struct dirent *e;
    while (d && (e = readdir(d))) if (isdigit((unsigned char)e->d_name[0])) {
        char p[64], c[256] = {0};
        snprintf(p, sizeof p, "/proc/%s/cmdline", e->d_name);
        FILE *f = fopen(p, "r");
        if (f) { size_t n = fread(c, 1, 255, f); fclose(f);
                 for (size_t i = 0; i < n; i++) if (!c[i]) c[i] = ' '; }
        printf("  %5s  %s\n", e->d_name, c);
    }
    if (d) closedir(d);
    printf("files at /:\n");
    d = opendir("/");
    while (d && (e = readdir(d))) if (e->d_name[0] != '.') printf("  %s\n", e->d_name);
    if (d) closedir(d);
}

static void mem(void) {            /* +10 MB every second, really touched */
    size_t total = 0;
    for (;;) {
        char *p = malloc(10u << 20);
        if (!p) { puts("malloc failed"); return; }
        memset(p, 1, 10u << 20);
        total += 10;
        printf("holding %zu MB\n", total);
        sleep(1);
    }
}

static void cpu(void) {            /* busy loop, one line per second */
    struct timespec t0, t; clock_gettime(CLOCK_MONOTONIC, &t0);
    long last = -1; volatile unsigned long x = 0;
    for (;;) {
        x++;
        clock_gettime(CLOCK_MONOTONIC, &t);
        long s = t.tv_sec - t0.tv_sec;
        if (s != last) { last = s; printf("computing... %lds elapsed\n", s); }
    }
}

static void forks(void) {          /* create children until it fails */
    int n = 0;
    for (; n < 200; n++) {
        pid_t p = fork();
        if (p < 0) { perror("fork"); break; }
        if (p == 0) { sleep(30); _exit(0); }
    }
    printf("created %d children\n", n);
    while (wait(NULL) > 0) {}
}

int main(int argc, char **argv) {
    setvbuf(stdout, NULL, _IONBF, 0);
    if (argc < 2) { puts("usage: app info|mem|cpu|fork"); return 1; }
    if (!strcmp(argv[1], "info")) info();
    else if (!strcmp(argv[1], "mem")) mem();
    else if (!strcmp(argv[1], "cpu")) cpu();
    else if (!strcmp(argv[1], "fork")) forks();
    else { puts("unknown mode"); return 1; }
    return 0;
}
