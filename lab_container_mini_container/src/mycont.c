#define _GNU_SOURCE
#include <sched.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/mount.h>
#include <sys/syscall.h>
#include <sys/wait.h>
#include <signal.h>
#include <limits.h>
#include <grp.h>
#include <sys/prctl.h>
#include <linux/securebits.h>

#define STACK_SIZE (1024 * 1024)

static const char *cname = "mycontainer";   /* container name = host name inside (--name=) */
static int named = 0;                       /* 1 if --name was given */

struct cfg { const char *root; char **argv; int sync_fd; const char *ovl; int userns; };

static void die(const char *msg) { perror(msg); exit(1); }

/* write a value into a cgroup control file */
static void wfile(const char *path, const char *val) {
    int fd = open(path, O_WRONLY);
    if (fd < 0) { fprintf(stderr, "[runtime] cannot open %s: %s\n", path, strerror(errno)); return; }
    if (write(fd, val, strlen(val)) < 0)
        fprintf(stderr, "[runtime] cannot write '%s' to %s: %s\n", val, path, strerror(errno));
    close(fd);
}

/* total CPU time used by the cgroup, in microseconds */
static long cpu_usec(const char *cg) {
    char p[256], line[128];
    long v = 0;
    snprintf(p, sizeof p, "%s/cpu.stat", cg);
    FILE *f = fopen(p, "r");
    if (!f) return 0;
    while (fgets(line, sizeof line, f)) if (sscanf(line, "usage_usec %ld", &v) == 1) break;
    fclose(f);
    return v;
}

static void own(const char *path, long uid) {
    if (chown(path, uid, uid) < 0) perror("chown");
}

/* Runs INSIDE the new namespaces. */
static int child(void *arg) {
    struct cfg *c = arg;
    char b;

    /* 0. wait until the parent has put us in the cgroup */
    if (read(c->sync_fd, &b, 1) != 1) die("sync");
    close(c->sync_fd);

    /* 0b. user namespace: become root INSIDE (our host uid is mapped to 0), keep our capabilities */
    if (c->userns) {
        if (prctl(PR_SET_SECUREBITS, SECBIT_NO_SETUID_FIXUP) < 0) die("securebits");
        if (setgroups(0, NULL) < 0) die("setgroups");   /* drop the leftover host groups */
        if (setresgid(0, 0, 0) < 0) die("setresgid");
        if (setresuid(0, 0, 0) < 0) die("setresuid");
    }

    /* 1. mounts made here must not leak to the host */
    if (mount(NULL, "/", NULL, MS_REC | MS_PRIVATE, NULL) < 0) die("mount private");

    /* 1b. optional overlay: the image stays read-only, all writes go to "upper" */
    const char *root = c->root;
    char merged[300], opts[1024];
    if (c->ovl) {
        snprintf(merged, sizeof merged, "%s/merged", c->ovl);
        snprintf(opts, sizeof opts, "lowerdir=%s,upperdir=%s/upper,workdir=%s/work", c->root, c->ovl, c->ovl);
        if (c->userns) strncat(opts, ",userxattr", sizeof opts - strlen(opts) - 1);
        if (mount("overlay", merged, "overlay", 0, opts) < 0) die("mount overlay");
        root = merged;
    }

    /* 2. new root: bind the root on itself, then pivot_root into it */
    if (mount(root, root, NULL, MS_BIND | MS_REC, NULL) < 0) die("bind root");
    if (chdir(root) < 0) die("chdir root");

    /* 2b. minimal /dev, built before the pivot so the host's device files are still reachable */
    if (mount("tmpfs", "dev", "tmpfs", MS_NOSUID, "mode=755,size=64k") < 0) die("mount /dev");
    static const char *devs[] = { "null", "zero", "random", "urandom" };
    for (int d = 0; d < 4; d++) {
        char dst[64], src[64];
        snprintf(dst, sizeof dst, "dev/%s", devs[d]);
        snprintf(src, sizeof src, "/dev/%s", devs[d]);
        int fd = open(dst, O_CREAT | O_WRONLY, 0666);
        if (fd < 0) die("create dev file");
        close(fd);
        if (mount(src, dst, NULL, MS_BIND, NULL) < 0) die("bind dev file");
    }
    /* 2c. fresh /proc (shows only this PID namespace). Done before the pivot: inside a
       user namespace the kernel only allows it while the host's /proc is still visible */
    if (mount("proc", "proc", "proc", 0, NULL) < 0) die("mount proc");

    if (syscall(SYS_pivot_root, ".", ".") < 0) die("pivot_root");
    if (umount2(".", MNT_DETACH) < 0) die("umount old root");
    if (chdir("/") < 0) die("chdir /");

    /* 4. own hostname (UTS namespace) */
    sethostname(cname, strlen(cname));

    /* 5. become the requested program: it is PID 1 */
    execv(c->argv[0], c->argv);
    die("exec");
    return 1;
}

