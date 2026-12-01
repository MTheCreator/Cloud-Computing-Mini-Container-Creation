# Mini-container in C (M351 Cloud Computing, Lab 3 / Mini-Project 1)

A container built by hand: Linux namespaces + cgroup v2 + our own root filesystem.
No Docker, no Alpine. Tested on WSL2, Ubuntu 24.04, cgroup v2.

## Files

| File | What it is |
|---|---|
| `src/app.c` | Test program run inside the container. Modes: `info`, `mem`, `cpu`, `fork`. |
| `src/mycont.c` | The container runtime (229 lines). Options: `--name --mem --cpu --pids --cpu-budget --net=none --overlay --userns=UID`. |
| `src/mini_container.sh` | Shell-only launcher (unshare + chroot + cgroup): `NAME MEM_MB CPU_PERCENT [command]`. |
| `src/run.sh` | Unpacks an image (`.img` = tar) and starts it with the settings of its `config`. |
| `src/config` | Image settings: command, memory, CPU, CPU budget, network, overlay, user namespace. |
| `src/build.sh` | Installs gcc + busybox, compiles, builds `rootfs/` and `myapp.img`. |
| `REPORT.md` | The commands typed and the exact terminal output of the successful runs (20 sections). |

## Build (once)

    mkdir -p ~/lab_container && cd ~/lab_container
    cp /path/to/src/* .
    bash build.sh          # ends with "build finished"

## Run

    # C runtime: name, 100 MB, 50 % CPU, shell inside
    sudo ./mycont --name=web1 --mem=100 --cpu=50 rootfs /bin/sh

    # C runtime: limits + network namespace + user namespace + overlay layers
    sudo ./mycont --name=net1 --mem=100 --cpu=50 --net=none --overlay --userns=1000 rootfs /bin/sh

    # shell-only version (no C): NAME MEM_MB CPU_PERCENT
    sudo ./mini_container.sh web1 100 50

    # from an image (settings come from `config`; arguments replace CMD)
    sudo ./run.sh myapp.img
    sudo ./run.sh myapp.img /app/app info

## Test the limits

    sudo ./mycont --name=mem1 --mem=50 --cpu=50 rootfs /app/app mem     # killed by the kernel (OOM)
    sudo ./mycont --name=cpu1 --cpu=50 --cpu-budget=15 rootfs /app/app cpu   # top shows ~50 %
    sudo ./mycont --name=p1 --pids=20 rootfs /app/app fork              # fork stops at the limit
    sudo ./mycont --name=cpu2 --cpu=100 --cpu-budget=12 rootfs /app/app cpu   # watchdog kills at 12 s

## Clean up

    ls /sys/fs/cgroup | grep mycont            # stale cgroups?
    echo 1 | sudo tee /sys/fs/cgroup/mycont-NAME/cgroup.kill; sudo rmdir /sys/fs/cgroup/mycont-NAME
    sudo rm -rf layers-*                       # overlay layers of earlier runs

Do not press Ctrl+C on a running `mycont`: it leaves the container and its cgroup behind.
Run `mycont` and `run.sh` with `sudo`, from the folder that contains `rootfs/` and `mycont`.
