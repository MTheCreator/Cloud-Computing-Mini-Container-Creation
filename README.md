<div align="center">

<img src="https://img.shields.io/badge/C-00599C?style=for-the-badge&logo=c&logoColor=white" />
<img src="https://img.shields.io/badge/Bash-4EAA25?style=for-the-badge&logo=gnubash&logoColor=white" />

<br/><br/>

# mycont

### A Container Runtime Built from Scratch in C

### Namespaces, cgroups v2 and overlayfs

<br/>

<table>
<tr>
<td align="center"><strong>6</strong><br/><sub>Namespace Types</sub></td>
<td align="center"><strong>3</strong><br/><sub>cgroup Controllers</sub></td>
<td align="center"><strong>8</strong><br/><sub>Runtime Options</sub></td>
<td align="center"><strong>~305</strong><br/><sub>Lines of C</sub></td>
<td align="center"><strong>0</strong><br/><sub>External Libraries</sub></td>
<td align="center"><strong>2</strong><br/><sub>Supported Hosts</sub></td>
</tr>
</table>

<br/>

*A minimal container runtime that isolates and limits a process using only Linux system calls, runnable on Windows (WSL2) and on macOS (Linux VM).*

M351 Cloud Computing, Mini-Project #1, UM6P College of Computing

</div>

<br/>

---

<br/>

## Overview

A container is an ordinary Linux process that is isolated by namespaces, limited by cgroups and given its own root filesystem. This project implements that mechanism directly on top of kernel system calls and demonstrates each part with terminal evidence (see `lab_container_mini_container/REPORT.md`).

| Part | What it does |
|:-----|:-------------|
| Isolation | `clone()` with new PID, UTS, mount, IPC, user and (optional) network namespaces |
| Resource control | cgroup v2: `memory.max`, `cpu.max`, `pids.max`, plus a CPU-time watchdog that kills the cgroup |
| Filesystem | hand-built root (static BusyBox and the app), `pivot_root`, minimal `/dev`, fresh `/proc` |
| Layers | overlayfs keeps the image read-only; writes go to a per-run `upper` folder |
| Images | one tar file (`rootfs/` and `config`), started with `run.sh` |
| Shell-only variant | `mini_container.sh`: the same idea with `unshare`, `chroot` and cgroup files, no C |

```text
$ sudo ./mycont --name=web1 --mem=100 --cpu=50 --net=none --overlay --userns=1000 rootfs /bin/sh
[runtime] container "web1", cgroup /sys/fs/cgroup/mycont-web1
[runtime] overlay: the image is read-only, changes go to .../layers-NNN/upper
[runtime] container started, host pid NNN
/ # hostname
web1
/ # ps
PID   USER     COMMAND
    1 0        /bin/sh
    3 0        {ps} /bin/sh
```

The same process has two identities: a high PID on the host and PID 1 inside the container.

<br/>

## Choose your setup

The container code is identical on every host. It needs a real Linux kernel with cgroup v2, so the host operating system only decides how you get one.

| | Windows (WSL2) | macOS (Apple Silicon or Intel) |
|:--|:---------------|:-------------------------------|
| Linux provided by | WSL2 with Ubuntu 24.04 | a Linux VM: Multipass (recommended), UTM, Parallels or VMware Fusion |
| Architecture | x86_64 | ARM64 on Apple Silicon (use the ARM64 Ubuntu image, never the x86 one) |
| Kernel | `microsoft-standard-WSL2` | `6.8.x-generic` (Ubuntu 24.04) |
| cgroups v2 | may need a one-time switch (below) | on by default |
| Where to run | Ubuntu terminal, project under `~/` | `multipass shell`, project under `~/` in the VM |
| Tested with | Ubuntu 24.04.1 on WSL2 (original run, see `REPORT.md`) | Ubuntu 24.04.5 ARM64 VM on a Mac M4 |

> **Rule for both:** keep the project on the Linux side's own disk (`~/...`). Folders shared with the host (`/mnt/c`, Multipass mounts, virtiofs, 9p, sshfs) break overlayfs, bind mounts and `pivot_root`. Never copy binaries between machines: build inside the Linux environment you run in.

### Option A: Windows with WSL2

1. Install Ubuntu (PowerShell, once): `wsl --install -d Ubuntu-24.04`.
2. Check cgroup v2 in the Ubuntu terminal:
   ```bash
   stat -fc %T /sys/fs/cgroup        # must print: cgroup2fs
   ```