int main(int argc, char **argv) {
    int flags = CLONE_NEWPID | CLONE_NEWUTS | CLONE_NEWNS | CLONE_NEWIPC | SIGCHLD;
    long mem_mb = 0, cpu_pct = 0, pids = 0, budget = 0;
    int use_ovl = 0;
    long uid = 0;
    int i = 1;

    while (i < argc && !strncmp(argv[i], "--", 2)) {
        if (!strncmp(argv[i], "--name=", 7)) { cname = argv[i] + 7; named = 1; }
        else if (!strcmp(argv[i], "--net=none")) flags |= CLONE_NEWNET;
        else if (!strcmp(argv[i], "--overlay")) use_ovl = 1;
        else if (!strncmp(argv[i], "--userns=", 9)) { uid = atol(argv[i] + 9); flags |= CLONE_NEWUSER; }
        else if (!strncmp(argv[i], "--mem=", 6))  mem_mb  = atol(argv[i] + 6);
        else if (!strncmp(argv[i], "--cpu=", 6))  cpu_pct = atol(argv[i] + 6);
        else if (!strncmp(argv[i], "--pids=", 7)) pids    = atol(argv[i] + 7);
        else if (!strncmp(argv[i], "--cpu-budget=", 13)) budget = atol(argv[i] + 13);
        else { fprintf(stderr, "unknown option %s\n", argv[i]); return 1; }
        i++;
    }
    if (argc - i < 2) {
        fprintf(stderr, "usage: %s [--name=NAME] [--net=none] [--mem=MB] [--cpu=PERCENT] [--pids=N] [--cpu-budget=SEC] [--overlay] [--userns=UID] <rootfs> <cmd> [args...]\n", argv[0]);
        return 1;
    }

    /* ---- cgroup: create the folder and write the limits ---- */
    char cg[128], p[256], v[64];
    if (named) {                       /* only letters, digits, - and _ (the name becomes a folder name) */
        if (!*cname || strlen(cname) > 40 || strspn(cname, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_") != strlen(cname)) { fprintf(stderr, "bad --name (use letters, digits, - and _)\n"); return 1; }
        snprintf(cg, sizeof cg, "/sys/fs/cgroup/mycont-%s", cname);
    } else snprintf(cg, sizeof cg, "/sys/fs/cgroup/mycont-%d", getpid());
    wfile("/sys/fs/cgroup/cgroup.subtree_control", "+cpu +memory +pids");
    if (mkdir(cg, 0755) < 0) die("mkdir cgroup");
    printf("[runtime] container \"%s\", cgroup %s\n", cname, cg);
    if (mem_mb) {
        snprintf(p, sizeof p, "%s/memory.max", cg);      snprintf(v, sizeof v, "%ld", mem_mb << 20); wfile(p, v);
        snprintf(p, sizeof p, "%s/memory.swap.max", cg); wfile(p, "0");
    }
    if (cpu_pct) {
        snprintf(p, sizeof p, "%s/cpu.max", cg);         snprintf(v, sizeof v, "%ld 100000", cpu_pct * 1000); wfile(p, v);
    }
    if (pids) {
        snprintf(p, sizeof p, "%s/pids.max", cg);        snprintf(v, sizeof v, "%ld", pids); wfile(p, v);
    }

    /* ---- optional overlay layers: folders for upper (the writes), work, merged ---- */
    char rootabs[PATH_MAX], ovl[200], cwd[150];
    if (!realpath(argv[i], rootabs)) die("realpath rootfs");
    if (use_ovl) {
        if (!getcwd(cwd, sizeof cwd)) die("getcwd");
        snprintf(ovl, sizeof ovl, "%s/layers-%d", cwd, getpid());
        mkdir(ovl, 0755);
        snprintf(p, sizeof p, "%s/upper", ovl);  mkdir(p, 0755);
        snprintf(p, sizeof p, "%s/work", ovl);   mkdir(p, 0755);
        snprintf(p, sizeof p, "%s/merged", ovl); mkdir(p, 0755);
        if (uid) {                       /* the container's root must own its layers */
            own(ovl, uid);
            snprintf(p, sizeof p, "%s/upper", ovl);  own(p, uid);
            snprintf(p, sizeof p, "%s/work", ovl);   own(p, uid);
            snprintf(p, sizeof p, "%s/merged", ovl); own(p, uid);
        }
        printf("[runtime] overlay: the image is read-only, changes go to %s/upper\n", ovl);
    }

    /* ---- start the container ---- */
    int pfd[2];
    if (pipe(pfd) < 0) die("pipe");
    struct cfg c = { rootabs, &argv[i + 1], pfd[0], use_ovl ? ovl : NULL, (flags & CLONE_NEWUSER) != 0 };
    char *stack = malloc(STACK_SIZE);
    if (!stack) die("malloc");
    pid_t pid = clone(child, stack + STACK_SIZE, flags, &c);
    if (pid < 0) die("clone");
    close(pfd[0]);

    /* put the child in the cgroup, then let it continue */
    snprintf(p, sizeof p, "%s/cgroup.procs", cg);
    snprintf(v, sizeof v, "%d", pid);
    wfile(p, v);
    if (flags & CLONE_NEWUSER) {         /* container root = host user UID */
        snprintf(v, sizeof v, "0 %ld 1\n", uid);
        snprintf(p, sizeof p, "/proc/%d/uid_map", pid);  wfile(p, v);
        snprintf(p, sizeof p, "/proc/%d/gid_map", pid);  wfile(p, v);
    }
    if (write(pfd[1], "x", 1) < 0) die("sync write");
    close(pfd[1]);
    printf("[runtime] container started, host pid %d\n", pid);

    /* ---- watchdog: wait, and kill the container if it uses too much CPU ---- */
    int st, killed = 0;
    for (;;) {
        if (waitpid(pid, &st, WNOHANG) == pid) break;
        if (budget && !killed && cpu_usec(cg) >= budget * 1000000L) {
            printf("[runtime] CPU budget of %lds exceeded: killing the container\n", budget);
            snprintf(p, sizeof p, "%s/cgroup.kill", cg);
            wfile(p, "1");
            killed = 1;
        }
        usleep(100000);
    }
    if (WIFEXITED(st)) printf("[runtime] container exited with code %d\n", WEXITSTATUS(st));
    else if (WIFSIGNALED(st)) printf("[runtime] container killed by signal %d\n", WTERMSIG(st));

    /* ---- report and clean up ---- */
    snprintf(p, sizeof p, "%s/memory.events", cg);
    FILE *f = fopen(p, "r");
    if (f) {
        char line[128];
        while (fgets(line, sizeof line, f)) if (!strncmp(line, "oom_kill", 8)) printf("[runtime] %s", line);
        fclose(f);
    }
    rmdir(cg);
    if (use_ovl) printf("[runtime] the container's changes are in %s/upper (delete %s when done)\n", ovl, ovl);
    return 0;
}
