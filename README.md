<div align="center">

<img src="https://img.shields.io/badge/C-00599C?style=for-the-badge&logo=c&logoColor=white" />
<img src="https://img.shields.io/badge/Bash-4EAA25?style=for-the-badge&logo=gnubash&logoColor=white" />
<img src="https://img.shields.io/badge/LaTeX-008080?style=for-the-badge&logo=latex&logoColor=white" />

<br/><br/>

# mycont

### A Container Runtime Built from Scratch in C

### Namespaces, cgroups v2, overlayfs and Bridge Networking

<br/>

<table>
<tr>
<td align="center"><strong>6</strong><br/><sub>Namespace Types</sub></td>
<td align="center"><strong>3</strong><br/><sub>cgroup Controllers</sub></td>
<td align="center"><strong>13</strong><br/><sub>Runtime Options</sub></td>
<td align="center"><strong>~455</strong><br/><sub>Lines of C</sub></td>
<td align="center"><strong>0</strong><br/><sub>External Libraries</sub></td>
<td align="center"><strong>32</strong><br/><sub>Test Sections</sub></td>
</tr>
</table>

<br/>

*A minimal container runtime that isolates, limits and networks a process using only Linux system calls, with measurable evidence for every mechanism.*

M351 Cloud Computing, Mini-Project #1, UM6P College of Computing

</div>

<br/>

---

<br/>

## Overview

<table>
<tr>
<td width="50%">

**Part I: Isolation and Resource Control**

<img src="https://img.shields.io/badge/-PID_Namespace-6366F1?style=flat-square" />
<img src="https://img.shields.io/badge/-UTS_Namespace-06B6D4?style=flat-square" />
<img src="https://img.shields.io/badge/-Mount_Namespace-10B981?style=flat-square" />
<img src="https://img.shields.io/badge/-User_Namespace-8B5CF6?style=flat-square" />
<img src="https://img.shields.io/badge/-cgroups_v2-F59E0B?style=flat-square" />
<img src="https://img.shields.io/badge/-CPU_Watchdog-EF4444?style=flat-square" />

The container is a single process started with `clone()` inside new PID, UTS, mount, IPC, user and (optionally) network namespaces. A dedicated cgroup limits memory, CPU time and process count. A watchdog reads the CPU time consumed by the cgroup and kills the whole group when a budget is exceeded, because `cpu.max` only throttles.

</td>
<td width="50%">

**Part II: Filesystem, Network and Operations**

<img src="https://img.shields.io/badge/-pivot__root-10B981?style=flat-square" />
<img src="https://img.shields.io/badge/-overlayfs-3B82F6?style=flat-square" />
<img src="https://img.shields.io/badge/-Bridge_Network-F59E0B?style=flat-square" />
<img src="https://img.shields.io/badge/-Port_Publishing-06B6D4?style=flat-square" />
<img src="https://img.shields.io/badge/-Hardening-EF4444?style=flat-square" />
<img src="https://img.shields.io/badge/-Images-8B5CF6?style=flat-square" />

The container sees only a hand-built root filesystem (static BusyBox and the application) after `pivot_root`. An overlay keeps the image read-only. In bridge mode each container gets a veth pair, its own IP address, NAT to the Internet and optional published ports. Capabilities are dropped and `no_new_privs` is set before the application starts.

</td>
</tr>
</table>

```text
$ sudo ./mycont --name=web1 --mem=100 --cpu=50 --net=bridge --publish=8080:8080 \
      --userns=$(id -u) --overlay --rm --harden rootfs /app/app http

[runtime] cgroup /sys/fs/cgroup/mycont-web1
[runtime] network: eth0 10.200.0.68/24 via mybr0 (gateway 10.200.0.1)
[runtime] published: host port 8080 -> 10.200.0.68:8080
[runtime] container started, host pid 3066
listening on port 8080

$ curl localhost:8080
Hello from the container! hostname=web1 pid=1 request=#1
```

The same process has two identities: PID 3066 on the host and PID 1 inside the container.

<br/>

## Motivation and Influences

Container platforms are usually used as black boxes. The goal of this project is to show that the core of a container runtime is small and relies entirely on features the Linux kernel already provides. The design follows the structure of existing tools, at a much smaller scale.