3. If it prints `tmpfs` (cgroup v1), force v2. In PowerShell:
   ```powershell
   notepad $env:USERPROFILE\.wslconfig
   ```
   Make sure the file contains these two lines (keep any other settings you already have), save, then restart WSL:
   ```ini
   [wsl2]
   kernelCommandLine=cgroup_no_v1=all
   ```
   ```powershell
   wsl --shutdown
   ```
   Reopen Ubuntu and run the `stat` check again. WSL can lose this setting if `.wslconfig` is overwritten, so recheck if `mkdir cgroup: Read-only file system` ever appears.
4. Get the project into the Ubuntu home folder and build (see [Build and run](#build-and-run)).

Commands starting with `wsl` or using `$env:` belong in PowerShell, everything else in the Ubuntu terminal.

### Option B: macOS with a Linux VM (Multipass)

1. Create the VM (Mac terminal, once):
   ```bash
   brew install --cask multipass
   multipass launch 24.04 --name cont --cpus 2 --memory 4G --disk 20G
   ```
2. Copy the project in and open a shell:
   ```bash
   git clone https://github.com/MTheCreator/Cloud-Computing-Mini-Container-Creation.git
   tar czf project.tar.gz Cloud-Computing-Mini-Container-Creation
   multipass transfer project.tar.gz cont:/home/ubuntu/
   multipass shell cont
   ```
   Or clone directly inside the VM: `git clone https://github.com/MTheCreator/Cloud-Computing-Mini-Container-Creation.git`.
3. Inside the VM, extract (if you used `transfer`) and check cgroup v2:
   ```bash
   tar xzf project.tar.gz
   stat -fc %T /sys/fs/cgroup        # cgroup2fs on Ubuntu 24.04
   ```
4. Build and run as in the next section. `sudo` needs no password in a Multipass VM.

Other VM tools work the same way: install an Ubuntu 24.04 Server image for your CPU architecture, then follow step 3.

<br/>

## Build and run

Same commands on both hosts, inside the Linux terminal:

```bash
cd Cloud-Computing-Mini-Container-Creation/lab_container_mini_container/src
bash build.sh                  # installs gcc + busybox-static, builds app, mycont, rootfs/, myapp.img
                               # ends with "build finished"
```

```bash
# interactive shell in a container: name, 100 MB, 50 % CPU
sudo ./mycont --name=web1 --mem=100 --cpu=50 rootfs /bin/sh

# limits + network namespace + user namespace + overlay layers
sudo ./mycont --name=net1 --mem=100 --cpu=50 --net=none --overlay --userns=$(id -u) rootfs /bin/sh

# from an image (settings come from `config`; arguments replace CMD)
sudo ./run.sh myapp.img
sudo ./run.sh myapp.img /app/app info

# shell-only variant (no C): NAME MEM_MB CPU_PERCENT
sudo ./mini_container.sh web1 100 50
```

Run `mycont` and `run.sh` with `sudo`, from the folder that contains `rootfs/` and `mycont`. Leave an interactive container with `exit`.

> `--userns=1000` assumes your user id is 1000 (true for the default Ubuntu user on WSL and on Multipass). Using `$(id -u)` is safe on any host.

### Test the limits

```bash
sudo ./mycont --name=mem1 --mem=50 --cpu=50 rootfs /app/app mem            # killed by the kernel, oom_kill 1
sudo ./mycont --name=cpu1 --cpu=50 --cpu-budget=15 rootfs /app/app cpu     # in a second terminal: top -p <hostpid>, about 50 %
sudo ./mycont --name=p1 --pids=20 rootfs /app/app fork                     # fork stops at the limit
sudo ./mycont --name=cpu2 --cpu=100 --cpu-budget=12 rootfs /app/app cpu    # watchdog kills at 12 s of CPU
```

### Clean up

```bash
ls /sys/fs/cgroup | grep mycont            # stale cgroups?
echo 1 | sudo tee /sys/fs/cgroup/mycont-NAME/cgroup.kill; sudo rmdir /sys/fs/cgroup/mycont-NAME
sudo rm -rf layers-*                       # overlay layers of earlier runs
```

Do not press Ctrl+C on a running `mycont`: in this version it leaves the container and its cgroup behind.

<br/>

## Architecture

```mermaid
graph TB
    subgraph Launch["<b>Layer 1: Image and Launch</b>"]
        IMG[myapp.img - rootfs and config]
        RUN[run.sh - config to options]
        APP[app.c - test program]
    end

    subgraph Runtime["<b>Layer 2: Runtime (mycont.c)</b>"]
        CL[clone with namespace flags]
        MNT[Mount setup and pivot_root]
        CGW[cgroup writer]
        WD[Watchdog loop]
    end

    subgraph Kernel["<b>Layer 3: Linux Kernel</b>"]
        NS[Namespaces]
        CG[cgroups v2]
        OVL[overlayfs]
    end

    IMG --> RUN
    RUN --> CL
    APP --> IMG
    CL --> NS
    CL --> MNT
    MNT --> OVL
    CGW --> CG
    WD --> CG

    style Launch fill:#EEF2FF,stroke:#6366F1,stroke-width:2px
    style Runtime fill:#ECFDF5,stroke:#10B981,stroke-width:2px
    style Kernel fill:#F5F3FF,stroke:#8B5CF6,stroke-width:2px
```

### Container startup sequence

```mermaid
sequenceDiagram
    participant P as mycont (host, root)
    participant C as child (container)
    P->>P: 1. create cgroup, write limits
    P->>C: 2. clone(PID, UTS, mount, IPC, user, net)
    Note over C: blocks on read(pipe)
    P->>P: 3. move child into cgroup.procs
    P->>P: 4. write uid_map and gid_map
    P->>C: 5. write 1 byte into the pipe
    C->>C: 6. become root inside, private mounts, overlay
    C->>C: 7. /dev, /proc, pivot_root, unmount old root
    C->>C: 8. hostname, execv(app) as PID 1
    P->>P: 9. watchdog loop every 0.1 s, then clean up
```

The pipe guarantees that the limits and the uid map exist before the application starts.

### Resource limits

| Resource | cgroup file | Behaviour when exceeded |
|:---------|:------------|:------------------------|
| Memory | `memory.max`, `memory.swap.max=0` | kernel OOM killer sends SIGKILL |
| CPU rate | `cpu.max` (`quota 100000`) | process is throttled, never stopped |
| Processes | `pids.max` | `fork()` fails with EAGAIN |
| CPU time | `cpu.stat` read by the watchdog | `cgroup.kill` stops the whole group |

A limit is not a stop: `cpu.max` only slows a process down, so the watchdog polls `usage_usec` every 0.1 s and writes `1` to `cgroup.kill` once the budget is exceeded.

### Repository layout

```text
.
├── README.md
└── lab_container_mini_container/
    ├── README.md            short usage notes
    ├── REPORT.md            commands and exact terminal output of the runs (20 sections)
    └── src/
        ├── mycont.c         the runtime: namespaces, cgroups, overlay, watchdog
        ├── app.c            test program: info | mem | cpu | fork
        ├── run.sh           unpack an image and start it with the settings of config
        ├── config           image settings
        ├── build.sh         build programs, rootfs and myapp.img
        └── mini_container.sh  shell-only launcher (unshare, chroot, cgroup)
```

<br/>

## Options

```text
sudo ./mycont [options] <rootfs> <cmd> [args...]
```

| Option | Effect |
|:-------|:-------|
| `--name=NAME` | container name: hostname inside and cgroup `mycont-NAME` |
| `--mem=MB` | `memory.max` (swap disabled); exceeding it triggers the OOM killer |
| `--cpu=PERCENT` | `cpu.max` quota, percent of one core |
| `--pids=N` | `pids.max` |
| `--cpu-budget=SEC` | watchdog: kill the group after SEC seconds of CPU time |
| `--net=none` | new empty network namespace (only `lo`) |
| `--overlay` | read-only image plus writable layer in `layers-PID/` |
| `--userns=UID` | root inside is host user UID |

Without `--net`, the container shares the host network.

<details>
<summary>Image <code>config</code> keys</summary>

| Key | Meaning |
|:----|:--------|
| `CMD` | command run as PID 1 |
| `MEM`, `CPU`, `PIDS`, `BUDGET` | `--mem`, `--cpu`, `--pids`, `--cpu-budget` |
| `NET` | `none` for an empty network namespace |
| `OVERLAY`, `USERNS` | `yes` to enable |

</details>

<details>
<summary>Test program modes (<code>app.c</code>)</summary>

| Mode | What it does |
|:-----|:-------------|
| `info` | prints hostname, PID, parent PID, processes in `/proc` and files at `/` |
| `mem` | allocates and touches 10 MB per second |
| `cpu` | busy loop, one line per second |
| `fork` | forks up to 200 children until it fails |

</details>

<br/>

## Evidence

`lab_container_mini_container/REPORT.md` contains the exact terminal output for: environment, root filesystem, first container, interactive shell inside and outside, memory limit (OOM), CPU limit, process limit, overlay layers, `/dev` and user namespace, network namespace, image and `run.sh`, two containers at once, the slide examples by hand, `nsenter`, the shell-only launcher, and a container-against-host namespace comparison. It was produced on Windows with WSL2. The same steps work on the macOS VM setup; only host names, PIDs and the kernel version differ.