| Project | Influence on this work |
|:--------|:-----------------------|
| [Docker](https://www.docker.com/) | image plus run-options model (`config` corresponds to `CMD`, `--memory`, `--cpus`, `-p`, `--rm`, `-v`), bridge network with NAT |
| [runc](https://github.com/opencontainers/runc) and the OCI runtime model | the runtime's core job: clone with namespaces, cgroup setup, `pivot_root`, synchronisation pipe, then exec |
| [LXC](https://linuxcontainers.org/) | containers as plain processes in namespaces and cgroups, without a daemon |
| [Apptainer](https://apptainer.org/) | single-file image (here, one tar archive) |
| Liz Rice, *Containers From Scratch* | building a container step by step to expose the underlying primitives |
| [Bocker](https://github.com/p8952/bocker) | a minimal Docker-like tool, showing that the core is small |

<br/>

## Architecture

```mermaid
graph TB
    subgraph Launch["<b>Layer 1: Image and Launch</b>"]
        IMG[myapp.img - rootfs and config]
        RUN[run.sh - config to options]
        APP[app.c - demo workload]
    end

    subgraph Runtime["<b>Layer 2: Runtime (mycont.c)</b>"]
        CL[clone with namespace flags]
        MNT[Mount setup and pivot_root]
        CGW[cgroup writer]
        WD[Watchdog loop]
        NETS[Network setup]
    end

    subgraph Kernel["<b>Layer 3: Linux Kernel</b>"]
        NS[Namespaces]
        CG[cgroups v2]
        OVL[overlayfs]
        NF[veth, bridge, netfilter]
    end

    IMG --> RUN
    RUN --> CL
    APP --> IMG
    CL --> NS
    MNT --> OVL
    CGW --> CG
    WD --> CG
    NETS --> NF
    CL --> MNT

    style Launch fill:#EEF2FF,stroke:#6366F1,stroke-width:2px
    style Runtime fill:#ECFDF5,stroke:#10B981,stroke-width:2px
    style Kernel fill:#F5F3FF,stroke:#8B5CF6,stroke-width:2px
```

<br/>

<details>
<summary><b>Project Structure</b></summary>

```
.
├── mycont.c                runtime: namespaces, cgroups, overlay, network, watchdog
├── app.c                   demo workload: info | mem | cpu | fork | http
├── run.sh                  unpack an image, translate config to options, run, clean up
├── build_all.sh            build everything and pack the images
├── config.cpu              image settings: CPU-limited demo, no network
├── config.web              image settings: web server on the host network
├── config.net              image settings: web server on the bridge, port published
├── tests.sh                end-to-end tests, evidence written to results.txt
├── container_report.tex    design and results report
└── evidence/               saved test logs
```

Generated and not committed: `app`, `mycont`, `rootfs/`, `*.img`, `layers-*/`, `results.txt`, `*.log`.

</details>

<br/>

## Quick Start

```bash
# 1. Build (installs gcc, busybox-static, iptables, iproute2, curl)
git clone <this-repo> && cd <this-repo>
bash build_all.sh

# 2. First container
sudo ./mycont rootfs /app/app info

# 3. Container from an image, then the web server on the bridge
sudo ./run.sh myapp.img
sudo ./run.sh net.img          # in another terminal: curl localhost:8080

# 4. Full test suite (about 4 minutes), evidence in results.txt
bash tests.sh
```

> **Requirements**: Linux with cgroup v2 and root access. Keep the project on the machine's own disk, not on a shared folder.

### Setup by Host Machine

The container code is identical on every host. It needs a real Linux kernel, so the host operating system only determines how one is obtained.

| | Windows | macOS (Apple Silicon) |
|:--|:--------|:----------------------|
| Linux provided by | WSL2 | Multipass VM (UTM, Parallels or VMware Fusion also work) |
| Distribution | Ubuntu 24.04 | Ubuntu 24.04 ARM64 |
| Kernel | `5.15.x-microsoft-standard-WSL2` | `6.8.x-generic` (aarch64) |
| cgroups v2 | requires `kernelCommandLine=cgroup_no_v1=all` in `.wslconfig`, then `wsl --shutdown` | enabled by default |
| Networking verified | host network and `--net=none` | host, `none` and bridge |
| Tested with | original run (29 November 2026) | Mac M4, full test suite |

<details>
<summary><b>macOS setup (Multipass)</b></summary>

```bash
brew install --cask multipass
multipass launch 24.04 --name cont --cpus 2 --memory 4G --disk 20G
multipass transfer project.tar.gz cont:/home/ubuntu/
multipass shell cont
```

</details>

<details>
<summary><b>Windows setup (WSL2)</b></summary>

```powershell
wsl --install -d Ubuntu-24.04
notepad $env:USERPROFILE\.wslconfig     # add the two lines below
wsl --shutdown
```

```ini
[wsl2]
kernelCommandLine=cgroup_no_v1=all
```

Then check inside Ubuntu: `stat -fc %T /sys/fs/cgroup` must print `cgroup2fs`.

</details>

<br/>

## Demo Scenario

A suggested 8-minute walkthrough that covers every required demonstration, in the order that tells the clearest story.

```mermaid
gantt
    title Suggested demo walkthrough
    dateFormat X
    axisFormat %s

    section Isolation
    Hostname and process list, host vs container :done, 0, 60
    Mounts and root filesystem                   :done, 60, 100

    section Resource limits
    Memory limit and OOM kill                    :active, 100, 160
    CPU limit and measured usage                 :active, 160, 250
    CPU budget watchdog                          :active, 250, 290

    section Features
    User namespace and hardening                 :done, 290, 350
    Image run from config                        :done, 350, 390

    section Network
    Bridge, own IP and published port            :crit, 390, 450
    Two containers and Internet access           :crit, 450, 480
```

| Time | Step | Command |
|:-----|:-----|:--------|
| `0:00` | Hostname and processes, host vs container | `hostname; ps -e | wc -l` then the same inside `mycont ... /bin/sh` |
| `1:40` | Memory limit | `sudo ./mycont --mem=50 rootfs /app/app mem` |
| `2:40` | CPU limit, measured | `sudo ./mycont --cpu=50 rootfs /app/app cpu` and `cat .../cpu.stat` |
| `4:10` | Watchdog | `sudo ./mycont --cpu=50 --cpu-budget=3 rootfs /app/app cpu` |
| `4:50` | User namespace, hardening | `sudo ./mycont --userns=$(id -u) --harden rootfs /bin/sh` |
| `6:30` | Bridge network | `sudo ./run.sh net.img` then `curl localhost:8080` |

<br/>

## How It Works

### Container Startup Sequence

```mermaid
sequenceDiagram
    participant P as mycont (host, root)
    participant C as child (container)
    P->>P: 1. create cgroup, write limits
    P->>C: 2. clone(PID, UTS, mount, IPC, user, net)
    Note over C: blocks on read(pipe)
    P->>P: 3. move child into cgroup.procs
    P->>P: 4. write uid_map and gid_map
    P->>P: 5. veth pair, bridge, NAT (bridge mode)
    P->>C: 6. write 1 byte into the pipe
    C->>C: 7. become root inside, private mounts, overlay, volume
    C->>C: 8. /dev, /proc, pivot_root, unmount old root
    C->>C: 9. hostname, drop capabilities, execv(app) as PID 1
    P->>P: 10. watchdog loop every 0.1 s, then clean up
```

> The pipe guarantees that the limits and the uid map exist before the application starts. Without it, the application could allocate memory before the limit applies.

---

### New Root Filesystem

```mermaid
graph LR
    A["mount / as private<br/>no leak to host"] --> B["overlay on rootfs<br/>(optional)"]
    B --> C["bind new root<br/>on itself"]
    C --> D["bind volume<br/>(optional)"]
    D --> E["tmpfs on /dev<br/>4 device files"]
    E --> F["mount /proc"]
    F --> G["pivot_root(., .)"]
    G --> H["umount old root<br/>MNT_DETACH"]

    style A fill:#EEF2FF,stroke:#6366F1
    style G fill:#10B981,color:#fff,stroke:#059669
    style H fill:#10B981,color:#fff,stroke:#059669
```

`chroot` only changes where `/` points, so the old root stays reachable. `pivot_root` swaps the root and lets the runtime unmount the old one, which makes the host filesystem unreachable. `/dev` and `/proc` are mounted before the pivot because a user namespace only allows these mounts while host paths are still visible.

---

### Resource Limits and the Watchdog

```mermaid
stateDiagram-v2
    [*] --> Running
    Running --> Throttled : cpu.max quota used up
    Throttled --> Running : next 100 ms period
    Running --> OOMKilled : memory.max exceeded
    Running --> Killed : CPU budget or signal
    OOMKilled --> [*]
    Killed --> [*] : cgroup.kill then rmdir
```

| Resource | cgroup file | Behaviour when exceeded |
|:---------|:------------|:------------------------|
| Memory | `memory.max`, `memory.swap.max=0` | kernel OOM killer sends SIGKILL |
| CPU rate | `cpu.max` (`quota 100000`) | process is throttled, never stopped |
| Processes | `pids.max` | `fork()` fails with EAGAIN |
| CPU time | `cpu.stat` read by the watchdog | `cgroup.kill` stops the whole group |

A limit is not a stop: `cpu.max` only slows a process down. The watchdog polls `usage_usec` every 0.1 s and writes `1` to `cgroup.kill` when the budget is exceeded.

---

### Overlay Layers

```mermaid
graph LR
    L["lowerdir<br/>rootfs, read-only image"] --> M
    U["upperdir<br/>layers-PID/upper<br/>every write lands here"] --> M
    W["workdir<br/>kernel scratch space"] --> M
    M["merged<br/>becomes / of the container"]

    style L fill:#EEF2FF,stroke:#6366F1
    style U fill:#F59E0B,color:#fff,stroke:#D97706
    style M fill:#10B981,color:#fff,stroke:#059669
```

Reads come from `upper` if a file was changed, otherwise from `lower`. Every write goes to `upper`, so the image is never modified. `--rm` deletes the layer folder after the run.

---

### User Namespace

```mermaid
graph LR
    subgraph Inside["Inside the container"]
        R["uid 0 (root)"]
    end
    subgraph Host["Host"]
        U["uid 1000 (ubuntu)"]
    end
    R -->|"uid_map: 0 1000 1"| U

    style R fill:#10B981,color:#fff
    style U fill:#6366F1,color:#fff
```

The process is root for itself and an ordinary user for the host. If it escaped the container it would have only the rights of `ubuntu`. The real host root has no number inside the namespace.

---

### Bridge Networking

```mermaid
graph TB
    NET(("Internet"))
    subgraph VM["Linux host (VM)"]
        ETH["eth0<br/>NAT + DNAT"]
        BR["mybr0 10.200.0.1<br/>virtual switch"]
        subgraph C1["container web1"]
            E1["eth0 10.200.0.68"]
        end
        subgraph C2["container web2"]
            E2["eth0 10.200.0.153"]
        end
    end
    NET <--> ETH
    ETH <--> BR
    BR <-->|veth| E1
    BR <-->|veth| E2

    style BR fill:#F59E0B,color:#fff
    style C1 fill:#ECFDF5,stroke:#10B981
    style C2 fill:#ECFDF5,stroke:#10B981
```

| Step | What the runtime does |
|:-----|:----------------------|
| 1 | create the bridge `mybr0` (`10.200.0.1/24`) once, enable IP forwarding |
| 2 | add `MASQUERADE` rules for outbound traffic |
| 3 | create a veth pair, attach one end to the bridge |
| 4 | move the other end into the container's network namespace, rename it `eth0`, assign `10.200.0.X/24`, set the default route |
| 5 | with `--publish`, add DNAT rules; remove them on exit |

---

### Hardening and PID 1

<table>
<tr>
<td width="50%">

#### Dropped Capabilities (`--harden`)

| Capability | Purpose |
|:-----------|:--------|
| `CAP_SYS_ADMIN` | mount, sethostname, namespaces |
| `CAP_SYS_MODULE` | load kernel modules |
| `CAP_SYS_RAWIO` | raw I/O access |
| `CAP_SYS_PTRACE` | trace other processes |
| `CAP_SYS_BOOT` | reboot |
| `CAP_SYS_TIME` | set the system clock |
| `CAP_MKNOD` | create device nodes |

`no_new_privs` is also set, so `exec` cannot gain privileges.

</td>
<td width="50%">

#### PID 1 Signal Rule

The first process of a PID namespace ignores signals sent from outside unless it installed a handler. Only SIGKILL always works.

| App | Handler | `kill -TERM` |
|:----|:--------|:-------------|
| `app http` | yes | exits |
| `app cpu` | no | ignored until SIGKILL |

Real runtimes ship a tiny init for this reason (`docker run --init`).

</td>
</tr>
</table>

<br/>

## Usage

```text
sudo ./mycont [options] <rootfs> <cmd> [args...]
```

<details>
<summary><b>All Options</b></summary>

| Option | Effect |
|:-------|:-------|
| `--name=NAME` | container name: hostname and cgroup `mycont-NAME` |
| `--mem=MB` | `memory.max` (swap disabled); exceeding it triggers the OOM killer |
| `--cpu=PERCENT` | `cpu.max` quota, percent of one core (throttles, never stops) |
| `--pids=N` | `pids.max` |
| `--cpu-budget=SEC` | watchdog: kill the group after SEC seconds of CPU time |
| `--net=none` | new empty network namespace (only `lo`) |
| `--net=bridge` | own namespace, IP `10.200.0.X/24`, gateway `10.200.0.1`, NAT |
| `--publish=H:C` | with `--net=bridge`: forward host port H to container port C |
| `--overlay`, `--rm` | read-only image plus writable layer; delete the layer on exit |
| `--userns=UID` | root inside is host user UID |
| `--volume=HOST:CONT` | bind-mount a host folder (absolute container path) |
| `--harden` | `no_new_privs` and capability drop (see above) |

Without `--net`, the container shares the host network.

</details>

<details>
<summary><b>Images and <code>config</code> Keys</b></summary>

An image is one tar archive holding `rootfs/` and a `config`. `run.sh` unpacks it to a temporary folder, turns `config` into `mycont` options and cleans up afterwards. A command given after the image name overrides `CMD`.

```bash
sudo ./run.sh myapp.img                          # everything from config
sudo ./run.sh myapp.img /app/app info            # override the command
sudo EXTRA="--volume=$HOME/data:/data" ./run.sh myapp.img /bin/sh
```

| Key | Meaning |
|:----|:--------|
| `CMD` | command run as PID 1 |
| `NAME` | container name |
| `MEM`, `CPU`, `PIDS`, `BUDGET` | `--mem`, `--cpu`, `--pids`, `--cpu-budget` |
| `NET` | `none` or `bridge` (unset: host network) |
| `PUBLISH` | `HOSTPORT:CONTPORT` |
| `OVERLAY`, `USERNS`, `HARDEN` | `yes` to enable |

</details>

<details>
<summary><b>Workload Modes (<code>app.c</code>)</b></summary>

| Mode | What it does |
|:-----|:-------------|
| `info` | prints hostname, PID, parent PID, processes in `/proc` and files at `/` |
| `mem` | allocates and touches 10 MB per second |
| `cpu` | busy loop, one line per second |
| `fork` | forks up to 200 children until it fails |
| `http` | tiny web server on port 8080 |

</details>

<br/>

## Evidence

Numbers taken from `results.txt` (Ubuntu 24.04 aarch64, Multipass VM on a Mac M4).

| Capability | Kernel mechanism | Observed |
|:-----------|:-----------------|:---------|
| Process isolation | PID namespace | container sees 2 processes, host sees 112 |
| Own hostname | UTS namespace | `web1` inside, `cont2` outside |
| Own filesystem view | mount namespace, `pivot_root` | 7 mounts inside, 24 outside |
| Root inside, user outside | user namespace | `uid=0` inside, process owned by `ubuntu` on the host |
| Memory limit | `memory.max` | killed at 50 MB, `oom_kill 1` |
| CPU limit | `cpu.max` | 2308 ms of CPU in 5 s at 50%, 5014 ms unlimited |
| CPU budget | `cpu.stat`, `cgroup.kill` | stopped after 5 s of CPU |
| Process limit | `pids.max` | `fork: Resource temporarily unavailable` after 19 children |
| Read-only image | overlayfs | writes land in `upper/`, image unchanged |
| Network | veth, bridge, NAT | own address `10.200.0.X`, DNS and HTTP succeed |
| Published port | iptables DNAT | `curl localhost:8080` reaches the container |
| Volume | bind mount | data written in the container persists on the host |
| Hardening | capability drop | `hostname x` and `mount` fail with "Operation not permitted" |
| Clean shutdown | signal handling | no cgroup, veth, firewall rule or layer left behind |

<table>
<tr>
<td width="50%">

#### Namespace inodes (web container)

| Namespace | Container | Host |
|:----------|:----------|:-----|
| pid | 4026532233 | 4026531836 |
| mnt | 4026532229 | 4026531841 |
| uts | 4026532231 | 4026531838 |
| ipc | 4026532232 | 4026531839 |
| user | 4026532228 | 4026531837 |
| net | 4026531840 | 4026531840 (shared in host mode) |

</td>
<td width="50%">

#### Hardening experiment

| | Hardening off | Hardening on |
|:--|:--------------|:-------------|
| `hostname x` | succeeds | Operation not permitted |
| `mount -t tmpfs` | succeeds | permission denied |
| `CapBnd` | `1ffffffffff` | `1fff594ffff` |
| `NoNewPrivs` | 0 | 1 |

The cleared bits are 16, 17, 19, 21, 22, 25 and 27.

</td>
</tr>
</table>

### Test Status

`bash tests.sh` rebuilds from scratch and runs 32 test sections.

- Verified on Ubuntu 24.04 aarch64: isolation, host-versus-container comparison, memory, CPU (measured from `cpu.stat`), watchdog, `--pids`, overlay, `/dev`, user namespace, volume, hardening, images, web server, PID 1 signals, bridge networking and cleanup.
- Pending: a rerun of the container-to-container `wget` check after the log-buffering fix.
- Environment limit: ICMP to external hosts (`ping 8.8.8.8`) is filtered in the test VM, including from the VM itself. External connectivity is verified with DNS and HTTP instead.

<br/>

## Guarantees and Assumptions

<table>
<tr>
<td width="50%">

### Guarantees

| Guarantee | Mechanism |
|:----------|:----------|
| Process isolation | PID namespace, fresh `/proc` |
| Filesystem isolation | `pivot_root` and unmounting the old root |
| Immutable image | overlayfs, writes in `upper` |
| Limits active before start | synchronisation pipe |
| Memory ceiling | `memory.max`, swap disabled |
| CPU time ceiling | watchdog and `cgroup.kill` |
| Unprivileged host identity | user namespace, `uid_map` |
| No leftovers on normal exit | signal handling, `rmdir` retry, DNAT removal |

</td>
<td width="50%">

### Assumptions and Limits

| Assumption or limit | Detail |
|:--------------------|:-------|
| Host kernel is trusted | shared kernel, not a VM |
| cgroup v2 available | unified hierarchy |
| Runtime runs as root | edits cgroups, mounts, firewall |
| Not a hardened sandbox | no seccomp, no AppArmor profile |
| One mapped user | setuid tools do not work |
| IPv4 bridge, fixed subnet | `10.200.0.0/24`, address from PID |
| One flat image layer | unpacked on every run |
| No daemon | no `ps`, `stop`, `exec` |

</td>
</tr>
</table>

### Roadmap

- [ ] Multi-layer images (`lowerdir=app:base`) and a mini-Dockerfile build script
- [ ] `ps`, `stop` and `exec` through a state folder and `setns()`
- [ ] seccomp filter and read-only root
- [ ] `io.max` and `cpu.weight`

<br/>

<details>
<summary><b>Troubleshooting</b></summary>

| Symptom | Fix |
|:--------|:----|
| `mkdir cgroup: Read-only file system` | host is on cgroup v1; switch to v2 |
| `mkdir cgroup: File exists` | leftover from an earlier run: `sudo rmdir /sys/fs/cgroup/mycont-NAME` |
| `mount proc` or `mount overlay` denied with `--userns` | `rootfs` must belong to your user: `sudo chown -R $(id -u):$(id -g) rootfs` |
| `tar: myapp.img: Permission denied` | an old image is owned by root: `sudo rm -f *.img`, then rebuild |
| `clone` fails with `--userns` | check `sysctl kernel.apparmor_restrict_unprivileged_userns` (Ubuntu 24.04) |
| `command failed: ip ...` or `iptables ...` | `mycont` prints the exact command; run it by hand to see why |
| Leftovers after a hard kill | `sudo rm -rf layers-* /tmp/container.*; sudo rmdir /sys/fs/cgroup/mycont-* 2>/dev/null` |
| Remove the bridge | `sudo ip link del mybr0` |

</details>

<br/>

## References

| Source | Relevance |
|:-------|:----------|
| Linux man pages: `namespaces(7)`, `user_namespaces(7)`, `clone(2)`, `pivot_root(2)`, `mount(2)` | namespace and mount semantics |
| Linux kernel documentation: *Control Group v2* | `memory.max`, `cpu.max`, `pids.max`, `cgroup.kill`, `cpu.stat` |
| Linux kernel documentation: *Overlay Filesystem* | `lowerdir`, `upperdir`, `workdir`, `userxattr` |
| Open Container Initiative: Runtime Specification | structure of a container runtime |
| Liz Rice, *Containers From Scratch* (conference talk) | building a container from system calls |
| Bocker (`p8952/bocker`) | minimal Docker-like implementation |
| M351 Cloud Computing lecture slides, Chapter 5 | containers, namespaces, cgroups, images |

<br/>

---

<div align="center">
<sub><b>Security note:</b> mycont runs as root and modifies cgroups, mounts, network interfaces and firewall rules. Use it in a disposable virtual machine.</sub>
<br/>
<sub>Built as part of the M351 Cloud Computing course</sub>
</div>